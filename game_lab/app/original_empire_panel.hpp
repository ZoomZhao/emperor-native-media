// SPDX-License-Identifier: MIT
// Interactive Empire map dialog. Rows come from the live AppMapSurface trade
// context; actions are forwarded through blocks so the App keeps a single
// trade/gift/diplomacy path. Buttons without an engine backend are still wired
// and report a named "not connected" result instead of pretending to act.
//
// The window uses the same warm imperial lacquer-and-gold chrome as the
// China_Interface.sg3 city screen: a dark lacquer frame, gold header rule,
// a dark partner table with gold column headings and a bronze selection, and
// carved lacquer action plates instead of gray Aqua buttons.
#pragma once
#import <AppKit/AppKit.h>
#include "original_empire_places.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace game_lab {
// Both the visible amount and the dispatched cash amount use this value.
inline constexpr int32_t kEmpireTributeCash=500;
inline NSString* empireTributeTitle(bool demand){
    return [NSString stringWithFormat:@"%@ %d 金",demand?@"索取贡金":@"进贡",kEmpireTributeCash];
}
struct EmpirePartnerRow {
    unsigned index=0;
    EmpirePlace place;
    bool local=false;
    bool alive=false;
    bool seaRoute=false;
    bool blocked=false;
    int32_t relation=0;
    std::string status;
    std::string relationName;
    std::string routeName;
    std::string buys;
    std::string sells;
    std::string buyingQuota;
    std::string sellingQuota;
    std::string envoys;
    std::string tradeRequestStatus;
    bool canRequestTrade=false;
    bool canViewAnnualTribute=false;
};
}

// ---------------------------------------------------------------------------
// Imperial lacquer palette for the Empire dialog. Self-contained so the panel
// never depends on private classes in main.mm or another worker's header.
// ---------------------------------------------------------------------------
static inline NSColor* OriginalEmpireLacquerColor(void) {
    return [NSColor colorWithCalibratedRed:0.125 green:0.085 blue:0.048 alpha:1.0];
}
static inline NSColor* OriginalEmpireTableColor(void) {
    return [NSColor colorWithCalibratedRed:0.100 green:0.068 blue:0.038 alpha:1.0];
}
static inline NSColor* OriginalEmpireTableAltColor(void) {
    return [NSColor colorWithCalibratedRed:0.122 green:0.084 blue:0.047 alpha:1.0];
}
static inline NSColor* OriginalEmpireGoldColor(void) {
    return [NSColor colorWithCalibratedRed:0.80 green:0.62 blue:0.30 alpha:1.0];
}
static inline NSColor* OriginalEmpireBrightGoldColor(void) {
    return [NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.49 alpha:1.0];
}
static inline NSColor* OriginalEmpireGoldTextColor(void) {
    return [NSColor colorWithCalibratedRed:0.96 green:0.84 blue:0.55 alpha:1.0];
}
static inline NSColor* OriginalEmpireIvoryColor(void) {
    return [NSColor colorWithCalibratedRed:0.96 green:0.91 blue:0.78 alpha:1.0];
}
// PingFang SC carries the game's Chinese voice; fall back to the macOS system
// font when the family is unavailable so builds never depend on it.
static inline NSFont* OriginalEmpireFont(CGFloat size,BOOL semibold) {
    NSString* name=semibold?@"PingFangSC-Semibold":@"PingFangSC-Regular";
    NSFont* font=[NSFont fontWithName:name size:size];
    if(font)return font;
    return semibold?[NSFont systemFontOfSize:size weight:NSFontWeightSemibold]:
                   [NSFont systemFontOfSize:size];
}

// Lacquer backdrop with the double carved-gold frame used by the city chrome.
@interface OriginalEmpireBackdropView : NSView
@end
@implementation OriginalEmpireBackdropView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const NSRect bounds=self.bounds;
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:0.155 green:0.104 blue:0.058 alpha:1.0]
        endingColor:[NSColor colorWithCalibratedRed:0.095 green:0.064 blue:0.036 alpha:1.0]];
    [gradient drawInRect:bounds angle:90];
    NSBezierPath* outer=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,0.5,0.5)];
    [OriginalEmpireGoldColor() setStroke];outer.lineWidth=1.0;[outer stroke];
    NSBezierPath* inner=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,4.5,4.5)];
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.28] setStroke];
    inner.lineWidth=1.0;[inner stroke];
}
@end

// Column header cell: lacquer plate, gold type and a carved bottom rule.
@interface OriginalEmpireHeaderCell : NSTableHeaderCell
@end
@implementation OriginalEmpireHeaderCell
- (void)drawWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    (void)controlView;
    [[NSColor colorWithCalibratedRed:0.145 green:0.100 blue:0.056 alpha:1.0] setFill];
    NSRectFill(cellFrame);
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.30] setFill];
    NSRectFill(NSMakeRect(NSMaxX(cellFrame)-1,NSMinY(cellFrame)+3,1,MAX(1.0,NSHeight(cellFrame)-6)));
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.55] setFill];
    NSRectFill(NSMakeRect(NSMinX(cellFrame),NSMinY(cellFrame),NSWidth(cellFrame),1));
    NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
    style.alignment=self.alignment;style.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary* attributes=@{
        NSFontAttributeName:self.font?self.font:OriginalEmpireFont(11.0,YES),
        NSForegroundColorAttributeName:self.textColor?self.textColor:OriginalEmpireGoldTextColor(),
        NSParagraphStyleAttributeName:style};
    const NSSize textSize=[self.stringValue sizeWithAttributes:attributes];
    NSRect textRect=NSMakeRect(NSMinX(cellFrame)+8,NSMidY(cellFrame)-textSize.height/2.0,
        MAX(1.0,NSWidth(cellFrame)-16),textSize.height+1);
    [self.stringValue drawInRect:textRect withAttributes:attributes];
}
@end

// Header view: paints the lacquer strip, then lets every column header cell draw
// itself, and finishes with a gold rule along the table edge.
@interface OriginalEmpireHeaderView : NSTableHeaderView
@end
@implementation OriginalEmpireHeaderView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [[NSColor colorWithCalibratedRed:0.145 green:0.100 blue:0.056 alpha:1.0] setFill];
    NSRectFill(self.bounds);
    NSTableView* table=self.tableView;
    if(table){
        for(NSInteger index=0;index<table.numberOfColumns;++index){
            const NSRect rect=[self headerRectOfColumn:index];
            if(!NSIntersectsRect(rect,dirty))continue;
            NSCell* cell=table.tableColumns[NSUInteger(index)].headerCell;
            [cell drawWithFrame:rect inView:self];
        }
    }
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.60] setFill];
    NSRectFill(NSMakeRect(0,0,NSWidth(self.bounds),1));
}
@end

// Row view: subtle lacquer alternation and a bronze selection with a gold edge
// so the ivory/gold partner text stays crisp when a row is active.
@interface OriginalEmpireRowView : NSTableRowView
@end
@implementation OriginalEmpireRowView
- (void)drawBackgroundInRect:(NSRect)dirtyRect {
    NSColor* background=self.backgroundColor?self.backgroundColor:OriginalEmpireTableColor();
    [background setFill];NSRectFill(dirtyRect);
}
- (void)drawSelectionInRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    const NSRect bounds=self.bounds;
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:0.360 green:0.235 blue:0.100 alpha:1.0]
        endingColor:[NSColor colorWithCalibratedRed:0.255 green:0.160 blue:0.070 alpha:1.0]];
    [gradient drawInRect:bounds angle:90];
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.90] setFill];
    NSRectFill(NSMakeRect(NSMinX(bounds)+1,NSMinY(bounds),2,NSHeight(bounds)));
    NSBezierPath* border=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,0.5,0.5)];
    [[OriginalEmpireBrightGoldColor() colorWithAlphaComponent:0.50] setStroke];
    border.lineWidth=1.0;[border stroke];
}
- (void)drawSeparatorInRect:(NSRect)dirtyRect {
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.14] setFill];
    NSRectFill(NSMakeRect(NSMinX(dirtyRect),NSMinY(dirtyRect),NSWidth(dirtyRect),1));
}
@end

// Carved lacquer-and-gold action plate. mouseDown:/mouseUp: never run a modal
// tracking loop, so real clicks and -performClick: both fire immediately while
// hover/press/disabled states stay visible.
@interface OriginalEmpireChromeButton : NSButton {
    BOOL _hovered;
    BOOL _pressed;
    NSTrackingArea* _hoverTracking;
}
@end
@implementation OriginalEmpireChromeButton
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        [self setButtonType:NSButtonTypeMomentaryPushIn];
        self.bezelStyle=NSBezelStyleSmallSquare;
        self.focusRingType=NSFocusRingTypeNone;
        self.font=OriginalEmpireFont(12.0,YES);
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
- (void)mouseDown:(NSEvent*)event {
    if(!self.enabled)return;
    const NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    _pressed=NSPointInRect(point,self.bounds);self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const BOOL wasPressed=_pressed;_pressed=NO;self.needsDisplay=YES;
    if(!wasPressed||!self.enabled)return;
    const NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    if(NSPointInRect(point,self.bounds))[self sendAction:self.action to:self.target];
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL pressed=_pressed||self.highlighted;
    const BOOL lit=active&&(_hovered||pressed);
    CGFloat red=.185,green=.120,blue=.060;
    if(!active){red=.112;green=.080;blue=.046;}
    else if(pressed){red=.300;green=.190;blue=.082;}
    else if(_hovered){red=.250;green=.160;blue=.076;}
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.5,0.5)
        xRadius:3 yRadius:3];
    NSColor* top=[NSColor colorWithCalibratedRed:red*1.22 green:green*1.22 blue:blue*1.15 alpha:active?1.0:0.55];
    NSColor* bottom=[NSColor colorWithCalibratedRed:red*0.72 green:green*0.72 blue:blue*0.72 alpha:active?1.0:0.55];
    [[[NSGradient alloc] initWithStartingColor:top endingColor:bottom] drawInBezierPath:plate angle:90];
    NSColor* gold=lit?OriginalEmpireBrightGoldColor():
        [OriginalEmpireGoldColor() colorWithAlphaComponent:active?0.92:0.32];
    [gold setStroke];plate.lineWidth=lit?1.6:1.0;[plate stroke];
    [[NSColor colorWithCalibratedRed:0.96 green:0.80 blue:0.40 alpha:active?0.55:0.18] setFill];
    NSRectFill(NSMakeRect(3,NSHeight(self.bounds)-3,MAX(0.0,NSWidth(self.bounds)-6),1));
    if(self.title.length){
        NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
        style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
        NSDictionary* attributes=@{
            NSFontAttributeName:self.font?self.font:OriginalEmpireFont(12.0,YES),
            NSForegroundColorAttributeName:!active?
                [OriginalEmpireGoldColor() colorWithAlphaComponent:0.38]:
                (lit?[NSColor colorWithCalibratedRed:1.0 green:0.95 blue:0.76 alpha:1.0]:
                     OriginalEmpireIvoryColor()),
            NSParagraphStyleAttributeName:style};
        const NSSize textSize=[self.title sizeWithAttributes:attributes];
        const NSRect textRect=NSMakeRect(6,(NSHeight(self.bounds)-textSize.height)/2.0,
            MAX(1.0,NSWidth(self.bounds)-12),textSize.height+1);
        [self.title drawInRect:textRect withAttributes:attributes];
    }
}
@end

// Authored coordinates use a top-left origin. The name plate is native UI;
// both the land and city markers are decoded original assets, never stand-ins.
@interface OriginalEmpireMap : NSView {
@public
    std::vector<game_lab::EmpirePartnerRow> rows;
    NSInteger _hoveredIndex;
    NSTrackingArea* _hoverTracking;
}
@property(nonatomic,strong) NSImage* land;
@property(nonatomic,copy) NSDictionary<NSNumber*,NSImage*>* icons;
@property(nonatomic,copy) void (^choose)(unsigned);
@property(nonatomic) NSInteger selected;
- (NSRect)mapRect;
@end
@implementation OriginalEmpireMap
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    _hoveredIndex=-1;
    _selected=-1;
    return self;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (NSInteger)hitPartnerAtPoint:(NSPoint)q {
    for(auto it=rows.rbegin();it!=rows.rend();++it)
        if(_icons[@(it->place.sprite)]&&NSPointInRect(q,[self iconRect:it->place]))
            return NSInteger(it->index);
    return -1;
}
- (void)mouseMoved:(NSEvent*)event {
    const NSPoint q=[self convertPoint:event.locationInWindow fromView:nil];
    const NSInteger hit=[self hitPartnerAtPoint:q];
    if(hit!=_hoveredIndex){_hoveredIndex=hit;self.needsDisplay=YES;}
}
- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if(_hoveredIndex!=-1){_hoveredIndex=-1;self.needsDisplay=YES;}
}
- (NSRect)mapRect {
    const CGFloat scale=MIN(NSWidth(self.bounds)/848.,NSHeight(self.bounds)/746.);
    return NSMakeRect(NSMidX(self.bounds)-424*scale,NSMidY(self.bounds)-373*scale,848*scale,746*scale);
}
- (NSRect)iconRect:(const game_lab::EmpirePlace&)p {
    const auto map=[self mapRect];const CGFloat s=map.size.width/848.;
    return NSMakeRect(NSMinX(map)+s*p.x,NSMaxY(map)-s*(p.y+p.height),s*p.width,s*p.height);
}
- (NSColor*)relationColorForRow:(const game_lab::EmpirePartnerRow&)row {
    if(row.local)return OriginalEmpireBrightGoldColor();
    const auto& rn=row.relationName;
    if(rn.find("敌")!=std::string::npos||rn.find("战")!=std::string::npos||row.relation<0)
        return [NSColor colorWithCalibratedRed:0.93 green:0.38 blue:0.32 alpha:1.0];
    if(rn.find("盟")!=std::string::npos||rn.find("贡")!=std::string::npos||row.relation>=70)
        return [NSColor colorWithCalibratedRed:0.46 green:0.84 blue:0.52 alpha:1.0];
    if(rn.find("友")!=std::string::npos||rn.find("附")!=std::string::npos||row.relation>=40)
        return [NSColor colorWithCalibratedRed:0.94 green:0.78 blue:0.40 alpha:1.0];
    return [OriginalEmpireGoldColor() colorWithAlphaComponent:0.82];
}
- (void)drawLegend {
    struct LegendItem { const char* text; NSColor* color; };
    const LegendItem items[]={
        {"本城",OriginalEmpireBrightGoldColor()},
        {"盟友/良好",[NSColor colorWithCalibratedRed:0.46 green:0.84 blue:0.52 alpha:1.0]},
        {"中立/贸易",[NSColor colorWithCalibratedRed:0.94 green:0.78 blue:0.40 alpha:1.0]},
        {"敌对/紧张",[NSColor colorWithCalibratedRed:0.93 green:0.38 blue:0.32 alpha:1.0]},
    };
    NSDictionary* textAttrs=@{
        NSFontAttributeName:OriginalEmpireFont(10.5,NO),
        NSForegroundColorAttributeName:OriginalEmpireIvoryColor()};
    const CGFloat padX=10,padY=7,dot=7,gap=14;
    CGFloat totalW=padX*2;
    for(size_t i=0;i<4;++i){
        NSString* s=[NSString stringWithUTF8String:items[i].text];
        totalW+=dot+5+[s sizeWithAttributes:textAttrs].width+(i<3?gap:0);
    }
    const CGFloat h=24;
    const NSRect box=NSMakeRect(12,10,totalW,h);
    NSBezierPath* pill=[NSBezierPath bezierPathWithRoundedRect:box xRadius:4 yRadius:4];
    [[NSColor colorWithCalibratedRed:0.085 green:0.056 blue:0.030 alpha:0.88] setFill];
    [pill fill];
    [[OriginalEmpireGoldColor() colorWithAlphaComponent:0.55] setStroke];
    pill.lineWidth=1.0;[pill stroke];
    CGFloat x=NSMinX(box)+padX;
    for(size_t i=0;i<4;++i){
        NSRect dotRect=NSMakeRect(x,NSMidY(box)-dot/2.0,dot,dot);
        NSBezierPath* circle=[NSBezierPath bezierPathWithOvalInRect:dotRect];
        [items[i].color setFill];[circle fill];
        x+=dot+5;
        NSString* s=[NSString stringWithUTF8String:items[i].text];
        const NSSize sz=[s sizeWithAttributes:textAttrs];
        [s drawAtPoint:NSMakePoint(x,NSMidY(box)-sz.height/2.0) withAttributes:textAttrs];
        x+=sz.width+gap;
    }
    (void)padY;
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;[OriginalEmpireTableColor() setFill];NSRectFill(self.bounds);
    [_land drawInRect:[self mapRect]];
    for(const auto& row:rows)if(_icons[@(row.place.sprite)]){
        const auto rect=[self iconRect:row.place];
        const BOOL isSelected=(NSInteger(row.index)==_selected);
        const BOOL isHovered=(NSInteger(row.index)==_hoveredIndex&&!row.local);
        NSColor* relColor=[self relationColorForRow:row];
        // Crisp halo ring on selected or hovered city nodes
        if(isSelected||isHovered){
            const CGFloat pad=isSelected?5.0:3.5;
            NSBezierPath* ring=[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(rect,-pad,-pad)];
            [[(isSelected?OriginalEmpireBrightGoldColor():relColor) colorWithAlphaComponent:isSelected?0.24:0.14] setFill];
            [ring fill];
            [(isSelected?OriginalEmpireBrightGoldColor():relColor) setStroke];
            ring.lineWidth=isSelected?2.0:1.4;
            [ring stroke];
        }
        [_icons[@(row.place.sprite)] drawInRect:rect];
        NSString* label=[NSString stringWithUTF8String:row.place.name.c_str()];
        if(row.local)label=[label stringByAppendingString:@"（本城）"];
        if(!row.envoys.empty())label=[label stringByAppendingString:
            row.envoys.find("在途")!=std::string::npos?@" · 使节在途":@" · 待答复"];
        NSDictionary* attr=@{
            NSFontAttributeName:OriginalEmpireFont(11,YES),
            NSForegroundColorAttributeName:isSelected?OriginalEmpireBrightGoldColor():
                (isHovered?[NSColor colorWithCalibratedRed:1.0 green:0.95 blue:0.76 alpha:1.0]:OriginalEmpireIvoryColor())};
        const NSSize size=[label sizeWithAttributes:attr];
        const CGFloat padX=7.0,padY=2.5,dot=row.local?0.0:6.0,dotGap=row.local?0.0:4.0;
        const CGFloat pillW=size.width+padX*2+dot+dotGap;
        const CGFloat pillH=size.height+padY*2;
        const CGFloat pillX=std::clamp(NSMidX(rect)-pillW/2.0,4.0,MAX(4.0,NSWidth(self.bounds)-pillW-4.0));
        const CGFloat pillY=MAX(4.0,NSMinY(rect)-pillH-2.0);
        const NSRect pillRect=NSMakeRect(pillX,pillY,pillW,pillH);
        NSBezierPath* pill=[NSBezierPath bezierPathWithRoundedRect:pillRect xRadius:pillH/2.0 yRadius:pillH/2.0];
        NSColor* bg=(isSelected||isHovered)
            ?[NSColor colorWithCalibratedRed:0.165 green:0.108 blue:0.052 alpha:0.94]
            :[NSColor colorWithCalibratedRed:0.075 green:0.050 blue:0.028 alpha:0.88];
        [bg setFill];[pill fill];
        NSColor* border=isSelected?OriginalEmpireBrightGoldColor():
            (isHovered?OriginalEmpireGoldTextColor():[relColor colorWithAlphaComponent:0.75]);
        [border setStroke];pill.lineWidth=(isSelected||isHovered)?1.4:1.0;[pill stroke];
        CGFloat textX=pillX+padX;
        if(!row.local){
            NSBezierPath* indicator=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(textX,NSMidY(pillRect)-dot/2.0,dot,dot)];
            [relColor setFill];[indicator fill];
            textX+=dot+dotGap;
        }
        [label drawAtPoint:NSMakePoint(textX,NSMidY(pillRect)-size.height/2.0) withAttributes:attr];
    }
    if(_land)[self drawLegend];
}
- (void)mouseDown:(NSEvent*)event {
    const auto q=[self convertPoint:event.locationInWindow fromView:nil];
    for(auto it=rows.rbegin();it!=rows.rend();++it)
        if(_icons[@(it->place.sprite)]&&NSPointInRect(q,[self iconRect:it->place])){
            if(!it->local&&_choose)_choose(it->index);
            return;
        }
}
@end

@interface OriginalEmpirePanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate> {
    NSTableView* _table;
    OriginalEmpireMap* _map;
    NSButton* _toggle;
    NSTextField* _status;
    NSString* _generalStatus;
    NSTextField* _header;
    NSTextField* _buyingQuota;
    NSTextField* _sellingQuota;
    NSButton* _requestTrade;
    NSButton* _sendGift;
    NSButton* _demandGoods;
    NSButton* _alliance;
    NSButton* _military;
    NSButton* _payHomage;
    NSButton* _menagerie;
    NSButton* _annualTribute;
    std::vector<game_lab::EmpirePartnerRow> _rows;
    std::vector<unsigned> _partnerIndices;
}
@property(nonatomic,copy) void (^onRequestTrade)(unsigned partner);
@property(nonatomic,copy) void (^onSendGift)(unsigned partner);
@property(nonatomic,copy) void (^onDemandGoods)(unsigned partner);
@property(nonatomic,copy) void (^onAlliance)(unsigned partner);
@property(nonatomic,copy) void (^onMilitary)(unsigned partner);
@property(nonatomic,copy) void (^onPayHomage)(unsigned partner);
@property(nonatomic,copy) void (^onMenagerie)(unsigned partner);
@property(nonatomic,copy) void (^onAnnualTribute)(unsigned partner);
- (void)applyRows:(const std::vector<game_lab::EmpirePartnerRow>&)rows status:(NSString*)status;
- (void)showCentered;
- (void)setEmpireLand:(NSImage*)land icons:(NSDictionary<NSNumber*,NSImage*>*)icons;
- (NSButton*)actionButton:(NSString*)title action:(SEL)action x:(CGFloat)x identifier:(NSString*)identifier y:(CGFloat)y;
- (void)updateActionState;
- (void)clearPartnerSelection;
- (unsigned)selectedPartner;
- (BOOL)hasSelection;
@end

@implementation OriginalEmpirePanel
- (instancetype)init {
    const NSRect content=NSMakeRect(0,0,880,560);
    if(!(self=[super initWithContentRect:content
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"帝国地图 · Empire";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;self.floatingPanel=YES;
    self.minSize=NSMakeSize(760,460);
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.backgroundColor=OriginalEmpireLacquerColor();
    OriginalEmpireBackdropView* backdrop=[[OriginalEmpireBackdropView alloc] initWithFrame:content];
    backdrop.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    self.contentView=backdrop;

    _header=[NSTextField labelWithString:@"帝国 · 伙伴与外交"];
    _header.accessibilityIdentifier=@"original-empire-heading";
    _header.frame=NSMakeRect(18,content.size.height-38,content.size.width-154,22);
    _header.font=OriginalEmpireFont(15.0,YES);
    _header.textColor=OriginalEmpireGoldTextColor();
    _header.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [backdrop addSubview:_header];
    NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(16,content.size.height-46,content.size.width-32,1)];
    rule.wantsLayer=YES;
    rule.layer.backgroundColor=[OriginalEmpireGoldColor() colorWithAlphaComponent:0.75].CGColor;
    rule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [backdrop addSubview:rule];

    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:
        NSMakeRect(12,120,content.size.width-24,content.size.height-120-58)];
    scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    scroll.hasVerticalScroller=YES;scroll.borderType=NSNoBorder;scroll.drawsBackground=YES;
    scroll.backgroundColor=OriginalEmpireTableColor();
    scroll.contentView.backgroundColor=OriginalEmpireTableColor();
    scroll.contentView.drawsBackground=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    scroll.wantsLayer=YES;scroll.layer.cornerRadius=3.0;
    scroll.layer.borderWidth=1.0;
    scroll.layer.borderColor=[OriginalEmpireGoldColor() colorWithAlphaComponent:0.45].CGColor;
    _table=[[NSTableView alloc] initWithFrame:scroll.contentView.bounds];
    _table.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    NSArray<NSArray*>* columns=@[
        @[@"伙伴",@60],@[@"状态",@100],@[@"关系",@90],@[@"路线",@90],@[@"买入",@240],@[@"卖出",@240]];
    for(NSArray* spec in columns){
        NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:spec[0]];
        column.width=[spec[1] doubleValue];
        column.minWidth=44.0;
        column.resizingMask=NSTableColumnUserResizingMask|NSTableColumnAutoresizingMask;
        OriginalEmpireHeaderCell* header=[[OriginalEmpireHeaderCell alloc] initTextCell:spec[0]];
        header.font=OriginalEmpireFont(11.0,YES);
        header.textColor=OriginalEmpireGoldTextColor();
        header.alignment=NSTextAlignmentLeft;
        column.headerCell=header;
        [_table addTableColumn:column];
    }
    _table.delegate=self;_table.dataSource=self;
    _table.backgroundColor=OriginalEmpireTableColor();
    _table.gridStyleMask=NSTableViewSolidHorizontalGridLineMask;
    _table.gridColor=[OriginalEmpireGoldColor() colorWithAlphaComponent:0.14];
    _table.usesAlternatingRowBackgroundColors=NO;
    _table.allowsMultipleSelection=NO;_table.allowsEmptySelection=YES;
    _table.rowHeight=22.0;
    _table.intercellSpacing=NSMakeSize(6,2);
    _table.selectionHighlightStyle=NSTableViewSelectionHighlightStyleRegular;
    _table.columnAutoresizingStyle=NSTableViewLastColumnOnlyAutoresizingStyle;
    OriginalEmpireHeaderView* headerView=[[OriginalEmpireHeaderView alloc]
        initWithFrame:NSMakeRect(0,0,NSWidth(scroll.contentView.bounds),24)];
    _table.headerView=headerView;
    headerView.tableView=_table;
    scroll.documentView=_table;[backdrop addSubview:scroll];

    _buyingQuota=[NSTextField labelWithString:@""];
    _sellingQuota=[NSTextField labelWithString:@""];
    _buyingQuota.accessibilityIdentifier=@"original-empire-buying-quota";
    _sellingQuota.accessibilityIdentifier=@"original-empire-selling-quota";
    _buyingQuota.frame=NSMakeRect(16,96,content.size.width-32,18);
    _sellingQuota.frame=NSMakeRect(16,76,content.size.width-32,18);
    for(NSTextField* field in @[_buyingQuota,_sellingQuota]){
        field.font=OriginalEmpireFont(12.0,NO);field.textColor=OriginalEmpireGoldTextColor();
        field.autoresizingMask=NSViewWidthSizable;field.lineBreakMode=NSLineBreakByTruncatingTail;
        [backdrop addSubview:field];
    }
    _map=[[OriginalEmpireMap alloc] initWithFrame:scroll.frame];
    _map.autoresizingMask=scroll.autoresizingMask;_map.hidden=YES;
    _map.accessibilityIdentifier=@"original-empire-map";[backdrop addSubview:_map];
    __weak OriginalEmpirePanel* weakSelf=self;
    _map.choose=^(unsigned faction){
        OriginalEmpirePanel* panel=weakSelf;if(!panel)return;
        const auto& ids=panel->_partnerIndices;
        const auto match=std::find(ids.begin(),ids.end(),faction);
        if(match==ids.end())return;
        const auto index=NSUInteger(match-ids.begin());
        [panel->_table selectRowIndexes:[NSIndexSet indexSetWithIndex:index] byExtendingSelection:NO];
        [panel toggleMap:nil];
        [panel->_table scrollRowToVisible:index];
    };
    _toggle=[self actionButton:@"查看地图" action:@selector(toggleMap:) x:content.size.width-126
        identifier:@"original-empire-toggle" y:content.size.height-38];
    _toggle.autoresizingMask=NSViewMinXMargin|NSViewMinYMargin;_toggle.hidden=YES;
    _status=[NSTextField wrappingLabelWithString:@"开始城市或载入存档后显示帝国伙伴。"];
    _status.frame=NSMakeRect(16,42,470,24);_status.font=OriginalEmpireFont(12.0,NO);
    _status.textColor=OriginalEmpireGoldTextColor();_status.maximumNumberOfLines=1;
    _status.accessibilityIdentifier=@"original-empire-trade-readiness";
    [backdrop addSubview:_status];
    _requestTrade=[self actionButton:@"派遣贸易使节" action:@selector(requestTrade:) x:494 identifier:@"original-empire-request-trade" y:42];
    _sendGift=[self actionButton:@"赠送礼物" action:@selector(sendGift:) x:612 identifier:@"original-empire-send-gift" y:42];
    _demandGoods=[self actionButton:game_lab::empireTributeTitle(true) action:@selector(demandGoods:) x:16 identifier:@"original-empire-demand-goods" y:10];
    _alliance=[self actionButton:@"结盟" action:@selector(alliance:) x:134 identifier:@"original-empire-alliance" y:10];
    _military=[self actionButton:@"军事行动" action:@selector(military:) x:252 identifier:@"original-empire-military" y:10];
    _payHomage=[self actionButton:game_lab::empireTributeTitle(false) action:@selector(payHomage:) x:370 identifier:@"original-empire-pay-homage" y:10];
    _menagerie=[self actionButton:@"请求珍兽" action:@selector(menagerie:) x:488 identifier:@"original-empire-menagerie" y:10];
    _annualTribute=[self actionButton:@"贡品信息" action:@selector(annualTribute:) x:612 identifier:@"original-empire-annual-tribute" y:10];
    [self updateActionState];
    [self center];
    return self;
}
- (NSButton*)actionButton:(NSString*)title action:(SEL)action x:(CGFloat)x identifier:(NSString*)identifier y:(CGFloat)y {
    OriginalEmpireChromeButton* button=[[OriginalEmpireChromeButton alloc] initWithFrame:NSMakeRect(x,y,110,26)];
    button.title=title;button.target=self;button.action=action;
    button.accessibilityIdentifier=identifier;
    [self.contentView addSubview:button];
    return button;
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_rows.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    if(row<0||size_t(row)>=_rows.size())return nil;
    const auto& partner=_rows[size_t(row)];
    NSString* identifier=column.identifier;
    NSTextField* cell=[tableView makeViewWithIdentifier:identifier owner:self];
    if(!cell){
        cell=[NSTextField labelWithString:@""];
        cell.identifier=identifier;
        cell.lineBreakMode=NSLineBreakByTruncatingTail;
        cell.drawsBackground=NO;
        cell.bordered=NO;
    }
    const BOOL partnerColumn=[identifier isEqualToString:@"伙伴"];
    cell.font=OriginalEmpireFont(12.0,partnerColumn);
    cell.textColor=partnerColumn?OriginalEmpireGoldTextColor():OriginalEmpireIvoryColor();
    cell.alignment=partnerColumn?NSTextAlignmentCenter:NSTextAlignmentLeft;
    if(partnerColumn){
        cell.stringValue=partner.place.name.empty()?(partner.alive?@"未核实":@"未发现"):[NSString stringWithUTF8String:partner.place.name.c_str()];
        cell.toolTip=cell.stringValue;
    }
    else if([identifier isEqualToString:@"状态"]){
        cell.stringValue=[NSString stringWithUTF8String:(partner.envoys.empty()?partner.status:partner.envoys).c_str()];
        cell.toolTip=[NSString stringWithUTF8String:partner.status.c_str()];
    }
    else if([identifier isEqualToString:@"关系"])cell.stringValue=[NSString stringWithUTF8String:partner.relationName.c_str()];
    else if([identifier isEqualToString:@"路线"])cell.stringValue=[NSString stringWithUTF8String:partner.routeName.c_str()];
    else if([identifier isEqualToString:@"买入"])cell.stringValue=[NSString stringWithUTF8String:partner.buys.c_str()];
    else if([identifier isEqualToString:@"卖出"])cell.stringValue=[NSString stringWithUTF8String:partner.sells.c_str()];
    return cell;
}
- (NSTableRowView*)tableView:(NSTableView*)tableView rowViewForRow:(NSInteger)row {
    (void)tableView;(void)row;
    return [[OriginalEmpireRowView alloc] initWithFrame:NSZeroRect];
}
- (void)tableView:(NSTableView*)tableView didAddRowView:(NSTableRowView*)rowView forRow:(NSInteger)row {
    (void)tableView;
    rowView.backgroundColor=(row%2==0)?OriginalEmpireTableColor():OriginalEmpireTableAltColor();
}
- (void)tableViewSelectionDidChange:(NSNotification*)notification {
    (void)notification;[self updateActionState];
}
- (void)toggleMap:(id)sender {
    (void)sender;
    _map.hidden=!_map.hidden;_table.enclosingScrollView.hidden=!_map.hidden;
    _toggle.title=_map.hidden?@"查看地图":@"返回列表";
    [self updateActionState];
}
- (void)setEmpireLand:(NSImage*)land icons:(NSDictionary<NSNumber*,NSImage*>*)icons {
    _map.land=land;_map.icons=icons;_map.needsDisplay=YES;
    _toggle.hidden=!land||!std::any_of(_rows.begin(),_rows.end(),[&](const auto& row){
        return !row.local&&icons[@(row.place.sprite)]!=nil;
    });
    if(_toggle.hidden&&!_map.hidden)[self toggleMap:nil];
}
- (void)applyRows:(const std::vector<game_lab::EmpirePartnerRow>&)rows status:(NSString*)status {
    const auto selected=[self hasSelection]?std::optional<unsigned>{[self selectedPartner]}:std::nullopt;
    _rows=rows;_map->rows=rows;_partnerIndices.clear();
    for(const auto& row:_rows)_partnerIndices.push_back(row.index);
    [_table reloadData];
    const auto same=selected?std::find(_partnerIndices.begin(),_partnerIndices.end(),*selected):_partnerIndices.end();
    if(same==_partnerIndices.end())[_table deselectAll:nil];
    else [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(same-_partnerIndices.begin())] byExtendingSelection:NO];
    _generalStatus=status?status:@"选择一个伙伴后执行外交行动。";
    [self updateActionState];
}
- (void)clearPartnerSelection {
    [_table deselectAll:nil];if(!_map.hidden)[self toggleMap:nil];[self updateActionState];
}
- (void)updateActionState {
    const BOOL has=_table.selectedRow>=0&&size_t(_table.selectedRow)<_rows.size();
    _header.stringValue=@"帝国 · 伙伴与外交";
    _buyingQuota.hidden=_sellingQuota.hidden=!has;
    if(has){
        const auto& row=_rows[size_t(_table.selectedRow)];
        if(!row.envoys.empty())_header.stringValue=[NSString stringWithFormat:@"帝国 · %@ · %@",
            row.place.name.empty()?@"未核实":[NSString stringWithUTF8String:row.place.name.c_str()],
            [NSString stringWithUTF8String:row.envoys.c_str()]];
        for(NSTextField* field in @[_buyingQuota,_sellingQuota]){
            const auto& text=field==_buyingQuota?row.buyingQuota:row.sellingQuota;
            field.stringValue=[NSString stringWithUTF8String:text.c_str()];
            field.toolTip=field.stringValue;
        }
    }
    _header.toolTip=_header.stringValue;
    _map.selected=has?NSInteger(_rows[size_t(_table.selectedRow)].index):-1;_map.needsDisplay=YES;
    for(NSButton* button in @[_sendGift,_demandGoods,_alliance,_military,_payHomage,_menagerie])button.enabled=has&&_map.hidden;
    _requestTrade.enabled=has&&_map.hidden&&_rows[size_t(_table.selectedRow)].canRequestTrade;
    _annualTribute.enabled=has&&_map.hidden&&_rows[size_t(_table.selectedRow)].canViewAnnualTribute;
    NSString* tradeStatus=has?[NSString stringWithUTF8String:_rows[size_t(_table.selectedRow)].tradeRequestStatus.c_str()]:nil;
    _status.stringValue=tradeStatus.length?tradeStatus:(_generalStatus?:@"选择一个伙伴后执行外交行动。");
    _requestTrade.toolTip=tradeStatus;
}
- (unsigned)selectedPartner {
    const NSInteger row=_table.selectedRow;
    if(row<0||size_t(row)>=_partnerIndices.size())return 0;
    return _partnerIndices[size_t(row)];
}
- (BOOL)hasSelection {return _table.selectedRow>=0&&size_t(_table.selectedRow)<_rows.size();}
- (void)requestTrade:(id)sender {(void)sender;if([self hasSelection]&&self.onRequestTrade)self.onRequestTrade([self selectedPartner]);}
- (void)sendGift:(id)sender {(void)sender;if([self hasSelection]&&self.onSendGift)self.onSendGift([self selectedPartner]);}
- (void)demandGoods:(id)sender {(void)sender;if([self hasSelection]&&self.onDemandGoods)self.onDemandGoods([self selectedPartner]);}
- (void)alliance:(id)sender {(void)sender;if([self hasSelection]&&self.onAlliance)self.onAlliance([self selectedPartner]);}
- (void)military:(id)sender {(void)sender;if([self hasSelection]&&self.onMilitary)self.onMilitary([self selectedPartner]);}
- (void)payHomage:(id)sender {(void)sender;if([self hasSelection]&&self.onPayHomage)self.onPayHomage([self selectedPartner]);}
- (void)menagerie:(id)sender {(void)sender;if([self hasSelection]&&self.onMenagerie)self.onMenagerie([self selectedPartner]);}
- (void)annualTribute:(id)sender {
    (void)sender;
    if(_annualTribute.enabled&&[self hasSelection]&&self.onAnnualTribute)self.onAnnualTribute([self selectedPartner]);
}
- (void)showCentered {[self center];[self makeKeyAndOrderFront:nil];}
@end