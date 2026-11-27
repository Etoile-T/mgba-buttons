/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): a bar of buttons under the game screen, in four groups:
 *   [pause, reset, fast forward]  [mute, volume]  ...  [1倍 2倍 3倍 4倍 | screenshot]  [MP4 GIF | record]
 * Every control follows one rule (ShotStyle.h): groups are tracks of the same height and corners, items inside them
 * have the same height and corners, icons are one size and stand in the middle of their item. The bar follows the
 * light or dark appearance of macOS (MGBA_BUTTONS_THEME=light|dark forces one, for checks).
 * The record item is a red dot. While recording it turns red with a stop mark and the time recorded ("0:12");
 * while the file is being written it shows "書き出し中…" and does nothing when pressed. */
#pragma once

#include "ShotStyle.h"

#include <QList>
#include <QWidget>

class QFrame;
class QSlider;
class QToolButton;

namespace QGBA {

class ChoiceSegments;
class ScaleSegments;

class ButtonBar : public QWidget {
Q_OBJECT

public:
	ButtonBar(QWidget* parent = nullptr);

	void setGameActive(bool active);
	void setPaused(bool paused);
	void setMuted(bool muted);
	void setVolume(int percent);
	void setFastForward(bool on);
	void setShotScale(int scale);
	int shotScale() const;
	ScaleSegments* scaleSegments() const { return m_shotScale; }

	enum class RecordState { IDLE, RECORDING, FINISHING };
	void setRecordState(RecordState state, qint64 elapsedMs = 0);
	RecordState recordState() const { return m_recordState; }
	void setRecordFormat(int format); // 0: MP4, 1: GIF. Does not emit recordFormatChanged
	int recordFormat() const;
	ChoiceSegments* recordFormatSegments() const { return m_recordFormat; }
	QToolButton* recordButton() const { return m_record; }
	static QString elapsedText(qint64 ms); // "0:12", "12:34", "1:02:03"

	// Light or dark (follows macOS unless MGBA_BUTTONS_THEME is set)
	void applyTheme(bool dark);
	bool isDark() const { return m_theme.dark; }
	static bool systemIsDark();
	QList<QFrame*> groups() const { return m_groups; }

signals:
	void pauseToggled(bool paused);
	void resetClicked();
	void fastForwardToggled(bool on);
	void screenshotClicked();
	void muteToggled(bool muted);
	void volumeChanged(int percent);
	void shotScaleChanged(int scale);
	void recordClicked();
	void recordFormatChanged(int format);

protected:
	void changeEvent(QEvent* event) override;
	bool event(QEvent* event) override;

private:
	QToolButton* addItem(const QString& icon, const QString& tip, const char* name);
	QFrame* addGroup(const QList<QWidget*>& parts, int padRight = 0);
	QWidget* divider();
	void setItemIcon(QToolButton* item, const QString& icon);
	void updateRecordItem();
	void updateParentStyle();
	void updateMinimumWidth();

	ShotStyle::BarTheme m_theme;
	QList<QFrame*> m_groups;
	QList<QWidget*> m_dividers;
	QToolButton* m_pause;
	QToolButton* m_reset;
	QToolButton* m_fastForward;
	QToolButton* m_screenshot;
	ScaleSegments* m_shotScale;
	ChoiceSegments* m_recordFormat;
	QToolButton* m_record;
	RecordState m_recordState = RecordState::IDLE;
	qint64 m_recordElapsed = 0;
	bool m_gameActive = false;
	int m_recordSlotWidth = 0;
	QToolButton* m_mute;
	QSlider* m_volume;
};

}
