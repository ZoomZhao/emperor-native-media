#pragma once
#include "original_campaign_fresh_city.hpp"
#include "original_campaign_population.hpp"
#include "original_scene_timeline.hpp"

namespace game_lab {
// 42F08D -> 55F120 selects the campaign-indexed goal list from the empire
// stream. Unsupported goal classes and object aliases refuse rather than
// becoming an empty or automatically satisfied victory condition.
inline std::optional<std::vector<OriginalScenarioGoal>> originalCampaignActiveGoals(
    const OriginalCampaignMission& mission,unsigned index){
    constexpr size_t lists=4+1760+88+88+1320;if(index>=10)return std::nullopt;
    const auto walk=originalWalkGoalLists(mission.empirePayload,lists);if(!walk)return std::nullopt;
    return originalDecodeGoalMember(mission.empirePayload,*walk,index);
}
// HYPOTHESIS(victory-proceed-city-status): 55EE60/4933B0 dispatches the
// admitted pending type-22 city-status events before the empire is carried.
// Notice history and downstream UI callbacks remain unbound.
inline bool originalCampaignProceedCityStatus(OriginalCombinedState& city){
    if(!city.goalCompletionObserved||!city.scenarioMessages||!city.buildingContext||!city.buildingContext->trade)return false;
    auto messages=*city.scenarioMessages;
    auto trade=*city.buildingContext->trade;
    if(messages.count>messages.records.size())return false;
    for(unsigned n=0;n<messages.count;++n){
        auto& record=messages.records[n];
        uint32_t flags=detail::u32(record.data()+40);
        // 4933E4 replaces the whole flags word on an unfinished on-victory
        // city event. Ordinary local play uses the clear 10DE043 override.
        if(record[2]==22&&(flags&0x100)&&!(flags&4)){
            flags=0x20000;
            record[40]=record[41]=record[43]=0;
            record[42]=2;
        }
        if(!(flags&0x20000))continue;
        const unsigned subtype=record[96];
        if(record[2]!=22||subtype<18||subtype>21)return false;
        const int target=detail::i16(record.data()+28);
        if(target<0||size_t(target)>=trade.partners.size())return false;
        // 4A0BE0 admits pending records during 4933B0, including records
        // already marked complete. 497990 sets completion before city effects.
        record[40]|=4;
        auto& partner=trade.partners[size_t(target)];
        if(partner.kind==6)continue;
        const int32_t enabled=subtype==18?1:subtype==19?0:partner.enabled;
        const bool blocked=subtype==21||(subtype==19&&(partner.blocked&4));
        if(enabled==partner.enabled&&blocked==bool(partner.blocked&4))continue;
        partner.enabled=enabled;
        if(blocked)partner.blocked|=4;
        else partner.blocked&=uint8_t(~4u);
        const auto& stats=city.buildingContext->statistics;
        originalBuildingRefreshCityAccess(trade,size_t(target),stats?stats->currentFaction:-1);
    }
    city.scenarioMessages=std::move(messages);
    city.buildingContext->trade=std::move(trade);
    return true;
}
inline std::optional<OriginalFigureProfile> originalCampaignFreshFigureProfile(const OriginalCampaignFreshCity& fresh){
    if(fresh.startup.pool.cellHeads.size()!=51984||fresh.startup.pool.figures.size()>=2000)return std::nullopt;
    OriginalFigureProfile profile;profile.status=OriginalFigureStatus::Complete;profile.declared=profile.parsed=2000;
    profile.cellHeads=fresh.startup.pool.cellHeads;profile.slots.resize(2000);
    for(size_t n=0;n<2000;++n)profile.slots[n].slot=n;
    for(const auto& f:fresh.startup.pool.figures){if(!f.slot||f.slot>=2000||profile.slots[f.slot].alive)return std::nullopt;
        profile.slots[f.slot]=f;profile.live.push_back(f);++profile.liveTypes[f.type];}
    return profile;
}
// HYPOTHESIS(campaign-fresh-figure-context): the fresh no-building city keeps
// process/model inputs but rebuilds the figure pool and its city-owned inputs.
// Movement, empire and scene services are deliberately left for the caller.
inline std::optional<OriginalFigureUpdateContext> originalCampaignFreshFigures(
    const OriginalCampaignFreshCity& fresh,const OriginalCampaignMission& mission,const OriginalFigureUpdateContext& outgoing){
    if(fresh.startup.pool.cellHeads.size()!=51984||fresh.ground.state.feature.size()!=51984||
       fresh.startup.pool.figures.size()>=2000)return std::nullopt;
    const auto spawn=originalFigureSpawnServices(mission.mapPayload,56+28);if(!spawn||spawn->side!=fresh.ground.activeSide)return std::nullopt;
    OriginalFigureUpdateContext out;out.modelSpeeds=outgoing.modelSpeeds;out.models=outgoing.models;
    out.houseCapacities=outgoing.houseCapacities;out.houseWatchFloors=outgoing.houseWatchFloors;out.houseMarketModels=outgoing.houseMarketModels;
    out.watchtowerReduction=outgoing.watchtowerReduction;out.inspectorReduction=outgoing.inspectorReduction;
    out.inspectorMaximum=outgoing.inspectorMaximum;out.watchMaximum=outgoing.watchMaximum;
    out.buildingEmployment=outgoing.buildingEmployment;out.crtRandom=outgoing.crtRandom;out.crtRandomCalls=outgoing.crtRandomCalls;
    out.soundEffectsEnabled=outgoing.soundEffectsEnabled;out.buildingEditMode=outgoing.buildingEditMode;
    out.speechCounters=outgoing.speechCounters;out.speechCounts=outgoing.speechCounts;
    out.wellReturnObservedHomePolicy=outgoing.wellReturnObservedHomePolicy;out.wellRankedReturn=outgoing.wellRankedReturn;
    out.house6RoadVirtualHypothesis=outgoing.house6RoadVirtualHypothesis;out.traderStationGoodsHypothesis=outgoing.traderStationGoodsHypothesis;
    out.traderExportLimitHypothesis=outgoing.traderExportLimitHypothesis;out.stationPartialReturnHypothesis=outgoing.stationPartialReturnHypothesis;
    out.stallFoodPickupEmptyHypothesis=outgoing.stallFoodPickupEmptyHypothesis;out.traderScenarioNetworkMode=outgoing.traderScenarioNetworkMode;
    out.services=fresh.figureServices;out.cellHeads=fresh.startup.pool.cellHeads;out.terrain=fresh.terrain.flags;
    out.cropBase=fresh.ground.cropStorageBase;out.activeSide=fresh.ground.activeSide;out.buildingOwners=fresh.ground.owner;
    out.elevation=fresh.ground.state.gBEBF3A;out.randomByte=fresh.ground.state.randomByte;
    out.feature.resize(51984);for(size_t n=0;n<51984;++n)out.feature[n]=uint8_t(fresh.ground.state.feature[n]);
    out.buildings.emplace();out.buildings->emplace(0,OriginalFigureBuildingLink{});out.hunterLinks.emplace();
    out.goods.emplace();out.goods->policies=fresh.goodsPolicies;out.goods->godGate=detail::u32(mission.mapPayload.data()+56+704);
    if(outgoing.goods){out.goods->storageSearch=outgoing.goods->storageSearch;out.goods->industrySearch=outgoing.goods->industrySearch;}
    out.crops.emplace();out.crops->month=1;out.festivalVenue=0;out.waterOverride=false;out.entertainmentAvailable=spawn->entertainmentAvailable;
    out.animalRegistry=std::vector<size_t>{};out.visualEffectCount=0;
    for(const auto& f:fresh.startup.pool.figures){
        if(f.type==76)out.animalRegistry->push_back(f.slot);
        else ++*out.visualEffectCount;
    }
    for(size_t slot=0;slot<2000;++slot){OriginalFigure f;f.slot=slot;out.figures.emplace(slot,f);}
    for(const auto& f:fresh.startup.pool.figures){if(!f.slot||f.slot>=2000)return std::nullopt;out.figures.at(f.slot)=f;out.highestLiveSlot=std::max(out.highestLiveSlot,f.slot);}
    for(size_t slot=1999;slot>0;--slot)if(!out.figures.at(slot).alive)out.freeSlots.push_back(slot);
    return out;
}

// HYPOTHESIS(campaign-combined-reset): bind the empty-map population and
// figure candidates to the existing combined scheduler. The caller must
// supply the transformed carried empire, rebuilt scene and active goal list;
// no incomplete candidate is published to playback by this function.
inline std::optional<OriginalCombinedState> originalCampaignFreshCombined(
    const OriginalCampaignFreshCity& fresh,const OriginalCampaignMission& mission,unsigned difficulty,
    const OriginalBuildingScene& scene,const OriginalCombinedState& outgoing,
    const OriginalBuildingUpdateContext::Trade& carriedTrade,const std::array<uint8_t,22>& empireStates,
    const std::vector<OriginalScenarioGoal>& goals){
    if(!outgoing.buildingContext||!scene.accepted||!scene.groundRebuilt)return std::nullopt;
    auto figures=originalCampaignFreshFigures(fresh,mission,outgoing.figures);if(!figures)return std::nullopt;
    const auto spawn=originalFigureSpawnServices(mission.mapPayload,56+28);if(!spawn)return std::nullopt;
    // The fresh MAP word is the input that carries the traced 0x10080 river
    // shape (Qin mission1: 60 cells). Saved-city playback stays on the
    // historical refusal until a saved trace exists.
    constexpr bool freshMapRiver=true;
    auto movement=originalSceneMovementPassability(scene,fresh.buildings,fresh.ground,*spawn,nullptr,freshMapRiver);
    if(!movement)return std::nullopt;
    figures->passability=*movement;figures->movementMasks=movement->cells;figures->terrain=scene.rebuiltMovementTerrain;
    const auto networks=originalFigureRoadNetworks(*figures);if(!networks)return std::nullopt;figures->roadNetworks=*networks;
    figures->animationFlags=outgoing.figures.animationFlags;
    OriginalCombinedState result;result.process=outgoing.process;result.figures=std::move(*figures);result.phase=0;
    result.process.randomHistory=result.figures.services->randomHistory;result.process.visualEffectCount=result.figures.visualEffectCount;
    result.annualOffers=outgoing.annualOffers;
    result.rebuiltMovementTerrain=scene.rebuiltMovementTerrain;result.scenarioMessages=fresh.startup.events;result.activeGoals=goals;
    auto c=*outgoing.buildingContext;if(!originalCampaignBindFreshPopulation(mission,difficulty,c)||
        !originalCampaignBindMapScenario(mission.mapPayload,mission,c))return std::nullopt;
    c.phase=0;c.cycle=0;c.monthPart=0;c.month=1;c.trade=carriedTrade;c.statistics->empireState=empireStates;
    c.terrain=scene.rebuiltMovementTerrain;c.terrainOwners=fresh.ground.owner;c.terrainRandom=fresh.ground.state.randomByte;
    c.cropBase=fresh.ground.cropStorageBase;c.activeSide=fresh.ground.activeSide;c.cycleTail->cropQuality=fresh.ground.state.gEAC3F0;
    c.cycleTail->waterMode=fresh.ground.waterMode;c.movement=*movement;c.roadNetworks=*networks;
    c.buildingInputs.emplace();c.buildingInputs->clear();c.buildings.emplace();c.buildings->clear();c.productionInputs.emplace();c.productionInputs->clear();
    c.houses.emplace();c.houses->clear();c.buildingLinks=result.figures.buildings;c.figureServices=result.figures.services;
    if(fresh.buildings.status!=OriginalBuildingStatus::Complete)return std::nullopt;
    // 42D714 constructs fresh mission objects. In Qin mission 0 all 33 canal
    // parts start at phase/stage zero even though the MAP stores four in both.
    // The current factory admits empty sites only.
    if(std::any_of(fresh.buildings.monuments.begin(),fresh.buildings.monuments.end(),
        [](const auto& part){return part.state!=0;}))return std::nullopt;
    c.monumentRegistry.emplace();
    c.figures.emplace();c.figures->clear();for(const auto& entry:result.figures.figures)c.figures->push_back(entry.second);
    c.figureStationary.emplace();c.figureStationary->clear();for(size_t n=0;n<2000;++n)c.figureStationary->emplace(n,0);
    c.allocatedFigures.clear();c.createdFigureRecords.clear();c.removedFigureRecords.clear();c.figureOrdinals.clear();
    c.figureCellHeads=result.figures.cellHeads;c.freeFigureSlots=result.figures.freeSlots;c.highestFigureSlot=result.figures.highestLiveSlot;
    c.goods=result.figures.goods;c.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(200);c.cropServices=result.figures.crops;
    c.highestBuildingSlot=0;c.buildingRegistrySize=4000;c.effectGrid=result.figures.services->serviceGrid;
    c.formations.emplace();for(auto& formation:*c.formations)formation.animalCenter=std::array<int16_t,2>{};c.buildingHookCountdown=0;
    for(const auto& entry:fresh.startup.animalFormations)c.formations->at(entry.first)=entry.second;
    if(fresh.buildings.inactiveSlots.size()!=3999||!c.disasters)return std::nullopt;
    const auto ruinBase=c.disasters->ruinImageBase;c.disasters.emplace();c.disasters->ruinImageBase=ruinBase;
    c.disasters->freeBuildingSlots=fresh.buildings.inactiveSlots;c.disasters->buildingSerial=0;
    c.disasters->destroyedSlotUnreservedHypothesis=result.process.destroyedSlotUnreservedHypothesis;
    c.disasters->effectPlacementCulled=result.process.effectPlacementCulled;c.disasters->windDirection=result.process.windDirection;
    c.disasters->visualEffectCount=result.figures.visualEffectCount;
    c.poolRoadAccess.emplace();c.poolRoadAccess->clear();c.poolRoadReachable.emplace();c.poolRoadReachable->clear();
    c.poolRoadSelected.emplace();c.poolRoadSelected->clear();c.poolHookRoadAccess.emplace();c.poolHookRoadAccess->clear();
    c.storageRoadStatus.emplace();c.storageRoadStatus->clear();c.buildingTotals.emplace();
    if(!c.resourceGrowth||!c.irrigation)return std::nullopt;
    const auto imageBases=c.resourceGrowth->imageBases;const auto irrigationBase=c.irrigation->baseImage;
    c.resourceGrowth.emplace();c.resourceGrowth->imageBases=imageBases;c.resourceGrowth->surface=fresh.ground.state;
    c.resourceGrowth->surface.image=scene.surface.image;c.resourceGrowth->surface.subTile=scene.surface.subTile;c.resourceGrowth->owners=fresh.ground.owner;
    c.irrigation.emplace();c.irrigation->baseImage=irrigationBase;c.irrigation->image=scene.surface.image;
    c.irrigation->subTile=scene.surface.subTile;c.irrigation->owners=fresh.ground.owner;c.irrigation->ownerTypes=fresh.buildings.slotTypes;
    result.postFigureRegistry.resize(fresh.buildings.parsedRecords);
    for(size_t n=0;n<fresh.buildings.parsedRecords;++n)result.postFigureRegistry[n].type0x14=int16_t(fresh.buildings.slotTypes[n]);
    result.figures.migrationRoadEndpoints=c.roadEndpoints;
    result.buildingContext=std::move(c);return result;
}
}
