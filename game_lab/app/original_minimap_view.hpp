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
}
@property(nonatomic,copy) void (^onLocate)(double,double);
- (void)installTerrain:(const game_lab::OriginalMapTerrain&)terrain;
- (void)clearTerrain;
- (void)updateCamera:(const game_lab::OriginalMapCamera&)camera
             objects:(const std::vector<game_lab::OriginalMinimapObject>&)objects;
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
    _hasCamera=NO;_pressed=NO;self.accessibilityLabel=@"小地图：没有已载入的地形";self.needsDisplay=YES;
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
    self.accessibilityLabel=[NSString stringWithFormat:@"城市小地图 %u×%u；点击或拖动可移动相机",_side,_side];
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
    [[NSColor colorWithCalibratedRed:.12 green:.11 blue:.09 alpha:1] setFill];NSRectFill(self.bounds);
    if(!_terrainImage)return;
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
- (void)mouseDown:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _pressed=NSPointInRect(p,self.bounds);
    if(_pressed)[self locateAtPoint:p];
}
- (void)mouseDragged:(NSEvent*)event {
    // Clamp while dragging: the cursor may leave the minimap and the camera
    // still follows the corresponding edge.
    if(_pressed)[self locateClampedAtPoint:[self convertPoint:event.locationInWindow fromView:nil]];
}
- (void)mouseUp:(NSEvent*)event {(void)event;_pressed=NO;}
- (void)rightMouseDown:(NSEvent*)event {(void)event;_pressed=NO;}
- (void)viewDidMoveToWindow {[super viewDidMoveToWindow];_pressed=NO;}
@end