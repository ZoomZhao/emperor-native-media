// SPDX-License-Identifier: MIT
// Interactive Empire map dialog. Rows come from the live AppMapSurface trade
// context; actions are forwarded through blocks so the App keeps a single
// trade/gift/diplomacy path. Buttons without an engine backend are still wired
// and report a named "not connected" result instead of pretending to act.
#pragma once
#import <AppKit/AppKit.h>
#include <cstdint>
#include <string>
#include <vector>

namespace game_lab {
struct EmpirePartnerRow {
    unsigned index=0;
    bool alive=false;
    bool seaRoute=false;
    bool blocked=false;
    int32_t relation=0;
    std::string status;
    std::string relationName;
    std::string routeName;
    std::string buys;
    std::string sells;
};
}

@interface OriginalEmpirePanel : NSPanel <NSTableViewDataSource,NSTableViewDelegate> {
    NSTableView* _table;
    NSTextField* _status;
    NSButton* _requestTrade;
    NSButton* _sendGift;
    NSButton* _demandGoods;
    NSButton* _alliance;
    NSButton* _military;
    NSButton* _payHomage;
    NSButton* _menagerie;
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
- (void)applyRows:(const std::vector<game_lab::EmpirePartnerRow>&)rows status:(NSString*)status;
- (void)showCentered;
- (NSButton*)actionButton:(NSString*)title action:(SEL)action x:(CGFloat)x identifier:(NSString*)identifier y:(CGFloat)y;
- (void)updateActionState;
- (unsigned)selectedPartner;
- (BOOL)hasSelection;
@end

@implementation OriginalEmpirePanel
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,880,560)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"帝国地图 · Empire";
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;self.floatingPanel=YES;
    self.minSize=NSMakeSize(720,420);
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(12,72,856,472)];
    scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    scroll.hasVerticalScroller=YES;scroll.borderType=NSBezelBorder;
    _table=[[NSTableView alloc] initWithFrame:scroll.bounds];
    NSArray<NSArray*>* columns=@[
        @[@"伙伴",@50],@[@"状态",@90],@[@"关系",@80],@[@"路线",@80],@[@"买入",@230],@[@"卖出",@230]];
    for(NSArray* spec in columns){
        NSTableColumn* column=[[NSTableColumn alloc] initWithIdentifier:spec[0]];
        column.title=spec[0];column.width=[spec[1] doubleValue];
        [_table addTableColumn:column];
    }
    _table.delegate=self;_table.dataSource=self;_table.usesAlternatingRowBackgroundColors=YES;
    _table.allowsMultipleSelection=NO;_table.allowsEmptySelection=YES;
    scroll.documentView=_table;[self.contentView addSubview:scroll];
    _status=[NSTextField wrappingLabelWithString:@"开始城市或载入存档后显示帝国伙伴。"];
    _status.frame=NSMakeRect(16,42,470,24);_status.font=[NSFont systemFontOfSize:12];
    _status.textColor=[NSColor secondaryLabelColor];_status.maximumNumberOfLines=1;
    [self.contentView addSubview:_status];
    _requestTrade=[self actionButton:@"派遣贸易使节" action:@selector(requestTrade:) x:494 identifier:@"original-empire-request-trade" y:42];
    _sendGift=[self actionButton:@"赠送礼物" action:@selector(sendGift:) x:612 identifier:@"original-empire-send-gift" y:42];
    _demandGoods=[self actionButton:@"要求物资" action:@selector(demandGoods:) x:16 identifier:@"original-empire-demand-goods" y:10];
    _alliance=[self actionButton:@"结盟" action:@selector(alliance:) x:134 identifier:@"original-empire-alliance" y:10];
    _military=[self actionButton:@"军事行动" action:@selector(military:) x:252 identifier:@"original-empire-military" y:10];
    _payHomage=[self actionButton:@"进贡" action:@selector(payHomage:) x:370 identifier:@"original-empire-pay-homage" y:10];
    _menagerie=[self actionButton:@"请求珍兽" action:@selector(menagerie:) x:488 identifier:@"original-empire-menagerie" y:10];
    [self updateActionState];
    [self center];
    return self;
}
- (NSButton*)actionButton:(NSString*)title action:(SEL)action x:(CGFloat)x identifier:(NSString*)identifier y:(CGFloat)y {
    NSButton* button=[NSButton buttonWithTitle:title target:self action:action];
    button.frame=NSMakeRect(x,y,110,26);button.accessibilityIdentifier=identifier;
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
        cell.identifier=identifier;cell.font=[NSFont systemFontOfSize:12];
        cell.lineBreakMode=NSLineBreakByTruncatingTail;
    }
    if([identifier isEqualToString:@"伙伴"])cell.stringValue=[NSString stringWithFormat:@"%u",partner.index];
    else if([identifier isEqualToString:@"状态"])cell.stringValue=[NSString stringWithUTF8String:partner.status.c_str()];
    else if([identifier isEqualToString:@"关系"])cell.stringValue=[NSString stringWithUTF8String:partner.relationName.c_str()];
    else if([identifier isEqualToString:@"路线"])cell.stringValue=[NSString stringWithUTF8String:partner.routeName.c_str()];
    else if([identifier isEqualToString:@"买入"])cell.stringValue=[NSString stringWithUTF8String:partner.buys.c_str()];
    else if([identifier isEqualToString:@"卖出"])cell.stringValue=[NSString stringWithUTF8String:partner.sells.c_str()];
    return cell;
}
- (void)tableViewSelectionDidChange:(NSNotification*)notification {
    (void)notification;[self updateActionState];
}
- (void)applyRows:(const std::vector<game_lab::EmpirePartnerRow>&)rows status:(NSString*)status {
    const NSInteger selected=_table.selectedRow;
    _rows=rows;_partnerIndices.clear();
    for(const auto& row:_rows)_partnerIndices.push_back(row.index);
    [_table reloadData];
    if(selected>=0&&size_t(selected)<_rows.size())[_table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(selected)] byExtendingSelection:NO];
    _status.stringValue=status?status:@"选择一个伙伴后执行外交行动。";
    [self updateActionState];
}
- (void)updateActionState {
    const BOOL has=_table.selectedRow>=0&&size_t(_table.selectedRow)<_rows.size();
    for(NSButton* button in @[_requestTrade,_sendGift,_demandGoods,_alliance,_military,_payHomage,_menagerie])button.enabled=has;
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
- (void)showCentered {[self center];[self makeKeyAndOrderFront:nil];}
@end