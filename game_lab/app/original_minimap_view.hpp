// SPDX-License-Identifier: MIT
// HYPOTHESIS(xia-radar-palette): use the Xia map's observed contrast
// between roads, buildings and terrain until the full colour table is known.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "original_build_palette.hpp"
#include "../original_map.hpp"
#include "../cg_image_conversion.hpp"

namespace game_lab {
inline constexpr CGFloat cityMinimapUtilityClearance=3.0;
struct OriginalMinimapObject {
    uint32_t x=0,y=0,width=1,height=1;
    bool road=false,house=false;
};
}

// The 18x25 switch sits in a slightly larger hit target. Draw its own SG3
// surround, not an extra bezel on top of the carved slot.
@interface MinimapSwitchButton : ImperialChromeButton
@end
@implementation MinimapSwitchButton
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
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
    std::vector<uint32_t> _flags;
    double _minU;
    double _minV;
    double _spanU;
    double _spanV;
    size_t _activeCells;
    std::vector<game_lab::OriginalMinimapObject> _objects;
    NSBezierPath* _roadMarks;
    NSBezierPath* _buildingMarks;
    NSBezierPath* _houseMarks;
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
- (void)updateTerrainFlags:(const std::vector<uint32_t>&)fullFlags;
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
    _spanU=1.0;_spanV=1.0;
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
    // and 1225. Keep the 18x25 switch (records 1384/1385) at 1:1 pixel size
    // with its (3,2) inset rather than stretching it with window height.
    const CGFloat x=NSWidth(self.bounds)-24.0;
    _modeButton.frame=NSMakeRect(x,0,24,29);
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
    if(value&0x00080000u)return 0xff1e1c18u;          // outside the active crop
    if(value&(1u<<2))return 0xff036384u;              // water
    if(value&0x800u)return 0xff4ea0c8u;               // irrigation ditch
    if(value&(1u<<6))return 0xffdec37eu;              // road
    if(value&0x4000u)return 0xff5a554eu;              // wall
    if(value&(1u<<3))return 0xff47341bu;              // building
    if(value&(0x200u|0x800000u))return 0xff6f5c43u;   // cliff / ramp / elevation ridge
    if(value&(0x100000u|0x200000u))return 0xff7d6d5cu;// copper / iron ore
    if(value&(1u<<1))return 0xff878379u;              // rock
    if(value&(1u<<0))return 0xff325c18u;              // trees
    if(value&(0x10000u|0x40000u))return 0xffcfc08au;  // sand / salt
    if(value&(1u<<7))return 0xff8e7a3au;              // ordinary dry grass
    return 0xffa89468u;                               // bare earth
}

- (NSPoint)projectCellX:(double)x y:(double)y {
    const double spanU=_spanU>0.0?_spanU:1.0;
    const double spanV=_spanV>0.0?_spanV:1.0;
    return NSMakePoint((x-y-_minU)/spanU,(x+y-_minV)/spanV);
}

- (NSPoint)inverseNormalizedU:(double)nu v:(double)nv {
    const double uw=_minU+nu*_spanU;
    const double vw=_minV+nv*_spanV;
    return NSMakePoint((uw+vw)*0.5,(vw-uw)*0.5);
}

- (void)clearTerrain {
    _terrainImage=nil;_side=0;_origin=0;_flags.clear();
    _minU=0.0;_minV=0.0;_spanU=1.0;_spanV=1.0;_activeCells=0;
    _objects.clear();_roadMarks=nil;_buildingMarks=nil;_houseMarks=nil;
    _hasCamera=NO;_pressed=NO;_showingMessages=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    [self refreshMinimapControls];
}

- (BOOL)rebuildTerrainImage {
    if(!_side||_flags.size()!=size_t(_side)*_side)return NO;
    // Stage 53 isometric 45-degree rotated radar rasterized at 2x Retina
    // resolution for the 111x111 radarRect (matching native_minimap.hpp).
    constexpr uint32_t rasterSize=222;
    std::vector<uint32_t> pixels(size_t(rasterSize)*rasterSize,0xff1e1c18u);
    auto waterShore=[&](int ix,int iy)->bool{
        for(int d=0;d<4;++d){
            const int nx=ix+(d==0?1:d==1?-1:0),ny=iy+(d==2?1:d==3?-1:0);
            if(nx<0||ny<0||nx>=int(_side)||ny>=int(_side))continue;
            const uint32_t nf=_flags[size_t(ny)*_side+size_t(nx)];
            if(!(nf&0x00080000u)&&!(nf&(1u<<2)))return true;
        }
        return false;
    };
    for(uint32_t py=0;py<rasterSize;++py){
        const double nv=(double(py)+0.5)/double(rasterSize);
        const double vw=_minV+nv*_spanV;
        for(uint32_t px=0;px<rasterSize;++px){
            const double nu=(double(px)+0.5)/double(rasterSize);
            const double uw=_minU+nu*_spanU;
            const double fx=(uw+vw)*0.5;
            const double fy=(vw-uw)*0.5;
            const int ix=int(std::floor(fx+0.5));
            const int iy=int(std::floor(fy+0.5));
            if(ix>=0&&iy>=0&&ix<int(_side)&&iy<int(_side)){
                const uint32_t flag=_flags[size_t(iy)*_side+size_t(ix)];
                if(_activeCells==0||!(flag&0x00080000u)){
                    uint32_t col=minimapColour(flag);
                    if((flag&(1u<<2))&&waterShore(ix,iy))col=0xff4e8abdu;
                    pixels[size_t(py)*rasterSize+px]=col;
                }
            }
        }
    }
    CGImageRef cg=game_lab::createCGImageFromPremultipliedBGRA(rasterSize,rasterSize,pixels);
    if(!cg)return NO;
    _terrainImage=[[NSImage alloc] initWithCGImage:cg size:NSMakeSize(rasterSize,rasterSize)];
    CGImageRelease(cg);
    return YES;
}

- (void)installTerrain:(const game_lab::OriginalMapTerrain&)terrain {
    if(!terrain.valid()){[self clearTerrain];return;}
    const auto analysis=game_lab::analyzeOriginalMap(terrain);
    const uint32_t side=analysis.cropSupported?analysis.cropSide:game_lab::OriginalMapTerrain::storageSide;
    const uint32_t origin=analysis.cropSupported?analysis.cropOrigin:0;
    if(!side||side>game_lab::OriginalMapTerrain::storageSide){[self clearTerrain];return;}
    constexpr uint32_t storageSide=game_lab::OriginalMapTerrain::storageSide;
    std::vector<uint32_t> flags(size_t(side)*side,0u);
    double minU=1e9,minV=1e9,maxU=-1e9,maxV=-1e9;
    size_t activeCells=0;
    for(uint32_t y=0;y<side;++y){
        for(uint32_t x=0;x<side;++x){
            const uint32_t value=terrain.flags[size_t(y+origin)*storageSide+x+origin];
            flags[size_t(y)*side+x]=value;
            if(value&0x00080000u)continue;
            ++activeCells;
            const double u=double(x)-double(y);
            const double v=double(x)+double(y);
            minU=std::min(minU,u-1.0);
            maxU=std::max(maxU,u+1.0);
            minV=std::min(minV,v-1.0);
            maxV=std::max(maxV,v+1.0);
        }
    }
    if(activeCells==0){
        minU=-double(side);
        maxU=double(side);
        minV=-1.0;
        maxV=2.0*double(side)-1.0;
    }
    _side=side;_origin=origin;_flags=std::move(flags);
    _minU=minU;_minV=minV;_spanU=std::max(1.0,maxU-minU);_spanV=std::max(1.0,maxV-minV);_activeCells=activeCells;
    if(![self rebuildTerrainImage]){[self clearTerrain];return;}
    _objects.clear();_roadMarks=nil;_buildingMarks=nil;_houseMarks=nil;_hasCamera=NO;_pressed=NO;
    _showingMessages=NO;
    if(_onToggleMessages)_onToggleMessages(NO);
    [self refreshMinimapControls];
}

- (void)updateTerrainFlags:(const std::vector<uint32_t>&)fullFlags {
    constexpr uint32_t storageSide=game_lab::OriginalMapTerrain::storageSide;
    if(!_side||_flags.size()!=size_t(_side)*_side||fullFlags.size()!=size_t(storageSide)*storageSide)return;
    bool changed=false;
    for(uint32_t y=0;y<_side;++y){
        const size_t srcRow=size_t(y+_origin)*storageSide+_origin;
        const size_t dstRow=size_t(y)*_side;
        for(uint32_t x=0;x<_side;++x){
            const uint32_t v=fullFlags[srcRow+x];
            if(_flags[dstRow+x]!=v){_flags[dstRow+x]=v;changed=true;}
        }
    }
    if(!changed)return;
    if([self rebuildTerrainImage])self.needsDisplay=YES;
}

- (void)updateCamera:(const game_lab::OriginalMapCamera&)camera
             objects:(const std::vector<game_lab::OriginalMinimapObject>&)objects {
    if(!_terrainImage||!_side)return;
    _camera=camera;_hasCamera=YES;
    bool same=objects.size()==_objects.size();
    if(same)for(size_t i=0;i<objects.size();++i){
        const auto&a=objects[i];const auto&b=_objects[i];
        if(a.x!=b.x||a.y!=b.y||a.width!=b.width||a.height!=b.height||a.road!=b.road||a.house!=b.house){same=false;break;}
    }
    if(!same){
        _objects=objects;_roadMarks=[NSBezierPath bezierPath];_buildingMarks=[NSBezierPath bezierPath];_houseMarks=[NSBezierPath bezierPath];
        for(const auto&o:objects){
            NSBezierPath* path=o.road?_roadMarks:o.house?_houseMarks:_buildingMarks;
            const double x=double(o.x),y=double(o.y);
            const double w=double(std::max(1u,o.width)),h=double(std::max(1u,o.height));
            [path moveToPoint:[self projectCellX:x y:y]];
            [path lineToPoint:[self projectCellX:x+w y:y]];
            [path lineToPoint:[self projectCellX:x+w y:y+h]];
            [path lineToPoint:[self projectCellX:x y:y+h]];
            [path closePath];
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
    auto camera=_camera;
    if(!camera.width)camera.width=798;
    if(!camera.height)camera.height=720;
    double effScale=game_lab::originalMapEffectiveScale(camera);
    if(!(effScale>0.0)||!std::isfinite(effScale))effScale=1.0;
    const double spanU=_spanU>0.0?_spanU:1.0;
    const double spanV=_spanV>0.0?_spanV:1.0;
    const NSPoint mid=[self projectCellX:camera.centerX y:camera.centerY];
    const double rx=double(camera.width)/(80.0*effScale*spanU);
    const double ry=double(camera.height)/(40.0*effScale*spanV);
    double left=std::clamp(mid.x-rx,0.0,1.0);
    double right=std::clamp(mid.x+rx,0.0,1.0);
    double top=std::clamp(mid.y-ry,0.0,1.0);
    double bottom=std::clamp(mid.y+ry,0.0,1.0);
    const NSRect radar=[self radarRect];
    const double minW=NSWidth(radar)>0.0?std::min(1.0,2.0/NSWidth(radar)):0.0;
    const double minH=NSHeight(radar)>0.0?std::min(1.0,2.0/NSHeight(radar)):0.0;
    if(right-left<minW){
        const double cx=std::clamp(mid.x,minW*0.5,1.0-minW*0.5);
        left=cx-minW*0.5;right=cx+minW*0.5;
    }
    if(bottom-top<minH){
        const double cy=std::clamp(mid.y,minH*0.5,1.0-minH*0.5);
        top=cy-minH*0.5;bottom=cy+minH*0.5;
    }
    return NSMakeRect(NSMinX(radar)+left*NSWidth(radar),
                      NSMinY(radar)+top*NSHeight(radar),
                      (right-left)*NSWidth(radar),
                      (bottom-top)*NSHeight(radar));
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
        [[NSColor colorWithSRGBRed:.12 green:.08 blue:.04 alpha:1] setFill];
        if(_buildingMarks)[[t transformBezierPath:_buildingMarks] fill];
        [[NSColor colorWithSRGBRed:.91 green:.31 blue:.14 alpha:1] setFill];
        if(_houseMarks)[[t transformBezierPath:_houseMarks] fill];
        if(_hasCamera){
            NSRect r=NSInsetRect(NSIntegralRect([self viewportRect]),.5,.5);
            NSBezierPath* p=[NSBezierPath bezierPathWithRect:r];
            [NSColor.whiteColor setStroke];p.lineWidth=1;[p stroke];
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
    const double nu=px/double(size.width);
    const double nv=py/double(size.height);
    const NSPoint inv=[self inverseNormalizedU:nu v:nv];
    double x=std::clamp(inv.x,0.0,double(_side)-0.001);
    double y=std::clamp(inv.y,0.0,double(_side)-0.001);
    if(_activeCells>0&&_flags.size()==size_t(_side)*_side){
        const int ix=int(std::floor(x+0.5));
        const int iy=int(std::floor(y+0.5));
        const bool onMap=ix>=0&&iy>=0&&ix<int(_side)&&iy<int(_side)&&
            !(_flags[size_t(iy)*_side+size_t(ix)]&0x00080000u);
        if(!onMap){
            double best=std::numeric_limits<double>::infinity();
            double bestX=x,bestY=y;
            for(uint32_t cy=0;cy<_side;++cy){
                for(uint32_t cx=0;cx<_side;++cx){
                    if(_flags[size_t(cy)*_side+size_t(cx)]&0x00080000u)continue;
                    const double dx=double(cx)-x;
                    const double dy=double(cy)-y;
                    const double d=dx*dx+dy*dy;
                    if(d<best){best=d;bestX=double(cx);bestY=double(cy);}
                }
            }
            if(std::isfinite(best)){x=bestX;y=bestY;}
        }
    }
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