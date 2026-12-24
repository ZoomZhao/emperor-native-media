// SPDX-License-Identifier: MIT
#pragma once
#import <AppKit/AppKit.h>
#include "../original_player_building.hpp"
#include "map_surface.hpp"
#include "original_mission_goals_view.hpp"
#include "original_advisors_panel.hpp"
#include "original_build_palette.hpp"

// Emperor Manual p. 59: stock is measured in units, limits in loads. Chinese
// labels follow EmperorText 4386–4397. No artwork is inferred from the manual.
namespace game_lab {
struct StoragePanelItem {
    unsigned resource;
    std::string name;
    uint64_t units;
    uint8_t order;
    int limit;
    bool listed,bound;
    bool canGet=false;
    std::optional<unsigned> space;
};
// Arrival at this store, not a promise of dispatch or a reachable route.
// Mirror originalFigureWarehouseDeliver's gates before the pending order
// and limit. Do not simulate a delivery: exhaustion can return zero even
// after mutating a prefix of the bays and shared stock.
inline std::optional<unsigned> storageAdmissionSpace(const OriginalFigureBuildingLink& b,unsigned r){
    if(!r||r>27||(b.type!=54&&(b.type!=53||r>9))||!b.storage||b.storage->size()!=8||
       !b.storagePolicy||b.workers<0)return std::nullopt;
    unsigned space=0;
    for(const auto& bay:*b.storage){
        if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))return std::nullopt;
        // A zero-quantity bay can still have an assigned type.
        if(!bay.resource||bay.resource==r)space+=bay.capacity-bay.amount;
    }
    return (b.alive==1||b.alive==3)&&b.workers&&!b.suppress?space:0u;
}
inline NSString* storageAdmissionPreview(std::optional<unsigned> space,uint64_t stock,uint8_t mode,int limit){
    if(!space||mode>3||limit<0||limit>3200||!originalPlayerStationLimitValid(unsigned(limit)))return @"—";
    if((mode!=0&&mode!=2)||stock>=unsigned(limit))return @"0";
    return @(std::min(*space,unsigned(limit)-unsigned(stock))).stringValue;
}
// Scope this message to *new* storage Get/Empty carts. A workshop
// supplier has a different staffing gate; a cart already out keeps moving.
// The working switch changes inputs.laborDisabled immediately, even before
// the next employment pass releases the workers. Do not infer it from them.
inline NSString* storageDispatchStatus(const OriginalBuildingUpdateState& target,const OriginalBuildingUpdateContext* c){
    const auto slot=target.building.slot;
    const auto& i=target.inputs;
    NSMutableArray* blocked=[NSMutableArray array],*notes=[NSMutableArray array];
    if(i.laborDisabled)[blocked addObject:@"已停工"];
    if(c&&c->poolRoadSelected&&c->poolRoadSelected->count(slot)){
        // The dispatch exit is not the fallback perimeter used by stock
        // accounting. City entrance reachability is a separate observation.
        if(!c->poolRoadSelected->at(slot))[blocked addObject:@"派车口未接道路，请在建筑边缘直接铺一格道路"];
        else if(c->poolRoadReachable&&c->poolRoadReachable->count(slot)&&!c->poolRoadReachable->at(slot))
            [notes addObject:@"道路未连通城市入口"];
    }else [notes addObject:@"道路状态不明"];
    if(!i.laborDisabled){
        if(!i.workers)[blocked addObject:@"无工人"];
        else if(i.workers<0||!c||!c->employmentModel||!c->employmentModel->count(target.building.type)||
                c->employmentModel->at(target.building.type)<=0)[notes addObject:@"用工需求不明"];
        else if(int(i.workers)*100/c->employmentModel->at(target.building.type)<50)
            [blocked addObject:@"工人不足一半"];
    }
    if(blocked.count)[notes insertObject:[@"获取／清空暂停派车：" stringByAppendingString:
        [blocked componentsJoinedByString:@"、"]] atIndex:0];
    return [notes componentsJoinedByString:@"　"];
}
// Inspector towers and watchtowers use the same cached hook exit as mills.
// Keep the inspection text explicit so a staffed tower does not look idle
// when its dispatch gate is the actual blocker.
inline NSString* serviceDispatchStatus(size_t slot,unsigned type,const OriginalCombinedState& city){
    NSString* worker=nil;unsigned figureType=0;
    switch(type){
        case 72:worker=@"水夫";figureType=28;break;
        case 207:worker=@"草药医生";figureType=30;break;
        case 211:worker=@"音乐家";figureType=34;break;
        case 124:worker=@"巡检员";figureType=39;break;
        case 127:worker=@"守卫";figureType=29;break;
        case 214:case 215:worker=@"祭司";figureType=35;break;
        case 33:worker=@"运货车";figureType=19;break;
        default:return @"";
    }
    const auto* context=city.buildingContext?&*city.buildingContext:nullptr;
    if(!context||!context->poolRoadSelected||!context->poolRoadSelected->count(slot))
        return [NSString stringWithFormat:@"%@状态不明：道路接入状态未读取。",worker];
    if(!context->poolRoadSelected->at(slot))
        return [NSString stringWithFormat:@"%@未派出：派车口未接道路，请在建筑边缘直接铺一格道路。",worker];
    if(context->poolRoadReachable&&context->poolRoadReachable->count(slot)&&
       !context->poolRoadReachable->at(slot))
        return [NSString stringWithFormat:@"派车口已接道路，但道路未连通城市入口。%@仍可在本地待命。",worker];
    const auto* links=city.figures.buildings?&*city.figures.buildings:nullptr;
    if(links){
        const auto found=links->find(slot);
        if(found==links->end())return [NSString stringWithFormat:@"道路已接入，%@待命。",worker];
        const auto live=[&](int figure)->bool{
            if(figure<=0)return false;
            const auto f=city.figures.figures.find(size_t(figure));
            return f!=city.figures.figures.end()&&f->second.alive==1&&
                f->second.owner==int(slot)&&f->second.type==figureType;
        };
        if(live(found->second.primaryFigure)||live(found->second.secondaryFigures[0])||
           live(found->second.secondaryFigures[1]))
            return [NSString stringWithFormat:@"%@已派出。",worker];
    }
    return [NSString stringWithFormat:@"道路已接入，%@待命。",worker];
}
// Mirror the registration checks in original_figure_update.hpp. A market
// buyer can visit the same bay, but is not a cart owned by this building.
inline NSString* storageCartState(const OriginalFigureUpdateContext& c,size_t owner,
        const OriginalFigureBuildingLink* home,const MissionGoalNames& names,int slot,int type){
    if(!home||!owner||home->alive!=1||(home->type!=53&&home->type!=54))return nil;
    if(type==21){
        if(home->primaryFigure!=slot&&home->secondaryFigures[1]!=slot)return nil;
    }else if(type!=22||home->type!=54||home->secondaryFigures[0]!=slot)return nil;
    if(slot<=0)return nil;
    const auto it=c.figures.find(size_t(slot));if(it==c.figures.end())return nil;
    const auto& f=it->second;
    if(f.alive!=1||f.slot!=size_t(slot)||f.owner<=0||size_t(f.owner)!=owner||f.type!=type||f.amount<0)
        return nil;
    auto item=[&](unsigned r){return [NSString stringWithUTF8String:names.commodity(r).c_str()];};
    auto loaded=[&](NSString* state)->NSString*{
        if(!f.amount||!f.subtype||f.subtype>27)return nil;
        return [NSString stringWithFormat:@"%@　%@ %d 件",state,item(f.subtype),f.amount];
    };
    if(type==22){
        if(f.action==7||f.action==8)return loaded(@"运货员正在供货");
        if(f.action==9&&!f.amount)return @"运货员正在空车返回";
        if(f.action==6&&f.amount)return loaded(@"运货员正在等候供货");
        return nil;
    }
    if(f.action>=storageEmptyWaiting&&f.action<=storageEmptyArrival){
        if(f.resource||f.amount>100||!originalStorageGetResource(home->type,f.subtype))return nil;
        if(f.action==storageEmptyWaiting&&!f.delivery){
            // The initial dispatch also starts in Waiting, before the
            // first lookup. Never infer a refusal from the action alone.
            if(c.goods&&c.buildings&&c.passability&&c.cropBase&&c.passability->cells.size()==51984&&
               f.cell<c.passability->cells.size()&&!originalStorageEmptyTarget(f,c))
                return loaded(@"运货员载货等候：暂无可到达的接收方");
            return loaded(@"运货员载货等候接收方");
        }
        if(f.delivery>0&&f.delivery!=f.owner)return loaded(@"运货员正在送货");
        return nil;
    }
    if(f.action==9&&!f.amount)return @"运货员正在空车返回";
    if(!originalStorageGetResource(home->type,f.resource))return nil;
    if((f.action==11||f.action==12)&&!f.amount&&f.delivery>0&&f.delivery!=f.owner)
        return [NSString stringWithFormat:@"运货员正在取货　%@",item(f.resource)];
    if(f.amount&&f.subtype==f.resource){
        if(!f.delivery&&f.x==f.homeX&&f.y==f.homeY&&f.watchCoverage==1&&(f.action==6||f.action==10))
            return loaded(@"运货员载货等候本处卸货");
        if(f.action==10)return loaded(@"运货员正在载货返回");
    }
    if(f.action==14&&f.resource==25&&!f.amount)return @"运货员准备取货";
    if(f.action==6&&!f.amount)return @"运货员正在寻找货源";
    return nil;
}
inline NSArray<NSString*>* storageCartLines(const OriginalFigureUpdateContext& c,size_t owner,
        const OriginalFigureBuildingLink* home,const MissionGoalNames& names,bool showIdle=true){
    NSString* unknown=@"运货员状态不明";
    if(!home||!owner||home->alive!=1||(home->type!=53&&home->type!=54))return @[unknown];
    auto describe=[&](int slot,int type)->NSString*{
        return storageCartState(c,owner,home,names,slot,type)?:unknown;
    };
    NSMutableArray* lines=[NSMutableArray array];
    if(home->primaryFigure)[lines addObject:describe(home->primaryFigure,21)];
    if(home->secondaryFigures[1]&&home->secondaryFigures[1]!=home->primaryFigure)
        [lines addObject:describe(home->secondaryFigures[1],21)];
    if(home->type==54&&home->secondaryFigures[0])[lines addObject:describe(home->secondaryFigures[0],22)];
    if(!lines.count){
        NSString* ready=home->type==54?@"运货员正在等待你的命令.":@"运货员待命";
        [lines addObject:showIdle&&home->workers>0?ready:@"本处尚未出车"];
    }
    return lines;
}
}
static inline NSTextField* storageLabel(NSView* parent,NSString* text,NSRect frame,
        NSTextAlignment alignment,CGFloat size,BOOL heading=NO){
    NSTextField* label=[NSTextField labelWithString:text];
    label.frame=frame;label.alignment=alignment;label.font=OriginalAdvisorFont(size,heading);
    label.textColor=heading?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
    label.lineBreakMode=NSLineBreakByTruncatingTail;
    ImperialInstallCenteredCell(label,0.0);
    [parent addSubview:label];return label;
}
// Warehouse orders are text on the panel. A small bevel marks each
// limit arrow, while the whole 21-point cell remains clickable.
@interface StorageCommand : ImperialChromeButton
@property(nonatomic) BOOL warehouseText;
@property(nonatomic) BOOL accepted;
@property(nonatomic) NSInteger triangle;
@end
@implementation StorageCommand
- (void)drawRect:(NSRect)dirty {
    if(!self.warehouseText){[super drawRect:dirty];return;}
    const bool down=_pressed||self.highlighted;
    const CGFloat y=std::floor(NSMidY(self.bounds))-down,x=std::floor(NSMidX(self.bounds));
    NSColor* gold=[NSColor colorWithSRGBRed:1 green:.84 blue:.27 alpha:1];
    NSColor* tint=!self.enabled?OriginalAdvisorDimGoldColor():
        (_hovered||down||self.accepted?gold:OriginalAdvisorIvoryColor());
    if(self.triangle){
        const CGFloat d=self.isFlipped?-self.triangle:self.triangle;
        NSBezierPath* path=[NSBezierPath bezierPath];
        [path moveToPoint:NSMakePoint(x-7,y-4*d)];
        [path lineToPoint:NSMakePoint(x+7,y-4*d)];
        [path lineToPoint:NSMakePoint(x,y+5*d)];[path closePath];
        [[NSColor colorWithWhite:0 alpha:down?.65:.28] setFill];[path fill];
        [[tint colorWithAlphaComponent:self.enabled&&_hovered?1:.58] setStroke];[path stroke];
        return;
    }
    NSDictionary* attrs=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:tint};
    const NSSize size=[self.title sizeWithAttributes:attrs];
    [self.title drawAtPoint:NSMakePoint(floor(x-size.width/2),floor(y-size.height/2)) withAttributes:attrs];
}
@end

static inline StorageCommand* storageButton(NSView* parent,NSString* title,NSRect frame,
        id target,SEL action,NSString* label){
    auto* button=[[StorageCommand alloc] initWithFrame:frame];
    button.title=title;button.chromeFontSize=14;button.target=target;button.action=action;
    button.accessibilityLabel=label;button.toolTip=label;[parent addSubview:button];return button;
}

@interface OriginalStorageRow : NSView
@property(nonatomic) NSInteger rowIndex;
@property(nonatomic,readonly) unsigned resource;
@property(nonatomic,readonly) uint8_t mode;
@property(nonatomic,readonly) int limit;
@property(nonatomic,readonly) NSTextField* stock;
@property(nonatomic,readonly) NSTextField* admission;
@property(nonatomic,readonly) NSTextField* limitNotice;
@property(nonatomic,readonly) NSTextField* loads;
@property(nonatomic,readonly) StorageCommand* order;
@property(nonatomic,readonly) StorageCommand* down;
@property(nonatomic,readonly) StorageCommand* up;
@property(nonatomic,readonly) StorageCommand* restore;
@property(nonatomic,copy) void (^onDraftChange)(void);
- (instancetype)initWithItem:(const game_lab::StoragePanelItem&)item;
- (void)useWarehouseLayoutWithIcon:(NSImage*)icon;
- (void)refuse;
- (BOOL)changed;
@end

@implementation OriginalStorageRow {
    bool _canGet;
    std::optional<unsigned> _space;
    uint64_t _units;
    uint8_t _initialMode;
    int _initialLimit;
    NSString* _name;
    NSString* _readOnly;
    NSTextField* _commodity;
}
- (instancetype)initWithItem:(const game_lab::StoragePanelItem&)item {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,592,36)]))return nil;
    _canGet=item.canGet;_resource=item.resource;_initialMode=_mode=item.order;_initialLimit=_limit=item.limit;
    _name=[NSString stringWithUTF8String:item.name.c_str()];
    self.accessibilityIdentifier=[NSString stringWithFormat:@"storage-row-%u",_resource];
    _stock=storageLabel(self,@(item.units).stringValue,NSMakeRect(0,7,69,21),NSTextAlignmentRight,14);
    _stock.font=OriginalAdvisorDigitFont(14);
    _space=item.space;_units=item.units;
    _admission=storageLabel(self,@"",NSMakeRect(80,7,66,21),NSTextAlignmentRight,14);
    _admission.font=OriginalAdvisorDigitFont(14);
    _admission.toolTip=@"按本页设置预览货到时可收的件数，受工人、接收状态、存储限制及同类或空货格约束。";
    _admission.accessibilityIdentifier=[NSString stringWithFormat:@"storage-admission-%u",_resource];
    _commodity=storageLabel(self,_name,NSMakeRect(169,7,116,21),NSTextAlignmentLeft,14);
    _commodity.toolTip=_name;
    _limitNotice=storageLabel(self,@"",NSMakeRect(4,1,278,15),NSTextAlignmentCenter,12,YES);
    _limitNotice.accessibilityIdentifier=[NSString stringWithFormat:@"storage-over-limit-%u",_resource];
    _order=storageButton(self,@"",NSMakeRect(288,4,90,28),self,@selector(changeOrder:),_name);
    // Never substitute the closest ladder value for a stored signed limit.
    if(_limit<0||_limit>3200||!game_lab::originalPlayerStationLimitValid(unsigned(_limit))){
        NSString* reason=_limit<0?@"限额为负":_limit>3200?@"超过 32 担":@"不在可选档位";
        _readOnly=[NSString stringWithFormat:@"只读：旧档限额 %d 件，%@",_limit,reason];
    }else if(_mode>3)_readOnly=[NSString stringWithFormat:@"只读：不支持存档中的定货方式 %u",unsigned(_mode)];
    else if(!item.listed)_readOnly=@"只读：本建筑不能设置该物资";
    else if(!item.bound)_readOnly=@"只读：无法核对本建筑的存储记录";
    _order.enabled=!_readOnly;
    _loads=storageLabel(self,@"",NSMakeRect(387,7,55,21),NSTextAlignmentCenter,14);
    _loads.font=OriginalAdvisorDigitFont(_readOnly?12:14);
    _loads.toolTip=_readOnly;
    _down=storageButton(self,@"▼",NSMakeRect(446,4,33,28),self,@selector(step:),
        [_name stringByAppendingString:@"：降低存储限制"]);
    _up=storageButton(self,@"▲",NSMakeRect(482,4,33,28),self,@selector(step:),
        [_name stringByAppendingString:@"：提高存储限制"]);
    _restore=storageButton(self,@"恢复本行",NSMakeRect(523,4,64,28),self,@selector(restoreRow:),
        [_name stringByAppendingString:@"：恢复打开面板时的定货方式和存储限制"]);
    _restore.chromeFontSize=12;
    _restore.accessibilityIdentifier=[NSString stringWithFormat:@"storage-restore-%u",_resource];
    [self refresh];return self;
}
- (void)useWarehouseLayoutWithIcon:(NSImage*)icon {
    if(_units&&icon){
        NSImageView* image=[NSImageView imageViewWithImage:icon];
        image.frame=NSMakeRect(2,0,21,20);
        image.imageScaling=NSImageScaleProportionallyUpOrDown;
        image.accessibilityLabel=_name;[self addSubview:image];
    }
    _stock.frame=NSMakeRect(32,0,48,20);_stock.alignment=NSTextAlignmentLeft;
    _commodity.frame=NSMakeRect(82,0,96,20);
    _admission.frame=NSMakeRect(142,0,52,20);
    _admission.hidden=YES;
    _order.frame=NSMakeRect(201,0,90,20);
    _loads.frame=NSMakeRect(300,0,53,20);_loads.alignment=NSTextAlignmentRight;
    _down.frame=NSMakeRect(360,0,19,20);
    _up.frame=NSMakeRect(379,0,19,20);
    _restore.frame=NSMakeRect(408,0,46,20);
    _restore.title=@"恢复";
    _down.triangle=-1;_up.triangle=1;
    _order.warehouseText=_down.warehouseText=_up.warehouseText=_restore.warehouseText=YES;
    for(NSTextField* cell in @[_stock,_loads,_commodity]){
        cell.font=panelFont(12);shadowCityPanelLabel(cell);
    }
    [self refresh];
}
- (void)refresh {
    NSString* const titles[]={@"接受",@"不接受",@"获取",@"清空"};
    _order.title=_mode<4?titles[_mode]:@"不可用";
    _order.accessibilityLabel=[NSString stringWithFormat:@"%@：%@",_name,_order.title];
    if(!_order.enabled)_order.toolTip=_readOnly;
    else if(_canGet)_order.toolTip=_limit>0?@"接受 → 获取 → 清空 → 不接受。清空时有存货才会派车。":
        @"提高存储限制后可选择获取。清空时有存货才会派车。";
    else _order.toolTip=@"切换接受／不接受。";
    _admission.stringValue=game_lab::storageAdmissionPreview(_space,_units,_mode,_limit);
    _admission.accessibilityLabel=[NSString stringWithFormat:@"%@：到货可收 %@ 件",_name,_admission.stringValue];
    // This is a policy preview, not a clearance or a cart movement.
    const bool over=_order.enabled&&_space&&_units>unsigned(_limit);
    _limitNotice.hidden=!over&&!_readOnly;
    _limitNotice.stringValue=_readOnly?:(!over?@"":(_mode==3?@"超限：停止收货，已选清空转运":@"超限：保留存货，停止收货"));
    _limitNotice.accessibilityLabel=[NSString stringWithFormat:@"%@：%@",_name,_limitNotice.stringValue];
    for(NSTextField* cell in @[_stock,_admission,_commodity]){
        NSRect f=cell.frame;f.origin.y=_limitNotice.hidden?7:16;f.size.height=_limitNotice.hidden?21:19;cell.frame=f;
    }
    if(_order.warehouseText){
        for(NSTextField* cell in @[_stock,_admission,_commodity]){
            NSRect f=cell.frame;f.origin.y=_limitNotice.hidden?0:16;f.size.height=20;cell.frame=f;
        }
        _order.accepted=_mode==0||_mode==2;
        _loads.textColor=_order.accepted?[NSColor colorWithSRGBRed:1 green:.84 blue:.27 alpha:1]:OriginalAdvisorIvoryColor();
        _order.needsDisplay=YES;
        _stock.toolTip=_commodity.toolTip=[NSString stringWithFormat:@"%@　存量 %llu 件　可收 %@ 件",
            _name,(unsigned long long)_units,_admission.stringValue];
        _stock.accessibilityHelp=_stock.toolTip;
        _stock.textColor=_commodity.textColor=_units?
            [NSColor colorWithSRGBRed:1 green:.84 blue:.27 alpha:1]:OriginalAdvisorIvoryColor();
        [_order.superview.superview setNeedsLayout:YES];
    }
    _loads.stringValue=[NSString stringWithFormat:@"%g",_limit/100.0];
    const bool adjustable=_order.enabled&&(_mode<=1||(_mode==2&&_canGet));
    _down.enabled=adjustable&&_limit>(_mode==2?100:0);
    _up.enabled=adjustable&&_limit<3200;
    _restore.enabled=_order.enabled&&[self changed];
    _restore.hidden=!_restore.enabled;
    if(_onDraftChange)_onDraftChange();
}
- (void)restoreRow:(id)sender {
    (void)sender;if(!_restore.enabled)return;
    // A local edit, not a second transaction or a default policy.
    _mode=_initialMode;_limit=_initialLimit;[self refresh];
}
- (void)changeOrder:(id)sender {
    (void)sender;if(!_order.enabled)return;
    // Xia II: the order cycles even with no workers and no stock.
    // Unsupported goods keep the two-mode intake control.
    if(_mode==0)_mode=!_canGet?1:(_limit>0?2:3);
    else if(_mode==2&&_canGet)_mode=3;
    else if(_mode==3)_mode=1;
    else _mode=0;
    [self refresh];
}
- (void)refuse {if(_order.enabled){_mode=1;[self refresh];}}
- (void)step:(NSButton*)sender {
    // Original Chinese video confirms mill 32→28→24→20→16.
    // HYPOTHESIS(storage-panel-steps): the rest still shares the admitted
    // native warehouse ladder, without a full original sweep of both types.
    if(!sender.enabled)return;
    if(sender==_up)_limit+=_limit<1200?100:400;
    else if(sender==_down)_limit-=_limit<=1200?100:400;
    [self refresh];
}
- (BOOL)changed {return _mode!=_initialMode||_limit!=_initialLimit;}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(_order.warehouseText)return;
    if(self.rowIndex%2==1){
        [[NSColor colorWithCalibratedRed:0.20 green:0.13 blue:0.06 alpha:0.22] setFill];
        NSRectFillUsingOperation(self.bounds,NSCompositingOperationSourceOver);
    }
    [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.12] setFill];
    NSRectFillUsingOperation(NSMakeRect(4.0,0.0,MAX(0.0,NSWidth(self.bounds)-8.0),1.0),
                             NSCompositingOperationSourceOver);
}
@end

@interface StorageList : NSView
@property(nonatomic) CGFloat minimumHeight;
@end
@implementation StorageList
- (BOOL)isFlipped {return YES;}
- (void)layout {
    CGFloat y=0;
    for(OriginalStorageRow* row in self.subviews){
        CGFloat h=row.limitNotice.hidden?20:36;
        row.frame=NSMakeRect(0,y,NSWidth(self.bounds),h);y+=h;
    }
    if(NSHeight(self.frame)!=MAX(y,_minimumHeight))[self setFrameSize:NSMakeSize(NSWidth(self.frame),MAX(y,_minimumHeight))];
    [super layout];
}
@end

@interface OriginalStoragePanel : NSPanel
@property(nonatomic,copy) void (^onTopicHelp)(void);
@property(nonatomic,readonly) ImperialChromeButton* help;
@property(nonatomic,readonly) BOOL warehouseLayout;
- (void)showWarehouseWithUnits:(uint64_t)total capacity:(uint64_t)capacity workers:(int)workers
    needed:(int)needed stopped:(BOOL)stopped art:(CityPanelArt*)art icons:(NSDictionary<NSNumber*,NSImage*>*)icons;
@property(nonatomic,readonly) NSArray<OriginalStorageRow*>* rows;
@property(nonatomic,readonly) ImperialChromeButton* rejectAll;
@property(nonatomic,readonly) ImperialChromeButton* confirm;
@property(nonatomic,readonly) ImperialChromeButton* cancel;
@property(nonatomic,readonly) NSTextField* summary;
@property(nonatomic,readonly) NSTextField* carts;
@property(nonatomic,readonly) NSTextField* dispatchStatus;
- (void)applyPanelArt:(CityPanelArt*)art;
- (instancetype)initWithTitle:(NSString*)title summary:(NSString*)summary carts:(NSArray<NSString*>*)carts
    dispatch:(NSString*)dispatch
    items:(const std::vector<game_lab::StoragePanelItem>&)items;
- (std::vector<game_lab::AppStorageIntakeChange>)changes;
@end

@implementation OriginalStoragePanel
- (void)applyPanelArt:(CityPanelArt*)art {
    if(!art)return;
    ((OriginalAdvisorBackdropView*)self.contentView).art=art;
    for(OriginalStorageRow* row in _rows){
        bindCityPanelButton(row.down,art,604);
        bindCityPanelButton(row.up,art,600);
    }
    if(bindCityPanelButton(_confirm,art,545))
        _confirm.frame=NSMakeRect(NSWidth(self.contentView.bounds)-36,13,24,24);
    if(!_cancel.hidden)_cancel.frameOrigin=NSMakePoint(NSWidth(self.contentView.bounds)-150,11);
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithTitle:(NSString*)title summary:(NSString*)summary carts:(NSArray<NSString*>*)carts
    dispatch:(NSString*)dispatch
    items:(const std::vector<game_lab::StoragePanelItem>&)items {
    const CGFloat cartHeight=22*carts.count,dispatchHeight=dispatch.length?22:0;
    const CGFloat rowHeight=36;
    const CGFloat visible=rowHeight*std::clamp<size_t>(items.size(),1,9),width=648,height=visible+188+cartHeight+dispatchHeight;
    const NSRect bounds=NSMakeRect(0,0,width,height);
    if(!(self=[super initWithContentRect:bounds styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=title;self.hasShadow=YES;self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.accessibilityIdentifier=@"city-storage-controls";
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:bounds];self.contentView=body;
    storageLabel(body,title,NSMakeRect(16,height-40,width-32,28),NSTextAlignmentCenter,20,YES);
    NSView* titleRule=[[NSView alloc] initWithFrame:NSMakeRect(20,height-45,width-40,1)];
    titleRule.wantsLayer=YES;
    titleRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.48].CGColor;
    [body addSubview:titleRule];

    const CGFloat infoTop=height-50;
    const CGFloat infoH=23+cartHeight+dispatchHeight+8;
    NSView* infoWell=OriginalAdvisorMakeCardWell(NSMakeRect(20,infoTop-infoH,width-40,infoH),0.72);
    [body addSubview:infoWell];

    _summary=storageLabel(body,summary,NSMakeRect(24,height-75,width-48,22),NSTextAlignmentCenter,13.5);
    _carts=storageLabel(body,[carts componentsJoinedByString:@"\n"],NSMakeRect(24,height-75-cartHeight,width-48,cartHeight),
        NSTextAlignmentCenter,13,YES);
    _carts.maximumNumberOfLines=carts.count;_carts.cell.wraps=YES;
    _carts.accessibilityIdentifier=@"storage-owned-carts";
    _dispatchStatus=storageLabel(body,dispatch,NSMakeRect(24,height-75-cartHeight-dispatchHeight,width-48,dispatchHeight),
        NSTextAlignmentCenter,13);
    _dispatchStatus.hidden=!dispatch.length;_dispatchStatus.accessibilityIdentifier=@"storage-dispatch-status";
    _dispatchStatus.toolTip=dispatch;
    storageLabel(body,@"存量（件）",NSMakeRect(15,height-cartHeight-dispatchHeight-102,86,20),NSTextAlignmentCenter,12.5,YES);
    storageLabel(body,@"可收（件）",NSMakeRect(96,height-cartHeight-dispatchHeight-102,86,20),NSTextAlignmentCenter,12.5,YES);
    storageLabel(body,@"物资",NSMakeRect(189,height-cartHeight-dispatchHeight-102,100,20),NSTextAlignmentLeft,12.5,YES);
    storageLabel(body,@"定货方式",NSMakeRect(308,height-cartHeight-dispatchHeight-102,90,20),NSTextAlignmentCenter,12.5,YES);
    storageLabel(body,@"存储限制（担）",NSMakeRect(401,height-cartHeight-dispatchHeight-102,137,20),NSTextAlignmentCenter,12.5,YES);
    auto* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(20,86,width-40,visible)];
    scroll.hasVerticalScroller=items.size()>9;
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
    const CGFloat total=rowHeight*std::max<size_t>(items.size(),1);
    auto* document=[[NSView alloc] initWithFrame:NSMakeRect(0,0,scroll.contentSize.width,total)];
    scroll.documentView=document;[body addSubview:scroll];
    NSMutableArray<OriginalStorageRow*>* rows=[NSMutableArray array];
    BOOL all=YES,any=NO;
    for(const auto& item:items){
        auto* row=[[OriginalStorageRow alloc] initWithItem:item];
        row.rowIndex=NSInteger(rows.count);
        row.frame=NSMakeRect(0,total-rowHeight*(rows.count+1),scroll.contentSize.width,rowHeight);
        [document addSubview:row];
        [rows addObject:row];any|=row.order.enabled;all&=row.order.enabled;
    }
    _rows=[rows copy];
    if(!rows.count)storageLabel(document,@"暂无可列出的物资。",NSMakeRect(4,4,432,26),NSTextAlignmentCenter,14);
    [document scrollPoint:NSMakePoint(0,total-visible)];
    NSTextField* unitNote=storageLabel(body,@"1 担 = 100 件　可收量按本页设置预览，空格共用不可相加",NSMakeRect(22,52,410,22),NSTextAlignmentLeft,12.5);
    unitNote.textColor=OriginalAdvisorDimGoldColor();
    _rejectAll=storageButton(body,@"×  全部不接受",NSMakeRect(width-160,48,140,29),self,
        @selector(rejectAllRows:),@"仅本建筑全部不接受，保留现有存量和存储限制");
    _rejectAll.chromeFontSize=13;
    // Do not turn a partial/legacy policy into a misleading all-rows command.
    _rejectAll.enabled=any&&all;
    NSView* footerRule=[[NSView alloc] initWithFrame:NSMakeRect(20,44,width-40,1)];
    footerRule.wantsLayer=YES;
    footerRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.25].CGColor;
    [body addSubview:footerRule];
    _confirm=storageButton(body,any?@"确定":@"关闭",NSMakeRect(width-116,11,96,30),self,@selector(apply:),@"确定");
    _confirm.prominent=YES;
    _cancel=storageButton(body,@"取消",NSMakeRect(width-222,11,96,30),self,@selector(cancelOperation:),@"取消修改");
    _cancel.hidden=!any;_confirm.keyEquivalent=@"\r";_cancel.keyEquivalent=@"\e";
    return self;
}
- (void)openHelp:(id)sender {
    (void)sender;
    if(_onTopicHelp)_onTopicHelp();
}
- (void)showWarehouseWithUnits:(uint64_t)total capacity:(uint64_t)capacity workers:(int)workers
    needed:(int)needed stopped:(BOOL)stopped art:(CityPanelArt*)art icons:(NSDictionary<NSNumber*,NSImage*>*)icons {
    _warehouseLayout=YES;
    // DATA1024, Xia III. The list stays at the top even with only five
    // goods. Keep exact units, admission and native warnings available.
    [self setContentSize:NSMakeSize(480,512)];
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(0,0,480,512)];
    self.contentView=body;body.art=art;
    body.accessibilityHelp=_summary.stringValue;
    panelLabel(body,self.title,panelRect(body,10,9,440,24),panelGold(),16);
    NSString* state=stopped?@"仓库已停工。":workers<=0?@"这座仓库没有工人。":
        needed<0?@"仓库":workers>=needed?@"这座仓库有足够的工人。":
        workers*2>=needed?@"此建筑还需要少量工人.":@"这座仓库需要更多工人。";
    panelLabel(body,state,panelRect(body,30,31,420,18),NSColor.whiteColor,12,NSTextAlignmentLeft);
    NSString* stored=[NSString stringWithFormat:@"存货  %g  担",total/100.0];
    NSString* free=[NSString stringWithFormat:@"剩余空间  %g  担",(capacity>total?capacity-total:0)/100.0];
    panelLabel(body,stored,panelRect(body,30,54,208,18),NSColor.whiteColor,12,NSTextAlignmentLeft).toolTip=_summary.stringValue;
    panelLabel(body,free,panelRect(body,278,54,182,18),NSColor.whiteColor,12,NSTextAlignmentLeft).toolTip=_summary.stringValue;
    for(int y:{458,441,424}){
        auto* rule=[[NSView alloc] initWithFrame:NSMakeRect(14,y,452,1)];
        rule.wantsLayer=YES;rule.layer.backgroundColor=OriginalAdvisorLacquerWellColor().CGColor;[body addSubview:rule];
    }
    panelLabel(body,@"存量",panelRect(body,10,71,54,18));
    panelLabel(body,@"定货方式",panelRect(body,224,71,100,18));
    panelLabel(body,@"存储限制",panelRect(body,310,71,75,18));
    auto* scroll=[[NSScrollView alloc] initWithFrame:panelRect(body,12,89,456,310)];
    scroll.hasVerticalScroller=YES;scroll.autohidesScrollers=YES;scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.drawsBackground=NO;scroll.borderType=NSNoBorder;
    auto* list=[[StorageList alloc] initWithFrame:NSMakeRect(0,0,456,310)];
    list.minimumHeight=310;
    for(OriginalStorageRow* row in _rows){[list addSubview:row];[row useWarehouseLayoutWithIcon:icons[@(row.resource)]];}
    scroll.documentView=list;[body addSubview:scroll];[list layoutSubtreeIfNeeded];[list scrollPoint:NSZeroPoint];
    panelField(body,art,panelRect(body,45,406,400,80));
    panelImage(body,panelRect(body,50,415,19,33),art[@550]);
    NSString* staff=needed>=0?[NSString stringWithFormat:@"%d 工人（%d 需要）",workers,needed]:
        [NSString stringWithFormat:@"%d 工人",workers];
    panelLabel(body,staff,panelRect(body,73,412,352,19),NSColor.whiteColor,12,NSTextAlignmentLeft).toolTip=_summary.stringValue;
    // HYPOTHESIS(xia-warehouse-layout): Xia III shows the hiring hint
    // with four of six jobs filled. Check other staffing levels separately.
    if(!_dispatchStatus.stringValue.length&&workers<needed&&!stopped)_dispatchStatus.stringValue=@"你应该寻找工人。";
    _dispatchStatus.hidden=!_dispatchStatus.stringValue.length;
    _dispatchStatus.frame=panelRect(body,68,431,374,18);_dispatchStatus.alignment=NSTextAlignmentLeft;
    _dispatchStatus.font=panelFont(12);_dispatchStatus.textColor=NSColor.whiteColor;
    [body addSubview:_dispatchStatus];
    const CGFloat cartHeight=MIN(_dispatchStatus.hidden?52:36,MAX(20,17*_carts.maximumNumberOfLines));
    _carts.frame=panelRect(body,48,_dispatchStatus.hidden?432:451,390,cartHeight);
    _carts.font=panelFont(_carts.maximumNumberOfLines>2?11:12);_carts.textColor=NSColor.whiteColor;
    _carts.alignment=NSTextAlignmentLeft;_carts.toolTip=_carts.stringValue;[body addSubview:_carts];
    _rejectAll.title=@"×";_rejectAll.frame=panelRect(body,448,432,21,21);[body addSubview:_rejectAll];
    // Cancel has work to do only after an edit. Esc still dismisses an
    // untouched inspection. A restored row must also update this control.
    _cancel.frame=NSMakeRect(362,5,76,22);[body addSubview:_cancel];
    __weak OriginalStoragePanel* owner=self;
    for(OriginalStorageRow* row in _rows)row.onDraftChange=^{
        OriginalStoragePanel* panel=owner;
        if(panel)panel.cancel.hidden=[panel changes].empty();
    };
    _cancel.hidden=YES;
    _help=storageButton(body,@"?",NSMakeRect(14,14,24,24),self,@selector(openHelp:),@"仓库帮助");
    if(art)bindCityPanelButton(_help,art,541);
    _confirm.frame=NSMakeRect(443,11,24,24);[body addSubview:_confirm];
    if(!_confirm.faceArt)_confirm.title=@"好";
}
- (void)rejectAllRows:(id)sender {
    (void)sender;if(_rejectAll.enabled)for(OriginalStorageRow* row in _rows)[row refuse];
}
- (std::vector<game_lab::AppStorageIntakeChange>)changes {
    std::vector<game_lab::AppStorageIntakeChange> changes;
    for(OriginalStorageRow* row in _rows)if(row.changed)changes.push_back({row.resource,row.mode,unsigned(row.limit)});
    return changes;
}
- (void)apply:(id)sender {(void)sender;[NSApp stopModalWithCode:NSModalResponseOK];}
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
        if([v isKindOfClass:[NSButton class]]||
           ([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]])){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSTextField class]]&&(((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    // The original retains orders on right-click. Explicit Cancel and
    // Escape still discard a draft, including an all-refuse operation.
    [NSApp stopModalWithCode:_warehouseLayout?NSModalResponseOK:NSModalResponseCancel];
}
@end
