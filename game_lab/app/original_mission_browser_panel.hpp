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

@interface OriginalCampaignBrowserPanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate,NSSearchFieldDelegate> {
    NSImageView* _background;
    NSView* _overlay;
    NSTextField* _title;
    NSTextField* _countLabel;
    NSSearchField* _searchField;
    NSScrollView* _scroll;
    NSTableView* _table;
    NSPopUpButton* _difficulty;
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
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,960,720)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"开始历史战役";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;
    self.minSize=NSMakeSize(760,560);
    self.backgroundColor=[NSColor colorWithCalibratedRed:.06 green:.04 blue:.025 alpha:1];
    NSView* content=self.contentView;
    content.wantsLayer=YES;
    content.layer.backgroundColor=[NSColor colorWithCalibratedRed:.06 green:.04 blue:.025 alpha:1].CGColor;
    _background=[[NSImageView alloc] initWithFrame:content.bounds];
    _background.imageScaling=NSImageScaleProportionallyUpOrDown;
    _background.imageAlignment=NSImageAlignCenter;
    _background.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [content addSubview:_background];
    _overlay=[[CampaignOverlayView alloc] initWithFrame:NSMakeRect(28,34,904,652)];
    _overlay.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [content addSubview:_overlay];
    _title=[NSTextField labelWithString:@"选择战役"];
    _title.frame=NSMakeRect(24,598,260,34);
    _title.autoresizingMask=NSViewMaxYMargin;
    _title.font=[NSFont systemFontOfSize:24 weight:NSFontWeightBold];
    _title.textColor=[NSColor colorWithCalibratedRed:1 green:.88 blue:.55 alpha:1];
    [_overlay addSubview:_title];
    _countLabel=[NSTextField labelWithString:@""];
    _countLabel.frame=NSMakeRect(290,602,220,24);
    _countLabel.autoresizingMask=NSViewMaxYMargin;
    _countLabel.font=[NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    _countLabel.textColor=[NSColor colorWithCalibratedRed:.90 green:.76 blue:.46 alpha:.90];
    [_overlay addSubview:_countLabel];
    _searchField=[[NSSearchField alloc] initWithFrame:NSMakeRect(616,600,264,28)];
    _searchField.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    _searchField.placeholderString=@"筛选战役名称或类型…";
    _searchField.delegate=self;
    _searchField.target=self;
    _searchField.action=@selector(onSearchChanged:);
    _searchField.accessibilityIdentifier=@"original-campaign-search";
    [_overlay addSubview:_searchField];
    NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(24,588,856,1)];
    rule.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    rule.wantsLayer=YES;
    rule.layer.backgroundColor=[NSColor colorWithCalibratedRed:.82 green:.63 blue:.30 alpha:.75].CGColor;
    [_overlay addSubview:rule];
    _scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,92,856,488)];
    _scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _scroll.hasVerticalScroller=YES;_scroll.borderType=NSNoBorder;
    _scroll.drawsBackground=NO;
    _table=[[NSTableView alloc] initWithFrame:_scroll.bounds];
    NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:@"战役"];
    column.title=@"战役";column.width=560;
    NSTableColumn* category=[[NSTableColumn alloc] initWithIdentifier:@"类型"];
    category.title=@"类型";category.width=140;
    NSTableColumn* mission=[[NSTableColumn alloc] initWithIdentifier:@"任务"];
    mission.title=@"首关";mission.width=120;
    [_table addTableColumn:column];[_table addTableColumn:category];[_table addTableColumn:mission];
    _table.headerView=nil;
    _table.rowHeight=29;_table.intercellSpacing=NSMakeSize(0,2);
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
    _cancel=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(592,26,112,38)];
    _cancel.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    _cancel.title=@"取消";
    _cancel.chromeFontSize=14.0;
    _cancel.target=self;_cancel.action=@selector(cancelCampaign:);
    _cancel.keyEquivalent=@"\e";
    _cancel.accessibilityIdentifier=@"original-campaign-cancel";
    [_overlay addSubview:_cancel];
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
        [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:size_t(restoredIndex>=0?restoredIndex:0)] byExtendingSelection:NO];
    }
    if(query.length){
        _countLabel.stringValue=[NSString stringWithFormat:@"共 %zu / %zu 个战役",_filteredIndices.size(),_rows.size()];
    }else{
        _countLabel.stringValue=[NSString stringWithFormat:@"共 %zu 个战役",_rows.size()];
    }
}
- (void)onSearchChanged:(id)sender {(void)sender;[self rebuildFilter];}
- (void)controlTextDidChange:(NSNotification*)notification {
    if(notification.object==_searchField)[self rebuildFilter];
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_filteredIndices.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    if(row<0||size_t(row)>=_filteredIndices.size())return nil;
    NSString* identifier=column.identifier;
    NSTextField* cell=[tableView makeViewWithIdentifier:identifier owner:self];
    if(!cell){
        cell=[NSTextField labelWithString:@""];cell.identifier=identifier;
        cell.font=[NSFont systemFontOfSize:[identifier isEqualToString:@"类型"]?12:14
            weight:[identifier isEqualToString:@"类型"]?NSFontWeightSemibold:NSFontWeightMedium];
        cell.textColor=[identifier isEqualToString:@"类型"]
            ?[NSColor colorWithCalibratedRed:.94 green:.74 blue:.38 alpha:.95]
            :[NSColor colorWithCalibratedRed:.98 green:.90 blue:.68 alpha:1];
        cell.alignment=[identifier isEqualToString:@"类型"]||[identifier isEqualToString:@"任务"]
            ?NSTextAlignmentCenter:NSTextAlignmentLeft;
        cell.lineBreakMode=NSLineBreakByTruncatingTail;
    }
    const auto& campaign=_rows[_filteredIndices[size_t(row)]];
    if([identifier isEqualToString:@"任务"]){
        cell.stringValue=[NSString stringWithUTF8String:campaign.missionLabel.c_str()] ?: @"";
    }else if([identifier isEqualToString:@"类型"]){
        cell.stringValue=game_lab::campaignCategoryBadgeForPackage(campaign.package);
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
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows {
    _rows=rows;
    [self rebuildFilter];
}
- (void)cancelCampaign:(id)sender {
    (void)sender;
    [self orderOut:nil];
}
- (void)startCampaign:(id)sender {
    (void)sender;
    const NSInteger row=_table.selectedRow;
    if(row<0||size_t(row)>=_filteredIndices.size())return;
    const NSInteger originalRow=NSInteger(_filteredIndices[size_t(row)]);
    if(self.onStart)self.onStart(originalRow,_difficulty.indexOfSelectedItem);
    [self orderOut:nil];
}
- (void)showCentered {[self center];[self makeKeyAndOrderFront:nil];}
@end