/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): show screenshots (PNG) and recordings (MP4) in CleanShot X's own
 * Quick Access Overlay, through its official URL scheme API (https://cleanshot.com/docs-api):
 *   cleanshot://add-quick-access-overlay?filepath=<absolute path, URL-encoded>   (PNG/JPEG/MP4, CleanShot 3.8.1 or later)
 * Only on macOS. When CleanShot X is not installed, is older than 3.8.1 or cannot be opened, the caller shows its own
 * thumbnail instead (ShotThumbnail.cpp).
 * For tests: MGBA_BUTTONS_CLEANSHOT=off (act as if it is not installed), MGBA_BUTTONS_CLEANSHOT_LOG=<file> (act as if
 * it is installed, and append the URL to the file instead of opening it). */
#pragma once

#include <QString>

namespace QGBA {
namespace CleanShot {

bool isAvailable(QString* version = nullptr);
QString quickAccessUrl(const QString& path);
// Opens the file in the Quick Access Overlay without taking the focus from mGBA. False if it could not
bool openInQuickAccess(const QString& path);

}
}
