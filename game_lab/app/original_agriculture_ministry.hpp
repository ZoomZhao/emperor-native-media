// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_scene_timeline.hpp"
#include "original_population_ministry.hpp"

namespace game_lab {
struct CityAgricultureReading {
    std::optional<int32_t> people, forecastPeople, storedMonths;
    std::optional<unsigned> stockedKinds;
};
inline CityAgricultureReading cityAgricultureReading(const OriginalCombinedState* city) {
    CityAgricultureReading reading;
    if(!city||!city->buildingContext)return reading;
    const auto& c=*city->buildingContext;
    if(c.populationTotal&&*c.populationTotal>=0)reading.people=*c.populationTotal;
    // This is already normalized to people by FoodForecastStep. A freshly
    // constructed CycleTail contains zeros before the first forecast; do not
    // pass those off as a measured famine. Preserve a positive SAV forecast.
    if(c.cycleTail){
        const int32_t forecast=c.cycleTail->foodForecast[0];
        if(forecast>0||(forecast==0&&c.cycleTail->calls))reading.forecastPeople=forecast;
    }
    // The first frame of a loaded city predates its first FoodStep.
    // Count the same road-served mill bays and occupied-house goods using
    // the SAV wire offset. Never run a storage step from a UI reader.
    if(!c.foodCalls&&reading.people&&*reading.people>0&&city->figures.buildings&&
       c.scenarioFoodOverride&&!*c.scenarioFoodOverride&&!city->buildings.empty()){
        std::array<bool,10> kinds{};
        int64_t food=0,people=0;
        for(const auto& [slot,entry]:city->buildings){
            const auto& b=entry.state;
            const auto& i=b.inputs;
            if(i.alive!=1&&i.alive!=3)continue;
            if(i.house&&i.residents>0){
                const auto stock=originalHouseGoodsWord(i.house->data(),i.house->size(),0);
                if(!stock||*stock<0)return reading;
                food+=*stock;people+=i.residents;
            }
            if(b.building.type!=53||!i.available)continue;
            const auto link=city->figures.buildings->find(slot);
            if(link==city->figures.buildings->end()||!link->second.storage)return reading;
            for(const auto& bay:*link->second.storage)if(bay.amount&&bay.resource&&bay.resource<10){
                if(bay.amount>bay.capacity)return reading;
                food+=bay.amount;kinds[bay.resource]=true;
            }
        }
        const int consumption=originalBuildingPercent(*reading.people,25);
        if(consumption>0&&people>0&&food<=INT32_MAX){
            reading.storedMonths=int32_t(food/consumption);
            reading.stockedKinds=unsigned(std::count(kinds.begin(),kinds.end(),true));
        }
    }
    if(c.cityDerived&&c.foodCalls){
        const auto& stock=*c.cityDerived;
        // FoodStep's zero-use sentinel is not a duration. Read the
        // published month count directly; it includes residents' food.
        if(stock.food>=0&&stock.foodMonths>=0&&stock.foodConsumption>0)reading.storedMonths=stock.foodMonths;
        // Resource 0 is empty. These are the nine road-connected mill
        // stock totals, NOT a forecast of future production/import types.
        if(std::none_of(stock.millFood.begin()+1,stock.millFood.end(),[](int32_t n){return n<0;})){
            reading.stockedKinds=unsigned(std::count_if(stock.millFood.begin()+1,stock.millFood.end(),[](int32_t n){return n>0;}));
        }
    }
    return reading;
}
inline NSString* cityAgricultureNumber(std::optional<int32_t> n) {
    return n?[NSString stringWithFormat:@"%d",*n]:@"—";
}
inline NSString* cityAgricultureBalance(const CityAgricultureReading& r) {
    if(!r.people||!*r.people||!r.forecastPeople)return @"供需预测暂无记录";
    return *r.forecastPeople>*r.people?@"预计供给高于当前需求":
        *r.forecastPeople<*r.people?@"预计供给低于当前需求":@"预计供需持平";
}
inline NSArray<NSString*>* cityAgricultureLines(const CityAgricultureReading& r) {
    return @[@"进口与自产食物可供养",cityAgricultureNumber(r.forecastPeople),@"人",
        r.stockedKinds?[NSString stringWithFormat:@"磨坊实存 %u 种食物",*r.stockedKinds]:@"磨坊实存 — 种食物",
        cityAgricultureBalance(r),@"目前粮食储备足够",cityAgricultureNumber(r.storedMonths),@"个月食用"];
}
} // namespace game_lab

@interface OriginalAgricultureView : NSView
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,copy) NSArray<NSString*>* lines;
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city;
@end
@implementation OriginalAgricultureView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-agriculture";
    self.accessibilityElement=YES;self.accessibilityRole=NSAccessibilityStaticTextRole;
    self.toolTip=@"品类按已接通道路的磨坊实存统计；存粮月数还包括住户口粮。";
    self.accessibilityHelp=self.toolTip;
    [self updateFrom:nullptr];
    return self;
}
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city {
    NSArray* lines=game_lab::cityAgricultureLines(game_lab::cityAgricultureReading(city));
    if(![lines isEqualToArray:self.lines]){
        self.lines=lines;self.accessibilityLabel=[lines componentsJoinedByString:@" "];self.needsDisplay=YES;
    }
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    // Agriculture p.43 divides the quick supply estimate from stocks.
    game_lab::drawCityMinistryWell(self.tiles);
    const unsigned bevel[]={0xa88858,0x805830,0x402008};
    for(int j=0;j<3;++j){
        const unsigned rgb=bevel[j];
        [[NSColor colorWithSRGBRed:(rgb>>16)/255.0 green:(rgb>>8&255)/255.0 blue:(rgb&255)/255.0 alpha:1] setFill];
        NSRectFill(NSMakeRect(2,223-150-j,156,1));
    }
    const CGFloat centres[]={12,31,49,77,114,166,187,206};
    for(NSUInteger i=0;i<std::min<NSUInteger>(self.lines.count,8);++i){
        NSString* text=self.lines[i];
        NSColor* ink=(i==1||i==6)?[NSColor colorWithSRGBRed:1 green:.84 blue:.34 alpha:1]:NSColor.whiteColor;
        NSDictionary* attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightLight],NSForegroundColorAttributeName:ink};
        const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor((160-size.width)/2),floor(224-centres[i]-size.height/2)) withAttributes:attrs];
    }
}
@end
