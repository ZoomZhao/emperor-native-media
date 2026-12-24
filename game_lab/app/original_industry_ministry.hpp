// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "original_advisors_panel.hpp"
#include "original_population_ministry.hpp"
#include <array>
#include <optional>
#include <vector>

namespace game_lab {
struct CityIndustryReading {
    std::optional<int32_t> wages,forecast,employed,shortage,unemployed;
};
struct CityIndustryDepartment {
    int category=0;
    const char* name="";
    int32_t priority=0;
    int32_t allocated=0;
    int32_t demand=0;
    bool hasData=false;
};
struct CityIndustryWorkshops {
    int farms=0;
    int rawIndustry=0;
    int craftWorkshops=0;
    int mills=0;
    int warehouses=0;
    int guilds=0;
    int active=0;
    int paused=0;
    bool hasData=false;
};
struct CityIndustryReportSnapshot {
    CityIndustryReading reading;
    std::array<CityIndustryDepartment,6> departments{};
    CityIndustryWorkshops workshops;
    std::optional<int32_t> availableWorkers,unemploymentPercent;
    bool hasCity=false;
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
        if(c.accounting&&r.wages.has_value()&&r.employed.has_value()&&c.accounting->wagesPaid>=0&&c.month&&*c.month<=12){
            auto accounting=*c.accounting;
            originalCityRefreshWages(accounting,*r.employed,*c.month?13-int(*c.month):1);
            if(accounting.wageForecast>=0)r.forecast=accounting.wageForecast;
        }
    }
    return r;
}
inline CityIndustryReportSnapshot cityIndustryReportSnapshot(const OriginalCombinedState* city){
    CityIndustryReportSnapshot out;
    out.hasCity=city!=nullptr;
    out.reading=cityIndustryReading(city);
    struct GroupSpec {int category;const char* name;int secondary;};
    static constexpr std::array<GroupSpec,6> kSpecs{{
        {1,"工业与商业",2},
        {0,"农业与食品",-1},
        {8,"工程营建",-1},
        {3,"安全与水源",-1},
        {4,"政府与税收",-1},
        {7,"军事防务",-1}
    }};
    for(size_t i=0;i<kSpecs.size();++i){
        out.departments[i].category=kSpecs[i].category;
        out.departments[i].name=kSpecs[i].name;
    }
    if(!city)return out;
    if(city->buildingContext&&city->buildingContext->cityEmployment){
        const auto& e=*city->buildingContext->cityEmployment;
        if(e.available>=0)out.availableWorkers=e.available;
        if(e.unemploymentPercent>=0)out.unemploymentPercent=e.unemploymentPercent;
        for(size_t i=0;i<kSpecs.size();++i){
            const auto& row=e.rows[size_t(kSpecs[i].category)];
            auto& d=out.departments[i];
            d.priority=row.priority;
            d.allocated=row.allocated;
            d.demand=row.demand;
            if(kSpecs[i].secondary>=0){
                const auto& sec=e.rows[size_t(kSpecs[i].secondary)];
                d.allocated+=sec.allocated;
                d.demand+=sec.demand;
            }
            d.hasData=true;
        }
    }
    auto inList=[](uint16_t t,std::initializer_list<uint16_t> list){
        for(uint16_t v:list)if(v==t)return true;
        return false;
    };
    out.workshops.hasData=true;
    for(const auto& [slot,entry]:city->buildings){
        (void)slot;
        const auto& state=entry.state;
        const auto& inp=state.inputs;
        if(inp.alive!=1&&inp.alive!=3)continue;
        const uint16_t type=state.building.type;
        const bool isFarm=inList(type,{193,192,237,238,239,33,31});
        const bool isCraft=inList(type,{42,43,44,45,46,47,226});
        const bool isRaw=inList(type,{35,36,37,38,39,40,41,48,49});
        const bool isMill=type==53;
        const bool isWarehouse=inList(type,{54,56,58});
        const bool isGuild=inList(type,{52,233,235,236});
        if(!(isFarm||isCraft||isRaw||isMill||isWarehouse||isGuild))continue;
        if(isFarm)++out.workshops.farms;
        if(isRaw)++out.workshops.rawIndustry;
        if(isCraft)++out.workshops.craftWorkshops;
        if(isMill)++out.workshops.mills;
        if(isWarehouse)++out.workshops.warehouses;
        if(isGuild)++out.workshops.guilds;
        if(inp.alive==3)++out.workshops.paused;
        else ++out.workshops.active;
    }
    return out;
}
inline NSString* cityIndustryNumber(std::optional<int32_t> n){return n?[NSString stringWithFormat:@"%d",*n]:@"—";}
inline NSString* cityWageBand(const std::optional<int32_t>& wages){
    if(!wages)return @"—";
    const auto& levels=originalCityWages;
    const auto it=std::find(levels.begin(),levels.end(),*wages);
    if(it==levels.end())return cityIndustryNumber(wages);
    return @[@"无",@"非常低",@"低",@"普通",@"高",@"非常高"][size_t(it-levels.begin())];
}
inline NSArray<NSString*>* cityIndustryLines(const CityIndustryReading& r){
    NSMutableArray<NSString*>* lines=[NSMutableArray arrayWithArray:@[@"城市工资",cityIndustryNumber(r.wages),
        @"预计全年工资",cityIndustryNumber(r.forecast),@"已就业",cityIndustryNumber(r.employed),
        @"尚缺工人",cityIndustryNumber(r.shortage)]];
    if(!r.unemployed||*r.unemployed>0){[lines addObject:@"失业人数"];[lines addObject:cityIndustryNumber(r.unemployed)];}
    return lines;
}
}

@interface OriginalIndustryReportPanel : NSPanel
@end
@implementation OriginalIndustryReportPanel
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
        if([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]]){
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

@interface OriginalIndustryView : NSView {
    NSButton* _reportButton;
    NSPanel* _reportPanel;
    NSTextField* _reportSummary;
    NSTextField* _reportWorkshop;
    NSMutableArray<NSTextField*>* _deptNames;
    NSMutableArray<NSTextField*>* _deptPriorities;
    NSMutableArray<NSTextField*>* _deptStaffing;
    NSMutableArray<NSButton*>* _deptDownButtons;
    NSMutableArray<NSButton*>* _deptUpButtons;
    OriginalAdvisorChromeButton* _openAdvisorsButton;
    game_lab::CityIndustryReportSnapshot _snapshot;
}
@property(nonatomic,copy) NSArray<NSImage*>* tiles;
@property(nonatomic,readonly) NSArray<NSString*>* lines;
@property(nonatomic,readonly) NSButton* down;
@property(nonatomic,readonly) NSButton* up;
@property(nonatomic,readonly) NSButton* reportButton;
@property(nonatomic,readonly) NSPanel* reportPanel;
@property(nonatomic,copy) void (^onWageAdjust)(int direction);
@property(nonatomic,copy) void (^onAdjustPriority)(int category, int direction);
@property(nonatomic,copy) NSArray<NSDictionary*>* laborCategories;
@property(nonatomic,copy) void (^onOpenAdvisors)(void);
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city preview:(const game_lab::CityRatePreview&)preview;
- (IBAction)openIndustryReport:(id)sender;
@end
@implementation OriginalIndustryView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-industry";
    self.accessibilityElement=YES;self.accessibilityRole=NSAccessibilityGroupRole;
    self.toolTip=@"全年工资包含已发工资和余下月份的预计支出。就业人数在分配工人时更新。";
    self.accessibilityHelp=self.toolTip;
    _down=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(60,179,24,24)];
    _up=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(84,179,24,24)];
    _down.title=@"−";_up.title=@"+";
    _down.accessibilityLabel=@"降低工资";_up.accessibilityLabel=@"提高工资";
    _down.accessibilityIdentifier=@"original-industry-wage-down";_up.accessibilityIdentifier=@"original-industry-wage-up";
    _down.target=self;_up.target=self;_down.action=@selector(wageDown:);_up.action=@selector(wageUp:);
    // The wage forecast doubles as the report shortcut. The ministry
    // heading and keyboard shortcut keep opening the same report.
    _reportButton=[[NSButton alloc] initWithFrame:NSMakeRect(2,150,156,24)];
    _reportButton.bordered=NO;_reportButton.focusRingType=NSFocusRingTypeNone;
    _reportButton.accessibilityLabel=@"打开工业与劳工优先级报告";
    _reportButton.accessibilityIdentifier=@"original-industry-report";
    _reportButton.toolTip=@"查看六大部门劳工优先级与作坊生产概况";
    _reportButton.target=self;_reportButton.action=@selector(openIndustryReport:);
    [self addSubview:_down];[self addSubview:_up];[self addSubview:_reportButton];
    [self updateFrom:nullptr preview:game_lab::CityRatePreview{}];return self;
}
- (void)wageDown:(id)sender {(void)sender;if(self.onWageAdjust)self.onWageAdjust(-1);}
- (void)wageUp:(id)sender {(void)sender;if(self.onWageAdjust)self.onWageAdjust(1);}
- (void)setLaborCategories:(NSArray<NSDictionary*>*)laborCategories {
    _laborCategories=[laborCategories copy];
    if(_reportPanel)[self refreshReportPanel];
}
- (void)setOnAdjustPriority:(void (^)(int, int))onAdjustPriority {
    _onAdjustPriority=[onAdjustPriority copy];
    if(_reportPanel)[self refreshReportPanel];
}
- (void)setOnOpenAdvisors:(void (^)(void))onOpenAdvisors {
    _onOpenAdvisors=[onOpenAdvisors copy];
    if(_reportPanel)[self refreshReportPanel];
}
- (void)updateFrom:(const game_lab::OriginalCombinedState*)city preview:(const game_lab::CityRatePreview&)preview {
    _snapshot=game_lab::cityIndustryReportSnapshot(city);
    NSArray* lines=game_lab::cityIndustryLines(_snapshot.reading);
    if(![_lines isEqualToArray:lines]){
        _lines=lines;self.accessibilityLabel=[lines componentsJoinedByString:@" "];self.needsDisplay=YES;
        NSString* forecast=[NSString stringWithFormat:@"今年工资预计  %@  现金",_lines[3]];
        _reportButton.attributedTitle=[[NSAttributedString alloc] initWithString:forecast attributes:@{
            NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:NSColor.whiteColor}];
    }
    _down.enabled=preview.current&&*preview.current>=0&&preview.lower.has_value();
    _up.enabled=preview.current&&*preview.current>=0&&preview.higher.has_value();
    _down.toolTip=preview.title(-1);_up.toolTip=preview.title(1);
    if(_reportPanel&&_reportPanel.visible)[self refreshReportPanel];
}
- (void)ensureReportPanel {
    if(_reportPanel)return;
    const NSRect content=NSMakeRect(0,0,500,460);
    _reportPanel=[[OriginalIndustryReportPanel alloc] initWithContentRect:content
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO];
    _reportPanel.title=@"工业部 · 劳工优先级与生产报告";
    _reportPanel.releasedWhenClosed=NO;
    _reportPanel.hidesOnDeactivate=NO;
    _reportPanel.floatingPanel=YES;
    _reportPanel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _reportPanel.backgroundColor=OriginalAdvisorLacquerColor();
    _reportPanel.accessibilityIdentifier=@"original-industry-report-panel";
    OriginalAdvisorBackdropView* backdrop=[[OriginalAdvisorBackdropView alloc] initWithFrame:content];
    _reportPanel.contentView=backdrop;

    // Header title + rule
    NSTextField* heading=[NSTextField labelWithString:@"◆ 部门劳工优先级与生产概况"];
    heading.frame=NSMakeRect(18,content.size.height-38,content.size.width-36,22);
    heading.font=OriginalAdvisorFont(15.5,YES);
    heading.textColor=OriginalAdvisorBrightGoldColor();
    ImperialInstallCenteredCell(heading,0.0);
    [backdrop addSubview:heading];
    NSView* topRule=[[NSView alloc] initWithFrame:NSMakeRect(16,content.size.height-45,content.size.width-32,1)];
    topRule.wantsLayer=YES;
    topRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.55].CGColor;
    [backdrop addSubview:topRule];

    // Summary card (wages & workforce)
    NSView* summaryCard=OriginalAdvisorMakeCardWell(NSMakeRect(16,content.size.height-120,content.size.width-32,66),0.90);
    [backdrop addSubview:summaryCard];
    _reportSummary=[NSTextField wrappingLabelWithString:@""];
    _reportSummary.frame=NSMakeRect(14,8,NSWidth(summaryCard.bounds)-28,50);
    _reportSummary.font=OriginalAdvisorFont(12.5,NO);
    _reportSummary.textColor=OriginalAdvisorIvoryColor();
    ImperialInstallCenteredCell(_reportSummary,0.0);
    [summaryCard addSubview:_reportSummary];

    // Department column headers
    CGFloat y=content.size.height-144;
    NSTextField* colDept=[NSTextField labelWithString:@"部门"];
    colDept.frame=NSMakeRect(24,y,130,18);
    NSTextField* colStaff=[NSTextField labelWithString:@"在岗 / 需求"];
    colStaff.frame=NSMakeRect(164,y,100,18);
    colStaff.alignment=NSTextAlignmentRight;
    NSTextField* colPri=[NSTextField labelWithString:@"优先级"];
    colPri.frame=NSMakeRect(276,y,64,18);
    colPri.alignment=NSTextAlignmentCenter;
    NSTextField* colAdj=[NSTextField labelWithString:@"调整"];
    colAdj.frame=NSMakeRect(366,y,94,18);
    colAdj.alignment=NSTextAlignmentCenter;
    for(NSTextField* h in @[colDept,colStaff,colPri,colAdj]){
        h.font=OriginalAdvisorFont(11.5,YES);
        h.textColor=OriginalAdvisorGoldTextColor();
        ImperialInstallCenteredCell(h,0.0);
        [backdrop addSubview:h];
    }
    NSView* colRule=[[NSView alloc] initWithFrame:NSMakeRect(16,y-3,content.size.width-32,1)];
    colRule.wantsLayer=YES;
    colRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.30].CGColor;
    [backdrop addSubview:colRule];

    // 6 department rows
    _deptNames=[NSMutableArray array];
    _deptPriorities=[NSMutableArray array];
    _deptStaffing=[NSMutableArray array];
    _deptDownButtons=[NSMutableArray array];
    _deptUpButtons=[NSMutableArray array];
    y-=34;
    for(NSInteger i=0;i<6;++i){
        NSView* rowBg=[[NSView alloc] initWithFrame:NSMakeRect(16,y-2,content.size.width-32,28)];
        rowBg.wantsLayer=YES;
        rowBg.layer.backgroundColor=(i%2==0
            ?[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:0.92]
            :[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:0.52]).CGColor;
        rowBg.layer.cornerRadius=3.0;
        [backdrop addSubview:rowBg];

        NSTextField* name=[NSTextField labelWithString:@""];
        name.frame=NSMakeRect(26,y,134,24);
        name.font=OriginalAdvisorFont(12.5,YES);
        name.textColor=OriginalAdvisorIvoryColor();
        ImperialInstallCenteredCell(name,0.0);
        [backdrop addSubview:name];
        [_deptNames addObject:name];

        NSTextField* staff=[NSTextField labelWithString:@"—"];
        staff.frame=NSMakeRect(164,y,100,24);
        staff.alignment=NSTextAlignmentRight;
        staff.font=OriginalAdvisorDigitFont(12.5);
        staff.textColor=OriginalAdvisorDimGoldColor();
        ImperialInstallCenteredCell(staff,0.0);
        [backdrop addSubview:staff];
        [_deptStaffing addObject:staff];

        NSTextField* pri=[NSTextField labelWithString:@"—"];
        pri.frame=NSMakeRect(276,y,64,24);
        pri.alignment=NSTextAlignmentCenter;
        pri.font=OriginalAdvisorDigitFont(13.5);
        pri.textColor=OriginalAdvisorBrightGoldColor();
        ImperialInstallCenteredCell(pri,0.0);
        [backdrop addSubview:pri];
        [_deptPriorities addObject:pri];

        OriginalAdvisorChromeButton* downBtn=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(366,y,44,24)];
        downBtn.title=@"−";downBtn.tag=i;
        downBtn.target=self;downBtn.action=@selector(deptPriorityDown:);
        downBtn.accessibilityIdentifier=[NSString stringWithFormat:@"original-industry-priority-down-%ld",(long)i];
        [backdrop addSubview:downBtn];
        [_deptDownButtons addObject:downBtn];

        OriginalAdvisorChromeButton* upBtn=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(416,y,44,24)];
        upBtn.title=@"+";upBtn.tag=i;
        upBtn.target=self;upBtn.action=@selector(deptPriorityUp:);
        upBtn.accessibilityIdentifier=[NSString stringWithFormat:@"original-industry-priority-up-%ld",(long)i];
        [backdrop addSubview:upBtn];
        [_deptUpButtons addObject:upBtn];
        y-=31;
    }

    // Active workshop & resource status card
    NSView* workCard=OriginalAdvisorMakeCardWell(NSMakeRect(16,54,content.size.width-32,68),0.90);
    [backdrop addSubview:workCard];
    NSTextField* workTitle=[NSTextField labelWithString:@"活跃作坊与产业设施"];
    workTitle.frame=NSMakeRect(14,44,240,18);
    workTitle.font=OriginalAdvisorFont(11.5,YES);
    workTitle.textColor=OriginalAdvisorGoldTextColor();
    ImperialInstallCenteredCell(workTitle,0.0);
    [workCard addSubview:workTitle];
    _reportWorkshop=[NSTextField wrappingLabelWithString:@""];
    _reportWorkshop.frame=NSMakeRect(14,6,NSWidth(workCard.bounds)-28,36);
    _reportWorkshop.font=OriginalAdvisorFont(12.0,NO);
    _reportWorkshop.textColor=OriginalAdvisorIvoryColor();
    [workCard addSubview:_reportWorkshop];

    NSView* footRule=[[NSView alloc] initWithFrame:NSMakeRect(16,47,content.size.width-32,1)];
    footRule.wantsLayer=YES;
    footRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.28].CGColor;
    [backdrop addSubview:footRule];

    // Footer actions
    _openAdvisorsButton=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(16,12,184,28)];
    _openAdvisorsButton.title=@"打开大臣（全部 9 类）";
    _openAdvisorsButton.target=self;_openAdvisorsButton.action=@selector(openAdvisorsClicked:);
    _openAdvisorsButton.accessibilityIdentifier=@"original-industry-open-advisors";
    [backdrop addSubview:_openAdvisorsButton];

    ImperialChromeButton* closeBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(content.size.width-104,12,88,28)];
    closeBtn.title=@"关闭";
    closeBtn.chromeFontSize=13.0;
    closeBtn.prominent=YES;
    closeBtn.keyEquivalent=@"\e";
    closeBtn.target=self;closeBtn.action=@selector(closeReportPanel:);
    [backdrop addSubview:closeBtn];
}
- (void)closeReportPanel:(id)sender {
    (void)sender;
    [_reportPanel close];
}
- (int)departmentCategoryForRow:(NSInteger)row {
    if(row>=0&&NSUInteger(row)<_laborCategories.count){
        NSDictionary* entry=_laborCategories[NSUInteger(row)];
        NSNumber* cat=entry[@"category"];
        if(cat)return cat.intValue;
    }
    if(row>=0&&size_t(row)<_snapshot.departments.size())
        return _snapshot.departments[size_t(row)].category;
    return -1;
}
- (void)deptPriorityDown:(NSButton*)sender {
    const int cat=[self departmentCategoryForRow:sender.tag];
    if(cat>=0&&self.onAdjustPriority){self.onAdjustPriority(cat,-1);[self refreshReportPanel];}
}
- (void)deptPriorityUp:(NSButton*)sender {
    const int cat=[self departmentCategoryForRow:sender.tag];
    if(cat>=0&&self.onAdjustPriority){self.onAdjustPriority(cat,1);[self refreshReportPanel];}
}
- (void)openAdvisorsClicked:(id)sender {
    (void)sender;
    if(self.onOpenAdvisors)self.onOpenAdvisors();
}
- (void)refreshReportPanel {
    if(!_reportPanel)return;
    const auto& r=_snapshot.reading;
    NSString* avail=_snapshot.availableWorkers?[NSString stringWithFormat:@"%d",*_snapshot.availableWorkers]:@"—";
    NSString* uPct=_snapshot.unemploymentPercent?[NSString stringWithFormat:@"%d%%",*_snapshot.unemploymentPercent]:@"—";
    _reportSummary.stringValue=[NSString stringWithFormat:
        @"工资 %@ 金/人 · 预计全年工资 %@ 金\n可分配劳工 %@ · 已就业 %@ · 尚缺 %@ · 失业 %@（%@）",
        game_lab::cityIndustryNumber(r.wages),game_lab::cityIndustryNumber(r.forecast),
        avail,game_lab::cityIndustryNumber(r.employed),game_lab::cityIndustryNumber(r.shortage),
        game_lab::cityIndustryNumber(r.unemployed),uPct];

    const BOOL canAdjust=self.onAdjustPriority!=nil&&_snapshot.hasCity;
    for(NSUInteger i=0;i<6;++i){
        NSString* name=@"";
        NSString* priText=@"—";
        NSString* staffText=@"—";
        BOOL hasRow=NO;
        NSInteger priVal=-1;
        if(i<_laborCategories.count){
            NSDictionary* entry=_laborCategories[i];
            name=entry[@"name"]?:@"";
            if(entry[@"priority"]){priVal=[entry[@"priority"] integerValue];priText=[NSString stringWithFormat:@"%ld",(long)priVal];hasRow=YES;}
            if(entry[@"detail"])staffText=entry[@"detail"];
            else {
                NSNumber* allocated=entry[@"allocated"];
                NSNumber* demand=entry[@"demand"];
                if([allocated isKindOfClass:[NSNumber class]]&&[demand isKindOfClass:[NSNumber class]])
                    staffText=[NSString stringWithFormat:@"%@ / %@",allocated,demand];
            }
        }else{
            const auto& d=_snapshot.departments[i];
            name=[NSString stringWithUTF8String:d.name];
            if(d.hasData){
                priVal=d.priority;
                priText=[NSString stringWithFormat:@"%d",d.priority];
                staffText=[NSString stringWithFormat:@"%d / %d",d.allocated,d.demand];
                hasRow=YES;
            }
        }
        _deptNames[i].stringValue=name;
        _deptPriorities[i].stringValue=priText;
        _deptStaffing[i].stringValue=staffText;
        NSButton* downBtn=_deptDownButtons[i];
        NSButton* upBtn=_deptUpButtons[i];
        downBtn.enabled=canAdjust&&hasRow&&priVal>0;
        upBtn.enabled=canAdjust&&hasRow&&priVal<5;
        NSString* tip=canAdjust?@"调整该部门劳工优先级（0–5）":@"请在大臣面板的“劳工与优先级”页调整优先级";
        downBtn.toolTip=tip;upBtn.toolTip=tip;
        downBtn.accessibilityLabel=[NSString stringWithFormat:@"降低%@优先级",name];
        upBtn.accessibilityLabel=[NSString stringWithFormat:@"提高%@优先级",name];
    }

    const auto& w=_snapshot.workshops;
    if(w.hasData){
        _reportWorkshop.stringValue=[NSString stringWithFormat:
            @"原料采集/工业 %d · 工艺作坊 %d · 农舍/渔猎 %d\n磨坊 %d · 仓库/贸易站 %d · 行会/劳工营 %d · 运行 %d / 暂停 %d",
            w.rawIndustry,w.craftWorkshops,w.farms,w.mills,w.warehouses,w.guilds,w.active,w.paused];
    }else{
        _reportWorkshop.stringValue=@"尚无城市建筑数据。";
    }
    _openAdvisorsButton.hidden=(self.onOpenAdvisors==nil);
}
- (IBAction)openIndustryReport:(id)sender {
    (void)sender;
    [self ensureReportPanel];
    [self refreshReportPanel];
    [_reportPanel center];
    [_reportPanel makeKeyAndOrderFront:nil];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;game_lab::drawCityMinistryWell(self.tiles,15);
    const CGFloat h=NSHeight(self.bounds);
    [[NSColor colorWithSRGBRed:.63 green:.43 blue:.24 alpha:1] setFill];
    NSRectFill(NSMakeRect(0,h-128,160,2));
    auto line=[&](NSString* text,CGFloat x,CGFloat y){
        NSDictionary* attrs=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:NSColor.whiteColor};
        const NSSize size=[text sizeWithAttributes:attrs];
        [text drawAtPoint:NSMakePoint(floor(x-size.width/2),floor(h-y-size.height/2)) withAttributes:attrs];
    };
    line(@"工资",81,11);
    line(game_lab::cityWageBand(_snapshot.reading.wages),81,28);
    line([NSString stringWithFormat:@"目前共有工人： %@",_lines[5]],85,138);
    line([NSString stringWithFormat:@"%@  需要的工人",_lines[7]],76,188);
    if(_lines.count>=10)line([NSString stringWithFormat:@"%@  失业工人",_lines[9]],76,216);
}
@end
