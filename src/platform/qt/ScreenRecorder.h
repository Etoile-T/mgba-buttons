/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): records the game to an MP4 (H.264 + AAC) or a GIF at once, without
 * the "Record A/V" dialog. macOS only: it uses AVFoundation (MP4) and ImageIO (GIF) of the system, so no FFmpeg is
 * needed (ScreenRecorder.mm).
 *   - The frames and the sound come from the core (mAVStream), so the file has the game's own time: fast forward
 *     and pauses do not change the speed of the video.
 *   - Every frame is enlarged by an integer scale with nearest neighbour (the pixels stay sharp).
 *   - The sound is the core's sound (32768 Hz), resampled to 48000 Hz for AAC. It is in the file even when the
 *     speakers are not used. With "mute" on, the core makes silence, so the file is silent too.
 *   - GIF keeps every 3rd frame (about 20 frames a second; GIF counts time in 1/100 s) and stops by itself after
 *     GIF_MAX_SECONDS, because every frame stays in memory until the file is written.
 *   - The file is written to a temporary folder, then moved to the folder given (the Desktop) when it is complete. */
#pragma once

#include <QImage>
#include <QObject>
#include <QString>

#include <memory>

namespace QGBA {

class CoreController;

class ScreenRecorder : public QObject {
Q_OBJECT

public:
	enum class Format { MP4, GIF };
	static constexpr int GIF_MAX_SECONDS = 60;
	static constexpr int GIF_FRAME_STEP = 3;

	struct Result {
		QString path;      // The file in the folder given (empty on failure)
		QImage poster;     // The last frame (1x)
		qint64 durationMs = 0;
		Format format = Format::MP4;
		QString error;     // Why it failed (Japanese, for the user)
	};

	ScreenRecorder(QObject* parent = nullptr);
	~ScreenRecorder();

	static QString formatName(Format format);
	static QString extension(Format format);

	// Starts recording the game into a new file in dir. Returns false and sets error when it cannot start
	bool start(std::shared_ptr<CoreController> controller, Format format, int scale, const QString& dir, QString* error);
	// Stops and writes the file; finished() comes when it is done (GIF can take a few seconds)
	void stop();

	bool isRecording() const;
	bool isFinishing() const;
	qint64 elapsedMs() const; // Game time recorded so far
	Format format() const;

	struct Private;

signals:
	void started();
	void finished(const QGBA::ScreenRecorder::Result& result);
	void limitReached(); // GIF: GIF_MAX_SECONDS reached (stopping by itself)

private:
	std::unique_ptr<Private> d;
};

}

Q_DECLARE_METATYPE(QGBA::ScreenRecorder::Result)
