/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): the large preview of a screenshot thumbnail (see ShotThumbnail.h).
 *   - The picture at the largest integer scale (1-4) that fits in half of the screen (pixels stay sharp).
 *   - Under it: the file name and the size Copy and Save give, then a row with the scale segments (the same setting
 *     as the bar of buttons), "コピー", "保存" and a close button.
 *   - Copy and Save are done by the thumbnail (so the note shows there and both close). Esc closes,
 *     Cmd+C copies, Cmd+S saves. The panel can be dragged. */
#include "ShotThumbnail.h"
#include "LineIcon.h"
#include "ScaleSegments.h"
#include "ShotStyle.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QToolButton>
#include <QVBoxLayout>

using namespace QGBA;

namespace {

constexpr int PREVIEW_MAX_SCALE = 4;
constexpr int PREVIEW_INNER = 12;

}

ShotPreview::ShotPreview(ShotScaleGetter scale, ShotScaleSetter setScale, QWidget* parent)
	: QDialog(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
	, m_scale(scale)
	, m_setScale(setScale)
{
	using namespace ShotStyle;
	setObjectName("ShotPreview");
	setWindowTitle(tr("mGBA Screenshot"));
	setModal(false);
	setAttribute(Qt::WA_TranslucentBackground);
	const int margin = ShotThumbnail::SHADOW + PREVIEW_INNER;
	QVBoxLayout* layout = new QVBoxLayout(this);
	layout->setContentsMargins(margin, margin, margin, margin);
	layout->setSpacing(SPACE_M);
	layout->setSizeConstraint(QLayout::SetFixedSize);

	m_picture = new QLabel(this);
	m_picture->setAlignment(Qt::AlignCenter);
	m_caption = new QLabel(this);
	m_caption->setObjectName("label_Caption");
	m_caption->setWordWrap(true);
	m_caption->setFont(ShotStyle::font(font(), SMALL_TEXT_PX));
	m_caption->setStyleSheet(QString("color: %1;").arg(TEXT_MUTED));

	m_segments = new ScaleSegments(this);
	m_segments->setObjectName("segments_ShotScale");
	m_segments->setScale(m_scale ? m_scale() : SHOT_SCALE_MIN);
	connect(m_segments, &ScaleSegments::scaleChanged, this, [this](int scale) {
		if (m_setScale) {
			m_setScale(scale);
		}
		updateCaption();
	});

	QToolButton* copy = makeShotPill(this, "copy", QString::fromUtf8("コピー"), "button_Copy");
	QToolButton* save = makeShotPill(this, "save", QString::fromUtf8("保存"), "button_Save");
	QToolButton* close = new QToolButton(this);
	close->setObjectName("button_Close");
	close->setIcon(lineIcon("close", SMALL_ICON));
	close->setIconSize(QSize(SMALL_ICON, SMALL_ICON));
	close->setFixedSize(CONTROL_HEIGHT, CONTROL_HEIGHT);
	close->setToolTip(QString::fromUtf8("閉じる（Esc）"));
	close->setAccessibleName(QString::fromUtf8("閉じる"));
	close->setCursor(Qt::PointingHandCursor);
	close->setStyleSheet(pillStyle(CONTROL_HEIGHT / 2));
	copy->setToolTip(QString::fromUtf8("クリップボードにコピーして閉じる（⌘C）"));
	save->setToolTip(QString::fromUtf8("デスクトップに保存して閉じる（⌘S）"));
	connect(copy, &QToolButton::clicked, this, &ShotPreview::copyRequested);
	connect(save, &QToolButton::clicked, this, &ShotPreview::saveRequested);
	connect(close, &QToolButton::clicked, this, &QDialog::close);

	QHBoxLayout* row = new QHBoxLayout;
	row->setSpacing(SPACE_S);
	row->addWidget(m_segments);
	row->addStretch(1);
	row->addSpacing(SPACE_M);
	row->addWidget(copy);
	row->addWidget(save);
	row->addSpacing(SPACE_XS);
	row->addWidget(close);

	layout->addWidget(m_picture, 0, Qt::AlignHCenter);
	layout->addWidget(m_caption);
	layout->addLayout(row);
}

void ShotPreview::paintEvent(QPaintEvent*) {
	QPainter painter(this);
	const int s = ShotThumbnail::SHADOW;
	ShotThumbnail::paintPanel(&painter, rect().adjusted(s, s, -s, -s));
}

void ShotPreview::mousePressEvent(QMouseEvent* event) {
	if (event->button() == Qt::LeftButton) {
		m_dragOffset = event->globalPos() - frameGeometry().topLeft();
	}
}

void ShotPreview::mouseMoveEvent(QMouseEvent* event) {
	if (event->buttons() & Qt::LeftButton) {
		move(event->globalPos() - m_dragOffset);
	}
}

void ShotPreview::keyPressEvent(QKeyEvent* event) {
	if (event->key() == Qt::Key_Escape) {
		close();
		return;
	}
	if (event->matches(QKeySequence::Copy)) {
		emit copyRequested();
		return;
	}
	if (event->matches(QKeySequence::Save)) {
		emit saveRequested();
		return;
	}
	QDialog::keyPressEvent(event);
}

// The largest integer scale (1-4) that fits in half of the screen
void ShotPreview::showImage(const QImage& image, const QString& path) {
	m_path = path;
	m_image = image;
	QScreen* screen = QGuiApplication::primaryScreen();
	const QSize room = screen ? screen->availableSize() / 2 : QSize(960, 640);
	int scale = PREVIEW_MAX_SCALE;
	while (scale > 1 && (image.width() * scale > room.width() || image.height() * scale > room.height())) {
		--scale;
	}
	m_picture->setPixmap(QPixmap::fromImage(image.scaled(image.size() * scale, Qt::IgnoreAspectRatio, Qt::FastTransformation)));
	m_segments->setScale(m_scale ? m_scale() : SHOT_SCALE_MIN);
	updateCaption();
	adjustSize();
	show();
	raise();
	activateWindow();
}

// "game-0.png" and the size Copy and Save give at the chosen scale
void ShotPreview::updateCaption() {
	const QString name = m_path.isEmpty() ? QString::fromUtf8("スクショ") : QFileInfo(m_path).fileName();
	const int scale = clampShotScale(m_scale ? m_scale() : SHOT_SCALE_MIN);
	const QSize output = m_image.size() * scale;
	m_caption->setText(QString::fromUtf8("%1\nコピー・保存の大きさ: %2×%3（%4）")
	                       .arg(name).arg(output.width()).arg(output.height()).arg(ScaleSegments::label(scale)));
}

QImage ShotPreview::outputImage() const {
	return scaledShot(m_image, m_scale ? m_scale() : 1);
}
