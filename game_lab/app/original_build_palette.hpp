// SPDX-License-Identifier: MIT
// Categorised construction palette used by original-city playback. The
// category list mirrors Emperor's in-game menu groups; selection still feeds
// the existing construction-tool popup so placement semantics stay unchanged.
#pragma once
#include "../original_building_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace game_lab {
struct OriginalPaletteEntry {NSInteger type;const char* name;};
struct OriginalPaletteCategory {const char* name;std::vector<OriginalPaletteEntry> entries;};
// The palette mirrors the complete DATA1024 building catalog so every menu
// category the original game exposes is discoverable. Entries without a port
// placement handler stay visible but are disabled and labelled as not wired;
// the "拆除" entry is tool 23, which demolishes buildings, roads, gardens,
// roadblocks and ruins and also clears trees.
inline const std::vector<OriginalPaletteCategory>& originalBuildPaletteCategories() {
    static const std::vector<OriginalPaletteCategory> categories=[]{
        struct Group {const char* name;OriginalBuildingUICategory category;};
        static const Group groups[]={
            {"基础设施",OriginalBuildingUICategory::Infrastructure},
            {"住宅",OriginalBuildingUICategory::Housing},
            {"农业与养殖",OriginalBuildingUICategory::Agriculture},
            {"工业",OriginalBuildingUICategory::Industry},
            {"商业",OriginalBuildingUICategory::Commerce},
            {"安全与供水",OriginalBuildingUICategory::SafetyWater},
            {"医疗",OriginalBuildingUICategory::Health},
            {"政府",OriginalBuildingUICategory::Government},
            {"娱乐",OriginalBuildingUICategory::Entertainment},
            {"宗教",OriginalBuildingUICategory::Religion},
            {"军事与防御",OriginalBuildingUICategory::Military},
            {"景观",OriginalBuildingUICategory::Aesthetics},
            {"纪念物",OriginalBuildingUICategory::Monuments}
        };
        std::vector<OriginalPaletteCategory> out;
        for(const auto& group:groups){
            OriginalPaletteCategory palette;palette.name=group.name;
            if(group.category==OriginalBuildingUICategory::Infrastructure)
                palette.entries.push_back({23,"拆除"});
            for(const auto& row:originalBuildingCatalogRows())
                if(row.uiCategory==group.category)
                    palette.entries.push_back({NSInteger(row.type),row.nameZh});
            if(!palette.entries.empty())out.push_back(std::move(palette));
        }
        return out;
    }();
    return categories;
}
}

@interface OriginalPaletteButton : NSButton
@end
@implementation OriginalPaletteButton
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL selected=self.state==NSControlStateValueOn;
    [[NSColor colorWithCalibratedRed:selected?.40:.23 green:selected?.24:.15 blue:.08 alpha:1] setFill];
    NSRectFill(self.bounds);
    [[NSColor colorWithCalibratedRed:.70 green:.52 blue:.28 alpha:self.enabled?1:.35] setStroke];
    [[NSBezierPath bezierPathWithRect:NSInsetRect(self.bounds,1,1)] stroke];
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.alignment=NSTextAlignmentLeft;p.lineBreakMode=NSLineBreakByTruncatingTail;
    const CGFloat opacity=self.enabled?1:.38;
    [self.title drawInRect:NSMakeRect(6,3,self.bounds.size.width-12,self.bounds.size.height-6)
            withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:11],
                             NSForegroundColorAttributeName:[NSColor colorWithWhite:1 alpha:opacity],
                             NSParagraphStyleAttributeName:p}];
    if(self.highlighted){[[NSColor colorWithWhite:1 alpha:.14] setFill];NSRectFill(self.bounds);}
}
@end

@interface OriginalBuildPaletteView : NSView {
    NSPopUpButton* _category;
    NSScrollView* _scroll;
    NSView* _rows;
    std::vector<NSButton*> _buttons;
    CGFloat _lastWidth;
}
@property(nonatomic,copy) void (^onSelect)(NSInteger type);
@property(nonatomic,copy) NSInteger (^costProvider)(NSInteger type);
// Entries without a wired placement handler stay visible but disabled, so a
// click can never look like a silent failure.
@property(nonatomic,copy) BOOL (^supportProvider)(NSInteger type);
@property(nonatomic) NSInteger activeType;
- (void)refresh;
@end

@implementation OriginalBuildPaletteView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    _category=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,frame.size.height-30,frame.size.width,28) pullsDown:NO];
    const auto& categories=game_lab::originalBuildPaletteCategories();
    for(const auto& category:categories)
        [_category addItemWithTitle:[NSString stringWithUTF8String:category.name]];
    _category.target=self;_category.action=@selector(categoryChanged:);
    _category.autoresizingMask=NSViewMinYMargin;
    _category.accessibilityIdentifier=@"original-palette-category";
    _category.accessibilityLabel=@"建造分类";
    [self addSubview:_category];
    _scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,0,frame.size.width,std::max(1.0,frame.size.height-36))];
    _scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _scroll.hasVerticalScroller=YES;_scroll.drawsBackground=NO;_scroll.borderType=NSNoBorder;
    _rows=[[NSView alloc] initWithFrame:NSMakeRect(0,0,frame.size.width,1)];
    _scroll.documentView=_rows;
    [self addSubview:_scroll];
    _lastWidth=frame.size.width;
    [self refresh];
    return self;
}
- (void)setActiveType:(NSInteger)activeType {
    _activeType=activeType;
    for(size_t i=0;i<_buttons.size();++i){
        NSButton* button=_buttons[i];
        button.state=(activeType&&button.tag==activeType)?NSControlStateValueOn:NSControlStateValueOff;
    }
}
- (void)categoryChanged:(id)sender {
    (void)sender;[self refresh];
}
- (void)buttonSelected:(NSButton*)button {
    self.activeType=button.tag;
    if(_onSelect)_onSelect(button.tag);
}
- (void)refresh {
    if(!_rows)return;
    for(NSView* view in [_rows.subviews copy])[view removeFromSuperview];
    _buttons.clear();
    const auto& categories=game_lab::originalBuildPaletteCategories();
    const NSInteger selected=_category.indexOfSelectedItem;
    if(selected<0||size_t(selected)>=categories.size())return;
    const auto& category=categories[size_t(selected)];
    const CGFloat width=std::max(80.0,self.bounds.size.width);
    const CGFloat half=(width-6)/2;
    const size_t rowCount=(category.entries.size()+1)/2;
    const CGFloat height=std::max(1.0,double(rowCount)*30.0);
    _rows.frame=NSMakeRect(0,0,width,height);
    for(size_t i=0;i<category.entries.size();++i){
        const auto& entry=category.entries[i];
        const size_t row=i/2,column=i%2;
        OriginalPaletteButton* button=[[OriginalPaletteButton alloc] initWithFrame:
            NSMakeRect(column*(half+6),height-double(row+1)*30.0+2,half,26)];
        button.title=[NSString stringWithUTF8String:entry.name];
        button.target=self;button.action=@selector(buttonSelected:);
        button.bezelStyle=NSBezelStyleSmallSquare;
        button.tag=entry.type;
        button.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-%ld",(long)entry.type];
        NSInteger cost=_costProvider?_costProvider(entry.type):-1;
        const BOOL supported=!_supportProvider||_supportProvider(entry.type);
        button.enabled=supported;
        button.toolTip=!supported
            ?[NSString stringWithFormat:@"%s · 暂未接入放置（目录条目仅展示）",entry.name]
            :cost>=0
            ?[NSString stringWithFormat:@"%s · 费用 %ld · 点击选择后在地图放置；Esc 取消",entry.name,(long)cost]
            :[NSString stringWithFormat:@"%s · 点击选择后在地图放置；Esc 取消",entry.name];
        [_rows addSubview:button];_buttons.push_back(button);
    }
    [self setActiveType:_activeType];
    _lastWidth=width;
}
- (void)layout {
    [super layout];
    _category.frame=NSMakeRect(0,self.bounds.size.height-30,self.bounds.size.width,28);
    _scroll.frame=NSMakeRect(0,0,self.bounds.size.width,std::max(1.0,self.bounds.size.height-36));
    if(std::fabs(self.bounds.size.width-_lastWidth)>0.5)[self refresh];
}
@end