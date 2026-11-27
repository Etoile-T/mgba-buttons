/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): white line icons drawn with QPainter
 * (so that no image plugin is needed). */
#pragma once

#include <QColor>
#include <QIcon>
#include <QString>

namespace QGBA {

// name: pause, play, reset, fastforward, camera, volume, mute, copy, save, drag, close, check, folder, record, stop
QIcon lineIcon(const QString& name, int size, const QColor& color = Qt::white);
// One icon for a bar item: normal (color), on / chosen (white, on the accent), disabled (faint)
QIcon barIcon(const QString& name, int size, const QColor& normal, const QColor& disabled);

}
