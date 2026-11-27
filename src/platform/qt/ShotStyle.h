/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): the colors and sizes shared by the bar of buttons,
 * the scale segments and the screenshot thumbnails (one place, so they look the same everywhere).
 *   - Sizes are on a 4px grid. Buttons are at least 28px (pointer targets), with 8px between them.
 *   - Text is 13px (12px for small notes). White text on the dark surfaces is well above 4.5:1, the muted labels 7.8:1,
 *     and the edge of the segment track 3.4:1 (a control boundary).
 *   - The chosen state uses the accent fill and a heavier weight (not the color alone). */
#pragma once

#include <QColor>
#include <QFont>
#include <QString>

namespace QGBA {
namespace ShotStyle {

// Spacing (4px grid)
constexpr int SPACE_XS = 4;
constexpr int SPACE_S = 8;
constexpr int SPACE_M = 12;

// Controls
constexpr int CONTROL_HEIGHT = 32;     // Buttons in the bar, pills, segment tracks
constexpr int CORNER_BUTTON = 28;      // Round buttons at the corners of a thumbnail
constexpr int BAR_ICON = 18;
constexpr int SMALL_ICON = 16;
constexpr int RADIUS = 8;
constexpr int INNER_RADIUS = 6;
constexpr int SEGMENT_INSET = 2;       // Between the track and the chosen segment
constexpr int SEGMENT_PAD_X = 10;      // Room on each side of a segment's label
constexpr int SEGMENT_MIN_WIDTH = 36;
constexpr int PILL_PAD_X = 14;
constexpr int PILL_ICON_GAP = 6;

// Text
constexpr int TEXT_PX = 13;
constexpr int SMALL_TEXT_PX = 12;
constexpr int TITLE_PX = 14;

// Colors (on the dark bar #1e1f22 and the dark panel)
constexpr const char* BAR_BG = "#1e1f22";
constexpr const char* SURFACE = "rgba(255,255,255,20)";
constexpr const char* SURFACE_HOVER = "rgba(255,255,255,44)";
constexpr const char* SURFACE_PRESSED = "rgba(255,255,255,66)";
constexpr const char* SURFACE_DISABLED = "rgba(255,255,255,8)";
constexpr const char* BORDER = "rgba(255,255,255,40)";
constexpr const char* BORDER_STRONG = "rgba(255,255,255,96)"; // The segment track on the bar: 3.4:1
constexpr const char* ACCENT = "#2563eb";        // White text on it: 5.2:1
constexpr const char* ACCENT_HOVER = "#3570ee";
constexpr const char* TEXT = "#f2f3f5";
constexpr const char* TEXT_MUTED = "#c4c8ce";    // On the bar: 10:1
constexpr const char* PILL_BG = "rgba(24,24,28,235)";
constexpr const char* PILL_HOVER = "rgba(70,72,80,245)";
constexpr const char* PILL_PRESSED = "rgba(100,103,112,250)";

// ---- The bar of buttons under the game (light and dark, following macOS) ----
// One rule for every control (from the ui-ux-pro-max checks: one icon size and stroke, the chosen state not by color
// alone, clear disabled states, 4.5:1 text and 3:1 control edges in both themes):
//   - Controls sit in groups: a track (32px high, 8px corners, 1px edge) with the items inside it, 2px from the edge.
//   - Items are 26px high with 6px corners. Icon items are 30px wide, the 18px icon in the middle (icon only, no room
//     for text). Text items are as wide as the bold text plus 10px on each side.
//   - Groups are 12px apart; a thin divider separates the parts of one group (the scale and the camera, for example).
//   - Chosen / on: the accent fill with white icon and bold text. Recording: the red fill with white. Busy: a neutral
//     fill. Disabled: a faint icon and text, no hover.
constexpr int GROUP_GAP = 12;
constexpr int ITEM_HEIGHT = CONTROL_HEIGHT - (SEGMENT_INSET + 1) * 2; // 26
constexpr int ITEM_ICON_WIDTH = 30;
constexpr int DIVIDER_HEIGHT = 16;
constexpr int SLIDER_PAD_X = 8;

struct BarTheme {
	bool dark;
	QColor bar;          // Behind the groups
	QColor track;        // Inside a group
	QColor edge;         // The group's edge and the dividers (3:1 against the bar)
	QColor text;         // Icons and labels (4.5:1 and more on the track)
	QColor textMuted;    // Labels of choices that are not chosen
	QColor hover;
	QColor pressed;
	QColor disabled;     // Icons and labels that cannot be used
	QColor accent;       // Chosen / on (white on it: 5.2:1)
	QColor accentHover;
	QColor record;       // The record dot, and the fill while recording (white on it: 4.8:1)
	QColor recordHover;
	QColor recordPressed;
	QColor busy;         // "書き出し中…"
};

inline BarTheme barTheme(bool dark) {
	if (dark) {
		return {true, QColor("#1e1f22"), QColor("#2b2d31"), QColor("#6b6f78"), QColor("#f2f3f5"), QColor("#c4c8ce"),
		        QColor(255, 255, 255, 26), QColor(255, 255, 255, 46), QColor("#7d8189"), QColor("#2563eb"), QColor("#3570ee"),
		        QColor("#ef4444"), QColor("#dc2626"), QColor("#b91c1c"), QColor("#3a3c42")};
	}
	return {false, QColor("#ececee"), QColor("#ffffff"), QColor("#76797f"), QColor("#1d1d1f"), QColor("#4b4f57"),
	        QColor(0, 0, 0, 16), QColor(0, 0, 0, 31), QColor("#a6a9b0"), QColor("#2563eb"), QColor("#1d4ed8"),
	        QColor("#dc2626"), QColor("#c81e1e"), QColor("#991b1b"), QColor("#e3e4e8")};
}

inline QString css(const QColor& color) {
	return QString("rgba(%1,%2,%3,%4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(color.alpha());
}

// Items inside a group (icon buttons and the choices): see the rule above
inline QString barItemStyle(const BarTheme& t) {
	return QString("QToolButton { background: transparent; color: %1; border: none; border-radius: %2px; padding: 0px; }"
	               "QToolButton:hover { background: %3; color: %4; }"
	               "QToolButton:pressed { background: %5; }"
	               "QToolButton:checked { background: %6; color: #ffffff; }"
	               "QToolButton:checked:hover { background: %7; }"
	               "QToolButton:disabled { background: transparent; color: %8; }"
	               "QToolButton:checked:disabled { background: %9; color: rgba(255,255,255,220); }")
	    .arg(css(t.textMuted)).arg(INNER_RADIUS).arg(css(t.hover), css(t.text), css(t.pressed), css(t.accent), css(t.accentHover), css(t.disabled))
	    .arg(css(QColor(t.accent.red(), t.accent.green(), t.accent.blue(), 110))); // Still shows which one is chosen
}

inline QString barGroupStyle(const BarTheme& t) {
	return QString("QFrame#barGroup { background: %1; border: 1px solid %2; border-radius: %3px; }"
	               "QFrame#barDivider { background: %2; border: none; }")
	    .arg(css(t.track), css(t.edge)).arg(RADIUS);
}

inline QFont font(const QFont& base, int pixelSize, QFont::Weight weight = QFont::Normal) {
	QFont font = base;
	font.setPixelSize(pixelSize);
	font.setWeight(weight);
	return font;
}

// Round or pill buttons on the dark panel of a thumbnail or the large preview
inline QString pillStyle(int radius) {
	return QString("QToolButton { background: %1; color: %2; border: 1px solid %3; border-radius: %4px; padding: 0px; }"
	               "QToolButton:hover { background: %5; border-color: %6; }"
	               "QToolButton:pressed { background: %7; }")
	    .arg(PILL_BG, TEXT, BORDER).arg(radius).arg(PILL_HOVER, BORDER_STRONG, PILL_PRESSED);
}

}
}
