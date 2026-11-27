/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See ScaleSegments.h. */
#include "ScaleSegments.h"
#include "ShotStyle.h"
#include "ShotThumbnail.h"

#include <QButtonGroup>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QToolButton>

using namespace QGBA;

namespace {

QString segmentsStyle() {
	using namespace ShotStyle;
	return QString("QGBA--ChoiceSegments { background: %1; border: 1px solid %2; border-radius: %3px; }"
	               "QGBA--ChoiceSegments QToolButton { background: transparent; color: %4; border: none;"
	               " border-radius: %5px; padding: 0px; }"
	               "QGBA--ChoiceSegments QToolButton:hover { background: %6; color: %7; }"
	               "QGBA--ChoiceSegments QToolButton:pressed { background: %8; }"
	               "QGBA--ChoiceSegments QToolButton:checked { background: %9; color: #ffffff; }"
	               "QGBA--ChoiceSegments QToolButton:checked:hover { background: %10; }"
	               "QGBA--ChoiceSegments QToolButton:disabled { color: %4; }")
	    .arg(SURFACE, BORDER_STRONG).arg(RADIUS).arg(TEXT_MUTED).arg(INNER_RADIUS)
	    .arg(SURFACE_HOVER, TEXT, SURFACE_PRESSED, ACCENT, ACCENT_HOVER);
}

QList<QPair<int, QString>> scaleItems() {
	QList<QPair<int, QString>> items;
	for (int scale = SHOT_SCALE_MIN; scale <= SHOT_SCALE_MAX; ++scale) {
		items.append({scale, ScaleSegments::label(scale)});
	}
	return items;
}

}

ChoiceSegments::ChoiceSegments(const QList<QPair<int, QString>>& items, const QString& accessibleSuffix, QWidget* parent)
	: QFrame(parent)
	, m_group(new QButtonGroup(this))
	, m_first(items.isEmpty() ? 0 : items.first().first)
{
	using namespace ShotStyle;
	setAttribute(Qt::WA_StyledBackground);
	setStyleSheet(segmentsStyle());
	m_group->setExclusive(true);

	QHBoxLayout* row = new QHBoxLayout(this);
	row->setContentsMargins(SEGMENT_INSET + 1, SEGMENT_INSET + 1, SEGMENT_INSET + 1, SEGMENT_INSET + 1); // +1: the border
	row->setSpacing(SEGMENT_INSET);
	const int segmentHeight = CONTROL_HEIGHT - (SEGMENT_INSET + 1) * 2;
	// The width is measured with the bold font (the chosen one), so nothing moves when the choice changes
	const QFontMetrics bold(ShotStyle::font(font(), TEXT_PX, QFont::DemiBold));
	for (const auto& item : items) {
		QToolButton* segment = new QToolButton(this);
		segment->setObjectName(QString("segment_%1").arg(item.first));
		segment->setText(item.second);
		segment->setToolButtonStyle(Qt::ToolButtonTextOnly);
		segment->setCheckable(true);
		segment->setFocusPolicy(Qt::NoFocus); // Keys stay with the game window
		segment->setCursor(Qt::PointingHandCursor);
		segment->setAccessibleName(item.second + accessibleSuffix);
		segment->setFixedSize(qMax(SEGMENT_MIN_WIDTH, bold.horizontalAdvance(item.second) + SEGMENT_PAD_X * 2), segmentHeight);
		m_group->addButton(segment, item.first);
		m_segments.append(segment);
		row->addWidget(segment);
		updateSegment(segment);
		connect(segment, &QToolButton::toggled, this, [this, segment]() { updateSegment(segment); });
	}
	connect(m_group, static_cast<void (QButtonGroup::*)(int)>(&QButtonGroup::buttonClicked), this, &ChoiceSegments::choiceChanged);
	setFixedHeight(CONTROL_HEIGHT);
	setChoice(m_first);
}

void ChoiceSegments::setBarTheme(const ShotStyle::BarTheme& theme) {
	using namespace ShotStyle;
	setStyleSheet(QString("QGBA--ChoiceSegments { background: transparent; border: none; }") + barItemStyle(theme));
	layout()->setContentsMargins(0, 0, 0, 0);
	for (QToolButton* segment : m_segments) {
		segment->setFixedHeight(ITEM_HEIGHT);
	}
	setFixedHeight(ITEM_HEIGHT);
}

void ChoiceSegments::updateSegment(QToolButton* segment) {
	segment->setFont(ShotStyle::font(font(), ShotStyle::TEXT_PX, segment->isChecked() ? QFont::DemiBold : QFont::Normal));
}

void ChoiceSegments::setChoice(int id) {
	QAbstractButton* button = m_group->button(id);
	if (button) {
		button->setChecked(true);
	}
}

int ChoiceSegments::choice() const {
	const int id = m_group->checkedId();
	return id < 0 ? m_first : id;
}

QString ScaleSegments::label(int scale) {
	return QString::fromUtf8("%1倍").arg(scale);
}

ScaleSegments::ScaleSegments(QWidget* parent)
	: ChoiceSegments(scaleItems(), QString::fromUtf8("（コピー・保存・録画の大きさ）"), parent)
{
	setObjectName("scaleSegments");
	setToolTip(QString::fromUtf8("コピー・保存するスクショと録画の大きさ（元の絵の何倍か）"));
	setAccessibleName(QString::fromUtf8("コピー・保存するスクショと録画の大きさ"));
	for (QToolButton* segment : segments()) {
		segment->setObjectName(segment->objectName() + "x"); // segment_1x ... segment_4x
	}
	connect(this, &ChoiceSegments::choiceChanged, this, [this](int scale) { emit scaleChanged(clampShotScale(scale)); });
}

void ScaleSegments::setScale(int scale) {
	setChoice(clampShotScale(scale));
}

int ScaleSegments::scale() const {
	return clampShotScale(choice());
}
