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
// 42D714 recreates the archived Qin canal. The MAP and entry SAV agree on
// slot, ordinal and geometry, but the MAP depicts a completed monument.
// HYPOTHESIS(campaign-straight-canal-entry): for this west-to-east plan the
// end tiles are allocated from the canal outward, south to north per column.
// Only the observed four-column banks and unrotated phase-four plan are bound.
// All arguments are private candidates owned by originalCampaignFreshCity.
inline bool originalCampaignInitializeCanal(OriginalBuildingProfile& buildings,OriginalSavedGround& ground){
    constexpr unsigned parts=33,width=4;
    const unsigned side=ground.activeSide;
    if(side!=(parts+2)*width||buildings.liveTypeCounts!=std::map<uint16_t,size_t>{{83,parts}}||
       buildings.monuments.size()!=parts||buildings.monumentUpdateRecords.size()!=parts||
       buildings.inactiveSlots.size()+buildings.mapEditorMarkerSlots.size()+parts!=3999)return false;
    const auto y=buildings.monumentUpdateRecords.front().y;
    if(unsigned(y)+width>side)return false;
    auto& state=ground.state;
    for(unsigned n=0;n<parts;++n){
        auto& part=buildings.monuments[n];
        const auto& footprint=buildings.monumentUpdateRecords[n];
        const size_t base=ground.cropStorageBase+228*y+width*(n+1);
        if(part.slot!=n+1||part.identity!=part.slot||part.type!=83||part.state!=3||part.part!=int(n)||
           part.phase!=4||part.stage!=4||part.orientation||part.completionAnnounced!=false||
           footprint.slot!=part.slot||footprint.x!=width*(n+1)||footprint.y!=y||
           footprint.size!=width||!footprint.imageInputs||footprint.imageInputs->gridIndex!=base)return false;
        part.phase=part.stage=0;
        const bool crossing=(state.terrain[base+2]&0x40)!=0;
        for(unsigned dy=0;dy<width;++dy)for(unsigned dx=0;dx<width;++dx){
            const size_t cell=base+228*dy+dx;
            const auto baseTerrain=state.terrain[cell]&~uint32_t(0x40);
            if((baseTerrain!=0x10000008&&baseTerrain!=0x10000088)||
               bool(state.terrain[cell]&0x40)!=(crossing&&(dx==2||dy==2)))return false;
            ground.owner[cell]=uint16_t(part.slot);
            if(dx!=2)state.terrain[cell]&=~uint32_t(0x40);
            state.draw[cell]=0x40;
            state.subTile[cell]&=0xe0;
        }
    }
    // The registry was reset at 52EB09. Start allocating immediately after
    // the new monument slots, including slots used by MAP editor markers.
    buildings.slotTypes.fill(0);
    std::fill_n(buildings.slotTypes.begin()+1,parts,83);
    buildings.mapEditorMarkerSlots.clear();
    size_t slot=parts+1;
    for(bool east:{false,true})for(unsigned column=0;column<width;++column){
        const unsigned x=east?side-width+column:width-1-column;
        for(unsigned row=0;row<width;++row){
            const unsigned tileY=y+width-1-row;
            const size_t cell=ground.cropStorageBase+228*tileY+x;
            if(state.terrain[cell]&0x80000)continue;
            if(state.terrain[cell]&~uint32_t(0x80))return false;
            OriginalBuildingFootprint fill;
            fill.type=94;fill.x=x;fill.y=tileY;fill.size=1;fill.slot=slot;
            auto& image=fill.imageInputs.emplace();
            image.gridIndex=uint32_t(cell);image.randomByte=state.randomByte[cell];
            image.fillArt=std::array<int16_t,2>{83,int16_t(16+4*(east?column:width-1-column)+row)};
            buildings.footprints.push_back(fill);
            buildings.slotTypes[slot]=94;
            ++buildings.liveTypeCounts[94];++buildings.liveSizedRecords;
            ground.owner[cell]=uint16_t(slot++);
            state.terrain[cell]|=8;
        }
    }
    buildings.inactiveSlots.clear();
    for(;slot<buildings.slotTypes.size();++slot)buildings.inactiveSlots.push_back(slot);
    buildings.savedView=0;
    return true;
}
// HYPOTHESIS(campaign-fresh-city-empty): the empty, no-animal path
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
    if(buildings.status!=OriginalBuildingStatus::Complete||!buildings.footprints.empty()||!buildings.objectBuildings.empty())return std::nullopt;
    const bool canal=!buildings.liveTypeCounts.empty();
    if(!canal&&!buildings.unplacedMarkers.empty())return std::nullopt;
    if(!canal&&!buildings.mapEditorMarkerSlots.empty()){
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
    services.directions.assign(500000,0);services.traderLedgers.emplace();services.traderLedgerCursor=0;services.population.emplace();
    services.fireCount=0;services.criminalCount=0;services.arsonCounters=std::array<uint32_t,3>{};
    auto startup=originalCampaignStartupEffects(mission,map.terrain.activeSide,missionClock,services,canal);if(!startup)return std::nullopt;
    OriginalSavedGround ground;ground.state=std::move(*terrain);ground.material.assign(51984,0);ground.owner.assign(51984,0);
    ground.activeSide=map.terrain.activeSide;ground.cropStorageBase=(228-ground.activeSide)/2*229;ground.waterMode=waterMode;
    if(!ground.valid())return std::nullopt;
    if(canal&&!originalCampaignInitializeCanal(buildings,ground))return std::nullopt;
    OriginalCampaignFreshCity result;result.terrain=map.terrain;
    if(canal)result.terrain.flags=ground.state.terrain;
    result.ground=std::move(ground);result.buildings=std::move(buildings);
    result.finance=*finance;result.startup=std::move(*startup);result.figureServices=std::move(services);
    result.goodsPolicies.resize(200);return result;
}
}
