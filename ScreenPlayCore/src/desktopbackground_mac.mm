// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/desktopbackground.h"

#include <cmath>
#include <utility>
#include <vector>

#import <AVFoundation/AVFoundation.h>
#import <Cocoa/Cocoa.h>
#import <CoreMedia/CoreMedia.h>

// macOS desktop-background reader. Uses NSWorkspace's per-screen desktop image
// API, so every monitor's wallpaper + fill mode + fill color is reported
// independently. Qt-free by design (see desktopbackground.h).
namespace ScreenPlay {

namespace {

    DesktopFillMode fillModeFromOptions(NSDictionary* options)
    {
        if (!options)
            return DesktopFillMode::Fill;

        NSNumber* scalingNum = options[NSWorkspaceDesktopImageScalingKey];
        NSNumber* clippingNum = options[NSWorkspaceDesktopImageAllowClippingKey];
        const NSImageScaling scaling = scalingNum ? (NSImageScaling)[scalingNum integerValue]
                                                  : NSImageScaleProportionallyUpOrDown;
        const bool allowClipping = clippingNum ? [clippingNum boolValue] : true;

        switch (scaling) {
        case NSImageScaleProportionallyUpOrDown:
        case NSImageScaleProportionallyDown:
            // "Fill Screen" clips; "Fit to Screen" letterboxes.
            return allowClipping ? DesktopFillMode::Fill : DesktopFillMode::Fit;
        case NSImageScaleAxesIndependently:
            return DesktopFillMode::Stretch;
        case NSImageScaleNone:
            // macOS "Center" and "Tile" both report NSImageScaleNone with no
            // public flag to tell them apart; Center is the common case.
            return DesktopFillMode::Center;
        default:
            return DesktopFillMode::Fill;
        }
    }

    // macOS 14+ manages dynamic / aerial wallpapers outside the classic API, so
    // desktopImageURLForScreen: falls back to the bundled system placeholder
    // (/System/Library/CoreServices/DefaultDesktop.heic) rather than the real
    // wallpaper. Showing that would be flat-out wrong, so treat the placeholder
    // as "no image" and let the crossfade use the desktop color instead. Real
    // user-set static images still return their true path and work.
    bool isSystemPlaceholder(NSString* path)
    {
        return [path hasPrefix:@"/System/Library/CoreServices/"];
    }

    // Encodes a CGImage to PNG *converted to plain sRGB*. Frames from aerial
    // videos / HEIC wallpapers carry video (nclc) or wide-gamut profiles that Qt
    // does not colour-manage the way the compositor renders the live desktop, so
    // the cover looked brighter than the real wallpaper. Converting to a standard
    // sRGB profile makes the crossfade match.
    NSData* srgbPngData(CGImageRef cg)
    {
        if (!cg)
            return nil;
        NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithCGImage:cg];
        NSBitmapImageRep* srgb = [rep bitmapImageRepByConvertingToColorSpace:[NSColorSpace sRGBColorSpace]
                                                             renderingIntent:NSColorRenderingIntentPerceptual];
        return [(srgb ? srgb : rep) representationUsingType:NSBitmapImageFileTypePNG properties:@ { }];
    }

    // Extracts a sharp full-resolution still from an aerial wallpaper's source
    // video (the on-disk idleassetsd .mov) - the snapshot JPEG idleassetsd keeps
    // is only a ~214x130 thumbnail, far too small to crossfade from. Cached by
    // assetID in the temp dir so it is a one-time cost. Returns "" if the video
    // is not present or a frame cannot be decoded.
    std::string extractAerialFrame(NSString* assetID)
    {
        NSFileManager* fm = [NSFileManager defaultManager];

        // The version suffix invalidates frames cached by older builds (e.g.
        // before the sRGB colour conversion below).
        NSString* cached = [NSString stringWithFormat:@"%@screenplay_aerial_%@_srgb.png", NSTemporaryDirectory(), assetID];
        if ([fm fileExistsAtPath:cached])
            return std::string([cached UTF8String]);

        NSString* base = @"/Library/Application Support/com.apple.idleassetsd/Customer";
        NSArray* buckets = @[ @"4KSDR240FPS", @"4KSDR", @"4KHDR", @"2KSDR", @"2KHDR", @"2KAVC" ];
        NSString* movPath = nil;
        for (NSString* b in buckets) {
            NSString* p = [NSString stringWithFormat:@"%@/%@/%@.mov", base, b, assetID];
            if ([fm fileExistsAtPath:p]) {
                movPath = p;
                break;
            }
        }
        if (!movPath)
            return { };

        AVAsset* asset = [AVAsset assetWithURL:[NSURL fileURLWithPath:movPath]];
        AVAssetImageGenerator* gen = [[AVAssetImageGenerator alloc] initWithAsset:asset];
        gen.appliesPreferredTrackTransform = YES;
        // Loose tolerance -> nearest keyframe, so decoding is fast.
        gen.requestedTimeToleranceBefore = kCMTimePositiveInfinity;
        gen.requestedTimeToleranceAfter = kCMTimePositiveInfinity;

        // The async replacement (macOS 15+) is not worth the extra machinery for
        // a one-shot startup read; the sync call still works.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
        CGImageRef cg = [gen copyCGImageAtTime:CMTimeMakeWithSeconds(1.0, 600) actualTime:nullptr error:nil];
#pragma clang diagnostic pop
        if (!cg)
            return { };
        NSData* png = srgbPngData(cg);
        CGImageRelease(cg);
        if (!png || ![png writeToFile:cached atomically:YES])
            return { };
        return std::string([cached UTF8String]);
    }

    // Digs the current wallpaper image out of the modern (macOS 14+) wallpaper
    // store, which the classic NSWorkspace API no longer reflects. Handles the
    // two common cases:
    //   - aerial / dynamic: resolve the choice's assetID to the preview JPEG
    //     that idleassetsd renders for it.
    //   - static image / photo: the choice's Files array holds the real path.
    // Returns "" when the store cannot be read or the format is unfamiliar, so
    // the caller falls back to desktopImageURLForScreen:.
    std::string resolveFromWallpaperStore()
    {
        NSString* storePath = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/com.apple.wallpaper/Store/Index.plist"];
        NSDictionary* index = [NSDictionary dictionaryWithContentsOfFile:storePath];
        if (!index)
            return { };

        // Prefer the concrete per-display/space config, then the global ones.
        NSArray* groups = @[ @"AllSpacesAndDisplays", @"SystemDefault" ];
        NSDictionary* choice = nil;
        for (NSString* group in groups) {
            NSArray* choices = index[group][@"Linked"][@"Content"][@"Choices"];
            if ([choices isKindOfClass:[NSArray class]] && choices.count > 0) {
                choice = choices[0];
                break;
            }
        }
        if (![choice isKindOfClass:[NSDictionary class]])
            return { };

        // Static image / photo: the real file path rides in Files.
        NSArray* files = choice[@"Files"];
        if ([files isKindOfClass:[NSArray class]] && files.count > 0) {
            NSString* f = files[0];
            if ([f isKindOfClass:[NSString class]] && f.length > 0) {
                if ([f hasPrefix:@"file://"]) {
                    NSURL* u = [NSURL URLWithString:f];
                    f = [u path];
                }
                if ([[NSFileManager defaultManager] fileExistsAtPath:f])
                    return std::string([f UTF8String]);
            }
        }

        // Aerial / dynamic: the Configuration is a nested binary plist holding an
        // assetID; idleassetsd keeps a preview JPEG for it.
        NSData* config = choice[@"Configuration"];
        if ([config isKindOfClass:[NSData class]]) {
            NSDictionary* cfg = [NSPropertyListSerialization propertyListWithData:config options:0 format:nil error:nil];
            NSString* assetID = [cfg isKindOfClass:[NSDictionary class]] ? cfg[@"assetID"] : nil;
            if ([assetID isKindOfClass:[NSString class]] && assetID.length > 0) {
                // Prefer a sharp frame from the source video; fall back to the
                // small preview thumbnail idleassetsd keeps.
                const std::string frame = extractAerialFrame(assetID);
                if (!frame.empty())
                    return frame;
                NSString* preview = [NSString stringWithFormat:@"/Library/Application Support/com.apple.idleassetsd/snapshots/asset-preview-%@.jpg", assetID];
                if ([[NSFileManager defaultManager] fileExistsAtPath:preview])
                    return std::string([preview UTF8String]);
            }
        }

        return { };
    }

    // Returns a path that Qt/Godot can actually decode. macOS wallpapers are
    // frequently .heic (the default dynamic desktop) or .tiff, which neither
    // toolkit loads; those are transcoded once to a PNG in the temp dir so the
    // startup crossfade shows the real image instead of falling back to color.
    std::string loadablePath(NSURL* url, int index)
    {
        NSString* path = [url path];
        if (!path || isSystemPlaceholder(path))
            return { };
        NSString* ext = [[path pathExtension] lowercaseString];
        static NSSet* directlyLoadable = [[NSSet alloc] initWithArray:@[ @"png", @"jpg", @"jpeg", @"bmp", @"gif", @"webp" ]];
        if ([directlyLoadable containsObject:ext])
            return std::string([path UTF8String]);

        NSImage* image = [[NSImage alloc] initWithContentsOfURL:url];
        if (!image)
            return std::string([path UTF8String]); // let the caller fall back to color
        CGImageRef cg = [image CGImageForProposedRect:nullptr context:nil hints:nil];
        if (!cg)
            return { };
        NSData* png = srgbPngData(cg);
        if (!png)
            return { };
        NSString* outPath = [NSString stringWithFormat:@"%@screenplay_desktop_%d.png", NSTemporaryDirectory(), index];
        if (![png writeToFile:outPath atomically:YES])
            return { };
        return std::string([outPath UTF8String]);
    }

    void fillColorFromOptions(NSDictionary* options, DesktopBackground& out)
    {
        NSColor* color = options ? options[NSWorkspaceDesktopImageFillColorKey] : nil;
        if (![color isKindOfClass:[NSColor class]]) {
            out.colorR = out.colorG = out.colorB = 0;
            return;
        }
        NSColor* rgb = [color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
        if (!rgb) {
            out.colorR = out.colorG = out.colorB = 0;
            return;
        }
        CGFloat r = 0, g = 0, b = 0, a = 0;
        [rgb getRed:&r green:&g blue:&b alpha:&a];
        auto clamp8 = [](CGFloat v) -> uint8_t {
            if (v <= 0)
                return 0;
            if (v >= 1)
                return 255;
            return (uint8_t)(v * 255.0 + 0.5);
        };
        out.colorR = clamp8(r);
        out.colorG = clamp8(g);
        out.colorB = clamp8(b);
    }

}

DesktopBackgroundList readDesktopBackgrounds()
{
    @autoreleasepool {
        NSArray<NSScreen*>* screens = [NSScreen screens];
        if (screens.count == 0)
            return { };

        // Cocoa global coordinates are bottom-left origin with (0,0) at the
        // primary screen's bottom-left. Flip to the top-left-origin space the
        // consumers (Qt QScreen::geometry, Godot) use: a point at Cocoa y maps
        // to primaryHeight - y.
        const CGFloat primaryHeight = [[screens objectAtIndex:0] frame].size.height;

        NSWorkspace* workspace = [NSWorkspace sharedWorkspace];
        std::vector<DesktopBackground> result;
        result.reserve(screens.count);

        // The modern wallpaper store is global here (per-display keys are rare);
        // resolve it once and apply to every monitor, falling back per screen to
        // the classic API when the store has nothing usable.
        const std::string storeImage = resolveFromWallpaperStore();

        int index = 0;
        for (NSScreen* screen in screens) {
            const NSRect frame = [screen frame];

            DesktopBackground bg;
            bg.monitorIndex = index++;
            bg.x = (int)std::lround(frame.origin.x);
            bg.y = (int)std::lround(primaryHeight - (frame.origin.y + frame.size.height));
            bg.width = (int)std::lround(frame.size.width);
            bg.height = (int)std::lround(frame.size.height);

            NSURL* imageURL = nil;
            if (!storeImage.empty())
                imageURL = [NSURL fileURLWithPath:[NSString stringWithUTF8String:storeImage.c_str()]];
            else
                imageURL = [workspace desktopImageURLForScreen:screen];
            if (imageURL && [imageURL isFileURL])
                bg.imagePath = loadablePath(imageURL, bg.monitorIndex);

            NSDictionary* options = [workspace desktopImageOptionsForScreen:screen];
            bg.fillMode = fillModeFromOptions(options);
            fillColorFromOptions(options, bg);

            result.push_back(std::move(bg));
        }

        return DesktopBackgroundList(std::move(result));
    }
}

}
