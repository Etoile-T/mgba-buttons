/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See RecordSelfTest.h. */
#include "RecordSelfTest.h"
#include "ButtonBar.h"
#include "ScaleSegments.h"
#include "ShotSelfTest.h"
#include "ShotStyle.h"
#include "ShotThumbnail.h"
#ifdef Q_OS_MAC
#include "ScreenRecorder.h"
#endif

#include <QApplication>
#include <QClipboard>
#include <QEventLoop>
#include <QFileInfo>
#include <QFrame>
#include <QImage>
#include <QFontMetrics>
#include <QMimeData>
#include <QTimer>
#include <QToolButton>
#include <QUrl>

using namespace QGBA;
using namespace QGBA::ShotTest;

namespace {

constexpr int DEFAULT_RECORD_MS = 3000;
constexpr int FINISH_TIMEOUT_MS = 30000;
constexpr int SHOW_WAIT_MS = 400;
constexpr int CLOSE_WAIT_MS = 1900;

QString stateName(ButtonBar::RecordState state) {
	switch (state) {
	case ButtonBar::RecordState::IDLE:
		return "idle";
	case ButtonBar::RecordState::RECORDING:
		return "recording";
	case ButtonBar::RecordState::FINISHING:
		return "finishing";
	}
	return "?";
}

// The record button's label: as wide as the text needs (icon, gap and padding on both sides)
bool checkRecordButton(const QString& where, ButtonBar* bar) {
	QToolButton* button = bar->recordButton();
	using namespace ShotStyle;
	print(QString("record button (%1): state=%2 enabled=%3 text=\"%4\" tip=\"%5\" format-enabled=%6")
	          .arg(where, stateName(bar->recordState())).arg(button->isEnabled()).arg(button->text(), button->toolTip())
	          .arg(bar->recordFormatSegments()->isEnabled()));
	if (button->text().isEmpty()) {
		return true;
	}
	return checkLabel("record button " + where, button, button->width() - SPACE_S * 2 - BAR_ICON - SPACE_XS);
}

constexpr int CENTER_GRAB_SCALE = 2;
constexpr double MAX_CENTER_OFFSET = 1.0;   // Points: icons and labels must stand in the middle of their item
constexpr int CONTENT_THRESHOLD = 120;      // How different a pixel must be from the item's own fill to count

// Where the drawn icon or label sits inside the item, against the item's middle (in points)
bool checkCentered(const QString& where, QToolButton* item) {
	QImage image(item->size() * CENTER_GRAB_SCALE, QImage::Format_ARGB32_Premultiplied);
	image.setDevicePixelRatio(CENTER_GRAB_SCALE);
	image.fill(Qt::transparent);
	item->render(&image, QPoint(), QRegion(), QWidget::DrawChildren);
	const QRgb fill = image.pixel(image.width() / 2, 1);
	int left = image.width(), right = -1, top = image.height(), bottom = -1;
	for (int y = 0; y < image.height(); ++y) {
		for (int x = 0; x < image.width(); ++x) {
			const QRgb p = image.pixel(x, y);
			const int diff = qAbs(qRed(p) - qRed(fill)) + qAbs(qGreen(p) - qGreen(fill)) + qAbs(qBlue(p) - qBlue(fill)) +
			                 qAbs(qAlpha(p) - qAlpha(fill));
			if (diff > CONTENT_THRESHOLD) {
				left = qMin(left, x);
				right = qMax(right, x);
				top = qMin(top, y);
				bottom = qMax(bottom, y);
			}
		}
	}
	if (right < 0) {
		print(QString("center %1 %2: nothing drawn -> OFF").arg(where, item->objectName()));
		return false;
	}
	const double dx = ((left + right + 1) / 2.0 - image.width() / 2.0) / CENTER_GRAB_SCALE;
	const double dy = ((top + bottom + 1) / 2.0 - image.height() / 2.0) / CENTER_GRAB_SCALE;
	const bool ok = qAbs(dx) <= MAX_CENTER_OFFSET && qAbs(dy) <= MAX_CENTER_OFFSET;
	print(QString("center %1 %2 \"%3\": size=%4x%5 dx=%6 dy=%7 -> %8").arg(where, item->objectName(), item->text())
	          .arg(item->width()).arg(item->height()).arg(dx, 0, 'f', 2).arg(dy, 0, 'f', 2).arg(ok ? "ok" : "OFF"));
	return ok;
}

bool checkBarCentered(const QString& where, ButtonBar* bar) {
	bool ok = true;
	for (QToolButton* item : bar->findChildren<QToolButton*>()) {
		if (item->isVisible()) {
			ok = checkCentered(where, item) && ok;
		}
	}
	return ok;
}

// The groups: one height, one corner and edge rule (printed so the sizes can be compared)
void printGroups(const QString& where, ButtonBar* bar) {
	QStringList sizes;
	for (QFrame* group : bar->groups()) {
		sizes.append(QString("%1x%2@%3,%4").arg(group->width()).arg(group->height()).arg(group->x()).arg(group->y()));
	}
	print(QString("groups %1: %2").arg(where, sizes.join(" ")));
}

// Light and dark: the bar idle, while recording, while writing, and without a game (everything that cannot be used)
bool checkThemes(const RecordSelfTestContext& c) {
	bool ok = true;
	const bool system = c.bar->isDark();
	for (bool dark : {true, false}) {
		const QString theme = dark ? "dark" : "light";
		c.bar->applyTheme(dark);
		QApplication::processEvents();
		printGroups(theme, c.bar);
		save2x(c.bar, c.outDir + "/theme_" + theme + "_idle.png");
		ok = checkBarCentered(theme + " idle", c.bar) && ok;
		c.bar->setRecordState(ButtonBar::RecordState::RECORDING, 83000);
		QApplication::processEvents();
		save2x(c.bar, c.outDir + "/theme_" + theme + "_recording.png");
		ok = checkCentered(theme + " recording", c.bar->recordButton()) && ok;
		c.bar->setRecordState(ButtonBar::RecordState::FINISHING);
		QApplication::processEvents();
		save2x(c.bar, c.outDir + "/theme_" + theme + "_finishing.png");
		ok = checkCentered(theme + " finishing", c.bar->recordButton()) && ok;
		ok = checkRecordButton(theme + " finishing", c.bar) && ok;
		c.bar->setRecordState(ButtonBar::RecordState::IDLE);
		c.bar->setGameActive(false);
		QApplication::processEvents();
		save2x(c.bar, c.outDir + "/theme_" + theme + "_disabled.png");
		c.bar->setGameActive(true);
		QApplication::processEvents();
	}
	c.bar->applyTheme(system);
	QApplication::processEvents();
	return ok;
}

#ifdef Q_OS_MAC
// Presses record, waits, grabs the bar while recording, presses stop, grabs the bar while writing, waits for the file
bool recordOnce(const RecordSelfTestContext& c, const QString& name, ScreenRecorder::Result* out) {
	bool ok = true;
	QToolButton* record = c.bar->recordButton();
	const int ms = qEnvironmentVariableIntValue("MGBA_BUTTONS_RECORD_MS") > 0 ? qEnvironmentVariableIntValue("MGBA_BUTTONS_RECORD_MS") : DEFAULT_RECORD_MS;
	bool finished = false;
	bool limit = false;
	QMetaObject::Connection doneConnection = QObject::connect(c.recorder, &ScreenRecorder::finished, [&](const ScreenRecorder::Result& result) {
		*out = result;
		finished = true;
	});
	QMetaObject::Connection limitConnection = QObject::connect(c.recorder, &ScreenRecorder::limitReached, [&]() { limit = true; });
	record->click();
	pump(ms / 2);
	QApplication::processEvents();
	save2x(c.bar, c.outDir + "/bar_recording_" + name + ".png");
	print(QString("bar while recording: width=%1 minimum=%2 window=%3x%4").arg(c.bar->width()).arg(c.bar->minimumWidth())
	          .arg(c.window->width()).arg(c.window->height()));
	ok = checkRecordButton("recording " + name, c.bar) && ok;
	pump(ms - ms / 2);
	if (c.recorder->isRecording()) {
		record->click();
		QApplication::processEvents(); // Lay the bar out again before the picture
		ok = checkRecordButton("finishing " + name, c.bar) && ok;
		save2x(c.bar, c.outDir + "/bar_finishing_" + name + ".png");
	}
	for (int waited = 0; !finished && waited < FINISH_TIMEOUT_MS; waited += 50) {
		pump(50);
	}
	QObject::disconnect(doneConnection);
	QObject::disconnect(limitConnection);
	print(QString("recorded %1: finished=%2 limit-reached=%3 path=%4 size=%5 bytes duration=%6 ms poster=%7x%8 error=\"%9\"")
	          .arg(name).arg(finished).arg(limit).arg(out->path).arg(QFileInfo(out->path).size()).arg(out->durationMs)
	          .arg(out->poster.width()).arg(out->poster.height()).arg(out->error));
	ok = checkRecordButton("after " + name, c.bar) && ok;
	return finished && out->error.isEmpty() && QFileInfo(out->path).size() > 0 && ok;
}

bool checkThumbnail(const RecordSelfTestContext& c, const QString& name) {
	pump(SHOW_WAIT_MS);
	ShotThumbnail* thumb = c.shots->thumbnails().value(0);
	if (!thumb || !thumb->isRecording()) {
		print("thumbnail " + name + ": MISSING");
		return false;
	}
	bool ok = true;
	print(QString("thumbnail %1: badge=\"%2\" path=%3 size=%4x%5 tip=\"%6\"")
	          .arg(name, thumb->recording().badge, QFileInfo(thumb->recording().path).fileName())
	          .arg(thumb->width()).arg(thumb->height()).arg(thumb->toolTip()));
	save2x(thumb, c.outDir + "/thumb_" + name + ".png");
	thumb->setHovered(true);
	QApplication::processEvents();
	ok = checkPills("thumbnail " + name, thumb) && ok;
	save2x(thumb, c.outDir + "/thumb_" + name + "_hover.png");
	return ok;
}

// "コピー" puts the file itself on the clipboard (a file URL, no picture), shows the note and closes
bool checkCopy(const RecordSelfTestContext& c, const QString& name) {
	ShotThumbnail* thumb = c.shots->thumbnails().value(0);
	if (!thumb) {
		return false;
	}
	const QString path = thumb->recording().path;
	thumb->copyAndClose();
	const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
	const QList<QUrl> urls = mime ? mime->urls() : QList<QUrl>();
	const bool fileOnClipboard = urls.size() == 1 && urls.first().toLocalFile() == path && !mime->hasImage();
	print(QString("copy %1: urls=%2 has-image=%3 note=\"%4\" / \"%5\" -> %6")
	          .arg(name, urls.isEmpty() ? QString("none") : urls.first().toString()).arg(mime && mime->hasImage())
	          .arg(thumb->noteTitle(), thumb->noteDetail(), fileOnClipboard ? "ok" : "WRONG"));
	save2x(thumb, c.outDir + "/thumb_" + name + "_copied.png");
	pump(CLOSE_WAIT_MS);
	print(QString("copy %1: thumbnails left=%2").arg(name).arg(c.shots->thumbnails().size()));
	return fileOnClipboard;
}
#endif

}

void QGBA::runRecordSelfTest(const RecordSelfTestContext& c, std::function<void()> done) {
#ifdef Q_OS_MAC
	bool ok = true;
	save2x(c.bar, c.outDir + "/bar_idle.png");
	print(QString("bar: width=%1 minimum=%2 height=%3 window=%4x%5").arg(c.bar->width()).arg(c.bar->minimumWidth())
	          .arg(c.bar->height()).arg(c.window->width()).arg(c.window->height()));
	ok = checkSegments("record format", c.bar->recordFormatSegments()) && ok;
	ok = checkRecordButton("idle", c.bar) && ok;
	grabHovered(c.bar, c.bar->recordButton(), c.outDir + "/bar_hover_record.png");
	ok = checkThemes(c) && ok;
	if (qEnvironmentVariableIntValue("MGBA_BUTTONS_LOOK_ONLY")) { // Only the look (no recording)
		print(QString("record self test: %1").arg(ok ? "ok" : "PROBLEMS"));
		done();
		return;
	}

	struct Case {
		QString name;
		int format;
	};
	for (const Case& item : {Case{"mp4", 0}, Case{"gif", 1}}) {
		c.bar->recordFormatSegments()->segments().value(item.format)->click();
		print(QString("format %1: chosen=%2").arg(item.name).arg(c.bar->recordFormat()));
		ScreenRecorder::Result result;
		ok = recordOnce(c, item.name, &result) && ok;
		ok = checkThumbnail(c, item.name) && ok;
		ok = checkCopy(c, item.name) && ok;
	}
	c.bar->recordFormatSegments()->segments().value(0)->click(); // Back to MP4
	print(QString("record self test: %1").arg(ok ? "ok" : "PROBLEMS"));
#else
	Q_UNUSED(c);
#endif
	done();
}
