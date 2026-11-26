#pragma once
#include "original_campaign.hpp"
#include "original_campaign_figures.hpp"
#include "original_building_update.hpp"

namespace game_lab {
struct OriginalCampaignStartupEffects {
    OriginalCampaignFish fish;
    OriginalBuildingScenarioMessages preliminaryEvents,events;
};
// HYPOTHESIS(campaign-startup-rng): the ordinary no-animal path creates MAP
// fish, advances by the observed mission clock's low nibble, initializes the
// empire templates, then the selected mission templates. Other intervening
// RNG consumers are unbound; callers must explicitly opt into this path.
inline std::optional<OriginalCampaignStartupEffects> originalCampaignStartupEffects(
    const OriginalCampaignMission& mission,unsigned side,uint32_t missionClock,OriginalFigureSavedServices& services){
    constexpr size_t animalX=56+0x2a0,animalY=56+0x2b0;
    if(mission.mapPayload.size()<animalY+16)return std::nullopt;
    for(unsigned n=0;n<8;++n)if(detail::i16(mission.mapPayload.data()+animalX+2*n)>0&&
        detail::i16(mission.mapPayload.data()+animalY+2*n)>0)return std::nullopt;
    const auto empire=originalCampaignEmpireStartupData(mission.empirePayload);if(!empire)return std::nullopt;
    auto candidate=services;candidate.randomFirst=empire->seeds[0];candidate.randomSecond=empire->seeds[1];
    auto fish=originalCampaignFishFromMap(mission.mapPayload,side,candidate);if(!fish)return std::nullopt;
    for(unsigned n=0;n<(missionClock&15);++n)originalFigureRandomNext(candidate);
    auto preliminary=originalInitializeCampaignEvents(empire->events,candidate);if(!preliminary)return std::nullopt;
    auto events=originalInitializeCampaignEvents(mission.events,candidate);if(!events)return std::nullopt;
    services=std::move(candidate);return OriginalCampaignStartupEffects{std::move(*fish),std::move(*preliminary),std::move(*events)};
}
}
