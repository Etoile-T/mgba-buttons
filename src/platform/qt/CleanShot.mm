/* Copyright (c) 2026 porymap-ja contributors
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * Added for "mGBA (with buttons)" (porymap-ja). See CleanShot.h. */
#include "CleanShot.h"

#include <QFile>
#include <QFileInfo>
#include <QUrl>
#include <QVersionNumber>

#import <AppKit/AppKit.h>

namespace QGBA {
namespace CleanShot {

namespace {

const QVersionNumber MINIMUM_VERSION(3, 8, 1); // The version that added add-quick-access-overlay

QString logFile() {
	return qEnvironmentVariable("MGBA_BUTTONS_CLEANSHOT_LOG");
}

// The app that opens cleanshot:// URLs, and its version (CFBundleShortVersionString)
bool findApp(QString* version) {
	@autoreleasepool {
		NSURL* probe = [NSURL URLWithString:@"cleanshot://add-quick-access-overlay"];
		NSURL* app = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:probe];
		if (!app) {
			return false;
		}
		NSString* v = [[NSBundle bundleWithURL:app] objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
		*version = v ? QString::fromNSString(v) : QString();
		return true;
	}
}

}

bool isAvailable(QString* version) {
	if (qEnvironmentVariable("MGBA_BUTTONS_CLEANSHOT") == "off") {
		return false;
	}
	if (!logFile().isEmpty()) {
		if (version) {
			*version = "test";
		}
		return true;
	}
	QString found;
	if (!findApp(&found)) {
		return false;
	}
	if (version) {
		*version = found;
	}
	// If the version cannot be read, try it (the caller falls back when it cannot be opened)
	const QVersionNumber v = QVersionNumber::fromString(found);
	return v.isNull() || v >= MINIMUM_VERSION;
}

QString quickAccessUrl(const QString& path) {
	const QString absolute = QFileInfo(path).absoluteFilePath();
	return QString("cleanshot://add-quick-access-overlay?filepath=") + QString::fromLatin1(QUrl::toPercentEncoding(absolute, "/"));
}

bool openInQuickAccess(const QString& path) {
	if (!QFileInfo(path).isFile() || !isAvailable()) {
		return false;
	}
	const QString url = quickAccessUrl(path);
	if (!logFile().isEmpty()) {
		QFile log(logFile());
		if (!log.open(QIODevice::Append | QIODevice::Text)) {
			return false;
		}
		log.write(url.toUtf8() + '\n');
		return true;
	}
	@autoreleasepool {
		NSURL* nsUrl = [NSURL URLWithString:url.toNSString()];
		if (!nsUrl) {
			return false;
		}
		NSWorkspaceOpenConfiguration* config = [NSWorkspaceOpenConfiguration configuration];
		config.activates = NO; // Keep mGBA in front (the game keys keep working)
		[[NSWorkspace sharedWorkspace] openURL:nsUrl configuration:config completionHandler:nil];
		return true;
	}
}

}
}
