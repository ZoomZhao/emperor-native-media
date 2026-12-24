// SPDX-License-Identifier: MIT
// Categorised construction palette used by original-city playback. DATA1024
// exposes a vertical ministry/category strip beside an in-place building grid;
// this view mirrors that layout with an authored AppKit tab strip. Category
// selection still feeds the existing construction-tool popup so placement
// semantics stay unchanged.
#pragma once
#import <AppKit/AppKit.h>
#include "../original_building_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The interface archive stores *complete*, opaque faces. A 33x33 utility
// doesn't become a 54x53 building plate merely because it has a larger hit
// target. Keep its authored matte and let the actual cabinet show around it.
// Snap to whole points, never enlarge a face, and do not crop or colour-key.
static NSRect drawOriginalControlArt(NSImage* art,NSRect box,CGFloat opacity,
                                     NSImageInterpolation interpolation=NSImageInterpolationNone){
    const NSSize src=art.size;
    if(src.width<=0||src.height<=0||NSWidth(box)<1||NSHeight(box)<1)return NSZeroRect;
    const CGFloat scale=std::min({1.0,std::floor(NSWidth(box))/src.width,std::floor(NSHeight(box))/src.height});
    const CGFloat w=MAX(1.0,std::round(src.width*scale)),h=MAX(1.0,std::round(src.height*scale));
    const NSRect face=NSMakeRect(std::floor(NSMidX(box)-w*.5),std::floor(NSMidY(box)-h*.5),w,h);
    [art drawInRect:face fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
        fraction:opacity respectFlipped:YES hints:@{NSImageHintInterpolation:@(interpolation)}];
    return face;
}

#ifndef IMPERIAL_CENTERED_CELL_DEFINED
#define IMPERIAL_CENTERED_CELL_DEFINED
// Vertically centers single- or multi-line CJK/Latin text inside fixed-height
// NSTextFields and NSTableView text cells while preserving NSTextField* type.
@interface ImperialCenteredTextFieldCell : NSTextFieldCell
@property(nonatomic) CGFloat horizontalInset;
@end
@implementation ImperialCenteredTextFieldCell
- (NSRect)imperialCenteredRectForBounds:(NSRect)bounds {
    NSRect inset=NSInsetRect(bounds,self.horizontalInset,0.0);
    if(NSWidth(inset)<1.0)inset=NSMakeRect(NSMinX(bounds),NSMinY(bounds),MAX(1.0,NSWidth(bounds)),NSHeight(bounds));
    const NSSize textSize=[self cellSizeForBounds:NSMakeRect(0.0,0.0,NSWidth(inset),4096.0)];
    if(textSize.height>0.0&&textSize.height+0.5<NSHeight(inset)){
        const CGFloat dy=std::floor((NSHeight(inset)-textSize.height)*0.5);
        inset.origin.y+=dy;
        inset.size.height=std::min(NSHeight(bounds),std::ceil(textSize.height)+1.0);
    }
    return inset;
}
- (NSRect)titleRectForBounds:(NSRect)theRect {
    return [self imperialCenteredRectForBounds:[super titleRectForBounds:theRect]];
}
- (void)drawInteriorWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    [super drawInteriorWithFrame:[self imperialCenteredRectForBounds:cellFrame] inView:controlView];
}
@end

static inline void ImperialInstallCenteredCell(NSTextField* field,CGFloat horizontalInset=0.0){
    if(!field)return;
    NSString* value=field.stringValue?:@"";
    NSFont* font=field.font;
    NSColor* color=field.textColor;
    NSTextAlignment align=field.alignment;
    NSLineBreakMode lb=field.lineBreakMode;
    BOOL wraps=field.cell.wraps;
    NSInteger maxLines=field.maximumNumberOfLines;
    ImperialCenteredTextFieldCell* cell=[[ImperialCenteredTextFieldCell alloc] initTextCell:value];
    cell.horizontalInset=horizontalInset;
    cell.editable=NO;cell.selectable=NO;cell.bordered=NO;cell.bezeled=NO;cell.drawsBackground=NO;
    cell.font=font;cell.textColor=color;cell.alignment=align;cell.lineBreakMode=lb;
    cell.wraps=wraps;
    field.cell=cell;
    field.maximumNumberOfLines=maxLines;
}
#endif

// The native plate is for text controls or missing art only. Keep synchronous
// mouseDown/mouseUp for both real clicks and the AppKit test driver.
@interface ImperialChromeButton : NSButton {
    BOOL _hovered;
    BOOL _pressed;
    NSTrackingArea* _hoverTracking;
}
// Original button face; the action name lives in the tooltip and AX label.
@property(nonatomic,strong) NSImage* faceArt;
@property(nonatomic,strong) NSImage* faceArtHover;
@property(nonatomic,strong) NSImage* faceArtSelected;
@property(nonatomic,strong) NSImage* faceArtDisabled;
@property(nonatomic) CGFloat chromeFontSize;
@property(nonatomic) BOOL plainMinistryTitle;
// Highlights primary call-to-action plates ("开始战役", "确定", "继续", etc.)
// with a gilded bronze-amber fill and double border so primary vs secondary
// dialog actions have clear visual hierarchy.
@property(nonatomic) BOOL prominent;
// Optional secondary hint revealed on hover (for example "点击查看报告" on the
// active ministry heading). Nil keeps the plain centred/single-line label.
@property(nonatomic,copy) NSString* hoverHint;
@property(nonatomic,copy) void (^onContextHelp)(void);
@end

@implementation ImperialChromeButton
- (BOOL)isOpaque {return NO;}
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        [self setButtonType:NSButtonTypeMomentaryPushIn];
        self.bezelStyle=NSBezelStyleSmallSquare;
        self.focusRingType=NSFocusRingTypeNone;
        self.chromeFontSize=11.0;
        self.font=[NSFont systemFontOfSize:11.0 weight:NSFontWeightSemibold];
    }
    return self;
}
- (void)setProminent:(BOOL)prominent {
    _prominent=prominent;
    self.needsDisplay=YES;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    _hovered=NO;_pressed=NO;self.needsDisplay=YES;
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    if(!enabled){_hovered=NO;_pressed=NO;}
    self.needsDisplay=YES;
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;_pressed=NO;self.needsDisplay=YES;}
- (void)rightMouseDown:(NSEvent*)event {
    if(self.onContextHelp){self.onContextHelp();return;}
    [super rightMouseDown:event];
}
- (void)mouseDown:(NSEvent*)event {
    if(!self.enabled)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _pressed=NSPointInRect(p,self.bounds);self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const BOOL wasPressed=_pressed;_pressed=NO;self.needsDisplay=YES;
    if(!wasPressed||!self.enabled)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(NSPointInRect(p,self.bounds))[self sendAction:self.action to:self.target];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL pressed=_pressed||self.highlighted;
    const BOOL selected=self.state==NSControlStateValueOn;
    const BOOL lit=active&&(_hovered||pressed||selected);
    if(self.plainMinistryTitle){
        NSMutableParagraphStyle* paragraph=[[NSMutableParagraphStyle alloc] init];
        paragraph.alignment=NSTextAlignmentCenter;
        paragraph.lineBreakMode=NSLineBreakByTruncatingTail;
        NSDictionary* style=@{NSFontAttributeName:[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold],
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1 green:lit?.93:.78 blue:lit?.62:.21 alpha:active?1:.45],
            NSParagraphStyleAttributeName:paragraph};
        NSString* label=active&&_hovered&&self.hoverHint.length?self.hoverHint:self.title;
        const CGFloat h=[label sizeWithAttributes:style].height;
        [label drawInRect:NSMakeRect(2,std::floor((NSHeight(self.bounds)-h)*.5),
            MAX(1.0,NSWidth(self.bounds)-4),h+1) withAttributes:style];
        return;
    }
    if(self.faceArt&&!self.title.length){
        NSImage* art=!active?(self.faceArtDisabled?:self.faceArt)
            :(pressed||selected)&&self.faceArtSelected?self.faceArtSelected
            :lit&&self.faceArtHover?self.faceArtHover:self.faceArt;
        // A rack action without a disabled record must not go blank.
        drawOriginalControlArt(art,self.bounds,active||self.faceArtDisabled?1.0:.40);
        return;
    }
    const BOOL cta=self.prominent&&active;
    const CGFloat radius=NSHeight(self.bounds)>=30.0?4.0:3.0;
    NSColor *top=nil,*bottom=nil;
    if(!active){
        top=[NSColor colorWithCalibratedRed:.145 green:.104 blue:.060 alpha:.55];
        bottom=[NSColor colorWithCalibratedRed:.095 green:.066 blue:.038 alpha:.55];
    }else if(cta){
        if(pressed){
            top=[NSColor colorWithCalibratedRed:.40 green:.24 blue:.075 alpha:1];
            bottom=[NSColor colorWithCalibratedRed:.24 green:.135 blue:.042 alpha:1];
        }else if(_hovered||selected){
            top=[NSColor colorWithCalibratedRed:.58 green:.365 blue:.115 alpha:1];
            bottom=[NSColor colorWithCalibratedRed:.34 green:.195 blue:.058 alpha:1];
        }else{
            top=[NSColor colorWithCalibratedRed:.48 green:.295 blue:.092 alpha:1];
            bottom=[NSColor colorWithCalibratedRed:.265 green:.148 blue:.046 alpha:1];
        }
    }else{
        CGFloat red=.195,green=.126,blue=.062;
        if(pressed){red=.285;green=.180;blue=.076;}
        else if(selected){red=.315;green=.198;blue=.082;}
        else if(_hovered){red=.255;green=.165;blue=.076;}
        top=[NSColor colorWithCalibratedRed:red*1.20 green:green*1.20 blue:blue*1.15 alpha:1];
        bottom=[NSColor colorWithCalibratedRed:red*.72 green:green*.72 blue:blue*.72 alpha:1];
    }
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.6,0.6)
        xRadius:radius yRadius:radius];
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:top endingColor:bottom];
    [gradient drawInBezierPath:plate angle:self.isFlipped?90.0:-90.0];
    if(cta||selected){
        NSBezierPath* inner=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,2.4,2.4)
            xRadius:MAX(1.5,radius-1.5) yRadius:MAX(1.5,radius-1.5)];
        [[NSColor colorWithCalibratedRed:1.0 green:.88 blue:.52 alpha:lit?.36:.24] setStroke];
        inner.lineWidth=0.8;[inner stroke];
    }
    NSColor* gold=cta
        ?(lit?[NSColor colorWithCalibratedRed:1 green:.91 blue:.58 alpha:1]
             :[NSColor colorWithCalibratedRed:.95 green:.77 blue:.39 alpha:.98])
        :(lit?[NSColor colorWithCalibratedRed:1 green:.86 blue:.49 alpha:1]
             :[NSColor colorWithCalibratedRed:.78 green:.60 blue:.30 alpha:active?.88:.32]);
    [gold setStroke];
    plate.lineWidth=cta?(lit?1.7:1.35):(lit?1.5:1.0);
    [plate stroke];
    const CGFloat hiY=self.isFlipped?1.5:(NSHeight(self.bounds)-2.5);
    [[NSColor colorWithCalibratedRed:1.0 green:.86 blue:.48 alpha:cta?.42:(active?.26:.10)] setFill];
    NSRectFillUsingOperation(NSMakeRect(4,hiY,MAX(0.0,NSWidth(self.bounds)-8),1),NSCompositingOperationSourceOver);
    if(self.title.length){
        const BOOL showHint=active&&_hovered&&self.hoverHint.length>0;
        NSString* label=showHint?self.hoverHint:self.title;
        NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
        style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
        NSShadow* shadow=[[NSShadow alloc] init];
        shadow.shadowColor=[NSColor colorWithCalibratedWhite:0 alpha:active?.62:.25];
        shadow.shadowOffset=NSMakeSize(0,self.isFlipped?1:-1);
        shadow.shadowBlurRadius=1.0;
        NSDictionary* attrs=@{
            NSFontAttributeName:[NSFont systemFontOfSize:showHint?9.5:self.chromeFontSize
                weight:showHint?NSFontWeightMedium:(cta?NSFontWeightBold:NSFontWeightSemibold)],
            NSForegroundColorAttributeName:showHint
                ?[NSColor colorWithCalibratedRed:1 green:.88 blue:.55 alpha:.92]
                :cta?[NSColor colorWithCalibratedRed:1 green:.96 blue:.82 alpha:1]
                :lit?[NSColor colorWithCalibratedRed:1 green:.95 blue:.75 alpha:1]
                    :[NSColor colorWithCalibratedRed:.95 green:.87 blue:.66 alpha:active?1:.40],
            NSParagraphStyleAttributeName:style,
            NSShadowAttributeName:shadow};
        const NSSize ts=[label sizeWithAttributes:attrs];
        const CGFloat pressShift=pressed?(self.isFlipped?0.5:-0.5):0.0;
        const CGFloat y=std::round((NSHeight(self.bounds)-ts.height)*0.5)+pressShift;
        [label drawInRect:NSMakeRect(4.0,y,MAX(1.0,NSWidth(self.bounds)-8.0),ts.height+2.0)
                withAttributes:attrs];
    }
}
@end

// Imperial lacquer pop-up used for the map overlay selector, campaign
// difficulty selector, and modal trade/gift selectors.
@interface ImperialPopUpButton : NSPopUpButton {
    BOOL _hovered;
    NSTrackingArea* _hoverTracking;
}
@end
@implementation ImperialPopUpButton
- (void)imperialConfigurePopUp {
    self.focusRingType=NSFocusRingTypeNone;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    if(self.menu)self.menu.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
}
- (instancetype)initWithFrame:(NSRect)buttonFrame pullsDown:(BOOL)flag {
    if((self=[super initWithFrame:buttonFrame pullsDown:flag]))[self imperialConfigurePopUp];
    return self;
}
- (instancetype)initWithFrame:(NSRect)frameRect {
    if((self=[super initWithFrame:frameRect]))[self imperialConfigurePopUp];
    return self;
}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    _hovered=NO;self.needsDisplay=YES;
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;self.needsDisplay=YES;}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL lit=active&&(_hovered||self.highlighted);
    const CGFloat radius=NSHeight(self.bounds)>=28.0?4.0:3.0;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.6,0.6)
        xRadius:radius yRadius:radius];
    NSColor* top=!active?[NSColor colorWithCalibratedRed:.15 green:.105 blue:.06 alpha:.55]
        :lit?[NSColor colorWithCalibratedRed:.33 green:.215 blue:.098 alpha:1]
            :[NSColor colorWithCalibratedRed:.255 green:.165 blue:.076 alpha:1];
    NSColor* bottom=!active?[NSColor colorWithCalibratedRed:.10 green:.07 blue:.04 alpha:.55]
        :lit?[NSColor colorWithCalibratedRed:.185 green:.12 blue:.058 alpha:1]
            :[NSColor colorWithCalibratedRed:.14 green:.09 blue:.046 alpha:1];
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:top endingColor:bottom];
    [gradient drawInBezierPath:plate angle:self.isFlipped?90.0:-90.0];
    NSColor* border=lit?[NSColor colorWithCalibratedRed:1 green:.86 blue:.49 alpha:1]
        :[NSColor colorWithCalibratedRed:.80 green:.62 blue:.30 alpha:active?.92:.35];
    [border setStroke];
    plate.lineWidth=lit?1.4:1.0;[plate stroke];
    const CGFloat hiY=self.isFlipped?1.5:(NSHeight(self.bounds)-2.5);
    [[NSColor colorWithCalibratedRed:1 green:.86 blue:.48 alpha:active?.24:.08] setFill];
    NSRectFillUsingOperation(NSMakeRect(4,hiY,MAX(0.0,NSWidth(self.bounds)-8),1),NSCompositingOperationSourceOver);

    const BOOL roomy=NSHeight(self.bounds)>=28.0&&NSWidth(self.bounds)>=96.0;
    const CGFloat capW=roomy?28.0:20.0;
    const CGFloat padLeft=roomy?11.0:7.0;
    if(roomy){
        [[NSColor colorWithCalibratedRed:.86 green:.68 blue:.34 alpha:active?.28:.12] setFill];
        NSRectFillUsingOperation(NSMakeRect(NSWidth(self.bounds)-capW,5.0,1.0,MAX(1.0,NSHeight(self.bounds)-10.0)),
            NSCompositingOperationSourceOver);
    }
    NSString* title=self.titleOfSelectedItem?:@"";
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.alignment=NSTextAlignmentLeft;p.lineBreakMode=NSLineBreakByTruncatingTail;
    NSFont* font=self.font?:[NSFont systemFontOfSize:roomy?13.0:11.0 weight:NSFontWeightMedium];
    NSDictionary* attrs=@{
        NSFontAttributeName:font,
        NSForegroundColorAttributeName:lit?[NSColor colorWithCalibratedRed:1 green:.95 blue:.78 alpha:1]
            :[NSColor colorWithCalibratedRed:.98 green:.90 blue:.68 alpha:active?1:.45],
        NSParagraphStyleAttributeName:p};
    const NSSize ts=[title sizeWithAttributes:attrs];
    [title drawInRect:NSMakeRect(padLeft,std::round((NSHeight(self.bounds)-ts.height)*0.5),
            MAX(1.0,NSWidth(self.bounds)-padLeft-capW-4.0),ts.height+2.0) withAttributes:attrs];

    // NSPopUpButton is flipped (y increases downward): point the chevron DOWN.
    NSBezierPath* chevron=[NSBezierPath bezierPath];
    const CGFloat x=NSWidth(self.bounds)-capW*0.5;
    const CGFloat y=NSMidY(self.bounds);
    const CGFloat dir=self.isFlipped?1.0:-1.0;
    [chevron moveToPoint:NSMakePoint(x-4.0,y-1.8*dir)];
    [chevron lineToPoint:NSMakePoint(x,y+2.2*dir)];
    [chevron lineToPoint:NSMakePoint(x+4.0,y-1.8*dir)];
    chevron.lineWidth=1.6;
    chevron.lineCapStyle=NSLineCapStyleRound;
    chevron.lineJoinStyle=NSLineJoinStyleRound;
    [[NSColor colorWithCalibratedRed:1 green:.86 blue:.48 alpha:active?.95:.38] setStroke];
    [chevron stroke];
}
@end

namespace game_lab {
struct OriginalPaletteEntry {NSInteger type;const char* name;};
struct OriginalPaletteCategory {
    const char* name;const char* shortName;std::vector<OriginalPaletteEntry> entries;
    OriginalBuildingUICategory uiCategory=OriginalBuildingUICategory::Infrastructure;
};

// The Chinese Qin I reference resolves the original Stage 52 ±1pt guide:
// cabinet 1223 starts at (798,-1), with a 3x2 shelf at (59,319) in the
// source. The native palette has a 3pt inset inside the 226pt right column.
constexpr double kOriginalSelectorLeft=59.0-3.0;
constexpr double kOriginalSelectorSourceY=319.0;
constexpr double kOriginalSelectorPitch=54.0;
constexpr double kOriginalSelectorSlotW=54.0;
constexpr double kOriginalSelectorSlotH=53.0;
constexpr size_t kOriginalSelectorColumns=3;
// Navigation, not construction types. Manual p.43 places this original
// irrigation parent in the upper-right Agriculture slot; manual p.56 places
// the Markets (1536) and Shops (1539) submenus in Commerce slots 1 and 2.
inline NSString* cityMinistryKey(NSInteger index){
    if(index>=1&&index<=9)return @(index).stringValue;
    return index==10?@"0":index==11?@"-":nil;
}
constexpr NSInteger kIrrigationGroup=-202;
constexpr NSInteger kIrrigationBack=-203;
constexpr NSInteger kFarmsGroup=-193;
constexpr NSInteger kFieldsGroup=-194;
constexpr NSInteger kShedsGroup=-237;
constexpr NSInteger kTreesGroup=-26;
constexpr NSInteger kHuntingGroup=-33;
constexpr NSInteger kWorkshopGroup=-43;
constexpr NSInteger kMarketsGroup=-59;
constexpr NSInteger kShopsGroup=-66;
constexpr NSInteger kCommerceBack=-60;
inline NSInteger originalPalettePriceGroup(NSInteger type){
    if(type==192||type==193)return kFarmsGroup;
    if(type>=194&&type<=199)return kFieldsGroup;
    if(type>=237&&type<=239)return kShedsGroup;
    if(type>=26&&type<=28)return kTreesGroup;
    if(type==31||type==33)return kHuntingGroup;
    if(type>=42&&type<=47)return kWorkshopGroup;
    if(type==59||type==60)return kMarketsGroup;
    if(type>=64&&type<=70)return kShopsGroup;
    return 0;
}
inline bool originalPaletteNavigationType(NSInteger type) {
    return type==kIrrigationGroup||type==kIrrigationBack||
           type==kFarmsGroup||type==kFieldsGroup||type==kShedsGroup||type==kTreesGroup||
           type==kHuntingGroup||type==kWorkshopGroup||type==kMarketsGroup||type==kShopsGroup||type==kCommerceBack;
}

inline const std::vector<OriginalPaletteEntry>& originalPriceChoices(NSInteger group){
    static const std::vector<OriginalPaletteEntry> farms{{193,"粮食农舍"},{192,"麻农舍"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> fields{{195,"小麦田"},{196,"粟子田"},{197,"稻田"},{198,"白菜田"},{199,"大豆田"},{194,"麻田"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> sheds{{237,"制茶棚"},{238,"采漆棚"},{239,"养蚕棚"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> trees{{26,"茶树"},{27,"漆树"},{28,"桑树"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> workshops{{43,"瓷窑"},{47,"织坊"},{42,"青铜器作坊"},
        {44,"漆器作坊"},{45,"造纸坊"},{46,"玉器作坊"},{kCommerceBack,"返回"}};
    if(group==kWorkshopGroup)return workshops;
    if(group==kFarmsGroup)return farms;
    if(group==kFieldsGroup)return fields;
    if(group==kShedsGroup)return sheds;
    if(group==kTreesGroup)return trees;
    static const std::vector<OriginalPaletteEntry> hunting{{33,"猎人帐篷"},{31,"渔码头"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> markets{{59,"普通市场"},{60,"大市场"},{kCommerceBack,"返回"}};
    static const std::vector<OriginalPaletteEntry> shops{{66,"食品铺"},{67,"麻布铺"},{65,"陶瓷铺"},
        {70,"茶叶铺"},{69,"丝绸铺"},{64,"青铜铺"},{68,"漆器铺"},{kCommerceBack,"返回"}};
    return group==kHuntingGroup?hunting:group==kMarketsGroup?markets:shops;
}

// Only categories with proven associations reorder their tools. The physical
// six-slot cabinet is common to all ministries, independent of those pins.
inline bool originalPaletteHasSlotPins(OriginalBuildingUICategory category) {
    return category==OriginalBuildingUICategory::Housing||
           category==OriginalBuildingUICategory::Agriculture||
           category==OriginalBuildingUICategory::Industry||
           category==OriginalBuildingUICategory::Commerce||
           category==OriginalBuildingUICategory::Entertainment||
           category==OriginalBuildingUICategory::Religion||
           category==OriginalBuildingUICategory::Military||
           category==OriginalBuildingUICategory::Government||
           category==OriginalBuildingUICategory::SafetyWater||
           category==OriginalBuildingUICategory::Aesthetics;
}

// Manual p. 18 visually identifies these original 33×33 utility button
// families. Clear's round face is distinct from the map-only shovel pointer.
inline unsigned originalCityConstructionToolFace(NSInteger type) {
    switch(type){
        case 22:return 1275; // Build Roads
        case 126:return 1279; // Place Roadblocks
        case 23:return 1283; // Clear Item
        default:return 0;
    }
}
inline constexpr unsigned kOriginalCityUndoFace=1287;

// Proved associations only. The original manual (printed p. 27) shows
// ordinary and elite housing side by side, matching records 1491/1494.
// Manual p.95 shows well, herbalist and acupuncture above inspector and
// watchtower with the sixth slot empty. Hunting is last in its 3x2 selector.
struct OriginalPaletteSlotPin {NSInteger type;size_t slot;unsigned physicalID;};
inline const std::vector<OriginalPaletteSlotPin>& originalPaletteSlotPins() {
    // Government diagram (manual p.68): bridge and ferry at lower left and center.
    // Manual p.98: Residential Walls is the lower-middle main Aesthetics tool, not a submenu slot.
    static const std::vector<OriginalPaletteSlotPin> pins={
        {2,0,1491},{11,1,1494},{72,0,1551},{207,1,1554},{208,2,1557},{124,3,1560},{127,4,1563},
        // Manual p.43. The selector represents the whole group, even
        // when only one crop grows in the current scenario.
        {kFarmsGroup,0,1497},{kFieldsGroup,1,1500},{kShedsGroup,3,1506},{kTreesGroup,4,1509},
        {kHuntingGroup,5,1512},{123,3,1575},{210,4,1578},{231,4,1638},{kIrrigationGroup,2,1503},
        // Match named, single-action entries only. E.g. Smelters, Shops,
        // Mounted Forts and Fortifications are not individual buildings.
        {35,0,1515},{kWorkshopGroup,3,1524},{37,5,1530},                            // Industry p.50
        {53,0,1533},{kMarketsGroup,1,1536},{kShopsGroup,2,1539},
        {54,3,1542},{58,4,1545},{56,5,1548},   // Commerce p.56
        {209,0,1566},{125,1,1569},{110,2,1572},             // Government p.68
        {211,0,1584},{212,1,1587},{213,2,1590},{75,3,1593},// Entertainment p.102
        {214,0,1596},{219,3,1605},                          // Religion p.79
        {220,0,1608},{221,1,1611},{223,3,1617},{226,5,1623}}; // Military p.109
    return pins;
}
inline unsigned originalPaletteInterfaceID(NSInteger type) {
    for(const auto& pin:originalPaletteSlotPins())if(pin.type==type)return pin.physicalID;
    // Laborers' Camp p.90 belongs to Monuments. In the current flat
    // Industry list its artwork is known but its slot cannot be pinned.
    if(type==233)return 1644;
    return 0;
}

// Observed with the matching tooltip visible, not inferred from the
// position within a sprite family. See BUILD_PALETTE_FACE_AUDIT.md.
inline unsigned originalPaletteHoverID(NSInteger type) {
    switch(type){
        case 2:return 1492;
        case 11:return 1495;
        case 35:return 1516;
        case 72:return 1552;
        case 207:return 1555;
        case 208:return 1558;
        case 211:return 1585;
        case 212:return 1588;
        case 213:return 1591;
        case 219:return 1606;
        default:return 0;
    }
}

// Places each pinned entry at its slot and fills the remaining slots with the
// unpinned entries in their catalog order. A pin beyond the entry count falls
// back to the first free slot so no tool is ever hidden or duplicated.
inline std::vector<OriginalPaletteEntry> originalPaletteApplySlotPins(
        const std::vector<OriginalPaletteEntry>& entries) {
    std::vector<OriginalPaletteEntry> out(entries.size(),OriginalPaletteEntry{0,nullptr});
    std::vector<bool> filled(entries.size(),false),consumed(entries.size(),false);
    for(const auto& pin:originalPaletteSlotPins()){
        for(size_t i=0;i<entries.size();++i){
            if(consumed[i]||entries[i].type!=pin.type)continue;
            if(pin.slot<out.size()&&!filled[pin.slot]){
                out[pin.slot]=entries[i];filled[pin.slot]=true;consumed[i]=true;
            }
            break;
        }
    }
    size_t next=0;
    for(size_t i=0;i<entries.size();++i){
        if(consumed[i])continue;
        while(next<out.size()&&filled[next])++next;
        out[next]=entries[i];filled[next]=true;
    }
    return out;
}
// Keep the complete catalog and authored slots. The active mission
// filters each leaf, including the children of grouped price lists.
inline const std::vector<OriginalPaletteCategory>& originalBuildPaletteCategories() {
    static const std::vector<OriginalPaletteCategory> categories=[]{
        struct Group {const char* name;const char* shortName;OriginalBuildingUICategory category;};
        static const Group groups[]={
            {"基础设施","基建",OriginalBuildingUICategory::Infrastructure},
            {"人口","人口",OriginalBuildingUICategory::Housing},
            {"农业与养殖","农林",OriginalBuildingUICategory::Agriculture},
            {"工业","工业",OriginalBuildingUICategory::Industry},
            {"商业","商业",OriginalBuildingUICategory::Commerce},
            {"安全","安全",OriginalBuildingUICategory::SafetyWater},
            {"政府","政府",OriginalBuildingUICategory::Government},
            {"娱乐","娱乐",OriginalBuildingUICategory::Entertainment},
            {"宗教","宗教",OriginalBuildingUICategory::Religion},
            {"军事与防御","军事",OriginalBuildingUICategory::Military},
            {"景观","景观",OriginalBuildingUICategory::Aesthetics},
            {"纪念物","纪念",OriginalBuildingUICategory::Monuments}
        };
        std::vector<OriginalPaletteCategory> out;
        for(const auto& group:groups){
            OriginalPaletteCategory palette;palette.name=group.name;palette.shortName=group.shortName;
            palette.uiCategory=group.category;
            if(group.category==OriginalBuildingUICategory::Infrastructure)
                palette.entries.push_back({23,"拆除"});
            for(const auto& row:originalBuildingCatalogRows())
                if(row.uiCategory==group.category&&row.type!=202&&row.type!=203&&
                   !originalPalettePriceGroup(row.type))
                    palette.entries.push_back({NSInteger(row.type),row.nameZh});
            if(group.category==OriginalBuildingUICategory::Agriculture){
                palette.entries.push_back({kFarmsGroup,"农舍"});
                palette.entries.push_back({kFieldsGroup,"种植地"});
                palette.entries.push_back({kIrrigationGroup,"灌溉"});
                palette.entries.push_back({kShedsGroup,"加工棚"});
                palette.entries.push_back({kTreesGroup,"果树"});
                palette.entries.push_back({kHuntingGroup,"渔猎"});
            }
            if(group.category==OriginalBuildingUICategory::Industry)
                palette.entries.push_back({kWorkshopGroup,"作坊"});
            if(group.category==OriginalBuildingUICategory::Commerce){
                palette.entries.push_back({kMarketsGroup,"集市"});
                palette.entries.push_back({kShopsGroup,"店铺"});
            }
            if(originalPaletteHasSlotPins(group.category))
                palette.entries=originalPaletteApplySlotPins(palette.entries);
            if(!palette.entries.empty())out.push_back(std::move(palette));
        }
        return out;
    }();
    return categories;
}
inline NSInteger originalPaletteCategoryIndex(OriginalBuildingUICategory category){
    const auto& categories=originalBuildPaletteCategories();
    for(size_t i=0;i<categories.size();++i)if(categories[i].uiCategory==category)return NSInteger(i);
    return -1;
}
}

// Building tools appear as a three-column icon grid. Keep the Chinese name
// in the tooltip and accessibility tree, with text only when art is unavailable.
@interface OriginalPaletteButton : NSButton {
    BOOL _hovered;
    BOOL _pressed;
    NSTrackingArea* _hoverTracking;
}
// Gold price kept for callers/tests; shown in the tooltip, never as an inline
// badge on the carved plate. Negative means no price is known.
@property(nonatomic) NSInteger buildingCost;
@property(nonatomic) BOOL priceRow;
@property(nonatomic,strong) NSImage* buildingArt;
@property(nonatomic,strong) NSImage* buildingHoverArt;
@property(nonatomic,readonly) BOOL hovered;
@property(nonatomic,copy) void (^onContextHelp)(void);
@end
@implementation OriginalPaletteButton
- (BOOL)isOpaque {return NO;}
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        [self setButtonType:NSButtonTypeMomentaryPushIn];
        self.bezelStyle=NSBezelStyleSmallSquare;
        self.focusRingType=NSFocusRingTypeNone;
        self.buildingCost=-1;
    }
    return self;
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;_pressed=NO;self.needsDisplay=YES;}
- (BOOL)hovered {return _hovered;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)rightMouseDown:(NSEvent*)event {
    if(self.onContextHelp){self.onContextHelp();return;}
    [super rightMouseDown:event];
}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    _hovered=NO;_pressed=NO;self.needsDisplay=YES;
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    if(!enabled){_hovered=NO;_pressed=NO;}
    self.needsDisplay=YES;
}
// Non-blocking press tracking, matching ImperialChromeButton: real clicks and
// the automated clickButton: helper both deliver the action on mouseUp without
// entering NSButton's nested tracking run loop.
- (void)mouseDown:(NSEvent*)event {
    if(!self.enabled)return;
    _pressed=NSPointInRect([self convertPoint:event.locationInWindow fromView:nil],self.bounds);
    self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const BOOL wasPressed=_pressed;_pressed=NO;self.needsDisplay=YES;
    if(!wasPressed||!self.enabled)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(NSPointInRect(p,self.bounds))[self sendAction:self.action to:self.target];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const NSRect bounds=self.bounds;
    const BOOL active=self.enabled;
    const BOOL selected=self.state==NSControlStateValueOn;
    const BOOL pressed=_pressed&&active;
    const BOOL lit=active&&(_hovered||pressed||selected);
    if(self.priceRow){
        // HYPOTHESIS(xia-price-row-art): text and price follow the observed
        // map-side chooser. The border, insets and hover colours are native.
        [(lit?[NSColor colorWithSRGBRed:.43 green:.21 blue:.09 alpha:1]:
              [NSColor colorWithSRGBRed:.19 green:.11 blue:.065 alpha:.99]) setFill];
        NSRectFill(bounds);
        NSColor* ink=active?[NSColor colorWithSRGBRed:1 green:.9 blue:.62 alpha:1]:NSColor.lightGrayColor;
        [[ink colorWithAlphaComponent:.58] setStroke];NSFrameRect(NSInsetRect(bounds,.5,.5));
        NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:14 weight:NSFontWeightMedium],
            NSForegroundColorAttributeName:ink};
        [self.title drawAtPoint:NSMakePoint(12,round((NSHeight(bounds)-[self.title sizeWithAttributes:attrs].height)/2)) withAttributes:attrs];
        if(self.buildingCost>=0){
            NSString* price=@(self.buildingCost).stringValue;
            NSSize size=[price sizeWithAttributes:attrs];
            [price drawAtPoint:NSMakePoint(NSWidth(bounds)-12-size.width,round((NSHeight(bounds)-size.height)/2)) withAttributes:attrs];
        }
        return;
    }
    // The well also keeps this face with its placement ghost on the
    // map. A pointer-down event is not the same as a selected tool.
    if(active&&!pressed&&(_hovered||selected)&&self.buildingHoverArt){
        drawOriginalControlArt(self.buildingHoverArt,bounds,1.0,NSImageInterpolationNone);
        return;
    }
    if(self.buildingArt){
        // Measured selector records already contain their own border. Utility
        // duplicates keep their 33pt size. Unverified building icons remain
        // transparent world miniatures; never invent a matching plate.
        const bool interfaceFace=game_lab::originalCityConstructionToolFace(self.tag)||
            game_lab::originalPaletteInterfaceID(self.tag);
        const NSRect face=drawOriginalControlArt(self.buildingArt,bounds,active?1.0:.40,
            interfaceFace?NSImageInterpolationNone:NSImageInterpolationHigh);
        // DATA1024 keeps the unselected well's idle face while the
        // pointer is down, both paused and running. No extra tint or rim.
        if(pressed&&!selected&&self.tag==72)return;
        // Existing transient native feedback only; the idle cell is unpainted.
        if(lit){
            const CGFloat width=selected?2:1;
            NSBezierPath* edge=[NSBezierPath bezierPathWithRect:NSInsetRect(face,width/2,width/2)];
            [[NSColor colorWithCalibratedRed:1 green:.84 blue:.42 alpha:selected?.90:.68] setStroke];
            edge.lineWidth=width;[edge stroke];
        }
        if(pressed){
            [[NSColor colorWithWhite:1 alpha:.15] setFill];
            NSRectFillUsingOperation(face,NSCompositingOperationSourceOver);
        }
        return;
    }
    // Only the text fallback needs a plate for contrast.
    CGFloat red=.25,green=.17,blue=.095;
    if(pressed){red=.330;green=.225;blue=.125;}
    else if(selected){red=.310;green=.205;blue=.115;}
    else if(_hovered&&active){red=.295;green=.205;blue=.120;}
    if(!active){red=.170;green=.125;blue=.078;}
    const CGFloat opacity=active?1:.82;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(bounds,0.5,0.5)
        xRadius:2.5 yRadius:2.5];
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:red*1.16 green:green*1.14 blue:blue*1.12 alpha:opacity]
        endingColor:[NSColor colorWithCalibratedRed:red*.82 green:green*.82 blue:blue*.80 alpha:opacity]];
    [gradient drawInBezierPath:plate angle:90];
    // Single carved highlight just under the top edge.
    [[NSColor colorWithCalibratedRed:.97 green:.83 blue:.52 alpha:active?.20:.08] setFill];
    NSRectFill(NSMakeRect(2.0,NSHeight(bounds)-3.0,MAX(0.0,NSWidth(bounds)-4.0),1.0));
    if(selected){
        [[NSColor colorWithCalibratedRed:1 green:.84 blue:.42 alpha:.90] setFill];
        NSRectFill(NSMakeRect(1.5,3.0,2.0,MAX(0.0,NSHeight(bounds)-6.0)));
    }
    NSColor* border=active
        ?(lit?[NSColor colorWithCalibratedRed:.96 green:.80 blue:.46 alpha:1]
              :[NSColor colorWithCalibratedRed:.72 green:.56 blue:.32 alpha:.90])
        :[NSColor colorWithCalibratedRed:.50 green:.40 blue:.26 alpha:.55];
    [border setStroke];plate.lineWidth=1.0;[plate stroke];
    NSMutableParagraphStyle* nameParagraph=[[NSMutableParagraphStyle alloc] init];
    nameParagraph.alignment=NSTextAlignmentCenter;nameParagraph.lineBreakMode=NSLineBreakByWordWrapping;
    NSDictionary* nameAttrs=@{
        NSFontAttributeName:[NSFont systemFontOfSize:11.5 weight:lit?NSFontWeightSemibold:NSFontWeightMedium],
        NSForegroundColorAttributeName:active
            ?(lit?[NSColor colorWithCalibratedRed:1 green:.96 blue:.82 alpha:1]
                 :[NSColor colorWithCalibratedRed:.96 green:.90 blue:.78 alpha:1])
            :[NSColor colorWithCalibratedRed:.66 green:.58 blue:.46 alpha:.62],
        NSParagraphStyleAttributeName:nameParagraph};
    const NSSize nameSize=[self.title sizeWithAttributes:nameAttrs];
    [self.title drawInRect:NSMakeRect(3.0,std::max(3.0,std::floor((NSHeight(bounds)-nameSize.height*2)/2.0)),
            MAX(1.0,NSWidth(bounds)-6.0),nameSize.height*2+1.0)
            withAttributes:nameAttrs];
    if(pressed){
        [[NSColor colorWithWhite:1 alpha:.08] setFill];
        NSRectFillUsingOperation(bounds,NSCompositingOperationSourceOver);
    }
}
@end

// State order for the four consecutive China_Interface records that follow a
// ministry icon base ID. HYPOTHESIS(ui-ministry-icon-bindings): the archive's
// +0/+1/+2/+3 records are normal/hover/selected/disabled; alternate records
// are optional and the tab falls back to the normal image when one is absent.
typedef NS_ENUM(NSInteger, OriginalPaletteIconState) {
    OriginalPaletteIconStateNormal = 0,
    OriginalPaletteIconStateHover = 1,
    OriginalPaletteIconStateSelected = 2,
    OriginalPaletteIconStateDisabled = 3,
};

// Compact ministry/category tab used by the DATA1024-style vertical strip.
// It renders normal / hover / selected / disabled states and, when the App
// supplies them, crisp original China_Interface ministry icons.
@interface OriginalPaletteTabButton : NSButton {
    BOOL _hovered;
    NSTrackingArea* _hoverTracking;
}
@property(nonatomic,strong) NSImage* categoryIcon;
@property(nonatomic,strong) NSImage* hoverIcon;
@property(nonatomic,strong) NSImage* selectedIcon;
@property(nonatomic,strong) NSImage* disabledIcon;
@property(nonatomic,readonly) BOOL hovered;
@property(nonatomic,copy) void (^onContextHelp)(void);
@end
@implementation OriginalPaletteTabButton
- (BOOL)isOpaque {return NO;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)rightMouseDown:(NSEvent*)event {
    if(self.onContextHelp){self.onContextHelp();return;}
    [super rightMouseDown:event];
}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    _hovered=NO;self.needsDisplay=YES;
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    if(!enabled)_hovered=NO;
    self.needsDisplay=YES;
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;self.needsDisplay=YES;}
- (BOOL)hovered {return _hovered;}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL selected=self.state==NSControlStateValueOn;
    const BOOL active=self.enabled;
    NSImage* icon=!active?(self.disabledIcon?:self.categoryIcon)
        :(selected||self.highlighted)?(self.selectedIcon?:self.categoryIcon)
        :_hovered?(self.hoverIcon?:self.categoryIcon):self.categoryIcon;
    if(icon){
        drawOriginalControlArt(icon,self.bounds,active||self.disabledIcon?1:.34);
        return;
    }
    CGFloat red=.17,green=.12,blue=.065;
    if(selected){red=.42;green=.27;blue=.09;}
    else if(_hovered&&active){red=.31;green=.20;blue=.11;}
    [[NSColor colorWithCalibratedRed:red green:green blue:blue alpha:active?1:.55] setFill];
    NSRectFill(self.bounds);
    NSColor* border=selected?[NSColor colorWithCalibratedRed:.96 green:.79 blue:.36 alpha:1]
                            :_hovered&&active?[NSColor colorWithCalibratedRed:.88 green:.68 blue:.30 alpha:.95]
                            :[NSColor colorWithCalibratedRed:.62 green:.46 blue:.25 alpha:active?.55:.25];
    [border setStroke];
    NSBezierPath* path=[NSBezierPath bezierPathWithRect:NSInsetRect(self.bounds,0.5,0.5)];
    path.lineWidth=selected?1.6:_hovered&&active?1.3:1.0;[path stroke];
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.lineBreakMode=NSLineBreakByClipping;
    const CGFloat opacity=active?1:.34;
    NSColor* textColor=selected?[NSColor colorWithCalibratedRed:1 green:.90 blue:.58 alpha:opacity]
                              :[NSColor colorWithCalibratedRed:1 green:(_hovered?.84:.78) blue:(_hovered?.54:.42) alpha:opacity];
    p.alignment=NSTextAlignmentCenter;
    NSFont* font=[NSFont systemFontOfSize:11 weight:selected?NSFontWeightSemibold:NSFontWeightMedium];
    [self.title drawInRect:NSMakeRect(0,MAX(0.0,(self.bounds.size.height-15)/2),
            self.bounds.size.width,16)
            withAttributes:@{NSFontAttributeName:font,
                             NSForegroundColorAttributeName:textColor,
                             NSParagraphStyleAttributeName:p}];
    if(self.highlighted){[[NSColor colorWithWhite:1 alpha:.12] setFill];NSRectFill(self.bounds);}
}
@end

// Keep engraving and icons in the same document coordinate space. Painting
// six fixed wells below a scrolling document would split a thumbnail across
// two recesses whenever the player scrolls part of a row.
// Keep the original three-column viewport when AppKit's preferred scroll
// style changes after a mouse is connected. A legacy vertical scroller
// otherwise subtracts 15pt and scrolls the last column sideways.
@interface OriginalSelectorScrollView : NSScrollView
@end
@implementation OriginalSelectorScrollView
- (void)setScrollerStyle:(NSScrollerStyle)style {
    (void)style;[super setScrollerStyle:NSScrollerStyleOverlay];
}
- (void)tile {
    [super tile];
    const NSRect frame=self.contentView.frame;
    const CGFloat width=NSWidth(self.bounds);
    if(self.borderType==NSNoBorder&&width>0&&NSWidth(frame)<width)
        self.contentView.frame=NSMakeRect(NSMinX(self.bounds),NSMinY(frame),width,NSHeight(frame));
}
@end

@interface OriginalSelectorRows : NSView
@property(nonatomic,strong) NSImage* cabinetArt;
@end
@implementation OriginalSelectorRows
- (void)drawRect:(NSRect)dirty {
    if(!NSEqualSizes(self.cabinetArt.size,NSMakeSize(226,458)))return;
    constexpr CGFloat pairH=2*game_lab::kOriginalSelectorPitch;
    constexpr CGFloat gridW=game_lab::kOriginalSelectorColumns*game_lab::kOriginalSelectorSlotW;
    const NSRect source=NSMakeRect(59,458-game_lab::kOriginalSelectorSourceY-pairH,gridW,pairH);
    for(CGFloat top=NSHeight(self.bounds);top>0;top-=pairH){
        const NSRect pair=NSMakeRect(0,top-pairH,gridW,pairH);
        if(!NSIntersectsRect(pair,dirty))continue;
        [self.cabinetArt drawInRect:pair fromRect:source operation:NSCompositingOperationSourceOver
            fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
    }
}
@end

@interface OriginalBuildPaletteView : NSView {
    NSView* _tabs;
    std::vector<NSButton*> _tabButtons;
    NSScrollView* _scroll;
    OriginalSelectorRows* _rows;
    std::vector<NSButton*> _buttons;
    NSInteger _selectedCategory;
    BOOL _irrigationOpen;
    NSInteger _openGroup;
    NSView* _priceList;
    CGFloat _lastWidth,_lastViewportHeight;
    NSImage* (^_categoryIconProvider)(NSInteger categoryIndex, NSInteger state);
    ImperialChromeButton* _headingButton;
    NSView* _ministryInfoView;
    NSTextField* _ministryInfoTitle;
    NSTextField* _ministryInfoBody;
    NSTextField* _ministryInfoCount;
    NSString* _ministrySummaryText;
    CGFloat _tabWidth;
}
@property(nonatomic,copy) void (^onSelect)(NSInteger type);
@property(nonatomic,copy) void (^onUserCategoryChange)(void);
@property(nonatomic,readonly) NSView* priceList;
- (BOOL)dismissPriceList;
@property(nonatomic,copy) void (^onTabContextHelp)(NSInteger categoryIndex, NSView* anchor);
@property(nonatomic,copy) void (^onToolContextHelp)(NSInteger toolType, NSView* anchor);
@property(nonatomic,copy) NSInteger (^costProvider)(NSInteger type);
@property(nonatomic,copy) NSImage* (^buildingArtProvider)(NSInteger type);
@property(nonatomic,copy) NSImage* (^buildingHoverArtProvider)(NSInteger type);
// Entries without a wired placement handler stay visible but disabled, so a
// click can never look like a silent failure.
@property(nonatomic,copy) BOOL (^supportProvider)(NSInteger type);
@property(nonatomic,copy) NSArray<NSString*>* (^worshipProvider)(void);
@property(nonatomic,copy) NSArray<NSString*>* (^safetyProvider)(void);
- (BOOL)categoryAvailable:(NSInteger)index;
@property(nonatomic,copy) NSString* (^missionRefusalProvider)(NSInteger type);
// Original China_Interface ministry icon for a category tab, selected by
// OriginalPaletteIconState. Nil keeps the text-only fallback when the user has
// no original GameData or the archive has no alternate state record.
@property(nonatomic,copy) NSImage* (^categoryIconProvider)(NSInteger categoryIndex, NSInteger state);
// Backward-compatible alias for callers that name the state-aware provider.
// It shares the same backing block as categoryIconProvider.
@property(nonatomic,copy) NSImage* (^categoryIconProviderForState)(NSInteger categoryIndex, NSInteger state);
@property(nonatomic) NSInteger activeType;
// Active ministry/category tab. DATA1024 hotkeys 1-9, 0 and - select 1..11.
@property(nonatomic) NSInteger selectedCategoryIndex;
// DATA1024's active ministry heading sits above the building grid and opens the
// Advisors panel when clicked.
@property(nonatomic,copy) void (^onHeading)(void);
// Backward-compatible alias for the heading action. onHeading wins when both
// are installed so the advisors report never opens twice.
@property(nonatomic,copy) void (^onHeaderClick)(void);
// Optional original upper-right ministry summary (for example the housing /
// population status lines shown above the building icons in DATA1024). Nil
// keeps the existing grid geometry byte-for-byte; when set, the summary is
// drawn in a reserved band above the grid without moving any accessibility
// identifier or changing the category strip.
@property(nonatomic,copy) NSString* ministrySummaryText;
// Use the original 1223 wood inset instead of covering the cabinet with a
// full-height flat gradient. Its grey tab placeholders are painted over.
@property(nonatomic,strong) NSImage* cabinetArt;
@property(nonatomic,strong) NSImage* selectorBacking;
@property(nonatomic,strong) NSTextField* constructionReadout;
@property(nonatomic,copy) NSDictionary<NSNumber*,NSArray<ImperialChromeButton*>*>* ministryOverlays;
@property(nonatomic,strong) NSView* populationPanel;
@property(nonatomic,strong) NSView* agriculturePanel;
@property(nonatomic,strong) NSView* industryPanel;
@property(nonatomic,strong) NSView* commercePanel;
@property(nonatomic,strong) NSView* governmentPanel;
- (void)layoutConstructionReadout;
// Plain department title in palette coordinates, aligned under the roof.
- (NSRect)headingFrame;
// Building-grid scroll frame for the selected category.
- (NSRect)selectorGridFrame;
- (void)selectCategoryIndex:(NSInteger)index;
- (void)activateCategoryIndex:(NSInteger)index;
- (BOOL)showingIrrigationTools;
- (BOOL)showingMarketsSubmenu;
- (BOOL)showingShopsSubmenu;
- (NSInteger)selectedCategoryIndex;
- (void)refreshCategoryIcons;
- (void)refreshHeading;
- (void)refresh;
- (void)refreshKeepingScroll;
@end

static constexpr CGFloat kPaletteHeadingInset=38.0;   // heading bottom below palette top
static constexpr CGFloat kPaletteHeadingHeight=22.0;
static constexpr CGFloat kPaletteHeaderBand=40.0;      // divider rule below the heading

@implementation OriginalBuildPaletteView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    _selectedCategory=1; // Original city opens with Population, not the port-only Infrastructure.
    _lastWidth=frame.size.width;
    _headingButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(1,frame.size.height-kPaletteHeadingInset,
        MAX(40.0,frame.size.width-126),kPaletteHeadingHeight)];
    _headingButton.plainMinistryTitle=YES;
    _headingButton.hoverHint=@"点击查看报告";
    _headingButton.target=self;_headingButton.action=@selector(headingClicked:);
    _headingButton.accessibilityIdentifier=@"original-city-ministry-heading";
    [self addSubview:_headingButton];
    const CGFloat tabWidth=MIN(46.0,MAX(38.0,frame.size.width*0.21));
    _tabWidth=tabWidth;
    _tabs=[[NSView alloc] initWithFrame:NSMakeRect(0,0,tabWidth,std::max(1.0,frame.size.height-kPaletteHeaderBand))];
    [self addSubview:_tabs];
    const auto& categories=game_lab::originalBuildPaletteCategories();
    __weak OriginalBuildPaletteView* weakSelf=self;
    for(size_t i=0;i<categories.size();++i){
        const auto& category=categories[i];
        OriginalPaletteTabButton* tab=[[OriginalPaletteTabButton alloc] initWithFrame:NSMakeRect(0,0,tabWidth,26)];
        tab.title=[NSString stringWithUTF8String:category.shortName?category.shortName:category.name];
        tab.tag=NSInteger(i);
        tab.target=self;tab.action=@selector(tabSelected:);
        tab.bezelStyle=NSBezelStyleSmallSquare;
        tab.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-cat-%ld",(long)i];
        tab.accessibilityLabel=[NSString stringWithUTF8String:category.name];
        NSString* hotkey=game_lab::cityMinistryKey(NSInteger(i));
        NSString* categoryName=[NSString stringWithUTF8String:category.name];
        tab.toolTip=hotkey?[NSString stringWithFormat:@"%@（快捷键 %@）",categoryName,hotkey]
                          :categoryName;
        const NSInteger categoryIdx=NSInteger(i);
        __weak OriginalPaletteTabButton* weakTab=tab;
        tab.onContextHelp=^{
            OriginalBuildPaletteView* strongSelf=weakSelf;
            if(strongSelf&&strongSelf.onTabContextHelp&&weakTab)
                strongSelf.onTabContextHelp(categoryIdx,weakTab);
        };
        // Infrastructure has no original ministry tab. Keep its existing
        // tools reachable via Options without adding a fake label to the rail.
        tab.hidden=category.uiCategory==game_lab::OriginalBuildingUICategory::Infrastructure;
        [_tabs addSubview:tab];_tabButtons.push_back(tab);
    }
    _scroll=[[OriginalSelectorScrollView alloc] initWithFrame:NSMakeRect(tabWidth,0,std::max(1.0,frame.size.width-tabWidth),std::max(1.0,frame.size.height-kPaletteHeaderBand))];
    // All ministries use the same two rows; overflow is vertically scrollable.
    _scroll.autoresizingMask=NSViewNotSizable;
    _scroll.hasVerticalScroller=YES;_scroll.hasHorizontalScroller=NO;
    // Overlay scrollers keep the measured 3x54pt slot columns at full width;
    // overflow rows scroll vertically instead of being clipped or hidden.
    _scroll.scrollerStyle=NSScrollerStyleOverlay;_scroll.autohidesScrollers=YES;
    _scroll.drawsBackground=NO;_scroll.contentView.drawsBackground=NO;_scroll.borderType=NSNoBorder;
    _rows=[[OriginalSelectorRows alloc] initWithFrame:NSMakeRect(0,0,std::max(1.0,frame.size.width-tabWidth-4),1)];
    _scroll.documentView=_rows;
    [self addSubview:_scroll];
    // Concise imperial ministry description shown in the upper dark well for
    // ministries without a dedicated sub-panel when no tool is armed. Lives as
    // a child subview so OriginalBuildPaletteView::drawRect: stays byte-for-byte
    // identical to China_Interface.sg3 1223.
    _ministryInfoView=[[NSView alloc] initWithFrame:NSMakeRect(57,frame.size.height-301,160,224)];
    _ministryInfoView.hidden=YES;
    _ministryInfoView.accessibilityIdentifier=@"original-city-ministry-info";
    _ministryInfoTitle=[NSTextField labelWithString:@""];
    _ministryInfoTitle.frame=NSMakeRect(10,155,140,22);
    _ministryInfoTitle.alignment=NSTextAlignmentCenter;
    _ministryInfoTitle.font=[NSFont systemFontOfSize:12.5 weight:NSFontWeightSemibold];
    _ministryInfoTitle.textColor=[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.49 alpha:1.0];
    [_ministryInfoView addSubview:_ministryInfoTitle];
    NSView* infoRule=[[NSView alloc] initWithFrame:NSMakeRect(18,149,124,1)];
    infoRule.wantsLayer=YES;
    infoRule.layer.backgroundColor=[[NSColor colorWithCalibratedRed:0.80 green:0.62 blue:0.30 alpha:0.42] CGColor];
    [_ministryInfoView addSubview:infoRule];
    _ministryInfoBody=[NSTextField wrappingLabelWithString:@""];
    _ministryInfoBody.frame=NSMakeRect(12,61,136,80);
    _ministryInfoBody.alignment=NSTextAlignmentCenter;
    _ministryInfoBody.font=[NSFont systemFontOfSize:11.0 weight:NSFontWeightRegular];
    _ministryInfoBody.textColor=[NSColor colorWithCalibratedRed:0.95 green:0.90 blue:0.78 alpha:0.92];
    [_ministryInfoView addSubview:_ministryInfoBody];
    _ministryInfoCount=[NSTextField labelWithString:@""];
    _ministryInfoCount.frame=NSMakeRect(10,36,140,20);
    _ministryInfoCount.alignment=NSTextAlignmentCenter;
    _ministryInfoCount.font=[NSFont monospacedDigitSystemFontOfSize:11.0 weight:NSFontWeightMedium];
    _ministryInfoCount.textColor=[NSColor colorWithCalibratedRed:0.86 green:0.72 blue:0.44 alpha:0.95];
    [_ministryInfoView addSubview:_ministryInfoCount];
    [self addSubview:_ministryInfoView];
    [self updateTabStates];
    [self refreshCategoryIcons];
    [self refreshHeading];
    [self refresh];
    return self;
}
- (BOOL)entryAvailable:(NSInteger)type {
    if(type==game_lab::kCommerceBack||type==game_lab::kIrrigationBack)return YES;
    if(type==game_lab::kIrrigationGroup)return [self entryAvailable:202]||[self entryAvailable:203];
    if(game_lab::originalPaletteNavigationType(type)){
        for(const auto& child:game_lab::originalPriceChoices(type))
            if(!game_lab::originalPaletteNavigationType(child.type)&&[self entryAvailable:child.type])return YES;
        return NO;
    }
    return (!_supportProvider||_supportProvider(type))&&(!_missionRefusalProvider||!_missionRefusalProvider(type));
}
- (BOOL)categoryAvailable:(NSInteger)index {
    const auto& all=game_lab::originalBuildPaletteCategories();
    if(index<0||size_t(index)>=all.size())return NO;
    for(const auto& entry:all[size_t(index)].entries)if(entry.name&&[self entryAvailable:entry.type])return YES;
    return NO;
}
- (void)updateMinistrySubpanels {
    const NSInteger housing=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Housing);
    const NSInteger agriculture=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Agriculture);
    const NSInteger industry=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Industry);
    const NSInteger commerce=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Commerce);
    const NSInteger government=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Government);
    const BOOL idle=(_activeType==0);
    for(NSNumber* category in _ministryOverlays)
        for(NSButton* button in _ministryOverlays[category])
            button.hidden=!idle||_selectedCategory!=category.integerValue;
    _populationPanel.hidden=!idle||_selectedCategory!=housing;
    _agriculturePanel.hidden=!idle||_selectedCategory!=agriculture;
    _industryPanel.hidden=!idle||_selectedCategory!=industry;
    _commercePanel.hidden=!idle||_selectedCategory!=commerce;
    _governmentPanel.hidden=!idle||_selectedCategory!=government;
    const BOOL hasDedicated=(_selectedCategory==housing||_selectedCategory==agriculture||
        _selectedCategory==industry||_selectedCategory==commerce||_selectedCategory==government);
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(!idle||hasDedicated||_selectedCategory<0||size_t(_selectedCategory)>=categories.size()){
        _ministryInfoView.hidden=YES;
        return;
    }
    const auto& cat=categories[size_t(_selectedCategory)];
    NSString* subtitle=@"";
    NSString* desc=@"";
    switch(cat.uiCategory){
        case game_lab::OriginalBuildingUICategory::SafetyWater:
            if(_safetyProvider){
                NSArray<NSString*>* lines=_safetyProvider();
                if(lines.count==3){
                    _ministryInfoTitle.stringValue=lines[0];_ministryInfoBody.stringValue=lines[1];
                    _ministryInfoCount.stringValue=lines[2];_ministryInfoView.hidden=NO;
                    return;
                }
            }
            subtitle=@"安防 · 医疗 · 水源";
            desc=@"保障饮水、防火防盗\n与疫病防治，\n守护里坊安宁。";
            break;
        case game_lab::OriginalBuildingUICategory::Entertainment:
            subtitle=@"礼乐 · 戏台 · 百戏";
            desc=@"兴办乐舞百戏，\n满足居民文娱需求，\n促进民居升级。";
            break;
        case game_lab::OriginalBuildingUICategory::Religion:
            if(_worshipProvider){
                NSArray<NSString*>* lines=_worshipProvider();
                if(lines.count==3){
                    _ministryInfoTitle.stringValue=lines[0];_ministryInfoBody.stringValue=lines[1];
                    _ministryInfoCount.stringValue=lines[2];_ministryInfoView.hidden=NO;
                    return;
                }
            }
            subtitle=@"祭祀 · 庙宇 · 儒学";
            desc=@"点击上方标题可举行祭祀。";
            break;
        case game_lab::OriginalBuildingUICategory::Military:
            subtitle=@"兵营 · 城防 · 兵器";
            desc=@"整军经武、修筑城墙，\n抵御外患并参与\n帝国军事远征。";
            break;
        case game_lab::OriginalBuildingUICategory::Aesthetics:
            subtitle=@"园林 · 宅墙 · 景观";
            desc=@"美化坊市环境，\n提升周边风水与\n住宅吸引力。";
            break;
        case game_lab::OriginalBuildingUICategory::Monuments:
            subtitle=@"陵寝 · 奇观 · 营建";
            desc=@"营造传世奇观工程，\n彰显王朝威仪。\n（部分奇观待接入）";
            break;
        default:
            _ministryInfoView.hidden=YES;
            return;
    }
    size_t available=0;
    for(const auto& e:cat.entries){
        if(!e.name)continue;
        if(game_lab::originalPaletteNavigationType(e.type))continue;
        const BOOL supported=!_supportProvider||_supportProvider(e.type);
        NSString* refusal=supported&&_missionRefusalProvider?_missionRefusalProvider(e.type):nil;
        if(supported&&!refusal)++available;
    }
    _ministryInfoTitle.stringValue=subtitle;
    _ministryInfoBody.stringValue=desc;
    _ministryInfoCount.stringValue=[NSString stringWithFormat:@"可用建筑：%zu / %zu",available,cat.entries.size()];
    _ministryInfoView.hidden=NO;
}
- (void)refreshHeading {
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(categories.empty()){_headingButton.title=@"营造";_headingButton.hoverHint=nil;return;}
    const NSInteger selected=std::max<NSInteger>(0,std::min<NSInteger>(NSInteger(categories.size())-1,_selectedCategory));
    const auto& category=categories[size_t(selected)];
    NSString* hotkey=game_lab::cityMinistryKey(selected);
    NSString* categoryName=[NSString stringWithUTF8String:category.name];
    // Stable title; hints live in the tooltip, not in the visible header.
    _headingButton.title=category.uiCategory==game_lab::OriginalBuildingUICategory::Infrastructure?@"":categoryName;
    _headingButton.enabled=_headingButton.title.length>0;
    _headingButton.hoverHint=nil;
    _headingButton.accessibilityLabel=categoryName;
    if(category.uiCategory==game_lab::OriginalBuildingUICategory::Religion){
        _headingButton.hoverHint=@"举行祭祀";
        _headingButton.accessibilityLabel=@"宗教：举行祭祀";
        _headingButton.toolTip=hotkey?[NSString stringWithFormat:@"宗教（快捷键 %@）：点击选择神明与祭品",hotkey]:@"宗教：点击选择神明与祭品";
        return;
    }
    _headingButton.toolTip=hotkey
        ?[NSString stringWithFormat:@"%@（快捷键 %@）：点击打开大臣报告",categoryName,hotkey]
        :[NSString stringWithFormat:@"%@：点击打开大臣报告",categoryName];
}
- (void)headingClicked:(id)sender {
    (void)sender;
    if(self.onHeading){self.onHeading();return;}
    if(self.onHeaderClick)self.onHeaderClick();
}
- (NSString*)ministrySummaryText {return _ministrySummaryText;}
- (void)setMinistrySummaryText:(NSString*)text {
    NSString* copy=[text copy];
    if(copy==_ministrySummaryText||[copy isEqualToString:_ministrySummaryText])return;
    _ministrySummaryText=copy;
    [self setNeedsLayout:YES];
    self.needsDisplay=YES;
}
// Reserved summary band between the heading rule and the building grid. Its
// height is derived from the wrapped text so the optional block never clips.
- (NSRect)ministrySummaryRect {
    if(!_ministrySummaryText.length)return NSZeroRect;
    const CGFloat width=MAX(1.0,NSWidth(self.bounds));
    const CGFloat headerY=MAX(0.0,NSHeight(self.bounds)-kPaletteHeaderBand);
    const NSSize limit=NSMakeSize(MAX(40.0,width-16.0),MAX(20.0,headerY-8.0));
    NSMutableParagraphStyle* paragraph=[[NSMutableParagraphStyle alloc] init];
    paragraph.alignment=NSTextAlignmentCenter;paragraph.lineBreakMode=NSLineBreakByWordWrapping;
    NSDictionary* attrs=@{
        NSFontAttributeName:[NSFont systemFontOfSize:10.5 weight:NSFontWeightMedium],
        NSParagraphStyleAttributeName:paragraph};
    const NSRect textRect=[_ministrySummaryText boundingRectWithSize:limit
        options:NSStringDrawingUsesLineFragmentOrigin attributes:attrs];
    const CGFloat height=MIN(limit.height,MAX(26.0,std::ceil(textRect.size.height)+12.0));
    return NSMakeRect(4.0,headerY-height,MAX(1.0,width-8.0),height);
}
- (void)drawMinistrySummary {
    const NSRect section=[self ministrySummaryRect];
    if(NSIsEmptyRect(section))return;
    NSGradient* plate=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:.235 green:.150 blue:.075 alpha:.94]
        endingColor:[NSColor colorWithCalibratedRed:.180 green:.110 blue:.055 alpha:.96]];
    [plate drawInRect:section angle:90];
    NSBezierPath* border=[NSBezierPath bezierPathWithRect:NSInsetRect(section,0.5,0.5)];
    [[NSColor colorWithCalibratedRed:.72 green:.56 blue:.32 alpha:.50] setStroke];
    border.lineWidth=1.0;[border stroke];
    NSMutableParagraphStyle* paragraph=[[NSMutableParagraphStyle alloc] init];
    paragraph.alignment=NSTextAlignmentCenter;paragraph.lineBreakMode=NSLineBreakByWordWrapping;
    NSDictionary* attrs=@{
        NSFontAttributeName:[NSFont systemFontOfSize:10.5 weight:NSFontWeightMedium],
        NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:.97 green:.90 blue:.73 alpha:.94],
        NSParagraphStyleAttributeName:paragraph};
    [_ministrySummaryText drawInRect:NSInsetRect(section,8.0,6.0) withAttributes:attrs];
    [[NSColor colorWithCalibratedRed:.86 green:.68 blue:.34 alpha:.38] setFill];
    NSRectFill(NSMakeRect(NSMinX(section)+6.0,NSMinY(section),
        MAX(0.0,NSWidth(section)-12.0),1.0));
}
- (NSInteger)selectedCategoryIndex {return _selectedCategory;}
- (void)setSelectedCategoryIndex:(NSInteger)index {[self selectCategoryIndex:index];}
- (void)selectCategoryIndex:(NSInteger)index {
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(categories.empty()){_selectedCategory=0;[self updateTabStates];return;}
    const NSInteger clamped=std::max<NSInteger>(0,std::min<NSInteger>(NSInteger(categories.size())-1,index));
    if(![self categoryAvailable:clamped])return;
    [self dismissPriceList];
    if(clamped==_selectedCategory&&!_buttons.empty()&&!_irrigationOpen){[self updateTabStates];[self refreshHeading];return;}
    _selectedCategory=clamped;_irrigationOpen=NO;
    [self updateMinistrySubpanels];
    self.needsLayout=YES;
    [self updateTabStates];
    [self refreshHeading];
    [self refresh];
    if(_rows&&_scroll&&_rows.frame.size.height>_scroll.contentView.bounds.size.height+1.0)
        [_scroll flashScrollers];
}
- (void)updateTabStates {
    for(size_t i=0;i<_tabButtons.size();++i){
        NSButton* tab=_tabButtons[i];
        tab.enabled=[self categoryAvailable:NSInteger(i)];
        tab.state=NSInteger(i)==_selectedCategory?NSControlStateValueOn:NSControlStateValueOff;
        tab.needsDisplay=YES;
    }
}
- (void)setCategoryIconProvider:(NSImage* (^)(NSInteger categoryIndex, NSInteger state))provider {
    _categoryIconProvider=[provider copy];
    [self refreshCategoryIcons];
}
- (void)setCategoryIconProviderForState:(NSImage* (^)(NSInteger,NSInteger))provider {
    [self setCategoryIconProvider:provider];
}
- (NSImage* (^)(NSInteger,NSInteger))categoryIconProviderForState {
    return _categoryIconProvider;
}
- (void)refreshCategoryIcons {
    for(size_t i=0;i<_tabButtons.size();++i){
        NSButton* tab=_tabButtons[i];
        if(![tab isKindOfClass:[OriginalPaletteTabButton class]])continue;
        OriginalPaletteTabButton* ministry=(OriginalPaletteTabButton*)tab;
        if(_categoryIconProvider){
            ministry.categoryIcon=_categoryIconProvider(NSInteger(i),OriginalPaletteIconStateNormal);
            ministry.hoverIcon=_categoryIconProvider(NSInteger(i),OriginalPaletteIconStateHover);
            ministry.selectedIcon=_categoryIconProvider(NSInteger(i),OriginalPaletteIconStateSelected);
            ministry.disabledIcon=_categoryIconProvider(NSInteger(i),OriginalPaletteIconStateDisabled);
        }else{
            ministry.categoryIcon=nil;ministry.hoverIcon=nil;
            ministry.selectedIcon=nil;ministry.disabledIcon=nil;
        }
        ministry.needsDisplay=YES;
    }
}
- (void)setActiveType:(NSInteger)activeType {
    _activeType=activeType;
    [self updateMinistrySubpanels];
    for(size_t i=0;i<_buttons.size();++i){
        NSButton* button=_buttons[i];
        const BOOL parent=button.tag<0&&button.tag==game_lab::originalPalettePriceGroup(activeType);
        button.state=(activeType&&(button.tag==activeType||parent))?NSControlStateValueOn:NSControlStateValueOff;
    }
}
- (void)activateCategoryIndex:(NSInteger)index {
    const NSInteger previous=_selectedCategory;
    [self selectCategoryIndex:index];
    // A real ministry switch exits the previous tool, as observed in Stage
    // 52; programmatic refreshes and repeated clicks need not cancel it.
    if(_selectedCategory!=previous&&_onUserCategoryChange)_onUserCategoryChange();
}
- (void)tabSelected:(NSButton*)button {
    [self activateCategoryIndex:button.tag];
}
- (BOOL)showingIrrigationTools {return _irrigationOpen;}
- (BOOL)showingMarketsSubmenu {return _openGroup==game_lab::kMarketsGroup;}
- (BOOL)showingShopsSubmenu {return _openGroup==game_lab::kShopsGroup;}
- (NSView*)priceList {return _priceList;}
- (BOOL)dismissPriceList {
    if(!_priceList)return NO;
    [_priceList removeFromSuperview];_priceList=nil;_openGroup=0;
    return YES;
}
- (void)showPriceListFor:(NSButton*)parent {
    if(!self.superview)return;
    const auto& children=game_lab::originalPriceChoices(parent.tag);
    NSMutableArray<OriginalPaletteButton*>* rows=[NSMutableArray array];
    for(const auto& choice:children){
        const NSInteger type=choice.type;
        const BOOL back=type==game_lab::kCommerceBack;
        if(![self entryAvailable:type])continue;
        auto* row=[[OriginalPaletteButton alloc] initWithFrame:NSZeroRect];
        row.priceRow=YES;row.title=[NSString stringWithUTF8String:choice.name];
        row.buildingCost=!back&&_costProvider?_costProvider(type):-1;
        row.enabled=back||!_supportProvider||_supportProvider(type);
        row.target=self;row.action=@selector(buttonSelected:);row.tag=type;
        row.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-%ld",(long)type];
        row.accessibilityLabel=row.buildingCost<0?row.title:[NSString stringWithFormat:@"%@ %ld 金",row.title,(long)row.buildingCost];
        row.toolTip=row.accessibilityLabel;
        __weak OriginalBuildPaletteView* weakSelf=self;
        __weak OriginalPaletteButton* anchor=row;
        row.onContextHelp=^{
            OriginalBuildPaletteView* owner=weakSelf;
            if(owner&&owner.onToolContextHelp&&anchor)owner.onToolContextHelp(type,anchor);
        };
        [rows addObject:row];
    }
    if(rows.count<=1)return;
    _openGroup=parent.tag;
    constexpr CGFloat width=186,pitch=28;
    const CGFloat h=pitch*rows.count;
    const auto anchor=[parent convertRect:parent.bounds toView:self.superview];
    const CGFloat bottom=std::clamp(round(NSMidY(anchor)-h+pitch*.5),4.,std::max(4.,NSHeight(self.superview.bounds)-h-4));
    _priceList=[[NSView alloc] initWithFrame:NSMakeRect(NSMinX(self.frame)-width-3,bottom,width,h)];
    _priceList.accessibilityIdentifier=@"original-building-price-list";
    _priceList.autoresizingMask=NSViewMinXMargin|NSViewMinYMargin;
    for(NSUInteger i=0;i<rows.count;++i){
        rows[i].frame=NSMakeRect(0,h-(i+1)*pitch,width,pitch);
        [_priceList addSubview:rows[i]];
    }
    [self.superview addSubview:_priceList positioned:NSWindowAbove relativeTo:nil];
}
- (void)buttonSelected:(NSButton*)button {
    if(!button.enabled||![self entryAvailable:button.tag])return;
    const BOOL repeated=_openGroup&&button.tag==_openGroup;
    [self dismissPriceList];
    if(repeated||button.tag==game_lab::kCommerceBack)return;
    if(game_lab::originalPaletteNavigationType(button.tag)){
        if(_onUserCategoryChange)_onUserCategoryChange();
        else self.activeType=0;
        if(button.tag==game_lab::kIrrigationGroup||button.tag==game_lab::kIrrigationBack){
            _irrigationOpen=button.tag==game_lab::kIrrigationGroup;
            [self refresh];
        }else [self showPriceListFor:button];
        return;
    }
    self.activeType=button.tag;
    if(_onSelect)_onSelect(button.tag);
}
- (void)refresh {
    [self rebuildGridWithOffsetFromTop:0];
}
- (void)refreshKeepingScroll {
    if(!_rows||!_scroll)return;
    const CGFloat offset=std::max<CGFloat>(0.0,NSHeight(_rows.frame)-NSMaxY(_scroll.contentView.bounds));
    [self rebuildGridWithOffsetFromTop:offset];
}
- (void)rebuildGridWithOffsetFromTop:(CGFloat)offsetFromTop {
    if(!_rows||!_scroll)return;
    for(NSView* view in [_rows.subviews copy])[view removeFromSuperview];
    _buttons.clear();
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(categories.empty()){_rows.frame=NSMakeRect(0,0,std::max(1.0,_scroll.frame.size.width),1);return;}
    NSInteger selected=std::max<NSInteger>(0,std::min<NSInteger>(NSInteger(categories.size())-1,_selectedCategory));
    [self updateTabStates];
    if(![self categoryAvailable:selected]){
        for(size_t i=1;i<categories.size();++i)if([self categoryAvailable:NSInteger(i)]){
            _selectedCategory=selected=NSInteger(i);_irrigationOpen=NO;[self dismissPriceList];
            [self updateTabStates];[self refreshHeading];break;
        }
    }
    const auto& category=categories[size_t(selected)];
    static const std::vector<game_lab::OriginalPaletteEntry> irrigation{
        {202,"灌溉渠"},{203,"水泵"},{game_lab::kIrrigationBack,"返回"}};
    const auto groupAvailable=[&](const auto& children){
        return std::any_of(children.begin(),children.end(),[&](const auto& child){
            return !game_lab::originalPaletteNavigationType(child.type)&&
                (!_supportProvider||_supportProvider(child.type))&&
                (!_missionRefusalProvider||!_missionRefusalProvider(child.type));
        });
    };
    if(_irrigationOpen&&!groupAvailable(irrigation))_irrigationOpen=NO;
    if(_openGroup&&![self entryAvailable:_openGroup])[self dismissPriceList];
    const auto& entries=_irrigationOpen?irrigation:category.entries;
    const NSRect gridFrame=[self selectorGridFrame];
    if(!NSEqualRects(_scroll.frame,gridFrame)){
        _scroll.frame=gridFrame;
        [_scroll tile];
        [self layoutConstructionReadout];
        self.needsDisplay=YES;
    }
    NSClipView* clip=_scroll.contentView;
    const CGFloat width=std::max(1.0,NSWidth(clip.bounds));
    const CGFloat viewportHeight=std::max(1.0,NSHeight(clip.bounds));
    constexpr size_t columns=game_lab::kOriginalSelectorColumns;
    constexpr CGFloat rowHeight=game_lab::kOriginalSelectorPitch;
    constexpr CGFloat slotH=game_lab::kOriginalSelectorSlotH;
    constexpr CGFloat cellWidth=game_lab::kOriginalSelectorSlotW;
    const size_t rowCount=(entries.size()+columns-1)/columns;
    const CGFloat contentHeight=rowCount==0?0.0:double(rowCount-1)*rowHeight+slotH;
    const CGFloat height=std::max(viewportHeight,contentHeight);
    _rows.frame=NSMakeRect(0,0,width,height);
    __weak OriginalBuildPaletteView* weakSelf=self;
    for(size_t i=0;i<entries.size();++i){
        const auto& entry=entries[i];
        if(!entry.name||![self entryAvailable:entry.type])continue;
        const size_t row=i/columns,column=i%columns;
        OriginalPaletteButton* button=[[OriginalPaletteButton alloc] initWithFrame:
            NSMakeRect(column*cellWidth,height-double(row)*rowHeight-slotH,cellWidth,slotH)];
        button.title=[NSString stringWithUTF8String:entry.name];
        button.target=self;button.action=@selector(buttonSelected:);
        button.bezelStyle=NSBezelStyleSmallSquare;
        button.tag=entry.type;
        button.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-%ld",(long)entry.type];
        button.accessibilityLabel=[NSString stringWithUTF8String:entry.name];
        const bool navigation=game_lab::originalPaletteNavigationType(entry.type);
        NSInteger cost=!navigation&&_costProvider?_costProvider(entry.type):-1;
        const bool isCommerceGroup=entry.type==game_lab::kMarketsGroup||entry.type==game_lab::kShopsGroup;
        const bool priceGroup=navigation&&entry.type!=game_lab::kIrrigationGroup&&entry.type!=game_lab::kIrrigationBack;
        const BOOL available=!priceGroup||groupAvailable(game_lab::originalPriceChoices(entry.type));
        const BOOL supported=navigation?available:(!_supportProvider||_supportProvider(entry.type));
        NSString* missionRefusal=!navigation&&supported&&_missionRefusalProvider?_missionRefusalProvider(entry.type):nil;
        button.enabled=supported&&!missionRefusal;
        button.buildingCost=cost;
        button.buildingArt=_buildingArtProvider?_buildingArtProvider(entry.type):nil;
        if(button.buildingArt&&_buildingHoverArtProvider)
            button.buildingHoverArt=_buildingHoverArtProvider(entry.type);
        NSString* entryName=[NSString stringWithUTF8String:entry.name];
        const bool monumentCategory=category.name&&std::string(category.name)=="纪念物";
        button.toolTip=entry.type==game_lab::kHuntingGroup?@"渔猎 · 点击查看建筑与费用":isCommerceGroup
            ?(available
                ?(entry.type==game_lab::kMarketsGroup
                    ?@"集市 · 点击展开：普通市场、大市场"
                    :@"店铺 · 点击展开：在集市空铺位开设食品铺等摊位")
                :[NSString stringWithFormat:@"%@ · 本关不可建造",entryName])
            :priceGroup?[entryName stringByAppendingString:available?@" · 点击查看建筑与费用":@" · 本关不可建造"]
            :navigation?entryName:!supported
            ?(monumentCategory
                ?[NSString stringWithFormat:@"%@ · 玩家可建纪念物暂未接入放置（10 座奇观已禁用）；战役预置纪念物正常显示",entryName]
                :[NSString stringWithFormat:@"%@ · 暂未接入放置；战役预置建筑正常显示",entryName])
            :missionRefusal?[NSString stringWithFormat:@"%@ · %@",entryName,missionRefusal]
            :cost>=0
            ?[NSString stringWithFormat:@"%@ · 费用 %ld 金 · R 旋转 / 右键取消",entryName,(long)cost]
            :[NSString stringWithFormat:@"%@ · R 旋转 / 右键取消",entryName];
        const NSInteger toolType=entry.type;
        __weak OriginalPaletteButton* weakButton=button;
        button.onContextHelp=^{
            OriginalBuildPaletteView* strongSelf=weakSelf;
            if(strongSelf&&strongSelf.onToolContextHelp&&weakButton)
                strongSelf.onToolContextHelp(toolType,weakButton);
        };
        [_rows addSubview:button];_buttons.push_back(button);
    }
    [self setActiveType:_activeType];
    _lastWidth=width;_lastViewportHeight=viewportHeight;
    // The non-flipped document grows upward. New categories start at the
    // top, while a resize keeps the same reading position where it still fits.
    const CGFloat maxY=std::max<CGFloat>(0.0,height-viewportHeight);
    [clip scrollToPoint:NSMakePoint(0.0,std::clamp(maxY-offsetFromTop,0.0,maxY))];
    [_scroll reflectScrolledClipView:clip];
}
- (NSRect)headingFrame {
    const CGFloat detailX=_tabWidth+9.0;
    return NSMakeRect(detailX,NSHeight(self.bounds)-kPaletteHeadingInset,
        MAX(1.0,NSWidth(self.bounds)-detailX-4.0),kPaletteHeadingHeight);
}
- (NSRect)selectorGridFrame {
    const CGFloat width=MAX(1.0,NSWidth(self.bounds));
    const CGFloat height=MAX(1.0,NSHeight(self.bounds));
    // HYPOTHESIS(ui-cabinet-resize): larger windows extend the information
    // well, not the two-row shelf. Keep horizontal pitch and tool hit areas.
    const CGFloat twoRows=game_lab::kOriginalSelectorPitch+game_lab::kOriginalSelectorSlotH;
    const CGFloat left=std::max(_tabWidth,std::min(CGFloat(game_lab::kOriginalSelectorLeft),
        width-double(game_lab::kOriginalSelectorColumns)*game_lab::kOriginalSelectorSlotW));
    const CGFloat gridW=MAX(1.0,MIN(width-left,
        double(game_lab::kOriginalSelectorColumns)*game_lab::kOriginalSelectorSlotW));
    return NSMakeRect(left,0,gridW,std::clamp(height-kPaletteHeaderBand,1.0,twoRows));
}
- (void)layoutConstructionReadout {
    if(!_constructionReadout)return;
    // The readout stays in the dark well, above the engraved shelf.
    const CGFloat gridX=_tabWidth;
    const CGFloat top=MAX(0.0,NSHeight(self.bounds)-kPaletteHeaderBand);
    _constructionReadout.frame=NSMakeRect(gridX+9.0,
        MAX(NSMaxY(_scroll.frame)+3.0,MIN(top-52.0,NSMaxY(_scroll.frame)+222.0)),
        MAX(1.0,NSWidth(self.bounds)-gridX-18.0),48.0);
}
- (void)layout {
    [super layout];
    const CGFloat width=self.bounds.size.width;
    const CGFloat height=self.bounds.size.height;
    // DATA1024 right panel: 46pt ministry strip + inset 162pt shelf inside the
    // 226pt panel (3pt padding each side).
    const CGFloat tabWidth=MIN(46.0,MAX(38.0,width*0.21));
    _tabWidth=tabWidth;
    const CGFloat body=MAX(1.0,height-kPaletteHeaderBand);
    NSRect heading=[self headingFrame];
    for(NSArray<NSButton*>* group in _ministryOverlays.allValues)
        for(NSUInteger i=0;i<group.count;++i)group[i].frame=NSMakeRect(59,height-55-20*i,154,18);
    if(_ministryOverlays[@(_selectedCategory)].count||
       (_selectedCategory==game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Housing)&&_populationPanel)){
        // Keep the caption below the roof; give the first overlay its own row.
        heading.origin.y+=2;heading.size.height-=2;
    }
    _headingButton.frame=heading;
    _populationPanel.frame=NSMakeRect(57,height-301,160,264);
    _agriculturePanel.frame=NSMakeRect(57,height-301,160,224);
    // Industry has just one overlay. Its wage panel begins one row earlier.
    _industryPanel.frame=NSMakeRect(57,height-298,160,240);
    _commercePanel.frame=NSMakeRect(57,height-301,160,224);
    _governmentPanel.frame=NSMakeRect(57,height-301,160,224);
    // Keep the lower edge clear of the tool grid, even with four overlay buttons.
    _ministryInfoView.frame=NSMakeRect(57,height-301,160,224);
    _tabs.frame=NSMakeRect(0,0,tabWidth,body);
    const CGFloat offsetFromTop=std::max<CGFloat>(0.0,
        NSHeight(_rows.frame)-NSMaxY(_scroll.contentView.bounds));
    _rows.cabinetArt=self.cabinetArt;
    _scroll.frame=[self selectorGridFrame];
    [self layoutConstructionReadout];
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(!categories.empty()){
        const size_t visible=std::count_if(_tabButtons.begin(),_tabButtons.end(),[](NSButton* button){return !button.hidden;});
        const CGFloat step=MIN(38.0,MAX(19.0,(body-4.0)/double(std::max<size_t>(1,visible))));
        const CGFloat top=body-2.0;
        size_t row=0;
        for(NSButton* tab:_tabButtons)
            tab.frame=tab.hidden?NSZeroRect:NSMakeRect(0,top-step*double(++row),tabWidth,step-2.0);
    }
    const NSRect viewport=_scroll.contentView.bounds;
    if(std::fabs(NSWidth(viewport)-_lastWidth)>0.5||
       std::fabs(NSHeight(viewport)-_lastViewportHeight)>0.5)
        [self rebuildGridWithOffsetFromTop:offsetFromTop];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const NSRect bounds=self.bounds;
    const CGFloat bodyH=MAX(0.0,NSHeight(bounds)-kPaletteHeaderBand);
    const CGFloat railW=_tabWidth;
    // Cover the unused first rail recess above the actual category buttons,
    // but stop 4pt below the tiles. Do not leave the source grey placeholder
    // visible as a slit between the wood header and the first button.
    const CGFloat railH=MAX(bodyH,NSHeight(bounds)-14.0);
    const NSRect cupboard=NSMakeRect(railW,0,MAX(0.0,NSWidth(bounds)-railW),bodyH);
    const bool original=NSEqualSizes(self.cabinetArt.size,NSMakeSize(226,458));
    if(original){
        // Only the ministry rail uses bare 2045. The rest is 1223: retain
        // the authored dark field, side bevels, carved sill and lower shelf.
        NSDictionary* hints=@{NSImageHintInterpolation:@(NSImageInterpolationNone)};
        const CGFloat inset=3.0,left=52.0-inset,w=NSWidth(bounds)-left;
        const NSRect strip=NSMakeRect(0,0,left,railH);
        if(self.selectorBacking){
            if(railH<=750.0){
                const CGFloat h=MIN(railH,750.0);
                [self.selectorBacking drawInRect:strip fromRect:NSMakeRect(inset,750-h,left,h)
                    operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:hints];
            }else{
                [self.selectorBacking drawInRect:NSMakeRect(0,railH-750.0,left,750.0)
                    fromRect:NSMakeRect(inset,0,left,750.0)
                    operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:hints];
                CGFloat remaining=railH-750.0;
                while(remaining>0){
                    const CGFloat slice=MIN(remaining,600.0);
                    remaining-=slice;
                    [self.selectorBacking drawInRect:NSMakeRect(0,remaining,left,slice)
                        fromRect:NSMakeRect(inset,40.0,left,slice)
                        operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:hints];
                }
            }
        }
        constexpr CGFloat sill=6.0;
        const CGFloat shelfH=MIN(bodyH,NSHeight(_scroll.frame)+sill);
        const CGFloat infoH=bodyH-shelfH;
        // NSImage source rectangles use a bottom-left origin. At 1024x768
        // y44..311 is the original dark region at 45..312; only it resizes.
        if(infoH>0)[self.cabinetArt drawInRect:NSMakeRect(left,shelfH,w,infoH)
            fromRect:NSMakeRect(52,458-313,w,313-45) operation:NSCompositingOperationSourceOver
            fraction:1 respectFlipped:YES hints:hints];
        [self.cabinetArt drawInRect:NSMakeRect(left,0,w,shelfH)
            fromRect:NSMakeRect(52,458-313-shelfH,w,shelfH) operation:NSCompositingOperationSourceOver
            fraction:1 respectFlipped:YES hints:hints];
    }else{
        NSGradient* wood=[[NSGradient alloc] initWithStartingColor:
            [NSColor colorWithCalibratedRed:.20 green:.125 blue:.060 alpha:1]
            endingColor:[NSColor colorWithCalibratedRed:.26 green:.165 blue:.080 alpha:1]];
        [wood drawInRect:bounds angle:90];
    }
    if(!original){
        [[NSColor colorWithCalibratedRed:.82 green:.62 blue:.36 alpha:.62] setStroke];
        NSBezierPath* frame=[NSBezierPath bezierPathWithRect:NSInsetRect(cupboard,0.5,0.5)];
        frame.lineWidth=1.0;[frame stroke];
        const CGFloat shelf=NSMaxY(_scroll.frame)+.5;
        NSBezierPath* rule=[NSBezierPath bezierPath];
        [rule moveToPoint:NSMakePoint(NSMinX(cupboard)+1.0,shelf)];
        [rule lineToPoint:NSMakePoint(NSMaxX(cupboard)-1.0,shelf)];
        rule.lineWidth=1.0;[rule stroke];
    }
    // Optional original-style ministry summary above the building grid.
    if(_ministrySummaryText.length)[self drawMinistrySummary];
    // Clean carved rule under the active-ministry heading.
    const CGFloat headerY=MAX(0.0,NSHeight(self.bounds)-kPaletteHeaderBand);
    const CGFloat ruleW=(_populationPanel&&!_populationPanel.hidden)?railW:NSWidth(self.bounds);
    [[NSColor colorWithCalibratedRed:.82 green:.64 blue:.31 alpha:.34] setFill];
    NSRectFill(NSMakeRect(0,headerY,ruleW,1));
}
@end
