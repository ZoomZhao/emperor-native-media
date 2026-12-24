// SPDX-License-Identifier: MIT
#pragma once
#include "original_city_storage_panel.hpp"

namespace game_lab {
// Manual pp. 79, 84–86: one offering citywide per month. The DATA1024
// Xia III list includes staffed mill food, warehouse goods and no transit cargo.
// The surface retains final authority and owns the unverified favor formula.
struct HomageOptions {
    std::vector<unsigned> heroes,items;
    std::array<int32_t,12> favor{};
    std::array<uint64_t,27> stock{};
    std::string reason;
};
inline HomageOptions cityHomageOptions(const OriginalCombinedState* city,const MissionGoalNames& names){
    HomageOptions out;
    out.reason="当前城市缺少祭祀资料。";
    if(!city||!city->buildingContext)return out;
    const auto& c=*city->buildingContext;
    const auto& figures=city->figures;
    if(!c.religion||!c.populationTotal||!c.scenarioMonths||!c.statistics||!c.trade||!c.labor||
       !c.accounting||!c.buildings||!c.cropBase||!c.resourceGrowth||!c.irrigation||
       c.statistics->currentFaction<0||c.statistics->currentFaction>=22||!figures.buildings||
       !figures.goods||names.heroes.size()!=12||names.goods.size()<27)return out;
    const auto& religion=*c.religion;

    if(*c.populationTotal<100){out.reason="至少需要 100 名居民才能举行祭祀。";return out;}
    bool enabled=false;
    for(unsigned id=0;id<12;++id){
        const auto& w=religion.worship[id/3];
        if(!w.enabled||!religion.scenarioEnabled[id]||names.heroes[id].empty())continue;
        enabled=true;
        if(!originalBuildingStaffedHeroSanctuary(c,id/3))continue;
        for(const auto& e:w.entries)if(e.type==int(id)&&e.minimum<=e.maximum){
            out.heroes.push_back(id);out.favor[id]=e.value;break;
        }
    }
    if(out.heroes.empty()){
        out.reason=enabled?"需要相应的宗教建筑，且道路通达、有人工作。":"本关没有可祭祀的神明。";
        return out;
    }
    if(religion.lastOfferingMonth==c.scenarioMonths){out.reason="本月已举行祭祀，下月可再次举行。";return out;}
    auto totals=originalPlayerOfferingStock(c,figures);
    if(!totals)return out;
    const auto& prices=c.trade->partners[size_t(c.statistics->currentFaction)].basePrice;
    for(const auto& [slot,b]:*figures.buildings){
        if(!originalPlayerOfferingSource(slot,b,c))continue;
        if(!b.storage||*b.storagePolicy>=totals->policies.size())return out;
        for(const auto& bay:*b.storage){
            if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))return out;
            const auto r=bay.resource;
            if(!r||r>26||prices[r]<=0||names.goods[r].empty())continue;
            const auto mode=totals->policies[*b.storagePolicy].trade[r];
            if(b.type==58&&mode!=5&&mode!=7)continue;
            out.stock[r]+=bay.amount;
        }
    }
    for(unsigned r=1;r<=26;++r)if(out.stock[r]>=100)out.items.push_back(r);
    out.reason=out.items.empty()?"没有足够的可用祭品。":"";
    return out;
}
}
@interface HomageChoice : ImperialChromeButton
@property(nonatomic,strong) NSImage* picture;
@property(nonatomic,copy) NSString* amount;
@property(nonatomic,copy) NSString* mood;
@property(nonatomic,strong) NSColor* indicator;
@end
@implementation HomageChoice
- (void)drawRect:(NSRect)dirty {
    if(!_picture&&!_amount){[super drawRect:dirty];return;}
    BOOL active=self.enabled&&(_hovered||self.highlighted||self.state==NSControlStateValueOn);
    NSColor* tint=active?panelGold():NSColor.whiteColor;
    NSDictionary* attrs=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:tint};
    if(_amount){
        if(_picture)[_picture drawInRect:NSMakeRect(2,0,24,20) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        [_amount drawAtPoint:NSMakePoint(36,3) withAttributes:attrs];
        [self.identifier drawAtPoint:NSMakePoint(81,3) withAttributes:attrs];
    }else{
        [_picture drawInRect:NSMakeRect(4,21,65,110) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        if(_mood){
            [_mood drawAtPoint:NSMakePoint(floor((66-[_mood sizeWithAttributes:attrs].width)/2),6) withAttributes:attrs];
            NSGradient* light=[[NSGradient alloc] initWithColors:@[NSColor.whiteColor,_indicator,
                [_indicator blendedColorWithFraction:.65 ofColor:NSColor.blackColor]]];
            [light drawInBezierPath:[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(8,111,16,16)]
                relativeCenterPosition:NSMakePoint(-.3,-.3)];
        }
        if(_hovered||_pressed){[tint setStroke];NSFrameRectWithWidth(NSMakeRect(3,20,67,112),1);}
        [self.title drawAtPoint:NSMakePoint(floor((66-[self.title sizeWithAttributes:attrs].width)/2),132) withAttributes:attrs];
    }
}
@end

@interface OriginalHomagePanel : NSPanel
@property(nonatomic,copy) void (^onTopicHelp)(void);
- (void)applyArt:(CityPanelArt*)art portraits:(NSDictionary*)portraits goods:(NSDictionary*)goods;
@property(nonatomic,readonly) unsigned hero,resource,quantity;
@property(nonatomic,readonly) NSTextField* preview;
@property(nonatomic,readonly) ImperialChromeButton* confirm,*cancel;
- (instancetype)initWithCity:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names;
@end

@implementation OriginalHomagePanel {
    game_lab::HomageOptions _options;
    NSMutableArray<ImperialChromeButton*> *_heroes,*_goods,*_sizes;
    NSString *_heroName,*_itemName;
    NSTextField *_heading,*_goodsHeading,*_sizeHeading;
    NSScrollView* _goodsWell;
    OriginalAdvisorBackdropView *_goodsFrame,*_sizeWell;
    ImperialChromeButton* _help;
    BOOL _monthly;
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithCity:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names {
    const auto options=game_lab::cityHomageOptions(city,names);
    const BOOL monthly=city&&city->buildingContext&&city->buildingContext->religion&&city->buildingContext->scenarioMonths&&
        city->buildingContext->religion->lastOfferingMonth==city->buildingContext->scenarioMonths;
    const NSRect frame=NSMakeRect(0,0,560,560);
    if(!(self=[super initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]))return nil;
    _options=options;_hero=12;_monthly=monthly;
    self.title=@"举行祭祀";self.releasedWhenClosed=NO;self.hasShadow=NO;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];self.contentView=body;
    _heading=panelLabel(body,@"",panelRect(body,10,19,516,20));
    _cancel=storageButton(body,@"关闭",NSMakeRect(474,20,68,28),self,@selector(cancelOperation:),@"返回城市");
    _cancel.keyEquivalent=@"\e";
    _help=storageButton(body,@"?",NSMakeRect(30,22,24,24),self,@selector(openHelp:),@"祭祀帮助");
    _preview=storageLabel(body,@"",NSMakeRect(48,196,464,22),NSTextAlignmentCenter,13,YES);
    _heroes=[NSMutableArray array];_goods=[NSMutableArray array];_sizes=[NSMutableArray array];
    for(unsigned id_ : options.heroes){
        const auto i=_heroes.count;
        NSString* name=@(names.heroes[id_].c_str());
        HomageChoice* b=[[HomageChoice alloc] initWithFrame:NSMakeRect(16+89*(i%6),371-154*(i/6),73,154)];
        b.title=name;b.tag=id_;b.target=self;b.action=@selector(pickHero:);b.enabled=!_monthly;
        // HYPOTHESIS(xia-hero-mood): June Xia III shows anger at -50.
        // The eight labels are ordered, intermediate cutoffs need more saves.
        const int value=options.favor[id_];
        constexpr std::array<int,7> thresholds={-40,-25,-1,19,39,59,79};
        const auto rank=std::lower_bound(thresholds.begin(),thresholds.end(),value)-thresholds.begin();
        if(names.heroMoods.size()==8){
            b.mood=@(names.heroMoods[rank].c_str());
            b.indicator=rank<3?NSColor.redColor:rank<5?NSColor.orangeColor:NSColor.greenColor;
            b.toolTip=[NSString stringWithFormat:@"%@　%@",name,b.mood];
        }
        b.accessibilityLabel=b.toolTip?:name;b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-hero-%u",id_];
        [body addSubview:b];[_heroes addObject:b];
    }
    if(_monthly||options.heroes.empty()||(!options.reason.empty()&&!options.items.empty())){
        _heading.stringValue=@(options.reason.c_str());_preview.stringValue=_heading.stringValue;_preview.hidden=YES;
        return self;
    }
    const CGFloat headingTop=options.heroes.size()>6?343:337;
    _goodsHeading=panelLabel(body,@"祭祀类型",panelRect(body,20,headingTop,240,18),panelGold());
    _sizeHeading=panelLabel(body,@"祭祀规模",panelRect(body,277,headingTop,240,18),panelGold());
    _goodsFrame=panelField(body,nil,panelRect(body,25,362,240,144));
    _goodsWell=[[NSScrollView alloc] initWithFrame:_goodsFrame.bounds];
    _goodsWell.hasVerticalScroller=YES;_goodsWell.autohidesScrollers=YES;_goodsWell.scrollerStyle=NSScrollerStyleOverlay;
    _goodsWell.drawsBackground=NO;
    CGFloat h=MAX(144,20*options.items.size()+8);
    auto* list=[[NSView alloc] initWithFrame:NSMakeRect(0,0,240,h)];
    _goodsWell.documentView=list;[_goodsFrame addSubview:_goodsWell];
    for(unsigned r:options.items){
        NSString* name=@(names.goods[r].c_str());
        HomageChoice* b=[[HomageChoice alloc] initWithFrame:NSMakeRect(4,h-24-20*_goods.count,218,20)];
        b.tag=r;b.identifier=name;b.amount=@(options.stock[r]/100).stringValue;
        b.title=[NSString stringWithFormat:@"%@　%@ 件",name,@(options.stock[r])];b.accessibilityLabel=b.toolTip=b.title;
        b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-good-%u",r];
        b.target=self;b.action=@selector(pickGood:);[list addSubview:b];[_goods addObject:b];
    }
    [list scrollPoint:NSMakePoint(0,h-144)];
    _sizeWell=panelField(body,nil,panelRect(body,282,362,240,144));
    // HYPOTHESIS(xia-offering-sizes): large, medium and small at
    // populations 348 and 452. Verify higher population brackets separately.
    for(unsigned n:{800u,400u,200u}){
        auto* b=storageButton(_sizeWell,(@[@"大",@"中",@"小"])[_sizes.count],
            NSMakeRect(10,96-40*_sizes.count,61,30),self,@selector(pickSize:),[NSString stringWithFormat:@"献上 %u 件",n]);
        b.tag=n;b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-size-%u",n];[_sizes addObject:b];
        NSTextField* amount=storageLabel(_sizeWell,@"",NSMakeRect(82,100-40*(_sizes.count-1),150,22),NSTextAlignmentLeft,13);
        amount.tag=n;
    }
    _confirm=storageButton(body,@"举行祭祀",NSMakeRect(157,19,210,28),self,@selector(apply:),self.title);
    _confirm.keyEquivalent=@"\r";[self refresh];return self;
}
- (void)applyArt:(CityPanelArt*)art portraits:(NSDictionary*)portraits goods:(NSDictionary*)goods {
    ((OriginalAdvisorBackdropView*)self.contentView).art=art;
    _goodsFrame.art=_sizeWell.art=art;
    for(HomageChoice* b in _heroes)b.picture=portraits[@(b.tag)];
    for(HomageChoice* b in _goods)b.picture=goods[@(b.tag)];
    if(art&&bindCityPanelButton(_cancel,art,545))_cancel.frame=NSMakeRect(499,22,24,24);
    if(art)bindCityPanelButton(_help,art,541);
}
- (void)openHelp:(id)sender {(void)sender;if(_onTopicHelp)_onTopicHelp();}
- (void)refresh {
    for(NSButton* b in _heroes)b.state=b.tag==_hero;
    for(NSButton* b in _goods){b.enabled=_hero<12;b.state=b.tag==_resource;}
    _goodsFrame.hidden=_goodsWell.hidden=_goodsHeading.hidden=_hero==12||_options.items.empty();
    _sizeWell.hidden=_sizeHeading.hidden=!_resource;
    for(NSButton* b in _sizes){
        b.enabled=_resource&&_options.stock[_resource]>=uint64_t(b.tag);b.state=b.tag==_quantity;
        for(NSView* v in _sizeWell.subviews)if([v isKindOfClass:NSTextField.class]&&v.tag==b.tag){
            auto* amount=(NSTextField*)v;
            amount.stringValue=[NSString stringWithFormat:@"%ld  %@",long(b.tag/100),_itemName?:@""];
            amount.textColor=!b.enabled?[NSColor colorWithSRGBRed:1 green:.45 blue:.32 alpha:1]:
                b.state?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
        }
    }
    _confirm.enabled=_hero<12&&_resource&&_quantity&&_quantity<=_options.stock[_resource];
    _confirm.hidden=!_confirm.enabled;
    if(_options.items.empty())_preview.stringValue=@(_options.reason.c_str());
    else if(!_confirm.enabled)_preview.stringValue=_hero==12?@"请选择要祭祀的神明":!_resource?@"请选择祭品":@"请选择祭祀规模";
    else _preview.stringValue=[NSString stringWithFormat:@"向%@献上%@ %u 件　·　存量 %@ → %@ 件",
        _heroName,_itemName,_quantity,@(_options.stock[_resource]),@(_options.stock[_resource]-_quantity)];
    _heading.stringValue=_hero==12?@"选择你要祭祀的神明":_confirm.enabled?_preview.stringValue:
        [NSString stringWithFormat:@"%@  %@",_resource?@"选择祭品数量奉献给":@"选择祭品奉献给",_heroName];
    _preview.hidden=!_options.items.empty()||_hero==12;
}
- (void)pickHero:(NSButton*)b {_hero=unsigned(b.tag);_heroName=b.title;_resource=_quantity=0;[self refresh];}
- (void)pickGood:(NSButton*)b {_resource=unsigned(b.tag);_itemName=b.identifier;_quantity=0;[self refresh];}
- (void)pickSize:(NSButton*)b {_quantity=unsigned(b.tag);[self refresh];}
- (void)apply:(id)sender {(void)sender;if(_confirm.enabled)[NSApp stopModalWithCode:NSModalResponseOK];}
- (void)cancelOperation:(id)sender {(void)sender;[NSApp stopModalWithCode:NSModalResponseCancel];}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[NSApp stopModalWithCode:NSModalResponseCancel];return;}
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[NSControl class]]&&((NSControl*)v).enabled&&
           (![v isKindOfClass:[NSTextField class]]||((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    [NSApp stopModalWithCode:NSModalResponseCancel];
}
@end
