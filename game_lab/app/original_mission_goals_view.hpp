// SPDX-License-Identifier: MIT
// Player presentation only. Never evaluate a goal or start a simulation here.
#pragma once
#import <AppKit/AppKit.h>
#include "../original_building_update.hpp"
#include "original_advisors_panel.hpp"
#include "original_build_palette.hpp"

namespace game_lab {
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
            return i&&i<goods.size()?goods[i]+"最高年产量":(i==15?"铁最高年产量":"指定物资最高年产量");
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
@property(nonatomic,readonly) ImperialChromeButton* backButton;
@property(nonatomic,readonly) NSString* report;
- (void)showTitle:(NSString*)title goals:(const std::vector<game_lab::OriginalScenarioGoal>*)goals
    names:(const game_lab::MissionGoalNames&)names preview:(BOOL)preview;
@end

@implementation OriginalMissionGoalsView {
    OriginalAdvisorBackdropView* _frameView;
    NSScrollView* _scroll;
    NSArray<NSString*>* _rowNames;
}
- (BOOL)acceptsFirstResponder {return YES;}
- (void)cancelOperation:(id)sender { (void)sender;[_backButton performClick:nil]; }
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelOperation:nil];return;}
    // Swallow city hotkeys until the player leaves the report.
}
- (void)drawRect:(NSRect)dirty {
    [[NSColor colorWithWhite:0.03 alpha:0.44] setFill];NSRectFillUsingOperation(dirty,NSCompositingOperationSourceOver);
}
- (instancetype)initWithFrame:(NSRect)frame {
    if((self=[super initWithFrame:frame])){
        self.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        self.accessibilityIdentifier=@"original-mission-goals";
        _backButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(404,21,110,32)];
        _backButton.title=@"返回城市";_backButton.chromeFontSize=14;
        _backButton.accessibilityIdentifier=@"original-mission-goals-close";
    }
    return self;
}
- (void)showTitle:(NSString*)title goals:(const std::vector<game_lab::OriginalScenarioGoal>*)goals
    names:(const game_lab::MissionGoalNames&)names preview:(BOOL)preview {
    const size_t count=goals?goals->size():0;
    NSString* empty=!goals?@"暂时无法读取本城的任务目标。":@"本关没有指定目标，可自由建设。";
    NSString* note=preview?@"开始本关后显示进度":@"进度按月更新，胜利以任务结算为准";
    NSMutableString* report=[NSMutableString stringWithFormat:@"%@\n%@",title,count?note:empty];
    NSMutableArray<NSString*>* labels=[NSMutableArray array];
    for(size_t i=0;i<count;++i){
        const auto& g=goals->at(i);
        NSString* name=[NSString stringWithUTF8String:names.label(g).c_str()];
        [labels addObject:name];
        [report appendFormat:@"\n%@  %@ / %d",name,preview?@"—":@(g.current).stringValue,g.target];
    }
    if([_report isEqualToString:report])return;
    const BOOL keepPosition=_scroll&&[_rowNames isEqualToArray:labels]&&self.window!=nil;
    const CGFloat priorY=keepPosition?NSMinY(_scroll.documentVisibleRect):0;
    _rowNames=[labels copy];_scroll=nil;
    _report=[report copy];
    [_frameView removeFromSuperview];
    const CGFloat rowHeight=55,visibleRows=std::clamp<size_t>(count,1,6),height=156+visibleRows*rowHeight;
    const CGFloat w=542;
    _frameView=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(
        floor(NSMidX(self.bounds)-w/2),floor(NSMidY(self.bounds)-height/2),w,height)];
    _frameView.autoresizingMask=NSViewMinXMargin|NSViewMaxXMargin|NSViewMinYMargin|NSViewMaxYMargin;
    [self addSubview:_frameView];[_frameView addSubview:_backButton];
    auto text=[](NSView* parent,NSString* value,NSRect rect,NSFont* font,NSColor* color,NSTextAlignment alignment){
        NSTextField* label=[NSTextField labelWithString:value];
        label.font=font;label.textColor=color;label.alignment=alignment;
        label.lineBreakMode=NSLineBreakByTruncatingTail;label.frame=rect;[parent addSubview:label];
    };
    auto rule=[](NSView* parent,NSRect rect,NSColor* color){
        NSBox* line=[[NSBox alloc] initWithFrame:rect];line.boxType=NSBoxCustom;line.borderWidth=0;
        line.fillColor=color;[parent addSubview:line];
    };
    text(_frameView,@"任务目标",NSMakeRect(26,height-53,122,32),OriginalAdvisorFont(21,YES),OriginalAdvisorBrightGoldColor(),NSTextAlignmentLeft);
    text(_frameView,title,NSMakeRect(156,height-49,358,24),OriginalAdvisorFont(15,NO),OriginalAdvisorIvoryColor(),NSTextAlignmentRight);
    rule(_frameView,NSMakeRect(28,height-62,486,1),[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.58]);
    if(!count){
        text(_frameView,empty,NSMakeRect(28,98,486,25),OriginalAdvisorFont(16,NO),OriginalAdvisorIvoryColor(),NSTextAlignmentCenter);
        return;
    }
    text(_frameView,note,NSMakeRect(26,25,361,22),OriginalAdvisorFont(13,NO),OriginalAdvisorDimGoldColor(),NSTextAlignmentLeft);
    text(_frameView,@"要求",NSMakeRect(26,height-93,240,21),OriginalAdvisorFont(13,NO),OriginalAdvisorGoldTextColor(),NSTextAlignmentLeft);
    for(int i=0;i<2;++i)
        text(_frameView,i?@"目标":@"当前",NSMakeRect(270+i*122,height-93,122,21),OriginalAdvisorFont(13,NO),OriginalAdvisorGoldTextColor(),NSTextAlignmentRight);
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,62,510,rowHeight*visibleRows)];
    _scroll=scroll;scroll.drawsBackground=NO;scroll.hasVerticalScroller=count>visibleRows;
    NSView* rows=[[NSView alloc] initWithFrame:NSMakeRect(0,0,492,rowHeight*count)];
    scroll.documentView=rows;[_frameView addSubview:scroll];
    for(size_t i=0;i<count;++i){
        const auto& g=goals->at(i);
        const CGFloat y=(count-i-1)*rowHeight;
        text(rows,labels[i],NSMakeRect(2,y+21,242,25),OriginalAdvisorFont(16,YES),OriginalAdvisorIvoryColor(),NSTextAlignmentLeft);
        text(rows,preview?@"—":@(g.current).stringValue,NSMakeRect(246,y+21,122,25),OriginalAdvisorDigitFont(17),OriginalAdvisorBrightGoldColor(),NSTextAlignmentRight);
        text(rows,@(g.target).stringValue,NSMakeRect(368,y+21,122,25),OriginalAdvisorDigitFont(17),OriginalAdvisorIvoryColor(),NSTextAlignmentRight);
        rule(rows,NSMakeRect(4,y+11,486,3),[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.22]);
        if(!preview&&g.target>0&&g.current>0)
            rule(rows,NSMakeRect(4,y+11,486*std::min(1.0,double(g.current)/g.target),3),OriginalAdvisorGoldColor());
    }
    [rows scrollPoint:NSMakePoint(0,keepPosition?priorY:NSHeight(rows.bounds)-NSHeight(scroll.bounds))];
}
@end
