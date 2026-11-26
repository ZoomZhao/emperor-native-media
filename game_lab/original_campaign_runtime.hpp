#pragma once
#include "original_campaign_fresh_city.hpp"
#include "original_campaign_population.hpp"
#include "original_scene_timeline.hpp"

namespace game_lab {
// HYPOTHESIS(campaign-fresh-figure-context): the fresh no-building city keeps
// process/model inputs but rebuilds the figure pool and its city-owned inputs.
// Movement, empire and scene services are deliberately left for the caller.
inline std::optional<OriginalFigureUpdateContext> originalCampaignFreshFigures(
    const OriginalCampaignFreshCity& fresh,const OriginalFigureUpdateContext& outgoing){
    if(fresh.startup.fish.cellHeads.size()!=51984||fresh.ground.state.feature.size()!=51984||
       fresh.startup.fish.figures.size()>=2000)return std::nullopt;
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
    out.services=fresh.figureServices;out.cellHeads=fresh.startup.fish.cellHeads;out.terrain=fresh.terrain.flags;
    out.cropBase=fresh.ground.cropStorageBase;out.activeSide=fresh.ground.activeSide;out.buildingOwners=fresh.ground.owner;
    out.elevation=fresh.ground.state.gBEBF3A;out.randomByte=fresh.ground.state.randomByte;
    out.feature.resize(51984);for(size_t n=0;n<51984;++n)out.feature[n]=uint8_t(fresh.ground.state.feature[n]);
    out.buildings.emplace();out.buildings->emplace(0,OriginalFigureBuildingLink{});out.hunterLinks.emplace();
    out.goods.emplace();out.goods->policies=fresh.goodsPolicies;
    if(outgoing.goods){out.goods->storageSearch=outgoing.goods->storageSearch;out.goods->industrySearch=outgoing.goods->industrySearch;}
    out.crops.emplace();out.festivalVenue=0;out.waterOverride=false;out.entertainmentAvailable=std::array<int16_t,3>{};
    out.animalRegistry=std::vector<size_t>{};out.visualEffectCount=unsigned(fresh.startup.fish.figures.size());
    for(size_t slot=0;slot<2000;++slot){OriginalFigure f;f.slot=slot;out.figures.emplace(slot,f);}
    for(const auto& f:fresh.startup.fish.figures){if(!f.slot||f.slot>=2000)return std::nullopt;out.figures.at(f.slot)=f;out.highestLiveSlot=std::max(out.highestLiveSlot,f.slot);}
    for(size_t slot=1999;slot>0;--slot)if(!out.figures.at(slot).alive)out.freeSlots.push_back(slot);
    return out;
}
}
