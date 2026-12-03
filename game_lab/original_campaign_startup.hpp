#pragma once
#include "original_campaign.hpp"
#include "original_campaign_figures.hpp"
#include "original_building_update.hpp"

namespace game_lab {
struct OriginalCampaignStartupEffects {
    OriginalCampaignFigurePool pool;
    std::map<size_t,OriginalBuildingFormation> animalFormations;
    OriginalBuildingScenarioMessages preliminaryEvents,events;
};
// 53D1DF -> 4EB010, second spawn table (4EB224). The Qin first city has
// an empty fish pool and the temperate region's seven pheasants per flock.
inline bool originalCampaignInitializePheasants(const std::vector<uint8_t>& map,
    OriginalCampaignStartupEffects& result,OriginalFigureSavedServices& services){
    const auto spawn=originalFigureSpawnServices(map,56+28);
    if(!spawn||detail::i16(map.data()+56+632)!=1||!result.pool.figures.empty())return false;
    auto city=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city->figures.emplace(2000);city->figureServices=services;city->cropBase=spawn->cropBase;
    city->figureCellHeads=result.pool.cellHeads;city->figureStationary.emplace();
    city->freshFigureHeapZero=true;city->scenarioFigurePlacementCheck=false;
    for(size_t slot=1;slot<=28;++slot)city->freeFigureSlots.push_back(slot);
    for(const auto& center:spawn->spawns){
        if(center.first<=0||center.second<=0)continue;
        const size_t formation=35+result.animalFormations.size();
        auto& group=result.animalFormations[formation];
        group.alive=1;group.kind=76;group.limit=7;group.skipLifecycle=3;
        group.animalCenter=std::array<int16_t,2>{int16_t(center.first),int16_t(center.second)};
        for(unsigned bird=0;bird<group.limit;++bird){
            originalFigureRandomNext(*city->figureServices);
            int x=0,y=0;
            for(unsigned attempt=0;attempt<=16;++attempt){
                // After 16 misses 4EB314 uses the wrapped starting offset.
                const auto& offset=originalAnimalFormationOffsets[(bird+attempt)&15];
                x=center.first+offset[0];y=center.second+offset[1];
                if(x<0||y<0||unsigned(x)>=spawn->side||unsigned(y)>=spawn->side)return false;
                const auto at=OriginalTerrainState::terrainOffset+4*(spawn->cropBase+x+228*y);
                if(at+4>map.size())return false;
                if(!(detail::u32(map.data()+at)&0x103ed02e))break;
            }
            const unsigned direction=originalFigureRandomNext(*city->figureServices)&7;
            const auto slot=originalBuildingAllocateService(*city,76,0,int16_t(x),int16_t(y),uint8_t(direction));
            if(!slot||!*slot)return false;
            auto& f=city->figures->at(*slot);
            f.effectFrame=f.progress; // Figure7 exposes +41 in both views.
            f.action=19;f.formation=int16_t(formation);f.formationOrdinal=uint8_t(bird);
            f.counter=originalFigureRandomNext(*city->figureServices)%25;
        }
    }
    for(const auto slot:city->allocatedFigures)result.pool.figures.push_back(city->figures->at(slot));
    result.pool.cellHeads=std::move(*city->figureCellHeads);services=std::move(*city->figureServices);
    return true;
}
// HYPOTHESIS(campaign-startup-rng): the ordinary no-animal path creates MAP
// fish, advances by the observed mission clock's low nibble, initializes the
// empire templates, then the selected mission templates. Other intervening
// RNG consumers are unbound; callers must explicitly opt into this path.
inline std::optional<OriginalCampaignStartupEffects> originalCampaignStartupEffects(
    const OriginalCampaignMission& mission,unsigned side,uint32_t missionClock,OriginalFigureSavedServices& services,
    bool qinCanalEntry=false,std::string* error=nullptr){
    constexpr size_t animalX=56+0x2a0,animalY=56+0x2b0;
    if(error)*error="campaign_startup_inputs";
    if(mission.mapPayload.size()<animalY+16)return std::nullopt;
    const auto region=detail::i16(mission.mapPayload.data()+56+632);
    for(unsigned n=0;n<8;++n)if(detail::i16(mission.mapPayload.data()+animalX+2*n)>0&&
        detail::i16(mission.mapPayload.data()+animalY+2*n)>0){
        // 4EB04C/59CA80 select a regional formation by position in the
        // eight-pair list. Report the missing constructor and update type.
        const unsigned first=region==0?69:region==1?71:73;
        if(error)*error="campaign_wildlife_figure_type_"+std::to_string(first+(n>=4));
        return std::nullopt;
    }
    const auto empire=originalCampaignEmpireStartupData(mission.empirePayload);if(!empire)return std::nullopt;
    auto candidate=services;candidate.randomFirst=empire->seeds[0];candidate.randomSecond=empire->seeds[1];
    auto fish=originalCampaignFishFromMap(mission.mapPayload,side,candidate);if(!fish)return std::nullopt;
    OriginalCampaignStartupEffects result;result.pool=std::move(*fish);
    // HYPOTHESIS(campaign-temperate-flocks): every fishless temperate MAP with
    // spawn points takes the pheasant table (Qin, Xia and Shang openings);
    // fish maps keep the existing no-flock path.
    const auto spawn=originalFigureSpawnServices(mission.mapPayload,56+28);
    const bool flocks=qinCanalEntry||(result.pool.figures.empty()&&spawn&&detail::i16(mission.mapPayload.data()+56+632)==1&&
        std::any_of(spawn->spawns.begin(),spawn->spawns.end(),[](const auto& c){return c.first>0&&c.second>0;}));
    if(flocks&&!originalCampaignInitializePheasants(mission.mapPayload,result,candidate)){
        if(error)*error="campaign_pheasant_formation";return std::nullopt;
    }
    for(unsigned n=0;n<(missionClock&15);++n)originalFigureRandomNext(candidate);
    const auto entry=mission.mapPayload.size()>=56+798?
        std::make_optional(std::array<int16_t,2>{detail::i16(mission.mapPayload.data()+56+794),
            detail::i16(mission.mapPayload.data()+56+796)}):std::nullopt;
    auto preliminary=originalInitializeCampaignEvents(empire->events,candidate,entry);
    if(!preliminary){if(error)*error="campaign_empire_events";return std::nullopt;}
    auto events=originalInitializeCampaignEvents(mission.events,candidate,entry);
    if(!events){if(error)*error="campaign_mission_events";return std::nullopt;}
    result.preliminaryEvents=std::move(*preliminary);result.events=std::move(*events);
    services=std::move(candidate);if(error)error->clear();return result;
}
}
