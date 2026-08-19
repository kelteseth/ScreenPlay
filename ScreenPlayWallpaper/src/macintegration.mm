// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "macintegration.h"

#import <Cocoa/Cocoa.h>

namespace {
NSWindow* gTrackedWindow = nil;
id gSpaceObserver = nil;
bool gSpaceReapplyEnabled = false;

constexpr NSUInteger kReapplyBehaviorFlags = NSWindowCollectionBehaviorCanJoinAllSpaces
    | NSWindowCollectionBehaviorStationary
    | NSWindowCollectionBehaviorIgnoresCycle;

void updateCollectionBehavior(NSWindow* window)
{
    if (!window) {
        return;
    }

    NSUInteger behavior = [window collectionBehavior];

    if (gSpaceReapplyEnabled) {
        behavior |= kReapplyBehaviorFlags;
    } else {
        behavior &= ~kReapplyBehaviorFlags;
    }

    [window setCollectionBehavior:behavior];
}

void reapplyForCurrentSpace()
{
    NSWindow* window = gTrackedWindow;
    if (!window) {
        return;
    }

    [window setLevel:CGWindowLevelForKey(kCGDesktopWindowLevelKey) + 1];
    [window orderBack:nil];
}

void installSpaceObserver()
{
    if (!gSpaceReapplyEnabled || gSpaceObserver || !gTrackedWindow) {
        return;
    }

    gSpaceObserver = [[[NSWorkspace sharedWorkspace] notificationCenter] addObserverForName:NSWorkspaceActiveSpaceDidChangeNotification
                                                                                     object:nil
                                                                                      queue:[NSOperationQueue mainQueue]
                                                                                 usingBlock:^(NSNotification*) {
                                                                                     reapplyForCurrentSpace();
                                                                                 }];
}

void uninstallSpaceObserver()
{
    if (!gSpaceObserver) {
        return;
    }

    [[[NSWorkspace sharedWorkspace] notificationCenter] removeObserver:gSpaceObserver];
    gSpaceObserver = nil;
}
}

namespace ScreenPlay::MacIntegration {
void setBackgroundLevelImpl(void* cocoaWindowOrView)
{
    if (!cocoaWindowOrView) {
        return;
    }

    id cocoaObject = (id)cocoaWindowOrView;
    NSWindow* window = nil;

    if ([cocoaObject isKindOfClass:[NSWindow class]]) {
        window = (NSWindow*)cocoaObject;
    } else if ([cocoaObject isKindOfClass:[NSView class]]) {
        window = [(NSView*)cocoaObject window];
    }

    if (!window) {
        return;
    }

    // Hide the window while we reconfigure it to prevent any visual flash
    [window orderOut:nil];

    // Suppress the default macOS window "open" scale/zoom animation - a wallpaper
    // should just appear at desktop level, not fly in.
    [window setAnimationBehavior:NSWindowAnimationBehaviorNone];

    // Snap the window to the FULL NSScreen frame, including the area behind the
    // menu bar. Godot's macOS DisplayServer offsets window positions by the menu
    // bar height, so a Godot-driven wallpaper would otherwise start below the bar.
    // Qt already sets the full screen geometry, so this is a no-op on that path.
    NSScreen* targetScreen = [window screen] ?: [NSScreen mainScreen];
    if (targetScreen) {
        [window setFrame:[targetScreen frame] display:YES];
    }

    [window setLevel:CGWindowLevelForKey(kCGDesktopWindowLevelKey) + 1];

    // Tag the window as sRGB so the compositor colour-manages Qt's sRGB content
    // to the display the same way it renders the real desktop wallpaper. Without
    // this the window is treated as device RGB (no remap), so on wide-gamut
    // displays the wallpaper - and the desktop-background crossfade cover - looks
    // brighter / more saturated than the actual desktop.
    [window setColorSpace:[NSColorSpace sRGBColorSpace]];

    [window setBackgroundColor:[NSColor blackColor]];
    [window setAcceptsMouseMovedEvents:false];
    [window setMovableByWindowBackground:false];

    // Prevent window from showing in Mission Control, app switcher, and window menus
    NSUInteger behavior = NSWindowCollectionBehaviorCanJoinAllSpaces
        | NSWindowCollectionBehaviorStationary
        | NSWindowCollectionBehaviorIgnoresCycle;
    [window setCollectionBehavior:behavior];

    // Prevent appearing in window list and prevent minimize
    [window setHidesOnDeactivate:NO];
    [window setCanHide:NO];
    [window setExcludedFromWindowsMenu:YES];
    [window setStyleMask:NSWindowStyleMaskBorderless];

    updateCollectionBehavior(window);

    gTrackedWindow = window;
    if (gSpaceReapplyEnabled) {
        installSpaceObserver();
        reapplyForCurrentSpace();
    }

    // Reinforce Accessory policy so the dock icon stays hidden.
    // The Prohibited→Accessory toggle forces macOS to re-evaluate.
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];

    // Show the fully-configured window at desktop level
    [window orderFront:nil];
}

void enableSpaceChangeReapplyImpl(bool enable)
{
    if (gSpaceReapplyEnabled == enable) {
        if (enable) {
            installSpaceObserver();
            reapplyForCurrentSpace();
        } else {
            uninstallSpaceObserver();
        }
        updateCollectionBehavior(gTrackedWindow);
        return;
    }

    gSpaceReapplyEnabled = enable;
    updateCollectionBehavior(gTrackedWindow);

    if (enable) {
        installSpaceObserver();
        reapplyForCurrentSpace();
    } else {
        uninstallSpaceObserver();
    }
}

void hideDockIconImpl(bool hide)
{
    if (hide) {
        // Toggle through Prohibited first so macOS re-evaluates the policy
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    } else {
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    }
}
}
