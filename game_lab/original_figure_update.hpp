#pragma once
#include "original_figure_image.hpp"
#include "original_kernel_contract.hpp"
#include "original_monument_catalog.hpp"
#include <set>
#include <memory>
#include <type_traits>
#include <functional>
#include <limits>

namespace game_lab {
// Load0x534C78..91 restores the personal speed unless network play is active.
// Neither clock epoch nor fast-forward is serialized/reset by the SAV load.
struct OriginalFigureSchedulerGlobals {uint32_t previousClock=0;int32_t speed=90;bool fastForward=false,paused=false;};
inline OriginalFigureSchedulerGlobals originalFigureSchedulerAfterLoad(OriginalFigureSchedulerGlobals live,
    int32_t personalSpeed,bool networkActive){
    if(!networkActive)live.speed=personalSpeed;
    live.paused=false;return live;
}
// Effective live inputs at0x53A173, after its external event prelude. Clock is
// timeGetTime(), not a SAV tick. No clock epoch or live gate is inferred.
struct OriginalFigureAdmissionInputs {
    uint32_t now=0,last=0,mode=1;
    int32_t speed=0;
    bool paused=false,specialModeReady=false,blocked88ebd8=false,blocked10de038=false;
};
struct OriginalFigureAdmission {
    bool admitted=false;
    uint32_t last=0;
    unsigned limit=0;
};
inline OriginalFigureAdmission originalFigureAdmission(const OriginalFigureAdmissionInputs& in){
    OriginalFigureAdmission out;out.last=in.last;
    const uint32_t speedBits=100u-uint32_t(in.speed);
    const int64_t speedDifference=speedBits>INT32_MAX?int64_t(speedBits)-4294967296LL:speedBits;
    const int64_t speedIndex=speedDifference/10;
    if(speedIndex>=10||in.paused||in.blocked88ebd8||in.blocked10de038)return out;
    if(in.mode==0x12||in.mode==0x23){if(!in.specialModeReady)return out;}
    else switch(in.mode){case 1:case 6:case 0x27:case 0x48:case 0x49:case 0x56:break;default:return out;}
    // VA0x855214/file0x455214;the ten scheduler intervals, not fitted to saves.
    constexpr unsigned intervals[]={0,20,35,55,80,110,160,240,350,500};
    const uint32_t delta=in.now-in.last;
    const uint32_t elapsed=delta>INT32_MAX?10000:delta;
    if(elapsed<intervals[speedIndex<0?0:size_t(speedIndex)]+2)return out;
    out.admitted=true;out.last=in.now;out.limit=10000;return out;
}
// Explicit first draw after k admitted passes. The0x536BC5/0x536C58 loop reads
// this flag AFTER each pass;WM_RBUTTONUP clears it. Supplying the observations
// avoids inventing how messages or called work change live fast-forward state.
inline std::optional<unsigned> originalFigureUpdatesBeforeDraw(const OriginalFigureAdmission& admission,
    const std::vector<bool>& continueAfterPass){
    if(!admission.admitted)return 0;
    if(admission.limit!=10000)return std::nullopt;
    for(unsigned n=0;n<10000;++n){
        if(n>=continueAfterPass.size())return std::nullopt;
        if(!continueAfterPass[n]||n==9999)return n+1;
    }
    return std::nullopt;
}
struct OriginalFigureFrameAdvance {uint8_t counter=0;bool advanced=false;size_t eligibilityIndex=0;};
//0x5CFE60:byte reset, eligibility, byte increment, wrap, then image selection.
// Flags are the caller's explicit51 live0x418AA0 flags, not a new timeline.
inline std::optional<OriginalFigureFrameAdvance> originalFigureAdvanceFrame(uint8_t counter,int16_t frames,
    uint8_t sgSpeed,int speedArgument,const std::array<bool,51>& eligibility){
    if(frames<=0||speedArgument<0)return std::nullopt;
    OriginalFigureFrameAdvance out;out.counter=counter;
    if(int(out.counter)>=frames)out.counter=0;
    if(speedArgument){out.eligibilityIndex=100u*sgSpeed/unsigned(speedArgument);
        if(out.eligibilityIndex>=eligibility.size())return std::nullopt;}
    out.advanced=!speedArgument||eligibility[out.eligibilityIndex];
    if(out.advanced){out.counter=uint8_t(out.counter+1);if(int(out.counter)>=frames)out.counter=0;}
    return out;
}
enum class OriginalFigureUpdateStatus {Computed,DispatchGate,UnsupportedType,CriminalService,EffectState,CellListMutation,MissingGroup,
    PheasantPredicates,CartLeaderMovement,GoodsRouteAndOwner,WorkerOwnerMovement,BuildingVirtualUpdate,CombatRouteAndTarget,
    PheasantContext,PheasantThreat,PheasantRoute,PheasantDestination,PheasantBuilding,OrderedPoolPass,
    MovementModel,RouteGeneration,RouteBoundary,MovementHeight,EarlierSlot,PoolRemoval,LaterSlotEffects,
    CellContext,CellCombat,SegmentService,NextDirection,InspectorFireContext,InspectorFireSearch,WorkerEmployment,SupplierArrival,SupplierSearch,
    GoodsSearch,GoodsArrival,Projectile,CrtRandomRequired,MigrantHouseSearch,WellReturnDestination,TraderImportAfterExport,CanalWorkAssignment,
    StoneMasonWork,StoneMasonManager,StoneMasonMaterialField,StoneMasonUnprovenAction,PalacePhaseRedraw,PalaceLaborerArrival,PalaceLaborerWork,PalaceLaborerReturn};
inline const char* originalFigureUpdateStatusName(OriginalFigureUpdateStatus status){
    switch(status){case OriginalFigureUpdateStatus::Computed:return "computed";
    case OriginalFigureUpdateStatus::CanalWorkAssignment:return "canal_work_assignment_564ac0_564e00";
    case OriginalFigureUpdateStatus::StoneMasonWork:return "stone_mason_4d6620_owner235";
    case OriginalFigureUpdateStatus::StoneMasonManager:return "stone_mason_manager_56d8a0_unbound";
    case OriginalFigureUpdateStatus::StoneMasonMaterialField:return "stone_mason_material_field_568b40_571c00";
    case OriginalFigureUpdateStatus::StoneMasonUnprovenAction:return "stone_mason_action_4d6470_4d64e0_4d6530_unproven";
    case OriginalFigureUpdateStatus::PalacePhaseRedraw:return "palace_foundation_phase_redraw_unbound";
    case OriginalFigureUpdateStatus::PalaceLaborerArrival:return "palace_stage_one_laborer_arrival_unbound";
    case OriginalFigureUpdateStatus::PalaceLaborerWork:return "palace_stage_one_laborer_work_unbound";
    case OriginalFigureUpdateStatus::PalaceLaborerReturn:return "palace_stage_one_laborer_return_unbound";
    case OriginalFigureUpdateStatus::DispatchGate:return "dispatch_gate";
    case OriginalFigureUpdateStatus::UnsupportedType:return "ordered_type_update";
    case OriginalFigureUpdateStatus::CriminalService:return "criminal_roam_service_4e3a80_unbound";
    case OriginalFigureUpdateStatus::EffectState:return "inline_effect_state";
    case OriginalFigureUpdateStatus::CellListMutation:return "effect_cell_list_mutation";
    case OriginalFigureUpdateStatus::MissingGroup:return "missing_sg_group";
    case OriginalFigureUpdateStatus::OrderedPoolPass:return "later_ordered_pool_pass";
    case OriginalFigureUpdateStatus::MovementModel:return "figure_model_speed_4c9310";
    case OriginalFigureUpdateStatus::RouteGeneration:return "route_generation_4e83e0_and_map_5af1c0";
    case OriginalFigureUpdateStatus::RouteBoundary:return "route_cell_crossing_4e9100_or_next_direction_4e8bc0";
    case OriginalFigureUpdateStatus::MovementHeight:return "movement_bridge_height_4e92c0";
    case OriginalFigureUpdateStatus::EarlierSlot:return "earlier_ordered_slot_uncomputed";
    case OriginalFigureUpdateStatus::PoolRemoval:return "ordered_pool_removal_4ea080";
    case OriginalFigureUpdateStatus::LaterSlotEffects:return "later_ordered_slot_may_write_earlier_figure";
    case OriginalFigureUpdateStatus::CellContext:return "cell_list_context_4ea610_4ea3b0";
    case OriginalFigureUpdateStatus::CellCombat:return "cell_neighbour_combat_4e57a0";
    case OriginalFigureUpdateStatus::SegmentService:return "segment_owner_service_4eacd0";
    case OriginalFigureUpdateStatus::NextDirection:return "next_direction_map_validation_4e8bc0";
    case OriginalFigureUpdateStatus::InspectorFireContext:return "inspector_saved_fire_count_c82f28";
    case OriginalFigureUpdateStatus::InspectorFireSearch:return "inspector_fire_target_search_4afc50";
    case OriginalFigureUpdateStatus::WorkerEmployment:return "worker_arrival_employment_building_writes_4c9fd0";
    case OriginalFigureUpdateStatus::SupplierArrival:return "supplier_arrival_owner_delay_4cc8aa_4c2dc0";
    case OriginalFigureUpdateStatus::SupplierSearch:return "supplier_crop_search_4c2c70_4bff80_4c0760";
    case OriginalFigureUpdateStatus::GoodsSearch:return "goods_expired_supplier_search_4cbec0_4e2960";
    case OriginalFigureUpdateStatus::GoodsArrival:return "goods_delivery_arrival_virtual_4cd8f0";
    case OriginalFigureUpdateStatus::Projectile:return "projectile_allocation_or_collision_5ea510_5e6200";
    case OriginalFigureUpdateStatus::CrtRandomRequired:return "crt_rand_state_required_wall_clock_seeded_not_in_sav";
    case OriginalFigureUpdateStatus::MigrantHouseSearch:return "migrant_nearest_house_4add60_after_wait51";
    case OriginalFigureUpdateStatus::WellReturnDestination:return "well_walker_return_destination_unported";
    case OriginalFigureUpdateStatus::TraderImportAfterExport:return "trader_import_after_export_4ce86e";
    case OriginalFigureUpdateStatus::PheasantContext:return "pheasant_complete_saved_context";
    case OriginalFigureUpdateStatus::PheasantThreat:return "pheasant_threat_qualification_4e5340";
    case OriginalFigureUpdateStatus::PheasantRoute:return "pheasant_route_4e47a0_and_arrival";
    case OriginalFigureUpdateStatus::PheasantDestination:return "pheasant_destination_spawn_reachability_59ec60_5af1c0";
    case OriginalFigureUpdateStatus::PheasantBuilding:return "pheasant_linked_building_59f399";
    case OriginalFigureUpdateStatus::PheasantPredicates:return "pheasant_virtual_predicates_59f31b_then_route";
    case OriginalFigureUpdateStatus::CartLeaderMovement:return "cart_leader_order_and_movement_4e7520";
    case OriginalFigureUpdateStatus::GoodsRouteAndOwner:return "goods_route_4e47a0_and_owner_mutations";
    case OriginalFigureUpdateStatus::WorkerOwnerMovement:return "worker_owner_validity_and_movement_4e47a0_4e9620";
    case OriginalFigureUpdateStatus::BuildingVirtualUpdate:return "building_virtual24_ordered_update";
    case OriginalFigureUpdateStatus::CombatRouteAndTarget:return "type_action_route_target_combat_update";}
    return "ordered_type_update";
}
// Optional committed-service diagnostics. Disabled for legacy callers.
struct OriginalInspectionVisit {
    size_t figure=0,building=0;int16_t collapseBefore=0,ignitionBefore=0,collapseAfter=0,ignitionAfter=0;
};
struct OriginalFigureFirstUpdate {
    OriginalFigureUpdateStatus status=OriginalFigureUpdateStatus::UnsupportedType;
    uint32_t updaterVA=0;
    bool ownFigureOnly=false;
    std::optional<OriginalFigure> state;
    std::optional<OriginalFigure> diplomacyDeparture; // transient 4891C6 callback, before pool removal
    std::optional<OriginalFigureSavedServices> services;
    std::map<size_t,OriginalFigure> linkedWrites;
    std::optional<std::vector<uint16_t>> cellHeads;
    std::optional<std::map<size_t,OriginalFigureBuildingLink>> buildings;
    std::optional<std::vector<size_t>> canalWaitingParts;
    std::optional<std::map<size_t,size_t>> canalAssignedJobs;
    std::optional<std::map<size_t,size_t>> canalTravelJobs; // +60: worker -> original job part
    std::optional<std::map<size_t,size_t>> canalActiveJobs; // +70: worker -> selected part
    std::optional<std::vector<std::pair<size_t,int32_t>>> palaceTimberRequests; // transient ordered +40 part and outstanding amount
    std::optional<std::map<size_t,int32_t>> palaceTimberBalances; // transient part +2C credits
    std::optional<std::vector<size_t>> palaceTimberReady; // newly supplied jobs in 56ED10 selection order
    std::optional<std::map<size_t,std::pair<uint8_t,int16_t>>> inspectorFireFields;
    std::optional<std::map<size_t,int16_t>> buildingBurning;
    std::optional<int32_t> watchMaximum;
    std::optional<std::array<int32_t,2>> inspectorMaximum;
    std::vector<OriginalInspectionVisit> inspectionVisits;
    std::optional<OriginalFigureGoodsServices> goods;
    std::shared_ptr<std::vector<std::pair<uint8_t,uint32_t>>> harvestProductionDelta;
    std::shared_ptr<std::vector<std::pair<int16_t,int16_t>>> quarryExtractions;
    std::shared_ptr<std::vector<size_t>> treeExtractions;
    std::optional<OriginalFigureTradeBridge> tradeBridge;
    std::optional<std::vector<size_t>> freeSlots;
    std::optional<uint32_t> crtRandom;
    uint64_t crtRandomCalls=0;
    std::optional<int32_t> roadblockGate;
    std::vector<OriginalKernelAllocation> allocationEvents; // ordered events for this admitted world update
    std::set<size_t> allocatedSlots;
    size_t allocationCount=0,buildingAllocationCount=0;
    std::optional<std::array<int32_t,359>> speechCounters;
    std::optional<size_t> marketClockCursor;
    size_t highestLiveSlot=0;
};
struct OriginalFigurePassability {
    OriginalFigureSpawnServices spawn;
    std::vector<uint16_t> cells;
    bool fullMovementMasks=false;
};
// The represented stalls use 7B6C5C+C8 = 5408D0. A query for -2
// selects the parent's slot at +154 through 4B38C0 -> 490700.
inline bool originalFigureUsesStallParent(uint16_t type){
    return originalMarketStallType(type);
}
// +CC=416A50 in the individually cited building vtables (SAV_FIGURES).
// Fishing quay 7C0C68 shares all six entries listed for the ironworks below.
// Stoneworks 558F50 installs 7B75E0 with the same road virtuals listed below.
// Ironworks 5590A0 installs 7B7E24: +B8=413A00, +CC=416A50,
// +D0=426D80, +E4=416A60, +E8=416A70 and +190=426D30.
// Guild constructors 50A610/50A6B0 install 7B52AC/7B5560 with the same six entries.
// The private garden constructor at 415280 installs 7AA5C0 with the same six entries.
// HYPOTHESIS(lacquerware-maker-inspection): type 44 uses the ordinary industrial identity and no-house service virtuals.
inline bool originalFigureBuildingPassThroughFalse(uint16_t type){
    // HYPOTHESIS(extended-building-virtuals): use the ordinary solid mask
    // for these types outside their explicit terrain road cells.
    if(originalBuildingDefenses(type)||originalBuildingGreatWall(type)||originalBuildingFort(type)||
       originalBuildingExtendedTemple(type)||type==56||type==110||type==203||type==210||type==226||originalDynastyExtra(type))return true;
    switch(type){case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:case 31:case 0x21:case 0x23:case 0x24:case 38:case 0x28:case 0x2b:case 0x2c:case 0x2f:case 52:case 0x35:case 0x36:case 0x3a:
    case 0x3e:case 0x42:case 0x43:case 0x47:case 0x48:case 0x77:case 0x7a:case 0x7c:case 0x7e:case 0x7f:
    case 0x1c:case 0xa1:case 0xc0:case 0xc1:case 0xc2:case 0xc3:case 0xc4:case 0xc5:case 0xc6:case 0xc7:case 0xef:case 0xd1:case 0x7d:case 0xcf:case 0xd0:case 0xd3:case 0xd4:case 0xd6:case 0xd7:case 0xdb:case 0xe7:case 0xe9:case 235:case 236:return true;
    default:return false;}
}
//4C11B0: orchard26..28 and fields194..199 share the crop predicate.
inline bool originalFigureCropFieldType(uint16_t type){return originalOrchardField(type)||(type>=0xc2&&type<=0xc7);}
// 0x5344BD runs FUN_0041F400 after the ground prepass. It clears the whole
// 0x890210 pointer grid (0x41F414 -> 0x41F3B0) and, for a cell whose stored
// word carries 0x10000, creates one 28-byte object (0x41F54E..0x41F57C),
// stores it in that grid (0x41F59F) and writes +0x18=1 (`push 1` at
// 0x41F58A -> 0x41F25F). A scan of the image finds no other writer of
// 0x890210: 0x41F130/0x41F150 clear it and 0x41F59F is the only store.
// 0x5AD440 reads the grid at 0x5AD79F: a null pointer (0x5AD7A8) or an
// object whose +0x18 is non-zero (0x5AD7AF) both fall through to 0x5AD7F8,
// where a masked word that still carries 0x10000 sets A00 bit 0x10
// (0x5AD800). Only a live +0x18=0 object reaches the image-dependent arm at
// 0x5AD7B1..0x5AD7EE, and no traced writer allocates one. Saved MAP object
// records never touch 0x890210, so they cannot select that arm.
// HYPOTHESIS(river-object-movement-mask): the 41F400 rebuild covers the same
// rectangle before every figure movement pass, so no later path leaves a
// +0x18=0 object on an own 0x10000 crop cell. Verify by tracing one figure on
// the Qin mission-1 map and by comparing the six-save whole masks before and
// after this rule.
// Bounded admission of the one shape proven so far: the exact MAP farm-river
// word 0x10080 (0x10000|0x80, nothing stacked), inside the active rectangle,
// with no building owner on the cell. 41F584 rewrites that word as
// (old&0x7FF9FF7F)|0x80, which keeps exactly 0x10080, and 5AD7F8 then sets
// A00 0x10. Off-diamond 0x90080 is also admitted: the inactive bit
// takes 5AD440's earlier blocked branch and never reaches the river query.
// Other stacked words and occupied river cells still require a trace.
inline std::optional<bool> originalFigureRiverMovementBound(const OriginalTerrainState& terrain,
    const std::vector<uint16_t>& owners,unsigned side){
    if(!side||side>228||terrain.terrain.size()!=51984||owners.size()!=51984)return std::nullopt;
    const unsigned origin=(228-side)/2;
    bool river=false;
    for(size_t cell=0;cell<terrain.terrain.size();++cell){
        if(!(terrain.terrain[cell]&0x10000))continue;
        river=true;
        if(terrain.terrain[cell]==0x90080&&!owners[cell])continue;
        const unsigned x=unsigned(cell%228),y=unsigned(cell/228);
        if(x<origin||y<origin||x>=origin+side||y>=origin+side)return std::nullopt;
        if(terrain.terrain[cell]!=0x10080||owners[cell])return std::nullopt;
    }
    return river;
}
// Full 5AD920/5AD440 words, after the caller's public ground/building rebuild.
// Unknown virtual+CC and D2's final+270 are refused, never flattened. The
// river word is admitted only through originalFigureRiverMovementBound.
inline std::optional<OriginalFigurePassability> originalFigureMovementPassability(
    const OriginalTerrainState& rebuilt,const OriginalBuildingProfile& buildings,
    const std::vector<uint16_t>& owners,const OriginalFigureSpawnServices& spawn,
    const OriginalMonumentPartDefinitions* definitions=nullptr,bool freshMapRiver=false){
    if(!rebuilt.valid()||owners.size()!=51984||buildings.status!=OriginalBuildingStatus::Complete||buildings.parsedRecords!=4000||
        spawn.side<1||spawn.side>228||spawn.cropBase!=((228-spawn.side)/2)*229||
        std::find(buildings.slotTypes.begin(),buildings.slotTypes.end(),0xd2)!=buildings.slotTypes.end())return std::nullopt;
    // Saved-city playback keeps the historical refusal; only the fresh
    // campaign path opts into the bounded 0x10080 admission.
    // HYPOTHESIS(fresh-map-river-opt-in): the traced 41F400/5AD440 state also
    // holds for a saved city, but no saved trace exists yet. Verify by
    // running one saved river city with freshMapRiver=true and comparing the
    // full masks against the original.
    const auto river=originalFigureRiverMovementBound(rebuilt,owners,spawn.side);
    if(!river||(!freshMapRiver&&*river))return std::nullopt;
    OriginalFigurePassability out;out.spawn=spawn;out.cells.assign(51984,0);out.fullMovementMasks=true;
    for(unsigned y=0;y<spawn.side;++y)for(unsigned x=0;x<spawn.side;++x){
        const size_t cell=spawn.cropBase+y*228+x;const uint32_t t=rebuilt.terrain[cell],plain=t&0xafffde6f;uint16_t mask=0;
        if(t&0x100)mask=2;
        else if(t&0x800)mask=t&0x40?4:0x4000;
        else if((t&0x80000)||(t&0x10004)==0x10004)mask=2;
        else if((t&0x400)&&(t&0x40)&&!(t&0x800000))mask=0x100;
        else if(t&0x40)mask=4;
        else if(t&(0x400|0x20))mask=0x10;
        else if((t&0x800000)&&(t&0x200)&&!(t&0x400000))mask=0x400;
        else if((t&0x200)&&!(t&0x400000))mask=0x1000;
        else if(t&0x200)mask=2;
        else if((t&0x20000)&&rebuilt.roadDistance[cell]!=255)mask=0x80;
        else if(t&0x10000000)mask=0x20;
        else if(plain&0x8008){
            const auto owner=owners[cell];if(!owner||owner>=4000)return std::nullopt;
            const auto type=buildings.slotTypes[owner];
            // Cited vtables' +CC=416A50 (false). Market's 544200 and
            // specialized monuments are withheld until their predicates exist.
            // Canal and marker vtables 7B887C/7B8AD4 both return false at +CC.
            // Only the canal enters 568A50. Its SB_CANAL virtual 570DD0
            // returns true at phase zero (570C90 reads the owning part).
            if(type==83){
                const auto row=std::lower_bound(buildings.monuments.begin(),buildings.monuments.end(),owner,
                    [](const auto& part,size_t slot){return part.slot<slot;});
                if(row==buildings.monuments.end()||row->slot!=owner||row->type!=type)return std::nullopt;
                mask=2;
                if(row->state==1||row->state==3){
                    if(!definitions)return std::nullopt;
                    const auto model=definitions->find(type);
                    if(model==definitions->end()||row->part<0||size_t(row->part)>=model->second.size()||
                        model->second[row->part]!=9)return std::nullopt;
                    if(!row->phase)mask=0x20;
                }
            // HYPOTHESIS(saved-pottery-stall-mask): a pottery stall
            // occupies the same solid 2x2 market pad as food and hemp.
            }else if(type!=94&&type!=65&&!originalFigureBuildingPassThroughFalse(type))return std::nullopt;
            else if(type==0x7e)mask=4;
            else if(originalFigureCropFieldType(type))mask=0x10; //4C11B0
            else mask=t&0x1000?0x4000:2;
        }else if(plain&0x10000)mask=0x10; // 0x5AD7F8/0x5AD800 null or +0x18!=0 river object
        else if(plain&0x80061001)mask=(plain&0x4000)&&!(plain&0x1000)?2:0x10;
        else mask=plain?2:0x10;
        out.cells[cell]=mask;
    }
    return out;
}
//0x5AD440 projection of the route gate's A00 bits: road branch is4;
// plain flags0/1/80/81 can reach only low-bit terrain/pointer branches,
// all of which leave A00 clear. Unresolved cells stayFFFF. This does not
// publish a full passability grid or reuse the reduced51C reachability mask.
// The only final+270 caller
// is typeD2 (5AD440 ->4BDB60); withhold this projection if that type exists.
inline std::optional<std::vector<uint16_t>> originalFigureRoadMovementMasks(
    const OriginalMapTerrain& terrain,const OriginalBuildingProfile& buildings){
    if(!terrain.valid()||buildings.status!=OriginalBuildingStatus::Complete||buildings.parsedRecords!=4000||
        std::find(buildings.slotTypes.begin(),buildings.slotTypes.end(),0xd2)!=buildings.slotTypes.end())return std::nullopt;
    std::vector<uint16_t> out(51984,0xffff);
    for(size_t n=0;n<out.size();++n){const auto t=terrain.flags[n];
        if((t&0x40)&&!(t&(0x100|0x800|0x80000|0x10004|0x400)))out[n]=4;
        else if(!(t&~uint32_t(0x81)))out[n]=0;}
    return out;
}
//0x5AD920/0x5AD440, restricted to a completely parsed building-free pool.
// Only mask0x51C is published. River bit10000 refuses:0x41F400 can rewrite it
// and create pointers whose ground image selects passability. With no river
// anywhere that prepass has no writes/pointers. Building virtual+CC/+270 refuse.
inline std::optional<OriginalFigurePassability> originalFigurePheasantPassability(
    const OriginalMapTerrain& terrain,const std::vector<uint8_t>& roadDistance,
    const OriginalBuildingProfile& buildings,const OriginalFigureSpawnServices& spawn){
    if(!terrain.valid()||roadDistance.size()!=51984||buildings.status!=OriginalBuildingStatus::Complete||
        buildings.parsedRecords!=4000||spawn.side!=terrain.activeSide||spawn.cropBase!=((228-spawn.side)/2)*229||
        std::any_of(buildings.slotTypes.begin(),buildings.slotTypes.end(),[](uint16_t type){return type!=0;})||
        std::any_of(terrain.flags.begin(),terrain.flags.end(),[](uint32_t t){return (t&0x10000)!=0;}))return std::nullopt;
    OriginalFigurePassability out;out.spawn=spawn;out.cells.resize(51984);
    for(unsigned y=0;y<spawn.side;++y)for(unsigned x=0;x<spawn.side;++x){
        const size_t cell=spawn.cropBase+y*228+x;const uint32_t t=terrain.flags[cell];uint16_t mask=0;
        if(t&0x100)mask=2;
        else if(t&0x800)mask=t&0x40?4:0x4000;
        else if((t&0x80000)||(t&0x10004)==0x10004)mask=2;
        else if((t&0x400)&&(t&0x40)&&!(t&0x800000))mask=0x100;
        else if(t&0x40)mask=4;
        else if(t&(0x400|0x20))mask=0x10;
        else if((t&0x800000)&&(t&0x200)&&!(t&0x400000))mask=0x400;
        else if((t&0x200)&&!(t&0x400000))mask=0x1000;
        else if(t&0x200)mask=2;
        else if((t&0x20000)&&roadDistance[cell]!=255)mask=0x80;
        else if(t&0x10000000)mask=0x20;
        else if(t&0x8008)return std::nullopt;
        else if(t&0x80061001)mask=(t&0x4000)&&!(t&0x1000)?2:0x10;
        else mask=t&0xafffde6f?2:0x10;
        out.cells[cell]=mask&0x51c;
    }
    return out;
}
//0x5AF1C0/0x5AF2C0: cardinal N,E,S,W flood. Start is visited even when its
// own mask is blocked. Destinations are linear backing cells, not clamped x/y.
inline std::optional<std::vector<uint8_t>> originalFigureReachableCells(
    const OriginalFigurePassability& map,int x,int y){
    const int64_t start=int64_t(map.spawn.cropBase)+x+int64_t(y)*228;
    if(map.cells.size()!=51984||start<0||start>=51984)return std::nullopt;
    std::vector<uint8_t> seen(51984);std::vector<size_t> queue{size_t(start)};seen[size_t(start)]=1;
    constexpr int offsets[]={-228,1,228,-1};
    for(size_t at=0;at<queue.size();++at)for(int delta:offsets){const int64_t next=int64_t(queue[at])+delta;
        if(next<0||next>=51984)continue;
        if(!seen[size_t(next)]&&(map.cells[size_t(next)]&0x51c)){seen[size_t(next)]=1;queue.push_back(size_t(next));}}
    return seen;
}
// Complete saved context, ordered by pool slot. Both image words are erased.
// This models one virtual call against that explicit context, not the global
// pool pass: preceding unsupported slot updates are not silently invented.
struct OriginalFigureUpdateContext;
// EmperorMM, Commerce / 商品囤积, and manual p.57. This is an App
// order, not a mapping to either Population7 "unavailable" array.
// HYPOTHESIS(city-stockpile-scope): separate paired App orders;
// restrict market pickup and foreign sales, not general withdrawals.
using CityStockpiles=std::array<bool,2>;
inline std::optional<size_t> cityStockpileIndex(unsigned resource){
    if(resource==19)return 0;
    if(resource==25)return 1;
    return std::nullopt;
}
inline std::optional<size_t> cityFoodStockpileIndex(unsigned resource){
    if(resource==4)return 0;
    if(resource==5)return 1;
    return std::nullopt;
}
inline bool cityFoodStockpiled(const CityStockpiles& holds,unsigned resource){
    const auto index=cityFoodStockpileIndex(resource);
    return index&&holds[*index];
}
// App v2 field 33 uses the resource ID as a bit index (not an original
// SAV mask). Only finished lacquerware and bronzeware are bound here.
// Do not include raw lacquer (14), bronze (11) or legacy holds 30–32.
inline constexpr uint32_t cityFinishedHoldMask=(1u<<22)|(1u<<23);
inline constexpr uint32_t cityFinishedHoldBit(unsigned r){
    return r<32?cityFinishedHoldMask&(uint32_t(1)<<r):0;
}
// Finished silk (market stall 69) is distinct from its raw input 12.
inline bool cityStockpiled(const CityStockpiles& holds,unsigned resource,bool silkStockpiled=false,uint32_t finishedHolds=0){
    if(finishedHolds&cityFinishedHoldBit(resource))return true;
    if(resource==24)return silkStockpiled;
    const auto index=cityStockpileIndex(resource);
    return index&&holds[*index];
}
struct OriginalFigureUpdateFields {
    unsigned view=0;
    std::map<unsigned,int> modelSpeeds;
    std::optional<OriginalFigureSavedServices> services;
    std::optional<OriginalFigurePassability> passability;
    std::optional<std::map<size_t,OriginalFigureHunterLink>> hunterLinks;
    std::optional<std::map<size_t,OriginalFigureBuildingLink>> buildings;
    std::map<unsigned,std::array<int32_t,18>> models;
    std::vector<uint16_t> cellHeads;
    std::vector<uint32_t> terrain;
    // 5223B0 derived navigation classes (1339270), not the SAV terrain grid.
    std::optional<std::vector<uint32_t>> routeTerrainClasses;
    std::optional<uint32_t> cropBase;
    std::vector<uint16_t> movementMasks; // Explicit5AD440 A00 gates;FFFF denotes unknown. Never the reduced51C mask.
    std::optional<std::array<int16_t,22>> factionModels;
    std::map<int,int> houseCapacities;
    std::map<int,int> houseWatchFloors;
    std::map<unsigned,std::map<int,int>> houseMarketModels;
    std::optional<int32_t> watchtowerReduction;
    std::optional<int32_t> inspectorReduction;
    std::optional<std::array<int32_t,2>> inspectorMaximum; //D95084/88, explicit persistent process scratch.
    bool captureInspectionVisits=false;std::vector<OriginalInspectionVisit> inspectionVisits;
    std::optional<int32_t> watchMaximum; //D95080 process input; retained between calls, absent refuses.
    std::optional<OriginalFigureCropServices> crops;
    std::vector<uint8_t> elevation;
    std::vector<uint8_t> quarryRoadDistance; // E92DD0, live stone-source input.
    std::shared_ptr<std::vector<std::pair<int16_t,int16_t>>> quarryExtractions; // committed after ordered pass.
    std::shared_ptr<std::vector<size_t>> treeExtractions; // 4D38C7 writes E92DD0 and redraws.
    bool stoneArrivalDestinationHypothesis=false; // strict callers may retain the arrival refusal.
    std::vector<uint16_t> buildingOwners;
    std::vector<uint8_t> feature;
    std::vector<uint8_t> randomByte; //F1E780,saved public terrain input;4E6690/4E6D80.
    std::optional<unsigned> activeSide;
    std::optional<OriginalFigureGoodsServices> goods;
    std::shared_ptr<std::vector<std::pair<uint8_t,uint32_t>>> harvestProductionDelta; // 4C2FC3, copy-on-write until figure-pass commit.
    std::optional<OriginalFigureTradeBridge> tradeBridge;
    std::map<uint16_t,int32_t> buildingEmployment;
    std::optional<int32_t> festivalVenue;
    std::optional<std::array<int16_t,3>> entertainmentAvailable;
    std::optional<bool> waterOverride; //48E110(C701D8),restored Festival4 predicate;absent refuses Well basic service.
    // Explicit caller-owned native observation policy. Absent/false preserves
    // strict refusal; never loaded from an original SAV or inferred globally.
    std::optional<bool> wellReturnObservedHomePolicy;
    std::optional<bool> wellRankedReturn;
    std::optional<bool> house6RoadVirtualHypothesis;
    std::vector<size_t> freeSlots; //postload4E9FE0 descending inactive slots; removal appends.
    size_t highestLiveSlot=0;
    std::optional<uint32_t> crtRandom; //Required on consumption:wall-clock seeded,not in SAV;state at timeline entry,not startup srand argument.
    uint64_t crtRandomCalls=0; //Cumulative successfully ported7665FD calls,including discarded sound variation.
    std::optional<std::array<bool,51>> animationFlags; //current418AA0 flags,for5CFE60(speed100).
    bool flameSpeed3EligibleHypothesis=false; // transient caller premise; observed flags remain selectable.
    std::vector<OriginalKernelAllocation> allocationEvents;
    std::set<size_t> allocatedSlots;
    size_t allocationCount=0,buildingAllocationCount=0;
    std::optional<int32_t> animalRegion; // Scenario6 C5CD58, refreshed from the current city.
    // Process-local 59A330 animal pointer order, absent for strict callers.
    std::optional<std::vector<size_t>> animalRegistry;
    // Inputs at each primary image write. A later Hunter can turn an earlier
    // prey without selecting its image again (4D31DE..4D321C).
    std::map<size_t,OriginalFigureImageInputs> primaryImageInputs;
    std::optional<int32_t> roadblockGate; //1032664;4E7F6E clears after route following.
    std::optional<bool> soundEffectsEnabled; //10DE0D3,5C4D29:explicit caller gate;both branches are simulation-neutral (5C4DFE reads RNG without advancing it).
    std::optional<std::array<OriginalFigureProfile::EmpireTraderSlots,22>> empireTraders;
    std::optional<bool> buildingEditMode; //D62408,4CA226:caller input,not a recovered SAV/reset value.
    std::optional<unsigned> visualEffectCount; //8900E8,417370 decrements on ambient removal
    std::optional<std::array<int32_t,2>> effectViewportCenter; // active-grid centre for bounded view0/1024 policy
    bool effectViewportRequired=false; // strict playback refuses an unbound 417460 check
    std::map<size_t,int16_t> buildingBurning; //4CE06F requires common+4E
    // Transient 4AF9B0 list and per-building +5D/+34. Rebuilt from the
    // combined city; unlike the SAV fire count, the list is not serialized.
    std::optional<std::vector<size_t>> inspectorFireRegistry;
    std::optional<std::map<size_t,std::pair<uint8_t,int16_t>>> inspectorFireFields;
    std::map<size_t,uint8_t> farmerTasks; //figure+89,1 grow/2 harvest
    std::optional<std::array<int32_t,359>> speechCounters;
    std::optional<std::array<uint32_t,359>> speechCounts;
    std::vector<uint8_t> roadNetworks; //4AF350/4AF490 post-load EC5A10 component labels.
    //4BA6F0 selections supplied through the committed building-road parser.
    //Present/nullopt means a complete scan found no exit; absent key is unknown.
    std::map<size_t,std::optional<std::pair<int16_t,int16_t>>> workerRoadExits;
    std::optional<std::array<int16_t,4>> migrationRoadEndpoints; //C5CDFC..CE02,serialized Scenario6
    std::optional<int> canalWorkDuration; // current stage animation, including the 564E80 modifier
    std::optional<int> palaceStageTwoDuration,palaceLaborerLimit,palaceJobsPerWorkerLimit; // rebuilt each figure pass
    int palaceLaborFirstPhase=1; // stage 1: 1/2; stage 3: 4/5
    int canalWorkPhase=0; // current installed worker stage; strict default is phase zero.
    // Process-only manager state, copied into each transactional figure pass.
    std::optional<std::vector<size_t>> canalWaitingParts;
    std::optional<std::map<size_t,size_t>> canalAssignedJobs;
    std::optional<std::map<size_t,size_t>> canalTravelJobs; // +60: worker -> original job part
    std::optional<std::map<size_t,size_t>> canalActiveJobs; // +70: worker -> selected part
    std::optional<std::vector<std::pair<size_t,int32_t>>> palaceTimberRequests; // transient ordered +40 part and outstanding amount
    std::optional<std::map<size_t,int32_t>> palaceTimberBalances; // transient part +2C credits
    std::optional<std::vector<size_t>> palaceTimberReady; // newly supplied jobs in 56ED10 selection order
    // 567540's road selection for the manager job, keyed by worker slot.
    std::map<size_t,std::pair<int16_t,int16_t>> canalJobRoads;
    std::map<size_t,size_t> canalCompletionRoots; // 56D8C4: active slot minus part ordinal, keyed by worker
    std::optional<bool> traderStationGoodsHypothesis;
    std::optional<bool> traderExportLimitHypothesis;
    std::optional<bool> stationPartialReturnHypothesis;
    std::optional<bool> stallFoodPickupEmptyHypothesis;
    std::map<size_t,size_t> stallParents; // Stall's serialized parent slot.
    std::optional<std::vector<uint32_t>> marketClockReads;
    size_t marketClockCursor=0;
    std::function<uint32_t()> marketClockSample; // transient per-allocation 766DA0 observation
    std::optional<int32_t> traderScenarioNetworkMode; //408AC0->4FAE50
    CityStockpiles stockpiles{}; // v2 field 30 stays exactly two booleans
    CityStockpiles foodStockpiles{}; // field 31: game meat, millet
    bool silkStockpiled=false; // optional App v2 field 32, not an original SAV bit
    uint32_t finishedHolds=0;
    // Bound for one combined ordered pass; never serialized.
    std::function<bool(OriginalFigureUpdateContext&,size_t)> banditIgnite;
    // 5F057C -> 5F03F0; bound only during a combined ordered pass.
    std::function<bool(OriginalFigureUpdateContext&,OriginalFigure&)> criminalFallback;
};
struct OriginalFigureUpdateContext : OriginalFigureUpdateFields {
    std::map<size_t,OriginalFigure> figures;
    OriginalFigureUpdateContext()=default;
    OriginalFigureUpdateContext(const OriginalFigureUpdateContext&)=default;
    OriginalFigureUpdateContext(OriginalFigureUpdateContext&&)=default;
    OriginalFigureUpdateContext& operator=(OriginalFigureUpdateContext&&)=default;
    OriginalFigureUpdateContext& operator=(const OriginalFigureUpdateContext& other){
        if(this==&other)return *this;
        static_cast<OriginalFigureUpdateFields&>(*this)=other;
        bool same=figures.size()==other.figures.size();
        if(same){auto a=figures.begin();auto b=other.figures.begin();
            for(;a!=figures.end();++a,++b)if(a->first!=b->first){same=false;break;}}
        if(same){auto a=figures.begin();for(const auto& b:other.figures){a->second=b.second;++a;}}
        else figures=other.figures;
        return *this;
    }
};
inline bool cityStockpiled(const OriginalFigureUpdateContext& c,unsigned resource){
    return cityStockpiled(c.stockpiles,resource,c.silkStockpiled,c.finishedHolds)||cityFoodStockpiled(c.foodStockpiles,resource);
}
// HYPOTHESIS(plain-mill-food-hold): no dispatch ranking between mills,
// seasoning substitution or grand-market order is inferred. A hold can
// always be released if supply changes after the order was placed.
inline bool cityPlainMillHoldAvailable(const OriginalFigureUpdateContext& c){
    if(!c.buildings)return false;
    bool found=false;
    for(const auto& [slot,b]:*c.buildings){
        if(!slot||(b.alive!=1&&b.alive!=3))continue;
        if(b.type==60)return false;
        if(b.type!=53)continue;
        if(found||b.alive!=1||!b.storage)return false;
        for(const auto& bay:*b.storage)
            if(bay.amount&&(bay.resource==8||bay.resource==9))return false;
        found=true;
    }
    return found;
}
// Reuse private candidate storage without sharing a candidate across nested
// calls or threads. Every lease copies the complete source before use; a
// refused call simply releases its private candidate, as with a local copy.
class OriginalFigureCandidate {
    struct Pool {std::vector<std::unique_ptr<OriginalFigureUpdateContext>> slots;size_t depth=0;};
    static Pool& pool(){static thread_local Pool p;return p;}
    OriginalFigureUpdateContext* value_;
public:
    explicit OriginalFigureCandidate(const OriginalFigureUpdateContext& source){auto& p=pool();
        if(p.depth==p.slots.size())p.slots.push_back(std::make_unique<OriginalFigureUpdateContext>());
        value_=p.slots[p.depth].get();*value_=source;++p.depth;}
    ~OriginalFigureCandidate(){--pool().depth;}
    OriginalFigureCandidate(const OriginalFigureCandidate&)=delete;
    OriginalFigureCandidate& operator=(const OriginalFigureCandidate&)=delete;
    OriginalFigureUpdateContext& get(){return *value_;}
};
//5AD440's B0C projection for an entirely building-free grid. The pointer
//arm5AD79F..834 emits only10/1/2, all disjoint from B0C. River-object
//rewrites41F584..58F clear60000/80000000 and set80, also disjoint from
//the earlier road/bridge tests. This is never a full movement grid.
inline std::optional<std::vector<uint16_t>> originalFigureEmptyBuildingNetworkMasks(const OriginalFigureUpdateContext& context){
    if(context.terrain.size()!=51984||context.buildingOwners.size()!=51984||!context.buildings||
        !context.cropBase||!context.activeSide||*context.activeSide>228||
        std::any_of(context.buildingOwners.begin(),context.buildingOwners.end(),[](uint16_t owner){return owner!=0;})||
        std::any_of(context.buildings->begin(),context.buildings->end(),[](const auto& e){return e.second.type!=0;}))return std::nullopt;
    std::vector<uint16_t> masks(51984);
    for(unsigned y=0;y<*context.activeSide;++y)for(unsigned x=0;x<*context.activeSide;++x){const size_t cell=*context.cropBase+y*228+x;
        if(cell>=51984)return std::nullopt;const auto t=context.terrain[cell];
        if(t&0x100)continue;
        if(t&0x800){masks[cell]=t&0x40?4:0;continue;}
        if((t&0x80000)||(t&0x10004)==0x10004)continue;
        if((t&0x400)&&(t&0x40)&&!(t&0x800000))masks[cell]=0x100;
        else if(t&0x40)masks[cell]=4;
        else if(t&0x8008)return std::nullopt; //owner0 repair is effectful
    }
    return masks;
}
//534EBA rebuilds EC5A10:row-major road seeds,cardinal B0C traversal,
//first new neighbour followed immediately,others queued in the original1000
//entry ring. Bit8 needs terrain400;EB8F00 segment labels are not consumed.
inline std::optional<std::vector<uint8_t>> originalFigureRoadNetworks(const OriginalFigureUpdateContext& context){
    if(context.terrain.size()!=51984||!context.cropBase||!context.activeSide||*context.activeSide>228)return std::nullopt;
    const bool full=context.passability&&context.passability->fullMovementMasks&&context.passability->cells.size()==51984;
    std::optional<std::vector<uint16_t>> projection;
    std::vector<uint8_t> networks(51984);unsigned label=0;constexpr int offsets[]={-228,1,228,-1};
    for(unsigned y=0;y<*context.activeSide;++y)for(unsigned x=0;x<*context.activeSide;++x){const size_t seed=*context.cropBase+y*228+x;
        if(seed>=51984)return std::nullopt;if(networks[seed]||(context.terrain[seed]&0x44)!=0x40)continue;
        //4AF3C6..3E0 tests the terrain seed before4AF490 reads movement.
        //An empty road seed set has no movement-grid dependency.
        if(!full&&!projection){projection=originalFigureEmptyBuildingNetworkMasks(context);if(!projection)return std::nullopt;}
        if(++label>255)return std::nullopt;std::array<size_t,1000> queue{};size_t head=0,tail=0,cell=seed;
        for(size_t steps=0;;++steps){if(steps>51984)return std::nullopt;networks[cell]=uint8_t(label);std::optional<size_t> immediate;
            for(int delta:offsets){const int64_t next=int64_t(cell)+delta;
                if(next<0||next>=51984)continue;const auto mask=full?context.passability->cells[size_t(next)]:projection->at(size_t(next));
                if(!networks[size_t(next)]&&(mask&0xb0c)&&(!(mask&8)||(context.terrain[size_t(next)]&0x400))){
                    networks[size_t(next)]=uint8_t(label);
                    if(!immediate)immediate=size_t(next);else {queue[tail]=size_t(next);tail=(tail+1)%1000;}}}
            if(immediate)cell=*immediate;else {if(head==tail)break;cell=queue[head];head=(head+1)%1000;}}}
    return networks;
}
//42D790 clears the house vector/date through5178A0->444270 (year-10000),
// then registers loaded live houses. SAV19 tail533E71->517CC0->517DE0
// therefore recounts its accepting houses before publishing130F988.
inline bool originalFigurePopulationAfterLoad(OriginalFigureSavedServices& services,
    const std::map<size_t,OriginalFigureBuildingLink>& buildings){
    if(!services.population)return false;int64_t total=0;
    for(const auto& entry:buildings){const auto& h=entry.second;
        if(h.type>=2&&h.type<18&&h.alive&&h.alive!=2&&h.alive!=5&&h.alive!=6&&h.accepting)total+=h.residents;}
    if(total<INT32_MIN||total>INT32_MAX)return false;services.population->total=int32_t(total);return true;
}
//0x4189B0 advances both persisted registers31 times;destination0x59EDE0
// consumes first&0x7FFF after each call. No process-start seed is substituted.
inline uint16_t originalFigureRandomNext(OriginalFigureSavedServices& state){
    // 4189B0..4189CD stores the OLD 10C713C before advancing either
    // register. Combined callers validate the explicit cursor before entry.
    if(state.randomHistory){auto& h=*state.randomHistory;
        h.ring.at(h.cursor)=h.previous7;h.cursor=h.cursor==99?0:h.cursor+1;}
    for(unsigned n=0;n<31;++n){const auto advance=[](uint32_t value){
            return (value>>1)|((((value>>4)^value)&1u)<<30);};
        state.randomFirst=advance(state.randomFirst);state.randomSecond=advance(state.randomSecond);}
    if(state.randomHistory)state.randomHistory->previous7=state.randomFirst&127;
    return uint16_t(state.randomFirst&0x7fff);
}
//7665FD uses the calling thread's holdrand;7665F0 seeds it from time().
//An absent input refuses at the call;zero is a valid explicitly supplied state.
inline std::optional<uint16_t> originalFigureCrtRandomNext(OriginalFigureUpdateContext& context){
    if(!context.crtRandom)return std::nullopt;
    *context.crtRandom=*context.crtRandom*214013u+2531011u;++context.crtRandomCalls;
    return uint16_t((*context.crtRandom>>16)&0x7fff);
}
struct OriginalFigureRouteDirection {OriginalFigure state;OriginalFigureSavedServices services;};
//0x4E8B40, including0x4E8A30's reciprocal owner release. No route is generated.
inline std::optional<OriginalFigureRouteDirection> originalFigureSavedRouteDirection(
    const OriginalFigure& saved,const OriginalFigureSavedServices& services){
    if(saved.route<1||saved.route>=1000||saved.routeCursor<0||saved.routeLength<0||saved.routeLength>500||
        services.directions.size()!=500000)return std::nullopt;
    OriginalFigureRouteDirection out{saved,services};
    if(saved.routeCursor>=saved.routeLength){
        if(out.services.routeOwners[saved.route]==int(saved.slot))out.services.routeOwners[saved.route]=0;
        out.state.route=0;out.state.direction=8;
    }else out.state.direction=services.directions[size_t(saved.route)*500+size_t(saved.routeCursor)];
    return out;
}
inline std::optional<OriginalFigureUpdateContext> originalFigureUpdateContext(const OriginalFigureProfile& profile){
    if(profile.status!=OriginalFigureStatus::Complete||profile.declared!=2000||profile.parsed!=2000||profile.slots.size()!=2000)return std::nullopt;
    OriginalFigureUpdateContext out;out.view=profile.savedView;out.cellHeads=profile.cellHeads;out.factionModels=profile.factionModels;out.empireTraders=profile.empireTraders;
    for(auto f:profile.slots){
        if(f.slot>=2000)return std::nullopt;
        f.image=f.secondaryImage=0;
        if(!out.figures.emplace(f.slot,f).second)return std::nullopt;
        if(f.alive)out.highestLiveSlot=std::max(out.highestLiveSlot,f.slot);
    }
    for(size_t slot=1999;slot>0;--slot)if(!out.figures.at(slot).alive)out.freeSlots.push_back(slot);
    return out;
}
inline std::vector<size_t> originalFigureAnimalSlots(const OriginalFigureUpdateContext& context){
    if(context.animalRegistry)return *context.animalRegistry;
    std::vector<size_t> out;for(const auto& e:context.figures){const auto& f=e.second;
        if(f.slot&&f.alive&&f.type>=69&&f.type<=77)out.push_back(f.slot);}return out;
}
inline bool originalFigureAnimalRegistryBound(const OriginalFigureUpdateContext& context){
    if(context.animalRegistry)return true;
    for(size_t slot:context.allocatedSlots){const auto it=context.figures.find(slot);
        if(it!=context.figures.end()&&it->second.alive&&it->second.type>=69&&it->second.type<=77)return false;}
    return true;
}
//0x5D2030 reads eighteen numbers per row;0x4C9310(type,8) reads speed.
// Flagged fields remain unknown until the caller supplies the saved difficulty.
// This bounded parser accepts the documented comma/braces model grammar and
// publishes only after all five sections and their exact row counts close.
inline std::optional<std::map<unsigned,std::array<int32_t,18>>> originalFigureModels(const std::string& text,std::optional<unsigned> difficulty=std::nullopt){
    if(text.size()>100000)return std::nullopt;
    if(difficulty&&*difficulty>4)return std::nullopt;
    const char* names[]={"ALL MODS","ALL UNITTYPES","ALL FIGURES","ALL ENEMIES","ALL HEROES"};
    const size_t counts[]={5,12,83,42,12};
    std::array<std::vector<std::array<int32_t,18>>,5> rows;
    size_t at=0;
    for(size_t section=0;section<5;++section){
        const auto begin=text.find(names[section],at);if(begin==std::string::npos)return std::nullopt;
        at=begin+std::string(names[section]).size();
        const auto end=section<4?text.find(names[section+1],at):text.size();
        if(end==std::string::npos)return std::nullopt;
        while(true){const auto open=text.find('{',at);if(open==std::string::npos||open>=end)break;
            at=open+1;std::array<int32_t,18> values{};
            for(auto& value:values){
                while(at<end&&(text[at]==','||text[at]==' '||text[at]=='\t'||text[at]=='\r'||text[at]=='\n'))++at;
                bool negative=false;if(at<end&&text[at]=='-'){negative=true;++at;}
                if(at==end||text[at]<'0'||text[at]>'9')return std::nullopt;
                int64_t number=0;while(at<end&&text[at]>='0'&&text[at]<='9'){
                    number=number*10+text[at++]-'0';if(number>2147483648LL)return std::nullopt;}
                if(!negative&&number>INT32_MAX)return std::nullopt;
                value=int32_t(negative?-number:number);
                while(at<end&&(text[at]==' '||text[at]=='\t'||text[at]=='\r'||text[at]=='\n'))++at;
                if(at==end||text[at++]!=',')return std::nullopt;
            }
            while(at<end&&(text[at]==' '||text[at]=='\t'||text[at]=='\r'||text[at]=='\n'))++at;
            if(at==end||text[at++]!='}')return std::nullopt;
            rows[section].push_back(values);if(rows[section].size()>counts[section])return std::nullopt;
        }
        if(rows[section].size()!=counts[section])return std::nullopt;at=end;
    }
    std::map<unsigned,std::array<int32_t,18>> out;
    for(size_t type=0;type<rows[2].size();++type){const auto& row=rows[2][type];
        if(row[0]<0||size_t(row[0])>=rows[1].size())return std::nullopt;
        auto values=row;for(size_t field=1;field<18;++field)if(rows[1][row[0]][field]>0){
            //5D22E3..230B:low32 product,then unsigned division by100.
            values[field]=difficulty?int32_t(uint32_t(rows[0][*difficulty][field])*uint32_t(row[field])/100u):INT32_MIN;}
        out.emplace(unsigned(type),values);}
    return out;
}
inline std::optional<std::map<unsigned,int>> originalFigureModelSpeeds(const std::string& text){
    const auto models=originalFigureModels(text);if(!models)return std::nullopt;
    std::map<unsigned,int> out;for(const auto& row:*models)if(row.second[8]>=0&&row.second[8]<=255)out.emplace(row.first,row.second[8]);
    return out;
}
// Shared0x4E47A0 speed schedule. The phase byte is persisted; fractional
// speeds are not rounded into a constant number of steps.
inline std::pair<unsigned,uint8_t> originalFigureMovementSteps(unsigned speed,uint8_t phase){
    unsigned steps=3;uint8_t next=phase;
    switch(speed){
    case 0:steps=0;break;
    case 1:case 2:{const unsigned threshold=speed==1?2:1;steps=phase>threshold?1:0;next=phase>threshold?0:uint8_t(phase+1);break;}
    case 3:steps=phase==0?1:0;next=phase==0?1:0;break;
    case 4:case 5:steps=phase>(speed==4?1:2)?0:1;next=steps?uint8_t(phase+1):0;break;
    case 6:steps=1;break;
    case 7:case 8:case 9:steps=phase>(speed==7?2:speed==8?1:0)?2:1;next=steps==2?0:uint8_t(phase+1);break;
    case 10:case 11:steps=phase>(speed==10?1:2)?1:2;next=steps==1?0:uint8_t(phase+1);break;
    case 12:steps=2;break;
    case 13:case 14:steps=phase>(speed==13?2:1)?3:2;next=steps==3?0:uint8_t(phase+1);break;
    case 15:case 16:case 17:steps=phase>(speed==15?0:speed==16?1:2)?2:3;next=steps==2?0:uint8_t(phase+1);break;
    default:break;
    }
    return {steps,next};
}
//0x4E4C10 is the follower's observation of a leader phase. It does not
// advance that phase and its case13 differs from0x4E47A0.
inline unsigned originalFigureFollowerSteps(unsigned speed,uint8_t phase){
    if(speed<=6)return 1;
    switch(speed){case 7:return 1+unsigned(phase>2);case 8:return 1+unsigned(phase>1);
    case 9:return 1+unsigned(phase!=0);case 10:return 2-unsigned(phase>1);case 11:return 2-unsigned(phase>2);
    case 12:return 2;case 13:return 2-unsigned(phase>2);case 14:return 2+unsigned(phase>1);
    case 15:return 3-unsigned(phase!=0);case 16:return 3-unsigned(phase>1);case 17:return 3-unsigned(phase>2);
    default:return 3;}
}
struct OriginalFigureMovement {OriginalFigureUpdateStatus status;std::optional<OriginalFigure> state;};
inline int16_t originalFigureWord(int value){const unsigned bits=unsigned(value)&65535;return int16_t(bits>32767?int(bits)-65536:int(bits));}
inline uint8_t originalFigureDirectionTo(int x,int y,int targetX,int targetY){
    if(targetX==x)return targetY<y?0:targetY>y?4:8;
    if(targetX>x)return targetY<y?1:targetY>y?3:2;
    return targetY<y?7:targetY>y?5:6;
}
//5B2910/408BA0: eight sectors with axis threshold400 percent.
inline uint8_t originalFigureAttackDirection(int x,int y,int tx,int ty){
    const int dx=std::abs(tx-x),dy=std::abs(ty-y);
    if(!dx)return ty>y?4:0;if(!dy)return tx>x?2:6;
    if(dx>=4*dy)return tx>x?2:6;if(dy>=4*dx)return ty>y?4:0;
    return tx>x?(ty>y?3:1):(ty>y?5:7);
}
//5B2710 doubles5B2790's sixteen sectors; ratio uses408BA0 integer percent.
inline uint8_t originalFigureProjectileDirection(int x,int y,int tx,int ty){
    const int dx=std::abs(tx-x),dy=std::abs(ty-y);if(!dx)return ty>y?16:0;if(!dy)return tx>x?8:24;
    const int ratio=dx==dy?100:dx>dy?100*dx/dy:-100*dy/dx;
    unsigned sector=0;
    if(tx>x&&ty<y)sector=ratio>=500?4:ratio>=200?3:ratio>-200?2:ratio>-500?1:0;
    else if(tx>x)sector=ratio>=500?4:ratio>=200?5:ratio>-200?6:ratio>-500?7:8;
    else if(ty>y)sector=ratio>=500?12:ratio>=200?11:ratio>-200?10:ratio>-500?9:8;
    else sector=ratio>=500?12:ratio>=200?13:ratio>-200?14:ratio>-500?15:0;
    return uint8_t(2*sector);
}
// 5AF1C0 distances stop when the destination is dequeued. 5B18B0 then
// walks that field backwards, preferring the direction toward the source on
// equal distance, excluding the just-used reverse, and reversing the output.
inline std::optional<std::vector<uint8_t>> originalFigureEngineRoute(const OriginalFigurePassability& map,
    int x,int y,int targetX,int targetY,uint16_t allowed=0x51c,unsigned directions=8,bool* reached=nullptr){
    if(!map.fullMovementMasks||map.cells.size()!=51984)return std::nullopt;
    if(directions!=4&&directions!=8)return std::nullopt;
    const int64_t start=int64_t(map.spawn.cropBase)+x+228LL*y,target=int64_t(map.spawn.cropBase)+targetX+228LL*targetY;
    if(start<0||start>=51984||target<0||target>=51984)return std::nullopt;
    std::vector<int> distances(51984);std::vector<size_t> queue{size_t(start)};distances[size_t(start)]=1;
    constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};
    for(size_t at=0;at<queue.size();++at){const size_t cell=queue[at];if(cell==size_t(target))break;
        for(unsigned d=0;d<8;d+=2){const int64_t next=int64_t(cell)+delta[d];if(next<0||next>=51984)continue;
            if(!distances[size_t(next)]&&(map.cells[size_t(next)]&allowed)){
                distances[size_t(next)]=distances[cell]+1;queue.push_back(size_t(next));}}}
    if(reached)*reached=distances[size_t(target)]!=0;
    std::vector<uint8_t> reverse;if(!distances[size_t(target)])return reverse;
    size_t cell=size_t(target);unsigned exclude=8;int cx=targetX,cy=targetY;
    constexpr int dx[]={0,1,1,1,0,-1,-1,-1},dy[]={-1,-1,0,1,1,1,0,-1};
    while(distances[cell]>1&&reverse.size()<500){int best=distances[cell];unsigned chosen=8;
        const unsigned toward=originalFigureDirectionTo(cx,cy,x,y);
        for(unsigned d=0;d<8;d+=directions==8?1:2){const int64_t next=int64_t(cell)+delta[d];if(d==exclude||next<0||next>=51984)continue;
            const int value=distances[size_t(next)];if(value&&(value<best||(value==best&&(d==toward||chosen==8)))){best=value;chosen=d;}}
        if(chosen==8)return std::vector<uint8_t>{};
        cell=size_t(int64_t(cell)+delta[chosen]);cx+=dx[chosen];cy+=dy[chosen];exclude=(chosen+4)&7;reverse.push_back(uint8_t(exclude));
    }
    if(reverse.size()>=500)return std::vector<uint8_t>{};
    std::reverse(reverse.begin(),reverse.end());return reverse;
}
// HYPOTHESIS(canal-mode19-grid): 5223B0's Qin classes are represented by
// values with the same 520DE0/5221C0 decisions. Several road and canal
// categories are equivalent for mode 19; other building types refuse.
inline std::optional<std::vector<uint32_t>> originalCanalMode19Classes(const OriginalFigureUpdateContext& c){
    if(!c.activeSide || !c.cropBase || *c.activeSide==0 || *c.activeSide>228 ||
       *c.cropBase!=((228-*c.activeSide)/2)*229 || c.terrain.size()!=51984 ||
       c.buildingOwners.size()!=51984 || !c.buildings)return std::nullopt;
    std::vector<uint32_t> result(51984,0x80000001U);
    for(unsigned y=0;y<*c.activeSide;++y)for(unsigned x=0;x<*c.activeSide;++x){
        const size_t cell=*c.cropBase+228*y+x;const uint32_t raw=c.terrain[cell],t=raw&0xaffede6fU;
        uint32_t category=2;
        if((raw&0x80000U) || (raw&0x10004U)==0x10004U)category=0x80000001U;
        // 471CF0's road/water byte selects 40 or 10000200. Both allow
        // the flood and the next-cell predicate for this mode.
        else if((raw&0x44U)==0x44U)category=2;
        else if(t&0x800U)category=2;
        else if(t&4U)category=0x10000200U;
        else if((t&0x40U) && !(t&8U))category=2;
        else if(raw&0x400U)category=8;
        else if(t&0x8008U){
            const auto owner=c.buildingOwners[cell];
            if(!owner)category=(t&0x8000U)?0x40000020U:2;
            else {const auto b=c.buildings->find(owner);if(b==c.buildings->end())return std::nullopt;
                const auto type=b->second.type;
                // 52272C maps Inspector to 52260E; both type tests fail,
                // and its vtable 7BD274+CC -> 416A50 returns false. 52253A
                // therefore writes class 4; the mode-19 flood admits its bit.
                // Ironworks type40 also reaches 52260E (below the jump
                // table), is neither a field nor a monument, and its
                // 7B7E24+CC is the same 416A50 false predicate.
                // Well72 indexes 52272C to 52260E; its +CC is 416A50.
                // Warehouse 54 and trading station 58 index 52272C to 52253A.
                // Fishing Quay 31 reaches 52260E (below the jump table), is
                // neither a field nor a monument, and 7C0C68+CC -> 416A50
                // returns false. Stoneworks 36 reaches the same false +CC.
                // 52272C selects 52260E for both guilds. Their +CC is 416A50, so
                // 522670 enters the same class-4 branch as the tower.
                // Watchtower 127 indexes 522775 to entry 7; 7BD4D4+CC is 416A50.
                if(type==31||type==36||type==40||type==54||originalBuildingSpecialSite(type)||type==58||type==72||type==124||type==125||type==127||type==209||type==235||type==236){category=4;result[cell]=category;continue;}
                // 52260E -> 4C11B0 identifies mulberry, hemp and millet
                // plots before the building virtual and writes class 2.
                if(originalFigureCropFieldType(type)){result[cell]=2;continue;}
                // HYPOTHESIS(player-city-mode19-classes): 52272C sends the
                // listed player-city types to 52260E. Markets 59/60 and the
                // entertainment space 71 share jump-table entry 1 at 52255A.
                // For these types its possible classes 2/4, and palace 82's
                // 2/4C001000, agree on both the 520DE0 flood and 5221C0
                // next-cell decision. Keep the representative 2 until a live
                // trace verifies the raw classes and monument callback state.
                // All house levels are below the jump table and reach 52260E.
                // A house is neither a field nor a monument, so +CC selects
                // class 2 or 4. Both admit the same mode-19 movement.
                if((type>=2&&type<=17)||originalDynastyExtra(type)){result[cell]=2;continue;}
                switch(type){case 126:case 35:case 38:case 43:case 44:case 47:case 52:case 53:
                    case 59:case 60:case 62:case 65:case 66:case 67:case 68:case 69:case 71:case 82:case 119:case 122:
                    case 192:case 193:case 207:case 208:case 211:case 212:case 214:case 215:case 219:case 239:
                        category=2;result[cell]=category;continue;default:break;}
                // 52272C indexes type 161 to 522676, which writes class 2.
                if(type!=83 && type!=94 && type!=161 && type!=233)return std::nullopt;
                if(type==83 && !b->second.canalConstruction)return std::nullopt;
                category=2; // these traced vtables have equivalent mode-19 decisions
            }
        }else if(t&0x200U)category=(raw&0x800400U)?2:0x80000001U;
        else if(t&0x4000U)category=0x40000010U;
        result[cell]=category;
    }
    return result;
}
// HYPOTHESIS(player-ferry-walker): try a linked landing pair when the
// ordinary route fails. A route marker transfers the walker between the two
// landward approaches. DATA1024 spawns a timed sampan for this crossing.
inline constexpr uint8_t originalFerryRouteStep=0x80;
inline std::pair<int,int> originalFerryApproach(const OriginalFigureBuildingLink& b){
    constexpr int dx[]={0,-1,1,2},dy[]={2,1,-1,0};
    const auto o=b.roamDirection&3;
    return {b.x+dx[o],b.y+dy[o]};
}
inline const OriginalFigureBuildingLink* originalFerryPeer(const OriginalFigureUpdateContext& c,size_t slot,
        const OriginalFigureBuildingLink& b){
    if(b.type!=210||b.alive!=1||!b.nextBuilding||*b.nextBuilding<=0)return nullptr;
    const auto peer=c.buildings->find(size_t(*b.nextBuilding));
    return peer!=c.buildings->end()&&peer->second.type==210&&peer->second.alive==1&&
        peer->second.nextBuilding==int(slot)?&peer->second:nullptr;
}
inline std::vector<uint8_t> originalFerryRoute(const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(!c.buildings||!c.passability||originalFigureWildlifeType(f.type)||f.type==46||f.type==49)return {};
    for(const auto& [slot,b]:*c.buildings)if(const auto* peer=originalFerryPeer(c,slot,b)){
        const auto [x,y]=originalFerryApproach(b);const auto [tx,ty]=originalFerryApproach(*peer);
        bool before=false,after=false;
        auto first=originalFigureEngineRoute(*c.passability,f.x,f.y,x,y,0xb1d,4,&before);
        if(!before||!first||(first->empty()&&(f.x!=x||f.y!=y)))continue;
        const auto last=originalFigureEngineRoute(*c.passability,tx,ty,f.destinationX,f.destinationY,0xb1d,4,&after);
        if(!after||!last||(last->empty()&&(tx!=f.destinationX||ty!=f.destinationY))||
            first->size()+last->size()>=499)continue;
        first->push_back(originalFerryRouteStep);first->insert(first->end(),last->begin(),last->end());
        return std::move(*first);
    }
    return {};
}
inline bool originalFigureGenerateRoute(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if((f.movementMode!=0&&f.movementMode!=1&&f.movementMode!=3&&f.movementMode!=5&&f.movementMode!=7&&f.movementMode!=11&&f.movementMode!=17&&f.movementMode!=18&&f.movementMode!=19)||f.effectDraw||!context.services||context.services->directions.size()!=500000||!context.passability)return false;
    auto route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY);if(!route)return false;
    if(f.movementMode==0){ // 4E8793 -> 5AE740: B1D flood, eight-direction backtrack.
        route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb1d,8);
    }
    if(f.movementMode==1){ //4E8523/5B00D0(1)/5B0360:B0C flood,4 then8 backtrack.
        bool reached=false;route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c,4,&reached);
        if(reached&&route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c);
    }
    if(f.movementMode==11){ // 4E8839: road flood first, then 5AFD70's B9C flood.
        bool reached=false;route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c,4,&reached);
        if(reached){if(route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c);}
        else {route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb9c,8,&reached);
            if(!reached)return false;} // Unsuccessful fallback retains its strict boundary.
    }
    if(f.movementMode==7){ //5AFB00->5AFC00,then4E8940's4/8 backtrack.
        bool reached=false;route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0x12c,4,&reached);
        if(reached&&route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0x12c);}
    if(f.movementMode==18){ //4E83E0 case18->5B00D0(0)->5B0220:10C.
        bool reached=false;route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0x10c,4,&reached);
        if(reached&&route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0x10c);}
    if(f.movementMode==19){ // 4E854D -> 520DE0 / 521130, then 5B18B0(8).
        const auto derived=context.routeTerrainClasses?std::optional<std::vector<uint32_t>>{}:originalCanalMode19Classes(context);
        const auto* classes=context.routeTerrainClasses?&*context.routeTerrainClasses:derived?&*derived:nullptr;
        if(!classes || classes->size()!=51984 || context.passability->cells.size()!=51984)return false;
        auto map=*context.passability;
        for(size_t cell=0;cell<51984;++cell)map.cells[cell]=(classes->at(cell)&0x4c001cceU)?1:0;
        route=originalFigureEngineRoute(map,f.x,f.y,f.destinationX,f.destinationY,1,8);
    }
    if(f.movementMode==3){
        const int64_t target=int64_t(context.passability->spawn.cropBase)+f.destinationX+228LL*f.destinationY;
        if(target<0||target>=51984)return false;
        //4E83E0 mode3:4FA3D0=true, destination B1C, road B0C flood,
        //four-direction backtrack then eight; if road flood fails, B1D.
        if(!(context.passability->cells[size_t(target)]&0xb1c))route=std::vector<uint8_t>{};
        else {bool roadReached=false;route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c,4,&roadReached);
            if(roadReached){if(route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb0c);}
            else route=originalFigureEngineRoute(*context.passability,f.x,f.y,f.destinationX,f.destinationY,0xb1d);}
    }
    if(f.movementMode==17){ //4E83E0->5AEA60->5AEB60/5AEBB0.
        auto map=*context.passability;const int64_t target=int64_t(map.spawn.cropBase)+f.destinationX+228LL*f.destinationY;
        if(target<0||target>=51984||context.terrain.size()!=51984||context.buildingOwners.size()!=51984||!context.buildings)return false;
        if(!(map.cells[size_t(target)]&0xb3c))route=std::vector<uint8_t>{};
        else {for(size_t cell=0;cell<51984;++cell)if((map.cells[cell]&0x13d)&&(context.terrain[cell]&0x10000000)){
                const auto owner=context.buildings->find(context.buildingOwners[cell]);
                if(owner==context.buildings->end()||!originalFigureCropFieldType(owner->second.type))map.cells[cell]=0;}
            route=originalFigureEngineRoute(map,f.x,f.y,f.destinationX,f.destinationY,0x13d);}
    }
    if(!route)return false;
    if(route->empty()&&(f.x!=f.destinationX||f.y!=f.destinationY))route=originalFerryRoute(f,context);
    f.route=f.routeCursor=f.routeLength=0;size_t selected=0;
    for(size_t n=1;n<1000;++n){const int owner=context.services->routeOwners[n];const auto found=context.figures.find(size_t(owner));
        if(!owner||owner<0||found==context.figures.end()||found->second.route!=int(n)||found->second.alive!=1){
            if(found!=context.figures.end()&&found->second.route==int(n)&&found->second.alive!=1)found->second.route=0;
            context.services->routeOwners[n]=0;selected=n;break;}}
    if(selected&&!route->empty()){std::copy(route->begin(),route->end(),context.services->directions.begin()+selected*500);
        context.services->routeOwners[selected]=int16_t(f.slot);f.route=int16_t(selected);f.routeLength=int16_t(route->size());f.progress=20;}
    if(f.route)f.direction=context.services->directions[size_t(f.route)*500];
    else {const auto direction=originalFigureDirectionTo(f.x,f.y,f.destinationX,f.destinationY);f.direction=direction==8?8:10;}
    return true;
}
// 4E8BC0's default branch with full transport gates and cited owner predicates.
// Bridge, ferry creation and uncited building predicates refuse.
inline bool originalFigureValidateNextDirection(OriginalFigure& f,const OriginalFigureUpdateContext& context){
    if(f.direction>7)return true;
    constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};const int64_t cell=int64_t(f.cell)+delta[f.direction];
    if(cell<0||cell>=51984||context.terrain.size()!=51984||context.movementMasks.size()!=51984||f.effectDraw||
        (f.type>=58&&f.type<=62)||f.type==78||
        (f.type==79&&(!originalSavedNuWa(f)||f.action!=6||f.movementMode!=3)))return false;
    const auto mask=context.movementMasks[size_t(cell)];
    const auto terrain=context.terrain[size_t(cell)];const auto t=terrain&0xaffeef5fu;
    if(f.movementMode==19){ // 4E8CE1 -> 5221C0; 4E90E5 always tests terrain bit100.
        const auto derived=context.routeTerrainClasses?std::optional<std::vector<uint32_t>>{}:originalCanalMode19Classes(context);
        const auto* classes=context.routeTerrainClasses?&*context.routeTerrainClasses:derived?&*derived:nullptr;
        if(!classes || classes->size()!=51984)return false;
        const auto category=classes->at(size_t(cell));
        const bool blocked=category==0x80000001U || category==0x2000 || category==0x40000010U ||
            category==0x20000100U || (category==0x40000020U && !(context.terrain[size_t(cell)]&0x40));
        if(blocked || (t&0x100))f.direction=9;
        return true;
    }
    if(mask==0xffff||(mask&0x200)||((t&4)&&!(terrain&0x40))||
        (f.movementMode!=0&&f.movementMode!=1&&f.movementMode!=3&&f.movementMode!=5&&f.movementMode!=7&&f.movementMode!=11&&f.movementMode!=17&&f.movementMode!=18))return false;
    if(t&0x100){f.direction=9;return true;}
    if(mask&0x800)return true; //4E8D7F jumps to final terrain100 test
    if(t&(0x40|0x400)){
        if(!(t&8))return true;
        if(!context.roadblockGate)return false;
        if(!*context.roadblockGate)return true; //4E907C,zero bypasses owner gates.
        return false;
    }
    if(t&0xc000){f.direction=9;return true;}
    if(t&8){
        // 4E8F5F rereads the raw terrain word. 4E8F6C admits all but
        // type 78, which the special figure gate above already withholds.
        if(terrain&0x10000000u)return true;
        if(context.buildingOwners.size()!=51984||!context.buildings)return false;
        const auto owner=context.buildingOwners[size_t(cell)];if(!owner)return true;
        const auto found=context.buildings->find(owner);if(found==context.buildings->end())return false;
        const auto type=found->second.type;
        if(originalFigureCropFieldType(type))return true; //4C11B0 jumps to final terrain100 gate
        if(type==0x7e)return true; //4E90AD type79 separately refused
        if(type==59||type==60){
            const auto origin=found->second.cell;
            if(origin>=51984-456||origin%228>=226)return false;
            // A market owns its pavement and each stall owns its own four
            // cells. Exactly one of these two descriptor positions is paved.
            const bool rotated=context.buildingOwners[origin+2]==owner;
            if(rotated==(context.buildingOwners[origin+456]==owner))return false;
            const int x=int(cell%228)-int(origin%228),y=int(cell/228)-int(origin/228);
            const bool aisle=type==60?(rotated?x==3&&y>=0&&y<6:y==3&&x>=0&&x<6):originalCommonMarketAisle(rotated,x,y);
            if(!aisle)f.direction=9;
            return true;
        }
        if(!originalFigureBuildingPassThroughFalse(type))return false;
        f.direction=9;return true;
    }
    return true;
}
// 59DB70 pushes the candidate first: the cdecl relation call sees the
// pheasant as its first argument. Its +80 virtual is always false.
inline std::optional<bool> originalFigurePheasantThreat(const OriginalFigure& candidate,
    const OriginalFigureUpdateContext& context){
    if(!candidate.alive||candidate.action==4||(candidate.type>=75&&candidate.type<=77)||
        candidate.type==46||candidate.type==49||candidate.type==79)return false;
    if(candidate.type==78)return std::nullopt; // 4E539F needs the candidate's formation gate.
    const auto model=context.models.find(candidate.type);
    if(model==context.models.end()||model->second[0]<0||model->second[0]>=12)return std::nullopt;
    if(model->second[5]==INT32_MIN||(!model->second[5]&&model->second[2]==INT32_MIN))return std::nullopt;
    if(!model->second[5]&&!model->second[2])return false;
    const auto prey=context.models.find(76);
    if(prey==context.models.end()||prey->second[0]!=6)return std::nullopt;
    // 84E5C0: the category-6 row is positive only against category 5.
    return model->second[0]==5;
}
// Complete, correctly linked acyclic lists are the bounded domain of the
// original repair-capable unlink/append helpers. Mutate a private context only.
inline bool originalFigureRelink(OriginalFigure& f,uint32_t cell,OriginalFigureUpdateContext& context){
    if(context.cellHeads.size()!=51984||f.cell>=51984||cell>=51984||!context.figures.count(f.slot))return false;
    const auto list=[&](uint32_t at)->std::optional<std::vector<size_t>>{
        std::vector<size_t> out;std::set<size_t> seen;
        for(size_t slot=context.cellHeads[at];slot;){const auto it=context.figures.find(slot);
            if(slot>=2000||it==context.figures.end()||!seen.insert(slot).second||originalFigureDrawCell(it->second)!=at)return std::nullopt;
            out.push_back(slot);slot=it->second.next;}
        return out;};
    if(originalFigureDrawCell(f)>=51984)return false;
    const uint32_t oldCell=uint32_t(originalFigureDrawCell(f));auto newFigure=f;newFigure.cell=cell;
    const uint64_t newDraw=originalFigureDrawCell(newFigure);if(newDraw>=51984)return false;const auto newCell=uint32_t(newDraw);
    auto old=list(oldCell),next=list(newCell);if(!old||!next||std::count(old->begin(),old->end(),f.slot)!=1)return false;
    old->erase(std::find(old->begin(),old->end(),f.slot));
    const auto write=[&](uint32_t at,const std::vector<size_t>& slots){context.cellHeads[at]=slots.empty()?0:uint16_t(slots.front());
        for(size_t n=0;n<slots.size();++n)context.figures.at(slots[n]).next=n+1<slots.size()?uint16_t(slots[n+1]):0;};
    write(oldCell,*old);if(newCell==oldCell)next=old;
    next->push_back(f.slot);f.cell=cell;f.next=0;context.figures.at(f.slot)=f;write(newCell,*next);return true;
}
//4E77C0: signed elevation comparisons and lookahead use the current route
//cursor (already advanced at the segment boundary), never the saved image.
inline bool originalFigureCellHeight(OriginalFigure& f,const OriginalFigureUpdateContext& context){
    if(f.cell>=51984||context.terrain.size()!=51984)return false;
    const uint32_t flags=context.terrain[f.cell];const auto prior=f.state85;
    // 424300 tests road+bridge terrain; 4242B0 tests a road owned by
    // a canal part. Figure/Pheasant/Emissary virtual+84 is 4E1C40 (true).
    if((flags&0x40)&&context.buildings&&context.buildingOwners.size()==51984){
        const auto owner=context.buildings->find(context.buildingOwners[f.cell]);
        const bool canal=owner!=context.buildings->end()&&owner->second.type==83;
        if((flags&4)||canal){
            if(f.runtimeClass!=OriginalFigureClass::Figure&&f.runtimeClass!=OriginalFigureClass::Pheasant&&
               f.runtimeClass!=OriginalFigureClass::Emissary)return false;
            f.water=1;f.state85=(flags&4)?100:101;f.drawClass=(flags&4)?0:1;f.cartStyle=0;
            if(f.type==10&&owner!=context.buildings->end()&&owner->second.canalConstruction){
                f.state85=20;f.cartStyle=f.height=owner->second.canalConstruction->crossingHeight;}
            if(prior==100||prior==101)f.drawClass=0;
            return true;}}
    if(flags&4)return false; // Non-road bridge shapes remain unbound.
    f.water=bool(flags&0x40);
    if(flags&(0x800000|0x10000400)){
        if(context.elevation.size()!=51984||!context.cropBase)return false;
        unsigned direction=f.direction<8?f.direction:f.previousDirection<8?f.previousDirection:0;
        if(f.routeCursor<f.routeLength){if(f.route<1||f.route>=1000||f.routeCursor<0||f.routeCursor>=500||
                !context.services||context.services->directions.size()!=500000)return false;
            direction=context.services->directions[size_t(f.route)*500+size_t(f.routeCursor)]&7;}
        constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};
        const int64_t old=int64_t(*context.cropBase)+f.priorX+228LL*f.priorY;
        const int64_t ahead=int64_t(f.cell)+delta[direction]*((flags&0x800000)?2:1);
        if(old<0||old>=51984||ahead<0||ahead>=51984)return false;
        const auto height=[&](size_t cell){const unsigned n=context.elevation[cell];return n>127?int(n)-256:int(n);};
        const int current=height(f.cell),before=height(size_t(old)),after=height(size_t(ahead));
        if(flags&0x800000){if(!f.state85){f.state85=40;
                if(current<before){f.cartStyle=0;f.height=40;}
                else if(current<after){f.cartStyle=40;f.height=0;}
                else if(before<current){f.cartStyle=0;f.height=40;}
                else if(current>after){f.cartStyle=40;f.height=0;}}}
        else if(current<before){f.state85=20;f.cartStyle=0;f.height=40;}
        else if(current<after){f.state85=20;f.cartStyle=40;f.height=0;}
        else {f.state85=0;f.cartStyle=f.height=0;}
        // 4E7D21 runs after the slope branch. Only the low byte of the
        // owning part's +58 sets the walking height and its target.
        if(f.type==10){
            if(context.buildingOwners.size()!=51984 || !context.buildings)return false;
            const auto ownerId=context.buildingOwners[f.cell];
            if(ownerId && ownerId<=INT16_MAX){
                const auto owner=context.buildings->find(ownerId);
                if(owner==context.buildings->end())return false;
                if(owner->second.canalConstruction){
                    f.state85=20;
                    f.cartStyle=f.height=owner->second.canalConstruction->crossingHeight;
                }else if(originalBuildingMonument(owner->second.type))return false;
            }
        }
    }else {f.state85=0;f.height=0;}
    if(prior==100||prior==101)f.drawClass=0;
    return true;
}
// 4E9346 -> 568E30 -> 578EE0: a constructed canal part returns
// subtype1, while phase zero leaves the prior height unchanged. 424EB0
// indexes the four 816C28 profiles by connected road span and progress.
inline bool originalFigureCanalBridgeHeight(OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(f.state85!=101||f.cell>=51984||(f.direction>7&&!(f.direction==8&&f.type==20))||f.progress>19||c.view>6||(c.view&1)||
       c.terrain.size()!=51984||c.buildingOwners.size()!=51984||!c.buildings)return false;
    const auto owner=c.buildings->find(c.buildingOwners[f.cell]);
    if(owner==c.buildings->end()||owner->second.type!=83||!owner->second.canalConstruction)return false;
    if(owner->second.canalConstruction->phase<=0)return true;
    // 424330 reverses the absolute direction only for a backward span scan.
    // An arriving trailer retains direction 8. In a forward scan the next
    // entry at 7AB4F4 supplies a cell displacement of 28.
    constexpr int delta[]={-228,-227,1,229,228,227,-1,-229,28};
    int relative=int(f.direction)-int(c.view);if(relative<0)relative+=8;
    int direction=int(f.direction);if(relative!=2&&relative!=4)direction=direction>=4?direction-4:direction+4;
    const auto kind=[&](size_t cell){if(!(c.terrain[cell]&0x40))return 0;
        const auto part=c.buildings->find(c.buildingOwners[cell]);
        if(part!=c.buildings->end()&&part->second.type==83)return 1;
        return (c.terrain[cell]&4)?2:0;};
    int64_t next=int64_t(f.cell)+delta[direction];if(next<0||next>=51984)return false;
    const int wanted=kind(size_t(next));unsigned span=0;
    if(wanted)while(next>=0&&next<51984&&kind(size_t(next))==wanted){++span;next+=delta[direction];}
    if(next<0||next>=51984)return false;
    if(span>=4){f.height=0;return true;}
    constexpr uint8_t profiles[4][20]={
        {15,16,17,18,19,19,20,21,22,23,0,2,4,6,8,9,11,13,14,15},
        {28,29,29,30,30,30,30,30,30,30,25,26,27,27,28,28,29,29,29,29},
        {28,28,28,27,27,26,26,25,25,24,31,31,31,33,31,31,30,30,30,30},
        {15,14,12,11,10,9,8,6,5,3,25,24,24,23,22,21,20,19,18,17}};
    // HYPOTHESIS(canal-trailer-arrival-height): DATA1024 at view zero
    // indexes beyond the four direction permutations for arrival direction 8.
    // These are the resulting height bytes for each span and substep.
    // Keep the lookup bounded in native code. Verify the stored byte at
    // 4E7707 during a warehouse turnaround on an original canal road.
    if(relative==8){
        constexpr uint8_t arrivalHeights[4][20]={
            {0,0,16,15,25,19,15,15,20,255,252,15,25,0,252,15,10,8,15,15},
            {224,0,26,28,31,2,4,28,25,0,252,28,31,0,252,28,27,26,4,28},
            {150,255,11,28,25,19,22,28,5,0,252,28,25,190,252,28,18,20,22,28},
            {56,0,0,15,0,26,24,15,255,0,252,15,0,62,252,15,0,0,24,15}};
        f.height=arrivalHeights[span][f.progress];return true;
    }
    const unsigned group=unsigned(relative)/2;const unsigned progress=(group==1||group==2)?19-f.progress:f.progress;
    f.height=profiles[span][progress];return true;
}
//0x5B2730: octant from(x1,y1)to(x2,y2);8 is the same point and is clamped to0.
inline int originalFigureCombatDirection(int x1,int y1,int x2,int y2){
    if(x1>x2)return y1>y2?7:y1==y2?6:5;
    if(x1==x2)return y1>y2?0:y1==y2?8:4;
    return y1>y2?1:y1==y2?2:3;
}
//0x4E54E0: begin contact. The only unmodelled side effect is the 4EA120(A,0)
//sound/event dispatch, whose single 7665FD draw the caller consumes. 78/79
//emissary calls are refused by the caller. Direction
//uses B's current cell when B stands on its destination, otherwise B's prior
//cell, exactly like the 0x1C+0x2C comparison at4E5563.
inline void originalFigureBeginContact(OriginalFigure& a,OriginalFigure& b){
    if(a.action==5||b.action==4)return;
    a.previousAction=a.action;a.action=5;
    a.combatOpponent=int16_t(b.slot);a.attackers[0]=int16_t(b.slot);a.attackerCount=1;
    a.attackFrame=0;a.frame=0;
    const bool stationary=b.x==b.destinationX&&b.y==b.destinationY;
    int direction=originalFigureCombatDirection(a.priorX,a.priorY,
        stationary?b.x:b.priorX,stationary?b.y:b.priorY);
    if(direction>=8)direction=0;
    a.attackDirection=uint8_t(direction);
    if(b.action!=5){
        b.previousAction=b.action;b.action=5;b.attackFrame=0;
        b.attackDirection=uint8_t((a.attackDirection+4)&7);
    }
    if(b.attackerCount==0){b.attackers[0]=int16_t(a.slot);b.combatOpponent=int16_t(a.slot);b.attackerCount=1;}
    else if(b.attackerCount==1){b.attackers[1]=int16_t(a.slot);b.attackerCount=2;}
}
// Figure types 15..17 share 4D0390 and the ordinary damage case against a Watchman.
inline bool originalFigureWatchOpponent(unsigned type){return type>=15 && type<=17;}
inline bool originalFigureWatchPair(unsigned first,unsigned second){
    return (first==29&&originalFigureWatchOpponent(second))||(second==29&&originalFigureWatchOpponent(first));
}
inline bool originalFigureHunterMuggerPair(unsigned first,unsigned second){
    return (first==40&&second==15)||(first==15&&second==40);
}
inline bool originalFigureSalamanderPheasantPair(unsigned first,unsigned second){
    return (first==72&&second==76)||(first==76&&second==72);
}
// 59A3B0 identifies both figures as animals. 4E53EF checks the mover's
// action first, then 4E5410 calls its +80 virtual. All wildlife vtables
// use the direct model getter 4C9310 for the neighbour's attack columns.
inline std::optional<bool> originalFigureWildlifeContact(
    OriginalFigure& mover,const std::array<int32_t,18>& moverModel,
    const std::array<int32_t,18>& neighbourModel,OriginalFigureUpdateContext& context){
    const int first=moverModel[0],second=neighbourModel[0];
    if(first<5||first>6||second<5||second>6)return std::nullopt;
    if(mover.action==20)return false;
    // 59F240 checks signed +D4 and +D0. Types 75..77 use 413A00.
    bool aggressive=mover.type<=74&&mover.cooldowns[0]<=0&&mover.cooldowns[1]<=0;
    if(aggressive&&mover.type==71){
        // Panda +80 (7BB120 -> 5A0340) can draw and write +D4 even
        // when the relation byte is zero.
        if(!context.services)return std::nullopt;
        if(originalFigureRandomNext(*context.services)%100<75){
            mover.cooldowns[1]=250; // +D0 virtual 4C97C0
            aggressive=false;
        }
    }
    if(!aggressive&&!neighbourModel[5]){
        if(neighbourModel[2]==INT32_MIN)return std::nullopt;
        if(!neighbourModel[2])return false;
    }
    // 4E54D7 reads 84E578 + 12*first + second. The four wildlife
    // entries (5,5), (5,6), (6,5), (6,6) are 0,1,1,0.
    return first!=second;
}
inline OriginalFigureUpdateStatus originalFigureCrossCell(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(f.direction>7||context.terrain.size()!=51984||!context.cropBase||
        int64_t(*context.cropBase)+f.x+228LL*f.y!=f.cell)return OriginalFigureUpdateStatus::CellContext;
    constexpr int dx[]={0,1,1,1,0,-1,-1,-1},dy[]={-1,-1,0,1,1,1,0,-1};
    const int64_t cell=int64_t(f.cell)+dx[f.direction]+228*dy[f.direction];
    if(cell<0||cell>=51984)return OriginalFigureUpdateStatus::CellContext;
    if((f.type!=10&&f.type!=11&&f.type!=12&&f.type!=13&&(f.type<14||f.type>17)&&f.type!=19&&f.type!=20&&f.type!=21&&f.type!=22&&f.type!=23&&f.type!=24&&f.type!=26&&
         f.type!=27&&f.type!=28&&f.type!=29&&f.type!=30&&f.type!=31&&f.type!=32&&f.type!=34&&f.type!=35&&f.type!=36&&f.type!=39&&f.type!=40&&f.type!=41&&f.type!=42&&f.type!=44&&f.type!=45&&f.type!=46&&f.type!=47&&!originalFigureWildlifeType(f.type)&&!originalSavedNuWa(f)&&f.type!=80&&f.type!=81&&f.type!=82))
        return OriginalFigureUpdateStatus::MovementHeight;
    auto next=f;next.priorX=f.x;next.priorY=f.y;
    next.x=originalFigureWord(int(f.x)+dx[f.direction]);next.y=originalFigureWord(int(f.y)+dy[f.direction]);
    next.priorCell=uint32_t(int64_t(*context.cropBase)+next.priorX+228LL*next.priorY);
    if(!originalFigureRelink(next,uint32_t(cell),context))return OriginalFigureUpdateStatus::CellContext;
    if(!originalFigureCellHeight(next,context))return OriginalFigureUpdateStatus::MovementHeight;
    //0x4E57A0 has no combat work for a mover whose type is1/2/3/9 (4E57CF
    // compares +12, the type), model category0, or an empty destination list.
    const auto model=context.models.find(f.type);
    // Emissary vtable 7ACD68+144 is 413A00 (false), so the ordinary
    // category and neighbour checks below also apply to it.
    const auto head=context.cellHeads[size_t(cell)];
    // Vulture 7BAEF8+144 returns true for either argument at 4E5802/5814.
    // The second argument is the head, even when the cell has later links.
    if(head&&next.type!=70&&context.figures.at(head).type!=70&&
       context.figures.at(head).action!=4&&!next.hidden&&next.action!=4&&next.action!=5&&
       (model==context.models.end()||model->second[0]!=0)){
        for(size_t slot=head;slot;slot=context.figures.at(slot).next)
            if(slot!=f.slot){auto& other=context.figures.at(slot);
                if(other.type==1||other.type==2||other.type==3||other.type==9)continue; //4E58AC->4E58C6 skips effect neighbours
                //4E5340: both Pheasants have virtual+80=false; the other's
                // model attack columns5/2 zero return before relation lookup.
                if(next.type==76&&other.type==76&&model!=context.models.end()&&model->second[2]==0&&model->second[5]==0)continue;
                const auto otherModel=context.models.find(other.type);
                if(originalFigureWildlifeType(next.type)&&originalFigureWildlifeType(other.type)){
                    if(other.hidden)continue; // 4E58A1 follows the next link.
                    if(model==context.models.end()||otherModel==context.models.end())
                        return OriginalFigureUpdateStatus::CellCombat;
                    const auto hostile=originalFigureWildlifeContact(next,model->second,otherModel->second,context);
                    if(!hostile)return OriginalFigureUpdateStatus::CellCombat;
                    if(!*hostile||other.alive!=1||other.action==4||(other.action==5&&other.attackerCount>=2))continue;
                    if(!originalFigureSalamanderPheasantPair(next.type,other.type))return OriginalFigureUpdateStatus::CellCombat;
                    // 4E5A0D calls the same 4E54E0 contact as a watchman.
                    if(!originalFigureCrtRandomNext(context))return OriginalFigureUpdateStatus::CrtRandomRequired;
                    originalFigureBeginContact(next,other);
                    break;
                }
                if(next.type==11&&other.type==76&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    model->second[0]==1&&otherModel->second[0]==6)continue; //4E5340 relation(1,6)=0;4E5958 has no special pair callback.
                if(next.type==76&&other.type==11&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    model->second[0]==6&&otherModel->second[0]==1)continue; //4E5340 relation(6,1)=0;4E5958 has no special pair callback.
                if(next.type==76&&other.type==54&&otherModel!=context.models.end()&&
                    otherModel->second[2]==0&&otherModel->second[5]==0)continue; //4E542E: zero attacks; no special callback.
                if(next.type==40&&other.type==54&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    model->second[0]==2&&otherModel->second[0]==0)continue; //4E5340 relation(2,0)=0;no special pair callback.
                if(next.type==40&&other.type==76&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    model->second[0]>=0&&model->second[0]<=2&&otherModel->second[0]==6)continue; //84E578 rows0..2,col6=0 after Hunter attack qualification.
                if(next.type==76&&other.type==40&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    model->second[0]==6&&otherModel->second[0]>=0&&otherModel->second[0]<=2)continue; //4E53DE/4E54D0: row6,columns0..2=0.
                // 4E5340 reads relation row 1, column 0 as zero. The
                // immigrant, peddler and inspector have no 4E5958
                // special-pair callback for a hunter's projectile.
                if((next.type==11||next.type==23||next.type==39)&&other.type==54&&model!=context.models.end()&&otherModel!=context.models.end()&&
                   model->second[0]==1&&otherModel->second[0]==0)continue;
                const auto ordinary=[](unsigned type){switch(type){case 10:case 11:case 12:case 13:case 14:case 19:case 20:case 21:case 22:case 23:case 24:case 25:case 26:
                    case 27:case 28:case 29:case 30:case 31:case 32:case 34:case 35:case 36:case 39:case 40:case 41:case 42:case 44:case 45:case 47:case 80:case 81:case 82:return true;default:return false;}};
                // 4E5958 calls 5F0900 for either ordering. The ordinary
                // civilian relations 4->0/1, 1->4 and 4->4 in 84E578
                // are zero even when the robbery roll fails.
                if(next.type==15||other.type==15){
                    if(other.hidden||other.type==49)continue; // 4E58A1 / 4E5A28
                    if(model==context.models.end()||otherModel==context.models.end())
                        return OriginalFigureUpdateStatus::CellCombat;
                    auto& mugger=next.type==15?next:other;
                    auto& victim=next.type==15?other:next;
                    const auto muggerCategory=next.type==15?model->second[0]:otherModel->second[0];
                    const auto civilianCategory=next.type==15?otherModel->second[0]:model->second[0];
                    if(muggerCategory!=4)return OriginalFigureUpdateStatus::CellCombat;
                    //5F09C0 returns false for guard29 and type38 before the
                    //0x189A0 roll, so no RNG is consumed; the relation below
                    //then decides (category4 against guard category2 is1).
                    if(victim.type!=29&&victim.type!=38){
                        if(victim.type>=14&&victim.type<=17)continue; // 5F09F0 excludes offenders
                        // 5F09C0 excludes guards and type 38, not hunters.
                        // A failed 5F0900 roll falls through at 4E59A4 to
                        // the hostile 4/2 relation for a hunter (40).
                        const bool hunter=victim.type==40&&civilianCategory==2;
                        if(!ordinary(victim.type)||civilianCategory<0||(civilianCategory>1&&!hunter)||
                           victim.alive!=1||!context.services)return OriginalFigureUpdateStatus::CellCombat;
                        if(!(originalFigureRandomNext(*context.services)&3)){
                            ++context.services->muggings[0];
                            ++context.services->muggings[1];
                            victim.action=4;
                            mugger.action=8;
                            mugger.counter=20;
                            mugger.target=int16_t(victim.slot); // 4EBA80
                            victim.flags120|=2;
                            break;
                        }
                        if(!hunter)continue;
                    }
                }
                // 84E578 rows 0/1/4: civilians and other offenders are
                // neutral to a thief or bandit. Guards use a hostile category.
                if(model!=context.models.end()&&otherModel!=context.models.end()){
                    const bool movingOffender=(next.type==16||next.type==17)&&model->second[0]==4;
                    const bool otherOffender=(other.type==16||other.type==17)&&otherModel->second[0]==4;
                    if((movingOffender&&otherOffender)||
                       (movingOffender&&ordinary(other.type)&&otherModel->second[0]>=0&&otherModel->second[0]<=1)||
                       (otherOffender&&ordinary(next.type)&&model->second[0]>=0&&model->second[0]<=1))continue;
                }
                // The same zero relation applies to every ordinary type in
                // these categories, including canal laborer 10 and stone mason 82. Neither
                // side has a special-pair callback at 4E5958.
                if(model!=context.models.end()&&otherModel!=context.models.end()&&
                    ((next.type==76&&ordinary(other.type)&&model->second[0]==6&&otherModel->second[0]>=0&&otherModel->second[0]<=2)||
                     (ordinary(next.type)&&other.type==76&&model->second[0]>=1&&model->second[0]<=2&&otherModel->second[0]==6)))continue;
                // HYPOTHESIS(panda-civilian-pass): allow ordinary civilians (cat 1/2)
                // to pass a non-attacking Panda (71, cat 5) without combat refusal.
                // Verify 84E578 relation (1/2,5) and 5A0340 aggro against civilians in DATA1024.
                if(model!=context.models.end()&&otherModel!=context.models.end()&&
                    ((ordinary(next.type)&&other.type==71&&other.action!=5&&model->second[0]>=1&&model->second[0]<=2&&otherModel->second[0]==5)||
                     (next.type==71&&next.action!=5&&ordinary(other.type)&&model->second[0]==5&&otherModel->second[0]>=0&&otherModel->second[0]<=2)))continue;
                // HYPOTHESIS(saved-nuwa-patrol): the visitor shares streets
                // with ordinary civilians without starting a battle.
                if(model!=context.models.end()&&otherModel!=context.models.end()&&
                   ((originalSavedNuWa(next)&&ordinary(other.type)&&otherModel->second[0]>=0&&otherModel->second[0]<=2)||
                    (originalSavedNuWa(other)&&ordinary(next.type)&&model->second[0]>=0&&model->second[0]<=2)))continue;
                //84E578+12*category+other: rows1/2 columns0/1/2 are0.
                // These types have none of4E57A0's special-pair callbacks or
                //4E5340's animal qualifications; zero relation has no writes.
                if(ordinary(next.type)&&ordinary(other.type)&&model!=context.models.end()&&otherModel!=context.models.end()&&
                    (model->second[0]==1||model->second[0]==2)&&otherModel->second[0]>=0&&otherModel->second[0]<=2)continue;
                // 84E5AA and 84E594 are the reciprocal category 4/2 relation bytes.
                if((!originalFigureWatchPair(next.type,other.type)&&!originalFigureHunterMuggerPair(next.type,other.type))||
                   model==context.models.end()||otherModel==context.models.end()||
                   model->second[0]!=(originalFigureWatchOpponent(next.type)?4:2)||
                   otherModel->second[0]!=(originalFigureWatchOpponent(other.type)?4:2)){
                    return OriginalFigureUpdateStatus::CellCombat;}
                if(other.alive!=1||other.action==4)continue;
                if(other.action==5&&other.attackerCount>=2)continue; //4E59A4 clears the relation
                //4E54E0 calls4EA120(A,0), which calls7665FD once even with
                //sound off; the contact cannot start without that draw.
                if(!originalFigureCrtRandomNext(context))return OriginalFigureUpdateStatus::CrtRandomRequired;
                originalFigureBeginContact(next,other);
                break;
                }
    }
    f=next;context.figures.at(f.slot)=f;return OriginalFigureUpdateStatus::Computed;
}
// 4E92C0 moves one substep and applies the height profile at the current
// progress. Route following and patrols call it on opposite sides of the
// progress-10 cell crossing.
inline bool originalFigureMoveSubstep(OriginalFigure& f,uint32_t terrainFlags,const OriginalFigureUpdateContext* context){
    constexpr int dx[]={0,1,1,1,0,-1,-1,-1},dy[]={-1,-1,0,1,1,1,0,-1};
    if(f.direction<8){ // 4E92D8 skips the position change for a standing figure.
        f.subX=originalFigureWord(int(f.subX)+dx[f.direction]);f.subY=originalFigureWord(int(f.subY)+dy[f.direction]);
    }
    if(!f.state85){if(f.height)--f.height;}
    else if(f.state85==100){
        // HYPOTHESIS(player-bridge-height): route on a level deck until the
        // 8169C0 span and direction-dependent height profiles are bound.
        f.height=0;
    }else if(f.state85==101){if(!context||!originalFigureCanalBridgeHeight(f,*context))return false;}
    else {--f.state85;
        if(!f.state85){f.hidden=0;f.drawClass=0;}
        else {const auto approach=[&](){if(f.height<f.cartStyle)++f.height;else if(f.height>f.cartStyle)--f.height;};
            approach();if(!(terrainFlags&0x800000))approach();}
    }
    return true;
}
// 4E7EB0 follows the route with explicit cell crossing and owner service context.
inline bool originalFigureEntertainmentSegment(OriginalFigure&,OriginalFigureUpdateContext&);
inline OriginalFigureMovement originalFigureFollowRouteInContext(const OriginalFigure& saved,unsigned speed,uint32_t terrainFlags,
    OriginalFigureUpdateContext* context=nullptr){
    if(speed>255)return {OriginalFigureUpdateStatus::MovementModel,{}};
    const auto schedule=originalFigureMovementSteps(speed,saved.routePhase);
    auto f=saved;
    // 4E47A0 fractional-speed cases can skip 4E7EB0 altogether. Speed zero
    // is different: its case still calls 4E7EB0 with a zero step count.
    if(speed>0&&!schedule.first){f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};}
    if(f.route<1){if(!context||!originalFigureGenerateRoute(f,*context))return {OriginalFigureUpdateStatus::RouteGeneration,{}};
        if(!originalFigureValidateNextDirection(f,*context))return {OriginalFigureUpdateStatus::NextDirection,{}};
        if(f.direction>7&&f.direction!=originalFerryRouteStep){f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};}}
    //4E7EEA accepts a query-installed route with the previous arrival direction.
    //At progress19/20 the first step selects its new direction before movement.
    if((f.direction>7&&f.progress<19)||f.progress>20)return {OriginalFigureUpdateStatus::RouteBoundary,{}};
    for(unsigned step=0;step<schedule.first;++step){
        if(f.progress>=19){
            if(!context)return {OriginalFigureUpdateStatus::RouteBoundary,{}};
            //0x4EACD0: table service category-1 means no service-grid write.
            // A present owner needs the cited zero-return virtual chain below.
            if((f.type>=14&&f.type<=17)||f.type==27||f.type==39||f.type==29||f.type==28||f.type==23||f.type==30||f.type==31||f.type==32||f.type==33||f.type==34||f.type==35||f.type==36){if(!originalFigureEntertainmentSegment(f,*context))return {OriginalFigureUpdateStatus::SegmentService,{}};}
            else if(f.type!=10&&f.type!=11&&f.type!=12&&f.type!=13&&f.type!=19&&f.type!=20&&f.type!=21&&f.type!=22&&f.type!=24&&f.type!=26&&f.type!=40&&f.type!=41&&f.type!=42&&f.type!=44&&f.type!=45&&f.type!=47&&!originalFigureWildlifeType(f.type)&&!originalSavedNuWa(f)&&f.type!=80&&f.type!=81&&f.type!=82)
                return {OriginalFigureUpdateStatus::SegmentService,{}};
            if(f.owner&&(f.type<14||f.type>17)&&f.type!=27&&f.type!=39&&f.type!=29&&f.type!=28&&f.type!=23&&f.type!=30&&f.type!=31&&f.type!=32&&f.type!=34&&f.type!=35&&f.type!=36&&f.type!=26){if(!context->buildings)return {OriginalFigureUpdateStatus::SegmentService,{}};
                const auto owner=context->buildings->find(size_t(f.owner));
                // The supported stalls use 7B6C5C+28/+2C=429DF0/42A210.
                // Individually cited ordinary owner vtables:+28=429DF0,
                // +2C=42A210 returns0;4EACD0 still caps signed+1C at300.
                // Laborers’ Camp, Ironworks and Stoneworks have this pair at
                // 7B5020, 7B7E24 and 7B75E0. Both the mine worker and
                // goods cart read -1 from the service grid category table.
                // HYPOTHESIS(palace-carpenter-guild-service): type 52 has
                // the same zero-return service virtual as the mason guild.
                // HYPOTHESIS(palace-potter-guild-service): type 236 has the
                // same zero-return service pair; compare an original walker.
                // 5F5260 -> 5F5230: woodcutter vtable 7C06FC has
                // +28=429DF0 and +2C=42A210, the ordinary service pair.
                if(owner==context->buildings->end()||(owner->second.type!=0x21&&owner->second.type!=0x23&&owner->second.type!=0x2b&&owner->second.type!=0x2f&&owner->second.type!=0x35&&
                    owner->second.type!=0x36&&owner->second.type!=0x3a&&!originalFigureUsesStallParent(owner->second.type)&&owner->second.type!=0xc0&&owner->second.type!=0xc1&&owner->second.type!=0xef&&!(f.type==10&&owner->second.type==233)&&
                    !(f.type==82&&owner->second.type==0xeb)&&!(f.type==80&&owner->second.type==52)&&!(f.type==81&&owner->second.type==236)&&!(f.type==44&&((owner->second.type>=2&&owner->second.type<=17)||owner->second.type==209))&&!((f.type==41||(f.type==19&&f.subtype==10))&&owner->second.type==38)&&!((f.type==19||f.type==42)&&(owner->second.type==36||owner->second.type==40))&&
                    // HYPOTHESIS(live-ruin-cart-owner): 7B65E4's ordinary
                    // service pair is unchanged when a reused owner slot's
                    // ruin advances from pending (3) to live (1). Compare
                    // the next segment of an original kiln cart after reuse.
                    !(f.type==19&&owner->second.type==161&&(owner->second.alive==1||owner->second.alive==3))&&
                    // HYPOTHESIS(player-fishing-quay-owner-service): the
                    // Fishing Quay (0x7C0C68) shares the 51C9A0 industry
                    // base whose +28/+2C pair is the ordinary 429DF0/42A210,
                    // so its fish cart crosses segments like 36/40 carts.
                    !(f.type==19&&owner->second.type==31)&&
                    // HYPOTHESIS(saved-nuwa-patrol): a visiting hero
                    // does not run a priest's service hook at each corner.
                    !(originalSavedNuWa(f)&&owner->second.type==214)&&
                    // Lacquerware maker 5F5010 installs 7BF6C4: +28 is
                    // 429DF0 and +2C is the zero-return 42A210.
                    !(f.type==19&&owner->second.type==44)&&
                    // HYPOTHESIS(player-weaponsmith-production): weaponsmith carts
                    // cross segments with the same zero-return owner hook as 44.
                    !(f.type==19&&owner->second.type==226)&&
                    !((f.type==19||f.type==42)&&originalDynastyExtra(owner->second.type))&&
                    !(f.type==26&&originalOrchardShed(owner->second.type))&&
                    !(f.type==19&&f.subtype==20&&owner->second.type==54&&(f.action==19||f.action==13))))
                    return {OriginalFigureUpdateStatus::SegmentService,{}};
                if(owner->second.serviceCount>300)owner->second.serviceCount=300;}
            if(f.type==44){ // 84EE6C category 8; 4B9460 sets its three bits to 7.
                if(!context->services||context->services->serviceGrid.size()!=51984||f.cell>=51984)return {OriginalFigureUpdateStatus::SegmentService,{}};
                context->services->serviceGrid[f.cell]|=uint32_t(7)<<24;
            }
            if(!context->services)return {OriginalFigureUpdateStatus::NextDirection,{}};
            f.progress=20;const auto selected=originalFigureSavedRouteDirection(f,*context->services);
            if(!selected)return {OriginalFigureUpdateStatus::NextDirection,{}};
            f=selected->state;context->services=selected->services;
            if(f.direction==originalFerryRouteStep){
                const OriginalFigureBuildingLink* peer=nullptr;
                if(context->buildings)for(const auto& [slot,b]:*context->buildings)
                    if(b.type==210&&originalFerryApproach(b)==std::make_pair(int(f.x),int(f.y))&&
                        (peer=originalFerryPeer(*context,slot,b)))break;
                if(!peer||!context->cropBase)return {OriginalFigureUpdateStatus::RouteBoundary,{}};
                const auto [x,y]=originalFerryApproach(*peer);
                f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;
                f.subX=int16_t(f.subX+20*(x-f.x));f.subY=int16_t(f.subY+20*(y-f.y));
                f.x=int16_t(x);f.y=int16_t(y);f.direction=f.previousDirection&7;
                ++f.routeCursor;
                if(!originalFigureRelink(f,*context->cropBase+x+228*y,*context)||!originalFigureCellHeight(f,*context))
                    return {OriginalFigureUpdateStatus::CellContext,{}};
                continue;
            }
            if(f.direction>7){f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};}
            if(!originalFigureValidateNextDirection(f,*context))return {OriginalFigureUpdateStatus::NextDirection,{}};
            if(f.direction>7){f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};}
            f.routeCursor=originalFigureWord(int(f.routeCursor)+1);f.progress=0;f.previousDirection=f.direction;
        }else ++f.progress;
        if(f.progress==10){if(!context)return {OriginalFigureUpdateStatus::RouteBoundary,{}};
            const auto crossed=originalFigureCrossCell(f,*context);if(crossed!=OriginalFigureUpdateStatus::Computed)return {crossed,{}};
            terrainFlags=context->terrain[f.cell];}
        if(!originalFigureMoveSubstep(f,terrainFlags,context))return {OriginalFigureUpdateStatus::MovementHeight,{}};
    }
    f.routePhase=schedule.second;
    return {OriginalFigureUpdateStatus::Computed,f};
}
inline OriginalFigureMovement originalFigureFollowRoute(const OriginalFigure& saved,unsigned speed,uint32_t terrainFlags,
    OriginalFigureUpdateContext* context=nullptr){
    if(!context)return originalFigureFollowRouteInContext(saved,speed,terrainFlags);
    auto local=*context;auto result=originalFigureFollowRouteInContext(saved,speed,terrainFlags,&local);
    if(result.state){if((!speed||originalFigureMovementSteps(speed,saved.routePhase).first)&&
        (saved.route>0||result.state->direction<8))local.roadblockGate=0;
        *context=std::move(local);}return result;
}
// The caller owns this candidate and discards it on refusal, so a nested
// route transaction need not copy it a second time.
inline OriginalFigureMovement originalFigureFollowRouteCandidate(const OriginalFigure& saved,unsigned speed,uint32_t terrainFlags,
    OriginalFigureUpdateContext& context){
    auto result=originalFigureFollowRouteInContext(saved,speed,terrainFlags,&context);
    if(result.state&&(!speed||originalFigureMovementSteps(speed,saved.routePhase).first)&&
       (saved.route>0||result.state->direction<8))context.roadblockGate=0;
    return result;
}
//0x4EACD0 ->429DF0 ->429E10 ->48B7F0 or5B3ED0.
//44E550's sixteen angular sectors, in44E770 first-match order. Inclusive
//integer cross products are exact for this radius2 query; no atan rounding.
inline int originalFigureServiceSector(int x,int y){
    if(!x&&!y)return -1;
    constexpr int boundary[17][2]={{-3,-4},{-4,-3},{-4,-1},{-4,1},{-4,3},{-3,4},{-1,4},{1,4},{3,4},
        {4,3},{4,1},{4,-1},{4,-3},{3,-4},{1,-4},{-1,-4},{-3,-4}};
    for(int n=0;n<16;++n)if(boundary[n][0]*y-boundary[n][1]*x<=0&&x*boundary[n+1][1]-y*boundary[n+1][0]<=0)return n;
    return -1;
}
//5437B0, common Market7B6F3C. 5D4A60 sums matching resources;
//5D50C0 consumes smallest positive compartments first, preserving resource
//identity when caller's clear flag is0. Market5D61C0=false, so warehouse
//accounting+288 and image+2A0 callbacks are not reached.
inline bool originalFigureMarketHouseWrites(OriginalFigureBuildingLink& market,OriginalFigureBuildingLink& h,
    const OriginalFigureUpdateContext& context,int& count){
    if(h.type<2||h.type>17|| (h.residents<1&&h.type<11))return true;
    if(!market.marketStorage||market.marketStorage->size()!=6||!market.marketDemand||!market.marketQuality||!h.houseGoods||!h.foodQuality)return false;
    if(*market.marketQuality<0||*market.marketQuality>100)return false;
    auto& storage=*market.marketStorage;for(const auto& c:storage)if(c.resource>28||c.amount>unsigned(INT32_MAX/6)||c.capacity>INT32_MAX||(!c.resource&&c.amount))return false;
    const auto amount=[&](unsigned resource){int n=0;for(const auto& c:storage)if(c.resource==resource)n+=int(c.amount);return n;};
    const auto consume=[&](unsigned resource,int n){while(n>0){size_t selected=storage.size();uint32_t minimum=10000;
            for(size_t k=0;k<storage.size();++k)if(storage[k].resource==resource&&storage[k].amount&&storage[k].amount<minimum){selected=k;minimum=storage[k].amount;}
            if(selected==storage.size())break;const auto take=std::min(unsigned(n),storage[selected].amount);storage[selected].amount-=take;n-=int(take);}};
    auto& goods=*h.houseGoods;const int currentFood=h.accepting?goods[0]:0;
    const int maximum=h.residents?int(h.residents)*2:10,delivery=h.residents?std::max(1,int(h.residents)/2):5;
    const int entryQuality=*market.marketQuality;const bool foodAllowed=h.type<11||entryQuality>49;int food=0;
    if(currentFood<maximum&&foodAllowed&&amount(28)){food=std::min({maximum-currentFood,delivery,amount(28)});
        if(food>=0){goods[0]=originalFigureWord(int(goods[0])+food);consume(28,food);if(amount(28)<1){market.marketQuality=0;market.marketServedFoods=0;}}}
    if(foodAllowed){int quality=entryQuality;const int old=*h.foodQuality;
        if(quality>0&&quality>old)h.foodQuality=uint8_t(quality);
        else if(food>0){const float ratio=currentFood<1?10.0f:float(food)/float(currentFood);
            if(ratio>3.0f)quality=(old+3*quality)/4;
            else if(ratio>2.0f)quality=(old+2*quality)/3;
            else if(ratio>0.5f)quality=(old+quality)/2;
            else if(ratio>0.33f)quality=(quality+2*old)/3;
            else quality=(quality+3*old)/4;
            h.foodQuality=uint8_t(quality);}}
    //857334 six64-byte descriptors: resource,house index,market index,model column.
    constexpr unsigned resources[]={19,13,25,23,22,24},indices[]={1,6,2,4,5,3},columns[]={9,11,10,13,13,12};
    const int model=h.houseModel==7?7:h.type==11?h.houseModel+2:(h.houseModel==14||h.houseModel==8)?h.houseModel:h.houseModel+1;
    for(unsigned k=0;k<6;++k){int64_t wanted=10;
        if(h.residents||k>1){const auto col=context.houseMarketModels.find(columns[k]);if(col==context.houseMarketModels.end())return false;
            const auto row=col->second.find(model);if(row==col->second.end())return false;
            wanted=int64_t(row->second)*(h.size>1?4:1);if(h.type>10)wanted*=2;
            if(wanted<INT32_MIN||wanted>INT32_MAX)return false;}
        auto& counter=market.marketDemand->at(k+1);counter=originalFigureWord(int(counter)-1);if(counter<0)counter=0;
        if(!wanted)continue;counter=2000;const int available=amount(resources[k]);if(!available)continue;
        const int64_t limit=std::max<int64_t>(10,wanted);int64_t give=limit-goods[indices[k]];
        if(give<1||give>available)give=wanted-goods[indices[k]];
        give=std::min(limit,std::max<int64_t>(0,give));if(give>0){give=std::min<int64_t>(give,available);
            goods[indices[k]]=originalFigureWord(int(uint16_t(int64_t(goods[indices[k]])+give)));consume(resources[k],int(give));}
    }
    int total=0;for(const auto& c:storage)total+=int(c.amount);market.marketGoods=total;++count;return true;
}
// Public transfer contract. Keep the existing selector (including its10000
// sentinel), units and quality/demand arithmetic, but never publish a credit
// whose actual source debit differs. No original Market capacity is inferred.
// A missing later model or an unrepresentable stock credit rejects the whole
// callback, including earlier food/quality/demand writes and the service count.
inline bool originalFigureMarketHouse(OriginalFigureBuildingLink& market,OriginalFigureBuildingLink& h,
    const OriginalFigureUpdateContext& context,int& count){
    if(h.type<2||h.type>17||(h.residents<1&&h.type<11))return true;
    if(&market==&h||count==INT32_MAX)return false;
    auto nextMarket=market,nextHouse=h;int nextCount=count;
    if(!originalFigureMarketHouseWrites(nextMarket,nextHouse,context,nextCount))return false;
    std::array<int64_t,29> before{},after{},credit{};
    for(const auto& c:*market.marketStorage)before[c.resource]+=c.amount;
    for(const auto& c:*nextMarket.marketStorage)after[c.resource]+=c.amount;
    constexpr unsigned resources[]={28,19,13,25,23,22,24},indices[]={0,1,6,2,4,5,3};
    for(unsigned k=0;k<7;++k)credit[resources[k]]=int64_t(nextHouse.houseGoods->at(indices[k]))-h.houseGoods->at(indices[k]);
    for(size_t resource=0;resource<before.size();++resource)
        if(credit[resource]<0||before[resource]-after[resource]!=credit[resource])return false;
    static_assert(std::is_nothrow_move_assignable<OriginalFigureBuildingLink>::value,"Market commit must not throw");
    market=std::move(nextMarket);h=std::move(nextHouse);count=nextCount;return true;
}
// Full clipped radius1 box then radius2 box, preserving repeated callbacks,
// wall shadow sectors and signed service cap (429E10/42A1A0).
inline bool originalFigureEntertainmentSegmentWrites(OriginalFigure& f,OriginalFigureUpdateContext& context){
    const bool criminal=(f.type>=14&&f.type<=17);
    const bool tax=f.type==27,watch=f.type==29,herb=f.type==30,acu=f.type==31,market=f.type==23,inspector=f.type==39,shrine=f.type==35,well=f.type==28,school=f.type==34||f.type==32;
    if((f.type!=36&&!criminal&&!tax&&!watch&&!herb&&!acu&&!market&&!inspector&&!shrine&&!well&&!school)||!context.buildings||!context.services||context.services->serviceGrid.size()!=51984||
        context.buildingOwners.size()!=51984||context.feature.size()!=51984||context.terrain.size()!=51984||
        !context.cropBase||!context.activeSide||(!criminal&&!tax&&!watch&&!herb&&!acu&&!market&&!inspector&&!shrine&&!well&&!school&&!context.festivalVenue))return false;
    auto owner=context.buildings->find(size_t(f.owner));if(owner==context.buildings->end()||
        (tax?owner->second.type!=125:watch?(owner->second.type!=0x7f||!context.watchtowerReduction||!context.watchMaximum):herb?owner->second.type!=0xcf:acu?owner->second.type!=0xd0:market?(owner->second.type!=0x3b&&owner->second.type!=0x3c):
            inspector?(owner->second.type!=0x7c||!context.inspectorReduction||!context.inspectorMaximum):
             shrine?((owner->second.type!=0xd6&&owner->second.type!=0xd7&&owner->second.type!=0xdb)||!owner->second.shrineReligion||!owner->second.shrineElite||*owner->second.shrineReligion>=4):well?owner->second.type!=0x48:
             school?owner->second.type!=(f.type==34?211:f.type==33?213:212):criminal?(owner->second.type<2||owner->second.type>17):((owner->second.type!=71&&owner->second.type!=75)||!owner->second.entertainment)))return false;
    int count=0;std::array<int,16> shadows{};
    for(int radius=1;radius<=2;++radius)for(int y=std::max(0,int(f.y)-radius);y<=std::min(int(*context.activeSide)-1,int(f.y)+radius);++y)
        for(int x=std::max(0,int(f.x)-radius);x<=std::min(int(*context.activeSide)-1,int(f.x)+radius);++x){
            const int64_t cell=int64_t(*context.cropBase)+x+228LL*y;if(cell<0||cell>=51984)return false;
            const unsigned slot=context.buildingOwners[size_t(cell)];if(!slot)continue;
            auto house=context.buildings->find(slot);if(house==context.buildings->end())return false;auto& h=house->second;
            const int dx=x-int(f.x),dy=y-int(f.y),sector=originalFigureServiceSector(dx,dy);
            const bool occludes=(context.terrain[size_t(cell)]&1)||((context.feature[size_t(cell)]&4)&&
                ((context.terrain[size_t(cell)]&0x4000)||h.type==0xe7||h.type==0xe8||
                 h.type==0x59||h.type==0x5a||h.type==0x5b||h.type==0x68||h.type==0x69||h.type==0x6a));
            if(occludes&&sector>=0){if(!shadows[size_t(sector)]||radius<shadows[size_t(sector)])shadows[size_t(sector)]=radius;
                if(radius==1&&!(sector&1)){
                    if(shadows[size_t((sector+2)&15)]==1)shadows[size_t((sector+1)&15)]=1;
                    if(shadows[size_t((sector+14)&15)]==1)shadows[size_t((sector+15)&15)]=1;}
                continue;}
            if(sector>=0&&shadows[size_t(sector)]&&std::abs(dx)+std::abs(dy)>shadows[size_t(sector)])continue;
            // 4EACD0 -> house+28/429DF0 -> 429E10 invokes the generic
            // figure+2C/4C7590, which returns one for these figure types.
            if(criminal){++count;continue;}
            if(inspector){auto* target=&h;size_t targetSlot=slot;unsigned hops=0;
                while(target->parent>0){auto parent=context.buildings->find(size_t(target->parent));if(parent==context.buildings->end()||++hops>=500)return false;targetSlot=parent->first;target=&parent->second;}
                if(originalFigureUsesStallParent(target->type)){ //4B38C0->490700 redirects a stall to its Market.
                    const auto link=context.stallParents.find(targetSlot);if(link==context.stallParents.end())return false;
                    auto parent=context.buildings->find(link->second);if(parent==context.buildings->end()||(parent->second.type!=0x3b&&parent->second.type!=0x3c))return false;
                    targetSlot=parent->first;target=&parent->second;}
                if(target->type==0x47){if(!target->inspectorParent)return false;auto parent=context.buildings->find(*target->inspectorParent);
                    if(parent==context.buildings->end())return false;targetSlot=parent->first;target=&parent->second;}
                // HYPOTHESIS(inspector-authored-defense): a city gate (130)
                // or tower (131) keeps the ordinary identity selected above.
                // Compare the first risk writes while patrolling an authored gate.
                const int16_t beforeCollapse=target->fireRisk,beforeIgnition=target->damageRisk;
                auto& maximum=*context.inspectorMaximum;maximum[0]=std::max(maximum[0],int32_t(target->fireRisk));
                maximum[1]=std::max(maximum[1],int32_t(target->damageRisk));
                target->fireRisk=std::max<int16_t>(0,originalFigureWord(int(target->fireRisk)-int16_t(*context.inspectorReduction)));
                target->damageRisk=std::max<int16_t>(0,originalFigureWord(int(target->damageRisk)-int16_t(*context.inspectorReduction)));
                if(context.captureInspectionVisits){if(context.inspectionVisits.size()>=65536)return false;
                    context.inspectionVisits.push_back({f.slot,targetSlot,beforeCollapse,beforeIgnition,target->fireRisk,target->damageRisk});}
                //House+B8=42DD40 reads accepting+9; cited ordinary vtables use413A00.
                if(target->type>=2&&target->type<18){if(target->accepting&&target->residents>0)++count;}
                // Palace and canal heads and type-94 construction sites (7B887C and
                // 7B8AD4) both use 413A00 at +B8 after the risk writes.
                else if(target->type!=82&&target->type!=83&&target->type!=94&&!originalFigureBuildingPassThroughFalse(target->type)&&target->type!=0x3b&&target->type!=0x3c)return false;
                continue;}
            if(market){if(!originalFigureMarketHouse(owner->second,h,context,count))return false;continue;}
            if(shrine){if((h.alive!=1&&h.alive!=3)||h.type<2||h.type>=18||!h.accepting||(h.residents<1&&h.type<11)||
                    (*owner->second.shrineElite&&h.type<11))continue;
                if(!h.religion)return false;h.religion->at(*owner->second.shrineReligion)=40;++count;continue;}
            if((h.alive!=1&&h.alive!=3)||h.type<2||h.type>=18||!h.accepting||h.residents<1)continue;
            if(tax){if(!h.taxService)return false;h.taxService->at(0)=50;h.taxService->at(1)=0;++count;continue;} // 507F80
            if(well){if(!h.waterService)return false;unsigned index=1;
                if(owner->second.houseModel<=0&&!owner->second.upgrade){if(!context.waterOverride)return false;index=*context.waterOverride?1:0;}
                h.waterService->at(index)=96;++count;continue;}
            if(acu){if(!h.acupuncture)return false;h.acupuncture=96;++count;continue;}
            if(herb){if(!h.herbalist)return false;h.herbalist=96;++count;continue;}
            if(school){if(!h.entertainment)return false;h.entertainment->at(f.type==33?2:f.type==34?1:0)=96;++count;continue;} //48AD20,type32/34
            if(watch){const auto floor=context.houseWatchFloors.find(h.houseModel);if(floor==context.houseWatchFloors.end())return false;
                context.watchMaximum=std::max(*context.watchMaximum,h.watchRisk);
                const uint32_t bits=uint32_t(h.watchRisk)-uint32_t(*context.watchtowerReduction);
                const int32_t reduced=int32_t(bits>INT32_MAX?int64_t(bits)-4294967296LL:bits);
                h.watchRisk=std::min(100,std::max(floor->second,reduced));++count;continue;}
            if(!h.entertainment)return false;
            if(*context.festivalVenue==f.owner){
                if(!context.entertainmentAvailable||std::any_of(context.entertainmentAvailable->begin(),context.entertainmentAvailable->end(),[](int n){return n!=0;}))return false;
            }else for(unsigned n=0;n<3;++n)if(owner->second.entertainment->at(n))h.entertainment->at(n)=96;
            ++count;
        }
    owner->second.serviceCount=originalFigureWord(int(owner->second.serviceCount)+count);
    if(owner->second.serviceCount>300)owner->second.serviceCount=300;
    if(watch){if(*context.watchMaximum>f.watchCoverage)f.watchCoverage=uint8_t(*context.watchMaximum);
        else f.watchCoverage=f.watchCoverage>10?uint8_t(f.watchCoverage-10):0;}
    if(inspector){const int32_t maximum=std::max(context.inspectorMaximum->at(0),context.inspectorMaximum->at(1));
        if(maximum>f.watchCoverage)f.watchCoverage=uint8_t(maximum);else f.watchCoverage=f.watchCoverage>10?uint8_t(f.watchCoverage-10):0;}
    if(f.cell>=51984)return false;
    if(criminal){ // 84E78C[type * 40]: beggar -1, mugger 5, rioter 4.
        if(f.type==15)context.services->serviceGrid[f.cell]|=7u<<15;
        if(f.type==17)context.services->serviceGrid[f.cell]|=7u<<12;
    }
    else if(tax)context.services->serviceGrid[f.cell]|=7u<<18;
    else if(watch)context.services->serviceGrid[f.cell]|=7u<<6;
    else if(herb||acu||well)context.services->serviceGrid[f.cell]|=7u;
    else if(inspector)context.services->serviceGrid[f.cell]|=7u<<3;
    else if(market)context.services->serviceGrid[f.cell]|=7u<<21;
    else if(shrine)context.services->serviceGrid[f.cell]|=7u<<15;
    else context.services->serviceGrid[f.cell]|=7u<<9; //84E78C: school and venue walkers both use category3.
    return true;
}
// A Market visit can touch several houses, then refuse on a later one or on
// the final grid check. Publish this entire segment together. Other service
// kinds keep their existing behavior; movement already owns its wider scratch.
inline bool originalFigureEntertainmentSegment(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(f.type!=23)return originalFigureEntertainmentSegmentWrites(f,context);
    auto candidate=context;auto next=f;
    if(!originalFigureEntertainmentSegmentWrites(next,candidate))return false;
    if(context.buildings->size()!=candidate.buildings->size())return false;
    for(const auto& row:*candidate.buildings)if(!context.buildings->count(row.first))return false;
    // Preserve map-node identities for callers holding a reference to the
    // owner. These moves and the grid swap do not allocate during publication.
    static_assert(std::is_nothrow_move_assignable<OriginalFigureBuildingLink>::value,"Market segment commit must not throw");
    static_assert(std::is_nothrow_move_assignable<OriginalFigure>::value,"Market figure commit must not throw");
    for(auto& row:*candidate.buildings)context.buildings->find(row.first)->second=std::move(row.second);
    context.services->serviceGrid.swap(candidate.services->serviceGrid);f=std::move(next);return true;
}
//4B9590 cardinal road exits. Preserve the original grid-category minimum
// filtering at >2 exits. Building/roadblock special paths remain refused.
inline std::optional<std::array<bool,8>> originalFigureRoamRoads(const OriginalFigure& f,const OriginalFigureUpdateContext& context){
    if(context.terrain.size()!=51984||!context.services||context.services->serviceGrid.size()!=51984)return std::nullopt;
    std::array<bool,8> roads{};constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};unsigned count=0,min=7;
    const unsigned shift=f.type==29?6:(f.type==28||f.type==30||f.type==31)?0:f.type==39?3:f.type==23?21:f.type==27?18:(f.type==35||f.type==15)?15:9; //84E78C:2,0,1,7,5,3.
    for(unsigned d=0;d<8;d+=2){const int64_t cell=int64_t(f.cell)+delta[d];if(cell<0||cell>=51984)return std::nullopt;
        const uint32_t t=context.terrain[size_t(cell)];
        roads[d]=(t&0x40)!=0;
        if(roads[d]&&(t&8)){if(context.buildingOwners.size()!=51984||!context.buildings)return std::nullopt;
            const auto found=context.buildings->find(context.buildingOwners[size_t(cell)]);if(found==context.buildings->end())return std::nullopt;
            const auto type=found->second.type;
            if(type==0x82||type==0x7e)roads[d]=false;
            else if(type==232){
                // 416600 queries the three service toggles. New gates start
                // with all three closed (HYPOTHESIS(player-residential-gate-defaults)).
                roads[d]=false;
            }else if(type==0x68||type==0x69||type==0x6a)return std::nullopt; //415770/+278.
        }
        if(t&0x100)roads[d]=false;
        count+=roads[d];if(roads[d])min=std::min(min,f.type==14?0u:(context.services->serviceGrid[size_t(cell)]>>shift)&7);}
    if(count>2)for(unsigned d=0;d<8;d+=2)if(roads[d]){
        const auto cell=size_t(int64_t(f.cell)+delta[d]);if((f.type==14?0u:(context.services->serviceGrid[cell]>>shift)&7)>min)roads[d]=false;}
    return roads;
}
//4E71D0 service-category branch: raw cardinal road bits, minimum grid
//score, original nonzero-remainder tie replacement, then one turn-sign draw.
inline bool originalFigureRoamTargetTurn(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(!context.services||context.services->serviceGrid.size()!=51984||context.terrain.size()!=51984)return false;
    if(f.type==14||f.type==16){ // 4E7297: negative service category follows the homeward bearing.
        constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};
        unsigned bearing=originalFigureDirectionTo(f.x,f.y,f.destinationX,f.destinationY);
        if(bearing>=8)bearing=0;
        unsigned clockwise=0,counterclockwise=0,forward=0,backward=4;
        for(;clockwise<8;++clockwise){const unsigned d=(bearing+clockwise)&7;const int64_t at=int64_t(f.cell)+delta[d];
            if(at<0||at>=51984)return false;if(!(d&1)&&(context.terrain[size_t(at)]&0x40)){forward=d;break;}}
        for(;counterclockwise<8;++counterclockwise){const unsigned d=(bearing+8-counterclockwise)&7;const int64_t at=int64_t(f.cell)+delta[d];
            if(at<0||at>=51984)return false;if(!(d&1)&&(context.terrain[size_t(at)]&0x40)){backward=d;break;}}
        const bool left=clockwise>counterclockwise||(clockwise==counterclockwise&&(originalFigureRandomNext(*context.services)&1));
        f.direction=uint8_t(left?backward:forward);f.roamTurn=left?254:2;f.roamCountdown=5;return true;
    }
    const unsigned shift=f.type==29?6:(f.type==28||f.type==30||f.type==31)?0:f.type==39?3:f.type==23?21:f.type==27?18:f.type==17?12:(f.type==35||f.type==15)?15:9;
    // HYPOTHESIS(school-walker-turn-category): the three school walkers
    // keep their entertainment grid category when choosing a turn.
    const bool school=f.type>=32&&f.type<=34;
    if(!school&&f.type!=15&&f.type!=17&&f.type!=27&&f.type!=28&&f.type!=29&&f.type!=30&&
       f.type!=31&&f.type!=39&&f.type!=23&&f.type!=35&&f.type!=36)return false;
    constexpr int delta[]={-228,1,228,-1};unsigned minimum=8,ties=1;f.direction=0;
    for(unsigned k=0;k<4;++k){const int64_t cell=int64_t(f.cell)+delta[k];if(cell<0||cell>=51984)return false;
        if(!(context.terrain[size_t(cell)]&0x40))continue;
        const unsigned score=(context.services->serviceGrid[size_t(cell)]>>shift)&7;
        if(score<minimum){minimum=score;ties=2;f.direction=uint8_t(2*k);}
        else if(score==minimum){const unsigned random=originalFigureRandomNext(*context.services)&127; //010C713C,not the15-bit010C7138.
            ++ties;
            if(random%ties)f.direction=uint8_t(2*k);}}
    f.roamTurn=originalFigureRandomNext(*context.services)&1?254:2;f.roamCountdown=5;return true;
}
//4E6690 uses terrain440 before the later4B9590 category filter. Only
//individually checked +E8=416A70 owners are admitted;unknown gates refuse.
inline std::optional<int> originalFigureInitialRoamDirection(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(context.terrain.size()!=51984||!context.buildings||context.buildingOwners.size()!=51984)return std::nullopt;
    std::array<bool,8> roads{};constexpr int delta[]={-228,1,228,-1};unsigned count=0;
    for(unsigned k=0;k<4;++k){const int64_t cell=int64_t(f.cell)+delta[k];if(cell<0||cell>=51984)return std::nullopt;
        const uint32_t terrain=context.terrain[size_t(cell)];bool open=(terrain&0x440)!=0;
        if(terrain&8){const auto b=context.buildings->find(context.buildingOwners[size_t(cell)]);if(b==context.buildings->end())return std::nullopt;
            // Palace and canal parts share 7B887C + E8 = 416A70.
            // Both retain the neighbor's raw road bits.
            // House types 2..17 share 7ABA38. Its +E8 (416A70) only
            // blocks type 126, so a house leaves the terrain road bit intact.
            const auto type=b->second.type;
            if(!(type>=2&&type<=17)&&!originalFigureBuildingPassThroughFalse(type)&&type!=0x3b&&type!=0x3c&&type!=82&&type!=83)return std::nullopt;
            if(b->second.type==0x7e)open=false;}
        roads[2*k]=open;count+=open;}
    if(count==1){for(unsigned d=0;d<8;d+=2)if(roads[d]){f.direction=uint8_t(d);return int(d);}}
    int reverse=(f.previousDirection+4)&7;
    if(count==2){for(unsigned attempt=0;attempt<5;++attempt){if(f.direction<8&&roads[f.direction]&&f.direction!=reverse)return int(f.direction);
            const int d=int(int8_t(f.direction))+int(int8_t(f.roamTurn));f.direction=uint8_t(d>6?0:d<0?6:d);}
        return -1;}
    if(context.randomByte.size()!=51984||f.cell>=51984)return std::nullopt;
    f.direction=uint8_t((context.randomByte[f.cell]+f.roamTurns)&6);
    // 4E6958 jumps to the -1 return at 4E6A58 for a valid first
    // random turn. Keep +19 but skip the +38 and home target writes.
    if(roads[f.direction]&&f.direction!=reverse)return -1;
    f.roamCountdown=uint8_t(f.roamCountdown-1);
    if(int8_t(f.roamCountdown)<=0){if(!originalFigureRoamTargetTurn(f,context))return std::nullopt;reverse=-1;}
    for(unsigned attempt=0;attempt<5;++attempt){if(roads[f.direction]&&f.direction!=reverse)return int(f.direction);
        const int d=int(f.direction)+int(int8_t(f.roamTurn));f.direction=uint8_t(d>6?0:d<0?6:d);}
    return -1;
}
//4E6A70: four attempts, owner+38 mutation, clipped home-road target.
//Market3B uses544910's fourth role-1 cell at parent+(3,3).
inline bool originalFigureBeginRoam(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(!context.buildings||!context.activeSide||!*context.activeSide)return false;
    auto b=context.buildings->find(size_t(f.owner));if(b==context.buildings->end())return false;
    f.progress=20;f.roamState=0;f.roamCountdown=255;f.roamTurn=2;f.roamOriginX=f.x;f.roamOriginY=f.y;
    for(unsigned attempt=0;attempt<4;++attempt){const auto d=originalFigureInitialRoamDirection(f,context);if(!d)return false;
        if(*d<0)continue;b->second.roamDirection=*d>6?0:uint8_t(*d);
        f.destinationX=int16_t(std::clamp((b->second.type==0x3b||b->second.type==0x3c)?int(b->second.x)+3:int(b->second.roadX),0,int(*context.activeSide)-1));
        f.destinationY=int16_t(std::clamp((b->second.type==0x3b||b->second.type==0x3c)?int(b->second.y)+3:int(b->second.roadY),0,int(*context.activeSide)-1));break;}
    f.roamState=1;return true;
}
//0x4E6B70 ->0x4E6D80, including the bounded entertainment segment.
inline OriginalFigureMovement originalFigureRoamCandidate(const OriginalFigure& saved,unsigned speed,uint32_t terrainFlags,
    OriginalFigureUpdateContext& context){
    // 4E71B0 ends a dead-end patrol with direction 9 at progress 20.
    // Its next call still performs segment service and samples the roads.
    const bool deadEnd=saved.direction==9&&saved.progress==20&&saved.roamSteps>=saved.roamLimit;
    if(!saved.roamState||(saved.direction>7&&!deadEnd)||saved.progress>20)return {OriginalFigureUpdateStatus::RouteBoundary,{}};
    auto& local=context;auto f=saved;const auto schedule=originalFigureMovementSteps(speed,f.routePhase);
    f.roamSteps=originalFigureWord(int(f.roamSteps)+int(speed));
    for(unsigned n=0;n<schedule.first;++n){if(f.progress>=19){
            f.progress=20;f.roamTurns=uint8_t(f.roamTurns+1);
            if(!originalFigureEntertainmentSegment(f,local))return {OriginalFigureUpdateStatus::SegmentService,{}};
            const auto roads=originalFigureRoamRoads(f,local);if(!roads)return {OriginalFigureUpdateStatus::NextDirection,{}};
            const unsigned count=unsigned(std::count(roads->begin(),roads->end(),true));
            if(!count){f.direction=9;f.roamSteps=f.roamLimit;f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};}
            if(count==1){for(unsigned d=0;d<8;d+=2)if((*roads)[d])f.direction=uint8_t(d);}
            else if(count==2){int reverse=(f.previousDirection+4u)&7;
                if(f.roamCountdown==255){if(!originalFigureRoamTargetTurn(f,local))return {OriginalFigureUpdateStatus::NextDirection,{}};reverse=-1;}
                if(!f.roamTurn)f.roamTurn=2;unsigned attempt=0;
                for(;attempt<4;++attempt){if(f.direction<8&&(*roads)[f.direction]&&f.direction!=reverse)break;
                    int d=int(f.direction)+int(int8_t(f.roamTurn));if(d>6)d=0;if(d<0)d=6;f.direction=uint8_t(d);}
                if(attempt==4)return {OriginalFigureUpdateStatus::NextDirection,{}};
            }else {if(local.randomByte.size()!=51984)return {OriginalFigureUpdateStatus::NextDirection,{}};
                int reverse=(f.previousDirection+4u)&7;f.direction=uint8_t((local.randomByte[f.cell]+f.roamTurns)&6);
                if(!(*roads)[f.direction]||f.direction==reverse){f.roamCountdown=uint8_t(f.roamCountdown-1);
                    if(int8_t(f.roamCountdown)<=0){if(!originalFigureRoamTargetTurn(f,local))return {OriginalFigureUpdateStatus::NextDirection,{}};reverse=-1;}
                    for(unsigned attempt=0;attempt<4;++attempt){if((*roads)[f.direction]&&f.direction!=reverse)break;
                        const int d=int(f.direction)+int(int8_t(f.roamTurn));f.direction=uint8_t(d>6?0:d<0?6:d);}}}
            f.routeCursor=originalFigureWord(int(f.routeCursor)+1);f.previousDirection=f.direction;f.progress=0;
        }else ++f.progress;
        //0x4E6D80 moves subcoordinates/height BEFORE the progress10 crossing.
        if(!originalFigureMoveSubstep(f,terrainFlags,&local))return {OriginalFigureUpdateStatus::MovementHeight,{}};
        if(f.progress==10){const auto crossed=originalFigureCrossCell(f,local);if(crossed!=OriginalFigureUpdateStatus::Computed)return {crossed,{}};
            terrainFlags=local.terrain[f.cell];}
    }
    f.routePhase=schedule.second;return {OriginalFigureUpdateStatus::Computed,f};
}
inline OriginalFigureMovement originalFigureRoam(const OriginalFigure& saved,unsigned speed,uint32_t terrainFlags,
    OriginalFigureUpdateContext& context){
    auto candidate=context;auto result=originalFigureRoamCandidate(saved,speed,terrainFlags,candidate);
    if(result.state)context=std::move(candidate);return result;
}
// 4E9620 unlinks once, performs up to `steps` substeps, then relinks once.
// Exhaustion is tested before each substep and returned to the caller.
inline std::optional<std::pair<OriginalFigure,bool>> originalFigureFreeStepCandidate(const OriginalFigure& saved,
    OriginalFigureUpdateContext& context,unsigned steps=1){
    if(!context.cropBase)return std::nullopt;auto& local=context;auto f=saved;bool arrived=false;
    const auto approach=[](int16_t& value,int16_t target){if(value<target)++value;else if(value>target)--value;};
    for(unsigned n=0;n<steps;++n){
        if(f.raise)--f.raise;
        if(int(f.freeRemainingX)+f.freeRemainingY<1){arrived=true;break;}
        if(f.freeAxis==1){f.freeError=originalFigureWord(int(f.freeError)+2*(f.freeError<0?int(f.freeRemainingY):int(f.freeRemainingY)-f.freeRemainingX));
            f.freeRemainingX=originalFigureWord(int(f.freeRemainingX)-1);}
        else {f.freeError=originalFigureWord(int(f.freeError)+2*(f.freeError<0?int(f.freeRemainingX):int(f.freeRemainingX)-f.freeRemainingY));
            f.freeRemainingY=originalFigureWord(int(f.freeRemainingY)-1);}
        if(f.freeAxis==2){approach(f.subY,f.freeTargetY);if(f.freeError>=0){f.freeRemainingX=originalFigureWord(int(f.freeRemainingX)-1);approach(f.subX,f.freeTargetX);}}
        else {approach(f.subX,f.freeTargetX);if(f.freeError>=0){f.freeRemainingY=originalFigureWord(int(f.freeRemainingY)-1);approach(f.subY,f.freeTargetY);}}
    }
    f.x=int16_t(f.subX/20);f.y=int16_t(f.subY/20);f.cellMovement=0;
    const int64_t cell=int64_t(*context.cropBase)+f.x+228LL*f.y;if(cell<0||cell>=51984)return std::nullopt;
    if(!originalFigureRelink(f,uint32_t(cell),local))return std::nullopt;
    return std::make_pair(f,arrived);
}
inline std::optional<std::pair<OriginalFigure,bool>> originalFigureFreeStep(const OriginalFigure& saved,
    OriginalFigureUpdateContext& context){auto candidate=context;auto result=originalFigureFreeStepCandidate(saved,candidate);
    if(result)context=std::move(candidate);return result;}
//4E98A0,shared non-reversed integer free-movement initialization.
inline void originalFigureFreeTarget(OriginalFigure& f){
    f.freeTargetX=originalFigureWord(int(f.destinationX)*20);f.freeTargetY=originalFigureWord(int(f.destinationY)*20);
    f.freeRemainingX=originalFigureWord(std::abs(int(f.freeTargetX)-f.subX));f.freeRemainingY=originalFigureWord(std::abs(int(f.freeTargetY)-f.subY));
    f.freeError=f.freeRemainingX==f.freeRemainingY?0:originalFigureWord(2*std::min(int(f.freeRemainingX),int(f.freeRemainingY))-std::max(int(f.freeRemainingX),int(f.freeRemainingY)));
    f.direction=originalFigureDirectionTo(f.subX,f.subY,f.freeTargetX,f.freeTargetY);
    if(2*int(f.freeRemainingX)<f.freeRemainingY){if(f.direction==1||f.direction==7)f.direction=0;else if(f.direction==3||f.direction==5)f.direction=4;}
    if(2*int(f.freeRemainingY)<f.freeRemainingX){if(f.direction==1||f.direction==3)f.direction=2;else if(f.direction==5||f.direction==7)f.direction=6;}
    f.freeAxis=f.freeRemainingY<=f.freeRemainingX?1:2;
}
//4BA580 radius0..2. Music48AA.. uses only success, then targets its
//owner's serialized road coordinates, not the query's ranked scratch target.
inline std::optional<bool> originalFigureMusicRoad(const OriginalFigureBuildingLink& b,const OriginalFigureUpdateContext& context){
    if(!context.cropBase||!context.activeSide||context.terrain.size()!=51984||context.buildingOwners.size()!=51984||!context.buildings)return std::nullopt;
    for(int radius=0;radius<=2;++radius){bool found=false;
        for(int y=std::max(0,int(b.y)-radius);y<=std::min(int(*context.activeSide)-1,int(b.y)+b.size-1+radius);++y)
            for(int x=std::max(0,int(b.x)-radius);x<=std::min(int(*context.activeSide)-1,int(b.x)+b.size-1+radius);++x){
                const size_t cell=*context.cropBase+y*228+x;const auto owner=context.buildings->find(context.buildingOwners[cell]);
                if(owner!=context.buildings->end()&&(owner->second.type==0x6f||owner->second.type==0x71))return std::nullopt;
                found|=(context.terrain[cell]&0x44)==0x40;}
        if(found)return true;}
    return false;
}
// 0x4E6470: the walker updaters' shared action-4 corpse countdown. The
// signed counter is clamped to zero, incremented, and at 128 the figure is
// removed with the counter left at 127. No other field is written.
inline void originalFigureCorpseCountdown(OriginalFigure& f){
    if(f.counter<0)f.counter=0;
    f.counter=originalFigureWord(int(f.counter)+1);
    if(f.counter>=0x80){f.counter=0x7f;f.alive=2;}
}
// These owners use the 426D80 road probe and leave the supplied cell
// offset intact. This includes Laborers' Camp 7B4FF8 and Palace 7B887C.
// The saved ruin table 7B65E4 has the same +D0 entry as housing.
inline bool originalRoadOwnerKeepsOffset(uint16_t type){
    if(originalDynastyExtra(type))return true;
    switch(type){
    case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:
    case 11:case 12:case 13:case 14:case 15:case 16:case 17:
    case 28:case 33:case 35:case 36:case 38:case 40:case 43:case 44:case 47:
    case 52:case 53:case 54:case 58:case 62:case 65:case 66:case 67:case 68:case 69:
    case 71:case 72:case 82:case 83:case 94:case 119:case 122:case 124:case 125:case 127:case 161:
    case 192:case 193:case 194:case 195:case 196:case 197:case 198:case 199:
    case 207:case 208:case 209:case 211:case 212:case 214:case 215:case 219:
    case 56:case 110:case 130:case 203:case 210:case 232:case 233:case 235:case 236:case 239:return true;
    default:return false;
    }
}
// 4BA580/4BA370: first radius with a road, lowest network rank, row-major ties.
// The outer optional distinguishes an unbound owner virtual from no road.
inline std::optional<std::optional<std::pair<int16_t,int16_t>>> originalFigureRankedRoadTarget(
    const OriginalFigureBuildingLink& b,const OriginalFigureUpdateContext& context,int maximumRadius=2){
    if(!context.cropBase||!context.activeSide||!b.size||context.terrain.size()!=51984||
       context.buildingOwners.size()!=51984||context.roadNetworks.size()!=51984||!context.buildings)return std::nullopt;
    std::array<unsigned,256> counts{};for(auto label:context.roadNetworks)if(label)++counts[label];
    std::vector<unsigned> labels;for(unsigned n=1;n<256;++n)if(counts[n])labels.push_back(n);
    std::stable_sort(labels.begin(),labels.end(),[&](unsigned a,unsigned d){return counts[a]>counts[d];});
    if(maximumRadius<0||maximumRadius>5)return std::nullopt;
    for(int radius=0;radius<=maximumRadius;++radius){int best=12;std::optional<std::pair<int16_t,int16_t>> selected;
        for(int y=std::max(0,int(b.y)-radius);y<=std::min(int(*context.activeSide)-1,int(b.y)+b.size-1+radius);++y)
            for(int x=std::max(0,int(b.x)-radius);x<=std::min(int(*context.activeSide)-1,int(b.x)+b.size-1+radius);++x){
                size_t cell=*context.cropBase+size_t(y)*228+size_t(x);if(cell>=51984)return std::nullopt;
                int targetX=x,targetY=y;
                const auto owner=context.buildingOwners[cell];if(owner){const auto found=context.buildings->find(owner);if(found==context.buildings->end())return std::nullopt;
                    const auto type=found->second.type;
                    if(type==60){ // 544E70 -> 544EA0 -> 542350; 857D68 entrance order.
                        const auto& market=found->second;
                        const bool horizontal=(market.roadY==market.y+3&&
                            (market.roadX==market.x||market.roadX==market.x+5));
                        const bool vertical=(market.roadX==market.x+3&&
                            (market.roadY==market.y||market.roadY==market.y+5));
                        if(!horizontal&&!vertical)return std::nullopt;
                        const int firstX=market.x+(vertical?3:0),firstY=market.y+(horizontal?3:0);
                        const int lastX=market.x+(horizontal?5:3),lastY=market.y+(vertical?5:3);
                        const int first=std::abs(x-firstX)+std::abs(y-firstY);
                        const int last=std::abs(x-lastX)+std::abs(y-lastY);
                        targetX=first<=last?firstX:lastX;targetY=first<=last?firstY:lastY;
                        const int64_t mapped=int64_t(*context.cropBase)+targetX+228LL*targetY;
                        if(mapped<0||mapped>=51984)return std::nullopt;cell=size_t(mapped);
                    }
                    // 4BA46F ignores the return value. For roadblocks,
                    // 426D8D returns -1 while preserving the zero offset.
                    // Ruins (7B65E4) and all housing tiers (7ABA38+D0)
                    // also leave the input cell unchanged.
                    if(type!=60&&!originalRoadOwnerKeepsOffset(type)&&type!=126&&type!=231)return std::nullopt;}
                if((context.terrain[cell]&0x44)!=0x40)continue;int rank=11;
                for(size_t n=0;n<std::min<size_t>(5,labels.size());++n)if(labels[n]==context.roadNetworks[cell]){rank=int(n);break;}
                if(rank<best){best=rank;selected=std::make_pair(int16_t(targetX),int16_t(targetY));}}
        if(selected)return std::optional<std::optional<std::pair<int16_t,int16_t>>>(std::in_place,selected);
    }
    return std::optional<std::optional<std::pair<int16_t,int16_t>>>(std::in_place,std::nullopt);
}
inline OriginalFigureImageState originalFigureUpdateImageState(const OriginalFigureUpdateContext& context){
    OriginalFigureImageState out;out.factionModels=context.factionModels;
    for(const auto& entry:context.figures)out.figures.emplace(entry.first,originalFigureImageInputs(entry.second));return out;
}
inline bool originalFigureWriteWalkingImage(OriginalFigure& f,uint32_t code,
    const std::map<uint32_t,const SG3Archive*>& archives,unsigned view,bool advance=false,bool fallback=true,bool clamped=false){
    const auto group=originalFigureImageGroup(code,archives);if(!group||view>6||(view&1)||f.direction>127||f.previousDirection>127)return false;
    if(advance){const auto frame=originalFigureAdvanceFrame(f.frame,group->second->animationSpriteCount,group->second->animationSpeedId,0,{});
        if(!frame)return false;f.frame=frame->counter;}
    int direction=f.direction;if(fallback&&direction>=8)direction=f.previousDirection;
    direction-=int(view);if(direction<0)direction+=8;
    unsigned frame=f.frame,dirs=8;
    if(clamped){if(group->second->animationDirections<1||group->second->animationSpriteCount<1)return false;
        dirs=unsigned(group->second->animationDirections);direction=std::min(direction,int(dirs)-1);frame=std::min(frame,unsigned(group->second->animationSpriteCount)-1);}
    const uint64_t image=uint64_t(group->first)+frame*dirs+unsigned(direction);
    if(image>>14!=group->first>>14||(image&0x3fff)>=archives.at(code>>9)->sprites.size())return false;
    f.image=uint32_t(image);return true;
}

// Xia III has two saved action-6 poses. At rest the saved walking frame
// can be nonzero, but the standing group has only one directional frame.
inline bool originalSavedNuWaPose(OriginalFigure& f,const std::map<uint32_t,const SG3Archive*>& archives,
        unsigned view,bool advance){
    if(!originalSavedNuWa(f)||f.action!=6||f.freeMovement||f.movementMode!=3)return false;
    const bool resting=!f.route&&f.x==f.destinationX&&f.y==f.destinationY;
    if(!resting)return originalFigureWriteWalkingImage(f,0x3401,archives,view,advance);
    auto pose=f;pose.frame=0;
    if(!originalFigureWriteWalkingImage(pose,0x3402,archives,view))return false;
    f.image=pose.image;return true;
}
// Migrants use the signed counter directly as a sprite offset from the group base.
inline bool originalFigureWriteMigrantDeathImage(OriginalFigure& f,uint32_t code,const std::map<uint32_t,const SG3Archive*>& archives){
    const auto group=originalFigureImageGroup(code,archives);
    if(!group||!group->second->animationSpriteCount)return false;
    f.image=group->first+unsigned(std::min<int>(f.counter,group->second->animationSpriteCount-1));
    return true;
}
// 5CFDF0(group, counter / 2, 0), shared by inspectors and stall suppliers.
inline bool originalFigureWriteDeathImage(OriginalFigure& f,uint32_t code,const std::map<uint32_t,const SG3Archive*>& archives){
    const auto group=originalFigureImageGroup(code,archives);
    if(!group||!group->second->animationSpriteCount||!group->second->animationDirections)return false;
    const unsigned frame=std::min(unsigned(f.counter/2)&255u,unsigned(group->second->animationSpriteCount)-1);
    const uint64_t image=uint64_t(group->first)+uint64_t(frame)*group->second->animationDirections;
    if((image>>14)!=(group->first>>14)||(image&0x3fff)>=archives.at(code>>9)->sprites.size())return false;
    f.image=uint32_t(image);return true;
}
inline void originalFigurePublishWrites(OriginalFigureFirstUpdate& out,const OriginalFigure& f,
    const OriginalFigureUpdateContext& before,OriginalFigureUpdateContext& after){
    auto& published=after.figures.at(f.slot);
    published=f;
    // Figure7 +41 is one byte. Buyers and companions advance its walk
    // progress view. A bound market record also verifies the effect view.
    if(f.type==24||f.type==25)published.effectFrame=f.progress;
    auto priorIt=before.figures.begin();
    for(const auto& entry:after.figures){while(priorIt!=before.figures.end()&&priorIt->first<entry.first)++priorIt;
        // Both pools are ordered; retain at()'s refusal if a key is missing.
        const auto& prior=priorIt!=before.figures.end()&&priorIt->first==entry.first?priorIt->second:before.figures.at(entry.first);
        if(entry.first!=f.slot&&(entry.second.type!=prior.type||entry.second.next!=prior.next||entry.second.secondaryImage!=prior.secondaryImage||entry.second.route!=prior.route||
            entry.second.alive!=prior.alive||entry.second.action!=prior.action||entry.second.direction!=prior.direction||entry.second.counter!=prior.counter||
            entry.second.previousAction!=prior.previousAction||entry.second.target!=prior.target||
            entry.second.flags120!=prior.flags120||entry.second.linkedBuilding!=prior.linkedBuilding||entry.second.damage!=prior.damage||
            entry.second.attackerCount!=prior.attackerCount||entry.second.attackers!=prior.attackers||
            entry.second.destinationX!=prior.destinationX||entry.second.destinationY!=prior.destinationY||
            entry.second.destinationCell!=prior.destinationCell))out.linkedWrites.emplace(entry);}
    if(before.cellHeads!=after.cellHeads)out.cellHeads=after.cellHeads;
    out.watchMaximum=after.watchMaximum;
    out.inspectorMaximum=after.inspectorMaximum;out.inspectionVisits=after.inspectionVisits;
    out.goods=after.goods;
    out.harvestProductionDelta=after.harvestProductionDelta;
    out.quarryExtractions=after.quarryExtractions;out.treeExtractions=after.treeExtractions;
    out.tradeBridge=after.tradeBridge;
    out.freeSlots=after.freeSlots;out.crtRandom=after.crtRandom;out.crtRandomCalls=after.crtRandomCalls;
    out.allocatedSlots=after.allocatedSlots;out.highestLiveSlot=after.highestLiveSlot;
    out.allocationEvents=after.allocationEvents;
    out.allocationCount=after.allocationCount;out.buildingAllocationCount=after.buildingAllocationCount;
    out.speechCounters=after.speechCounters;
    out.marketClockCursor=after.marketClockCursor;
    out.roadblockGate=after.roadblockGate;
    out.services=after.services;out.buildings=after.buildings;
    out.canalWaitingParts=after.canalWaitingParts;out.canalAssignedJobs=after.canalAssignedJobs;
    out.canalTravelJobs=after.canalTravelJobs;out.canalActiveJobs=after.canalActiveJobs;
    out.palaceTimberRequests=after.palaceTimberRequests;out.palaceTimberBalances=after.palaceTimberBalances;
    out.palaceTimberReady=after.palaceTimberReady;
    if(after.inspectorFireFields!=before.inspectorFireFields)out.inspectorFireFields=after.inspectorFireFields;
    if(after.buildingBurning!=before.buildingBurning)out.buildingBurning=after.buildingBurning;
    out.state=published;out.status=OriginalFigureUpdateStatus::Computed;
}
// Equivalent publication when the update changed only its own figure.
inline void originalFigurePublishUnchanged(OriginalFigureFirstUpdate& out,const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    out.watchMaximum=c.watchMaximum;out.inspectorMaximum=c.inspectorMaximum;out.inspectionVisits=c.inspectionVisits;
    out.goods=c.goods;out.harvestProductionDelta=c.harvestProductionDelta;out.quarryExtractions=c.quarryExtractions;out.treeExtractions=c.treeExtractions;out.tradeBridge=c.tradeBridge;out.freeSlots=c.freeSlots;out.crtRandom=c.crtRandom;out.crtRandomCalls=c.crtRandomCalls;
    out.allocatedSlots=c.allocatedSlots;out.highestLiveSlot=c.highestLiveSlot;out.allocationEvents=c.allocationEvents;
    out.allocationCount=c.allocationCount;out.buildingAllocationCount=c.buildingAllocationCount;out.speechCounters=c.speechCounters;
    out.marketClockCursor=c.marketClockCursor;
    out.roadblockGate=c.roadblockGate;out.services=c.services;out.buildings=c.buildings;out.state=f;out.status=OriginalFigureUpdateStatus::Computed;
}
inline bool originalFigureBulkGoods(const OriginalFigure& f){const unsigned r=f.subtype?f.subtype:f.resource;return r==10||r==18||r==20;}
inline bool originalFigureSpecialGoods(const OriginalFigure& f){const unsigned r=f.subtype?f.subtype:f.resource;
    return originalFigureBulkGoods(f)||r==11||r==14||r==15||r==16||r==17||r==21||r==23||r==25||r==26||r==27;}
// 5D4B10 first probes each requested resource, then the cart asks 5D3730
// for a road flood and falls back to the first registry entry if none is found.
// Manual p.58, mill replenishment: do not pull a stockpiled food
// from a warehouse. This is neither the source's own Get setting
// (checked separately) nor a general ban on storage transfers.
inline bool originalMillGetWarehouseHeld(const OriginalFigureBuildingLink& home,
    const OriginalFigureBuildingLink& source,const OriginalFigureGoodsServices& goods,
    unsigned resource,const CityStockpiles& foodHolds){
    return home.type==53&&source.type==54&&cityFoodStockpiled(foodHolds,resource)&&
        home.storagePolicy&&*home.storagePolicy<goods.policies.size()&&
        goods.policies[*home.storagePolicy].accept[resource]==2;
}
// HYPOTHESIS(warehouse-get-registry): each live storage building has one live
// goods record at storagePolicy; orphan or duplicate records need a registry scan.
inline std::optional<size_t> originalWarehouseGetForResource(
    const std::map<size_t,OriginalFigureBuildingLink>& buildings,const OriginalFigureGoodsServices& goods,
    const OriginalFigurePassability& movement,size_t cropBase,size_t home,unsigned resource,bool nearest,const CityStockpiles& foodHolds={}){
    const auto h=buildings.find(home);if(h==buildings.end()||(h->second.type!=53&&h->second.type!=54)||!h->second.storage||
       !h->second.storagePolicy||*h->second.storagePolicy>=goods.policies.size()||movement.cells.size()!=51984)return std::nullopt;
    const auto& policy=goods.policies[*h->second.storagePolicy];
    int stock=0;for(const auto& bay:*h->second.storage)if(bay.resource==resource)stock+=int(bay.amount);
    const int limit=policy.limit[resource];if(limit<=0||stock>=limit)return size_t(0);
    if(std::none_of(h->second.storage->begin(),h->second.storage->end(),[&](const auto& bay){return bay.amount<bay.capacity&&(bay.resource==resource||(!bay.resource&&!bay.amount));}))return size_t(0);
    std::vector<std::pair<size_t,size_t>> choices;
    for(const auto& e:buildings){const auto& b=e.second;
        const bool depot=originalBuildingTradingDepot(b.type);
        if(e.first==home||(b.type!=53&&b.type!=54&&!depot)||b.alive!=1)continue;
        if(!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size())return std::nullopt;
        // HYPOTHESIS(storage-get-quay-import): the manual (p. 58) includes
        // trade buildings in mill deliveries. Apply the station's import and
        // stock gates to the quay's shared Goods record.
        if(depot&&(goods.policies[*b.storagePolicy].trade[resource]==7||goods.policies[*b.storagePolicy].trade[resource]==9))continue;
        if(goods.policies[*b.storagePolicy].accept[resource]==2||
           originalMillGetWarehouseHeld(h->second,b,goods,resource,foodHolds))continue;
        if(std::none_of(b.storage->begin(),b.storage->end(),[&](const auto& bay){return bay.resource==resource&&bay.amount;}))continue;
        const int64_t cell=int64_t(cropBase)+b.roadX+228LL*b.roadY;if(cell<0||cell>=51984)return std::nullopt;
        choices.emplace_back(*b.storagePolicy,e.first);}
    if(choices.empty())return size_t(0);std::sort(choices.begin(),choices.end());if(!nearest)return choices.front().second;
    const int64_t start=int64_t(cropBase)+h->second.roadX+228LL*h->second.roadY;if(start<0||start>=51984)return std::nullopt;
    std::vector<uint8_t> seen(51984);std::vector<size_t> queue{size_t(start)};seen[size_t(start)]=1;
    for(size_t n=0;n<queue.size();++n){for(const auto& choice:choices){const auto& b=buildings.at(choice.second);
            if(queue[n]==size_t(int64_t(cropBase)+b.roadX+228LL*b.roadY))return choice.second;}
        for(int d:{-228,1,228,-1}){const int64_t next=int64_t(queue[n])+d;if(next>=0&&next<51984&&!seen[size_t(next)]&&(movement.cells[size_t(next)]&0xb0c)){
            seen[size_t(next)]=1;queue.push_back(size_t(next));}}}
    return choices.front().second; // 4CDBA7 retries with 5D3730's flag-one query.
}
inline std::optional<std::pair<unsigned,size_t>> originalWarehouseGetSource(
    const std::map<size_t,OriginalFigureBuildingLink>& buildings,const OriginalFigureGoodsServices& goods,
    const OriginalFigurePassability& movement,size_t cropBase,size_t home,bool nearest,unsigned ordinal=0,const CityStockpiles& foodHolds={}){
    const auto h=buildings.find(home);if(h==buildings.end()||!h->second.storage||!h->second.storagePolicy||*h->second.storagePolicy>=goods.policies.size())return std::nullopt;
    const auto& policy=goods.policies[*h->second.storagePolicy];std::vector<std::pair<int,unsigned>> requested;
    for(unsigned r=1;r<29;++r)if(policy.accept[r]==2){if(h->second.type==53?(r>9):(r!=19&&r!=25))return std::nullopt;
        const auto source=originalWarehouseGetForResource(buildings,goods,movement,cropBase,home,r,false,foodHolds);if(!source)return std::nullopt;
        if(*source){int stock=0;for(const auto& bay:*h->second.storage)if(bay.resource==r)stock+=int(bay.amount);
            requested.emplace_back(stock*100/policy.limit[r],r);}}
    if(requested.empty())return std::pair<unsigned,size_t>{0,0};
    std::stable_sort(requested.begin(),requested.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    const unsigned r=requested[ordinal<requested.size()?ordinal:0].second;
    const auto source=originalWarehouseGetForResource(buildings,goods,movement,cropBase,home,r,nearest,foodHolds);if(!source)return std::nullopt;
    return std::pair<unsigned,size_t>{r,*source};
}
// Both station calls pass flag 1 to 5D3730: 5D39B1 chooses the first
// candidate rather than running 5B04A0. HYPOTHESIS(station-export-registry):
// each live warehouse has one goods record, whose index is its storage policy;
// legacy orphan records need separate cleanup. Route finding happens later.
inline std::optional<size_t> originalFigureStationImportSource(
    const std::map<size_t,OriginalFigureBuildingLink>& buildings,const OriginalFigureGoodsServices& goods,
    const OriginalFigurePassability& movement,const std::vector<uint8_t>& networks,size_t cropBase,
    size_t station,unsigned resource){
    const auto origin=buildings.find(station);
    if(origin==buildings.end()||origin->second.type!=58||(resource!=19&&resource!=24&&resource!=25)||
        movement.cells.size()!=51984||networks.size()!=51984||goods.unavailable[resource])return std::nullopt;
    const auto& home=origin->second;const int64_t start=int64_t(cropBase)+home.roadX+228LL*home.roadY;
    if(start<0||start>=51984)return std::nullopt;
    const auto network=networks[size_t(start)];size_t selected=0,firstPolicy=std::numeric_limits<size_t>::max();
    for(const auto& entry:buildings){const auto& b=entry.second;if(entry.first==station||b.type!=54||b.alive!=1||
        !b.roadAccess||b.roadDistance<=0||b.category!=network)continue;
        if(!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size())return std::nullopt;
        if(goods.policies[*b.storagePolicy].accept[resource]==2)continue;
        bool stocked=false;for(const auto& bay:*b.storage)if(bay.resource==resource&&bay.amount)stocked=true;
        if(stocked&&*b.storagePolicy<firstPolicy){selected=entry.first;firstPolicy=*b.storagePolicy;}}
    return selected;
}
// HYPOTHESIS(get-cart-room): in playable mode a storage-owned Get
// cart takes only what its owner's policy and compatible bays can hold.
// Recheck before unloading; capacity or orders can change on the way back.
// Do not change the original transfer callback: physical exhaustion there
// reports zero even after writing a prefix. Never offer it such a prefix.
inline bool originalStorageGetResource(unsigned type,unsigned r){
    return (type==53&&r>=1&&r<=9)||(type==54&&(r==19||r==25));
}
inline std::optional<unsigned> originalStorageGetRoom(const OriginalFigureBuildingLink& home,
    const OriginalFigureGoodsServices& goods,unsigned r,bool pickingUp){
    if(!originalStorageGetResource(home.type,r)||
       !home.storage||home.storage->size()!=8||!home.storagePolicy||*home.storagePolicy>=goods.policies.size())
        return std::nullopt;
    const auto& policy=goods.policies[*home.storagePolicy];
    if(policy.accept[r]!=2&&(pickingUp||policy.accept[r]!=0))return 0;
    int stock=0,space=0;
    for(const auto& bay:*home.storage){
        if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))return std::nullopt;
        if(bay.resource==r)stock+=int(bay.amount);
        if(!bay.resource||bay.resource==r)space+=400-int(bay.amount);
    }
    return unsigned(std::max(0,std::min(space,int(policy.limit[r])-stock)));
}
//5D50C0 returns the amount NOT removed. Smallest positive compartment,
//first tie, then repeat. 5D2760 clears identity only when clear is true.
inline std::optional<unsigned> originalFigureStorageWithdraw(OriginalFigureBuildingLink& b,unsigned resource,
    unsigned wanted,bool clear,OriginalFigureGoodsServices& goods){
    if((b.type!=0x35&&b.type!=0x36&&!originalBuildingTradingDepot(b.type))||!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size()||resource>28||(!resource&&wanted))return std::nullopt;
    for(const auto& c:*b.storage)if(c.capacity!=400||c.amount>400||c.resource>28||(!c.resource&&c.amount))return std::nullopt;
    while(wanted){size_t selected=b.storage->size();uint32_t minimum=10000;
        for(size_t k=0;k<b.storage->size();++k){const auto& c=b.storage->at(k);
            if(c.resource==resource&&c.amount&&c.amount<minimum){minimum=c.amount;selected=k;}}
        if(selected==b.storage->size())break;
        auto& c=b.storage->at(selected);const unsigned take=std::min(wanted,c.amount);c.amount-=take;wanted-=take;
        if(!c.amount&&clear)c.resource=0;
        if(b.type==0x35||b.type==0x36)goods.warehouse[resource]-=take; //Mill/Warehouse common 5D50A0.
        else {const auto mode=goods.policies[*b.storagePolicy].trade[resource];
            if(mode==7)goods.trade7[resource]-=take;else if(mode==5)goods.trade5[resource]-=take;}
    }
    return wanted;
}
// Transfer contract: nullopt rejects before writes. Physical exhaustion can
// return zero after writing a partial prefix (5D4FFA -> 5D5065).
// Warehouse7BE1BC+154=5D4E80: policy gate, then fullest compatible bay
// (first tie) one unit at a time. +284=5D5080 credits each attempted unit;
// 5D2790 assigns identity and clamps to capacity. Existing scene selector
// rebinds changed compartments; no stock-based image formula is added here.
inline std::optional<unsigned> originalFigureWarehouseDeliver(OriginalFigureBuildingLink& b,unsigned resource,
    unsigned amount,OriginalFigureGoodsServices& goods){
    if((b.type!=0x35&&b.type!=0x36&&!originalBuildingTradingDepot(b.type))||!b.storage||b.storage->size()!=(originalBuildingTradingDepot(b.type)?15:8)||!b.storagePolicy||*b.storagePolicy>=goods.policies.size()||resource>28||(!resource&&amount)||amount>32767)return std::nullopt;
    if(b.type==0x35&&(resource<1||resource>9))return 0; //7B72C8+154=555230->5DB4C0 food-only gate.
    for(const auto& c:*b.storage)if(c.capacity!=400||c.amount>400||c.resource>28||(!c.resource&&c.amount))return std::nullopt;
    if((b.alive!=1&&b.alive!=3)||b.workers<=0||b.suppress)return 0;
    const auto& policy=goods.policies[*b.storagePolicy];
    const auto stock=[&](unsigned r){unsigned n=0;for(const auto& c:*b.storage)if(c.resource==r&&c.resource)n+=c.amount;return n;};
    const auto rejects=[&](unsigned r,unsigned n){return (!originalBuildingTradingDepot(b.type)?(policy.accept[r]!=0&&policy.accept[r]!=2):(policy.trade[r]!=5&&policy.trade[r]!=7))||
        (n?int64_t(stock(r))+n>policy.limit[r]:int64_t(stock(r))>=policy.limit[r]);};
    if(rejects(resource,0))return 0;
    unsigned withheld=0;
    if(rejects(resource,amount)){const int64_t n=int64_t(stock(resource))+amount-policy.limit[resource];
        if(n<0||n>amount)return std::nullopt;withheld=unsigned(n);}
    const unsigned wanted=amount-withheld;if(!wanted)return 0;
    for(unsigned n=0;n<wanted;++n){size_t selected=b.storage->size();int maximum=-1;
        for(size_t k=0;k<b.storage->size();++k){const auto& c=b.storage->at(k);
            if(((c.resource==0&&c.amount==0)||c.resource==resource)&&c.amount<c.capacity&&int(c.amount)>maximum){maximum=int(c.amount);selected=k;}}
        if(selected==b.storage->size())return 0; //5D5065: prior bay/pool writes remain.
        auto& c=b.storage->at(selected);
        if(!originalBuildingTradingDepot(b.type))++goods.warehouse[resource];
        else if(policy.trade[resource]==7)++goods.trade7[resource];else if(policy.trade[resource]==5)++goods.trade5[resource];
        c.resource=resource;++c.amount;
    }
    return wanted;
}
// HYPOTHESIS(storage-empty): native-only actions, not original action IDs.
// Keep the loaded cart distinct from Get and station deliveries in checkpoints.
constexpr uint8_t storageEmptyWaiting=240,storageEmptyOutbound=241,storageEmptyArrival=242;
inline unsigned originalStorageEmptyRoom(const OriginalFigureBuildingLink& b,
    const OriginalFigureGoodsServices& goods,unsigned r){
    if((b.type!=54&&(b.type!=53||r>9))||!r||r>27||b.alive!=1||b.workers<=0||b.suppress||
       !b.roadAccess||b.roadDistance<=0||!b.storage||b.storage->size()!=8||
       !b.storagePolicy||*b.storagePolicy>=goods.policies.size())return 0;
    const auto& p=goods.policies[*b.storagePolicy];
    if(p.accept[r]!=0)return 0; // explicit Accept only, never another Empty
    int stock=0,room=0;
    for(const auto& bay:*b.storage){
        if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))return 0;
        if(bay.resource==r)stock+=int(bay.amount);
        if(!bay.resource||bay.resource==r)room+=400-int(bay.amount);
    }
    return unsigned(std::max(0,std::min(room,int(p.limit[r])-stock)));
}
// Match the Get road mask, but never fall back to a disconnected receiver.
inline size_t originalStorageEmptyTarget(const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    std::map<size_t,size_t> receivers;
    const auto& cells=c.passability->cells;
    for(const auto& [id,b]:*c.buildings){
        if(!id||id>INT16_MAX||id==size_t(f.owner)||!originalStorageEmptyRoom(b,*c.goods,f.subtype))continue;
        const int64_t at=int64_t(*c.cropBase)+b.roadX+228LL*b.roadY;
        if(at>=0&&at<int64_t(cells.size())&&(cells[at]&0xb0c))receivers.emplace(size_t(at),id);
    }
    if(receivers.empty()||f.cell>=cells.size())return 0;
    std::vector<uint8_t> seen(cells.size());
    std::vector<size_t> queue{f.cell};seen[f.cell]=1;
    for(size_t i=0;i<queue.size();++i){
        const auto found=receivers.find(queue[i]);if(found!=receivers.end())return found->second;
        for(int d:{-228,1,228,-1}){
            if((d==-1&&queue[i]%228==0)||(d==1&&queue[i]%228==227))continue;
            const auto at=int64_t(queue[i])+d;
            if(at<0||at>=int64_t(cells.size())||seen[at]||!(cells[at]&0xb0c))continue;
            seen[at]=1;queue.push_back(size_t(at));
        }
    }
    return 0;
}
//506F2E ->4E7FD0 ->4E25A0 allocates even with zero candidates. Retain
//stale-owner cleanup;5B04A0 with count0 has no target or route-buffer write.
inline bool originalFigureEmptyGoodsRoute(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(!context.services||context.services->directions.size()!=500000||f.effectDraw)return false;
    // HYPOTHESIS(station-partial-return-empty-route): 4E7FD0 mode 3 runs
    // 5B04A0 then 5AE970 for an empty list; their scratch writes do not alter
    // represented state beyond the shared 4E25A0 route allocation. Strict
    // callers retain the mode-3 refusal until those scratch effects are traced.
    if(f.movementMode!=1&&(f.movementMode!=3||context.stationPartialReturnHypothesis!=true))return false;
    f.route=f.routeCursor=f.routeLength=0;
    for(size_t n=1;n<1000;++n){const auto owner=context.services->routeOwners[n];const auto it=context.figures.find(size_t(owner));
        if(!owner||it==context.figures.end()||it->second.route!=int(n)||it->second.alive!=1){
            if(it!=context.figures.end()&&it->second.route==int(n)&&it->second.alive!=1)it->second.route=0;
            context.services->routeOwners[n]=0;break;}}
    return true;
}
//4E7FD0(mode1)->5B04A0(1):B0C cardinal flood,first candidate on
//each dequeued cell,then5B18B0 four/eight backtracking. Allocate/clear the
//route before searching,including stale-owner cleanup on an unreachable list.
inline std::optional<size_t> originalFigureGoodsRoute(OriginalFigure& f,OriginalFigureUpdateContext& context,
    const std::vector<size_t>& candidates,bool requireRoadAccess=true){
    if(!context.passability||!context.passability->fullMovementMasks||context.passability->cells.size()!=51984||
        !context.cropBase||!context.buildings||!context.services||context.services->directions.size()!=500000||f.effectDraw)return std::nullopt;
    // HYPOTHESIS(station-partial-return-mode3-route): the first mode-3
    // 5B04A0 search shares this bound road search. An unsuccessful search
    // still refuses because the subsequent 5AE970 fallback is unbound.
    const bool mode3=f.movementMode==3&&context.stationPartialReturnHypothesis==true;
    if(f.movementMode!=1&&!mode3)return std::nullopt;
    f.route=f.routeCursor=f.routeLength=0;size_t allocated=0;
    for(size_t n=1;n<1000;++n){const auto owner=context.services->routeOwners[n];const auto it=context.figures.find(size_t(owner));
        if(!owner||it==context.figures.end()||it->second.route!=int(n)||it->second.alive!=1){
            if(it!=context.figures.end()&&it->second.route==int(n)&&it->second.alive!=1)it->second.route=0;
            context.services->routeOwners[n]=0;allocated=n;break;}}
    if(!allocated)return size_t(0);
    std::vector<size_t> cells;for(size_t slot:candidates){const auto& b=context.buildings->at(slot);
        if(requireRoadAccess&&b.roadAccess!=1)return std::nullopt;const int64_t cell=int64_t(*context.cropBase)+b.roadX+228LL*b.roadY;
        if(cell<0||cell>=51984)return std::nullopt;cells.push_back(size_t(cell));}
    std::vector<uint8_t> visited(51984);if(f.cell>=51984)return std::nullopt;
    std::vector<size_t> queue{f.cell};visited[f.cell]=1;constexpr int offsets[]={-228,1,228,-1};size_t selected=0;
    for(size_t at=0;at<queue.size()&&!selected;++at){for(size_t n=0;n<cells.size();++n)if(cells[n]==queue[at]){selected=candidates[n];break;}
        if(selected)break;
        for(int delta:offsets){const int64_t next=int64_t(queue[at])+delta;if(next<0||next>=51984)continue;
            if(!visited[size_t(next)]&&(context.passability->cells[size_t(next)]&0xb0c)){visited[size_t(next)]=1;queue.push_back(size_t(next));}}}
    if(!selected){if(mode3)return std::nullopt;return size_t(0);}const auto& b=context.buildings->at(selected);f.destinationX=b.roadX;f.destinationY=b.roadY;
    auto route=originalFigureEngineRoute(*context.passability,f.x,f.y,b.roadX,b.roadY,0xb0c,4);
    if(route&&route->empty())route=originalFigureEngineRoute(*context.passability,f.x,f.y,b.roadX,b.roadY,0xb0c);
    if(!route)return std::nullopt;
    if(!route->empty()){std::copy(route->begin(),route->end(),context.services->directions.begin()+allocated*500);
        context.services->routeOwners[allocated]=int16_t(f.slot);f.route=int16_t(allocated);f.routeLength=int16_t(route->size());}
    return selected;
}
// HYPOTHESIS(station-outbound-warehouse): use the same full-load test at
// dispatch and recheck it before unloading jade. The storage callback may
// report zero after a partial write, so never offer a load that cannot fit.
inline bool originalStationWarehouseReady(const OriginalFigureBuildingLink& target,
    const OriginalFigureGoodsServices& goods,int network,unsigned r,int load){
    if(target.type!=54||target.alive!=1||target.workers<=0||target.suppress||target.storageLaborDisabled||
       target.roadAccess!=1||target.roadDistance<=0||target.category!=network||
       !target.storage||target.storage->size()!=8||!target.storagePolicy||*target.storagePolicy>=goods.policies.size())return false;
    const auto& receiver=goods.policies[*target.storagePolicy];
    if(receiver.accept[r]!=0&&receiver.accept[r]!=2)return false;
    int64_t held=0,space=0;
    for(const auto& bay:*target.storage){
        if(bay.amount>400||bay.capacity!=400)return false;
        if(bay.resource==r)held+=bay.amount;
        if(bay.resource==r||(!bay.resource&&!bay.amount))space+=400-bay.amount;
    }
    return space>=load&&held+load<=receiver.limit[r];
}
inline bool originalStationJadeCart(const OriginalFigure& f,const OriginalFigureUpdateContext& context){
    if(context.stationPartialReturnHypothesis!=true||f.type!=21||f.resource||f.subtype!=17||!context.buildings)return false;
    const auto station=context.buildings->find(size_t(f.owner));
    return station!=context.buildings->end()&&station->second.type==58;
}
inline std::optional<size_t> originalFigureGoodsSupplier(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(!context.goods||!context.goods->storageSearch||!context.buildings||!context.goods->godGate||!context.cropBase)return std::nullopt;
    auto& goods=*context.goods;const unsigned resource=f.subtype;if(resource>28)return std::nullopt;
    auto& cache=goods.storageSearch->at(resource);unsigned noLabor=0;
    //5D2C70: the Mill vector follows ascending registry insertion order.
    //416B00 returns common+18 network;555FA0 supplies the selected road cell.
    const auto mill=[&](bool force)->std::optional<size_t>{
        if(!resource||resource>=10||*goods.godGate||(!force&&goods.unavailable[resource])||cache==1)return size_t(0);
        std::vector<size_t> candidates;
        if(!cache||(cache&0x1c))cache=uint8_t((cache&0x1c)|4);
        for(auto& entry:*context.buildings){auto& b=entry.second;if(b.type!=0x35||(b.alive!=1&&b.alive!=3)||!b.roadAccess||b.roadDistance<=0)continue;
            const auto required=context.buildingEmployment.find(b.type);if(required==context.buildingEmployment.end()||!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size())return std::nullopt;
            if(b.storageLaborDisabled||required->second<=0||int64_t(b.workers)*100/required->second<=0){++noLabor;continue;}
            int amount=0,occupied=0;for(const auto& c:*b.storage){if(c.amount>400||c.resource>28)return std::nullopt;
                occupied+=bool(c.resource||c.amount);if(c.resource==resource)amount+=int(c.amount);}
            const auto& policy=goods.policies[*b.storagePolicy];
            if((amount%400==0&&occupied==int(b.storage->size()))||amount>=policy.limit[resource])continue;
            cache=2;if(policy.accept[resource]!=0&&policy.accept[resource]!=2)continue;
            if(b.incomingFigures>0&&int(b.incomingAmount)+policy.limit[resource]-amount<=0)continue;
            if(context.roadNetworks.size()!=51984||f.cell>=51984)return std::nullopt;
            if(b.category==context.roadNetworks[f.cell])candidates.push_back(entry.first);}
        if(candidates.empty())return size_t(0); //5D2E9B skips4E7FD0 when count0.
        const auto selected=originalFigureGoodsRoute(f,context,candidates);if(!selected)return std::nullopt;
        if(*selected){auto& b=context.buildings->at(*selected);b.incomingFigures=originalFigureWord(int(b.incomingFigures)+1);
            b.incomingAmount=originalFigureWord(int(b.incomingAmount)+f.amount);f.delivery=int16_t(*selected);}
        return selected;
    };
    if(f.type!=22){const auto firstMill=mill(false);if(!firstMill)return std::nullopt;if(*firstMill)return firstMill;}
    //506CD0: the supplied industrial vector's Hunter/Clay have both input
    //predicates0;Kiln5F5130 main resource18,secondary4FA3F0=0. Rejecting
    //a different resource happens before capacity/scoring/route side effects.
    const bool jadeStation=originalStationJadeCart(f,context);
    if(!jadeStation&&!goods.unavailable[resource]){if(!goods.industrySearch)return std::nullopt;
        auto& industry=goods.industrySearch->at(resource);if(industry!=1){industry=1;size_t best=0;int64_t bestScore=0;
            for(const auto& e:*context.buildings){const auto& b=e.second;
                if(((b.type>=0x21&&b.type<=0x2f)||b.type==125||b.type==219||b.type==226)&&b.alive==1&&b.destinationEnabled){
                    // The quarry (7B75E0) and logging shed (7C06FC) both
                    // bind input-resource virtuals +264 and +268 to 4FA3F0 (zero).
                    if(b.type!=0x21&&b.type!=0x23&&b.type!=0x24&&b.type!=0x26&&b.type!=0x28&&b.type!=0x2b&&b.type!=0x2c&&b.type!=0x2f&&b.type!=125&&b.type!=219&&b.type!=226&&!originalDynastyExtra(b.type))return std::nullopt;
                    if(originalFigureIndustryTakes(b,resource)&&
                       ((b.type!=125&&b.type!=219)||resource==10||resource==27)){
                        // HYPOTHESIS(dynasty-industry-delivery): reuse the
                        // measured reservation and delivery sequence for each input.
                        const int stock=b.type==42&&resource==18?b.hunterReturnGoods:b.industryInput;
                        const int capacity=int(originalFigureIndustryCapacity(b.type));
                        const auto required=context.buildingEmployment.find(b.type);if(required==context.buildingEmployment.end()||!context.crops)return std::nullopt;
                        if(b.type!=125&&b.type!=219&&b.outputResource>=context.crops->unavailable.size())return std::nullopt;
                        //5F2060 main resource18,capacity400,reserve100 for each incoming figure.
                        if(!b.roadAccess||b.roadDistance<=0||b.storageLaborDisabled||required->second<=0||
                            int64_t(b.workers)*100/required->second==0||(b.type!=125&&b.type!=219&&context.crops->unavailable[b.outputResource])||
                            stock>capacity-100||(b.incomingFigures>0&&capacity-int(b.incomingFigures)*100-stock<=0))continue;
                        industry=2;if(context.roadNetworks.size()!=51984||f.cell>=51984)return std::nullopt;
                        if(b.category!=context.roadNetworks[f.cell])continue;
                        const int distance=std::max(std::abs(int(f.x)-b.x),std::abs(int(f.y)-b.y));
                        const auto signed32=[](uint32_t bits){return bits>INT32_MAX?int64_t(bits)-4294967296LL:int64_t(bits);};
                        const auto weight=std::max<int64_t>(1,signed32(uint32_t(goods.industryPriority[b.type==226?7:b.type==125||b.type==49?4:b.type==219?6:1])*20u-uint32_t(distance)));
                        const int fullness=100-(stock+100*int(b.incomingFigures))*100/capacity;
                        const auto score=signed32(uint32_t(fullness)*uint32_t(weight)); //8235A8[type43*24]=1;low32 x86 products.
                        if(score>bestScore){bestScore=score;best=e.first;}
                    }}}
            if(best){const auto selected=originalFigureGoodsRoute(f,context,{best});if(!selected)return std::nullopt;
                if(*selected){auto& b=context.buildings->at(*selected);b.incomingFigures=originalFigureWord(int(b.incomingFigures)+1);
                    f.delivery=int16_t(*selected);return *selected;}}
            //506F2E invokes4E7FD0 even for an empty candidate vector.
            else if(!originalFigureEmptyGoodsRoute(f,context))return std::nullopt;}}
    //4D14CF calls506CD0 alone;its no-target branch returns to the owner.
    //Only ordinary goods19 continue into the storage fallback4E2990.
    if(f.type==22)return size_t(0);
    //5D2F60 first asks accepting mode2,then0.5D31A0 asks trade mode7.
    //Positive candidates require further route/accounting predicates;none
    //of those are elided by accepting a no-candidate result.
    for(unsigned query=0;query<(jadeStation?2u:3u);++query){if(cache==1)break;
        std::vector<size_t> candidates;
        const uint8_t bit=query<2?8:16;if(!cache||(cache&0x1c))cache=uint8_t((cache&0x1c)|bit);
        for(const auto& e:*context.buildings){const auto& b=e.second;
            if(jadeStation&&(goods.unavailable[resource]||!originalStationWarehouseReady(b,goods,
                context.buildings->at(size_t(f.owner)).category,resource,f.amount)))continue;
            if(b.alive!=1||(query<2?b.type!=54:!originalBuildingTradingDepot(b.type))||!b.roadAccess||b.roadDistance<=0)continue;
            const auto required=context.buildingEmployment.find(b.type);if(required==context.buildingEmployment.end())return std::nullopt;
            if(b.storageLaborDisabled||required->second<=0||int64_t(b.workers)*100/required->second<=0){++noLabor;continue;}
            if(!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size())return std::nullopt;
            int amount=0,occupied=0;for(const auto& c:*b.storage){occupied+=bool(c.resource||c.amount);if(c.resource==resource)amount+=int(c.amount);}
            const auto& policy=goods.policies[*b.storagePolicy];
            if((amount%400==0&&occupied==int(b.storage->size()))||amount>=policy.limit[resource])continue;
            cache=2;const auto mode=query<2?policy.accept[resource]:policy.trade[resource];
            if(mode!=(query==0?2:query==1?0:7))continue;
            if(context.roadNetworks.size()!=51984||f.cell>=51984||b.roadAccess!=1)return std::nullopt;
            if(b.category==context.roadNetworks[f.cell]){
                // 5DDAF0 includes quays. Only a quay actively accepting
                // this cargo reaches the unbound positive delivery path.
                if(query==2&&b.type==56)return std::nullopt;
                candidates.push_back(e.first);
            }
        }
        if(!candidates.empty()){const auto selected=originalFigureGoodsRoute(f,context,candidates);if(!selected)return std::nullopt;
            if(*selected){f.delivery=int16_t(*selected);return selected;}}}
    //4E29E6 retries Mill in mode1 even when unavailable[resource]!=0.
    const auto retryMill=mill(true);if(!retryMill)return std::nullopt;if(*retryMill)return retryMill;
    if(cache==28)cache=1;f.delivery=0;f.watchCoverage=noLabor?2:1;return size_t(0);
}
// 4E75DE..4E7635 moves a follower into its leader's tile, then calls
// the same 4E77C0 height update used by independent walkers.
inline OriginalFigureUpdateStatus originalCartCrossToLeader(OriginalFigure& f,const OriginalFigure& lead,
    OriginalFigureUpdateContext& local,uint32_t& terrainFlags){
    if(!local.cropBase||local.terrain.size()!=51984||lead.cell>=51984||
       int64_t(*local.cropBase)+f.x+228LL*f.y!=f.cell||
       int64_t(*local.cropBase)+lead.x+228LL*lead.y!=lead.cell)return OriginalFigureUpdateStatus::CellContext;
    terrainFlags=local.terrain[lead.cell];
    if(terrainFlags&(0x1000000|4))return OriginalFigureUpdateStatus::MovementHeight;
    f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;
    f.x=lead.x;f.y=lead.y;
    if(!originalFigureRelink(f,lead.cell,local))return OriginalFigureUpdateStatus::CellContext;
    if(!originalFigureCellHeight(f,local))return OriginalFigureUpdateStatus::MovementHeight;
    return OriginalFigureUpdateStatus::Computed;
}
// 4E7664 applies height at the follower's own tile and progress. It
// uses the same 424EB0 canal profile as an independent walker at 4E9346.
inline bool originalCartFollowHeight(OriginalFigure& f,uint32_t terrainFlags,const OriginalFigureUpdateContext& context){
    if(!f.state85){if(f.height)--f.height;else f.hidden=0;return true;}
    if(f.state85==100){f.height=0;return true;} // HYPOTHESIS(player-bridge-height)
    if(f.state85==101)return originalFigureCanalBridgeHeight(f,context);
    if(!--f.state85){f.hidden=f.drawClass=0;return true;}
    const int step=(terrainFlags&0x800000)?1:2;
    if(f.height<f.cartStyle)f.height=uint8_t(std::min(int(f.cartStyle),int(f.height)+step));
    else if(f.height>f.cartStyle)f.height=uint8_t(std::max(int(f.cartStyle),int(f.height)-step));
    return true;
}
inline OriginalFigureFirstUpdate originalCartFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d4c70;out.status=OriginalFigureUpdateStatus::CartLeaderMovement;
    if(!context||!context->figures.count(saved.slot)||saved.leaderLink<=0)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();const auto immediate=local.figures.find(size_t(saved.leaderLink));if(immediate==local.figures.end())return out;
    const auto lead=immediate->second;auto goods=immediate;std::set<size_t> seen;
    const auto missingGoods=[&](){auto f=saved;f.alive=2;originalFigurePublishWrites(out,f,*context,local);return out;};
    for(unsigned n=0;n<8;++n){if(!seen.insert(goods->first).second)return out;
        if(goods->second.type==19||goods->second.type==21||goods->second.type==22)break;
        if(n==7||goods->second.leaderLink==0)return missingGoods();
        if(goods->second.leaderLink<0)return out;goods=local.figures.find(size_t(goods->second.leaderLink));if(goods==local.figures.end())return out;}
    if(goods->second.alive!=1)return missingGoods(); //4D4C9E..B4:missing root removes before movement/image selection.
    if(saved.action!=4&&(saved.action<6||saved.action>9))return out;
    auto f=saved;f.image=f.secondaryImage=0;f.stationary=bool(goods->second.stationary);
    if(f.action!=4)f.hidden=f.freeMovement=0;
    bool follow=false;unsigned distance=saved.action==9?13:18;
    if(f.action==6||f.action==7){if(f.progress!=f.priorProgress){f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;}
        if(lead.alive!=1||lead.action==4){ // 4D4DE4: begin the attached cart's death animation after one final follow.
            f.action=4;f.counter=0;follow=true;
        }else if(lead.type==19||lead.type==21||lead.type==22){if(!originalFigureSpecialGoods(lead))return out;
            if(goods->second.action==6||goods->second.direction>=8){f.frame=0;f.direction=lead.direction;}else follow=true;}
        else if(lead.type==20&&(lead.action==6||lead.action==7))follow=true;else return out;
    }else if(f.action==8||f.action==9){if(lead.type!=20||(lead.action!=(f.action==8?6:7)&&lead.action!=4))return out;
        if(goods->second.action==6||goods->second.direction>=8){f.frame=0;f.direction=lead.direction;}else follow=true;}
    if(follow){
        const bool atHome=f.x==f.homeX&&f.y==f.homeY;
        bool copyFrame=true;if(atHome)f.hidden=1;
        if(f.progress==20&&atHome&&(lead.progress<distance||lead.progress==20))copyFrame=false;
        else {int progress=int(lead.progress)-int(distance);if(progress<0)progress=uint8_t(progress+20);f.progress=uint8_t(progress);}
        if((f.progress==10||f.progress==11)&&(f.x!=lead.x||f.y!=lead.y)){
            const auto crossed=originalCartCrossToLeader(f,lead,local,terrainFlags);
            if(crossed!=OriginalFigureUpdateStatus::Computed){out.status=crossed;return out;}
        }
        if(f.progress<2){f.previousDirection=f.direction;
            f.direction=lead.direction<8?lead.direction:lead.previousDirection<8?lead.previousDirection:f.direction;}
        if(!originalCartFollowHeight(f,terrainFlags,local)){out.status=OriginalFigureUpdateStatus::MovementHeight;return out;}
        if(copyFrame)f.frame=lead.frame;
    }
    const bool indirect=goods->first!=size_t(saved.leaderLink),bulk=originalFigureBulkGoods(goods->second);
    if(f.action==4){ // 4D4F01..4D4FA2: 5CFE60 updates the low byte of the word at +3E.
        const uint32_t code=!bulk?0x4c93:indirect?0x4e8b:goods->second.amount>400?0x4e93:0x4e3b;
        const auto group=originalFigureImageGroup(code,archives);
        if(!group||!group->second->animationDirections){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        if(!context->animationFlags){out.status=OriginalFigureUpdateStatus::EffectState;return out;}
        const int16_t previous=f.counter;
        const auto frame=originalFigureAdvanceFrame(uint8_t(previous),group->second->animationSpriteCount,
            group->second->animationSpeedId,100,*context->animationFlags);
        if(!frame)return out;
        f.counter=originalFigureWord((uint16_t(previous)&0xff00)|frame->counter);
        if(f.counter<previous)f.alive=2;
        const uint64_t image=uint64_t(group->first)+uint64_t(frame->counter)*group->second->animationDirections;
        if(image>>14!=group->first>>14||(image&0x3fff)>=archives.at(code>>9)->sprites.size()){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=uint32_t(image);f.extraX=f.extraY=0;goods->second.secondaryImage=0;
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    const unsigned style=(f.state85==0||f.state85==100||f.state85==101)?0:2-unsigned(f.cartStyle!=0);
    uint32_t code=0;if(indirect)code=(bulk?(goods->second.amount>400?0x4e8c:0x4e88):0x4c99)+style;
    else if(bulk&&f.action==6)code=0x4e38+(goods->second.amount>400?0x58:0)+style;
    else if(!bulk&&f.action==7)code=0x4c90+(style?3-style:0);else return out;
    auto draw=f;if(draw.direction>=8&&draw.previousDirection>=8)draw.previousDirection=0;
    if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.image=draw.image;
    if(indirect){const auto images=originalFigureUpdateImageState(local);const auto cargo=figureSecondaryImage(originalFigureImageInputs(f),archives,context->view,&images);
        if(cargo.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.secondaryImage=cargo.image;}
    f.extraX=f.extraY=0;goods->second.secondaryImage=0;
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// HYPOTHESIS(canal-cart-single-order): 56ED10 selects a matching +40 order;
// this bounded path admits one complete stone load for its delivery part.
// 56F065 returns the empty cart to its owner rather than retiring it here.
// 56F065: return the remaining cargo, or the empty cart, to the warehouse.
inline bool originalMonumentCartReturn(OriginalFigureUpdateContext& context,OriginalFigure& cart){
    if(cart.route>0){if(cart.route>=1000)return false;
        if(context.services->routeOwners[size_t(cart.route)]==int(cart.slot))context.services->routeOwners[size_t(cart.route)]=0;}
    cart.delivery=cart.owner;cart.destinationX=cart.homeX;cart.destinationY=cart.homeY;
    cart.route=cart.routeCursor=cart.routeLength=0;cart.counter=1;cart.roamSteps=0;cart.roamLimit=1000;
    cart.roamTurn=2;cart.roamState=0;cart.direction=4;cart.movementMode=1;cart.action=cart.amount>0?7:13;
    if(!originalFigureGenerateRoute(cart,context))return false;
    if(!cart.route){cart.movementMode=19;if(!originalFigureGenerateRoute(cart,context))return false;}
    cart.direction=4; //4E83E0 installs a route but does not overwrite 56F0C3's direction.
    return true;
}
inline bool originalCanalCartUnload(OriginalFigureUpdateContext& context,OriginalFigure& f){
    if(f.type!=19||f.alive!=1||f.action!=20||f.subtype!=20||f.delivery<=0||f.owner<=0||
       f.amount<0||!context.buildings||!context.services)return false;
    auto next=context;auto cart=f;auto part=next.buildings->find(size_t(cart.delivery));
    const auto owner=next.buildings->find(size_t(cart.owner));
    if(part==next.buildings->end()||part->second.type!=83||!part->second.canalConstruction||
       !part->second.canalConstruction->materialBalance||owner==next.buildings->end()||owner->second.type!=54)return false;
    const int32_t balance=*part->second.canalConstruction->materialBalance;
    if(balance<0||balance>400||cart.amount>400-balance)return false;
    *part->second.canalConstruction->materialBalance=balance+cart.amount;
    if(cart.amount>0)part->second.canalConstruction->remainingResetFieldsZero=false;
    cart.amount=0;if(!originalMonumentCartReturn(next,cart))return false;
    context=std::move(next);f=cart;return true;
}
inline bool originalGenericMonumentCartUnload(OriginalFigureUpdateContext& context,OriginalFigure& cart){
    if(!context.buildings||!context.services||cart.amount<=0||cart.amount>400)return false;
    auto& construction=context.buildings->at(size_t(cart.delivery)).canalConstruction;
    if(!construction||!construction->materialBalance||*construction->materialBalance<0||
        *construction->materialBalance>400-cart.amount)return false;
    *construction->materialBalance+=cart.amount;
    construction->remainingResetFieldsZero=false;
    cart.amount=0;
    return originalMonumentCartReturn(context,cart);
}
// 56ED10 scans the ordered +40 requests, selecting the nearest part to the
// cart for each credit; strict distance comparison retains the first tie.
inline bool originalPalaceCartUnload(OriginalFigureUpdateContext& context,OriginalFigure& f){
    if(f.type!=19||f.action!=20||(f.subtype!=10&&f.subtype!=18&&f.subtype!=20)||f.amount<0||!context.buildings||
       !context.services||!context.palaceTimberRequests||!context.palaceTimberBalances||!context.palaceTimberReady)return false;
    auto next=context;auto cart=f;auto& requests=*next.palaceTimberRequests;auto& balances=*next.palaceTimberBalances;
    int amount=cart.amount;
    while(amount>0&&!requests.empty()){
        size_t best=requests.size();int64_t distance=INT64_MAX;
        for(size_t i=0;i<requests.size();++i){const auto part=next.buildings->find(requests[i].first);
            if(part==next.buildings->end()||part->second.type!=82||requests[i].second<=0)return false;
            const int64_t dx=int64_t(cart.x)-part->second.x,dy=int64_t(cart.y)-part->second.y;
            const int64_t d=dx*dx+dy*dy;if(d<distance){distance=d;best=i;}}
        if(best==requests.size())break;
        // A short cart splits the original request back to +30. Keep that
        // distinct queue transition as a refusal until it is represented.
        if(amount<requests[best].second)return false;
        const auto part=requests[best].first;const int credit=requests[best].second;
        const auto& link=next.buildings->at(part);
        const bool body=link.type==82&&(link.traderFaction==67||link.traderFaction==73||link.traderFaction==77);
        if(cart.subtype==18&&(!body||!link.canalConstruction||
           link.canalConstruction->phase!=(link.traderFaction==77?2:3)))return false;
        if(cart.subtype==20&&(link.traderFaction<85||link.traderFaction>88||!link.canalConstruction||link.canalConstruction->phase!=0))return false;
        const int capacity=cart.subtype==20?25:cart.subtype==18?(link.traderFaction==77?25:50):body?400:25;
        const int prior=balances.count(part)?balances.at(part):0;
        if(prior<0||prior>capacity||credit>capacity-prior)return false;
        balances[part]=prior+credit;amount-=credit;requests[best].second-=credit;
        if(cart.subtype==18){auto& construction=*next.buildings->at(part).canalConstruction;
            construction.palaceClayBalance=prior+credit;construction.remainingResetFieldsZero=false;}
        if(cart.subtype==20){auto& construction=*next.buildings->at(part).canalConstruction;
            construction.palaceStoneBalance=prior+credit;construction.remainingResetFieldsZero=false;}
        if(!requests[best].second){next.palaceTimberReady->push_back(part);requests.erase(requests.begin()+best);}
    }
    cart.amount=int16_t(amount);if(!originalMonumentCartReturn(next,cart))return false;
    cart.counter=0; // 56F0B0 resets the return counter.
    context=std::move(next);f=cart;return true;
}
inline OriginalFigureFirstUpdate originalGoodsFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=saved.type==19?0x4cbec0:saved.type==21?0x4cd8f0:0x4d13c0;out.status=OriginalFigureUpdateStatus::GoodsRouteAndOwner;
    if(!context||!context->figures.count(saved.slot))return out;OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;
    // 4CC201/4CC57B: the phase-two stone cart. Action 19 walks the leader to
    // the part; arrival writes the traced action 20, whose first call invokes
    // 56F100 with resource 20 and adds the load to the part data +0x38.
    const OriginalFigureBuildingLink* canalPart=nullptr;bool palacePart=false,genericPart=false;
    if(local.buildings&&f.type==19&&(f.action==19||f.action==20)&&f.subtype==20&&f.delivery>0){
        const auto found=local.buildings->find(size_t(f.delivery));
        const auto owner=local.buildings->find(size_t(f.owner));
        if(found!=local.buildings->end()&&found->second.type==83&&found->second.canalConstruction&&
           found->second.canalConstruction->phase==2&&owner!=local.buildings->end()&&
           owner->second.type==54)canalPart=&found->second;
    }
    if(local.buildings&&f.type==19&&(f.action==19||f.action==20)&&(f.subtype==10||f.subtype==18||f.subtype==20)&&f.delivery>0){
        const auto part=local.buildings->find(size_t(f.delivery)),owner=local.buildings->find(size_t(f.owner));
        palacePart=part!=local.buildings->end()&&part->second.type==82&&owner!=local.buildings->end()&&
            owner->second.type==54&&local.palaceTimberRequests&&local.palaceTimberBalances;
    }
    if(local.buildings&&f.type==19&&(f.action==19||f.action==20)&&f.delivery>0&&
        (f.subtype==10||f.subtype==16||f.subtype==18||f.subtype==20)){
        const auto part=local.buildings->find(size_t(f.delivery)),owner=local.buildings->find(size_t(f.owner));
        genericPart=part!=local.buildings->end()&&originalGenericMonumentConstructionType(part->second.type)&&
            owner!=local.buildings->end()&&owner->second.type==54;
    }
    if(canalPart||palacePart||genericPart){
        out.status=OriginalFigureUpdateStatus::GoodsRouteAndOwner;
        if(f.action==19){
            const auto speed=context->modelSpeeds.find(f.type);
            if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
            const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
            if(f.direction==8){f.action=20;f.counter=0;}
            else if(f.direction==9){ //4CC23C: retry only when the current movement cell has bit8.
                if(!local.services||f.route<0||f.route>=1000||f.cell>=local.movementMasks.size()||
                   local.movementMasks[f.cell]==0xffff)return out;
                if(f.route>0&&local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;
                f.route=0;if(!(local.movementMasks[f.cell]&8))f.action=6;f.counter=0;
            }else if(f.direction==10){ //5688F0 sets the root failure bit before retirement.
                out.status=OriginalFigureUpdateStatus::GoodsArrival;return out;
            }else if(f.direction<8&&!genericPart){ //5688F0(resource20,0) clears the root's failure bit.
                const auto part=local.buildings->find(size_t(f.delivery));
                if(part==local.buildings->end()||part->second.traderFaction<0||part->second.traderFaction>=f.delivery)return out;
                const size_t root=size_t(f.delivery-part->second.traderFaction);
                auto main=local.buildings->find(root);
                if(main==local.buildings->end()||main->second.type!=(palacePart?82:83)||!main->second.canalConstruction||
                   !main->second.canalConstruction->resourceFlags)return out;
                const uint32_t resourceFlag=palacePart?(f.subtype==20?8u:f.subtype==18?4u:1u):8u;
                *main->second.canalConstruction->resourceFlags&=~resourceFlag;
            }else if(f.direction>=8)return out;
        }else{
            out.status=OriginalFigureUpdateStatus::GoodsArrival;
            if(genericPart?!originalGenericMonumentCartUnload(local,f):palacePart?!originalPalaceCartUnload(local,f):!originalCanalCartUnload(local,f))return out;
        }
        // 4CB910's common tail: the handler leaves image and visibility to the
        // saved selector; only this narrow action branch is new.
        f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
        OriginalFigureImageSelection cargo;
        if(f.type!=21){cargo=figureSecondaryImage(originalFigureImageInputs(f),archives,context->view);
            if(cargo.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}}
        const bool special=originalFigureSpecialGoods(f);
        if(f.direction>=8||(special&&f.stationary))f.frame=0;
        const uint32_t code=special?0x4ca6:(f.state85==0||f.state85==100||f.state85==101)?0x4e60:f.cartStyle?0x4e61:0x4e62;
        auto draw=f;if(special&&f.stationary)draw.direction=draw.previousDirection;
        if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.image=draw.image;
        if(cargo.image){int direction=f.direction;if(direction>=8||(special&&f.stationary))direction=f.previousDirection;
            direction-=int(context->view);if(direction<0)direction+=8;
            f.secondaryImage=cargo.image-cargo.direction+unsigned(direction);f.extraX=f.extraY=0;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    const bool initializedCarrier=f.type==19&&(f.action==17||f.action==21);
    const bool quarryCarrier=initializedCarrier&&f.action==17&&f.subtype==20&&f.leaderLink>0&&
        local.figures.count(size_t(f.leaderLink))&&local.figures.at(size_t(f.leaderLink)).alive==1&&
        local.figures.at(size_t(f.leaderLink)).type==42&&local.figures.at(size_t(f.leaderLink)).owner==f.owner;
    const bool jadeStation=originalStationJadeCart(f,local);
    const bool outboundStation=f.type==21&&!f.resource&&(f.subtype==14||f.subtype==20||jadeStation);
    const bool initializedOutbound=outboundStation&&f.amount>0&&
        (((f.subtype==14||jadeStation)&&f.action==14)||(f.subtype==20&&f.action==15));
    const bool initializedStation=(f.type==21&&f.action==14&&f.resource==25)||initializedOutbound;
    const bool initializedSupplier=(f.type==22&&(f.action==10||f.action==11))||initializedCarrier||initializedStation;
    if(initializedSupplier){ //4D1467..15B2->4CBC70/4CBA70.
        if(!local.buildings)return out;const auto owner=local.buildings->find(size_t(f.owner));
        if(owner==local.buildings->end()||owner->second.alive!=1||f.counter>30)return out;
        if(initializedCarrier){if(quarryCarrier){if(owner->second.type!=36||f.counter!=0)return out;}
            else if(owner->second.type==36){ // 557D0B/557D1F: exported stone uses +5D, not common+2E.
                if(f.action!=17||f.subtype!=20||f.leaderLink||f.counter!=30||
                   !owner->second.quarryCartCount||!*owner->second.quarryCartCount)return out;}
            else if(owner->second.primaryFigure!=int(f.slot)||f.counter!=30)return out;}
        else if(initializedStation){if(f.counter!=0)return out;
            if(owner->second.type==58){if(std::find(owner->second.cargoFigures.begin(),owner->second.cargoFigures.end(),int(f.slot))==owner->second.cargoFigures.end())return out;}
            else if(owner->second.type==54){if(owner->second.primaryFigure!=int(f.slot)&&owner->second.secondaryFigures[1]!=int(f.slot))return out;}
            else return out;}
        else if(owner->second.type!=54||owner->second.secondaryFigures[0]!=int(f.slot)||f.counter>1)return out;
        if(!local.services||!local.services->allocationSerial)return out;
        const bool bulk=f.action==10||f.action==17||(initializedOutbound&&f.action==15);
        const auto allocate=[&](uint8_t action,int16_t leader,uint8_t subtype)->std::optional<size_t>{
            size_t slot=0;for(unsigned attempt=0;attempt<6&&!local.freeSlots.empty();++attempt){const auto candidate=local.freeSlots.front();local.freeSlots.erase(local.freeSlots.begin());
                if(attempt==5)break;if(candidate&&candidate<2000&&!local.figures.at(candidate).alive){slot=candidate;break;}}
            if(!slot)return size_t(0);auto cart=OriginalFigure{};cart.slot=slot;cart.type=20;cart.alive=1;cart.progress=20;cart.action=action;cart.leaderLink=leader;cart.subtype=subtype;
            cart.x=cart.priorX=cart.homeX=cart.destinationX=f.x;cart.y=cart.priorY=cart.homeY=cart.destinationY=f.y;cart.cell=f.cell;
            cart.subX=originalFigureWord(20*f.x);cart.subY=originalFigureWord(20*f.y);
            if(bulk)cart.direction=f.direction; //4CBD65/4CBE77;4CBA70 leaves the non-bulk constructor default.
            cart.allocationSerial=uint16_t((*local.services->allocationSerial)++);local.allocationEvents.push_back({slot,cart.allocationSerial});cart.allocationPhase=cart.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*local.services)&3);
            //84E798+40*20=-1;4C92F6..FE skips the speech callback.
            local.figures.at(slot)=cart;
            local.primaryImageInputs.erase(slot);
            size_t tail=local.cellHeads.at(cart.cell);if(!tail)local.cellHeads.at(cart.cell)=uint16_t(slot);else{std::set<size_t> seen;
                while(local.figures.at(tail).next){if(!seen.insert(tail).second)return std::nullopt;tail=local.figures.at(tail).next;}
                local.figures.at(tail).next=uint16_t(slot);if(tail==f.slot)f.next=uint16_t(slot);}
            local.allocatedSlots.insert(slot);++local.allocationCount;local.highestLiveSlot=std::max(local.highestLiveSlot,slot);return slot;};
        if(initializedCarrier&&!quarryCarrier){f.counter=originalFigureWord(int(f.counter)+1);f.movementMode=1;
            const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
            if(*selected){f.action=local.buildings->at(*selected).type==0x35?8:local.buildings->at(*selected).type==0x36?7:9;f.stationary=0;}
            else {f.action=6;f.stationary=1;}}
        const auto first=allocate(uint8_t(bulk?6:7),int16_t(f.slot),0);if(!first)return out;
        if(!*first){if(jadeStation)return out;f.alive=2;}else {const auto second=allocate(uint8_t(bulk?8:9),int16_t(*first),f.resource);if(!second)return out;if(!*second){if(jadeStation)return out;f.alive=2;}}
        f.action=6;f.counter=30;f.frame=0; //4CBC41..64/4CBE92..AF overwrite the query action.
    }
    f.movementMode=1;f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
    if(f.type==21){if(!context->buildings)return out;const auto owner=context->buildings->find(size_t(f.owner));
        if(owner==context->buildings->end()||owner->second.alive!=1)return out;
        if(owner->second.type==0x3a){if(std::find(owner->second.cargoFigures.begin(),owner->second.cargoFigures.end(),int(f.slot))==owner->second.cargoFigures.end())return out;}
        else if(owner->second.type==0x35||owner->second.type==0x36){if(owner->second.primaryFigure!=int(f.slot)&&owner->second.secondaryFigures[1]!=int(f.slot))return out;}
        else return out;}
    //0x4CB6B0 precedes movement in these branches. Preserve its old cart style;
    //0x4CB910 adds the resulting direction only after movement.
    OriginalFigureImageSelection cargo;
    if(f.type!=21){cargo=figureSecondaryImage(originalFigureImageInputs(f),archives,context->view);
        if(cargo.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}}
    if(f.type==21&&f.action>=storageEmptyWaiting&&f.action<=storageEmptyArrival&&
       context->stationPartialReturnHypothesis==true){
        if(!local.goods||!local.buildings||!local.passability||!local.cropBase||!local.services||
           f.amount<=0||f.amount>100||f.resource||!originalStorageGetResource(local.buildings->at(size_t(f.owner)).type,f.subtype))
            return out;
        f.movementMode=3;
        if(f.action==storageEmptyWaiting){
            // Keep the load even across prolonged refusals. Only retry selection.
            f.age=0;f.frame=0;f.stationary=1;
            if(++f.counter>=12){
                f.counter=0;
                if(const auto id=originalStorageEmptyTarget(f,local)){
                    const auto& target=local.buildings->at(id);
                    f.delivery=int16_t(id);f.destinationX=target.roadX;f.destinationY=target.roadY;
                    f.action=storageEmptyOutbound;f.stationary=0;
                }
            }
        }else if(f.action==storageEmptyOutbound){
            const auto speed=context->modelSpeeds.find(f.type);
            if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
            const auto move=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!move.state){out.status=move.status;return out;}
            f=*move.state;
            if(f.direction>=8){
                if(f.route<0||f.route>=1000)return out;
                if(f.route&&local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;
                f.route=f.routeCursor=f.routeLength=0;
                f.action=f.direction==8?storageEmptyArrival:storageEmptyWaiting;
                if(f.direction!=8)f.delivery=0;
            }
        }else{
            out.status=OriginalFigureUpdateStatus::GoodsArrival;
            const auto it=local.buildings->find(size_t(f.delivery));
            if(it!=local.buildings->end()&&f.delivery!=f.owner&&it->second.roadX==f.x&&it->second.roadY==f.y){
                const auto offer=std::min(unsigned(f.amount),originalStorageEmptyRoom(it->second,*local.goods,f.subtype));
                if(offer){
                    const auto accepted=originalFigureWarehouseDeliver(it->second,f.subtype,offer,*local.goods);
                    if(!accepted||*accepted!=offer)return out;
                    f.amount=int16_t(f.amount-int(offer));
                }
            }
            f.counter=0;f.delivery=0;
            if(f.amount)f.action=storageEmptyWaiting;
            else {f.action=9;f.subtype=0;f.destinationX=f.homeX;f.destinationY=f.homeY;}
        }
    }else if(initializedSupplier){f.frame=0;}
    else if(f.type==22&&f.action==6){ //4D1467..1571 supplier cart initial wait3 and506CD0 industry query.
        if(!local.buildings)return out;const auto owner=local.buildings->find(size_t(f.owner));
        if(owner==local.buildings->end()||owner->second.alive!=1||owner->second.type!=54||owner->second.secondaryFigures[0]!=int(f.slot))return out;
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>2){const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
            if(*selected){if(local.buildings->at(*selected).type!=43&&local.buildings->at(*selected).type!=44&&local.buildings->at(*selected).type!=47&&local.buildings->at(*selected).type!=125&&local.buildings->at(*selected).type!=219&&local.buildings->at(*selected).type!=226&&!originalDynastyWorkshopInput(local.buildings->at(*selected).type))return out;f.action=7;f.stationary=0;}
            else{f.action=9;f.delivery=f.owner;f.destinationX=f.homeX;f.destinationY=f.homeY;f.stationary=f.x==f.homeX&&f.y==f.homeY;}
            f.counter=0;}
    }else if(f.type==22&&f.action==8){ //4D1615..1704: wait5, virtual154 delivery, then debit the reservation.
        out.status=OriginalFigureUpdateStatus::GoodsArrival;if(!local.buildings)return out;
        const auto destination=local.buildings->find(size_t(f.delivery));
        if(destination==local.buildings->end()||(destination->second.type!=43&&destination->second.type!=44&&destination->second.type!=47&&destination->second.type!=125&&destination->second.type!=219&&destination->second.type!=226&&!originalDynastyWorkshopInput(destination->second.type)))return out;
        f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
        if(f.counter>4){auto& b=destination->second;
            auto& stock=originalFigureIndustryStock(b,f.subtype);
            const int capacity=int(originalFigureIndustryCapacity(b.type));
            if(!originalFigureIndustryTakes(b,f.subtype)||f.amount<0||stock<0||stock>capacity)return out;
            const int accepted=(b.alive==1||b.alive==3)?std::min<int>(f.amount,capacity-stock):0;
            if(accepted)stock=originalFigureWord((int(stock)+accepted)/100*100);
            b.incomingFigures=originalFigureWord(int(b.incomingFigures)-1);
            f.amount=originalFigureWord(int(f.amount)-accepted);f.counter=0;
            if(!f.amount){f.action=9;f.destinationX=f.homeX;f.destinationY=f.homeY;}
            else {f.action=6;f.watchCoverage=3;}} //4D16FC writes Figure+70.
    }else if(outboundStation&&f.action==6&&f.amount>0){
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>2){f.counter=0;f.action=13;f.frame=0;} // 4CDA99: loaded cargo bypasses the pickup search.
    }else if(outboundStation&&f.action==13&&f.amount>0){
        f.movementMode=3;const auto recipient=originalFigureGoodsSupplier(f,local);
        if(!recipient)return out;
        f.counter=0;
        if(*recipient){f.action=7;}
        else {if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route&&local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;
            f.route=f.routeCursor=f.routeLength=0;
            if(jadeStation){f.action=6;f.watchCoverage=1;} // Wait loaded; the station may have refilled.
            else {f.action=10;f.destinationX=f.homeX;f.destinationY=f.homeY;}}
    }else if(f.type==21&&f.action==6&&local.buildings&&(local.buildings->at(size_t(f.owner)).type==53||local.buildings->at(size_t(f.owner)).type==54)){
        if(!local.goods||!local.passability||!local.cropBase)return out;
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>2){f.counter=0;
            const auto& owner=local.buildings->at(size_t(f.owner));
            // HYPOTHESIS(get-cart-room): retry a loaded Get at its owner.
            // A fresh source search would drop retained cargo on removal.
            if(f.amount>0&&f.x==f.homeX&&f.y==f.homeY&&context->stationPartialReturnHypothesis==true&&
               (owner.type==53||(owner.type==54&&f.resource==f.subtype&&(f.resource==19||f.resource==25)))){
                f.action=10;f.destinationX=f.homeX;f.destinationY=f.homeY;
            }else{
                const auto selected=originalWarehouseGetSource(*local.buildings,*local.goods,*local.passability,*local.cropBase,size_t(f.owner),true,owner.secondaryFigures[1]==int(f.slot)?1:0,local.foodStockpiles);
                if(!selected)return out;
                if(!selected->first)f.alive=2;
                else {const auto& destination=local.buildings->at(selected->second);f.resource=uint8_t(selected->first);f.amount=0;
                    f.delivery=int16_t(selected->second);f.action=11;f.destinationX=destination.roadX;f.destinationY=destination.roadY;f.movementMode=3;}}}
    }else if(f.type==21&&f.action==6&&(f.resource==19||f.resource==24||f.resource==25)){ //4CDA86..B23, station import search.
        if(!local.buildings||!local.goods||!local.passability||!local.cropBase)return out;
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>2){f.counter=0;
            const auto source=originalFigureStationImportSource(*local.buildings,*local.goods,*local.passability,
                local.roadNetworks,*local.cropBase,size_t(f.owner),f.resource);if(!source)return out;
            if(!*source)f.alive=2;
            else {const auto& destination=local.buildings->at(*source);f.delivery=int16_t(*source);f.action=11;
                f.destinationX=destination.roadX;f.destinationY=destination.roadY;f.movementMode=3;}}
    }else if(f.type==19&&f.action==18){ // 4CC2BD -> 4E7520, fourteen substeps behind its quarryman.
        out.status=OriginalFigureUpdateStatus::CartLeaderMovement;
        if(f.leaderLink<=0||!local.figures.count(size_t(f.leaderLink)))return out;
        const auto lead=local.figures.at(size_t(f.leaderLink));
        const bool recycled=!lead.alive&&!lead.type&&!lead.action&&
            std::count(local.freeSlots.begin(),local.freeSlots.end(),size_t(f.leaderLink))==1;
        if((!recycled&&(lead.alive!=1||lead.type!=42||lead.owner!=f.owner))||!local.buildings||!local.buildings->count(size_t(f.owner))||
           local.buildings->at(size_t(f.owner)).type!=36)return out;
        if(!recycled&&lead.action!=4&&lead.action!=9)return out; // Other quarryman lifecycle states remain unbound.
        {
            const bool home=f.x==f.homeX&&f.y==f.homeY;bool copyFrame=true;if(home)f.hidden=1;
            if(f.progress==20&&home&&(lead.progress<14||lead.progress==20))copyFrame=false;
            else {int progress=int(lead.progress)-14;if(progress<0)progress+=20;f.progress=uint8_t(progress);}
            if((f.progress==10||f.progress==11)&&(f.x!=lead.x||f.y!=lead.y)){
                const auto crossed=originalCartCrossToLeader(f,lead,local,terrainFlags);
                if(crossed!=OriginalFigureUpdateStatus::Computed){out.status=crossed;return out;}}
            if(f.progress<2){f.previousDirection=f.direction;
                f.direction=lead.direction<8?lead.direction:lead.previousDirection<8?lead.previousDirection:f.direction;}
            if(!originalCartFollowHeight(f,terrainFlags,local)){out.status=OriginalFigureUpdateStatus::MovementHeight;return out;}
            if(copyFrame)f.frame=lead.frame;
        }
        if(recycled||lead.action==4)f.alive=2; // 4CC303..315, after 4E7520.
    }else if(f.type==19&&f.action==6){if(!context->buildings)return out;const auto owner=context->buildings->find(size_t(f.owner));
        if(owner==context->buildings->end())return out;
        // 4CBFA0..BFBB tests the actual movement word only without a linked
        // leader, then marks the cart for removal if that test or owner+4
        // fails. The following counter and image writes still occur.
        bool remove=owner->second.alive!=1;
        if(!f.leaderLink&&!remove){
            if(context->movementMasks.size()==51984&&f.cell<context->movementMasks.size()){
                const auto mask=context->movementMasks[f.cell];if(mask==0xffff)return out;
                remove=(mask&0x8c)==0;
            }else if(!(terrainFlags&0x40)||(terrainFlags&(0x100|0x800|0x80000|0x10004)))return out;
        }
        // A retiring cart reaching the search threshold still calls 4E2960;
        // its owner-dependent side effects are not bound by this wait case.
        if(remove&&f.counter>=30)return out;
        if(remove)f.alive=2;
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>30){out.status=OriginalFigureUpdateStatus::GoodsSearch;
            //4CBFFC: unavailable output retains its old route;otherwise
            //4E8A30 releases only a reciprocal owner before the next query.
            if(!local.goods||owner->second.outputResource>=36)return out;
            if(!local.goods->unavailable[owner->second.outputResource]&&f.route>0){
                if(!local.services||f.route>=1000)return out;
                if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
            const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
            if(*selected){f.action=local.buildings->at(*selected).type==0x35?8:local.buildings->at(*selected).type==0x36?7:9;f.stationary=0;}
            else f.stationary=1;f.counter=0;}
    }else if(f.type==19&&(f.action==10||f.action==11)){
        f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
        if(f.counter>=(f.action==10?11:6)){out.status=OriginalFigureUpdateStatus::GoodsArrival;
            if(!local.buildings||!local.goods)return out;
            auto destination=local.buildings->find(size_t(f.delivery));if(destination==local.buildings->end())return out;
            // Station 7BE7A4 admits 4CC361's +C8(-7) through 5DDC10 and shares
            // Warehouse +154=5D4E80; its +284=5DEEC0 credits the trade pools.
            // 4E2A20's +C8(-8) is false for both, so neither writes +AC/+AE.
            if(f.action==11?destination->second.type!=0x35:(destination->second.type!=0x36&&destination->second.type!=0x3a))return out;
            const auto delivered=originalFigureWarehouseDeliver(destination->second,f.subtype,unsigned(uint16_t(f.amount)),*local.goods);if(!delivered)return out;
            if(f.action==11){ //4E2A99..AE0:Mill reservation counters subtract the original cargo,without clamping.
                destination->second.incomingFigures=originalFigureWord(int(destination->second.incomingFigures)-1);
                destination->second.incomingAmount=originalFigureWord(int(destination->second.incomingAmount)-f.amount);}
            //4E2A20:Warehouse+C8(-8)=false,+D8=false,so no incoming
            //counter write.4E2B17 subtracts only the accepted amount and
            //searches with the remaining cargo;failure enters6,not home13.
            if(*delivered==unsigned(uint16_t(f.amount))){
                f.action=13;f.counter=0;f.destinationX=f.homeX;f.destinationY=f.homeY;f.amount=0;
            }else {
                f.amount=originalFigureWord(int(f.amount)-int(*delivered));
                const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
                f.action=*selected?(local.buildings->at(*selected).type==0x35?8:local.buildings->at(*selected).type==0x36?7:9):6;
                f.counter=0;f.stationary=!*selected;
            }
        }
    }else if(f.type==19&&f.action==12){ //4CC493..515:industrial delivery waits through counter5;zero cargo removes before image write.
        if(!f.amount){f.alive=2;originalFigurePublishWrites(out,f,*context,local);return out;}
        out.status=OriginalFigureUpdateStatus::GoodsArrival;if(!local.buildings)return out;
        auto destination=local.buildings->find(size_t(f.delivery));if(destination==local.buildings->end()||(destination->second.type!=0x2b&&destination->second.type!=0x2c&&destination->second.type!=0x2f&&destination->second.type!=125&&destination->second.type!=219&&destination->second.type!=226&&!originalDynastyWorkshopInput(destination->second.type)))return out;
        auto& b=destination->second;f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
        if(f.counter>5){ //5F2140 main resource18/capacity400;508190 rounds stock after accepted addition.
            auto& stock=originalFigureIndustryStock(b,f.subtype);
            const int capacity=int(originalFigureIndustryCapacity(b.type));
            if(!originalFigureIndustryTakes(b,f.subtype)||f.amount<0||stock<0||stock>capacity)return out;
            const int accepted=(b.alive==1||b.alive==3)?std::min<int>(f.amount,capacity-stock):0;
            if(accepted)stock=originalFigureWord((int(stock)+accepted)/100*100);
            b.incomingFigures=originalFigureWord(std::max<int>(1,b.incomingFigures)-1); //4E2AB7..AE0.
            f.amount=originalFigureWord(int(f.amount)-accepted);
            if(!f.amount){f.action=13;f.counter=0;f.destinationX=f.homeX;f.destinationY=f.homeY;}
            else {const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
                f.action=*selected?(local.buildings->at(*selected).type==0x35?8:local.buildings->at(*selected).type==0x36?7:9):6;
                f.counter=0;f.stationary=!*selected;}
        }
    }else if(f.type==21&&f.action==8&&context->stationPartialReturnHypothesis==true){
        // 4CDD02 waits five calls, then 4E34E0 handles the alternate
        // delivery to the selected recipient.
        out.status=OriginalFigureUpdateStatus::GoodsArrival;
        if(!local.buildings||!local.goods||f.delivery<=0)return out;
        auto destination=local.buildings->find(size_t(f.delivery));
        if(destination==local.buildings->end())return out;
        auto& target=destination->second;
        const bool maker=outboundStation&&target.type==44&&f.subtype==14;
        // HYPOTHESIS(station-food-to-mill): a saved Xia IV station
        // cart carries 300 rice to a mill. Use its food-only +154
        // callback after the same wait as a warehouse delivery.
        const bool mill=!f.resource&&target.type==53&&originalStorageGetResource(target.type,f.subtype)&&
            local.buildings->at(size_t(f.owner)).type==58;
        // HYPOTHESIS(alternate-depot-cart-delivery): the alternate supplier
        // search also selects trade depots. Use their existing +154 storage
        // callback, including its separate trade pool, at the same wait
        // boundary. Compare the first original export cart rerouted between depots.
        if(target.type!=0x36&&!originalBuildingTradingDepot(target.type)&&!maker&&!mill)return out;
        f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
        if(f.counter>4){
            if(jadeStation&&(local.goods->unavailable[17]||!originalStationWarehouseReady(target,*local.goods,
                local.buildings->at(size_t(f.owner)).category,17,f.amount))){
                // Keep the entire load on board. The normal search below
                // will either find a new warehouse or wait with the cargo.
            }else if(maker){
                if(target.alive!=1||f.amount<=0||f.amount%100||target.industryInput<0||
                   target.industryInput>400||target.industryInput%100)return out;
                // 5F2140 accepts only the free space. 4E34E0 releases one
                // reservation before searching again with any remaining load.
                const int accepted=std::min<int>(f.amount,400-target.industryInput);
                target.industryInput=originalFigureWord(target.industryInput+accepted);
                if(target.incomingFigures>0)--target.incomingFigures;
                f.amount=originalFigureWord(f.amount-accepted);
            }else{
                const auto accepted=originalFigureWarehouseDeliver(target,f.subtype,unsigned(uint16_t(f.amount)),*local.goods);
                if(!accepted)return out;
                // 4E36B2 subtracts the virtual result. 5D5065 can return
                // zero after filling the last compatible bay.
                f.amount=originalFigureWord(int(f.amount)-int(*accepted));
            }
            f.counter=0;
            if(f.amount==0){
                f.action=9;f.destinationX=f.homeX;f.destinationY=f.homeY;
            }else{
                const auto selected=originalFigureGoodsSupplier(f,local);
                if(!selected)return out;
                if(*selected)f.action=7;
                else {f.action=6;f.watchCoverage=1;}
            }
        }
    }else if(f.type==21&&f.action==12){
        out.status=OriginalFigureUpdateStatus::GoodsArrival;
        if(!local.buildings)return out;auto destination=local.buildings->find(size_t(f.delivery));
        if(destination==local.buildings->end())return out;
        if(destination->second.type!=53&&destination->second.type!=54&&!originalBuildingTradingDepot(destination->second.type))return out;
        f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
        if(f.counter>4){if(!local.goods)return out;
            const auto& home=local.buildings->at(size_t(f.owner));
            unsigned requested=400;
            if(context->stationPartialReturnHypothesis==true&&originalStorageGetResource(home.type,f.resource)){
                if(f.amount||f.delivery==f.owner)return out;
                const auto room=originalStorageGetRoom(home,*local.goods,f.resource,true);if(!room)return out;
                // HYPOTHESIS(mill-hold-at-pickup): a hold placed in transit
                // uses the normal no-load retry. Do not intercept loaded returns.
                requested=originalMillGetWarehouseHeld(home,destination->second,*local.goods,f.resource,local.foodStockpiles)?
                    0:std::min(requested,*room);
            }
            const auto remaining=originalFigureStorageWithdraw(destination->second,f.resource,requested,true,*local.goods);if(!remaining)return out;
            f.amount=originalFigureWord(int(requested-*remaining));
            if(!f.amount){f.subtype=0;f.action=6;}
            else {f.subtype=f.resource;f.action=10;f.counter=0;f.destinationX=f.homeX;f.destinationY=f.homeY;}
            if(f.route>0){if(f.route>=1000||!local.services)return out;
                if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
    }else if((f.type==19&&(f.action==7||f.action==8||f.action==9||f.action==13))||(f.type==21&&(f.action==11||f.action==10||((f.action==7||f.action==9)&&context->stationPartialReturnHypothesis==true)))||(f.type==22&&(f.action==7||f.action==9))){
        if(f.type==21&&(f.action==10||f.action==11))f.movementMode=3;
        if(f.type==19&&f.action!=13){if(!context->buildings)return out;
            const auto dest=context->buildings->find(size_t(f.delivery));
            // 4CC12C calls +78; station 7BE7A4+78 is the Warehouse's 4289F0.
            if(dest==context->buildings->end()||(dest->second.type!=0x35&&dest->second.type!=0x36&&dest->second.type!=0x3a&&dest->second.type!=0x2b&&dest->second.type!=0x2f&&dest->second.type!=125&&dest->second.type!=219&&dest->second.type!=226&&!originalDynastyWorkshopInput(dest->second.type))||!dest->second.destinationEnabled)return out;
            f.hidden=0;}
        const auto speed=context->modelSpeeds.find(f.type);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.type==21&&f.action==9&&f.direction==8)f.alive=2; //4CDDAB: return after alternate delivery.
        else if(f.type==21&&f.action==9&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.type==21&&f.action==9&&f.direction==10)f.alive=2;
        else if(f.type==21&&f.action==7&&f.direction==8)f.action=8; //4CDCED; alternate delivery waits on a later call.
        else if(f.type==21&&f.action==7&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.type==21&&f.action==7&&f.direction==10){
            if(jadeStation){f.action=6;f.delivery=0;f.counter=0;f.watchCoverage=1;}
            else f.alive=2;
        }
        else if(f.type==21&&f.action==11&&f.direction==8)f.action=12; //4CDDF4: withdrawal is a later action12 call.
        else if(f.type==21&&f.action==10&&f.direction==8){ //4CDF22->4E34E0 accepted owner return.
            out.status=OriginalFigureUpdateStatus::GoodsArrival;if(!local.goods||!local.buildings)return out;
            auto& b=local.buildings->at(size_t(f.owner));
            const bool boundedGet=context->stationPartialReturnHypothesis==true&&f.resource==f.subtype&&
                originalStorageGetResource(b.type,f.resource);
            unsigned offered=unsigned(uint16_t(f.amount));
            if(boundedGet){
                if(f.amount<=0||f.x!=f.homeX||f.y!=f.homeY)return out;
                const auto room=originalStorageGetRoom(b,*local.goods,f.resource,false);if(!room)return out;
                offered=std::min(offered,*room);
            }
            const auto accepted=originalFigureWarehouseDeliver(b,f.subtype,offered,*local.goods);
            if(!accepted)return out;
            if(boundedGet&&*accepted!=unsigned(f.amount)){
                // Explicit no-recipient wait at home, with the balance still
                // on the cart. Retry only after the ordinary action-6 delay.
                f.amount=originalFigureWord(int(f.amount)-int(*accepted));f.delivery=0;
                f.action=6;f.watchCoverage=1;f.frame=0;f.counter=0;
            }else if(*accepted!=unsigned(uint16_t(f.amount))){
                // HYPOTHESIS(station-partial-return-search): 4E3778 calls
                // 4E2960 after debiting the accepted prefix. Reuse the bound
                // supplier search only when its resource identity is known;
                // strict callers and unbound alternate searches still refuse.
                if(context->stationPartialReturnHypothesis!=true||f.resource!=f.subtype)return out;
                f.amount=originalFigureWord(int(f.amount)-int(*accepted));
                const auto selected=originalFigureGoodsSupplier(f,local);if(!selected)return out;
                if(*selected)f.action=7;else {f.action=6;f.watchCoverage=1;f.frame=0;}
                f.counter=0;
            }else {
                //4E34E0 leaves amount intact on remove-on-full;cleanup restores the slot.
                f.alive=2;f.counter=0;
            }
        }
        else if(f.type==19&&(f.action==7||f.action==8||f.action==9)&&f.direction==8){out.status=OriginalFigureUpdateStatus::GoodsArrival;
            const auto destination=local.buildings->find(size_t(f.delivery));if(destination==local.buildings->end())return out;
            // DATA1024 4CC16E..4CC17D jumps to 4CC14A on arrival at a
            // retired or newly allocated slot. 4E8A30 drops the reciprocal
            // route. The load and counter survive for a fresh search, with
            // no delivery or reservation writes to a replacement building.
            if(destination->second.alive!=1){
                if(f.route>0){
                    if(!local.services||size_t(f.route)>=local.services->routeOwners.size())return out;
                    auto& owner=local.services->routeOwners[f.route];
                    if(owner==int(f.slot))owner=0;
                    f.route=0;
                }
                f.delivery=0;f.action=6;
            }
            //4CC17F->418D60: Mill35 enters11;5D36E0:Warehouse36 enters10.
            //5D36E0 also returns true for station 58.
            // No withdrawal or accounting happens on this arrival call.
            else if(destination->second.type==0x35)f.action=11;
            else if(destination->second.type==0x36||destination->second.type==0x3a)f.action=10;
            else if((destination->second.type==0x2b||destination->second.type==0x2f||destination->second.type==125||destination->second.type==219||destination->second.type==226||originalDynastyWorkshopInput(destination->second.type)))f.action=12;else return out;}
        else if(f.type==19&&f.action==13&&f.direction==8)f.action=12; //4CC5D6.
        else if(f.type==19&&f.action==13&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.type==19&&f.action==13&&f.direction==10)f.alive=2; //4CC609.
        else if(f.type==22&&f.action==7&&f.direction==8)f.action=8; //4D15DF..15E3; delivery waits for a later call.
        else if(f.type==22&&f.action==9&&f.direction==8){ //4D1740:deliver remaining cargo to owner,then remove on full acceptance.
            if(!local.buildings||!local.goods)return out;auto owner=local.buildings->find(size_t(f.owner));
            if(owner==local.buildings->end())return out;
            if(f.amount){const auto delivered=originalFigureWarehouseDeliver(owner->second,f.subtype,unsigned(uint16_t(f.amount)),*local.goods);
                if(!delivered)return out;
                if(*delivered!=unsigned(uint16_t(f.amount))){f.amount=originalFigureWord(int(f.amount)-int(*delivered));f.action=6;f.watchCoverage=3;f.counter=0;} //4D1782 writes Figure+70.
                else {f.amount=0;f.alive=2;}}
            else f.alive=2;}
        else if(f.type==22&&f.action==9&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.type==22&&f.action==9&&f.direction==10)f.alive=2;
        else if(f.direction>=8){out.status=OriginalFigureUpdateStatus::GoodsArrival;return out;}
    }else if((f.type==19||f.type==21||f.type==22)&&f.action==4){ // 4CBF6C, 4CDA78 and 4D1454 call 4E6470 before 4CB910.
        originalFigureCorpseCountdown(f);
        // 4CBA18 clears+194;the death group is special4CA7 else4E64 and
        // 4CB9D7/5CFDB0 index it by the counter alone,clamped to count-1.
        // Direction,view and the saved+5 frame do not enter this word.
        f.extraX=f.extraY=0;
        const bool special=originalFigureSpecialGoods(f);
        if(f.direction>=8||(special&&f.stationary))f.frame=0;
        const uint32_t code=special?0x4ca7:0x4e64;
        const auto group=originalFigureImageGroup(code,archives);
        const auto archive=archives.find(code>>9);
        if(!group||archive==archives.end()||!archive->second||!group->second->animationSpriteCount)
            {out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        const unsigned frame=unsigned(std::min<int>(f.counter,int(group->second->animationSpriteCount)-1));
        const uint64_t image=uint64_t(group->first)+frame;
        if(image>>14!=group->first>>14||(image&0x3fff)>=archive->second->sprites.size())
            {out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=uint32_t(image);
        originalFigurePublishWrites(out,f,*context,local);return out;
    }else return out;
    if(f.type==21){cargo=figureSecondaryImage(originalFigureImageInputs(f),archives,context->view);
        if(cargo.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}}
    const bool special=originalFigureSpecialGoods(f);
    if(f.direction>=8||(special&&f.stationary))f.frame=0;
    const uint32_t code=special?0x4ca6:(f.state85==0||f.state85==100||f.state85==101)?0x4e60:f.cartStyle?0x4e61:0x4e62;
    auto draw=f;if(special&&f.stationary)draw.direction=draw.previousDirection;
    if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.image=draw.image;
    if(cargo.image){int direction=f.direction;if(direction>=8||(special&&f.stationary))direction=f.previousDirection;
        direction-=int(context->view);if(direction<0)direction+=8;
        f.secondaryImage=cargo.image-cargo.direction+unsigned(direction);f.extraX=f.extraY=0;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// HYPOTHESIS(canal-selected-retired-link): 56DCC5 removes the selected
// +50 entry. A cleared recycled worker stored on that entry cannot remain a
// pending association after removal; live +60 associations stay independent.
inline bool originalCanalRemoveSelectedJob(OriginalFigureUpdateContext& c,size_t part,size_t dispatchedJob){
    if(!c.canalWaitingParts || !c.canalAssignedJobs)return false;
    const auto queued=std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),part);
    if(queued==c.canalWaitingParts->end())return false;
    const auto link=c.canalAssignedJobs->find(part);
    if(link!=c.canalAssignedJobs->end() && part!=dispatchedJob){
        const auto worker=c.figures.find(link->second);
        if(worker==c.figures.end())return false;
        const auto& f=worker->second;
        if(f.alive==0 && f.type==0 && f.subtype==0 && f.action==0 && f.owner==0 && f.delivery==0 && f.route==0 &&
           std::count(c.freeSlots.begin(),c.freeSlots.end(),link->second)==1)c.canalAssignedJobs->erase(link);
        else if(f.alive!=1 || f.type!=10 || f.subtype!=102)return false;
    }
    c.canalWaitingParts->erase(queued);return true;
}
struct OriginalCanalArrivalSelection {size_t assignedJob=0,part=0;int16_t x=0,y=0;};
// 56D8A0 -> 56DB50 scans the ordered phase-zero worker jobs. The caller
// removes the selected part from that queue but retains the dispatch job's
// worker link. HYPOTHESIS(canal-two-worker-arrival): a second laborer may be approaching or already working on
// a part removed from the queue. The original strict-distance comparison
// keeps the first queued entry on ties.
inline std::optional<OriginalCanalArrivalSelection> originalCanalArrivalSelection(
    const OriginalFigure& worker,const OriginalFigureUpdateContext& c){
    if(c.canalTravelJobs && c.canalActiveJobs){
        if(worker.type!=10||worker.subtype!=102||worker.action!=12||worker.alive!=1||!c.buildings||
           !c.canalWaitingParts||c.canalWaitingParts->empty())return {};
        const auto travel=c.canalTravelJobs->find(worker.slot);
        if(travel==c.canalTravelJobs->end()||worker.delivery<=0||travel->second!=size_t(worker.delivery)||
           c.canalActiveJobs->count(worker.slot))return {};
        std::optional<OriginalCanalArrivalSelection> best;int64_t distanceBest=INT64_MAX;std::set<size_t> seen;
        for(size_t slot:*c.canalWaitingParts){
            if(!seen.insert(slot).second)return {};
            const auto part=c.buildings->find(slot);
            if(part==c.buildings->end()||part->second.type!=83||(part->second.alive!=1&&part->second.alive!=3)||
               !part->second.canalConstruction||part->second.canalConstruction->phase!=c.canalWorkPhase)return {};
            const int64_t dx=int64_t(worker.x)-part->second.x,dy=int64_t(worker.y)-part->second.y;
            const int64_t distance=dx*dx+dy*dy;
            if(distance<distanceBest){distanceBest=distance;best=OriginalCanalArrivalSelection{travel->second,slot,part->second.x,part->second.y};}
        }return best;
    }
    if(worker.type!=10 || worker.subtype!=102 || worker.action!=12 || worker.alive!=1 ||
       !c.canalWaitingParts || c.canalWaitingParts->empty() || !c.canalAssignedJobs ||
       c.canalAssignedJobs->empty() || c.canalAssignedJobs->size()>3 || !c.buildings || worker.delivery<=0)return std::nullopt;
    const auto assignment=c.canalAssignedJobs->find(size_t(worker.delivery));
    if(assignment==c.canalAssignedJobs->end() || assignment->second!=worker.slot ||
       std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),assignment->first)==c.canalWaitingParts->end())return std::nullopt;
    const auto jobPart=c.buildings->find(assignment->first);
    if(jobPart==c.buildings->end()||!jobPart->second.canalConstruction)return std::nullopt;
    const int targetPhase=jobPart->second.canalConstruction->phase;
    if(targetPhase<0||targetPhase>1)return std::nullopt;
    std::set<size_t> linkedWorkers{worker.slot};
    for(const auto& other:*c.canalAssignedJobs){
        if(other.first==assignment->first)continue;
        if(!other.second || !linkedWorkers.insert(other.second).second)return std::nullopt;
        const auto figure=c.figures.find(other.second);
        if(figure==c.figures.end())return std::nullopt;
        // HYPOTHESIS(canal-arrival-recycled-association): 56D8A0 finds the
        // current worker's manager entry, while 56DB50 scans matching jobs;
        // neither requires an unrelated retained class-2 link to stay live.
        // Admit only the fully recycled pool shape; reused slots stay refused.
        if(figure->second.alive==0 && figure->second.type==0 && figure->second.subtype==0 &&
           figure->second.action==0 && figure->second.owner==0 && figure->second.delivery==0 &&
           figure->second.route==0 && std::count(c.freeSlots.begin(),c.freeSlots.end(),other.second)==1 &&
           std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),other.first)!=c.canalWaitingParts->end())continue;
        if(figure->second.alive!=1 || figure->second.type!=10 || figure->second.subtype!=102 ||
           figure->second.delivery<=0)return std::nullopt;
        if(figure->second.action==12){
            if(size_t(figure->second.delivery)!=other.first ||
               std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),other.first)==c.canalWaitingParts->end())return std::nullopt;
        }else if(figure->second.action==13){
            // A selected part leaves +50 while its worker travels on the
            // independently owned mode-19 route to that part.
            const size_t active=size_t(figure->second.delivery);const auto part=c.buildings->find(active);
            if(figure->second.owner!=worker.owner || part==c.buildings->end() || part->second.type!=83 ||
               (part->second.alive!=1 && part->second.alive!=3) || !part->second.canalConstruction ||
               part->second.canalConstruction->phase!=targetPhase || part->second.canalPartWorker!=int32_t(0) ||
               std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),active)!=c.canalWaitingParts->end() ||
               !c.services || figure->second.route<=0 || figure->second.route>=1000 ||
               c.services->routeOwners[size_t(figure->second.route)]!=int(figure->second.slot) ||
               figure->second.destinationX!=part->second.x || figure->second.destinationY!=part->second.y)return std::nullopt;
        }else if(figure->second.action==14){
            const size_t active=size_t(figure->second.delivery);
            const auto part=c.buildings->find(active);
            if(part==c.buildings->end() || part->second.type!=83 || (part->second.alive!=1 && part->second.alive!=3) || !part->second.canalConstruction ||
               part->second.canalConstruction->phase!=targetPhase || part->second.canalPartWorker!=int32_t(other.second) ||
               std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),active)!=c.canalWaitingParts->end())return std::nullopt;
        }else if(figure->second.action==15){
            const auto root=c.canalCompletionRoots.find(figure->second.slot);
            if(figure->second.owner!=worker.owner || root==c.canalCompletionRoots.end() ||
               root->second!=size_t(figure->second.delivery) || !c.services || figure->second.route<=0 ||
               figure->second.route>=1000 || c.services->routeOwners[size_t(figure->second.route)]!=int(figure->second.slot))return std::nullopt;
        }else if(figure->second.action==16){
            // 56D8A0 finds this worker's entry; a peer returning to its
            // own camp does not occupy a phase-zero work part.
            const auto camp=c.buildings->find(size_t(figure->second.owner));
            if(figure->second.owner<=0 || figure->second.owner!=worker.owner ||
               figure->second.delivery!=figure->second.owner || camp==c.buildings->end() || camp->second.type!=233)return std::nullopt;
        }else return std::nullopt;
    }
    std::optional<OriginalCanalArrivalSelection> best;int64_t bestDistance=INT64_MAX;
    std::set<size_t> seen;
    for(size_t slot:*c.canalWaitingParts){
        if(!seen.insert(slot).second)return std::nullopt;
        const auto part=c.buildings->find(slot);
        if(part==c.buildings->end() || part->second.type!=83 ||
           (part->second.alive!=1 && part->second.alive!=3) || !part->second.canalConstruction ||
           part->second.canalConstruction->phase!=targetPhase)return std::nullopt;
        const int64_t dx=int64_t(worker.x)-part->second.x,dy=int64_t(worker.y)-part->second.y;
        const int64_t distance=dx*dx+dy*dy;
        if(distance<bestDistance){bestDistance=distance;best=OriginalCanalArrivalSelection{
            assignment->first,slot,part->second.x,part->second.y};}
    }
    return best;
}
inline void originalFigureDecrementWorkerCount(int32_t& count){
    count=count==INT32_MIN?INT32_MAX:count-1;
}
// 0x4D6809 draw tail. The action jump table at 0x4D69D8 selects 0x4D684D for
// action 4, 0x4D6891 for actions 5/10, 0x4D68DC for action 9 and 0x4D6920 for
// every other action. Type 82 maps to groups 0x4C62, 0x4C60, 0x4C5E and
// 0x4C5E; the frames are 7, counter/2, 10 and counter/2. Only 0x4D6920
// increments the separate +5 frame and it stores the image again with the
// incremented frame (0x4D6988..0x4D6999), so the visible image is the new
// frame. 0x5CFDF0 clamps the direction and uses the group's +20 stride.
inline bool originalStoneMasonWriteImage(OriginalFigure& f,uint32_t code,unsigned frame,bool advanceFrame,
    const std::map<uint32_t,const SG3Archive*>& archives,unsigned view){
    const auto group=originalFigureImageGroup(code,archives);
    if(!group||group->second->animationSpriteCount<1||group->second->animationDirections<1||
       view>6||(view&1)||f.direction>127||f.previousDirection>127)return false;
    int direction=f.direction<8?f.direction:f.previousDirection;
    direction-=int(view);if(direction<0)direction+=8;
    if(direction<0||direction>7)return false;
    const unsigned frames=group->second->animationSpriteCount;
    if(advanceFrame){f.frame=uint8_t(f.frame+1);if(f.frame>=frames)f.frame=0;frame=f.frame;}
    if(frame>=frames)frame=frames-1;
    const unsigned directions=unsigned(group->second->animationDirections);
    direction=std::min(direction,int(directions)-1);
    const uint64_t image=uint64_t(group->first)+uint64_t(frame)*directions+unsigned(direction);
    const auto archive=archives.find(code>>9);
    if(image>>14!=group->first>>14||archive==archives.end()||!archive->second||
       (image&0x3fff)>=archive->second->sprites.size())return false;
    f.image=uint32_t(image);return true;
}
// 4D623B selects the image from the action left by the movement and arrival callbacks.
inline bool originalPalaceLaborerWriteImage(OriginalFigure& f,uint32_t walkingCode,
    const std::map<uint32_t,const SG3Archive*>& archives,unsigned view){
    if(f.action==4)return originalStoneMasonWriteImage(f,0x4c5d,7,false,archives,view);
    const auto group=originalFigureImageGroup(walkingCode,archives);
    if(!group||group->second->animationSpriteCount<=0)return false;
    ++f.frame;if(f.frame>=group->second->animationSpriteCount)f.frame=0;
    return originalFigureWriteWalkingImage(f,walkingCode,archives,view);
}
// 4D6060 action 7 walks a requirement-100 laborer toward the project road.
// 564AC0 selects the nearest waiting phase-one part and records it in +70.
// 4D5E50 sets the part's resource-100 balance and claim on arrival.
// 4D5F60/570670 advances work until the completion and reselection boundary.
inline OriginalFigureFirstUpdate originalPalaceLaborerFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6060;out.status=saved.action==9?OriginalFigureUpdateStatus::PalaceLaborerWork:
        saved.action==10?OriginalFigureUpdateStatus::PalaceLaborerReturn:OriginalFigureUpdateStatus::PalaceLaborerArrival;
    if(saved.type!=10||saved.subtype!=100||(saved.action!=7&&saved.action!=8&&saved.action!=9&&saved.action!=10&&saved.action!=11)||!context||!context->buildings||
       !context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    const auto speed=context->modelSpeeds.find(10);const auto model=context->models.find(10);
    if(owner==context->buildings->end()||owner->second.type!=233||owner->second.alive!=1)return out;
    if(speed==context->modelSpeeds.end()||model==context->models.end()||model->second[15]==INT32_MIN){
        out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.freeMovement=0;f.drawClass=f.action==8||f.action==9||f.action==10;f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    if(f.action==9){
        if(!local.canalActiveJobs||!local.canalActiveJobs->count(f.slot)||
           local.canalActiveJobs->at(f.slot)!=size_t(f.delivery)||!local.canalWorkDuration)return out;
        auto part=local.buildings->find(size_t(f.delivery));
        if(part==local.buildings->end()||part->second.type!=82||!part->second.canalConstruction||
           !part->second.canalPartWorker||*part->second.canalPartWorker!=int32_t(f.slot))return out;
        auto& work=*part->second.canalConstruction;const int duration=*local.canalWorkDuration;
        if(work.phase!=local.palaceLaborFirstPhase||!work.palaceLaborBalance||*work.palaceLaborBalance<0||*work.palaceLaborBalance>100||
           duration<=0||work.animationTick<0||work.animationTick>=duration||work.workTicks<0||work.workTicks>=duration)return out;
        f.hidden=1;if(++work.animationTick==duration)work.animationTick=0;
        if(2*int64_t(*work.palaceLaborBalance)<100){f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>30)f.counter=0;}
        else if(++work.workTicks==duration){
            const auto road=local.canalJobRoads.find(f.slot);const auto root=local.canalCompletionRoots.find(f.slot);
            if(road==local.canalJobRoads.end()||root==local.canalCompletionRoots.end()||
               !root->second||root->second>INT16_MAX||!local.services)return out;
            // 5707D2 resets the completed work; 573A07/573BD1 write the phase image delay.
            ++work.phase;work.animationTick=work.workTicks=0;work.palaceLaborBalance=0;
            if(work.materialBalance)work.materialBalance=0;work.remainingResetFieldsZero=true;
            work.palaceRedrawDelay=work.phase==5?50:30;part->second.canalPartWorker=0;
            local.canalActiveJobs->erase(f.slot);++f.palaceCompletedJobs;
            if(f.route>0&&f.route<1000&&local.services->routeOwners[f.route]==int(f.slot))
                local.services->routeOwners[f.route]=0;
            f.delivery=int16_t(root->second);f.destinationX=road->second.first;f.destinationY=road->second.second;
            f.route=f.routeCursor=f.routeLength=0;f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
            f.movementMode=19;f.hidden=0;f.action=10;
            const auto direction=f.direction;if(!originalFigureGenerateRoute(f,local))return out;f.direction=direction;
        }
    }else{
    const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
    if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
    if(f.x==f.destinationX&&f.y==f.destinationY){
        // 4D611B dispatches before 4E47A0 can change the action on contact.
        if(saved.action==10){ // 4D5DD0 -> 564B00 -> 56E390.
            if(!local.services)return out;
            if(f.route>0&&f.route<1000&&local.services->routeOwners[f.route]==int(f.slot))
                local.services->routeOwners[f.route]=0;
            f.delivery=f.owner;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
            f.route=f.routeCursor=f.routeLength=0;f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
            f.movementMode=1;f.action=11;const auto direction=f.direction;
            if(!originalFigureGenerateRoute(f,local))return out;
            if(!f.route){f.movementMode=19;if(!originalFigureGenerateRoute(f,local))return out;}
            f.direction=direction;
        }else if(saved.action==11){ // 4D6010 clears the camp's current walker and busy count.
            auto camp=local.buildings->find(size_t(f.owner));
            if(camp==local.buildings->end()||!camp->second.canalCampWorkers)return out;
            camp->second.primaryFigure=0;originalFigureDecrementWorkerCount(*camp->second.canalCampWorkers);f.alive=2;
        }else if(saved.action==8){
            if(!local.canalActiveJobs||local.canalActiveJobs->find(f.slot)==local.canalActiveJobs->end()||
               local.canalActiveJobs->at(f.slot)!=size_t(f.delivery))return out;
            auto part=local.buildings->find(size_t(f.delivery));
            if(part==local.buildings->end()||part->second.type!=82||!part->second.canalConstruction||
               part->second.canalConstruction->phase!=local.palaceLaborFirstPhase||!part->second.canalConstruction->palaceLaborBalance||
               !part->second.canalPartWorker||*part->second.canalPartWorker!=0)return out;
            auto& balance=*part->second.canalConstruction->palaceLaborBalance;
            if(balance<0||balance>100)return out;balance=100-balance;
            part->second.canalPartWorker=int32_t(f.slot);f.action=9;
        }else{
        if(!local.canalWaitingParts||!local.canalTravelJobs||!local.canalActiveJobs||
           !local.canalTravelJobs->count(f.slot)||local.canalActiveJobs->count(f.slot)||!local.services)return out;
        std::optional<size_t> selected;int64_t nearest=INT64_MAX;std::set<size_t> seen;
        for(size_t slot:*local.canalWaitingParts){
            const auto part=local.buildings->find(slot);
            if(!seen.insert(slot).second||part==local.buildings->end()||part->second.type!=82||
               (part->second.alive!=1&&part->second.alive!=3)||!part->second.canalConstruction||
               (part->second.canalConstruction->phase!=local.palaceLaborFirstPhase&&
                part->second.canalConstruction->phase!=local.palaceLaborFirstPhase+1))return out;
            if(part->second.canalConstruction->phase!=local.palaceLaborFirstPhase)continue;
            const int64_t dx=int64_t(f.x)-part->second.x,dy=int64_t(f.y)-part->second.y;
            const int64_t distance=dx*dx+dy*dy;
            if(distance<nearest){nearest=distance;selected=slot;}
        }
        if(!selected)return out;
        const auto& part=local.buildings->at(*selected);
        if(f.route>0&&f.route<1000&&local.services->routeOwners[f.route]==int(f.slot))
            local.services->routeOwners[f.route]=0;
        f.delivery=int16_t(*selected);f.destinationX=part.x;f.destinationY=part.y;
        f.route=f.routeCursor=f.routeLength=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
        f.movementMode=19;f.action=8;
        const auto direction=f.direction;if(!originalFigureGenerateRoute(f,local))return out;f.direction=direction;
        const auto queued=std::find(local.canalWaitingParts->begin(),local.canalWaitingParts->end(),*selected);
        if(queued==local.canalWaitingParts->end()||local.canalTravelJobs->erase(f.slot)!=1||
           !local.canalActiveJobs->emplace(f.slot,*selected).second)return out;
        local.canalWaitingParts->erase(queued);
        }
    }
    }
    if(!originalPalaceLaborerWriteImage(f,f.action>=10?0x4c58:0x4c59,archives,context->view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;
    }
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 574360 phase two requests resource 101 with quantity zero. 56D690
// dispatches the camp laborer with actions 17/18; 4D5E50 only writes the
// part claim. On completion 56D8A0 can select another resource-101 job.
inline OriginalFigureFirstUpdate originalPalaceLaborer101FirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6060;
    out.status=saved.action==19?OriginalFigureUpdateStatus::PalaceLaborerWork:OriginalFigureUpdateStatus::PalaceLaborerArrival;
    if(saved.type!=10||saved.subtype!=101||saved.action<17||saved.action>21||!context||!context->buildings||
       !context->figures.count(saved.slot))return out;
    const auto camp=context->buildings->find(size_t(saved.owner));
    const auto model=context->models.find(10);const auto speed=context->modelSpeeds.find(10);
    if(camp==context->buildings->end()||camp->second.type!=233||camp->second.alive!=1)return out;
    if(model==context->models.end()||model->second[15]==INT32_MIN||speed==context->modelSpeeds.end()){
        out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.freeMovement=0;f.drawClass=f.action==18||f.action==19||f.action==20;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    auto releaseRoute=[&](){if(f.route>0&&f.route<1000&&local.services&&local.services->routeOwners[f.route]==int(f.slot))
        local.services->routeOwners[f.route]=0;f.route=f.routeCursor=f.routeLength=0;};
    auto sendHome=[&](){if(!local.services)return false;releaseRoute();
        f.delivery=f.owner;f.destinationX=camp->second.roadX;f.destinationY=camp->second.roadY;
        f.counter=f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.movementMode=1;f.action=21;
        const auto direction=f.direction;if(!originalFigureGenerateRoute(f,local))return false;
        if(!f.route){f.movementMode=19;if(!originalFigureGenerateRoute(f,local))return false;}f.direction=direction;return true;};
    auto select=[&](std::optional<size_t>& selected){
        if(!local.canalWaitingParts||!local.canalActiveJobs||!local.services)return false;
        int64_t nearest=INT64_MAX;std::set<size_t> seen;
        for(size_t slot:*local.canalWaitingParts){const auto part=local.buildings->find(slot);
            if(!seen.insert(slot).second||part==local.buildings->end()||part->second.type!=82||
               (part->second.alive!=1&&part->second.alive!=3)||!part->second.canalConstruction||
               (part->second.canalConstruction->phase!=local.palaceLaborFirstPhase&&
                part->second.canalConstruction->phase!=local.palaceLaborFirstPhase+1))return false;
            if(part->second.canalConstruction->phase!=local.palaceLaborFirstPhase+1)continue;
            const int64_t dx=int64_t(f.x)-part->second.x,dy=int64_t(f.y)-part->second.y;
            const int64_t distance=dx*dx+dy*dy;if(distance<nearest){nearest=distance;selected=slot;}}
        return true;};
    auto startJob=[&](size_t slot){const auto& part=local.buildings->at(slot);releaseRoute();
        f.delivery=int16_t(slot);f.destinationX=part.x;f.destinationY=part.y;
        f.route=f.routeCursor=f.routeLength=0;f.counter=f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
        f.movementMode=19;f.action=18;const auto direction=f.direction;
        if(!originalFigureGenerateRoute(f,local))return false;f.direction=direction;
        const auto queued=std::find(local.canalWaitingParts->begin(),local.canalWaitingParts->end(),slot);
        if(queued==local.canalWaitingParts->end()||!local.canalActiveJobs->emplace(f.slot,slot).second)return false;
        local.canalWaitingParts->erase(queued);return true;};
    if(f.action==19){
        if(!local.canalActiveJobs||!local.canalTravelJobs||!local.canalActiveJobs->count(f.slot)||
           local.canalActiveJobs->at(f.slot)!=size_t(f.delivery)||!local.palaceStageTwoDuration||
           !local.palaceLaborerLimit||!local.palaceJobsPerWorkerLimit||
           *local.palaceLaborerLimit<=0||*local.palaceJobsPerWorkerLimit<=0)return out;
        auto part=local.buildings->find(size_t(f.delivery));
        if(part==local.buildings->end()||part->second.type!=82||!part->second.canalConstruction||
           !part->second.canalPartWorker||*part->second.canalPartWorker!=int32_t(f.slot))return out;
        auto& work=*part->second.canalConstruction;const int duration=*local.palaceStageTwoDuration;
        if(work.phase!=local.palaceLaborFirstPhase+1||duration<=0||work.animationTick<0||work.animationTick>=duration||
           work.workTicks<0||work.workTicks>=duration)return out;
        f.hidden=1;if(++work.animationTick==duration)work.animationTick=0;
        if(++work.workTicks==duration){
            const auto road=local.canalJobRoads.find(f.slot);const auto root=local.canalCompletionRoots.find(f.slot);
            if(road==local.canalJobRoads.end()||root==local.canalCompletionRoots.end()||
               !root->second||root->second>INT16_MAX||!local.services)return out;
            ++work.phase;work.animationTick=work.workTicks=0;work.palaceLaborBalance=0;
            if(work.materialBalance)work.materialBalance=0;work.remainingResetFieldsZero=true;work.palaceRedrawDelay=work.phase==6?50:30;
            part->second.canalPartWorker=0;local.canalActiveJobs->erase(f.slot);++f.palaceCompletedJobs;f.hidden=0;
            std::optional<size_t> next;if(!select(next))return out;
            const size_t laborers=local.canalTravelJobs->size()+local.canalActiveJobs->size();
            if(next&&laborers<size_t(*local.palaceLaborerLimit)&&int(f.palaceCompletedJobs)<*local.palaceJobsPerWorkerLimit){
                if(!startJob(*next))return out;
            }else{releaseRoute();f.delivery=int16_t(root->second);f.destinationX=road->second.first;f.destinationY=road->second.second;
                f.counter=f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.movementMode=19;f.action=20;
                const auto direction=f.direction;if(!originalFigureGenerateRoute(f,local))return out;f.direction=direction;}
        }
    }else{
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.x==f.destinationX&&f.y==f.destinationY){
            if(saved.action==18){
                if(!local.canalActiveJobs||!local.canalActiveJobs->count(f.slot)||
                   local.canalActiveJobs->at(f.slot)!=size_t(f.delivery))return out;
                auto part=local.buildings->find(size_t(f.delivery));
                if(part==local.buildings->end()||part->second.type!=82||!part->second.canalConstruction||
                   part->second.canalConstruction->phase!=local.palaceLaborFirstPhase+1||!part->second.canalPartWorker||*part->second.canalPartWorker!=0)return out;
                part->second.canalPartWorker=int32_t(f.slot);f.action=19;
            }else if(saved.action==20){if(!sendHome())return out;
            }else if(saved.action==21){auto owner=local.buildings->find(size_t(f.owner));
                if(owner==local.buildings->end()||!owner->second.canalCampWorkers)return out;
                owner->second.primaryFigure=0;originalFigureDecrementWorkerCount(*owner->second.canalCampWorkers);f.alive=2;
            }else{
                if(!local.canalTravelJobs||!local.canalTravelJobs->count(f.slot)||!local.canalActiveJobs||
                   local.canalActiveJobs->count(f.slot))return out;
                std::optional<size_t> selected;if(!select(selected))return out;
                local.canalTravelJobs->erase(f.slot);
                if(selected){if(!startJob(*selected))return out;}else if(!sendHome())return out;
            }
        }
    }
    if(!originalPalaceLaborerWriteImage(f,f.action==19?0x4c5a:0x4c57,archives,context->view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;
    }
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 4D6060 dispatches the canal laborer's approach (12) and walk to its
// assigned part (13). Reaching the destination invokes the monument manager.
inline OriginalFigureFirstUpdate originalCanalLaborerFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6060;out.status=OriginalFigureUpdateStatus::CanalWorkAssignment;
    if(saved.subtype!=102 || (saved.action<12 || saved.action>16))return out;
    if(!context || !context->buildings || !context->figures.count(saved.slot) ||
       (saved.x<=0 && saved.y<=0))return out;
    const auto camp=context->buildings->find(size_t(saved.owner));
    if(camp==context->buildings->end() || camp->second.type!=233 || camp->second.alive!=1)return out;
    const auto model=context->models.find(saved.type);
    const auto speed=context->modelSpeeds.find(saved.type);
    if(model==context->models.end() || model->second[15]==INT32_MIN || speed==context->modelSpeeds.end()){
        out.status=OriginalFigureUpdateStatus::MovementModel;return out;
    }
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.freeMovement=0;
    f.drawClass=f.action==13 || f.action==15;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    if(f.action==14){
        // 5799B0 selects requirement 102 with zero material for phase zero.
        // 571C00 accepts it. 570706/570719 advance the hidden animation,
        // and 570771 advances the assigned laborer's work counter.
        auto part=local.buildings->find(size_t(f.delivery));
        if(part==local.buildings->end() || part->second.type!=83 || !part->second.canalConstruction ||
           part->second.canalPartWorker!=int32_t(f.slot) || !context->canalWorkDuration)return out;
        if(local.canalActiveJobs){const auto active=local.canalActiveJobs->find(f.slot);
            if(active==local.canalActiveJobs->end()||active->second!=size_t(f.delivery))return out;}
        auto& work=*part->second.canalConstruction;
        const int duration=*context->canalWorkDuration;
        if((work.phase!=0 && work.phase!=1) || work.phase!=context->canalWorkPhase || duration<=0 || work.workTicks<0 || work.workTicks>=duration ||
           work.animationTick<0 || work.animationTick>=duration)return out;
        f.drawClass=1;f.hidden=1;
        if(++work.animationTick==duration)work.animationTick=0;
        if(++work.workTicks==duration){
            if(work.remainingResetFieldsZero!=true || !local.services)return out;
            const auto road=local.canalJobRoads.find(f.slot);
            const auto root=local.canalCompletionRoots.find(f.slot);
            if(road==local.canalJobRoads.end() || root==local.canalCompletionRoots.end() ||
               !root->second || root->second>INT16_MAX)return out;
            // The remaining 571090 reset fields were guarded as zero at load;
            // nonzero inputs keep the transactional refusal.
            ++work.phase;work.animationTick=work.workTicks=0;part->second.canalPartWorker=0;
            if(local.canalActiveJobs)local.canalActiveJobs->erase(f.slot);
            if(f.route>0 && f.route<1000 && local.services->routeOwners[f.route]==int(f.slot))
                local.services->routeOwners[f.route]=0;
            f.delivery=int16_t(root->second);f.destinationX=road->second.first;f.destinationY=road->second.second;
            f.route=f.routeCursor=f.routeLength=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
            f.movementMode=19;f.hidden=0;f.action=15;
            const auto direction=f.direction;
            if(!originalFigureGenerateRoute(f,local))return out;
            f.direction=direction;
        }
    }else{
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}
        f=*moved.state;
        // 4D5D95 notifies the assignment manager. 4D5F21 writes the worker
        // identity to the part before action 13 advances to 14.
        if(f.x==f.destinationX && f.y==f.destinationY){
            if(f.action==12){ // 564AC0 -> 56D8A0 -> 56DB50 -> 56DD30.
                const auto selected=originalCanalArrivalSelection(f,local);
                if(!selected || !local.services || !local.canalWaitingParts)return out;
                if(f.route>0 && f.route<1000 && local.services->routeOwners[f.route]==int(f.slot))
                    local.services->routeOwners[f.route]=0;
                f.delivery=int16_t(selected->part);f.destinationX=selected->x;f.destinationY=selected->y;
                f.route=f.routeCursor=f.routeLength=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
                f.movementMode=19;f.action=13;
                const auto direction=f.direction;
                if(!originalFigureGenerateRoute(f,local))return out;
                f.direction=direction;
                if(local.canalTravelJobs && local.canalActiveJobs){
                    const auto queued=std::find(local.canalWaitingParts->begin(),local.canalWaitingParts->end(),selected->part);
                    if(queued==local.canalWaitingParts->end()||!local.canalAssignedJobs||
                       local.canalTravelJobs->erase(f.slot)!=1||local.canalActiveJobs->count(f.slot))return out;
                    local.canalWaitingParts->erase(queued);local.canalAssignedJobs->erase(selected->part);
                    local.canalActiveJobs->emplace(f.slot,selected->part);
                }else if(!originalCanalRemoveSelectedJob(local,selected->part,selected->assignedJob))return out;
            }else if(f.action==16){ // 4D6010: retire at the camp road exit.
                auto owner=local.buildings->find(size_t(f.owner));
                if(owner==local.buildings->end() || owner->second.type!=233 ||
                   !owner->second.canalCampWorkers)return out;
                owner->second.primaryFigure=0;originalFigureDecrementWorkerCount(*owner->second.canalCampWorkers);f.alive=2;
            }else if(f.action==15){ // 564B00 -> 56E390: send the worker back to its camp.
                if(!local.services)return out;
                if(f.route>0 && f.route<1000 && local.services->routeOwners[f.route]==int(f.slot))
                    local.services->routeOwners[f.route]=0;
                f.delivery=f.owner;f.destinationX=camp->second.roadX;f.destinationY=camp->second.roadY;
                f.route=f.routeCursor=f.routeLength=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;
                f.movementMode=1;f.action=16;
                const auto direction=f.direction;
                if(!originalFigureGenerateRoute(f,local))return out;
                if(!f.route){f.movementMode=19;if(!originalFigureGenerateRoute(f,local))return out;}
                f.direction=direction;
            }else{
                if(f.action!=13)return out;
                const auto part=local.buildings->find(size_t(f.delivery));
                if(part==local.buildings->end() || part->second.type!=83 || !part->second.canalPartWorker)return out;
                part->second.canalPartWorker=int32_t(f.slot);
                f.action=14;
            }
        }
        if(f.roamSteps<0 || f.roamSteps>10000){
            f.x=f.destinationX;f.y=f.destinationY;f.roamSteps=0;
        }
    }
    // HYPOTHESIS(canal-work-sound): 5C4D00 on frame 6 leaves the represented
    // city and worker state unchanged. Audio playback is still unbound.
    const uint32_t code=f.action==14?0x4c5b:f.action>=15?0x4c59:0x4c58;
    const auto group=originalFigureImageGroup(code,archives);
    if(!group || group->second->animationSpriteCount<=0){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    f.frame=uint8_t(f.frame+1);
    if(f.frame>=group->second->animationSpriteCount)f.frame=0;
    if(!originalFigureWriteWalkingImage(f,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 0x4D6620 is shared by worker types 0x50/0x51/0x52. Only type 82 (the Qin
// mason, owner type 0xEB) is dispatched today. 0x56D690 starts action 7 toward
// the job road; 0x56D8A0 -> 0x56DB50 removes the +50 job and starts action 8
// toward the part cell; 0x4D6470 writes the part claim, 0x4D64E0 admits it and
// 0x4D6530 -> 0x564E00 -> 0x570670 advances the work counter; the successor 11
// walks to the part road, 0x4D6410 -> 0x56E390 sends the worker home and
// 0x4D65D0 retires it at the owner point.
// HYPOTHESIS(stone-mason-guild-service): 0x4EACD0 admits the type-235 guild
// through the same zero-return owner virtual used by the cited ordinary
// buildings. 562F70 accepts job types 76..86, 92, 93 and 253..268; the Qin
// canal part 83 is in that range. Verify the guild service count during an
// original update.
inline bool originalStoneMasonJobType(uint16_t type){
    return (type>=76&&type<=86)||type==92||type==93||(type>=253&&type<=268);
}
// 568B40 -> 563550(part) -> vtable+0x84 = 571C00. 5799B0 (the part's +0x54)
// writes resource 20 with 400.0 - [part+0x38] for the phase-two row; the
// resource-20 entry of 571C00's jump table is 0x571C6F, which subtracts
// [part+0x38] a second time and compares against 0.0 (0x7AC8C0), so the
// original admits the work at 2*balance >= 400: 199 waits, 200 starts it.
// Rows whose phase is not two return resource 0x66 with 0.0 and pass the
// 0x571CAE default, and a missing part record makes 563550 null so 568B40 is
// false and 4D6519 returns the figure unchanged. Neither a missing +38, a
// non-canal building nor a non-83 delivery can be decided from the ported
// record, so those stay missing fields instead of short supply. The manager
// still dispatches only at +38 >= 400.
// HYPOTHESIS(stone-mason-material-gate): the double subtraction is static
// fact, but a dispatched type-82 mason at 199 and 200 stones is not covered
// by the corpus and needs an original trace.
inline constexpr int32_t kStoneMasonStoneRequirement=400;
enum class OriginalStoneMasonMaterial {Missing,Short,Ready};
inline OriginalStoneMasonMaterial originalStoneMasonMaterialState(const OriginalFigureBuildingLink& part){
    if(part.type==82){if(!part.canalConstruction||!part.canalConstruction->palaceStoneBalance)return OriginalStoneMasonMaterial::Missing;
        return 2*int64_t(*part.canalConstruction->palaceStoneBalance)>=25?OriginalStoneMasonMaterial::Ready:OriginalStoneMasonMaterial::Short;}
    if(part.type!=83||!part.canalConstruction||!part.canalConstruction->materialBalance)
        return OriginalStoneMasonMaterial::Missing;
    const int64_t balance=*part.canalConstruction->materialBalance;
    return 2*balance>=int64_t(kStoneMasonStoneRequirement)?OriginalStoneMasonMaterial::Ready:
        OriginalStoneMasonMaterial::Short;
}
// 0x564AE0 -> 0x56DE00 removes only the manager's +60/+70 entries for a slot.
inline void originalStoneMasonReleaseManagerJob(OriginalFigureUpdateContext& c,size_t slot){
    if(c.canalTravelJobs)c.canalTravelJobs->erase(slot);
    if(c.canalActiveJobs)c.canalActiveJobs->erase(slot);
}
// 4E83E0 rebuilds the route; the previous owner slot is released first.
inline void originalStoneMasonReleaseRoute(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(f.route>0&&f.route<1000&&c.services&&c.services->routeOwners.size()>size_t(f.route)&&
       c.services->routeOwners[size_t(f.route)]==int(f.slot))c.services->routeOwners[size_t(f.route)]=0;
    f.route=f.routeCursor=f.routeLength=0;
}
// 0x56E390: home is the owner's +2A/+2C point, action 12 for types 0x4F..0x52.
inline OriginalFigureUpdateStatus originalStoneMasonGoHome(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.buildings)return OriginalFigureUpdateStatus::StoneMasonManager;
    const auto owner=c.buildings->find(size_t(f.owner));
    if(owner==c.buildings->end())return OriginalFigureUpdateStatus::StoneMasonManager;
    originalStoneMasonReleaseRoute(f,c);
    f.delivery=f.owner;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
    f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.roamState=0;
    f.movementMode=1;f.action=12;
    if(!originalFigureGenerateRoute(f,c))return OriginalFigureUpdateStatus::RouteGeneration;
    if(!f.route){f.movementMode=19;if(!originalFigureGenerateRoute(f,c))return OriginalFigureUpdateStatus::RouteGeneration;}
    return OriginalFigureUpdateStatus::Computed;
}
// 4D65D0 compares the current tile with the guild road and decrements +78
// even when a different worker has already cleared the count.
inline OriginalFigureUpdateStatus originalSpecialistHomeArrival(OriginalFigure& f,OriginalFigureUpdateContext& c){
    const auto guild=c.buildings->find(size_t(f.owner));
    if(guild==c.buildings->end())return OriginalFigureUpdateStatus::StoneMasonManager;
    auto& b=guild->second;
    if(f.x==b.roadX&&f.y==b.roadY){
        if(!b.canalCampWorkers)return OriginalFigureUpdateStatus::StoneMasonManager;
        auto& busy=*b.canalCampWorkers;
        originalFigureDecrementWorkerCount(busy);
        b.primaryFigure=0;
        f.alive=2;
    }else if(f.x==b.x&&f.y==b.y&&f.destinationX==b.x&&f.destinationY==b.y){
        // Earlier checkpoints issued the return trip to the footprint.
        // Once that saved trip finishes, walk to the road through 56E390.
        return originalStoneMasonGoHome(f,c);
    }
    return OriginalFigureUpdateStatus::Computed;
}
// 0x564AC0 -> 0x56D8A0/0x56DB50. A missing +60 entry sends the worker home.
// 56D8A0 erases the matching +60 entry, increments [figure+0x164] when the slot
// is instead in +70, and 56DB50 scans +50 from the figure's cell (+0x1C/+0x1E),
// keeping the nearest (manager+0xC true) or farthest entry; it then erases the
// chosen +50 entry and every +50 entry with the same 56F9E0 id. 56DD30 starts
// action 8 toward the job building cell (job+0xA/+0xC), not the dispatch road
// point, and stores the job id (job+0xB4) in +0x68.
// HYPOTHESIS(stone-mason-dispatch-link-preference): the +60 entry is the parent
// dispatch 56D690 writes and the port prefers it before the distance scan so a
// mason keeps the section it was sent to. This preference is not yet proven
// against an original type-82 trace. The port also writes +70 at this point.
inline OriginalFigureUpdateStatus originalStoneMasonManagerArrival(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.buildings||!c.canalWaitingParts||!c.canalTravelJobs||!c.canalActiveJobs)
        return OriginalFigureUpdateStatus::StoneMasonManager;
    const auto travel=c.canalTravelJobs->find(f.slot);
    if(travel==c.canalTravelJobs->end())return originalStoneMasonGoHome(f,c);
    c.canalTravelJobs->erase(travel);c.canalActiveJobs->erase(f.slot);
    if(c.canalWaitingParts->empty())return originalStoneMasonGoHome(f,c);
    const auto delivery=c.buildings->find(size_t(f.delivery));
    const bool palace=f.type==80||f.type==81||(f.type==82&&delivery!=c.buildings->end()&&delivery->second.type==82);
    const auto eligible=[&](size_t slot){const auto part=c.buildings->find(slot);
        return part!=c.buildings->end()&&part->second.type==(palace?82:83)&&
            (part->second.alive==1||part->second.alive==3)&&part->second.canalConstruction&&
            part->second.canalConstruction->phase==c.canalWorkPhase;};
    std::optional<size_t> best;
    // 56D690 stores +50's figure field; prefer that dispatch link before the
    // ordered distance scan so a worker keeps the section it was sent to.
    if(c.canalAssignedJobs){const auto assigned=c.canalAssignedJobs->find(size_t(f.delivery));
        if(assigned!=c.canalAssignedJobs->end()&&assigned->second==f.slot&&eligible(assigned->first)&&
           std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),assigned->first)!=c.canalWaitingParts->end())
            best=assigned->first;}
    // 56DB50 keeps scanning: a dispatch preference only skips the distance
    // comparison, it must not stop the scan after the first list entry.
    const bool dispatched=best.has_value();
    int64_t bestDistance=INT64_MAX;std::set<size_t> seen;
    for(size_t slot:*c.canalWaitingParts){
        if(!seen.insert(slot).second)return OriginalFigureUpdateStatus::StoneMasonManager;
        if(!eligible(slot))return OriginalFigureUpdateStatus::StoneMasonManager;
        if(dispatched)continue;
        const auto& part=c.buildings->at(slot);
        const int64_t dx=int64_t(f.x)-part.x,dy=int64_t(f.y)-part.y;
        const int64_t distance=dx*dx+dy*dy;
        if(distance<bestDistance){bestDistance=distance;best=slot;}
    }
    if(!best)return originalStoneMasonGoHome(f,c);
    // 56DB50 removes the chosen +50 entry; the port also drops the +50 figure
    // field so the dispatch scan cannot re-add a part that is now active.
    const auto queued=std::find(c.canalWaitingParts->begin(),c.canalWaitingParts->end(),*best);
    if(queued==c.canalWaitingParts->end())return OriginalFigureUpdateStatus::StoneMasonManager;
    c.canalWaitingParts->erase(queued);
    if(c.canalAssignedJobs)c.canalAssignedJobs->erase(*best);
    const auto& part=c.buildings->at(*best);
    originalStoneMasonReleaseRoute(f,c);
    f.delivery=int16_t(*best);f.destinationX=part.x;f.destinationY=part.y;
    f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.roamState=0;
    f.movementMode=19;f.action=8;
    if(!originalFigureGenerateRoute(f,c))return OriginalFigureUpdateStatus::RouteGeneration;
    if(!c.canalActiveJobs->emplace(f.slot,*best).second)return OriginalFigureUpdateStatus::StoneMasonManager;
    return OriginalFigureUpdateStatus::Computed;
}
// 4D612B decrements the camp's signed +78 each update. When 564AE0
// finds the worker in the manager's +60 or +70 list, 56DE00 decrements
// the same count once more and removes that assignment.
inline OriginalFigureFirstUpdate originalStruckLaborerUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6060;out.status=OriginalFigureUpdateStatus::PalaceLaborerWork;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto model=context->models.find(10);
    if(model==context->models.end()||model->second[15]==INT32_MIN)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    const auto owner=local.buildings->find(size_t(f.owner));
    if(owner==local.buildings->end()||owner->second.type!=233||!owner->second.canalCampWorkers)return out;
    auto& count=*owner->second.canalCampWorkers;
    f.freeMovement=0;f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    if(owner->second.alive!=1)f.alive=2;
    originalFigureDecrementWorkerCount(count);
    if(f.alive!=2){
        if((local.canalTravelJobs&&local.canalTravelJobs->erase(f.slot))||
           (local.canalActiveJobs&&local.canalActiveJobs->erase(f.slot)))originalFigureDecrementWorkerCount(count);
    }
    originalFigureCorpseCountdown(f);
    if(!originalStoneMasonWriteImage(f,0x4c5d,7,false,archives,context->view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;
    }
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 0x4D6620 ordered update. Actions 7/8/9/10 implement the static type-82
// chain; action 5 (0x4D679D) stays a named refusal because it calls the
// shared 0x4E6280 branch without a type-82 trace.
// 4D6620 shares actions 7 and 8 among carpenter and mason; the
// carpenter uses owner type 52 and the 4E94 walking-image group.
inline OriginalFigureFirstUpdate originalPalaceCarpenterFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6620;out.status=OriginalFigureUpdateStatus::StoneMasonWork;
    if((saved.type!=80&&saved.type!=81)||!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const bool potter=saved.type==81;const auto speed=context->modelSpeeds.find(saved.type);if(speed==context->modelSpeeds.end()){
        out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    const auto owner=local.buildings->find(size_t(f.owner));
    if(f.owner<=0||owner==local.buildings->end()||owner->second.type!=(potter?236:52)||owner->second.alive!=1)return out;
    f.hidden=0;f.image=f.secondaryImage=0;
    if(f.type==80&&f.action==4){ // 4D6759: clear guild +78, release the manager if still live, then 4E6470.
        if(!owner->second.canalCampWorkers)return out;
        owner->second.canalCampWorkers=0;
        if(f.alive!=2)originalStoneMasonReleaseManagerJob(local,f.slot);
        originalFigureCorpseCountdown(f);
        if(!originalStoneMasonWriteImage(f,0x4e98,7,false,archives,context->view)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.action==7||f.action==8){
        f.drawClass=f.action==8;const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.x==f.destinationX&&f.y==f.destinationY){
            if(f.action==7){const auto status=originalStoneMasonManagerArrival(f,local);
                if(status!=OriginalFigureUpdateStatus::Computed){out.status=status;return out;}}
            else {const auto part=local.buildings->find(size_t(f.delivery));
                if(part==local.buildings->end()||part->second.type!=82)return out;
                part->second.canalPartWorker=int32_t(f.slot);f.action=9;}
        }
    }else if(f.action==9||f.action==10){
        f.drawClass=1;const auto part=local.buildings->find(size_t(f.delivery));
        if(part==local.buildings->end()||part->second.type!=82||!part->second.canalConstruction||!part->second.canalPartWorker||
           !local.canalWorkDuration)return out;
        auto& state=*part->second.canalConstruction;const int duration=*local.canalWorkDuration;
        const bool causeway=part->second.traderFaction==77;
        const bool body=part->second.traderFaction==67||part->second.traderFaction==73||causeway;
        const auto& balance=potter?state.palaceClayBalance:state.materialBalance;if(!balance)return out;
        if(duration<=0||(potter?(!body||state.phase!=(causeway?2:3)):body?(state.phase<0||state.phase>(causeway?1:2)):(state.phase!=0&&state.phase!=3&&state.phase!=6))||state.phase!=local.canalWorkPhase||
           state.workTicks<0||state.workTicks>=duration||state.animationTick<0||state.animationTick>=duration||
           *part->second.canalPartWorker!=int32_t(f.slot))return out;
        // 571C00 subtracts the +2C timber balance twice from the descriptor
        // requirement (25 on steps, 400 on the body). Dispatch requires it full.
        const bool supplied=(!body&&state.phase==6)||2*int64_t(*balance)>=(potter?(causeway?25:50):body?400:25);
        if(f.action==9){if(supplied)f.action=10;}
        // HYPOTHESIS(palace-body-work-animation): the aggregate model timer
        // advances here; the body animation's intermediate presentation is unbound.
        else {f.hidden=1;if(++state.animationTick==duration)state.animationTick=0;
            if(!supplied){f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>30)f.counter=0;}
            else if(++state.workTicks==duration){
                const auto road=local.canalJobRoads.find(f.slot);if(road==local.canalJobRoads.end())return out;
                state.animationTick=state.workTicks=0;++state.phase;if(potter)state.palaceClayBalance=0;else state.materialBalance=0;
                state.remainingResetFieldsZero=true;
                if(!body&&(state.phase==4||state.phase==7))state.palaceRedrawDelay=state.phase==7?50:30;
                part->second.canalPartWorker=0;
                if(local.canalActiveJobs)local.canalActiveJobs->erase(f.slot);
                // HYPOTHESIS(palace-carpenter-job-reselection): retire this
                // assignment and walk home; 56DA31 may instead reselect +50.
                originalStoneMasonReleaseRoute(f,local);f.destinationX=road->second.first;f.destinationY=road->second.second;
                f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.roamState=0;
                f.movementMode=19;f.action=11;f.hidden=0;
                if(!originalFigureGenerateRoute(f,local))return out;
            }}
    }else if(f.action==11||f.action==12){
        f.drawClass=f.action==11;const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.action==12||(f.x==f.destinationX&&f.y==f.destinationY)){
            const auto status=f.action==12?originalSpecialistHomeArrival(f,local):originalStoneMasonGoHome(f,local);
            if(status!=OriginalFigureUpdateStatus::Computed){out.status=status;return out;}
        }
    }else return out;
    const uint32_t imageCode=potter?(f.action==10?0x4e86:0x4e83):(f.action==10?0x4e96:0x4e94);
    const unsigned imageFrame=f.action==9?10:f.action==10?unsigned(int(f.counter)/2)&0xffu:0;
    if(!originalStoneMasonWriteImage(f,imageCode,imageFrame,f.action!=9&&f.action!=10,archives,context->view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
inline int originalGenericMonumentGuild(unsigned type){
    switch(type){case 10:return 233;case 80:return 52;case 81:return 236;case 82:return 235;default:return 0;}
}
inline uint8_t originalGenericMonumentReturnAction(const OriginalFigure& f){
    return f.type!=10?12:f.subtype==100?11:f.subtype==101?21:16;
}
// HYPOTHESIS(generic-monument-worker-route): use the picked project's road
// for the work location and the installed aggregate work time. The per-model
// interior offsets, redraws and worker reselection are separate callbacks.
inline OriginalFigureFirstUpdate originalGenericMonumentWorkerUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext& context,uint32_t terrain){
    OriginalFigureFirstUpdate out;out.status=OriginalFigureUpdateStatus::StoneMasonWork;
    out.updaterVA=saved.type==10?0x4d6060:0x4d6620;
    OriginalFigureCandidate candidate(context);auto& local=candidate.get();auto f=saved;
    const auto owner=local.buildings->find(size_t(f.owner));
    if(owner==local.buildings->end()||owner->second.type!=originalGenericMonumentGuild(f.type)||
        (owner->second.alive!=1&&owner->second.alive!=3)||!owner->second.canalCampWorkers||
        *owner->second.canalCampWorkers<=0||!local.services)return out;
    auto& part=local.buildings->at(size_t(f.delivery));
    if(!part.canalConstruction||!part.canalPartWorker)return out;
    auto& work=*part.canalConstruction;
    const auto returnAction=originalGenericMonumentReturnAction(f);
    if(f.action==9){
        if(*part.canalPartWorker!=int32_t(f.slot)||work.workTicks<=0)return out;
        if(!--work.workTicks){
            ++work.phase;work.materialBalance=0;work.animationTick=0;work.remainingResetFieldsZero=true;
            *part.canalPartWorker=0;
            originalStoneMasonReleaseRoute(f,local);
            f.destinationX=f.homeX;f.destinationY=f.homeY;f.action=returnAction;
            f.movementMode=1;f.hidden=0;
        }
    }else if(f.action==returnAction||f.action==7||(f.type==10&&(f.action==12||f.action==17))){
        const auto speed=local.modelSpeeds.find(f.type);
        if(speed==local.modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        const auto moved=originalFigureFollowRouteInContext(f,unsigned(speed->second),terrain,&local);
        if(!moved.state){out.status=moved.status;return out;}
        f=*moved.state;
        if(f.direction==8){
            if(f.action==returnAction){--*owner->second.canalCampWorkers;f.alive=2;}
            else {
                if(*part.canalPartWorker!=int32_t(f.slot)||work.workTicks<=0)return out;
                f.action=9;f.hidden=1;f.amount=0;
            }
        }else if(f.direction>=9)return out;
    }else return out;
    f.secondaryImage=0;
    const uint32_t group=f.type==10?0x4c58:f.type==80?0x4e94:f.type==81?0x4e83:0x4c5e;
    if(!originalStoneMasonWriteImage(f,group,0,true,archives,context.view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;
    }
    originalFigurePublishWrites(out,f,context,local);return out;
}
inline OriginalFigureFirstUpdate originalStoneMasonFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d6620;out.status=OriginalFigureUpdateStatus::StoneMasonWork;
    if(saved.type!=82)return out; // kOriginalCanalMasonType in scene_timeline.
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto speed=context->modelSpeeds.find(saved.type);
    if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    if(f.x<=0&&f.y<=0)f.action=4;
    f.hidden=0;f.image=0;f.secondaryImage=0;
    if(f.owner>0){
        const auto owner=local.buildings->find(size_t(f.owner));
        if(owner==local.buildings->end())return out;
        if(owner->second.alive!=1||owner->second.type!=0xeb)f.alive=2;
    }else{
        originalStoneMasonReleaseManagerJob(local,f.slot);f.alive=2;
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.action==1||f.action==2||f.action==3||f.action>12){f.alive=2;f.action=4;}
    if(f.action==0||f.action==6){
        if(f.alive!=2)originalStoneMasonReleaseManagerJob(local,f.slot);
        f.alive=2;
    }else if(f.action==4){ // 0x4D6759: guild busy count, then the signed counter clamp.
        auto owner=local.buildings->find(size_t(f.owner));
        if(owner==local.buildings->end()||!owner->second.canalCampWorkers)return out;
        owner->second.canalCampWorkers=0;
        if(f.alive!=2)originalStoneMasonReleaseManagerJob(local,f.slot);
        if(f.counter<0)f.counter=0;
        f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>=0x80){f.counter=0x7f;f.alive=2;}
    }else if(f.action==5){
        out.status=OriginalFigureUpdateStatus::StoneMasonUnprovenAction;return out;
    }else if(f.action==7){ // 0x4D63B0: travel to the guild, then select a job.
        f.drawClass=0;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.x==f.destinationX&&f.y==f.destinationY){
            const auto status=originalStoneMasonManagerArrival(f,local);
            if(status!=OriginalFigureUpdateStatus::Computed){out.status=status;return out;}
        }
    }else if(f.action==8){ // 0x4D6470: walk to the selected part cell and claim it.
        f.drawClass=1;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.x==f.destinationX&&f.y==f.destinationY){
            const auto part=local.buildings->find(size_t(f.delivery));
            if(part==local.buildings->end())return out;
            // 4D64D1 stores the figure slot in part+0x18 as the work claim.
            part->second.canalPartWorker=int32_t(f.slot);
            f.action=9;
        }
    }else if(f.action==9){ // 0x4D64E0: 562F70 and 568B40 gate the work.
        f.drawClass=1;
        const auto part=local.buildings->find(size_t(f.delivery));
        if(part==local.buildings->end()){out.status=OriginalFigureUpdateStatus::StoneMasonMaterialField;return out;}
        const auto material=originalStoneMasonMaterialState(part->second);
        if(material==OriginalStoneMasonMaterial::Missing){
            out.status=OriginalFigureUpdateStatus::StoneMasonMaterialField;return out;}
        // 571C00 passes rows whose phase is not two, so retiring a part this
        // port cannot work is a guard, not static original behavior.
        // HYPOTHESIS(stone-mason-phase-guard).
        if(!originalStoneMasonJobType(part->second.type)||part->second.canalConstruction->phase!=local.canalWorkPhase){
            f.alive=2;f.action=4; // 4D6522: a non-job type retires through action 4.
        }else if(material==OriginalStoneMasonMaterial::Ready){
            f.action=10; // 4D651B.
        }
        // 4D6519 returns the figure unchanged while 568B40 reports too little
        // stone: it retries this branch and keeps drawing frame 10.
    }else if(f.action==10){ // 0x4D6530 -> 0x564E00 -> 0x570670.
        f.drawClass=1;
        const auto partSlot=local.buildings->find(size_t(f.delivery));
        if(partSlot==local.buildings->end())return out;
        if(!originalStoneMasonJobType(partSlot->second.type)){f.alive=2;f.action=4;}
        else if(!partSlot->second.canalConstruction||!local.canalWorkDuration){
            out.status=OriginalFigureUpdateStatus::StoneMasonMaterialField;return out;}
        else{
            auto& work=*partSlot->second.canalConstruction;
            const int duration=*local.canalWorkDuration;
            if(duration<=0||work.workTicks<0||work.workTicks>=duration||
               work.animationTick<0||work.animationTick>=duration)return out;
            // 570706 marks the hidden work frame and 570719 advances the
            // installed phase row; both run before the +0x84 gate.
            f.hidden=1;
            if(++work.animationTick==duration)work.animationTick=0;
            const auto material=originalStoneMasonMaterialState(partSlot->second);
            if(material==OriginalStoneMasonMaterial::Missing){
                out.status=OriginalFigureUpdateStatus::StoneMasonMaterialField;return out;}
            if(material==OriginalStoneMasonMaterial::Short){
                // 570736: too little stone idles the figure on its +3E counter.
                f.counter=originalFigureWord(int(f.counter)+1);
                if(f.counter>0x1e)f.counter=0;
            }else if(partSlot->second.canalPartWorker!=int32_t(f.slot)||work.phase!=local.canalWorkPhase){
                f.alive=2; // 57079B: a stale claim or phase removes the worker.
            }else if(++work.workTicks==duration){
                // 5707D2 clears +1C/+90, then 566B30 advances the part's
                // phase through the canal object's setter and restamps
                // 563FD0; 571090's reset covers +0xC, +0x10 and +0x2C..+0x50,
                // including the real +38 stone balance. The +18 claim is
                // cleared by 4D6585 below. The saved-tail zero guard includes
                // +38 and is not a supply test.
                work.animationTick=work.workTicks=0;
                ++work.phase;if(partSlot->second.type==82)work.palaceStoneBalance=0;else work.materialBalance=0;
                work.remainingResetFieldsZero=true; // 571090 clears every field covered by this predicate.
                partSlot->second.canalPartWorker=0;
                if(local.canalActiveJobs)local.canalActiveJobs->erase(f.slot);
                // 57078A writes successor 0xB, 4D6585 clears the part record's
                // +18 claim and 4D65AF calls 564AC0. That rescan can pick
                // another +50 job when the slot is still in +70 (56DA31 checks
                // the manager limits); this port's single-job model erases +70
                // above and follows the 56E290 road home instead.
                // HYPOTHESIS(stone-mason-job-reselection).
                const auto road=local.canalJobRoads.find(f.slot);
                originalStoneMasonReleaseRoute(f,local);
                f.delivery=int16_t(partSlot->first);
                f.destinationX=road!=local.canalJobRoads.end()?road->second.first:partSlot->second.x;
                f.destinationY=road!=local.canalJobRoads.end()?road->second.second:partSlot->second.y;
                f.counter=0;f.roamSteps=0;f.roamLimit=1000;f.roamTurn=2;f.roamState=0;
                f.movementMode=19;f.action=11;f.hidden=0;
                if(!originalFigureGenerateRoute(f,local))return out;
            }
        }
    }else if(f.action==11){ // 0x4D6410: reach the job road, then return home.
        f.drawClass=1;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.x==f.destinationX&&f.y==f.destinationY){
            const auto status=originalStoneMasonGoHome(f,local);
            if(status!=OriginalFigureUpdateStatus::Computed){out.status=status;return out;}
        }
    }else if(f.action==12){ // 0x4D65D0: the guild road point retires the worker.
        f.drawClass=0;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        const auto status=originalSpecialistHomeArrival(f,local);
        if(status!=OriginalFigureUpdateStatus::Computed){out.status=status;return out;}
    }else {out.status=OriginalFigureUpdateStatus::StoneMasonUnprovenAction;return out;}
    uint32_t code=0x4c5e;unsigned frame=unsigned(int(f.counter)/2)&0xffu;bool advanceFrame=true;
    if(f.action==4){code=0x4c62;frame=7;advanceFrame=false;}
    else if(f.action==5||f.action==10){code=0x4c60;frame=unsigned(int(f.counter)/2)&0xffu;advanceFrame=false;}
    else if(f.action==9){frame=10;advanceFrame=false;}
    if(!originalStoneMasonWriteImage(f,code,frame,advanceFrame,archives,context->view)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
inline OriginalFigureFirstUpdate originalWorkerFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags,
    bool captureSharedState=true){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4c9fd0;out.status=OriginalFigureUpdateStatus::WorkerOwnerMovement;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto home=context->buildings->find(size_t(saved.home));
    if(home==context->buildings->end())return out;
    //4CA023..05C rejects invalid live/reciprocal/accepting/house inputs
    //through4CA330 before frame or movement.4C909E later clears owner+32.
    const bool rejectedCommon=(home->second.alive!=1&&home->second.alive!=3)||home->second.worker!=int(saved.slot);
    if(!rejectedCommon&&(home->second.type<2||home->second.type>=18))return out; //uncited virtual+B8
    if(rejectedCommon||!home->second.accepting){
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.movementMode=3;f.secondaryImage=0;f.alive=2;
        originalFigurePublishWrites(out,f,*context,local);return out;}
    if(saved.action==4){ // 4CA093 -> shared 4E6470, then 4CA2D4 death image.
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
        f.movementMode=3;f.secondaryImage=0;f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
        originalFigureCorpseCountdown(f);
        if(!originalFigureWriteMigrantDeathImage(f,f.subtype?0x4c14:0x4c16,archives)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(saved.action!=6&&saved.action!=7&&saved.action!=8)return out;
    const auto speed=context->modelSpeeds.find(11);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    const auto publishWorker=[&](const OriginalFigure& f){
        // Waiting migrants and interior steps only update their own figure.
        // The live pass already owns the world these branches leave intact.
        if(!captureSharedState&&f.alive==1){
            out.state=f;out.status=OriginalFigureUpdateStatus::Computed;out.ownFigureOnly=true;
            return;
        }
        originalFigurePublishUnchanged(out,f,*context);
        out.canalWaitingParts=context->canalWaitingParts;out.canalAssignedJobs=context->canalAssignedJobs;
        out.canalTravelJobs=context->canalTravelJobs;out.canalActiveJobs=context->canalActiveJobs;
        out.palaceTimberRequests=context->palaceTimberRequests;out.palaceTimberBalances=context->palaceTimberBalances;
        out.palaceTimberReady=context->palaceTimberReady;
    };
    // Countdown and road-exit lookup only read shared state, including the
    // no-road removal branch; final removal is handled by the ordered pass.
    if(saved.action==6){ // 4CA0AB..106: countdown, then 4BA6F0.
        auto f=saved;f.image=f.secondaryImage=0;f.movementMode=3;f.hidden=1;f.frame=0;
        f.counter=originalFigureWord(int(f.counter)-1);
        if(f.counter<=0){const auto road=context->workerRoadExits.find(size_t(f.home));
            if(road==context->workerRoadExits.end())return out;
            if(!road->second)f.alive=2;
            else {f.action=7;f.destinationX=road->second->first;f.destinationY=road->second->second;f.roamSteps=0;}}
        if(!originalFigureWriteWalkingImage(f,f.subtype?0x4c13:0x4c15,archives,context->view,false,false)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        publishWorker(f);return out;
    }
    // An interior route step cannot change the shared pools. Retain the
    // candidate path at crossings, turns and bridge-height checks.
    if(saved.action==7&&speed->second>=0&&speed->second<=255&&saved.route>0&&saved.direction<8&&
       saved.state85!=100&&saved.state85!=101){
        const auto schedule=originalFigureMovementSteps(unsigned(speed->second),saved.routePhase);
        if(saved.progress<19&&unsigned(saved.progress)+schedule.first<19&&
           !(saved.progress<10&&unsigned(saved.progress)+schedule.first>=10)){
            auto f=saved;f.image=f.secondaryImage=0;f.movementMode=3;f.hidden=0;
            f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
            const auto movement=originalFigureFollowRouteInContext(f,unsigned(speed->second),terrainFlags);
            if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
            if(!originalFigureWriteWalkingImage(f,f.subtype?0x4c13:0x4c15,archives,context->view,false,false)){
                out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
            publishWorker(f);
            if(!speed->second||schedule.first)out.roadblockGate=0;
            return out;
        }
    }
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.movementMode=3;f.hidden=0;f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
    if(f.action==8){f.freeMovement=1;const auto movement=originalFigureFreeStepCandidate(f,local);
        if(!movement)return out;f=movement->first;
        if(movement->second){out.status=OriginalFigureUpdateStatus::WorkerEmployment;
            auto& house=local.buildings->at(size_t(f.home));
            const auto capacity=context->houseCapacities.find(house.type==11?11:house.houseModel);
            if(capacity==context->houseCapacities.end()||!house.laborDisabled)return out;
            if(!house.residents){ //4CA203..24F:cap arriving residents,then+230=518DE0 unless editing.
                if(!local.buildingEditMode)return out;
                f.employmentAmount=uint8_t(std::min<int>(f.employmentAmount,std::max(0,capacity->second)));
                if(!*local.buildingEditMode){
                    // 4CA231 and 4CA243 pass 3 or 13 to 518DE0 by house family.
                    house.type=house.type<=10?3:13;
                    house.houseModel=house.type-3;
                }
            }
            f.alive=2;
            if(!*house.laborDisabled){if(!local.services||!local.services->population)return out;
                house.residents=originalFigureWord(int(house.residents)+f.employmentAmount);
                house.freeSlots=originalFigureWord(capacity->second-int(house.residents));
                auto& pop=*local.services->population;pop.lastArrival=f.employmentAmount;
                const uint32_t bits=uint32_t(pop.total)+f.employmentAmount;
                pop.total=bits>INT32_MAX?0:int32_t(bits);pop.peak=std::max(pop.peak,pop.total);}
            house.worker=0;
        }f.hidden=bool(f.cellMovement);
    }else {const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.direction==8){f.action=8;f.destinationX=home->second.x;f.destinationY=home->second.y;f.roamSteps=0;
            originalFigureFreeTarget(f);
        }else if(f.direction==9){ // 4CA12E retries the road lookup on the next update.
            f.action=6;f.counter=1;
            if(f.route>0){
                if(!local.services||size_t(f.route)>=local.services->routeOwners.size())return out;
                auto& owner=local.services->routeOwners[size_t(f.route)];
                if(owner==int(f.slot))owner=0;
                f.route=0;
            }
        }else if(f.direction==10){ // 4CA151 clears the house migrant and entry distance together.
            auto& house=local.buildings->at(size_t(f.home));
            house.worker=0;house.roadDistance=0;f.alive=2;
        }else if(f.direction>10)return out;}
    if(!originalFigureWriteWalkingImage(f,f.subtype?0x4c13:0x4c15,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//5EA510->4EA050->4E1420->4E23A0 pops the oldest queued inactive slot,
//not the numerically smallest slot.4C9160 advances saved game RNG once;
//4EA120 advances the separate CRT RNG once even when sound is disabled.
inline OriginalFigureUpdateStatus originalFigureHunterProjectile(const OriginalFigure& hunter,int x,int y,OriginalFigureUpdateContext& context){
    if(!context.services||!context.services->allocationSerial||!context.cropBase||context.cellHeads.size()!=51984)return OriginalFigureUpdateStatus::Projectile;
    auto& queue=context.freeSlots;size_t slot=0;
    for(unsigned attempt=0;attempt<5&&!queue.empty();++attempt){const size_t candidate=queue.front();queue.erase(queue.begin());
        const auto found=context.figures.find(candidate);if(candidate&&found!=context.figures.end()&&!found->second.alive){slot=candidate;break;}}
    if(!slot)return OriginalFigureUpdateStatus::Computed; //allocation failure:caller still changes Hunter/prey;no CRT call.
    if(!context.crtRandom)return OriginalFigureUpdateStatus::CrtRandomRequired;
    auto p=OriginalFigure{};p.slot=slot;p.runtimeClass=OriginalFigureClass::Figure;p.type=54;p.alive=1;p.progress=20;
    p.x=p.priorX=p.homeX=hunter.x;p.y=p.priorY=p.homeY=hunter.y;p.destinationX=int16_t(x);p.destinationY=int16_t(y);
    p.cell=*context.cropBase+p.x+228*p.y;if(p.cell>=51984)return OriginalFigureUpdateStatus::Projectile;p.subX=originalFigureWord(20*p.x);p.subY=originalFigureWord(20*p.y);
    p.allocationSerial=uint16_t((*context.services->allocationSerial)++);context.allocationEvents.push_back({p.slot,p.allocationSerial});
    p.allocationPhase=p.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*context.services)&3);
    if(!originalFigureCrtRandomNext(context))return OriginalFigureUpdateStatus::CrtRandomRequired;
    p.raise=10;p.owner=int16_t(hunter.slot);p.freeMovement=1;p.height=uint8_t(hunter.height+18);p.projectile=true;
    p.projectileDistance=int16_t(std::max(std::abs(x-int(hunter.x)),std::abs(y-int(hunter.y))));
    p.projectileStartHeight=-int16_t(hunter.height);p.projectileEndHeight=hunter.variant; //virtual+14=4C9970,-height.
    // 5EA638/648/656/67D write the same +AC..+B3 bytes exposed by the
    // serialized threat words; keep both typed views coherent.
    p.threat=uint32_t(uint16_t(p.projectileDistance))|(uint32_t(uint16_t(p.projectileStartHeight))<<16);
    p.threatDistance=uint32_t(uint16_t(p.projectileTargetHeight))|(uint32_t(uint16_t(p.projectileEndHeight))<<16);
    originalFigureFreeTarget(p);p.direction=originalFigureProjectileDirection(hunter.x,hunter.y,x,y);
    p.next=0;size_t tail=context.cellHeads[p.cell];std::set<size_t> seen;
    if(!tail)context.cellHeads[p.cell]=uint16_t(slot);
    else {for(;;){const auto found=context.figures.find(tail);
            if(found==context.figures.end()||!seen.insert(tail).second||found->second.cell!=p.cell)return OriginalFigureUpdateStatus::Projectile;
            if(!found->second.next)break;tail=found->second.next;}
        context.figures.at(tail).next=uint16_t(slot);}
    context.figures.at(slot)=p;context.allocatedSlots.insert(slot);++context.allocationCount;context.highestLiveSlot=std::max(context.highestLiveSlot,slot);return OriginalFigureUpdateStatus::Computed;
}
//59CC00(1000,0,0): traverse the process animal vector; collect
//at most30 qualifying prey,5AE970 floods B1D in N,E,S,W order and checks
//candidate indices in reverse at each dequeued cell. Distance includes start1.
inline std::optional<size_t> originalFigureHunterPrey(const OriginalFigure& hunter,const OriginalFigureUpdateContext& context,unsigned maximum=1000){
    if(!context.passability||!context.passability->fullMovementMasks||context.passability->cells.size()!=51984||!context.cropBase||!originalFigureAnimalRegistryBound(context))return std::nullopt;
    std::vector<const OriginalFigure*> candidates;
    for(size_t slot:originalFigureAnimalSlots(context)){const auto it=context.figures.find(slot);if(it==context.figures.end())return std::nullopt;const auto& p=it->second;
        if(p.type<75||p.type>77||p.alive!=1||p.hidden||p.action==4||p.action==10||
            (p.linkedBuilding&&p.linkedBuilding!=unsigned(hunter.owner)))continue;
        // HYPOTHESIS(regional-hunt-prey): the hunter currently qualifies only the traced pheasant.
        if(p.type!=76)continue;
        candidates.push_back(&p);if(candidates.size()==30)break;}
    if(candidates.empty())return size_t(0);
    if(hunter.cell>=51984)return std::nullopt;
    std::vector<unsigned> distance(51984);std::vector<size_t> queue{hunter.cell};distance[hunter.cell]=1;
    constexpr int offsets[]={-228,1,228,-1};
    for(size_t at=0;at<queue.size();++at){const auto cell=queue[at];
        for(auto p=candidates.rbegin();p!=candidates.rend();++p)if((*p)->cell==cell)return distance[cell]<=maximum?(*p)->slot:size_t(0);
        for(int delta:offsets){const int64_t next=int64_t(cell)+delta;if(next<0||next>=51984)continue;
            if(!distance[size_t(next)]&&(context.passability->cells[size_t(next)]&0xb1d)){
                distance[size_t(next)]=distance[cell]+1;queue.push_back(size_t(next));}}}
    return size_t(0);
}
struct OriginalIronSource {int16_t x,y,oreX,oreY;};
// 4BC850 collects accessible neighbours in row/direction order. 5AE970
// floods B1D in N,E,S,W order and scans the candidate list backwards at
// each cell. A crowded or unsuccessful search retains strict refusal.
// HYPOTHESIS(iron-source-witness): the bounded candidate list is below the
// original pool limit; compare its selected ore against the live trace.
template<class GetFigure>
inline std::optional<OriginalIronSource> originalFigureIronSource(
    const std::vector<uint32_t>& terrain,const OriginalFigurePassability& movement,const std::vector<uint8_t>& elevation,
    unsigned side,uint32_t crop,const std::vector<uint16_t>& heads,GetFigure get,int16_t x,int16_t y,unsigned oreMask=0x200002){
    if(!side||side>228||crop!=((228-side)/2)*229||terrain.size()!=51984||!movement.fullMovementMasks||
       movement.cells.size()!=51984||elevation.size()!=51984||heads.size()!=51984||x<0||y<0||x>=int(side)||y>=int(side))return std::nullopt;
    constexpr int around[]={-228,-227,1,229,228,227,-1,-229};
    std::vector<int32_t> oreForApproach(51984,-1);size_t count=0;const uint32_t middle=(side-1)/2;
    for(unsigned row=0;row<side;++row){const uint32_t inset=row<=middle?middle-row:row-middle-1;
        const uint32_t width=2*middle+2-2*inset;
        for(unsigned col=inset;col<inset+width;++col){const size_t ore=crop+row*228+col;const auto t=terrain[ore];
            if((t&0x80000)||((t&0x300002)!=oreMask))continue;
            const auto occupied=[&](size_t cell,bool onOre)->std::optional<bool>{size_t slot=heads[cell];std::set<size_t> seen;
                while(slot){if(slot>=2000||!seen.insert(slot).second)return std::nullopt;const auto* f=get(slot);if(!f)return std::nullopt;
                    if(f->type==42&&(onOre||f->action==8))return true;slot=f->next;}return false;};
            const auto onOre=occupied(ore,true);if(!onOre)return std::nullopt;if(*onOre)continue;
            bool busy=false;for(int delta:around){const int64_t cell=int64_t(ore)+delta;if(cell<0||cell>=51984)return std::nullopt;
                const auto near=occupied(size_t(cell),false);if(!near)return std::nullopt;if(*near){busy=true;break;}}
            if(busy)continue;
            for(int delta:around){const int64_t cell=int64_t(ore)+delta;if(cell<0||cell>=51984)return std::nullopt;
                const size_t at=size_t(cell);if(!(movement.cells[at]&0x1c)||heads[at]||elevation[at]!=elevation[ore])continue;
                oreForApproach[at]=int32_t(ore);if(++count>512)return std::nullopt;}
        }}
    if(!count)return std::nullopt;
    const size_t start=crop+size_t(y)*228+size_t(x);std::vector<uint8_t> seen(51984);std::vector<size_t> queue{start};seen[start]=1;
    for(size_t h=0;h<queue.size();++h){const size_t cell=queue[h];if(oreForApproach[cell]>=0){const auto ore=size_t(oreForApproach[cell]);
            const size_t a=cell-crop,b=ore-crop;return OriginalIronSource{int16_t(a%228),int16_t(a/228),int16_t(b%228),int16_t(b/228)};}
        for(int d:{-228,1,228,-1}){const int64_t next=int64_t(cell)+d;if(next<0||next>=51984)return std::nullopt;
            const size_t at=size_t(next);if(!seen[at]&&(movement.cells[at]&0xb1d)){seen[at]=1;queue.push_back(at);}}}
    return std::nullopt;
}
// 4BC930 scans the eight cells around the target ore for an already
// working figure of the same type; an occupied deposit triggers a retry.
inline std::optional<bool> originalFigureIronOreBusy(const OriginalFigureUpdateContext& c,size_t ore){
    if(c.cellHeads.size()!=51984 || ore>=51984)return std::nullopt;
    for(int d:{-228,-227,1,229,228,227,-1,-229}){const int64_t cell=int64_t(ore)+d;if(cell<0||cell>=51984)return std::nullopt;
        size_t slot=c.cellHeads[size_t(cell)];std::set<size_t> seen;
        while(slot){if(!seen.insert(slot).second)return std::nullopt;const auto other=c.figures.find(slot);
            if(other==c.figures.end())return std::nullopt;
            if(other->second.type==42 && other->second.action==8)return true;slot=other->second.next;}}
    return false;
}
struct OriginalStoneSearchResult {
    std::optional<std::pair<int16_t,int16_t>> target;
};
// 4AF0D0 and 4D41AF search the same four stone priorities. The final
// search accepts exposed distance-100 stone. Invalid input is distinct
// from an exhausted search, which has a normal building/worker outcome.
template<class GetFigure>
inline std::optional<OriginalStoneSearchResult> originalFigureStoneSource(
    const std::vector<uint32_t>& terrain,const OriginalFigurePassability& movement,const std::vector<uint8_t>& roads,
    unsigned side,uint32_t crop,const std::vector<uint16_t>& heads,GetFigure get,int16_t x,int16_t y){
    if(!side||side>228||crop!=((228-side)/2)*229||terrain.size()!=51984||!movement.fullMovementMasks||
       movement.cells.size()!=51984||roads.size()!=51984||heads.size()!=51984||x<0||y<0||x>=int(side)||y>=int(side))return std::nullopt;
    constexpr int around[]={-228,-227,1,229,228,227,-1,-229};
    constexpr unsigned minimum[]={254,99,0,99};
    const unsigned middle=(side-1)/2;
    for(unsigned pass=0;pass<4;++pass){
        std::vector<uint8_t> candidates(51984);size_t count=0;
        for(unsigned row=0;row<side;++row){
            const unsigned inset=row<=middle?middle-row:row-middle-1;
            const unsigned end=2*middle+2-inset;
            for(unsigned col=inset;col<end;++col){
                const size_t cell=crop+row*228+col;
                if(cell>=terrain.size())return std::nullopt;
                const unsigned distance=roads[cell];
                if(!(terrain[cell]&0x20000)||(terrain[cell]&0x80000)||distance<minimum[pass])continue;
                // 4BCFC0 requires eight stone neighbors at 255. At 0
                // and sheltered 100, 4B5EE0 counts neighbors <= distance.
                bool eligible=true;
                if(distance==255||distance==0||(distance==100&&pass!=3)){
                    for(int d:around){
                        const int64_t next=int64_t(cell)+d;
                        if(next<0||next>=51984)return std::nullopt;
                        if(distance==255 ? !(terrain[size_t(next)]&0x20000) : roads[size_t(next)]>distance){
                            eligible=false;break;
                        }
                    }
                }
                if(!eligible)continue;
                size_t slot=heads[cell];std::set<size_t> visited;
                while(slot){
                    if(slot>=2000||!visited.insert(slot).second)return std::nullopt;
                    const auto* f=get(slot);if(!f)return std::nullopt;
                    if(f->type==42)break;
                    slot=f->next;
                }
                if(slot)continue;
                candidates[cell]=1;
                if(++count>512)return std::nullopt; // Larger lists require the original batched search.
            }
        }
        if(!count)continue;
        const size_t start=crop+size_t(y)*228+size_t(x);
        std::vector<uint8_t> seen(51984);std::vector<size_t> queue{start};seen[start]=1;
        for(size_t i=0;i<queue.size();++i){
            const size_t cell=queue[i];
            if(candidates[cell]){
                const size_t at=cell-crop;
                return OriginalStoneSearchResult{std::pair<int16_t,int16_t>{int16_t(at%228),int16_t(at/228)}};
            }
            // Stone uses 5AFFE0 -> 5AFE70, with N/E/S/W and mask B9C.
            for(int d:{-228,1,228,-1}){
                const int64_t n=int64_t(cell)+d;if(n<0||n>=51984)return std::nullopt;
                const size_t next=size_t(n);
                if(!seen[next]&&(movement.cells[next]&0xb9c)){seen[next]=1;queue.push_back(next);}
            }
        }
    }
    return OriginalStoneSearchResult{};
}
// 4D4496 allocates a bulk cart, invokes its updater once, then attaches it
// to the quarryman as action18. All effects remain in the figure candidate.
inline bool originalFigureQuarryCreateCart(OriginalFigure& worker,OriginalFigureUpdateContext& c,
    const std::map<uint32_t,const SG3Archive*>& archives){
    if(!c.services||!c.services->allocationSerial||!c.speechCounters||!c.speechCounts||
       !c.speechCounts->at(254)||!c.cropBase||c.cellHeads.size()!=51984||c.quarryRoadDistance.size()!=51984||
       c.terrain.size()!=51984||worker.cell>=51984||c.quarryRoadDistance[worker.cell]!=255)return false;
    size_t slot=0;for(unsigned attempt=0;attempt<6&&!c.freeSlots.empty();++attempt){const auto next=c.freeSlots.front();c.freeSlots.erase(c.freeSlots.begin());
        if(attempt==5)break;if(next&&next<2000&&!c.figures.at(next).alive){slot=next;break;}}
    if(!slot)return false; // Allocator exhaustion has a separate original continuation.
    OriginalFigure cart;cart.slot=slot;cart.type=19;cart.alive=1;cart.progress=20;cart.direction=4;
    cart.x=cart.priorX=cart.homeX=cart.destinationX=worker.x;cart.y=cart.priorY=cart.homeY=cart.destinationY=worker.y;cart.cell=worker.cell;
    cart.subX=originalFigureWord(20*worker.x);cart.subY=originalFigureWord(20*worker.y);
    cart.allocationSerial=uint16_t((*c.services->allocationSerial)++);cart.allocationPhase=cart.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*c.services)&3);
    auto& speech=c.speechCounters->at(254);const uint32_t next=uint32_t(speech)+1u;speech=next>INT32_MAX?int32_t(int64_t(next)-4294967296LL):int32_t(next);
    cart.action=17;cart.subtype=20;cart.owner=worker.owner;cart.leaderLink=int16_t(worker.slot);cart.amount=800;
    c.figures.at(slot)=cart;c.primaryImageInputs.erase(slot);auto& head=c.cellHeads[worker.cell];
    if(!head)head=uint16_t(slot);else{size_t tail=head;std::set<size_t> seen;
        while(c.figures.at(tail).next){if(!seen.insert(tail).second)return false;tail=c.figures.at(tail).next;}
        c.figures.at(tail).next=uint16_t(slot);if(tail==worker.slot)worker.next=uint16_t(slot);}
    c.figures.at(worker.slot)=worker;c.allocatedSlots.insert(slot);c.allocationEvents.push_back({slot,cart.allocationSerial});
    ++c.allocationCount;c.highestLiveSlot=std::max(c.highestLiveSlot,slot);
    const auto initialized=originalGoodsFirstUpdate(cart,archives,&c,c.terrain[cart.cell]);
    if(!initialized.state||!initialized.services||!initialized.freeSlots)return false;
    c.figures.at(slot)=*initialized.state;for(const auto& write:initialized.linkedWrites)c.figures.at(write.first)=write.second;
    if(initialized.cellHeads)c.cellHeads=*initialized.cellHeads;
    c.services=initialized.services;c.buildings=initialized.buildings;c.goods=initialized.goods;
    c.freeSlots=*initialized.freeSlots;c.crtRandom=initialized.crtRandom;c.crtRandomCalls=initialized.crtRandomCalls;
    c.allocatedSlots=initialized.allocatedSlots;c.highestLiveSlot=initialized.highestLiveSlot;c.allocationEvents=initialized.allocationEvents;
    c.allocationCount=initialized.allocationCount;c.buildingAllocationCount=initialized.buildingAllocationCount;
    c.speechCounters=initialized.speechCounters;c.figures.at(slot).action=18;
    if(!c.quarryExtractions)c.quarryExtractions=std::make_shared<std::vector<std::pair<int16_t,int16_t>>>();
    else if(c.quarryExtractions.use_count()!=1)c.quarryExtractions=std::make_shared<std::vector<std::pair<int16_t,int16_t>>>(*c.quarryExtractions);
    c.quarryExtractions->emplace_back(worker.x,worker.y);c.quarryRoadDistance[worker.cell]=100;
    return true;
}
// 4D43D4 and 4D45A2 share the blocked-route and retirement branches.
inline bool originalMinerRouteFailure(OriginalFigure& miner,OriginalFigureUpdateContext& context){
    if(miner.direction==10){
        miner.alive=2;
        return true;
    }
    if(miner.direction!=9)return false;
    if(miner.route>0){
        if(!context.services||size_t(miner.route)>=context.services->routeOwners.size())return false;
        auto& owner=context.services->routeOwners[size_t(miner.route)];
        if(owner==int(miner.slot))owner=0;
        miner.route=0;
    }
    miner.direction=miner.previousDirection;
    return true;
}
// 4D4010: an iron miner waits at its road for the first ten ticks.
// 4BC850 -> 4BC9B0 selects an unoccupied mature tree, then 5AE970
// floods movement mask B1D in N/E/S/W order. nullopt means invalid input;
// an empty result means the original found no reachable tree.
inline std::optional<std::optional<std::pair<int16_t,int16_t>>> originalFigureMatureTree(
    const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(!c.activeSide||!c.cropBase||!c.passability||!c.passability->fullMovementMasks||
       c.passability->cells.size()!=51984||c.terrain.size()!=51984||c.quarryRoadDistance.size()!=51984||
       c.cellHeads.size()!=51984||!*c.activeSide||*c.activeSide>228||
       *c.cropBase!=((228-*c.activeSide)/2)*229||f.x<0||f.y<0||
       f.x>=int(*c.activeSide)||f.y>=int(*c.activeSide))return std::nullopt;
    std::vector<size_t> candidates;const unsigned middle=(*c.activeSide-1)/2;
    const size_t start=*c.cropBase+size_t(f.y)*228+size_t(f.x);
    const auto search=[&]()->std::optional<std::pair<int16_t,int16_t>>{
        std::vector<uint8_t> eligible(51984),seen(51984);for(size_t cell:candidates)eligible[cell]=1;
        std::vector<size_t> queue{start};seen[start]=1;
        for(size_t i=0;i<queue.size();++i){const size_t cell=queue[i];if(eligible[cell]){
                const size_t at=cell-*c.cropBase;return std::pair<int16_t,int16_t>{int16_t(at%228),int16_t(at/228)};}
            for(int d:{-228,1,228,-1}){const int64_t next=int64_t(cell)+d;if(next<0||next>=51984)continue;
                if(!seen[size_t(next)]&&(c.passability->cells[size_t(next)]&0xb1d)){
                    seen[size_t(next)]=1;queue.push_back(size_t(next));}}}return std::nullopt;};
    for(unsigned y=0;y<*c.activeSide;++y){const unsigned inset=y<=middle?middle-y:y-middle-1;
        for(unsigned x=inset;x<2*middle+2-inset;++x){const size_t cell=*c.cropBase+y*228+x;
            if(!(c.terrain[cell]&1)||(c.terrain[cell]&0x80000)||c.quarryRoadDistance[cell]!=255)continue;
            size_t slot=c.cellHeads[cell];std::set<size_t> seen;bool occupied=false;
            while(slot){if(slot>=2000||!seen.insert(slot).second)return std::nullopt;
                const auto it=c.figures.find(slot);if(it==c.figures.end())return std::nullopt;
                if(it->second.type==41){occupied=true;break;}slot=it->second.next;}
            if(!occupied)candidates.push_back(cell);
            // 4BCC21: 554C00 returns the 4000-slot building registry size.
            // Search each 3999-candidate batch before scanning later cells.
            if(candidates.size()==3999){const auto found=search();if(found)return found;candidates.clear();}
        }}
    if(!candidates.empty()){const auto found=search();if(found)return found;}
    return std::optional<std::pair<int16_t,int16_t>>{};
}
// 0x4000004 water cells are the raft's only sailing surface: 0x4BA9E0 picks
// the berth at the quay's footprint edge and 0x4BAB00 the live fish targets.
inline bool originalRaftWaterCell(const std::vector<uint32_t>& terrain,uint32_t cell){
    return cell<terrain.size()&&(terrain[cell]&0x4000004u)&&!(terrain[cell]&8u);
}
// HYPOTHESIS(player-fishing-quay-water-route): 0x4E47A0's water step is not
// fully traced, so the port joins berth and fish spot with the same
// 0x4000004 lake cells the berth search uses. Returns cells after `from`.
inline std::vector<uint32_t> originalRaftWaterPath(const std::vector<uint32_t>& terrain,
    uint32_t from,uint32_t to){
    std::vector<uint32_t> path;
    if(terrain.size()!=51984||from>=51984||to>=51984)return path;
    if(!originalRaftWaterCell(terrain,from)||!originalRaftWaterCell(terrain,to))return path;
    std::vector<int> previous(51984,-2);std::vector<size_t> queue{from};previous[from]=-1;
    constexpr int offsets[]={-228,1,228,-1};
    for(size_t at=0;at<queue.size()&&previous[to]==-2;++at)
        for(int delta:offsets){const int64_t next=int64_t(queue[at])+delta;
            if(next<0||next>=51984||previous[size_t(next)]!=-2||
               !originalRaftWaterCell(terrain,uint32_t(next)))continue;
            previous[size_t(next)]=int(queue[at]);queue.push_back(size_t(next));}
    if(previous[to]==-2)return path;
    for(int cell=int(to);cell>=0&&cell!=int(from);cell=previous[size_t(cell)])path.push_back(uint32_t(cell));
    std::reverse(path.begin(),path.end());return path;
}
// 0x4CFBC0: the Fishing Quay's raft figure.
// Proven: action6 waits 51 ticks (`cmp word [esi+3e],0x33`) then picks the
// next 0x4BAB00 fish target and enters action7; action8's 0x4CFEEE tiers are
// 408/816/1224/1632/2040 ticks for staffing100/75/50/25/1%, and completion
// writes owner word +0x40=100 (0x4CFEEC) before returning to action6.
// HYPOTHESIS(player-fishing-quay-raft): the voyage itself runs one 0x4000004
// water cell per update and the return leg is action9 rather than the
// untraced 0x4CFB70 return route.
inline OriginalFigureFirstUpdate originalRaftFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,
    uint32_t terrainFlags=0){
    (void)terrainFlags;
    OriginalFigureFirstUpdate out;out.updaterVA=0x4cfbc0;out.status=OriginalFigureUpdateStatus::GoodsSearch;
    if(!context||!context->buildings||!context->figures.count(saved.slot)||!context->cropBase||
       context->terrain.size()!=51984||context->cellHeads.size()!=51984)return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end()||owner->second.type!=31)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.movementMode=3;f.hidden=0;
    if(owner->second.alive!=1){f.alive=2;out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;}
    const auto* ownerLink=&owner->second;
    if(saved.action!=6&&saved.action!=7&&saved.action!=8&&saved.action!=9){
        if(saved.action==4||saved.action==5)return out;
        f.action=6;f.counter=10;
    }
    const auto cellAt=[&](int x,int y)->uint32_t{return uint32_t(int64_t(*context->cropBase)+x+228LL*y);};
    const auto stepTo=[&](uint32_t next)->bool{
        const int nx=int((next-*context->cropBase)%228),ny=int((next-*context->cropBase)/228);
        f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;
        f.x=int16_t(nx);f.y=int16_t(ny);
        const int dx=nx-int(f.priorX),dy=ny-int(f.priorY);
        constexpr int vx[]={0,1,1,1,0,-1,-1,-1},vy[]={-1,-1,0,1,1,1,0,-1};
        for(unsigned n=0;n<8;++n)if(vx[n]==dx&&vy[n]==dy){f.previousDirection=f.direction;f.direction=uint8_t(n);break;}
        return originalFigureRelink(f,next,local);};
    const auto water=[&](uint32_t cell){return originalRaftWaterCell(context->terrain,cell);};
    if(f.action==6){ // 0x4CFDA1: 51-tick wait, then the next fish target.
        f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>=51){
            f.counter=0;f.frame=0;
            const auto home=cellAt(f.homeX,f.homeY);
            uint32_t best=51984;size_t bestLength=SIZE_MAX;
            for(const auto& spot:context->figures){
                const auto& other=spot.second;
                if(other.alive!=1||other.type!=1||other.effectKind!=13)continue;
                const auto target=uint32_t(other.cell);
                if(!water(target))continue;
                const auto path=originalRaftWaterPath(context->terrain,home,target);
                if(path.empty()||path.size()>=bestLength)continue;
                best=target;bestLength=path.size();
            }
            // No 0x4BAB00 target this cycle: stay berthed and try again.
            if(best>=51984)f.counter=0;
            else{
            f.action=7;f.destinationX=int16_t((best-*context->cropBase)%228);f.destinationY=int16_t((best-*context->cropBase)/228);
            }
        }
    }else if(f.action==7||f.action==9){
        const auto destination=cellAt(f.action==7?f.destinationX:f.homeX,f.action==7?f.destinationY:f.homeY);
        const auto here=cellAt(f.x,f.y);
        if(!water(here)||!water(destination))return out;
        if(here==destination){
            if(f.action==7){f.action=8;f.counter=0;}
            else {f.action=6;f.counter=0;f.destinationX=f.homeX;f.destinationY=f.homeY;}
        }else{
            const auto path=originalRaftWaterPath(context->terrain,here,destination);
            if(path.empty())return out;
            if(!stepTo(path.front()))return out;
        }
    }else if(f.action==8){ // 0x4CFEEE: staff-tiered harvest.
        const auto required=context->buildingEmployment.find(31);
        if(required==context->buildingEmployment.end()||required->second<=0)return out;
        const int percent=int(ownerLink->workers)*100/int(required->second);
        const int threshold=percent>=100?408:percent>=75?816:percent>=50?1224:percent>=25?1632:2040;
        f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>=threshold){
            auto& building=local.buildings->at(size_t(f.owner));
            building.raftLoad=int16_t(100); // 0x4CFEEC owner+0x40=100
            // 0x4CFB70 picks the return route home, so the berth is the
            // target as soon as the load word is written.
            f.action=9;f.counter=0;f.frame=0;
            f.destinationX=f.homeX;f.destinationY=f.homeY;
        }
    }
    auto draw=f;
    const uint32_t code=f.action==8?0x4ca9:(f.action==5||f.action==6||f.action==10?0x4caa:0x4ca8);
    const bool advance=f.action==7||f.action==9;
    if(f.action==6)draw.frame=0;
    if(!originalFigureWriteWalkingImage(draw,code,archives,context->view,advance,false,true)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    f.image=draw.image;if(advance)f.frame=draw.frame;
    originalFigurePublishWrites(out,f,*context,local);
    return out;
}
inline OriginalFigureFirstUpdate originalWoodcutterFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags=0,
    uint8_t* treeAvailability=nullptr){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d3710;out.status=OriginalFigureUpdateStatus::GoodsSearch;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));if(owner==context->buildings->end())return out;
    auto f=saved;f.movementMode=3;f.hidden=0;
    if(owner->second.alive!=1){f.alive=2;out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;}
    if(owner->second.type!=38)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();
    bool exhaustedTrees=false;
    if(f.action==4){ // 4D3780 -> 4E6470, then the 4C3B death image.
        originalFigureCorpseCountdown(f);
    }else if(f.action!=6&&f.action!=7&&f.action!=8&&f.action!=9){
        if(f.action==5)return out;
        f.action=6;f.counter=10;
    }else if(f.action==6){
        f.counter=originalFigureWord(int(f.counter)-1);f.frame=0;
        if(f.counter<=0){
            if(!treeAvailability)return out;
            // 4BC9D7 skips the entire search when the shared D62438 flag is clear.
            if(!*treeAvailability)f.alive=2;
            else {
                const auto target=originalFigureMatureTree(f,local);if(!target)return out;
                if(*target){f.action=7;f.destinationX=(*target)->first;f.destinationY=(*target)->second;}
                else {f.alive=2;exhaustedTrees=true;}
            }
        }
    }else if(f.action==8){
        f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>408){
            if(f.cell>=51984||local.quarryRoadDistance.size()!=51984||local.feature.size()!=51984)return out;
            if(!local.treeExtractions)local.treeExtractions=std::make_shared<std::vector<size_t>>();
            else if(local.treeExtractions.use_count()!=1)local.treeExtractions=std::make_shared<std::vector<size_t>>(*local.treeExtractions);
            local.treeExtractions->push_back(f.cell);local.quarryRoadDistance[f.cell]=0;
            f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
            f.subtype=(local.feature[f.cell]&2)?1:0;
        }
        if(f.frame==11&&!originalFigureCrtRandomNext(local)){out.status=OriginalFigureUpdateStatus::CrtRandomRequired;return out;}
    }else {
        const auto speed=context->modelSpeeds.find(41);if(speed==context->modelSpeeds.end())return out;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.direction==8){
            if(f.action==9){auto& building=local.buildings->at(size_t(f.owner));
                building.hunterReturnGoods=originalFigureWord(int(building.hunterReturnGoods)+(f.subtype?20:25));
                f.alive=2;f.direction=f.previousDirection;
            }else{
                if(f.cell>=51984||local.quarryRoadDistance.size()!=51984||local.cellHeads.size()!=51984)return out;
                bool busy=false;size_t slot=local.cellHeads[f.cell];std::set<size_t> seen;
                while(slot){if(!seen.insert(slot).second)return out;const auto other=local.figures.find(slot);
                    if(other==local.figures.end())return out;
                    if(slot!=f.slot&&other->second.type==41&&other->second.action==8){busy=true;break;}slot=other->second.next;}
                f.action=local.quarryRoadDistance[f.cell]==255&&!busy?8:6;
                f.counter=0;f.direction=f.previousDirection;
            }
        }else if(f.direction==9){
            if(f.route>0){if(!local.services||size_t(f.route)>=local.services->routeOwners.size())return out;
                if(local.services->routeOwners[size_t(f.route)]==int(f.slot))local.services->routeOwners[size_t(f.route)]=0;f.route=0;}
        }else if(f.direction==10){f.action=4;if(saved.action==7)f.counter=0;}
        else if(f.direction>10)return out;
    }
    auto draw=f;const bool advance=f.action==7||f.action==8||f.action==9;
    const uint32_t code=f.action==8?0x4c3a:f.action==9?0x4c39:0x4c38;
    if(f.action==4){const auto group=originalFigureImageGroup(0x4c3b,archives);
        if(!group||group->second->animationSpriteCount<1||f.counter<0)return out;
        draw.image=group->first+unsigned(std::min(int(f.counter)/2,int(group->second->animationSpriteCount)-1));
    }else{
        if(f.action==6)draw.frame=0;
        if(!originalFigureWriteWalkingImage(draw,code,archives,context->view,advance,false,true)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }
    f.image=draw.image;if(advance)f.frame=draw.frame;originalFigurePublishWrites(out,f,*context,local);
    if(exhaustedTrees)*treeAvailability=0; // 4BCDF7, after all candidate batches fail.
    return out;
}
inline OriginalFigureFirstUpdate originalIronMinerFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags=0){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d4010;out.status=OriginalFigureUpdateStatus::GoodsSearch;
    if(!context||!context->buildings)return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end())return out;
    // 4D4047/4D404F set these bytes before 4D4062 checks the owner.
    // 4D4259 retires the worker immediately, before movement or drawing.
    if(owner->second.alive!=1){
        auto f=saved;
        f.movementMode=3;
        f.hidden=0;
        f.alive=2;
        out.state=f;
        out.status=OriginalFigureUpdateStatus::Computed;
        return out;
    }
    if((saved.action!=6&&saved.action!=7&&saved.action!=8&&saved.action!=9)||saved.counter<0)return out;
    if(owner->second.type==36){ // 4D40EF: quarrymen use movement mode 11 and image group 4CAC.
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
        f.movementMode=11;f.hidden=0;
        if(f.action==6){f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>10){
            if(!context->activeSide||!context->cropBase||!context->passability||!context->models.count(42))return out;
            const auto get=[&](size_t slot)->const OriginalFigure*{const auto it=context->figures.find(slot);return it==context->figures.end()?nullptr:&it->second;};
            const auto source=originalFigureStoneSource(context->terrain,*context->passability,context->quarryRoadDistance,
                *context->activeSide,*context->cropBase,context->cellHeads,get,f.x,f.y);if(!source)return out;
            if(!source->target){ // 4D4259 retires the worker after the last failed search.
                f.alive=2;out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;
            }
            f.action=7;f.destinationX=source->target->first;f.destinationY=source->target->second;
            f.home=int16_t(context->models.at(42)[8]);f.variant=0; // 4EB9C0 and the zero low word of 0x20000.
            const auto group=originalFigureImageGroup(0x4cac,archives);if(!group||group->second->animationSpriteCount<1)return out;
            f.frame=group->second->animationSpriteCount>1?1:0;
        }}else if(f.action==7){
            const auto speed=context->modelSpeeds.find(42);if(speed==context->modelSpeeds.end())return out;
            const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);if(!moved.state){out.status=moved.status;return out;}
            f=*moved.state;
            if(f.direction==8){ // 4D4302/4D6B60 checks this cell, unlike the adjacent iron-ore check.
                if(f.cell>=local.cellHeads.size())return out;size_t slot=local.cellHeads[f.cell];std::set<size_t> seen;bool busy=false;
                while(slot){if(!seen.insert(slot).second)return out;const auto other=local.figures.find(slot);
                    if(other==local.figures.end())return out;
                    if(slot!=f.slot&&other->second.type==42&&other->second.action==8){busy=true;break;}slot=other->second.next;}
                if(busy){f.action=6;f.counter=0;} // 4D43C5 retries.
                else {
                    // HYPOTHESIS(stone-arrival-scratch): shared 10C72AC/A8
                    // still hold the selected destination when this worker arrives.
                    if(!context->stoneArrivalDestinationHypothesis||f.x!=f.destinationX||f.y!=f.destinationY)return out;
                    f.action=8;f.counter=0;f.direction=0; // 5B2910 returns 0 for identical coordinates.
                }
            }else if(f.direction>8&&!originalMinerRouteFailure(f,local))return out;
            if(f.action!=6){const auto group=originalFigureImageGroup(f.action==8?0x4cad:0x4cac,archives);
                if(!group||group->second->animationSpriteCount<1)return out;
                f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));}
        }else if(f.action==9){ // 4D4575 checks the entry direction before 4D45CF can move.
            if(f.direction==8){
                auto& quarry=local.buildings->at(size_t(f.owner));
                if(quarry.hunterReturnGoods==0){
                    quarry.hunterReturnGoods=800;
                    f.alive=2;
                }else{
                    // 4D4587 resets the frame before the shared action-9 animation.
                    f.frame=0;
                }
            }else if(f.direction>8){
                if(!originalMinerRouteFailure(f,local))return out;
            }else{
                if(f.direction>7)return out;
                const auto speed=context->modelSpeeds.find(42);
                if(speed==context->modelSpeeds.end())return out;
                const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
                if(!moved.state){out.status=moved.status;return out;}
                f=*moved.state;
            }
            const auto group=originalFigureImageGroup(0x4cac,archives);if(!group||group->second->animationSpriteCount<1)return out;
            f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
        }else if(f.action==8){
            if(f.counter>=2040){
                if(!originalFigureQuarryCreateCart(f,local,archives))return out;
                f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
            }
            f.counter=originalFigureWord(int(f.counter)+1);
            if(f.frame==1&&!originalFigureCrtRandomNext(local)){out.status=OriginalFigureUpdateStatus::CrtRandomRequired;return out;}
            const auto group=originalFigureImageGroup(f.action==8?0x4cad:0x4cac,archives);if(!group||group->second->animationSpriteCount<1)return out;
            f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
        }else return out;
        if(!originalFigureWriteWalkingImage(f,f.action==8?0x4cad:0x4cac,archives,context->view,false,false)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(owner->second.type!=40&&!originalDynastyMine(owner->second.type))return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.movementMode=3;f.hidden=0;
    if(f.action==6){f.counter=originalFigureWord(int(f.counter)+1);f.frame=0;
    if(f.counter>10){
        if(!context->activeSide||!context->cropBase||!context->passability)return out;
        const auto get=[&](size_t slot)->const OriginalFigure*{const auto it=context->figures.find(slot);return it==context->figures.end()?nullptr:&it->second;};
        const auto source=originalFigureIronSource(context->terrain,*context->passability,context->elevation,*context->activeSide,
            *context->cropBase,context->cellHeads,get,f.x,f.y,originalOreTerrain(owner->second.type));
        if(!source){
            if(!originalDynastyMine(owner->second.type))return out;
            f.alive=2;originalFigurePublishWrites(out,f,*context,local);return out;
        }
        f.action=7;f.destinationX=source->x;f.destinationY=source->y;f.home=source->oreX;f.variant=source->oreY;
        const auto group=originalFigureImageGroup(0x4c30,archives);if(!group||group->second->animationSpriteCount<1)return out;
        f.frame=group->second->animationSpriteCount>1?1:0;
    }}else if(f.action==8){
        f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>408){f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;}
        if(f.frame==1&&!originalFigureCrtRandomNext(local)){out.status=OriginalFigureUpdateStatus::CrtRandomRequired;return out;}
        const uint32_t code=f.action==8?0x4c32:0x4c31;
        const auto group=originalFigureImageGroup(code,archives);if(!group||group->second->animationSpriteCount<1)return out;
        f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
        if(!originalFigureWriteWalkingImage(f,code,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }else{
        if(f.action==9&&f.direction==8){ // 4D4590 returns 25 iron to the owner.
            if(!local.buildings)return out;auto& building=local.buildings->at(size_t(f.owner));
            building.hunterReturnGoods=originalFigureWord(int(building.hunterReturnGoods)+25);f.alive=2;
            const auto group=originalFigureImageGroup(0x4c31,archives);if(!group||group->second->animationSpriteCount<1)return out;
            f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
            if(!originalFigureWriteWalkingImage(f,0x4c31,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
            originalFigurePublishWrites(out,f,*context,local);return out;
        }
        if(f.action==9&&f.direction>8){
            if(!originalMinerRouteFailure(f,local))return out;
        }else{
            const auto speed=context->modelSpeeds.find(42);if(speed==context->modelSpeeds.end())return out;
            const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);if(!moved.state){out.status=moved.status;return out;}
            f=*moved.state;
            if(f.action==7&&f.direction>8&&!originalMinerRouteFailure(f,local))return out;
        }
        if(f.action==7&&f.direction==8){ // 4D4319: no other miner may already be working beside this deposit.
            if(!context->activeSide||!context->cropBase||f.home<0||f.variant<0||
               f.home>=int(*context->activeSide)||f.variant>=int(*context->activeSide)||local.cellHeads.size()!=51984)return out;
            const size_t ore=*context->cropBase+size_t(f.variant)*228+size_t(f.home);
            const auto occupied=originalFigureIronOreBusy(local,ore);if(!occupied)return out;
            if(*occupied){ // 4D43C5 retries source selection after ten ticks.
                f.action=6;f.counter=0;
            }else{
                f.action=8;f.counter=0;f.direction=originalFigureAttackDirection(f.x,f.y,f.home,f.variant);
                const auto group=originalFigureImageGroup(0x4c32,archives);if(!group||group->second->animationSpriteCount<1)return out;
                f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
                if(!originalFigureWriteWalkingImage(f,0x4c32,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
                originalFigurePublishWrites(out,f,*context,local);return out;
            }
        }
        const uint32_t code=f.action==9?0x4c31:0x4c30;
        const auto group=originalFigureImageGroup(code,archives);if(!group||group->second->animationSpriteCount<1)return out;
        if(f.action!=6)f.frame=uint8_t((unsigned(f.frame)+1)%unsigned(group->second->animationSpriteCount));
        auto draw=f;if(f.action==6)draw.frame=0; // 4D484E uses the base image without changing the saved frame.
        if(!originalFigureWriteWalkingImage(draw,code,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=draw.image;originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(!originalFigureWriteWalkingImage(f,0x4c30,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
inline bool originalFigureMeleeStep(OriginalFigure&,OriginalFigureUpdateContext&,uint32_t);
inline OriginalFigureFirstUpdate originalHunterFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d2f10;out.status=OriginalFigureUpdateStatus::CombatRouteAndTarget;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end()||(owner->second.alive!=1&&owner->second.alive!=3))return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.movementMode=3;f.freeMovement=f.hidden=0;
    uint32_t code=0;
    // 4D2FB3/4D2FC7 use the common melee and death updates. 4D355A
    // selects an image using the action *after* the update. When the
    // hunt resumes it uses the walking frame until the next prey check.
    if(f.action==4||f.action==5){
        if(f.action==4)originalFigureCorpseCountdown(f);
        else if(!originalFigureMeleeStep(f,local,terrainFlags))return out;
        code=f.action==5||f.action==13||f.action==16?0x4ec0:f.action==7?0x4ebf:f.action==10?0x4ec2:0x4ebe;
        if(!(f.action==4?originalFigureWriteDeathImage(f,0x4ec3,archives):
             originalFigureWriteWalkingImage(f,code,archives,context->view,true,true,true))){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }else if(f.action==6){f.counter=originalFigureWord(int(f.counter)-1);f.direction=f.previousDirection;
        if(f.counter<=0){const auto prey=originalFigureHunterPrey(f,local);if(!prey)return out;
            if(*prey){auto& p=local.figures.at(*prey);f.destinationX=p.x;f.destinationY=p.y;f.target=int16_t(*prey);p.flags120|=2;p.linkedBuilding=unsigned(f.owner);f.action=7;}
            else {f.action=11;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                if(f.x==f.destinationX&&f.y==f.destinationY){f.hidden=1;f.alive=2;}}
            if(f.route>0){if(f.route>=1000||!local.services)return out;if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        if(!originalFigureWriteWalkingImage(f,f.action==7?0x4ebf:0x4ebe,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }else if(f.action==13){const auto model=context->models.find(40);const auto group=originalFigureImageGroup(0x4ec0,archives);
        if(model==context->models.end()||model->second[7]==INT32_MIN||!group)return out;
        f.counter=originalFigureWord(int(f.counter)-1);
        if(f.counter<model->second[7]-group->second->animationSpriteCount-8)f.action=7;
        //4D3320 changes action and jumps straight to image selection; the
        //action-7 target validation is reached on the following update.
        if(!originalFigureWriteWalkingImage(f,f.action==7?0x4ebf:0x4ec0,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }else if(f.action==8){f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>12){if(!local.services||f.route<0||f.route>=1000)return out;
            f.action=10;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
            if(!originalFigureWriteWalkingImage(f,0x4ec2,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}}
        else {const auto group=originalFigureImageGroup(0x4ec1,archives);if(!group||f.counter<0){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
            f.image=group->first+unsigned(f.counter);}
    }else if(f.action==12){f.counter=originalFigureWord(int(f.counter)-1);f.hidden=1;
        if(f.counter<1){f.action=6;f.frame=0;code=0x4ebe;}else code=0x4ebe;
        if(f.action==12){auto draw=f;draw.frame=0;if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.image=draw.image;}
        else if(!originalFigureWriteWalkingImage(f,code,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }else if(f.action==7||f.action==9||f.action==10||f.action==11){
        bool nearby=false;
        if(f.action==7){const auto target=context->figures.find(size_t(f.target));const auto model=context->models.find(40);
            if(target==context->figures.end())return out;
            const auto& t=target->second;
            if(t.alive!=1||t.action==4||t.action==10||t.type<75||t.type>77){ //4D3101..312E ->4D32A4
                f.action=6;f.counter=0;
                if(!originalFigureWriteWalkingImage(f,0x4ebe,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
                originalFigurePublishWrites(out,f,*context,local);return out;}
            if(model==context->models.end()||model->second[6]==INT32_MIN)return out;
            const int distance=std::max(std::abs(int(f.x)-t.x),std::abs(int(f.y)-t.y));
            if(!t.hidden&&distance<=model->second[6]){f.counter=originalFigureWord(int(f.counter)-1);if(f.counter<=0){
                    out.status=OriginalFigureUpdateStatus::Projectile;
                    if(model->second[7]==INT32_MIN)return out;
                    const auto allocation=originalFigureHunterProjectile(f,t.x,t.y,local);
                    if(allocation!=OriginalFigureUpdateStatus::Computed){out.status=allocation;return out;}
                    f.direction=originalFigureAttackDirection(f.x,f.y,t.x,t.y);f.action=13;f.counter=originalFigureWord(model->second[7]);f.frame=0;
                    auto& prey=local.figures.at(size_t(f.target));prey.previousAction=prey.action;prey.action=18;
                    prey.direction=originalFigureAttackDirection(prey.x,prey.y,f.x,f.y);prey.counter=100;
                    if(f.route>0){if(!local.services||f.route>=1000)return out;
                        if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;} //4D31DC->4D3519.
                    f.next=local.figures.at(f.slot).next;
                    if(!originalFigureWriteWalkingImage(f,0x4ec0,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
                    originalFigurePublishWrites(out,f,*context,local);return out;}}
            nearby=distance<=2;code=nearby?0x4ec0:0x4ebf;
        }else code=f.action==10?0x4ec2:0x4ebe;
        const auto speed=context->modelSpeeds.find(40);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        if(!nearby){const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!movement.state){out.status=movement.status;return out;}f=*movement.state;}
        if(f.action==11&&f.frame==12){ //4D3440: search before the animation advances.
            const auto prey=originalFigureHunterPrey(f,local,100);if(!prey)return out;
            if(*prey){auto& p=local.figures.at(*prey);f.destinationX=p.x;f.destinationY=p.y;f.target=int16_t(*prey);
                p.flags120|=2;p.linkedBuilding=unsigned(f.owner);f.action=7;f.counter=0;code=0x4ebf;
                if(f.route>0){if(!local.services||f.route>=1000)return out;if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}}
        if(saved.action==11&&f.direction==8){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}f.alive=2;f.counter=0;}
        // 4D3416 and 4D3515 both send a blocked homeward route to 4E8A30.
        else if((saved.action==10||saved.action==11)&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if((f.direction==9||f.direction==8)&&f.action==7){ //4D3249/4D3299:retarget a still-qualified prey after route end.
            const auto target=local.figures.find(size_t(f.target));if(target==local.figures.end()||!local.services)return out;
            f.destinationX=target->second.x;f.destinationY=target->second.y;
            if(f.route>0){if(f.route>=1000)return out;if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.action==9&&f.direction==8){ //4D3360..33EC:collect only the still-present action10 animal on this cell.
            const auto prey=local.figures.find(size_t(f.target));
            if(!f.target||prey==local.figures.end()||!prey->second.alive||prey->second.cell!=f.cell||prey->second.action!=10){f.action=6;f.counter=20;}
            else {prey->second.alive=2;f.action=8;f.counter=0;}
            if(f.action==8){const auto group=originalFigureImageGroup(0x4ec1,archives);if(!group)return out;f.image=group->first;
                originalFigurePublishWrites(out,f,*context,local);return out;}
        }
        else if(f.action==10&&f.direction==8){ //4D3408:common+72 receives50 before dispatcher removal.
            auto& b=local.buildings->at(size_t(f.owner));if(b.type!=0x21)return out;
            b.hunterReturnGoods=originalFigureWord(int(b.hunterReturnGoods)+50);f.alive=2;}
        else if(f.direction==10)f.alive=2;
        else if(f.direction>=8)return out;
        if(nearby){auto draw=f;draw.frame=0;if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}f.image=draw.image;}
        else if(!originalFigureWriteWalkingImage(f,code,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }else return out;
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 4E6457 calls 4E5A60 with the third argument zero. The admitted pairs
// across types 15..17, 29, 72 and 76 use model columns 2 and 3;
// health is column 1. 54B930 returns -1 even with both formations present.
// 4EA090/4EA1D0's sound calls do not advance saved/CRT RNG or alter figures.
inline bool originalFigureMeleeHit(OriginalFigure& attacker,OriginalFigure& defender,OriginalFigureUpdateContext& context){
    const bool wildlife=originalFigureSalamanderPheasantPair(attacker.type,defender.type);
    if((!originalFigureWatchPair(attacker.type,defender.type)&&!originalFigureHunterMuggerPair(attacker.type,defender.type)&&!wildlife)||
        attacker.alive!=1||defender.alive!=1||
        !context.soundEffectsEnabled||!context.services)return false;
    if(wildlife){
        if(attacker.formation<0||attacker.formation>=100||defender.formation<0||defender.formation>=100)return false;
    }else if(attacker.formation||defender.formation)return false;
    const auto attack=context.models.find(attacker.type),defense=context.models.find(defender.type);
    if(attack==context.models.end()||defense==context.models.end()||attack->second[2]==INT32_MIN||
        defense->second[1]==INT32_MIN||defense->second[3]==INT32_MIN)return false;
    const auto signed32=[](uint32_t bits){return bits>INT32_MAX?int64_t(bits)-4294967296LL:int64_t(bits);};
    const auto product=signed32(uint32_t(attack->second[2])*uint32_t(defense->second[3]));
    const auto raw=signed32(uint32_t(attack->second[2])-uint32_t(product/20));
    defender.damage+=uint32_t(std::max<int64_t>(0,raw));
    if(signed32(defender.damage)>defense->second[1]){ // 4E5C89 signed strict comparison.
        // HYPOTHESIS(salamander-combat-formation-morale): 552060's
        // immediate gather and +2C morale loss, and the 5521D0 kill tally,
        // do not feed back into the bound animal actions. The scheduled
        // formation pass still updates membership and damage.
        defender.flags120|=0x10;defender.action=4;defender.counter=0;
    }
    return true;
}
//4E5A60 Hunter->Pheasant only;5E3400 admits action10 and4E5BEA
//does not filter it.54B930 is an executable stub returning-1,
//so neither formation relation modifier applies.4EA090/4EA1D0 reach5C4D00 with
//categories6/5.5C4D00..5C4EA1 reads existing10C7138 for playback variation,
//writes only audio request1156D78..88 and calls762884 (Miles sample state).
//Neither gate value advances saved/CRT RNG or writes figure/building state.
inline bool originalFigureHunterImpact(OriginalFigure& hunter,OriginalFigure& prey,OriginalFigureUpdateContext& context){
    if(hunter.type!=40||prey.type!=76||prey.alive!=1||prey.action==4||
        !context.soundEffectsEnabled||!context.services)return false;
    const auto attack=context.models.find(40),defense=context.models.find(76);
    if(attack==context.models.end()||defense==context.models.end()||attack->second[2]==INT32_MIN||
        defense->second[1]==INT32_MIN||defense->second[3]==INT32_MIN)return false;
    const auto signed32=[](uint32_t bits){return bits>INT32_MAX?int64_t(bits)-4294967296LL:int64_t(bits);};
    const auto product=signed32(uint32_t(defense->second[3])*uint32_t(attack->second[2]));
    const auto raw=signed32(uint32_t(attack->second[2])-uint32_t(product/20));
    prey.damage+=uint32_t(std::max<int64_t>(0,raw));
    if(prey.damage>uint32_t(defense->second[1])){ //4E5C01 unsigned strict comparison.
        prey.action=10;hunter.action=9;hunter.destinationX=prey.x;hunter.destinationY=prey.y;
        if(hunter.route>0){if(hunter.route>=1000)return false;
            if(context.services->routeOwners[hunter.route]==int(hunter.slot))context.services->routeOwners[hunter.route]=0;hunter.route=0;}}
    return true;
}
//5E6200 type54 Hunter shooter branch. Building impact switch5E646A has
//no type40 case; an occupied cell also bypasses the final lifetime clamp.
inline OriginalFigureFirstUpdate originalProjectileFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context){
    OriginalFigureFirstUpdate out;out.updaterVA=0x5e6200;out.status=OriginalFigureUpdateStatus::Projectile;
    if(!context||!context->animationFlags||!context->models.count(40)||!context->figures.count(saved.slot)||saved.type!=54||saved.owner<=0||
        !context->services||context->buildingOwners.size()!=51984)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;const auto shooter=local.figures.find(size_t(f.owner));
    if(shooter==local.figures.end()||shooter->second.type!=40||shooter->second.alive==2||f.home<0)return out;
    const int range=local.models.at(40)[6];if(range==INT32_MIN||range<1)return out;
    f.home=originalFigureWord(int(f.home)+1);if(f.home>10*(3*range/4))f.alive=2;
    f.freeMovement=1;bool arrived=false;
    for(unsigned n=0;n<7;++n){const auto moved=originalFigureFreeStepCandidate(f,local);if(!moved)return out;f=moved->first;
        if(moved->second){arrived=true;break;}}
    if(f.cell>=51984)return out;
    if(arrived){ //5E34D0 has no soldier in this bounded cell;5E3400 first eligible candidate.
        std::set<size_t> seen;
        const auto soldier=[](unsigned type){return (type>=58&&type<=62)||type==78;}; // 4E2560
        //The soldier query precedes the ordinary query even when an animal is
        //earlier in the cell list. Prove that whole query empty before impact.
        for(size_t slot=local.cellHeads[f.cell];slot;){const auto it=local.figures.find(slot);
            if(it==local.figures.end()||!seen.insert(slot).second)return out;
            const auto& other=it->second;
            if(other.action!=4&&!other.hidden&&soldier(other.type))return out;
            slot=other.next;}
        seen.clear();
        for(size_t slot=local.cellHeads[f.cell];slot;){const auto it=local.figures.find(slot);
            if(it==local.figures.end()||!seen.insert(slot).second)return out;
            const auto& other=it->second;
            if(other.action!=4&&!soldier(other.type)&&other.type!=0&&other.type!=1&&other.type!=2&&other.type!=4&&other.type!=5&&other.type!=9&&other.type!=52&&other.type!=54){
                // 5E6326 checks only the first ordinary target. 4E54D7 reads
                // 84E578[shooter category][target category], zero for 2 vs
                // 0..2. 5E633F still permits an animal hit. Hero formations
                // use a separate gate at 4E5394.
                const auto otherModel=local.models.find(other.type);
                if(!originalFigureWildlifeType(other.type)&&other.type!=79&&
                   local.models.at(40)[0]==2&&otherModel!=local.models.end()&&
                   otherModel->second[0]>=0&&otherModel->second[0]<=2)break;
                if(other.type!=76||other.hidden||!originalFigureHunterImpact(local.figures.at(size_t(f.owner)),local.figures.at(slot),local))return out;
                auto& prey=local.figures.at(slot);
                if(!prey.attackerCount){prey.attackerCount=1;prey.attackers[0]=f.owner;}
                if(prey.formation){if(prey.formation<0||prey.formation>=100)return out;
                    auto& formation=local.services->formationImpacts[size_t(prey.formation)];formation.alert=6;formation.source=f.formation;}
                f.alive=2;++f.projectileHits;break; //40E630(18) is an executable stub.
            }
            slot=other.next;}
        if(!local.buildingOwners[f.cell])f.home=std::max<int16_t>(f.home,int16_t(10*(3*range/4)-10));} //5E658F:Hunter40 has4E2510=false.
    //5E670F default shooter40:32-direction code1C6D;secondary1C6C
    //uses a copy of the already advanced primary counter.
    const auto group=originalFigureImageGroup(0x1c6d,archives),secondary=originalFigureImageGroup(0x1c6c,archives);
    if(!group||!secondary)return out;
    const auto phase=originalFigureAdvanceFrame(f.frame,group->second->animationSpriteCount,group->second->animationSpeedId,100,*context->animationFlags);
    if(!phase)return out;f.frame=phase->counter;
    const auto secondaryPhase=originalFigureAdvanceFrame(f.frame,secondary->second->animationSpriteCount,secondary->second->animationSpeedId,100,*context->animationFlags);
    if(!secondaryPhase)return out;if(!arrived)f.attackFrame=secondaryPhase->counter;
    auto images=originalFigureUpdateImageState(local);auto input=originalFigureImageInputs(f);
    const auto primary=figureImage(input,archives,0,context->view,std::nullopt,&images);
    const auto cargo=figureSecondaryImage(input,archives,context->view,&images);
    if(primary.status!=OriginalFigureImageStatus::Selected||cargo.status!=OriginalFigureImageStatus::Selected)return out;
    f.image=primary.image;f.secondaryImage=arrived?0:cargo.image;originalFigurePublishWrites(out,f,*context,local);return out;
}
//4C0760 reads four half-open month intervals from7AE22C/7AE19C.
//4C1060 maps C3..C7 to rows0..4;4C18C0 maps them to goods7/5/6/3/1.
inline std::optional<bool> originalFigureCropInSeason(unsigned type,int32_t month){
    if(type==26)return (month>=2&&month<4)||(month>=5&&month<7)||(month>=8&&month<10);
    if(type==27)return month>=1&&month<6;
    if(type==28)return (month>=3&&month<5)||(month>=6&&month<8); // row8, 7AE1/7AE22C
    if(type==0xc2)return month>=3&&month<8; //row5,7AE27C/7AE1EC.
    if(type<0xc3||type>0xc7)return std::nullopt;
    constexpr int starts[5]={2,6,5,7,4},ends[5]={6,10,9,11,8};
    return month>=starts[type-0xc3]&&month<ends[type-0xc3];
}
//42D790 reads ascending pool slots, invokes+C0=4C1770 on live records;
//4C5A60->4C5AD0->5F01F0 appends at vector end. No building update runs
//between this load reconstruction and the explicitly supplied figure passes.
inline std::optional<size_t> originalFigureSupplierCrop(const OriginalFigure& f,const OriginalFigureUpdateContext& context){
    if(!context.buildings)return std::nullopt;
    const auto owner=context.buildings->find(size_t(f.owner));if(owner==context.buildings->end())return std::nullopt;
    const auto compatible=[&](unsigned type){return originalOrchardShed(owner->second.type)?type==unsigned(owner->second.type-211):owner->second.type==0xc0?type==0xc2:type>=0xc3&&type<=0xc7;};
    bool reciprocal=false;for(const auto& e:*context.buildings)if(e.second.alive==1&&compatible(e.second.type)&&
        e.second.primaryFigure==int(f.slot))reciprocal=true;
    if(!reciprocal)return size_t(0);
    if(!context.crops||context.terrain.size()!=51984)return std::nullopt;
    constexpr unsigned goods[5]={7,5,6,3,1};
    for(const auto& e:*context.buildings){const auto& b=e.second;
        if(b.alive!=1||!compatible(b.type))continue;
        if(b.cell>=51984)return std::nullopt;
        if((context.terrain[b.cell]&0x100)||context.crops->unavailable[b.type==0x1c?12:b.type==0xc2?19:goods[b.type-0xc3]]||
            !b.destinationEnabled||context.crops->disabled[b.type]||b.primaryFigure!=int(f.slot))continue;
        const auto season=originalFigureCropInSeason(b.type,context.crops->month);
        if(!season)return std::nullopt;
        //4C2C70 tests the FIRST qualifying candidate's calendar, not a
        //calendar-filtered vector search. An out-of-season first returns home.
        return *season?e.first:size_t(0);
    }
    return size_t(0);
}
enum class OriginalMarketPickup {Unsupported,Completed,ClockMismatch};
// An empty second mill cannot participate in the supplier choice.
// Preserve strict handling of unknown inventory and competing suppliers.
inline bool originalPotentialFoodMill(const OriginalFigureBuildingLink& m){
    return m.type==53&&(m.alive==1||m.alive==3)&&(!m.storage||
        std::any_of(m.storage->begin(),m.storage->end(),[](const auto& bay){
            return bay.resource>=1&&bay.resource<=9&&bay.amount;
        }));
}
inline OriginalMarketPickup originalFigureMarketFoodPickup(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.buildings||!c.goods||!c.services||!c.services->allocationSerial||!c.speechCounters||!c.speechCounts||
        !c.stallParents.count(size_t(f.owner))||f.marketPickupCount||f.marketPickupAmounts[0]||f.threat!=0||
        f.threatDistance!=UINT32_MAX||f.herdTarget!=UINT32_MAX||f.herdDistance!=UINT32_MAX)return OriginalMarketPickup::Unsupported;
    auto market=c.buildings->find(c.stallParents.at(size_t(f.owner)));auto source=c.buildings->find(size_t(f.delivery));
    if(market==c.buildings->end()||source==c.buildings->end()||source->second.type!=53||
        !((market->second.type==59&&market->second.marketFoodPolicy&&*market->second.marketFoodPolicy>=1&&
           *market->second.marketFoodPolicy<=3)||(market->second.type==60&&market->second.marketFoodPolicy==5))||
        !market->second.marketFoodGrade||!market->second.marketStorage||
        !source->second.storage||!market->second.storagePolicy||*market->second.storagePolicy>=c.goods->policies.size())return OriginalMarketPickup::Unsupported;
    // HYPOTHESIS(common-market-food-floor): manual p.62 and default pairs
    // (1,3)/(1,5). Only admit raised floors at a single stocked unseasoned
    // mill. Do not rank alternative mills or change grand-market orders.
    const int minimum=*market->second.marketFoodGrade;
    // HYPOTHESIS(common-market-food-cap): the desired grade is a ceiling,
    // not a second minimum. The existing selection loop already caps it.
    const auto desired=*market->second.marketFoodPolicy;
    if(minimum<1||minimum>desired)return OriginalMarketPickup::Unsupported;
    if((minimum!=1||desired<3)&&(market->second.type!=59||source->second.alive!=1||
        std::any_of(c.buildings->begin(),c.buildings->end(),[&](const auto& row){
            return row.first!=source->first&&originalPotentialFoodMill(row.second);
        })))return OriginalMarketPickup::Unsupported;
    // Without either seasoning, 5558D0 uses the basic-food totals from
    // 555E40. Grade five always requires at least one seasoning.
    std::array<unsigned,8> amounts{};
    for(const auto& bay:*source->second.storage){
        if(bay.resource==0||bay.resource>9||!bay.amount)continue;
        if(bay.resource>=8||c.goods->unavailable[bay.resource])return OriginalMarketPickup::Unsupported;
        // Re-evaluate the order on arrival, before ranking distinct foods.
        // The market receives mixed cargo (28), not the held ingredient.
        if(cityFoodStockpiled(c.foodStockpiles,bay.resource))continue;
        if(bay.amount>10000-amounts[bay.resource])return OriginalMarketPickup::Unsupported;
        amounts[bay.resource]+=bay.amount;
    }
    int64_t room=c.goods->policies[*market->second.storagePolicy].limit[28];
    for(const auto& bay:*market->second.marketStorage)if(bay.resource==28)room-=bay.amount;
    if(room<100)return OriginalMarketPickup::Unsupported;
    const unsigned request=unsigned(std::min<int64_t>(1000,room))/100*100; // 546590
    auto ranked=amounts;
    std::sort(ranked.begin(),ranked.end(),std::greater<unsigned>());
    unsigned selectedGrade=0,selectedAmount=0;
    const unsigned maximum=std::min<unsigned>(4,*market->second.marketFoodPolicy);
    for(unsigned grade=unsigned(minimum);grade<=maximum;++grade){
        // 555E40 offers the smallest of the richest distinct foods times
        // their count. 555330 replaces the first feasible grade only if a
        // higher grade offers strictly more than one third of the request.
        const unsigned offered=ranked[grade-1]*grade;
        if(offered>=100&&(!selectedGrade||offered>request/3)){
            selectedGrade=grade;
            selectedAmount=std::min({offered,request,600u});
        }
    }
    if(!selectedGrade)return OriginalMarketPickup::Unsupported;
    const unsigned loads=selectedAmount/selectedGrade/100;
    if(!loads)return OriginalMarketPickup::Unsupported;
    // 5557D0 fills equal shares in resource order after rounding down.
    std::vector<std::pair<unsigned,unsigned>> foods;
    for(unsigned resource=1;resource<amounts.size()&&foods.size()<selectedGrade;++resource)
        if(amounts[resource]>=loads*100)foods.emplace_back(resource,loads);
    const auto count=c.speechCounts->at(260);if(!count||count>INT32_MAX)return OriginalMarketPickup::Unsupported;
    size_t leader=f.slot;
    unsigned pickedAmount=0;
    for(const auto& [resource,loads]:foods){const auto remaining=originalFigureStorageWithdraw(source->second,resource,loads*100,true,*c.goods);
        if(!remaining||*remaining)return OriginalMarketPickup::Unsupported;
        pickedAmount+=loads*100;
        for(unsigned n=0;n<loads;++n){size_t slot=0;
            for(unsigned attempt=0;attempt<6&&!c.freeSlots.empty();++attempt){const auto candidate=c.freeSlots.front();c.freeSlots.erase(c.freeSlots.begin());
                if(attempt==5)break;if(candidate&&candidate<2000&&!c.figures.at(candidate).alive){slot=candidate;break;}}
            if(!slot)return OriginalMarketPickup::Unsupported;
            OriginalFigure companion;companion.slot=slot;companion.type=25;companion.alive=1;companion.progress=20;
            companion.x=companion.priorX=companion.homeX=companion.destinationX=f.x;
            companion.y=companion.priorY=companion.homeY=companion.destinationY=f.y;companion.cell=f.cell;
            companion.subX=originalFigureWord(20*f.x);companion.subY=originalFigureWord(20*f.y);
            companion.owner=f.owner;companion.leaderLink=int16_t(leader);companion.resource=28;companion.subtype=uint8_t(selectedGrade);
            companion.allocationSerial=uint16_t((*c.services->allocationSerial)++);
            companion.allocationPhase=companion.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*c.services)&3);
            //546A40 samples after the allocation and its constructor RNG.
            uint32_t clock=0;if(c.marketClockReads){if(c.marketClockCursor>=c.marketClockReads->size())return OriginalMarketPickup::ClockMismatch;
                clock=c.marketClockReads->at(c.marketClockCursor++);}
            else if(c.marketClockSample)clock=c.marketClockSample();else return OriginalMarketPickup::ClockMismatch;
            const uint32_t seed=clock+uint32_t(leader+slot)*16u;
            companion.variant=int16_t(((seed*1664525u+1013904223u)>>4)%5);
            auto& speech=c.speechCounters->at(260);const uint32_t next=uint32_t(speech)+1u;
            speech=next>INT32_MAX?int32_t(int64_t(next)-4294967296LL):int32_t(next);
            c.figures.at(slot)=companion;c.primaryImageInputs.erase(slot);
            size_t tail=c.cellHeads.at(f.cell);if(!tail)c.cellHeads.at(f.cell)=uint16_t(slot);else{std::set<size_t> seen;
                while(c.figures.at(tail).next){if(!seen.insert(tail).second)return OriginalMarketPickup::Unsupported;tail=c.figures.at(tail).next;}
                c.figures.at(tail).next=uint16_t(slot);if(tail==f.slot)f.next=uint16_t(slot);}
            c.allocatedSlots.insert(slot);c.allocationEvents.push_back({slot,companion.allocationSerial});++c.allocationCount;
            c.highestLiveSlot=std::max(c.highestLiveSlot,slot);leader=slot;
        }}
    // Record the foods actually withdrawn. Do not infer a recipe from
    // quality: game and millet can both produce a grade-one delivery.
    uint8_t ingredients=0;
    for(const auto& food:foods)ingredients|=uint8_t(1u<<food.first);
    market->second.marketPendingFoods=ingredients;
    f.marketPickupAmounts[0]=pickedAmount;f.marketPickupSources[0]=uint32_t(f.delivery);f.marketPickupCount=1;
    return OriginalMarketPickup::Completed;
}
// HYPOTHESIS(market-goods-first-category): the type-67/65/68/69 supplier has one
// category-1/2/3/5 request followed by empty entries, as initialized at 540D24.
// 546440/68A0 derive 100-unit loads from market room and source stock.
// Station 7BE7A4 shares warehouse +264=5D4A60 and +298=5D50C0;
// 5DEF20 debits its mode-5 or mode-7 aggregate on each withdrawal.
// verify the complete request array and delivery against the original trace.
inline OriginalMarketPickup originalFigureMarketGoodsPickup(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.buildings||!c.buildings->count(size_t(f.owner)))return OriginalMarketPickup::Unsupported;
    const auto ownerType=c.buildings->at(size_t(f.owner)).type;
    const auto descriptor=originalMarketStallDescriptor(ownerType);
    if(!descriptor||!originalMarketGoodsStall(ownerType))return OriginalMarketPickup::Unsupported;
    const unsigned resource=descriptor->resource,category=descriptor->category;
    if(!c.buildings||!c.goods||!c.services||!c.services->allocationSerial||!c.speechCounters||!c.speechCounts||
       !c.stallParents.count(size_t(f.owner))||f.marketPickupCount||f.marketPickupAmounts[0]||f.threat!=category||
       f.threatDistance!=UINT32_MAX||f.herdTarget!=UINT32_MAX||f.herdDistance!=UINT32_MAX)return OriginalMarketPickup::Unsupported;
    auto market=c.buildings->find(c.stallParents.at(size_t(f.owner)));auto source=c.buildings->find(size_t(f.delivery));
    // HYPOTHESIS(quay-market-supplier): use the same Goods withdrawal for
    // both trading depots already enumerated by the stall's supplier search.
    if(market==c.buildings->end()||source==c.buildings->end()||(market->second.type!=59&&market->second.type!=60)||
       (source->second.type!=54&&!originalBuildingTradingDepot(source->second.type))||
       !market->second.marketStorage||!source->second.storage||!market->second.storagePolicy||
       *market->second.storagePolicy>=c.goods->policies.size()||!c.speechCounts->at(260))return OriginalMarketPickup::Unsupported;
    int stock=0,available=0;for(const auto& bay:*market->second.marketStorage)if(bay.resource==resource)stock+=int(bay.amount);
    for(const auto& bay:*source->second.storage)if(bay.resource==resource)available+=int(bay.amount);
    const int room=int(c.goods->policies[*market->second.storagePolicy].limit[resource])-stock;
    // A hold placed while the buyer was travelling returns it empty via
    // the normal no-load path. Never claw back an already loaded cart.
    const int loads=cityStockpiled(c,resource)||c.goods->unavailable[resource]||room<=0||available<=0?0:
        std::min(std::max(1,room/100),std::min(4,std::max(1,available/100)));
    if(loads){const auto remaining=originalFigureStorageWithdraw(source->second,resource,unsigned(loads*100),true,*c.goods);
        if(!remaining||*remaining)return OriginalMarketPickup::Unsupported;}
    size_t leader=f.slot;
    for(int n=0;n<loads;++n){size_t slot=0;
        for(unsigned attempt=0;attempt<6&&!c.freeSlots.empty();++attempt){const auto candidate=c.freeSlots.front();c.freeSlots.erase(c.freeSlots.begin());
            if(attempt==5)break;if(candidate&&candidate<2000&&!c.figures.at(candidate).alive){slot=candidate;break;}}
        if(!slot)return OriginalMarketPickup::Unsupported;
        OriginalFigure companion;companion.slot=slot;companion.type=25;companion.alive=1;companion.progress=20;
        companion.x=companion.priorX=companion.homeX=companion.destinationX=f.x;
        companion.y=companion.priorY=companion.homeY=companion.destinationY=f.y;companion.cell=f.cell;
        companion.subX=originalFigureWord(20*f.x);companion.subY=originalFigureWord(20*f.y);
        companion.owner=f.owner;companion.leaderLink=int16_t(leader);companion.resource=resource;
        companion.allocationSerial=uint16_t((*c.services->allocationSerial)++);
        companion.allocationPhase=companion.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*c.services)&3);
        uint32_t clock=0;if(c.marketClockReads){if(c.marketClockCursor>=c.marketClockReads->size())return OriginalMarketPickup::ClockMismatch;
            clock=c.marketClockReads->at(c.marketClockCursor++);}
        else if(c.marketClockSample)clock=c.marketClockSample();else return OriginalMarketPickup::ClockMismatch;
        const uint32_t seed=clock+uint32_t(leader+slot)*16u;
        companion.variant=int16_t(((seed*1664525u+1013904223u)>>4)%5);
        auto& speech=c.speechCounters->at(260);const uint32_t next=uint32_t(speech)+1u;
        speech=next>INT32_MAX?int32_t(int64_t(next)-4294967296LL):int32_t(next);
        c.figures.at(slot)=companion;c.primaryImageInputs.erase(slot);
        size_t tail=c.cellHeads.at(f.cell);if(!tail)c.cellHeads.at(f.cell)=uint16_t(slot);else{std::set<size_t> seen;
            while(c.figures.at(tail).next){if(!seen.insert(tail).second)return OriginalMarketPickup::Unsupported;tail=c.figures.at(tail).next;}
            c.figures.at(tail).next=uint16_t(slot);if(tail==f.slot)f.next=uint16_t(slot);}
        c.allocatedSlots.insert(slot);c.allocationEvents.push_back({slot,companion.allocationSerial});++c.allocationCount;
        c.highestLiveSlot=std::max(c.highestLiveSlot,slot);leader=slot;
    }
    f.marketPickupAmounts[0]=uint32_t(loads*100);f.marketPickupSources[0]=uint32_t(f.delivery);f.marketPickupCount=1;
    return OriginalMarketPickup::Completed;
}
//4D2970 ->4E7520 follows the preceding Market companion at distance15.
inline OriginalFigureFirstUpdate originalMarketCompanionFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d2970;out.status=OriginalFigureUpdateStatus::CartLeaderMovement;
    if(!context||saved.leaderLink<=0||!context->figures.count(size_t(saved.leaderLink))||!context->buildings)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    const auto lead=local.figures.at(size_t(f.leaderLink));f.hidden=0;f.movementMode=1;f.secondaryImage=0;
    f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
    // 4D2A4E..4D2A87 checks the leader's action separately from its
    // life state. A struck companion still follows a live buyer this pass.
    if(lead.type==55)return out; // 4D2A28 requires the merchant subtype table.
    const bool validLeader=(lead.type==24||lead.type==25)&&lead.action!=4;
    const bool deliverAfterLoss=!validLeader&&(f.flags120&0x800);
    if(!validLeader&&!deliverAfterLoss)f.alive=2;
    if(lead.alive==1&&!deliverAfterLoss){
        const bool home=f.x==f.homeX&&f.y==f.homeY;bool copyFrame=true;if(home)f.hidden=1;
        if(f.progress==20&&home&&(lead.progress<15||lead.progress==20))copyFrame=false;
        else {int progress=int(lead.progress)-15;if(progress<0)progress+=20;f.progress=uint8_t(progress);}
        if((f.progress==10||f.progress==11)&&(f.x!=lead.x||f.y!=lead.y)){
            if(!local.cropBase||local.terrain.size()!=51984||lead.cell>=51984||
                int64_t(*local.cropBase)+f.x+228LL*f.y!=f.cell||int64_t(*local.cropBase)+lead.x+228LL*lead.y!=lead.cell)return out;
            terrainFlags=local.terrain[lead.cell];if(terrainFlags&(0x800000|0x10000400|0x1000000|4))return out;
            f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;f.x=lead.x;f.y=lead.y;
            if(!originalFigureRelink(f,lead.cell,local))return out;
            f.water=bool(terrainFlags&0x40);if(f.state85==100||f.state85==101)f.drawClass=0;f.state85=f.height=0;}
        if(f.progress<2){f.previousDirection=f.direction;
            f.direction=lead.direction<8?lead.direction:lead.previousDirection<8?lead.previousDirection:f.direction;}
        if(!f.state85){if(f.height)--f.height;else f.hidden=0;}
        else if(f.state85==100||f.state85==101)return out;
        else {--f.state85;if(!f.state85)f.hidden=f.drawClass=0;
            else {const auto approach=[&](){if(f.height<f.cartStyle)++f.height;else if(f.height>f.cartStyle)--f.height;};approach();if(!(terrainFlags&0x800000))approach();}}
        if(copyFrame)f.frame=lead.frame;
    }else {
        // HYPOTHESIS(stall-companion-credit): 4D2AF9 -> 541760 credits
        // the reserved bay; compare full/partial-capacity handling in-game.
        if(!local.stallParents.count(size_t(f.owner))||
           !((f.resource==28&&f.subtype>=1&&f.subtype<=4)||((f.resource==13||f.resource==19||f.resource==22||f.resource==23||f.resource==24||f.resource==25)&&f.subtype==0)))return out;
        auto market=local.buildings->find(local.stallParents.at(size_t(f.owner)));
        if(market==local.buildings->end()||(market->second.type!=59&&market->second.type!=60)||
            !market->second.marketStorage||!market->second.marketGoods)return out;
        // DATA1024 Xia III: after the returning buyer retires, its ramie
        // companion credits an existing bay on the following update.
        // Keep the speculative missing-bay and food paths out of strict play.
        if(context->stallFoodPickupEmptyHypothesis!=true){
            const auto stall=local.buildings->find(size_t(f.owner));
            if(deliverAfterLoss||lead.alive==1||f.resource!=19||market->second.type!=59||
               stall==local.buildings->end()||stall->second.type!=67||stall->second.alive!=1)return out;
            const auto& bays=*market->second.marketStorage;
            const auto reserved=std::find_if(bays.begin(),bays.end(),[](const auto& bay){return bay.resource==19;});
            if(reserved==bays.end()||!reserved->amount||reserved->capacity!=400||reserved->amount>300)return out;
        }
        unsigned foodStock=0;int foodQuality=0;
        if(f.resource==28){if(!market->second.marketQuality||*market->second.marketQuality<0||*market->second.marketQuality>100)return out;
            for(const auto& bay:*market->second.marketStorage)if(bay.resource==28){if(bay.amount>10000||foodStock>10000-bay.amount)return out;foodStock+=bay.amount;}
            // 541760 weights the existing quantity and incoming grade*20;
            // 541730 rounds the positive result to nearest, ties upward.
            foodQuality=int((uint64_t(*market->second.marketQuality)*foodStock+uint64_t(f.subtype)*20*100+(foodStock+100)/2)/(foodStock+100));}
        // HYPOTHESIS(market-goods-companion-credit): a 100-unit goods
        // companion fills a compatible Market compartment, as for food.
        bool credited=false;for(auto& bay:*market->second.marketStorage)if(bay.resource==f.resource&&bay.capacity>=100&&bay.amount<=bay.capacity-100){bay.amount+=100;credited=true;break;}
        if(!credited&&(f.resource==13||f.resource==19||f.resource==22||f.resource==23||f.resource==24||f.resource==25))for(auto& bay:*market->second.marketStorage)if(!bay.resource&&bay.capacity>=100){bay.resource=f.resource;bay.amount=100;credited=true;break;}
        if(!credited)return out;
        if(f.resource==28){
            *market->second.marketQuality=foodQuality;
            market->second.marketServedFoods=market->second.marketPendingFoods;
        }
        *market->second.marketGoods+=100;f.alive=2;
    }
    if(lead.hidden||f.direction>=8)f.hidden=1; //4D2B1F reads leader+6F.
    if(f.variant<0||f.variant>4)return out;
    const uint32_t walkGroup=0x4e2e + 2u*unsigned(f.variant);
    // 4D2BA4..4D2BB8 selects the paired group plus one, at counter/2.
    if(!(f.action==4?originalFigureWriteDeathImage(f,walkGroup+2,archives):
                     originalFigureWriteWalkingImage(f,walkGroup,archives,context->view))){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//4D1810: stall supplier's outward and homeward road journeys. The transfer
//at 4E3C70 remains an atomic refusal until its market writes are bound.
inline OriginalFigureFirstUpdate originalStallSupplierFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d1810;out.status=OriginalFigureUpdateStatus::SupplierArrival;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end()||!originalMarketStallDescriptor(owner->second.type)||
       owner->second.alive!=1||owner->second.stallSupplier!=int(saved.slot))return out;
    const auto model=context->models.find(24);const auto speed=context->modelSpeeds.find(24);
    if(model==context->models.end()||model->second[15]==INT32_MIN||speed==context->modelSpeeds.end())return out;
    if(saved.action!=4&&saved.action!=6&&saved.action!=7)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.movementMode=1;f.freeMovement=0;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;
    const uint32_t walkingGroup=originalMarketStallDescriptor(owner->second.type)->walkingGroup;
    if(f.action==4){ // 4D190E and 4D19CE: the stall descriptor supplies the base image group.
        originalFigureCorpseCountdown(f);
        if(!originalFigureWriteDeathImage(f,walkingGroup+1,archives)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.action==6){const auto dest=local.buildings->find(size_t(f.delivery));
        if(dest==local.buildings->end()||dest->second.alive!=1)return out;}
    const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
    if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
    if(f.action==6&&f.direction==8){
        if(context->stallFoodPickupEmptyHypothesis!=true||!local.services||f.route<0||f.route>=1000)return out;
        const auto sourceType=local.buildings->at(size_t(f.delivery)).type;
        OriginalFigureCandidate pickup(local);auto loaded=f;
        const auto picked=owner->second.type==66&&sourceType==53?originalFigureMarketFoodPickup(loaded,pickup.get()):
            originalMarketGoodsStall(owner->second.type)&&
            (sourceType==54||originalBuildingTradingDepot(sourceType))?
            originalFigureMarketGoodsPickup(loaded,pickup.get()):OriginalMarketPickup::Unsupported;
        if(picked==OriginalMarketPickup::ClockMismatch||(originalMarketGoodsStall(owner->second.type)&&picked!=OriginalMarketPickup::Completed))return out;
        if(picked==OriginalMarketPickup::Completed){local=std::move(pickup.get());f=loaded;}
        // HYPOTHESIS(stall-food-pickup-empty): unbound food selections find
        // nothing; strict callers retain refusal instead of this fallback.
        f.action=7;f.destinationX=f.homeX;f.destinationY=f.homeY;
        if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
    }else if(f.action==6&&(f.direction==9||f.direction==10))return out;
    if(saved.action==7&&f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
        if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
    else if(saved.action==7&&(f.direction==8||f.direction==10))f.alive=2;
    if(!originalFigureWriteWalkingImage(f,walkingGroup,archives,context->view,false,false)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//0x4CC670 owner-live1 movement, countdown and cited crop delivery writes.
inline OriginalFigureFirstUpdate originalSupplierFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4cc670;out.status=OriginalFigureUpdateStatus::CombatRouteAndTarget;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end())return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.movementMode=17;f.freeMovement=f.hidden=0;
    // 4CC6F9 marks the farmer for retirement before dispatching the current
    // action. 4CCB05 then releases the farm's tending or harvesting count.
    if(owner->second.alive!=1){
        if(!originalCropHold(owner->second.type))return out;
        f.alive=2;
    }
    if(f.action==4){ // 4CC7BB -> 4E6470; the common retirement tail still runs.
        originalFigureCorpseCountdown(f);
    }else if(f.action==7||f.action==9||f.action==11||f.action==13){const auto speed=context->modelSpeeds.find(26);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.action==9&&f.direction>=8){
            if(f.direction==8){f.hidden=1;f.alive=2;}
            else if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
                if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
            else if(f.direction==10)f.alive=2;else return out;
        }
        if(f.action==13&&f.direction>=8){
            if(f.direction==8){ // 4CCC24..CCBF -> CropHold +268 (4C2E50/4C4EE0).
                const auto field=local.buildings->find(size_t(f.delivery));
                if(!originalCropHold(owner->second.type)||field==local.buildings->end()||f.traderSold<=0)return out;
                const auto type=field->second.type;
                if(!originalFigureCropFieldType(type))return out;
                const unsigned resource=originalOrchardField(type)?originalOrchardResource(type):type==194?19:std::array<unsigned,5>{7,5,6,3,1}[type-195];
                auto& hold=local.buildings->at(size_t(f.owner));OriginalStorageCompartment* bay=nullptr;
                bool accepted=true;int stock=0;
                if(hold.type==193){ // 4C5090: matching resource, else the first empty bay.
                    if(!hold.storage||hold.storage->size()!=5)return out;size_t selected=5,empty=5;
                    for(size_t n=0;n<5;++n){const auto& item=hold.storage->at(n);
                        if(item.capacity>INT32_MAX||item.amount>item.capacity)return out;
                        if(item.resource==resource){selected=n;break;}
                        if(!item.resource&&!item.amount&&empty==5)empty=n;}
                    if(selected==5)selected=empty;
                    if(selected==5)accepted=false;
                    else {bay=&hold.storage->at(selected);bay->resource=resource;
                        bay->amount=uint32_t(std::min<int64_t>(bay->capacity,int64_t(bay->amount)+f.traderSold));stock=int(bay->amount);}
                }else {stock=originalFigureWord(int(hold.industryInput)+int(f.traderSold));hold.industryInput=int16_t(stock);}
                int production=f.traderSold;
                if(accepted&&stock>=400){ // 4C2EA9: rank adjacent roads, then allocate a 400-unit cart.
                    const auto road=local.workerRoadExits.find(size_t(f.owner));
                    if(road==local.workerRoadExits.end())return out;
                    if(!road->second){if(!bay)hold.industryInput=400;} // 4C2FA1; multi bay is already clamped.
                    else {
                        if(!local.services||!local.services->allocationSerial||!local.speechCounters||!local.speechCounts||
                           !local.speechCounts->at(254)||!local.cropBase||local.cellHeads.size()!=51984)return out;
                        size_t slot=0;
                        for(unsigned attempt=0;attempt<6&&!local.freeSlots.empty();++attempt){const auto candidate=local.freeSlots.front();local.freeSlots.erase(local.freeSlots.begin());
                            if(attempt==5)break;if(candidate&&candidate<2000&&!local.figures.at(candidate).alive){slot=candidate;break;}}
                        // 4C2EE9 overwrites ESI even on allocation failure; 4C2FA7
                        // reads the resulting figure's +7C for production accounting.
                        if(!local.figures.count(slot))return out;
                        production=local.figures.at(slot).traderSold;
                        if(slot){const auto [x,y]=*road->second;const int64_t cell=int64_t(*local.cropBase)+x+228LL*y;
                            if(cell<0||cell>=51984)return out;
                            OriginalFigure cart;cart.slot=slot;cart.type=19;cart.alive=1;cart.progress=20;cart.direction=4;
                            cart.x=cart.priorX=cart.homeX=cart.destinationX=x;cart.y=cart.priorY=cart.homeY=cart.destinationY=y;cart.cell=uint32_t(cell);
                            cart.subX=originalFigureWord(20*x);cart.subY=originalFigureWord(20*y);
                            cart.allocationSerial=uint16_t((*local.services->allocationSerial)++);
                            cart.allocationPhase=cart.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*local.services)&3);
                            auto& speech=local.speechCounters->at(254);const uint32_t next=uint32_t(speech)+1u;
                            speech=next>INT32_MAX?int32_t(int64_t(next)-4294967296LL):int32_t(next);
                            cart.action=6;cart.subtype=uint8_t(resource);cart.owner=f.owner;cart.counter=30;cart.amount=400;
                            if(originalFigureBulkGoods(cart))cart.action=17;else if(originalFigureSpecialGoods(cart))cart.action=21;
                            if(bay){bay->amount-=400;if(!bay->amount)bay->resource=0;}
                            else hold.industryInput=originalFigureWord(stock-400);hold.primaryFigure=int16_t(slot);
                            local.figures.at(slot)=cart;local.primaryImageInputs.erase(slot);
                            auto& head=local.cellHeads.at(size_t(cell));if(!head)head=uint16_t(slot);else {size_t tail=head;std::set<size_t> seen;
                                while(local.figures.at(tail).next){if(!seen.insert(tail).second)return out;tail=local.figures.at(tail).next;}
                                local.figures.at(tail).next=uint16_t(slot);if(tail==f.slot)f.next=uint16_t(slot);}
                            local.allocatedSlots.insert(slot);local.allocationEvents.push_back({slot,cart.allocationSerial});++local.allocationCount;
                            local.highestLiveSlot=std::max(local.highestLiveSlot,slot);production=cart.traderSold;
                        }
                    }
                }
                if(accepted){auto& produced=local.harvestProductionDelta;
                    if(!produced)produced=std::make_shared<std::vector<std::pair<uint8_t,uint32_t>>>();
                    else if(produced.use_count()!=1)produced=std::make_shared<std::vector<std::pair<uint8_t,uint32_t>>>(*produced);
                    produced->emplace_back(uint8_t(resource),uint32_t(int32_t(production)));}
                f.alive=2;
            }else if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
                if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
            else if(f.direction==10)f.alive=2;else return out;
        }
        if(f.action==7&&f.direction==8){const auto field=local.buildings->find(size_t(f.delivery));
            if(field==local.buildings->end()||!originalFigureCropFieldType(field->second.type)||field->second.cell>=local.terrain.size()){
                out.status=OriginalFigureUpdateStatus::SupplierArrival;return out;}
            //4CC725 resolves delivery+68 into EDI, not the owner. Both crop
            //virtuals+C8 accept -4; assigned fields wait 51 updates unless
            //their terrain has bit100 (4CC936).
            f.action=8;f.counter=field->second.primaryFigure&&!(local.terrain[field->second.cell]&0x100)?51:0;
        }else if(f.action==7&&f.direction>=8){
            // 4CC855..887: an obstructed route is released for retry;
            // an unreachable destination hides and retires the farmer.
            if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
                if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
            else if(f.direction==10){f.hidden=1;f.alive=2;}else return out;
        }
        if(f.action==11&&f.direction==8){ //4CCB70..BD9:CropField +C8(-4) accepts harvesting.
            const auto field=local.buildings->find(size_t(f.delivery));if(field==local.buildings->end()||
                !originalFigureCropFieldType(field->second.type)||field->second.cell>=local.terrain.size()){out.status=OriginalFigureUpdateStatus::SupplierArrival;return out;}
            // 4CCB87..BC0: non-orchard 0.5 * 51 truncates to 25;
            // absent assignment or terrain bit100 cancels the wait.
            f.action=12;f.counter=field->second.primaryFigure&&!(local.terrain[field->second.cell]&0x100)?25:0;}
        else if(f.action==11&&f.direction>=8){
            // 4CCAA4..AD9 and 4CCC4C use the same two route outcomes.
            if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
                if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
            else if(f.direction==10){f.hidden=1;f.alive=2;}else return out;
        }
    }else if(f.action==6||f.action==10){f.hidden=1;f.counter=originalFigureWord(int(f.counter)-1);
        if(f.counter<1){f.counter=0;
            if((owner->second.type!=0xc0&&owner->second.type!=0xc1&&owner->second.type!=0xef)||!owner->second.cropSearchComplete||!owner->second.suppliers){out.status=OriginalFigureUpdateStatus::SupplierSearch;return out;}
            if(f.route>0){if(f.route>=1000||!local.services)return out;
                if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
            if(f.action==10){ //4CCA1F->4C2B20->4C0060 ordered reciprocal harvest-field scan.
                if(!local.crops)return out;size_t selected=0;
                for(const auto& e:*local.buildings){const auto& b=e.second;
                    const bool compatible=owner->second.type==0xef?b.type==0x1c:owner->second.type==0xc0?b.type==0xc2:b.type>=0xc3&&b.type<=0xc7;
                    if(!compatible||b.alive!=1||b.primaryFigure!=int(f.slot)||!b.destinationEnabled)continue;
                    const unsigned resource=b.type==0x1c?12:b.type==0xc2?19:std::array<unsigned,5>{7,5,6,3,1}[b.type-0xc3];
                    if(local.crops->unavailable[resource]||local.crops->disabled[b.type])continue;selected=e.first;break;}
                if(selected){const auto& b=local.buildings->at(selected);f.action=11;f.delivery=int16_t(selected);f.destinationX=b.x;f.destinationY=b.y;}
                else {f.action=f.traderSold>0?13:9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                    auto& count=local.buildings->at(size_t(f.owner)).harvestFarmers;if(!count)return out;*count=std::max(0,*count-1);}
            }else{
            const auto crop=originalFigureSupplierCrop(f,local);if(!crop){out.status=OriginalFigureUpdateStatus::SupplierSearch;return out;}
            if(f.route>0){if(f.route>=1000||!local.services)return out;
                if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
            if(*crop){const auto& selected=local.buildings->at(*crop);f.destinationX=selected.x;f.destinationY=selected.y;
                f.action=7;f.delivery=int16_t(*crop);}
            else {f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;f.action=9;
                auto& count=*local.buildings->at(size_t(f.owner)).suppliers;
                const uint32_t bits=uint32_t(count)-1;count=bits>INT32_MAX?0:int32_t(bits);}}
        }
    }else if(f.action==12){ //4CCC10->4C2FD0->4C1DD0 crop harvest.
        f.counter=originalFigureWord(int(f.counter)-1);if(f.counter<1){const auto field=local.buildings->find(size_t(f.delivery));
            if(field==local.buildings->end()||!originalFigureCropFieldType(field->second.type)||!field->second.cropDelivery||!local.crops||
               local.crops->month<0||local.crops->month>=12){out.status=OriginalFigureUpdateStatus::SupplierArrival;return out;}
            auto& crop=*field->second.cropDelivery;crop.flags|=0x4000;crop.pending=0;
            if(crop.flags&0x8000){if(!crop.progress||!crop.monthly||!crop.harvestYield){out.status=OriginalFigureUpdateStatus::SupplierArrival;return out;}
                crop.flags&=0x7fff;crop.monthly->at(unsigned(local.crops->month))=*crop.harvestYield;
                f.traderSold=originalFigureWord(int(f.traderSold)+int(*crop.harvestYield));crop.progress=0;field->second.primaryFigure=0;}
            f.action=10;}
    }else if(f.action==8){f.counter=originalFigureWord(int(f.counter)-1);
        if(f.counter<1){auto delivery=local.buildings->find(size_t(f.delivery));
            if(delivery==local.buildings->end()||!originalFigureCropFieldType(delivery->second.type)||!delivery->second.cropDelivery){
                out.status=OriginalFigureUpdateStatus::SupplierArrival;return out;}
            delivery->second.cropDelivery->flags|=0x40;delivery->second.primaryFigure=0;delivery->second.cropDelivery->pending=0;f.action=6;}}
    else return out;
    if(f.alive==2){ // 4CCB05..37/4CCED8: retirement debits the task count again.
        auto& hold=local.buildings->at(size_t(f.owner));
        auto& count=f.stationary==2?hold.harvestFarmers:hold.suppliers;
        if(!count)return out;
        const uint32_t bits=uint32_t(*count)-1;*count=bits>INT32_MAX?0:int32_t(bits);
    }
    unsigned base=0x4e65+4*std::min(unsigned(f.variant),3u);
    if(owner->second.type==0xee)base=0x4e7d;else if(owner->second.type==0xef)base=0x4e75;else if(owner->second.type==0xed)base=0x4e79;
    if(!(f.action==4?originalFigureWriteDeathImage(f,base+3,archives):
         originalFigureWriteWalkingImage(f,base+(f.action==8?1:f.action==12||f.action==15?2:0),archives,context->view,true,true,true))){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//48A520->4E7FD0(mode1)->5B0620: first nonempty score<=8/16
//candidate tier,then cardinalB0C flood minimizing path length+twice score.
//The route allocator runs even when all candidates are unreachable.
inline std::optional<size_t> originalFigureMusicVenue(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.buildings)return std::nullopt;
    std::vector<std::pair<size_t,int>> candidates;
    for(int threshold:{8,16}){for(const auto& e:*c.buildings){const auto& b=e.second;
            if((b.type!=71&&b.type!=75)||(f.type==33&&b.type!=75)||(b.alive!=1&&b.alive!=3))continue;
            if(!b.entertainmentRoad||!b.entertainment)return std::nullopt;
            const unsigned kind=f.type==32?0:f.type==33?2:1;
            if(*b.entertainmentRoad&&b.entertainment->at(kind)<=threshold)candidates.emplace_back(e.first,2*b.entertainment->at(kind));}
        if(!candidates.empty())break;}
    if(candidates.empty())return size_t(0);
    if(!c.cropBase||!c.passability||!c.passability->fullMovementMasks||c.passability->cells.size()!=51984||
        !c.services||c.services->directions.size()!=500000||f.effectDraw)return std::nullopt;
    f.route=f.routeCursor=f.routeLength=0;size_t allocated=0;
    for(size_t n=1;n<1000;++n){const auto owner=c.services->routeOwners[n];const auto it=c.figures.find(size_t(owner));
        if(!owner||it==c.figures.end()||it->second.route!=int(n)||it->second.alive!=1){
            if(it!=c.figures.end()&&it->second.route==int(n)&&it->second.alive!=1)it->second.route=0;
            c.services->routeOwners[n]=0;allocated=n;break;}}
    if(!allocated)return size_t(0);
    std::stable_sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){return a.second<b.second;});
    std::vector<size_t> cells;for(const auto& e:candidates){const auto& b=c.buildings->at(e.first);
        const int64_t cell=int64_t(*c.cropBase)+b.roadX+228LL*b.roadY;if(cell<0||cell>=51984)return std::nullopt;cells.push_back(size_t(cell));}
    //The old qsort's equal-key order matters only for duplicate target cells;
    //do not invent that otherwise unobserved tie in this bounded service.
    for(size_t a=0;a<cells.size();++a)for(size_t b=0;b<a;++b)if(cells[a]==cells[b]&&candidates[a].second==candidates[b].second)return std::nullopt;
    if(f.cell>=51984)return std::nullopt;std::vector<int> distance(51984,-1);std::vector<size_t> queue{f.cell};distance[f.cell]=0;
    int best=100000;size_t selected=0;constexpr int offsets[]={-228,1,228,-1};
    for(size_t at=0;at<queue.size();++at){const auto cell=queue[at];
        for(size_t n=candidates.size();n>0;--n)if(cells[n-1]==cell){const int score=distance[cell]+(distance[cell]?1:0)+candidates[n-1].second;
            if(score<best){best=score;selected=candidates[n-1].first;}}
        if(distance[cell]+2+candidates.front().second>best)break;
        for(int delta:offsets){const int64_t next=int64_t(cell)+delta;if(next<0||next>=51984)continue;
            if(distance[size_t(next)]<0&&(c.passability->cells[size_t(next)]&0xb0c)){distance[size_t(next)]=distance[cell]+1;queue.push_back(size_t(next));}}}
    if(!selected)return size_t(0);const auto& b=c.buildings->at(selected);f.destinationX=b.roadX;f.destinationY=b.roadY;
    auto route=originalFigureEngineRoute(*c.passability,f.x,f.y,b.roadX,b.roadY,0xb0c,4);
    if(route&&route->empty())route=originalFigureEngineRoute(*c.passability,f.x,f.y,b.roadX,b.roadY,0xb0c);
    if(!route)return std::nullopt;if(!route->empty()){std::copy(route->begin(),route->end(),c.services->directions.begin()+allocated*500);
        c.services->routeOwners[allocated]=int16_t(f.slot);f.route=int16_t(allocated);f.routeLength=int16_t(route->size());}
    return selected;
}
//0x4D5D00 -> owner virtual+24. Cited owner countdown,roam and return
//branches carry their service callbacks,including MusicSchool venue delivery.
inline OriginalFigureFirstUpdate originalDelegatedFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d5d00;out.status=OriginalFigureUpdateStatus::BuildingVirtualUpdate;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));if(owner==context->buildings->end())return out;
    const auto type=owner->second.type;uint32_t code=0;
    if(owner->second.alive!=1){
        // 51D0C0 calls +240 (416B90 for both clinics) before touching the
        // animation, route or action. Dispatcher cleanup releases the walker.
        if((type==207&&saved.type==30)||(type==208&&saved.type==31)){
            auto retired=saved;retired.alive=2;out.state=retired;out.status=OriginalFigureUpdateStatus::Computed;
        }
        return out;
    }
    if(type==125&&saved.type==27){
        const auto admin=std::find_if(context->buildings->begin(),context->buildings->end(),[](const auto& entry){const auto& b=entry.second;return b.type==209&&(b.alive==1||b.alive==3)&&b.workers>0;});
        if(admin==context->buildings->end()){auto retired=saved;retired.alive=2;out.state=retired;out.status=OriginalFigureUpdateStatus::Computed;return out;}
        // HYPOTHESIS(tax-official-image-era): choose the normal China group;
        // 507DE0's A4F41B alternate group remains unbound.
        code=0x4c41;
    }else     if(type==0xd3&&saved.type==34)code=0x4c67;
    else if(type==0xd4&&saved.type==32)code=0x4c94;
    else if(type==213&&saved.type==33)code=0x4c6b;
    else if(type==0xd0&&saved.type==31)code=0x4c03;
    else if(type==0xcf)code=0x4c1e;else if(type==0xdb)code=0x4c3c;else if(type==0xd7)code=0x4c70;else if(type==0xd6)code=0x4c11;else if((type==0x47||type==75))code=0x4ca0;else return out;
    const bool school=type==0xd3||type==0xd4||type==213;
    const auto model=context->models.find(saved.type);
    if(model==context->models.end()||model->second[15]==INT32_MIN)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.freeMovement=0;f.movementMode=school?18:7;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    f.frame=uint8_t(f.frame+1);if(!school)f.hidden=0;
    if(school&&f.action==4){ // 48AA2F -> 4E6470; 48ACC6 chooses the school death image.
        if(f.frame>11)f.frame=0;
        originalFigureCorpseCountdown(f);
        const auto selection=figureImage(originalFigureImageInputs(f),archives,terrainFlags,context->view,type);
        if(selection.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=selection.image;originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(!school&&f.action==4){
        // 51D138 calls 4E6470. The 51D3AE tail writes only the primary
        // image, using the counter rather than the walking frame or direction.
        const bool supportedOwner=(type==125&&f.type==27)||(type==207&&f.type==30)||
            (type==208&&f.type==31)||((type==214||type==215||type==219)&&f.type==35)||
            ((type==71||type==75)&&f.type==36);
        if(!supportedOwner)return out;
        originalFigureCorpseCountdown(f);
        const auto selection=figureImage(originalFigureImageInputs(f),archives,terrainFlags,context->view,type);
        if(selection.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=selection.image;
        f.secondaryImage=saved.secondaryImage;
        originalFigurePublishWrites(out,f,*context,local);
        return out;
    }
    if(f.action==6){f.counter=originalFigureWord(int(f.counter)-1);f.hidden=1;f.frame=0;
        if(school)f.searchCounter=0;if(f.counter<1){
            // 51D188..198 and 48AA78..87 retire a walker if 4BA580
            // finds no road. Missing probe inputs still refuse the update.
            const auto road=originalFigureMusicRoad(owner->second,local);if(!road)return out;
            if(!*road)f.alive=2;
            else {f.action=7;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                f.roamSteps=0;originalFigureFreeTarget(f);}
        }
    }else if(f.action==7){f.freeMovement=f.hidden=1;if(school)f.movementMode=1;
        const auto moved=originalFigureFreeStepCandidate(f,local);if(!moved)return out;f=moved->first;f.hidden=1;
        if(moved->second){if(!local.buildings)return out;
            if(!school){
                if(type==125||type==0xcf||type==0xd0||type==0xd6||type==0xd7||type==0xdb){if(local.buildingOwners.size()!=51984||f.cell>=51984)return out;
                    if(local.buildingOwners[f.cell]==f.owner)f.alive=2;
                    else {f.action=8;if(!originalFigureBeginRoam(f,local))return out;f.roamSteps=0;}}
                else {f.action=8;if(!originalFigureBeginRoam(f,local))return out;f.roamSteps=0;}} //47 +238=428F00 false.

            else {
            const auto venue=originalFigureMusicVenue(f,local);if(!venue)return out;
            if(!*venue)f.alive=2;else {f.action=8;f.delivery=int16_t(*venue);f.roamSteps=0;}}}
    }else if(school&&f.action==8){f.movementMode=1;f.hidden=0;f.roamSteps=originalFigureWord(int(f.roamSteps)+1);
        if(f.roamSteps>=3200)f.alive=2;
        const auto speed=context->modelSpeeds.find(saved.type);
        if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        // 48A9AE obtains model field8; 48AB7A passes it to 4E47A0.
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.direction==8){const auto venue=local.buildings->find(size_t(f.delivery));if(venue==local.buildings->end()||(venue->second.type!=71&&venue->second.type!=75)||!venue->second.entertainment)return out;
            venue->second.entertainment->at(saved.type==32?0:saved.type==33?2:1)=32;f.alive=2;} // 48ABAB -> 48B710, type32/34.
        else if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.direction==10)f.alive=2;
    }else if(!school&&f.action==8){if(f.roamSteps>=f.roamLimit){ //51D13C..19D still roams after choosing the return road.
            if(type!=125&&type!=0xcf&&type!=0xd0&&type!=0xd6&&type!=0xd7&&type!=0xdb&&type!=0x47&&type!=75)return out;
            const auto road=originalFigureMusicRoad(owner->second,local);if(!road)return out;
            if(!*road)f.alive=2;
            else {if(!local.services||f.route<0||f.route>=1000)return out;
                f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}}
        const auto movement=originalFigureRoamCandidate(f,6,terrainFlags,local);if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
    }else if(!school&&f.action==9){const auto movement=originalFigureFollowRouteCandidate(f,6,terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.direction==8&&(type==125||type==0xcf||type==0xd0||type==0xd6||type==0xd7||type==0xdb||type==0x47||type==75)){
            //47 +23C=48B9B0 returns true for type36;51D31B removes on road arrival.
            if((type==0x47||type==75)&&f.type==36)f.alive=2;
            else {f.action=7;f.destinationX=owner->second.x;f.destinationY=owner->second.y;originalFigureFreeTarget(f);f.roamSteps=0;}}
        else if(f.direction==9||f.direction==10)f.alive=2;
        else if(f.direction>10)return out;
    }else return out;
    if(f.frame>11)f.frame=0;
    if(!originalFigureWriteWalkingImage(f,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// Narrow native adapter derived from two bounded Figure-prefix observations,
// not a proven general original return algorithm. All three candidate origins
// must coincide; no nonzero route is discarded or guessed. Pure route probing
// proves the existing mode18 path can be generated without mutating any pool.
inline std::string originalFigureObservedWellReturnBlocker(const OriginalFigure& f,
    const OriginalFigureUpdateContext& c,bool inFlight=false){
    if(!c.wellReturnObservedHomePolicy.value_or(false))return "policy_disabled";
    if(f.type!=28||!c.buildings)return "owner_context_missing";
    if(f.alive!=1||!f.slot||f.slot>=2000)return "walker_identity_invalid";
    if((inFlight&&f.action!=2)||(!inFlight&&f.action!=1))return "action_unproven";
    const auto owner=c.buildings->find(size_t(f.owner));
    if(f.owner<=0||owner==c.buildings->end()||owner->second.type!=72||owner->second.alive!=1||owner->second.primaryFigure!=int(f.slot))return "owner_primary_mismatch";
    if(!inFlight&&f.route!=0)return "existing_route_unproven";
    if(inFlight&&f.route<0)return "return_route_invalid";
    if(inFlight&&f.route>0&&(!c.services||f.route>=1000||c.services->routeOwners[size_t(f.route)]!=int(f.slot)))return "return_route_owner_mismatch";
    const auto& b=owner->second;
    if(b.roadX!=f.homeX||b.roadY!=f.homeY||f.homeX!=f.roamOriginX||f.homeY!=f.roamOriginY)return "home_origin_owner_road_differ";
    if(inFlight&&(f.destinationX!=f.homeX||f.destinationY!=f.homeY))return "return_destination_differs";
    if(!c.cropBase||!c.activeSide||f.homeX<0||f.homeY<0||unsigned(f.homeX)>=*c.activeSide||unsigned(f.homeY)>=*c.activeSide||c.terrain.size()!=51984||c.buildingOwners.size()!=51984)return "home_outside_map";
    if(f.x<0||f.y<0||unsigned(f.x)>=*c.activeSide||unsigned(f.y)>=*c.activeSide||
       int64_t(f.cell)!=int64_t(*c.cropBase)+f.x+228LL*f.y)return "current_position_invalid";
    if(f.cell>=51984||(c.terrain[f.cell]&0x4c)!=0x40||c.buildingOwners[f.cell])return "current_road_missing";
    const int64_t target=int64_t(*c.cropBase)+f.homeX+228LL*f.homeY;
    if(target<0||target>=51984||(c.terrain[size_t(target)]&0x4c)!=0x40||c.buildingOwners[size_t(target)])return "home_road_missing";
    if(!c.passability||c.passability->spawn.cropBase!=*c.cropBase)return "return_passability_missing";
    if(!inFlight||f.route==0){
        bool reached=false;auto route=originalFigureEngineRoute(*c.passability,f.x,f.y,f.homeX,f.homeY,0x10c,4,&reached);
        if(reached&&route&&route->empty()&&(f.x!=f.homeX||f.y!=f.homeY))route=originalFigureEngineRoute(*c.passability,f.x,f.y,f.homeX,f.homeY,0x10c);
        if(!route||!reached||(route->empty()&&(f.x!=f.homeX||f.y!=f.homeY)))return "home_route_unavailable";
    }
    return {};
}
//0x4D0270/0x4D3A70/0x4D3B50/0x4CD230 bounded owner-valid walk/roam.
// 4AFC50 rejects nonburning targets. 408BC0 is Chebyshev distance, and
// 4E2FCA returns before changing the inspector when the closest target is
// beyond 25. Even a short-list entry that has since gone out cannot qualify.
inline bool originalInspectorOutsideFireRange(const OriginalFigure& inspector,const OriginalFigureUpdateContext& context){
    if(!context.buildings||context.buildingBurning.empty())return false;
    for(const auto& [slot,building]:*context.buildings){
        const int distance=std::max(std::abs(int(inspector.x)-building.x),std::abs(int(inspector.y)-building.y));
        if(distance>25)continue;
        const auto burning=context.buildingBurning.find(slot);
        if(burning==context.buildingBurning.end()||burning->second!=0)return false;
    }
    for(const auto& [slot,burning]:context.buildingBurning)
        if(burning&&!context.buildings->count(slot))return false;
    return true;
}
// 4AFC50 visits the last 4AF9B0 list in order. A returned zero means
// no unassigned eligible fire within the 4E2FCA response radius.
inline std::optional<size_t> originalInspectorFireTarget(const OriginalFigure& inspector,const OriginalFigureUpdateContext& c){
    if(!c.inspectorFireRegistry || !c.inspectorFireFields || !c.buildings)return std::nullopt;
    size_t best=0;int bestDistance=10000;
    for(size_t slot:*c.inspectorFireRegistry){const auto b=c.buildings->find(slot);const auto fields=c.inspectorFireFields->find(slot);
        const auto burning=c.buildingBurning.find(slot);
        if(b==c.buildings->end() || fields==c.inspectorFireFields->end() || burning==c.buildingBurning.end())return std::nullopt;
        if(b->second.alive!=1 || b->second.parent || !burning->second || fields->second.first || !b->second.roadDistance || fields->second.second)continue;
        const int distance=std::max(std::abs(int(inspector.x)-b->second.x),std::abs(int(inspector.y)-b->second.y));
        if(distance<bestDistance){bestDistance=distance;best=slot;}}
    return bestDistance<=25?best:size_t(0);
}
// 4B38C0 first follows +3C parents, then asks +C8(-2) and +C8(0x47).
// With an unlinked record, both answers are false for the cited vtables:
// 427180 (ruins, tower, guild and administrative city 7B4874), 5F0DF0 (camp), 557470
// (ironworks), 5577F0 (stoneworks), and 5D4770 (mill and warehouse). 4CD6F4
// then clears the single record because +3E has no next building.
// HYPOTHESIS(inspector-single-building-extinguish): retain the prior bounded
// house result and apply the same unlinked case to a kiln and a native Well.
// Compare 4B38C0's target and residual burning after each original fire.
inline bool originalInspectorUnlinkedFireTarget(const OriginalFigureBuildingLink& target,bool wellServiceBound){
    const auto type=target.type;
    return !target.parent&&target.nextBuilding&&*target.nextBuilding==0&&
        ((type>=2&&type<=17)||type==35||type==36||type==37||type==38||type==39||type==40||type==41||type==42||
         type==43||type==44||type==45||type==46||type==47||type==48||type==49||type==53||type==54||
         (type==72&&wellServiceBound)||type==124||type==161||type==209||type==226||type==233||type==235||type==236);
}
// HYPOTHESIS(inspector-fire-dispatch): 4E2DA0's represented civilian
// inspector pool is complete; formations/type79 remain explicitly unbound.
inline bool originalInspectorDispatchFire(OriginalFigure& caller,OriginalFigureUpdateContext& c,size_t target){
    if(!c.buildings || !c.inspectorFireFields || !c.services || !c.buildings->count(target) || !c.inspectorFireFields->count(target))return false;
    const auto& site=c.buildings->at(target);size_t chosen=0;int best=INT32_MAX;
    for(const auto& [slot,figure]:c.figures){
        if(figure.alive!=1)continue;if(figure.type==79)return false;
        if(figure.type!=39 || (figure.action!=8 && figure.action!=9))continue;
        const int distance=std::max(std::abs(int(figure.x)-site.roadX),std::abs(int(figure.y)-site.roadY));
        if(distance<best){best=distance;chosen=slot;}}
    if(!chosen)return false;
    auto selected=chosen==caller.slot?caller:c.figures.at(chosen);
    if(selected.route>0){if(selected.route>=1000)return false;
        if(c.services->routeOwners[size_t(selected.route)]==int(chosen))c.services->routeOwners[size_t(selected.route)]=0;
        selected.route=0;}
    caller.searchCounter=0;selected.searchCounter=0;selected.action=10;
    selected.destinationX=site.roadX;selected.destinationY=site.roadY;selected.delivery=int16_t(target);
    c.inspectorFireFields->at(target).second=int16_t(chosen);
    if(chosen==caller.slot)caller=selected;else c.figures.at(chosen)=selected;
    return true;
}
// 4E6280 for the bound civilian and wildlife encounters.
inline bool originalFigureMeleeStep(OriginalFigure& f,OriginalFigureUpdateContext& c,uint32_t terrainFlags){
    if(int8_t(f.progress)<=5){
        ++f.progress;
        if(!originalFigureMoveSubstep(f,terrainFlags,&c))return false;
    }
    if(f.attackerCount>2 || f.combatOpponent<0)return false;
    auto opponent=c.figures.find(size_t(f.combatOpponent));
    if(f.attackerCount&&opponent==c.figures.end())return false;
    const auto boundPair=[&](const OriginalFigure& other){
        return originalFigureWatchPair(f.type,other.type)||originalFigureHunterMuggerPair(f.type,other.type)||
               originalFigureSalamanderPheasantPair(f.type,other.type);
    };
    const auto fighting=[&](){
        return opponent!=c.figures.end()&&opponent->second.alive==1&&opponent->second.action==5;
    };
    bool qualified=false;
    if(f.attackerCount&&opponent->second.alive==1){
        const auto& other=opponent->second;
        if(!boundPair(other))return false;
        qualified=fighting();
        if(originalFigureSalamanderPheasantPair(f.type,other.type)){
            const auto model=c.models.find(f.type),otherModel=c.models.find(other.type);
            if(model==c.models.end()||otherModel==c.models.end())return false;
            const auto hostile=originalFigureWildlifeContact(f,model->second,otherModel->second,c);
            if(!hostile)return false;
            qualified=qualified&&*hostile; // 4E6310 and 4E63AE recheck the ordered relation.
        }
    }
    if(f.attackerCount==2&&!qualified){
        if(f.combatOpponent==f.attackers[0])f.combatOpponent=f.attackers[1];
        else if(f.combatOpponent==f.attackers[1])f.combatOpponent=f.attackers[0];
        opponent=c.figures.find(size_t(f.combatOpponent));
        if(opponent==c.figures.end())return false;
        if(fighting()){
            if(!boundPair(opponent->second))return false;
            f.attackerCount=1;f.attackers={f.combatOpponent,0};
            qualified=true;
        }
    }
    if(!qualified){ // 4E65E0 restores the action and releases only +42.
        if(f.route>0){
            if(f.route>=1000 || !c.services)return false;
            auto& owner=c.services->routeOwners[size_t(f.route)];
            if(owner==int(f.slot))owner=0;
            f.route=0;
        }
        f.action=f.previousAction;f.attackerCount=0;f.attackers={};f.combatOpponent=0;
        return true;
    }
    // 4E5E20 returns zero for these encounters.
    if(++f.attackFrame>=24){
        if(!originalFigureMeleeHit(f,opponent->second,c))return false;
        f.attackFrame=0;
    }
    return true;
}
inline bool originalWatchImage(OriginalFigure& f,const std::map<uint32_t,const SG3Archive*>& archives,unsigned view){
    if(f.action==4)return originalFigureWriteDeathImage(f,0x4c1d,archives);
    if(f.action!=5)return originalFigureWriteWalkingImage(f,0x4c1b,archives,view);
    auto draw=f;
    draw.direction=f.attackDirection;draw.frame=f.attackFrame<12?0:(f.attackFrame-12)/2;
    if(!originalFigureWriteWalkingImage(draw,0x4c1c,archives,view,false,false))return false;
    f.image=draw.image;
    return true;
}
inline OriginalFigureFirstUpdate originalServiceFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.status=OriginalFigureUpdateStatus::CombatRouteAndTarget;
    out.updaterVA=saved.type==23?0x4d0270:saved.type==28?0x4d3a70:saved.type==29?0x4d3b50:0x4cd230;
    if(!context||!context->buildings||!context->figures.count(saved.slot))return out;
    const auto owner=context->buildings->find(size_t(saved.owner));const auto model=context->models.find(saved.type);
    if(owner==context->buildings->end()||model==context->models.end()||model->second[15]==INT32_MIN)return out;
    // HYPOTHESIS(well-return-after-collapse): the risk phase can retire a
    // Well before its patrolling or returning walker runs. The reciprocal primary still
    // identifies its owner, so use the ordinary unlink and route cleanup.
    if(saved.type==28&&(saved.action==1||saved.action==2)&&owner->second.type==72&&owner->second.alive==4&&
       owner->second.primaryFigure==int(saved.slot)&&context->wellRankedReturn==true){
        OriginalFigureCandidate candidate(*context);
        auto retired=saved;retired.alive=2;
        originalFigurePublishWrites(out,retired,*context,candidate.get());return out;
    }
    if(owner->second.alive!=1)return out;
    const auto& secondary=owner->second.secondaryFigures;
    const bool marketAuxiliary=saved.type==23&&std::find(secondary.begin(),secondary.end(),int(saved.slot))!=secondary.end();
    // HYPOTHESIS(inspector-return-after-upgrade): the dispatch gate may close
    // while its existing second inspector is returning. Cleanup still owns +6C.
    const bool inspectorAuxiliary=saved.type==39&&(secondary[1]==int(saved.slot)||
        (owner->second.inspectorSecondary&&secondary[0]==int(saved.slot)));
    if(owner->second.primaryFigure!=int(saved.slot)&&!marketAuxiliary&&!inspectorAuxiliary)return out;
    // These vtables all use0x4295C0/+48; a matching primary+2E proves
    // membership before the optional secondary slots for category2/3.
    const unsigned ownerType=owner->second.type;
    if((saved.type==23&&ownerType!=0x3b&&ownerType!=0x3c)||(saved.type==28&&ownerType!=0x48)||
        (saved.type==29&&ownerType!=0x7f)||(saved.type==39&&ownerType!=0x7c))return out;
    const auto speed=context->modelSpeeds.find(saved.type);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.movementMode=18;f.freeMovement=0;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    //4D3ADD->4E3BE3: Well's common service handler sends every ordinary
    //initial action outside1/2/4/5 to1. The transition does not move or
    //decrement the constructor's counter30; it still increments the frame.
    if(f.type==28&&f.action!=1&&f.action!=2&&f.action!=4&&f.action!=5){
        f.frame=uint8_t(f.frame+1);if(f.frame>=12)f.frame=0;f.action=1;
        if(!originalFigureWriteWalkingImage(f,0x4c55,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.type==39){
        if(f.action==8 || f.action==9){ // 4E2E90 runs before the action switch.
            if(!context->services||!context->services->fireCount){out.status=OriginalFigureUpdateStatus::InspectorFireContext;return out;}
            if(*context->services->fireCount>0){f.searchCounter=uint8_t(f.searchCounter+1);
                if(f.searchCounter>=20 && !originalInspectorOutsideFireRange(f,*context)){
                    const auto target=originalInspectorFireTarget(f,local);
                    if(!target || (*target && !originalInspectorDispatchFire(f,local,*target))){out.status=OriginalFigureUpdateStatus::InspectorFireSearch;return out;}
                }}
        }
        if(f.action==6){ //4CD2F1..302:constructor countdown hides before4BA580 lookup.
            f.hidden=1;f.frame=0;f.counter=originalFigureWord(int(f.counter)-1);
            if(f.counter<=0){const auto road=originalFigureMusicRoad(owner->second,local);if(!road)return out;
                if(!*road)f.alive=2;else {f.action=7;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                    originalFigureFreeTarget(f);f.roamSteps=0;}}
        }else if(f.action==8){
            if(f.roamSteps>=f.roamLimit){ //4CD41A..48D still performs this call's roam step after choosing the owner road.
                const auto road=originalFigureMusicRoad(owner->second,local);if(!road)return out;
                if(!*road)f.alive=2;
                else {f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                    if(f.route>0){if(f.route>=1000||!local.services)return out;
                        if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}}
            f.hidden=0;
            const auto moved=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        }else if(f.action==10){ // 4CD55A: follow the fire target's road in mode zero.
            f.movementMode=0;const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
            if(f.direction==8){f.action=11;f.roamSteps=0;f.counter=36;f.amount=0;f.frame=0;}
            else if(f.direction==9 || f.direction==10)f.alive=2;
            else if(f.direction>7)return out;
        }else if(f.action==11){ // 4CD5BB..67A: face the fire and count the extinguishing animation.
            if(f.delivery<=0 || !local.buildings)return out;
            const auto target=local.buildings->find(size_t(f.delivery));
            const auto burning=local.buildingBurning.find(size_t(f.delivery));
            if(target==local.buildings->end() || burning==local.buildingBurning.end())return out;
            if(target->second.alive!=1 || burning->second==0 ||
               std::max(std::abs(int(f.x)-int(target->second.x)),std::abs(int(f.y)-int(target->second.y)))>=6)f.counter=1;
            const int dx=int(target->second.x)-f.x,dy=int(target->second.y)-f.y;
            f.attackDirection=dx<0?(dy<0?7:dy==0?6:5):dx>0?(dy<0?1:dy==0?2:3):(dy<0?0:dy>0?4:0);
            f.amount=originalFigureWord(int(f.amount)+1);f.counter=originalFigureWord(int(f.counter)-1);
            if(f.counter<=0){
                const auto group=originalFigureImageGroup(0x4c0b,archives);
                if(!group)return out;
                if(f.amount>=int(group->second->animationSpriteCount)){
                    const bool highFire=burning->second>16;
                    if(!local.services)return out;
                    if(!highFire&&!originalInspectorUnlinkedFireTarget(target->second,local.wellRankedReturn==true))return out;
                    const auto road=originalFigureMusicRoad(owner->second,local);if(!road || !*road)return out;
                    if(f.route>0){if(f.route>=1000)return out;
                        if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
                    // 4CD6B1 sets the target itself to 32 and skips the chain.
                    // DATA1024's 40E630(157) returns zero with no side effects.
                    burning->second=highFire?32:0;f.searchCounter=20;
                    f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                }
            }
        }else if(f.action==9){const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
            if(f.direction==8){f.action=7;f.destinationX=owner->second.x;f.destinationY=owner->second.y;
                originalFigureFreeTarget(f);f.roamSteps=0;}
            else if(f.direction==9||f.direction==10)f.alive=2;
            else if(f.direction>7)return out;
        }else if(f.action==7){ //0x4E2E90 has no side effect for action7 at any count.
            f.freeMovement=f.hidden=1;const auto moved=originalFigureFreeStepCandidate(f,local);if(!moved)return out;f=moved->first;
            if(moved->second){ //4CD3E0..408: reaching the owner's occupied cell removes;otherwise begin ordinary roam.
                if(local.buildingOwners.size()!=51984||f.cell>=51984)return out;
                if(local.buildingOwners[f.cell]==f.owner)f.alive=2;
                else {f.action=8;if(!originalFigureBeginRoam(f,local))return out;}}
        }else if(f.action==4){ // 4CD2DD -> 4E6470: mugged corpse countdown.
            originalFigureCorpseCountdown(f);
        }else return out;
        if(f.action==4){ // 0x4CD890 -> 5CFDF0(0x4C0C,counter/2,0); +5 stays saved.
            if(!originalFigureWriteDeathImage(f,0x4c0c,archives)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
            originalFigurePublishWrites(out,f,*context,local);return out;
        }
        const uint32_t imageCode=f.action==10?0x4c0a:f.action==11?0x4c0b:0x4c09;
        auto imageFigure=f;
        if(f.action==11)imageFigure.direction=f.attackDirection;
        if(!originalFigureWriteWalkingImage(imageFigure,imageCode,archives,context->view,true,true,true)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.frame=imageFigure.frame;f.image=imageFigure.image;
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.type==29&&(f.action==6||f.action==7||f.action==9||(f.action==8&&f.roamSteps>=f.roamLimit))){ //4D3B50 action6/7/8/9 continuations.
        f.frame=uint8_t(f.frame+1);if(f.frame>11){f.frame=0;
            if(!local.services||!local.services->criminalCount||*local.services->criminalCount>0)return out;}
        if(f.action==6){ //4D3C20 waits hidden; its final call selects a ranked road cell.
            f.counter=originalFigureWord(int(f.counter)-1);f.hidden=1;f.frame=0;
            if(f.counter<=0){auto origin=owner->second;origin.x=origin.roadX;origin.y=origin.roadY; //4D3C58..6F uses owner+2A/+2C.
                const auto road=originalFigureRankedRoadTarget(origin,local);if(!road)return out;
                if(!*road)f.alive=2;else {f.action=7;f.destinationX=(*road)->first;f.destinationY=(*road)->second;originalFigureFreeTarget(f);}}
        }else if(f.action==8){const auto road=originalFigureMusicRoad(owner->second,local);if(!road)return out;
            if(!*road)f.alive=2;else {f.action=9;f.destinationX=owner->second.roadX;f.destinationY=owner->second.roadY;
                if(f.route>0){if(!local.services||f.route>=1000)return out;if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
            const auto moved=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        }else if(f.action==9){const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
            if(f.direction==8){f.action=7;f.destinationX=owner->second.x;f.destinationY=owner->second.y;originalFigureFreeTarget(f);f.roamSteps=0;}
            else if(f.direction==9||f.direction==10)f.alive=2;else if(f.direction>7)return out;
        }else {f.freeMovement=f.hidden=1;const auto moved=originalFigureFreeStepCandidate(f,local);if(!moved)return out;f=moved->first; //4D3CAB preserves the incremented frame.
            if(moved->second){if(local.buildingOwners.size()!=51984)return out;
                if(local.buildingOwners[f.cell]==f.owner)f.alive=2;else {f.action=8;if(!originalFigureBeginRoam(f,local))return out;f.roamSteps=0;}}}
        if(!originalWatchImage(f,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;}
    f.frame=uint8_t(f.frame+1);if(f.frame>11){f.frame=0;
        if(f.type==29&&f.action!=5&&f.action!=4&&(!local.services||!local.services->criminalCount||*local.services->criminalCount>0))return out;}
    if(f.type==29&&(f.action==5||f.action==4)){
        if(f.action==4)originalFigureCorpseCountdown(f);
        else if(!originalFigureMeleeStep(f,local,terrainFlags))return out;
        if(!originalWatchImage(f,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if((f.type==23||f.type==28)&&f.action==4){
        // Both owners use 4E3A80 -> 4E6470. The two image tails call
        // 5CFDF0 with counter/2 and direction zero, irrespective of view.
        originalFigureCorpseCountdown(f);
        f.secondaryImage=saved.secondaryImage;
        if(!originalFigureWriteDeathImage(f,f.type==23?0x4c02:0x4c56,archives)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;
        }
        originalFigurePublishWrites(out,f,*context,local);
        return out;
    }
    if(f.type==23||f.type==28){if(f.action!=1&&f.action!=2)return out;
        if(f.type==23&&f.action==1){if(!owner->second.marketGoods)return out;
            if(*owner->second.marketGoods<1&&(f.roamSteps>575||(f.x==f.roamOriginX&&f.y==f.roamOriginY)))f.roamSteps=f.roamLimit;}
        if(f.action==1){const bool returning=f.roamSteps>=f.roamLimit||
                (f.roamSteps>=int(f.roamLimit)*4/5&&f.x==f.roamOriginX&&f.y==f.roamOriginY);
            f.hidden=0;
            if(returning){
                if(f.type==28){
                    if(context->wellRankedReturn==true){ //4E3B37: Well+19C=416AF0 reads common+1C.
                        auto origin=owner->second;if(origin.serviceCount){origin.x=origin.roadX;origin.y=origin.roadY;}
                        const auto road=originalFigureRankedRoadTarget(origin,local);
                        if(!road||!*road||!local.services||f.route<0||f.route>=1000){out.status=OriginalFigureUpdateStatus::WellReturnDestination;return out;}
                        f.destinationX=(*road)->first;f.destinationY=(*road)->second;
                        if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
                    }else {if(!originalFigureObservedWellReturnBlocker(f,local).empty()){
                            out.status=OriginalFigureUpdateStatus::WellReturnDestination;return out;}
                        f.destinationX=f.homeX;f.destinationY=f.homeY;}
                    f.action=2;f.roamSteps=0;
                    // Keep route==0/destinationCell and position unchanged. As
                    // in the shared handler, FollowRoute begins NEXT update.
                }else{
                //544910 selects fourth role1:8574A8/857828 have(3,3).
                //4BA580 radius0 on this size1 parent returns its sole road cell.
                if(owner->second.size!=1||!local.cropBase||local.terrain.size()!=51984)return out;
                const int tx=owner->second.x+3,ty=owner->second.y+3;const int64_t cell=int64_t(*local.cropBase)+tx+228LL*ty;
                if(cell<0||cell>=51984)return out;
                int destinationX=tx,destinationY=ty;
                if(owner->second.type==60){auto point=owner->second;point.x=int16_t(tx);point.y=int16_t(ty);
                    const auto road=originalFigureRankedRoadTarget(point,local);if(!road)return out;
                    if(!*road){f.alive=2;const auto moved=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
                        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
                        if(!originalFigureWriteWalkingImage(f,0x4c01,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
                        originalFigurePublishWrites(out,f,*context,local);return out;}
                    destinationX=(*road)->first;destinationY=(*road)->second;
                }else if((local.terrain[size_t(cell)]&0x44)!=0x40)return out;
                f.action=2;f.destinationX=originalFigureWord(destinationX);f.destinationY=originalFigureWord(destinationY);f.roamSteps=0;
                if(f.route>0){if(f.route>=1000||!local.services)return out;
                    if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
                }
            }else {const auto movement=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
                if(!movement.state){out.status=movement.status;return out;}f=*movement.state;}
        }else{const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
            if(f.direction>=8){if(f.direction<=10)f.alive=2;else return out;}}
    }else {if(f.action!=8||f.roamSteps>=f.roamLimit)return out;
        f.hidden=0;const auto movement=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
    }
    const unsigned code=f.type==23?0x4c01:f.type==28?0x4c55:f.type==29?0x4c1b:0x4c09;
    if(!(f.type==29?originalWatchImage(f,archives,context->view):originalFigureWriteWalkingImage(f,code,archives,context->view,false,false))){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 4CA340: emigrants wait five updates, walk freely to a ranked road,
// then follow that road to the serialized city exit.
inline OriginalFigureFirstUpdate originalEmigrantFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4ca340;
    if(!context||saved.type!=12||!context->figures.count(saved.slot)||(saved.action!=4&&saved.action!=6&&saved.action!=7&&saved.action!=8))return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.movementMode=3;f.secondaryImage=0;f.frame=uint8_t((unsigned(f.frame)+1)%12);
    if(f.action==4)originalFigureCorpseCountdown(f); // 4CA41B calls 4E6470.
    else if(f.action==6){f.hidden=1;f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>=5){OriginalFigureBuildingLink point;point.x=f.x;point.y=f.y;point.size=1;
            const auto road=originalFigureRankedRoadTarget(point,local,5);if(!road||!*road)return out;
            f.action=7;f.destinationX=(**road).first;f.destinationY=(**road).second;originalFigureFreeTarget(f);f.roamSteps=0;}
    }else if(f.action==7){f.freeMovement=f.hidden=1;const auto moved=originalFigureFreeStepCandidate(f,local);
        if(!moved)return out;f=moved->first;
        if(moved->second){if(!local.migrationRoadEndpoints)return out;f.action=8;
            f.destinationX=local.migrationRoadEndpoints->at(0);f.destinationY=local.migrationRoadEndpoints->at(1);f.roamSteps=0;f.progress=20;}
        f.hidden=bool(f.cellMovement);
    }else{f.freeMovement=f.hidden=0;const auto speed=context->modelSpeeds.find(12);
        if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.direction==8||f.direction==9||f.direction==10)f.alive=2;
    }
    if(!(f.action==4?originalFigureWriteMigrantDeathImage(f,0x4c08,archives):
         originalFigureWriteWalkingImage(f,0x4c07,archives,context->view,false,false))){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//4ADD60 scans ascending live houses with vacancy,positive road distance and
//no reserved worker.408BC0 is Chebyshev distance;strict improvement retains
//the first tie. No routing or RNG participates in this selection.
inline std::optional<size_t> originalFigureNearestHouse(const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(!c.buildings)return std::nullopt;size_t selected=0;int best=1000;
    for(const auto& e:*c.buildings){const auto& b=e.second;if(!e.first||b.type<2||b.type>=18||
        (b.alive!=1&&b.alive!=3)||!b.accepting||b.roadDistance<=0||b.freeSlots<=0||b.worker)continue;
        const int distance=std::max(std::abs(int(f.x)-b.x),std::abs(int(f.y)-b.y));
        if(distance<best){best=distance;selected=e.first;}}
    return selected;
}
//4CA960 waiting/road/free arrival,with4ADD60/4BA6F0 selection. The saved
//road endpoint is required on the no-house branch;it is never a process default.
inline OriginalFigureFirstUpdate originalMigratingFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4ca960;out.status=OriginalFigureUpdateStatus::CombatRouteAndTarget;
    if(!context||!context->figures.count(saved.slot))return out;
    if(saved.action==4){ // 4CAA1D -> shared 4E6470; 4CB25A selects the death image.
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
        f.frame=uint8_t(f.frame+1);if(f.frame>11)f.frame=0;f.movementMode=3;
        originalFigureCorpseCountdown(f);
        if(!originalFigureWriteMigrantDeathImage(f,0x4c10,archives)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(saved.action!=6&&saved.action!=7&&saved.action!=8&&saved.action!=9)return out;
    const auto speed=context->modelSpeeds.find(13);if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;f.image=f.secondaryImage=0;f.movementMode=3;
    f.frame=uint8_t(f.frame+1);if(f.frame>11)f.frame=0;
    if(f.action==6){ //4CAA4D..4CAA7F:initial wait is inclusive51,not constructor countdown.
        f.frame=0;f.counter=originalFigureWord(int(f.counter)+1);
        if(f.counter>51){const auto house=originalFigureNearestHouse(f,local);
            if(!house){out.status=OriginalFigureUpdateStatus::MigrantHouseSearch;return out;}
            if(!*house){if(!local.migrationRoadEndpoints){out.status=OriginalFigureUpdateStatus::MigrantHouseSearch;return out;}
                f.action=9;f.destinationX=local.migrationRoadEndpoints->at(2);f.destinationY=local.migrationRoadEndpoints->at(3);f.roamSteps=f.counter=0;}
            else {const auto road=local.workerRoadExits.find(*house);if(road==local.workerRoadExits.end()){out.status=OriginalFigureUpdateStatus::MigrantHouseSearch;return out;}
                if(!road->second)f.alive=2;else {local.buildings->at(*house).worker=int16_t(f.slot);f.home=int16_t(*house);f.action=7;
                    f.destinationX=road->second->first;f.destinationY=road->second->second;f.roamSteps=0;}}}
        if(!originalFigureWriteWalkingImage(f,0x4c0f,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.action==8){if(!local.buildings||!local.buildings->count(size_t(f.home)))return out;
        const auto alive=local.buildings->at(size_t(f.home)).alive;
        if(alive!=1&&alive!=3)f.action=6; //4CB097->4CB204..217.
        else {const auto moved=originalFigureFreeStepCandidate(f,local);if(!moved)return out;f=moved->first;f.freeMovement=f.hidden=1;
        if(moved->second){f.alive=2;auto& house=local.buildings->at(size_t(f.home));
            if(house.type>=2&&house.type<18){if(!house.laborDisabled)return out;if(!*house.laborDisabled){
                const auto capacity=local.houseCapacities.find(house.type==11?11:house.houseModel);if(capacity==local.houseCapacities.end()||!local.services||!local.services->population)return out;
                f.employmentAmount=uint8_t(std::min<int>(f.employmentAmount,std::max(0,capacity->second-house.residents)));
                if(!house.residents){
                    // 4CB18A..1B5 calls virtual +230 with 2 for common housing and 13 for elite housing.
                    // 518DE0 stores max(type - 3, 0). The vacancy calculation uses the previous model.
                    house.type=house.type<=10?2:13;
                    house.houseModel=house.type==2?0:10;
                }
                house.residents=originalFigureWord(int(house.residents)+f.employmentAmount);house.freeSlots=originalFigureWord(capacity->second-house.residents);
                auto& population=*local.services->population;
                population.rehousedExcess+=f.employmentAmount; //4CB1F4->591930; this is not the 591900 last-arrival write.
                const uint32_t total=uint32_t(population.total)+f.employmentAmount;population.total=total>INT32_MAX?0:int32_t(total);population.peak=std::max(population.peak,population.total);house.worker=0;}}}}
        if(!originalFigureWriteWalkingImage(f,0x4c0f,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;}
    const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
    if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
    if(f.action==7){if(!local.buildings||!local.buildings->count(size_t(f.home)))return out;auto& house=local.buildings->at(size_t(f.home));
        f.hidden=0;
        if(f.direction==9||f.direction==10){house.worker=0;f.alive=2;}
        else if(f.direction==8){f.action=8;f.destinationX=house.x;f.destinationY=house.y;originalFigureFreeTarget(f);f.roamSteps=0;}
        if(!originalFigureWriteWalkingImage(f,0x4c0f,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;}
    if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
        if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
    else if(f.direction==8)f.alive=2;
    else if(f.direction==10)f.alive=2;
    f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>30){
        if(!local.buildings)return out;
        f.counter=0;const auto house=originalFigureNearestHouse(f,local);if(!house)return out;
        if(*house){const auto road=local.workerRoadExits.find(*house);if(road==local.workerRoadExits.end())return out;
            if(road->second){local.buildings->at(*house).worker=int16_t(f.slot);f.home=int16_t(*house);f.action=7;
                f.destinationX=road->second->first;f.destinationY=road->second->second;f.roamSteps=0;
                if(f.route>0){if(f.route>=1000||!local.services)return out;if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}}
    }
    if(!originalFigureWriteWalkingImage(f,0x4c0f,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
//0x4CE2D0/action9 and0x4CF380 valid trader crew. Direct crews use
//4E7520's phase synchronization; indirect crews use4E7460's substeps.
inline bool originalTraderStationSale(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(!c.tradeBridge||!c.tradeBridge->noGodPriceEffects||!c.goods||!c.buildings||!c.services||
       !c.services->traderLedgers||f.traderLedgerIndex>=100||f.faction>=22||f.delivery<=0||f.traderSold>=8)return false;
    auto& trade=*c.tradeBridge;if(trade.currentFaction>=22)return false;auto& partner=trade.partners[f.faction];
    if(partner.kind==5||partner.kind==6||!partner.enabled||(partner.blocked&4)||
       (partner.kind==0&&partner.faction==trade.currentFaction)||partner.relationState!=0)return false;
    auto station=c.buildings->find(size_t(f.delivery));if(station==c.buildings->end())return false;auto& b=station->second;
    if(!originalBuildingTradingDepot(b.type)||b.alive!=1||b.traderFaction!=f.faction||!b.storage||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return false;
    const auto employment=c.buildingEmployment.find(b.type);if(employment==c.buildingEmployment.end()||employment->second<=0||
       int(b.workers)*100/employment->second<50)return false;
    auto& policy=c.goods->policies[*b.storagePolicy];auto& ledger=c.services->traderLedgers->at(f.traderLedgerIndex);
    const auto eligible=[&](unsigned r){if(!r||r>=29||cityStockpiled(c,r)||c.goods->unavailable[r]||
        std::find(partner.buys.begin(),partner.buys.end(),r)==partner.buys.end())return false;
        const unsigned quota=partner.quotaBonus[r]?(partner.quota[r]?(partner.quota[r]==12?24:36):0):partner.quota[r];
        return partner.quotaUsed[r]<quota&&partner.price[r]<=partner.basePrice[r];};
    const auto stock=[&](unsigned r){uint64_t total=0;for(const auto& bay:*b.storage)if(bay.resource==r)total+=bay.amount;return total;};
    bool available=false;for(const auto& bay:*b.storage)if(bay.resource<29&&policy.trade[bay.resource]!=8&&
        eligible(bay.resource)&&policy.limit[bay.resource]>int(ledger.soldGoods[bay.resource])*100&&
        stock(bay.resource)>=100){available=true;break;}
    if(!available)return false;unsigned chosen=0;
    for(unsigned n=0;n<29;++n){auto& cursor=policy.tradeCursor[2];cursor=uint8_t(cursor+1);if(cursor>=29)cursor=1;
        if(policy.trade[cursor]==7&&eligible(cursor)&&stock(cursor)>=100){chosen=cursor;break;}}
    if(!chosen||partner.price[chosen]<0||partner.previousPrice[chosen]!=partner.price[chosen])return false;
    const auto remaining=originalFigureStorageWithdraw(b,chosen,100,true,*c.goods);if(!remaining||*remaining)return false;
    int32_t price=partner.price[chosen];
    if(b.traderPriceBonus)price=int32_t((int64_t(price)*130)/100);
    // HYPOTHESIS(trader-god-price-neutral): process-only A5B028/A5B024
    // modifiers are inactive. Strict premises withhold this bridge.
    trade.exportIncome=int32_t(uint32_t(trade.exportIncome)+uint32_t(price));trade.changed=true;
    ++partner.quotaUsed[chosen];++trade.partners[trade.currentFaction].quotaUsed[chosen];
    ++ledger.sold;++ledger.soldGoods[chosen];ledger.income+=uint32_t(price);
    f.traderSold=originalFigureWord(int(f.traderSold)+1);f.counter=0;f.frame=0;
    // 440700 returns before its price writes when the two quotes agree.
    return true;
}
//5DE6A0 cannot find an export without a stocked commodity the partner buys
//and still has quota for. Return true conservatively if any such candidate
//exists; the complete sale path handles the remaining policy and price gates.
inline std::optional<bool> originalTraderExportCandidates(const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(!c.tradeBridge||!c.goods||!c.buildings||f.faction>=22||f.delivery<=0)return std::nullopt;
    const auto station=c.buildings->find(size_t(f.delivery));if(station==c.buildings->end())return std::nullopt;
    const auto& b=station->second;if(!originalBuildingTradingDepot(b.type)||b.traderFaction!=f.faction||!b.storage)return std::nullopt;
    const auto employment=c.buildingEmployment.find(b.type);
    if(employment==c.buildingEmployment.end()||employment->second<=0)return std::nullopt;
    if(int(b.workers)*100/employment->second<50)return false; // 5DE6D3..5DE70D
    if(f.traderSold>=8)return false;const auto& p=c.tradeBridge->partners[f.faction];
    // 5DE7AD -> 443A00 -> 441690 -> 440470 rejects trading when
    // the saved previous relation state (+74) is nonzero.
    if(p.relationState!=0)return false;
    for(unsigned r=1;r<29;++r){if(cityStockpiled(c,r)||c.goods->unavailable[r]||std::find(p.buys.begin(),p.buys.end(),r)==p.buys.end())continue;
        const unsigned quota=p.quotaBonus[r]?(p.quota[r]?(p.quota[r]==12?24:36):0):p.quota[r];
        if(p.quotaUsed[r]>=quota)continue;
        // HYPOTHESIS(trader-export-limit-no-candidate): use the same
        // per-trader limit gate as the implemented sale availability check.
        // Strict callers retain the conservative candidate and refusal.
        if(c.traderExportLimitHypothesis==true){if(!c.services||!c.services->traderLedgers||f.traderLedgerIndex>=100||
                !b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return std::nullopt;
            if(c.goods->policies[*b.storagePolicy].limit[r]<=int(c.services->traderLedgers->at(f.traderLedgerIndex).soldGoods[r])*100)continue;}
        uint64_t stock=0;for(const auto& bay:*b.storage)if(bay.resource==r)stock+=bay.amount;
        if(stock<100)continue;
        if(!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return std::nullopt;
        if(c.goods->policies[*b.storagePolicy].trade[r]!=8)return true; // 5DE7C1
    }
    return false;
}
//5DEB80 counts candidates through station virtual+260 before advancing either
//import cursor. A zero count returns without any cursor or stock writes.
// 5D4A4B / 5DE919 -> 443980 -> 59A180: buying is blocked once
// the current pre-purchase balance is at or below -2000. Earlier sales and
// purchases in this ordered figure pass are included.
inline bool originalTraderImportFunds(const OriginalFigureTradeBridge& t){
    return int64_t(t.treasuryAtPassStart)+t.exportIncome-t.importExpense> -2000;
}
inline std::optional<bool> originalTraderImportCandidates(const OriginalFigure& f,const OriginalFigureUpdateContext& c){
    if(!c.tradeBridge||!c.goods||!c.buildings||!c.services||!c.services->traderLedgers||
       f.traderLedgerIndex>=100||f.faction>=22||f.delivery<=0)return std::nullopt;
    if(!originalTraderImportFunds(*c.tradeBridge))return false;
    const auto station=c.buildings->find(size_t(f.delivery));if(station==c.buildings->end())return std::nullopt;
    const auto& b=station->second;if(!originalBuildingTradingDepot(b.type)||!b.storage||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return std::nullopt;
    const auto& p=c.tradeBridge->partners[f.faction];const auto& policy=c.goods->policies[*b.storagePolicy];
    const auto& ledger=c.services->traderLedgers->at(f.traderLedgerIndex);
    const auto employment=c.buildingEmployment.find(b.type);
    if(employment==c.buildingEmployment.end()||employment->second<=0)return std::nullopt;
    if(f.amount>=8||int(b.workers)*100/employment->second<50)return false; // 5DEB9E..5DEBDB
    for(unsigned r=1;r<29;++r){
        // 5D49F3/5D4A0D call +290 with zero and 100. 5DE33E..5DE34C
        // reports a full store for every mode except active buying or selling.
        if((policy.trade[r]!=5&&policy.trade[r]!=7)||c.goods->unavailable[r]||
        std::find(p.sells.begin(),p.sells.end(),r)==p.sells.end())continue;
        const unsigned quota=p.quotaBonus[r]?(p.quota[r]?(p.quota[r]==12?24:36):0):p.quota[r];
        if(p.quotaUsed[r]>=quota||policy.limit[r]<=int(ledger.purchasedGoods[r])*100)continue;
        uint64_t stock=0;for(const auto& bay:*b.storage)if(bay.resource==r)stock+=bay.amount;
        if(int64_t(stock)+100<=policy.limit[r])return true;
    }
    return false;
}
// HYPOTHESIS(trader-import-selection): 5DEB80 chooses a candidate from
// the saved cursor, then 5DE880 delivers that resource. Unsupported physical
// overflow/fallback and price changes retain the transactional refusal.
inline bool originalTraderStationPurchase(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(c.traderStationGoodsHypothesis!=true||!c.tradeBridge||!c.tradeBridge->noGodPriceEffects||!c.goods||!c.buildings||!c.services||
       !c.services->traderLedgers||f.traderLedgerIndex>=100||f.faction>=22||f.delivery<=0||f.amount<0||f.amount>=8)return false;
    auto& trade=*c.tradeBridge;if(trade.currentFaction>=22||!originalTraderImportFunds(trade))return false;auto& partner=trade.partners[f.faction];
    if(partner.kind==5||partner.kind==6||!partner.enabled||(partner.blocked&4)||
       (partner.kind==0&&partner.faction==trade.currentFaction)||partner.relationState!=0)return false;
    auto it=c.buildings->find(size_t(f.delivery));if(it==c.buildings->end())return false;auto& b=it->second;
    if(!originalBuildingTradingDepot(b.type)||b.alive!=1||b.traderFaction!=f.faction||!b.storage||b.storage->size()!=15||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return false;
    const auto employment=c.buildingEmployment.find(b.type);if(employment==c.buildingEmployment.end()||employment->second<=0||int(b.workers)*100/employment->second<50)return false;
    auto& policy=c.goods->policies[*b.storagePolicy];auto& ledger=c.services->traderLedgers->at(f.traderLedgerIndex);
    auto cursor=policy.tradeCursor[0];if(cursor>=29)return false;unsigned chosen=0;
    // 5DEB80 first tests the current cursor; only a miss advances it.
    for(unsigned n=0;n<29;++n){const unsigned r=cursor;
        if(r&&(policy.trade[r]==5||policy.trade[r]==7)&&!c.goods->unavailable[r]&&
           std::find(partner.sells.begin(),partner.sells.end(),r)!=partner.sells.end()){
            const unsigned quota=partner.quotaBonus[r]?(partner.quota[r]?(partner.quota[r]==12?24:36):0):partner.quota[r];
            uint64_t stock=0;for(const auto& bay:*b.storage)if(bay.resource==r)stock+=bay.amount;
            if(partner.quotaUsed[r]<quota&&policy.limit[r]>int(ledger.purchasedGoods[r])*100&&
               stock+100<=uint64_t(std::max(0,int(policy.limit[r])))&&partner.price[r]<=partner.basePrice[r]){chosen=r;break;}}
        cursor=uint8_t(cursor+1);if(cursor>=29)cursor=1;
    }
    if(!chosen||policy.trade[chosen]!=5||partner.price[chosen]<0||partner.previousPrice[chosen]!=partner.price[chosen])return false;
    uint64_t room=0;for(const auto& bay:*b.storage)
        if((bay.resource==chosen||(!bay.resource&&!bay.amount))&&bay.capacity>=bay.amount)room+=bay.capacity-bay.amount;
    if(room<100)return false;
    // With a bound choice, 5DE880 scans back to the same resource and then
    // increments +32 once more before delivery.
    cursor=uint8_t(cursor+1);if(cursor>=29)cursor=1;policy.tradeCursor[0]=cursor;
    const auto delivered=originalFigureWarehouseDeliver(b,chosen,100,*c.goods);if(!delivered||*delivered!=100)return false;
    int32_t price=partner.price[chosen];if(b.traderPriceBonus)price=int32_t(int64_t(price)*70/100);
    trade.importExpense=int32_t(uint32_t(trade.importExpense)+uint32_t(price));trade.changed=true;
    ++partner.quotaUsed[chosen];++trade.partners[trade.currentFaction].quotaUsed[chosen];
    ++ledger.purchased;++ledger.purchasedGoods[chosen];ledger.expense+=uint32_t(price);
    f.amount=originalFigureWord(int(f.amount)+1);return true;
}
// HYPOTHESIS(sea-trader-water-route): use the existing water flood to
// approach a staffed quay and reuse the shared trade ledger transactions.
inline OriginalFigureFirstUpdate originalSeaTraderUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4cea70;out.status=OriginalFigureUpdateStatus::GoodsRouteAndOwner;
    if(!context||!context->buildings||!context->cropBase||!context->figures.count(saved.slot))return out;
    OriginalFigureCandidate candidate(*context);
    auto& local=candidate.get();
    auto f=saved;f.hidden=0;f.secondaryImage=0;
    const auto quay=local.buildings->find(size_t(f.delivery));
    const bool open=quay!=local.buildings->end()&&quay->second.type==56&&quay->second.alive==1&&quay->second.workers>0;
    const auto cell=[&](int x,int y){return uint32_t(int64_t(*local.cropBase)+228LL*y+x);};
    if(f.action==6){
        if(++f.counter>20){
            f.action=11;f.counter=0;
            if(open){
                const auto& b=quay->second;
                size_t best=SIZE_MAX;
                const auto considerBerth=[&](int x,int y){
                    const auto berth=cell(x,y);
                    const auto path=originalRaftWaterPath(local.terrain,f.cell,berth);
                    if((!path.empty()||(f.cell==berth&&originalRaftWaterCell(local.terrain,berth)))&&path.size()<best){
                        best=path.size();f.destinationX=int16_t(x);f.destinationY=int16_t(y);f.action=7;
                    }
                };
                // HYPOTHESIS(sea-trader-jetty-berth): the owned jetty lies
                // beyond the storage yard. Berth on its seaward water cell.
                for(unsigned orientation=0;orientation<originalQuayLanding.size();++orientation){
                    const auto [lx,ly]=originalQuayLanding[orientation];
                    const auto [jx,jy]=originalShoreJetty[orientation];
                    const int x=b.x+lx+jx,y=b.y+ly+jy;
                    const auto jetty=cell(x,y);
                    if(jetty>=local.buildingOwners.size()||jetty>=local.terrain.size()||
                       local.buildingOwners[jetty]!=f.delivery||(local.terrain[jetty]&0x400000cu)!=0x400000cu)continue;
                    const auto [dx,dy]=originalShoreOutward[orientation];
                    considerBerth(x+dx,y+dy);
                }
                const int side=b.size;
                if(best==SIZE_MAX)for(int y=-1;y<=side;++y)for(int x=-1;x<=side;++x){
                    if(y>=0&&y<side&&x>=0&&x<side)continue;
                    considerBerth(b.x+x,b.y+y);
                }
            }
        }else f.hidden=1;
    }else if(f.action==8){
        if(++f.counter>10){
            f.counter=0;
            const bool sold=open&&originalTraderStationSale(f,local);
            const auto imports=open?originalTraderImportCandidates(f,local):std::nullopt;
            const bool bought=imports.value_or(false)&&originalTraderStationPurchase(f,local);
            if(!sold&&!bought)f.action=11;
        }
    }else if(f.action==7||f.action==11){
        const bool leaving=f.action==11||!open;
        const auto target=leaving?cell(f.homeX,f.homeY):cell(f.destinationX,f.destinationY);
        const auto path=originalRaftWaterPath(local.terrain,f.cell,target);
        if(path.empty()){
            if(leaving)f.alive=2;
            else f.action=f.cell==target?8:11;
        }else{
            const int index=int(path.front())-int(*local.cropBase);
            f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;
            f.x=int16_t(index%228);f.y=int16_t(index/228);
            f.direction=f.x>f.priorX?2:f.x<f.priorX?6:f.y>f.priorY?4:0;
            f.subX=int16_t(f.x*20);f.subY=int16_t(f.y*20);
            if(!originalFigureRelink(f,path.front(),local))return out;
        }
    }else if(f.action==4)originalFigureCorpseCountdown(f);
    else return out;
    const auto image=figureImage(originalFigureImageInputs(f),archives,0,context->view);
    if(image.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    f.image=image.image;f.frame=uint8_t((f.frame+1)%12);
    originalFigurePublishWrites(out,f,*context,local);
    return out;
}
inline OriginalFigureFirstUpdate originalTraderFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.status=OriginalFigureUpdateStatus::CombatRouteAndTarget;
    out.updaterVA=saved.type==45?0x4ce2d0:0x4cf380;
    if(!context||!context->figures.count(saved.slot))return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;bool returnedFromTrade=false;f.image=f.secondaryImage=0;f.hidden=0;f.movementMode=3;
    f.frame=uint8_t(f.frame+1);if(f.frame>11)f.frame=0;
    const auto live=[](const OriginalFigure& figure){return figure.alive==1&&figure.action!=4;};
    if(f.type==45){ // 4CE32B marks the leader for removal before dispatching its current action.
        const auto follower=context->figures.find(size_t(f.follower));
        if(follower==context->figures.end())return out;
        if(f.follower<=0||!live(follower->second))f.alive=2;
    }
    if(f.type==45&&f.action==4){ // 4CE372 -> 4E6470, then faction-specific death group.
        originalFigureCorpseCountdown(f);
        if(!context->factionModels||f.faction>=22)return out;
        const int model=context->factionModels->at(f.faction);if(model<0||model>2)return out;
        const uint32_t code=model==0?0x4e82:model==1?0x4eb5:0x4eb3;
        const auto group=originalFigureImageGroup(code,archives);
        if(!group||!group->second->animationSpriteCount||f.counter<0)return out;
        f.image=group->first+std::min<unsigned>(unsigned(f.counter/2),group->second->animationSpriteCount-1);
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.type==45){
        if(f.action==6){ //4CE386 waits hidden through counter 20 before station selection.
            if(f.counter<20){++f.counter;f.hidden=1;f.frame=0;}
            else {
                if(!context->buildings||f.delivery<=0)return out;
                const auto station=context->buildings->find(size_t(f.delivery));
                if(station==context->buildings->end())return out;const auto& b=station->second;
                // 5DBB00 selects the first live station for this faction.
                // If it is unique and its +24 road distance is nonpositive,
                // 5DB79C returns zero before either station goods search.
                const bool unique=std::none_of(context->buildings->begin(),context->buildings->end(),[&](const auto& e){
                    const auto& other=e.second;return e.first!=size_t(f.delivery)&&(other.type==56||other.type==58)&&
                        (other.alive==1||other.alive==3)&&other.traderFaction==f.faction;});
                if(b.type==58&&b.alive==1&&b.traderFaction==f.faction&&b.roadDistance<=0&&unique){
                    if(!local.migrationRoadEndpoints)return out;
                    f.action=9;f.counter=0;f.frame=0;
                    f.destinationX=local.migrationRoadEndpoints->at(2);f.destinationY=local.migrationRoadEndpoints->at(3);
                    returnedFromTrade=true;
                }else {
                if(context->traderStationGoodsHypothesis!=true)return out;
                if((b.type!=56&&b.type!=58)||b.alive!=1||b.roadDistance<=0||b.serviceCount<33)return out;
                const auto exports=originalTraderExportCandidates(f,local);
                const auto imports=originalTraderImportCandidates(f,local);
                // HYPOTHESIS(trader-station-no-eligible-goods): the existing
                // conservative searches cover 5DB640's two station goods
                // searches well enough to conclude that neither can trade.
                // Unknown searches retain the station-offers-goods fallback.
                if(exports&&imports&&!*exports&&!*imports){
                    if(!local.migrationRoadEndpoints)return out;
                    f.action=9;f.counter=0;f.frame=0;
                    f.destinationX=local.migrationRoadEndpoints->at(2);f.destinationY=local.migrationRoadEndpoints->at(3);
                    returnedFromTrade=true;
                }else{
                    // HYPOTHESIS(trader-station-offers-goods): 5DB640 finds
                    // an eligible trade when the remaining predicates are unknown.
                    f.action=7;f.counter=0;f.frame=0;f.destinationX=b.roadX;f.destinationY=b.roadY;
                }
                }
            }
        }else if(f.action==7){ //4CE443: travel toward a live, staffed station.
            if(!context->buildings||f.delivery<=0)return out;
            const auto station=context->buildings->find(size_t(f.delivery));
            if(station==context->buildings->end()||station->second.alive!=1||station->second.workers<=0)return out;
            const auto speed=context->modelSpeeds.find(45);if(speed==context->modelSpeeds.end())return out;
            const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
            if(f.direction==8){ //4CE45A: scenario-network positive branch has additional writes.
                if(!context->traderScenarioNetworkMode||*context->traderScenarioNetworkMode)return out;
                f.action=8;
            }else if(f.direction>8)return out; //Route failure requires additional station-side effects.
        }else if(f.action==8){ //4CE75E: inactive networking clears transaction state before the wait.
            if(!context->traderScenarioNetworkMode||*context->traderScenarioNetworkMode||!context->buildings)return out;
            bool stationFound=false;for(const auto& e:*context->buildings){const auto& b=e.second;
                if((b.type==56||b.type==58)&&(b.alive==1||b.alive==3)&&b.traderFaction==f.faction){stationFound=true;break;}}
            if(!stationFound)return out;
            const auto next=originalFigureWord(int(f.counter)+1);
            f.traderTransactionMode=0;f.traderTransactionTimer=0;f.counter=next;f.frame=0;
            if(next>10){const bool sold=originalTraderStationSale(f,local);if(!sold){
                    const auto exports=originalTraderExportCandidates(f,local);if(!exports||*exports)return out;}
                const auto imports=originalTraderImportCandidates(f,local);
                if(!imports){out.status=OriginalFigureUpdateStatus::TraderImportAfterExport;return out;}
                const bool bought=*imports&&originalTraderStationPurchase(f,local);
                if(*imports&&!bought){out.status=OriginalFigureUpdateStatus::TraderImportAfterExport;return out;}
                if(!sold&&!bought){if(!local.migrationRoadEndpoints){out.status=OriginalFigureUpdateStatus::TraderImportAfterExport;return out;}
                    f.action=9;f.counter=0;f.destinationX=local.migrationRoadEndpoints->at(2);f.destinationY=local.migrationRoadEndpoints->at(3);
                    //4CE912 leaves only when both trade attempts failed; movement begins next update.
                    returnedFromTrade=true;}}
        }else if(f.action!=9)return out;
        if(f.action==9&&!returnedFromTrade){
        const auto speed=context->modelSpeeds.find(45);if(speed==context->modelSpeeds.end())return out;
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.direction==8){f.action=6;f.alive=2;} //4CE972..976:leave map after returning to entry.
        else if(f.direction==9){if(!local.services||f.route<0||f.route>=1000)return out;
            if(f.route>0){if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}}
        else if(f.direction==10)f.alive=2;
        else if(f.direction>10)return out;}
    }else { // 4CF380 follows the leader for all actions, including a same-pass mugging.
        const auto immediate=context->figures.find(size_t(f.leaderLink));if(immediate==context->figures.end())return out;
        const auto& lead=immediate->second;const OriginalFigure* trader=&lead;
        if(trader->type==47){const auto next=context->figures.find(size_t(trader->leaderLink));if(next==context->figures.end())return out;trader=&next->second;}
        const bool removedLeader=!f.leaderLink||!live(lead)||(lead.type!=45&&lead.type!=47);
        if(removedLeader)f.alive=2; //4CF499 marks2 but still follows and writes the death image in this call.
        if(lead.type==45){const bool atHome=f.x==f.homeX&&f.y==f.homeY;bool copy=true;if(atHome)f.hidden=1;
            if(f.progress==20&&atHome&&(lead.progress<18||lead.progress==20))copy=false;
            else {int p=int(lead.progress)-18;f.progress=uint8_t(p<0?p+20:p);}
            if((f.progress==10||f.progress==11)&&(f.x!=lead.x||f.y!=lead.y)){
                if(!local.cropBase){out.status=OriginalFigureUpdateStatus::CellContext;return out;}
                f.priorX=f.x;f.priorY=f.y;f.priorCell=f.cell;f.x=lead.x;f.y=lead.y;
                const int64_t cell=int64_t(*local.cropBase)+f.x+228LL*f.y;
                if(cell<0||cell>=51984||!originalFigureRelink(f,uint32_t(cell),local)){out.status=OriginalFigureUpdateStatus::CellContext;return out;}
                if(!originalFigureCellHeight(f,local)){out.status=OriginalFigureUpdateStatus::MovementHeight;return out;}}
            if(f.progress<2){f.previousDirection=f.direction;f.direction=lead.direction<8?lead.direction:lead.previousDirection<8?lead.previousDirection:f.direction;}
            if(!f.state85){if(f.height)--f.height;else f.hidden=0;}
            else if(f.state85==100||f.state85==101){out.status=OriginalFigureUpdateStatus::MovementHeight;return out;}
            else {--f.state85;if(!f.state85)f.hidden=f.drawClass=0;
                else {const auto approach=[&](){if(f.height<f.cartStyle)++f.height;else if(f.height>f.cartStyle)--f.height;};
                    approach();if(!(local.terrain[f.cell]&0x800000))approach();}}
            if(copy)f.frame=lead.frame;
        }else {if(lead.type!=47&&!removedLeader)return out;
            const auto& speedSource=trader->type==45?*trader:lead.type?lead:f;
            const auto speed=context->modelSpeeds.find(speedSource.type);if(speed==context->modelSpeeds.end())return out;
            unsigned steps=std::max(1u,std::min(3u,originalFigureFollowerSteps(unsigned(speed->second),speedSource.routePhase)));
            if(f.leaderLink&&std::max(std::abs(int(f.x)-lead.x),std::abs(int(f.y)-lead.y))>2)++steps;
            if((f.x==f.homeX&&f.y==f.homeY)||(f.x==lead.x&&f.y==lead.y))f.hidden=1;
            for(unsigned n=0;n<steps;++n){if(f.progress>=19){f.progress=20;f.direction=originalFigureDirectionTo(f.x,f.y,lead.priorX,lead.priorY);
                    if(f.direction>7)break;f.previousDirection=f.direction;f.progress=0;}
                else ++f.progress;
                auto interior=f;interior.progress=0;interior.route=1;interior.routePhase=0;
                const auto step=originalFigureFollowRoute(interior,6,terrainFlags);if(!step.state){out.status=step.status;return out;}
                f.subX=step.state->subX;f.subY=step.state->subY;f.height=step.state->height;f.state85=step.state->state85;
                f.hidden=step.state->hidden;f.drawClass=step.state->drawClass;
                if(f.progress==10){const auto crossed=originalFigureCrossCell(f,local);if(crossed!=OriginalFigureUpdateStatus::Computed){out.status=crossed;return out;}
                    terrainFlags=local.terrain[f.cell];}
            }
        }
        // Both live image branches explicitly clear hidden after following.
        if(lead.hidden)f.hidden=1;
    }
    const OriginalFigure* selectedLeader=&f;
    if(f.type==47){selectedLeader=&local.figures.at(size_t(f.leaderLink));
        if(selectedLeader->type==47)selectedLeader=&local.figures.at(size_t(selectedLeader->leaderLink));
        if(selectedLeader->type!=45){const auto zero=local.figures.find(0);if(zero==local.figures.end())return out;selectedLeader=&zero->second;}}
    if(!context->factionModels||selectedLeader->faction>=22)return out;
    const int model=context->factionModels->at(selectedLeader->faction);if(model<0||model>2)return out;
    const uint32_t code=f.type==45?(model==0?0x4e81:model==1?0x4eb4:0x4eb2):(model==0?0x1c12:model==1?0x1c18:0x1c16);
    if(f.type==47&&f.alive==2){const auto group=originalFigureImageGroup(code+1,archives);if(!group||!group->second->animationSpriteCount||f.counter<0)return out;
        f.image=group->first+std::min<unsigned>(unsigned(f.counter/2),group->second->animationSpriteCount-1);f.hidden=0;
        originalFigurePublishWrites(out,f,*context,local);return out;}
    auto draw=f;if(f.type==47&&selectedLeader->action==8)draw.frame=0;
    if(!originalFigureWriteWalkingImage(draw,code,archives,context->view)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    if(f.type==47)f.hidden=0;f.image=draw.image;originalFigurePublishWrites(out,f,*context,local);return out;
}
// 59F6FB selects column zero using the movement heading. Frame 1 reaches
// 4EA120 even if the current animation flag held the counter at that frame.
inline OriginalFigureUpdateStatus originalFigureWildlifeCombatImage(OriginalFigure& f,
    const std::map<uint32_t,const SG3Archive*>& archives,OriginalFigureUpdateContext& context){
    const auto code=originalWildlifeImageCode(f.type,5,0);
    const auto group=originalFigureImageGroup(code,archives);
    if(!group||!context.animationFlags)return OriginalFigureUpdateStatus::MissingGroup;
    const auto frame=originalFigureAdvanceFrame(f.frame,group->second->animationSpriteCount,
        group->second->animationSpeedId,100,*context.animationFlags);
    if(!frame)return OriginalFigureUpdateStatus::MissingGroup;
    f.frame=frame->counter;
    if(!originalFigureWriteWalkingImage(f,code,archives,context.view,false,true,true))
        return OriginalFigureUpdateStatus::MissingGroup;
    if(f.frame==1&&!originalFigureCrtRandomNext(context))return OriginalFigureUpdateStatus::CrtRandomRequired;
    return OriginalFigureUpdateStatus::Computed;
}
// HYPOTHESIS(regional-wildlife-behavior): 59F310/59FC50 share the route machinery
// and 59A480 groups. Use the formation's home as the destination search origin
// until the species-specific threat, herd, and (type 70) overlay virtuals are bound.
inline OriginalFigureFirstUpdate originalRegionalWildlifeUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrain){
    OriginalFigureFirstUpdate out;
    out.updaterVA=saved.type==70?0x59fc50:0x59f310;
    out.status=OriginalFigureUpdateStatus::PheasantContext;
    if(!context||!context->services||!context->passability||!context->cropBase)return out;
    OriginalFigureCandidate candidate(*context);
    auto& local=candidate.get();
    auto f=saved;
    f.freeMovement=f.hidden=0;
    f.secondaryImage=0;
    f.movementMode=f.type>=75?5:f.type==70?21:f.type==72||f.type==74?12:16;
    for(auto& cooldown:f.cooldowns)if(cooldown>0)--cooldown;
    if(f.action==4||f.action==10){
        if(f.action==10&&f.type==70)f.action=4;
        if(f.action==10){if(++f.counter>500)f.action=4;}
        else if(f.counter>=127)f.alive=2;
        else f.counter=int16_t(std::max(0,int(f.counter))+1);
        const auto group=originalFigureImageGroup(originalWildlifeImageCode(f.type,f.action,terrain),archives);
        if(!group||group->second->animationSpriteCount<=0)return out;
        f.image=group->first+std::min({unsigned(std::max(0,int(f.counter))),7u,unsigned(group->second->animationSpriteCount-1)});
    }else{
        if(f.action==5&&f.type==72){
            if(!originalFigureMeleeStep(f,local,terrain)){out.status=OriginalFigureUpdateStatus::CellCombat;return out;}
        }else if(f.action==18||f.action==19||f.action==30){
            const auto& map=*local.passability;
            for(unsigned attempt=0;attempt<8;++attempt){
                const int x=f.homeX+7-int(originalFigureRandomNext(*local.services)%15);
                const int y=f.homeY+7-int(originalFigureRandomNext(*local.services)%15);
                if(x<0||y<0||unsigned(x)>=map.spawn.side||unsigned(y)>=map.spawn.side)continue;
                const auto cell=*local.cropBase+228*y+x;
                if(!(map.cells.at(cell)&0x51c))continue;
                f.destinationX=int16_t(x);f.destinationY=int16_t(y);f.destinationCell=uint32_t(cell);break;
            }
            if(f.route>0&&f.route<1000&&local.services->routeOwners[f.route]==int(f.slot))
                local.services->routeOwners[f.route]=0;
            f.route=0;f.action=32;
        }else if(f.action==32){
            const auto speed=context->modelSpeeds.find(f.type);
            if(speed==context->modelSpeeds.end()||speed->second<0||speed->second>255)return out;
            const auto movementMode=f.movementMode;
            f.movementMode=5; // Use the admitted wildlife flood until modes 12/16/21 are bound.
            const auto moved=originalFigureFollowRouteCandidate(f,std::max(1,speed->second/2),terrain,local);
            if(!moved.state){out.status=moved.status;return out;}
            f=*moved.state;f.movementMode=movementMode;
            if(f.action==32&&f.direction>=8){f.action=31;f.idleCounter=0;}
        }else if(f.action==31){
            if(++f.idleCounter>=200)f.action=30;
        }else return out;
        if(f.action==5){
            out.status=originalFigureWildlifeCombatImage(f,archives,local);
            if(out.status!=OriginalFigureUpdateStatus::Computed)return out;
        }else if(!originalFigureWriteWalkingImage(f,originalWildlifeImageCode(f.type,f.action,terrain),archives,context->view,true,true,true)){
            out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    }
    originalFigurePublishWrites(out,f,*context,local);
    return out;
}
inline OriginalFigureFirstUpdate originalPheasantFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x59f310;out.status=OriginalFigureUpdateStatus::PheasantPredicates;
    if(saved.type!=76)return out;
    if(saved.action!=4&&saved.action!=5&&saved.action!=10&&saved.action!=18&&saved.action!=19&&saved.action!=30&&saved.action!=31&&saved.action!=32)return out;
    if((saved.action==18||saved.action==19||saved.action==30)&&(!context||!context->services||!context->passability)){
        out.status=OriginalFigureUpdateStatus::PheasantDestination;return out;}
    if(!context||context->view>6||(context->view&1)||!context->figures.count(saved.slot)||!originalFigureAnimalRegistryBound(*context)){
        out.status=OriginalFigureUpdateStatus::PheasantContext;return out;}
    uint32_t linkedBuilding=saved.linkedBuilding;
    if(linkedBuilding){
        if(!context->hunterLinks){out.status=OriginalFigureUpdateStatus::PheasantBuilding;return out;}
        const auto found=context->hunterLinks->find(linkedBuilding);
        if(found==context->hunterLinks->end()){out.status=OriginalFigureUpdateStatus::PheasantBuilding;return out;}
        const auto& b=found->second;
        if(!b.enabled||(b.alive!=1&&b.alive!=3)||!b.workers)linkedBuilding=0;
    }
    const auto distance=[&](const OriginalFigure& f){return std::max(std::abs(int(saved.x)-f.x),std::abs(int(saved.y)-f.y));};
    const auto linked=[&](uint32_t slot)->const OriginalFigure*{
        const auto found=context->figures.find(slot);return found==context->figures.end()?nullptr:&found->second;};
    auto f=saved;f.image=f.secondaryImage=0;
    std::optional<OriginalFigureCandidate> candidate;OriginalFigureUpdateContext* local=nullptr;
    bool clearRoadblock=false;
    std::optional<OriginalFigureSavedServices> updatedServices;
    f.linkedBuilding=linkedBuilding;
    bool threatened=false;
    if(f.action!=4){
        const auto setThreat=[&](uint32_t slot,int range){
            // +AC and +B0 also alias the four projectile words.
            f.threat=slot;f.threatDistance=uint32_t(range);
            f.projectileDistance=int16_t(slot);f.projectileStartHeight=0;
            f.projectileTargetHeight=int16_t(range);f.projectileEndHeight=0;
        };
        const auto qualifies=[&](uint32_t slot)->std::optional<bool>{
            if(!slot)return false;
            const auto* other=linked(slot);
            if(!other)return std::nullopt;
            return originalFigurePheasantThreat(*other,*context);
        };
        out.status=OriginalFigureUpdateStatus::PheasantThreat;
        const auto targetQualified=qualifies(f.target>0?uint32_t(f.target):0);
        if(!targetQualified)return out;
        if(*targetQualified)setThreat(uint32_t(f.target),distance(*linked(f.target)));
        else if(f.attackerCount){
            // 59EA3F visits both saved attacker words in order.
            for(const auto slot:f.attackers){
                const auto valid=qualifies(uint32_t(slot));
                if(!valid)return out;
                if(*valid&&distance(*linked(slot))<=3){setThreat(uint32_t(slot),distance(*linked(slot)));break;}
            }
        }
        const auto previousQualified=qualifies(f.threat);
        if(!previousQualified)return out;
        threatened=*previousQualified&&distance(*linked(f.threat))<=3;
        if(!threatened){
            setThreat(0,100);
            if(context->cellHeads.size()!=51984||!context->cropBase){
                // A detached figure can establish an empty search, but cannot
                // choose between candidates without the original cell links.
                for(const auto& [slot,other]:context->figures){
                    if(distance(other)<=3&&originalFigurePheasantThreat(other,*context)!=false)return out;
                }
            }else{
                const auto visit=[&](int x,int y){
                    const int cell=int(*context->cropBase)+x+228*y;
                    if(cell<0||cell>=51984)return true;
                    unsigned visited=0;
                    for(size_t slot=context->cellHeads[cell];slot;){
                        const auto* other=linked(uint32_t(slot));
                        if(!other||++visited>=2000)return false;
                        const auto valid=originalFigurePheasantThreat(*other,*context);
                        if(!valid)return false;
                        if(*valid&&distance(*other)<=3){setThreat(uint32_t(slot),distance(*other));threatened=true;break;}
                        slot=other->next;
                    }
                    return true;
                };
                // 59DDE0: top, left, right, bottom in ascending coordinate
                // order. 59DCE0 keeps the first qualifying link of a cell.
                for(int ring=0;ring<=3&&!threatened;++ring){
                    for(int x=f.x-ring;x<=f.x+ring&&!threatened;++x)if(!visit(x,f.y-ring))return out;
                    for(int y=f.y-ring;y<=f.y+ring&&!threatened;++y)if(!visit(f.x-ring,y))return out;
                    for(int y=f.y-ring;y<=f.y+ring&&!threatened;++y)if(!visit(f.x+ring,y))return out;
                    for(int x=f.x-ring;x<=f.x+ring&&!threatened;++x)if(!visit(x,f.y+ring))return out;
                }
            }
        }
    }
    //0x59E670 preserves a valid target INCLUDING self. Search0x59DBD0 excludes
    // self, visits the process animal vector, and returns the
    // nearest<=16, stopping early at <=12. Its output is the VECTOR ORDINAL, which
    //0x59E773 then uses as a pool slot, even0. Preserve that original quirk.
    const auto* target=linked(f.herdTarget);bool herdQualified=true;
    if(!f.herdTarget||!target||!target->alive||target->action==4||target->type!=76||distance(*target)>12){
        f.herdTarget=0;f.herdDistance=100;herdQualified=false;
        uint32_t ordinal=0,chosen=0;int nearest=16;bool found=false;
        for(size_t slot:originalFigureAnimalSlots(*context)){const auto entry=context->figures.find(slot);if(entry==context->figures.end()){out.status=OriginalFigureUpdateStatus::PheasantContext;return out;}const auto& candidate=entry->second;
            if(candidate.slot!=f.slot&&candidate.alive&&candidate.type==76&&candidate.action!=4&&distance(candidate)<=nearest){
                nearest=distance(candidate);chosen=ordinal;if(nearest<=12){found=true;break;}}
            ++ordinal;
        }
        found|=chosen!=0; //59DCB9 reports a nonzero ordinal after the full scan.
        if(found){const auto* reread=linked(chosen);if(!reread){out.status=OriginalFigureUpdateStatus::PheasantContext;return out;}
            f.herdTarget=chosen;f.herdDistance=uint32_t(distance(*reread));herdQualified=true;}
    }
    //0x59E350 is side-effect-free false for this class:virtual+1AC=0x413A00.
    //0x59EBD0's read-only spawn proximity result is unused by actions31/32.
    f.movementMode=5; //VA0x85CD84/file0x45CD84, type76 row+2C.
    f.freeMovement=0;f.hidden=0;
    for(auto& cooldown:f.cooldowns)if(cooldown>0)--cooldown;
    if(f.action==4||f.action==10){
        if(f.action==10){if(!f.counter&&!context->soundEffectsEnabled)return out; //59F401->4EA090:simulation-neutral audio,as above.
            f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>500)f.action=4;
        }else {if(f.counter<0)f.counter=0;f.counter=originalFigureWord(int(f.counter)+1);if(f.counter>127){f.counter=127;f.alive=2;}}
        const auto group=originalFigureImageGroup(0x4c2d,archives);if(!group||f.counter<0)return out;
        f.image=group->first+unsigned(std::min<int>(f.counter,7));originalFigurePublishUnchanged(out,f,*context);return out;
    }
    if(saved.action==5){
        candidate.emplace(*context);local=&candidate->get();
        if(!originalFigureMeleeStep(f,*local,terrainFlags)){out.status=OriginalFigureUpdateStatus::CellCombat;return out;}
    }else if(saved.action==18||saved.action==19||saved.action==30){
        // 59F7EC maps action18 to the default predicate chain at 59F5DE,
        // just like action30. It does not enter action31 before that chain.
        // 59F080 uses the usual spawn search when the threat is within five
        // cells. 59EFD0 cannot make this species attack (+80 returns false).
        // When outside spawn proximity, 59EDD0 invokes
        // 59EDE0 first; its successful destination ends the chain. When near
        // a spawn, 59F624 skips that call and an unsuccessful herd predicate
        // admits 59E7B0 before the final destination call. No movement follows.
        out.status=OriginalFigureUpdateStatus::PheasantDestination;
        const bool nearSpawn=std::any_of(context->passability->spawn.spawns.begin(),context->passability->spawn.spawns.end(),[&](const auto& p){
            return std::max(std::abs(int(f.x)-p.first),std::abs(int(f.y)-p.second))<=14;});
        // HYPOTHESIS(pheasant-threat-no-reachable-spawn): the positive
        // 59F080 path expects a reachable spawn. The existing no-spawn
        // retirement guard below still covers the bounded fallback domain.
        if(!herdQualified&&nearSpawn&&(!threatened||f.threatDistance>5)){
            //59E7B0 retries herd search with maximum100/early12. Its search
            // returns an animal-vector ordinal, then pool-rereads that ordinal.
            // EBX/EDI stay -1 on this search branch (59E860..59E8D7).
            uint32_t ordinal=0,chosen=0;int nearest=100;bool found=false;
            for(size_t slot:originalFigureAnimalSlots(*context)){const auto entry=context->figures.find(slot);if(entry==context->figures.end())return out;const auto& candidate=entry->second;
                if(candidate.slot!=f.slot&&candidate.alive&&candidate.type==76&&candidate.action!=4&&distance(candidate)<=nearest){
                    nearest=distance(candidate);chosen=ordinal;if(nearest<=12){found=true;break;}}
                ++ordinal;}
            found|=chosen!=0;
            if(found){const auto reread=context->figures.find(chosen);if(reread==context->figures.end())return out;
                f.herdTarget=chosen;f.herdDistance=uint32_t(distance(reread->second));auto services=*context->services;
                f.destinationX=originalFigureWord(-1+12-originalFigureRandomNext(services)%26);
                f.destinationY=originalFigureWord(-1+12-originalFigureRandomNext(services)%26);
                if(!context->cropBase)return out;
                f.destinationCell=uint32_t(int64_t(*context->cropBase)+f.destinationX+228LL*f.destinationY);
                if(f.route>0){if(f.route>=1000)return out;if(services.routeOwners[f.route]==int(f.slot))services.routeOwners[f.route]=0;f.route=0;}
                f.action=32;updatedServices=std::move(services);
            }
        }
        if(!updatedServices){
            const auto& map=*context->passability;
            const auto reached=originalFigureReachableCells(map,f.x,f.y);
            if(!reached)return out;
            const auto reachable=[&](int x,int y){
                const int64_t cell=int64_t(map.spawn.cropBase)+x+int64_t(y)*228;
                if(cell<0||cell>=51984)return false;
                return (*reached)[size_t(cell)]!=0;
            };
            int best=500,spawnX=0,spawnY=0;
            for(const auto& spawn:map.spawn.spawns){const int distance=std::max(std::abs(int(f.x)-spawn.first),std::abs(int(f.y)-spawn.second));
                if(distance>=best)continue;
                if(reachable(spawn.first,spawn.second)){best=distance;spawnX=spawn.first;spawnY=spawn.second;}}
            if(best==500){
                // 59F666 checks the region after both herd and spawn predicates.
                // Region 1 admits type 76 at 59C9D0. Repeating the same spawn
                // search at 59F6A7 cannot reach one, so 59F6B5 retires the bird.
                if(context->animalRegion!=1 || (!nearSpawn&&!herdQualified))return out;
                f.alive=2;originalFigurePublishUnchanged(out,f,*context);return out;
            }
            auto services=*context->services;bool found=false;unsigned scale=3;
            for(unsigned attempt=0;attempt<=1000;++attempt){
                if(attempt==500||attempt==750)++scale;
                int x=spawnX,y=spawnY;
                if(attempt<1000){x+=int(14*scale/4)-originalFigureRandomNext(services)%int(15*scale/2);
                    y+=int(14*scale/4)-originalFigureRandomNext(services)%int(15*scale/2);}
                if(reachable(x,y)){f.destinationX=int16_t(x);f.destinationY=int16_t(y);
                    f.destinationCell=uint32_t(int64_t(map.spawn.cropBase)+x+int64_t(y)*228);found=true;break;}
            }
            if(!found)return out; // Success at the reachable spawn is guaranteed at1000.
            if(f.route>0){if(f.route>=1000)return out;
                if(services.routeOwners[f.route]==int(f.slot))services.routeOwners[f.route]=0;f.route=0;}
            f.action=32;updatedServices=std::move(services);
        }
    }else if(threatened){
        f.action=30; // 59F449 / 59F485 branch before either idle or route updates.
    }else if(saved.action==31){
        f.idleCounter+=1; //0x4C9750 increments modulo32 before signed >=200.
        const int64_t idle=f.idleCounter>INT32_MAX?int64_t(f.idleCounter)-4294967296LL:f.idleCounter;
        if(idle>=200)f.action=30;
    }else if(!herdQualified&&f.herdTarget){f.action=30;} //59F48D..496: nonzero +BC enters30; zero continues walking.
    else {
        const auto speed=context->modelSpeeds.find(76);
        if(speed==context->modelSpeeds.end()||speed->second<0||speed->second>255){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        //0x59F498 halves model speed before the shared fractional schedule.
        const unsigned half=speed->second<=3?1:unsigned(speed->second)/2;
        const auto schedule=originalFigureMovementSteps(half,f.routePhase);
        const bool interior=f.route>0&&f.direction<8&&f.progress<19&&
            unsigned(f.progress)+schedule.first<19&&!(f.progress<10&&unsigned(f.progress)+schedule.first>=10);
        if(schedule.first&& !interior){candidate.emplace(*context);local=&candidate->get();}
        // local is already the private pheasant candidate. A refusal discards
        // it, so the public route wrapper's second full copy is unnecessary.
        const auto route=f.route;const auto movement=originalFigureFollowRouteInContext(f,half,terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if((!half||schedule.first)&&(route>0||f.direction<8)){if(local)local->roadblockGate=0;else clearRoadblock=true;}
        if(f.direction==10)f.action=30; //59F4C3->4E1B00,59F540: failed route restarts destination predicates next call.
        else if(f.direction==9){if(f.target>0){out.status=OriginalFigureUpdateStatus::PheasantRoute;return out;}f.action=30;}
        else if(f.direction==8){
            //59F1C0 ->59E550: Pheasant+1B4=413A00(false), then
            //4C9740 clears idle counter and enters31, without movement.
            f.idleCounter=0;f.action=31;
        }else if(f.direction>=8){out.status=OriginalFigureUpdateStatus::PheasantRoute;return out;}
        //0x4E1B00/0x59D880/0x59D860/0x4E1AF0 inspect only direction
        //10/9/8 respectively;in-cell direction0..7 reaches no arrival writes.
    }
    if(f.action==5){
        if(!local){out.status=OriginalFigureUpdateStatus::CellCombat;return out;}
        out.status=originalFigureWildlifeCombatImage(f,archives,*local);
        if(out.status!=OriginalFigureUpdateStatus::Computed)return out;
        originalFigurePublishWrites(out,f,*context,*local);
        return out;
    }
    //Action31 uses entry3;the just-entered30 uses entry9. Terrain replacement
    // applies before frame advance;both speed arguments are0.
    const uint32_t code=(terrainFlags&0x0c000100)?0x4c2b:f.action==31?0x4c2c:0x4c2b;
    const auto group=originalFigureImageGroup(code,archives);
    if(!group){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    const auto advanced=originalFigureAdvanceFrame(f.frame,group->second->animationSpriteCount,group->second->animationSpeedId,0,{});
    if(!advanced){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    f.frame=advanced->counter;
    int direction=f.direction<8?f.direction:f.previousDirection;
    direction-=int(context->view);if(direction<0)direction+=8;
    const auto directions=group->second->animationDirections;
    if(f.direction>127||f.previousDirection>127||direction<0||!directions||directions>8){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    const uint64_t image=uint64_t(group->first)+f.frame*directions+std::min(unsigned(direction),unsigned(directions)-1);
    if(image>>14!=group->first>>14||(image&0x3fff)>=archives.at(code>>9)->sprites.size()){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    f.image=uint32_t(image);if(local)originalFigurePublishWrites(out,f,*context,*local);else originalFigurePublishUnchanged(out,f,*context);
    if(clearRoadblock)out.roadblockGate=0;
    if(updatedServices)out.services=std::move(updatedServices);return out;
}
// One per-type virtual update, after callback clearing, with an explicit k=1
// premise. This does not claim to run the entire figure-pool/city pass. Kind13
// with no cell crossing has no world, RNG, speed or owner dependency. Crossing
// needs the cell-list mutations at0x4EA610/0x4EA3B0 and is explicitly refused.
// 5C8330: local outgoing diplomat's initial wait and free walk to a road.
// The road-following and 495A50 empire event remain separate strict boundaries.
inline OriginalFigureFirstUpdate originalDiplomatFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context){
    OriginalFigureFirstUpdate out;out.updaterVA=0x5c8330;
    if(!context||saved.type!=43||saved.runtimeClass!=OriginalFigureClass::Figure||!context->figures.count(saved.slot)||
       !context->buildings||!context->buildings->count(size_t(saved.owner))||!context->tradeBridge||
       saved.faction!=context->tradeBridge->currentFaction||(saved.action!=6&&saved.action!=7))return out;
    const auto model=context->models.find(43);if(model==context->models.end()||model->second[15]==INT32_MIN)return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    f.movementMode=3;f.secondaryImage=0;f.frame=uint8_t((unsigned(f.frame)+1)%12);
    if(f.action==6){f.counter=originalFigureWord(int(f.counter)+1);f.hidden=1;f.frame=0;
        if(f.counter>=100){OriginalFigureBuildingLink point;point.x=f.x;point.y=f.y;point.size=1;
            const auto road=originalFigureRankedRoadTarget(point,local,5);if(!road||!*road)return out;
            f.action=7;f.destinationX=(**road).first;f.destinationY=(**road).second;
            originalFigureFreeTarget(f);f.roamSteps=0;}
    }else {f.freeMovement=1;f.hidden=1;const auto moved=originalFigureFreeStepCandidate(f,local);
        if(!moved)return out;f=moved->first;
        if(moved->second){if(!local.migrationRoadEndpoints)return out;
            f.action=8;f.destinationX=local.migrationRoadEndpoints->at(0);f.destinationY=local.migrationRoadEndpoints->at(1);
            f.roamSteps=0;f.progress=20;}
        f.hidden=bool(f.cellMovement);
    }
    if(!originalFigureWriteWalkingImage(f,0x5004,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 488E70: outgoing emissary, from dispatch through departure or death.
inline OriginalFigureFirstUpdate originalTradeEmissaryFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x488e70;
    if(!context||saved.type!=44||saved.runtimeClass!=OriginalFigureClass::Emissary||!context->figures.count(saved.slot)||
       !context->tradeBridge||saved.faction!=context->tradeBridge->currentFaction||(saved.action!=4&&saved.action!=6&&saved.action!=7&&saved.action!=8))return out;
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.movementMode=3;f.secondaryImage=0;f.frame=uint8_t((unsigned(f.frame)+1)%12);
    if(f.action==4){ // 488ED1 updates the corpse timer; 48923B selects linear group 4C18.
        originalFigureCorpseCountdown(f);
        const auto draw=figureImage(originalFigureImageInputs(f),archives,terrainFlags,context->view);
        if(draw.status!=OriginalFigureImageStatus::Selected){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        f.image=draw.image;originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(f.action==6){f.counter=originalFigureWord(int(f.counter)-1);f.hidden=1;f.frame=0;
        if(f.counter<=0){OriginalFigureBuildingLink point;point.x=f.x;point.y=f.y;point.size=1;
            const auto road=originalFigureRankedRoadTarget(point,local,5);if(!road||!*road)return out;
            f.action=7;f.destinationX=(**road).first;f.destinationY=(**road).second;originalFigureFreeTarget(f);f.roamSteps=0;}
    }else if(f.action==7){f.freeMovement=1;f.hidden=1;const auto moved=originalFigureFreeStepCandidate(f,local);
        if(!moved)return out;f=moved->first;
        if(moved->second){if(!local.migrationRoadEndpoints)return out;f.action=8;
            f.destinationX=local.migrationRoadEndpoints->at(0);f.destinationY=local.migrationRoadEndpoints->at(1);f.roamSteps=0;f.progress=20;}
        f.hidden=bool(f.cellMovement);
    }else{f.freeMovement=f.hidden=0;const auto speed=context->modelSpeeds.find(44);
        if(speed==context->modelSpeeds.end()){out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
        const auto movement=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!movement.state){out.status=movement.status;return out;}f=*movement.state;
        if(f.direction==8){if((f.linkedBuilding!=4&&f.linkedBuilding!=1)||f.emissaryPayload[0]>=22)return out;
            out.diplomacyDeparture=f;f.alive=2;}
        if(f.direction==9||f.direction==10)f.alive=2;
    }
    if(!originalFigureWriteWalkingImage(f,0x4c17,archives,context->view,false,false)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    originalFigurePublishWrites(out,f,*context,local);return out;
}
inline bool originalThiefSteal(OriginalFigureBuildingLink& h,OriginalFigureUpdateContext& c){
    if(h.type==11||!h.houseGoods||!c.services||!c.services->population)return false;
    constexpr unsigned columns[]{12,9,10,11,13,13,17},goods[]{3,1,2,6,4,5,0};
    std::array<int,7> demand{};
    for(unsigned k=0;k<7;++k){
        const auto& table=k==6?c.houseCapacities:c.houseMarketModels[columns[k]];
        const auto row=table.find(h.houseModel);if(row==table.end()||row->second<0||row->second>INT32_MAX/2)return false;
        const int current=k==6&&!h.accepting?0:h.houseGoods->at(goods[k]);
        const int baseline=row->second*2;
        demand[k]=k==6?(current/4>baseline?current/4:baseline/4):std::max(baseline/4,current/4);
    }
    for(unsigned k=0;k<7;++k){auto& stock=h.houseGoods->at(goods[k]);
        stock=originalFigureWord(std::max(0,int(stock)-demand[k]));}
    auto& p=*c.services->population;++p.theftsMonth;++p.theftsYear;
    return true;
}
// 5F04A0 keeps the registered civic target in EDI. The house search
// returns in EAX; its route writes survive even though that return is unused.
inline bool originalCriminalChooseTarget(OriginalFigure& f,OriginalFigureUpdateContext& c){
    if(f.type==17){
        for(int type:{209,110}){
            // HYPOTHESIS(criminal-civic-register): resolve a unique live instance
            // for each original registration (130F968, 1312010).
            size_t registered=0;
            for(const auto& [slot,b]:*c.buildings){
                if(b.type!=type||(b.alive!=1&&b.alive!=3))continue;
                if(registered||!slot||slot>INT16_MAX)return false;
                registered=slot;
            }
            if(!registered)continue;
            const auto burning=c.buildingBurning.find(registered);
            if(burning==c.buildingBurning.end())return false;
            if(burning->second)continue;
            const auto& target=c.buildings->at(registered);
            f.delivery=int16_t(registered);
            f.destinationX=target.roadX;f.destinationY=target.roadY;f.action=7;
            return true;
        }
    }
    // HYPOTHESIS(thief-house-registry-order): use slot order for 5177B0.
    std::vector<size_t> candidates;
    constexpr unsigned goods[]{3,1,2,6,4,5,0};
    for(const auto& [slot,b]:*c.buildings){
        if(b.type<11||b.type>17||(b.alive!=1&&b.alive!=3)||!b.accepting)continue;
        if(!b.houseGoods)return false;
        for(unsigned index:goods)if(b.houseGoods->at(index)>0){candidates.push_back(slot);break;}
    }
    if(!candidates.empty()){
        // 4E7FEF clears the caller's own route before 4E25A0 scans owners.
        c.figures.at(f.slot).route=0;
        if(!originalFigureGoodsRoute(f,c,candidates,false))return false;
    }
    return c.criminalFallback&&c.criminalFallback(c,f);
}
// 4C7580 dispatches types 14..17 to 4D0390. 5F04A0 changes a freshly
// allocated beggar/mugger from action 6 to 1 without target selection.
// The shared criminal effects at 4EACD0 and home/cleanup paths remain strict.
inline constexpr uint32_t originalCriminalWalkingGroup(unsigned type){
    return type==14?0x4c05:type==15?0x4c28:type==16?0x4c4c:0x4c49;
}
inline OriginalFigureFirstUpdate originalCriminalFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context,uint32_t terrainFlags){
    OriginalFigureFirstUpdate out;out.updaterVA=0x4d0390;out.status=OriginalFigureUpdateStatus::CriminalService;
    if((saved.type<14||saved.type>17)||!context||!context->figures.count(saved.slot)||!context->buildings||saved.owner<=0)return out;
    const auto owner=context->buildings->find(size_t(saved.owner));
    if(owner==context->buildings->end()||owner->second.type<2||owner->second.type>17)return out;
    const auto model=context->models.find(saved.type);const auto speed=context->modelSpeeds.find(saved.type);
    if(model==context->models.end()||model->second[15]==INT32_MIN||speed==context->modelSpeeds.end()||speed->second<0||speed->second>255){
        out.status=OriginalFigureUpdateStatus::MovementModel;return out;}
    OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
    f.movementMode=1;f.secondaryImage=0;f.roamLimit=originalFigureWord(int((int64_t(model->second[15])*96)%65536));
    if(f.type==16||f.type==17)f.roamSteps=0; // 4D03E3
    if(originalFigureWatchOpponent(f.type)&&f.action==5){
        if(!originalFigureMeleeStep(f,local,terrainFlags))return out;
    }else if(originalFigureWatchOpponent(f.type)&&f.action==4){
        originalFigureCorpseCountdown(f);
    }else if((f.type==16||f.type==17)&&f.action==6){
        if(!originalCriminalChooseTarget(f,local))return out;
    }else if(f.type==17&&f.action==7){ // 4D043E -> 4E47A0 then 5F0B50 on arrival.
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.direction==8){f.counter=51;f.action=10;}
        else if(f.direction==9&&f.route>0){
            if(!local.services||f.route>=1000)return out;
            if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;
            f.route=0;
        }else if(f.direction==10)f.alive=2;
    }else if(f.type==17&&f.action==10){ // 5F0800 faces the target, then tests the old signed timer.
        const auto target=local.buildings->find(size_t(f.delivery));
        if(target==local.buildings->end())return out;
        const auto& b=target->second;
        f.direction=originalFigureAttackDirection(f.x,f.y,b.x,b.y);
        const bool house=b.type>=11&&b.type<=17;
        if((!house&&b.type!=209&&b.type!=110)||(b.alive!=1&&b.alive!=3)){
            if(!originalCriminalChooseTarget(f,local))return out;
        }else{
            const auto before=f.counter;f.counter=originalFigureWord(int(f.counter)-1);
            if(before<=0){
                if(house||!local.banditIgnite||!local.banditIgnite(local,size_t(f.delivery)))return out;
                f.alive=2;
            }
        }
    }else if(f.type==17)return out;
    else if(f.type==16){
        if(f.action==7){const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
            if(f.direction==8){ // 5F0B81 -> 5F05D0, then generic ordered removal.
                const auto target=local.buildings->find(size_t(f.delivery));
                if(target==local.buildings->end())return out;
                auto& h=target->second;
                if(h.type<11||h.type>17||(h.alive!=1&&h.alive!=3)){f.alive=2;}
                else {
                        if(!originalThiefSteal(h,local))return out;
                        // 547E60(212) is a transient notification; its display gate does not alter city state.
                        f.alive=2;
                }
            }else if(f.direction==9&&f.route>0){
                if(!local.services||f.route>=1000)return out;
                if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;
            }else if(f.direction==10)f.alive=2;else if(f.direction>10)return out;
        }else return out;
    }else if(f.action==6)f.action=1;
    else if(f.type==15&&f.action==8){ // 4D0492: finish the victim only after the signed countdown expires.
        f.counter=originalFigureWord(int(f.counter)-1);
        if(f.counter<=0){
            if(f.target<0||size_t(f.target)==f.slot)return out;
            const auto victim=local.figures.find(size_t(f.target));
            if(victim==local.figures.end()||(f.target!=0&&!victim->second.type))return out;
            const auto& target=victim->second;
            // Both the base Figure and 7ACD68+F4 (Emissary) use 4C7570.
            if(target.runtimeClass!=OriginalFigureClass::Figure&&
               !(target.type==44&&target.runtimeClass==OriginalFigureClass::Emissary))return out;
            victim->second.alive=2;f.action=6;
        }
    }
    else if(f.action==1){
        const bool returning=f.roamSteps>=f.roamLimit||
            (int(f.roamSteps)>=int(f.roamLimit)*4/5&&f.x==f.roamOriginX&&f.y==f.roamOriginY);
        f.hidden=0;
        if(returning){ // 4E3B15: house +19C/416AF0 chooses the road-point origin when +1C is nonzero.
            auto origin=owner->second;if(origin.serviceCount){origin.x=origin.roadX;origin.y=origin.roadY;}
            const auto road=originalFigureRankedRoadTarget(origin,local);if(!road)return out;
            if(*road){
                f.action=2;f.destinationX=(**road).first;f.destinationY=(**road).second;f.roamSteps=0;
                if(f.route>0){if(!local.services||f.route>=1000)return out;
                    if(local.services->routeOwners[f.route]==int(f.slot))local.services->routeOwners[f.route]=0;f.route=0;}
            }else {f.alive=2;const auto moved=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
                if(!moved.state){out.status=moved.status;return out;}f=*moved.state;}
        }else {const auto moved=originalFigureRoamCandidate(f,unsigned(speed->second),terrainFlags,local);
            if(!moved.state){out.status=moved.status;return out;}f=*moved.state;}
        f.roamSteps=originalFigureWord(int(f.roamSteps)+1);if(f.roamSteps>=f.roamLimit)f.alive=2;
    }else if(f.action==2){ // 4E3BB8: reaching or failing the route retires the figure.
        const auto moved=originalFigureFollowRouteCandidate(f,unsigned(speed->second),terrainFlags,local);
        if(!moved.state){out.status=moved.status;return out;}f=*moved.state;
        if(f.direction==8||f.direction==9||f.direction==10)f.alive=2;else if(f.direction>7)return out;
        f.roamSteps=originalFigureWord(int(f.roamSteps)+1);if(f.roamSteps>=f.roamLimit)f.alive=2;
    }else return out;
    if(originalFigureWatchOpponent(f.type)&&f.action==4){
        const uint32_t death=f.type==15?0x4c2a:f.type==16?0x4c4e:0x4c4b;
        if(!originalFigureWriteDeathImage(f,death,archives)){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    // 4D0530 selects the next image group for attacking and incident actions.
    const uint32_t walking=originalCriminalWalkingGroup(f.type);
    const uint32_t code=walking+unsigned(f.type!=14&&(f.action==5||f.action==8||f.action==10));
    if(!originalFigureWriteWalkingImage(f,code,archives,context->view,true,false,true)){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    if(originalFigureWatchOpponent(f.type)&&f.action==5&&f.frame==1&&!originalFigureCrtRandomNext(local)){
        out.status=OriginalFigureUpdateStatus::CrtRandomRequired;return out;
    }
    originalFigurePublishWrites(out,f,*context,local);return out;
}
// 4E291B dispatches the virtual before checking alive for 4EA080.
// A preceding mugger can mark an action-4 victim during this same pool pass.
// Type19 action4 (4CBF6C) reaches only 4E6470 and the 4CB910 record-local
// image tail, so a struck goods cart may also run this call before unlink.
inline bool originalFigureCanRunVirtual(const OriginalFigure& f){
    // 4CAC59 selects a migrant's action-7 road step even after a later
    // slot marked it for removal. The pool tests alive after the call.
    if(f.alive==2&&f.type==13&&f.action==7)return true;
    // 4D049D can mark a later hunter; 4D2FC7 still runs before removal.
    if(f.alive==2&&f.type==40&&f.action==4)return true;
    return f.alive==1 || (f.alive==2 &&
        (f.type==19&&f.action==6&&f.age>19584&&f.delivery==0&&f.counter<30)) || (f.alive==2 &&
        (originalFigureWildlifeType(f.type) || f.type==47 || (f.type==10&&f.subtype==100&&f.action==11) || (f.action==4 && ((f.type>=10&&f.type<=13) || f.type==19 || f.type==20 || f.type==21 || f.type==22 || f.type==23 || f.type==24 || f.type==25 || f.type==26 || f.type==27 || f.type==28 || f.type==30 || f.type==31 || f.type==32 || f.type==34 || f.type==35 || f.type==36 || f.type==39 || f.type==41 || (f.type==44&&f.runtimeClass==OriginalFigureClass::Emissary) || f.type==45 || f.type==80))));
}
inline OriginalFigureFirstUpdate originalFigureFirstUpdate(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalFigureUpdateContext* context=nullptr,uint32_t terrainFlags=0,
    uint8_t* treeAvailability=nullptr,bool captureSharedState=true){
    OriginalFigureFirstUpdate out;
    if(!saved.slot||saved.slot>=2000||!originalFigureCanRunVirtual(saved)||saved.updateOwner){out.status=OriginalFigureUpdateStatus::DispatchGate;return out;}
    if(saved.type!=76&&originalFigureWildlifeType(saved.type))return originalRegionalWildlifeUpdate(saved,archives,context,terrainFlags);
    if(saved.runtimeClass==OriginalFigureClass::Pheasant)return originalPheasantFirstUpdate(saved,archives,context,terrainFlags);
    if(saved.runtimeClass==OriginalFigureClass::Emissary)return originalTradeEmissaryFirstUpdate(saved,archives,context,terrainFlags);
    if(originalSavedShrineEffect(saved)&&context&&archives.count(26)){
        const auto group=originalFigureImageGroup(0x1c5e,archives);
        if(!group||saved.image!=group->first+saved.frame)return out;
        auto f=saved;f.frame=uint8_t((f.frame+1)%8);f.image=group->first+f.frame;
        out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;
    }
    if(originalSavedNuWa(saved)&&context){
        // HYPOTHESIS(saved-nuwa-patrol): ALL HEROES row 0 speed is 8.
        // The December visitor stayed at her shrine through age 95, then
        // walked 29 substeps towards the next shrine by age 126. Repeat
        // that initial wait when choosing another staffed shrine.
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();
        auto f=saved;
        if(!f.route&&f.x==f.destinationX&&f.y==f.destinationY&&f.age%105==0&&
           local.buildings&&local.cropBase){
            const OriginalFigureBuildingLink* next=nullptr;
            for(const auto& [slot,b]:*local.buildings){
                if(b.type!=214||b.alive!=1||!b.workers||!b.roadDistance||
                   (b.roadX==f.x&&b.roadY==f.y))continue;
                if(!next)next=&b;
                if(slot>size_t(f.owner)){next=&b;break;}
            }
            if(next){
                f.destinationX=next->roadX;f.destinationY=next->roadY;
                f.destinationCell=uint32_t(int64_t(*local.cropBase)+f.destinationX+228LL*f.destinationY);
            }
        }
        const bool moving=f.route||f.x!=f.destinationX||f.y!=f.destinationY;
        if(moving){
            const auto move=originalFigureFollowRouteCandidate(f,8,terrainFlags,local);
            if(!move.state){out.status=move.status;return out;}
            f=*move.state;
        }
        if(!originalSavedNuWaPose(f,archives,context->view,moving))return out;
        originalFigurePublishWrites(out,f,*context,local);return out;
    }
    if(saved.runtimeClass!=OriginalFigureClass::Figure)return out;
    if(saved.type==2){out.updaterVA=0x4ce000;out.status=OriginalFigureUpdateStatus::EffectState;
        if(!context||!context->buildings||!saved.effectAnimation||!context->animationFlags)return out;
        auto f=saved;const auto owner=context->buildings->find(size_t(f.delivery));
        const auto burning=context->buildingBurning.find(size_t(f.delivery));
        if(owner==context->buildings->end()||burning==context->buildingBurning.end())return out;
        if(!burning->second||owner->second.type!=f.subtype||owner->second.alive==4||!owner->second.alive)f.alive=2;
        const auto group=originalFigureImageGroup(0x2205+uint32_t(*saved.effectAnimation),archives);
        if(!group)return out;auto eligibility=*context->animationFlags;
        // HYPOTHESIS(flame-speed3-clock-eligible): the reference's speed-3
        // flag stayed set at every observed flame update 638..643. The
        // elapsed-time model and other animation speeds remain unverified.
        if(context->flameSpeed3EligibleHypothesis&&group->second->animationSpeedId==3)eligibility[3]=true;
        const auto frame=originalFigureAdvanceFrame(f.effectFrame,group->second->animationSpriteCount,
            group->second->animationSpeedId,100,eligibility);if(!frame)return out;
        f.progress=f.effectFrame=frame->counter;f.freeMovement=1;f.image=group->first+f.effectFrame;f.secondaryImage=0;
        out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;}
    if(saved.type==1&&saved.effectKind==0){out.updaterVA=0x417550;out.status=OriginalFigureUpdateStatus::EffectState;
        if(!context||!saved.effectAnimation||*saved.effectAnimation<0||*saved.effectAnimation>4||
            saved.effectFlags!=2||!saved.speed||!context->visualEffectCount)return out;
        OriginalFigureCandidate candidate(*context);auto& local=candidate.get();auto f=saved;
        // 4175E6 passes speed to 4E9620 and ignores its arrival result.
        const auto moved=originalFigureFreeStepCandidate(f,local,f.speed);if(!moved)return out;
        f=moved->first;
        // 41791E -> 4179E0 checks only the matching allocation/phase nibble.
        // HYPOTHESIS(saved-camera-effect-viewport): view0 uses the stationary
        // saved camera and ordinary 1024 layout; runtime projection is pending
        // independent capture. Strict playback withholds this input.
        if(local.effectViewportRequired){
            if(!local.goods)return out;
            if((f.allocationSerial&15)==(local.goods->savedPhase&15)){
                if(!local.effectViewportCenter)return out;
                const int64_t dx=int64_t(f.x)-local.effectViewportCenter->at(0);
                const int64_t dy=int64_t(f.y)-local.effectViewportCenter->at(1);
                const int64_t x=40*(dx-dy),y=40+20*(dx+dy-1);
                // 52B6C6/CC bind the full client width/height, not the
                // narrower city-map panel, to 10DE008/10DE004.
                if(x < -200 || x > 1024+200 || y < -200 || y > 768+200)f.alive=2;
            }
        }
        const uint32_t code=*f.effectAnimation?0x2200+uint32_t(*f.effectAnimation):0x220a;
        const auto group=originalFigureImageGroup(code,archives);if(!group)return out;
        f.frame=uint8_t(f.frame+1);f.raise=30;
        if(unsigned(f.frame)>=9u*f.speed)f.alive=2;
        if(f.alive==1)f.image=group->first+f.frame/f.speed;
        originalFigurePublishWrites(out,f,*context,local);return out;}
    if(context&&context->buildings&&saved.delivery>0&&originalGenericMonumentGuild(saved.type)){
        const auto part=context->buildings->find(size_t(saved.delivery));
        if(part!=context->buildings->end()&&originalGenericMonumentConstructionType(part->second.type))
            return originalGenericMonumentWorkerUpdate(saved,archives,*context,terrainFlags);
    }
    switch(saved.type){
    case 43:return originalDiplomatFirstUpdate(saved,archives,context);
    case 1:break;
    case 20:return originalCartFirstUpdate(saved,archives,context,terrainFlags);
    case 19:case 21:case 22:return originalGoodsFirstUpdate(saved,archives,context,terrainFlags);
    case 14:case 15:case 16:case 17:return originalCriminalFirstUpdate(saved,archives,context,terrainFlags);
    case 10:
        // 4D60C0..E4 changes an already-retiring laborer's action to 4
        // before the switch, even if a pickpocket left it walking home.
        if(saved.alive==2&&saved.subtype==100&&saved.action==11){
            auto struck=saved;struck.action=4;
            return originalStruckLaborerUpdate(struck,archives,context);
        }
        if(saved.action==4)return originalStruckLaborerUpdate(saved,archives,context);
        return saved.subtype==100?originalPalaceLaborerFirstUpdate(saved,archives,context,terrainFlags):
        saved.subtype==101?originalPalaceLaborer101FirstUpdate(saved,archives,context,terrainFlags):
        originalCanalLaborerFirstUpdate(saved,archives,context,terrainFlags);
    case 80:case 81:return originalPalaceCarpenterFirstUpdate(saved,archives,context,terrainFlags);
    case 82:return originalStoneMasonFirstUpdate(saved,archives,context,terrainFlags);
    case 11:return originalWorkerFirstUpdate(saved,archives,context,terrainFlags,captureSharedState);
    case 12:return originalEmigrantFirstUpdate(saved,archives,context,terrainFlags);
    case 40:return originalHunterFirstUpdate(saved,archives,context,terrainFlags);
    case 41:return originalWoodcutterFirstUpdate(saved,archives,context,terrainFlags,treeAvailability);
    case 49:return originalRaftFirstUpdate(saved,archives,context,terrainFlags);
    case 42:return originalIronMinerFirstUpdate(saved,archives,context,terrainFlags);
    case 54:return originalProjectileFirstUpdate(saved,archives,context);
    case 26:return originalSupplierFirstUpdate(saved,archives,context,terrainFlags);
    case 24:return originalStallSupplierFirstUpdate(saved,archives,context,terrainFlags);
    case 25:return originalMarketCompanionFirstUpdate(saved,archives,context,terrainFlags);
    case 13:return originalMigratingFirstUpdate(saved,archives,context,terrainFlags);
    case 27:case 30:case 31:case 32:case 33:case 34:case 35:case 36:return originalDelegatedFirstUpdate(saved,archives,context,terrainFlags);
    case 23:case 28:case 29:case 39:return originalServiceFirstUpdate(saved,archives,context,terrainFlags);
    case 46:return originalSeaTraderUpdate(saved,archives,context);
    case 45:case 47:return originalTraderFirstUpdate(saved,archives,context,terrainFlags);
    default:return out;
    }
    out.updaterVA=0x4cd210;
    if(saved.effectKind!=13||saved.effectVariant||saved.effectFlags!=0x24){out.status=OriginalFigureUpdateStatus::EffectState;return out;}
    const int localX=int(saved.effectX)+saved.effectVelocityX,localY=int(saved.effectY)+saved.effectVelocityY;
    if((saved.effectVelocityX&&(localX<0||localX>=120))||(saved.effectVelocityY&&(localY<0||localY>=120))){
        out.status=OriginalFigureUpdateStatus::CellListMutation;return out;}
    const auto group=originalFigureImageGroup(0x1c0f,archives);
    if(!group||!group->second->animationSpriteCount){out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    auto f=saved;f.image=f.secondaryImage=0;
    f.effectX=int8_t(localX);f.effectY=int8_t(localY);
    if(f.effectVelocityZ){ //16-bit addition precedes signed ground clamp0x417C1F.
        const unsigned bits=unsigned(int(f.effectHeight)+f.effectVelocityZ)&0xffff;
        f.effectHeight=int16_t(bits>32767?int(bits)-65536:int(bits));
        if(f.effectHeight<0)f.effectHeight=0;
    }
    const auto word=[](int value){const unsigned bits=unsigned(value)&0xffff;return int16_t(bits>32767?int(bits)-65536:int(bits));};
    f.subX=word(int(f.effectX)/8+int(f.x)*15);f.subY=word(int(f.effectY)/8+int(f.y)*15);
    f.raise=uint8_t(int(f.effectHeight)/8+30);
    f.frame=uint8_t(f.frame+1);
    if(unsigned(f.frame)>=3u*group->second->animationSpriteCount)f.frame=0;
    f.hidden=0;f.effectDraw=1;f.secondaryImage=0;
    f.image=group->first+f.frame/3;
    if(f.image>>14!=group->first>>14||(f.image&0x3fff)>=archives.at(14)->sprites.size()){
        out.status=OriginalFigureUpdateStatus::MissingGroup;return out;}
    out.state=f;out.status=OriginalFigureUpdateStatus::Computed;return out;
}
struct OriginalFigureOrderedPass {
    bool accepted=false,complete=false;
    size_t computed=0,blocked=0,prefixComputed=0,firstBlockedSlot=0;
    std::map<size_t,OriginalFigureFirstUpdate> figures;
    std::set<size_t> allocatedSlots; //diagnostic denominator,including a refused pass;no state is published.
    size_t allocationCount=0,buildingAllocationCount=0;
    uint64_t crtRandomCalls=0;
    std::optional<OriginalFigureUpdateContext> context;
};
//4E291B..32 removes a newly state2 worker before advancing the pool cursor.
//4E1FA0 vectors reject type11 (59A3B0/4E2360/4E2380);+158=4C8B70
// releases the route, unlinks and clears target references, then+E8=4C72B0
// resets represented fields. The inline17C state and priorProgress190 survive.
inline bool originalFigureRemoveArrivedWorkerWrites(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if((f.type!=1&&f.type!=2&&(f.type<10||f.type>17)&&f.type!=19&&f.type!=20&&f.type!=21&&f.type!=22&&f.type!=23&&f.type!=24&&f.type!=25&&f.type!=26&&f.type!=27&&f.type!=28&&f.type!=29&&f.type!=30&&f.type!=31&&f.type!=32&&f.type!=34&&f.type!=35&&f.type!=36&&f.type!=39&&f.type!=40&&f.type!=41&&f.type!=42&&f.type!=44&&f.type!=45&&f.type!=46&&f.type!=47&&f.type!=49&&f.type!=54&&!originalFigureWildlifeType(f.type)&&(f.type<80||f.type>82))||f.alive!=2||
        (f.runtimeClass!=OriginalFigureClass::Figure&&!(f.type==76&&f.runtimeClass==OriginalFigureClass::Pheasant)&&!(f.type==44&&f.runtimeClass==OriginalFigureClass::Emissary))||f.updateOwner||(f.linkedBuilding&&f.type!=76&&f.type!=44)||
        !context.services||context.cellHeads.size()!=51984||f.cell>=51984)return false;
    if(f.type==10){ // 4D6010 has already cleared the camp link and count.
        const bool returned=(f.subtype==100&&f.action==11) ||
                            (f.subtype==101&&f.action==21) ||
                            (f.subtype==102&&f.action==16);
        if((!returned&&f.action!=4)||!context.buildings)return false;
        const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end() || owner->second.type!=233 || !owner->second.canalCampWorkers)return false;
        // Camp vtable 7B4FF8+1E8 -> 416B50 returns its embedded
        // block, so 4C8D4C tests common +2E, then embedded +6C.
        auto& camp=owner->second;
        if(camp.primaryFigure==int(f.slot))camp.primaryFigure=0;
        else if(camp.secondaryFigures[1]==int(f.slot))camp.secondaryFigures[1]=0;
    }else if(f.type==14||f.type==15||f.type==16||f.type==17){ // 4C911D..20 -> 4C8D4C.
        if(!context.buildings||f.owner<=0)return false;const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||owner->second.type<2||owner->second.type>17)return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        // House 7ABA38+1E8=40E630 returns zero, so 4C8DFA tests +30.
        else if(owner->second.stallSupplier==int(f.slot))owner->second.stallSupplier=0;
    }else if(f.type==80||f.type==81||f.type==82){ // 4C8D4C generic specialist cleanup.
        // HYPOTHESIS(stone-mason-cleanup): owner primaryFigure +2E and the
        // delivery part's embedded +18 worker are the only retained links.
        // The +DC/+D8 incoming counters are not written because a mason
        // carries amount 0; any other amount keeps the transactional refusal.
        if(!context.buildings)return false;
        if(f.owner>0){const auto owner=context.buildings->find(size_t(f.owner));
            if(owner==context.buildings->end())return false;
            if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;}
        if(f.delivery>0){const auto delivery=context.buildings->find(size_t(f.delivery));
            if(delivery==context.buildings->end()||f.amount)return false;
            if(delivery->second.canalPartWorker&&*delivery->second.canalPartWorker==int32_t(f.slot))
                delivery->second.canalPartWorker=0;}
    }else if(f.type==32||f.type==33||f.type==34||f.type==35||f.type==40||f.type==41||f.type==42){if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        // 4C8BBD/4C9110 map 32/34/35 to 4C8BD1 and 40/41/42 to 4C8C34:
        // decrement owner data+5C when nonzero, leaving the primary link intact.
        if(owner==context.buildings->end()||
           (f.type==42?(owner->second.type!=0x28&&owner->second.type!=0x24&&!originalDynastyMine(owner->second.type)):owner->second.type!=(f.type==32?0xd4:f.type==33?213:f.type==34?0xd3:f.type==35?owner->second.type:f.type==41?0x26:0x21))||
           (f.type==35&&owner->second.type!=0xd6&&owner->second.type!=0xd7&&owner->second.type!=0xdb)||!owner->second.delegatedCount)return false;
        if(*owner->second.delegatedCount)--*owner->second.delegatedCount;
        if(f.type==40){if(!context.hunterLinks||!context.hunterLinks->count(size_t(f.owner)))return false;
            context.hunterLinks->at(size_t(f.owner)).enabled=*owner->second.delegatedCount;}
    }else if(f.type==21){ //4C8D7E..4C8DB0 clears all matching station cargo entries.
        if(!context.buildings)return false;auto owner=context.buildings->find(size_t(f.owner));
        const auto destination=context.buildings->find(size_t(f.delivery));
        if(owner==context.buildings->end())return false;
        if(owner->second.type==53||owner->second.type==54){
            if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
            else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
            else return false;
        }else {
        if(owner->second.type!=0x3a)return false;
        const bool outbound=f.resource==0&&(f.subtype==14||f.subtype==20);
        const bool returnedWithoutRecipient=outbound&&f.action==10&&!f.delivery;
        const bool millReturn=context.stationPartialReturnHypothesis==true&&f.action==9&&!f.amount&&!f.resource&&
            destination!=context.buildings->end()&&destination->second.type==53&&originalStorageGetResource(53,f.subtype);
        if(!returnedWithoutRecipient&&!millReturn&&(destination==context.buildings->end()||
           (destination->second.type!=0x36&&!(outbound&&f.action==9&&!f.amount&&f.subtype==14&&destination->second.type==44))))return false;
        for(auto& slot:owner->second.cargoFigures)if(slot==int(f.slot))slot=0;
        }
        //Warehouse +DC/+D8 are false;there are no industrial reservations to debit.
    }else if(f.type==19||f.type==22){ //4C8D4C primary cleanup;zero cargo bypasses delivery counts.
        if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        const bool quarryLost=f.type==19&&f.action==18&&f.subtype==20&&f.delivery==0;
        // 4CBFB5 retires an action-6 export when its quarry is no longer
        // live. 4C8D4C/4C8E2A clears matching owner links and decrements +5D;
        // delivery slot 0 has the base false +DC/+D8 virtuals, so the
        // undelivered cargo has no destination reservation to debit.
        const bool quarryDeadWaiting=f.type==19&&f.action==6&&f.subtype==20&&f.delivery==0&&f.amount>0&&
            owner!=context.buildings->end()&&owner->second.type==36&&owner->second.alive!=1;
        const auto destination=context.buildings->find(size_t(f.delivery));
        const bool delivered=f.type==19&&f.action==12&&!f.amount&&
            destination!=context.buildings->end()&&destination->second.type==54;
        // 56F065 returns both monument cargoes to their warehouse. 4C8D4C
        // releases its matching link without a reservation write on empty return.
        const bool monumentReturn=f.type==19&&(f.subtype==20||f.subtype==10||f.subtype==16||f.subtype==18)&&!f.amount&&f.delivery==f.owner&&
            (f.action==12||f.action==13)&&owner!=context.buildings->end()&&owner->second.type==54;
        if(owner!=context.buildings->end()&&owner->second.type==36&&(quarryLost||quarryDeadWaiting||(delivered&&f.subtype==20))){
            if(!owner->second.quarryCartCount)return false;
            if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
            else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
            if(*owner->second.quarryCartCount)--*owner->second.quarryCartCount;
        }else {
            // 4C8E74 tests only the figure amount, not its type: a struck
            // warehouse cart reaches the delivery virtual exactly like the
            // shed cart does.
            const bool loadedCargoDeath=(f.type==19||f.type==22)&&f.action==4;
            // 4E28B6 marks an over-age cart before its action-6 virtual.
            // 4C8E4F then calls slot 0's false +DC/+D8 virtuals: a farm
            // cart still searching has no destination reservation to release.
            const bool expiredFarmSearch=f.type==19&&f.action==6&&f.age>19584&&f.delivery==0&&f.counter<=30&&
                owner!=context.buildings->end()&&(originalCropHold(owner->second.type));
            // 4CBFB5 retires an action-6 cart when its owner is gone,
            // including a freshly reused slot (alive=3). 4C8D4C unlinks
            // only this cart. Delivery zero has no reservation at 4C8E4F.
            const bool lostOwnerSearch=f.type==19&&f.action==6&&!f.delivery&&
                owner!=context.buildings->end()&&owner->second.alive!=1;
            if(owner==context.buildings->end()||(f.amount&&!loadedCargoDeath&&!expiredFarmSearch&&!lostOwnerSearch))return false;
            const auto type=owner->second.type;
            const bool farm=originalCropHold(type);
            // 4CC493 removes an empty returning cart. 4C8D4C clears its
            // owner link for both warehouse and direct academy deliveries.
            const bool academyReturn=f.type==19&&f.action==12&&type==38&&f.subtype==10&&
                destination!=context.buildings->end()&&(destination->second.type==125||destination->second.type==219);
            // 4C8D4C clears matching quay links. A struck cart with cargo
            // also releases its granary reservation below at 4C8E4F.
            // An outbound cart can die while still searching. Slot 0 has
            // false +DC and +D8, so 4C8E4F changes no incoming reservation.
            const bool fishWithoutTarget=f.type==19&&type==31&&f.subtype==2&&f.action==4&&f.delivery==0;
            const bool fishCart=fishWithoutTarget||(f.type==19&&type==31&&f.subtype==2&&
                (f.action==4||(f.action==12&&!f.amount))&&
                destination!=context.buildings->end()&&destination->second.type==53);
            // 4C8D4C clears the maker primary on empty return; warehouse
            // 7BE1BC +DC/+D8 both return false, so no reservation changes.
            const bool returnedExport=academyReturn||(delivered&&((type==40&&f.subtype==15)||(type==38&&f.subtype==10)||(type==44&&f.subtype==22)));
            // 4C8D4C clears the logging shed's matching primary for a
            // struck timber cart; warehouse +DC/+D8 have no reservation.
            const bool deadTimber=f.type==19&&f.action==4&&type==38&&f.subtype==10&&
                destination!=context.buildings->end()&&(destination->second.type==54||destination->second.type==125||destination->second.type==219);
            // HYPOTHESIS(live-ruin-cart-owner): an empty cart can finish
            // its warehouse return after a ruin replaces its old owner.
            // The ruin has no reciprocal link or remaining reservation.
            const bool ruinReturn=delivered&&type==161&&(owner->second.alive==1||owner->second.alive==3)&&
                owner->second.primaryFigure==0;
            if(f.type==22?type!=54:(!farm&&!returnedExport&&!fishCart&&!monumentReturn&&!deadTimber&&!ruinReturn&&!lostOwnerSearch&&
                type!=0x21&&type!=0x23&&type!=0x2b&&type!=0x2f&&type!=226&&!originalDynastyExtra(type)))return false;
            if(f.type==19&&!farm&&!monumentReturn&&!fishCart&&!ruinReturn&&!lostOwnerSearch&&owner->second.primaryFigure!=int(f.slot))return false;
            if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
            else if((f.type==22||farm||monumentReturn||fishCart||lostOwnerSearch)&&owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
            // 4C8E4F..4C8F39: a loaded death releases the delivery
            // reservation. Mill vtable0x7B72C8+DC=0x66EFA0 and+DC/+D8 are
            // both false, so only the mill block writes: +AC-=1 when
            // positive and +AE=max(0,+AE-amount). Warehouse0x7BE1BC has the
            // same false virtuals and no other block, so it writes neither.
            if(f.amount&&!expiredFarmSearch&&!fishWithoutTarget&&!lostOwnerSearch){
                if(destination==context.buildings->end())return false;
                if(destination->second.type==0x35){
                    if(destination->second.incomingFigures>0)--destination->second.incomingFigures;
                    if(destination->second.incomingAmount<f.amount)destination->second.incomingAmount=0;
                    else destination->second.incomingAmount=originalFigureWord(int(destination->second.incomingAmount)-int(f.amount));
                }else if(deadTimber&&destination->second.type==219){
                    // Academy 7BC318: +DC=66EFA0 is false and +D8=503700
                    // is true; 4C8EC5 decrements positive +AC only.
                    auto& academy=destination->second;
                    if(academy.incomingFigures>0)--academy.incomingFigures;
                }else if(loadedCargoDeath&&((f.subtype==18&&destination->second.type==43)||
                                           (f.subtype==12&&destination->second.type==47)||
                                           ((destination->second.type==226||originalDynastyWorkshopInput(destination->second.type))&&originalFigureIndustryTakes(destination->second,f.subtype)))){
                    // Kiln 7BFC2C and weaver 7BF410 both have +DC=5F1540,
                    // secondary input zero, and +D8=5F1510. Their main
                    // inputs are respectively 18 and 12.
                    // 4C8EC5 releases one positive +AC, never input stock.
                    auto& industry=destination->second;
                    if(industry.incomingFigures>0)--industry.incomingFigures;
                }else if((deadTimber||f.type==22)&&destination->second.type==125){
                    // Tax Office 7B43AC: +DC is false. +D8 (5080E0) returns
                    // true when common+6F is zero; 4C8EC5 then releases +AC
                    // (incomingFigures) for the shed and warehouse carts.
                    auto& office=destination->second;
                    if(!office.traderPriceBonus&&office.incomingFigures>0)--office.incomingFigures;
                }else if(destination->second.type!=0x36)return false;
            }
        }
        //4C8DB4..DF8 does not clear embedded6A.5D63FA/5D6401 validates
        //that supplier link on the next phase31 hook before allocating again.
    }else if(f.type==24){ //4C8DFA: stall has no embedded industrial link.
        if(!context.buildings)return false;auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||!originalMarketStallDescriptor(owner->second.type))return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.stallSupplier==int(f.slot))owner->second.stallSupplier=0;
    }else if(f.type==25){if(!context.buildings||!context.buildings->count(size_t(f.owner)))return false;
    }else if(f.type==26){ //4CC9CF/4CCA07 then4C8BFA->4BFDC0.
        if(!context.buildings)return false;
        for(auto& e:*context.buildings)if(e.second.alive==1&&originalFigureCropFieldType(e.second.type)&&e.second.primaryFigure==int(f.slot))e.second.primaryFigure=0;
    }else if(f.type==27){ // 4C8D4C clears primary or the embedded second walker.
        if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||owner->second.type!=125)return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
        // 4C8DD6 checks +6C, leaving +6A to the next stale-link check.
    }else if(f.type==28||f.type==30||f.type==31||f.type==36){ //ordinary primary-first/embedded+6C cleanup.
        if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||(owner->second.type!=(f.type==28?0x48:f.type==30?0xcf:f.type==31?0xd0:0x47)&&
            !(f.type==36&&owner->second.type==75)))return false;
        if(f.type!=36&&owner->second.primaryFigure!=int(f.slot))return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(f.type==36&&owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
    }else if(f.type==23){ // Market ownership admits both decoded auxiliary slots.
        if(!context.buildings)return false;auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||(owner->second.type!=0x3b&&owner->second.type!=0x3c))return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.secondaryFigures[0]==int(f.slot))owner->second.secondaryFigures[0]=0;
        else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
    }else if(f.type==39||f.type==29){ //4C8D4C..4C8E08: primary first, then embedded+6C.
        if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||owner->second.type!=(f.type==39?0x7c:0x7f))return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
    }else if(f.type==44){ // 488BF0 -> 4C8B70: clear matching primary/auxiliary owner links.
        if(!context.buildings)return false;auto owner=context.buildings->find(size_t(f.owner));if(owner==context.buildings->end())return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
    }else if(f.type==45||f.type==46||f.type==47){ //4C8CA9..4C8D42:station pointer then serialized empire active/three figure slots.
        if(!context.empireTraders||f.faction>=22||!context.buildings||f.owner)return false;
        if(f.type==45||f.type==46)for(auto& e:*context.buildings){auto& b=e.second;
            if(b.alive!=1&&b.alive!=3)continue;
            if((b.type==0x38||b.type==0x3a)&&b.traderFaction==f.faction){
                if(!b.currentTrader)return false;if(*b.currentTrader==f.slot)b.currentTrader=0;break;}}
        auto& empire=context.empireTraders->at(f.faction);empire.active=0;
        for(auto& slot:empire.figures)if(slot==int(f.slot)){slot=0;break;}
    }else if(f.type==49){ // 4C9110 type49 -> 4C8D4C; quay primary then embedded +6C.
        if(!context.buildings||f.owner<=0||f.amount)return false;
        const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end()||owner->second.type!=31)return false;
        if(owner->second.primaryFigure==int(f.slot))owner->second.primaryFigure=0;
        else if(owner->second.secondaryFigures[1]==int(f.slot))owner->second.secondaryFigures[1]=0;
    }else if(f.type==54){ //4C8B70 skips projectile owner cleanup;4C909E clears shooter+32 when lifetime+64!=0.
        const auto shooter=context.figures.find(size_t(f.owner));if(shooter==context.figures.end()||shooter->second.type!=40)return false;
        if(f.home)shooter->second.destinationCell&=0xffffu; //runtime+32 is high word of+30 destinationCell.
    }else if(f.owner&&f.type!=13)return false;
    //4C909E tests+64,then addresses the+62 owner (not the home index).
    if(f.home&&(f.type==76||f.type==11||f.type==13||f.type==41||f.type==42)){ //4C909E:nonzero+64 gates owner+62, including rejected workers.
        if(!context.buildings)return false;const auto owner=context.buildings->find(size_t(f.owner));
        if(owner==context.buildings->end())return false;owner->second.worker=0;
    }else if(f.home&&f.type!=11&&f.type!=54)return false; //worker arrival already cleared its reciprocal home link.
    if(f.route>0){if(f.route>=1000)return false;if(context.services->routeOwners[f.route]==int(f.slot))context.services->routeOwners[f.route]=0;}
    const auto drawCell=originalFigureDrawCell(f);if(drawCell>=51984)return false;
    size_t previous=0,slot=context.cellHeads[size_t(drawCell)];std::set<size_t> seen;bool found=false;
    while(slot){const auto it=context.figures.find(slot);if(it==context.figures.end()||!seen.insert(slot).second||originalFigureDrawCell(it->second)!=drawCell)return false;
        if(slot==f.slot){if(previous)context.figures.at(previous).next=f.next;else context.cellHeads[size_t(drawCell)]=f.next;found=true;break;}
        previous=slot;slot=it->second.next;}
    if(!found)return false;
    if(f.type==1){if(!context.visualEffectCount||!*context.visualEffectCount)return false;--*context.visualEffectCount;}
    if(f.flags120&2)for(auto& entry:context.figures)if(entry.second.target==int(f.slot))entry.second.target=0;
    if(context.animalRegistry){auto& v=*context.animalRegistry;v.erase(std::remove(v.begin(),v.end(),f.slot),v.end());}
    auto reset=OriginalFigure{};reset.slot=f.slot;reset.recordOffset=f.recordOffset;reset.runtimeClass=f.runtimeClass;reset.priorProgress=f.priorProgress;
    reset.effectKind=f.effectKind;reset.effectVariant=f.effectVariant;reset.effectFlags=f.effectFlags;reset.effectX=f.effectX;reset.effectY=f.effectY;
    reset.effectHeight=f.effectHeight;reset.effectVelocityX=f.effectVelocityX;reset.effectVelocityY=f.effectVelocityY;reset.effectVelocityZ=f.effectVelocityZ;
    f=reset;context.figures.at(f.slot)=f;context.freeSlots.push_back(f.slot);
    while(context.highestLiveSlot&&!context.figures.at(context.highestLiveSlot).alive)--context.highestLiveSlot;
    return true;
}
// The public Market retirement boundary must be atomic even when called
// outside OrderedNextPass (which already owns a wider candidate). Keep the
// existing primary-first cleanup and route-owner rules; no type24 behavior or
// Market construction is inferred. A late route/home/cell refusal publishes
// neither owner cleanup nor a partially recycled pool slot.
inline bool originalFigureRemoveArrivedWorker(OriginalFigure& f,OriginalFigureUpdateContext& context){
    if(f.type!=23)return originalFigureRemoveArrivedWorkerWrites(f,context);
    if(!f.slot||f.slot>=2000||!context.figures.count(f.slot)||context.highestLiveSlot>=2000)return false;
    for(size_t slot=1;slot<=context.highestLiveSlot;++slot)if(!context.figures.count(slot))return false;
    auto candidate=context;auto removed=f;
    if(!originalFigureRemoveArrivedWorkerWrites(removed,candidate))return false;
    // Removal only mutates existing map values. Preserve their addresses for
    // callers holding owner/figure references, including f itself in the pool.
    static_assert(std::is_nothrow_move_assignable<OriginalFigure>::value,"Market removal commit must not throw");
    static_assert(std::is_nothrow_move_assignable<OriginalFigureBuildingLink>::value,"Market owner commit must not throw");
    for(auto& row:*candidate.buildings)context.buildings->find(row.first)->second=std::move(row.second);
    for(auto& row:candidate.figures)context.figures.find(row.first)->second=std::move(row.second);
    context.services->routeOwners=candidate.services->routeOwners;
    context.cellHeads.swap(candidate.cellHeads);context.freeSlots.swap(candidate.freeSlots);
    context.highestLiveSlot=candidate.highestLiveSlot;f=std::move(removed);return true;
}
//0x4E27E0,ascending pool slots. Compute the exact supported prefix; an unknown
// earlier updater poisons later context rather than leaving that slot frozen.
// HYPOTHESIS(saved-empty-effect): the June Xia IV save still has this
// unlinked marker at N1, N2, N51 and N80..82. Preserve its slot and
// state without drawing, dispatching or putting it on the free queue.
inline bool originalEmptyEffectMarker(const OriginalFigure& f){
    return f.slot&&f.alive==2&&!f.type&&f.runtimeClass==OriginalFigureClass::Figure&&
        !f.image&&!f.secondaryImage&&!f.owner&&!f.home&&!f.cell&&!f.next&&!f.x&&!f.y&&!f.subX&&!f.subY&&
        !f.action&&!f.route&&!f.updateOwner&&!f.linkedBuilding&&!f.target&&!f.follower&&!f.leaderLink&&
        !f.reciprocalTarget&&!f.combatOpponent&&!f.delivery&&!f.age&&!f.frame&&!f.destinationCell;
}
inline bool originalEmptyEffectReferenced(const OriginalFigure& other,size_t slot){
    return other.alive&&(other.next==slot||other.follower==int(slot)||other.leaderLink==int(slot)||
        other.target==int(slot)||other.reciprocalTarget==int(slot)||other.combatOpponent==int(slot));
}
inline bool originalSavedEmptyEffect(const OriginalFigure& f,const OriginalFigureProfile& pool){
    if(!originalEmptyEffectMarker(f)||pool.cellHeads.size()!=51984||
       std::find(pool.cellHeads.begin(),pool.cellHeads.end(),f.slot)!=pool.cellHeads.end())return false;
    return std::none_of(pool.slots.begin(),pool.slots.end(),[&](const OriginalFigure& other){
        return originalEmptyEffectReferenced(other,f.slot);
    });
}
inline bool originalRetainedEmptyEffect(const OriginalFigure& f,const OriginalFigureUpdateContext& pool){
    if(!f.recordOffset||!originalEmptyEffectMarker(f)||pool.cellHeads.size()!=51984||
       std::find(pool.cellHeads.begin(),pool.cellHeads.end(),f.slot)!=pool.cellHeads.end())return false;
    return std::none_of(pool.figures.begin(),pool.figures.end(),[&](const auto& e){
        return originalEmptyEffectReferenced(e.second,f.slot);
    });
}
// The prepass0x4E2804..2818 resets/recounts external query counters,without
// changing Figure fields read by the currently supported virtual updates.
// No completed city/world pass is asserted when any virtual call is refused.
inline OriginalFigureOrderedPass originalFigureOrderedNextPass(const OriginalFigureUpdateContext& prior,
    const std::map<uint32_t,const SG3Archive*>& archives,uint8_t* treeAvailability=nullptr,bool captureSharedState=true){
    OriginalFigureOrderedPass out;
    if(prior.figures.size()!=2000||prior.terrain.size()!=51984)return out;
    for(size_t slot=0;slot<2000;++slot){const auto found=prior.figures.find(slot);
        if(found==prior.figures.end()||found->second.slot!=slot)return out;}
    auto context=std::optional<OriginalFigureUpdateContext>(prior);
    if(context->goods&&context->goods->savedPhase==2){
        if(context->goods->storageSearch)context->goods->storageSearch->fill(0);
        if(context->goods->industrySearch)context->goods->industrySearch->fill(0);}
    uint8_t pendingTreeAvailability=treeAvailability?*treeAvailability:0;
    const auto& terrainFlags=context->terrain;
    out.accepted=true;bool priorBlocked=false;
    for(size_t slot=1;slot<2000;++slot){auto f=context->figures.at(slot);if(!f.alive)continue;
        if(f.type==76&&context->animalRegistry&&context->animalRegistry->empty()){
            // 59A3D0 rebuilds an empty animal vector before the herd search.
            auto& registry=*context->animalRegistry;for(const auto& e:context->figures){const auto& a=e.second;
                if(a.slot&&a.alive&&a.type>=69&&a.type<=77)registry.push_back(a.slot);}}
        OriginalFigureFirstUpdate result;
        if(priorBlocked){result.status=OriginalFigureUpdateStatus::EarlierSlot;}
        else if(f.cell>=terrainFlags.size()){result.status=OriginalFigureUpdateStatus::DispatchGate;}
        else if(!f.type){
            if(originalRetainedEmptyEffect(f,*context))continue;
            result.status=OriginalFigureUpdateStatus::PoolRemoval;
        }
        else {
            bool validLink=true;
            if(f.reciprocalTarget){const auto target=context->figures.find(size_t(f.reciprocalTarget));
                if(target==context->figures.end()){result.status=OriginalFigureUpdateStatus::DispatchGate;validLink=false;}
                else if(target->second.alive!=1||target->second.target!=int(slot))f.reciprocalTarget=0;
            }
            if(!validLink){result.status=OriginalFigureUpdateStatus::DispatchGate;}
            else if(f.updateOwner){result.status=OriginalFigureUpdateStatus::Computed;result.state=f;}
            else if(!originalFigureCanRunVirtual(f)){result.status=OriginalFigureUpdateStatus::PoolRemoval;}
            else {
                ++f.age;
                // 4E28B6: past0x4C80 a19/21/22 slot is marked alive2 but
                // still runs its virtual before4EA080. Allow the shared
                // action4 death branches and the bounded farm search below;
                // other aged-out actions retain the transactional refusal.
                const bool agedOut=f.age>19584&&(f.type==19||f.type==21||f.type==22);
                const bool farmSearchExpiry=agedOut&&f.type==19&&f.action==6&&f.delivery==0&&f.counter<30&&context->buildings&&
                    context->buildings->count(size_t(f.owner))&&
                    (context->buildings->at(size_t(f.owner)).type==0xc0||context->buildings->at(size_t(f.owner)).type==0xc1||context->buildings->at(size_t(f.owner)).type==0xef);
                if(agedOut&&f.action!=4&&!farmSearchExpiry)result.status=OriginalFigureUpdateStatus::PoolRemoval;
                else if(f.leaderLink&& !context->figures.count(size_t(f.leaderLink)))result.status=OriginalFigureUpdateStatus::DispatchGate;
                else {
                    if(agedOut)f.alive=2;
                    // The dispatch receives a const context. Until its result is
                    // applied, only these two pool records can have changed.
                    const auto beforeFigure=context->figures.at(slot);
                    std::optional<OriginalFigure> beforeLeader;
                    if(f.leaderLink&&size_t(f.leaderLink)!=slot)beforeLeader=context->figures.at(size_t(f.leaderLink));
                    const auto restorePrefix=[&](){context->figures.at(slot)=beforeFigure;
                        if(beforeLeader)context->figures.at(size_t(f.leaderLink))=*beforeLeader;};
                    context->figures.at(slot)=f;
                    if(f.leaderLink){context->figures.at(size_t(f.leaderLink)).follower=int16_t(slot);
                        if(f.leaderLink==int(slot))f.follower=int16_t(slot);}
                    result=originalFigureFirstUpdate(f,archives,&*context,terrainFlags[f.cell],
                        treeAvailability?&pendingTreeAvailability:nullptr,captureSharedState);
                    if(result.state&&result.ownFigureOnly){
                        result.state->priorProgress=result.state->progress;
                        if(result.roadblockGate)context->roadblockGate=result.roadblockGate;
                    }else if(result.state){
                        // Removal may write several pools before refusing; keep
                        // its full rollback candidate only on that rare path.
                        std::optional<OriginalFigureUpdateContext> beforeRemoval;
                        if(result.state->alive==2)beforeRemoval=*context;
                        result.state->priorProgress=result.state->progress;context->figures.at(slot)=*result.state;
                         for(const auto& write:result.linkedWrites){
                            if(!context->figures.at(write.first).alive&&write.second.alive)context->primaryImageInputs.erase(write.first);
                            context->figures.at(write.first)=write.second;}
                        if(result.cellHeads)context->cellHeads=*result.cellHeads;
                        if(result.services)context->services=result.services;
                        if(result.buildings)context->buildings=result.buildings;
                        if(result.canalWaitingParts)context->canalWaitingParts=result.canalWaitingParts;
                        if(result.canalAssignedJobs)context->canalAssignedJobs=result.canalAssignedJobs;
                        if(result.canalTravelJobs)context->canalTravelJobs=result.canalTravelJobs;
                        if(result.canalActiveJobs)context->canalActiveJobs=result.canalActiveJobs;
                        if(result.palaceTimberRequests)context->palaceTimberRequests=result.palaceTimberRequests;
                        if(result.palaceTimberBalances)context->palaceTimberBalances=result.palaceTimberBalances;
                        if(result.palaceTimberReady)context->palaceTimberReady=result.palaceTimberReady;
                        if(result.inspectorFireFields)context->inspectorFireFields=result.inspectorFireFields;
                        if(result.buildingBurning)context->buildingBurning=*result.buildingBurning;
                        if(result.watchMaximum)context->watchMaximum=*result.watchMaximum;
                        if(result.inspectorMaximum)context->inspectorMaximum=*result.inspectorMaximum;
                        if(context->captureInspectionVisits)context->inspectionVisits=result.inspectionVisits;
                        if(result.goods)context->goods=result.goods;
                        context->harvestProductionDelta=result.harvestProductionDelta;
                        context->quarryExtractions=result.quarryExtractions;
                        if(result.treeExtractions&&result.treeExtractions!=context->treeExtractions){
                            context->treeExtractions=result.treeExtractions;
                            for(size_t cell:*result.treeExtractions)context->quarryRoadDistance.at(cell)=0;
                        }
                        if(context->quarryExtractions&&context->cropBase&&context->quarryRoadDistance.size()==51984)
                            for(const auto& [x,y]:*context->quarryExtractions){const int64_t cell=int64_t(*context->cropBase)+x+228LL*y;
                                if(cell>=0&&cell<51984)context->quarryRoadDistance[size_t(cell)]=100;}
                        if(result.tradeBridge)context->tradeBridge=result.tradeBridge;
                        if(result.roadblockGate)context->roadblockGate=result.roadblockGate;
                        if(result.freeSlots){context->freeSlots=*result.freeSlots;context->crtRandom=result.crtRandom;context->crtRandomCalls=result.crtRandomCalls;
                            context->allocatedSlots=result.allocatedSlots;context->highestLiveSlot=result.highestLiveSlot;
                            context->allocationEvents=result.allocationEvents;context->allocationCount=result.allocationCount;context->buildingAllocationCount=result.buildingAllocationCount;}
                        if(result.speechCounters)context->speechCounters=result.speechCounters;
                        if(result.marketClockCursor)context->marketClockCursor=*result.marketClockCursor;
                         if(result.state->alive==2){if(!originalFigureRemoveArrivedWorker(*result.state,*context)){
                                 result.state.reset();result.services.reset();result.buildings.reset();result.goods.reset();result.cellHeads.reset();result.linkedWrites.clear();
                                 result.freeSlots.reset();result.crtRandom.reset();result.roadblockGate.reset();result.allocatedSlots.clear();result.allocationEvents.clear();result.highestLiveSlot=0;
                                 result.status=OriginalFigureUpdateStatus::PoolRemoval;*context=std::move(*beforeRemoval);restorePrefix();}
                            else {result.services=context->services;result.buildings=context->buildings;result.cellHeads=context->cellHeads;}}
                    }
                    else restorePrefix();
                }
            }
        }
        if(result.state){context->figures.at(slot)=*result.state;
            context->primaryImageInputs[slot]=originalFigureImageInputs(*result.state);++out.computed;}
        else {++out.blocked;if(!priorBlocked)out.firstBlockedSlot=slot;priorBlocked=true;}
        out.figures.emplace(slot,std::move(result));
    }
    out.allocatedSlots=context->allocatedSlots;out.crtRandomCalls=context->crtRandomCalls;
    out.allocationCount=context->allocationCount;out.buildingAllocationCount=context->buildingAllocationCount;
    out.prefixComputed=out.computed;out.complete=!out.blocked;
    for(auto& entry:out.figures)if(entry.second.state){
        if(out.complete)entry.second.state=context->figures.at(entry.first);
        else {entry.second.state.reset();entry.second.services.reset();entry.second.buildings.reset();entry.second.goods.reset();entry.second.cellHeads.reset();entry.second.linkedWrites.clear();
            entry.second.freeSlots.reset();entry.second.crtRandom.reset();entry.second.roadblockGate.reset();entry.second.allocatedSlots.clear();entry.second.allocationEvents.clear();entry.second.highestLiveSlot=0;
            entry.second.status=OriginalFigureUpdateStatus::LaterSlotEffects;}}
    if(out.complete){out.context=std::move(context);if(treeAvailability)*treeAvailability=pendingTreeAvailability;}
    else {out.blocked+=out.computed;out.computed=0;}
    return out;
}
inline bool originalSavedWaitingEnvoy(const OriginalFigure& f){
    if(f.type!=44||f.runtimeClass!=OriginalFigureClass::Emissary||f.alive!=1||f.action!=6||
       f.counter<=0||f.frame||f.secondaryImage)return false;
    const unsigned amount=f.emissaryPayload[1];
    if(f.linkedBuilding==4)return !amount&&f.hidden==1&&f.image;
    // HYPOTHESIS(saved-gift-envoy): Xia IV was saved while paused,
    // before 488E70 set the courier's hidden flag and walking image.
    // Keep the original delay and goods. The first update owns the pose.
    if(f.linkedBuilding!=1||!f.owner||f.hidden||f.image||f.movementMode||f.freeMovement||
       f.route||f.counter>329||f.variant<1||f.variant>28||f.variant==27)return false;
    return amount==400||amount==800||amount==1600;
}
// HYPOTHESIS(saved-incident-pose): Xia IV in August has two dying
// muggers and a projectile. Verify their saved pose without advancing
// the countdown or either animation before the first city update.
inline bool originalSavedIncidentPose(const OriginalFigure& f,const OriginalFigureUpdateContext& context,
    const std::map<uint32_t,const SG3Archive*>& archives){
    if(f.alive!=1||f.runtimeClass!=OriginalFigureClass::Figure||f.hidden||!f.image||f.secondaryImage)return false;
    if(f.type==15&&f.action==4&&f.counter>=0&&f.counter<128){
        auto pose=f;
        return originalFigureWriteDeathImage(pose,0x4c2a,archives)&&pose.image==f.image;
    }
    if(f.type!=54||f.action||!f.projectile||!f.freeMovement||f.owner<=0||f.direction>=32||f.home<0)return false;
    const auto shooter=context.figures.find(size_t(f.owner));
    if(shooter==context.figures.end()||shooter->second.alive!=1||shooter->second.type!=40)return false;
    OriginalFigureImageState images;
    images.figures.emplace(shooter->first,originalFigureImageInputs(shooter->second));
    const auto pose=figureImage(originalFigureImageInputs(f),archives,0,context.view,std::nullopt,&images);
    return pose.status==OriginalFigureImageStatus::Selected&&pose.image==f.image;
}
inline OriginalFigureOrderedPass originalFigurePostLoadContext(const OriginalFigureProfile& profile,
    const std::map<uint32_t,const SG3Archive*>& archives,const std::vector<uint32_t>& terrainFlags,
    const std::map<unsigned,int>& modelSpeeds={},const OriginalFigureSavedServices* services=nullptr,
    const OriginalFigurePassability* passability=nullptr,const std::map<size_t,OriginalFigureHunterLink>* hunterLinks=nullptr,
    const std::map<size_t,OriginalFigureBuildingLink>* buildings=nullptr,
    const std::map<unsigned,std::array<int32_t,18>>& models={},std::optional<uint32_t> cropBase=std::nullopt,
    const std::vector<uint16_t>& movementMasks={},const OriginalFigureUpdateContext* additional=nullptr,
    bool retainWaitingTradeImage=false){
    OriginalFigureOrderedPass out;
    auto canonical=profile;canonical.live.clear();
    for(auto& f:canonical.slots){
        if(retainWaitingTradeImage&&f.recordOffset&&originalSavedEmptyEffect(f,profile))continue;
        if(originalFigureHasLiveRecord(f))canonical.live.push_back(f);
    }
    auto context=originalFigureUpdateContext(canonical);
    auto callbacks=originalFigurePostLoadStep(canonical,archives);
    // HYPOTHESIS(SAV waiting trade emissary): Zhou I's two hidden couriers
    // retain the exact walking sprite in Figure7. No original K0 callback
    // is claimed. Admit only that waiting phase when its image resolves and
    // agrees, and leave all other unknown callbacks (including strict) blocked.
    if(retainWaitingTradeImage&&callbacks.accepted&&callbacks.blocked)for(const auto& f:canonical.live){
        if(context&&(f.type==54||(f.type==15&&f.action==4))){
            auto& entry=callbacks.figures.at(f.slot);
            if(!entry.images&&originalSavedIncidentPose(f,*context,archives)){
                entry.images=std::make_pair(f.image,0u);
                entry.status=OriginalFigurePostLoadStatus::ImagesSelected;
                --callbacks.blocked;++callbacks.computed;
            }
            continue;
        }
        // HYPOTHESIS(saved-criminal-walk): Xia IV saved type 14 and 15
        // walking frame before the next 4D0530 update. Keep it only
        // when the archive, saved view and frame agree on the image.
        if((f.type==14||f.type==15)&&f.runtimeClass==OriginalFigureClass::Figure&&f.alive==1&&
           f.action==1&&!f.hidden&&f.image&&!f.secondaryImage){
            auto pose=f;
            auto& entry=callbacks.figures.at(f.slot);
            if(!entry.images&&originalFigureWriteWalkingImage(pose,originalCriminalWalkingGroup(f.type),
               archives,profile.savedView,false,false,true)&&
               pose.image==f.image){
                entry.images=std::make_pair(f.image,0u);
                entry.status=OriginalFigurePostLoadStatus::ImagesSelected;
                --callbacks.blocked;++callbacks.computed;
            }
            continue;
        }
        if(originalSavedShrineEffect(f)&&archives.count(26)&&originalHasSavedNuWa(canonical)){
            // HYPOTHESIS(saved-shrine-effect): stationary type 9 uses
            // SprAmbient group 94. Both Xia III saves advance once at
            // load, then once per update, independently of the visitor.
            const auto group=originalFigureImageGroup(0x1c5e,archives);
            if(!group||group->second->animationSpriteCount!=8||f.image!=group->first+f.frame||
               f.secondaryImage||!context)continue;
            auto& entry=callbacks.figures.at(f.slot);
            if(entry.images)continue;
            auto& saved=context->figures.at(f.slot);
            saved.frame=uint8_t((f.frame+1)%8);
            entry.images=std::make_pair(group->first+saved.frame,0u);
            entry.status=OriginalFigurePostLoadStatus::ImagesSelected;
            --callbacks.blocked;++callbacks.computed;
            continue;
        }
        if(originalSavedNuWa(f)){
            auto pose=f;
            auto& entry=callbacks.figures.at(f.slot);
            if(!entry.images&&!f.secondaryImage&&originalSavedNuWaPose(pose,archives,profile.savedView,false)&&
               pose.image==f.image){
                entry.images=std::make_pair(pose.image,0u);
                entry.status=OriginalFigurePostLoadStatus::ImagesSelected;
                --callbacks.blocked;++callbacks.computed;
            }
            continue;
        }
        if(!originalSavedWaitingEnvoy(f))continue;
        auto& entry=callbacks.figures.at(f.slot);
        if(entry.status!=OriginalFigurePostLoadStatus::TypeUnspecified||entry.images||f.cell>=terrainFlags.size())continue;
        if(f.image){
            const auto draw=figureImage(originalFigureImageInputs(f),archives,terrainFlags[f.cell],profile.savedView);
            if(draw.status!=OriginalFigureImageStatus::Selected||draw.image!=f.image)continue;
        }
        entry.images=std::make_pair(f.image,0u);--callbacks.blocked;++callbacks.computed;
    }
    if(!context||!callbacks.accepted||callbacks.blocked||terrainFlags.size()!=51984)return out;
    context->modelSpeeds=modelSpeeds;
    if(services)context->services=*services;
    if(passability)context->passability=*passability;
    if(hunterLinks)context->hunterLinks=*hunterLinks;
    if(buildings)context->buildings=*buildings;context->models=models;context->terrain=terrainFlags;context->cropBase=cropBase;
    context->movementMasks=movementMasks;
    if(additional){context->houseCapacities=additional->houseCapacities;context->buildingOwners=additional->buildingOwners;
        context->feature=additional->feature;context->randomByte=additional->randomByte;context->activeSide=additional->activeSide;context->festivalVenue=additional->festivalVenue;
        context->entertainmentAvailable=additional->entertainmentAvailable;context->elevation=additional->elevation;
        context->quarryRoadDistance=additional->quarryRoadDistance;
        context->stoneArrivalDestinationHypothesis=additional->stoneArrivalDestinationHypothesis;
        context->waterOverride=additional->waterOverride;
         context->houseWatchFloors=additional->houseWatchFloors;context->watchtowerReduction=additional->watchtowerReduction;
         context->houseMarketModels=additional->houseMarketModels;
         context->inspectorReduction=additional->inspectorReduction;context->inspectorMaximum=additional->inspectorMaximum;
         context->stallParents=additional->stallParents;
          context->watchMaximum=additional->watchMaximum;context->crops=additional->crops;
           context->goods=additional->goods;context->buildingEmployment=additional->buildingEmployment;}
    if(additional){context->crtRandom=additional->crtRandom;context->animationFlags=additional->animationFlags;
        context->soundEffectsEnabled=additional->soundEffectsEnabled;context->buildingEditMode=additional->buildingEditMode;}
    if(context->passability&&context->passability->fullMovementMasks&&context->activeSide){const auto networks=originalFigureRoadNetworks(*context);
        if(!networks)return out;context->roadNetworks=*networks;}
    if(context->services&&context->services->population&&context->buildings&&
        !originalFigurePopulationAfterLoad(*context->services,*context->buildings))return out;
    for(const auto& entry:callbacks.figures){auto& f=context->figures.at(entry.first);
        f.image=entry.second.images->first;f.secondaryImage=entry.second.images->second;}
    out.accepted=out.complete=true;out.computed=callbacks.computed;out.context=std::move(context);return out;
}
inline OriginalFigureOrderedPass originalFigureOrderedFirstPass(const OriginalFigureProfile& profile,
    const std::map<uint32_t,const SG3Archive*>& archives,const std::vector<uint32_t>& terrainFlags,
    const std::map<unsigned,int>& modelSpeeds={},const OriginalFigureSavedServices* services=nullptr,
    const OriginalFigurePassability* passability=nullptr,const std::map<size_t,OriginalFigureHunterLink>* hunterLinks=nullptr,
    const std::map<size_t,OriginalFigureBuildingLink>* buildings=nullptr,
    const std::map<unsigned,std::array<int32_t,18>>& models={},std::optional<uint32_t> cropBase=std::nullopt,
    const std::vector<uint16_t>& movementMasks={},const OriginalFigureUpdateContext* additional=nullptr){
    auto initial=originalFigurePostLoadContext(profile,archives,terrainFlags,modelSpeeds,services,passability,hunterLinks,buildings,
        models,cropBase,movementMasks,additional);
    if(!initial.context)return initial;return originalFigureOrderedNextPass(*initial.context,archives);
}
// Opt-in post-callback state after explicit k admitted virtual updates. For
// context-dependent figures k>1 needs intervening pool/world mutations, which
// are refused. The independent kind13 branch can repeat until its cell gate.
inline OriginalFigureFirstUpdate originalFigureStateAfterUpdates(const OriginalFigure& saved,
    const std::map<uint32_t,const SG3Archive*>& archives,unsigned k,
    const OriginalFigureUpdateContext* context=nullptr,uint32_t terrainFlags=0,unsigned view=0){
    OriginalFigureFirstUpdate out;
    if(k>10000){out.status=OriginalFigureUpdateStatus::OrderedPoolPass;return out;}
    const auto callback=originalFigurePostLoadImages(saved.slot,originalFigureImageInputs(saved),archives,view);
    if(!callback.images){out.status=OriginalFigureUpdateStatus::DispatchGate;return out;}
    auto f=saved;f.image=callback.images->first;f.secondaryImage=callback.images->second;
    if(!k){out.status=OriginalFigureUpdateStatus::Computed;out.state=f;return out;}
    if(k>1&&saved.type!=1){out.status=OriginalFigureUpdateStatus::OrderedPoolPass;return out;}
    for(unsigned step=0;step<k;++step){out=originalFigureFirstUpdate(f,archives,context,terrainFlags);
        if(!out.state)return out;f=*out.state;}
    return out;
}
} // namespace game_lab
