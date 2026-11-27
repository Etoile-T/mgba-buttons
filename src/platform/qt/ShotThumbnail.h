/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): CleanShot-like screenshot thumbnails, ported to Qt5 from
 * porymap-ja (src/ui/shotthumbnail.cpp, src/ui/mgbashotpreview.cpp).
 *   - A thumbnail floats at the bottom left of the screen that has the mGBA window (see ShotPlacement.h). It is a frameless
 *     tool window that never takes the focus (the game keeps the keys), above full screen apps and on every Space.
 *   - Dark translucent rounded panel with a shadow. Hovering darkens the picture and shows two labelled pill buttons in
 *     the middle ("コピー" and "保存"), a close button at the top left and a drag grip at the top right.
 *   - "保存" writes a PNG to the Desktop at once (no dialog; MGBA_BUTTONS_SAVE_DIR changes the folder for tests), with the
 *     date and time in the name and never over another file.
 *   - After Copy or Save, the thumbnail shows a short note ("コピーしました" / "デスクトップに保存しました") and closes.
 *     The same from the large preview closes the preview at once. Dragging out does not close it.
 *   - It fades out after 6 seconds (not while hovered). New ones stack upward (as many as fit, at most 5).
 *   - Clicking opens a large preview (integer scale so pixels stay sharp) with the scale segments.
 *   - Copy, Save, drag and the preview's buttons give the picture enlarged by the scale chosen in the bar of buttons
 *     (1x-4x, nearest neighbour, so pixels stay sharp). The thumbnail itself looks the same at every scale.
 *   - A recording (MP4 or GIF, already on the Desktop) shows its last frame with a badge (the length and the format).
 *     Its pills are "Finder で表示" and "コピー" (the file itself, as Finder copies it); clicking plays it in the
 *     default app; dragging gives the file. */
#pragma once

#include <QDateTime>
#include <QDialog>
#include <functional>
#include <QImage>
#include <QList>
#include <QPointer>
#include <QWidget>

class QLabel;
class QPainter;
class QPropertyAnimation;
class QTimer;
class QToolButton;

namespace QGBA {

class ScaleSegments;
class ShotPreview;

using ShotScaleGetter = std::function<int()>;
using ShotScaleSetter = std::function<void(int)>;

// A recorded video or GIF shown as a thumbnail (empty path: a screenshot)
struct ShotRecording {
	QString path;  // The file (on the Desktop)
	QString badge; // e.g. "0:12 · MP4"
};

class ShotThumbnail : public QWidget {
Q_OBJECT

public:
	static constexpr int SHADOW = 12;

	ShotThumbnail(const QImage& image, const QString& sourcePath, ShotScaleGetter scale, ShotScaleSetter setScale,
	              const ShotRecording& recording = ShotRecording());
	~ShotThumbnail();

	QImage image() const { return m_image; }
	QImage outputImage() const; // The image enlarged by the current scale (what Copy, Save and drag give)
	QString sourcePath() const { return m_sourcePath; }
	bool areButtonsVisible() const;
	bool isFinishing() const { return m_finishing; }
	QString noteTitle() const { return m_noteTitle; }
	QString noteDetail() const { return m_noteDetail; }
	bool isRecording() const { return !m_recording.path.isEmpty(); }
	ShotRecording recording() const { return m_recording; }

	// Only the work, without closing (also used by the self test)
	bool copyImage() const;
	QString saveImageTo(const QString& dir) const; // The file written, or empty
	bool copyRecordingFile() const;                // A recording: the file itself on the clipboard

	// What the buttons do: the work, a short note, then close
	void copyAndClose();
	void saveAndClose();
	void revealAndClose(); // A recording: show it in Finder

	void openPreview();
	ShotPreview* preview() const { return m_preview; }
	void dismiss();
	void setHovered(bool hovered);

	static void paintPanel(QPainter* painter, const QRect& panel);

signals:
	void dismissed(ShotThumbnail*);

protected:
	void paintEvent(QPaintEvent*) override;
	void enterEvent(QEvent*) override;
	void leaveEvent(QEvent*) override;
	void mousePressEvent(QMouseEvent*) override;
	void mouseMoveEvent(QMouseEvent*) override;
	void mouseReleaseEvent(QMouseEvent*) override;
	bool eventFilter(QObject* watched, QEvent* event) override;

private:
	QToolButton* addCornerButton(const QString& icon, const QString& tip, const char* name);
	QToolButton* addPill(const QString& icon, const QString& text, const char* name);
	void placeButtons();
	QRect panelRect() const;
	QRect pictureRect() const;
	void paintNote(QPainter* painter);
	void paintBadge(QPainter* painter);
	void finish(const QString& title, const QString& detail);
	void fadeOut(int ms);
	void startDrag();
	QString fileForDrag();

	QImage m_image;
	QPixmap m_scaled;
	QString m_sourcePath;
	ShotRecording m_recording;
	QString m_tempFile;
	ShotScaleGetter m_scale;
	ShotScaleSetter m_setScale;
	QTimer* m_idleTimer;
	QPropertyAnimation* m_fade = nullptr;
	QList<QToolButton*> m_buttons;
	QList<QToolButton*> m_pills;
	QPoint m_pressPos;
	bool m_pressed = false;
	bool m_dragged = false;
	bool m_finishing = false;
	QString m_noteTitle;
	QString m_noteDetail;
	QPointer<ShotPreview> m_preview;
};

class ShotThumbnailStack : public QObject {
Q_OBJECT

public:
	static constexpr int MAX_THUMBNAILS = 5;

	// anchor: the mGBA window (it decides the screen). scale/setScale: the scale for Copy, Save and drag (1-4)
	ShotThumbnailStack(QWidget* anchor, ShotScaleGetter scale, ShotScaleSetter setScale);
	~ShotThumbnailStack();

	ShotThumbnail* add(const QImage& image, const QString& sourcePath, const ShotRecording& recording = ShotRecording());
	QList<ShotThumbnail*> thumbnails() const;
	QRect area() const; // In global coordinates
	void relayout();

private:
	void remove(ShotThumbnail*);

	QWidget* m_anchor;
	ShotScaleGetter m_scale;
	ShotScaleSetter m_setScale;
	QList<QPointer<ShotThumbnail>> m_items; // Newest first
};

class ShotPreview : public QDialog {
Q_OBJECT

public:
	ShotPreview(ShotScaleGetter scale, ShotScaleSetter setScale, QWidget* parent = nullptr);
	void showImage(const QImage& image, const QString& path);
	QImage currentImage() const { return m_image; }
	QImage outputImage() const;
	ScaleSegments* scaleSegments() const { return m_segments; }

signals:
	void copyRequested();
	void saveRequested();

protected:
	void paintEvent(QPaintEvent*) override;
	void mousePressEvent(QMouseEvent*) override;
	void mouseMoveEvent(QMouseEvent*) override;
	void keyPressEvent(QKeyEvent*) override;

private:
	void updateCaption();

	QLabel* m_picture;
	QLabel* m_caption;
	ScaleSegments* m_segments;
	ShotScaleGetter m_scale;
	ShotScaleSetter m_setScale;
	QString m_path;
	QImage m_image;
	QPoint m_dragOffset;
};

// The scales for Copy, Save and drag
constexpr int SHOT_SCALE_MIN = 1;
constexpr int SHOT_SCALE_MAX = 4;
int clampShotScale(int scale);
// Enlarges by an integer scale with nearest neighbour (no new colors)
QImage scaledShot(const QImage& image, int scale);

// Where "保存" writes: MGBA_BUTTONS_SAVE_DIR when set (for tests), otherwise the Desktop
QString shotSaveFolder();
bool isDesktopFolder(const QString& dir);
// A new file name in dir with the date and time, e.g. mGBA_20261113-221530_3x.png; "_2", "_3"... when it is taken.
// extension: "png" for screenshots, "mp4" or "gif" for recordings
QString uniqueShotPath(const QString& dir, int scale, const QDateTime& when, const QString& extension = QStringLiteral("png"));

// A pill button with an icon and a label, as wide as the label needs (measured with the font)
QToolButton* makeShotPill(QWidget* parent, const QString& icon, const QString& text, const char* name);
// The width a pill's label has inside the button (for the self test: it must not be less than the text)
int shotPillTextRoom(const QToolButton* pill);

}
