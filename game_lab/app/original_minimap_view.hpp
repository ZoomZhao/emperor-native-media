// SPDX-License-Identifier: MIT
// Live top-down minimap for original-city playback. Terrain colours are an
// authored diagnostic palette, never a claim about the original minimap art.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "original_build_palette.hpp"
#include "../original_map.hpp"
#include "../cg_image_conversion.hpp"

namespace game_lab {
inline constexpr CGFloat cityMinimapUtilityClearance=3.0;
struct OriginalMinimapObject {
    uint32_t x=0,y=0,width=1,height=1;
    bool road=false;
};
}

// The 18x25 switch sits in a slightly larger hit target. Draw its own SG3
// surround, not an extra bezel on top of the carved slot.
@interface MinimapSwitchButton : ImperialChromeButton
@end
@implementation MinimapSwitchButton
- (void)drawRect:(NSRect)dirty {
    if(!self.faceArt){[super drawRect:dirty];return;}
    [self.faceArt drawInRect:NSInsetRect(self.bounds,3,2) fromRect:NSZeroRect
        operation:NSCompositingOperationSourceOver fraction:_pressed?.65:1
        respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
    if(_hovered){
        [[NSColor colorWithCalibratedRed:1 green:.86 blue:.49 alpha:.92] setStroke];
        [NSBezierPath strokeRect:NSInsetRect(self.bounds,3.5,2.5)];
    }
}
@end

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
    NSImage* _mapArt;
    NSImage* _messageArt;
    NSUInteger _messageIndex;
    BOOL _showingMessages;
    NSArray<NSString*>* _recentMessages;
    NSArray<NSString*>* _recentMessageKeys;
}
@property(nonatomic,copy) void (^onLocate)(double,double);
@property(nonatomic,copy) void (^onToggleMessages)(BOOL showingMessages);
@property(nonatomic,readonly) ImperialChromeButton* modeButton;
@property(nonatomic,readonly) ImperialChromeButton* previousButton;
@property(nonatomic,readonly) ImperialChromeButton* nextButton;
- (void)installMapArt:(NSImage*)mapArt messageArt:(NSImage*)messageArt;
- (void)installTerrain:(const game_lab::OriginalMapTerrain&)terrain;
- (void)clearTerrain;
- (void)updateCamera:(const game_lab::OriginalMapCamera&)camera
             objects:(const std::vector<game_lab::OriginalMinimapObject>&)objects;
// Recent city notices for the toggled message log. Messages arrive in
// chronological order; the log initially shows the newest. Passing an empty
// array restores the "暂无城市消息" placeholder.
- (void)updateRecentMessages:(NSArray<NSString*>*)messages;
- (void)updateRecentMessages:(NSArray<NSString*>*)messages keys:(NSArray<NSString*>*)keys;
- (BOOL)showingMessages;
- (NSRect)radarRect;
- (void)toggleMessagesMode;
@end

@implementation OriginalCityMinimapView
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (BOOL)acceptsFirstResponder {return NO;}

- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(!self)return nil;
    _modeButton=[[MinimapSwitchButton alloc] initWithFrame:NSZeroRect];
    _previousButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _nextButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _modeButton.accessibilityIdentifier=@"original-minimap-toggle";
    _previousButton.accessibilityIdentifier=@"original-minimap-earlier";
    _nextButton.accessibilityIdentifier=@"original-minimap-later";
    _previousButton.title=@"▲";_nextButton.title=@"▼";
    _previousButton.accessibilityLabel=_previousButton.toolTip=@"上一条消息";
    _nextButton.accessibilityLabel=_nextButton.toolTip=@"下一条消息";
    __weak OriginalCityMinimapView* weakSelf=self;
    for(ImperialChromeButton* button in @[_modeButton,_previousButton,_nextButton]){
        button.target=self;button.action=@selector(selectMinimapControl:);
        button.onContextHelp=^{[weakSelf toggleMessagesMode];};
        [self addSubview:button];
    }
    [self layoutMinimapControls];
    [self refreshMinimapControls];
    return self;
}
- (void)installMapArt:(NSImage*)mapArt messageArt:(NSImage*)messageArt {
    _mapArt=mapArt;_messageArt=messageArt;
    [self refreshMinimapControls];
}
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self layoutMinimapControls];
}
- (void)layoutMinimapControls {
    // China_Interface 1383 matches 450/450 pixels at (202,2) of both 1224
    // and 1225. The live panel crops three points on each side.
    const CGFloat scale=(NSHeight(self.bounds)+48.0)/310.0;
    const CGFloat x=NSWidth(self.bounds)-24.0;
    _modeButton.frame=NSMakeRect(x,0,24,std::round(25*scale)+4);
    _previousButton.frame=NSMakeRect(x+2,NSMaxY(_modeButton.frame)+1,20,20);
    _nextButton.frame=NSMakeRect(x+2,NSHeight(self.bounds)-24,20,20);
}
- (void)selectMinimapControl:(NSButton*)sender {
    if(sender==_modeButton){[self toggleMessagesMode];return;}
    if(!_showingMessages||!sender.enabled)return;
    if(sender==_previousButton&&_messageIndex>0)--_messageIndex;
    if(sender==_nextButton&&_messageIndex+1<_recentMessages.count)++_messageIndex;
    [self refreshMinimapControls];
}
- (void)refreshMinimapControls {
    _modeButton.title=_showingMessages?@"图":@"讯";
    _modeButton.faceArt=_showingMessages?_mapArt:_messageArt;
    _modeButton.accessibilityLabel=_modeButton.toolTip=_showingMessages?@"返回小地图（也可右键）":@"查看城市消息（也可右键）";
    _modeButton.needsDisplay=YES;
    _previousButton.hidden=_nextButton.hidden=!_showingMessages;
    _previousButton.enabled=_messageIndex>0;
    _nextButton.enabled=_messageIndex+1<_recentMessages.count;
    self.toolTip=@"点击右上角按钮或右键切换小地图与城市消息";
    if(_showingMessages){
        self.accessibilityLabel=_recentMessages.count
            ?[NSString stringWithFormat:@"城市消息 %lu/%lu：%@",(unsigned long)_messageIndex+1,
              (unsigned long)_recentMessages.count,_recentMessages[_messageIndex]]
            :@"城市消息：暂无城市消息";
    }else{
        self.accessibilityLabel=_side?[NSString stringWithFormat:@"城市小地图 %u×%u；点击或拖动移动相机",_side,_side]
                                      :@"小地图：没有已载入的地形";
    }
    self.needsDisplay=YES;
}

static uint32_t minimapColour(uint32_t value) {
    if(value&0x00080000u)return 0x00000000u;          // outside the active crop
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
    _hasCamera=NO;_pressed=NO;_showingMessages=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    [self refreshMinimapControls];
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
    _showingMessages=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    [self refreshMinimapControls];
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
// EmperorManual.pdf pp.10,16,19: right-click or the upper-right switch,
// one condensed message at a time, with arrows down the right edge.
- (void)updateRecentMessages:(NSArray<NSString*>*)messages {
    [self updateRecentMessages:messages keys:@[]];
}
- (void)updateRecentMessages:(NSArray<NSString*>*)messages keys:(NSArray<NSString*>*)keys {
    NSMutableArray<NSString*>* cleaned=[NSMutableArray array];
    NSMutableArray<NSString*>* cleanedKeys=[NSMutableArray array];
    NSMutableDictionary<NSString*,NSNumber*>* occurrences=[NSMutableDictionary dictionary];
    const BOOL hasKeys=messages.count==keys.count;
    for(NSUInteger i=0;i<messages.count;++i){
        id entry=messages[i];
        if(![entry isKindOfClass:[NSString class]])continue;
        NSString* text=[(NSString*)entry stringByTrimmingCharactersInSet:
            [NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if(!text.length)continue;
        [cleaned addObject:text];
        if(hasKeys)[cleanedKeys addObject:keys[i]];
        else {
            const NSUInteger n=occurrences[text].unsignedIntegerValue;
            occurrences[text]=@(n+1);
            [cleanedKeys addObject:[NSString stringWithFormat:@"compat-%lu:%@",(unsigned long)n,text]];
        }
    }
    const NSUInteger limit=40;
    if(cleaned.count>limit){
        const NSRange expired=NSMakeRange(0,cleaned.count-limit);
        [cleaned removeObjectsInRange:expired];[cleanedKeys removeObjectsInRange:expired];
    }
    if([_recentMessages isEqualToArray:cleaned]&&[_recentMessageKeys isEqualToArray:cleanedKeys])return;
    const BOOL browsing=_showingMessages&&_messageIndex+1<_recentMessages.count;
    if(browsing){
        const NSUInteger found=[cleanedKeys indexOfObject:_recentMessageKeys[_messageIndex]];
        _messageIndex=found==NSNotFound?0:found;
    }else _messageIndex=cleaned.count?cleaned.count-1:0;
    _recentMessages=[cleaned copy];_recentMessageKeys=[cleanedKeys copy];
    [self refreshMinimapControls];
}

- (BOOL)showingMessages {return _showingMessages;}

- (void)toggleMessagesMode {
    _showingMessages=!_showingMessages;
    _messageIndex=_recentMessages.count?_recentMessages.count-1:0;
    _pressed=NO;
    [self refreshMinimapControls];
    if(_onToggleMessages)_onToggleMessages(_showingMessages);
}

// HYPOTHESIS(minimap-message-layout): retain the SG3 wood and its right-hand
// rail. Message typography, edge behaviour and arrow faces are native choices.
- (void)drawMessagesMode {
    const NSRect panel=NSMakeRect(14,2,MAX(1.,NSMinX(_modeButton.frame)-15),MAX(1.,NSHeight(self.bounds)-4));
    [[NSColor colorWithCalibratedRed:.10 green:.055 blue:.025 alpha:.65] setFill];
    NSRectFill(panel);
    const NSRect text=NSInsetRect(panel,10,10);
    NSColor* gold=[NSColor colorWithCalibratedRed:.97 green:.80 blue:.48 alpha:1];
    NSDictionary* title=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold],
                          NSForegroundColorAttributeName:gold};
    [@"城市消息" drawAtPoint:text.origin withAttributes:title];
    if(_recentMessages.count){
        NSString* position=[NSString stringWithFormat:@"%lu / %lu",(unsigned long)_messageIndex+1,
                            (unsigned long)_recentMessages.count];
        [position drawAtPoint:NSMakePoint(NSMaxX(text)-[position sizeWithAttributes:title].width,NSMinY(text))
               withAttributes:title];
    }
    [[gold colorWithAlphaComponent:.52] setFill];
    NSRectFill(NSMakeRect(NSMinX(text),NSMinY(text)+22,NSWidth(text),1));
    NSString* line=_recentMessages.count?_recentMessages[_messageIndex]:@"暂无城市消息";
    NSMutableParagraphStyle* paragraph=[[NSMutableParagraphStyle alloc] init];
    paragraph.lineSpacing=4;
    [line drawWithRect:NSMakeRect(NSMinX(text),NSMinY(text)+32,NSWidth(text),MAX(1.,NSHeight(text)-32))
               options:NSStringDrawingUsesLineFragmentOrigin|NSStringDrawingTruncatesLastVisibleLine
            attributes:@{NSFontAttributeName:[NSFont systemFontOfSize:13.0 weight:NSFontWeightMedium],
                         NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1 green:.92 blue:.75 alpha:1],
                         NSParagraphStyleAttributeName:paragraph}];
}

// DATA1024 at 1024×768: 111×111 content beginning at (853,542)
// (docs/SG3.md Stage 53). The surrounding lower wood panel stays visible
// and keeps the full right-click target for the city message log.
- (NSRect)radarRect {
    const NSRect b=self.bounds;
    const CGFloat size=std::max(1.0,std::min({111.0,NSWidth(b)-8.0,NSHeight(b)-8.0}));
    const CGFloat x=std::round(NSMidX(b)-size/2.0-2.5);
    // Register the radar to the wood plate, not the top 3pt trim of its
    // click surface that makes room for the original utility icons.
    constexpr CGFloat clearance=game_lab::cityMinimapUtilityClearance;
    const CGFloat y=NSMinY(b)+std::clamp(std::round(84.0*(NSHeight(b)+clearance)/262.0)-clearance,
        0.0,std::max(0.0,NSHeight(b)-size));
    return NSMakeRect(x,y,size,size);
}
- (NSRect)accessibilityFrame {
    if(_showingMessages||!self.window)return [super accessibilityFrame];
    return [self.window convertRectToScreen:[self convertRect:[self radarRect] toView:nil]];
}
- (NSRect)viewportRect {
    if(!_hasCamera||!_side)return NSZeroRect;
    const double effective=game_lab::originalMapEffectiveScale(_camera);
    const double cs=effective>0?effective:1.0;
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
    const NSRect radar=[self radarRect];
    const double sx=NSWidth(radar)/double(_side),sy=NSHeight(radar)/double(_side);
    return NSMakeRect(NSMinX(radar)+minX*sx,NSMinY(radar)+minY*sy,(maxX-minX)*sx,(maxY-minY)*sy);
}

- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(_showingMessages){
        [self drawMessagesMode];
        return;
    }
    if(_terrainImage){
        const NSRect radar=[self radarRect];
        [_terrainImage drawInRect:radar fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                            fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
        [NSGraphicsContext saveGraphicsState];NSRectClip(radar);
        NSAffineTransform* t=[NSAffineTransform transform];
        [t translateXBy:NSMinX(radar) yBy:NSMinY(radar)];
        [t scaleXBy:NSWidth(radar) yBy:NSHeight(radar)];
        [[NSColor colorWithCalibratedRed:.90 green:.82 blue:.55 alpha:.85] setFill];
        if(_roadMarks)[[t transformBezierPath:_roadMarks] fill];
        [[NSColor colorWithCalibratedRed:.78 green:.34 blue:.22 alpha:.9] setFill];
        if(_buildingMarks)[[t transformBezierPath:_buildingMarks] fill];
        if(_hasCamera){
            // Original Emperor marks the visible camera window with one crisp
            // red outline, not a thick black/white double box.
            NSRect r=[self viewportRect];
            NSBezierPath* p=[NSBezierPath bezierPathWithRect:r];
            [[NSColor colorWithCalibratedRed:.92 green:.18 blue:.12 alpha:.96] setStroke];
            p.lineWidth=1.5;[p stroke];
        }
        [NSGraphicsContext restoreGraphicsState];
    }
}

// Convert an in-bounds point to an original-map coordinate. Clicks must land
// inside the minimap; drags are clamped by locateClampedAtPoint: below so the
// camera keeps tracking the map edge instead of stalling at the border.
- (void)locateAtPoint:(NSPoint)p {
    if(!_side||!NSPointInRect(p,[self radarRect]))return;
    [self locateClampedAtPoint:p];
}
- (void)locateClampedAtPoint:(NSPoint)p {
    const NSRect radar=[self radarRect];
    const NSSize size=radar.size;
    if(!_side||size.width<=0||size.height<=0)return;
    const double px=std::clamp(p.x-NSMinX(radar),0.0,double(size.width));
    const double py=std::clamp(p.y-NSMinY(radar),0.0,double(size.height));
    const double x=std::clamp(px/double(size.width)*double(_side),0.0,double(_side)-.001);
    const double y=std::clamp(py/double(size.height)*double(_side),0.0,double(_side)-.001);
    if(_onLocate)_onLocate(x,y);
}
- (void)mouseDown:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    // Message text and control clicks must never relocate the camera.
    if(_showingMessages){_pressed=NO;return;}
    _pressed=NSPointInRect(p,[self radarRect]);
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
    _pressed=NO;
}
@end