// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "widgetintegration.h"

#import <Cocoa/Cocoa.h>

namespace {

NSWindow* gTrackedWindow = nil;
NSWindow* gBackdropWindow = nil;
id gSpaceObserver = nil;
id gFrameObserver = nil;

// Follows the user across Spaces, stays put during Mission Control and keeps
// the widget out of Cmd-Tab and the window cycle.
constexpr NSUInteger kWidgetCollectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces
    | NSWindowCollectionBehaviorStationary
    | NSWindowCollectionBehaviorIgnoresCycle;

// On the desktop like the macOS widgets: above the wallpaper (desktop level + 1)
// and the Finder icons, so it still gets clicks, but below every app window.
NSInteger widgetWindowLevel()
{
    return CGWindowLevelForKey(kCGDesktopIconWindowLevelKey) + 1;
}

NSWindow* resolveWindow(void* cocoaWindowOrView)
{
    if (!cocoaWindowOrView) {
        return nil;
    }

    id cocoaObject = (id)cocoaWindowOrView;

    if ([cocoaObject isKindOfClass:[NSWindow class]]) {
        return (NSWindow*)cocoaObject;
    }
    if ([cocoaObject isKindOfClass:[NSView class]]) {
        return [(NSView*)cocoaObject window];
    }
    return nil;
}

void applyWindowLevel(NSWindow* window)
{
    if (!window) {
        return;
    }

    [window setLevel:widgetWindowLevel()];
    [window setCollectionBehavior:kWidgetCollectionBehavior];

    // Without this the widget disappears as soon as another app is focused.
    [window setHidesOnDeactivate:NO];

    // The QML nav bar drives the drag, so Cocoa must not move the window too.
    [window setMovableByWindowBackground:NO];
    [window setMovable:NO];

    // Per-pixel translucency for the frameless widget content.
    [window setOpaque:NO];
    [window setBackgroundColor:[NSColor clearColor]];
    [window setHasShadow:NO];

    if ([window respondsToSelector:@selector(setAnimationBehavior:)]) {
        [window setAnimationBehavior:NSWindowAnimationBehaviorNone];
    }
}

void syncBackdropFrame()
{
    if (!gBackdropWindow || !gTrackedWindow) {
        return;
    }
    [gBackdropWindow setFrame:[gTrackedWindow frame] display:YES];
}

void installObservers()
{
    if (!gTrackedWindow) {
        return;
    }

    if (!gSpaceObserver) {
        gSpaceObserver = [[[NSWorkspace sharedWorkspace] notificationCenter] addObserverForName:NSWorkspaceActiveSpaceDidChangeNotification
                                                                                        object:nil
                                                                                         queue:[NSOperationQueue mainQueue]
                                                                                    usingBlock:^(NSNotification*) {
                                                                                        applyWindowLevel(gTrackedWindow);
                                                                                    }];
    }

    // Child windows follow the parent when it moves but not when it resizes,
    // so the backdrop frame has to be kept in sync by hand.
    if (!gFrameObserver) {
        gFrameObserver = [[NSNotificationCenter defaultCenter] addObserverForName:NSWindowDidResizeNotification
                                                                          object:gTrackedWindow
                                                                           queue:[NSOperationQueue mainQueue]
                                                                      usingBlock:^(NSNotification*) {
                                                                          syncBackdropFrame();
                                                                      }];
    }
}
}

namespace ScreenPlay::WidgetIntegration {

void applyNativeSetupImpl(void* cocoaWindowOrView)
{
    NSWindow* window = resolveWindow(cocoaWindowOrView);
    if (!window) {
        return;
    }

    gTrackedWindow = window;
    applyWindowLevel(window);
    installObservers();
}

void setBackdropEnabledImpl(void* cocoaWindowOrView, const bool enabled, const double cornerRadius)
{
    NSWindow* window = resolveWindow(cocoaWindowOrView);
    if (!window) {
        return;
    }

    if (!enabled) {
        if (gBackdropWindow) {
            [window removeChildWindow:gBackdropWindow];
            [gBackdropWindow orderOut:nil];
            gBackdropWindow = nil;
        }
        return;
    }

    if (gBackdropWindow) {
        [[[gBackdropWindow contentView] layer] setCornerRadius:cornerRadius];
        syncBackdropFrame();
        return;
    }

    // Qt owns the window's content view and resizing breaks if we re-parent it,
    // so the blur lives in its own borderless child window ordered just below
    // the widget. Cocoa keeps a child window glued to the parent when it moves.
    NSWindow* backdrop = [[NSWindow alloc] initWithContentRect:[window frame]
                                                    styleMask:NSWindowStyleMaskBorderless
                                                      backing:NSBackingStoreBuffered
                                                        defer:NO];
    [backdrop setOpaque:NO];
    [backdrop setBackgroundColor:[NSColor clearColor]];
    [backdrop setHasShadow:NO];
    [backdrop setIgnoresMouseEvents:YES];
    [backdrop setLevel:widgetWindowLevel()];
    [backdrop setCollectionBehavior:kWidgetCollectionBehavior];
    [backdrop setAnimationBehavior:NSWindowAnimationBehaviorNone];

    NSVisualEffectView* effect = [[NSVisualEffectView alloc] initWithFrame:[[backdrop contentView] bounds]];
    [effect setMaterial:NSVisualEffectMaterialHUDWindow];
    [effect setBlendingMode:NSVisualEffectBlendingModeBehindWindow];
    [effect setState:NSVisualEffectStateActive];
    [effect setAutoresizingMask:NSViewWidthSizable | NSViewHeightSizable];

    // Round the blur to the same radius the QML chrome draws with, otherwise
    // square corners of blur poke out behind the rounded widget.
    [effect setWantsLayer:YES];
    [[effect layer] setCornerRadius:cornerRadius];
    [[effect layer] setMasksToBounds:YES];

    [backdrop setContentView:effect];

    [window addChildWindow:backdrop ordered:NSWindowBelow];

    gBackdropWindow = backdrop;
    gTrackedWindow = window;
    syncBackdropFrame();
    installObservers();
}
}
