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
#include <cstddef>
#include <string>
#include <vector>

namespace game_lab {
struct CampaignBrowserRow {
    std::string title;
    std::string package;
    std::string missionLabel;
};
}

// Warm bronze selection/row treatment for the campaign table.
@interface CampaignTableRowView : NSTableRowView
@property(nonatomic) NSInteger rowIndex;
@end
@implementation CampaignTableRowView
- (void)drawBackgroundInRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    const BOOL odd=(self.rowIndex%2)!=0;
    [[NSColor colorWithCalibratedRed:.24 green:.15 blue:.06 alpha:odd?.18:.06] setFill];
    NSRectFill(self.bounds);
}
- (void)drawSelectionInRect:(NSRect)dirtyRect {
    (void)dirtyRect;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,2,2)
        xRadius:3 yRadius:3];
    [[NSColor colorWithCalibratedRed:.46 green:.27 blue:.08 alpha:.72] setFill];
    [plate fill];
    [[NSColor colorWithCalibratedRed:.96 green:.78 blue:.38 alpha:.95] setStroke];
    plate.lineWidth=1.2;[plate stroke];
}
@end

@interface CampaignOverlayView : NSView
@end
@implementation CampaignOverlayView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,1,1)
        xRadius:6 yRadius:6];
    [[NSColor colorWithCalibratedRed:.085 green:.055 blue:.028 alpha:.80] setFill];
    [plate fill];
    [[NSColor colorWithCalibratedRed:.86 green:.68 blue:.34 alpha:.95] setStroke];
    plate.lineWidth=1.5;[plate stroke];
    NSBezierPath* inner=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,5,5)
        xRadius:4 yRadius:4];
    [[NSColor colorWithCalibratedRed:.96 green:.80 blue:.42 alpha:.35] setStroke];
    inner.lineWidth=1.0;[inner stroke];
}
@end

@interface OriginalCampaignBrowserPanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate> {
    NSImageView* _background;
    NSView* _overlay;
    NSTextField* _title;
    NSScrollView* _scroll;
    NSTableView* _table;
    NSPopUpButton* _difficulty;
    ImperialChromeButton* _start;
    std::vector<game_lab::CampaignBrowserRow> _rows;
}
@property(nonatomic,copy) void (^onStart)(NSInteger row,NSInteger difficulty);
@property(nonatomic,strong) NSImage* backgroundImage;
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows;
- (void)showCentered;
@end

@implementation OriginalCampaignBrowserPanel
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,960,720)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"开始历史战役";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;
    self.minSize=NSMakeSize(760,560);
    self.backgroundColor=[NSColor colorWithCalibratedRed:.08 green:.06 blue:.04 alpha:1];
    NSView* content=self.contentView;
    _background=[[NSImageView alloc] initWithFrame:content.bounds];
    _background.imageScaling=NSImageScaleAxesIndependently;
    _background.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [content addSubview:_background];
    _overlay=[[CampaignOverlayView alloc] initWithFrame:NSMakeRect(28,34,904,652)];
    _overlay.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [content addSubview:_overlay];
    _title=[NSTextField labelWithString:@"选择战役"];
    _title.frame=NSMakeRect(24,596,600,34);
    _title.autoresizingMask=NSViewMaxYMargin;
    _title.font=[NSFont systemFontOfSize:24 weight:NSFontWeightBold];
    _title.textColor=[NSColor colorWithCalibratedRed:1 green:.88 blue:.55 alpha:1];
    [_overlay addSubview:_title];
    NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(24,590,856,1)];
    rule.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    rule.wantsLayer=YES;
    rule.layer.backgroundColor=[NSColor colorWithCalibratedRed:.82 green:.63 blue:.30 alpha:.75].CGColor;
    [_overlay addSubview:rule];
    _scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,96,856,488)];
    _scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _scroll.hasVerticalScroller=YES;_scroll.borderType=NSNoBorder;
    _scroll.drawsBackground=NO;
    _table=[[NSTableView alloc] initWithFrame:_scroll.bounds];
    NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:@"战役"];
    column.title=@"战役";column.width=700;
    NSTableColumn* mission=[[NSTableColumn alloc] initWithIdentifier:@"任务"];
    mission.title=@"首关";mission.width=120;
    [_table addTableColumn:column];[_table addTableColumn:mission];
    _table.headerView=nil;
    _table.rowHeight=27;_table.intercellSpacing=NSMakeSize(0,2);
    _table.backgroundColor=[NSColor clearColor];
    _table.usesAlternatingRowBackgroundColors=NO;
    _table.gridStyleMask=NSTableViewGridNone;
    _table.selectionHighlightStyle=NSTableViewSelectionHighlightStyleRegular;
    _table.delegate=self;_table.dataSource=self;
    _table.target=self;_table.doubleAction=@selector(startCampaign:);
    _scroll.documentView=_table;
    [_overlay addSubview:_scroll];
    NSTextField* label=[NSTextField labelWithString:@"难度"];
    label.frame=NSMakeRect(24,34,52,26);
    label.autoresizingMask=NSViewMaxYMargin;
    label.font=[NSFont systemFontOfSize:14 weight:NSFontWeightSemibold];
    label.textColor=[NSColor colorWithCalibratedRed:1 green:.90 blue:.62 alpha:1];
    [_overlay addSubview:label];
    _difficulty=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(78,30,180,30) pullsDown:NO];
    _difficulty.autoresizingMask=NSViewMaxYMargin;
    [_difficulty addItemsWithTitles:@[@"非常简单",@"简单",@"普通",@"困难",@"非常困难"]];
    [_difficulty selectItemAtIndex:2];
    _difficulty.bezelStyle=NSBezelStyleSmallSquare;
    _difficulty.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    _difficulty.accessibilityIdentifier=@"original-campaign-difficulty";
    [_overlay addSubview:_difficulty];
    _start=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(716,26,164,38)];
    _start.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    _start.title=@"开始战役";
    _start.chromeFontSize=15.0;
    _start.target=self;_start.action=@selector(startCampaign:);
    _start.keyEquivalent=@"\r";
    _start.accessibilityIdentifier=@"original-campaign-start";
    [_overlay addSubview:_start];
    [self center];
    return self;
}
- (void)setBackgroundImage:(NSImage*)image {
    _backgroundImage=image;
    _background.image=image;
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_rows.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    if(row<0||size_t(row)>=_rows.size())return nil;
    NSString* identifier=column.identifier;
    NSTextField* cell=[tableView makeViewWithIdentifier:identifier owner:self];
    if(!cell){
        cell=[NSTextField labelWithString:@""];cell.identifier=identifier;
        cell.font=[NSFont systemFontOfSize:14 weight:NSFontWeightMedium];
        cell.textColor=[NSColor colorWithCalibratedRed:.98 green:.90 blue:.68 alpha:1];
        cell.lineBreakMode=NSLineBreakByTruncatingTail;
    }
    const auto& campaign=_rows[size_t(row)];
    cell.stringValue=[identifier isEqualToString:@"任务"]
        ?[NSString stringWithUTF8String:campaign.missionLabel.c_str()]
        :[NSString stringWithUTF8String:campaign.title.c_str()];
    return cell;
}
- (NSTableRowView*)tableView:(NSTableView*)tableView rowViewForRow:(NSInteger)row {
    (void)tableView;
    CampaignTableRowView* view=[[CampaignTableRowView alloc] initWithFrame:NSZeroRect];
    view.rowIndex=row;
    return view;
}
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows {
    _rows=rows;[_table reloadData];
    const BOOL has=!_rows.empty();_start.enabled=has;
    if(has&&_table.selectedRow<0)[_table selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
}
- (void)startCampaign:(id)sender {
    (void)sender;
    const NSInteger row=_table.selectedRow;
    if(row<0||size_t(row)>=_rows.size())return;
    if(self.onStart)self.onStart(row,_difficulty.indexOfSelectedItem);
    [self orderOut:nil];
}
- (void)showCentered {[self center];[self makeKeyAndOrderFront:nil];}
@end