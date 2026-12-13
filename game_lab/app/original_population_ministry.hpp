// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_scene_timeline.hpp"
#include "original_build_palette.hpp"

namespace game_lab {
inline constexpr NSInteger kCitySuppliesOverlay = 9, kCityWalkersOverlay = 10;

// Same live registry, admission gate and elite-model offset as the phase-22
// capacity calculation. Don't run the phase (it updates household records)
// and don't trust its saved aggregate between construction and the next tick.
inline std::optional<uint64_t> cityHousingVacancies(const OriginalBuildingUpdateContext& c) {
    if(!c.houses||!c.houseModelCapacity||!c.buildingInputs||!c.buildings)return std::nullopt;
    uint64_t free=0;
    for(const auto& entry:*c.houses){
        const auto it=c.buildingInputs->find(entry.first);
        const auto b=c.buildings->find(entry.first);
        if(it==c.buildingInputs->end()||b==c.buildings->end()||!it->second.house)return std::nullopt;
        const auto& i=it->second;
        // As in phase 22, a newly placed house becomes available only
        // when the simulation publishes its entrance's road distance.
        if(i.distance<=0||i.house->at(55))continue;
        const auto cap=c.houseModelCapacity->find(int(i.model)+(b->second.type==11));
        if(cap==c.houseModelCapacity->end()||cap->second<0||i.residents<0)return std::nullopt;
        if(cap->second>i.residents)free+=uint64_t(cap->second-i.residents);
    }
    return free;
}

inline NSArray<NSString*>* cityPopulationLines(const OriginalBuildingUpdateContext* c) {
    const auto free=c?cityHousingVacancies(*c):std::nullopt;
    NSString* count=free?[NSString stringWithFormat:@"%llu",(unsigned long long)*free]:@"—";
    NSString* trend=@"迁移情况暂无记录", *effect=@"", *reason=@"";
    if(c&&c->labor){
        const auto& l=*c->labor;
        // Use the sentiment bands that drive originalBuildingCityLaborStep.
        // On a new city's first frame the last migration pulse is still zero.
        trend=l.sentiment>=50?@"人们希望迁居你的城市":
            l.sentiment<36?@"人们希望离开你的城市":@"人们暂不打算迁居";
        if(l.sentiment>=50&&c->populationTotal&&*c->populationTotal>199999){
            effect=@"移民受到限制，原因是：";reason=@"人口已达上限";
        }else if(l.sentiment>=50&&l.hostileCount>=4){
            effect=@"移民受到限制，原因是：";reason=@"城中有敌人";
        }else if(l.sentiment>=50&&free&&!*free){
            effect=@"移民受到限制，原因是：";reason=@"缺乏住房";
        }else if(l.departures>0){
            effect=@"最近一次迁出";reason=[NSString stringWithFormat:@"%d 人",l.departures];
        }else if(l.arrivals>0){
            // Successful allocations, NOT a monthly count of completed moves.
            effect=@"最近一次安排迁入";reason=[NSString stringWithFormat:@"%d 人",l.arrivals];
        }else if(l.unplaced>0){
            effect=@"最近一次未能安置";reason=[NSString stringWithFormat:@"%d 人",l.unplaced];
        }
    }
    return @[@"目前住宅还可容纳",count,@"人居住",trend,effect,reason];
}

struct CityHouseSupplies {
    double x=0,y=0;
    // food, hemp, ceramics, tea, silk, wares. Grey means not required or
    // unknown. Never colour speculative requirements red for lower tiers.
    std::array<int,6> status{};
};
inline std::vector<CityHouseSupplies> cityHouseSupplies(const OriginalBuildingUpdateContext& c) {
    std::vector<CityHouseSupplies> out;
    if(!c.houses||!c.buildingInputs||!c.buildings)return out;
    for(const auto& entry:*c.houses){
        const auto it=c.buildingInputs->find(entry.first);
        const auto b=c.buildings->find(entry.first);
        if(it==c.buildingInputs->end()||b==c.buildings->end()||!it->second.house)continue;
        const auto& i=it->second;const auto& f=b->second;
        if(i.alive!=1&&i.alive!=3)continue;
        const auto goods=originalHouseGoodsFromPayload(*i.house);
        if(!goods)continue;
        CityHouseSupplies row;
        row.x=f.x+(int(originalFootprintWidth(f))-1)*.5;
        row.y=f.y+(int(originalFootprintHeight(f))-1)*.5;
        const auto& g=*goods;
        const int stock[]={g[0],g[1],g[2],g[6],g[3],std::max(g[4],g[5])};
        // HYPOTHESIS(population-supply-colours): use current-tier housing
        // requirements and monthly food use, not the next tier's shopping
        // list. Bronze or lacquer satisfies the same wares requirement.
        if(i.residents>0&&c.houseModels&&c.houseModels->count(i.model)){
            const auto& m=c.houseModels->at(i.model);
            const int demand[]={m[8]>0?std::max(1,i.residents/4):0,m[9],m[10],m[11],m[12],m[13]};
            for(size_t k=0;k<6;++k)if(demand[k]>0)row.status[k]=stock[k]>=demand[k]?1:-1;
        }
        out.push_back(row);
    }
    return out;
}
inline void drawCityMinistryWell(NSArray<NSImage*>* tiles) {
    // CH Qin I: the 160x224 well starts at (858,81). Border tiles are
    // fixed; repeat the interior of the original 7x7 family on each axis.
    const auto slot=[](int p,int count){return p==0?0:p==count-1?6:1+(p-1)%5;};
    if(tiles.count==49){
        NSDictionary* hints=@{NSImageHintInterpolation:@(NSImageInterpolationNone)};
        for(int y=0;y<14;++y)for(int x=0;x<10;++x){
            NSImage* tile=tiles[slot(y,14)*7+slot(x,10)];
            [tile drawInRect:NSMakeRect(x*16,208-y*16,16,16) fromRect:NSZeroRect
                operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:hints];
        }
    }
}
} // namespace game_lab

@interface OriginalPopulationButton : ImperialChromeButton
@end
@implementation OriginalPopulationButton
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(self.faceArt)drawOriginalControlArt(self.faceArt,self.bounds,1.0);
    NSColor* color=!self.enabled?NSColor.lightGrayColor:
        (self.state==NSControlStateValueOn||_hovered||_pressed)?
        [NSColor colorWithSRGBRed:1 green:.83 blue:.32 alpha:1]:NSColor.whiteColor;
    NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightLight],
        NSForegroundColorAttributeName:color};
    const NSSize size=[self.title sizeWithAttributes:attrs];
    [self.title drawAtPoint:NSMakePoint(floor((NSWidth(self.bounds)-size.width)/2),
        floor((NSHeight(self.bounds)-size.height)/2)) withAttributes:attrs];
}
@end

@interface OriginalPopulationView : NSView
@property(nonatomic,strong) OriginalPopulationButton* supplies;
@property(nonatomic,strong) OriginalPopulationButton* walkers;
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,copy) NSArray<NSString*>* lines;
- (void)updateFrom:(const game_lab::OriginalBuildingUpdateContext*)context mode:(NSInteger)mode;
@end
@implementation OriginalPopulationView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-population";
    _supplies=[[OriginalPopulationButton alloc] initWithFrame:NSMakeRect(2,246,154,18)];
    _walkers=[[OriginalPopulationButton alloc] initWithFrame:NSMakeRect(2,226,154,18)];
    _supplies.tag=game_lab::kCitySuppliesOverlay;_walkers.tag=game_lab::kCityWalkersOverlay;
    _supplies.accessibilityIdentifier=@"original-population-supplies";
    _walkers.accessibilityIdentifier=@"original-population-walkers";
    _supplies.title=@"查看住房供给";_walkers.title=@"查看城市行人";
    _supplies.toolTip=@"粮食、麻衣、陶瓷、茶、丝绸、器皿：绿色充足，红色不足，灰色为暂无需求或记录";
    _walkers.toolTip=@"隐藏建筑，查看道路与行人";
    for(NSButton* button in @[_supplies,_walkers]){
        button.accessibilityLabel=button.title;button.accessibilityHelp=button.toolTip;
        [self addSubview:button];
    }
    return self;
}
- (void)updateFrom:(const game_lab::OriginalBuildingUpdateContext*)context mode:(NSInteger)mode {
    NSArray* lines=game_lab::cityPopulationLines(context);
    if(![lines isEqualToArray:self.lines]){
        self.lines=lines;self.accessibilityLabel=[lines componentsJoinedByString:@" "];self.needsDisplay=YES;
    }
    for(NSButton* button in @[_supplies,_walkers]){
        button.enabled=context!=nullptr;
        button.state=button.tag==mode?NSControlStateValueOn:NSControlStateValueOff;
    }
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    game_lab::drawCityMinistryWell(self.tiles);
    const unsigned bevel[]={0xa88858,0x805830,0x402008};
    for(int top:{64,132})for(int j=0;j<3;++j){
        const unsigned rgb=bevel[j];
        [[NSColor colorWithSRGBRed:(rgb>>16)/255.0 green:(rgb>>8&255)/255.0 blue:(rgb&255)/255.0 alpha:1] setFill];
        NSRectFill(NSMakeRect(2,223-top-j,156,1));
    }
    const CGFloat centres[]={11,26,43,80,143,164};
    for(NSUInteger i=0;i<self.lines.count;++i){
        NSString* text=self.lines[i];if(!text.length)continue;
        NSColor* ink=(i==1||i==5)?[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1]:NSColor.whiteColor;
        NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightLight],NSForegroundColorAttributeName:ink};
        const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor((160-size.width)/2),floor(224-centres[i]-size.height/2)) withAttributes:attrs];
    }
}
@end
