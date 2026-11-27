/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See ButtonBar.h. The icons are drawn with QPainter (LineIcon.cpp)
 * so that no image plugin is needed. */
#include "ButtonBar.h"
#include "LineIcon.h"
#include "ScaleSegments.h"
#include "ShotThumbnail.h"

#include <QApplication>
#include <QEvent>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
#include <QSlider>
#include <QToolBar>
#include <QToolButton>

using namespace QGBA;

namespace {

constexpr int VOLUME_SLIDER_WIDTH = 72;
constexpr int RECORD_PAD_X = 8;       // Room on each side of the record item's icon and time
constexpr const char* ICON_PROPERTY = "barIcon";

QString recordingStyle(const ShotStyle::BarTheme& t) {
	using namespace ShotStyle;
	return QString("QToolButton { background: %1; color: #ffffff; border: none; border-radius: %2px; padding: 0px %3px; }"
	               "QToolButton:hover { background: %4; }"
	               "QToolButton:pressed { background: %5; }")
	    .arg(css(t.record)).arg(INNER_RADIUS).arg(RECORD_PAD_X).arg(css(t.recordHover), css(t.recordPressed));
}

// Busy, not disabled: the label stays easy to read (pressing it does nothing while the file is written)
QString finishingStyle(const ShotStyle::BarTheme& t) {
	using namespace ShotStyle;
	return QString("QToolButton, QToolButton:hover, QToolButton:pressed { background: %1; color: %2; border: none;"
	               " border-radius: %3px; padding: 0px %4px; }")
	    .arg(css(t.busy), css(t.text)).arg(INNER_RADIUS).arg(RECORD_PAD_X);
}

}

bool ButtonBar::systemIsDark() {
	const QString forced = qEnvironmentVariable("MGBA_BUTTONS_THEME");
	if (forced == "dark" || forced == "light") {
		return forced == "dark";
	}
	return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

ButtonBar::ButtonBar(QWidget* parent)
	: QWidget(parent)
	, m_theme(ShotStyle::barTheme(systemIsDark()))
{
	using namespace ShotStyle;
	setObjectName("ButtonBar");
	setAttribute(Qt::WA_StyledBackground);

	m_pause = addItem("pause", tr("Pause / Resume"), "button_Pause");
	m_pause->setCheckable(true);
	m_reset = addItem("reset", tr("Reset the game"), "button_Reset");
	m_fastForward = addItem("fastforward", tr("Fast forward (on/off)"), "button_FastForward");
	m_fastForward->setCheckable(true);
	m_mute = addItem("volume", tr("Mute / unmute the sound"), "button_Mute");
	m_mute->setCheckable(true);
	m_volume = new QSlider(Qt::Horizontal, this);
	m_volume->setObjectName("slider_Volume");
	m_volume->setRange(0, 100);
	m_volume->setFixedWidth(VOLUME_SLIDER_WIDTH);
	m_volume->setFocusPolicy(Qt::NoFocus);
	m_volume->setToolTip(tr("Volume"));
	m_volume->setAccessibleName(tr("Volume"));
	// The scale for Copy, Save and drag of the screenshot thumbnails and for recordings (the screenshot file stays 1x)
	m_shotScale = new ScaleSegments(this);
	m_shotScale->setObjectName("segments_ShotScale");
	m_screenshot = addItem("camera", tr("Take screenshot"), "button_Screenshot");
	m_recordFormat = new ChoiceSegments({{0, "MP4"}, {1, "GIF"}}, QString::fromUtf8("（録画の形式）"), this);
	m_recordFormat->setObjectName("segments_RecordFormat");
	m_recordFormat->setToolTip(QString::fromUtf8("録画の形式。MP4 は音つきの動画、GIF は音なしで 60 秒まで"));
	m_recordFormat->setAccessibleName(QString::fromUtf8("録画の形式"));
	m_record = addItem("record", QString::fromUtf8("録画を始める（デスクトップに保存）"), "button_Record");

	connect(m_pause, &QToolButton::clicked, this, [this](bool checked) {
		setItemIcon(m_pause, checked ? "play" : "pause");
		emit pauseToggled(checked);
	});
	connect(m_reset, &QToolButton::clicked, this, &ButtonBar::resetClicked);
	connect(m_fastForward, &QToolButton::clicked, this, &ButtonBar::fastForwardToggled);
	connect(m_screenshot, &QToolButton::clicked, this, &ButtonBar::screenshotClicked);
	connect(m_mute, &QToolButton::clicked, this, [this](bool checked) {
		setItemIcon(m_mute, checked ? "mute" : "volume");
		emit muteToggled(checked);
	});
	connect(m_volume, &QSlider::valueChanged, this, &ButtonBar::volumeChanged);
	connect(m_shotScale, &ScaleSegments::scaleChanged, this, &ButtonBar::shotScaleChanged);
	connect(m_record, &QToolButton::clicked, this, &ButtonBar::recordClicked);
	connect(m_recordFormat, &ChoiceSegments::choiceChanged, this, &ButtonBar::recordFormatChanged);

	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(SPACE_M, SPACE_S, SPACE_M, SPACE_S);
	layout->setSpacing(GROUP_GAP);
	layout->addWidget(addGroup({m_pause, m_reset, m_fastForward}));
	layout->addWidget(addGroup({m_mute, m_volume}, SLIDER_PAD_X));
	layout->addStretch(1);
	layout->addWidget(addGroup({m_shotScale, divider(), m_screenshot}));
	layout->addWidget(addGroup({m_recordFormat, divider(), m_record}));

	applyTheme(m_theme.dark);
	// The widest the record item gets (recording a long time, or writing the file), so the bar never grows later
	setRecordState(RecordState::RECORDING, qint64(9 * 3600 + 59 * 60 + 59) * 1000);
	m_recordSlotWidth = m_record->width();
	setRecordState(RecordState::FINISHING);
	m_recordSlotWidth = qMax(m_recordSlotWidth, m_record->width());
	setRecordState(RecordState::IDLE);
	setGameActive(false);
}

// An item inside a group: icon only, in the middle (no room kept for text), the same size as every other icon item
QToolButton* ButtonBar::addItem(const QString& icon, const QString& tip, const char* name) {
	using namespace ShotStyle;
	QToolButton* item = new QToolButton(this);
	item->setObjectName(QString::fromLatin1(name));
	item->setToolButtonStyle(Qt::ToolButtonIconOnly);
	item->setIconSize(QSize(BAR_ICON, BAR_ICON));
	item->setFixedSize(ITEM_ICON_WIDTH, ITEM_HEIGHT);
	item->setToolTip(tip);
	item->setAccessibleName(tip);
	item->setFocusPolicy(Qt::NoFocus); // Keys stay with the game window
	item->setCursor(Qt::PointingHandCursor);
	setItemIcon(item, icon);
	return item;
}

// A track with the parts inside it, 2px from its edge and 2px apart
QFrame* ButtonBar::addGroup(const QList<QWidget*>& parts, int padRight) {
	using namespace ShotStyle;
	QFrame* group = new QFrame(this);
	group->setObjectName("barGroup");
	group->setAttribute(Qt::WA_StyledBackground);
	group->setFixedHeight(CONTROL_HEIGHT);
	QHBoxLayout* row = new QHBoxLayout(group);
	const int inset = SEGMENT_INSET + 1; // +1: the edge
	row->setContentsMargins(inset, inset, inset + padRight, inset);
	row->setSpacing(SEGMENT_INSET);
	for (QWidget* part : parts) {
		part->setParent(group);
		row->addWidget(part, 0, Qt::AlignVCenter);
	}
	m_groups.append(group);
	return group;
}

QWidget* ButtonBar::divider() {
	using namespace ShotStyle;
	QFrame* line = new QFrame(this);
	line->setObjectName("barDivider");
	line->setFixedSize(1, DIVIDER_HEIGHT);
	m_dividers.append(line);
	return line;
}

void ButtonBar::setItemIcon(QToolButton* item, const QString& icon) {
	item->setProperty(ICON_PROPERTY, icon);
	const QColor normal = icon == "record" ? m_theme.record : m_theme.text;
	item->setIcon(barIcon(icon, ShotStyle::BAR_ICON, normal, m_theme.disabled));
}

void ButtonBar::applyTheme(bool dark) {
	using namespace ShotStyle;
	m_theme = barTheme(dark);
	QColor top = m_theme.edge;
	top.setAlpha(110);
	setStyleSheet(QString("QGBA--ButtonBar { background: %1; border-top: 1px solid %2; }").arg(css(m_theme.bar), css(top)) +
	              barGroupStyle(m_theme) + barItemStyle(m_theme));
	m_shotScale->setBarTheme(m_theme);
	m_recordFormat->setBarTheme(m_theme);
	for (QToolButton* item : findChildren<QToolButton*>()) {
		const QString icon = item->property(ICON_PROPERTY).toString();
		if (!icon.isEmpty()) {
			setItemIcon(item, icon);
		}
	}
	updateRecordItem();
	updateParentStyle();
}

// The toolbar around the bar has the same color, so no strip of another color shows
void ButtonBar::updateParentStyle() {
	QToolBar* toolbar = qobject_cast<QToolBar*>(parentWidget());
	if (toolbar) {
		toolbar->setStyleSheet(QString("QToolBar { background: %1; border: none; padding: 0px; spacing: 0px; }").arg(ShotStyle::css(m_theme.bar)));
	}
}

// Follow macOS when it switches between light and dark
void ButtonBar::changeEvent(QEvent* event) {
	if (event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::ThemeChange) {
		const bool dark = systemIsDark();
		if (dark != m_theme.dark) {
			applyTheme(dark);
		}
	}
	QWidget::changeEvent(event);
}

bool ButtonBar::event(QEvent* event) {
	if (event->type() == QEvent::ParentChange) {
		updateParentStyle();
	}
	return QWidget::event(event);
}

void ButtonBar::setGameActive(bool active) {
	m_pause->setEnabled(active);
	m_reset->setEnabled(active);
	m_fastForward->setEnabled(active);
	m_screenshot->setEnabled(active);
	m_gameActive = active;
	updateRecordItem();
	if (!active) {
		setPaused(false);
		setFastForward(false);
	}
}

void ButtonBar::setPaused(bool paused) {
	m_pause->setChecked(paused);
	setItemIcon(m_pause, paused ? "play" : "pause");
}

void ButtonBar::setFastForward(bool on) {
	QSignalBlocker blocker(m_fastForward);
	m_fastForward->setChecked(on);
}

void ButtonBar::setShotScale(int scale) {
	m_shotScale->setScale(scale);
}

int ButtonBar::shotScale() const {
	return m_shotScale->scale();
}

void ButtonBar::setMuted(bool muted) {
	m_mute->setChecked(muted);
	setItemIcon(m_mute, muted ? "mute" : "volume");
}

void ButtonBar::setVolume(int percent) {
	QSignalBlocker blocker(m_volume);
	m_volume->setValue(percent);
}

QString ButtonBar::elapsedText(qint64 ms) {
	const qint64 seconds = qMax<qint64>(0, ms) / 1000;
	if (seconds >= 3600) {
		return QString("%1:%2:%3").arg(seconds / 3600).arg(seconds / 60 % 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
	}
	return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
}

void ButtonBar::setRecordState(RecordState state, qint64 elapsedMs) {
	m_recordState = state;
	m_recordElapsed = elapsedMs;
	updateRecordItem();
}

// Idle: the red dot alone, in the middle (like every icon item). Recording: the red fill, a stop mark and the time
// (as wide as "00:00", so it does not jump every second). Finishing: a neutral fill and "書き出し中…".
// The format cannot be changed while recording or finishing
void ButtonBar::updateRecordItem() {
	using namespace ShotStyle;
	const QFont label = ShotStyle::font(font(), TEXT_PX, QFont::DemiBold);
	const QFontMetrics metrics(label);
	// As wide as the label needs: measured with the font, and never less than the style's own size hint
	auto widthFor = [this, &metrics](const QString& text) {
		const QString shown = m_record->text();
		m_record->setText(text);
		m_record->setMinimumWidth(0);
		m_record->setMaximumWidth(QWIDGETSIZE_MAX);
		const int hint = m_record->sizeHint().width();
		m_record->setText(shown);
		return qMax(hint, RECORD_PAD_X * 2 + BAR_ICON + SPACE_XS + metrics.horizontalAdvance(text) + 2);
	};
	m_recordFormat->setEnabled(m_recordState == RecordState::IDLE);
	switch (m_recordState) {
	case RecordState::IDLE:
		m_record->setStyleSheet(QString());
		m_record->setText(QString());
		m_record->setToolButtonStyle(Qt::ToolButtonIconOnly);
		setItemIcon(m_record, "record");
		m_record->setFixedSize(ITEM_ICON_WIDTH, ITEM_HEIGHT);
		m_record->setEnabled(m_gameActive);
		m_record->setCursor(Qt::PointingHandCursor);
		m_record->setToolTip(QString::fromUtf8("録画を始める（デスクトップに保存）"));
		break;
	case RecordState::RECORDING: {
		const QString text = elapsedText(m_recordElapsed);
		m_record->setStyleSheet(recordingStyle(m_theme));
		m_record->setFont(label);
		m_record->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		m_record->setProperty(ICON_PROPERTY, QVariant());
		m_record->setIcon(lineIcon("stop", BAR_ICON, Qt::white));
		m_record->setFixedSize(qMax(widthFor("00:00"), widthFor(text)), ITEM_HEIGHT);
		m_record->setText(text);
		m_record->setEnabled(true);
		m_record->setCursor(Qt::PointingHandCursor);
		m_record->setToolTip(QString::fromUtf8("録画を止める（いま %1）").arg(text));
		break;
	}
	case RecordState::FINISHING: {
		const QString text = QString::fromUtf8("書き出し中…");
		m_record->setStyleSheet(finishingStyle(m_theme));
		m_record->setFont(label);
		m_record->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		m_record->setProperty(ICON_PROPERTY, QVariant());
		m_record->setIcon(lineIcon("save", BAR_ICON, m_theme.text));
		m_record->setFixedSize(widthFor(text), ITEM_HEIGHT);
		m_record->setText(text);
		m_record->setEnabled(true); // Readable; Window ignores the press while the file is written
		m_record->setCursor(Qt::BusyCursor);
		m_record->setToolTip(QString::fromUtf8("録画をファイルに書いています"));
		break;
	}
	}
	m_record->setAccessibleName(m_record->toolTip());
	updateMinimumWidth();
}

// The bar is never squeezed (the buttons would overlap): the window cannot be narrower than all the groups, with room
// for the widest record item ("書き出し中…"), so the window does not change its size while recording
void ButtonBar::updateMinimumWidth() {
	if (!layout()) {
		return;
	}
	// Lay the groups and the bar out at once (the record item changes its width), so nothing overlaps for a moment
	for (QFrame* group : m_groups) {
		group->layout()->invalidate();
		group->layout()->activate();
	}
	layout()->invalidate();
	layout()->activate();
	const int recordRoom = qMax(m_record->width(), m_recordSlotWidth);
	setMinimumWidth(layout()->minimumSize().width() - m_record->width() + recordRoom);
}

void ButtonBar::setRecordFormat(int format) {
	m_recordFormat->setChoice(format == 1 ? 1 : 0);
}

int ButtonBar::recordFormat() const {
	return m_recordFormat->choice();
}
