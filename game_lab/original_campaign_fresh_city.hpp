#pragma once
#include "original_campaign_startup.hpp"
#include "original_save.hpp"

namespace game_lab {
// Asset-derived portion of the fresh-city transaction. The caller retains
// the outgoing empire and service grid; complete city services and scene
// publication must be bound before this candidate can become playback state.
struct OriginalCampaignFreshCity {
    OriginalMapTerrain terrain;
    OriginalSavedGround ground;
    OriginalBuildingProfile buildings;
    OriginalCampaignFinanceStart finance;
    OriginalCampaignStartupEffects startup;
    OriginalFigureSavedServices figureServices;
    std::vector<OriginalFigureStoragePolicy> goodsPolicies;
};
// HYPOTHESIS(campaign-fresh-city-empty): the no-live-building, no-animal path
// uses zero owner/material grids and fresh routes/ledgers, carrying the service
// grid and allocation serial. Water mode is an explicit caller premise. This
// candidate does not yet supply population, empire or scene publication.
inline std::optional<OriginalCampaignFreshCity> originalCampaignFreshCity(
    const OriginalCampaignMission& mission,unsigned difficulty,uint32_t missionClock,uint8_t waterMode,
    const OriginalFigureSavedServices& outgoing){
    const auto map=parseOriginalMapPayload(mission.mapPayload);
    auto terrain=parseOriginalTerrainState(mission.mapPayload);
    const auto finance=originalCampaignFinanceStart(mission.scenario,difficulty);
    if(map.status!=OriginalMapStatus::LoadedTerrain||!terrain||!finance||waterMode!=0||
       outgoing.serviceGrid.size()!=51984||!outgoing.allocationSerial)return std::nullopt;
    auto buildings=parseOriginalMapBuildings(mission.mapPayload,map.terrain);
    if(buildings.status!=OriginalBuildingStatus::Complete||!buildings.liveTypeCounts.empty()||
       !buildings.footprints.empty()||!buildings.objectBuildings.empty()||!buildings.unplacedMarkers.empty())return std::nullopt;
    if(!buildings.mapEditorMarkerSlots.empty()){
        // 52EB09 calls 42D250(1,1) and constructs 4000 base objects. All four
        // 0xAD editor markers disappear between the Qin mission-0 MAP and its
        // original entry SAV. HYPOTHESIS(campaign-editor-marker-reset): the
        // empty mission-1 map creates no runtime building for this marker.
        // The 52E5C0 objective pass scans types 83 and 253..268.
        if(buildings.inactiveSlots.size()+buildings.mapEditorMarkerSlots.size()!=3999)return std::nullopt;
        buildings.slotTypes.fill(0);
        buildings.inactiveSlots.resize(3999);
        for(size_t n=0;n<3999;++n)buildings.inactiveSlots[n]=n+1;
        buildings.mapEditorMarkerSlots.clear();
    }
    if(!originalCampaignInitializeCropQuality(*terrain,map.terrain.activeSide))return std::nullopt;
    OriginalFigureSavedServices services;services.allocationSerial=outgoing.allocationSerial;
    services.randomHistory=outgoing.randomHistory;services.serviceGrid=outgoing.serviceGrid;
    services.directions.assign(500000,0);services.traderLedgers.emplace();services.population.emplace();
    services.fireCount=0;services.criminalCount=0;
    auto startup=originalCampaignStartupEffects(mission,map.terrain.activeSide,missionClock,services);if(!startup)return std::nullopt;
    OriginalSavedGround ground;ground.state=std::move(*terrain);ground.material.assign(51984,0);ground.owner.assign(51984,0);
    ground.activeSide=map.terrain.activeSide;ground.cropStorageBase=(228-ground.activeSide)/2*229;ground.waterMode=waterMode;
    if(!ground.valid())return std::nullopt;
    OriginalCampaignFreshCity result;result.terrain=map.terrain;result.ground=std::move(ground);result.buildings=std::move(buildings);
    result.finance=*finance;result.startup=std::move(*startup);result.figureServices=std::move(services);
    result.goodsPolicies.resize(200);return result;
}
}
