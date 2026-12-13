// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "original_advisors_panel.hpp"
#include "original_population_ministry.hpp"

namespace game_lab {
struct CityIndustryReading {
    std::optional<int32_t> wages,forecast,employed,shortage,unemployed;
};
inline CityIndustryReading cityIndustryReading(const OriginalCombinedState* city){
    CityIndustryReading r;
    if(!city||!city->buildingContext)return r;
    const auto& c=*city->buildingContext;
    if(c.accounting&&c.accounting->wages>=0)r.wages=c.accounting->wages;
    if(c.cityEmployment){
        const auto& e=*c.cityEmployment;
        if(e.employed>=0)r.employed=e.employed;
        if(e.shortage>=0)r.shortage=e.shortage;
        if(e.unemployed>=0)r.unemployed=e.unemployed;
        // HYPOTHESIS(industry-quick-view): use the wage-button projection
        // and the latest employment pass. Never change the ledger on display.
        if(c.accounting&&r.wages&&r.employed&&c.accounting->wagesPaid>=0&&c.month&&*c.month<=12){
            auto accounting=*c.accounting;
            originalCityRefreshWages(accounting,*r.employed,*c.month?13-int(*c.month):1);
            if(accounting.wageForecast>=0)r.forecast=accounting.wageForecast;
        }
    }
    return r;
}
inline NSString* cityIndustryNumber(std::optional<int32_t> n){return n?[NSString stringWithFormat:@"%d",*n]:@"—";}
inline NSArray<NSString*>* cityIndustryLines(const CityIndustryReading& r){
    NSMutableArray<NSString*>* lines=[NSMutableArray arrayWithArray:@[@"城市工资",cityIndustryNumber(r.wages),
        @"预计全年工资",cityIndustryNumber(r.forecast),@"已就业",cityIndustryNumber(r.employed),
        @"尚缺工人",cityIndustryNumber(r.shortage)]];
    if(!r.unemployed||*r.unemployed>0){[lines addObject:@"失业人数"];[lines addObject:cityIndustryNumber(r.unemployed)];}
    return lines;
}
}

@interface OriginalIndustryView : NSView
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,readonly) NSArray<NSString*>* lines;
@property(nonatomic,readonly) NSButton* down;
@property(nonatomic,readonly) NSButton* up;
@property(nonatomic,copy) void (^onWageAdjust)(int direction);
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city preview:(const game_lab::CityRatePreview&)preview;
@end
@implementation OriginalIndustryView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-industry";
    self.accessibilityElement=YES;self.accessibilityRole=NSAccessibilityGroupRole;
    self.toolTip=@"全年工资包含已发工资和余下月份的预计支出。就业人数在分配工人时更新。";
    self.accessibilityHelp=self.toolTip;
    _down=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(16,145,54,22)];
    _up=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(90,145,54,22)];
    _down.title=@"−";_up.title=@"+";
    _down.accessibilityLabel=@"降低工资";_up.accessibilityLabel=@"提高工资";
    _down.accessibilityIdentifier=@"original-industry-wage-down";_up.accessibilityIdentifier=@"original-industry-wage-up";
    _down.target=self;_up.target=self;_down.action=@selector(wageDown:);_up.action=@selector(wageUp:);
    [self addSubview:_down];[self addSubview:_up];
    [self updateFrom:nullptr preview:game_lab::CityRatePreview{}];return self;
}
- (void)wageDown:(id)sender {(void)sender;if(self.onWageAdjust)self.onWageAdjust(-1);}
- (void)wageUp:(id)sender {(void)sender;if(self.onWageAdjust)self.onWageAdjust(1);}
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city preview:(const game_lab::CityRatePreview&)preview {
    NSArray* lines=game_lab::cityIndustryLines(game_lab::cityIndustryReading(city));
    if(![_lines isEqualToArray:lines]){_lines=lines;self.accessibilityLabel=[lines componentsJoinedByString:@" "];self.needsDisplay=YES;}
    _down.enabled=preview.current&&*preview.current>=0&&preview.lower.has_value();
    _up.enabled=preview.current&&*preview.current>=0&&preview.higher.has_value();
    _down.toolTip=preview.title(-1);_up.toolTip=preview.title(1);
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;game_lab::drawCityMinistryWell(self.tiles);
    const CGFloat centres[]={14,35,90,106,125,141,160,176,195,211};
    for(NSUInteger i=0;i<_lines.count&&i<10;++i){
        const bool number=i%2;
        NSDictionary* attrs=@{NSFontAttributeName:number?OriginalAdvisorDigitFont(12):OriginalAdvisorFont(12,NO),
            NSForegroundColorAttributeName:number?OriginalAdvisorBrightGoldColor():NSColor.whiteColor};
        NSString* text=_lines[i];const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor((160-size.width)/2),floor(224-centres[i]-size.height/2)) withAttributes:attrs];
    }
}
@end
