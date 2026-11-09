// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlayCore/macutils.h"
#import <Cocoa/Cocoa.h>
#import <objc/runtime.h>

MacUtils* MacUtils::macUtils = nullptr;

MacUtils::MacUtils()
{
}

MacUtils* MacUtils::instance()
{
    if (!macUtils)
        macUtils = new MacUtils;
    return macUtils;
}

void MacUtils::showDockIcon(const bool show)
{
    if (show) {
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    } else {
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    }
}

void MacUtils::showMenuItemImages()
{
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270000
    // Apps linked against a recent SDK get their menu item images hidden on macOS 27 unless each item
    // opts in, and Qt does not. QCocoaMenuItem also gives us no way to reach the native items, so set
    // it when a menu opens.
    if (@available(macOS 27.0, *)) {
        @autoreleasepool {
            [NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification
                                                            object:nil
                                                             queue:nil
                                                        usingBlock:^(NSNotification* notification) {
                                                            NSMenu* menu = notification.object;
                                                            for (NSMenuItem* item in menu.itemArray)
                                                                item.preferredImageVisibility = NSMenuItemImageVisibilityVisible;
                                                        }];
        }
    }
#endif
}
