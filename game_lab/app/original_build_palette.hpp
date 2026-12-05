// SPDX-License-Identifier: MIT
// Categorised construction palette used by original-city playback. DATA1024
// exposes a vertical ministry/category strip beside an in-place building grid;
// this view mirrors that layout with an authored AppKit tab strip. Category
// selection still feeds the existing construction-tool popup so placement
// semantics stay unchanged.
#pragma once
#include "../original_building_catalog.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace game_lab {
struct OriginalPaletteEntry {NSInteger type;const char* name;};
struct OriginalPaletteCategory {const char* name;const char* shortName;std::vector<OriginalPaletteEntry> entries;};
// The palette mirrors the complete DATA1024 building catalog so every menu
// category the original game exposes is discoverable. Entries without a port
// placement handler stay visible but are disabled and labelled as not wired;
// the "拆除" entry is tool 23, which demolishes buildings, roads, gardens,
// roadblocks and ruins and also clears trees.
inline const std::vector<OriginalPaletteCategory>& originalBuildPaletteCategories() {
    static const std::vector<OriginalPaletteCategory> categories=[]{
        struct Group {const char* name;const char* shortName;OriginalBuildingUICategory category;};
        static const Group groups[]={
            {"基础设施","基建",OriginalBuildingUICategory::Infrastructure},
            {"住宅","住宅",OriginalBuildingUICategory::Housing},
            {"农业与养殖","农林",OriginalBuildingUICategory::Agriculture},
            {"工业","工业",OriginalBuildingUICategory::Industry},
            {"商业","商业",OriginalBuildingUICategory::Commerce},
            {"安全与供水","水电",OriginalBuildingUICategory::SafetyWater},
            {"医疗","医疗",OriginalBuildingUICategory::Health},
            {"政府","政府",OriginalBuildingUICategory::Government},
            {"娱乐","娱乐",OriginalBuildingUICategory::Entertainment},
            {"宗教","宗教",OriginalBuildingUICategory::Religion},
            {"军事与防御","军事",OriginalBuildingUICategory::Military},
            {"景观","景观",OriginalBuildingUICategory::Aesthetics},
            {"纪念物","纪念",OriginalBuildingUICategory::Monuments}
        };
        std::vector<OriginalPaletteCategory> out;
        for(const auto& group:groups){
            OriginalPaletteCategory palette;palette.name=group.name;palette.shortName=group.shortName;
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
    const BOOL active=self.enabled;
    [[NSColor colorWithCalibratedRed:(selected?.40:.23) green:(selected?.24:.15) blue:.08 alpha:1] setFill];
    NSRectFill(self.bounds);
    NSColor* border=selected?[NSColor colorWithCalibratedRed:.95 green:.78 blue:.34 alpha:1]
                           :[NSColor colorWithCalibratedRed:.70 green:.52 blue:.28 alpha:active?1:.30];
    [border setStroke];
    NSBezierPath* path=[NSBezierPath bezierPathWithRect:NSInsetRect(self.bounds,1,1)];
    path.lineWidth=selected?1.5:1.0;[path stroke];
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.alignment=NSTextAlignmentLeft;p.lineBreakMode=NSLineBreakByTruncatingTail;
    const CGFloat opacity=active?1:.34;
    [self.title drawInRect:NSMakeRect(7,2,self.bounds.size.width-13,self.bounds.size.height-4)
            withAttributes:@{NSFontAttributeName:[NSFont systemFontOfSize:11.5 weight:NSFontWeightMedium],
                             NSForegroundColorAttributeName:[NSColor colorWithWhite:1 alpha:opacity],
                             NSParagraphStyleAttributeName:p}];
    if(self.highlighted){[[NSColor colorWithWhite:1 alpha:.14] setFill];NSRectFill(self.bounds);}
}
@end

// Compact ministry/category tab used by the DATA1024-style vertical strip.
@interface OriginalPaletteTabButton : NSButton
@end
@implementation OriginalPaletteTabButton
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL selected=self.state==NSControlStateValueOn;
    [[NSColor colorWithCalibratedRed:(selected?.42:.17) green:(selected?.27:.12) blue:(selected?.09:.065) alpha:1] setFill];
    NSRectFill(self.bounds);
    NSColor* border=selected?[NSColor colorWithCalibratedRed:.96 green:.79 blue:.36 alpha:1]
                           :[NSColor colorWithCalibratedRed:.62 green:.46 blue:.25 alpha:.55];
    [border setStroke];
    NSBezierPath* path=[NSBezierPath bezierPathWithRect:NSInsetRect(self.bounds,0.5,0.5)];
    path.lineWidth=selected?1.6:1.0;[path stroke];
    NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
    p.alignment=NSTextAlignmentCenter;p.lineBreakMode=NSLineBreakByClipping;
    NSFont* font=[NSFont systemFontOfSize:11 weight:selected?NSFontWeightSemibold:NSFontWeightMedium];
    [self.title drawInRect:NSMakeRect(0,MAX(0.0,(self.bounds.size.height-15)/2),self.bounds.size.width,16)
            withAttributes:@{NSFontAttributeName:font,
                             NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1 green:(selected?.90:.78) blue:(selected?.58:.42) alpha:1],
                             NSParagraphStyleAttributeName:p}];
    if(self.highlighted){[[NSColor colorWithWhite:1 alpha:.12] setFill];NSRectFill(self.bounds);}
}
@end

@interface OriginalBuildPaletteView : NSView {
    NSView* _tabs;
    std::vector<NSButton*> _tabButtons;
    NSScrollView* _scroll;
    NSView* _rows;
    std::vector<NSButton*> _buttons;
    NSInteger _selectedCategory;
    CGFloat _lastWidth;
}
@property(nonatomic,copy) void (^onSelect)(NSInteger type);
@property(nonatomic,copy) NSInteger (^costProvider)(NSInteger type);
// Entries without a wired placement handler stay visible but disabled, so a
// click can never look like a silent failure.
@property(nonatomic,copy) BOOL (^supportProvider)(NSInteger type);
@property(nonatomic) NSInteger activeType;
// Active ministry/category tab. DATA1024 hotkeys 1-9, 0 and - select 0..10.
@property(nonatomic) NSInteger selectedCategoryIndex;
- (void)selectCategoryIndex:(NSInteger)index;
- (NSInteger)selectedCategoryIndex;
- (void)refresh;
@end

@implementation OriginalBuildPaletteView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    _selectedCategory=0;
    _lastWidth=frame.size.width;
    const CGFloat tabWidth=MIN(48.0,MAX(38.0,frame.size.width*0.22));
    _tabs=[[NSView alloc] initWithFrame:NSMakeRect(0,0,tabWidth,frame.size.height)];
    [self addSubview:_tabs];
    const auto& categories=game_lab::originalBuildPaletteCategories();
    for(size_t i=0;i<categories.size();++i){
        const auto& category=categories[i];
        OriginalPaletteTabButton* tab=[[OriginalPaletteTabButton alloc] initWithFrame:NSMakeRect(0,0,tabWidth,26)];
        tab.title=[NSString stringWithUTF8String:category.shortName?category.shortName:category.name];
        tab.tag=NSInteger(i);
        tab.target=self;tab.action=@selector(tabSelected:);
        tab.bezelStyle=NSBezelStyleSmallSquare;
        tab.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-cat-%ld",(long)i];
        tab.accessibilityLabel=[NSString stringWithUTF8String:category.name];
        NSString* hotkey=i<9?[NSString stringWithFormat:@"%zu",i+1]:i==9?@"0":i==10?@"-":nil;
        tab.toolTip=hotkey?[NSString stringWithFormat:@"%s（快捷键 %@）",category.name,hotkey]
                          :[NSString stringWithFormat:@"%s",category.name];
        [_tabs addSubview:tab];_tabButtons.push_back(tab);
    }
    _scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(tabWidth+4,0,std::max(1.0,frame.size.width-tabWidth-4),frame.size.height)];
    _scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _scroll.hasVerticalScroller=YES;_scroll.hasHorizontalScroller=NO;
    _scroll.drawsBackground=NO;_scroll.borderType=NSNoBorder;
    _rows=[[NSView alloc] initWithFrame:NSMakeRect(0,0,std::max(1.0,frame.size.width-tabWidth-4),1)];
    _scroll.documentView=_rows;
    [self addSubview:_scroll];
    [self updateTabStates];
    [self refresh];
    return self;
}
- (NSInteger)selectedCategoryIndex {return _selectedCategory;}
- (void)setSelectedCategoryIndex:(NSInteger)index {[self selectCategoryIndex:index];}
- (void)selectCategoryIndex:(NSInteger)index {
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(categories.empty()){_selectedCategory=0;[self updateTabStates];return;}
    const NSInteger clamped=std::max<NSInteger>(0,std::min<NSInteger>(NSInteger(categories.size())-1,index));
    if(clamped==_selectedCategory&&!_buttons.empty()){[self updateTabStates];return;}
    _selectedCategory=clamped;
    [self updateTabStates];
    [self refresh];
}
- (void)updateTabStates {
    for(size_t i=0;i<_tabButtons.size();++i){
        NSButton* tab=_tabButtons[i];
        tab.state=NSInteger(i)==_selectedCategory?NSControlStateValueOn:NSControlStateValueOff;
        tab.needsDisplay=YES;
    }
}
- (void)setActiveType:(NSInteger)activeType {
    _activeType=activeType;
    for(size_t i=0;i<_buttons.size();++i){
        NSButton* button=_buttons[i];
        button.state=(activeType&&button.tag==activeType)?NSControlStateValueOn:NSControlStateValueOff;
    }
}
- (void)tabSelected:(NSButton*)button {
    [self selectCategoryIndex:button.tag];
}
- (void)buttonSelected:(NSButton*)button {
    self.activeType=button.tag;
    if(_onSelect)_onSelect(button.tag);
}
- (void)refresh {
    if(!_rows||!_scroll)return;
    for(NSView* view in [_rows.subviews copy])[view removeFromSuperview];
    _buttons.clear();
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(categories.empty()){_rows.frame=NSMakeRect(0,0,std::max(1.0,_scroll.frame.size.width),1);return;}
    const NSInteger selected=std::max<NSInteger>(0,std::min<NSInteger>(NSInteger(categories.size())-1,_selectedCategory));
    const auto& category=categories[size_t(selected)];
    const CGFloat width=std::max(80.0,_scroll.frame.size.width);
    const CGFloat half=(width-6)/2;
    const size_t rowCount=(category.entries.size()+1)/2;
    const CGFloat height=std::max(1.0,double(rowCount)*28.0);
    _rows.frame=NSMakeRect(0,0,width,height);
    for(size_t i=0;i<category.entries.size();++i){
        const auto& entry=category.entries[i];
        const size_t row=i/2,column=i%2;
        OriginalPaletteButton* button=[[OriginalPaletteButton alloc] initWithFrame:
            NSMakeRect(column*(half+6),height-double(row+1)*28.0+2,half,24)];
        button.title=[NSString stringWithUTF8String:entry.name];
        button.target=self;button.action=@selector(buttonSelected:);
        button.bezelStyle=NSBezelStyleSmallSquare;
        button.tag=entry.type;
        button.accessibilityIdentifier=[NSString stringWithFormat:@"original-palette-%ld",(long)entry.type];
        button.accessibilityLabel=[NSString stringWithUTF8String:entry.name];
        NSInteger cost=_costProvider?_costProvider(entry.type):-1;
        const BOOL supported=!_supportProvider||_supportProvider(entry.type);
        button.enabled=supported;
        button.toolTip=!supported
            ?[NSString stringWithFormat:@"%s · 暂未接入放置（战役预置奇观正常生效）",entry.name]
            :cost>=0
            ?[NSString stringWithFormat:@"%s · 费用 %ld · R旋转 / 右键取消",entry.name,(long)cost]
            :[NSString stringWithFormat:@"%s · R旋转 / 右键取消",entry.name];
        [_rows addSubview:button];_buttons.push_back(button);
    }
    [self setActiveType:_activeType];
    _lastWidth=width;
}
- (void)layout {
    [super layout];
    const CGFloat width=self.bounds.size.width;
    const CGFloat height=self.bounds.size.height;
    const CGFloat tabWidth=MIN(48.0,MAX(38.0,width*0.22));
    _tabs.frame=NSMakeRect(0,0,tabWidth,height);
    const CGFloat gridX=tabWidth+4;
    _scroll.frame=NSMakeRect(gridX,0,MAX(1.0,width-gridX),height);
    const auto& categories=game_lab::originalBuildPaletteCategories();
    if(!categories.empty()){
        const CGFloat step=MIN(28.0,MAX(19.0,(height-4.0)/double(categories.size())));
        const CGFloat top=height-2.0;
        for(size_t i=0;i<_tabButtons.size();++i)
            _tabButtons[i].frame=NSMakeRect(0,top-step*double(i+1),tabWidth,step-2.0);
    }
    if(std::fabs(_scroll.frame.size.width-_lastWidth)>0.5)[self refresh];
}
@end