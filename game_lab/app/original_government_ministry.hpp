// SPDX-License-Identifier: MIT
#pragma once
#include "original_advisors_panel.hpp"
#include "original_population_ministry.hpp"

namespace game_lab {
// Manual pp.68–69: recently visited residents (not buildings), unpaid
// taxes and actual flows. A visit can still leave uncollected tax when
// the administrative city is understaffed (originalBuildingMonthlyTaxes).
struct CityFinance {
    using Number=std::optional<int32_t>;
    struct Year {Number tax,exports,income,imports,wages,construction,expenses,net;};
    Year last,now;
    Number rate,missed,coverage;
    int32_t visited=0,residents=0;
};
inline CityFinance cityFinance(const OriginalCombinedState* city){
    CityFinance f;
    if(!city||!city->buildingContext)return f;
    const auto& c=*city->buildingContext;
    if(c.accounting){
        // Cold saves can have zero/stale summary and forecast fields. Work
        // from the live receipt/payment buckets without touching the world.
        auto a=*c.accounting;
        originalCityRefreshActualBudget(a);
        f.rate=a.taxRate;
        f.now.tax=originalBuildingAdd32(a.taxReceived,a.taxOther);
        f.now.wages=a.wagesPaid;f.now.income=a.income;f.now.expenses=a.expenses;f.now.net=a.profit;
        // originalBuildingAnnualFinance writes last year's totals here,
        // independently of the detailed buckets absent in legacy saves.
        f.last.income=a.incomeReceived;f.last.expenses=a.expensesPaid;f.last.net=a.actualProfit;
        if(a.buckets){
            const auto& b=*a.buckets;
            f.last.tax=b.priorTax;f.last.exports=b.priorExports;f.last.imports=b.priorImports;f.last.wages=b.priorWages;
            // originalPlayerBuildingCharge posts construction to 10534.
            f.last.construction=b.priorExpense10534;f.now.construction=b.expense10534;
            f.now.exports=b.exports;f.now.imports=b.imports;
            if(b.taxScratchA>=0&&b.taxScratchB>=0&&b.taxScratchA<=INT32_MAX-b.taxScratchB)
                f.missed=b.taxScratchA+b.taxScratchB;
        }
    }
    // Use the same live houses and residents as monthly tax collection,
    // not a previous census or the unrelated general service rating.
    for(const auto& entry:city->buildings){
        const auto& state=entry.second.state;const auto& h=state.inputs;
        if(!originalBuildingIsHouse(state.building.type)||(h.alive!=1&&h.alive!=3)||!h.residents)continue;
        if(!h.house||h.residents<0)return f;
        f.residents+=h.residents;if(h.byte52)f.visited+=h.residents;
    }
    if(f.residents>0)f.coverage=originalBuildingRatio(f.visited,f.residents);
    return f;
}
inline NSString* cityFinanceValue(CityFinance::Number n){
    return n?@(*n).stringValue:@"—";
}
inline NSString* cityFinancePercent(CityFinance::Number n){
    return n?[NSString stringWithFormat:@"%d%%",*n]:@"—";
}
inline NSArray<NSArray<NSString*>*>* cityFinanceRows(const CityFinance& f){
    auto row=[](NSString* title,CityFinance::Number a,CityFinance::Number b){
        return @[title,cityFinanceValue(a),cityFinanceValue(b)];
    };
    const auto& a=f.last;const auto& b=f.now;
    return @[@[@"城市财政",@"去年",@"今年"],row(@"征税收入",a.tax,b.tax),row(@"出口收入",a.exports,b.exports),
        row(@"总收入",a.income,b.income),row(@"进口支出",a.imports,b.imports),row(@"工资支出",a.wages,b.wages),
        row(@"建筑支出",a.construction,b.construction),row(@"总支出",a.expenses,b.expenses),row(@"年利润",a.net,b.net)];
}
} // namespace game_lab

@interface OriginalGovernmentView : NSView
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,readonly) NSArray<NSString*>* lines;
@property(nonatomic,readonly) NSPanel* report;
@property(nonatomic,readonly) NSArray<NSArray<NSTextField*>*>* cells;
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city;
- (void)showReport:(const game_lab::OriginalCombinedState*)city;
@end
@implementation OriginalGovernmentView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-government";
    self.accessibilityElement=YES;self.accessibilityRole=NSAccessibilityStaticTextRole;
    [self updateFrom:nullptr];
    return self;
}
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city {
    const auto f=game_lab::cityFinance(city);
    NSArray* lines=@[@"税率",game_lab::cityFinancePercent(f.rate),@"税吏到访居民占比",game_lab::cityFinancePercent(f.coverage),
        @"今年未征收",game_lab::cityFinanceValue(f.missed),@"今年征税收入",game_lab::cityFinanceValue(f.now.tax),
        [@"今年支出　" stringByAppendingString:game_lab::cityFinanceValue(f.now.expenses)],
        [@"今年收入　" stringByAppendingString:game_lab::cityFinanceValue(f.now.income)]];
    if(![_lines isEqualToArray:lines]){
        _lines=lines;self.accessibilityLabel=[lines componentsJoinedByString:@" "];self.needsDisplay=YES;
    }
    NSString* tip=f.coverage?[NSString stringWithFormat:@"税吏近期到访的住宅共住有 %d 人，全部住宅共 %d 人。",f.visited,f.residents]:@"暂无居民到访比例。";
    if(![self.toolTip isEqualToString:tip]){self.toolTip=tip;self.accessibilityHelp=tip;}
    if(!_report)return;
    auto rows=game_lab::cityFinanceRows(f);
    for(NSUInteger i=0;i<rows.count;++i)for(NSUInteger j=0;j<3;++j){
        NSTextField* cell=_cells[i][j];
        if(![cell.stringValue isEqualToString:rows[i][j]])cell.stringValue=rows[i][j];
    }
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    game_lab::drawCityMinistryWell(self.tiles);
    [OriginalAdvisorGoldColor() setFill];NSRectFill(NSMakeRect(6,54,148,1));
    const CGFloat centres[]={16,33,56,73,96,113,136,153,186,206};
    for(NSUInteger i=0;i<_lines.count;++i){
        const bool amount=i<8&&i%2;
        NSDictionary* attrs=@{NSFontAttributeName:amount?OriginalAdvisorDigitFont(13):OriginalAdvisorFont(12,NO),
            NSForegroundColorAttributeName:amount?OriginalAdvisorBrightGoldColor():NSColor.whiteColor};
        NSString* text=_lines[i];const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor((160-size.width)/2),floor(224-centres[i]-size.height/2)) withAttributes:attrs];
    }
}
- (void)showReport:(const game_lab::OriginalCombinedState*)city {
    if(!_report){
        NSRect frame=NSMakeRect(0,0,432,346);
        _report=[[NSPanel alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable
            backing:NSBackingStoreBuffered defer:NO];
        _report.title=@"城市财政";_report.releasedWhenClosed=NO;
        _report.contentView=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
        NSMutableArray* cells=[NSMutableArray array];
        for(int i=0;i<9;++i){
            NSMutableArray* row=[NSMutableArray array];const BOOL strong=i==0||i==3||i>=7;
            for(int j=0;j<3;++j){
                NSTextField* field=[NSTextField labelWithString:@""];
                field.frame=NSMakeRect(20+j*132,303-i*30-(i>=4?9:0)-(i==8?9:0),126,23);
                field.alignment=j?NSTextAlignmentRight:NSTextAlignmentLeft;
                field.font=i&&j?OriginalAdvisorDigitFont(15):OriginalAdvisorFont(15,strong);
                field.textColor=strong?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
                [row addObject:field];[_report.contentView addSubview:field];
            }
            [cells addObject:row];
        }
        _cells=cells;
        NSTextField* note=[NSTextField labelWithString:@"仅列主要明细。总收支为账面实数，不含未征税款。"];
        note.frame=NSMakeRect(20,14,392,20);note.font=OriginalAdvisorFont(12,NO);note.textColor=OriginalAdvisorIvoryColor();
        [_report.contentView addSubview:note];
    }
    [self updateFrom:city];[_report center];[_report makeKeyAndOrderFront:nil];
}
@end
