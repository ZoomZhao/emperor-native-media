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
    explicit MissionGoalNames(const std::vector<std::string>& lines) {
        if(lines.size()>1091&&lines[1000]=="平民住宅"&&lines[1081]=="大运河"&&lines[1091]=="大宝塔")
            buildings.assign(lines.begin()+998,lines.begin()+1092);
        if(lines.size()>906&&lines[875]=="豆腐"&&lines[889]=="铁"&&lines[906]=="动物")
            goods.assign(lines.begin()+874,lines.begin()+907);
        if(lines.size()>5201&&lines[5190]=="女娲"&&lines[5191]=="神农"&&lines[5201]=="孟子")
            heroes.assign(lines.begin()+5190,lines.begin()+5202);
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

// Keep the popup in the game window, including full screen. The backdrop
// intercepts map clicks while the rows display live monthly counters.
@interface OriginalMissionGoalsView : NSView
@property(nonatomic,strong) CityPanelArt* art;
@property(nonatomic,readonly) ImperialChromeButton* backButton;
@property(nonatomic,readonly) NSString* report;
- (void)showTitle:(NSString*)title goals:(const std::vector<game_lab::OriginalScenarioGoal>*)goals
    names:(const game_lab::MissionGoalNames&)names preview:(BOOL)preview briefing:(NSString*)briefing;
@end

@implementation OriginalMissionGoalsView {
    OriginalAdvisorBackdropView* _frameView;
    NSScrollView* _scroll;
    CampaignStoryView* _briefing;
    NSArray<NSString*>* _rowNames;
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
- (void)drawRect:(NSRect)dirty {
    [[NSColor colorWithCalibratedRed:0.025 green:0.016 blue:0.008 alpha:0.56] setFill];
    NSRectFillUsingOperation(dirty,NSCompositingOperationSourceOver);
}
- (instancetype)initWithFrame:(NSRect)frame {
    if((self=[super initWithFrame:frame])){
        self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        self.accessibilityIdentifier=@"original-mission-goals";
        _backButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(420,16,116,32)];
        _backButton.title=@"返回城市";_backButton.chromeFontSize=14;
        _backButton.prominent=YES;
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
    if([_report isEqualToString:report])return;
    const BOOL keepPosition=_scroll&&[_rowNames isEqualToArray:labels]&&self.window!=nil;
    const CGFloat priorY=keepPosition?NSMinY(_scroll.documentVisibleRect):0;
    const CGFloat storyY=keepPosition&&_briefing?NSMinY(_briefing.documentVisibleRect):0;
    _rowNames=[labels copy];_scroll=nil;_briefing=nil;
    _report=[report copy];
    [_frameView removeFromSuperview];
    const CGFloat rowHeight=58,visibleRows=std::clamp<size_t>(count,1,briefing.length?3:6);
    const CGFloat storyHeight=briefing.length&&count?226:0;
    const CGFloat height=164+visibleRows*rowHeight+storyHeight;
    const CGFloat w=560;
    _frameView=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(
        floor(NSMidX(self.bounds)-w/2),floor(NSMidY(self.bounds)-height/2),w,height)];
    _frameView.art=self.art;
    _frameView.autoresizingMask=NSViewMinXMargin|NSViewMaxXMargin|NSViewMinYMargin|NSViewMaxYMargin;
    [self addSubview:_frameView];[_frameView addSubview:_backButton];
    auto text=[](NSView* parent,NSString* value,NSRect rect,NSFont* font,NSColor* color,NSTextAlignment alignment){
        NSTextField* label=[NSTextField labelWithString:value];
        label.font=font;label.textColor=color;label.alignment=alignment;
        label.lineBreakMode=NSLineBreakByTruncatingTail;label.frame=rect;
        ImperialInstallCenteredCell(label,0.0);
        [parent addSubview:label];
    };
    auto rule=[](NSView* parent,NSRect rect,NSColor* color){
        NSBox* line=[[NSBox alloc] initWithFrame:rect];line.boxType=NSBoxCustom;line.borderWidth=0;
        line.fillColor=color;[parent addSubview:line];
    };
    text(_frameView,@"任务目标",NSMakeRect(24,height-50,130,30),OriginalAdvisorFont(21,YES),OriginalAdvisorBrightGoldColor(),NSTextAlignmentLeft);
    text(_frameView,title,NSMakeRect(160,height-47,w-184,24),OriginalAdvisorFont(14.5,YES),OriginalAdvisorGoldTextColor(),NSTextAlignmentRight);
    rule(_frameView,NSMakeRect(24,height-58,w-48,1),[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.58]);
    rule(_frameView,NSMakeRect(24,56,w-48,1),[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.32]);
    if(!count){
        NSView* emptyCard=OriginalAdvisorMakeCardWell(NSMakeRect(24,72,w-48,height-146),0.72);
        [_frameView addSubview:emptyCard];
        text(_frameView,empty,NSMakeRect(36,std::round((72+height-74)*0.5)-14,w-72,28),OriginalAdvisorFont(15.5,NO),OriginalAdvisorIvoryColor(),NSTextAlignmentCenter);
        return;
    }
    text(_frameView,note,NSMakeRect(24,18,384,28),OriginalAdvisorFont(12.5,NO),OriginalAdvisorDimGoldColor(),NSTextAlignmentLeft);
    text(_frameView,@"胜利条件",NSMakeRect(36,height-88,240,20),OriginalAdvisorFont(12.0,YES),OriginalAdvisorGoldTextColor(),NSTextAlignmentLeft);
    text(_frameView,@"当前进度",NSMakeRect(288,height-88,116,20),OriginalAdvisorFont(12.0,YES),OriginalAdvisorGoldTextColor(),NSTextAlignmentRight);
    text(_frameView,@"目标要求",NSMakeRect(406,height-88,116,20),OriginalAdvisorFont(12.0,YES),OriginalAdvisorGoldTextColor(),NSTextAlignmentRight);
    if(storyHeight){
        NSView* well=OriginalAdvisorMakeCardWell(NSMakeRect(24,66,w-48,storyHeight-8),.72);
        [_frameView addSubview:well];
        _briefing=[[CampaignStoryView alloc] initWithFrame:NSInsetRect(well.bounds,10,8)];
        _briefing.accessibilityIdentifier=@"original-goal-briefing";
        [well addSubview:_briefing];
        [_briefing display:briefing ink:OriginalAdvisorIvoryColor() picture:nil help:nil];
        [_briefing.documentView scrollPoint:NSMakePoint(0,storyY)];
    }
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,66+storyHeight,w-48,rowHeight*visibleRows)];
    _scroll=scroll;
    scroll.drawsBackground=NO;
    scroll.borderType=NSNoBorder;
    scroll.hasVerticalScroller=count>visibleRows;
    scroll.autohidesScrollers=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
    const CGFloat docW=NSWidth(scroll.bounds);
    NSView* rows=[[NSView alloc] initWithFrame:NSMakeRect(0,0,docW,rowHeight*count)];
    scroll.documentView=rows;[_frameView addSubview:scroll];
    for(size_t i=0;i<count;++i){
        const auto& g=goals->at(i);
        const CGFloat y=(count-i-1)*rowHeight;
        const BOOL met=!preview&&g.target>0&&g.current>=g.target;
        NSView* card=[[NSView alloc] initWithFrame:NSMakeRect(0,y+4,docW,rowHeight-8)];
        card.wantsLayer=YES;
        card.layer.cornerRadius=4.0;
        card.layer.backgroundColor=(met
            ?[NSColor colorWithCalibratedRed:0.16 green:0.13 blue:0.055 alpha:0.88]
            :[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:0.86]).CGColor;
        card.layer.borderWidth=1.0;
        card.layer.borderColor=(met
            ?[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:0.62]
            :[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.28]).CGColor;
        [rows addSubview:card];

        NSString* rowTitle=met?[@"✓ " stringByAppendingString:labels[i]]:labels[i];
        text(rows,rowTitle,NSMakeRect(12,y+22,256,24),OriginalAdvisorFont(15.0,YES),
             met?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor(),NSTextAlignmentLeft);
        text(rows,preview?@"—":@(missionGoalValue(g.kind,g.current).c_str()),NSMakeRect(268,y+22,112,24),
             OriginalAdvisorDigitFont(16.5),
             met?[NSColor colorWithCalibratedRed:0.58 green:0.92 blue:0.62 alpha:1.0]:OriginalAdvisorBrightGoldColor(),
             NSTextAlignmentRight);
        text(rows,@(missionGoalValue(g.kind,g.target).c_str()),NSMakeRect(386,y+22,112,24),
             OriginalAdvisorDigitFont(16.5),OriginalAdvisorIvoryColor(),NSTextAlignmentRight);

        const CGFloat barW=docW-24.0;
        NSView* track=[[NSView alloc] initWithFrame:NSMakeRect(12,y+11,barW,4)];
        track.wantsLayer=YES;track.layer.cornerRadius=2.0;
        track.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.20].CGColor;
        [rows addSubview:track];
        if(!preview&&g.target>0&&g.current>0){
            NSView* fill=[[NSView alloc] initWithFrame:NSMakeRect(12,y+11,MAX(4.0,barW*std::min(1.0,double(g.current)/g.target)),4)];
            fill.wantsLayer=YES;fill.layer.cornerRadius=2.0;
            fill.layer.backgroundColor=(met
                ?[NSColor colorWithCalibratedRed:0.58 green:0.90 blue:0.60 alpha:0.95]
                :OriginalAdvisorBrightGoldColor()).CGColor;
            [rows addSubview:fill];
        }
    }
    [rows scrollPoint:NSMakePoint(0,keepPosition?priorY:NSHeight(rows.bounds)-NSHeight(scroll.bounds))];
}
@end
