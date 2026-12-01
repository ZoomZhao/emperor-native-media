#pragma once
#include "original_campaign_runtime.hpp"
#include "original_campaign_trade.hpp"
#include "original_world_snapshot.hpp"

namespace game_lab {
// First campaign city without an outgoing city: every model and service input
// comes from the installed assets, the selected PAK mission and explicit
// process/session inputs. No SAV bytes are read.
struct OriginalCampaignColdStart {
    OriginalCampaignFreshCity fresh;
    OriginalFigureProfile profile;
    OriginalCampaignTrade trade;
    std::vector<OriginalScenarioGoal> goals;
    OriginalCombinedState services;
};
// 52F2D6 opens EmpireLoader1; its embedded Empire3 places, 22 Grid15 records
// and trailing parent word use the SAV 480800 framing after an empty Goods1.
// HYPOTHESIS(campaign-cold-empire-grid): the first city's live Grid15 is the
// authored PAK Grid15 before the ordinary 42EF68/481891 mission-entry pass.
inline std::optional<std::vector<uint8_t>> originalCampaignColdEmpireStream(const OriginalCampaignMission& mission){
    constexpr size_t routeTail=232*0x144+0x90+4;
    const auto& data=mission.empirePayload;const auto archive=originalCampaignEmpireStartupData(data);
    if(!archive||data.size()<routeTail+0x2260+4)return std::nullopt;
    const size_t at=archive->eventEnd,marker=data.size()-routeTail-0x2260-4;
    if(at>marker||marker-at<37||detail::u16(data.data()+at+11)!=1||detail::u16(data.data()+at+29)!=1||
       detail::u16(data.data()+at+31)!=3||detail::u32(data.data()+marker)!=0x818)return std::nullopt;
    std::vector<uint8_t> out{1,0,0,0,0,0};out.insert(out.end(),data.begin()+long(at+31),data.begin()+long(marker));
    return out;
}
// HYPOTHESIS(campaign-cold-religion): 5A7B90 constructs zero worship entries;
// Scenario6 +6/+10 enable gods and types exactly as the 5A7DE0 load pass.
inline OriginalBuildingUpdateContext::Religion originalCampaignColdReligion(const std::vector<uint8_t>& scenario){
    OriginalBuildingUpdateContext::Religion r;
    for(unsigned n=0;n<12;++n)r.scenarioEnabled[n]=scenario[10+n];
    for(unsigned n=0;n<4;++n){auto& w=r.worship[n];w.enabled=scenario[6+n]!=0;
        for(auto& e:w.entries){if(!w.enabled||!r.scenarioEnabled[unsigned(e.type)]){e.status=0;e.value=std::clamp(0,e.minimum,e.maximum);}
            else if(e.status!=2)e.status=1;}}
    return r;
}
// Stage one: assets, mission and process inputs. The caller builds the scene
// from `fresh` (selectSavedBuildings with `profile`) and then calls
// originalCampaignColdCombined. Refusals are named and publish nothing.
inline std::optional<OriginalCampaignColdStart> originalCampaignColdStart(
    const OriginalCampaignMission& mission,unsigned missionIndex,unsigned difficulty,uint32_t missionClock,
    const OriginalCombinedProcessInputs& process,const AppCitySessionState& session,
    const std::string& figureModelText,const std::string& buildingModelText,
    const SG3Archive& general,const SG3Archive& terrainArchive,
    const std::optional<std::array<uint32_t,359>>& speechCounts,std::string& error){
    const auto fail=[&](const char* reason)->std::optional<OriginalCampaignColdStart>{error=reason;return std::nullopt;};
    if(difficulty>4||missionIndex>=10||mission.faction>=22||mission.scenario.size()!=1479||
       mission.mapPayload.size()<56+1479||detail::u16(mission.mapPayload.data()+56)!=6)return fail("cold_mission_inputs");
    const auto stream=originalCampaignColdEmpireStream(mission);if(!stream)return fail("cold_empire_stream");

    OriginalCampaignColdStart out;
    auto empire=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    empire->statistics.emplace();empire->statistics->currentFaction=mission.faction;
    std::optional<std::array<OriginalFigureProfile::EmpireTraderSlots,22>> traders;
    const auto factionModels=originalFigureFactionModels(*stream,0,stream->size(),&traders);
    const auto offers=originalBuildingSavedAnnualOffers(*stream,0);
    if(!originalBuildingSavedEmpireStates(*stream,0,empire.get())||!empire->trade||!factionModels||!traders||!offers)
        return fail("cold_empire_grid");
    const auto trade=originalCampaignTradeStart(mission,*empire->trade,difficulty);if(!trade)return fail("cold_empire_trade");
    out.trade=*trade;
    const auto goals=originalCampaignActiveGoals(mission,missionIndex);if(!goals)return fail("cold_active_goals");out.goals=*goals;

    // HYPOTHESIS(campaign-cold-figure-services): a new game's process has
    // allocation serial zero, a zero service grid and the session RNG history.
    OriginalFigureSavedServices seed;seed.allocationSerial=0;seed.randomHistory=session.randomHistory;seed.serviceGrid.assign(51984,0);
    auto fresh=originalCampaignFreshCity(mission,difficulty,missionClock,0,seed);if(!fresh)return fail("cold_fresh_city");
    auto profile=originalCampaignFreshFigureProfile(*fresh);if(!profile)return fail("cold_figure_profile");
    profile->factionModels=factionModels;profile->empireTraders=traders;

    const auto models=originalFigureModels(figureModelText,difficulty);const auto speeds=originalFigureModelSpeeds(figureModelText);
    const auto capacities=originalFigureHouseCapacities(buildingModelText),watchFloors=originalFigureHouseModelColumn(buildingModelText,15);
    const auto taxModel=originalFigureHouseModelColumn(buildingModelText,18);
    const auto watchReduction=originalFigureWatchtowerReduction(buildingModelText),inspectorReduction=originalFigureWatchtowerReduction(buildingModelText,124);
    const auto employment=parseOriginalBuildingEmployment(buildingModelText);
    const auto buildingModels=originalBuildingModels(buildingModelText,difficulty);const auto houseModels=originalBuildingHouseModels(buildingModelText,difficulty);
    if(!models||!speeds||!capacities||!watchFloors||!taxModel||!watchReduction||!inspectorReduction||!employment||!buildingModels||!houseModels)
        return fail("cold_models");
    std::map<unsigned,std::map<int,int>> marketModels;
    for(unsigned col=9;col<=13;++col){const auto values=originalFigureHouseModelColumn(buildingModelText,col);if(!values)return fail("cold_models");marketModels[col]=*values;}

    auto& city=out.services;city.process=process;city.annualOffers=*offers;
    auto& f=city.figures;f.models=*models;f.modelSpeeds=*speeds;f.houseCapacities=*capacities;f.houseWatchFloors=*watchFloors;
    f.houseMarketModels=marketModels;f.watchtowerReduction=watchReduction;f.inspectorReduction=inspectorReduction;
    f.watchMaximum=session.watchMaximum;f.inspectorMaximum=session.inspectorMaximum;f.buildingEmployment=*employment;
    f.crtRandom=process.crtRandom?process.crtRandom:std::make_optional(session.crtRandom);f.crtRandomCalls=session.crtRandomCalls;
    f.soundEffectsEnabled=process.soundEffectsEnabled;f.buildingEditMode=process.buildingEditMode;
    // HYPOTHESIS(campaign-cold-speech-counters): the new process starts every
    // figure speech counter at zero.
    f.speechCounters=std::array<int32_t,359>{};f.speechCounts=speechCounts;
    f.wellRankedReturn=process.wellRankedReturn;f.house6RoadVirtualHypothesis=process.house6RoadVirtualHypothesis;
    f.traderStationGoodsHypothesis=process.landTraderDispatch;f.traderExportLimitHypothesis=process.traderExportLimitHypothesis;
    f.stationPartialReturnHypothesis=process.stationPartialReturnHypothesis;f.stallFoodPickupEmptyHypothesis=process.stallFoodPickupEmptyHypothesis;
    f.traderScenarioNetworkMode=process.schedulerGate16;f.stoneArrivalDestinationHypothesis=true;
    f.goods.emplace();f.goods->storageSearch=session.storageSearch;f.goods->industrySearch=session.industrySearch;
    f.services=fresh->figureServices;f.factionModels=factionModels;f.empireTraders=traders;

    OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
    c.phase=0;c.cycle=0;c.monthPart=0;c.month=1;
    c.statistics.emplace();c.statistics->currentFaction=mission.faction;c.statistics->religionBonusEnabled=process.religionBonusEnabled;
    c.statistics->empireState=trade->states;c.trade=trade->trade;c.empireProduction=trade->production;
    c.cityEmployment.emplace();c.cityEmployment->shortageNotice=process.shortageNotice;c.cityEmployment->unemploymentNotice=process.unemploymentNotice;
    c.cycleTail.emplace();c.cycleTail->alternateMode=process.alternateMode;c.cycleTail->previousHealthRating=process.previousHealthRating;
    c.cycleTail->waterMode=0;c.cycleTail->cropQuality=fresh->ground.state.gEAC3F0;
    if(!originalCampaignBindFreshPopulation(mission,difficulty,c)||!originalCampaignBindMapScenario(mission.mapPayload,mission,c))
        return fail("cold_population_scenario");
    // HYPOTHESIS(campaign-cold-city-flags): 5DC860 classifies the resources
    // available to the opening city. The Qin entry resource flags match its
    // PAK production and trade access. Its admitted food set also includes
    // the available traded foods after the refresh (5DC9A7/5DCA39).
    c.warehouseFoodFlags=std::array<uint8_t,10>{};c.warehouseResourceFlags=std::array<uint8_t,36>{};
    for(unsigned resource=1;resource<=27;++resource){
        const bool available=trade->production[resource]||std::any_of(trade->trade.partners.begin(),trade->trade.partners.end(),
            [resource](const auto& partner){return partner.access.buy[resource]||partner.access.sell[resource];});
        c.warehouseResourceFlags->at(resource)=available;
        if(resource<c.warehouseFoodFlags->size())c.warehouseFoodFlags->at(resource)=available;
    }
    c.walkersDisabled=false;c.cropFestival=false;c.harvestFestivalDeity=-1;
    c.religion=originalCampaignColdReligion(std::vector<uint8_t>(mission.mapPayload.begin()+56,mission.mapPayload.begin()+56+1479));
    c.religion->previousRating=process.religionPreviousRating;c.religion->selected=process.religionSelected;
    c.figureModels=f.models;c.houseTaxModel=*taxModel;c.houseModelCapacity=*capacities;c.employmentModel=*employment;
    c.buildingModels=*buildingModels;c.houseModels=*houseModels;
    c.figureSpeechCounters=f.speechCounters;c.figureSpeechCounts=speechCounts;
    c.evolutionDisabled=process.buildingEditMode;c.forceHouseEvolution=process.forceHouseEvolution;
    c.sentimentHypotheses=process.sentimentHypotheses;c.partnerEventHypotheses=process.partnerEventHypotheses;
    c.monthlyRolloverHypotheses=process.monthlyRolloverHypotheses;c.inactiveHouseRegistryHypothesis=process.inactiveHouseRegistryHypothesis;
    c.landTraderDispatch=process.landTraderDispatch;c.stationNetworkMode=process.schedulerGate16;
    c.effectDecayCounter=process.effectDecayCounter;c.wallClock=process.wallClock;
    c.cropDispatchModel=process.cropDispatchModel;c.cropDispatchRadius=process.cropDispatchRadius;
    if(process.freshFigureHeapZero)c.freshFigureHeapZero=process.freshFigureHeapZero;
    c.stallSuppliers=true;c.monthlyServices=true;c.additionalWalkers=true;c.industryCarts=true;c.harvestYieldHostRounding=true;
    c.serviceCoverage=process.serviceCoverage;c.scenarioFigurePlacementCheck=process.scenarioFigurePlacementCheck;
    c.highestEverBuildingSlot=process.highestEverBuildingSlot;c.buildingHookCountdown=0;c.roadRefreshOrdinaryExit=false;
    c.disasters.emplace();size_t ruinIndex=0;if(!resolveGroundTileCode(terrainArchive,0x612,ruinIndex))return fail("cold_archive_codes");
    c.disasters->ruinImageBase=(3u<<14)|uint32_t(ruinIndex);
    c.resourceGrowth.emplace();
    for(uint16_t code:{uint16_t(0x620),uint16_t(0x624),uint16_t(0x625),uint16_t(0x627)}){size_t index=0;
        if(!resolveGroundTileCode(terrainArchive,code,index))return fail("cold_archive_codes");c.resourceGrowth->imageBases.emplace(code,(3u<<14)|uint32_t(index));}
    for(uint16_t code:{uint16_t(0x603),uint16_t(0x622),uint16_t(0x626),uint16_t(0x628)}){size_t index=0;
        if(resolveGroundTileCode(terrainArchive,code,index))c.resourceGrowth->imageBases.emplace(code,(3u<<14)|uint32_t(index));}
    if(general.imageIndex.size()<=0x35||general.imageIndex[0x35]<201)return fail("cold_archive_codes");
    c.irrigation.emplace();c.irrigation->baseImage=(2u<<14)|uint32_t(general.imageIndex[0x35]-201);
    city.buildingContext=std::move(c);
    out.fresh=std::move(*fresh);out.profile=std::move(*profile);error.clear();return out;
}
// Stage two, after the caller's scene. 534E5B's road probe is repeated from
// the rebuilt movement grid as on SAV load (originalCombinedBindBuildingServices).
inline std::optional<OriginalCombinedState> originalCampaignColdCombined(
    const OriginalCampaignColdStart& start,const OriginalCampaignMission& mission,unsigned difficulty,
    const OriginalBuildingScene& scene,std::string& error){
    auto combined=originalCampaignFreshCombined(start.fresh,mission,difficulty,scene,start.services,start.trade.trade,start.trade.states,start.goals);
    if(!combined||!combined->buildingContext){error="cold_combined_state";return std::nullopt;}
    auto& c=*combined->buildingContext;c.empireProduction=start.trade.production;
    combined->figures.factionModels=start.profile.factionModels;combined->figures.empireTraders=start.profile.empireTraders;
    combined->figures.stoneArrivalDestinationHypothesis=start.services.figures.stoneArrivalDestinationHypothesis;
    combined->figures.quarryRoadDistance=start.fresh.ground.state.roadDistance;
    if(c.movement&&c.cropBase&&c.roadEndpoints){
        const int entry=int(*c.cropBase)+c.roadEndpoints->at(0)+228*c.roadEndpoints->at(1);
        const int exit=int(*c.cropBase)+c.roadEndpoints->at(2)+228*c.roadEndpoints->at(3);
        const auto distance=entry>=0&&entry<51984?originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):std::nullopt;
        c.roadRefreshOrdinaryExit=distance&&exit>=0&&exit<51984&&distance->at(size_t(exit))!=0;
    }
    error.clear();return combined;
}
}
