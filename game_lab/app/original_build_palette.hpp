// SPDX-License-Identifier: MIT
// Categorised construction palette used by original-city playback. The
// category list mirrors Emperor's in-game menu groups; selection still feeds
// the existing construction-tool popup so placement semantics stay unchanged.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace game_lab {
struct OriginalPaletteEntry {NSInteger type;const char* name;};
struct OriginalPaletteCategory {const char* name;const OriginalPaletteEntry* entries;size_t count;};
inline const std::vector<OriginalPaletteCategory>& originalBuildPaletteCategories() {
    static const OriginalPaletteEntry infrastructure[]={
        {22,"道路"},{126,"路障"},{23,"清除树木"}};
    static const OriginalPaletteEntry housing[]={
        {2,"普通住宅"},{11,"高级住宅"}};
    static const OriginalPaletteEntry agriculture[]={
        {193,"粮食农舍"},{192,"麻农"},{196,"粟田"},{195,"小麦田"},{199,"大豆田"},{194,"麻种植地"},
        {28,"桑树"},{239,"蚕棚"},{31,"渔码头"}};
    static const OriginalPaletteEntry industry[]={
        {35,"黏土坑"},{36,"石料场"},{38,"伐木场"},{40,"冶铁场"},{43,"陶器窑"},{44,"漆器作坊"},
        {47,"织坊"},{52,"木匠行会"},{235,"石匠行会"},{236,"陶工行会"},{233,"劳工营"}};
    static const OriginalPaletteEntry commerce[]={
        {53,"粮仓"},{54,"仓库"},{58,"贸易站"},{59,"集市"},{60,"大集市"},
        {65,"陶器铺"},{66,"食品铺"},{67,"麻布铺"},{68,"漆器铺"},{69,"丝绸铺"},
        {270,"进口商品"},{271,"出口商品"},{272,"仓库商品"}};
    static const OriginalPaletteEntry safety[]={
        {72,"水井"},{124,"巡检塔"},{127,"瞭望塔"}};
    static const OriginalPaletteEntry health[]={
        {207,"草药铺"},{208,"针灸诊所"},{211,"音乐学校"},{212,"杂技学校"}};
    static const OriginalPaletteEntry government[]={
        {125,"税务所"},{209,"行政城"},{214,"祖庙"},{215,"道观"},{219,"书院"}};
    static const OriginalPaletteEntry aesthetics[]={
        {115,"花园"},{119,"路亭"},{122,"私人园林"},{82,"大宫殿"}};
    static const std::vector<OriginalPaletteCategory> categories={
        {"基础设施",infrastructure,sizeof(infrastructure)/sizeof(infrastructure[0])},
        {"住宅",housing,sizeof(housing)/sizeof(housing[0])},
        {"农业",agriculture,sizeof(agriculture)/sizeof(agriculture[0])},
        {"工业",industry,sizeof(industry)/sizeof(industry[0])},
        {"商业",commerce,sizeof(commerce)/sizeof(commerce[0])},
        {"安全与供水",safety,sizeof(safety)/sizeof(safety[0])},
        {"医疗与娱乐",health,sizeof(health)/sizeof(health[0])},
        {"政府与宗教",government,sizeof(government)/sizeof(government[0])},
        {"景观与纪念物",aesthetics,sizeof(aesthetics)/sizeof(aesthetics[0])}
    };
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
    const size_t rowCount=(category.count+1)/2;
    const CGFloat height=std::max(1.0,double(rowCount)*30.0);
    _rows.frame=NSMakeRect(0,0,width,height);
    for(size_t i=0;i<category.count;++i){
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
        button.toolTip=cost>=0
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