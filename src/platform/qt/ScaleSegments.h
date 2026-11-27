/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): choices shown as segments in one track.
 *   - ChoiceSegments: the general one (also the recording format "MP4 GIF").
 *   - ScaleSegments: the scale for copying and saving screenshots and for recordings ("1倍 2倍 3倍 4倍").
 * All the choices are visible at once and no native pop-up menu is used, so the labels are never cut. Each segment is
 * as wide as its label (measured with the bold font) plus room on both sides. The chosen one has the accent fill and
 * bold text (not the color alone). */
#pragma once

#include <QFrame>
#include <QList>
#include <QPair>

#include "ShotStyle.h"

class QButtonGroup;
class QToolButton;

namespace QGBA {

class ChoiceSegments : public QFrame {
Q_OBJECT

public:
	// items: (id, label). accessibleSuffix is added to each label for screen readers, e.g. "（録画の形式）"
	ChoiceSegments(const QList<QPair<int, QString>>& items, const QString& accessibleSuffix, QWidget* parent = nullptr);

	// In the bar of buttons: no track of its own (the group around it has one), the bar's item style and colors
	void setBarTheme(const ShotStyle::BarTheme& theme);

	void setChoice(int id); // Does not emit choiceChanged
	int choice() const;
	QList<QToolButton*> segments() const { return m_segments; }

signals:
	void choiceChanged(int id);

private:
	void updateSegment(QToolButton* segment);

	QButtonGroup* m_group;
	QList<QToolButton*> m_segments;
	int m_first;
};

class ScaleSegments : public ChoiceSegments {
Q_OBJECT

public:
	ScaleSegments(QWidget* parent = nullptr);

	void setScale(int scale); // Does not emit scaleChanged
	int scale() const;
	static QString label(int scale);

signals:
	void scaleChanged(int scale);
};

}
