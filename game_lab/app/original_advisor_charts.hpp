// SPDX-License-Identifier: MIT
#pragma once
// Included by original_advisors_panel.hpp after the panel's button and type styles.
@interface OriginalAdvisorFoodView : NSView {
    NSMutableArray<NSArray<NSTextField*>*>* _cells;
    NSTextField* _summary;
}
- (void)update:(const game_lab::CityAdvisorFood&)reading;
@end

static NSTextField* advisorChartLabel(NSString* text,CGFloat size,BOOL highlighted){
    auto* label=[NSTextField labelWithString:text];
    label.font=OriginalAdvisorFont(size,highlighted);
    label.textColor=highlighted?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
    label.alignment=NSTextAlignmentCenter;
    label.lineBreakMode=NSLineBreakByTruncatingTail;
    return label;
}

@implementation OriginalAdvisorFoodView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-advisor-food";
    NSArray* names=@[@"食物来源",@"猎人帐篷",@"捕鱼码头",@"粟子田",@"小麦田",@"水稻田",@"白菜地",@"大豆地",@"盐",@"香料",@"总供给"];
    NSArray* headers=@[@"食物来源",@"每月供给（担）",@"每月进口（担）",@"可供养人数",@"磨坊库存（担）"];
    _cells=[NSMutableArray array];
    for(NSUInteger r=0;r<names.count;++r){
        NSMutableArray* row=[NSMutableArray array];
        for(NSUInteger col=0;col<headers.count;++col){
            auto* label=advisorChartLabel(!col?names[r]:r?@"—":headers[col],14,!r||r+1==names.count);
            if(r&&col){
                label.font=OriginalAdvisorDigitFont(15);
                label.accessibilityLabel=[NSString stringWithFormat:@"%@ %@",names[r],headers[col]];
            }
            label.accessibilityIdentifier=[NSString stringWithFormat:@"food-%lu-%lu",(unsigned long)r,(unsigned long)col];
            [row addObject:label];[self addSubview:label];
        }
        [_cells addObject:row];
    }
    _summary=advisorChartLabel(@"",14,YES);
    [self addSubview:_summary];
    return self;
}
- (void)layout {
    [super layout];
    const CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    const CGFloat pitch=(h-88)/11.0,cell=(w-40)/5.0;
    for(NSUInteger r=0;r<_cells.count;++r)
        for(NSUInteger col=0;col<5;++col)
            _cells[r][col].frame=NSMakeRect(round(20+col*cell),round(h-18-(r+.5)*pitch-11),floor(cell),22);
    _summary.frame=NSMakeRect(10,20,w-20,25);
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds),pitch=(h-88)/11.0;
    for(int r=0;r<=10;r+=2){
        [[OriginalAdvisorGoldColor() colorWithAlphaComponent:r==0||r==10?.18:.055] setFill];
        NSRectFillUsingOperation(NSMakeRect(20,h-18-(r+1)*pitch,w-40,pitch),NSCompositingOperationSourceOver);
    }
    [OriginalAdvisorGoldColor() setFill];
    NSRectFill(NSMakeRect(20,h-18-pitch,w-40,1));
    NSRectFill(NSMakeRect(20,h-18-10*pitch,w-40,1));
}
- (void)update:(const game_lab::CityAdvisorFood&)reading {
    using namespace game_lab;
    constexpr unsigned order[]={4,2,5,7,6,3,1,8,9};
    int32_t produced=0,imported=0,stocked=0;
    bool all=true;
    for(size_t r=1;r<=std::size(order)+1;++r){
        const auto i=r>std::size(order)?0:order[r-1];
        std::optional<int32_t> production,imports,people,stock;
        if(reading.forecast){
            const auto& f=*reading.forecast;
            production=i?f.monthlyProduction[i]:produced;
            imports=i?f.monthlyImports[i]:imported;
            people=i?originalBuildingRatio(originalBuildingAdd32(*production,*imports),25):std::optional<int32_t>(f.totals[0]);
            if(i){produced=originalBuildingAdd32(produced,*production);imported=originalBuildingAdd32(imported,*imports);}
        }
        if(i){
            stock=reading.stocks[i];
            if(stock)stocked=originalBuildingAdd32(stocked,*stock);else all=false;
        }else if(all)stock=stocked;
        _cells[r][1].stringValue=cityAgricultureNumber(production);
        _cells[r][2].stringValue=cityAgricultureNumber(imports);
        _cells[r][3].stringValue=cityAgricultureNumber(people);
        _cells[r][4].stringValue=cityAgricultureNumber(stock);
    }
    _summary.stringValue=[NSString stringWithUTF8String:reading.summary.c_str()];
    _summary.toolTip=@"供养总人数按全市作物合计后取整。库存统计接通道路的磨坊。";
}
@end

@interface OriginalAdvisorHistoryView : NSView {
    game_lab::CityAdvisorHistory _reading;
    NSTextField *_title,*_summary;
    NSButton *_previous,*_next,*_switch;
    NSUInteger _offset;
    BOOL _social;
}
- (void)update:(const game_lab::CityAdvisorHistory&)reading;
- (void)showHistory;
@end

@implementation OriginalAdvisorHistoryView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-advisor-history";
    _title=advisorChartLabel(@"人口 - 历史",18,YES);
    _summary=advisorChartLabel(@"",14,NO);
    [self addSubview:_title];[self addSubview:_summary];
    auto button=[&](NSString* name,NSString* identifier,NSInteger tag){
        auto* b=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSZeroRect];
        b.title=name;b.tag=tag;b.target=self;b.action=@selector(change:);
        b.accessibilityIdentifier=identifier;
        [self addSubview:b];return b;
    };
    _previous=button(@"较早五年",@"history-previous",-1);
    _next=button(@"较近五年",@"history-next",1);
    _switch=button(@"查看社会图表",@"history-toggle",0);
    return self;
}
- (void)layout {
    [super layout];
    const CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    _title.frame=NSMakeRect(12,h-51,w-24,30);
    _summary.frame=NSMakeRect(16,66,w-32,25);
    _previous.frame=NSMakeRect(28,17,106,32);
    _next.frame=NSMakeRect(140,17,106,32);
    _switch.frame=NSMakeRect(w-174,17,146,32);
}
- (void)refresh {
    _title.stringValue=_social?@"人口 - 社会":@"人口 - 历史";
    _switch.title=_social?@"查看历史图表":@"查看社会图表";
    _previous.hidden=_next.hidden=_social;
    _previous.enabled=_offset+60<_reading.monthly.size();
    _next.enabled=_offset>0;
    self.needsDisplay=YES;
}
- (void)showHistory {_social=NO;_offset=0;[self refresh];}
- (void)change:(NSButton*)sender {
    if(sender==_switch)_social=!_social;
    else if(sender==_previous&&_offset+60<_reading.monthly.size())_offset+=60;
    else if(sender==_next&&_offset>=60)_offset-=60;
    [self refresh];
}
- (void)update:(const game_lab::CityAdvisorHistory&)reading {
    _reading=reading;
    if(_offset>=_reading.monthly.size())_offset=0;
    _summary.stringValue=[NSString stringWithUTF8String:_reading.summary.c_str()];
    [self refresh];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [self removeAllToolTips];
    const CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    auto label=[](NSString* text,CGFloat x,CGFloat y,NSColor* color){
        auto* style=@{NSFontAttributeName:OriginalAdvisorFont(13,NO),NSForegroundColorAttributeName:color};
        [text drawAtPoint:NSMakePoint(round(x-[text sizeWithAttributes:style].width/2),round(y)) withAttributes:style];
    };
    const CGFloat left=78,base=146,width=w-124,height=h-base-76;
    auto* gold=OriginalAdvisorBrightGoldColor();
    auto* ivory=OriginalAdvisorIvoryColor();
    if(_social){
        const auto& residents=_reading.residents;
        const int64_t total=residents[0]+residents[1];
        for(int i=0;i<2;++i){
            const CGFloat y=base+height*(i?.25:.68);
            label(i?@"贵族":@"农民",left-26,y+4,ivory);
            [OriginalAdvisorLacquerWellColor() setFill];NSRectFill(NSMakeRect(left+12,y,width-48,28));
            [gold setFill];NSRectFill(NSMakeRect(left+12,y,total?(width-48)*residents[i]/total:0,28));
            label([NSString stringWithFormat:@"%lld 人",(long long)residents[i]],left+width-1,y+4,ivory);
        }
        return;
    }
    const auto& values=_reading.monthly;
    if(values.empty()){label(@"尚无月度人口记录",w/2,h/2,ivory);return;}
    const size_t end=values.size()-_offset,start=end>60?end-60:0;
    const int peak=*std::max_element(values.begin()+start,values.begin()+end);
    const int64_t scale=std::max<int64_t>(100,((int64_t(peak)+99)/100)*100);
    for(int j=0;j<=4;++j){
        const CGFloat y=base+round(height*j/4);
        [[OriginalAdvisorGoldColor() colorWithAlphaComponent:.30] setFill];NSRectFillUsingOperation(NSMakeRect(left,y,width,1),NSCompositingOperationSourceOver);
        label([NSString stringWithFormat:@"%lld",(long long)(scale*j/4)],left-36,y-9,ivory);
    }
    const CGFloat pitch=width/std::max<size_t>(12,end-start);
    for(size_t i=start;i<end;++i){
        const CGFloat x=left+(i-start)*pitch;
        const CGFloat value=height*std::max(0,values[i])/scale;
        [(i+1==end?gold:OriginalAdvisorGoldColor()) setFill];
        NSRectFill(NSMakeRect(round(x)+1,base+1,MAX(1,floor(pitch)-2),round(value)));
        [self addToolTipRect:NSMakeRect(x,base,pitch,height) owner:self userData:reinterpret_cast<void*>(i+1)];
    }
    const auto note=[NSString stringWithFormat:@"%@    至    %@      期末 %d 人      最高 %d 人",
        _reading.label(start),_reading.label(end-1),values[end-1],peak];
    label(note,w/2,base-36,gold);
}
- (NSString*)view:(NSView*)view stringForToolTip:(NSToolTipTag)tag point:(NSPoint)point userData:(void*)data {
    (void)view;(void)tag;(void)point;
    const size_t index=reinterpret_cast<size_t>(data)-1;
    if(index>=_reading.monthly.size())return @"";
    return [NSString stringWithFormat:@"%@    %d 人",_reading.label(index),_reading.monthly[index]];
}
@end
