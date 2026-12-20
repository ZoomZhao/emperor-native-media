// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_player_building.hpp"
#include "original_population_ministry.hpp"
#include "original_mission_goals_view.hpp"

namespace game_lab {
struct CityCommodity {
    uint64_t units=0;
    bool known=false,imports=false,exports=false,paused=false;
    uint64_t loads() const {return units/100;}
};
struct CityCommerce {
    std::array<CityCommodity,28> rows{};
    bool stockKnown=false,tradeKnown=false;
};

// Manual pp. 56-57: goods on hand, not unused bay capacity, cash receipts or
// annual production. The market buyer and trader paths use 100 units per load.
// HYPOTHESIS(commerce-on-hand): include physical stock even if disconnected
// or held at a paused station. The shipping counters omit this stock. Compare
// the original indicator before/after cutting the road to a stocked warehouse.
inline CityCommerce cityCommerce(const OriginalCombinedState* city) {
    CityCommerce out;
    if(!city||!city->buildingContext)return out;
    const auto& c=*city->buildingContext;
    for(size_t r=1;r<out.rows.size();++r)
        out.rows[r].known=cityStockpiled(city->figures,unsigned(r))||
                          (r<=9&&c.warehouseFoodFlags&&c.warehouseFoodFlags->at(r))||
                          (c.warehouseResourceFlags&&c.warehouseResourceFlags->at(r))||
                          (c.empireProduction&&c.empireProduction->at(r));
    const auto& f=city->figures;
    if(!f.buildings)return out;
    out.stockKnown=out.tradeKnown=true;
    for(const auto& [slot,b]:*f.buildings){
        const bool depot=originalBuildingTradingDepot(b.type);
        if(!slot||(b.alive!=1&&b.alive!=3)||(!depot&&b.type!=53&&b.type!=54))continue;
        if(!b.storage)out.stockKnown=false;
        else for(const auto& bay:*b.storage){
            if(!bay.resource||bay.resource>=out.rows.size()||!bay.amount)continue;
            auto& row=out.rows[bay.resource];row.known=true;row.units+=bay.amount;
        }
        if(!depot)continue;
        if(!b.storagePolicy||!f.goods||!*b.storagePolicy||*b.storagePolicy>=f.goods->policies.size()){
            out.tradeKnown=false;continue;
        }
        // configureStationTrade sets 5/7 for enabled directions and 6/8
        // for paused offers. A partner's wish list alone is not a trade.
        const auto& policy=f.goods->policies[*b.storagePolicy];
        for(size_t r=1;r<out.rows.size();++r){
            auto& row=out.rows[r];
            switch(policy.trade[r]){
            case 5:row.imports=true;break;
            case 7:row.exports=true;break;
            case 6:case 8:row.paused=true;break;
            default:continue;
            }
            row.known=true;
        }
    }
    return out;
}
inline NSString* commodityTrade(const CityCommodity& row,bool known){
    if(!known)return @"待查";
    if(row.imports)return row.exports?@"进出口":@"进口";
    return row.exports?@"出口":row.paused?@"暂停":@"—";
}
} // namespace game_lab

@interface OriginalCommerceRows : NSView
@property(nonatomic,copy) NSArray<NSArray<NSString*>*>* entries;
@property(nonatomic,copy) NSArray<NSNumber*>* resources;
@property(nonatomic,copy) NSIndexSet* held;
@property(nonatomic,copy) void (^onStockpile)(unsigned,BOOL);
@end
@implementation OriginalCommerceRows {
    NSInteger _hoveredRow;
    NSTrackingArea* _hoverTracking;
}
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    _hoveredRow=-1;
    return self;
}
- (BOOL)isFlipped {return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    if(_hoveredRow!=-1){_hoveredRow=-1;self.needsDisplay=YES;}
}
- (void)mouseMoved:(NSEvent*)event {
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    NSInteger next=-1;
    if(NSPointInRect(p,self.visibleRect)&&p.y>=0&&p.x>=2&&p.x<=NSWidth(self.bounds)-4){
        const NSUInteger i=NSUInteger(p.y/21);
        if(i<_resources.count)next=NSInteger(i);
    }
    if(next!=_hoveredRow){_hoveredRow=next;self.needsDisplay=YES;}
}
- (void)mouseExited:(NSEvent*)event {
    (void)event;
    if(_hoveredRow!=-1){_hoveredRow=-1;self.needsDisplay=YES;}
}
- (void)mouseDown:(NSEvent*)event {
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!self.onStockpile||!NSPointInRect(p,self.visibleRect)||p.y<0||p.x<2||p.x>NSWidth(self.bounds)-4)return;
    NSUInteger i=NSUInteger(p.y/21);
    if(i>=_resources.count)return;
    unsigned r=_resources[i].unsignedIntValue;
    if(game_lab::cityFinishedHoldBit(r)||r==24||game_lab::cityStockpileIndex(r)||game_lab::cityFoodStockpileIndex(r))self.onStockpile(r,![_held containsIndex:r]);
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    CGFloat y=0;
    for(NSArray* row in _entries){
        const NSUInteger i=NSUInteger(y/21);
        if(i%2){
            [[NSColor colorWithWhite:0 alpha:.12] setFill];
            NSRectFillUsingOperation(NSMakeRect(0,y,self.bounds.size.width,21),NSCompositingOperationSourceOver);
        }
        if(NSInteger(i)==_hoveredRow&&i<_resources.count){
            [[NSColor colorWithCalibratedRed:0.96 green:0.78 blue:0.34 alpha:0.12] setFill];
            NSRectFillUsingOperation(NSMakeRect(0,y,self.bounds.size.width,21),NSCompositingOperationSourceOver);
        }
        BOOL held=i<_resources.count&&[_held containsIndex:_resources[i].unsignedIntValue];
        for(unsigned column=0;column<3;++column){
            NSString* word=row[column];
            NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12],
                NSForegroundColorAttributeName:column==0&&held?NSColor.systemRedColor:column==1?[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1]:NSColor.whiteColor};
            NSSize size=[word sizeWithAttributes:attrs];
            CGFloat x=column==0?3:column==1?92-size.width:120-size.width/2;
            [word drawAtPoint:NSMakePoint(floor(x),floor(y+(21-size.height)/2)) withAttributes:attrs];
        }
        y+=21;
    }
}
@end

@interface OriginalCommerceView : NSView
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,readonly) NSScrollView* list;
@property(nonatomic,readonly) OriginalCommerceRows* rows;
@property(nonatomic,readonly) NSTextField* status;
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names;
@end
@implementation OriginalCommerceView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-commerce";
    _status=[NSTextField labelWithString:@"点品名囤积，点红字解除"];
    _status.frame=NSMakeRect(1,4,158,18);_status.textColor=NSColor.lightGrayColor;
    _status.font=[NSFont systemFontOfSize:10];_status.alignment=NSTextAlignmentCenter;
    _status.toolTip=@"可囤积苎麻、瓷器、丝绸、漆器、铜器。点击红字解除囤积。成品囤积不影响生丝、树漆、铜。囤积暂停该商品的市场采购和出口；野味肉和粟子仅支持单磨坊、无调味料且无大市场的城市。仓库的 × 仅让该仓库不再接受所有商品。";
    _status.accessibilityHelp=_status.toolTip;[self addSubview:_status];
    const int x[]={9,50,104};
    const int w[]={44,48,44};
    const NSTextAlignment aligns[]={NSTextAlignmentLeft,NSTextAlignmentRight,NSTextAlignmentCenter};
    for(unsigned i=0;i<3;++i){
        NSTextField* label=[NSTextField labelWithString:@[@"商品",@"实存/担",@"贸易"][i]];
        label.frame=NSMakeRect(x[i],195,w[i],19);label.font=[NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
        label.alignment=aligns[i];
        label.textColor=[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1];[self addSubview:label];
    }
    _list=[[NSScrollView alloc] initWithFrame:NSMakeRect(6,24,148,168)];
    _list.accessibilityIdentifier=@"original-commerce-stock";_list.drawsBackground=NO;
    _list.hasVerticalScroller=YES;_list.autohidesScrollers=YES;_list.scrollerStyle=NSScrollerStyleOverlay;
    _list.scrollerKnobStyle=NSScrollerKnobStyleLight;_list.verticalLineScroll=21;
    _rows=[[OriginalCommerceRows alloc] initWithFrame:NSMakeRect(0,0,148,168)];
    _rows.toolTip=@"磨坊、仓库及贸易设施实存合计，每 100 件计 1 担，不含运输中的货物。点击可囤积的商品名称切换全城囤积。";
    _rows.accessibilityElement=YES;_rows.accessibilityRole=NSAccessibilityStaticTextRole;
    _rows.accessibilityHelp=_rows.toolTip;
    _list.documentView=_rows;[self addSubview:_list];
    return self;
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    game_lab::drawCityMinistryWell(self.tiles);
    [[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1] setFill];NSRectFill(NSMakeRect(7,193,146,1));
}
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names {
    if(self.hidden)return;
    const auto stock=game_lab::cityCommerce(city);
    const bool food=city&&game_lab::cityPlainMillHoldAvailable(city->figures);
    _status.stringValue=food?@"点品名囤积（含野味肉、粟子）":
        city&&city->figures.foodStockpiles!=game_lab::CityStockpiles{}?@"点品名囤积，食物仅可解除":@"点品名囤积，点红字解除";
    NSMutableArray* entries=[NSMutableArray array],*lines=[NSMutableArray array];
    NSMutableArray* resources=[NSMutableArray array];
    NSMutableIndexSet* held=[NSMutableIndexSet indexSet];
    for(size_t r=1;r<stock.rows.size();++r){
        const auto& row=stock.rows[r];if(!row.known)continue;
        NSArray* cells=@[[NSString stringWithUTF8String:names.commodity(unsigned(r)).c_str()],stock.stockKnown?@(row.loads()).stringValue:@"—",
            game_lab::commodityTrade(row,stock.tradeKnown)];
        [resources addObject:@(r)];[entries addObject:cells];
        NSString* line=[cells componentsJoinedByString:@" "];
        if(city&&game_lab::cityStockpiled(city->figures,unsigned(r))){
            [held addIndex:r];line=[line stringByAppendingString:@" 囤积"];
        }
        [lines addObject:line];
    }
    if(!entries.count){[entries addObject:@[@"暂无资料",@"—",@"—"]];[lines addObject:@"暂无资料"];}
    if(![_rows.entries isEqualToArray:entries]||![_rows.resources isEqualToArray:resources]||![_rows.held isEqual:held]){
        _rows.resources=resources;_rows.held=held;
        _rows.entries=entries;_rows.accessibilityLabel=[lines componentsJoinedByString:@"，"];
        _rows.frame=NSMakeRect(0,0,NSWidth(_list.contentView.bounds),std::max<CGFloat>(168,entries.count*21));
        _rows.needsDisplay=YES;
    }
}
@end
