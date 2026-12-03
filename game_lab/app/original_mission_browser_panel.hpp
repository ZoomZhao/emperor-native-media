// SPDX-License-Identifier: MIT
// Campaign and difficulty browser. Lists every campaign package discovered by
// the App catalog and starts the selected package's mission zero directly in
// the playable original-city view. Difficulty 0..4 is the original mission
// difficulty index already consumed by AppCityPlayback::fromCampaignOpening.
#pragma once
#import <AppKit/AppKit.h>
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

@interface OriginalCampaignBrowserPanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate> {
    NSTableView* _table;
    NSPopUpButton* _difficulty;
    NSButton* _start;
    std::vector<game_lab::CampaignBrowserRow> _rows;
}
@property(nonatomic,copy) void (^onStart)(NSInteger row,NSInteger difficulty);
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows;
- (void)showCentered;
@end

@implementation OriginalCampaignBrowserPanel
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,700,480)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"选择原版战役 · Campaign Browser";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;
    self.minSize=NSMakeSize(560,360);
    NSTextField* title=[NSTextField labelWithString:@"战役包（Campaigns/*.pak）"];
    title.frame=NSMakeRect(16,436,400,22);title.font=[NSFont boldSystemFontOfSize:13];
    title.autoresizingMask=NSViewMinYMargin;[self.contentView addSubview:title];
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(16,84,668,344)];
    scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    scroll.hasVerticalScroller=YES;scroll.borderType=NSBezelBorder;
    _table=[[NSTableView alloc] initWithFrame:scroll.bounds];
    NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:@"战役"];
    column.title=@"战役";column.width=540;
    NSTableColumn* mission=[[NSTableColumn alloc] initWithIdentifier:@"任务"];
    mission.title=@"首关";mission.width=100;
    [_table addTableColumn:column];[_table addTableColumn:mission];
    _table.delegate=self;_table.dataSource=self;_table.usesAlternatingRowBackgroundColors=YES;
    _table.target=self;_table.doubleAction=@selector(startCampaign:);
    scroll.documentView=_table;[self.contentView addSubview:scroll];
    NSTextField* label=[NSTextField labelWithString:@"难度"];
    label.frame=NSMakeRect(16,42,50,24);[self.contentView addSubview:label];
    _difficulty=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(70,38,180,28) pullsDown:NO];
    [_difficulty addItemsWithTitles:@[@"非常简单",@"简单",@"普通",@"困难",@"非常困难"]];
    [_difficulty selectItemAtIndex:2];
    _difficulty.accessibilityIdentifier=@"original-campaign-difficulty";
    [self.contentView addSubview:_difficulty];
    _start=[NSButton buttonWithTitle:@"开始战役" target:self action:@selector(startCampaign:)];
    _start.frame=NSMakeRect(540,38,144,30);_start.keyEquivalent=@"\r";
    _start.accessibilityIdentifier=@"original-campaign-start";
    [self.contentView addSubview:_start];
    [self center];
    return self;
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_rows.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    if(row<0||size_t(row)>=_rows.size())return nil;
    NSString* identifier=column.identifier;
    NSTextField* cell=[tableView makeViewWithIdentifier:identifier owner:self];
    if(!cell){cell=[NSTextField labelWithString:@""];cell.identifier=identifier;cell.font=[NSFont systemFontOfSize:12];}
    const auto& campaign=_rows[size_t(row)];
    cell.stringValue=[identifier isEqualToString:@"任务"]
        ?[NSString stringWithUTF8String:campaign.missionLabel.c_str()]
        :[NSString stringWithUTF8String:campaign.title.c_str()];
    return cell;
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