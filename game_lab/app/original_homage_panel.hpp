// SPDX-License-Identifier: MIT
#pragma once
#include "original_city_storage_panel.hpp"

namespace game_lab {
// Manual pp. 79, 84–86: one offering citywide per month. Preview only
// withdrawPlayerGiftGoods sources (not mills, cargo or the total HUD stock).
// The surface retains final authority and owns the unverified favor formula.
struct HomageOptions {
    std::vector<unsigned> heroes,items;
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
    if(religion.lastOfferingMonth==c.scenarioMonths){out.reason="本月已举行祭祀，下月可再次举行。";return out;}
    if(*c.populationTotal<100){out.reason="至少需要 100 名居民才能举行祭祀。";return out;}
    bool enabled=false;
    for(unsigned id=0;id<12;++id){
        const auto& w=religion.worship[id/3];
        if(!w.enabled||!religion.scenarioEnabled[id]||names.heroes[id].empty())continue;
        enabled=true;
        if(!originalBuildingStaffedHeroSanctuary(c,id/3))continue;
        for(const auto& e:w.entries)if(e.type==int(id)&&e.minimum<=e.maximum){out.heroes.push_back(id);break;}
    }
    if(out.heroes.empty()){
        out.reason=enabled?"需要相应的宗教建筑，且道路通达、有人工作。":"本关没有可祭祀的神明。";
        return out;
    }
    // Match each stock pool independently. Never use a surplus at a mill
    // or another type of depot to mask a missing debit balance.
    const auto& ledger=*figures.goods;
    std::array<std::array<uint64_t,27>,3> source{};
    std::array<bool,27> invalid{};
    for(const auto& [slot,b]:*figures.buildings){
        if(!slot||(b.alive!=1&&b.alive!=3)||(b.type!=54&&b.type!=58))continue;
        if(!b.storage||!b.storagePolicy||*b.storagePolicy>=ledger.policies.size())return out;
        for(const auto& bay:*b.storage){
            if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))return out;
            if(!bay.amount||bay.resource>26)continue;
            const auto r=bay.resource;
            const auto trade=ledger.policies[*b.storagePolicy].trade[r];
            if(b.type==58&&trade!=5&&trade!=7){invalid[r]=true;continue;}
            source[b.type==54?0:trade==5?1:2][r]+=bay.amount;
        }
    }
    const auto& prices=c.trade->partners[size_t(c.statistics->currentFaction)].basePrice;
    for(unsigned r=1;r<=26;++r){
        if(invalid[r]||source[0][r]>ledger.warehouse[r]||source[1][r]>ledger.trade5[r]||
           source[2][r]>ledger.trade7[r]||prices[r]<=0||names.goods[r].empty())continue;
        out.stock[r]=source[0][r]+source[1][r]+source[2][r];
        if(out.stock[r]>=100)out.items.push_back(r);
    }
    out.reason=out.items.empty()?"仓库或贸易站没有足够的可用祭品（至少 100 件）。":"";
    return out;
}
}
@interface OriginalHomagePanel : NSPanel
@property(nonatomic,readonly) unsigned hero,resource,quantity;
@property(nonatomic,readonly) NSTextField* preview;
@property(nonatomic,readonly) ImperialChromeButton* confirm,*cancel;
- (instancetype)initWithCity:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names;
@end

@implementation OriginalHomagePanel {
    game_lab::HomageOptions _options;
    NSMutableArray<ImperialChromeButton*> *_heroes,*_goods,*_sizes;
    NSString *_heroName,*_itemName;
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithCity:(const game_lab::OriginalCombinedState*)city names:(const game_lab::MissionGoalNames&)names {
    const auto options=game_lab::cityHomageOptions(city,names);
    const BOOL blocked=options.heroes.empty()||(!options.reason.empty()&&!options.items.empty());
    const CGFloat height=blocked?174:342+34*((options.heroes.size()+3)/4);
    const NSRect frame=NSMakeRect(0,0,552,height);
    if(!(self=[super initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]))return nil;
    _options=options;_hero=12;
    self.title=@"举行祭祀";self.releasedWhenClosed=NO;self.hasShadow=YES;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];self.contentView=body;
    storageLabel(body,self.title,NSMakeRect(20,height-40,512,26),NSTextAlignmentCenter,19,YES);
    NSView* titleRule=[[NSView alloc] initWithFrame:NSMakeRect(24,height-46,504,1)];
    titleRule.wantsLayer=YES;
    titleRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.48].CGColor;
    [body addSubview:titleRule];

    _cancel=storageButton(body,blocked?@"关闭":@"取消",NSMakeRect(blocked?228:312,15,96,32),self,@selector(cancelOperation:),@"返回城市");
    _cancel.keyEquivalent=@"\e";
    if(blocked)_cancel.prominent=YES;
    NSView* previewWell=OriginalAdvisorMakeCardWell(NSMakeRect(24,blocked?66:54,504,30),0.78);
    [body addSubview:previewWell];
    _preview=storageLabel(body,@"",NSMakeRect(28,blocked?69:57,496,24),NSTextAlignmentCenter,13.5,YES);
    if(blocked){
        _preview.stringValue=[NSString stringWithUTF8String:_options.reason.c_str()];
        return self;
    }
    _heroes=[NSMutableArray array];_goods=[NSMutableArray array];_sizes=[NSMutableArray array];
    NSTextField* heroHeader=storageLabel(body,@"选择神明　·　全城每月限一次",NSMakeRect(24,height-72,504,21),NSTextAlignmentLeft,13.5,YES);
    heroHeader.textColor=OriginalAdvisorGoldTextColor();
    for(unsigned id_:_options.heroes){
        const auto i=_heroes.count;
        NSString* name=[NSString stringWithUTF8String:names.heroes[id_].c_str()];
        auto* b=storageButton(body,name,NSMakeRect(24+127*(i%4),height-105-34*(i/4),122,30),self,@selector(pickHero:),name);
        b.tag=id_;b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-hero-%u",id_];[_heroes addObject:b];
    }
    NSTextField* goodHeader=storageLabel(body,@"祭品与可用存量",NSMakeRect(24,246,240,21),NSTextAlignmentLeft,13.5,YES);
    goodHeader.textColor=OriginalAdvisorGoldTextColor();
    NSTextField* sizeHeader=storageLabel(body,@"祭祀规模",NSMakeRect(305,246,210,21),NSTextAlignmentLeft,13.5,YES);
    sizeHeader.textColor=OriginalAdvisorGoldTextColor();
    auto* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,92,258,148)];
    scroll.hasVerticalScroller=options.items.size()>4;
    scroll.autohidesScrollers=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
    scroll.borderType=NSNoBorder;
    scroll.drawsBackground=YES;
    scroll.backgroundColor=OriginalAdvisorLacquerWellColor();
    scroll.contentView.backgroundColor=OriginalAdvisorLacquerWellColor();
    scroll.wantsLayer=YES;
    scroll.layer.cornerRadius=4.0;
    scroll.layer.borderWidth=1.0;
    scroll.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.38].CGColor;
    const CGFloat h=std::max<CGFloat>(148,37*options.items.size());
    auto* list=[[NSView alloc] initWithFrame:NSMakeRect(0,0,scroll.contentSize.width,h)];
    scroll.documentView=list;[body addSubview:scroll];
    for(unsigned r:_options.items){
        NSString* name=[NSString stringWithUTF8String:names.goods[r].c_str()];
        NSString* label=[NSString stringWithFormat:@"%@　%@ 件",name,@(_options.stock[r])];
        auto* b=storageButton(list,label,NSMakeRect(6,h-35-37*_goods.count,scroll.contentSize.width-12,32),self,@selector(pickGood:),label);
        b.tag=r;b.identifier=name;b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-good-%u",r];[_goods addObject:b];
    }
    if(options.items.empty())storageLabel(list,@"暂无可用祭品",NSMakeRect(4,h-47,232,30),NSTextAlignmentCenter,13);
    [list scrollPoint:NSMakePoint(0,h-148)];
    for(unsigned n:{100u,200u,400u}){
        NSString* label=[NSString stringWithFormat:@"%@　%u 件",(@[@"小",@"中",@"大"])[_sizes.count],n];
        auto* b=storageButton(body,label,NSMakeRect(305,204-52*_sizes.count,223,36),self,@selector(pickSize:),label);
        b.tag=n;b.accessibilityIdentifier=[NSString stringWithFormat:@"homage-size-%u",n];[_sizes addObject:b];
    }
    NSTextField* footNote=storageLabel(body,@"祭品从仓库或贸易站扣除。",NSMakeRect(25,20,275,22),NSTextAlignmentLeft,12.5);
    footNote.textColor=OriginalAdvisorDimGoldColor();
    _confirm=storageButton(body,self.title,NSMakeRect(418,15,110,32),self,@selector(apply:),self.title);
    _confirm.prominent=YES;
    _confirm.keyEquivalent=@"\r";
    [self refresh];return self;
}
- (void)refresh {
    for(NSButton* b in _heroes)b.state=b.tag==_hero;
    for(NSButton* b in _goods){b.enabled=_hero<12;b.state=b.tag==_resource;}
    for(NSButton* b in _sizes){b.enabled=_resource&&_options.stock[_resource]>=uint64_t(b.tag);b.state=b.tag==_quantity;}
    _confirm.enabled=_hero<12&&_resource&&_quantity&&_quantity<=_options.stock[_resource];
    if(_options.items.empty())_preview.stringValue=@(_options.reason.c_str());
    else if(!_confirm.enabled)_preview.stringValue=_hero==12?@"请选择神明":!_resource?@"请选择祭品":@"请选择祭祀规模";
    else _preview.stringValue=[NSString stringWithFormat:@"向%@献上%@ %u 件　·　存量 %@ → %@ 件",
        _heroName,_itemName,_quantity,@(_options.stock[_resource]),@(_options.stock[_resource]-_quantity)];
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
