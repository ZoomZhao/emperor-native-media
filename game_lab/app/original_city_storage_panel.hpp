// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_player_building.hpp"

@interface OriginalStorageControls : NSView {
    std::array<int16_t,28> _limits;
}
@property(nonatomic,strong) NSPopUpButton* resources;
@property(nonatomic,strong) NSPopUpButton* mode;
@property(nonatomic,strong) NSTextField* limit;
@property(nonatomic,strong) NSTextView* stock;
- (void)loadLimits:(const game_lab::OriginalFigureStoragePolicy&)policy;
- (void)storageResourceChanged:(id)sender;
@end
@implementation OriginalStorageControls
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"city-storage-controls";
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,60,400,192)];
    scroll.borderType=NSBezelBorder;scroll.hasVerticalScroller=YES;
    _stock=[[NSTextView alloc] initWithFrame:NSMakeRect(0,0,scroll.contentSize.width,scroll.contentSize.height)];
    _stock.editable=NO;_stock.selectable=YES;_stock.verticallyResizable=YES;
    _stock.textContainer.widthTracksTextView=YES;
    _stock.font=[NSFont systemFontOfSize:13];_stock.textContainerInset=NSMakeSize(8,6);
    _stock.accessibilityLabel=@"库存、订单与上限";
    scroll.documentView=_stock;[self addSubview:scroll];
    _resources=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,26,146,26) pullsDown:NO];
    _resources.target=self;_resources.action=@selector(storageResourceChanged:);
    _resources.accessibilityLabel=@"要调整的物资";
    _mode=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(150,26,130,26) pullsDown:NO];
    _mode.accessibilityLabel=@"入库指令";
    for(NSString* label in @[@"不修改",@"接收",@"不接收"]){
        [_mode addItemWithTitle:label];_mode.lastItem.tag=_mode.numberOfItems-2;
    }
    _limit=[[NSTextField alloc] initWithFrame:NSMakeRect(285,28,112,23)];
    _limit.accessibilityLabel=@"库存上限（件）";
    NSTextField* help=[NSTextField labelWithString:@"入库上限（件）：0–1200 每 100 一档；之后每 400 一档，最多 3200。"];
    help.font=[NSFont systemFontOfSize:11];help.frame=NSMakeRect(0,4,400,17);
    for(NSView* v in @[_resources,_mode,_limit,help])[self addSubview:v];
    return self;
}
- (void)loadLimits:(const game_lab::OriginalFigureStoragePolicy&)policy {
    std::copy_n(policy.limit.begin(),_limits.size(),_limits.begin());
    [self storageResourceChanged:nil];
}
- (void)storageResourceChanged:(id)sender {
    (void)sender;
    const NSInteger resource=self.resources.selectedItem.tag;
    const bool valid=resource>0&&size_t(resource)<_limits.size();
    self.limit.stringValue=valid?[NSString stringWithFormat:@"%d",_limits[size_t(resource)]]:@"";
    self.limit.enabled=valid;self.mode.enabled=valid;
    [self.mode selectItemWithTag:-1];
}
@end
