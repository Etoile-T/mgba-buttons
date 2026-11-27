/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): where the screenshot thumbnails go (pure functions, also used by tests).
 *   - The screen: the one that has most of the mGBA window, else the one under the mouse, else the main screen (index 0).
 *   - The area: that screen's available geometry (macOS: visibleFrame, without the menu bar and the Dock), MARGIN inside.
 *     Thumbnails are stacked upward from its bottom left corner. */
#pragma once

#include <QList>
#include <QPoint>
#include <QRect>

namespace QGBA {
namespace ShotPlacement {

constexpr int MARGIN = 16;

// screens: the geometry of each screen (index 0 is the main screen). Returns -1 if there are no screens
inline int chooseScreen(const QList<QRect>& screens, const QRect& window, const QPoint* cursor) {
	if (screens.isEmpty()) {
		return -1;
	}
	int best = -1;
	long long bestArea = 0;
	for (int i = 0; i < screens.size(); ++i) {
		const QRect common = screens.at(i).intersected(window);
		const long long area = common.isEmpty() ? 0 : static_cast<long long>(common.width()) * common.height();
		if (area > bestArea) {
			bestArea = area;
			best = i;
		}
	}
	if (best >= 0) {
		return best;
	}
	if (cursor) {
		for (int i = 0; i < screens.size(); ++i) {
			if (screens.at(i).contains(*cursor)) {
				return i;
			}
		}
	}
	return 0;
}

inline QRect stackArea(const QRect& available, int margin = MARGIN) {
	return available.isEmpty() ? QRect() : available.adjusted(margin, margin, -margin, -margin);
}

}
}
