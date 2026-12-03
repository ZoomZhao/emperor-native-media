// SPDX-License-Identifier: MIT
// Native macOS advisor window for the playable original city. The panel is a
// presentation-only surface: every adjustment block is forwarded to the
// existing AppCityPlayback/AppMapSurface handlers in main.mm so the original
// accounting, labor and construction paths stay authoritative.
#pragma once
#import <AppKit/AppKit.h>
#include "../original_building.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace game_lab {
// Snapshot handed to the advisor window. Strings are pre-formatted by the App
// from the active AppMapSurface/OriginalCombinedState; the panel never invents
// gameplay state of its own.
struct AdvisorsSnapshot {
    bool hasCity=false;
    int64_t treasury=0;
    int64_t population=0;
    int taxRate=0;
    int wages=0;
    std::array<int32_t,9> laborPriorities{};
    std::string financeSummary;
    std::string agricultureSummary;
    std::string safetySummary;
    std::string religionSummary;
    std::string militarySummary;
    int32_t militaryStrength=0;
    std::string goalsSummary;
};

inline int originalAdvisorBuildingCount(const OriginalBuildingProfile* profile,uint16_t type){
    if(!profile)return 0;
    const auto found=profile->liveTypeCounts.find(type);
    return found==profile->liveTypeCounts.end()?0:int(found->second);
}
inline int originalAdvisorCategoryCount(const OriginalBuildingProfile* profile,bool (*predicate)(uint16_t)){
    if(!profile)return 0;
    int total=0;
    for(const auto& entry:profile->liveTypeCounts)if(predicate(entry.first))total+=int(entry.second);
    return total;
}
inline const char* originalAdvisorResourceName(unsigned resource){
    static const char* names[37]={
        "无","大豆","鱼","稻米","白菜","小米","稻谷","小麦","盐","茶",
        "木材","青铜","麻布","铁","漆","茶叶","钢","陶器","黏土","大麻",
        "石料","青铜器","漆器","纸张","丝绸","陶器","茶","玉石","兵器","--",
        "--","--","--","--","--","--"};
    return resource<37?names[resource]:"物资";
}
}

// The Advisor window: seven NSTabView pages covering every Emperor advisor
// family. Tab titles stay in Chinese to match the game's own menus.
@interface OriginalAdvisorsPanel : NSPanel {
    NSTabView* _tabs;
    NSTextField* _financeSummary;
    NSTextField* _financeTax;
    NSTextField* _financeWages;
    NSButton* _taxDown;
    NSButton* _taxUp;
    NSButton* _wagesDown;
    NSButton* _wagesUp;
    NSMutableArray<NSTextField*>* _laborValues;
    NSTextView* _agricultureText;
    NSTextView* _safetyText;
    NSTextView* _religionText;
    NSTextView* _militaryText;
    NSTextView* _goalsText;
    BOOL _hasCity;
}
@property(nonatomic,copy) void (^onTaxAdjust)(int direction);
@property(nonatomic,copy) void (^onWageAdjust)(int direction);
@property(nonatomic,copy) void (^onLaborAdjust)(unsigned category,int direction);
- (void)applySnapshot:(const game_lab::AdvisorsSnapshot&)snapshot;
- (void)showCentered;
- (NSTextView*)addInfoTab:(NSString*)title;
- (void)buildFinanceTab;
- (void)buildLaborTab;
@end

@implementation OriginalAdvisorsPanel
- (instancetype)init {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,760,540)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"大臣 · Advisors";
    self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;
    self.floatingPanel=YES;
    self.minSize=NSMakeSize(620,460);
    _tabs=[[NSTabView alloc] initWithFrame:self.contentView.bounds];
    _tabs.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [self.contentView addSubview:_tabs];
    [self buildFinanceTab];
    [self buildLaborTab];
    _agricultureText=[self addInfoTab:@"农业与工业"];
    _safetyText=[self addInfoTab:@"安全与卫生"];
    _religionText=[self addInfoTab:@"宗教与娱乐"];
    _militaryText=[self addInfoTab:@"军事"];
    _goalsText=[self addInfoTab:@"奇观与目标"];
    [self center];
    return self;
}
- (NSTabViewItem*)addTabItem:(NSString*)title view:(NSView*)view {
    NSTabViewItem* item=[[NSTabViewItem alloc] initWithIdentifier:title];
    item.label=title;item.view=view;[_tabs addTabViewItem:item];
    return item;
}
- (NSTextView*)addInfoTab:(NSString*)title {
    NSTabViewItem* item=[[NSTabViewItem alloc] initWithIdentifier:title];
    item.label=title;
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(10,10,700,460)];
    scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    scroll.hasVerticalScroller=YES;scroll.borderType=NSNoBorder;scroll.drawsBackground=NO;
    NSTextView* text=[[NSTextView alloc] initWithFrame:scroll.bounds];
    text.editable=NO;text.selectable=YES;text.verticallyResizable=YES;text.horizontallyResizable=NO;
    text.textContainer.widthTracksTextView=YES;text.font=[NSFont systemFontOfSize:13];
    text.autoresizingMask=NSViewWidthSizable;
    scroll.documentView=text;[page addSubview:scroll];item.view=page;
    [_tabs addTabViewItem:item];
    return text;
}
- (void)buildFinanceTab {
    NSTabViewItem* item=[[NSTabViewItem alloc] initWithIdentifier:@"人口与财政"];
    item.label=@"人口与财政";
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    _financeSummary=[NSTextField wrappingLabelWithString:@"尚无城市数据。"];
    _financeSummary.frame=NSMakeRect(24,330,660,120);
    _financeSummary.maximumNumberOfLines=6;_financeSummary.font=[NSFont systemFontOfSize:14];
    [page addSubview:_financeSummary];
    NSTextField* taxLabel=[NSTextField labelWithString:@"税率"];
    taxLabel.frame=NSMakeRect(24,250,80,24);taxLabel.font=[NSFont boldSystemFontOfSize:14];[page addSubview:taxLabel];
    _financeTax=[NSTextField labelWithString:@"—"];
    _financeTax.frame=NSMakeRect(104,250,120,24);_financeTax.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightMedium];
    [page addSubview:_financeTax];
    _taxDown=[NSButton buttonWithTitle:@"− 降低" target:self action:@selector(taxDown:)];
    _taxDown.frame=NSMakeRect(240,246,100,30);_taxDown.accessibilityIdentifier=@"original-advisor-tax-down";[page addSubview:_taxDown];
    _taxUp=[NSButton buttonWithTitle:@"+ 提高" target:self action:@selector(taxUp:)];
    _taxUp.frame=NSMakeRect(348,246,100,30);_taxUp.accessibilityIdentifier=@"original-advisor-tax-up";[page addSubview:_taxUp];
    NSTextField* wageLabel=[NSTextField labelWithString:@"工资"];
    wageLabel.frame=NSMakeRect(24,200,80,24);wageLabel.font=[NSFont boldSystemFontOfSize:14];[page addSubview:wageLabel];
    _financeWages=[NSTextField labelWithString:@"—"];
    _financeWages.frame=NSMakeRect(104,200,120,24);_financeWages.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightMedium];
    [page addSubview:_financeWages];
    _wagesDown=[NSButton buttonWithTitle:@"− 降低" target:self action:@selector(wagesDown:)];
    _wagesDown.frame=NSMakeRect(240,196,100,30);_wagesDown.accessibilityIdentifier=@"original-advisor-wage-down";[page addSubview:_wagesDown];
    _wagesUp=[NSButton buttonWithTitle:@"+ 提高" target:self action:@selector(wagesUp:)];
    _wagesUp.frame=NSMakeRect(348,196,100,30);_wagesUp.accessibilityIdentifier=@"original-advisor-wage-up";[page addSubview:_wagesUp];
    NSTextField* note=[NSTextField wrappingLabelWithString:@"每次调整一个原版档位；变化经 AppCityPlayback 的城市账目路径执行。"];
    note.frame=NSMakeRect(24,90,660,48);note.font=[NSFont systemFontOfSize:12];
    note.textColor=[NSColor secondaryLabelColor];[page addSubview:note];
    item.view=page;[_tabs addTabViewItem:item];
}
- (void)buildLaborTab {
    NSTabViewItem* item=[[NSTabViewItem alloc] initWithIdentifier:@"劳工与优先级"];
    item.label=@"劳工与优先级";
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    NSArray<NSString*>* names=@[@"农业",@"工业",@"商业",@"安全",@"政府",@"娱乐",@"宗教",@"军事",@"奇观"];
    _laborValues=[NSMutableArray array];
    CGFloat y=420;
    for(NSUInteger i=0;i<names.count;++i){
        NSTextField* name=[NSTextField labelWithString:names[i]];
        name.frame=NSMakeRect(28,y,120,24);name.font=[NSFont systemFontOfSize:14];[page addSubview:name];
        NSTextField* value=[NSTextField labelWithString:@"—"];
        value.frame=NSMakeRect(156,y,80,24);value.alignment=NSTextAlignmentRight;
        value.font=[NSFont monospacedDigitSystemFontOfSize:14 weight:NSFontWeightMedium];[page addSubview:value];
        [_laborValues addObject:value];
        NSButton* down=[NSButton buttonWithTitle:@"−" target:self action:@selector(laborDown:)];
        down.frame=NSMakeRect(256,y-2,52,28);down.tag=NSInteger(i);down.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-down-%lu",(unsigned long)i];[page addSubview:down];
        NSButton* up=[NSButton buttonWithTitle:@"+" target:self action:@selector(laborUp:)];
        up.frame=NSMakeRect(316,y-2,52,28);up.tag=NSInteger(i);up.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-up-%lu",(unsigned long)i];[page addSubview:up];
        y-=36;
    }
    NSTextField* note=[NSTextField wrappingLabelWithString:@"优先级 0–5 由原版劳工分配器消费；提高会重新分配现有工人。"];
    note.frame=NSMakeRect(28,20,660,40);note.font=[NSFont systemFontOfSize:12];
    note.textColor=[NSColor secondaryLabelColor];[page addSubview:note];
    item.view=page;[_tabs addTabViewItem:item];
}
- (void)taxDown:(id)sender {(void)sender;if(_hasCity&&self.onTaxAdjust)self.onTaxAdjust(-1);}
- (void)taxUp:(id)sender {(void)sender;if(_hasCity&&self.onTaxAdjust)self.onTaxAdjust(1);}
- (void)wagesDown:(id)sender {(void)sender;if(_hasCity&&self.onWageAdjust)self.onWageAdjust(-1);}
- (void)wagesUp:(id)sender {(void)sender;if(_hasCity&&self.onWageAdjust)self.onWageAdjust(1);}
- (void)laborDown:(NSButton*)sender {if(_hasCity&&self.onLaborAdjust)self.onLaborAdjust(unsigned(sender.tag),-1);}
- (void)laborUp:(NSButton*)sender {if(_hasCity&&self.onLaborAdjust)self.onLaborAdjust(unsigned(sender.tag),1);}
- (void)applySnapshot:(const game_lab::AdvisorsSnapshot&)snapshot {
    _hasCity=snapshot.hasCity;
    _taxDown.enabled=_hasCity;_taxUp.enabled=_hasCity;_wagesDown.enabled=_hasCity;_wagesUp.enabled=_hasCity;
    _financeSummary.stringValue=snapshot.hasCity
        ?[NSString stringWithFormat:@"国库 %lld 金\n人口 %lld",(long long)snapshot.treasury,(long long)snapshot.population]
        :@"尚无城市数据。";
    if(!snapshot.financeSummary.empty())
        _financeSummary.stringValue=[_financeSummary.stringValue stringByAppendingFormat:@"\n%@",[NSString stringWithUTF8String:snapshot.financeSummary.c_str()]];
    _financeTax.stringValue=snapshot.hasCity?[NSString stringWithFormat:@"%d%%",snapshot.taxRate]:@"—";
    _financeWages.stringValue=snapshot.hasCity?[NSString stringWithFormat:@"%d",snapshot.wages]:@"—";
    for(NSUInteger i=0;i<_laborValues.count&&i<snapshot.laborPriorities.size();++i)
        _laborValues[i].stringValue=snapshot.hasCity?[NSString stringWithFormat:@"%d",snapshot.laborPriorities[i]]:@"—";
    _agricultureText.string=[NSString stringWithUTF8String:snapshot.agricultureSummary.c_str()];
    _safetyText.string=[NSString stringWithUTF8String:snapshot.safetySummary.c_str()];
    _religionText.string=[NSString stringWithUTF8String:snapshot.religionSummary.c_str()];
    _militaryText.string=snapshot.hasCity
        ?[NSString stringWithFormat:@"城市军事力量 %d\n\n%@",snapshot.militaryStrength,
            [NSString stringWithUTF8String:snapshot.militarySummary.c_str()]]
        :[NSString stringWithUTF8String:snapshot.militarySummary.c_str()];
    _goalsText.string=[NSString stringWithUTF8String:snapshot.goalsSummary.c_str()];
}
- (void)showCentered {
    [self center];
    [self makeKeyAndOrderFront:nil];
}
@end