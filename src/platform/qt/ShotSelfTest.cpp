/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See ShotSelfTest.h. */
#include "ShotSelfTest.h"
#include "ButtonBar.h"
#include "ScaleSegments.h"
#include "ShotStyle.h"
#include "ShotThumbnail.h"

#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QEventLoop>
#include <QFile>
#include <QFontInfo>
#include <QFontMetrics>
#include <QPointer>
#include <QRawFont>
#include <QScreen>
#include <QSet>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QWindow>
#include <cstdio>

using namespace QGBA;

namespace {

constexpr int SHOW_WAIT_MS = 1200;   // The thumbnail appears 300 ms after the shot
constexpr int CLOSE_WAIT_MS = 1900;  // The note (1200 ms) and its fade (250 ms)
constexpr int MIN_SIDE_ROOM = 4;     // At least this much empty room on each side of a label
constexpr int GRAB_SCALE = 2;

}

// Shared with the recording self test (RecordSelfTest.cpp)
namespace QGBA {
namespace ShotTest {

void print(const QString& line) {
	std::printf("%s\n", qPrintable(line));
	std::fflush(stdout);
}

void pump(int ms) {
	QEventLoop loop;
	QTimer::singleShot(ms, &loop, &QEventLoop::quit);
	loop.exec();
}

quint16 readU16(const QByteArray& data, int at) {
	return at + 1 < data.size() ? (quint8(data[at]) << 8) | quint8(data[at + 1]) : 0;
}

// The full name (name ID 4) in the font's "name" table, in English if there is one (e.g. "Hiragino Sans W3").
// Hidden system names such as ".AppleJapaneseFont" do not say which font file draws the text
QString fullName(const QRawFont& font) {
	constexpr quint16 FULL_NAME = 4;
	constexpr quint16 WINDOWS = 3;
	constexpr quint16 ENGLISH_US = 0x409;
	const QByteArray table = font.fontTable("name");
	const int count = readU16(table, 2);
	const int strings = readU16(table, 4);
	QString any;
	for (int i = 0; i < count; ++i) {
		const int record = 6 + i * 12;
		if (readU16(table, record + 6) != FULL_NAME || readU16(table, record) != WINDOWS) {
			continue;
		}
		const int length = readU16(table, record + 8);
		const int offset = strings + readU16(table, record + 10);
		QString name;
		for (int c = 0; c + 1 < length; c += 2) {
			name.append(QChar(readU16(table, offset + c)));
		}
		if (readU16(table, record + 4) == ENGLISH_US) {
			return name;
		}
		any = name;
	}
	return any;
}

// The fonts that really draw the text (the Japanese glyphs come from a fallback font such as Hiragino)
QString drawingFonts(const QString& text, const QFont& font) {
	QTextLayout layout(text, font);
	layout.beginLayout();
	layout.createLine();
	layout.endLayout();
	QStringList families;
	for (const QGlyphRun& run : layout.glyphRuns()) {
		const QString name = fullName(run.rawFont());
		const QString family = run.rawFont().familyName() + (name.isEmpty() ? QString() : " = " + name);
		if (!families.contains(family)) {
			families.append(family);
		}
	}
	return families.join(" + ");
}

// The label fits when its width (measured with the font the button uses, and with the bold font for segments) leaves
// room on both sides, and the style's own size hint is not wider than the button
bool checkLabel(const QString& where, QToolButton* button, int room) {
	const QString text = button->text();
	QFont bold = button->font();
	bold.setWeight(QFont::DemiBold);
	const int textWidth = qMax(QFontMetrics(button->font()).horizontalAdvance(text), QFontMetrics(bold).horizontalAdvance(text));
	const bool fits = textWidth + MIN_SIDE_ROOM * 2 <= room && button->sizeHint().width() <= button->width();
	print(QString("width %1 \"%2\": text=%3 room=%4 button=%5x%6 size-hint=%7 font=%8px [%9] -> %10")
	          .arg(where, text).arg(textWidth).arg(room).arg(button->width()).arg(button->height())
	          .arg(button->sizeHint().width()).arg(button->font().pixelSize())
	          .arg(drawingFonts(text, button->font()), fits ? "ok" : "CUT"));
	return fits;
}

// At 2x, so the text can be read closely (the same fonts as on screen)
void save2x(QWidget* widget, const QString& path) {
	QPixmap pixmap(widget->size() * GRAB_SCALE);
	pixmap.setDevicePixelRatio(GRAB_SCALE);
	pixmap.fill(Qt::transparent);
	widget->render(&pixmap);
	pixmap.save(path);
}

void grabHovered(QWidget* top, QWidget* hovered, const QString& path) {
	hovered->setAttribute(Qt::WA_UnderMouse, true);
	hovered->update();
	QApplication::processEvents();
	save2x(top, path);
	hovered->setAttribute(Qt::WA_UnderMouse, false);
	hovered->update();
}

bool checkSegments(const QString& where, ChoiceSegments* segments) {
	bool ok = true;
	for (QToolButton* segment : segments->segments()) {
		ok = checkLabel(where, segment, segment->width()) && ok;
	}
	return ok;
}

bool checkPills(const QString& where, QWidget* parent) {
	bool ok = true;
	for (const char* name : {"button_Copy", "button_Save", "button_Reveal"}) {
		QToolButton* pill = parent->findChild<QToolButton*>(name);
		if (pill) {
			ok = checkLabel(where, pill, shotPillTextRoom(pill) + MIN_SIDE_ROOM * 2) && ok;
		}
	}
	return ok;
}

}
}

using namespace QGBA::ShotTest;

namespace {

ShotPreview* visiblePreview() {
	for (QWidget* top : QApplication::topLevelWidgets()) {
		ShotPreview* preview = qobject_cast<ShotPreview*>(top);
		if (preview && preview->isVisible()) {
			return preview;
		}
	}
	return nullptr;
}

QStringList savedFiles(const QString& dir) {
	return QDir(dir).entryList({"mGBA_*.png"}, QDir::Files, QDir::Name);
}

ShotThumbnail* newShot(const ShotSelfTestContext& c) {
	c.takeShot();
	pump(SHOW_WAIT_MS);
	return c.shots->thumbnails().value(0);
}

void printPlacement(const ShotSelfTestContext& c) {
	const QRect area = c.shots->area();
	const QScreen* screen = c.window->windowHandle() ? c.window->windowHandle()->screen() : nullptr;
	const QRect available = screen ? screen->availableGeometry() : QRect();
	for (ShotThumbnail* item : c.shots->thumbnails()) {
		const int s = ShotThumbnail::SHADOW;
		const QRect panel = item->geometry().adjusted(s, s, -s, -s);
		print(QString("thumbnail: size=%1x%2 image=%3x%4 top-level=%5 accepts-focus=%6 panel=%7,%8 area=%9,%10 left-gap=%11 bottom-gap=%12")
		          .arg(item->width()).arg(item->height()).arg(item->image().width()).arg(item->image().height())
		          .arg(item->isWindow()).arg(!(item->windowFlags() & Qt::WindowDoesNotAcceptFocus))
		          .arg(panel.x()).arg(panel.y()).arg(area.x()).arg(area.y())
		          .arg(panel.left() - available.left()).arg(available.bottom() - panel.bottom()));
	}
}

// 1x-4x from the segments of the bar: the setting, the copied picture and the saved picture
void checkScales(const ShotSelfTestContext& c, ShotThumbnail* thumb) {
	const QString dir = c.outDir + "/scales";
	for (QToolButton* segment : c.bar->scaleSegments()->segments()) {
		segment->click();
		const int scale = c.bar->shotScale();
		const bool copied = thumb->copyImage();
		const QImage clip = QGuiApplication::clipboard()->image();
		clip.save(QString("%1/copy_%2x.png").arg(c.outDir).arg(scale));
		const QString saved = thumb->saveImageTo(dir);
		const QImage file(saved);
		print(QString("scale %1: chosen=%2 setting=%3 copy=%4 %5x%6 save=%7 %8x%9")
		          .arg(segment->text()).arg(scale).arg(c.scaleSetting()).arg(copied).arg(clip.width()).arg(clip.height())
		          .arg(QFileInfo(saved).fileName()).arg(file.width()).arg(file.height()));
	}
}

void checkPreview(const ShotSelfTestContext& c, ShotThumbnail* thumb) {
	thumb->openPreview();
	pump(150);
	ShotPreview* preview = visiblePreview();
	if (!preview) {
		print("preview: not shown");
		return;
	}
	save2x(preview, c.outDir + "/preview.png");
	const QLabel* caption = preview->findChild<QLabel*>("label_Caption");
	print(QString("preview: %1x%2 caption=\"%3\"").arg(preview->width()).arg(preview->height())
	          .arg(caption ? caption->text().replace('\n', " / ") : QString()));
	print(QString("preview widths: %1").arg(checkSegments("preview-segment", preview->scaleSegments()) && checkPills("preview-pill", preview) ? "all ok" : "SOME CUT"));
	grabHovered(preview, preview->findChild<QToolButton*>("button_Save"), c.outDir + "/preview_hover_save.png");
	// The segments of the preview change the same setting as the bar
	QToolButton* two = preview->scaleSegments()->segments().value(1);
	two->click();
	print(QString("preview scale 2x: bar=%1 setting=%2 caption=\"%3\"").arg(c.bar->shotScale()).arg(c.scaleSetting())
	          .arg(caption ? caption->text().replace('\n', " / ") : QString()));
}

// Copy from the large preview: the preview closes at once, the thumbnail shows the note and then closes
void checkCopyFromPreview(const ShotSelfTestContext& c, ShotThumbnail* thumb) {
	QPointer<ShotThumbnail> watch(thumb);
	QPointer<ShotPreview> preview(visiblePreview());
	QGuiApplication::clipboard()->clear();
	if (!preview) {
		return;
	}
	preview->findChild<QToolButton*>("button_Copy")->click();
	pump(50);
	const QImage clip = QGuiApplication::clipboard()->image();
	print(QString("copy from preview: preview-closed=%1 thumbnail-note=\"%2 / %3\" clipboard=%4x%5")
	          .arg(!preview || !preview->isVisible()).arg(watch ? watch->noteTitle() : QString("-"))
	          .arg(watch ? watch->noteDetail() : QString("-")).arg(clip.width()).arg(clip.height()));
	if (watch) {
		save2x(watch, c.outDir + "/thumbnail_copied.png");
	}
	pump(CLOSE_WAIT_MS);
	print(QString("copy from preview: thumbnail-closed=%1 thumbnails=%2").arg(watch.isNull()).arg(c.shots->thumbnails().size()));
}

// Save from the thumbnail: written to the save folder at once (no dialog), then the thumbnail closes
void checkSaveFromThumbnail(const ShotSelfTestContext& c) {
	const QString dir = shotSaveFolder();
	const QStringList before = savedFiles(dir);
	QPointer<ShotThumbnail> thumb(newShot(c));
	if (!thumb) {
		print("save: no thumbnail");
		return;
	}
	thumb->setHovered(true);
	thumb->findChild<QToolButton*>("button_Save")->click();
	pump(50);
	save2x(thumb, c.outDir + "/thumbnail_saved.png");
	QStringList added = savedFiles(dir);
	for (const QString& old : before) {
		added.removeAll(old);
	}
	const QImage saved(QDir(dir).filePath(added.value(0)));
	print(QString("save from thumbnail: folder=%1 new-files=%2 size=%3x%4 note=\"%5 / %6\" dialogs=%7")
	          .arg(dir, added.join(",")).arg(saved.width()).arg(saved.height()).arg(thumb->noteTitle(), thumb->noteDetail())
	          .arg(QApplication::activeModalWidget() ? 1 : 0));
	pump(CLOSE_WAIT_MS);
	print(QString("save from thumbnail: thumbnail-closed=%1 thumbnails=%2").arg(thumb.isNull()).arg(c.shots->thumbnails().size()));
}

// Save from the large preview: both close
void checkSaveFromPreview(const ShotSelfTestContext& c) {
	const QString dir = shotSaveFolder();
	const int before = savedFiles(dir).size();
	QPointer<ShotThumbnail> thumb(newShot(c));
	if (!thumb) {
		return;
	}
	thumb->openPreview();
	pump(150);
	QPointer<ShotPreview> preview(visiblePreview());
	if (!preview) {
		return;
	}
	preview->findChild<QToolButton*>("button_Save")->click();
	pump(50);
	print(QString("save from preview: preview-closed=%1 new-files=%2 note=\"%3\"").arg(!preview || !preview->isVisible())
	          .arg(savedFiles(dir).size() - before).arg(thumb ? thumb->noteTitle() : QString("-")));
	pump(CLOSE_WAIT_MS);
	print(QString("save from preview: thumbnail-closed=%1 thumbnails=%2").arg(thumb.isNull()).arg(c.shots->thumbnails().size()));
}

void checkUniqueNames(const QString& dir) {
	const QDateTime when = QDateTime::currentDateTime();
	const QString first = uniqueShotPath(dir, 2, when);
	QFile file(first);
	file.open(QIODevice::WriteOnly);
	file.close();
	const QString second = uniqueShotPath(dir, 2, when);
	print(QString("unique names: %1 then %2 -> %3").arg(QFileInfo(first).fileName(), QFileInfo(second).fileName())
	          .arg(first != second ? "different" : "SAME"));
	QFile::remove(first);
}

// A tall picture: the pills go one above the other instead of being cut
void checkNarrowThumbnail(const ShotSelfTestContext& c) {
	QImage tall(90, 160, QImage::Format_RGB32);
	tall.fill(QColor(200, 230, 255));
	ShotThumbnail narrow(tall, QString(), [c]() { return c.bar->shotScale(); }, nullptr);
	narrow.setHovered(true);
	save2x(&narrow, c.outDir + "/thumbnail_narrow_hover.png");
	print(QString("narrow thumbnail: %1").arg(checkPills("narrow-pill", &narrow) ? "all ok" : "SOME CUT"));
}

}

void QGBA::runShotSelfTest(const ShotSelfTestContext& c) {
	pump(SHOW_WAIT_MS);
	printPlacement(c);
	ShotThumbnail* thumb = c.shots->thumbnails().value(0);
	if (!thumb) {
		print("thumbnails=0");
		return;
	}
	QStringList labels;
	for (QToolButton* segment : c.bar->scaleSegments()->segments()) {
		labels.append(segment->text());
	}
	print(QString("scale choices: %1 tooltip=%2 font=%3").arg(labels.join(" | "), c.bar->scaleSegments()->toolTip(),
	          QFontInfo(c.bar->scaleSegments()->segments().first()->font()).family()));
	print(QString("bar widths: %1").arg(checkSegments("bar-segment", c.bar->scaleSegments()) ? "all ok" : "SOME CUT"));
	print(QString("bar: size=%1x%2 minimum=%3 window=%4").arg(c.bar->width()).arg(c.bar->height())
	          .arg(c.bar->minimumSizeHint().width()).arg(c.window->width()));
	checkScales(c, thumb);

	c.bar->setShotScale(3);
	save2x(c.bar, c.outDir + "/bar.png");
	c.window->grab().save(c.outDir + "/window_scale3.png");
	grabHovered(c.bar, c.bar->scaleSegments()->segments().value(1), c.outDir + "/bar_hover_segment.png");
	grabHovered(c.bar, c.bar->findChild<QToolButton*>("button_Screenshot"), c.outDir + "/bar_hover_camera.png");

	thumb->setHovered(false);
	save2x(thumb, c.outDir + "/thumbnail.png");
	thumb->setHovered(true);
	print(QString("hover: buttons visible=%1").arg(thumb->areButtonsVisible()));
	save2x(thumb, c.outDir + "/thumbnail_hover.png");
	grabHovered(thumb, thumb->findChild<QToolButton*>("button_Copy"), c.outDir + "/thumbnail_hover_copy.png");
	print(QString("thumbnail widths: %1").arg(checkPills("thumbnail-pill", thumb) ? "all ok" : "SOME CUT"));
	checkNarrowThumbnail(c);

	checkPreview(c, thumb);
	checkCopyFromPreview(c, thumb);
	checkSaveFromThumbnail(c);
	checkSaveFromPreview(c);
	checkUniqueNames(shotSaveFolder());
	print("drag: dragging out leaves the thumbnail open (not closed by design)");
}
