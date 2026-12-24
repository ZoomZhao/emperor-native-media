// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_scene_timeline.hpp"
#include "original_build_palette.hpp"
#include "map_surface.hpp"

namespace game_lab {
inline constexpr NSInteger kCityGroundwaterOverlay=1, kCitySuppliesOverlay=9, kCityWalkersOverlay=10,
    kCityHouseWaterOverlay=11, kCityAgricultureOverlay=12, kCityAncestorOverlay=13,
    kCityMedicineOverlay=14, kCityHazardOverlay=15, kCityUnrestOverlay=16, kCityIndustryOverlay=17;
// HYPOTHESIS(xia-safety-report): use the labor health bands, the seasonal
// outbreak threshold and the highest occupied-house unrest reading.
inline NSArray<NSString*>* citySafetyReport(const OriginalBuildingUpdateContext& c){
    if(!c.labor||!c.buildingInputs)return nil;
    const int health=std::clamp(c.labor->health,0,100);
    int risk=0;
    for(const auto& [slot,home]:*c.buildingInputs)
        if(home.alive==1&&home.house&&home.residents>0)risk=std::max(risk,int(home.watchRisk));
    NSString* grade=health>=80?@"很好":health>=65?@"良好":health>=35?@"一般":health>=20?@"较差":@"很差";
    NSString* disease=health<40?@"有疫病风险":@"疫病风险低";
    NSString* unrest=risk>70?@"居民不满加剧":risk>50?@"部分居民不满":@"居民情绪安定";
    return @[@"城市的健康状况",[NSString stringWithFormat:@"%@  %d / 100\n%@\n\n动乱",grade,health,disease],unrest];
}
inline unsigned cityWaterBand(unsigned water){
    return water<5?0u:std::min(5u,1+water/20);
}
inline bool cityColumnOverlay(NSInteger mode){
    return mode>=kCityAncestorOverlay&&mode<=kCityUnrestOverlay;
}
inline bool cityHouseOverlay(NSInteger mode){
    return mode==kCitySuppliesOverlay||mode==kCityHouseWaterOverlay||cityColumnOverlay(mode);
}
inline CityBuildingFilter cityBuildingFilter(NSInteger mode){
    if(mode==kCityHouseWaterOverlay)return CityBuildingFilter::Water;
    if(mode==kCityMedicineOverlay)return CityBuildingFilter::Medicine;
    if(mode==kCityHazardOverlay)return CityBuildingFilter::Hazard;
    if(mode==kCityAncestorOverlay)return CityBuildingFilter::Ancestors;
    if(mode==kCitySuppliesOverlay)return CityBuildingFilter::Supplies;
    if(mode==kCityAgricultureOverlay)return CityBuildingFilter::Agriculture;
    if(mode==kCityIndustryOverlay)return CityBuildingFilter::Industry;
    if(mode==kCityWalkersOverlay||mode==kCityGroundwaterOverlay||cityColumnOverlay(mode))return CityBuildingFilter::None;
    return CityBuildingFilter::All;
}
inline bool cityInspectionOverlay(NSInteger mode){
    return cityHouseOverlay(mode)||cityBuildingFilter(mode)!=CityBuildingFilter::All;
}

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
        }else if(l.sentiment>=50){
            // Population7+9834 is cleared at the month boundary (4AC70C).
            // The last allocation pulse may instead report unplaced people.
            effect=[NSString stringWithFormat:@"%d",l.yearArrivals];
            reason=@"个新移民本月到达";
        }
    }
    return @[@"目前住宅还可容纳",count,@"人居住",trend,effect,reason];
}

struct CityHouseSupplies {
    double x=0,y=0;
    uint8_t water=0;
    int ancestors=0,herbs=0,acupuncture=0,unrest=0,hazard=0;
    // food, hemp, ceramics, tea, silk, wares. Grey means not required or
    // unknown. Never colour speculative requirements red for lower tiers.
    std::array<int,6> status{},stock{};
};
inline std::vector<CityHouseSupplies> cityHouseSupplies(const OriginalBuildingUpdateContext& c,NSInteger mode=kCitySuppliesOverlay) {
    std::vector<CityHouseSupplies> out;
    if(!c.buildingInputs||!c.buildings)return out;
    if(mode==kCityHazardOverlay){
        for(const auto& [slot,f]:*c.buildings){
            const auto it=c.buildingInputs->find(slot);if(it==c.buildingInputs->end())continue;
            const auto& i=it->second;if((i.alive!=1&&i.alive!=3)||i.parentSlot.value_or(0)||f.type==161)continue;
            CityHouseSupplies row;
            row.x=f.x+(int(originalFootprintWidth(f))-1)*.5;
            row.y=f.y+(int(originalFootprintHeight(f))-1)*.5;
            row.hazard=std::max(i.fireRisk,i.damageRisk);
            out.push_back(row);
        }
        return out;
    }
    if(!c.houses)return out;
    for(const auto& entry:*c.houses){
        const auto it=c.buildingInputs->find(entry.first);
        const auto b=c.buildings->find(entry.first);
        if(it==c.buildingInputs->end()||b==c.buildings->end()||!it->second.house)continue;
        const auto& i=it->second;const auto& f=b->second;
        if(i.alive!=1&&i.alive!=3)continue;
        const auto goods=originalHouseGoodsFromPayload(*i.house);
        if(!goods)continue;
        CityHouseSupplies row;row.water=i.houseWater;
        const auto remaining=[&](unsigned wire){return i.house->at(wire-originalHousePayloadWireOffset);};
        row.ancestors=remaining(13);row.herbs=remaining(44);row.acupuncture=remaining(41);
        row.unrest=i.watchRisk;
        row.x=f.x+(int(originalFootprintWidth(f))-1)*.5;
        row.y=f.y+(int(originalFootprintHeight(f))-1)*.5;
        const auto& g=*goods;
        row.stock={g[0],g[1],g[2],g[6],g[3],std::max(g[4],g[5])};
        // HYPOTHESIS(population-supply-colours): use current-tier housing
        // requirements and monthly food use, not the next tier's shopping
        // list. Bronze or lacquer satisfies the same wares requirement.
        if(i.residents>0&&c.houseModels&&c.houseModels->count(i.model)){
            const auto& m=c.houseModels->at(i.model);
            const int demand[]={m[8]>0?std::max(1,i.residents/4):0,m[9],m[10],m[11],m[12],m[13]};
            for(size_t k=0;k<6;++k)if(demand[k]>0)row.status[k]=row.stock[k]>=demand[k]?1:-1;
        }
        out.push_back(row);
    }
    return out;
}
// HYPOTHESIS(xia-service-columns): draw remaining service, local watch
// risk, and the larger of the two building hazard counters. Verify heights
// and colours against the same occupied plot at different service ages.
inline void drawCityServiceColumn(NSPoint center,CGFloat step,const CityHouseSupplies& row,NSInteger mode,BOOL flipped){
    const auto bar=[&](CGFloat x,int value,int maximum,NSColor* color){
        // An unused clinic or a new lot has no full-height dark meter.
        if(mode==kCityHazardOverlay||mode==kCityMedicineOverlay){
            if(value<=0)return;
            const CGFloat h=std::max<CGFloat>(2,round(3*step*std::clamp(value,0,maximum)/maximum));
            const CGFloat w=std::max<CGFloat>(4,round(step*.5));
            NSRect r=NSMakeRect(round(x-w*.5),round(center.y-(flipped?h:0)),w,h);
            [color setFill];NSRectFill(r);
            [[NSColor colorWithWhite:0 alpha:.28] setFill];NSRectFill(NSMakeRect(NSMaxX(r)-2,r.origin.y,2,h));
            return;
        }
        const CGFloat width=std::max<CGFloat>(4,round(step*.44)),height=round(3*step);
        const CGFloat filled=round(height*std::clamp(value,0,maximum)/maximum);
        const auto box=[&](CGFloat h){return NSMakeRect(round(x-width*.5),round(center.y-(flipped?h:0)),width,h);};
        [[NSColor colorWithWhite:.1 alpha:.65] setFill];NSRectFill(NSInsetRect(box(height),-1,-1));
        [color setFill];NSRectFill(box(filled));
        if(!filled){
            NSBezierPath* cross=[NSBezierPath bezierPath];cross.lineWidth=1.7;
            const CGFloat y=NSMidY(box(6));
            [cross moveToPoint:NSMakePoint(x-3,y-3)];[cross lineToPoint:NSMakePoint(x+3,y+3)];
            [cross moveToPoint:NSMakePoint(x-3,y+3)];[cross lineToPoint:NSMakePoint(x+3,y-3)];
            [NSColor.systemRedColor setStroke];[cross stroke];
        }
    };
    if(mode==kCityAncestorOverlay){
        const CGFloat w=std::max<CGFloat>(6,round(step*.72)),h=std::max<CGFloat>(3,round(step*.43));
        const int segments=(std::clamp(int(row.ancestors),0,40)+3)/4;
        if(!segments){bar(center.x,0,40,NSColor.whiteColor);return;}
        for(int n=0;n<segments;++n){
            const CGFloat y=center.y+(flipped?-(n+1):n)*h;
            const NSRect r=NSMakeRect(round(center.x-w*.5),round(y),w,h);
            [[NSColor colorWithWhite:.22 alpha:.94] setFill];NSRectFill(r);
            [[NSColor colorWithWhite:.96 alpha:1] setFill];NSRectFill(NSInsetRect(r,1,.5));
            [[NSColor colorWithWhite:.71 alpha:1] setFill];NSRectFill(NSMakeRect(NSMaxX(r)-w*.31,y+1,w*.25,h-2));
        }
    }
    else if(mode==kCityMedicineOverlay){
        bar(center.x-step*.34,row.herbs,40,NSColor.systemGreenColor);
        bar(center.x+step*.34,row.acupuncture,40,NSColor.whiteColor);
    }else if(mode==kCityUnrestOverlay)bar(center.x,row.unrest,100,NSColor.systemRedColor);
    else if(mode==kCityHazardOverlay)bar(center.x,row.hazard,1000,NSColor.systemOrangeColor);
}
// HYPOTHESIS(xia-overlay-symbols): the original shows a bottle at home
// and describes blue height as satisfaction. Use the live 0/1/2 reading,
// keeping an unknown value visually distinct from an empty vessel.
inline void drawCityHouseWater(NSPoint center,CGFloat step,uint8_t water,BOOL flipped){
    [NSGraphicsContext saveGraphicsState];
    auto* transform=[NSAffineTransform transform];
    [transform translateXBy:round(center.x) yBy:round(center.y)];
    [transform scaleXBy:step/13 yBy:(flipped?-step:step)/13];[transform concat];
    auto* vessel=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(-7,-11,14,19) xRadius:5 yRadius:5];
    [vessel appendBezierPathWithRect:NSMakeRect(-3,7,6,5)];
    [[NSColor colorWithSRGBRed:.91 green:.86 blue:.67 alpha:1] setFill];[vessel fill];
    [[NSColor colorWithSRGBRed:.33 green:.28 blue:.17 alpha:1] setStroke];vessel.lineWidth=1.5;[vessel stroke];
    [vessel addClip];
    if(water==1||water==2){
        [[NSColor colorWithSRGBRed:.10 green:.68 blue:1 alpha:1] setFill];
        NSRectFill(NSMakeRect(-6,-10,12,water==2?17:8));
    }else if(!water){
        [NSColor.systemRedColor setStroke];[NSBezierPath strokeLineFromPoint:NSMakePoint(-5,-7) toPoint:NSMakePoint(5,4)];
    }
    [NSGraphicsContext restoreGraphicsState];
}
inline void drawCityMinistryWell(NSArray<NSImage*>* tiles,int rows=14) {
    // CH Qin I: the 160x224 well starts at (858,81). Border tiles are
    // fixed; repeat the interior of the original 7x7 family on each axis.
    const auto slot=[](int p,int count){return p==0?0:p==count-1?6:1+(p-1)%5;};
    if(tiles.count==49){
        NSDictionary* hints=@{NSImageHintInterpolation:@(NSImageInterpolationNone)};
        for(int y=0;y<rows;++y)for(int x=0;x<10;++x){
            NSImage* tile=tiles[slot(y,rows)*7+slot(x,10)];
            [tile drawInRect:NSMakeRect(x*16,(rows-1-y)*16,16,16) fromRect:NSZeroRect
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
        const bool monthly=[self.lines[5] isEqualToString:@"个新移民本月到达"];
        NSColor* ink=(i==1||i==(monthly?4u:5u))?[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1]:NSColor.whiteColor;
        NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightLight],NSForegroundColorAttributeName:ink};
        const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor((160-size.width)/2),floor(224-centres[i]-size.height/2)) withAttributes:attrs];
    }
}
@end
