/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See ScreenRecorder.h.
 * The core calls the mAVStream functions on the emulator thread. They only copy the frame and the sound and hand
 * them to one serial queue, which encodes them in order (so the game does not wait for the encoder). */
#include "ScreenRecorder.h"
#include "CoreController.h"
#include "ShotThumbnail.h"

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <ImageIO/ImageIO.h>

#include <mgba/core/core.h>
#include <mgba/core/interface.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QStandardPaths>

#include <atomic>
#include <unistd.h>
#include <vector>

using namespace QGBA;

namespace {

constexpr int AAC_RATE = 48000;
constexpr int AAC_BITRATE = 160000;
constexpr int MIN_VIDEO_BITRATE = 2000000;
constexpr int VIDEO_BITS_PER_PIXEL = 12;   // Per second, for the average bit rate (pixel art needs little)
constexpr int KEY_FRAME_INTERVAL = 120;
constexpr int READY_WAIT_TRIES = 200;      // x 1 ms: how long to wait for the encoder before dropping a frame
constexpr int FINISH_WAIT_SECONDS = 20;    // When the window closes while the file is being written
constexpr int MAX_FRAMES_IN_FLIGHT = 90;   // Frames waiting for the encoder (fast forward): more are skipped

using Frame = std::vector<uint32_t>;
using Samples = std::vector<int16_t>;      // Interleaved left, right

// mGBA's 32-bit color_t is R, G, B, X in memory (QImage::Format_RGBX8888); CoreVideo wants B, G, R, A
inline uint32_t toBGRA(uint32_t rgbx) {
	return 0xFF000000u | ((rgbx & 0xFFu) << 16) | (rgbx & 0xFF00u) | ((rgbx >> 16) & 0xFFu);
}

QString message(NSError* error) {
	return error ? QString::fromNSString(error.localizedDescription) : QString();
}

}

struct ScreenRecorder::Private {
	struct Stream {
		mAVStream av; // First, so the core's pointer is also a pointer to Stream
		Private* owner;
	} stream;

	ScreenRecorder* q;
	std::shared_ptr<CoreController> controller;
	Format format = Format::MP4;
	int scale = 1;
	QString dir;
	QString tempPath;
	QDateTime startedAt;
	dispatch_queue_t queue = nullptr;
	dispatch_semaphore_t done = nullptr;

	// Set before the stream is attached, then read on the emulator thread
	unsigned width = 0;
	unsigned height = 0;
	unsigned audioRate = 32768;
	int32_t frameCycles = 280896;
	int32_t frequency = 16777216;
	// Emulator thread only (and the Qt thread after the stream is detached)
	Samples pendingAudio;
	std::atomic<int64_t> frames{0};
	std::atomic<bool> recording{false};
	std::atomic<bool> finishing{false};
	std::atomic<bool> limitSignalled{false};
	std::atomic<int> inFlight{0};

	// Encoder queue only
	AVAssetWriter* writer = nil;
	AVAssetWriterInput* videoInput = nil;
	AVAssetWriterInput* audioInput = nil;
	AVAssetWriterInputPixelBufferAdaptor* adaptor = nil;
	CMAudioFormatDescriptionRef audioFormat = nullptr;
	int64_t audioOut = 0;
	double resamplePhase = 0;
	int16_t lastLeft = 0;
	int16_t lastRight = 0;
	bool haveLast = false;
	std::vector<QImage> gifFrames;
	QImage lastFrame;
	QString failure;

	// Handed from the queue to the Qt thread
	Result result;
	bool delivered = true;

	Private(ScreenRecorder* owner) : q(owner) {
		queue = dispatch_queue_create("porymap-ja.mgba-buttons.recorder", DISPATCH_QUEUE_SERIAL);
		stream.owner = this;
		stream.av.videoDimensionsChanged = &Private::onDimensions;
		stream.av.audioRateChanged = &Private::onAudioRate;
		stream.av.postVideoFrame = &Private::onVideoFrame;
		stream.av.postAudioFrame = &Private::onAudioFrame;
		stream.av.postAudioBuffer = nullptr;
	}

	~Private() {
		if (audioFormat) {
			CFRelease(audioFormat);
		}
	}

	static Private* of(mAVStream* av) { return reinterpret_cast<Stream*>(av)->owner; }
	qint64 framesToMs(int64_t count) const { return frequency > 0 ? count * frameCycles * 1000 / frequency : 0; }

	// ---- Emulator thread ----

	static void onDimensions(mAVStream* av, unsigned width, unsigned height) {
		Private* d = of(av);
		if (d->frames.load() == 0) { // The file's size is fixed by the first frame
			d->width = width;
			d->height = height;
		}
	}

	static void onAudioRate(mAVStream* av, unsigned rate) {
		if (rate > 0) {
			of(av)->audioRate = rate;
		}
	}

	static void onAudioFrame(mAVStream* av, int16_t left, int16_t right) {
		Private* d = of(av);
		if (d->format == Format::MP4) {
			d->pendingAudio.push_back(left);
			d->pendingAudio.push_back(right);
		}
	}

	static void onVideoFrame(mAVStream* av, const color_t* buffer, size_t stride) {
		Private* d = of(av);
		if (!d->recording.load() || !d->width || !d->height) {
			return;
		}
		const int64_t index = d->frames.fetch_add(1);
		// The encoder is far behind (fast forward): skip this picture (the one before stays longer); keep the sound
		std::shared_ptr<Frame> frame;
		if (d->inFlight.load() < MAX_FRAMES_IN_FLIGHT) {
			frame = std::make_shared<Frame>(size_t(d->width) * d->height);
			for (unsigned y = 0; y < d->height; ++y) {
				memcpy(frame->data() + size_t(y) * d->width, buffer + size_t(y) * stride, d->width * sizeof(uint32_t));
			}
			++d->inFlight;
		}
		auto audio = std::make_shared<Samples>();
		audio->swap(d->pendingAudio);
		dispatch_async(d->queue, ^{
			d->appendAudio(*audio);
			if (frame) {
				d->appendVideo(*frame, index);
				--d->inFlight;
			}
		});
		if (d->format == Format::GIF && !d->limitSignalled.load() &&
		    d->framesToMs(index + 1) >= qint64(GIF_MAX_SECONDS) * 1000) {
			d->limitSignalled = true;
			QPointer<ScreenRecorder> q = d->q;
			QMetaObject::invokeMethod(d->q, [q]() {
				if (q && q->isRecording()) {
					emit q->limitReached();
					q->stop();
				}
			}, Qt::QueuedConnection);
		}
	}

	// ---- Encoder queue ----

	static bool waitReady(AVAssetWriterInput* input) {
		for (int i = 0; i < READY_WAIT_TRIES && !input.readyForMoreMediaData; ++i) {
			usleep(1000);
		}
		return input.readyForMoreMediaData;
	}

	void appendVideo(const Frame& frame, int64_t index) {
		if (!failure.isEmpty()) {
			return;
		}
		const QImage view(reinterpret_cast<const uchar*>(frame.data()), width, height, width * 4, QImage::Format_RGBX8888);
		lastFrame = view.copy();
		if (format == Format::GIF) {
			if (index % GIF_FRAME_STEP == 0) {
				gifFrames.push_back(lastFrame);
			}
			return;
		}
		if (writer.status != AVAssetWriterStatusWriting || !waitReady(videoInput)) {
			return; // Dropped (the encoder is behind)
		}
		CVPixelBufferRef pixels = nullptr;
		if (!adaptor.pixelBufferPool ||
		    CVPixelBufferPoolCreatePixelBuffer(kCFAllocatorDefault, adaptor.pixelBufferPool, &pixels) != kCVReturnSuccess) {
			failure = QString::fromUtf8("動画の絵を用意できませんでした。");
			return;
		}
		CVPixelBufferLockBaseAddress(pixels, 0);
		uint8_t* base = static_cast<uint8_t*>(CVPixelBufferGetBaseAddress(pixels));
		const size_t rowBytes = CVPixelBufferGetBytesPerRow(pixels);
		const unsigned outWidth = width * scale;
		const unsigned outHeight = height * scale;
		for (unsigned y = 0; y < outHeight; ++y) {
			const uint32_t* source = frame.data() + size_t(y / scale) * width;
			uint32_t* row = reinterpret_cast<uint32_t*>(base + y * rowBytes);
			for (unsigned x = 0; x < outWidth; ++x) {
				row[x] = toBGRA(source[x / scale]);
			}
		}
		CVPixelBufferUnlockBaseAddress(pixels, 0);
		if (![adaptor appendPixelBuffer:pixels withPresentationTime:CMTimeMake(index * frameCycles, frequency)]) {
			failure = QString::fromUtf8("動画を書けませんでした（%1）。").arg(message(writer.error));
		}
		CVPixelBufferRelease(pixels);
	}

	// Linear resampling from the core's rate to 48000 Hz, carried over between calls
	Samples resample(const Samples& input) {
		Samples output;
		const double step = double(audioRate) / AAC_RATE;
		output.reserve(input.size() * AAC_RATE / qMax(1u, audioRate) + 4);
		for (size_t i = 0; i + 1 < input.size(); i += 2) {
			const int16_t left = input[i];
			const int16_t right = input[i + 1];
			if (!haveLast) {
				lastLeft = left;
				lastRight = right;
				haveLast = true;
			}
			while (resamplePhase < 1.0) {
				output.push_back(int16_t(lastLeft + (left - lastLeft) * resamplePhase));
				output.push_back(int16_t(lastRight + (right - lastRight) * resamplePhase));
				resamplePhase += step;
			}
			resamplePhase -= 1.0;
			lastLeft = left;
			lastRight = right;
		}
		return output;
	}

	void appendAudio(const Samples& input) {
		if (format != Format::MP4 || input.empty() || !failure.isEmpty() || writer.status != AVAssetWriterStatusWriting) {
			return;
		}
		const Samples output = resample(input);
		const CMItemCount count = CMItemCount(output.size() / 2);
		if (count == 0) {
			return;
		}
		const size_t bytes = output.size() * sizeof(int16_t);
		CMBlockBufferRef block = nullptr;
		CMSampleBufferRef sample = nullptr;
		if (CMBlockBufferCreateWithMemoryBlock(kCFAllocatorDefault, nullptr, bytes, kCFAllocatorDefault, nullptr, 0, bytes,
		                                       kCMBlockBufferAssureMemoryNowFlag, &block) == noErr &&
		    CMBlockBufferReplaceDataBytes(output.data(), block, 0, bytes) == noErr &&
		    CMAudioSampleBufferCreateReadyWithPacketDescriptions(kCFAllocatorDefault, block, audioFormat, count,
		                                                         CMTimeMake(audioOut, AAC_RATE), nullptr, &sample) == noErr) {
			if (waitReady(audioInput)) {
				[audioInput appendSampleBuffer:sample];
			}
		}
		audioOut += count; // Also when dropped, so the sound stays in time with the picture
		if (sample) {
			CFRelease(sample);
		}
		if (block) {
			CFRelease(block);
		}
	}

	bool writeGif() {
		const double delay = double(GIF_FRAME_STEP) * frameCycles / frequency;
		CGImageDestinationRef destination = CGImageDestinationCreateWithURL(
		    (__bridge CFURLRef)[NSURL fileURLWithPath:tempPath.toNSString()], CFSTR("com.compuserve.gif"), gifFrames.size(), nullptr);
		if (!destination) {
			return false;
		}
		NSDictionary* fileProperties = @{(id)kCGImagePropertyGIFDictionary: @{(id)kCGImagePropertyGIFLoopCount: @0}};
		NSDictionary* frameProperties = @{(id)kCGImagePropertyGIFDictionary: @{
			(id)kCGImagePropertyGIFDelayTime: @(delay), (id)kCGImagePropertyGIFUnclampedDelayTime: @(delay)}};
		CGImageDestinationSetProperties(destination, (__bridge CFDictionaryRef)fileProperties);
		for (QImage& frame : gifFrames) {
			@autoreleasepool {
				CGImageRef image = scaledShot(frame, scale).convertToFormat(QImage::Format_RGB32).toCGImage();
				frame = QImage(); // Free each frame once it is in the file
				if (image) {
					CGImageDestinationAddImage(destination, image, (__bridge CFDictionaryRef)frameProperties);
					CGImageRelease(image);
				}
			}
		}
		const bool ok = CGImageDestinationFinalize(destination);
		CFRelease(destination);
		gifFrames.clear();
		return ok;
	}

	// On the queue, after the last frame: write the end of the file, then hand the result to the Qt thread
	void finishOnQueue(Samples audio, int64_t frameCount) {
		appendAudio(audio);
		result = Result();
		result.format = format;
		result.durationMs = framesToMs(frameCount);
		if (frameCount == 0 && failure.isEmpty()) {
			failure = QString::fromUtf8("1 コマも録れませんでした。ゲームが止まっていなかったか確かめてください。");
		}
		if (format == Format::GIF) {
			if (failure.isEmpty() && !writeGif()) {
				failure = QString::fromUtf8("GIF を書けませんでした。");
			}
			handOver();
			return;
		}
		if (!failure.isEmpty()) {
			[writer cancelWriting];
			handOver();
			return;
		}
		[videoInput markAsFinished];
		[audioInput markAsFinished];
		[writer finishWritingWithCompletionHandler:^{
			dispatch_async(queue, ^{
				if (writer.status != AVAssetWriterStatusCompleted && failure.isEmpty()) {
					failure = QString::fromUtf8("動画を書き終えられませんでした（%1）。").arg(message(writer.error));
				}
				handOver();
			});
		}];
	}

	void handOver() {
		result.error = failure;
		result.poster = lastFrame;
		writer = nil;
		videoInput = nil;
		audioInput = nil;
		adaptor = nil;
		dispatch_semaphore_signal(done);
		QPointer<ScreenRecorder> owner = q;
		QMetaObject::invokeMethod(q, [owner, this]() {
			if (owner) {
				deliver(true);
			}
		}, Qt::QueuedConnection);
	}

	// ---- Qt thread ----

	// Moves the file next to the others (a new name, never over a file) and tells the window
	void deliver(bool notify) {
		if (delivered) {
			return;
		}
		delivered = true;
		Result out = result;
		if (out.error.isEmpty()) {
			QDir().mkpath(dir);
			const QString path = uniqueShotPath(dir, scale, startedAt, extension(format));
			if (QFile::rename(tempPath, path) || (QFile::copy(tempPath, path) && QFile::remove(tempPath))) {
				out.path = path;
			} else {
				out.error = QString::fromUtf8("「%1」に書きこめませんでした。フォルダに書きこめるか確かめてください。").arg(dir);
			}
		}
		QFile::remove(tempPath);
		finishing = false;
		controller.reset();
		if (notify) {
			emit q->finished(out);
		}
	}

	bool openWriter(QString* error) {
		const unsigned outWidth = width * scale;
		const unsigned outHeight = height * scale;
		NSError* nsError = nil;
		writer = [[AVAssetWriter alloc] initWithURL:[NSURL fileURLWithPath:tempPath.toNSString()] fileType:AVFileTypeMPEG4 error:&nsError];
		if (!writer) {
			*error = QString::fromUtf8("動画のファイルを作れませんでした（%1）。").arg(message(nsError));
			return false;
		}
		NSDictionary* video = @{
			AVVideoCodecKey: AVVideoCodecTypeH264,
			AVVideoWidthKey: @(outWidth),
			AVVideoHeightKey: @(outHeight),
			AVVideoColorPropertiesKey: @{
				AVVideoColorPrimariesKey: AVVideoColorPrimaries_ITU_R_709_2,
				AVVideoTransferFunctionKey: AVVideoTransferFunction_ITU_R_709_2,
				AVVideoYCbCrMatrixKey: AVVideoYCbCrMatrix_ITU_R_709_2},
			AVVideoCompressionPropertiesKey: @{
				AVVideoAverageBitRateKey: @(qMax(MIN_VIDEO_BITRATE, int(outWidth * outHeight) * VIDEO_BITS_PER_PIXEL)),
				AVVideoProfileLevelKey: AVVideoProfileLevelH264HighAutoLevel,
				AVVideoMaxKeyFrameIntervalKey: @(KEY_FRAME_INTERVAL),
				AVVideoAllowFrameReorderingKey: @NO}};
		videoInput = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:video];
		videoInput.expectsMediaDataInRealTime = YES;
		adaptor = [AVAssetWriterInputPixelBufferAdaptor assetWriterInputPixelBufferAdaptorWithAssetWriterInput:videoInput
		    sourcePixelBufferAttributes:@{(id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA),
		                                  (id)kCVPixelBufferWidthKey: @(outWidth), (id)kCVPixelBufferHeightKey: @(outHeight)}];
		NSDictionary* audio = @{AVFormatIDKey: @(kAudioFormatMPEG4AAC), AVSampleRateKey: @(AAC_RATE),
		                        AVNumberOfChannelsKey: @2, AVEncoderBitRateKey: @(AAC_BITRATE)};
		audioInput = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeAudio outputSettings:audio];
		audioInput.expectsMediaDataInRealTime = YES;
		if (![writer canAddInput:videoInput] || ![writer canAddInput:audioInput]) {
			*error = QString::fromUtf8("この大きさ（%1×%2）の動画は作れませんでした。").arg(outWidth).arg(outHeight);
			return false;
		}
		[writer addInput:videoInput];
		[writer addInput:audioInput];

		AudioStreamBasicDescription pcm = {};
		pcm.mSampleRate = AAC_RATE;
		pcm.mFormatID = kAudioFormatLinearPCM;
		pcm.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
		pcm.mBytesPerPacket = 4;
		pcm.mFramesPerPacket = 1;
		pcm.mBytesPerFrame = 4;
		pcm.mChannelsPerFrame = 2;
		pcm.mBitsPerChannel = 16;
		if (!audioFormat && CMAudioFormatDescriptionCreate(kCFAllocatorDefault, &pcm, 0, nullptr, 0, nullptr, nullptr, &audioFormat) != noErr) {
			*error = QString::fromUtf8("音の形式を用意できませんでした。");
			return false;
		}
		if (![writer startWriting]) {
			*error = QString::fromUtf8("動画を書きはじめられませんでした（%1）。").arg(message(writer.error));
			return false;
		}
		[writer startSessionAtSourceTime:kCMTimeZero];
		return true;
	}
};

ScreenRecorder::ScreenRecorder(QObject* parent)
	: QObject(parent)
	, d(std::make_unique<Private>(this))
{
	qRegisterMetaType<ScreenRecorder::Result>();
}

// Closing the window while recording: stop and wait for the file (so it is not lost), without telling anyone
ScreenRecorder::~ScreenRecorder() {
	if (d->recording.load()) {
		stop();
	}
	if (d->finishing.load() && d->done) {
		dispatch_semaphore_wait(d->done, dispatch_time(DISPATCH_TIME_NOW, int64_t(FINISH_WAIT_SECONDS) * NSEC_PER_SEC));
		d->deliver(false);
	}
	dispatch_sync(d->queue, ^{});
}

QString ScreenRecorder::formatName(Format format) {
	return format == Format::GIF ? QStringLiteral("GIF") : QStringLiteral("MP4");
}

QString ScreenRecorder::extension(Format format) {
	return format == Format::GIF ? QStringLiteral("gif") : QStringLiteral("mp4");
}

bool ScreenRecorder::start(std::shared_ptr<CoreController> controller, Format format, int scale, const QString& dir, QString* error) {
	QString unused;
	if (!error) {
		error = &unused;
	}
	if (d->recording.load() || d->finishing.load()) {
		*error = QString::fromUtf8("前の録画をまだ書いています。少し待ってください。");
		return false;
	}
	if (!controller || !controller->thread() || !controller->thread()->core) {
		*error = QString::fromUtf8("ゲームが動いていません。");
		return false;
	}
	mCore* core = controller->thread()->core;
	const QSize size = controller->screenDimensions();
	d->controller = controller;
	d->format = format;
	d->scale = clampShotScale(scale);
	d->dir = dir;
	d->startedAt = QDateTime::currentDateTime();
	d->width = size.width();
	d->height = size.height();
	d->frameCycles = core->frameCycles(core);
	d->frequency = core->frequency(core);
	d->frames = 0;
	d->limitSignalled = false;
	d->inFlight = 0;
	d->pendingAudio.clear();
	d->audioOut = 0;
	d->resamplePhase = 0;
	d->haveLast = false;
	d->gifFrames.clear();
	d->lastFrame = QImage();
	d->failure.clear();
	d->delivered = false;
	d->done = dispatch_semaphore_create(0);
	const QString temp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
	d->tempPath = QDir(temp).filePath(QDateTime::currentDateTime().toString("'mgba_rec_'yyyyMMdd_HHmmss_zzz'.'") + extension(format));
	QFile::remove(d->tempPath);
	if (d->width == 0 || d->height == 0) {
		*error = QString::fromUtf8("ゲームの画面の大きさが分かりませんでした。");
		d->controller.reset();
		return false;
	}
	if (format == Format::MP4 && !d->openWriter(error)) {
		d->writer = nil;
		d->controller.reset();
		return false;
	}
	d->recording = true;
	controller->setAVStream(&d->stream.av);
	emit started();
	return true;
}

void ScreenRecorder::stop() {
	if (!d->recording.load()) {
		return;
	}
	d->recording = false;
	d->finishing = true;
	if (d->controller) {
		d->controller->clearAVStream(); // No more calls from the emulator thread after this
	}
	auto audio = std::make_shared<Samples>();
	audio->swap(d->pendingAudio);
	const int64_t frameCount = d->frames.load();
	Private* p = d.get();
	dispatch_async(d->queue, ^{
		p->finishOnQueue(*audio, frameCount);
	});
}

bool ScreenRecorder::isRecording() const {
	return d->recording.load();
}

bool ScreenRecorder::isFinishing() const {
	return d->finishing.load();
}

qint64 ScreenRecorder::elapsedMs() const {
	return d->framesToMs(d->frames.load());
}

ScreenRecorder::Format ScreenRecorder::format() const {
	return d->format;
}
