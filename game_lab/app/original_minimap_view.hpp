// SPDX-License-Identifier: MIT
// Live top-down minimap for original-city playback. Terrain colours are an
// authored diagnostic palette, never a claim about the original minimap art.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../original_map.hpp"
#include "../cg_image_conversion.hpp"

namespace game_lab {
struct OriginalMinimapObject {
    uint32_t x=0,y=0,width=1,height=1;
    bool road=false;
};
}

@interface OriginalCityMinimapView : NSView {
    NSImage* _terrainImage;
    uint32_t _side;
    uint32_t _origin;
    std::vector<game_lab::OriginalMinimapObject> _objects;
    NSBezierPath* _roadMarks;
    NSBezierPath* _buildingMarks;
    game_lab::OriginalMapCamera _camera;
    BOOL _hasCamera;
    BOOL _pressed;
    // Original Emperor swaps the lower-right radar box between the live
    // minimap and the recent city message log: right-click anywhere in the box
    // (or the carved corner toggle) flips the mode. HYPOTHESIS(minimap-message-
    // toggle): DATA1024 uses right-click on the radar for this swap; left-click
    // and left-drag keep panning/locating the camera unchanged.
    BOOL _showingMessages;
    NSArray<NSString*>* _recentMessages;
    NSTrackingArea* _hoverTracking;
    BOOL _cornerHovered;
}
@property(nonatomic,copy) void (^onLocate)(double,double);
@property(nonatomic,copy) void (^onToggleMessages)(BOOL showingMessages);
- (void)installTerrain:(const game_lab::OriginalMapTerrain&)terrain;
- (void)clearTerrain;
- (void)updateCamera:(const game_lab::OriginalMapCamera&)camera
             objects:(const std::vector<game_lab::OriginalMinimapObject>&)objects;
// Recent city notices for the toggled message log. Messages arrive in
// chronological order; the log renders the newest first. Passing an empty
// array restores the "暂无城市消息" placeholder.
- (void)updateRecentMessages:(NSArray<NSString*>*)messages;
- (BOOL)showingMessages;
- (void)toggleMessagesMode;
@end

@implementation OriginalCityMinimapView
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (BOOL)acceptsFirstResponder {return NO;}

static uint32_t minimapColour(uint32_t value) {
    if(value&0x00080000u)return 0xff21201du;          // outside the active crop
    if(value&(1u<<2))return 0xff4b79a8u;              // water
    if(value&(1u<<6))return 0xffbba678u;              // road
    if(value&(1u<<0))return 0xff3d6138u;              // trees
    if(value&(1u<<7))return 0xff66804au;              // fertile ground
    if(value&(1u<<1))return 0xff77736au;              // rock
    if(value&(1u<<16))return 0xffc9bc8du;             // sand
    return 0xffa89870u;                               // ordinary terrain
}

- (void)clearTerrain {
    _terrainImage=nil;_side=0;_origin=0;_objects.clear();_roadMarks=nil;_buildingMarks=nil;
    _hasCamera=NO;_pressed=NO;_showingMessages=NO;_cornerHovered=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    self.accessibilityLabel=@"小地图：没有已载入的地形；右键查看城市消息";self.needsDisplay=YES;
}

- (void)installTerrain:(const game_lab::OriginalMapTerrain&)terrain {
    if(!terrain.valid()){[self clearTerrain];return;}
    const auto analysis=game_lab::analyzeOriginalMap(terrain);
    _side=analysis.cropSupported?analysis.cropSide:game_lab::OriginalMapTerrain::storageSide;
    _origin=analysis.cropSupported?analysis.cropOrigin:0;
    if(!_side||_side>game_lab::OriginalMapTerrain::storageSide){[self clearTerrain];return;}
    std::vector<uint32_t> pixels(size_t(_side)*_side,0xff21201du);
    for(uint32_t y=0;y<_side;++y)for(uint32_t x=0;x<_side;++x){
        const auto value=terrain.flags[size_t(y+_origin)*game_lab::OriginalMapTerrain::storageSide+x+_origin];
        pixels[size_t(y)*_side+x]=minimapColour(value);
    }
    CGImageRef cg=game_lab::createCGImageFromPremultipliedBGRA(_side,_side,pixels);
    if(!cg){[self clearTerrain];return;}
    _terrainImage=[[NSImage alloc] initWithCGImage:cg size:NSMakeSize(_side,_side)];
    CGImageRelease(cg);
    _objects.clear();_roadMarks=nil;_buildingMarks=nil;_hasCamera=NO;_pressed=NO;
    _showingMessages=NO;_cornerHovered=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    self.accessibilityLabel=[NSString stringWithFormat:@"城市小地图 %u×%u；点击或拖动移动相机，右键查看城市消息",_side,_side];
    self.needsDisplay=YES;
}

- (void)updateCamera:(const game_lab::OriginalMapCamera&)camera
             objects:(const std::vector<game_lab::OriginalMinimapObject>&)objects {
    if(!_terrainImage||!_side)return;
    _camera=camera;_hasCamera=YES;
    bool same=objects.size()==_objects.size();
    if(same)for(size_t i=0;i<objects.size();++i){
        const auto&a=objects[i];const auto&b=_objects[i];
        if(a.x!=b.x||a.y!=b.y||a.width!=b.width||a.height!=b.height||a.road!=b.road){same=false;break;}
    }
    if(!same){
        _objects=objects;_roadMarks=[NSBezierPath bezierPath];_buildingMarks=[NSBezierPath bezierPath];
        for(const auto&o:objects){
            NSBezierPath* path=o.road?_roadMarks:_buildingMarks;
            const double x=double(o.x)/_side,y=double(o.y)/_side;
            const double w=std::max(1u,o.width)/double(_side),h=std::max(1u,o.height)/double(_side);
            [path appendBezierPathWithRect:NSMakeRect(x,y,w,h)];
        }
    }
    self.needsDisplay=YES;
}

// ---- Live minimap / recent city messages toggle ---------------------------
// Original Emperor keeps the radar and the message log in the same lower-right
// box. The corner seal flips modes without moving focus away from the map.
- (NSRect)modeToggleRect {
    // Top-left seal: the China_Interface zoom-in/zoom-out pair is parked over
    // the top-right corner, so the mode toggle lives where it stays visible and
    // clickable in the real sidebar layout.
    return NSMakeRect(4.0,3.0,17.0,17.0);
}

- (NSString*)messagesAccessibilityLabel {
    if(!_recentMessages.count)return @"城市消息：暂无城市消息；右键返回小地图";
    return [NSString stringWithFormat:@"城市消息：最近 %lu 条；右键返回小地图",
        (unsigned long)_recentMessages.count];
}

- (void)updateRecentMessages:(NSArray<NSString*>*)messages {
    NSMutableArray<NSString*>* cleaned=[NSMutableArray array];
    for(id entry in messages){
        if(![entry isKindOfClass:[NSString class]])continue;
        NSString* text=[(NSString*)entry stringByTrimmingCharactersInSet:
            [NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if(text.length)[cleaned addObject:text];
    }
    // Keep a compact rolling window: the log shows the newest notices only.
    const NSUInteger limit=40;
    if(cleaned.count>limit)[cleaned removeObjectsInRange:NSMakeRange(0,cleaned.count-limit)];
    _recentMessages=[cleaned copy];
    self.toolTip=@"右键或点击左上角切换小地图 / 城市消息";
    if(_showingMessages){self.accessibilityLabel=[self messagesAccessibilityLabel];self.needsDisplay=YES;}
}

- (BOOL)showingMessages {return _showingMessages;}

- (void)toggleMessagesMode {
    _showingMessages=!_showingMessages;
    _pressed=NO;
    self.accessibilityLabel=_showingMessages?[self messagesAccessibilityLabel]
        :_side?[NSString stringWithFormat:@"城市小地图 %u×%u；点击或拖动移动相机，右键查看城市消息",_side,_side]
        :@"小地图：没有已载入的地形；右键查看城市消息";
    self.toolTip=@"右键或点击左上角切换小地图 / 城市消息";
    if(_onToggleMessages)_onToggleMessages(_showingMessages);
    self.needsDisplay=YES;
}

// A carved dark/gold frame keeps the radar crisp inside the
// China_Interface.sg3 lower-right plate instead of blending into it.
- (void)drawCarvedBorder {
    const NSRect bounds=self.bounds;
    NSBezierPath* shadow=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,0.5,0.5)];
    [[NSColor colorWithCalibratedRed:.16 green:.10 blue:.05 alpha:.96] setStroke];
    shadow.lineWidth=2.0;[shadow stroke];
    NSBezierPath* gold=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,1.5,1.5)];
    [[NSColor colorWithCalibratedRed:.94 green:.78 blue:.42 alpha:.90] setStroke];
    gold.lineWidth=1.0;[gold stroke];
}

- (void)drawModeToggle {
    const NSRect r=[self modeToggleRect];
    const CGFloat glyphRed=_cornerHovered?1.0:.86;
    const CGFloat glyphGreen=_cornerHovered?.87:.70;
    const CGFloat glyphBlue=_cornerHovered?.50:.38;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:r xRadius:2.5 yRadius:2.5];
    [[NSColor colorWithCalibratedRed:.10 green:.075 blue:.045 alpha:_cornerHovered?.95:.78] setFill];
    [plate fill];
    [[NSColor colorWithCalibratedRed:glyphRed green:glyphGreen blue:glyphBlue
        alpha:_cornerHovered?.98:.72] setStroke];
    plate.lineWidth=1.0;[plate stroke];
    // "讯" invites the message log while the radar is live; "图" returns to it.
    NSString* glyph=_showingMessages?@"图":@"讯";
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.alignment=NSTextAlignmentCenter;p.lineBreakMode=NSLineBreakByClipping;
    NSDictionary* attrs=@{
        NSFontAttributeName:[NSFont systemFontOfSize:9.0 weight:NSFontWeightSemibold],
        NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:glyphRed
            green:glyphGreen blue:glyphBlue alpha:1],
        NSParagraphStyleAttributeName:p};
    const NSSize size=[glyph sizeWithAttributes:attrs];
    [glyph drawInRect:NSMakeRect(NSMidX(r)-size.width/2.0,NSMidY(r)-size.height/2.0,
            size.width+2.0,size.height+1.0) withAttributes:attrs];
}

- (void)drawMessagesMode {
    const NSRect bounds=self.bounds;
    // Dark lacquer, warmer at the top like the original carved plates.
    NSGradient* lacquer=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:.155 green:.110 blue:.062 alpha:1]
        endingColor:[NSColor colorWithCalibratedRed:.072 green:.050 blue:.032 alpha:1]];
    [lacquer drawInRect:bounds angle:90];
    const CGFloat headerH=22.0;
    [[NSColor colorWithCalibratedRed:.225 green:.155 blue:.080 alpha:.96] setFill];
    NSRectFill(NSMakeRect(1,1,MAX(0.0,NSWidth(bounds)-2),headerH));
    [[NSColor colorWithCalibratedRed:.86 green:.68 blue:.34 alpha:.90] setFill];
    NSRectFill(NSMakeRect(1,headerH,MAX(0.0,NSWidth(bounds)-2),1));
    [[NSColor colorWithCalibratedRed:1 green:.84 blue:.44 alpha:.55] setFill];
    NSRectFill(NSMakeRect(2,3,1.5,headerH-3));
    NSMutableParagraphStyle* headerParagraph=[[NSMutableParagraphStyle alloc] init];
    headerParagraph.alignment=NSTextAlignmentCenter;
    headerParagraph.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary* headerAttrs=@{
        NSFontAttributeName:[NSFont systemFontOfSize:10.5 weight:NSFontWeightSemibold],
        NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1 green:.92 blue:.70 alpha:1],
        NSParagraphStyleAttributeName:headerParagraph};
    NSString* headerText=@"城市消息（右键返回小地图）";
    const NSSize headerSize=[headerText sizeWithAttributes:headerAttrs];
    [headerText drawInRect:NSMakeRect(24,(headerH-headerSize.height)/2.0+1.0,
            MAX(1.0,NSWidth(bounds)-34.0),headerSize.height+1.0) withAttributes:headerAttrs];
    const CGFloat left=7.0,right=MAX(left+1.0,NSWidth(bounds)-8.0);
    const CGFloat top=headerH+7.0;
    const CGFloat lineH=15.0;
    const NSInteger maxLines=MAX(1,NSInteger((NSHeight(bounds)-top-5.0)/lineH));
    NSMutableParagraphStyle* lineParagraph=[[NSMutableParagraphStyle alloc] init];
    lineParagraph.alignment=NSTextAlignmentLeft;
    lineParagraph.lineBreakMode=NSLineBreakByTruncatingTail;
    if(!_recentMessages.count){
        NSDictionary* emptyAttrs=@{
            NSFontAttributeName:[NSFont systemFontOfSize:10.5 weight:NSFontWeightMedium],
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:.88 green:.80 blue:.62 alpha:.72],
            NSParagraphStyleAttributeName:lineParagraph};
        NSString* empty=@"暂无城市消息 · 右键切换回小地图";
        const NSSize emptySize=[empty sizeWithAttributes:emptyAttrs];
        [empty drawInRect:NSMakeRect(left,NSMidY(bounds)-emptySize.height/2.0,
                right-left,emptySize.height+1.0) withAttributes:emptyAttrs];
    }else{
        const NSInteger count=MIN((NSInteger)_recentMessages.count,maxLines);
        CGFloat y=top;
        for(NSInteger n=0;n<count;++n){
            NSString* message=_recentMessages[_recentMessages.count-1-(NSUInteger)n];
            NSDictionary* attrs=@{
                NSFontAttributeName:[NSFont systemFontOfSize:10.5
                    weight:n==0?NSFontWeightSemibold:NSFontWeightRegular],
                NSForegroundColorAttributeName:n==0
                    ?[NSColor colorWithCalibratedRed:1 green:.91 blue:.66 alpha:1]
                    :[NSColor colorWithCalibratedRed:.92 green:.85 blue:.70 alpha:.88],
                NSParagraphStyleAttributeName:lineParagraph};
            NSString* line=[NSString stringWithFormat:@"%@%@",n==0?@"◆ ":@"· ",message];
            [line drawInRect:NSMakeRect(left,y,right-left,lineH) withAttributes:attrs];
            y+=lineH;
        }
        if((NSInteger)_recentMessages.count>count){
            NSDictionary* moreAttrs=@{
                NSFontAttributeName:[NSFont systemFontOfSize:10.5 weight:NSFontWeightRegular],
                NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:.86 green:.74 blue:.50 alpha:.62],
                NSParagraphStyleAttributeName:lineParagraph};
            [@"…" drawInRect:NSMakeRect(left,MIN(y,NSHeight(bounds)-lineH),right-left,lineH)
                withAttributes:moreAttrs];
        }
    }
}

- (NSRect)viewportRect {
    if(!_hasCamera||!_side)return NSZeroRect;
    const double cs=_camera.scale?double(_camera.scale):1.0;
    const double w=_camera.width?double(_camera.width):798.0;
    const double h=_camera.height?double(_camera.height):720.0;
    const double xs[4]={0,w,0,w},ys[4]={0,0,h,h};
    double minX=_side,maxX=0,minY=_side,maxY=0;
    for(int i=0;i<4;++i){
        const double dx=(xs[i]-w/2.0)/(40.0*cs);
        const double dy=(ys[i]-h/2.0)/(20.0*cs);
        const double x=_camera.centerX+(dx+dy)/2.0;
        const double y=_camera.centerY+(dy-dx)/2.0;
        minX=std::min(minX,x);maxX=std::max(maxX,x);
        minY=std::min(minY,y);maxY=std::max(maxY,y);
    }
    minX=std::clamp(minX,0.0,double(_side));maxX=std::clamp(maxX,0.0,double(_side));
    minY=std::clamp(minY,0.0,double(_side));maxY=std::clamp(maxY,0.0,double(_side));
    if(maxX<=minX)maxX=std::min(double(_side),minX+1);
    if(maxY<=minY)maxY=std::min(double(_side),minY+1);
    const double sx=self.bounds.size.width/double(_side),sy=self.bounds.size.height/double(_side);
    return NSMakeRect(minX*sx,minY*sy,(maxX-minX)*sx,(maxY-minY)*sy);
}

- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(_showingMessages){
        [self drawMessagesMode];
        [self drawCarvedBorder];
        [self drawModeToggle];
        return;
    }
    [[NSColor colorWithCalibratedRed:.12 green:.11 blue:.09 alpha:1] setFill];NSRectFill(self.bounds);
    if(_terrainImage){
        [_terrainImage drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                            fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
        [NSGraphicsContext saveGraphicsState];NSRectClip(self.bounds);
        NSAffineTransform* t=[NSAffineTransform transform];
        [t scaleXBy:self.bounds.size.width yBy:self.bounds.size.height];
        [[NSColor colorWithCalibratedRed:.90 green:.82 blue:.55 alpha:.85] setFill];
        if(_roadMarks)[[t transformBezierPath:_roadMarks] fill];
        [[NSColor colorWithCalibratedRed:.78 green:.34 blue:.22 alpha:.9] setFill];
        if(_buildingMarks)[[t transformBezierPath:_buildingMarks] fill];
        if(_hasCamera){
            NSRect r=[self viewportRect];
            NSBezierPath* p=[NSBezierPath bezierPathWithRect:r];
            [[NSColor blackColor] setStroke];p.lineWidth=3;[p stroke];
            [[NSColor whiteColor] setStroke];p.lineWidth=1;[p stroke];
        }
        [NSGraphicsContext restoreGraphicsState];
    }
    [self drawCarvedBorder];
    [self drawModeToggle];
}

// Convert an in-bounds point to an original-map coordinate. Clicks must land
// inside the minimap; drags are clamped by locateClampedAtPoint: below so the
// camera keeps tracking the map edge instead of stalling at the border.
- (void)locateAtPoint:(NSPoint)p {
    if(!_side||!NSPointInRect(p,self.bounds))return;
    [self locateClampedAtPoint:p];
}
- (void)locateClampedAtPoint:(NSPoint)p {
    const NSSize size=self.bounds.size;
    if(!_side||size.width<=0||size.height<=0)return;
    const double px=std::clamp(p.x,0.0,double(size.width));
    const double py=std::clamp(p.y,0.0,double(size.height));
    const double x=std::clamp(px/double(size.width)*double(_side),0.0,double(_side)-.001);
    const double y=std::clamp(py/double(size.height)*double(_side),0.0,double(_side)-.001);
    if(_onLocate)_onLocate(x,y);
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|
            NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseMoved:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    const BOOL hover=NSPointInRect(p,[self modeToggleRect]);
    if(hover!=_cornerHovered){_cornerHovered=hover;self.needsDisplay=YES;}
}
- (void)mouseEntered:(NSEvent*)event {[self mouseMoved:event];}
- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if(_cornerHovered){_cornerHovered=NO;self.needsDisplay=YES;}
}
- (void)mouseDown:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    // The corner seal is a mode toggle, not a camera locate: it works in both
    // the live-map and message-log modes.
    if(NSPointInRect(p,[self modeToggleRect])){
        _pressed=NO;
        [self toggleMessagesMode];
        return;
    }
    if(_showingMessages){_pressed=NO;return;}
    _pressed=NSPointInRect(p,self.bounds);
    if(_pressed)[self locateAtPoint:p];
}
- (void)mouseDragged:(NSEvent*)event {
    // Clamp while dragging: the cursor may leave the minimap and the camera
    // still follows the corresponding edge.
    if(_pressed&&!_showingMessages)
        [self locateClampedAtPoint:[self convertPoint:event.locationInWindow fromView:nil]];
}
- (void)mouseUp:(NSEvent*)event {(void)event;_pressed=NO;}
// Original Emperor swaps radar <-> messages on right-click. Left-click and
// left-drag keep their camera-locate semantics untouched.
- (void)rightMouseDown:(NSEvent*)event {(void)event;_pressed=NO;[self toggleMessagesMode];}
- (void)rightMouseUp:(NSEvent*)event {(void)event;}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    _pressed=NO;_cornerHovered=NO;
}
@end