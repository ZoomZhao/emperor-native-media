// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>

namespace game_lab {

// Independently drawn AppKit glyph, not the original Windows resource pixels.
// The shovel blade is the click end, as described for Clear in the manual.
inline NSImage* cityShovelGlyph() {
    static NSImage* glyph=nil;
    if(!glyph)glyph=[NSImage imageWithSize:NSMakeSize(32,32) flipped:YES drawingHandler:^BOOL(NSRect){
        const auto outline=[NSColor colorWithCalibratedWhite:0.08 alpha:1];
        const auto ivory=[NSColor colorWithCalibratedRed:1 green:.93 blue:.72 alpha:1];
        auto shaft=[NSBezierPath bezierPath];
        [shaft moveToPoint:NSMakePoint(11,21)];
        [shaft lineToPoint:NSMakePoint(24,7)];
        shaft.lineCapStyle=NSLineCapStyleRound;
        [outline setStroke];shaft.lineWidth=5;[shaft stroke];
        [ivory setStroke];shaft.lineWidth=2.6;[shaft stroke];

        auto handle=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(22.5,2.5,7.5,6.5)];
        [outline setStroke];handle.lineWidth=3.4;[handle stroke];
        [ivory setStroke];handle.lineWidth=1.6;[handle stroke];

        auto blade=[NSBezierPath bezierPath];
        [blade moveToPoint:NSMakePoint(12,16)];
        [blade lineToPoint:NSMakePoint(17,21)];
        [blade lineToPoint:NSMakePoint(13,26.5)];
        [blade curveToPoint:NSMakePoint(4,29) controlPoint1:NSMakePoint(10.5,29) controlPoint2:NSMakePoint(6.5,30)];
        [blade curveToPoint:NSMakePoint(5,21.5) controlPoint1:NSMakePoint(3.2,26.6) controlPoint2:NSMakePoint(3.9,23.8)];
        [blade closePath];
        [ivory setFill];[blade fill];
        [outline setStroke];blade.lineWidth=1.7;[blade stroke];
        return YES;
    }];
    return glyph;
}
inline NSCursor* cityShovelCursor() {
    static NSCursor* cursor=nil;
    if(!cursor)cursor=[[NSCursor alloc] initWithImage:cityShovelGlyph() hotSpot:NSMakePoint(4.5,28)];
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
