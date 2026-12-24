// SPDX-License-Identifier: MIT
// Player presentation only. Never evaluate a goal or start a simulation here.
#pragma once
#import <AppKit/AppKit.h>
#include "../original_building_update.hpp"
#include "original_advisors_panel.hpp"
#include "original_build_palette.hpp"
#include "original_campaign_story.hpp"

namespace game_lab {
// Production is stored in hundredths of a load. Keep partial loads
// distinct from a completed goal, including in the text report.
inline std::string missionGoalValue(OriginalScenarioGoal::Kind kind,int32_t value){
    if(kind!=OriginalScenarioGoal::Kind::YearlyProduction)return std::to_string(value);
    const auto units=value<0?-int64_t(value):int64_t(value);
    std::string result=(value<0?"-":"")+std::to_string(units/100);
    if(units%100){
        result+=".";
        result+=std::to_string(units/10%10);
        if(units%10)result+=std::to_string(units%10);
    }
    return result;
}
// Read names from the user's Chinese text tables, not advisor resource IDs.
// Check both ends of the relevant ranges before trusting offsets. Unknown
// editions fall back to descriptive labels, never raw selectors or table text.
struct MissionGoalNames {
    std::vector<std::string> buildings,goods,heroes;
    std::vector<std::string> templates,heroMoods;
    explicit MissionGoalNames(const std::vector<std::string>& lines) {
        if(lines.size()>5500&&lines[5485].find("[house_level]")!=std::string::npos&&
           lines[5496].find("[amount]")!=std::string::npos)
            templates.assign(lines.begin()+5481,lines.begin()+5501);
        if(lines.size()>1091&&lines[1000]=="平民住宅"&&lines[1081]=="大运河"&&lines[1091]=="大宝塔")
            buildings.assign(lines.begin()+998,lines.begin()+1092);
        if(lines.size()>906&&lines[875]=="豆腐"&&lines[889]=="铁"&&lines[906]=="动物")
            goods.assign(lines.begin()+874,lines.begin()+907);
        if(lines.size()>5209&&lines[5202]=="愤怒"&&lines[5206]=="欣喜"&&lines[5209]=="得意")
            heroMoods.assign(lines.begin()+5202,lines.begin()+5210);
        if(lines.size()>5201&&lines[5190]=="女娲"&&lines[5191]=="神农"&&lines[5201]=="孟子")
            heroes.assign(lines.begin()+5190,lines.begin()+5202);
    }
    // Use the same localized objectives as the campaign briefing, while
    // keeping the numeric current/target report for VoiceOver and diagnostics.
    NSString* goalText(const OriginalScenarioGoal& goal,bool progress) const {
        using Kind=OriginalScenarioGoal::Kind;
        const auto i=size_t(goal.selector);
        NSString* value=@(missionGoalValue(goal.kind,progress?goal.current:goal.target).c_str());
        NSString* subject=nil;
        size_t line=0;
        if(goal.kind==Kind::Housing&&i>=2&&i<=17&&i<buildings.size()){
            line=progress?5499:5485;subject=@(buildings[i].c_str());
        }else if(goal.kind==Kind::TradingPartners)line=progress?5500:5486;
        else if(goal.kind==Kind::YearlyProduction&&i&&i<goods.size()){
            line=progress?5496:5481;subject=@(goods[i].c_str());
        }
        if(line&&!templates.empty()){
            NSString* format=@(templates[line-5481].c_str());
            if([format containsString:@"[amount]"]){
                NSString* result=[format stringByReplacingOccurrencesOfString:@"[amount]" withString:value];
                if(subject)result=[result stringByReplacingOccurrencesOfString:goal.kind==Kind::Housing?@"[house_level]":@"[item]"
                                                            withString:subject];
                if(![result containsString:@"["])return result;
            }
        }
        return progress?value:[NSString stringWithFormat:@"%@  %@",@(label(goal).c_str()),value];
    }
    std::string commodity(unsigned resource) const {
        if(resource&&resource<goods.size()&&!goods[resource].empty())return goods[resource];
        return "物资 "+std::to_string(resource);
    }
    std::string label(const OriginalScenarioGoal& goal) const {
        using G=OriginalScenarioGoal;
        if(goal.kind==G::Homage)return "英雄驻城累计月数";
        if(goal.kind==G::AlliedCities)return "结盟城市";
        if(goal.kind==G::Conquer)return "附属城市";
        if(goal.kind==G::Menagerie)return "宫苑珍兽种类";
        const size_t i=size_t(goal.selector);
        switch(goal.kind){
        case G::Kind::Housing:
            return i>=2&&i<=17&&i<buildings.size()?"住宅人口 · "+buildings[i]+"及以上":"符合要求的住宅人口";
        case G::Kind::Monument:
            if(i>=253&&i<=268)return "修筑长城";
            if(originalBuildingMonument(goal.selector)&&i<buildings.size())return "建成"+buildings[i];
            return i==83?"建成大运河":"建成指定纪念建筑";
        case G::Kind::YearlyProduction:
            return (i&&i<goods.size()?goods[i]:(i==15?"铁":"指定物资"))+"最高年产量（担）";
        case G::Kind::TradingPartners:return "贸易伙伴";
        case G::Kind::YearlyProfit:return "最高年度利润";
        case G::Kind::Population:return "城市人口";
        case G::Kind::Treasury:return "国库余额";
        }
        return "其他目标";
    }
};
} // namespace game_lab

@interface OriginalGoalsReturnButton : ImperialChromeButton
@end
@implementation OriginalGoalsReturnButton
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    NSDictionary* attrs=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:
        _hovered||_pressed?panelGold():NSColor.whiteColor};
    const auto size=[self.title sizeWithAttributes:attrs];
    [self.title drawAtPoint:NSMakePoint(floor((NSWidth(self.bounds)-size.width)/2),
                                        floor((NSHeight(self.bounds)-size.height)/2)) withAttributes:attrs];
}
@end

// Keep the popup in the game window, including full screen. The backdrop
// intercepts map clicks while the rows display live monthly counters.
@interface OriginalMissionGoalsView : NSView
@property(nonatomic,strong) CityPanelArt* art;
@property(nonatomic,readonly) ImperialChromeButton* backButton;
@property(nonatomic,readonly) NSString* report;
@property(nonatomic,copy) NSString* campaignName;
@property(nonatomic,copy) NSString* cityName;
- (void)showTitle:(NSString*)title goals:(const std::vector<game_lab::OriginalScenarioGoal>*)goals
    names:(const game_lab::MissionGoalNames&)names preview:(BOOL)preview briefing:(NSString*)briefing;
@end

@implementation OriginalMissionGoalsView {
    OriginalAdvisorBackdropView* _frameView;
    NSScrollView* _scroll;
    CampaignStoryView* _briefing;
    NSArray<NSString*>* _rowNames;
    NSString* _subtitle;
}
- (BOOL)acceptsFirstResponder {return YES;}
- (void)cancelOperation:(id)sender { (void)sender;[_backButton performClick:nil]; }
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelOperation:nil];return;}
    // Swallow city hotkeys until the player leaves the report.
}
- (void)rightMouseDown:(NSEvent*)event {
    (void)event;
    [_backButton performClick:nil];
}
- (void)mouseDown:(NSEvent*)event {
    const NSPoint pt=[self convertPoint:event.locationInWindow fromView:nil];
    if(!_frameView||!NSPointInRect(pt,_frameView.frame)){
        [_backButton performClick:nil];
    }
    // Absorb clicks inside _frameView so nothing leaks through to the map.
}
- (instancetype)initWithFrame:(NSRect)frame {
    if((self=[super initWithFrame:frame])){
        self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        self.accessibilityIdentifier=@"original-mission-goals";
        _backButton=[[OriginalGoalsReturnButton alloc] initWithFrame:NSMakeRect(228,10,126,24)];
        _backButton.title=@"右击继续";_backButton.accessibilityLabel=@"返回城市";
        _backButton.toolTip=@"点击、右击或按 Esc 返回城市";
        _backButton.keyEquivalent=@"\r";
        _backButton.accessibilityIdentifier=@"original-mission-goals-close";
    }
    return self;
}
- (void)setArt:(CityPanelArt*)art {
    _art=art;
    _frameView.art=art;
    [_frameView setNeedsDisplay:YES];
}
- (void)showTitle:(NSString*)title goals:(const std::vector<game_lab::OriginalScenarioGoal>*)goals
    names:(const game_lab::MissionGoalNames&)names preview:(BOOL)preview briefing:(NSString*)briefing {
    const size_t count=goals?goals->size():0;
    NSString* empty=!goals?@"暂时无法读取本城的任务目标。":@"本关没有指定目标，可自由建设。";
    NSString* note=preview?@"开始本关后显示进度":@"进度按月更新，胜利以任务结算为准";
    NSMutableString* report=[NSMutableString stringWithFormat:@"%@\n%@",title,count?note:empty];
    NSMutableArray<NSString*>* labels=[NSMutableArray array];
    for(size_t i=0;i<count;++i){
        const auto& g=goals->at(i);
        NSString* name=[NSString stringWithUTF8String:names.label(g).c_str()];
        [labels addObject:name];
        [report appendFormat:@"\n%@  %@ / %s",name,preview?@"—":@(missionGoalValue(g.kind,g.current).c_str()),
             missionGoalValue(g.kind,g.target).c_str()];
    }
    if(briefing.length&&count)[report appendFormat:@"\n%@",briefing];
    NSString* subtitle=[NSString stringWithFormat:@"%@\n%@",_campaignName?:@"",_cityName?:@""];
    if([_report isEqualToString:report]&&[_subtitle isEqualToString:subtitle])return;
    _subtitle=subtitle;self.accessibilityLabel=report;
    const BOOL keepPosition=_scroll&&[_rowNames isEqualToArray:labels]&&self.window!=nil;
    const CGFloat priorY=keepPosition?NSMinY(_scroll.documentVisibleRect):0;
    const CGFloat storyY=keepPosition&&_briefing?NSMinY(_briefing.documentVisibleRect):0;
    _rowNames=[labels copy];_scroll=nil;_briefing=nil;
    _report=[report copy];
    [_frameView removeFromSuperview];
    // DATA1024 Xia IV: (116,144), 592 x 528. HYPOTHESIS(xia-dialog-position):
    // keep the same offset from the map centre when the player resizes.
    const CGFloat w=592,height=528,rowHeight=20;
    const CGFloat x=MAX(0.,floor(NSMidX(self.bounds)-100-w/2));
    const CGFloat y=MAX(0.,floor(NSMidY(self.bounds)-24-height/2));
    _frameView=panelField(self,self.art,NSMakeRect(x,y,w,height),NO);
    _frameView.accessibilityIdentifier=@"original-goals-frame";
    _frameView.autoresizingMask=NSViewMinXMargin|NSViewMaxXMargin|NSViewMinYMargin|NSViewMaxYMargin;
    [_frameView addSubview:_backButton];
    auto rect=[&](CGFloat left,CGFloat top,CGFloat width,CGFloat h){return panelRect(_frameView,left,top,width,h);};
    panelLabel(_frameView,title,rect(16,10,532,26),panelGold(),16);
    panelLabel(_frameView,_campaignName?:@"任务目标",rect(14,37,340,20),NSColor.whiteColor,12,NSTextAlignmentLeft);
    panelLabel(_frameView,_cityName?:@"",rect(366,37,206,20),NSColor.whiteColor,12,NSTextAlignmentRight);
    auto* rule=[[NSBox alloc] initWithFrame:rect(16,54,560,2)];rule.boxType=NSBoxSeparator;[_frameView addSubview:rule];
    if(!count){
        panelLabel(_frameView,empty,rect(24,242,w-48,30),panelGold(),14);
        return;
    }
    panelLabel(_frameView,@"目标",rect(46,59,310,17),NSColor.whiteColor,12,NSTextAlignmentLeft);
    panelLabel(_frameView,preview?note:@"目标状态",rect(366,59,178,17),NSColor.whiteColor,12,NSTextAlignmentRight);
    const CGFloat listHeight=briefing.length?80:368;
    auto* well=panelField(_frameView,self.art,rect(16,76,560,listHeight));
    if(briefing.length){
        auto* story=panelField(_frameView,self.art,rect(16,184,560,224));
        _briefing=[[CampaignStoryView alloc] initWithFrame:panelRect(story,8,4,492,212)];
        _briefing.accessibilityIdentifier=@"original-goal-briefing";
        [story addSubview:_briefing];
        [_briefing display:briefing ink:panelGold() picture:nil help:nil];
        [_briefing.documentView scrollPoint:NSMakePoint(0,storyY)];
    }
    _scroll=[[NSScrollView alloc] initWithFrame:panelRect(well,4,8,552,listHeight-16)];
    _scroll.drawsBackground=NO;_scroll.borderType=NSNoBorder;
    _scroll.hasVerticalScroller=count*rowHeight>NSHeight(_scroll.bounds);
    _scroll.autohidesScrollers=YES;_scroll.scrollerStyle=NSScrollerStyleOverlay;
    _scroll.verticalLineScroll=rowHeight;
    auto* rows=[[CampaignDocument alloc] initWithFrame:NSMakeRect(0,0,552,MAX(rowHeight*count,NSHeight(_scroll.bounds)))];
    _scroll.documentView=rows;[well addSubview:_scroll];
    for(size_t i=0;i<count;++i){
        const auto& g=goals->at(i);
        const CGFloat top=i*rowHeight;
        const BOOL met=!preview&&g.target>0&&g.current>=g.target;
        auto* check=panelField(rows,self.art,NSMakeRect(7,top+3,16,16));
        check.wantsLayer=YES;check.layer.borderWidth=1;
        check.layer.borderColor=[panelGold() colorWithAlphaComponent:.38].CGColor;
        if(met)panelLabel(check,@"✓",NSMakeRect(-2,-1,20,20),panelGold(),14);
        auto* label=panelLabel(rows,names.goalText(g,false),NSMakeRect(25,top+1,323,18),panelGold(),12,NSTextAlignmentLeft);
        label.toolTip=label.stringValue;
        auto* status=panelLabel(rows,preview?@"—":names.goalText(g,true),
            NSMakeRect(348,top+1,190,18),panelGold(),12,NSTextAlignmentRight);
        status.toolTip=[NSString stringWithFormat:@"%@  %@ / %s",labels[i],preview?@"—":@(missionGoalValue(g.kind,g.current).c_str()),
             missionGoalValue(g.kind,g.target).c_str()];
        status.accessibilityLabel=status.toolTip;
    }
    [rows scrollPoint:NSMakePoint(0,priorY)];
}
@end
