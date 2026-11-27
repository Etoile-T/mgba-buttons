/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). The shapes follow the SVG icons of porymap-ja (24x24 grid). */
#include "LineIcon.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

using namespace QGBA;

namespace {

QPixmap linePixmap(const QString& name, int size, const QColor& color);

}

QIcon QGBA::lineIcon(const QString& name, int size, const QColor& color) {
	return QIcon(linePixmap(name, size, color));
}

QIcon QGBA::barIcon(const QString& name, int size, const QColor& normal, const QColor& disabled) {
	QIcon icon;
	icon.addPixmap(linePixmap(name, size, normal), QIcon::Normal, QIcon::Off);
	icon.addPixmap(linePixmap(name, size, normal), QIcon::Active, QIcon::Off);
	icon.addPixmap(linePixmap(name, size, Qt::white), QIcon::Normal, QIcon::On);
	icon.addPixmap(linePixmap(name, size, Qt::white), QIcon::Active, QIcon::On);
	icon.addPixmap(linePixmap(name, size, disabled), QIcon::Disabled, QIcon::Off);
	icon.addPixmap(linePixmap(name, size, disabled), QIcon::Disabled, QIcon::On);
	return icon;
}

namespace {

// Drawn on a 24x24 grid with a 1.8 stroke (one stroke width for every icon), at 2x for Retina
QPixmap linePixmap(const QString& name, int size, const QColor& color) {
	const qreal scale = 2;
	QPixmap pixmap(size * scale, size * scale);
	pixmap.fill(Qt::transparent);
	QPainter painter(&pixmap);
	painter.setRenderHint(QPainter::Antialiasing);
	painter.scale(size * scale / 24.0, size * scale / 24.0);
	painter.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	QPainterPath path;
	if (name == "pause") {
		path.moveTo(8, 5); path.lineTo(8, 19);
		path.moveTo(16, 5); path.lineTo(16, 19);
	} else if (name == "play") {
		path.moveTo(7, 5); path.lineTo(19, 12); path.lineTo(7, 19); path.closeSubpath();
	} else if (name == "reset") {
		path.arcMoveTo(4, 4, 16, 16, 60);
		path.arcTo(4, 4, 16, 16, 60, 300);
		path.moveTo(16, 3.5); path.lineTo(16.1, 7.3); path.lineTo(12.3, 7.5);
	} else if (name == "fastforward") {
		path.moveTo(4, 6); path.lineTo(12, 12); path.lineTo(4, 18); path.closeSubpath();
		path.moveTo(12, 6); path.lineTo(20, 12); path.lineTo(12, 18); path.closeSubpath();
	} else if (name == "camera") {
		path.addRoundedRect(3, 7, 18, 12, 2, 2);
		path.moveTo(8, 7); path.lineTo(9.5, 4.5); path.lineTo(14.5, 4.5); path.lineTo(16, 7);
		path.addEllipse(QPointF(12, 13), 3.5, 3.5);
	} else if (name == "volume" || name == "mute") {
		path.moveTo(4, 9); path.lineTo(8, 9); path.lineTo(13, 5); path.lineTo(13, 19); path.lineTo(8, 15); path.lineTo(4, 15); path.closeSubpath();
		if (name == "volume") {
			path.moveTo(16.5, 8.5);
			path.quadTo(19, 12, 16.5, 15.5);
		} else {
			path.moveTo(16, 9); path.lineTo(21, 15);
			path.moveTo(21, 9); path.lineTo(16, 15);
		}
	} else if (name == "copy") {
		path.addRoundedRect(8, 8, 12, 12, 2, 2);
		path.moveTo(16, 8); path.lineTo(16, 5); path.quadTo(16, 4, 15, 4); path.lineTo(5, 4); path.quadTo(4, 4, 4, 5);
		path.lineTo(4, 15); path.quadTo(4, 16, 5, 16); path.lineTo(8, 16);
	} else if (name == "save") {
		path.moveTo(12, 4); path.lineTo(12, 15);
		path.moveTo(7, 10); path.lineTo(12, 15); path.lineTo(17, 10);
		path.moveTo(4, 19); path.lineTo(20, 19);
	} else if (name == "close") {
		path.moveTo(6, 6); path.lineTo(18, 18);
		path.moveTo(18, 6); path.lineTo(6, 18);
	} else if (name == "check") {
		path.moveTo(5, 12.5); path.lineTo(10, 17.5); path.lineTo(19, 7);
	} else if (name == "folder") {
		path.moveTo(3, 7); path.quadTo(3, 5, 5, 5); path.lineTo(9.5, 5); path.lineTo(11.5, 7.5); path.lineTo(19, 7.5);
		path.quadTo(21, 7.5, 21, 9.5); path.lineTo(21, 17); path.quadTo(21, 19, 19, 19); path.lineTo(5, 19);
		path.quadTo(3, 19, 3, 17); path.closeSubpath();
	} else if (name == "record") {
		// A filled dot in the middle (the usual mark for "record"); the color is given (red in the bar)
		painter.setPen(Qt::NoPen);
		painter.setBrush(color);
		painter.drawEllipse(QPointF(12, 12), 6, 6);
	} else if (name == "stop") {
		painter.setPen(Qt::NoPen);
		painter.setBrush(color);
		painter.drawRoundedRect(QRectF(7, 7, 10, 10), 2, 2);
	} else if (name == "drag") {
		painter.setPen(Qt::NoPen);
		painter.setBrush(color);
		for (int y : {6, 12, 18}) {
			for (int x : {9, 15}) {
				painter.drawEllipse(QPointF(x, y), 1.6, 1.6);
			}
		}
	}
	painter.drawPath(path);
	painter.end();
	pixmap.setDevicePixelRatio(scale);
	return pixmap;
}

}
