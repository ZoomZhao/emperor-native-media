#pragma once
#include "original_campaign_fresh_city.hpp"
#include "original_campaign_population.hpp"
#include "original_campaign_trade.hpp"
#include "original_player_building.hpp"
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

// HYPOTHESIS(campaign-cold-city-flags): classify resources after the
// mission's production and place access refresh (5DC860).
inline void originalCampaignClassifyResources(OriginalBuildingUpdateContext& city){
    city.warehouseFoodFlags=std::array<uint8_t,10>{};
    city.warehouseResourceFlags=std::array<uint8_t,36>{};
    for(unsigned resource=1;resource<=27;++resource){
        const bool available=city.empireProduction->at(resource)||
            std::any_of(city.trade->partners.begin(),city.trade->partners.end(),[resource](const auto& partner){
                return partner.access.buy[resource]||partner.access.sell[resource];});
        city.warehouseResourceFlags->at(resource)=available;
        if(resource<city.warehouseFoodFlags->size())city.warehouseFoodFlags->at(resource)=available;
    }
}

// 55EE60 dispatches victory events before 55E8F0 -> 534880 saves the
// outgoing city. Entry at 42E827 reads that full city via 52FDA0; 534BF0
// rebuilds its scene before the target's overrides at 42E90D..42EC67.
// The source's pools, terrain, stocks, monuments and monthly phase persist.
inline bool originalCampaignRebindSavedCity(OriginalCombinedState& city,
    const OriginalCampaignMission& mission,unsigned target,std::string& error,
    const OriginalCampaignIdentity* liveSource=nullptr){
    error="campaign_saved_city_services";
    if(liveSource){
        if(target!=liveSource->currentMission+1||!originalXiaCarryRange({liveSource->relativePath,target},liveSource->currentMission)||
           !originalXiaCarryMission(mission))return false;
    }else if(!mission.savedCitySource)return false;
    if(!city.buildingContext||!city.figures.services||mission.faction>=22)return false;
    auto& c=*city.buildingContext;
    if(!c.trade||!c.statistics||!c.accounting||!c.treasury||!c.religion||!c.labor||
       !c.roadEndpoints||!c.scenarioMonths||*c.scenarioMonths<0||c.labor->difficulty<0||c.labor->difficulty>4)return false;
    const auto goals=originalCampaignActiveGoals(mission,target);
    const auto religion=originalCampaignReligionFlags(mission.scenario);
    if(!goals||!religion){error="campaign_saved_city_scenario";return false;}

    // 42E94E reads the target event templates and 42E96E initializes them.
    // HYPOTHESIS(saved-city-event-rng): use the restored city's RNG words
    // and the current process history for the represented event initializer.
    const auto events=originalInitializeCampaignEvents(mission.events,*city.figures.services,
        std::array<int16_t,2>{c.roadEndpoints->at(0),c.roadEndpoints->at(1)});
    if(!events){error="campaign_saved_city_events";return false;}
    city.scenarioMessages=*events;
    city.activeGoals=*goals;
    city.goalCompletionObserved=false;
    city.bankruptcyObserved=false;
    c.figureServices=city.figures.services;
    city.process.randomHistory=city.figures.services->randomHistory;
    originalCampaignApplyReligionFlags(*c.religion,*religion); // 42E926 -> 42F190, then 5A7DC0
    c.academyPaperEnabled=detail::i16(mission.scenario.data()+905); // 42EA65 bulk scenario copy

    auto& trade=*c.trade;
    const unsigned faction=mission.faction;
    c.statistics->currentFaction=int(faction); // 42E99B -> 43AB50
    c.empireProduction=std::array<bool,36>{};
    if(!originalCampaignApplyProduction(mission,trade.partners[faction],*c.empireProduction)){
        error="campaign_saved_city_production";
        return false;
    }
    constexpr std::array<long double,5> factors{3,4,4.5L,5,6};
    const auto strengthFactor=std::sqrt(std::min(30.L,*c.scenarioMonths/12.L+0.5L))*factors[c.labor->difficulty];
    for(unsigned n=0;n<trade.partners.size();++n){
        auto& partner=trade.partners[n];
        if(n==faction)partner.kind=0;
        else if(!partner.kind)partner.kind=2;
        if(partner.alive)partner.quotaUsed.fill(0); // 4810D0 -> 441560
    }
    originalCampaignReplayRelations(trade,faction); // 42E9A7 -> 481DB0
    for(unsigned n=0;n<trade.partners.size();++n){
        auto& partner=trade.partners[n];
        partner.relationship=partner.relations[faction].previousState;
        if(n!=faction&&partner.access.placeVisible.value_or(0)){ // 42EA09 -> 480A90
            const auto strength=strengthFactor*partner.reserves[4];
            if(strength<INT32_MIN||strength>INT32_MAX){error="campaign_saved_city_reserves";return false;}
            partner.reserves[0]=int32_t(strength);
            partner.reserveAmount=partner.reserveCountdown=0;
        }
        if(partner.access.placeVisible.value_or(0))originalBuildingInitializePlaceAccess(partner,int(faction));
        partner.state=0; // 42EA4C..42EA63
    }
    trade.partners[faction].cashGiftDivisor=originalBuildingI32(mission.cashGiftDivisor);
    trade.partners[faction].reserves[4]=originalBuildingI32(mission.reserveBase);
    c.statistics->empireState.fill(0);
    originalCampaignClassifyResources(c);
    // HYPOTHESIS(saved-city-postload-callbacks): retain the live figure and
    // formation links. The 42EBB8 type-79 mark, 43CA20 cleanup of types
    // 58..62/78, 54E920 formation return, 443EF0 place propagation, and
    // 5A7DC0 worship callbacks still need their represented effects bound.
    const auto active=liveSource?std::make_optional(OriginalCampaignIdentity{liveSource->relativePath,target}):std::nullopt;
    city.process.diplomacyShortRoutes=originalCampaignShortDiplomacyRoutes(mission,false,active?&*active:nullptr);
    city.figures.tradeBridge.reset();

    // 42EAF7..42EB0A stores the authored year in both calendar fields and
    // skips year zero on the positive side. 42EB15..42EB58 uses the authored
    // nonzero cash at face value, or copies the saved treasury as starting cash.
    const int year=detail::i16(mission.scenario.data()+2);
    c.elapsedYears=c.scenarioStartYears=year-(year>0);
    const int cash=originalBuildingI32(detail::u32(mission.scenario.data()+18));
    if(cash)c.treasury=cash;
    c.accounting->treasuryStart=*c.treasury;
    error.clear();
    return true;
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
        if(record[2]!=22||(subtype!=9&&(subtype<18||subtype>21)))return false;
        const int target=detail::i16(record.data()+28);
        if(target<0||size_t(target)>=trade.partners.size())return false;
        // 4A0BE0 admits pending records during 4933B0, including records
        // already marked complete. 497990 sets completion before city effects.
        record[40]|=4;
        auto& partner=trade.partners[size_t(target)];
        if(partner.kind==6)continue;
        if(subtype==9){
            // HYPOTHESIS(victory-proceed-relation-reset): 4A2035 changes
            // relation state 1 to 0, then 440C10/441250 update both sides.
            // Admit the ordinary unblocked-city branch; the special city
            // flag and other diplomatic callbacks remain unsupported.
            const auto& stats=city.buildingContext->statistics;
            if(!stats||stats->currentFaction<0||size_t(stats->currentFaction)>=trade.partners.size()||
               partner.faction>=trade.partners.size()||partner.faction!=target||target==stats->currentFaction)return false;
            const auto current=size_t(stats->currentFaction);
            auto& direct=partner.relations[current];
            if(direct.state!=1)continue; // 4A2035 and 4A24D0 leave equal values unchanged
            if(partner.blocked&1)return false;
            auto& reverse=trade.partners[current].relations[partner.faction];
            direct.state=reverse.state=0;
            direct.previousState=reverse.previousState=0;
            direct.annualFlag=reverse.annualFlag=0;
            partner.relationship=0;
            originalBuildingRefreshCityAccess(trade,size_t(target),int(current));
            continue;
        }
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
    out.quarryRoadDistance=fresh.ground.state.roadDistance;
    out.elevation=fresh.ground.state.gBEBF3A;out.randomByte=fresh.ground.state.randomByte;
    out.feature.resize(51984);for(size_t n=0;n<51984;++n)out.feature[n]=uint8_t(fresh.ground.state.feature[n]);
    out.buildings.emplace();out.buildings->emplace(0,OriginalFigureBuildingLink{});out.hunterLinks.emplace();
    out.goods.emplace();out.goods->policies=fresh.goodsPolicies;out.goods->godGate=detail::u32(mission.mapPayload.data()+56+704);
    if(outgoing.goods){out.goods->storageSearch=outgoing.goods->storageSearch;out.goods->industrySearch=outgoing.goods->industrySearch;}
    out.crops.emplace();out.crops->month=1;out.festivalVenue=0;out.waterOverride=false;out.entertainmentAvailable=spawn->entertainmentAvailable;
    out.animalRegistry=std::vector<size_t>{};out.visualEffectCount=0;
    for(const auto& f:fresh.startup.pool.figures){
        if(originalFigureWildlifeType(f.type))out.animalRegistry->push_back(f.slot);
        else ++*out.visualEffectCount;
    }
    for(size_t slot=0;slot<2000;++slot){OriginalFigure f;f.slot=slot;out.figures.emplace(slot,f);}
    for(const auto& f:fresh.startup.pool.figures){if(!f.slot||f.slot>=2000)return std::nullopt;out.figures.at(f.slot)=f;out.highestLiveSlot=std::max(out.highestLiveSlot,f.slot);}
    for(size_t slot=1999;slot>0;--slot)if(!out.figures.at(slot).alive)out.freeSlots.push_back(slot);
    return out;
}

// Build scheduler records for the admitted MAP starters. 428AC0 issues
// serials before advancing the allocator. Qin retains pending state 3
// with no road selection yet published.
inline bool originalCampaignBindSites(OriginalCombinedState& city,OriginalBuildingUpdateContext& c,
    const OriginalCampaignFreshCity& fresh){
    const auto& profile=fresh.buildings;
    const auto count=profile.monumentUpdateRecords.size()+profile.footprints.size();
    if(count+profile.inactiveSlots.size()!=3999)return false;
    for(size_t i=0;i<profile.inactiveSlots.size();++i)
        if(profile.inactiveSlots[i]!=count+1+i)return false;
    if(!count)return profile.monuments.empty()&&profile.objectBuildings.empty();
    if(!c.terrain||c.terrain->size()!=51984||fresh.ground.owner.size()!=51984||
       fresh.ground.state.randomByte.size()!=51984||!c.buildings||!c.buildingInputs||!c.disasters||
       !c.poolRoadAccess||!c.poolRoadReachable||!c.poolRoadSelected||!c.poolHookRoadAccess||
       !c.movement||!c.roadEndpoints||!c.employmentModel||!city.figures.buildings||
       profile.monuments.size()!=profile.monumentUpdateRecords.size()||
       !profile.objectBuildings.empty())return false;
    const auto base=fresh.ground.cropStorageBase;
    const auto endpoint=[&](unsigned n){return int(base)+c.roadEndpoints->at(n)+228*c.roadEndpoints->at(n+1);};
    const int entry=endpoint(0),exit=endpoint(2);
    if(entry<0||entry>=51984||exit<0||exit>=51984)return false;
    auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
    auto ranks=originalBuildingRankedRoadNetworks(c.roadNetworks);if(!distance||!ranks)return false;
    OriginalBuildingRoadInputs roads;
    roads.cropBase=base;roads.terrain=*c.terrain;roads.owners=fresh.ground.owner;
    roads.ownerTypes=profile.slotTypes;roads.networks=c.roadNetworks;
    roads.distance=std::move(*distance);roads.rankedNetworks=*ranks;
    c.rankedNetworks=*ranks;c.roadRefreshOrdinaryExit=roads.distance.at(exit)!=0;
    c.monumentRegistry=profile.monuments;
    for(const auto* records:{&profile.monumentUpdateRecords,&profile.footprints})for(const auto& f:*records){
        const bool canal=f.type==83;
        const bool monument=originalBuildingMonument(f.type);
        if(!f.imageInputs||f.slot!=city.buildings.size()+1||
           f.slot>=4000||profile.slotTypes[f.slot]!=f.type)return false;
        const auto cell=f.imageInputs->gridIndex;
        if(cell<228||cell>=51984-228||fresh.ground.owner[cell]!=f.slot)return false;
        auto road=originalBuildingRoadAccess(f,roads);
        auto hook=originalBuildingHouseRoadAccess(f,roads,false);
        if(!road||!hook)return false;
        c.poolRoadAccess->emplace(f.slot,*road);c.poolRoadReachable->emplace(f.slot,road->distance!=0);
        c.poolRoadSelected->emplace(f.slot,hook->selected);c.poolHookRoadAccess->emplace(f.slot,*hook);
        OriginalBuildingUpdateInputs input;
        originalPlayerBuildingIdentity(input,f.slot,uint32_t(f.slot-1));
        input.alive=3;input.faction=1;input.enabled=input.fireproof=1;
        input.random=input.fireDirection=fresh.ground.state.randomByte[cell]&127;
        input.direction=input.random&6;
        input.modelDesirability=0;input.modelUpgrade=0;input.supplierStatus=0;input.nextPart=0;
        input.sentimentFoodDelay=0;input.sentimentBuildingWeight=0;
        OriginalFigureBuildingLink link;
        if(monument){
            if(f.slot>profile.monuments.size())return false;
            const auto& part=profile.monuments.at(f.slot-1);
            if(part.slot!=f.slot||part.type!=f.type||(canal&&(part.state!=3||part.phase||part.stage)))return false;
            input.alive=part.state;
            input.model=input.parent=part.part;
            if(f.slot<profile.monuments.size()&&profile.monuments.at(f.slot).part==part.part+1)
                input.nextPart=int16_t(f.slot+1);
            input.roadX=input.roadY=-1;input.laborDisabled=1;
            if(canal){link.canalPartWorker=0;
                link.canalConstruction=OriginalFigureBuildingLink::CanalConstruction{0,0,0,0,0,true,0};}
        }else if(f.type==94){
            if(!f.imageInputs->fillArt)return false;
            link.hunterReturnGoods=f.imageInputs->fillArt->at(0);
            // HYPOTHESIS(canal-bank-edge-bonus): every bank tile next to
            // the inactive diamond has Common5 +60 set in both Qin entries.
            for(int offset:{-228,-1,1,228})if(roads.terrain[cell+offset]&0x80000)input.desirabilityBonus=1;
        }
        input.modelDesirabilityBonus=input.desirabilityBonus;
        link.type=f.type;link.size=f.size;link.alive=input.alive;link.destinationEnabled=input.enabled;
        link.x=f.x;link.y=f.y;link.cell=cell;link.roamDirection=input.direction;
        link.parent=input.parent;link.nextBuilding=input.nextPart;link.storageLaborDisabled=input.laborDisabled;
        link.houseModel=link.traderFaction=input.model;link.inspectorSecondary=input.model>0;
        link.storagePolicy=0;link.roadX=input.roadX;link.roadY=input.roadY;
        city.figures.buildings->emplace(f.slot,link);city.figures.buildingBurning.emplace(f.slot,0);
        OriginalBuildingUpdateContext local(OriginalBuildingUpdateScope::AdmittedTicks,true);
        local.phase=0;local.month=1;local.cycle=0;local.monthPart=0;local.typeDisabled=false;
        local.terrainFlags=roads.terrain[cell];
        const auto model=c.employmentModel->find(f.type);
        if(model!=c.employmentModel->end())local.requiredWorkers=model->second;
        if(c.unavailableResources)local.unavailable=c.unavailableResources->at(0);
        city.buildings.emplace(f.slot,OriginalCombinedBuilding{{f,input,std::nullopt},std::move(local)});
        c.buildings->emplace(f.slot,f);c.buildingInputs->emplace(f.slot,input);
    }
    c.buildingLinks=city.figures.buildings;c.highestBuildingSlot=uint32_t(count);
    c.disasters->buildingSerial=uint32_t(count);
    return true;
}

// HYPOTHESIS(campaign-combined-reset): bind the empty-map population and
// figure candidates to the existing combined scheduler. The caller must
// supply the transformed carried empire, rebuilt scene and active goal list;
// no incomplete candidate is published to playback by this function.
inline std::optional<OriginalCombinedState> originalCampaignFreshCombined(
    const OriginalCampaignFreshCity& fresh,const OriginalCampaignMission& mission,unsigned difficulty,
    const OriginalBuildingScene& scene,const OriginalCombinedState& outgoing,
    const OriginalBuildingUpdateContext::Trade& carriedTrade,const std::array<uint8_t,22>& empireStates,
    const std::vector<OriginalScenarioGoal>& goals,std::string* error=nullptr){
    const auto fail=[&](const char* reason)->std::optional<OriginalCombinedState>{if(error)*error=reason;return std::nullopt;};
    if(!outgoing.buildingContext||!scene.accepted||!scene.groundRebuilt)return fail("campaign_scene_inputs");
    auto figures=originalCampaignFreshFigures(fresh,mission,outgoing.figures);if(!figures)return fail("campaign_figure_context");
    const auto spawn=originalFigureSpawnServices(mission.mapPayload,56+28);if(!spawn)return fail("campaign_spawn_context");
    // The fresh MAP word is the input that carries the traced 0x10080 river
    // shape (Qin mission1: 60 cells). Saved-city playback stays on the
    // historical refusal until a saved trace exists.
    constexpr bool freshMapRiver=true;
    const auto& definitions=outgoing.buildingContext->monumentDefinitions;
    auto movement=originalSceneMovementPassability(scene,fresh.buildings,fresh.ground,*spawn,definitions?&*definitions:nullptr,freshMapRiver);
    if(!movement)return fail("campaign_movement_masks");
    figures->passability=*movement;figures->movementMasks=movement->cells;figures->terrain=scene.surface.terrain;
    const auto networks=originalFigureRoadNetworks(*figures);if(!networks)return fail("campaign_road_networks");figures->roadNetworks=*networks;
    figures->animationFlags=outgoing.figures.animationFlags;
    OriginalCombinedState result;result.process=outgoing.process;result.figures=std::move(*figures);result.phase=0;
    result.process.randomHistory=result.figures.services->randomHistory;result.process.visualEffectCount=result.figures.visualEffectCount;
    result.annualOffers=outgoing.annualOffers;
    result.rebuiltMovementTerrain=scene.rebuiltMovementTerrain;result.scenarioMessages=fresh.startup.events;result.activeGoals=goals;
    auto c=*outgoing.buildingContext;if(!originalCampaignBindFreshPopulation(mission,difficulty,c)||
        !originalCampaignBindMapScenario(mission.mapPayload,mission,c))return fail("campaign_population_scenario");
    c.phase=0;c.cycle=0;c.monthPart=0;c.month=1;c.trade=carriedTrade;
    c.trade->seaEntry=std::array<int16_t,2>{detail::i16(mission.mapPayload.data()+56+834),detail::i16(mission.mapPayload.data()+56+836)};
    c.statistics->empireState=empireStates;
    // HYPOTHESIS(campaign-cold-city-flags): classify resources after
    // the new mission's production and place access refresh (5DC860).
    c.empireProduction=std::array<bool,36>{};
    for(unsigned resource:carriedTrade.partners[mission.faction].access.production){
        if(resource>=c.empireProduction->size())return fail("campaign_production_resource");
        c.empireProduction->at(resource)=true;
    }
    originalCampaignClassifyResources(c);
    c.terrain=scene.surface.terrain;c.terrainOwners=fresh.ground.owner;c.terrainRandom=fresh.ground.state.randomByte;
    c.cropBase=fresh.ground.cropStorageBase;c.activeSide=fresh.ground.activeSide;c.cycleTail->cropQuality=fresh.ground.state.gEAC3F0;
    c.cycleTail->waterMode=fresh.ground.waterMode;c.movement=*movement;c.roadNetworks=*networks;
    c.buildingInputs.emplace();c.buildingInputs->clear();c.buildings.emplace();c.buildings->clear();c.productionInputs.emplace();c.productionInputs->clear();
    c.houses.emplace();c.houses->clear();c.buildingLinks=result.figures.buildings;c.figureServices=result.figures.services;
    if(fresh.buildings.status!=OriginalBuildingStatus::Complete)return std::nullopt;
    c.monumentRegistry.emplace();
    c.figures.emplace();c.figures->clear();for(const auto& entry:result.figures.figures)c.figures->push_back(entry.second);
    c.figureStationary.emplace();c.figureStationary->clear();for(size_t n=0;n<2000;++n)c.figureStationary->emplace(n,0);
    c.allocatedFigures.clear();c.createdFigureRecords.clear();c.removedFigureRecords.clear();c.figureOrdinals.clear();
    c.figureCellHeads=result.figures.cellHeads;c.freeFigureSlots=result.figures.freeSlots;c.highestFigureSlot=result.figures.highestLiveSlot;
    c.goods=result.figures.goods;c.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(200);c.cropServices=result.figures.crops;
    c.highestBuildingSlot=0;c.buildingRegistrySize=4000;c.effectGrid=result.figures.services->serviceGrid;
    c.formations.emplace();for(auto& formation:*c.formations)formation.animalCenter=std::array<int16_t,2>{};c.buildingHookCountdown=0;
    for(const auto& entry:fresh.startup.animalFormations)c.formations->at(entry.first)=entry.second;
    if(!c.disasters)return std::nullopt;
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
    if(!originalCampaignBindSites(result,c,fresh))return fail("campaign_site_registration");
    result.figures.migrationRoadEndpoints=c.roadEndpoints;
    result.buildingContext=std::move(c);if(error)error->clear();return result;
}
}
