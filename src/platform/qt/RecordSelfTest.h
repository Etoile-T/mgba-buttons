/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): the self test of the record button (only with
 * MGBA_BUTTONS_RECORD_TEST=<folder>; see Window::runRecordSelfTest). It records an MP4 and a GIF with the buttons,
 * writes pictures of the bar and the thumbnails, and prints what it checked.
 *   MGBA_BUTTONS_RECORD_MS: how long each recording runs (wall clock, default 3000).
 *   MGBA_BUTTONS_SAVE_DIR: where the recordings go (otherwise the Desktop). */
#pragma once

#include <QString>
#include <functional>

class QWidget;

namespace QGBA {

class ButtonBar;
class ScreenRecorder;
class ShotThumbnailStack;

struct RecordSelfTestContext {
	QWidget* window;
	ButtonBar* bar;
	ShotThumbnailStack* shots;
	ScreenRecorder* recorder;
	QString outDir;
};

// Runs every step in order (with waits), then calls done
void runRecordSelfTest(const RecordSelfTestContext& context, std::function<void()> done);

}
