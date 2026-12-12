// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "original_shovel_resource.hpp"
#include <cstring>

namespace game_lab {

// This is a process-launch option. No original executable is shipped or
// discovered implicitly, and absence leaves the system cursor in charge.
inline NSCursor* cityShovelCursor() {
    static NSCursor* cursor=[]()->NSCursor*{
        const auto pixels=loadOriginalShovelPixels(std::getenv("EMPEROR_ORIGINAL_EXE"));
        if(!pixels)return nil;
        NSBitmapImageRep* bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
            pixelsWide:32 pixelsHigh:32 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
            isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:32*4 bitsPerPixel:32];
        if(!bitmap.bitmapData)return nil;
        std::memcpy(bitmap.bitmapData,pixels->rgba.data(),pixels->rgba.size());
        NSImage* image=[[NSImage alloc] initWithSize:NSMakeSize(32,32)];
        [image addRepresentation:bitmap];
        return [[NSCursor alloc] initWithImage:image hotSpot:NSMakePoint(pixels->hotX,pixels->hotY)];
    }();
    return cursor;
}
// Original manual p.25 specifies a road-tile cursor. This small clay
// diamond is authored for native AppKit and is not a Windows cursor resource.
inline NSCursor* cityRoadTileCursor() {
    static NSCursor* cursor=nil;
    if(!cursor){
        NSImage* tile=[NSImage imageWithSize:NSMakeSize(32,22) flipped:YES drawingHandler:^BOOL(NSRect){
            auto diamond=[NSBezierPath bezierPath];
            [diamond moveToPoint:NSMakePoint(2,10)];
            [diamond lineToPoint:NSMakePoint(16,3)];
            [diamond lineToPoint:NSMakePoint(30,10)];
            [diamond lineToPoint:NSMakePoint(16,17)];
            [diamond closePath];
            [[NSColor colorWithCalibratedRed:.78 green:.63 blue:.40 alpha:1] setFill];
            [diamond fill];
            [[NSColor colorWithCalibratedRed:.23 green:.16 blue:.08 alpha:1] setStroke];
            diamond.lineWidth=1.5;[diamond stroke];
            auto ruts=[NSBezierPath bezierPath];
            [ruts moveToPoint:NSMakePoint(8,8)];[ruts lineToPoint:NSMakePoint(22,15)];
            [ruts moveToPoint:NSMakePoint(12,6)];[ruts lineToPoint:NSMakePoint(26,13)];
            ruts.lineWidth=1.2;[ruts stroke];
            return YES;
        }];
        cursor=[[NSCursor alloc] initWithImage:tile hotSpot:NSMakePoint(16,10)];
    }
    return cursor;
}
} // namespace game_lab
