/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): the self test of the scale segments and the screenshot thumbnails
 * (only with MGBA_BUTTONS_SELFTEST; see Window::runSelfTest). It writes pictures and prints what it checked. */
#pragma once

#include <QString>
#include <functional>

class QToolButton;
class QWidget;

namespace QGBA {

class ButtonBar;
class ChoiceSegments;
class ShotThumbnailStack;

// Helpers shared by the self tests
namespace ShotTest {
void print(const QString& line);
void pump(int ms);                                               // Runs the event loop for ms
bool checkLabel(const QString& where, QToolButton* button, int room); // Prints the widths; false when the text is cut
bool checkSegments(const QString& where, ChoiceSegments* segments);
bool checkPills(const QString& where, QWidget* parent);           // The labelled pills of a thumbnail
void save2x(QWidget* widget, const QString& path);
void grabHovered(QWidget* top, QWidget* hovered, const QString& path);
}

struct ShotSelfTestContext {
	QWidget* window;
	ButtonBar* bar;
	ShotThumbnailStack* shots;
	std::function<void()> takeShot;        // Presses the screenshot button
	std::function<QString()> scaleSetting; // porymapShotScale in qt.ini
	QString outDir;
};

// Runs every step in order (with short waits) and returns when done
void runShotSelfTest(const ShotSelfTestContext& context);

}
