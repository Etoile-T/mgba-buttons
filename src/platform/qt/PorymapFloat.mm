/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See PorymapFloat.h. */
#include "PorymapFloat.h"

#import <AppKit/AppKit.h>
#include <CoreGraphics/CoreGraphics.h>

#include <QGuiApplication>
#include <QWindow>

using namespace QGBA;

const char* PorymapFloat::PORYMAP_BUNDLE_ID = "com.pret.porymap-ja";

namespace {

constexpr int SCREEN_TOLERANCE = 1; // points

NSWindow* nativeWindow(QWidget* widget) {
	// Only the cocoa platform has an NSView behind winId() (offscreen and others do not)
	if (!widget || !widget->windowHandle() || QGuiApplication::platformName() != QLatin1String("cocoa")) {
		return nil;
	}
	void* handle = reinterpret_cast<void*>(widget->windowHandle()->winId());
	return handle ? ((__bridge NSView*) handle).window : nil;
}

// The screens in the window list's coordinates (top-left origin of the main screen, y down)
QList<QRect> screenRects() {
	QList<QRect> rects;
	NSArray<NSScreen*>* screens = [NSScreen screens];
	if (screens.count == 0) {
		return rects;
	}
	const CGFloat mainHeight = screens[0].frame.size.height;
	for (NSScreen* screen in screens) {
		NSRect f = screen.frame;
		rects.append(QRect(qRound(f.origin.x), qRound(mainHeight - f.origin.y - f.size.height), qRound(f.size.width), qRound(f.size.height)));
	}
	return rects;
}

}

PorymapFloat::PorymapFloat(QWidget* window)
	: QObject(window)
	, m_window(window)
{
	NSNotificationCenter* center = [[NSWorkspace sharedWorkspace] notificationCenter];
	id activate = [center addObserverForName:NSWorkspaceDidActivateApplicationNotification object:nil queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification* note) {
		NSRunningApplication* app = note.userInfo[NSWorkspaceApplicationKey];
		onFrontmostChanged(app.bundleIdentifier ? QString::fromNSString(app.bundleIdentifier) : QString(), app.processIdentifier);
	}];
	// Porymap entering or leaving full screen while it stays in front changes the Space
	id space = [center addObserverForName:NSWorkspaceActiveSpaceDidChangeNotification object:nil queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification*) {
		onFrontmostChanged(frontmostBundleId(), frontmostPid());
	}];
	m_activateObserver = (__bridge_retained void*) activate;
	m_spaceObserver = (__bridge_retained void*) space;
}

PorymapFloat::~PorymapFloat() {
	NSNotificationCenter* center = [[NSWorkspace sharedWorkspace] notificationCenter];
	for (void** observer : {&m_activateObserver, &m_spaceObserver}) {
		if (*observer) {
			id object = (__bridge_transfer id) *observer;
			[center removeObserver:object];
			*observer = nullptr;
		}
	}
}

void PorymapFloat::setEnabled(bool enabled) {
	m_enabled = enabled;
	onFrontmostChanged(frontmostBundleId(), frontmostPid());
}

PorymapFloat::Level PorymapFloat::levelFor(const QString& frontBundleId, const QString& selfBundleId, bool enabled) {
	if (!enabled || frontBundleId.isEmpty()) {
		return Level::NORMAL;
	}
	if (frontBundleId == QLatin1String(PORYMAP_BUNDLE_ID) || frontBundleId == selfBundleId) {
		return Level::FLOATING;
	}
	return Level::NORMAL;
}

PorymapFloat::Appearance PorymapFloat::appearanceFor(Level level, bool porymapFullScreen, unsigned long originalBehavior) {
	if (level != Level::FLOATING) {
		return {originalBehavior, NSNormalWindowLevel, false};
	}
	// Join every Space and be allowed in full screen Spaces (CanJoinAllSpaces and MoveToActiveSpace cannot be together)
	unsigned long behavior = originalBehavior & ~static_cast<unsigned long>(NSWindowCollectionBehaviorMoveToActiveSpace);
	behavior |= NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary;
	if (porymapFullScreen) {
		return {behavior, NSStatusWindowLevel, true};
	}
	return {behavior, NSFloatingWindowLevel, false};
}

bool PorymapFloat::fillsAScreen(const QRect& windowBounds, const QList<QRect>& screens) {
	for (const QRect& screen : screens) {
		if (qAbs(windowBounds.x() - screen.x()) <= SCREEN_TOLERANCE && qAbs(windowBounds.y() - screen.y()) <= SCREEN_TOLERANCE &&
		    qAbs(windowBounds.width() - screen.width()) <= SCREEN_TOLERANCE && qAbs(windowBounds.height() - screen.height()) <= SCREEN_TOLERANCE) {
			return true;
		}
	}
	return false;
}

PorymapFloat::Appearance PorymapFloat::overlayAppearance(unsigned long originalBehavior) {
	unsigned long behavior = originalBehavior & ~static_cast<unsigned long>(NSWindowCollectionBehaviorMoveToActiveSpace);
	behavior |= NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenAuxiliary |
	            NSWindowCollectionBehaviorStationary | NSWindowCollectionBehaviorIgnoresCycle;
	return {behavior, NSStatusWindowLevel + 1, false};
}

void PorymapFloat::makeOverlay(QWidget* widget) {
	NSWindow* window = nativeWindow(widget);
	if (!window) {
		return;
	}
	const Appearance appearance = overlayAppearance(window.collectionBehavior);
	window.collectionBehavior = appearance.behavior;
	[window setLevel:appearance.windowLevel];
	window.hidesOnDeactivate = NO;
	window.canHide = NO;
	if ([window isKindOfClass:[NSPanel class]]) {
		// Clicking the buttons does not make mGBA the active app (Qt::Tool windows are NSPanels)
		window.styleMask |= NSWindowStyleMaskNonactivatingPanel;
		((NSPanel*) window).becomesKeyOnlyIfNeeded = YES;
	}
	if (window.visible) {
		[window orderFrontRegardless];
	}
}

// A layer 0 window of the app that exactly fills a screen (a full screen window also covers the menu bar area)
bool PorymapFloat::isAppFullScreen(int pid) {
	if (pid <= 0) {
		return false;
	}
	CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly | kCGWindowListExcludeDesktopElements, kCGNullWindowID);
	if (!list) {
		return false;
	}
	const QList<QRect> screens = screenRects();
	bool fullScreen = false;
	for (NSDictionary* info in (__bridge NSArray*) list) {
		if ([info[(__bridge NSString*) kCGWindowOwnerPID] intValue] != pid || [info[(__bridge NSString*) kCGWindowLayer] intValue] != 0) {
			continue;
		}
		CGRect bounds;
		if (!CGRectMakeWithDictionaryRepresentation((__bridge CFDictionaryRef) info[(__bridge NSString*) kCGWindowBounds], &bounds)) {
			continue;
		}
		if (fillsAScreen(QRect(qRound(bounds.origin.x), qRound(bounds.origin.y), qRound(bounds.size.width), qRound(bounds.size.height)), screens)) {
			fullScreen = true;
			break;
		}
	}
	CFRelease(list);
	return fullScreen;
}

PorymapFloat::Level PorymapFloat::onFrontmostChanged(const QString& frontBundleId, int pid) {
	const QString self = selfBundleId();
	const Level level = levelFor(frontBundleId, self, m_enabled);
	bool fullScreen = false;
	if (frontBundleId == QLatin1String(PORYMAP_BUNDLE_ID)) {
		fullScreen = isAppFullScreen(pid) || (m_fullScreenHint && pid <= 0);
		m_lastPorymapFullScreen = fullScreen;
	} else if (frontBundleId == self) {
		fullScreen = m_lastPorymapFullScreen; // Keep the Space we are in
	}
	apply(level, fullScreen);
	return level;
}

QString PorymapFloat::frontmostBundleId() {
	NSRunningApplication* app = [[NSWorkspace sharedWorkspace] frontmostApplication];
	return app.bundleIdentifier ? QString::fromNSString(app.bundleIdentifier) : QString();
}

int PorymapFloat::frontmostPid() {
	NSRunningApplication* app = [[NSWorkspace sharedWorkspace] frontmostApplication];
	return app ? app.processIdentifier : -1;
}

QString PorymapFloat::selfBundleId() {
	NSString* identifier = [[NSBundle mainBundle] bundleIdentifier];
	return identifier ? QString::fromNSString(identifier) : QString();
}

void PorymapFloat::apply(Level level, bool porymapFullScreen) {
	NSWindow* window = nativeWindow(m_window);
	if (window && !m_hasOriginalBehavior) {
		m_originalBehavior = window.collectionBehavior;
		m_hasOriginalBehavior = true;
	}
	const Appearance previous = m_appearance;
	m_appearance = appearanceFor(level, porymapFullScreen, m_originalBehavior);
	if (!window) {
		return;
	}
	const NSApplicationActivationPolicy policy = m_appearance.accessory ? NSApplicationActivationPolicyAccessory : NSApplicationActivationPolicyRegular;
	if (NSApp.activationPolicy != policy) {
		[NSApp setActivationPolicy:policy];
	}
	window.collectionBehavior = m_appearance.behavior;
	[window setLevel:m_appearance.windowLevel];
	if (level != Level::FLOATING || !window.visible || window.miniaturized) {
		return;
	}
	const bool changed = previous.behavior != m_appearance.behavior || previous.windowLevel != m_appearance.windowLevel ||
	                     previous.accessory != m_appearance.accessory;
	if (changed || !window.onActiveSpace) {
		// Take the window out and put it back, so that it joins the current Space (also a full screen one) without
		// making mGBA the active app. Wait one turn of the run loop so that a new activation policy has taken effect.
		__weak NSWindow* weakWindow = window;
		dispatch_async(dispatch_get_main_queue(), ^{
			NSWindow* strongWindow = weakWindow;
			if (strongWindow && strongWindow.visible && !strongWindow.miniaturized) {
				[strongWindow orderOut:nil];
				[strongWindow orderFrontRegardless];
			}
		});
	} else {
		[window orderFrontRegardless];
	}
}
