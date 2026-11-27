/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See ShotThumbnail.h. The large preview is in ShotPreview.cpp. */
#include "ShotThumbnail.h"
#include "LineIcon.h"
#include "ShotPlacement.h"
#include "ShotStyle.h"
#ifdef Q_OS_MAC
#include "PorymapFloat.h"
#endif

#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QDrag>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QPropertyAnimation>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QWindow>

using namespace QGBA;

namespace {

constexpr int PADDING = 6;
constexpr int RADIUS = 12;
constexpr int IMAGE_RADIUS = 7;
const QColor PANEL_COLOR(28, 28, 32, 225);
const QColor PANEL_EDGE(255, 255, 255, 36);
const QColor HOVER_SCRIM(0, 0, 0, 140);  // Under the buttons (the picture can be bright)
const QColor NOTE_SCRIM(0, 0, 0, 175);
const QColor NOTE_DETAIL(255, 255, 255, 215);
constexpr int MAX_THUMB_WIDTH = 240;
constexpr int MAX_THUMB_HEIGHT = 160;
constexpr int STACK_GAP = 4;
constexpr int DEFAULT_IDLE_MS = 6000;
constexpr int FADE_MS = 400;
constexpr int NOTE_MS = 1200;            // How long "コピーしました" etc. stays before closing
constexpr int NOTE_FADE_MS = 250;        // Leaving is quicker than the idle fade
constexpr int NOTE_ICON = 24;
constexpr int NOTE_GAP = 6;
constexpr int BADGE_HEIGHT = 24;         // The length and format of a recording, at the bottom left of the picture
constexpr int BADGE_PAD_X = 8;
constexpr int BADGE_ICON = 12;
constexpr int BADGE_ICON_GAP = 4;
const QColor BADGE_BG(0, 0, 0, 190);    // White text on it: well above 4.5:1 on any picture

int idleMs() {
	bool ok = false;
	int value = qEnvironmentVariableIntValue("MGBA_BUTTONS_THUMB_IDLE_MS", &ok);
	return ok && value > 0 ? value : DEFAULT_IDLE_MS;
}

// Small pictures are enlarged by an integer scale (no blur); big ones are shrunk smoothly
QPixmap thumbnailPixmap(const QImage& image) {
	if (image.isNull()) {
		return QPixmap();
	}
	if (image.width() <= MAX_THUMB_WIDTH && image.height() <= MAX_THUMB_HEIGHT) {
		int scale = 1;
		while (image.width() * (scale + 1) <= MAX_THUMB_WIDTH && image.height() * (scale + 1) <= MAX_THUMB_HEIGHT) {
			++scale;
		}
		return QPixmap::fromImage(image.scaled(image.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation));
	}
	return QPixmap::fromImage(image.scaled(MAX_THUMB_WIDTH, MAX_THUMB_HEIGHT, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

}

int QGBA::clampShotScale(int scale) {
	return qBound(SHOT_SCALE_MIN, scale, SHOT_SCALE_MAX);
}

QImage QGBA::scaledShot(const QImage& image, int scale) {
	scale = clampShotScale(scale);
	if (image.isNull() || scale == 1) {
		return image;
	}
	return image.scaled(image.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

QString QGBA::shotSaveFolder() {
	const QString test = qEnvironmentVariable("MGBA_BUTTONS_SAVE_DIR");
	if (!test.isEmpty()) {
		return test;
	}
	const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
	return desktop.isEmpty() ? QDir::homePath() : desktop;
}

bool QGBA::isDesktopFolder(const QString& dir) {
	return QDir(dir) == QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
}

QString QGBA::uniqueShotPath(const QString& dir, int scale, const QDateTime& when, const QString& extension) {
	QString base = "mGBA_" + when.toString("yyyyMMdd-HHmmss");
	if (clampShotScale(scale) > 1) {
		base += QString("_%1x").arg(clampShotScale(scale));
	}
	const QDir folder(dir);
	QString path = folder.filePath(base + "." + extension);
	for (int n = 2; QFileInfo::exists(path); ++n) {
		path = folder.filePath(QString("%1_%2.%3").arg(base).arg(n).arg(extension));
	}
	return path;
}

QToolButton* QGBA::makeShotPill(QWidget* parent, const QString& icon, const QString& text, const char* name) {
	using namespace ShotStyle;
	QToolButton* pill = new QToolButton(parent);
	pill->setObjectName(QString::fromLatin1(name));
	pill->setText(text);
	pill->setIcon(lineIcon(icon, SMALL_ICON));
	pill->setIconSize(QSize(SMALL_ICON, SMALL_ICON));
	pill->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	pill->setFont(ShotStyle::font(parent->font(), TEXT_PX, QFont::DemiBold));
	pill->setFocusPolicy(Qt::NoFocus);
	pill->setCursor(Qt::PointingHandCursor);
	pill->setAccessibleName(text);
	pill->setStyleSheet(pillStyle(CONTROL_HEIGHT / 2));
	const int width = PILL_PAD_X * 2 + SMALL_ICON + PILL_ICON_GAP + QFontMetrics(pill->font()).horizontalAdvance(text);
	pill->setFixedSize(width, CONTROL_HEIGHT);
	return pill;
}

int QGBA::shotPillTextRoom(const QToolButton* pill) {
	using namespace ShotStyle;
	return pill->width() - PILL_PAD_X * 2 - SMALL_ICON - PILL_ICON_GAP;
}

// ---- Thumbnail ----

// A frameless tool window that never takes the focus, so the game keeps the keys
ShotThumbnail::ShotThumbnail(const QImage& image, const QString& sourcePath, ShotScaleGetter scale, ShotScaleSetter setScale,
                             const ShotRecording& recording)
	: QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus)
	, m_image(image)
	, m_scaled(thumbnailPixmap(image))
	, m_sourcePath(sourcePath)
	, m_recording(recording)
	, m_scale(scale)
	, m_setScale(setScale)
{
	setObjectName("ShotThumbnail");
	setWindowTitle(tr("mGBA Screenshot"));
	setAttribute(Qt::WA_TranslucentBackground);
	setAttribute(Qt::WA_ShowWithoutActivating);
	setAttribute(Qt::WA_MacAlwaysShowToolWindow); // Stay visible while another app is in front
	setAttribute(Qt::WA_DeleteOnClose);
	setFocusPolicy(Qt::NoFocus);
	setCursor(Qt::OpenHandCursor);
	setFixedSize(m_scaled.width() + (SHADOW + PADDING) * 2, m_scaled.height() + (SHADOW + PADDING) * 2);

	if (isRecording()) {
		setWindowTitle(tr("mGBA Recording"));
		setToolTip(QString::fromUtf8("クリックで再生"));
		connect(addPill("folder", QString::fromUtf8("Finder で表示"), "button_Reveal"), &QToolButton::clicked, this, &ShotThumbnail::revealAndClose);
		connect(addPill("copy", QString::fromUtf8("コピー"), "button_Copy"), &QToolButton::clicked, this, &ShotThumbnail::copyAndClose);
	} else {
		connect(addPill("copy", QString::fromUtf8("コピー"), "button_Copy"), &QToolButton::clicked, this, &ShotThumbnail::copyAndClose);
		connect(addPill("save", QString::fromUtf8("保存"), "button_Save"), &QToolButton::clicked, this, &ShotThumbnail::saveAndClose);
	}
	connect(addCornerButton("close", QString::fromUtf8("閉じる"), "button_Close"), &QToolButton::clicked, this, &QWidget::close);
	QToolButton* grip = addCornerButton("drag", QString::fromUtf8("ドラッグしてほかのアプリへ"), "button_Drag");
	grip->setCursor(Qt::OpenHandCursor);
	grip->installEventFilter(this);
	placeButtons();

	m_idleTimer = new QTimer(this);
	m_idleTimer->setSingleShot(true);
	m_idleTimer->setInterval(idleMs());
	connect(m_idleTimer, &QTimer::timeout, this, &ShotThumbnail::dismiss);
	setHovered(false);
}

ShotThumbnail::~ShotThumbnail() {
	if (!m_tempFile.isEmpty()) {
		QFile::remove(m_tempFile);
	}
	if (m_preview) {
		m_preview->close();
	}
	emit dismissed(this);
}

QToolButton* ShotThumbnail::addCornerButton(const QString& icon, const QString& tip, const char* name) {
	using namespace ShotStyle;
	QToolButton* button = new QToolButton(this);
	button->setIcon(lineIcon(icon, SMALL_ICON));
	button->setIconSize(QSize(SMALL_ICON, SMALL_ICON));
	button->setFixedSize(CORNER_BUTTON, CORNER_BUTTON);
	button->setToolTip(tip);
	button->setAccessibleName(tip);
	button->setObjectName(QString::fromLatin1(name));
	button->setFocusPolicy(Qt::NoFocus);
	button->setCursor(Qt::PointingHandCursor);
	button->setStyleSheet(pillStyle(CORNER_BUTTON / 2));
	m_buttons.append(button);
	return button;
}

QToolButton* ShotThumbnail::addPill(const QString& icon, const QString& text, const char* name) {
	QToolButton* pill = makeShotPill(this, icon, text, name);
	m_buttons.append(pill);
	m_pills.append(pill);
	return pill;
}

// Pills side by side in the middle of the picture (one above the other if the picture is too narrow);
// close at the top left corner, the drag grip at the top right corner
void ShotThumbnail::placeButtons() {
	using namespace ShotStyle;
	const QRect picture = pictureRect();
	int rowWidth = -SPACE_S;
	for (QToolButton* pill : m_pills) {
		rowWidth += pill->width() + SPACE_S;
	}
	const bool sideBySide = rowWidth <= picture.width() - SPACE_S * 2;
	const int columnHeight = m_pills.size() * CONTROL_HEIGHT + (m_pills.size() - 1) * SPACE_S;
	int x = picture.center().x() - rowWidth / 2;
	int y = picture.center().y() - (sideBySide ? CONTROL_HEIGHT : columnHeight) / 2;
	for (QToolButton* pill : m_pills) {
		if (sideBySide) {
			pill->move(x, y);
			x += pill->width() + SPACE_S;
		} else {
			pill->move(picture.center().x() - pill->width() / 2, y);
			y += CONTROL_HEIGHT + SPACE_S;
		}
	}
	for (QToolButton* button : m_buttons) {
		if (button->objectName() == QLatin1String("button_Close")) {
			button->move(picture.left() + SPACE_S, picture.top() + SPACE_S);
		} else if (button->objectName() == QLatin1String("button_Drag")) {
			button->move(picture.right() - SPACE_S - CORNER_BUTTON + 1, picture.top() + SPACE_S);
		}
	}
}

QRect ShotThumbnail::panelRect() const {
	return QRect(SHADOW, SHADOW, m_scaled.width() + PADDING * 2, m_scaled.height() + PADDING * 2);
}

QRect ShotThumbnail::pictureRect() const {
	return QRect(SHADOW + PADDING, SHADOW + PADDING, m_scaled.width(), m_scaled.height());
}

bool ShotThumbnail::eventFilter(QObject* watched, QEvent* event) {
	if (watched->objectName() == QLatin1String("button_Drag")) {
		if (event->type() == QEvent::MouseButtonPress) {
			m_pressPos = static_cast<QMouseEvent*>(event)->pos();
			m_pressed = true;
			m_dragged = false;
			return true;
		}
		if (event->type() == QEvent::MouseMove && m_pressed && !m_dragged) {
			if ((static_cast<QMouseEvent*>(event)->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
				m_dragged = true;
				startDrag();
			}
			return true;
		}
		if (event->type() == QEvent::MouseButtonRelease) {
			m_pressed = false;
			return true;
		}
	}
	return QWidget::eventFilter(watched, event);
}

void ShotThumbnail::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	paintPanel(&painter, panelRect());
	QPainterPath clip;
	clip.addRoundedRect(pictureRect(), IMAGE_RADIUS, IMAGE_RADIUS);
	painter.setClipPath(clip);
	painter.drawPixmap(pictureRect().topLeft(), m_scaled);
	if (m_finishing) {
		paintNote(&painter);
		return;
	}
	if (areButtonsVisible()) {
		painter.fillRect(pictureRect(), HOVER_SCRIM);
	}
	if (isRecording()) {
		paintBadge(&painter);
	}
}

// A recording: a play mark, the length and the format, at the bottom left of the picture (always shown)
void ShotThumbnail::paintBadge(QPainter* painter) {
	using namespace ShotStyle;
	const QFont badgeFont = ShotStyle::font(font(), SMALL_TEXT_PX, QFont::DemiBold);
	const int textWidth = QFontMetrics(badgeFont).horizontalAdvance(m_recording.badge);
	const QRect picture = pictureRect();
	const QRect badge(picture.left() + SPACE_S, picture.bottom() - SPACE_S - BADGE_HEIGHT + 1,
	                  BADGE_PAD_X * 2 + BADGE_ICON + BADGE_ICON_GAP + textWidth, BADGE_HEIGHT);
	painter->setRenderHint(QPainter::Antialiasing);
	painter->setPen(Qt::NoPen);
	painter->setBrush(BADGE_BG);
	painter->drawRoundedRect(badge, BADGE_HEIGHT / 2, BADGE_HEIGHT / 2);
	const int iconY = badge.center().y() - BADGE_ICON / 2 + 1;
	painter->drawPixmap(badge.left() + BADGE_PAD_X, iconY, lineIcon("play", BADGE_ICON).pixmap(BADGE_ICON, BADGE_ICON));
	painter->setPen(Qt::white);
	painter->setFont(badgeFont);
	painter->drawText(QRect(badge.left() + BADGE_PAD_X + BADGE_ICON + BADGE_ICON_GAP, badge.top(), textWidth + 1, badge.height()),
	                  Qt::AlignLeft | Qt::AlignVCenter, m_recording.badge);
}

// After Copy or Save: a check mark, the title and one small line, in the middle of the picture (wrapped, never cut)
void ShotThumbnail::paintNote(QPainter* painter) {
	using namespace ShotStyle;
	const QRect area = pictureRect().adjusted(SPACE_S, SPACE_S, -SPACE_S, -SPACE_S);
	painter->fillRect(pictureRect(), NOTE_SCRIM);
	const QFont title = ShotStyle::font(font(), TITLE_PX, QFont::DemiBold);
	const QFont detail = ShotStyle::font(font(), SMALL_TEXT_PX);
	const int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWrapAnywhere;
	const QRect titleBox = QFontMetrics(title).boundingRect(area, flags, m_noteTitle);
	const QRect detailBox = m_noteDetail.isEmpty() ? QRect() : QFontMetrics(detail).boundingRect(area, flags, m_noteDetail);
	const int height = NOTE_ICON + NOTE_GAP + titleBox.height() + (detailBox.isNull() ? 0 : SPACE_XS + detailBox.height());
	int y = area.center().y() - height / 2;
	painter->drawPixmap(area.center().x() - NOTE_ICON / 2, y, lineIcon("check", NOTE_ICON).pixmap(NOTE_ICON, NOTE_ICON));
	y += NOTE_ICON + NOTE_GAP;
	painter->setPen(Qt::white);
	painter->setFont(title);
	painter->drawText(QRect(area.left(), y, area.width(), titleBox.height()), flags, m_noteTitle);
	if (!detailBox.isNull()) {
		y += titleBox.height() + SPACE_XS;
		painter->setPen(NOTE_DETAIL);
		painter->setFont(detail);
		painter->drawText(QRect(area.left(), y, area.width(), detailBox.height()), flags, m_noteDetail);
	}
}

void ShotThumbnail::paintPanel(QPainter* painter, const QRect& panel) {
	painter->setRenderHint(QPainter::Antialiasing);
	painter->setPen(Qt::NoPen);
	for (int i = SHADOW; i > 0; i -= 2) {
		painter->setBrush(QColor(0, 0, 0, 5 + (SHADOW - i) * 2));
		painter->drawRoundedRect(panel.adjusted(-i, -i + 3, i, i + 3), RADIUS + i, RADIUS + i);
	}
	painter->setBrush(PANEL_COLOR);
	painter->setPen(QPen(PANEL_EDGE, 1));
	painter->drawRoundedRect(QRectF(panel).adjusted(0.5, 0.5, -0.5, -0.5), RADIUS, RADIUS);
}

bool ShotThumbnail::areButtonsVisible() const {
	return !m_buttons.isEmpty() && m_buttons.first()->isVisibleTo(const_cast<ShotThumbnail*>(this));
}

void ShotThumbnail::setHovered(bool hovered) {
	if (m_finishing) {
		return; // The note stays until it closes
	}
	for (QToolButton* button : m_buttons) {
		button->setVisible(hovered);
	}
	if (hovered) {
		m_idleTimer->stop();
		if (m_fade) {
			m_fade->stop();
		}
		setWindowOpacity(1.0);
	} else {
		m_idleTimer->start();
	}
	update();
}

void ShotThumbnail::enterEvent(QEvent*) {
	setHovered(true);
}

void ShotThumbnail::leaveEvent(QEvent*) {
	setHovered(false);
}

void ShotThumbnail::mousePressEvent(QMouseEvent* event) {
	if (event->button() != Qt::LeftButton || m_finishing) {
		return;
	}
	m_pressPos = event->pos();
	m_pressed = true;
	m_dragged = false;
}

void ShotThumbnail::mouseMoveEvent(QMouseEvent* event) {
	if (!m_pressed || m_dragged) {
		return;
	}
	if ((event->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
		m_dragged = true;
		startDrag();
	}
}

void ShotThumbnail::mouseReleaseEvent(QMouseEvent* event) {
	if (event->button() == Qt::LeftButton && m_pressed && !m_dragged) {
		openPreview();
	}
	m_pressed = false;
}

QImage ShotThumbnail::outputImage() const {
	return scaledShot(m_image, m_scale ? m_scale() : 1);
}

// Like Copy in Finder: the file itself (Finder, Messages, Slack... paste the video or the GIF)
bool ShotThumbnail::copyRecordingFile() const {
	if (!QFileInfo(m_recording.path).isFile()) {
		return false;
	}
	QMimeData* mime = new QMimeData;
	mime->setUrls({QUrl::fromLocalFile(m_recording.path)});
	QGuiApplication::clipboard()->setMimeData(mime);
	return true;
}

bool ShotThumbnail::copyImage() const {
	const QImage output = outputImage();
	if (output.isNull()) {
		return false;
	}
	QGuiApplication::clipboard()->setImage(output);
	return true;
}

QString ShotThumbnail::saveImageTo(const QString& dir) const {
	const QImage output = outputImage();
	if (output.isNull() || !QDir().mkpath(dir)) {
		return QString();
	}
	const QString path = uniqueShotPath(dir, m_scale ? m_scale() : 1, QDateTime::currentDateTime());
	return output.save(path, "PNG") ? path : QString();
}

void ShotThumbnail::copyAndClose() {
	if (m_finishing) {
		return;
	}
	if (isRecording()) {
		if (!copyRecordingFile()) {
			m_idleTimer->stop();
			QMessageBox::warning(nullptr, QString::fromUtf8("録画をコピー"),
			                     QString::fromUtf8("「%1」が見つかりませんでした。動かしたか消したかもしれません。").arg(m_recording.path));
			return;
		}
		finish(QString::fromUtf8("コピーしました"), QFileInfo(m_recording.path).fileName());
		return;
	}
	if (!copyImage()) {
		return;
	}
	const QSize size = outputImage().size();
	finish(QString::fromUtf8("コピーしました"), QString::fromUtf8("%1×%2").arg(size.width()).arg(size.height()));
}

// Straight to the Desktop (no dialog). If it fails, say why and keep the thumbnail
void ShotThumbnail::saveAndClose() {
	if (m_finishing) {
		return;
	}
	const QString dir = shotSaveFolder();
	const QString path = saveImageTo(dir);
	if (path.isEmpty()) {
		m_idleTimer->stop();
		QMessageBox::warning(nullptr, QString::fromUtf8("スクショを保存"),
		                     QString::fromUtf8("「%1」に保存できませんでした。フォルダに書きこめるか確かめてください。").arg(dir));
		if (!underMouse()) {
			m_idleTimer->start();
		}
		return;
	}
	finish(QString::fromUtf8(isDesktopFolder(dir) ? "デスクトップに保存しました" : "保存しました"), QFileInfo(path).fileName());
}

// A recording: select the file in a Finder window
void ShotThumbnail::revealAndClose() {
	if (m_finishing) {
		return;
	}
	if (!QFileInfo(m_recording.path).isFile() || !QProcess::startDetached("/usr/bin/open", {"-R", m_recording.path})) {
		m_idleTimer->stop();
		QMessageBox::warning(nullptr, QString::fromUtf8("Finder で表示"),
		                     QString::fromUtf8("「%1」を Finder で開けませんでした。").arg(m_recording.path));
		return;
	}
	finish(QString::fromUtf8("Finder で表示しました"), QFileInfo(m_recording.path).fileName());
}

// Show the note, then fade out and close. The large preview (if open) closes at once
void ShotThumbnail::finish(const QString& title, const QString& detail) {
	m_finishing = true;
	m_noteTitle = title;
	m_noteDetail = detail;
	m_idleTimer->stop();
	if (m_fade) {
		m_fade->stop();
		m_fade->deleteLater();
		m_fade = nullptr;
	}
	setWindowOpacity(1.0);
	for (QToolButton* button : m_buttons) {
		button->setVisible(false);
	}
	if (m_preview) {
		m_preview->close();
	}
	update();
	QTimer::singleShot(NOTE_MS, this, [this]() { fadeOut(NOTE_FADE_MS); });
}

// The PNG file for dragging: the screenshot file at 1x, otherwise a temporary file at the chosen scale
QString ShotThumbnail::fileForDrag() {
	const QImage output = outputImage();
	if (output.size() == m_image.size() && !m_sourcePath.isEmpty() && QFileInfo(m_sourcePath).isFile()) {
		return m_sourcePath;
	}
	if (!m_tempFile.isEmpty()) {
		QFile::remove(m_tempFile);
	}
	const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
	m_tempFile = QDir(dir).filePath(QDateTime::currentDateTime().toString("'mgba_shot_'yyyyMMdd_HHmmss_zzz'.png'"));
	if (!output.save(m_tempFile, "PNG")) {
		qWarning("Could not write the screenshot for dragging: %s", qPrintable(m_tempFile));
	}
	return m_tempFile;
}

// Dragging out gives a copy and leaves the thumbnail (it can still be copied or saved)
void ShotThumbnail::startDrag() {
	QMimeData* mime = new QMimeData;
	if (isRecording()) {
		mime->setUrls({QUrl::fromLocalFile(m_recording.path)});
	} else {
		mime->setImageData(outputImage());
		mime->setUrls({QUrl::fromLocalFile(fileForDrag())});
	}
	QDrag* drag = new QDrag(this);
	drag->setMimeData(mime);
	drag->setPixmap(m_scaled.scaled(m_scaled.size() / 2, Qt::KeepAspectRatio, Qt::FastTransformation));
	drag->exec(Qt::CopyAction);
}

// The large preview goes to the middle of the screen that has the mGBA window.
// Its Copy and Save do the same as the thumbnail's (so both close)
// A recording plays in the default app (QuickTime Player, or the browser for a GIF) instead
void ShotThumbnail::openPreview() {
	if (m_finishing) {
		return;
	}
	if (isRecording()) {
		QDesktopServices::openUrl(QUrl::fromLocalFile(m_recording.path));
		return;
	}
	if (!m_preview) {
		m_preview = new ShotPreview(m_scale, m_setScale);
		m_preview->setAttribute(Qt::WA_DeleteOnClose);
		connect(m_preview, &ShotPreview::copyRequested, this, &ShotThumbnail::copyAndClose);
		connect(m_preview, &ShotPreview::saveRequested, this, &ShotThumbnail::saveAndClose);
	}
	m_preview->showImage(m_image, m_sourcePath);
	QWidget* top = window();
	QScreen* screen = top && top->windowHandle() ? top->windowHandle()->screen() : QGuiApplication::primaryScreen();
	if (screen) {
		QRect frame = m_preview->frameGeometry();
		frame.moveCenter(screen->availableGeometry().center());
		m_preview->move(frame.topLeft());
	}
}

void ShotThumbnail::dismiss() {
	fadeOut(FADE_MS);
}

void ShotThumbnail::fadeOut(int ms) {
	if (m_fade) {
		return;
	}
	m_fade = new QPropertyAnimation(this, "windowOpacity", this);
	m_fade->setDuration(ms);
	m_fade->setStartValue(windowOpacity());
	m_fade->setEndValue(0.0);
	connect(m_fade, &QPropertyAnimation::finished, this, [this]() {
		if (m_finishing || windowOpacity() <= 0.01) {
			close();
		}
	});
	connect(m_fade, &QPropertyAnimation::stateChanged, this, [this](QAbstractAnimation::State state) {
		if (state == QAbstractAnimation::Stopped && !m_finishing && windowOpacity() > 0.01) {
			m_fade->deleteLater(); // Stopped by hovering
			m_fade = nullptr;
		}
	});
	m_fade->start();
}

// ---- Stack ----

ShotThumbnailStack::ShotThumbnailStack(QWidget* anchor, ShotScaleGetter scale, ShotScaleSetter setScale)
	: QObject(anchor)
	, m_anchor(anchor)
	, m_scale(scale)
	, m_setScale(setScale)
{
	// Follow changes of the screens (a screen added or removed, the Dock or the menu bar shown or hidden)
	auto watchScreen = [this](QScreen* screen) {
		connect(screen, &QScreen::availableGeometryChanged, this, &ShotThumbnailStack::relayout);
	};
	for (QScreen* screen : QGuiApplication::screens()) {
		watchScreen(screen);
	}
	connect(qApp, &QGuiApplication::screenAdded, this, [this, watchScreen](QScreen* screen) {
		watchScreen(screen);
		relayout();
	});
	connect(qApp, &QGuiApplication::screenRemoved, this, [this]() {
		QTimer::singleShot(0, this, &ShotThumbnailStack::relayout);
	});
}

// The thumbnails are top-level windows, so they are closed with the mGBA window
ShotThumbnailStack::~ShotThumbnailStack() {
	for (const QPointer<ShotThumbnail>& item : m_items) {
		if (item) {
			item->disconnect(this);
			delete item.data();
		}
	}
}

ShotThumbnail* ShotThumbnailStack::add(const QImage& image, const QString& sourcePath, const ShotRecording& recording) {
	if (image.isNull()) {
		return nullptr;
	}
	ShotThumbnail* thumbnail = new ShotThumbnail(image, sourcePath, m_scale, m_setScale, recording);
	connect(thumbnail, &ShotThumbnail::dismissed, this, &ShotThumbnailStack::remove);
	m_items.prepend(thumbnail);
	relayout();
#ifdef Q_OS_MAC
	thumbnail->winId(); // Create the native window first, so it never shows without the settings below
	PorymapFloat::makeOverlay(thumbnail);
#endif
	thumbnail->show();
#ifdef Q_OS_MAC
	PorymapFloat::makeOverlay(thumbnail); // Again: showing may reset the level
#endif
	thumbnail->raise();
	return thumbnail;
}

QList<ShotThumbnail*> ShotThumbnailStack::thumbnails() const {
	QList<ShotThumbnail*> list;
	for (const QPointer<ShotThumbnail>& item : m_items) {
		if (item) {
			list.append(item.data());
		}
	}
	return list;
}

// The bottom left of the screen that has the mGBA window (else the one under the mouse, else the main screen)
QRect ShotThumbnailStack::area() const {
	const QList<QScreen*> screens = QGuiApplication::screens();
	QList<QRect> geometries;
	for (const QScreen* screen : screens) {
		geometries.append(screen->geometry());
	}
	QRect window;
	if (m_anchor && m_anchor->isVisible() && !m_anchor->isMinimized()) {
		window = m_anchor->frameGeometry();
	}
	const QPoint cursor = QCursor::pos();
	const int index = ShotPlacement::chooseScreen(geometries, window, &cursor);
	if (index < 0) {
		return QRect();
	}
	return ShotPlacement::stackArea(screens.at(index)->availableGeometry());
}

void ShotThumbnailStack::remove(ShotThumbnail* thumbnail) {
	m_items.removeAll(thumbnail);
	m_items.removeAll(nullptr);
	relayout();
}

// From the bottom left upward (newest at the bottom). Ones that do not fit are closed, oldest first
void ShotThumbnailStack::relayout() {
	m_items.removeAll(nullptr);
	const QRect area = this->area();
	if (area.isEmpty()) {
		return;
	}
	int bottom = area.bottom() + ShotThumbnail::SHADOW;
	int shown = 0;
	for (int i = 0; i < m_items.size(); ++i) {
		ShotThumbnail* item = m_items.at(i);
		const int top = bottom - item->height() + 1;
		const bool fits = top + ShotThumbnail::SHADOW >= area.top() || shown == 0;
		if (!fits || shown >= MAX_THUMBNAILS) {
			const QList<QPointer<ShotThumbnail>> extra = m_items.mid(i);
			m_items = m_items.mid(0, i);
			for (const QPointer<ShotThumbnail>& old : extra) {
				if (old) {
					old->disconnect(this);
					old->close();
				}
			}
			break;
		}
		item->move(area.left() - ShotThumbnail::SHADOW, top);
		item->raise();
		bottom -= item->height() - ShotThumbnail::SHADOW * 2 + STACK_GAP;
		++shown;
	}
}
