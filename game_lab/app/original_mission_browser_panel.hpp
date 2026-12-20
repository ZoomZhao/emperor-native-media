// SPDX-License-Identifier: MIT
// Campaign and difficulty browser. Lists every campaign package discovered by
// the App catalog and starts the selected package's mission zero directly in
// the playable original-city view. The panel is dressed with the original
// China_FE_CampaignSelection.jpg artwork and a warm dark-lacquer table overlay
// instead of Aqua chrome. Difficulty 0..4 is the original mission difficulty
// index already consumed by AppCityPlayback::fromCampaignOpening.
#pragma once
#import <AppKit/AppKit.h>
#include "original_build_palette.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace game_lab {
struct CampaignBrowserRow {
    std::string title;
    std::string package;
    std::string missionLabel;
};
inline NSString* campaignCategoryBadgeForPackage(const std::string& package) {
    std::string name = package;
    const std::string prefix = "Campaigns/";
    if (name.rfind(prefix, 0) == 0) name = name.substr(prefix.size());
    if (name.size() >= 2 && name[0] >= '1' && name[0] <= '7' && name[1] == ' ') {
        if (name.find("Dynast") != std::string::npos) return @"历史朝代";
    }
    if (name.size() >= 2 && ((name[0] >= '1' && name[0] <= '8') || name[0] == 'X') && name[1] == ' ') {
        return @"征服战役";
    }
    return @"开放沙盒";
}
}

static inline NSFont* CampaignBrowserFont(CGFloat size,BOOL semibold) {
    NSString* name=semibold?@"PingFangSC-Semibold":@"PingFangSC-Regular";
    NSFont* font=[NSFont fontWithName:name size:size];
    if(font)return font;
    return semibold?[NSFont systemFontOfSize:size weight:NSFontWeightSemibold]
                   :[NSFont systemFontOfSize:size weight:NSFontWeightRegular];
}

// Subtle bronze count capsule next to the "选择战役" heading.
@interface CampaignCountBadgeField : NSTextField
@end
@implementation CampaignCountBadgeField
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    NSBezierPath* pill=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.5,0.5)
        xRadius:NSHeight(self.bounds)*0.5 yRadius:NSHeight(self.bounds)*0.5];
    [[NSColor colorWithCalibratedRed:0.20 green:0.13 blue:0.06 alpha:0.78] setFill];
    [pill fill];
    [[NSColor colorWithCalibratedRed:0.86 green:0.68 blue:0.34 alpha:0.55] setStroke];
    pill.lineWidth=1.0;[pill stroke];
    [super drawRect:self.bounds];
}
@end

// Category pill cell inside the campaign table ("历史朝代" / "征服战役" / "开放沙盒").
// Inherits NSTextField so standard stringValue / accessibility queries remain intact.
@interface CampaignCategoryBadgeField : NSTextField
@property(nonatomic) BOOL rowSelected;
@end
@implementation CampaignCategoryBadgeField
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    NSString* text=self.stringValue?:@"";
    NSColor *fill=nil,*stroke=nil,*ink=nil;
    if([text isEqualToString:@"历史朝代"]){
        fill=[NSColor colorWithCalibratedRed:0.42 green:0.28 blue:0.09 alpha:self.rowSelected?0.48:0.24];
        stroke=[NSColor colorWithCalibratedRed:0.96 green:0.78 blue:0.38 alpha:self.rowSelected?0.92:0.62];
        ink=[NSColor colorWithCalibratedRed:1.0 green:0.89 blue:0.58 alpha:1.0];
    }else if([text isEqualToString:@"征服战役"]){
        fill=[NSColor colorWithCalibratedRed:0.44 green:0.19 blue:0.10 alpha:self.rowSelected?0.48:0.24];
        stroke=[NSColor colorWithCalibratedRed:0.95 green:0.58 blue:0.36 alpha:self.rowSelected?0.90:0.60];
        ink=[NSColor colorWithCalibratedRed:1.0 green:0.82 blue:0.64 alpha:1.0];
    }else{
        fill=[NSColor colorWithCalibratedRed:0.14 green:0.30 blue:0.24 alpha:self.rowSelected?0.48:0.24];
        stroke=[NSColor colorWithCalibratedRed:0.52 green:0.82 blue:0.66 alpha:self.rowSelected?0.88:0.58];
        ink=[NSColor colorWithCalibratedRed:0.82 green:0.95 blue:0.87 alpha:1.0];
    }
    const CGFloat pillW=std::min<CGFloat>(78.0,MAX(40.0,NSWidth(self.bounds)-12.0));
    const CGFloat pillH=21.0;
    const NSRect pillRect=NSMakeRect(std::round(NSMidX(self.bounds)-pillW*0.5),
                                     std::round(NSMidY(self.bounds)-pillH*0.5),pillW,pillH);
    NSBezierPath* pill=[NSBezierPath bezierPathWithRoundedRect:pillRect xRadius:4.0 yRadius:4.0];
    [fill setFill];[pill fill];
    [stroke setStroke];pill.lineWidth=1.0;[pill stroke];

    NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
    style.alignment=NSTextAlignmentCenter;
    style.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary* attrs=@{
        NSFontAttributeName:CampaignBrowserFont(11.5,YES),
        NSForegroundColorAttributeName:ink,
        NSParagraphStyleAttributeName:style};
    const NSSize sz=[text sizeWithAttributes:attrs];
    [text drawInRect:NSMakeRect(NSMinX(pillRect)+3.0,
                                std::round(NSMidY(pillRect)-sz.height*0.5),
                                NSWidth(pillRect)-6.0,sz.height+1.0)
      withAttributes:attrs];
}
@end

// Custom imperial lacquer search field cell eliminating the blue Aqua ring and
// gray bezel while retaining native NSSearchField editing, IME, and clear button.
@interface ImperialSearchFieldCell : NSSearchFieldCell
@end
@implementation ImperialSearchFieldCell
- (NSRect)searchTextRectForBounds:(NSRect)rect {
    const CGFloat rightPad=self.stringValue.length>0?28.0:10.0;
    NSRect textRect=NSMakeRect(NSMinX(rect)+30.0,NSMinY(rect),
                               MAX(20.0,NSWidth(rect)-30.0-rightPad),NSHeight(rect));
    NSFont* font=self.font?:CampaignBrowserFont(13.0,NO);
    const CGFloat lineH=std::ceil(font.ascender-font.descender+font.leading)+2.0;
    if(lineH<NSHeight(textRect)){
        textRect.origin.y+=std::floor((NSHeight(textRect)-lineH)*0.5);
        textRect.size.height=lineH;
    }
    return textRect;
}
- (NSRect)drawingRectForBounds:(NSRect)theRect {
    return [self searchTextRectForBounds:theRect];
}
- (NSRect)titleRectForBounds:(NSRect)theRect {
    return [self searchTextRectForBounds:theRect];
}
- (NSRect)cancelButtonRectForBounds:(NSRect)rect {
    const CGFloat side=16.0;
    return NSMakeRect(NSMaxX(rect)-side-8.0,std::round(NSMidY(rect)-side*0.5),side,side);
}
- (void)editWithFrame:(NSRect)rect inView:(NSView*)controlView editor:(NSText*)textObj
             delegate:(id)delegate event:(NSEvent*)event {
    [super editWithFrame:[self searchTextRectForBounds:rect] inView:controlView
                  editor:textObj delegate:delegate event:event];
}
- (void)selectWithFrame:(NSRect)rect inView:(NSView*)controlView editor:(NSText*)textObj
               delegate:(id)delegate start:(NSInteger)selStart length:(NSInteger)selLength {
    [super selectWithFrame:[self searchTextRectForBounds:rect] inView:controlView
                    editor:textObj delegate:delegate start:selStart length:selLength];
}
- (void)drawWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    NSWindow* win=controlView.window;
    const BOOL focused=win&&[win.firstResponder isKindOfClass:[NSTextView class]]&&
        ((NSTextView*)win.firstResponder).delegate==(id)controlView;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(cellFrame,0.75,0.75)
        xRadius:6.0 yRadius:6.0];
    [[NSColor colorWithCalibratedRed:0.060 green:0.038 blue:0.020 alpha:0.94] setFill];
    [plate fill];
    NSColor* border=focused
        ?[NSColor colorWithCalibratedRed:0.98 green:0.82 blue:0.42 alpha:0.96]
        :[NSColor colorWithCalibratedRed:0.80 green:0.62 blue:0.30 alpha:0.65];
    [border setStroke];
    plate.lineWidth=focused?1.4:1.0;
    [plate stroke];

    // Gold vector magnifying glass icon
    NSColor* iconColor=focused
        ?[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.48 alpha:0.95]
        :[NSColor colorWithCalibratedRed:0.86 green:0.70 blue:0.38 alpha:0.78];
    const CGFloat cx=NSMinX(cellFrame)+15.5,cy=NSMidY(cellFrame)-0.5,r=4.6;
    NSBezierPath* glass=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(cx-r,cy-r,r*2.0,r*2.0)];
    glass.lineWidth=1.45;
    [iconColor setStroke];
    [glass stroke];
    NSBezierPath* handle=[NSBezierPath bezierPath];
    [handle moveToPoint:NSMakePoint(cx+r*0.72,cy+r*0.72)];
    [handle lineToPoint:NSMakePoint(cx+r*1.52,cy+r*1.52)];
    handle.lineWidth=1.55;
    handle.lineCapStyle=NSLineCapStyleRound;
    [handle stroke];

    NSString* val=self.stringValue?:@"";
    if(!val.length&&!focused){
        NSString* ph=self.placeholderString?:@"";
        if(ph.length){
            NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
            p.lineBreakMode=NSLineBreakByTruncatingTail;
            NSDictionary* attrs=@{
                NSFontAttributeName:self.font?:CampaignBrowserFont(13.0,NO),
                NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:0.80 green:0.68 blue:0.45 alpha:0.62],
                NSParagraphStyleAttributeName:p};
            const NSRect tr=[self searchTextRectForBounds:cellFrame];
            [ph drawInRect:tr withAttributes:attrs];
        }
        return;
    }
    [self drawInteriorWithFrame:cellFrame inView:controlView];
}
- (void)drawInteriorWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    NSString* val=self.stringValue?:@"";
    NSWindow* win=controlView.window;
    const BOOL focused=win&&[win.firstResponder isKindOfClass:[NSTextView class]]&&
        ((NSTextView*)win.firstResponder).delegate==(id)controlView;
    if(!focused&&val.length){
        NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
        p.lineBreakMode=NSLineBreakByTruncatingTail;
        NSDictionary* attrs=@{
            NSFontAttributeName:self.font?:CampaignBrowserFont(13.0,NO),
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0],
            NSParagraphStyleAttributeName:p};
        [val drawInRect:[self searchTextRectForBounds:cellFrame] withAttributes:attrs];
    }
    if(val.length&&self.cancelButtonCell){
        const NSRect cRect=[self cancelButtonRectForBounds:cellFrame];
        NSBezierPath* circle=[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(cRect,1.5,1.5)];
        [[NSColor colorWithCalibratedRed:0.42 green:0.28 blue:0.14 alpha:0.75] setFill];
        [circle fill];
        NSBezierPath* cross=[NSBezierPath bezierPath];
        const CGFloat mx=NSMidX(cRect),my=NSMidY(cRect),d=2.8;
        [cross moveToPoint:NSMakePoint(mx-d,my-d)];[cross lineToPoint:NSMakePoint(mx+d,my+d)];
        [cross moveToPoint:NSMakePoint(mx+d,my-d)];[cross lineToPoint:NSMakePoint(mx-d,my+d)];
        cross.lineWidth=1.35;cross.lineCapStyle=NSLineCapStyleRound;
        [[NSColor colorWithCalibratedRed:0.98 green:0.86 blue:0.56 alpha:0.92] setStroke];
        [cross stroke];
    }
}
@end

@interface ImperialSearchField : NSSearchField
@end
@implementation ImperialSearchField
+ (Class)cellClass { return [ImperialSearchFieldCell class]; }
- (instancetype)initWithFrame:(NSRect)frameRect {
    if((self=[super initWithFrame:frameRect])){
        if(![self.cell isKindOfClass:[ImperialSearchFieldCell class]]){
            ImperialSearchFieldCell* c=[[ImperialSearchFieldCell alloc] initTextCell:@""];
            self.cell=c;
        }
        self.focusRingType=NSFocusRingTypeNone;
        self.cell.focusRingType=NSFocusRingTypeNone;
        ((NSSearchFieldCell*)self.cell).searchButtonCell=nil;
        self.drawsBackground=NO;
        self.bezeled=NO;
        self.bordered=NO;
        self.font=CampaignBrowserFont(13.0,NO);
        self.textColor=[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0];
        self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    }
    return self;
}
- (void)styleActiveEditor {
    NSText* editor=[self currentEditor];
    if([editor isKindOfClass:[NSTextView class]]){
        NSTextView* tv=(NSTextView*)editor;
        tv.insertionPointColor=[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.48 alpha:1.0];
        tv.textColor=[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0];
        tv.drawsBackground=NO;
        tv.selectedTextAttributes=@{
            NSBackgroundColorAttributeName:[NSColor colorWithCalibratedRed:0.52 green:0.33 blue:0.12 alpha:0.75],
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1.0 green:0.96 blue:0.84 alpha:1.0]};
    }
}
- (BOOL)becomeFirstResponder {
    const BOOL ok=[super becomeFirstResponder];
    [self styleActiveEditor];
    self.needsDisplay=YES;
    return ok;
}
- (void)textDidBeginEditing:(NSNotification*)notification {
    [super textDidBeginEditing:notification];
    [self styleActiveEditor];
    self.needsDisplay=YES;
}
- (void)textDidEndEditing:(NSNotification*)notification {
    [super textDidEndEditing:notification];
    self.needsDisplay=YES;
}
- (void)mouseDown:(NSEvent*)event {
    const NSPoint pt=[self convertPoint:event.locationInWindow fromView:nil];
    if(self.stringValue.length>0){
        const NSRect cRect=[((ImperialSearchFieldCell*)self.cell) cancelButtonRectForBounds:self.bounds];
        if(NSPointInRect(pt,NSInsetRect(cRect,-3.0,-3.0))){
            self.stringValue=@"";
            [self sendAction:self.action to:self.target];
            self.needsDisplay=YES;
            return;
        }
    }
    [super mouseDown:event];
    [self styleActiveEditor];
    self.needsDisplay=YES;
}
@end

// Warm bronze selection/hover/row treatment for the campaign table.
@interface CampaignTableRowView : NSTableRowView {
    BOOL _hovered;
    NSTrackingArea* _hoverTracking;
}
@property(nonatomic) NSInteger rowIndex;
@end
@implementation CampaignTableRowView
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
- (void)syncCellSelectionStates {
    for(NSView* sub in self.subviews){
        if([sub isKindOfClass:[CampaignCategoryBadgeField class]]){
            ((CampaignCategoryBadgeField*)sub).rowSelected=self.selected;
            sub.needsDisplay=YES;
        }else if([sub isKindOfClass:[NSTextField class]]){
            NSTextField* tf=(NSTextField*)sub;
            if([tf.identifier isEqualToString:@"战役"]){
                tf.textColor=self.selected
                    ?[NSColor colorWithCalibratedRed:1.0 green:0.96 blue:0.82 alpha:1.0]
                    :[NSColor colorWithCalibratedRed:0.97 green:0.90 blue:0.72 alpha:1.0];
                tf.font=CampaignBrowserFont(14.5,self.selected);
            }else if([tf.identifier isEqualToString:@"任务"]){
                tf.textColor=self.selected
                    ?[NSColor colorWithCalibratedRed:1.0 green:0.90 blue:0.62 alpha:1.0]
                    :[NSColor colorWithCalibratedRed:0.84 green:0.73 blue:0.49 alpha:0.92];
            }
        }
    }
}
- (void)setSelected:(BOOL)selected {
    [super setSelected:selected];
    [self syncCellSelectionStates];
}
- (void)didAddSubview:(NSView*)subview {
    [super didAddSubview:subview];
    [self syncCellSelectionStates];
}
- (void)drawBackgroundInRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    const BOOL odd=(self.rowIndex%2)!=0;
    [[NSColor colorWithCalibratedRed:0.22 green:0.135 blue:0.058 alpha:odd?0.24:0.08] setFill];
    NSRectFillUsingOperation(self.bounds,NSCompositingOperationSourceOver);
    if(_hovered&&!self.selected){
        NSBezierPath* hoverPlate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,4.0,1.0)
            xRadius:4.0 yRadius:4.0];
        [[NSColor colorWithCalibratedRed:0.92 green:0.72 blue:0.34 alpha:0.12] setFill];
        [hoverPlate fill];
    }
    [[NSColor colorWithCalibratedRed:0.86 green:0.68 blue:0.34 alpha:0.09] setFill];
    const CGFloat sepY=self.isFlipped?(NSHeight(self.bounds)-1.0):0.0;
    NSRectFillUsingOperation(NSMakeRect(12.0,sepY,MAX(0.0,NSWidth(self.bounds)-24.0),1.0),
                             NSCompositingOperationSourceOver);
}
- (void)drawSelectionInRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    const NSRect box=NSInsetRect(self.bounds,4.0,1.5);
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:box xRadius:4.5 yRadius:4.5];
    NSGradient* grad=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:0.46 green:0.28 blue:0.09 alpha:0.88]
        endingColor:[NSColor colorWithCalibratedRed:0.29 green:0.17 blue:0.055 alpha:0.88]];
    [grad drawInBezierPath:plate angle:self.isFlipped?90.0:-90.0];
    [[NSColor colorWithCalibratedRed:0.97 green:0.80 blue:0.40 alpha:0.96] setStroke];
    plate.lineWidth=1.2;
    [plate stroke];
    // Crisp bright-gold left accent bar
    NSBezierPath* accent=[NSBezierPath bezierPathWithRoundedRect:
        NSMakeRect(NSMinX(box)+2.5,NSMinY(box)+4.5,3.0,MAX(4.0,NSHeight(box)-9.0))
        xRadius:1.5 yRadius:1.5];
    [[NSColor colorWithCalibratedRed:1.0 green:0.88 blue:0.50 alpha:0.98] setFill];
    [accent fill];
}
@end

@interface CampaignOverlayView : NSView
@property(nonatomic,copy) void (^onLayout)(void);
@end
@implementation CampaignOverlayView
- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    if(self.onLayout)self.onLayout();
}
- (void)layout {
    [super layout];
    if(self.onLayout)self.onLayout();
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const NSRect outerRect=NSInsetRect(self.bounds,1.0,1.0);
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:outerRect xRadius:8.0 yRadius:8.0];
    NSGradient* vignette=[[NSGradient alloc] initWithColorsAndLocations:
        [NSColor colorWithCalibratedRed:0.115 green:0.074 blue:0.038 alpha:0.90],0.0,
        [NSColor colorWithCalibratedRed:0.075 green:0.048 blue:0.024 alpha:0.87],0.5,
        [NSColor colorWithCalibratedRed:0.095 green:0.060 blue:0.030 alpha:0.91],1.0,nil];
    [vignette drawInBezierPath:plate angle:-90.0];
    [[NSColor colorWithCalibratedRed:0.86 green:0.68 blue:0.34 alpha:0.95] setStroke];
    plate.lineWidth=1.5;[plate stroke];

    const NSRect innerRect=NSInsetRect(self.bounds,5.5,5.5);
    NSBezierPath* inner=[NSBezierPath bezierPathWithRoundedRect:innerRect xRadius:5.0 yRadius:5.0];
    [[NSColor colorWithCalibratedRed:0.96 green:0.80 blue:0.42 alpha:0.32] setStroke];
    inner.lineWidth=1.0;[inner stroke];

    // Subtle carved corner fret accents matching the city modal chrome
    if(NSWidth(innerRect)>=200.0&&NSHeight(innerRect)>=160.0){
        const CGFloat inset=4.0,arm=12.0;
        const CGFloat x0=NSMinX(innerRect)+inset,x1=NSMaxX(innerRect)-inset;
        const CGFloat y0=NSMinY(innerRect)+inset,y1=NSMaxY(innerRect)-inset;
        NSBezierPath* frets=[NSBezierPath bezierPath];
        auto corner=[&](CGFloat cx,CGFloat cy,CGFloat dx,CGFloat dy){
            [frets moveToPoint:NSMakePoint(cx,cy+dy*arm)];
            [frets lineToPoint:NSMakePoint(cx,cy)];
            [frets lineToPoint:NSMakePoint(cx+dx*arm,cy)];
        };
        corner(x0,y0,1,1);corner(x1,y0,-1,1);corner(x0,y1,1,-1);corner(x1,y1,-1,-1);
        [[NSColor colorWithCalibratedRed:0.96 green:0.80 blue:0.42 alpha:0.55] setStroke];
        frets.lineWidth=1.1;[frets stroke];
    }
}
@end

@interface OriginalCampaignBrowserPanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate,NSSearchFieldDelegate> {
    NSImageView* _background;
    CampaignOverlayView* _overlay;
    NSTextField* _title;
    CampaignCountBadgeField* _countLabel;
    ImperialSearchField* _searchField;
    NSView* _headerRule;
    NSView* _tableWell;
    NSView* _tableHeaderBar;
    NSTextField* _colHeaderName;
    NSTextField* _colHeaderCategory;
    NSTextField* _colHeaderMission;
    NSScrollView* _scroll;
    NSTableView* _table;
    NSView* _footerRule;
    NSTextField* _difficultyLabel;
    NSPopUpButton* _difficulty;
    NSTextField* _shortcutHint;
    ImperialChromeButton* _cancel;
    ImperialChromeButton* _start;
    std::vector<game_lab::CampaignBrowserRow> _rows;
    std::vector<size_t> _filteredIndices;
}
@property(nonatomic,copy) void (^onStart)(NSInteger row,NSInteger difficulty);
@property(nonatomic,strong) NSImage* backgroundImage;
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows;
- (void)showCentered;
@end

@implementation OriginalCampaignBrowserPanel
- (void)layoutBrowserOverlay {
    if(!_overlay)return;
    const CGFloat W=NSWidth(_overlay.bounds),H=NSHeight(_overlay.bounds);
    const CGFloat padX=26.0;
    const CGFloat innerW=MAX(200.0,W-padX*2.0);

    // Header band: fixed 38pt below top of _overlay so resize keeps top offset invariant.
    const CGFloat headerCY=H-38.0;
    [_title sizeToFit];
    const NSSize titleSz=_title.frame.size;
    _title.frame=NSMakeRect(padX,std::round(headerCY-titleSz.height*0.5),
                            std::ceil(titleSz.width)+4.0,std::ceil(titleSz.height));

    const NSString* countStr=_countLabel.stringValue?:@"";
    const NSSize countTextSz=[countStr sizeWithAttributes:@{NSFontAttributeName:_countLabel.font?:CampaignBrowserFont(12.0,YES)}];
    const CGFloat badgeW=countStr.length?std::ceil(countTextSz.width)+28.0:0.0;
    const CGFloat badgeH=24.0;
    _countLabel.hidden=(badgeW<=0.0);
    _countLabel.frame=NSMakeRect(NSMaxX(_title.frame)+12.0,std::round(headerCY-badgeH*0.5),badgeW,badgeH);

    const CGFloat searchW=std::min<CGFloat>(260.0,MAX(180.0,std::round(innerW*0.30)));
    const CGFloat searchH=32.0;
    _searchField.frame=NSMakeRect(W-padX-searchW,std::round(headerCY-searchH*0.5),searchW,searchH);

    _headerRule.frame=NSMakeRect(padX,H-64.0,innerW,1.0);

    // Footer band: y = 0..68, all controls vertically centered on footerCY = 34.
    const CGFloat footerTop=68.0,footerCY=34.0,ctrlH=36.0;
    _footerRule.frame=NSMakeRect(padX,footerTop,innerW,1.0);

    _difficultyLabel.frame=NSMakeRect(padX,std::round(footerCY-ctrlH*0.5),40.0,ctrlH);
    _difficulty.frame=NSMakeRect(padX+44.0,std::round(footerCY-ctrlH*0.5),172.0,ctrlH);

    const CGFloat startW=156.0,cancelW=108.0,btnGap=12.0;
    _start.frame=NSMakeRect(W-padX-startW,std::round(footerCY-ctrlH*0.5),startW,ctrlH);
    _cancel.frame=NSMakeRect(NSMinX(_start.frame)-btnGap-cancelW,std::round(footerCY-ctrlH*0.5),cancelW,ctrlH);

    const CGFloat hintLeft=NSMaxX(_difficulty.frame)+16.0;
    const CGFloat hintRight=NSMinX(_cancel.frame)-16.0;
    _shortcutHint.hidden=(hintRight-hintLeft<160.0);
    _shortcutHint.frame=NSMakeRect(hintLeft,std::round(footerCY-11.0),MAX(0.0,hintRight-hintLeft),22.0);

    // Recessed table well between header rule and footer rule
    const CGFloat wellY=footerTop+12.0;
    const CGFloat wellH=MAX(120.0,(H-64.0-12.0)-wellY);
    _tableWell.frame=NSMakeRect(padX,wellY,innerW,wellH);

    const CGFloat colBarH=28.0;
    _tableHeaderBar.frame=NSMakeRect(0.0,wellH-colBarH,innerW,colBarH);
    _scroll.frame=NSMakeRect(0.0,2.0,innerW,MAX(60.0,wellH-colBarH-2.0));

    // Flex table columns cleanly across the scroll content width
    const CGFloat tableW=NSWidth(_scroll.contentView.bounds);
    const CGFloat catW=120.0,misW=100.0;
    const CGFloat nameW=MAX(220.0,tableW-catW-misW);
    if(_table.tableColumns.count>=3){
        _table.tableColumns[0].width=nameW;
        _table.tableColumns[1].width=catW;
        _table.tableColumns[2].width=misW;
    }
    _colHeaderName.frame=NSMakeRect(20.0,0.0,MAX(60.0,nameW-24.0),colBarH);
    _colHeaderCategory.frame=NSMakeRect(nameW,0.0,catW,colBarH);
    _colHeaderMission.frame=NSMakeRect(nameW+catW,0.0,misW,colBarH);
}
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,960,720)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"开始历史战役";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;
    self.minSize=NSMakeSize(760,560);
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.backgroundColor=[NSColor colorWithCalibratedRed:.06 green:.04 blue:.025 alpha:1];
    NSView* content=self.contentView;
    content.wantsLayer=YES;
    content.layer.backgroundColor=[NSColor colorWithCalibratedRed:.06 green:.04 blue:.025 alpha:1].CGColor;

    _background=[[NSImageView alloc] initWithFrame:content.bounds];
    _background.imageScaling=NSImageScaleProportionallyUpOrDown;
    _background.imageAlignment=NSImageAlignCenter;
    _background.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [content addSubview:_background];

    _overlay=[[CampaignOverlayView alloc] initWithFrame:NSMakeRect(24,20,912,680)];
    _overlay.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    __weak OriginalCampaignBrowserPanel* weakSelf=self;
    _overlay.onLayout=^{[weakSelf layoutBrowserOverlay];};
    [content addSubview:_overlay];

    _title=[NSTextField labelWithString:@"选择战役"];
    _title.autoresizingMask=NSViewMaxXMargin|NSViewMinYMargin;
    _title.font=CampaignBrowserFont(23.0,YES);
    _title.textColor=[NSColor colorWithCalibratedRed:1.0 green:.89 blue:.56 alpha:1];
    [_overlay addSubview:_title];

    _countLabel=[[CampaignCountBadgeField alloc] initWithFrame:NSMakeRect(0,0,120,24)];
    _countLabel.editable=NO;_countLabel.selectable=NO;_countLabel.bordered=NO;_countLabel.drawsBackground=NO;
    _countLabel.alignment=NSTextAlignmentCenter;
    _countLabel.font=CampaignBrowserFont(12.0,YES);
    _countLabel.textColor=[NSColor colorWithCalibratedRed:.95 green:.82 blue:.50 alpha:.95];
    _countLabel.autoresizingMask=NSViewMaxXMargin|NSViewMinYMargin;
    ImperialInstallCenteredCell(_countLabel,4.0);
    [_overlay addSubview:_countLabel];

    _searchField=[[ImperialSearchField alloc] initWithFrame:NSMakeRect(626,618,260,32)];
    _searchField.autoresizingMask=NSViewMinXMargin|NSViewMinYMargin;
    _searchField.placeholderString=@"筛选战役名称或类型…";
    _searchField.delegate=self;
    _searchField.target=self;
    _searchField.action=@selector(onSearchChanged:);
    _searchField.accessibilityIdentifier=@"original-campaign-search";
    [_overlay addSubview:_searchField];

    _headerRule=[[NSView alloc] initWithFrame:NSZeroRect];
    _headerRule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    _headerRule.wantsLayer=YES;
    _headerRule.layer.backgroundColor=[NSColor colorWithCalibratedRed:.84 green:.66 blue:.32 alpha:.68].CGColor;
    [_overlay addSubview:_headerRule];

    // Recessed dark-lacquer table container with carved column header strip
    _tableWell=[[NSView alloc] initWithFrame:NSZeroRect];
    _tableWell.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _tableWell.wantsLayer=YES;
    _tableWell.layer.cornerRadius=6.0;
    _tableWell.layer.masksToBounds=YES;
    _tableWell.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.055 green:0.035 blue:0.018 alpha:0.56].CGColor;
    _tableWell.layer.borderWidth=1.0;
    _tableWell.layer.borderColor=[NSColor colorWithCalibratedRed:0.84 green:0.66 blue:0.32 alpha:0.36].CGColor;
    [_overlay addSubview:_tableWell];

    _tableHeaderBar=[[NSView alloc] initWithFrame:NSZeroRect];
    _tableHeaderBar.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    _tableHeaderBar.wantsLayer=YES;
    _tableHeaderBar.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.14 green:0.09 blue:0.045 alpha:0.82].CGColor;
    NSView* colRule=[[NSView alloc] initWithFrame:NSMakeRect(0,0,860,1)];
    colRule.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    colRule.wantsLayer=YES;
    colRule.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.84 green:0.66 blue:0.32 alpha:0.34].CGColor;
    [_tableHeaderBar addSubview:colRule];

    auto makeColHeader=[&](NSString* text,NSTextAlignment align){
        NSTextField* lbl=[NSTextField labelWithString:text];
        lbl.font=CampaignBrowserFont(11.5,YES);
        lbl.textColor=[NSColor colorWithCalibratedRed:0.88 green:0.74 blue:0.46 alpha:0.90];
        lbl.alignment=align;
        ImperialInstallCenteredCell(lbl,0.0);
        [_tableHeaderBar addSubview:lbl];
        return lbl;
    };
    _colHeaderName=makeColHeader(@"战役名称",NSTextAlignmentLeft);
    _colHeaderCategory=makeColHeader(@"战役类型",NSTextAlignmentCenter);
    _colHeaderMission=makeColHeader(@"起始关卡",NSTextAlignmentCenter);
    [_tableWell addSubview:_tableHeaderBar];

    _scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,0,860,480)];
    _scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _scroll.hasVerticalScroller=YES;
    _scroll.hasHorizontalScroller=NO;
    _scroll.autohidesScrollers=YES;
    _scroll.scrollerStyle=NSScrollerStyleOverlay;
    _scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
    _scroll.borderType=NSNoBorder;
    _scroll.drawsBackground=NO;

    _table=[[NSTableView alloc] initWithFrame:_scroll.bounds];
    if(@available(macOS 11.0,*)){
        _table.style=NSTableViewStylePlain;
    }
    NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:@"战役"];
    column.title=@"战役";column.width=640;column.minWidth=220;
    NSTableColumn* category=[[NSTableColumn alloc] initWithIdentifier:@"类型"];
    category.title=@"类型";category.width=120;category.minWidth=100;
    NSTableColumn* mission=[[NSTableColumn alloc] initWithIdentifier:@"任务"];
    mission.title=@"首关";mission.width=100;mission.minWidth=84;
    [_table addTableColumn:column];[_table addTableColumn:category];[_table addTableColumn:mission];
    _table.headerView=nil;
    _table.rowHeight=36;
    _table.intercellSpacing=NSMakeSize(0,2);
    _table.backgroundColor=[NSColor clearColor];
    _table.usesAlternatingRowBackgroundColors=NO;
    _table.gridStyleMask=NSTableViewGridNone;
    _table.selectionHighlightStyle=NSTableViewSelectionHighlightStyleRegular;
    _table.focusRingType=NSFocusRingTypeNone;
    _table.delegate=self;_table.dataSource=self;
    _table.target=self;_table.doubleAction=@selector(startCampaign:);
    _scroll.documentView=_table;
    [_tableWell addSubview:_scroll];

    _footerRule=[[NSView alloc] initWithFrame:NSZeroRect];
    _footerRule.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    _footerRule.wantsLayer=YES;
    _footerRule.layer.backgroundColor=[NSColor colorWithCalibratedRed:.84 green:.66 blue:.32 alpha:.42].CGColor;
    [_overlay addSubview:_footerRule];

    _difficultyLabel=[NSTextField labelWithString:@"难度"];
    _difficultyLabel.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
    _difficultyLabel.font=CampaignBrowserFont(14.0,YES);
    _difficultyLabel.textColor=[NSColor colorWithCalibratedRed:.98 green:.87 blue:.58 alpha:1];
    ImperialInstallCenteredCell(_difficultyLabel,0.0);
    [_overlay addSubview:_difficultyLabel];

    _difficulty=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(70,16,172,36) pullsDown:NO];
    _difficulty.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
    [_difficulty addItemsWithTitles:@[@"非常简单",@"简单",@"普通",@"困难",@"非常困难"]];
    [_difficulty selectItemAtIndex:2];
    _difficulty.bezelStyle=NSBezelStyleSmallSquare;
    _difficulty.font=CampaignBrowserFont(13.5,NO);
    _difficulty.accessibilityIdentifier=@"original-campaign-difficulty";
    [_overlay addSubview:_difficulty];

    _shortcutHint=[NSTextField labelWithString:@"双击或按回车开始 · Cmd+F 搜索 · Esc 关闭"];
    _shortcutHint.font=CampaignBrowserFont(12.0,NO);
    _shortcutHint.textColor=[NSColor colorWithCalibratedRed:0.78 green:0.66 blue:0.44 alpha:0.72];
    _shortcutHint.alignment=NSTextAlignmentCenter;
    _shortcutHint.lineBreakMode=NSLineBreakByTruncatingTail;
    ImperialInstallCenteredCell(_shortcutHint,4.0);
    [_overlay addSubview:_shortcutHint];

    _cancel=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(606,16,108,36)];
    _cancel.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    _cancel.title=@"取消";
    _cancel.chromeFontSize=14.0;
    _cancel.target=self;_cancel.action=@selector(cancelBrowser:);
    _cancel.keyEquivalent=@"\e";
    _cancel.accessibilityIdentifier=@"original-campaign-cancel";
    [_overlay addSubview:_cancel];

    _start=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(726,16,156,36)];
    _start.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    _start.title=@"开始战役";
    _start.chromeFontSize=14.5;
    _start.prominent=YES;
    _start.target=self;_start.action=@selector(startCampaign:);
    _start.keyEquivalent=@"\r";
    _start.accessibilityIdentifier=@"original-campaign-start";
    [_overlay addSubview:_start];

    [self layoutBrowserOverlay];
    self.initialFirstResponder=_table;
    [self center];
    return self;
}
- (void)setBackgroundImage:(NSImage*)image {
    _backgroundImage=image;
    _background.image=image;
}
- (void)rebuildFilter {
    NSString* query=[[_searchField.stringValue ?: @"" stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] lowercaseString];
    const NSInteger prevSelected=_table.selectedRow;
    const size_t prevRow=(prevSelected>=0&&size_t(prevSelected)<_filteredIndices.size())?_filteredIndices[size_t(prevSelected)]:SIZE_MAX;
    _filteredIndices.clear();
    NSInteger restoredIndex=-1;
    for(size_t i=0;i<_rows.size();++i){
        const auto& campaign=_rows[i];
        NSString* title=[NSString stringWithUTF8String:campaign.title.c_str()] ?: @"";
        NSString* pkg=[NSString stringWithUTF8String:campaign.package.c_str()] ?: @"";
        NSString* badge=game_lab::campaignCategoryBadgeForPackage(campaign.package);
        if(query.length){
            const BOOL match=[[title lowercaseString] containsString:query] ||
                             [[pkg lowercaseString] containsString:query] ||
                             [[badge lowercaseString] containsString:query];
            if(!match)continue;
        }
        if(i==prevRow)restoredIndex=NSInteger(_filteredIndices.size());
        _filteredIndices.push_back(i);
    }
    [_table reloadData];
    const BOOL has=!_filteredIndices.empty();
    _start.enabled=has;
    if(has){
        const NSUInteger sel=size_t(restoredIndex>=0?restoredIndex:0);
        [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:sel] byExtendingSelection:NO];
        [_table scrollRowToVisible:NSInteger(sel)];
    }
    if(query.length){
        _countLabel.stringValue=[NSString stringWithFormat:@"筛选 %zu / %zu",_filteredIndices.size(),_rows.size()];
    }else{
        _countLabel.stringValue=[NSString stringWithFormat:@"共 %zu 个战役",_rows.size()];
    }
    [self layoutBrowserOverlay];
}
- (void)onSearchChanged:(id)sender {(void)sender;[self rebuildFilter];}
- (void)controlTextDidChange:(NSNotification*)notification {
    if(notification.object==_searchField){
        _searchField.needsDisplay=YES;
        [self rebuildFilter];
    }
}
- (BOOL)control:(NSControl*)control textView:(NSTextView*)textView doCommandBySelector:(SEL)commandSelector {
    (void)textView;
    if(control==_searchField){
        if(commandSelector==@selector(cancelOperation:)){
            if(_searchField.stringValue.length>0){
                _searchField.stringValue=@"";
                _searchField.needsDisplay=YES;
                [self rebuildFilter];
            }else{
                [self cancelBrowser:nil];
            }
            return YES;
        }
        if(commandSelector==@selector(insertNewline:)){
            if(!_filteredIndices.empty())[self startCampaign:nil];
            return YES;
        }
        if(commandSelector==@selector(moveDown:)||commandSelector==@selector(moveUp:)){
            const NSInteger count=NSInteger(_filteredIndices.size());
            if(count>0){
                NSInteger cur=_table.selectedRow;
                if(cur<0)cur=0;
                else if(commandSelector==@selector(moveDown:))cur=std::min(count-1,cur+1);
                else cur=std::max<NSInteger>(0,cur-1);
                [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(cur)] byExtendingSelection:NO];
                [_table scrollRowToVisible:cur];
            }
            return YES;
        }
    }
    return NO;
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_filteredIndices.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    if(row<0||size_t(row)>=_filteredIndices.size())return nil;
    NSString* identifier=column.identifier;
    const auto& campaign=_rows[_filteredIndices[size_t(row)]];
    if([identifier isEqualToString:@"类型"]){
        CampaignCategoryBadgeField* badge=[tableView makeViewWithIdentifier:identifier owner:self];
        if(!badge){
            badge=[[CampaignCategoryBadgeField alloc] initWithFrame:NSZeroRect];
            badge.identifier=identifier;
            badge.editable=NO;badge.selectable=NO;badge.bordered=NO;badge.drawsBackground=NO;
        }
        badge.stringValue=game_lab::campaignCategoryBadgeForPackage(campaign.package);
        badge.rowSelected=(row==tableView.selectedRow);
        return badge;
    }
    NSTextField* cell=[tableView makeViewWithIdentifier:identifier owner:self];
    if(!cell){
        cell=[NSTextField labelWithString:@""];
        cell.identifier=identifier;
        const BOOL isMission=[identifier isEqualToString:@"任务"];
        cell.font=isMission?CampaignBrowserFont(13.0,NO):CampaignBrowserFont(14.5,NO);
        cell.textColor=isMission
            ?[NSColor colorWithCalibratedRed:0.84 green:0.73 blue:0.49 alpha:0.92]
            :[NSColor colorWithCalibratedRed:0.97 green:0.90 blue:0.72 alpha:1.0];
        cell.alignment=isMission?NSTextAlignmentCenter:NSTextAlignmentLeft;
        cell.lineBreakMode=NSLineBreakByTruncatingTail;
        ImperialInstallCenteredCell(cell,isMission?6.0:16.0);
    }
    if([identifier isEqualToString:@"任务"]){
        cell.stringValue=[NSString stringWithUTF8String:campaign.missionLabel.c_str()] ?: @"";
    }else{
        cell.stringValue=[NSString stringWithUTF8String:campaign.title.c_str()] ?: @"";
    }
    return cell;
}
- (NSTableRowView*)tableView:(NSTableView*)tableView rowViewForRow:(NSInteger)row {
    (void)tableView;
    CampaignTableRowView* view=[[CampaignTableRowView alloc] initWithFrame:NSZeroRect];
    view.rowIndex=row;
    return view;
}
- (void)tableViewSelectionDidChange:(NSNotification*)notification {
    (void)notification;
    [_table enumerateAvailableRowViewsUsingBlock:^(NSTableRowView* rowView,NSInteger row){
        (void)row;
        if([rowView isKindOfClass:[CampaignTableRowView class]]){
            [(CampaignTableRowView*)rowView syncCellSelectionStates];
        }
    }];
}
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows {
    _rows=rows;
    [self rebuildFilter];
}
- (void)cancelBrowser:(id)sender {
    (void)sender;
    [self close];
}
- (void)cancelCampaign:(id)sender {
    [self cancelBrowser:sender];
}
- (void)cancelOperation:(id)sender {
    [self cancelBrowser:sender];
}
- (BOOL)performKeyEquivalent:(NSEvent*)event {
    if((event.modifierFlags&NSEventModifierFlagDeviceIndependentFlagsMask)==NSEventModifierFlagCommand &&
       [[event.charactersIgnoringModifiers lowercaseString] isEqualToString:@"f"]){
        [self makeFirstResponder:_searchField];
        return YES;
    }
    return [super performKeyEquivalent:event];
}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelBrowser:nil];return;}
    if(event.keyCode==36||event.keyCode==76){
        if(!_filteredIndices.empty()){[self startCampaign:nil];return;}
    }
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]]&&![v isKindOfClass:[NSTableView class]]){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSTextField class]]&&(((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    [self cancelBrowser:nil];
}
- (void)startCampaign:(id)sender {
    (void)sender;
    const NSInteger row=_table.selectedRow;
    if(row<0||size_t(row)>=_filteredIndices.size())return;
    const NSInteger originalRow=NSInteger(_filteredIndices[size_t(row)]);
    if(self.onStart)self.onStart(originalRow,_difficulty.indexOfSelectedItem);
    [self orderOut:nil];
}
- (void)showCentered {
    [self layoutBrowserOverlay];
    [self center];
    [self makeKeyAndOrderFront:nil];
    if(!_searchField.stringValue.length)[self makeFirstResponder:_table];
}
@end
