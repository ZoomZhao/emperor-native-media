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

@interface OriginalGovernmentReportPanel : NSPanel
@end
@implementation OriginalGovernmentReportPanel
- (void)cancelOperation:(id)sender {
    (void)sender;
    [self close];
}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self close];return;}
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[NSButton class]]||
           ([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]])){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSTextField class]]&&(((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    [self close];
}
@end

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
        NSRect frame=NSMakeRect(0,0,464,432);
        _report=[[OriginalGovernmentReportPanel alloc] initWithContentRect:frame
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _report.title=@"城市财政";_report.releasedWhenClosed=NO;_report.hidesOnDeactivate=NO;
        _report.floatingPanel=YES;
        _report.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        _report.backgroundColor=OriginalAdvisorLacquerColor();
        OriginalAdvisorBackdropView* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
        _report.contentView=body;

        NSTextField* heading=[NSTextField labelWithString:@"◆ 城市年度收支与税务报表"];
        heading.frame=NSMakeRect(20,frame.size.height-38,frame.size.width-40,22);
        heading.font=OriginalAdvisorFont(15.5,YES);
        heading.textColor=OriginalAdvisorBrightGoldColor();
        ImperialInstallCenteredCell(heading,0.0);
        [body addSubview:heading];
        NSView* topRule=[[NSView alloc] initWithFrame:NSMakeRect(18,frame.size.height-45,frame.size.width-36,1)];
        topRule.wantsLayer=YES;
        topRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.55].CGColor;
        [body addSubview:topRule];

        NSView* tableWell=OriginalAdvisorMakeCardWell(NSMakeRect(18,84,frame.size.width-36,294),0.82);
        [body addSubview:tableWell];

        NSMutableArray* cells=[NSMutableArray array];
        for(int i=0;i<9;++i){
            const BOOL isHeader=(i==0);
            const BOOL isSubtotal=(i==3||i==7);
            const BOOL isNet=(i==8);
            const BOOL strong=isHeader||isSubtotal||isNet;
            const CGFloat rowY=346-i*30-(i>=4?8:0)-(i==8?8:0);
            NSView* stripe=[[NSView alloc] initWithFrame:NSMakeRect(22,rowY-2,frame.size.width-44,28)];
            stripe.wantsLayer=YES;
            stripe.layer.cornerRadius=3.0;
            if(isHeader){
                stripe.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.18 green:0.12 blue:0.06 alpha:0.90].CGColor;
            }else if(isNet){
                stripe.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.28 green:0.18 blue:0.07 alpha:0.65].CGColor;
                stripe.layer.borderWidth=1.0;
                stripe.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.45].CGColor;
            }else if(isSubtotal){
                stripe.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.20 green:0.13 blue:0.065 alpha:0.50].CGColor;
            }else if(i%2==0){
                stripe.layer.backgroundColor=[OriginalAdvisorLacquerColor() colorWithAlphaComponent:0.36].CGColor;
            }
            [body addSubview:stripe];
            if(i==4||i==8){
                NSView* sep=[[NSView alloc] initWithFrame:NSMakeRect(26,rowY+30,frame.size.width-52,1)];
                sep.wantsLayer=YES;
                sep.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.32].CGColor;
                [body addSubview:sep];
            }
            NSMutableArray* row=[NSMutableArray array];
            for(int j=0;j<3;++j){
                NSTextField* field=[NSTextField labelWithString:@""];
                field.frame=NSMakeRect(30+j*136,rowY,j==0?140:124,24);
                field.alignment=j?NSTextAlignmentRight:NSTextAlignmentLeft;
                field.font=(!isHeader&&j)?OriginalAdvisorDigitFont(strong?15.0:14.0):OriginalAdvisorFont(isHeader?13.0:14.0,strong);
                field.textColor=isHeader?OriginalAdvisorGoldTextColor()
                    :(strong?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor());
                ImperialInstallCenteredCell(field,0.0);
                [row addObject:field];[body addSubview:field];
            }
            [cells addObject:row];
        }
        _cells=cells;
        NSTextField* note=[NSTextField labelWithString:@"仅列主要明细。总收支为账面实数，不含未征税款。"];
        note.frame=NSMakeRect(20,54,frame.size.width-40,20);
        note.font=OriginalAdvisorFont(12,NO);
        note.textColor=OriginalAdvisorDimGoldColor();
        ImperialInstallCenteredCell(note,0.0);
        [body addSubview:note];
        NSView* footRule=[[NSView alloc] initWithFrame:NSMakeRect(18,48,frame.size.width-36,1)];
        footRule.wantsLayer=YES;
        footRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.28].CGColor;
        [body addSubview:footRule];
        ImperialChromeButton* closeBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(frame.size.width-108,12,90,28)];
        closeBtn.title=@"关闭";
        closeBtn.chromeFontSize=13.0;
        closeBtn.prominent=YES;
        closeBtn.keyEquivalent=@"\e";
        closeBtn.target=_report;closeBtn.action=@selector(close);
        [body addSubview:closeBtn];
    }
    [self updateFrom:city];[_report center];[_report makeKeyAndOrderFront:nil];
}
@end
