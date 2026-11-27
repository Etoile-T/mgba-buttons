/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja): keep the mGBA window above Porymap. Only on macOS.
 *   - While the frontmost app is porymap-ja (com.pret.porymap-ja) or this mGBA, the window floats, so clicking Porymap
 *     does not hide it. When another app comes to the front, everything goes back to normal (it is never kept above
 *     other apps).
 *   - While floating, the window may join every Space, including full screen Spaces (CanJoinAllSpaces |
 *     FullScreenAuxiliary).
 *   - If Porymap's window is in full screen (seen from the window list: a layer 0 window of Porymap that exactly fills a
 *     screen), the app also becomes an accessory app (no Dock icon or menu bar) and the window uses the status level,
 *     because a regular app's windows are not shown in another app's full screen Space. The window is ordered out and
 *     ordered front again so that it joins the current Space without activating mGBA.
 *   - When the frontmost app becomes this mGBA, the last state seen for Porymap is kept, so the window does not jump to
 *     another Space.
 *   - makeOverlay(): for the screenshot thumbnails. They are on every Space (also full screen ones), above full screen apps
 *     and this mGBA window (status level + 1), never activate the app and stay visible while another app is in front. */
#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QWidget>

namespace QGBA {

class PorymapFloat : public QObject {
Q_OBJECT

public:
	static const char* PORYMAP_BUNDLE_ID;
	enum class Level { NORMAL, FLOATING };
	// behavior: NSWindowCollectionBehavior bits, windowLevel: NSWindowLevel, accessory: the app's activation policy
	struct Appearance {
		unsigned long behavior;
		long windowLevel;
		bool accessory;
	};

	PorymapFloat(QWidget* window);
	~PorymapFloat();

	void setEnabled(bool enabled);
	bool isEnabled() const { return m_enabled; }
	// A hint from Porymap (PORYMAP_JA_FULLSCREEN=1) used until Porymap's windows can be seen
	void setPorymapFullScreenHint(bool fullScreen) { m_fullScreenHint = fullScreen; m_lastPorymapFullScreen = fullScreen; }
	bool lastPorymapFullScreen() const { return m_lastPorymapFullScreen; }

	// Pure functions (also used by tests)
	static Level levelFor(const QString& frontBundleId, const QString& selfBundleId, bool enabled);
	static Appearance appearanceFor(Level level, bool porymapFullScreen, unsigned long originalBehavior);
	// windowBounds and screens are in the window list's coordinates (top-left origin)
	static bool fillsAScreen(const QRect& windowBounds, const QList<QRect>& screens);
	static bool isAppFullScreen(int pid);
	static Appearance overlayAppearance(unsigned long originalBehavior);
	// Applies overlayAppearance() to a top-level widget (only on the cocoa platform; does nothing elsewhere)
	static void makeOverlay(QWidget* widget);

	// Called when the frontmost app changes or the Space changes (also callable from tests). pid <= 0: unknown
	Level onFrontmostChanged(const QString& frontBundleId, int pid);
	Appearance currentAppearance() const { return m_appearance; }
	static QString frontmostBundleId();
	static int frontmostPid();
	static QString selfBundleId();

private:
	void apply(Level level, bool porymapFullScreen);

	QPointer<QWidget> m_window;
	bool m_enabled = false;
	bool m_fullScreenHint = false;
	bool m_lastPorymapFullScreen = false;
	Appearance m_appearance = {0, 0, false};
	bool m_hasOriginalBehavior = false;
	unsigned long m_originalBehavior = 0;
	void* m_activateObserver = nullptr;
	void* m_spaceObserver = nullptr;
};

}
