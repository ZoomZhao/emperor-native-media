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
// 53D1DF -> 4EB010 creates the eight regional groups before the four bird
// groups. The former use offset set 14 (all zero), the latter set 9.
inline bool originalCampaignInitializeWildlife(const std::vector<uint8_t>& map,
    OriginalCampaignStartupEffects& result,OriginalFigureSavedServices& services,bool flocks){
    const auto spawn=originalFigureSpawnServices(map,56+28);
    const unsigned region=detail::u16(map.data()+56+632);
    if(!spawn||region>2)return false;
    auto city=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city->figures.emplace(2000);city->figureServices=services;city->cropBase=spawn->cropBase;
    city->figureCellHeads=result.pool.cellHeads;city->figureStationary.emplace();
    city->freshFigureHeapZero=true;city->scenarioFigurePlacementCheck=false;
    for(const auto& f:result.pool.figures)city->figures->at(f.slot)=f;
    for(size_t slot=result.pool.figures.size()+1;slot<=result.pool.figures.size()+60;++slot)city->freeFigureSlots.push_back(slot);
    const auto addGroup=[&](int centerX,int centerY,unsigned type,unsigned category){
        if(centerX<=0||centerY<=0)return true;
        const size_t formation=35+result.animalFormations.size();
        auto& group=result.animalFormations[formation];
        group.alive=1;group.kind=int16_t(type);group.limit=uint8_t(originalFigureWildlifeGroupLimit(type));
        group.skipLifecycle=uint8_t(category);
        group.animalCenter=std::array<int16_t,2>{int16_t(centerX),int16_t(centerY)};
        for(unsigned member=0;member<group.limit;++member){
            originalFigureRandomNext(*city->figureServices);
            int x=centerX,y=centerY;
            if(category==3){
                for(unsigned attempt=0;attempt<=16;++attempt){
                    const auto& offset=originalAnimalFormationOffsets[(member+attempt)&15];
                    x=centerX+offset[0];y=centerY+offset[1];
                    if(x<0||y<0||unsigned(x)>=spawn->side||unsigned(y)>=spawn->side)continue;
                    const auto cell=spawn->cropBase+x+228*y;
                    if(!(detail::u32(map.data()+OriginalTerrainState::terrainOffset+4*cell)&0x103ed02e))break;
                }
            }
            if(x<0||y<0||unsigned(x)>=spawn->side||unsigned(y)>=spawn->side)return false;
            const unsigned direction=originalFigureRandomNext(*city->figureServices)&7;
            const auto slot=originalBuildingAllocateService(*city,uint8_t(type),0,int16_t(x),int16_t(y),uint8_t(direction));
            if(!slot||!*slot)return false;
            auto& f=city->figures->at(*slot);
            f.effectFrame=f.progress; // Figure7 exposes +41 in both views.
            f.action=19;f.formation=int16_t(formation);f.formationOrdinal=uint8_t(member);
            f.counter=int16_t((category==3?1:4)*(originalFigureRandomNext(*city->figureServices)%25));
        }
        return true;
    };
    for(unsigned n=0;n<8;++n){
        const int x=detail::i16(map.data()+56+0x2a0+2*n),y=detail::i16(map.data()+56+0x2b0+2*n);
        if(!addGroup(x,y,69+2*region+(n>=4),n>=4?2:1))return false;
    }
    if(flocks)for(const auto& center:spawn->spawns)
        if(!addGroup(center.first,center.second,77-region,3))return false;
    for(const auto slot:city->allocatedFigures)result.pool.figures.push_back(city->figures->at(slot));
    // Fish and animals may share the draw chain; retain any changed fish links.
    for(auto& f:result.pool.figures)f.next=city->figures->at(f.slot).next;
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
    if(error)*error="campaign_startup_inputs";
    if(mission.mapPayload.size()<56+0x2c0)return std::nullopt;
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
    bool regional=false;
    for(unsigned n=0;n<8;++n)
        regional|=detail::i16(mission.mapPayload.data()+56+0x2a0+2*n)>0&&
                  detail::i16(mission.mapPayload.data()+56+0x2b0+2*n)>0;
    if((flocks||regional)&&!originalCampaignInitializeWildlife(mission.mapPayload,result,candidate,flocks)){
        if(error)*error="campaign_wildlife_formation";return std::nullopt;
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
