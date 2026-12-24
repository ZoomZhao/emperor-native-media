#pragma once
#include "original_building_scene.hpp"
#include "original_building_update.hpp"
#include "original_city_clocks.hpp"
#include "original_goal_walk.hpp"
#include "original_post_figure_pass.hpp"

namespace game_lab {
// Same owned-exe hash as original_city_clocks.hpp; all VAs map to file VA-400000.
// No member below is inferred from a SAV or implicitly zeroed by the library.
struct OriginalCombinedProcessInputs {
    std::optional<OriginalCityClocks> cityClocks;
    std::optional<OriginalFigureRandomHistory> randomHistory;
    std::optional<uint8_t> eventGate17,eventGate16; //53C720/53C710
    std::optional<uint32_t> cityMode; //88EC38; ordinary combined mode requires0
    std::optional<int32_t> schedulerGate16; //408AC0->4FAE50
    std::optional<std::array<uint32_t,8>> eventSlots; //A98370+259920
    std::optional<uint8_t> eventProgress; //A98370+259952
    std::optional<std::vector<uint8_t>> eventRecordModes; //C75090+10, stride268
    std::optional<uint8_t> managerGate8; //425250; only needed for mode5
    std::optional<uint32_t> wildlifeCounter,wildlifePeriod; //12A6E78/859DA0
    std::optional<uint8_t> wildlifePause,wildlifeMode; //10DE0D0/10DE045
    std::optional<std::array<int32_t,11>> serviceCoverage; //C82D58, preserved columns4..6
    std::optional<bool> shortageNotice,unemploymentNotice,religionBonusEnabled;
    std::optional<int32_t> religionPreviousRating,religionSelected,migrantSpacing;
    std::optional<bool> scenarioFigurePlacementCheck;
    std::optional<uint32_t> highestEverBuildingSlot;
    std::optional<std::array<int32_t,6>> producerTail,staffedProducerTail; //phase33 preserves resource30..35
    std::optional<bool> forceHouseEvolution,alternateMode; //10BFF78/10DE044
    std::optional<uint32_t> effectDecayCounter,wallClock; //101D12C/766DA0 caller observation
    std::optional<std::array<int32_t,14>> cropDispatchModel; //1031418
    std::optional<std::array<int32_t,2>> cropDispatchRadius; //84C558/54
    std::optional<bool> effectPlacementCulled; //417460 viewport observation
    std::optional<unsigned> visualEffectCount,windDirection; //8900E8/C82F2C
    std::optional<int32_t> previousHealthRating; //D6241C
    std::optional<uint32_t> crtRandom; //explicit7665FD state,independent of766DA0
    std::optional<bool> soundEffectsEnabled,buildingEditMode; //10DE0D3/D62408 caller inputs
    std::optional<uint8_t> annualDemandResponseMode; //C7EDD0->10DE164,4A3A9A..AC caller preference
    std::optional<bool> freshFigureHeapZero; //new figure object heap payload; strict callers may withhold
    std::optional<bool> animalSpawnMissHypothesis; //normal-play hypothesis, never an observed SAV field
    std::optional<bool> animalRegistryOrderHypothesis;
    std::optional<bool> singleMillFoodHypothesis; //normal-play hypothesis; strict callers withhold it
    std::optional<bool> stationCargoDeniedHypothesis; //normal-play fallback; strict callers withhold it
    std::optional<bool> stallFoodPickupEmptyHypothesis;
    std::optional<bool> wellRankedReturn;
    std::optional<bool> house6RoadVirtualHypothesis;
    std::optional<bool> traderExportLimitHypothesis;
    std::optional<bool> stationPartialReturnHypothesis;
    std::optional<bool> destroyedSlotUnreservedHypothesis;
    std::optional<bool> inactiveHouseRegistryHypothesis;
    std::optional<bool> sentimentHypotheses; //591200 unbound subcalls; strict callers withhold
    std::optional<bool> partnerEventHypotheses; //4A8ED0 unbound event mutations
    std::optional<bool> landTraderDispatch; //explicit 5DC0AC land-caravan opt-in
    std::optional<bool> monthlyRolloverHypotheses;
    std::optional<bool> savedFlameAnimationFromCell; //process-only flame+16C; strict loads withhold
    std::optional<bool> savedRuinRoadIdentity; // legacy v2 field retained for wire compatibility
    std::optional<std::array<uint8_t,22>> diplomacyShortRoutes; // PAK-bound minimum travel; zero means unknown.
};
struct OriginalCombinedBuilding {
    OriginalBuildingUpdateState state;
    OriginalBuildingUpdateContext context;
};
// The phase-zero canal plan in the installed subs file has one ungrouped
// interval. A different plan must take the general monument service.
inline std::optional<size_t> originalCanalInitialPlan(const std::string& text){
    const auto end=std::min(text.size(),text.find('\0'));
    std::optional<size_t> count;
    for(size_t at=0;at<end;){
        const auto open=text.find('<',at);
        if(open>=end)break;
        const auto close=text.find('>',open+1);
        if(close>=end || close-open>256)return std::nullopt;
        std::istringstream row(text.substr(open+1,close-open-1));
        std::array<int,7> fields{};
        for(auto& value:fields){
            char comma;
            if(!(row>>value>>comma) || comma!=',' || value<INT16_MIN || value>INT16_MAX)return std::nullopt;
        }
        char extra;
        if(row>>extra)return std::nullopt;
        if(fields[0]==0){
            if(count || fields[1]!=0 || fields[3]!=0 || fields[4]<0 || fields[4]>=3999 ||
               fields[5]!=0 || fields[6]!=1)return std::nullopt;
            count=size_t(fields[4])+1;
        }
        at=close+1;
    }
    return count;
}
inline bool originalCanalPhasePlan(const std::string& text,size_t count,int phase){
    if(!count || count>4000)return false;const auto end=std::min(text.size(),text.find('\0'));bool found=false;
    for(size_t at=0;at<end;){const auto open=text.find('<',at);if(open>=end)break;
        const auto close=text.find('>',open+1);if(close>=end||close-open>256)return false;
        std::istringstream row(text.substr(open+1,close-open-1));std::array<int,7> fields{};
        for(auto& value:fields){char comma;if(!(row>>value>>comma)||comma!=','||value<INT16_MIN||value>INT16_MAX)return false;}
        char extra;if(row>>extra)return false;
        if(fields[0]==phase){if(found||fields[1]!=0||fields[2]!=0||fields[3]!=0||fields[4]!=int(count-1)||fields[5]!=phase||fields[6]!=phase+1)return false;found=true;}
        at=close+1;
    }return found;
}
inline bool originalCanalPhaseOnePlan(const std::string& text,size_t count){return originalCanalPhasePlan(text,count,1);}

// 448AC0 sums the duration at +44 in each 22-integer animation row.
inline std::optional<std::array<int,2>> originalCanalPhaseDurations(const std::string& text,int phase){
    if(phase<0||phase>55)return std::nullopt;
    std::istringstream file(text);std::string line;int remaining=-1,current=-1;
    std::array<int,2> total{};
    while(std::getline(file,line)){
        line=line.substr(0,line.find(';'));
        const auto first=line.find_first_not_of(" \t\r");
        if(first==std::string::npos)continue;
        const auto end=line.find('}',first);
        if(line[first]!='{' || end==std::string::npos)return std::nullopt;
        std::istringstream row(line.substr(first+1,end-first-1));
        if(remaining<0){
            char extra;
            if(!(row>>remaining) || remaining<0 || remaining>4000 || (row>>extra))return std::nullopt;
            ++current;
            if(!remaining){if(current==phase)return total;remaining=-1;}
            continue;
        }
        for(int i=0;i<22;++i){
            int value;char comma;
            if(!(row>>value) || (i<21 && (!(row>>comma) || comma!=',')))return std::nullopt;
            if(i==17 && current==phase){
                if(value<=0 || value>INT32_MAX-total[0])return std::nullopt;
                total[0]+=value;total[1]+=value/2;
            }
        }
        char extra;if(row>>extra)return std::nullopt;
        if(--remaining==0){if(current==phase)return total;remaining=-1;}
    }
    return std::nullopt;
}
inline std::optional<std::array<int,2>> originalCanalPhaseZeroDurations(const std::string& text){return originalCanalPhaseDurations(text,0);}

// 5799B0 returns one requirement for the installed stage row. VERIFIED for the
// Grand Canal from the DATA1024 plan and the traced dispatch hooks: phases 0
// and 1 ask for subtype 102 with amount zero and worker type 10; phase 2 asks
// for resource 20 with worker type 82 and 400.0 - the integer balance at part
// data +38, truncated by 7650FC. The 400.0 constant is 7ACA28; the cart load
// is the same 400 units (56BB40/56E600/56EA60/5D3730).
inline constexpr int32_t kOriginalCanalStoneResource = 20;
inline constexpr int32_t kOriginalCanalWorkerRequirement = 102;
inline constexpr int32_t kOriginalCanalLaborerType = 10;
inline constexpr int32_t kOriginalCanalMasonType = 82;
inline constexpr int32_t kOriginalCanalStonePerSection = 400;
inline constexpr int32_t kOriginalCanalCartCapacity = 400;
struct OriginalCanalRequirement {
    int32_t workerType=0;
    int32_t requirement=0;
    int32_t amount=0;
};
inline std::optional<OriginalCanalRequirement> originalCanalStageRequirement(int phase,
    std::optional<int32_t> materialBalance){
    if(phase==0 || phase==1)
        return OriginalCanalRequirement{kOriginalCanalLaborerType,kOriginalCanalWorkerRequirement,0};
    if(phase!=2)return std::nullopt; // only the installed [2,3) material row is read here
    if(!materialBalance)return std::nullopt; // the balance must come from the save
    const int64_t amount=int64_t(kOriginalCanalStonePerSection)-int64_t(*materialBalance);
    if(amount<INT32_MIN || amount>INT32_MAX)return std::nullopt;
    return OriginalCanalRequirement{kOriginalCanalMasonType,kOriginalCanalStoneResource,int32_t(amount)};
}
// One cart carries 400 units; a negative or zero requirement orders nothing.
inline int32_t originalCanalCartCount(int32_t amount){
    if(amount<=0)return 0;
    return int32_t((int64_t(amount)+kOriginalCanalCartCapacity-1)/kOriginalCanalCartCapacity);
}
// 56BBD6 and 56BC14 identify material requests by part and phase.
struct OriginalCanalMaterialRequest {
    size_t part=0;
    int32_t stage=0;
    int32_t resource=0;
    int32_t amount=0;
    int32_t carts=0;
};
// 5D3730's non-monument search for the phase-two stone source. It walks the
// owning faction's goods registry and keeps live Warehouses (type 0x36) whose
// policy accepts the resource, whose stock covers the cart, whose road
// component matches the part and whose road route is reachable. The source
// building is the part itself; the returned road point is the part's access
// point, used by 56EA60 as the cart destination.
// HYPOTHESIS(canal-material-warehouse-order): 5B04A0's exact distance and tie
// table is not independently traced. This bounded selector prefers the
// shortest reachable route and then the lower building slot, which matches the
// observed unique-candidate station search and leaves multiple-candidate order
// open for a player-trajectory check.
struct OriginalCanalStoneSource {
    size_t warehouse=0;
    int16_t roadX=0,roadY=0;
    int32_t stock=0;
};
// 56EA60's live chain: the type-19 leader that carries the stone plus the two
// type-20 companions. The order is keyed by its canal part in the +0x40
// container; `loaded` is the amount actually withdrawn.
struct OriginalCanalCartOrder {
    size_t cart=0,warehouse=0;
    int32_t loaded=0;
};

// For phase-zero SB_CANAL, 579960 returns worker type 10 and 5799B0
// supplies action 102 with zero material. Every +50 queue entry has those
// values, phase zero and group -1; its remaining varying key is the part.
struct OriginalCanalWork {
    size_t plannedParts=0;
    std::optional<std::array<int,2>> phaseZeroDurations;
    std::optional<std::array<int,2>> phaseOneDurations;
    std::optional<std::array<int,2>> phaseTwoDurations;
    bool phaseOnePlan=false; // installed [1,2) interval, not an inferred stage.
    bool phaseTwoPlan=false; // installed [2,3) interval.
    bool phaseThreePlan=false,phaseFourPlan=false;
    bool phaseOneWorkerStage=false; // normalized validation only; process state.
    OriginalPostFigureRecordScalars profile;
    std::vector<size_t> waitingParts;
    std::map<size_t,int> waitingPhases; // 56BCD3 distinguishes a part's phase when rebuilding jobs.
    // 56F8F0 links the waiting job to its worker while the manager also
    // tracks the active assignment separately. Populated by this dispatch.
    std::map<size_t,size_t> assignedJobs; // +50's stored figure field, not the +60 record
    std::map<size_t,size_t> travelJobs; // +60: figure -> dispatch part
    std::map<size_t,size_t> activeJobs; // +70: figure -> selected part
    bool containersBound=false;
    // The phase-two scan deduplicates material requests independently of
    // worker jobs. Runtime-only, never serialized.
    std::vector<OriginalCanalMaterialRequest> materialRequests;
    // 56E600's +0x40 container is separate from the +0x30 material queue and
    // from the worker +50/+60/+70 maps above. It holds one live cart chain per
    // part so a second due scan cannot order the same stone twice.
    std::map<size_t,OriginalCanalCartOrder> cartOrders;
    std::optional<uint32_t> isolatedPhaseOneImage;
    std::optional<uint32_t> phaseTwoImageBase;
    std::optional<uint32_t> completedImageBase;
    std::optional<std::vector<uint8_t>> roadParts;
    unsigned redraws=0;
};
struct OriginalPalaceTimberOrder {
    size_t cart=0,warehouse=0;
    std::vector<size_t> parts;
};
struct OriginalPalaceWork {
    std::vector<size_t> timberParts,automaticParts;
    std::vector<size_t> timberQueue;
    OriginalPostFigureRecordScalars profile;
    std::vector<OriginalPalaceTimberOrder> timberOrders;
    std::map<size_t,int32_t> timberBalances; // 56F100 part +2C, including completed parts
    std::optional<std::vector<size_t>> timberJobs; // ordered 56ED10/56C880 +50 carpenter requests
    std::map<size_t,size_t> carpenterTravel; // +60 worker -> dispatched part
    std::map<size_t,size_t> carpenterActive; // +70 worker -> selected part
    std::optional<std::array<int,2>> foundationDurations; // SB_TEMPLE_STEPS phase zero
    std::optional<std::vector<uint8_t>> foundationPositions;
    std::optional<std::array<uint32_t,2>> foundationPhaseOneImages; // groups 801 and 802
    std::optional<uint32_t> foundationCenterImage; // group 803
    std::optional<std::vector<size_t>> stageOneJobs; // +50 phase-one labor requests
    std::map<size_t,size_t> stageOneTravel; // +60 worker -> dispatched part
    std::map<size_t,size_t> stageOneActive; // +70 worker -> selected part
    std::optional<std::array<int,2>> stageOneDurations; // SB_TEMPLE_STEPS phase one
    std::optional<std::array<uint32_t,3>> stageOnePhaseTwoImages; // groups 804, 805, 806
    std::optional<std::array<int,2>> stageTwoDurations; // SB_TEMPLE_STEPS phase two
    std::optional<std::array<uint32_t,3>> stageOnePhaseThreeImages; // groups 807, 808, 809
    std::optional<std::array<int,2>> stageThreeDurations; // SB_TEMPLE_STEPS phase three
    std::optional<std::array<uint32_t,3>> stageTwoPhaseFourImages; // groups 80A, 80B, 80C
    std::optional<std::array<int,2>> stageFourDurations; // SB_TEMPLE_STEPS phase four
    std::optional<std::array<uint32_t,3>> stageThreePhaseFiveImages; // groups 80D, 80E, 80F
    std::optional<std::array<int,2>> stageFiveDurations; // SB_TEMPLE_STEPS phase five
    std::optional<std::array<uint32_t,3>> stageThreePhaseSixImages; // groups 810, 811, 812
    std::optional<std::vector<size_t>> stageFourJobs; // +50, phase-six zero-material carpenters
    std::optional<std::array<int,2>> stageSixDurations; // SB_TEMPLE_STEPS phase six
    std::optional<std::array<uint32_t,3>> stageFourPhaseSevenImages; // groups 813, 814, 815
    std::optional<std::array<int,2>> bodyPhaseZeroDurations; // SB_PALACE phase zero
    std::optional<uint32_t> bodyPhaseOneImage; // group C04
    std::optional<std::array<int,2>> bodyPhaseOneDurations,bodyPhaseTwoDurations,bodyPhaseThreeDurations;
    std::optional<std::array<std::array<int,2>,3>> causewayDurations;
    std::optional<std::array<int,2>> finalStepDurations; // SB_PALACE_STEPS phase zero
    std::optional<uint32_t> finalStepImage; // group 825
};
struct OriginalCombinedState {
    OriginalFigureUpdateContext figures;
    std::map<size_t,OriginalCombinedBuilding> buildings;
    OriginalCombinedProcessInputs process;
    std::optional<OriginalBuildingUpdateContext> buildingContext;
    std::vector<OriginalPostFigureRegistryObject> postFigureRegistry;
    std::optional<OriginalPostFigurePassResult> postFigureResult;
    std::optional<OriginalCanalWork> canalWork;
    unsigned resourceRedraws=0; // Figure-phase quarry and tree edits published to the scene.
    std::optional<std::vector<uint32_t>> rebuiltMovementTerrain; //53D630 before41F400,never snapshot-restored flags
    std::optional<std::array<OriginalBuildingAnnualOffer,22>> annualOffers;
    std::optional<OriginalBuildingScenarioMessages> scenarioMessages;
    std::optional<std::vector<OriginalScenarioGoal>> activeGoals;
    bool goalCompletionObserved=false;
    bool bankruptcyObserved=false;
    std::optional<OriginalPalaceWork> palaceWork;
    uint32_t phase=0;
};
// HYPOTHESIS(gift-emissary-ui-manager): replay the observed type-26 cash
// branch at the dialog boundary; unmodeled UI-manager and other relation
// branches refuse. 4A337A/4A326A/4A3521 complete Permit before the next
// update; 4A3754->5919F0 and 4A391E complete Accept at that same boundary.
inline bool originalCombinedReplayCashGift(OriginalCombinedState& city,unsigned slot,bool permit){
    if(!city.scenarioMessages||!city.buildingContext||slot>=city.scenarioMessages->count)return false;
    auto& record=city.scenarioMessages->records[slot];auto& c=*city.buildingContext;
    if(record[2]!=26||detail::i16(record.data()+4)!=29||detail::i16(record.data()+12)<=0||
       (detail::u32(record.data()+40)&0x10)||!c.treasury||!c.accounting||!c.accounting->buckets)return false;
    auto& a=*c.accounting;auto& bucket=a.buckets->otherIncome11061;
    if(permit){
        if(detail::u16(record.data()+48)!=0||record[50]||(record[40]&4))return false;
        record[40]&=uint8_t(~4u);record[46]=1;record[47]=0;record[48]=5;record[49]=0;record[50]=1;return true;
    }
    if(detail::u16(record.data()+48)!=5||record[50]!=1||detail::u16(record.data()+46)!=1)return false;
    const int32_t amount=detail::i16(record.data()+12);
    const int64_t money=int64_t(*c.treasury)+amount,income=int64_t(a.incomeOther)+amount,category=int64_t(bucket)+amount;
    const auto fits=[](int64_t value){return value>=INT32_MIN&&value<=INT32_MAX;};
    if(!fits(money)||!fits(income)||!fits(category))return false;
    *c.treasury=int32_t(money);bucket=int32_t(category);a.incomeOther=int32_t(income);
    a.income=originalBuildingAdd32(a.incomeOther,originalBuildingAdd32(a.taxReceived,a.taxOther));
    a.expenses=originalBuildingAdd32(a.expensesOther,a.wagesPaid);
    a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.profit=originalBuildingSub32(a.income,a.expenses);a.treasuryForecast=originalBuildingAdd32(a.treasuryStart,a.profit);
    record[48]=14;record[49]=0;record[40]|=4;record[50]=0;return true;
}
// Prepare a private transaction candidate for the ordered figure pass. The
// bridge is published only after the entire pass completes successfully.
inline void originalCombinedPrepareTrader(OriginalCombinedState& city){
    city.figures.tradeBridge.reset();
    if(city.process.landTraderDispatch!=true||!city.buildingContext||!city.buildingContext->trade||
       !city.buildingContext->statistics||!city.buildingContext->treasury||!city.buildingContext->accounting)return;
    const auto faction=city.buildingContext->statistics->currentFaction;if(faction<0||faction>=22)return;
    if(city.figures.factionModels){
        auto& models=*city.figures.factionModels;
        const auto localModel=models[size_t(faction)];
        if(localModel>=0&&localModel<=2){
            // HYPOTHESIS(campaign-lazy-caravan-model): Grid model 3 requests
            // 4403E0's lazy choice. Use the city's authored regional style at
            // the first caravan update so leader and crew share a concrete
            // model. Compare the first Han pottery caravan's resolved model
            // against an original run. Strict playback keeps the unresolved
            // selector and its refusal.
            for(const auto& [_,f]:city.figures.figures)
                if(f.alive==1&&f.type==45&&f.faction<models.size()&&models[f.faction]==3)
                    models[f.faction]=localModel;
        }
    }
    OriginalFigureTradeBridge bridge;bridge.currentFaction=unsigned(faction);bridge.noGodPriceEffects=true;
    bridge.treasuryAtPassStart=*city.buildingContext->treasury;
    for(size_t n=0;n<22;++n){const auto& from=city.buildingContext->trade->partners[n];auto& to=bridge.partners[n];
        to.kind=from.kind;to.faction=from.faction;to.blocked=from.blocked;to.enabled=from.enabled;
        to.relationState=from.relations[size_t(faction)].previousState;to.buys=from.buys;to.sells=from.sells;to.quota=from.quota;
        to.quotaBonus=from.quotaBonus;to.quotaUsed=from.quotaUsed;to.basePrice=from.basePrice;
        to.price=from.relations[size_t(faction)].price;to.previousPrice=from.relations[size_t(faction)].previousPrice;}
    city.figures.tradeBridge=bridge;
}
inline bool originalCombinedCommitTrader(OriginalCombinedState& city){
    if(!city.figures.tradeBridge||!city.figures.tradeBridge->changed)return true;
    if(!city.buildingContext||!city.buildingContext->trade||!city.buildingContext->accounting||!city.buildingContext->treasury)return false;
    auto& bridge=*city.figures.tradeBridge;if(bridge.currentFaction>=22)return false;
    auto& c=*city.buildingContext;
    for(size_t n=0;n<22;++n){auto& to=c.trade->partners[n];const auto& from=bridge.partners[n];
        to.quotaUsed=from.quotaUsed;to.relations[bridge.currentFaction].price=from.price;
        to.relations[bridge.currentFaction].previousPrice=from.previousPrice;}
    auto& a=*c.accounting;*c.treasury=originalBuildingAdd32(*c.treasury,bridge.exportIncome);
    *c.treasury=originalBuildingSub32(*c.treasury,bridge.importExpense);
    a.incomeOther=originalBuildingAdd32(a.incomeOther,bridge.exportIncome);
    a.expensesOther=originalBuildingAdd32(a.expensesOther,bridge.importExpense);
    if(a.buckets){a.buckets->exports=originalBuildingAdd32(a.buckets->exports,bridge.exportIncome);
        a.buckets->imports=originalBuildingAdd32(a.buckets->imports,bridge.importExpense);}
    a.income=originalBuildingAdd32(a.incomeOther,originalBuildingAdd32(a.taxReceived,a.taxOther));
    a.expenses=originalBuildingAdd32(a.expensesOther,a.wagesPaid);a.profit=originalBuildingSub32(a.income,a.expenses);
    a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.treasuryForecast=originalBuildingAdd32(a.treasuryStart,a.profit);bridge.changed=false;bridge.exportIncome=0;bridge.importExpense=0;
    return true;
}
// Opt-in diagnostic only. A census records speculative continuations separately
// from normal playback; a failed later stage is still a hard refusal.
struct OriginalRefusalCensusEvent {std::string refusal;uint32_t phase,month,part;};
inline thread_local std::vector<OriginalRefusalCensusEvent>* originalRefusalCensus=nullptr;
//5AD440 B7C projection with no buildings after SAV load. 534E5B->41F400
//creates only byte18=1 objects (41F820->41F350->41F25F),which5AD7AF skips.
//Own river cells are conservatively withheld; a known path proves the exit.
//No distance or full movement mask is published from this partial proof.
inline std::optional<bool> originalCombinedEmptyCityRoadExit(const OriginalCombinedState& city){
    const auto& f=city.figures;if(!city.buildingContext||!city.buildings.empty()||!f.cropBase||!f.activeSide||
        !*f.activeSide||*f.activeSide>228||*f.cropBase!=((228-*f.activeSide)/2)*229||
        !f.buildings||!city.rebuiltMovementTerrain||city.rebuiltMovementTerrain->size()!=51984||f.buildingOwners.size()!=51984||
        std::any_of(f.buildingOwners.begin(),f.buildingOwners.end(),[](uint16_t v){return v!=0;})||
        std::any_of(f.buildings->begin(),f.buildings->end(),[](const auto& e){return e.second.type!=0;})||
        !city.buildingContext->roadEndpoints)return std::nullopt;
    std::vector<uint16_t> masks(51984);const auto& endpoints=*city.buildingContext->roadEndpoints;
    for(unsigned y=0;y<*f.activeSide;++y)for(unsigned x=0;x<*f.activeSide;++x){const size_t cell=*f.cropBase+228*y+x;
        if(cell>=51984)return std::nullopt;const uint32_t t=city.rebuiltMovementTerrain->at(cell),plain=t&0xafffde6f;
        if(t&0x100)continue;
        if(t&0x800){masks[cell]=t&0x40?4:0;continue;}
        if((t&0x80000)||(t&0x10004)==0x10004)continue;
        if((t&0x400)&&(t&0x40)&&!(t&0x800000))masks[cell]=0x100;
        else if(t&0x40)masks[cell]=4;
        else if(t&(0x400|0x20))masks[cell]=0x10;
        else if((t&0x800000)&&(t&0x200)&&!(t&0x400000))masks[cell]=0x400;
        else if(t&0x200)continue;
        else if(t&0x20000)continue; //road-distance / pointer projection not closed
        else if(t&0x10000000)masks[cell]=0x20;
        else if(plain&0x8008)return std::nullopt;
        else if(t&0x10000)continue;
        else if(!plain||((plain&0x80061001)&&(!(plain&0x4000)||(plain&0x1000))))masks[cell]=0x10;
    }
    const int64_t entry=int64_t(*f.cropBase)+endpoints[0]+228*int64_t(endpoints[1]);
    const int64_t exit=int64_t(*f.cropBase)+endpoints[2]+228*int64_t(endpoints[3]);
    if(entry<0||entry>=51984||exit<0||exit>=51984)return std::nullopt;
    const auto distances=originalBuildingRoadDistances(masks,uint32_t(entry));
    return distances?std::make_optional(distances->at(size_t(exit))!=0):std::nullopt;
}
// Checks the ENTIRE phase, including work outside the per-building API.
// 0/49 have no case; empty table cases target4AC4C8.50 tails into4AC650.
inline std::string originalCombinedPhaseBlocker(uint32_t phase){
    switch(phase){
    case 0:case 1:case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:case 11:
    case 12:case 13:case 14:case 15:case 16:case 17:case 18:case 19:case 20:
    case 21:case 22:case 23:case 24:case 25:case 26:case 27:case 28:case 29:case 30:case 31:
    case 32:case 33:case 34:case 35:case 36:case 37:case 38:case 39:case 40:case 41:case 42:
    case 43:case 44:case 45:case 46:case 47:case 49:case 50:return {};
    case 48:return {}; //closed common byte52 countdown; no figure-link consumer
    default:return "unported_city_phase_"+std::to_string(phase)+"_4ac2b0";
    }
}
// Construct the city/building half from the same validated save. Process inputs
// remain caller-owned. In particular no city-clock initial value is supplied here.
inline void originalCombinedBindSavedFlames(OriginalFigureUpdateContext& figures,bool enabled){
    // HYPOTHESIS(saved-flame-animation-from-cell): 42AA5B initializes the
    // unserialized flame animation from a terrain random byte modulo five.
    // Assume its creation cell is the still-stationary saved flame cell.
    if(enabled)for(auto& entry:figures.figures){auto& f=entry.second;
        if(f.alive==1&&f.type==2&&!f.effectAnimation&&f.cell<figures.randomByte.size())
            f.effectAnimation=figures.randomByte[f.cell]%5;}
}
inline std::optional<OriginalCombinedState> originalCombinedSavedState(const OriginalFigureUpdateContext& figures,
    const OriginalBuildingProfile& profile,const std::vector<uint8_t>& payload,size_t terrain,size_t side,
    const OriginalCombinedProcessInputs& process){
    if(payload.size()<2||detail::u16(payload.data())!=19)return std::nullopt;
    const auto inputs=originalBuildingUpdateInputs(payload,profile);
    const auto production=originalBuildingProductionInputs(payload,profile);if(!inputs||!production)return std::nullopt;
    OriginalCombinedState out;out.figures=figures;out.process=process;
    if(process.animalRegistryOrderHypothesis==true)out.figures.animalRegistry=originalFigureAnimalSlots(out.figures);
    originalCombinedBindSavedFlames(out.figures,process.savedFlameAnimationFromCell==true);
    if(process.crtRandom)out.figures.crtRandom=process.crtRandom;
    if(process.soundEffectsEnabled)out.figures.soundEffectsEnabled=process.soundEffectsEnabled;
    if(process.buildingEditMode)out.figures.buildingEditMode=process.buildingEditMode;
    auto footprints=profile.footprints;
    footprints.insert(footprints.end(),profile.monumentUpdateRecords.begin(),profile.monumentUpdateRecords.end());
    for(const auto& object:profile.objectBuildings){OriginalBuildingFootprint f;f.type=object.type;f.slot=object.slot;
        f.size=object.size;f.x=object.x;f.y=object.y;f.recordOffset=object.recordOffset;
        f.imageInputs=OriginalBuildingImageInputs{};f.imageInputs->gridIndex=object.gridIndex;footprints.push_back(f);}
    if(footprints.size()!=inputs->size()||terrain>payload.size()||original_save19::c82ef8+4>payload.size()-terrain)return std::nullopt;
    out.phase=detail::u32(payload.data()+terrain+original_save19::c82ef8);
    if(out.phase>50)return std::nullopt;
    for(const auto& f:footprints){
        auto c=originalBuildingSavedUpdateContext(payload,terrain,side,f,OriginalBuildingUpdateScope::AdmittedTicks,true);
        if(!c||!c->phase||*c->phase>50)return std::nullopt;
        if(!out.buildings.empty()&&out.phase!=*c->phase)return std::nullopt;
        out.phase=*c->phase;
        OriginalBuildingUpdateState state{f,inputs->at(f.slot),std::nullopt};
        // Reuse the figure link's compartment bridge for MultipleCropHold's
        // five framed bays; building and figure phases share these values.
        if(state.inputs.cropBays){if(!out.figures.buildings||!out.figures.buildings->count(f.slot))return std::nullopt;
            out.figures.buildings->at(f.slot).storage=std::vector<OriginalStorageCompartment>(state.inputs.cropBays->begin(),state.inputs.cropBays->end());}
        out.figures.buildingBurning[f.slot]=state.inputs.burning;
        const auto found=production->find(f.slot);if(found!=production->end())state.production=found->second;
        if(!out.buildings.emplace(f.slot,OriginalCombinedBuilding{state,*c}).second)return std::nullopt;
    }
    return out;
}
// 4AD021 clears both road coordinates. With no adjacent road, 518A72
// increments the signed word even on a reload. On the fifth miss an empty
// house enters state 2. An occupied house also needs the departure service.
inline bool originalCombinedVacantHouseRoadMiss(OriginalBuildingUpdateInputs& input,int16_t& failures){
    if(input.residents!=0)return false;
    failures=originalBuildingSignedWord(uint16_t(unsigned(uint16_t(failures))+1));
    input.distance=input.roadX=input.roadY=0;
    if(failures>4)input.alive=2;
    return true;
}
inline bool originalCombinedPendingVacantHouse(const OriginalBuildingUpdateState& state,
    const OriginalBuildingUpdateInputs& input){
    return input.alive==2 && !input.residents && originalBuildingIsHouse(state.building.type) &&
        state.roadFailureCount.value_or(0)>4;
}
// 53EC90 uses the terrain archive's one-cell farmland group after a house is removed.
inline void originalBindVacantHouseGround(OriginalBuildingUpdateContext::ResourceGrowth& growth,const SG3Archive& archive){
    if(growth.imageBases.count(0x602))return;
    size_t base=0;
    if(resolveGroundTileCode(archive,0x602,base)&&base>=200&&base-200<=0x3fff)
        growth.imageBases.emplace(0x602,(3u<<14)|uint32_t(base-200));
}
// 408170 returns an index after the SG loader removes the 200 system
// records. resolveGroundTileCode instead returns the on-disk zero-based index.
// Existing v1/v2 worlds may contain the old untrimmed derived bases; repair
// only exact matches so unrelated or already-correct saved values are kept.
inline bool originalBindResourceImageBases(OriginalBuildingUpdateContext::ResourceGrowth& growth,
    const SG3Archive& archive,bool upgradeExisting=false){
    auto bases=growth.imageBases;
    constexpr uint16_t codes[]={0x620,0x624,0x625,0x627,0x603,0x622,0x626,0x628};
    for(size_t n=0;n<8;++n){const auto code=codes[n];const auto prior=bases.find(code);
        if(upgradeExisting&&prior==bases.end())continue;
        size_t index=0;if(!resolveGroundTileCode(archive,code,index)||index<200||index-200>0x3fff){
            if(upgradeExisting||n<4)return false;continue;}
        const uint32_t correct=(3u<<14)|uint32_t(index-200);
        if(upgradeExisting){const uint32_t old=(3u<<14)|uint32_t(index);
            if(prior->second==old)prior->second=correct;
        }else bases[code]=correct;
    }
    growth.imageBases=std::move(bases);return true;
}
// DATA1024 well 7B5EB4, herbalist 7B6114, clay pit 7BCA9C,
// kiln 7BFC2C, ruin 51C9A0 and music school 7ACEDC
// share +84=51CE50 with towers, stoneworks and smelters. The wrapper
// refreshes road access through 426DF0 and promotes the pending record.
inline bool originalPendingRoadActivation(unsigned type,unsigned alive){
    return alive==3&&(type==35||type==36||type==38||type==40||type==43||type==72||type==124||type==161||type==207||type==211);
}
// A road added while paused can change an existing lodge's entrance
// and connect an existing school before the first scheduled road pass.
// DATA1024 Xia III, first update after extending the school spur.
inline bool originalLoadServiceRoad(unsigned type,unsigned alive){
    return originalPendingRoadActivation(type,alive)||
        (alive==1&&(type==33||type==211));
}
// Complete saved city services are shared, not independently replayed for each
// record. Archive/model inputs are supplied by the caller; no file/environment IO.
inline bool originalCombinedBindBuildingServices(OriginalCombinedState& city,const OriginalBuildingProfile& profile,
    const OriginalFigureProfile& figures,const std::vector<uint8_t>& payload,size_t terrain,size_t side,
    const OriginalSavedGround& ground,const OriginalBuildingScene& scene,const SG3Archive& general,
    const SG3Archive& terrainArchive,const std::string& buildingModels,
    std::optional<std::array<uint32_t,359>> speechCounts=std::nullopt,OriginalSavedTradePlaces* tradePlaces=nullptr){
    if(!city.figures.services)return false;
    OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
    if(!originalBuildingSavedCityContext(payload,side,c)||!originalBuildingSavedNoticeCountdown(payload,terrain,c)||
        !originalBuildingSavedHookContext(payload,terrain,c)||!ground.valid()||!scene.accepted)return false;
    // During SAV load, 534F5F calls 5DC860. For food IDs with an existing
    // resource flag, 5DC9A7 includes the ID and 5DCA39 sets its food flag.
    // Other resource classifications still use the bounded warehouse path.
    for(size_t resource=1;resource<c.warehouseFoodFlags->size();++resource)
        if(c.warehouseResourceFlags->at(resource))c.warehouseFoodFlags->at(resource)=1;
    c.phase=city.phase;c.monthPart=detail::u32(payload.data()+terrain+original_save19::c82ef0);
    c.cycle=detail::u32(payload.data()+terrain+original_save19::c82ef4);c.month=detail::u32(payload.data()+side-176);
    c.formations=originalBuildingSavedFormations(payload,terrain);c.figureModels=city.figures.models;
    c.goodsRecords=originalBuildingSavedGoodsRecords(payload,figures.end);
    city.annualOffers=originalBuildingSavedAnnualOffers(payload,figures.end);if(!city.annualOffers)return false;
    city.scenarioMessages=originalBuildingSavedScenarioMessages(payload,side);if(!city.scenarioMessages)return false;
    const auto missionIndex=originalSavedMissionIndex(payload,side);
    city.activeGoals=missionIndex?originalSavedActiveGoals(payload,*missionIndex):std::nullopt;
    if(profile.status==OriginalBuildingStatus::Complete)c.monumentRegistry=profile.monuments; //otherwise monument goals refuse
    c.houseTaxModel=originalFigureHouseModelColumn(buildingModels,18);c.houseModelCapacity=originalFigureHouseCapacities(buildingModels);
    c.houses=originalBuildingHouseCapacityInputs(payload,profile);c.employmentModel=parseOriginalBuildingEmployment(buildingModels);
    c.religion=originalBuildingSavedReligion(payload,side);
    const auto empire=originalBuildingSavedEmpireStates(payload,figures.end,&c,true,tradePlaces);
    if(!c.formations||!c.goodsRecords||!c.houseTaxModel||!c.houseModelCapacity||!c.houses||!c.employmentModel||!c.religion||!empire)return false;
    c.figureSpeechCounters=originalBuildingSavedSpeechCounters(payload,terrain);
    c.figureSpeechCounts=speechCounts;
    const auto difficulty=originalFigureSavedDifficulty(payload,side);if(!difficulty)return false;
    c.buildingModels=originalBuildingModels(buildingModels,*difficulty);if(!c.buildingModels)return false;
    c.houseModels=originalBuildingHouseModels(buildingModels,*difficulty);if(!c.houseModels||!c.cycleTail)return false;
    c.evolutionDisabled=city.figures.buildingEditMode;c.forceHouseEvolution=city.process.forceHouseEvolution;
    c.sentimentHypotheses=city.process.sentimentHypotheses;
    c.partnerEventHypotheses=city.process.partnerEventHypotheses;
    c.monthlyRolloverHypotheses=city.process.monthlyRolloverHypotheses;
    c.inactiveHouseRegistryHypothesis=city.process.inactiveHouseRegistryHypothesis;
    c.landTraderDispatch=city.process.landTraderDispatch;
    city.figures.traderStationGoodsHypothesis=city.process.landTraderDispatch;
    city.figures.traderExportLimitHypothesis=city.process.traderExportLimitHypothesis;
    city.figures.stationPartialReturnHypothesis=city.process.stationPartialReturnHypothesis;
    city.figures.stallFoodPickupEmptyHypothesis=city.process.stallFoodPickupEmptyHypothesis;
    city.figures.wellRankedReturn=city.process.wellRankedReturn;
    city.figures.house6RoadVirtualHypothesis=city.process.house6RoadVirtualHypothesis;
    city.figures.traderScenarioNetworkMode=city.process.schedulerGate16;
    c.stationNetworkMode=city.process.schedulerGate16;
    c.cycleTail->alternateMode=city.process.alternateMode;c.cycleTail->cropQuality=ground.state.gEAC3F0;c.cycleTail->waterMode=ground.waterMode;
    c.effectDecayCounter=city.process.effectDecayCounter;c.effectGrid=city.figures.services->serviceGrid;
    c.wallClock=city.process.wallClock;c.cropDispatchModel=city.process.cropDispatchModel;c.cropDispatchRadius=city.process.cropDispatchRadius;
    if(city.process.freshFigureHeapZero)c.freshFigureHeapZero=city.process.freshFigureHeapZero;
    c.stallSuppliers=true;c.monthlyServices=true;c.additionalWalkers=true;c.industryCarts=true;
    c.disasters.emplace();c.disasters->freeBuildingSlots=originalBuildingSavedInactiveSlots(payload,profile);
    if(!c.disasters->freeBuildingSlots||!originalBuildingSavedDisasterContext(payload,terrain,c))return false;
    c.disasters->destroyedSlotUnreservedHypothesis=city.process.destroyedSlotUnreservedHypothesis;
    c.disasters->effectPlacementCulled=city.process.effectPlacementCulled;
    c.disasters->visualEffectCount=city.process.visualEffectCount;c.disasters->windDirection=city.process.windDirection;
    c.cycleTail->previousHealthRating=city.process.previousHealthRating;
    size_t ruinIndex=0;if(!resolveGroundTileCode(terrainArchive,0x612,ruinIndex))return false;
    c.disasters->ruinImageBase=(3u<<14)|uint32_t(ruinIndex);
    c.cropServices=city.figures.crops;c.cropFestival=originalBuildingSavedCropFestival(payload);
    // HYPOTHESIS(harvest-festival-static): Festival4's saved harvest mode
    // stays unchanged during replay; strict callers can withhold it.
    c.harvestFestivalDeity=originalBuildingSavedHarvestFestival(payload);
    c.harvestYieldHostRounding=true;
    if(!originalBuildingSavedTradeContext(payload,side,c))return false;
    if(side>=28&&side<=payload.size()&&payload.size()-side>=810){
        const auto* scenario=payload.data()+side-28;
        // 52D466/476 restore Scenario6 +344/+346, the sea entrance.
        c.trade->seaEntry=std::array<int16_t,2>{detail::i16(scenario+834),detail::i16(scenario+836)};
    }
    c.terrainOwners=ground.owner;c.terrainRandom=ground.state.randomByte;
    c.statistics->empireState=*empire;c.statistics->religionBonusEnabled=city.process.religionBonusEnabled;
    c.religion->previousRating=city.process.religionPreviousRating;c.religion->selected=city.process.religionSelected;
    c.cityEmployment->shortageNotice=city.process.shortageNotice;c.cityEmployment->unemploymentNotice=city.process.unemploymentNotice;
    c.serviceCoverage=city.process.serviceCoverage;if(city.process.migrantSpacing)c.labor->spacing=*city.process.migrantSpacing;
    if(city.process.producerTail&&city.process.staffedProducerTail){c.buildingTotals.emplace();
        std::copy(city.process.producerTail->begin(),city.process.producerTail->end(),c.buildingTotals->producers.begin()+30);
        std::copy(city.process.staffedProducerTail->begin(),city.process.staffedProducerTail->end(),c.buildingTotals->staffedProducers.begin()+30);}
    c.scenarioFigurePlacementCheck=city.process.scenarioFigurePlacementCheck;
    c.labor->populationNotices=std::array<bool,10>{};
    for(unsigned n=0;n<10;++n)c.labor->populationNotices->at(n)=payload.at(terrain+1363680+n)!=0; //53153A
    c.buildingInputs.emplace();c.buildings.emplace();c.productionInputs.emplace();
    c.poolRoadAccess.emplace();c.poolRoadReachable.emplace();c.poolRoadSelected.emplace();c.storageRoadStatus.emplace();c.poolHookRoadAccess.emplace();
    c.highestBuildingSlot=0;c.buildingRegistrySize=4000;c.highestEverBuildingSlot=city.process.highestEverBuildingSlot;
    //Highest-ever is not restored; phase10 requires its explicit caller value.
    c.cropBase=city.figures.cropBase;c.activeSide=city.figures.activeSide;c.terrain=city.figures.terrain;
    c.movement=city.figures.passability;c.roadNetworks=city.figures.roadNetworks;
    c.roadRefreshOrdinaryExit=false;
    std::optional<OriginalBuildingRoadInputs> roads;
    if(c.movement&&c.cropBase&&c.activeSide&&c.roadEndpoints){
        const int entry=int(*c.cropBase)+c.roadEndpoints->at(0)+228*c.roadEndpoints->at(1);
        const auto distance=entry>=0?originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):std::nullopt;
        const auto ranked=originalBuildingRankedRoadNetworks(c.roadNetworks);
        if(distance&&ranked){roads.emplace();roads->cropBase=*c.cropBase;roads->terrain=scene.rebuiltMovementTerrain;
            roads->distance=*distance;roads->owners=ground.owner;roads->networks=c.roadNetworks;roads->rankedNetworks=*ranked;roads->ownerTypes=profile.slotTypes;
            for(const auto& e:city.buildings){const auto& stall=e.second.state;
                if(stall.building.type!=71||!stall.inputs.parentSlot)continue;
                const auto parent=city.buildings.find(*stall.inputs.parentSlot);if(parent==city.buildings.end())continue;
                const auto& market=parent->second.state.building;
                if((market.type!=59&&market.type!=60)||!market.imageInputs||!market.imageInputs->marketOrientation||*market.imageInputs->marketOrientation>1)continue;
                const uint32_t origin=*c.cropBase+market.x+228u*market.y;
                const bool rotated=*market.imageInputs->marketOrientation!=0;const unsigned far=market.type==60?5:3;
                roads->stallMarketEntrances[e.first]={origin+(rotated?3u:684u),origin+(rotated?3u+228u*far:684u+far)};}
            const int exit=int(*c.cropBase)+c.roadEndpoints->at(2)+228*c.roadEndpoints->at(3);
            c.roadRefreshOrdinaryExit=exit>=0&&exit<51984&&distance->at(size_t(exit))!=0;}}
    for(auto& e:city.buildings){auto& b=e.second;const auto& f=b.state.building;
        const bool loadMonument=(f.type==83||f.type==94)&&(b.state.inputs.alive==1||b.state.inputs.alive==3);
        // Warehouse54 directly dispatches 426DF0 at +84. Unlike the
        // 51CE50 tower/smelter wrapper it returns the road result; 426DF0
        // itself does not promote its alive byte.
        const bool loadWarehouse=f.type==54 && b.state.inputs.alive==3;
        const bool loadRoad=loadMonument || loadWarehouse || originalLoadServiceRoad(f.type,b.state.inputs.alive);
        if(loadRoad&&!roads)return false;
        c.buildings->emplace(e.first,f);
        if(b.state.production)c.productionInputs->emplace(e.first,*b.state.production);
        *c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(e.first));
        b.context.unavailable=originalBuildingSavedUnavailable(payload,side,b.state.inputs.output);
        const auto required=c.employmentModel->find(f.type);if(required!=c.employmentModel->end())b.context.requiredWorkers=required->second;
        if(b.state.production)b.context.festivalProductionBoost=originalBuildingSavedProductionBoost(payload,f.type);
        if(roads){auto access=f.type==59||f.type==60||originalMarketStallType(f.type)?
                originalBuildingMultipartRoadAccess(f,profile,*roads,b.state.inputs.parentSlot):
                originalBuildingIsHouse(f.type)?originalBuildingHouseRoadAccess(f,*roads):originalBuildingRoadAccess(f,*roads);
            const auto adjacent=originalBuildingHouseRoadAccess(f,*roads,false);
            if(!access && originalBuildingIsHouse(f.type) && adjacent && !adjacent->selected){
                // A failed perimeter search leaves the caller's repair output untouched.
                const auto body=originalBuildingCommon5Offset(payload,f.recordOffset,profile.slotTypes[f.slot]);
                if(!body||!city.figures.buildings||!city.figures.buildings->count(f.slot))return false;
                b.state.roadFailureCount=detail::i16(payload.data()+*body+35); // 427DBF -> +28
                auto& input=b.state.inputs;
                if(!originalCombinedVacantHouseRoadMiss(input,*b.state.roadFailureCount))return false;
                auto& link=city.figures.buildings->at(f.slot);
                link.alive=input.alive;link.roadDistance=link.roadX=link.roadY=0;
                access=adjacent;
            }
            if(!access)return false;
            // House +84=518A50 publishes an adjacent entrance on an
            // empty new plot without writing an industrial network. Keep
            // the existing five-miss removal path for disconnected lots.
            const bool connectPlot=originalBuildingIsHouse(f.type)&&b.state.inputs.alive==3&&
                !b.state.inputs.residents&&access->selected&&access->distance;
            if(loadRoad||connectPlot){
                // SAV post-load 534EBA -> 4ACFC0 -> virtual +84 = 426DF0
                // clears road coordinates before the probe; 426DFD clears distance.
                if(!city.figures.buildings)return false;
                const auto found=city.figures.buildings->find(e.first);
                if(found==city.figures.buildings->end())return false;
                auto& input=b.state.inputs;auto& link=found->second;
                // 4271A4 writes state one for the previously bound load
                // paths. 426DF0 leaves the warehouse state untouched.
                if(!loadWarehouse)link.alive=input.alive=1;
                link.roadDistance=input.distance=originalBuildingSignedWord(access->distance);
                link.roadX=input.roadX=access->x;link.roadY=input.roadY=access->y;
                if(access->selected&&!connectPlot){
                    if(!access->network)return false;
                    link.category=input.network=*access->network;
                }
            }
            c.poolRoadAccess->emplace(e.first,*access);c.poolRoadReachable->emplace(e.first,access->distance!=0);
            // HYPOTHESIS(crop-hold-road-exit-stable): the cached adjacent exit
            // remains valid during playback; strict contexts may omit it.
            if((originalBuildingIsHouse(f.type)||originalCropHold(f.type))&&adjacent)city.figures.workerRoadExits.emplace(e.first,
                adjacent->selected?std::make_optional(std::make_pair(adjacent->x,adjacent->y)):std::nullopt);
            if(adjacent){c.poolRoadSelected->emplace(e.first,adjacent->selected);c.poolHookRoadAccess->emplace(e.first,*adjacent);}
            if(f.type==53||f.type==54||f.type==58){if(!adjacent)return false;uint8_t status=adjacent->selected?1:0;
                if(!status&&f.type==53){auto wider=f;wider.size=5;const auto fallback=originalBuildingHouseRoadAccess(wider,*roads,false);if(!fallback)return false;if(fallback->selected)status=2;}
                // 5D3D6B retries +EC with the model size (3 for type 54).
                if(!status&&f.type==54&&f.size!=3){
                    auto model=f;model.size=3;
                    const auto fallback=originalBuildingHouseRoadAccess(model,*roads,false);
                    if(!fallback)return false;
                    if(fallback->selected)status=2;
                }
                c.storageRoadStatus->emplace(e.first,status);
            }
            if(loadWarehouse){
                if(!c.goodsRecords||!adjacent)return false;
                auto& link=city.figures.buildings->at(f.slot);
                // Load calls 5D3CB0 then 4ACC40. An active goods record sets
                // +48 from the perimeter road query before 428C40 promotes
                // the pending building through +BC independently of its road.
                for(size_t slot=1;slot<c.goodsRecords->size();++slot){
                    const auto& goods=c.goodsRecords->at(slot);
                    if(goods.alive&&size_t(goods.owner)==f.slot){
                        link.roadAccess=b.state.inputs.available=c.storageRoadStatus->at(f.slot);
                        break;
                    }
                }
                link.alive=b.state.inputs.alive=1;
            }
        }
        c.buildingInputs->emplace(e.first,b.state.inputs);
    }
    c.resourceGrowth.emplace();auto& growth=*c.resourceGrowth;growth.surface=ground.state;growth.surface.image=scene.surface.image;
    growth.surface.subTile=scene.surface.subTile;growth.owners=ground.owner;
    if(!originalBindResourceImageBases(growth,terrainArchive))return false;
    if(general.imageIndex.size()<=0x35||general.imageIndex[0x35]<201)return false;
    if(std::any_of(city.buildings.begin(),city.buildings.end(),[](const auto& b){return b.second.state.roadFailureCount.has_value();}))
        originalBindVacantHouseGround(growth,terrainArchive);
    c.irrigation.emplace();c.irrigation->image=scene.surface.image;c.irrigation->subTile=scene.surface.subTile;
    c.irrigation->owners=ground.owner;c.irrigation->ownerTypes=profile.slotTypes;c.irrigation->baseImage=(2u<<14)|uint32_t(general.imageIndex[0x35]-201);
    for(const auto& e:city.buildings)if(e.second.state.building.type==57)return false; //524360 registry needs its source descriptor
    //The post-pass registry is the complete building slot vector (413B40(1)).
    // The post-pass adapter reads the current buildings and the decoded monument rows.
    city.postFigureRegistry.resize(profile.parsedRecords);
    for(size_t n=0;n<profile.parsedRecords;++n){auto& o=city.postFigureRegistry[n];o.type0x14=int16_t(profile.slotTypes.at(n));}
    city.figures.migrationRoadEndpoints=c.roadEndpoints;
    // 52FDA0's 42D790 read resets the registry date (5178A0); with arg2 0,
    // as in the local 42E827/533F31/5349BD opens, 533E71 then recounts it at
    // the restored C82EF8/C82EF0/C82EEC/D623FC date.
    if(c.phase&&c.monthPart&&c.month&&c.elapsedYears)originalBuildingHouseRegistryPopulation(c,*c.phase,originalBuildingAcceptingHousePopulation(c));
    city.rebuiltMovementTerrain=scene.rebuiltMovementTerrain;city.buildingContext=std::move(c);return true;
}
// Figure links are canonical for the fields figures can write. Bridge their
// overlapping common5/data1 fields before another building operation or publish.
// Wire positions are427430/517410/51C3A0, shared with the existing link readers.
inline std::string originalCombinedSyncBuildings(OriginalCombinedState& city){
    if(city.buildingContext){auto& delta=city.figures.harvestProductionDelta;
        if(delta)for(const auto& item:*delta){if(item.first>=36)return "harvest_production_resource";
            auto& count=city.buildingContext->dispatchedProduction[item.first];count=originalBuildingAdd32(count,originalBuildingI32(item.second));}
        delta.reset();}
    for(auto& entry:city.buildings){auto& s=entry.second.state;
        if(!city.figures.buildings||!city.figures.buildings->count(entry.first))return "combined_building_link_required";
        auto& link=city.figures.buildings->at(entry.first);
        // Common+4E is one word: 4CD6F0 extinguishes it, and 4271D0
        // subsequently tests that same word for employment eligibility.
        // The figure map is authoritative after the ordered pass, including
        // old checkpoints whose separate input aliases had diverged.
        const auto fire=city.figures.buildingBurning.find(entry.first);
        if(fire!=city.figures.buildingBurning.end()){
            s.inputs.burning=s.inputs.suppression=fire->second;link.suppress=fire->second;
            if(s.building.animationInputs)s.building.animationInputs->suppress=fire->second;
        }
        s.building.type=link.type;s.inputs.alive=link.alive;
        if(link.type>=2&&link.type<18){s.inputs.model=link.houseModel;s.inputs.residents=link.residents;s.inputs.free=link.freeSlots;}
        s.inputs.distance=link.roadDistance;s.inputs.roadX=link.roadX;s.inputs.roadY=link.roadY;
        s.inputs.migrant=link.worker;s.inputs.workers=link.workers;s.inputs.upgrade=link.upgrade;
        s.inputs.primaryFigure=link.primaryFigure;s.inputs.word30=link.stallSupplier;
        if(link.canalCampWorkers)s.inputs.supplierStatus=*link.canalCampWorkers;
        s.inputs.fireRisk=link.fireRisk;s.inputs.damageRisk=link.damageRisk;s.inputs.watchRisk=link.watchRisk;
        s.inputs.houseInUse=link.accepting;s.inputs.stock=link.industryInput;s.inputs.direction=link.roamDirection;
        s.inputs.operational=link.serviceCount;s.inputs.enabled=link.destinationEnabled;
        s.inputs.output=link.outputResource;s.inputs.available=link.roadAccess;s.inputs.network=link.category;
        if(link.type<2||link.type>=18)s.inputs.model=link.traderFaction;
        if(s.building.animationInputs){s.building.animationInputs->workers=link.workers;
            if(link.type==125)s.building.animationInputs->stock=link.industryInput;}
        if(s.building.imageInputs){if(link.type>=2&&link.type<18){s.building.imageInputs->word20=link.residents;
                if(link.laborDisabled)s.building.imageInputs->houseByte3c=*link.laborDisabled;}
            if(link.storage&&link.type!=193)s.building.imageInputs->compartments=link.storage;}
        if(s.production){s.production->workers=link.workers;s.production->primaryStock=link.industryInput;
            s.production->secondaryStock=link.hunterReturnGoods;s.production->operational=link.serviceCount;
            s.production->enabled=link.destinationEnabled;}
        // 0x4CFEEC writes the Fishing Quay's +0x40 word; the raft keeps that
        // one-shot write in its link.  Consume it here so a later sync cannot
        // replay a finished load over the quay's own word.
        if(link.raftLoad&&s.building.type==31&&s.production){
            const uint16_t value=uint16_t(*link.raftLoad);
            s.production->industry[0]=uint8_t(value);s.production->industry[1]=uint8_t(value>>8);
            city.figures.buildings->at(entry.first).raftLoad.reset();}
        if(s.inputs.industry&&link.cropDelivery){originalBuildingSetCropFlags(s.inputs,link.cropDelivery->flags);
            if(link.cropDelivery->progress){const auto value=uint16_t(*link.cropDelivery->progress);s.inputs.industry->at(0)=uint8_t(value);s.inputs.industry->at(1)=uint8_t(value>>8);
                if(s.building.imageInputs)s.building.imageInputs->cropWord4=*link.cropDelivery->progress;}
            if(link.cropDelivery->monthly)for(unsigned n=0;n<12;++n){const auto value=uint16_t(link.cropDelivery->monthly->at(n));
                s.inputs.industry->at(2+2*n)=uint8_t(value);s.inputs.industry->at(3+2*n)=uint8_t(value>>8);}}
        if(s.inputs.cropBays){if(!link.storage||link.storage->size()!=5)return "combined_crop_bays_required";
            std::copy(link.storage->begin(),link.storage->end(),s.inputs.cropBays->begin());}
        if(s.inputs.cropWorkers){if(link.harvestFarmers)s.inputs.cropWorkers->at(0)=*link.harvestFarmers;
            if(link.suppliers)s.inputs.cropWorkers->at(1)=*link.suppliers;}
        if(s.inputs.hookIndustry){auto& data=*s.inputs.hookIndustry;
            if(link.delegatedCount)data.at(0x5c-4)=*link.delegatedCount;
            if(link.quarryCartCount)data.at(0x5d-4)=*link.quarryCartCount;
            if((link.type==71||link.type==75)&&link.entertainment)for(unsigned n=0;n<3;++n)data.at(0x5d-4+n)=link.entertainment->at(n);
            if(link.type==53||link.type==54||link.type==58||link.type==59||link.type==60||link.type==71||link.type==124||link.type==125||originalCropHold(link.type))
                for(unsigned n=0;n<2;++n){const uint16_t id=uint16_t(link.secondaryFigures[n]);data.at(0x6a-4+2*n)=uint8_t(id);data.at(0x6b-4+2*n)=uint8_t(id>>8);}}
        if(!s.inputs.house)continue;
        if(!link.religion||!link.entertainment||!link.herbalist||!link.waterService||!link.houseGoods||!link.foodQuality)
            return "shared_house_service_fields_required";
        auto& h=*s.inputs.house;
        if(link.taxService){s.inputs.byte52=link.taxService->at(0);h.at(54)=link.taxService->at(1);}
        if(link.laborDisabled)h.at(55)=*link.laborDisabled;
        for(unsigned n=0;n<4;++n)h.at(13-4+n)=link.religion->at(n);
        if(!originalHouseGoodsToPayload(h,*link.houseGoods))return "shared_house_goods_payload_required";
        for(unsigned n=0;n<3;++n)h.at((n==2?45:42+n)-4)=link.entertainment->at(n);
        if(link.acupuncture)h.at(41-4)=*link.acupuncture;
        h.at(44-4)=*link.herbalist;h.at(49-4)=link.waterService->at(0);h.at(51-4)=link.waterService->at(1);
        h.at(53-4)=*link.foodQuality;
    }
    return {};
}
// 578C90 phase-one table, for view zero and phase-zero/one neighbors.
// The random byte is read at the part origin for the two equal neighbors.
inline std::optional<unsigned> originalCanalPhaseOneVariant(int positive,int negative,bool vertical,uint8_t random){
    if(positive<0 || positive>1 || negative<0 || negative>1)return std::nullopt;
    if(!positive && !negative)return 10;
    if(positive && negative)return (vertical?4u:7u)+(random&1u);
    if(positive)return vertical?0u:1u;
    return vertical?2u:3u;
}
// 566B30 -> 571090 -> 563FD0 redraws the changed part and nearby
// completed parts. HYPOTHESIS(canal-adjacent-phase-redraw): for the bounded
// straight phase-zero/one plan, only the two adjacent completed parts need
// new image stamps. At N=901 the original changes 16 cells of part 11 and
// then 16 of part 12. Other neighbor arrangements remain unverified.
// Validate the whole set before publishing any writes.
inline bool originalCombinedCanalPhaseRedraw(OriginalCombinedState& city,
    const OriginalFigureUpdateContext& before,const OriginalFigureUpdateContext& after){
    if(!city.canalWork || !before.buildings || !after.buildings)return true;
    auto& c=*city.buildingContext;
    if(!c.monumentRegistry || !c.resourceGrowth || !after.cropBase)return false;
    std::optional<size_t> changed;int changedPhase=-1;
    for(const auto& row:*c.monumentRegistry){
        const auto old=before.buildings->find(row.slot),now=after.buildings->find(row.slot);
        if(old==before.buildings->end() || now==after.buildings->end() ||
           !old->second.canalConstruction || !now->second.canalConstruction)continue;
        const int phase=now->second.canalConstruction->phase;
        if(old->second.canalConstruction->phase==phase)continue;
        if(changed || row.type!=83 || row.phase<0 || row.phase>2 || phase!=row.phase+1)return false;
        changed=row.slot;changedPhase=phase;
    }
    if(!changed)return true;
    auto& surface=c.resourceGrowth->surface;
    if(surface.image.size()!=51984 || surface.draw.size()!=51984 || surface.subTile.size()!=51984 || surface.randomByte.size()!=51984 ||
       (c.irrigation && c.irrigation->image.size()!=51984))return false;
    const auto changedBuilding=city.buildings.find(*changed);if(changedBuilding==city.buildings.end())return false;
    const auto& changedFoot=changedBuilding->second.state.building;
    if(changedPhase==3){
        // HYPOTHESIS(stone-mason-phase-three-stamp): 566B30 -> 571090 -> 563FD0
        // restamps the completed part with the installed phase-three group.
        // Terrain, movement masks and the road strip stay with the stage-three
        // batch pass. Neighbors do not change because they were already past
        // phase 2 when this part completed.
        if(!city.canalWork->completedImageBase || !city.canalWork->phaseThreePlan)return false;
        int orientation=-1;
        for(const auto& row:*c.monumentRegistry)if(row.slot==*changed){orientation=row.orientation;break;}
        if(orientation<0||orientation>1||!changedFoot.size||changedFoot.size>6 ||
           unsigned(changedFoot.x)+changedFoot.size>228 || unsigned(changedFoot.y)+changedFoot.size>228)return false;
        const size_t origin=size_t(*after.cropBase)+size_t(changedFoot.y)*228+changedFoot.x;
        if(origin>=51984 || origin%228+changedFoot.size>228 ||
           origin+size_t(changedFoot.size-1)*228+changedFoot.size>51984)return false;
        const uint32_t image=*city.canalWork->completedImageBase+((orientation&1)?0u:1u);
        for(unsigned y=0;y<changedFoot.size;++y)for(unsigned x=0;x<changedFoot.size;++x){
            const size_t cell=origin+y*228+x;
            surface.image[cell]=image;
            surface.subTile[cell]=uint8_t((surface.subTile[cell]&0xe0)|(changedFoot.size-1));
            surface.draw[cell]=uint8_t(x+8*y+(x==0&&y==changedFoot.size-1?0x40:0));
            if(c.irrigation)c.irrigation->image[cell]=image;
        }
        for(auto& row:*c.monumentRegistry)if(row.slot==*changed){++row.phase;break;}
        ++city.canalWork->redraws;
        return true;
    }
    if(!city.canalWork->isolatedPhaseOneImage || (*city.canalWork->isolatedPhaseOneImage&0x3fff)<10)return false;
    struct Stamp {size_t origin;unsigned size;uint32_t image;};std::vector<Stamp> stamps;
    for(const auto& row:*c.monumentRegistry){
        if(row.type!=83)return false;
        const auto building=city.buildings.find(row.slot);if(building==city.buildings.end())return false;
        const auto& f=building->second.state.building;
        if(!f.size || f.size>6 || !f.imageInputs || row.orientation>1 ||
           unsigned(f.x)+f.size>228 || unsigned(f.y)+f.size>228)return false;
        const int dx=int(f.x)-int(changedFoot.x),dy=int(f.y)-int(changedFoot.y);
        if(row.slot!=*changed && !((std::abs(dx)==f.size && !dy)||(!dx && std::abs(dy)==f.size)))continue;
        const auto current=after.buildings->find(row.slot);
        if(current==after.buildings->end() || !current->second.canalConstruction)return false;
        if(current->second.canalConstruction->phase==0)continue;
        const int phase=current->second.canalConstruction->phase;
        if(phase!=1&&phase!=2)return false;
        const bool vertical=row.orientation!=0;int positive=phase,negative=phase;bool havePositive=false,haveNegative=false;
        for(const auto& neighbor:*c.monumentRegistry){
            const auto b=city.buildings.find(neighbor.slot);if(b==city.buildings.end())return false;
            const auto& n=b->second.state.building;
            const int nx=int(n.x)-int(f.x),ny=int(n.y)-int(f.y);
            const bool pos=vertical?(!nx && ny==-int(f.size)):(nx==int(f.size) && !ny);
            const bool neg=vertical?(!nx && ny==int(f.size)):(nx==-int(f.size) && !ny);
            if(!pos && !neg)continue;
            const auto link=after.buildings->find(neighbor.slot);
            if(link==after.buildings->end() || !link->second.canalConstruction)return false;
            int& target=pos?positive:negative;bool& seen=pos?havePositive:haveNegative;
            if(seen)return false;seen=true;target=link->second.canalConstruction->phase;
        }
        const size_t origin=size_t(*after.cropBase)+size_t(f.y)*228+f.x;
        if(origin>=51984 || origin%228+f.size>228 || origin+size_t(f.size-1)*228+f.size>51984)return false;
        // HYPOTHESIS(canal-second-phase-redraw): 578C90 uses the same
        // relative-neighbor table for phase 2, with installed group C09.
        if(phase==1){if(positive<0||negative<0||positive>2||negative>2)return false;
            positive=std::min(positive,1);negative=std::min(negative,1);}
        else {if(positive<1||negative<1||positive>2||negative>2||!city.canalWork->phaseTwoImageBase)return false;
            --positive;--negative;}
        auto variant=originalCanalPhaseOneVariant(positive,negative,vertical,surface.randomByte[origin]);
        if(!variant)return false;
        // 578EA8[0] jumps directly to the epilogue at 578E85, preserving the C09 base in EAX.
        if(phase==2&&*variant==10&&!vertical)*variant=11;
        const uint32_t base=phase==1?*city.canalWork->isolatedPhaseOneImage-10:*city.canalWork->phaseTwoImageBase;
        stamps.push_back({origin,f.size,base+*variant});
    }
    if(stamps.empty())return false;
    for(const auto& stamp:stamps)for(unsigned y=0;y<stamp.size;++y)for(unsigned x=0;x<stamp.size;++x){
        const size_t cell=stamp.origin+y*228+x;surface.image[cell]=stamp.image;
        surface.subTile[cell]=uint8_t((surface.subTile[cell]&0xe0)|(stamp.size-1));
        surface.draw[cell]=uint8_t(x+8*y+(x==0&&y==stamp.size-1?0x40:0));
        if(c.irrigation)c.irrigation->image[cell]=stamp.image;
    }
    for(auto& row:*c.monumentRegistry)if(row.slot==*changed){++row.phase;break;}
    ++city.canalWork->redraws;
    return true;
}
// 57392F/5739D1/573A74 select the palace phase images.
inline bool originalCombinedPalacePhaseRedraw(OriginalCombinedState& city,
    const OriginalFigureUpdateContext& before,OriginalFigureUpdateContext& after){
    if(!city.palaceWork||!before.buildings||!after.buildings)return true;
    auto& work=*city.palaceWork;if(!city.buildingContext||!city.buildingContext->monumentRegistry)return false;
    auto& c=*city.buildingContext;std::vector<size_t> changed;
    for(const auto& row:*c.monumentRegistry){const auto old=before.buildings->find(row.slot);const auto now=after.buildings->find(row.slot);
        if(old==before.buildings->end()||now==after.buildings->end()||!old->second.canalConstruction||!now->second.canalConstruction)continue;
        if(old->second.canalConstruction->phase==now->second.canalConstruction->phase)continue;
        if(row.part<0||old->second.canalConstruction->phase!=row.phase||
           now->second.canalConstruction->phase!=row.phase+1||row.phase>6||
           (c.monumentRegistry->front().stage<5&&row.phase>=1&&now->second.canalConstruction->palaceRedrawDelay!=(row.phase>=4?50:30)))return false;
        changed.push_back(row.slot);}
    if(changed.empty())return true;
    if(c.monumentRegistry->front().stage>=5&&c.monumentRegistry->front().stage<=13){
        const int stage=c.monumentRegistry->front().stage;const bool causeway=stage==13;
        const size_t bodyIndex=causeway?77:(stage&1)?67:73;
        const int phase=causeway?c.monumentRegistry->at(bodyIndex).phase:(stage-5)/2;
        if(causeway&&(phase<0||phase>2))return false;
        if(changed.size()!=1||changed.front()!=c.monumentRegistry->front().slot+bodyIndex||!work.bodyPhaseOneImage||
           !work.foundationPositions||work.foundationPositions->size()!=153||!c.resourceGrowth||!after.cropBase||
           after.view>6||(after.view&1))return false;
        auto& rows=*c.monumentRegistry;auto& row=rows[bodyIndex];const auto building=city.buildings.find(row.slot);
        if(row.phase!=phase||row.orientation>3||building==city.buildings.end()||building->second.state.building.size!=2)return false;
        auto& surface=c.resourceGrowth->surface;
        if(surface.image.size()!=51984||surface.draw.size()!=51984||surface.subTile.size()!=51984||surface.terrain.size()!=51984||
           (c.irrigation&&c.irrigation->image.size()!=51984))return false;
        const auto pos=work.foundationPositions->at(bodyIndex);if(!causeway&&pos>=8)return false;
        const unsigned rotated=(unsigned(pos)+16-unsigned(after.view)-2*unsigned(row.orientation))%8;
        const unsigned view=(unsigned(after.view)+8-2*unsigned(row.orientation))%8;
        unsigned offset=32;
        if(rotated==1)offset=(view==0||view==4)?19:3;
        else if(rotated==2)offset=18;
        else if(rotated==3)offset=(view==0||view==4)?17:2;
        else if(rotated==4)offset=1;
        else if(rotated==5)offset=(view==0||view==4)?16:0;
        if(causeway)offset=(view==0||view==4?39u:36u)+unsigned(phase+1);
        else if(offset!=32)offset+=unsigned(phase)*4;
        const auto& foot=building->second.state.building;const size_t origin=*after.cropBase+size_t(foot.y)*228+foot.x;
        for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t at=origin+y*228+x;if(at>=51984||
            ((surface.terrain[at]&0x938727d0u)|8u)!=surface.terrain[at])return false;}
        const unsigned anchorX=after.view>=4?1:0,anchorY=(after.view==0||after.view==6)?1:0;
        for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t at=origin+y*228+x;
            surface.image[at]=*work.bodyPhaseOneImage+offset;surface.subTile[at]=uint8_t((surface.subTile[at]&0xe0)|1);
            surface.draw[at]=uint8_t(x+8*y+((x==anchorX&&y==anchorY)?0x40:0));
            if(c.irrigation)c.irrigation->image[at]=surface.image[at];}
        ++row.phase;work.timberBalances.erase(row.slot);
        if(after.palaceTimberBalances)after.palaceTimberBalances->erase(row.slot);
        ++city.resourceRedraws;return true;
    }
    if(!work.foundationPositions||work.foundationPositions->size()!=153||!work.foundationPhaseOneImages||
       !c.resourceGrowth||!after.cropBase||after.view>6||(after.view&1))return false;
    auto& rows=*c.monumentRegistry;auto& surface=c.resourceGrowth->surface;
    if(surface.image.size()!=51984||surface.draw.size()!=51984||surface.subTile.size()!=51984||
       (c.irrigation&&c.irrigation->image.size()!=51984))return false;
    struct Stamp{size_t slot,cell,row;uint32_t image;int phase;};std::vector<Stamp> stamps;
    for(size_t slot:changed){const auto row=std::find_if(rows.begin(),rows.end(),[slot](const auto& r){return r.slot==slot;});
        const auto building=city.buildings.find(slot);if(row==rows.end()||building==city.buildings.end())return false;
        const auto& foot=building->second.state.building;if(foot.size!=1||row->orientation>3)return false;
        const auto position=work.foundationPositions->at(size_t(row->part));
        const size_t cell=*after.cropBase+size_t(foot.x)+size_t(foot.y)*228;if(cell>=51984)return false;
        uint32_t image=0;
        if(rows.front().stage==15){if(row->phase!=0||row->part<85||row->part>88||position>=8||!work.finalStepImage)return false;
            const unsigned rotated=(unsigned(position)+8-unsigned(after.view)-2*unsigned(row->orientation))%8;
            const bool entrance=row->part==85||row->part==87;unsigned offset=0;
            if(rotated==0||rotated==4)offset=entrance?4:5;
            else if(rotated==2||rotated==6)offset=entrance?2:3;else return false;
            image=*work.finalStepImage+offset;
        }else if(row->phase==0){if(position>=8)return false;
            const unsigned rotated=(unsigned(position)+8-unsigned(after.view)-2*unsigned(row->orientation))%8;
            image=work.foundationPhaseOneImages->at(position%2?0:1)+rotated/2;
        }else{const auto& images=row->phase==1?work.stageOnePhaseTwoImages:
                row->phase==2?work.stageOnePhaseThreeImages:
                row->phase==3?work.stageTwoPhaseFourImages:
                row->phase==4?work.stageThreePhaseFiveImages:
                row->phase==5?work.stageThreePhaseSixImages:work.stageFourPhaseSevenImages;
            if(!images||position>8)return false;
            if(position==8){if(surface.randomByte.size()!=51984)return false;
                image=images->at(2)+surface.randomByte[cell]%3+(row->phase==6?11:0);
            }else{const unsigned rotated=(unsigned(position)+8-unsigned(after.view)-2*unsigned(row->orientation))%8;
                image=images->at(position%2?0:1)+rotated/2+(row->phase==6?11:0);}}
        stamps.push_back({slot,cell,size_t(row-rows.begin()),image,row->phase+1});}
    for(const auto& stamp:stamps){surface.image[stamp.cell]=stamp.image;surface.draw[stamp.cell]=0x40;
        surface.subTile[stamp.cell]&=0xe0;if(c.irrigation)c.irrigation->image[stamp.cell]=stamp.image;
        rows[stamp.row].phase=stamp.phase;if(stamp.phase==1||stamp.phase==4){work.timberBalances.erase(stamp.slot);
            if(after.palaceTimberBalances)after.palaceTimberBalances->erase(stamp.slot);}}
    return true;
}
inline bool originalCombinedQuarryRedraw(OriginalCombinedState& city,const OriginalFigureUpdateContext& after){
    if(!after.quarryExtractions||after.quarryExtractions->empty())return true;
    if(!city.buildingContext||!city.buildingContext->resourceGrowth||!after.activeSide)return false;
    auto& c=*city.buildingContext;auto& growth=*c.resourceGrowth;auto surface=growth.surface;
    for(const auto& [x,y]:*after.quarryExtractions){const auto next=originalQuarryRedraw(surface,*after.activeSide,x,y,growth.imageBases);
        if(!next)return false;surface=*next;}
    growth.surface=std::move(surface);
    if(c.irrigation){c.irrigation->image=growth.surface.image;c.irrigation->subTile=growth.surface.subTile;}
    city.resourceRedraws+=unsigned(after.quarryExtractions->size());return true;
}
// 4D38C7 clears the growth byte before 4BC6A0 redraws the same tree.
inline bool originalCombinedTreeRedraw(OriginalCombinedState& city,const OriginalFigureUpdateContext& after){
    if(!after.treeExtractions||after.treeExtractions->empty())return true;
    if(!city.buildingContext||!city.buildingContext->resourceGrowth)return false;
    auto& c=*city.buildingContext;auto& g=*c.resourceGrowth;auto s=g.surface;
    auto irrigation=c.irrigation;
    if(s.roadDistance.size()!=51984||s.terrain.size()!=51984||s.image.size()!=51984||
       s.randomByte.size()!=51984||g.owners.size()!=51984)return false;
    for(size_t cell:*after.treeExtractions){if(cell>=51984)return false;s.roadDistance[cell]=0;
        const uint32_t flags=s.terrain[cell];if(flags&0xc064)continue;
        if(flags&0x100){unsigned neighbors=0;for(int d:{-228,-227,1,229,228,227,-1,-229}){
                const int64_t at=int64_t(cell)+d;if(at<0||at>=51984)return false;
                neighbors+=(s.terrain[size_t(at)]&0x100)!=0;}if(neighbors==8)continue;}
        if(g.owners[cell]||!(flags&1)||(flags&0x80000))continue;
        const auto base=g.imageBases.find(0x627);if(base==g.imageBases.end())return false;
        s.image[cell]=base->second+(s.randomByte[cell]&7);
        if(irrigation){if(irrigation->image.size()!=51984)return false;irrigation->image[cell]=s.image[cell];}
    }
    g.surface=std::move(s);c.irrigation=std::move(irrigation);
    city.resourceRedraws+=unsigned(after.treeExtractions->size());return true;
}
//4AC78F -> 4EB850 rebuilds monthly incoming reservations from active figures.
// HYPOTHESIS(monthly-kiln-reservations): types 43 and 47 use only the main-input
// count in this path. Extend the other +D8/+DC target classes after tracing
// their virtual predicates; their existing reservation state is retained.
inline void originalCombinedRebuildKilnReservations(OriginalBuildingUpdateContext& c){
    if(!c.buildingLinks||!c.figures)return;
    for(auto& entry:*c.buildingLinks)if((entry.second.type==43||entry.second.type==44||entry.second.type==47||entry.second.type==125||entry.second.type==219||entry.second.type==226||originalDynastyWorkshopInput(entry.second.type))&&(entry.second.alive==1||entry.second.alive==3)){
        auto& kiln=entry.second;kiln.incomingFigures=0;kiln.incomingAmount=0;
        for(const auto& figure:*c.figures)if(figure.alive&&figure.amount&&figure.delivery==int(entry.first))
            kiln.incomingFigures=originalFigureWord(int(kiln.incomingFigures)+1);
    }
}
// 556379 and 5D6744 select at most one get cart per hook.
inline OriginalBuildingUpdateBlocker originalCombinedStorageGet(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,const CityStockpiles& foodHolds={}){
    auto& b=c.buildingLinks->at(s.building.slot);
    if(!c.movement||!c.cropBase||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MissingContext;
    const auto selected=originalWarehouseGetSource(*c.buildingLinks,*c.goods,*c.movement,*c.cropBase,s.building.slot,false,0,foodHolds);
    if(!selected)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    const auto resource=selected->first;if(!resource)return OriginalBuildingUpdateBlocker::None;
    const auto alternate=originalWarehouseGetSource(*c.buildingLinks,*c.goods,*c.movement,*c.cropBase,s.building.slot,false,1,foodHolds);
    if(!alternate)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    int stock=0;for(const auto& bay:*b.storage)if(bay.resource==resource)stock+=int(bay.amount);
    const int limit=c.goods->policies[*b.storagePolicy].limit[resource];
    const unsigned wanted=(alternate->first!=resource||stock*100/limit<50)?2:1;
    const unsigned off=0x6c-4;
    const unsigned n=s.inputs.primaryFigure?1:0;
    if(n&&(wanted<2||detail::i16(s.inputs.hookIndustry->data()+off)))return OriginalBuildingUpdateBlocker::None;
    {
        const auto id=originalBuildingAllocateService(c,21,s.inputs.faction,s.inputs.roadX,s.inputs.roadY,4);
        if(!id)return OriginalBuildingUpdateBlocker::MissingContext;if(!*id)return OriginalBuildingUpdateBlocker::None;
        const unsigned requested=n?alternate->first:resource;
        auto& cart=c.figures->at(*id);cart.owner=int16_t(s.building.slot);cart.action=requested==25?14:6;cart.resource=uint8_t(requested);
        if(!n){s.inputs.primaryFigure=int16_t(*id);b.primaryFigure=int16_t(*id);}
        else {s.inputs.hookIndustry->at(off)=uint8_t(*id);s.inputs.hookIndustry->at(off+1)=uint8_t(*id>>8);b.secondaryFigures[1]=int16_t(*id);}}
    return OriginalBuildingUpdateBlocker::None;
}
// HYPOTHESIS(lacquerware-maker-delivery): type 44 shares the kiln supplier path with resource 14.
// HYPOTHESIS(weaver-warehouse-delivery): type 47 inherits the traced kiln
// supplier path with resource 12; compare a real original delivery.
//5D63C0->5D5DB0 industrial supplier search. Warehouse+1A8
//is416B00 (common+18 network);5F2060 reserves100 per incoming cart before
//5D5EE6 compares networks.5D6461..6540 creates type22 and withdraws stock.
inline OriginalBuildingUpdateBlocker originalCombinedWarehouseHook(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c){
    if(!c.buildingLinks||!c.buildingInputs||!c.goods||!c.employmentModel||!c.employmentModel->count(54)||!s.inputs.hookIndustry)
        return OriginalBuildingUpdateBlocker::MissingContext;
    auto& b=c.buildingLinks->at(s.building.slot);if(!b.storage)return OriginalBuildingUpdateBlocker::MissingContext;
    const int required=s.inputs.laborDisabled?0:c.employmentModel->at(54),percent=required>0?s.inputs.workers*100/required:0;
    const int16_t exporter=detail::i16(s.inputs.hookIndustry->data()+0x6a-4);
    if(!exporter&&percent){bool mismatch=false;c.storageSupplierMismatch[s.building.slot]=0;
        for(const auto& e:*c.buildingInputs){const auto& target=e.second;const auto& link=c.buildingLinks->at(e.first);
            if((target.alive!=1&&target.alive!=3)||!target.workers||!target.enabled||(link.type!=43&&link.type!=44&&link.type!=47&&link.type!=125&&link.type!=219&&link.type!=226&&!originalDynastyWorkshopInput(link.type)))continue;
            for(const auto& bay:*b.storage){const unsigned raw=bay.resource;
                if(raw>=29||!originalFigureIndustryTakes(link,raw)||!bay.amount||c.goods->unavailable[raw])continue;
                const int stock=link.type==42&&raw==18?link.hunterReturnGoods:target.stock;
                const int capacity=int(originalFigureIndustryCapacity(link.type));
                if(stock>capacity-100||(link.incomingFigures>0&&capacity-link.incomingFigures*100-stock<=0))continue;
                if(link.category==b.category){
                    //19 and22 share constructor speech254 and identical common
                    //fields/table groups84E798;the API19 gate admits that common
                    //constructor,then5D6476 supplies22 before its caller writes.
                    const auto slot=originalBuildingAllocateService(c,19,s.inputs.faction,s.inputs.roadX,s.inputs.roadY,4);
                    if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
                    if(*slot){auto& figure=c.figures->at(*slot);figure.type=22;figure.action=6;figure.owner=int16_t(s.building.slot);figure.subtype=uint8_t(raw);
                        unsigned amount=0;for(const auto& item:*b.storage)if(item.resource==raw)amount+=item.amount;
                        figure.amount=originalFigureWord(int(std::min(400u,amount)));figure.action=(raw==10||raw==18||raw==20)?10:(raw==14||raw==27)?11:6; // 4D6A40 bulk; 4D6A00 selects lacquer and paper companion carts.
                        const auto remaining=originalFigureStorageWithdraw(b,raw,unsigned(figure.amount),true,*c.goods);
                        if(!remaining||*remaining)return OriginalBuildingUpdateBlocker::MissingContext;
                        s.inputs.hookIndustry->at(0x6a-4)=uint8_t(*slot);s.inputs.hookIndustry->at(0x6b-4)=uint8_t(*slot>>8);
                        if(s.building.imageInputs)s.building.imageInputs->compartments=b.storage;}
                    const auto output=originalBuildingStorageExport(b,*c.goods,percent,true);
                    if(!output)return OriginalBuildingUpdateBlocker::MissingContext;
                    return *output>=0?OriginalBuildingUpdateBlocker::BuildingVirtual20:OriginalBuildingUpdateBlocker::None;}
                mismatch=true;}}
        c.storageSupplierMismatch[s.building.slot]=mismatch?1:0;}
    const auto output=originalBuildingStorageExport(b,*c.goods,percent,true);if(!output)return OriginalBuildingUpdateBlocker::MissingContext;
    if(*output==0)return originalCombinedStorageGet(s,c);
    if(*output>0)return OriginalBuildingUpdateBlocker::BuildingVirtual20;return OriginalBuildingUpdateBlocker::None;
}
// 556379..5564B0 uses the same 5D4B10 and 5D3DC0 selection as
// the warehouse. HYPOTHESIS(warehouse-get-registry) applies to mills too.
inline OriginalBuildingUpdateBlocker originalCombinedGranaryGet(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,const CityStockpiles& foodHolds={}){
    if(!c.buildingLinks||!c.goods||!c.movement||!c.cropBase||!c.employmentModel||!c.employmentModel->count(53)||!s.inputs.hookIndustry)
        return OriginalBuildingUpdateBlocker::MissingContext;
    auto& b=c.buildingLinks->at(s.building.slot);
    const int required=s.inputs.laborDisabled?0:c.employmentModel->at(53);
    const int percent=required>0?s.inputs.workers*100/required:0;
    const auto output=originalBuildingStorageExport(b,*c.goods,percent,true);
    if(!output)return OriginalBuildingUpdateBlocker::MissingContext;
    if(*output!=0)return *output>0?OriginalBuildingUpdateBlocker::BuildingVirtual20:OriginalBuildingUpdateBlocker::None;
    return originalCombinedStorageGet(s,c,foodHolds);
}
inline bool originalCombinedCanalWaiting(const OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts,bool allowEligible=false);
// An explicit caller exclusion affects only per-record phase31 hooks. The
// default remains the full strict pass; native v8 retains its labelled v6
// Hunter economy while admitting the separate Well/house runtime.
// HYPOTHESIS(vacant-house-farmland-removal): 428DA5 clears the owned
// footprint through 4B7870, then 53E870 redraws the surrounding rectangle.
// Admit only the dry single-tile farm branch observed on the Qin site.
inline OriginalBuildingUpdateBlocker originalCombinedRemoveVacantFarmHouse(OriginalBuildingUpdateState& state,
    OriginalBuildingUpdateContext& c){
    const auto refused=OriginalBuildingUpdateBlocker::UnclosedPhase;
    const auto& b=state.building;
    if(!originalCombinedPendingVacantHouse(state,state.inputs)||b.size!=2||!b.imageInputs||
       !c.resourceGrowth||!c.irrigation||!c.disasters||!c.houses||!c.terrain||!c.terrainOwners||
       !c.movement||!c.cropBase||!c.activeSide)return refused;
    auto& growth=*c.resourceGrowth;
    const auto base=growth.imageBases.find(0x602);
    if(base==growth.imageBases.end()||!growth.surface.valid()||growth.owners.size()!=51984||
       c.terrain->size()!=51984||c.terrainOwners->size()!=51984||c.movement->cells.size()!=51984||
       c.irrigation->image.size()!=51984||c.irrigation->owners.size()!=51984)return refused;
    if(b.x+2>*c.activeSide||b.y+2>*c.activeSide ||
       uint64_t(*c.cropBase)+228u*b.y+b.x!=b.imageInputs->gridIndex)return refused;
    auto& surface=growth.surface;
    const size_t origin=b.imageInputs->gridIndex;
    std::array<size_t,4> cells{origin,origin+1,origin+228,origin+229};
    for(auto cell:cells){
        if(cell>=51984||c.terrain->at(cell)!=0x88||c.terrainOwners->at(cell)!=b.slot ||
           surface.terrain[cell]!=0x88||(surface.feature[cell]&~1u)!=0)return refused;
    }
    // Compute all selectors on the cleared rectangle before publishing a tile.
    auto cleared=surface;
    for(auto cell:cells)cleared.terrain[cell]=0x80;
    std::array<uint32_t,4> images{};
    for(size_t k=0;k<cells.size();++k){
        auto request=groundCodeRequest(cleared,cells[k]);request.subTile&=0xe0;
        const auto tile=selectGroundTileCode(request);
        if(!tile.known||tile.block||tile.code!=0x602)return refused;
        images[k]=base->second+tile.variant;
    }
    for(size_t k=0;k<cells.size();++k){
        const auto cell=cells[k];
        c.terrain->at(cell)=surface.terrain[cell]=0x80;
        surface.image[cell]=c.irrigation->image[cell]=images[k];
        surface.subTile[cell]&=0xe0;surface.draw[cell]=0x40;
        c.terrainOwners->at(cell)=growth.owners[cell]=c.irrigation->owners[cell]=0;
        c.movement->cells[cell]=0x10;
    }
    state.inputs.alive=0;c.houses->erase(b.slot);
    c.disasters->destroyedBuildings.push_back(b.slot);
    return OriginalBuildingUpdateBlocker::None;
}
// HYPOTHESIS(canal-goal-tracked-progress): the figure service and monument
// registry describe the same admitted construction state at a goal check.
// The queue scan has stricter timing requirements than this read-only check.
inline bool originalPalaceFoundationBound(const OriginalPalaceWork& work,
    const std::vector<OriginalBuildingMonumentRecord>& rows){
    if(rows.size()!=153||!rows.front().slot||rows.front().slot>4000-153||
       rows.front().stage<0||rows.front().stage>16||
       work.timberParts.empty()||work.timberParts.size()+work.automaticParts.size()!=128)return false;
    size_t timber=0,automatic=0;
    for(size_t i=0;i<rows.size();++i){
        const auto& part=rows[i];
        if(part.type!=82||part.slot!=rows.front().slot+i||part.identity!=part.slot||
           part.part!=int(i)||part.phase<0||
           (rows.front().stage>=5&&i>=89?(part.phase!=9999&&part.phase!=7):
            part.phase>(rows.front().stage>=4?7:rows.front().stage==3?6:rows.front().stage==2?4:rows.front().stage==1?3:1))||
           part.stage!=(i==0?rows.front().stage:0)||(part.state!=1&&part.state!=3))return false;
        if(i>=64&&i<=88)continue;
        if(timber<work.timberParts.size()&&work.timberParts[timber]==part.slot)++timber;
        else if(automatic<work.automaticParts.size()&&work.automaticParts[automatic]==part.slot)++automatic;
        else return false;
    }
    if(rows.front().stage>=5&&std::any_of(rows.begin()+89,rows.end(),[&](const auto& row){return row.phase!=rows[89].phase;}))return false;
    if(timber!=work.timberParts.size()||automatic!=work.automaticParts.size())return false;
    const bool timberDone=std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
        return rows.at(slot-rows.front().slot).phase>=1;});
    const bool anyAutoDone=std::any_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){
        return rows.at(slot-rows.front().slot).phase>=1;});
    const bool allAutoDone=std::all_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){
        return rows.at(slot-rows.front().slot).phase>=1;});
    if((anyAutoDone&&(!allAutoDone||!timberDone))||(rows.front().stage>=1&&(!timberDone||!allAutoDone)))return false;
    if(rows.front().stage==15||rows.front().stage==16){
        if(rows[89].phase!=9999||!std::all_of(rows.begin(),rows.begin()+64,[](const auto& row){return row.phase==7;})||
           !std::all_of(rows.begin()+64,rows.begin()+76,[](const auto& row){return row.phase==4;})||
           !std::all_of(rows.begin()+76,rows.begin()+79,[](const auto& row){return row.phase==3;})||
           !std::all_of(rows.begin()+79,rows.begin()+85,[](const auto& row){return row.phase==1;})||
           (work.stageFourJobs&&!work.stageFourJobs->empty())||(work.stageOneJobs&&!work.stageOneJobs->empty())||
           !work.stageOneTravel.empty()||!work.stageOneActive.empty())return false;
        const size_t first=rows.front().slot+85;std::vector<size_t> all=work.timberQueue;std::set<size_t> carts;
        for(const auto& order:work.timberOrders){if(!order.cart||!order.warehouse||order.parts.empty()||
            !carts.insert(order.cart).second)return false;all.insert(all.end(),order.parts.begin(),order.parts.end());}
        for(const auto& entry:work.timberBalances){const size_t part=entry.first;const auto balance=entry.second;
            if(part<first||part>=first+4||balance<=0||balance>25)return false;
            if(balance==25)all.push_back(part);else if(std::none_of(work.timberOrders.begin(),work.timberOrders.end(),[part](const auto& order){
                return std::find(order.parts.begin(),order.parts.end(),part)!=order.parts.end();}))return false;}
        for(size_t n=85;n<89;++n){if(rows[n].phase==1)all.push_back(rows[n].slot);else if(rows[n].phase!=0||rows.front().stage==16)return false;}
        if(rows.front().stage==16&&(!work.timberQueue.empty()||!work.timberOrders.empty()||!work.timberBalances.empty()||
           !work.carpenterTravel.empty()||!work.carpenterActive.empty()||(work.timberJobs&&!work.timberJobs->empty())))return false;
        if(all.empty()&&work.carpenterTravel.empty()&&work.carpenterActive.empty()&&(!work.timberJobs||work.timberJobs->empty()))return true;
        std::sort(all.begin(),all.end());if(all!=std::vector<size_t>{first,first+1,first+2,first+3})return false;
        if(work.timberJobs)for(size_t part:*work.timberJobs)if(!work.timberBalances.count(part)||work.timberBalances.at(part)!=25)return false;
        for(const auto& [worker,part]:work.carpenterTravel)if(!worker||worker>=2000||!work.timberJobs||
            std::find(work.timberJobs->begin(),work.timberJobs->end(),part)==work.timberJobs->end())return false;
        for(const auto& [worker,part]:work.carpenterActive)if(!worker||worker>=2000||work.carpenterTravel.count(worker)||
            !work.timberBalances.count(part)||work.timberBalances.at(part)!=25||(work.timberJobs&&
            std::find(work.timberJobs->begin(),work.timberJobs->end(),part)!=work.timberJobs->end()))return false;
        return true;
    }
    if(rows.front().stage==14){
        const int courtyard=rows[79].phase;
        return rows[89].phase==9999&&work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
            (!work.timberJobs||work.timberJobs->empty())&&work.carpenterTravel.empty()&&work.carpenterActive.empty()&&
            (!work.stageOneJobs||work.stageOneJobs->empty())&&work.stageOneTravel.empty()&&work.stageOneActive.empty()&&
            std::all_of(rows.begin(),rows.begin()+64,[](const auto& row){return row.phase==7;})&&
            std::all_of(rows.begin()+64,rows.begin()+76,[](const auto& row){return row.phase==4;})&&
            std::all_of(rows.begin()+76,rows.begin()+79,[](const auto& row){return row.phase==3;})&&
            (courtyard==0||courtyard==1)&&
            std::all_of(rows.begin()+79,rows.begin()+85,[courtyard](const auto& row){return row.phase==courtyard;})&&
            std::all_of(rows.begin()+85,rows.begin()+89,[](const auto& row){return row.phase==0;});
    }
    if(rows.front().stage==13&&rows[89].phase==9999){
        const int phase=rows[77].phase,companion=rows[76].phase;const size_t body=rows.front().slot+77;
        if(phase<0||phase>3||companion<0||companion>phase||phase-companion>1||rows[78].phase!=companion||
           !std::all_of(rows.begin(),rows.begin()+64,[](const auto& row){return row.phase==7;})||
           !std::all_of(rows.begin()+64,rows.begin()+76,[](const auto& row){return row.phase==4;})||
           !std::all_of(rows.begin()+79,rows.begin()+89,[](const auto& row){return row.phase==0;})||
           !work.timberQueue.empty()||work.timberOrders.size()>1||work.timberBalances.size()>1||
           work.carpenterTravel.size()>1||work.carpenterActive.size()>1||(!work.carpenterTravel.empty()&&!work.carpenterActive.empty())||
           (work.stageFourJobs&&!work.stageFourJobs->empty())||(work.stageOneJobs&&!work.stageOneJobs->empty())||
           !work.stageOneTravel.empty()||!work.stageOneActive.empty())return false;
        if(!work.timberOrders.empty()){const auto& order=work.timberOrders.front();if(phase>=3||!order.cart||!order.warehouse||order.parts!=std::vector<size_t>{body})return false;}
        const auto balance=work.timberBalances.find(body);const int required=phase==2?25:400;
        if(!work.timberBalances.empty()&&(phase>=3||balance==work.timberBalances.end()||balance->second<=0||balance->second>required))return false;
        if(companion<phase&&(!work.timberOrders.empty()||!work.timberBalances.empty()||
           (work.timberJobs&&!work.timberJobs->empty())||!work.carpenterTravel.empty()||!work.carpenterActive.empty()))return false;
        if(work.timberJobs&&!work.timberJobs->empty()&&(*work.timberJobs!=std::vector<size_t>{body}||
           balance==work.timberBalances.end()||balance->second!=required))return false;
        for(const auto& [worker,part]:work.carpenterTravel)if(!worker||worker>=2000||part!=body||
            !work.timberJobs||*work.timberJobs!=std::vector<size_t>{body})return false;
        for(const auto& [worker,part]:work.carpenterActive)if(!worker||worker>=2000||part!=body||
            (work.timberJobs&&!work.timberJobs->empty())||balance==work.timberBalances.end()||balance->second!=required)return false;
        return true;
    }
    if(rows.front().stage>=5&&rows.front().stage<=12&&rows[89].phase==9999){
        const int stage=rows.front().stage,phase=(stage-5)/2;const bool left=(stage&1)!=0;
        const int required=phase==3?50:400;
        const size_t bodyIndex=left?67:73,body=rows.front().slot+bodyIndex;
        if(!work.timberQueue.empty()||work.timberOrders.size()>1||work.carpenterTravel.size()>1||work.carpenterActive.size()>1||
           (!work.carpenterTravel.empty()&&!work.carpenterActive.empty())||
           (work.stageFourJobs&&!work.stageFourJobs->empty())||(work.stageOneJobs&&!work.stageOneJobs->empty())||
           !work.stageOneTravel.empty()||!work.stageOneActive.empty()||(rows.at(bodyIndex).phase!=phase&&rows.at(bodyIndex).phase!=phase+1)||work.timberBalances.size()>1)return false;
        for(size_t n=0;n<64;++n)if(rows[n].phase!=7)return false;
        const size_t other=left?70:64;const int otherPhase=phase+(left?0:1);
        if(!std::all_of(rows.begin()+other,rows.begin()+other+6,[otherPhase](const auto& row){return row.phase==otherPhase;}))return false;
        const size_t group=bodyIndex-3;
        const int companionPhase=rows[group].phase;if((companionPhase!=phase&&companionPhase!=phase+1)||companionPhase>rows[bodyIndex].phase)return false;
        for(size_t n=group;n<group+6;++n)if(n!=bodyIndex&&rows[n].phase!=companionPhase)return false;
        if(!std::all_of(rows.begin()+76,rows.begin()+89,[](const auto& row){return row.phase==0;}))return false;
        if(!work.timberOrders.empty()){const auto& order=work.timberOrders.front();
            if(!order.cart||!order.warehouse||order.parts!=std::vector<size_t>{body})return false;}
        const auto balance=work.timberBalances.find(body);
        if(!work.timberBalances.empty()&&(balance==work.timberBalances.end()||balance->second<=0||balance->second>required))return false;
        if(rows.at(bodyIndex).phase==phase+1&&(!work.timberOrders.empty()||!work.timberBalances.empty()||
           !work.carpenterTravel.empty()||!work.carpenterActive.empty()||(work.timberJobs&&!work.timberJobs->empty())))return false;
        if(work.timberJobs&&!work.timberJobs->empty()&&
           (*work.timberJobs!=std::vector<size_t>{body}||balance==work.timberBalances.end()||balance->second!=required))return false;
        for(const auto& [worker,part]:work.carpenterTravel)if(!worker||worker>=2000||part!=body||
            !work.timberJobs||*work.timberJobs!=std::vector<size_t>{body})return false;
        for(const auto& [worker,part]:work.carpenterActive)if(!worker||worker>=2000||part!=body||
            (work.timberJobs&&!work.timberJobs->empty())||balance==work.timberBalances.end()||balance->second!=required)return false;
        return true;
    }
    if(rows.front().stage==4){
        if(!work.timberQueue.empty()||!work.timberOrders.empty()||!work.timberBalances.empty()||
           (work.timberJobs&&!work.timberJobs->empty())||(work.stageOneJobs&&!work.stageOneJobs->empty())||
           !work.stageOneTravel.empty()||!work.stageOneActive.empty())return false;
        if(!work.stageFourJobs)return work.carpenterTravel.empty()&&work.carpenterActive.empty()&&
            std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){return rows.at(slot-rows.front().slot).phase==6;});
        auto all=*work.stageFourJobs;std::set<size_t> workers;
        for(const auto& [worker,part]:work.carpenterTravel)if(!worker||worker>=2000||!workers.insert(worker).second||
            std::find(work.stageFourJobs->begin(),work.stageFourJobs->end(),part)==work.stageFourJobs->end())return false;
        for(const auto& [worker,part]:work.carpenterActive){if(!worker||worker>=2000||!workers.insert(worker).second||
            std::find(work.stageFourJobs->begin(),work.stageFourJobs->end(),part)!=work.stageFourJobs->end()||
            part<rows.front().slot||part>=rows.front().slot+rows.size()||rows.at(part-rows.front().slot).phase!=6)return false;
            all.push_back(part);}
        for(size_t part:work.timberParts)if(rows.at(part-rows.front().slot).phase==7)all.push_back(part);
        for(size_t part:*work.stageFourJobs)if(part<rows.front().slot||part>=rows.front().slot+rows.size()||
            rows.at(part-rows.front().slot).phase!=6)return false;
        return all.size()==work.timberParts.size()&&std::is_permutation(all.begin(),all.end(),work.timberParts.begin());
    }
    const bool idle=work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
       work.carpenterTravel.empty()&&work.carpenterActive.empty()&&(!work.timberJobs||work.timberJobs->empty())&&
       work.stageOneTravel.empty()&&work.stageOneActive.empty();
    if(idle&&(!work.stageOneJobs||work.stageOneJobs->empty())&&
       (rows.front().stage!=2||std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
           return rows.at(slot-rows.front().slot).phase==3;})))return true;
    auto all=work.timberQueue;std::set<size_t> carts;
    const int completedPhase=rows.front().stage>=2?4:1;
    for(const auto& row:rows)if(row.phase>=completedPhase&&std::find(work.timberParts.begin(),work.timberParts.end(),row.slot)!=work.timberParts.end())all.push_back(row.slot);
    for(const auto& order:work.timberOrders){
        if(!order.cart||!order.warehouse||order.parts.empty()||order.parts.size()>16||
           !carts.insert(order.cart).second)return false;
        all.insert(all.end(),order.parts.begin(),order.parts.end());
    }
    for(const auto& [part,balance]:work.timberBalances){
        if(balance<=0||balance>25||std::find(work.timberParts.begin(),work.timberParts.end(),part)==work.timberParts.end())return false;
        if(balance==25)all.push_back(part);
        else {const size_t slot=part;if(std::none_of(work.timberOrders.begin(),work.timberOrders.end(),[slot](const auto& order){
            return std::find(order.parts.begin(),order.parts.end(),slot)!=order.parts.end();}))return false;}
    }
    for(const auto& [worker,part]:work.carpenterTravel){
        if(!worker||worker>=2000||!work.timberJobs||
           std::find(work.timberJobs->begin(),work.timberJobs->end(),part)==work.timberJobs->end())return false;
    }
    for(const auto& [worker,part]:work.carpenterActive){
        if(!worker||worker>=2000||work.carpenterTravel.count(worker)||!work.timberBalances.count(part)||
           work.timberBalances.at(part)!=25||(work.timberJobs&&
           std::find(work.timberJobs->begin(),work.timberJobs->end(),part)!=work.timberJobs->end()))return false;
    }
    const int laborFirst=rows.front().stage==3?4:1;
    if(work.stageOneJobs){std::set<size_t> seen;
        for(size_t job:*work.stageOneJobs)if(!seen.insert(job).second||job<rows.front().slot||
            job>=rows.front().slot+rows.size()||(rows.at(job-rows.front().slot).phase<laborFirst||rows.at(job-rows.front().slot).phase>laborFirst+1)||
            (job-rows.front().slot>=64&&job-rows.front().slot<=88))return false;}
    for(const auto& [worker,part]:work.stageOneTravel)if(!worker||worker>=2000||!work.stageOneJobs||
        part<rows.front().slot||part>=rows.front().slot+rows.size()||
        (rows.at(part-rows.front().slot).phase<laborFirst||rows.at(part-rows.front().slot).phase>laborFirst+2)||(part-rows.front().slot>=64&&part-rows.front().slot<=88))return false;
    for(const auto& [worker,part]:work.stageOneActive)if(!worker||worker>=2000||work.stageOneTravel.count(worker)||
        !work.stageOneJobs||part<rows.front().slot||part>=rows.front().slot+rows.size()||
        (rows.at(part-rows.front().slot).phase<laborFirst||rows.at(part-rows.front().slot).phase>laborFirst+1)||
        (part-rows.front().slot>=64&&part-rows.front().slot<=88)||
        std::find(work.stageOneJobs->begin(),work.stageOneJobs->end(),part)!=work.stageOneJobs->end())return false;
    if(work.timberJobs){std::set<size_t> seen;
        for(size_t job:*work.timberJobs)if(!seen.insert(job).second||!work.timberBalances.count(job)||
            work.timberBalances.at(job)!=25)return false;}
    return all.size()==timber&&std::is_permutation(all.begin(),all.end(),work.timberParts.begin());
}
inline std::optional<uint32_t> originalCombinedTrackedCanal(const OriginalCombinedState& city){
    if(!city.canalWork || !city.buildingContext || !city.buildingContext->monumentRegistry ||
       !city.buildingContext->monumentDefinitions || !city.figures.buildings)return std::nullopt;
    const auto& parts=*city.buildingContext->monumentRegistry;
    const auto defs=city.buildingContext->monumentDefinitions->find(83);
    if(parts.empty() || parts.size()!=city.canalWork->plannedParts ||
       defs==city.buildingContext->monumentDefinitions->end() || defs->second.size()!=parts.size())return std::nullopt;
    const size_t main=parts.front().slot;if(!main || main>=4000 || parts.size()>4000-main)return std::nullopt;
    const int stage=parts.front().stage;
    const auto& work=*city.canalWork;
    if(stage<0||stage>4||(stage>=1&&!work.phaseOnePlan)||(stage>=2&&!work.containersBound)||
       (stage>=3&&(!work.phaseTwoPlan||!work.phaseThreePlan))||(stage==4&&!work.phaseFourPlan))return std::nullopt;
    for(size_t i=0;i<parts.size();++i){
        const auto& part=parts[i];const auto b=city.buildings.find(part.slot);
        const auto f=city.figures.buildings->find(part.slot);
        if(defs->second[i]!=9 || part.type!=83 || part.slot!=main+i || part.part!=int(i) ||
           part.identity!=part.slot || part.phase<stage || part.phase>stage+1 || part.stage!=(i==0?stage:0) ||
           b==city.buildings.end() || b->second.state.building.type!=83 ||
           b->second.state.inputs.identity!=part.slot || b->second.state.inputs.model!=int(i) ||
           (b->second.state.inputs.alive!=1 && b->second.state.inputs.alive!=3) ||
           f==city.figures.buildings->end() || !f->second.canalConstruction ||
           f->second.canalConstruction->phase!=part.phase||
           (stage==2&&!f->second.canalConstruction->materialBalance)||
           (stage>=3&&(part.phase!=parts.front().phase||part.phase>4)))return std::nullopt;
    }
    return uint32_t(main);
}
inline std::string originalCombinedBuildingPhase(OriginalCombinedState& city,const std::set<size_t>& excludedLocalHooks={}){
    const auto blocker=originalCombinedPhaseBlocker(city.phase);if(!blocker.empty())return blocker;
    //Empty cases are dispatch targets4AC4C8;9 calls40FC20, a RET.
    const bool empty=city.phase==0||city.phase==2||city.phase==9||city.phase==14||city.phase==15||city.phase==19||
        city.phase==26||city.phase==34||city.phase==41||city.phase==42||city.phase==46||city.phase==49;
    if(!city.buildingContext){if(empty)return {};return "combined_shared_building_context_required";}
    auto& c=*city.buildingContext;auto& f=city.figures;
    c.createdFigureRecords.clear();c.removedFigureRecords.clear();c.allocationEvents.clear();const size_t allocatedBefore=c.allocatedFigures.size();
    const auto sync=originalCombinedSyncBuildings(city);if(!sync.empty())return sync;
    c.phase=city.phase;c.figureServices=f.services;c.buildingLinks=f.buildings;c.goods=f.goods;c.figures.emplace();c.figureStationary.emplace();
    if(c.trade&&f.empireTraders)for(size_t n=0;n<c.trade->partners.size();++n)c.trade->partners[n].traders=f.empireTraders->at(n).figures;
    c.figureOrdinals.clear(); //54CC60 writes only when called, not on intervening phases
    for(const auto& e:f.figures){if(e.first!=c.figures->size())return "combined_ordered_figure_pool_required";
        c.figures->push_back(e.second);c.figureStationary->operator[](e.first)=e.second.formationStationary;}
    c.figureModels=f.models;c.figureCellHeads=f.cellHeads;c.freeFigureSlots=f.freeSlots;c.highestFigureSlot=f.highestLiveSlot;
    c.crtRandom=f.crtRandom;c.crtRandomCalls=f.crtRandomCalls;c.soundEnabled=f.soundEffectsEnabled;
    if(f.speechCounters)c.figureSpeechCounters=f.speechCounters;
    if(c.disasters){c.disasters->visualEffectCount=f.visualEffectCount?f.visualEffectCount:city.process.visualEffectCount;
        c.disasters->figureEffects.clear();}
    c.cropServices=f.crops;c.effectGrid=f.services?std::make_optional(f.services->serviceGrid):std::nullopt;
    c.terrain=f.terrain;c.movement=f.passability;
    if(f.services&&f.services->population){c.populationTotal=f.services->population->total;c.populationPeak=f.services->population->peak;}
    for(const auto& e:city.buildings){c.buildingInputs->at(e.first)=e.second.state.inputs;c.buildings->at(e.first)=e.second.state.building;
        if(e.second.state.production)c.productionInputs->at(e.first)=*e.second.state.production;}
    OriginalBuildingUpdateBlocker result=OriginalBuildingUpdateBlocker::None;
    switch(city.phase){
    case 1:result=originalBuildingAccountingStep(c);break;
    case 3:case 30:c.citySignal=1;break; //4819F0/4AC42D store13F8E78=1
    case 4:result=originalBuildingTreasuryCounters(c);break;
    case 5:case 29:result=originalBuildingFormationPhase(c,city.phase==5,city.process.animalSpawnMissHypothesis==true);break;
    case 6:result=originalBuildingLaborCountdown(c);break;
    case 7:if(c.movement)result=originalBuildingNetworkStep(c);
        else { //4AF350; a B0C projection suffices for the building-free river path.
            const auto networks=originalFigureRoadNetworks(f);
            const auto ranks=networks?originalBuildingRankedRoadNetworks(*networks):std::nullopt;
            if(!networks||!ranks)result=OriginalBuildingUpdateBlocker::RoadRefresh;
            else {c.roadNetworks=*networks;c.rankedNetworks=*ranks;++c.networkCalls;}}
        break;
    case 8:result=originalBuildingGoodsPoolStep(c);break;
    case 10:if(!c.highestEverBuildingSlot||!c.goodsRecords||c.goodsRecords->empty())result=OriginalBuildingUpdateBlocker::CityPhase;
        else{uint32_t highest=0;for(const auto& e:*c.buildingInputs)if(e.second.alive)highest=uint32_t(e.first);
            c.highestBuildingSlot=highest;*c.highestEverBuildingSlot=std::max(*c.highestEverBuildingSlot,highest);c.goodsRegistryLast=uint32_t(c.goodsRecords->size()-1);}break;
    case 11:if(!c.populationTotal||!c.populationPeak)result=OriginalBuildingUpdateBlocker::CityPhase;else *c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);break;
    case 12:result=originalBuildingAvailabilityStep(c);break;
    case 13:result=originalBuildingStatisticsStep(c);break;
    case 16:result=originalBuildingStorageStep(c);break;
    case 17:result=originalBuildingFoodStep(c);break;
    case 18:result=originalBuildingReligionStep(c);break;
    case 21:if(city.buildings.empty())c.roadRefreshOrdinaryExit=originalCombinedEmptyCityRoadExit(city)==true;
        if(!c.roadRefreshOrdinaryExit||!*c.roadRefreshOrdinaryExit)result=OriginalBuildingUpdateBlocker::RoadRefresh;
        else {
            result=originalBuildingPoolRoadStep(c);
            if(result!=OriginalBuildingUpdateBlocker::None)break;
            for(auto& [slot,b]:city.buildings){
                if(!b.state.roadFailureCount||!originalBuildingIsHouse(b.state.building.type))continue;
                auto& input=c.buildingInputs->at(slot);
                if(input.alive!=1 && input.alive!=3)continue;
                const auto& road=c.poolRoadAccess->at(slot);
                if(road.selected)*b.state.roadFailureCount=0;
                else if(!originalCombinedVacantHouseRoadMiss(input,*b.state.roadFailureCount))
                    return "occupied_house_road_departure_4ae150";
            }
        }
        break;
    case 22:if(city.buildings.empty()){if(!c.houses||!c.houses->empty())result=OriginalBuildingUpdateBlocker::HousingCapacity;else c.cityHouseCapacity=c.cityHouseFree=0;}
        else result=originalBuildingHouseCapacityStep(city.buildings.begin()->second.state,c);break;
    case 23:if(!city.process.migrantSpacing)return "migrant_spacing_d62418_required";result=originalBuildingCityLaborStep(c);break;
    case 24:result=originalBuildingExcessResidents(c);break;
    case 25:result=originalBuildingEmploymentStep(c);break;
    case 27:result=originalBuildingIrrigationStep(c);break;
    case 28:result=originalBuildingWaterStep(c);break;
    case 31:result=originalBuildingHookPreamble(c);break;
    case 32:result=originalBuildingTradeStep(c,city.scenarioMessages?&city.scenarioMessages->notificationPending:nullptr);break;
    case 33:result=originalBuildingTotalsStep(c);break;
    case 37:result=originalBuildingDesirabilityStep(c);break;
    case 38:result=originalBuildingApplyDesirability(c);break;
    case 43:result=originalBuildingFireStep(c,&f.inspectorFireRegistry.emplace());break;
    case 44:result=originalBuildingRiskStep(c);break;
    case 45:result=originalBuildingMonumentStep(c);break;
    case 47:c.phase47Counters.fill(0);++c.counterCalls;break;
    case 50:{const bool rollover=c.monthPart&&*c.monthPart==15;
        auto trackedMonument=rollover?originalCombinedTrackedCanal(city):std::nullopt;
        if(rollover&&city.palaceWork&&c.monumentRegistry&&originalPalaceFoundationBound(*city.palaceWork,*c.monumentRegistry))
            trackedMonument=uint32_t(c.monumentRegistry->front().slot);
        result=originalBuildingCycleTailWithAnnualStep(c,city.annualOffers,city.scenarioMessages?&*city.scenarioMessages:nullptr,
            city.process.annualDemandResponseMode,city.activeGoals?&*city.activeGoals:nullptr,&city.goalCompletionObserved,trackedMonument,&city.bankruptcyObserved);
        if(result==OriginalBuildingUpdateBlocker::None&&rollover)originalCombinedRebuildKilnReservations(c);break;}
    default:break;
    }
    if(result!=OriginalBuildingUpdateBlocker::None)return originalBuildingUpdateBlockerName(result);
    //Local writes run once, in ascending slot order. Phase20's resource scan
    //follows ALL production records (4AC3BF then4AC3C4), never one scan per record.
    if(city.phase==20||city.phase==31||city.phase==35||city.phase==36||city.phase==39||city.phase==40||city.phase==48)for(auto& e:city.buildings){auto& b=e.second;
        if(city.phase==31&&excludedLocalHooks.count(e.first))continue;
        b.state.inputs=c.buildingInputs->at(e.first);
        if(city.phase==20){c.unavailable=b.context.unavailable;c.requiredWorkers=b.context.requiredWorkers;
            c.festivalProductionBoost=b.context.festivalProductionBoost;c.terrainFlags=b.context.terrainFlags;c.typeDisabled=b.context.typeDisabled;
            result=originalBuildingProductionStep(b.state,c);}
        else if(city.phase==31){c.typeDisabled=b.context.typeDisabled;c.terrainFlags=b.context.terrainFlags;
            if(b.state.inputs.alive==1||b.state.inputs.alive==3){result=b.state.building.type==33?
                    originalBuildingHunterDispatchStep(b.state,c):originalBuildingHookStep(b.state,c,city.process.singleMillFoodHypothesis==true,city.process.stationCargoDeniedHypothesis==true,
                        city.process.stationPartialReturnHypothesis==true&&city.process.schedulerGate16==0,city.figures.stockpiles,city.figures.foodStockpiles,city.figures.silkStockpiled,city.figures.finishedHolds);
                if(result==OriginalBuildingUpdateBlocker::BuildingVirtual20&&b.state.building.type==54)
                    result=originalCombinedWarehouseHook(b.state,c);
                else if(result==OriginalBuildingUpdateBlocker::BuildingVirtual20&&b.state.building.type==53)
                    result=originalCombinedGranaryGet(b.state,c,city.figures.foodStockpiles);}}
        else if(city.phase==35){if(originalBuildingIsHouse(b.state.building.type)&&(b.state.inputs.alive==1||b.state.inputs.alive==3))originalBuildingDecayHouseServices(b.state.inputs);}
        else if(city.phase==39)result=originalBuildingHouseEvolutionStep(b.state,c);
        else if(city.phase==40){
            result=originalCombinedPendingVacantHouse(b.state,b.state.inputs)?
                originalCombinedRemoveVacantFarmHouse(b.state,c):originalBuildingLifecycleStep(b.state,c);
        }
        else {auto local=b.context;local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
            const auto step=originalBuildingStateAfterUpdates(b.state,local,1);
            result=step.blocker;if(step.state)b.state=*step.state;}
        if(result!=OriginalBuildingUpdateBlocker::None){std::string reason=originalBuildingUpdateBlockerName(result);
            if(city.phase==31||city.phase==39)reason+="_slot_"+std::to_string(e.first)+"_type_"+std::to_string(b.state.building.type);
            return reason;}
        c.buildingInputs->at(e.first)=b.state.inputs;c.buildings->at(e.first)=b.state.building;if(b.state.production)c.productionInputs->at(e.first)=*b.state.production;
    }
    if(city.phase==20){result=originalBuildingResourceGrowthStep(c);if(result!=OriginalBuildingUpdateBlocker::None)return originalBuildingUpdateBlockerName(result);}
    //42AAA0/4B7660 keep the original tombstone and create independent161
    //records. The public disaster service owns footprint replacement/masks.
    for(const auto& [slot,input]:*c.buildingInputs){
        if(input.alive==1||input.alive==3)continue;
        if(c.disasters&&std::find(c.disasters->destroyedBuildings.begin(),c.disasters->destroyedBuildings.end(),slot)!=c.disasters->destroyedBuildings.end())continue;
        // 518AB2 marks the vacant house. Its footprint survives until
        // the lifecycle pass dispatches state 2 through 428CBE.
        const auto b=city.buildings.find(slot);
        if(b!=city.buildings.end() && originalCombinedPendingVacantHouse(b->second.state,input))continue;
        return "combined_building_removal_4b7660_not_closed";
    }
    for(const auto& e:*c.buildingInputs){const auto existing=city.buildings.find(e.first);
        const bool reused=existing!=city.buildings.end()&&existing->second.state.inputs.alive==0&&
            e.second.alive==3&&c.buildings->at(e.first).type==161;
        if(existing==city.buildings.end()||reused){
        if(!c.disasters||c.buildings->at(e.first).type!=161)return "combined_created_building_kind_required";
        auto local=OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true);
        local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
        local.disasters=c.disasters;
        OriginalCombinedBuilding created{{c.buildings->at(e.first),e.second,std::nullopt},std::move(local)};
        if(reused)existing->second=std::move(created);else city.buildings.emplace(e.first,std::move(created));}}
    for(size_t n=allocatedBefore;n<c.allocatedFigures.size();++n)c.createdFigureRecords.push_back(c.figures->at(c.allocatedFigures[n]));
    if(!originalBuildingSynchronizePool(c))return "combined_building_pool_bridge_required";
    //427DE6/427D93: road network is common wire20; employment category
    //wire64 is a distinct field. Figures' category name refers to wire20.
    if(c.buildingLinks)for(const auto& e:*c.buildingInputs)c.buildingLinks->at(e.first).category=e.second.network;
    if(c.buildingLinks)for(const auto& e:*c.buildingInputs){auto& link=c.buildingLinks->at(e.first);
        const auto& i=e.second;link.serviceCount=i.operational;link.destinationEnabled=i.enabled;link.watchRisk=i.watchRisk;
        if(c.productionInputs&&c.productionInputs->count(e.first))link.hunterReturnGoods=c.productionInputs->at(e.first).secondaryStock;
        if(i.cropBays)link.storage=std::vector<OriginalStorageCompartment>(i.cropBays->begin(),i.cropBays->end());
        if(i.cropWorkers){link.harvestFarmers=i.cropWorkers->at(0);link.suppliers=i.cropWorkers->at(1);}
        if(!originalBuildingIsHouse(link.type))link.traderFaction=i.model;
        if(link.type==124)link.inspectorSecondary=i.model>0||(i.modelUpgrade&&*i.modelUpgrade!=0);
        auto& footprint=c.buildings->at(e.first);
        if(footprint.wellImageInputs){footprint.wellImageInputs->word16=i.model;
            if(i.modelUpgrade)footprint.wellImageInputs->byte6f=*i.modelUpgrade;}
        link.roamDirection=i.direction;link.accepting=i.houseInUse;link.industryInput=i.stock;
        link.nextBuilding=i.nextPart;
        if(i.house){if(!link.houseGoods||!link.foodQuality)return "combined_house_goods_bridge_required";
            link.houseGoods=originalHouseGoodsFromPayload(*i.house);
            link.foodQuality=i.house->at(53-4);}
        if(i.industry&&link.cropDelivery){link.cropDelivery->flags=originalBuildingCropFlags(i);
            link.cropDelivery->progress=originalBuildingCropProgress(i);link.cropDelivery->monthly.emplace();
            for(unsigned n=0;n<12;++n)link.cropDelivery->monthly->at(n)=detail::i16(i.industry->data()+2+2*n);
            link.cropDelivery->harvestYield.reset();}
        if(i.hookIndustry){const auto& data=*i.hookIndustry;
            if(link.delegatedCount||link.type==38)link.delegatedCount=data.at(0x5c-4);
            if(link.quarryCartCount)link.quarryCartCount=data.at(0x5d-4);
            if((link.type==71||link.type==75)&&link.entertainment)for(unsigned n=0;n<3;++n)link.entertainment->at(n)=data.at(0x5d-4+n);
            if(link.type==53||link.type==54||link.type==58||link.type==59||link.type==60||link.type==71||link.type==124||link.type==125||originalCropHold(link.type))
                for(unsigned n=0;n<2;++n)link.secondaryFigures[n]=detail::i16(data.data()+0x6a-4+2*n);}}
    // Prepare only the crop fields whose harvest countdown expires in the
    // following figure pass; their inputs are owned by the building context.
    if(c.buildingLinks&&c.figures)for(const auto& farmer:*c.figures){
        if(!farmer.alive||farmer.type!=26||farmer.action!=12||farmer.counter>1||farmer.delivery<=0)continue;
        const size_t slot=size_t(farmer.delivery);const auto link=c.buildingLinks->find(slot);
        if(link==c.buildingLinks->end()||!link->second.cropDelivery||!(link->second.cropDelivery->flags&0x8000))continue;
        const auto b=c.buildings->find(slot);const auto i=c.buildingInputs->find(slot);
        if(b==c.buildings->end()||i==c.buildingInputs->end())return "crop_harvest_field_required";
        const auto amount=originalBuildingHarvestYield(b->second,i->second,c);if(!amount)return "crop_harvest_yield_inputs_required";
        link->second.cropDelivery->harvestYield=*amount;
    }
    f.allocationEvents.insert(f.allocationEvents.end(),c.allocationEvents.begin(),c.allocationEvents.end());
    f.services=c.figureServices;f.buildings=c.buildingLinks;f.goods=c.goods;f.crtRandom=c.crtRandom;f.crtRandomCalls=c.crtRandomCalls;
    f.stallParents.clear();for(const auto& e:*c.buildingInputs)if(e.second.parentSlot&&
        originalFigureUsesStallParent(c.buildings->at(e.first).type))f.stallParents[e.first]=*e.second.parentSlot;
    if(c.trade&&f.empireTraders)for(size_t n=0;n<c.trade->partners.size();++n)f.empireTraders->at(n).figures=c.trade->partners[n].traders;
    f.speechCounters=c.figureSpeechCounters;f.speechCounts=c.figureSpeechCounts;
    if(city.phase==43)f.services->fireCount=c.fireTotals[2];
    if(city.phase==45&&c.effectGrid)f.services->serviceGrid=*c.effectGrid;
    if(c.cropServices)f.crops=c.cropServices;
    if(f.crops&&c.month)f.crops->month=*c.month;
    f.roadNetworks=c.roadNetworks;
    if(f.hunterLinks)for(auto& e:*f.hunterLinks){const auto link=f.buildings->find(e.first);if(link==f.buildings->end())return "combined_hunter_link_required";
        e.second.alive=link->second.alive;e.second.enabled=link->second.destinationEnabled;e.second.workers=link->second.workers;}
    f.freeSlots=c.freeFigureSlots;f.highestLiveSlot=c.highestFigureSlot;f.cellHeads=*c.figureCellHeads;
    for(const auto& value:*c.figures)f.figures.at(value.slot)=value;
    for(const auto& record:c.createdFigureRecords)f.primaryImageInputs.erase(record.slot);
    //The common allocator exports its raw logical-cell chain.417390 then
    //initializes kind0;4EA3B0->418450 applies the effect draw-cell offset.
    for(const auto& record:c.createdFigureRecords)if(record.type==1){auto& effect=f.figures.at(record.slot);
        size_t previous=0,slot=f.cellHeads.at(effect.cell);std::set<size_t> seen;
        while(slot&&slot!=effect.slot){if(!seen.insert(slot).second)return "combined_effect_list_4ea3b0";
            previous=slot;slot=f.figures.at(slot).next;}
        if(!slot)return "combined_effect_list_4ea3b0";
        if(previous)f.figures.at(previous).next=effect.next;else f.cellHeads.at(effect.cell)=effect.next;
        effect.next=0;const auto cell=originalFigureDrawCell(effect);if(cell>=51984)return "combined_effect_list_4ea3b0";
        auto& head=f.cellHeads.at(size_t(cell));if(!head)head=uint16_t(effect.slot);else{size_t tail=head;seen.clear();
            while(f.figures.at(tail).next){if(!seen.insert(tail).second)return "combined_effect_list_4ea3b0";tail=f.figures.at(tail).next;}
            f.figures.at(tail).next=uint16_t(effect.slot);}}
    for(const auto& e:c.figureOrdinals)f.figures.at(e.first).formationOrdinal=e.second;
    for(size_t slot:c.allocatedFigures)f.allocatedSlots.insert(slot);
    if(f.animalRegistry){auto& registry=*f.animalRegistry;
        for(const auto& record:c.removedFigureRecords)registry.erase(std::remove(registry.begin(),registry.end(),record.slot),registry.end());
        for(const auto& record:c.createdFigureRecords)if(record.type>=69&&record.type<=77)registry.push_back(record.slot);}
    f.allocationCount+=c.createdFigureRecords.size();f.buildingAllocationCount+=c.createdFigureRecords.size();
    f.farmerTasks=c.farmerTasks;
    for(const auto& e:*c.buildingInputs)f.buildingBurning[e.first]=e.second.burning;
    if(c.resourceGrowth)f.quarryRoadDistance=c.resourceGrowth->surface.roadDistance;
    if(c.disasters){for(const auto& effect:c.disasters->figureEffects){auto& record=f.figures.at(effect.slot);
            record.effectAnimation=effect.animation;c.figures->at(effect.slot)=record;}
        f.visualEffectCount=c.disasters->visualEffectCount;city.process.windDirection=c.disasters->windDirection;
        if(c.terrainOwners)f.buildingOwners=*c.terrainOwners;
        if(c.terrain)f.terrain=*c.terrain;
        if(c.movement){f.passability=c.movement;f.movementMasks=c.movement->cells;}
        if(c.terrain&&!c.disasters->destroyedBuildings.empty())city.rebuiltMovementTerrain=*c.terrain;}
    for(auto& record:c.createdFigureRecords)record=f.figures.at(record.slot);
    //Removed records from an admitted public helper are applied as complete
    //slot replacements;the exported FIFO and cell heads already include unlink.
    for(const auto& record:c.removedFigureRecords){if(record.slot>=2000||record.alive)return "combined_removed_figure_record_required";
        f.figures.at(record.slot)=record;}
    for(auto& e:city.buildings){auto& b=e.second;b.state.inputs=c.buildingInputs->at(e.first);
        b.state.building=c.buildings->at(e.first);
        if(b.state.production)b.state.production=c.productionInputs->at(e.first);
        if(b.state.building.imageInputs&&b.state.inputs.house){b.state.building.imageInputs->word20=b.state.inputs.residents;
            b.state.building.imageInputs->houseByte3c=b.state.inputs.house->at(55);}
        b.context.phase=city.phase==50?0:city.phase+1;}
    city.process.randomHistory=f.services->randomHistory;
    return {};
}
// 466E90 consumes the live, loaded message table. Do not require a second
// caller copy of its modes: annual processing can append/change these rows.
inline std::string originalCombinedScenarioEvents(OriginalCombinedState& city){
    auto& p=city.process;
    if(city.scenarioMessages&&city.scenarioMessages->count>city.scenarioMessages->records.size())
        return "scenario_manager_492430_records_required";
    if((!p.managerGate8||*p.managerGate8)&&!city.scenarioMessages&&!p.eventRecordModes)
        return "scenario_manager_492430_records_required";
    if(p.eventRecordModes&&p.eventRecordModes->size()>150)return "scenario_manager_492430_records_required";
    // Preserve explicitly supplied mode constraints, but read the actual live
    // table too; an external empty list cannot hide an active saved mode5 row.
    if(p.eventRecordModes)for(uint8_t mode:*p.eventRecordModes)
        if(mode==5&&(!p.managerGate8||*p.managerGate8))return "scenario_manager_492430_4ed3b0";
    if(city.scenarioMessages)for(unsigned n=0;n<city.scenarioMessages->count;++n)
        if(city.scenarioMessages->records[n][2]==5&&(!p.managerGate8||*p.managerGate8))return "scenario_manager_492430_4ed3b0";
    // 466EA6 overwrites this byte before either slot loop. Its previous value
    // is not read here. The building stage earlier in this update must still
    // receive its prior value; only subsequent work sees this write.
    p.eventProgress=uint8_t{0};
    p.scenarioFigurePlacementCheck=false; // same A98370+0x3F770 byte
    if(city.buildingContext)city.buildingContext->scenarioFigurePlacementCheck=false;
    if(!p.eventSlots)return "scenario_events_466e90_slots_required";
    if(std::any_of(p.eventSlots->begin(),p.eventSlots->end(),[](uint32_t slot){return slot!=0;}))return "scenario_slot_467680_not_closed";
    return {};
}
// 5371A0 prefix, then exactly one scheduler phase. The only accepted event
// branches below are proven empty/no-op; positive branches keep their own names.
inline std::string originalCombinedBeforeFigures(OriginalCombinedState& city,std::vector<uint32_t>& order){
    auto& p=city.process;
    order.clear();order.push_back(0x4189b0);
    if(!p.cityClocks)return "city_clocks_529990_initial_values_required";
    if(!p.randomHistory||p.randomHistory->cursor>=100||p.randomHistory->previous7>127||!city.figures.services||
        std::any_of(p.randomHistory->ring.begin(),p.randomHistory->ring.end(),[](uint32_t v){return v>127;}))
        return "engine_rng_4189b0_history_required";
    city.figures.services->randomHistory=p.randomHistory;
    originalFigureRandomNext(*city.figures.services);
    p.randomHistory=city.figures.services->randomHistory;
    order.push_back(0x529990);advanceOriginalCityClocks(*p.cityClocks);
    order.push_back(0x5ef190);order.push_back(0x5eff20);
    //5EFF25->53C720(+17),5EFF34->53C710(+16): zero returns5F00A2
    //before any store. Unknown/positive is never accepted as an empty call.
    if(!p.eventGate17||(*p.eventGate17&&(!p.eventGate16||*p.eventGate16)))return "event_ui_5eff20_not_closed";
    if(!p.cityMode||*p.cityMode)return "ordinary_city_mode_88ec38_zero_required";
    order.push_back(0x4ac2b0);
    //408AC0 returns10BC348;4FAE50 reads+16. Zero short-circuits directly
    //to4AC2E4 without the two later, effectful scheduler prechecks.
    if(!p.schedulerGate16||*p.schedulerGate16)return "scheduler_precheck_4fae50_55b540_55cee0";
    if(city.phase>50)return "invalid_city_phase";
    // HYPOTHESIS(census-skip-phase): for diagnostic exploration only, a failed
    // accounting or monthly phase has no effects except the calendar advance.
    // Restore the entire phase candidate before applying this fallback; all
    // subsequent observations are speculative. Year rollover remains hard.
    std::optional<OriginalCombinedState> censusBefore;
    if(originalRefusalCensus&&(city.phase==1||city.phase==50))censusBefore=city;
    const auto blocker=originalCombinedBuildingPhase(city);
    if(!blocker.empty()){
        if(!censusBefore||!censusBefore->buildingContext)return blocker;
        auto& c=*censusBefore->buildingContext;
        if(!c.month||!c.monthPart||!c.cycle||*c.month>11||*c.monthPart>15||
           (city.phase==1&&blocker!="city_accounting_4f1560_4ac2fa")||
           (city.phase==50&&(blocker!="monthly_city_4ac650"||(*c.month==11&&*c.monthPart==15))))return blocker;
        const auto phase=city.phase,month=*c.month,part=*c.monthPart;
        city=std::move(*censusBefore);
        if(phase==50){auto& calendar=*city.buildingContext;++*calendar.cycle;
            if(++*calendar.monthPart==16){*calendar.monthPart=0;++*calendar.month;}
            calendar.phase=0;
            if(city.figures.crops)city.figures.crops->month=*calendar.month;}
        else city.buildingContext->phase=phase;
        originalRefusalCensus->push_back({blocker,phase,month,part});
    }
    city.phase=city.phase==50?0:city.phase+1; //4AC4C8..4E2;tail already completed through the public API.
    if(city.figures.goods)city.figures.goods->savedPhase=city.phase;
    order.push_back(0x466e90);
    return originalCombinedScenarioEvents(city);
}
// A figure arrival writes 1311F90 through 4CA27E->591900. lastArrival is
// retained diagnostic state, so clear it for one pass to detect a new write.
inline std::optional<uint32_t> originalCombinedBeginFigureArrivals(OriginalFigureUpdateContext& figures){
    if(!figures.services||!figures.services->population)return {};
    auto& population=*figures.services->population;auto& last=population.lastArrival;const auto previous=last;
    last.reset();population.rehousedExcess=0;return previous;
}
inline void originalCombinedCommitFigureArrivals(OriginalCombinedState& city,std::optional<uint32_t> previous){
    if(!city.figures.services||!city.figures.services->population)return;
    auto& population=*city.figures.services->population;auto& last=population.lastArrival;
    if(city.buildingContext&&city.buildingContext->labor){auto& labor=*city.buildingContext->labor;
        labor.excessDepartureTotal=originalBuildingI32(uint32_t(labor.excessDepartureTotal)-population.rehousedExcess);
        if(last)labor.lastPopulationDelta=int32_t(*last);}
    population.rehousedExcess=0;
    if(!last)last=previous;
}
// 56D56A compares the live building type with the requested guild before
// reading its employment or distance. Houses never supply a type-10 worker.
inline bool originalCanalWaitingBuildingType(uint16_t type){
    // 235 Masons' Guild: 56D56A compares the record type with the requested
    // guild 233 and skips any other type without reading its fields, and
    // 562F70 rejects 235 (index 159 of the 193-byte table is one). A guild is
    // therefore inert for the canal manager and does not change its wait state.
    return type==36 || type==38 || type==40 || type==54 || type==83 || type==94 || type==124 || type==161 ||
           type==125 || type==209 || type==233 || type==235 || type==236 || originalBuildingIsHouse(type);
}
inline std::optional<size_t> originalCombinedCanalRoot(const OriginalCombinedState& city,size_t slot){
    if(!city.buildingContext || !city.buildingContext->monumentRegistry)return std::nullopt;
    const auto& rows=*city.buildingContext->monumentRegistry;
    const auto part=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.slot==slot;});
    if(part==rows.end() || part->type!=83 || part->part<0 || size_t(part->part)>=slot)return std::nullopt;
    const size_t root=slot-size_t(part->part);
    const auto main=std::find_if(rows.begin(),rows.end(),[&](const auto& r){return r.slot==root;});
    if(main==rows.end() || main->type!=83 || main->part!=0)return std::nullopt;
    return root;
}
// HYPOTHESIS(canal-retired-pending-job): an inactive, cleared figure slot in
// the free pool can still be referenced by its pending job until 56F8F0
// replaces that link. A live or reused slot cannot establish that identity.
inline std::optional<size_t> originalCanalRetiredAssociation(const OriginalCombinedState& city,
    const OriginalFigure& returning){
    if(!city.canalWork || city.canalWork->waitingParts.empty() ||
       city.canalWork->assignedJobs.size()!=2 || returning.alive!=1 || returning.type!=10 ||
       returning.subtype!=102 || returning.action!=16 || returning.owner<=0 || returning.delivery!=returning.owner)return {};
    const auto camp=city.buildings.find(size_t(returning.owner));
    if(camp==city.buildings.end() || camp->second.state.building.type!=233 ||
       camp->second.state.inputs.supplierStatus.value_or(0)!=1 || camp->second.state.inputs.primaryFigure!=0)return {};
    size_t staleJob=0,liveCount=0;
    for(const auto& assignment:city.canalWork->assignedJobs){
        if(assignment.second==returning.slot){++liveCount;continue;}
        if(staleJob || assignment.second==0 ||
           std::find(city.canalWork->waitingParts.begin(),city.canalWork->waitingParts.end(),assignment.first)==city.canalWork->waitingParts.end())return {};
        const auto old=city.figures.figures.find(assignment.second);
        if(old==city.figures.figures.end() || old->second.alive!=0 || old->second.type!=0 ||
           std::find(city.figures.freeSlots.begin(),city.figures.freeSlots.end(),assignment.second)==city.figures.freeSlots.end())return {};
        staleJob=assignment.first;
    }
    return staleJob && liveCount==1?std::optional<size_t>(staleJob):std::nullopt;
}
inline std::optional<size_t> originalCanalRetiredPendingJob(const OriginalCombinedState& city,
    const OriginalFigure& returning){
    const auto stale=originalCanalRetiredAssociation(city,returning);
    return stale && *stale==city.canalWork->waitingParts.front()?stale:std::nullopt;
}
// HYPOTHESIS(canal-independent-active-job): a worker travelling to or
// working on a selected part retains that relationship independently when
// its pending job link is replaced. Refuse a reused retained figure slot.
inline bool originalCanalActivePartValid(const OriginalCombinedState& city,const OriginalFigure& worker){
    if(!city.figures.buildings || !city.figures.services || worker.delivery<=0 ||
       (worker.action!=13 && worker.action!=14))return false;
    const auto part=city.figures.buildings->find(size_t(worker.delivery));
    if(part==city.figures.buildings->end() || part->second.type!=83 || !part->second.canalPartWorker)return false;
    if(worker.action==14)return *part->second.canalPartWorker==int32_t(worker.slot);
    return *part->second.canalPartWorker==0 && worker.route>0 && worker.route<1000 &&
        city.figures.services->routeOwners[size_t(worker.route)]==int(worker.slot) &&
        worker.destinationX==part->second.x && worker.destinationY==part->second.y;
}
// HYPOTHESIS(canal-detached-dispatch-link): +60 remains associated with a
// live laborer after 56DCC5 removes that same part from +50. Validate the
// independently owned active part or return route before admitting the link.
inline bool originalCanalDetachedJobValid(const OriginalCombinedState& city,size_t job,const OriginalFigure& worker){
    if(worker.alive!=1||worker.type!=10||worker.subtype!=102||worker.owner<=0)return false;
    if(worker.action==13||worker.action==14)
        return worker.delivery>0&&size_t(worker.delivery)==job&&originalCanalActivePartValid(city,worker);
    if((worker.action!=15&&worker.action!=16)||!city.figures.services||worker.route<=0||worker.route>=1000||
       city.figures.services->routeOwners[size_t(worker.route)]!=int(worker.slot))return false;
    return worker.action==16?worker.delivery==worker.owner:
        originalCombinedCanalRoot(city,job)==size_t(worker.delivery);
}
inline std::optional<size_t> originalCanalActiveRetiredJob(const OriginalCombinedState& city,
    const OriginalFigure& active,bool dispatched){
    // HYPOTHESIS(canal-displaced-active): +50 may overwrite a job link
    // while its worker retains a reciprocal part or return route. Validate
    // all live links and camp occupancy before accepting this relationship.
    if(dispatched && city.canalWork && !city.canalWork->waitingParts.empty() &&
       active.alive==1 && active.type==10 && active.subtype==102 && active.owner>0 && city.figures.services){
        const auto camp=city.buildings.find(size_t(active.owner));
        const bool partValid=(active.action==13 || active.action==14) && originalCanalActivePartValid(city,active);
        const bool returning=(active.action==15 || active.action==16) && active.route>0 && active.route<1000 &&
            city.figures.services->routeOwners[size_t(active.route)]==int(active.slot) &&
            (active.action!=16 || active.delivery==active.owner);
        if(camp!=city.buildings.end() && camp->second.state.building.type==233 && (partValid || returning)){
            std::set<size_t> linkedSlots;std::optional<size_t> replacement;bool valid=true;size_t live=0,unlinked=0;
            for(const auto& [job,slot]:city.canalWork->assignedJobs){
                const auto f=city.figures.figures.find(slot);
                if(!slot || slot==active.slot || !linkedSlots.insert(slot).second || f==city.figures.figures.end() ||
                   (std::find(city.canalWork->waitingParts.begin(),city.canalWork->waitingParts.end(),job)==city.canalWork->waitingParts.end() &&
                    !originalCanalDetachedJobValid(city,job,f->second))){valid=false;break;}
                if(f->second.alive==0 && f->second.type==0 && f->second.action==0 && f->second.owner==0 &&
                   f->second.delivery==0 && f->second.route==0 &&
                   std::count(city.figures.freeSlots.begin(),city.figures.freeSlots.end(),slot)==1)continue;
                if(f->second.alive!=1 || f->second.type!=10 || f->second.subtype!=102 || f->second.owner!=active.owner ||
                   (!(f->second.action==12 && size_t(f->second.delivery)==job) &&
                    !originalCanalActivePartValid(city,f->second) &&
                    !(f->second.action==15 && originalCombinedCanalRoot(city,job)==size_t(f->second.delivery)) &&
                    !(f->second.action==16 && f->second.delivery==active.owner))){valid=false;break;}
                if(camp->second.state.inputs.primaryFigure==int(slot) ||
                   (camp->second.state.inputs.primaryFigure==0 && !replacement))replacement=job;
            }
            for(const auto& [slot,figure]:city.figures.figures)if(figure.alive==1 && figure.type==10 && figure.owner==active.owner){
                ++live;if(!linkedSlots.count(slot))++unlinked;
            }
            if(valid && replacement && unlinked>0 && int(live)==camp->second.state.inputs.supplierStatus.value_or(-1) &&
               (active.action!=15 || originalCombinedCanalRoot(city,*replacement)==size_t(active.delivery)))return replacement;
        }
    }
    if(!city.canalWork || city.canalWork->waitingParts.empty() || city.canalWork->assignedJobs.size()!=2 ||
       active.alive!=1 || active.type!=10 || active.subtype!=102 ||
       active.owner<=0 || active.delivery<=0 || !city.figures.services)return {};
    if(active.action==13 || active.action==14){if(!originalCanalActivePartValid(city,active))return {};}
    else if(!dispatched || (active.action!=15 && active.action!=16) || active.route<=0 || active.route>=1000 ||
            city.figures.services->routeOwners[size_t(active.route)]!=int(active.slot))return {};
    const auto camp=city.buildings.find(size_t(active.owner));
    if(camp==city.buildings.end() || camp->second.state.building.type!=233 ||
       camp->second.state.inputs.supplierStatus.value_or(0)!=(dispatched?2:1))return {};
    const auto first=city.canalWork->assignedJobs.find(city.canalWork->waitingParts.front());
    if(first==city.canalWork->assignedJobs.end())return {};
    const auto linked=city.figures.figures.find(first->second);
    if(linked==city.figures.figures.end())return {};
    if(dispatched){
        if(first->second==active.slot || linked->second.alive!=1 || linked->second.type!=10 ||
           linked->second.subtype!=102 || linked->second.owner!=active.owner ||
           camp->second.state.inputs.primaryFigure!=int(first->second))return {};
        if(linked->second.action==12){if(size_t(linked->second.delivery)!=first->first)return {};}
        else if((active.action==13 || active.action==14) || !originalCanalActivePartValid(city,linked->second) ||
                std::find(city.canalWork->waitingParts.begin(),city.canalWork->waitingParts.end(),size_t(linked->second.delivery))!=city.canalWork->waitingParts.end())return {};
        if((active.action==15 && originalCombinedCanalRoot(city,first->first)!=size_t(active.delivery)) ||
           (active.action==16 && active.delivery!=active.owner))return {};
    }else if(first->second!=active.slot || camp->second.state.inputs.primaryFigure!=0)return {};
    for(const auto& job:city.canalWork->assignedJobs){
        if(job.first==first->first)continue;
        const auto stale=city.figures.figures.find(job.second);
        if(!job.second || job.second==active.slot || stale==city.figures.figures.end() ||
           stale->second.alive!=0 || stale->second.type!=0 || stale->second.subtype!=0 ||
           stale->second.action!=0 || stale->second.owner!=0 || stale->second.delivery!=0 || stale->second.route!=0 ||
           std::count(city.figures.freeSlots.begin(),city.figures.freeSlots.end(),job.second)!=1)return {};
    }
    return first->first;
}
// HYPOTHESIS(canal-initial-work-queue): on a single phase-zero canal with
// no camp eligible to send a worker, the only surviving work entries are the ordered +50 list.
// 56D4D0 must find no eligible type-233 source before these entries can wait.
// Independent +50, +60 and +70 process containers. A waiting job's
// stored figure pointer does not own either of the copied live records.
inline bool originalCombinedCanalContainersWaiting(const OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts,bool allowEligible){
    if(!city.canalWork||!city.buildingContext||!city.figures.buildings||!city.figures.services||parts.empty())return false;
    const auto& work=*city.canalWork;const auto& c=*city.buildingContext;
    if(!c.monumentDefinitions||!c.statistics||!c.statistics->religionBonusEnabled||
       (*c.statistics->religionBonusEnabled&&!c.statistics->religionBonus)||!c.employmentModel||work.plannedParts!=parts.size())return false;
    const auto defs=c.monumentDefinitions->find(83);if(defs==c.monumentDefinitions->end()||defs->second.size()!=parts.size())return false;
    const size_t main=parts.front().slot;const int stage=parts.front().stage;
    if(!main||stage<0||stage>1||(stage==1&&!work.phaseOnePlan))return false;
    std::set<size_t> active;
    for(const auto& [worker,part]:work.activeJobs){
        const auto f=city.figures.figures.find(worker);
        if(part<main||part-main>=parts.size()||parts[part-main].phase!=stage||
           f==city.figures.figures.end()||f->second.alive!=1||f->second.type!=10||f->second.subtype!=102||
           f->second.delivery<=0||size_t(f->second.delivery)!=part||!active.insert(part).second||
           !originalCanalActivePartValid(city,f->second)||work.travelJobs.count(worker))return false;
    }
    for(size_t i=0;i<parts.size();++i){const auto& row=parts[i];const auto b=city.buildings.find(row.slot);
        const auto link=city.figures.buildings->find(row.slot);
        if(defs->second[i]!=9||row.type!=83||row.slot!=main+i||row.part!=int(i)||row.identity!=row.slot||
           row.stage!=(i?0:stage)||row.phase<stage||row.phase>stage+1||b==city.buildings.end()||
           b->second.state.building.type!=83||b->second.state.inputs.identity!=row.slot||b->second.state.inputs.model!=int(i)||
           (b->second.state.inputs.alive!=1&&b->second.state.inputs.alive!=3)||link==city.figures.buildings->end()||
           !link->second.canalConstruction||link->second.canalConstruction->phase!=row.phase)return false;
    }
    if(!work.waitingParts.empty()){
        std::vector<size_t> expected;for(const auto& row:parts)if(row.phase==stage&&!active.count(row.slot))expected.push_back(row.slot);
        if(work.waitingParts!=expected)return false;
        for(const auto& [job,worker]:work.assignedJobs){(void)worker;
            if(std::find(expected.begin(),expected.end(),job)==expected.end())return false;}
        for(const auto& [job,phase]:work.waitingPhases)if(phase!=stage||std::find(expected.begin(),expected.end(),job)==expected.end())return false;
    }else if(!work.assignedJobs.empty())return false;
    std::map<size_t,size_t> counts;
    for(const auto& [slot,f]:city.figures.figures){if(f.alive!=1||f.type!=10)continue;
        if(f.subtype!=102||f.owner<=0)return false;
        const auto camp=city.buildings.find(size_t(f.owner));
        if(camp==city.buildings.end()||camp->second.state.building.type!=233||
           (camp->second.state.inputs.alive!=1&&camp->second.state.inputs.alive!=3))return false;
        ++counts[size_t(f.owner)];
        if(f.action==12){const auto travel=work.travelJobs.find(slot);
            if(travel==work.travelJobs.end()||f.delivery<=0||travel->second!=size_t(f.delivery)||f.route<=0||f.route>=1000||
               city.figures.services->routeOwners[size_t(f.route)]!=int(slot))return false;
        }else if(f.action==13||f.action==14){if(!work.activeJobs.count(slot))return false;}
        else if(f.action==15||f.action==16){if(work.travelJobs.count(slot)||work.activeJobs.count(slot)||f.route<=0||f.route>=1000||
               city.figures.services->routeOwners[size_t(f.route)]!=int(slot)||
               (f.action==15&&size_t(f.delivery)!=main)||(f.action==16&&f.delivery!=f.owner))return false;}
        else return false;
    }
    for(const auto& [slot,job]:work.travelJobs){const auto f=city.figures.figures.find(slot);
        if(job<main||job-main>=parts.size()||f==city.figures.figures.end()||f->second.alive!=1||f->second.action!=12)return false;}
    int limit=3;bool eligible=false;const auto model=c.employmentModel->find(233);
    if(model==c.employmentModel->end()||model->second<=0)return false;
    for(const auto& [id,b]:city.buildings){const auto& in=b.state.inputs;
        if(in.alive!=1&&in.alive!=3)continue;
        if(!originalCanalWaitingBuildingType(b.state.building.type))return false;
        if(b.state.building.type!=233)continue;
        if(in.identity!=id||!in.supplierStatus||*in.supplierStatus!=int(counts[id])||counts[id]>3)return false;
        if(in.primaryFigure){const auto f=city.figures.figures.find(size_t(in.primaryFigure));
            if(f==city.figures.figures.end()||f->second.alive!=1||f->second.type!=10||f->second.owner!=int(id))return false;}
        counts.erase(id);if(!in.enabled)continue;
        const int staffing=in.laborDisabled?0:int(int64_t(in.workers)*100/model->second);
        if(staffing<50)limit-=3;else if(staffing<70)limit-=2;else if(staffing<80)--limit;
        if(*in.supplierStatus<limit)eligible=true;
    }
    return counts.empty()&&(allowEligible||!eligible);
}
enum class OriginalCanalMaterialPlanStatus {
    Ok,
    MissingInput,        // no work, no parts or no figure-building links
    UnsupportedStage,    // only the installed [2,3) material row is read
    InconsistentPart,    // part order, type, phase or link no longer matches
    MissingBalance,      // the saved tail+56 balance was not decoded
    BalanceOutOfRange,   // 400 - balance does not fit the signed 32-bit result
};
inline const char* originalCanalMaterialPlanStatusName(OriginalCanalMaterialPlanStatus status){
    switch(status){
        case OriginalCanalMaterialPlanStatus::Ok:return "ok";
        case OriginalCanalMaterialPlanStatus::MissingInput:return "missing_input";
        case OriginalCanalMaterialPlanStatus::UnsupportedStage:return "unsupported_stage";
        case OriginalCanalMaterialPlanStatus::InconsistentPart:return "inconsistent_part";
        case OriginalCanalMaterialPlanStatus::MissingBalance:return "missing_balance";
        case OriginalCanalMaterialPlanStatus::BalanceOutOfRange:return "balance_out_of_range";
    }
    return "unknown";
}
struct OriginalCanalMaterialPlan {
    OriginalCanalMaterialPlanStatus status=OriginalCanalMaterialPlanStatus::MissingInput;
    std::vector<OriginalCanalMaterialRequest> requests;
    size_t added=0;
    size_t pending=0; // requests with a positive amount, including prior scans
};
// 56BB40 per-part requirement selection for the phase-two material interval.
// 56BBD6..56BC5B checks both material containers by part and phase.
// Existing entries keep their order across scans. Unsupported part shapes or
// an undecoded balance return no plan and the caller refuses before writing.
inline OriginalCanalMaterialPlan originalCanalPlanMaterialRequests(
    const std::vector<OriginalCanalMaterialRequest>& existing,
    const std::vector<OriginalBuildingMonumentRecord>& parts,
    const std::map<size_t,OriginalFigureBuildingLink>& links){
    OriginalCanalMaterialPlan plan;plan.requests=existing;
    if(parts.empty())return plan;
    // 56F9A0 reads the job's remaining double; 56F100 adds each delivered load
    // to the part data +0x38. The saved balance is the same quantity, so an
    // existing order tracks the delivered stone: remaining = 400 - balance.
    // Finished orders leave the +0x30 queue and are dropped here.
    for(auto& request:plan.requests){
        if(request.stage!=2){request.amount=0;request.carts=0;continue;}
        const auto row=std::find_if(parts.begin(),parts.end(),
            [&](const auto& part){return part.slot==request.part;});
        const auto link=row==parts.end()?links.end():links.find(row->slot);
        if(row==parts.end()||row->phase!=2||link==links.end()||!link->second.canalConstruction||
           !link->second.canalConstruction->materialBalance){
            request.amount=0;request.carts=0;continue;
        }
        const auto requirement=originalCanalStageRequirement(2,link->second.canalConstruction->materialBalance);
        if(!requirement){request.amount=0;request.carts=0;continue;}
        request.resource=requirement->requirement;request.amount=std::max(0,requirement->amount);
        request.carts=originalCanalCartCount(request.amount);
    }
    plan.requests.erase(std::remove_if(plan.requests.begin(),plan.requests.end(),
        [](const auto& request){return request.amount<=0;}),plan.requests.end());
    const int savedStage=parts.front().stage;
    const int stage=2;
    // A saved stage-one root is the rollover candidate once every part reached
    // the second phase; the installed row 2 then owns the [2,3) interval.
    if(savedStage!=stage && !(savedStage==1 &&
       std::all_of(parts.begin(),parts.end(),[](const auto& row){return row.phase==stage;}))){
        plan.status=OriginalCanalMaterialPlanStatus::UnsupportedStage;return plan;}
    const size_t main=parts.front().slot;
    if(!main || main>=4000 || parts.size()>4000-main)return plan;
    for(size_t i=0;i<parts.size();++i){
        const auto& row=parts[i];
        const auto link=links.find(row.slot);
        if(row.type!=83 || row.slot!=main+i || row.part!=int(i) || row.stage!=(i?0:savedStage) ||
           row.phase<stage || row.phase>stage+1 || link==links.end() || link->second.type!=83 ||
           !link->second.canalConstruction || link->second.canalConstruction->phase!=row.phase){
            plan.status=OriginalCanalMaterialPlanStatus::InconsistentPart;return plan;}
        if(row.phase!=stage)continue; // a completed part keeps its trailing request
        if(!link->second.canalConstruction->materialBalance){
            plan.status=OriginalCanalMaterialPlanStatus::MissingBalance;return plan;}
        const auto requirement=originalCanalStageRequirement(row.phase,link->second.canalConstruction->materialBalance);
        if(!requirement){plan.status=OriginalCanalMaterialPlanStatus::BalanceOutOfRange;return plan;}
        const bool queued=std::any_of(plan.requests.begin(),plan.requests.end(),
            [&](const auto& request){return request.part==row.slot && request.stage==stage;});
        if(!queued && requirement->amount>0){
            plan.requests.push_back(OriginalCanalMaterialRequest{row.slot,stage,requirement->requirement,
                requirement->amount,originalCanalCartCount(requirement->amount)});
            ++plan.added;
        }
    }
    for(const auto& request:plan.requests)if(request.stage==stage && request.amount>0)++plan.pending;
    plan.status=OriginalCanalMaterialPlanStatus::Ok;
    return plan;
}
// 5D3730 on the phase-two part: keep the candidate set and route check in one
// place so the caller can refuse before it withdraws or allocates anything.
// The route origin is the part's project access point: most canal sections
// have no road of their own, so 56D170/56E290 resolve the nearest selected
// part road. Only a caller without that map falls back to the part's own saved
// road point. HYPOTHESIS(canal-material-part-road): 5D3730's +1A4 virtual is
// the same access point the worker dispatch uses; verify the query on a live
// mixed-reachability trajectory.
inline std::optional<OriginalCanalStoneSource> originalMonumentMaterialSource(
    const OriginalFigureUpdateContext& figures,size_t partSlot,int32_t amount,int resource,int partType,
    const std::optional<OriginalBuildingRoadAccess>& access=std::nullopt){
    if(amount<=0||!figures.buildings||!figures.goods||!figures.passability||!figures.cropBase||
       figures.activeSide==0||*figures.activeSide>228||figures.roadNetworks.size()!=51984||
       figures.passability->cells.size()!=51984)return std::nullopt;
    const auto part=figures.buildings->find(partSlot);
    if(part==figures.buildings->end()||part->second.type!=partType||
       (partType==83&&!part->second.canalConstruction))return std::nullopt;
    if(figures.goods->unavailable[size_t(resource)])return std::nullopt;
    const int16_t originX=access?access->x:part->second.roadX;
    const int16_t originY=access?access->y:part->second.roadY;
    const int64_t partCell=int64_t(*figures.cropBase)+originX+228LL*originY;
    if(partCell<0||partCell>=51984)return std::nullopt;
    const uint8_t network=access&&access->network?*access->network:figures.roadNetworks[size_t(partCell)];
    if(!network)return std::nullopt; // 532... labels only road seeds
    std::optional<OriginalCanalStoneSource> best;
    unsigned bestLength=unsigned(-1);
    for(const auto& entry:*figures.buildings){
        const auto& b=entry.second;
        if(entry.first==partSlot||b.type!=0x36||b.alive!=1||!b.storage||!b.storagePolicy||
           *b.storagePolicy>=figures.goods->policies.size())continue;
        // 5D3A40 receives the canal caller's flag1, so a candidate accept byte
        // of2 is allowed; only the station caller's flag0 rejects it. The
        // candidate stock test is therefore the bounded eligibility gate here.
        // HYPOTHESIS(canal-material-warehouse-gate): 5D3A40's virtual +264
        // availability and +1A4 road point are not decoded. The stock,
        // component and route checks stand in; a saved warehouse without
        // roadAccess is not excluded by this selector.
        int64_t stock=0;
        for(const auto& bay:*b.storage){
            if(bay.capacity!=400||bay.amount>400||bay.resource>28||(!bay.resource&&bay.amount))
                return std::nullopt;
            if(bay.resource==unsigned(resource))stock+=bay.amount;
        }
        if(stock<amount)continue;
        const int64_t cell=int64_t(*figures.cropBase)+b.roadX+228LL*b.roadY;
        if(cell<0||cell>=51984||figures.roadNetworks[size_t(cell)]!=network)continue;
        bool reached=false;
        const auto route=originalFigureEngineRoute(*figures.passability,originX,originY,
            b.roadX,b.roadY,0xb0c,4,&reached);
        if(!route)return std::nullopt; // unsupported passability/route boundary
        if(!reached)continue;
        const unsigned length=unsigned(route->size());
        if(!best||length<bestLength||(length==bestLength&&entry.first<best->warehouse)){
            best=OriginalCanalStoneSource{entry.first,b.roadX,b.roadY,int32_t(stock)};
            bestLength=length;
        }
    }
    return best;
}
inline std::optional<OriginalCanalStoneSource> originalCanalStoneSource(
    const OriginalFigureUpdateContext& figures,size_t partSlot,int32_t amount,
    const std::optional<OriginalBuildingRoadAccess>& access=std::nullopt){
    return originalMonumentMaterialSource(figures,partSlot,amount,kOriginalCanalStoneResource,83,access);
}
// 4EA050/4C9250 slot reuse for the cart figures. The caller keeps the whole
// context on refusal, so a failed follower allocation never publishes a leader.
inline std::optional<size_t> originalCanalAllocateFigure(OriginalFigureUpdateContext& figures,
    OriginalFigure figure,int16_t x,int16_t y){
    if(!figures.services||!figures.services->allocationSerial||!figures.cropBase||figures.activeSide==0||
       *figures.activeSide>228||figures.cellHeads.size()!=51984)return std::nullopt;
    const int64_t cell=int64_t(*figures.cropBase)+x+228LL*y;
    if(cell<0||cell>=51984)return std::nullopt;
    size_t slot=0;
    for(unsigned attempt=0;attempt<6&&!figures.freeSlots.empty();++attempt){
        const auto candidate=figures.freeSlots.front();figures.freeSlots.erase(figures.freeSlots.begin());
        if(attempt==5)break;
        if(candidate&&candidate<2000&&figures.figures.count(candidate)&&!figures.figures.at(candidate).alive){
            slot=candidate;break;
        }
    }
    if(!slot)return std::nullopt;
    figure.slot=slot;figure.alive=1;figure.progress=20;
    figure.x=figure.priorX=figure.homeX=x;figure.y=figure.priorY=figure.homeY=y;figure.cell=uint32_t(cell);
    figure.subX=originalFigureWord(20*x);figure.subY=originalFigureWord(20*y);
    figure.allocationSerial=uint16_t((*figures.services->allocationSerial)++);
    figures.allocationEvents.push_back({slot,figure.allocationSerial});
    figure.allocationPhase=figure.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*figures.services)&3);
    size_t tail=figures.cellHeads.at(size_t(cell));
    if(!tail)figures.cellHeads.at(size_t(cell))=uint16_t(slot);
    else {std::set<size_t> seen;
        while(figures.figures.at(tail).next){if(!seen.insert(tail).second)return std::nullopt;
            tail=figures.figures.at(tail).next;}
        figures.figures.at(tail).next=uint16_t(slot);}
    figures.figures.at(slot)=figure;figures.primaryImageInputs.erase(slot);
    figures.allocatedSlots.insert(slot);++figures.allocationCount;
    figures.highestLiveSlot=std::max(figures.highestLiveSlot,slot);
    return slot;
}
// 56EA60's three figures. The type-19 leader carries the withdrawn load and
// the part slot; the two type-20 companions only follow the chain. Home is the
// warehouse road point, destination is the part's road point.
// 56EB3D calls 4D6AC0 on the leader: bulk goods get actions 6/8,
// other construction cargo gets 7/9.
inline std::string originalMonumentDispatchCart(OriginalFigureUpdateContext& figures,size_t partSlot,
    int32_t amount,OriginalCanalCartOrder& order,int resource,int partType,
    const std::optional<OriginalBuildingRoadAccess>& access=std::nullopt){
    if(amount<=0)return "canal_material_empty_request";
    const auto source=originalMonumentMaterialSource(figures,partSlot,amount,resource,partType,access);
    if(!source)return "canal_material_no_stone_source";
    const auto part=figures.buildings->find(partSlot);
    if(part==figures.buildings->end()||part->second.type!=partType||
       (partType==83&&!part->second.canalConstruction))return "canal_material_inconsistent_part";
    auto& warehouse=figures.buildings->at(source->warehouse);
    OriginalFigure leader;leader.type=19;leader.action=19;leader.subtype=uint8_t(resource);
    leader.owner=int16_t(source->warehouse);leader.counter=30;leader.delivery=int16_t(partSlot);
    leader.movementMode=7;leader.destinationX=access?access->x:part->second.roadX;
    leader.destinationY=access?access->y:part->second.roadY;
    const auto cart=originalCanalAllocateFigure(figures,leader,source->roadX,source->roadY);
    if(!cart)return "canal_material_figure_pool";
    const bool bulk=originalFigureBulkGoods(leader);
    OriginalFigure second;second.type=20;second.action=bulk?6:7;second.leaderLink=int16_t(*cart);
    const auto secondSlot=originalCanalAllocateFigure(figures,second,source->roadX,source->roadY);
    if(!secondSlot)return "canal_material_figure_pool";
    OriginalFigure third;third.type=20;third.action=bulk?8:9;third.subtype=uint8_t(resource);third.leaderLink=int16_t(*secondSlot);
    const auto thirdSlot=originalCanalAllocateFigure(figures,third,source->roadX,source->roadY);
    if(!thirdSlot)return "canal_material_figure_pool";
    figures.figures.at(*cart).follower=int16_t(*secondSlot);
    figures.figures.at(*secondSlot).follower=int16_t(*thirdSlot);
    const auto remaining=originalFigureStorageWithdraw(warehouse,unsigned(resource),
        unsigned(amount),true,*figures.goods);
    if(!remaining)return "canal_material_storage_unbound";
    const int loaded=amount-int(*remaining);
    if(loaded<=0)return "canal_material_no_stone_source";
    figures.figures.at(*cart).amount=int16_t(loaded);
    order=OriginalCanalCartOrder{*cart,source->warehouse,loaded};
    return {};
}
inline std::string originalCanalDispatchCart(OriginalFigureUpdateContext& figures,size_t partSlot,
    int32_t amount,OriginalCanalCartOrder& order,
    const std::optional<OriginalBuildingRoadAccess>& access=std::nullopt){
    return originalMonumentDispatchCart(figures,partSlot,amount,order,kOriginalCanalStoneResource,83,access);
}
// The figure link is the storage writer. Mirror a cart withdrawal into the
// saved building record so a checkpoint or the next building-phase republish
// cannot show the pre-withdrawal bays. Figure-only callers have no record.
inline void originalCombinedCanalPublishWarehouseDebit(OriginalCombinedState& city,size_t warehouse){
    if(!city.figures.buildings)return;
    const auto link=city.figures.buildings->find(warehouse);
    const auto record=city.buildings.find(warehouse);
    if(link==city.figures.buildings->end()||!link->second.storage||
       record==city.buildings.end()||!record->second.state.building.imageInputs)return;
    record->second.state.building.imageInputs->compartments=link->second.storage;
}
inline std::optional<OriginalBuildingRoadAccess> originalCombinedCanalJobRoad(
    const OriginalCombinedState& city,const std::vector<OriginalBuildingMonumentRecord>& parts,size_t job);
// 56E600/56EA60 on the due scan. The +0x30 jobs are published first; each
// pending part without a live +0x40 order asks 5D3730 for a warehouse and
// 56EA60 for a cart chain. Unsupported storage/map shapes return a refusal
// before the copied context is committed; an empty source is a normal wait,
// exactly like 56EA60 returning zero. A live cart is never ordered twice.
// HYPOTHESIS(canal-material-stage-rollover): 56B920 accepts the [1,2)
// interval only while a part stays below phase 2, and the next due scan advances
// 56CD18 to the installed row 2 ([2,3)); the stage write is withheld until the
// transport exists so a refused pass leaves the saved stage and queue untouched.
inline std::string originalCombinedCanalMaterialBoundary(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    if(!city.canalWork || city.canalWork->plannedParts!=parts.size() || parts.empty())return {};
    const int stage=parts.front().stage;
    bool material=stage==2;
    if(stage==1)material=std::all_of(parts.begin(),parts.end(),[](const auto& row){return row.phase==2;});
    if(!material)return {};
    if(!city.figures.buildings)return "canal_material_inputs";
    for(auto it=city.canalWork->cartOrders.begin();it!=city.canalWork->cartOrders.end();){
        const auto cart=city.figures.figures.find(it->second.cart);
        if(cart==city.figures.figures.end()||cart->second.alive!=1||cart->second.amount<=0)
            it=city.canalWork->cartOrders.erase(it);
        else ++it;
    }
    const auto plan=originalCanalPlanMaterialRequests(city.canalWork->materialRequests,parts,*city.figures.buildings);
    if(plan.status!=OriginalCanalMaterialPlanStatus::Ok)
        return std::string("canal_material_")+originalCanalMaterialPlanStatusName(plan.status);
    if(!plan.pending){
        city.canalWork->materialRequests=plan.requests;
        return "canal_materials_complete_worker_unbound";
    }
    auto next=city.figures;auto work=*city.canalWork;
    work.materialRequests=plan.requests;
    size_t dispatched=0;std::set<size_t> debited;
    for(const auto& request:plan.requests){
        if(request.amount<=0||work.cartOrders.count(request.part))continue;
        std::optional<OriginalBuildingRoadAccess> access;
        if(city.buildingContext&&city.buildingContext->poolHookRoadAccess){
            // 56EA60 and 56E290 query the same project access road. A missing
            // part or road record is unsupported; no selected road at all is a
            // normal wait, exactly like 5D3730 finding no entry.
            const auto& roads=*city.buildingContext->poolHookRoadAccess;
            for(const auto& part:parts)if(!city.buildings.count(part.slot)||
                roads.find(part.slot)==roads.end())return "canal_material_access_inputs";
            access=originalCombinedCanalJobRoad(city,parts,request.part);
            if(!access)continue;
        }
        OriginalCanalCartOrder order;
        const auto status=originalCanalDispatchCart(next,request.part,
            std::min(request.amount,kOriginalCanalCartCapacity),order,access);
        if(!status.empty()){
            if(status=="canal_material_no_stone_source")continue;
            return status; // unsupported input; the copied context is discarded
        }
        work.cartOrders.emplace(request.part,order);debited.insert(order.warehouse);++dispatched;
    }
    city.figures=std::move(next);city.canalWork=std::move(work);
    for(size_t warehouse:debited)originalCombinedCanalPublishWarehouseDebit(city,warehouse);
    if(dispatched)return "canal_material_dispatched";
    return city.canalWork->cartOrders.empty()?"canal_material_source_wait":"canal_material_transport_pending";
}
inline bool originalCombinedCanalWaiting(const OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts,bool allowEligible){
    if(!city.canalWork || !city.buildingContext || parts.empty() ||
       city.canalWork->plannedParts!=parts.size())return false;
    if(city.canalWork->containersBound)return originalCombinedCanalContainersWaiting(city,parts,allowEligible);
    if(parts.front().stage==1){
        // HYPOTHESIS(canal-second-worker-stage): the installed [1,2) worker
        // jobs use the same 56D8A0 lifecycle as the validated [0,1) jobs.
        // Normalize only this bounded all-parts stage for the existing checks.
        if(!city.canalWork->phaseOnePlan||!city.figures.buildings)return false;
        auto normalized=city;auto rows=parts;
        normalized.canalWork->phaseOneWorkerStage=true;
        for(size_t i=0;i<rows.size();++i){auto& row=rows[i];
            if(row.phase<1||row.phase>2||row.stage!=(i==0?1:0))return false;
            --row.phase;row.stage=0;
            auto link=normalized.figures.buildings->find(row.slot);
            if(link==normalized.figures.buildings->end()||!link->second.canalConstruction)return false;
            --link->second.canalConstruction->phase;
        }
        for(auto& job:normalized.canalWork->waitingPhases){if(job.second!=1)return false;--job.second;}
        normalized.buildingContext->monumentRegistry=rows;
        return originalCombinedCanalWaiting(normalized,rows,allowEligible);
    }
    const auto& context=*city.buildingContext;
    if(!context.monumentDefinitions || !context.statistics ||
       !context.statistics->religionBonusEnabled ||
       (*context.statistics->religionBonusEnabled && !context.statistics->religionBonus))return false;
    const auto found=context.monumentDefinitions->find(83);
    if(found==context.monumentDefinitions->end() || found->second.size()!=parts.size())return false;
    const size_t main=parts.front().slot;
    if(main==0 || main>=4000 || parts.size()>4000-main)return false;
    const auto& waiting=city.canalWork->waitingParts;
    std::set<size_t> activeParts;
    std::set<size_t> phaseOneParts;
    for(size_t i=0;i<parts.size();++i){
        const auto& part=parts[i];
        if(found->second[i]!=9 || part.type!=83 || part.part!=int(i) || part.slot!=main+i ||
           part.identity!=part.slot || part.phase<0 || part.phase>1 || part.stage!=0)return false;
        if(part.phase==1)phaseOneParts.insert(part.slot);
        const auto live=city.buildings.find(part.slot);
        if(live==city.buildings.end() || live->second.state.building.type!=83 ||
           live->second.state.inputs.model!=int(i) || live->second.state.inputs.identity!=part.slot ||
           (live->second.state.inputs.alive!=1 && live->second.state.inputs.alive!=3))return false;
    }
    for(const auto& assignment:city.canalWork->assignedJobs){
        const auto worker=city.figures.figures.find(assignment.second);
        if(worker!=city.figures.figures.end() && worker->second.alive==1 &&
           (worker->second.action==14 || ((!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage) && worker->second.action==13)))
            activeParts.insert(size_t(worker->second.delivery));
    }
    for(const auto& entry:city.figures.figures){
        const auto& worker=entry.second;
        if(worker.alive!=1 || worker.type!=10 || worker.subtype!=102 ||
           (worker.action!=13 && worker.action!=14))continue;
        // HYPOTHESIS(canal-live-job-lifecycle): a replaced job can leave
        // its former worker on a claimed part before the first completion.
        if(!phaseOneParts.empty() || city.canalWork->phaseOneWorkerStage || (worker.action==14 && !activeParts.count(size_t(worker.delivery)) &&
           originalCanalActiveRetiredJob(city,worker,true)))activeParts.insert(size_t(worker.delivery));
    }
    if(!phaseOneParts.empty() && ((!city.canalWork->assignedJobs.empty() && waiting.empty()) ||
       city.canalWork->assignedJobs.size()>3 || activeParts.size()>3))return false;
    if(!waiting.empty()){
        std::vector<size_t> expected;
        // The bound stage-zero interval is [0,1), independently for each part.
        for(const auto& part:parts)if(!activeParts.count(part.slot) && !phaseOneParts.count(part.slot))expected.push_back(part.slot);
        if(waiting!=expected)return false;
        for(size_t slot:waiting){const auto phase=city.canalWork->waitingPhases.find(slot);
            if(phase!=city.canalWork->waitingPhases.end() && phase->second!=0)return false;}
    }
    int campLimit=3; // 56D50D sets this once per registry search.
    bool eligibleCamp=false;
    for(const auto& [id,b]:city.buildings){
        const auto& inputs=b.state.inputs;
        if(inputs.alive!=1 && inputs.alive!=3)continue;
        // 562F70 rejects stoneworks, ironworks, warehouses, inspectors and ruins; 56D56A skips non-camp
        // types before capacity reads. Require live slot identity as well.
        if(b.state.building.type==36 || b.state.building.type==38 || b.state.building.type==40 || b.state.building.type==54 || b.state.building.type==124 || b.state.building.type==161){
            if(inputs.identity!=id || id>=city.postFigureRegistry.size() ||
               city.postFigureRegistry[id].type0x14!=b.state.building.type || city.postFigureRegistry[id].live0x04!=inputs.alive)return false;
            continue;
        }
        if(b.state.building.type==233){
            if(inputs.identity!=id)return false;
            if(!inputs.enabled)continue; // 56D578 -> virtual +78
            // 56D590 reduces the same limit at each enabled camp in slot order.
            if(!inputs.supplierStatus || *inputs.supplierStatus<0 || !context.employmentModel)return false;
            const auto model=context.employmentModel->find(233);
            if(model==context.employmentModel->end() || model->second<=0)return false;
            const int staffing=inputs.laborDisabled?0:int(int64_t(inputs.workers)*100/model->second);
            if(staffing<50)campLimit-=3;
            else if(staffing<70)campLimit-=2;
            else if(staffing<80)--campLimit;
            if(*inputs.supplierStatus<campLimit){eligibleCamp=true;if(!allowEligible)return false;}
            continue;
        }
        if(!originalCanalWaitingBuildingType(b.state.building.type))return false;
        if(b.state.building.type==83 && (id<main || id-main>=parts.size()))return false;
    }
    for(size_t id=0;id<city.postFigureRegistry.size();++id){
        const auto& slot=city.postFigureRegistry[id];
        if(slot.live0x04!=1 && slot.live0x04!=3)continue;
        if(slot.type0x14==36 || slot.type0x14==40 || slot.type0x14==54 || slot.type0x14==124 || slot.type0x14==161){
            const auto live=city.buildings.find(id);
            if(live==city.buildings.end() || live->second.state.building.type!=slot.type0x14 ||
               live->second.state.inputs.identity!=id || live->second.state.inputs.alive!=slot.live0x04)return false;
            continue;
        }
        if(slot.type0x14==233){
            const auto live=city.buildings.find(id);
            if(live==city.buildings.end() || live->second.state.building.type!=233)return false;
            continue;
        }
        if(!originalCanalWaitingBuildingType(uint16_t(slot.type0x14)))return false;
    }
    size_t laborers=0,returning=0,approaching=0,working=0;
    // HYPOTHESIS(canal-returning-reload-queue): the manager's transient jobs
    // are rebuilt after reload without inventing a link to a returning figure.
    // Admit only a single camp occupant when no camp can dispatch another.
    const auto unlinkedReloadReturn=[&](const OriginalFigure& f){
        const auto camp=city.buildings.find(size_t(f.owner));
        return !eligibleCamp && city.canalWork->assignedJobs.empty() && f.action==16 &&
            f.alive==1 && f.type==10 && f.subtype==102 && f.owner>0 && f.delivery==f.owner &&
            camp!=city.buildings.end() && camp->second.state.building.type==233 &&
            camp->second.state.inputs.supplierStatus==1 && camp->second.state.inputs.primaryFigure==int(f.slot);
    };
    for(const auto& entry:city.figures.figures){
        const auto& figure=entry.second;
        if(!figure.alive)continue;
        if(figure.type>=80 && figure.type<=82)return false;
        if(figure.type!=10)continue;
        if((!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage) && ++laborers>3)return false;
        const auto assignment=std::find_if(city.canalWork->assignedJobs.begin(),city.canalWork->assignedJobs.end(),
            [&](const auto& item){return item.second==figure.slot;});
        if((figure.action==15 || figure.action==16) && (!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage)){
            const auto camp=city.buildings.find(size_t(figure.owner));
            if(figure.alive!=1 || figure.subtype!=102 || figure.delivery<=0 ||
               (figure.action==16 && figure.delivery!=figure.owner) || camp==city.buildings.end() ||
               camp->second.state.building.type!=233 || !camp->second.state.inputs.supplierStatus)return false;
            if(assignment==city.canalWork->assignedJobs.end()){
                // HYPOTHESIS(canal-returning-worker-redispatch): job1's link
                // may be overwritten while its former worker still returns.
                const bool stageReturn=city.canalWork->phaseOneWorkerStage && figure.route>0 && figure.route<1000 &&
                    city.figures.services && city.figures.services->routeOwners[size_t(figure.route)]==int(figure.slot) &&
                    (figure.action==16 || originalCombinedCanalRoot(city,size_t(figure.delivery))==size_t(figure.delivery));
                if(!stageReturn && !unlinkedReloadReturn(figure) && !originalCanalActiveRetiredJob(city,figure,true) &&
                   (figure.action!=16 || *camp->second.state.inputs.supplierStatus!=2 ||
                   city.canalWork->assignedJobs.size()!=1 ||
                   camp->second.state.inputs.primaryFigure!=int(city.canalWork->assignedJobs.begin()->second)))return false;
            }else if((*camp->second.state.inputs.supplierStatus<1 || *camp->second.state.inputs.supplierStatus>3) ||
                     ((phaseOneParts.count(assignment->first) || std::find(waiting.begin(),waiting.end(),assignment->first)==waiting.end()) &&
                      !originalCanalDetachedJobValid(city,assignment->first,figure)) ||
                     (figure.action==15 && originalCombinedCanalRoot(city,assignment->first)!=size_t(figure.delivery)))return false;
            if(++returning>3)return false;
            continue;
        }
        if((figure.action==12 || (figure.action==13 && phaseOneParts.empty()&&!city.canalWork->phaseOneWorkerStage)) && assignment!=city.canalWork->assignedJobs.end()){
            const auto camp=city.buildings.find(size_t(figure.owner));
            if(figure.alive!=1 || figure.subtype!=102 || camp==city.buildings.end() ||
               (!phaseOneParts.empty() && figure.action!=12) ||
               (figure.action==12 && assignment->first!=size_t(figure.delivery)) ||
               std::find(waiting.begin(),waiting.end(),assignment->first)==waiting.end() ||
               camp->second.state.building.type!=233 ||
               camp->second.state.inputs.supplierStatus.value_or(0)<=0)return false;
            if((!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage) && ++approaching>3)return false;
            continue;
        }
        if(!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage){
            // HYPOTHESIS(canal-mixed-worker-scan): after 56DB50 removes a
            // selected part from the pending queue, its job link remains
            // while this worker walks to or works on that distinct part.
            if((figure.action!=13 && figure.action!=14) ||
               (assignment==city.canalWork->assignedJobs.end() && !originalCanalActiveRetiredJob(city,figure,true)) ||
               !city.figures.buildings || figure.alive!=1 || figure.subtype!=102 || figure.delivery<=0 ||
               !activeParts.count(size_t(figure.delivery)) || phaseOneParts.count(size_t(figure.delivery)) ||
               (assignment!=city.canalWork->assignedJobs.end() &&
                std::find(waiting.begin(),waiting.end(),assignment->first)==waiting.end() &&
                !originalCanalDetachedJobValid(city,assignment->first,figure)))return false;
            const auto part=city.figures.buildings->find(size_t(figure.delivery));
            const auto camp=city.buildings.find(size_t(figure.owner));
            if(part==city.figures.buildings->end() || part->second.type!=83 ||
               !part->second.canalPartWorker ||
               (figure.action==13 && *part->second.canalPartWorker!=0) ||
               (figure.action==14 && *part->second.canalPartWorker!=int32_t(figure.slot)) ||
               camp==city.buildings.end() || camp->second.state.building.type!=233 || ++working>3)return false;
            continue;
        }
        // HYPOTHESIS(canal-assigned-work-scan): a laborer already working on
        // its part keeps its claim when the camp cannot dispatch another.
        if(figure.alive!=1 || figure.subtype!=102 || figure.action!=14 || !city.figures.buildings)return false;
        const auto part=city.figures.buildings->find(size_t(figure.delivery));
        const auto camp=city.buildings.find(size_t(figure.owner));
        if(part==city.figures.buildings->end() || part->second.type!=83 ||
           part->second.canalPartWorker!=int32_t(figure.slot) || camp==city.buildings.end() ||
           camp->second.state.building.type!=233 || camp->second.state.inputs.supplierStatus.value_or(0)<=0)return false;
    }
    if(!phaseOneParts.empty()||city.canalWork->phaseOneWorkerStage){
        // HYPOTHESIS(canal-live-job-lifecycle): +50 references survive until
        // reused, independently of work parts, return routes and camp primary.
        // Validate each relationship and the camp count, not worker ordering.
        if(returning+working+approaching!=laborers || activeParts.size()!=working)return false;
        std::set<size_t> linked;
        for(const auto& [job,slot]:city.canalWork->assignedJobs){
            if(!slot || !linked.insert(slot).second)return false;
            const auto f=city.figures.figures.find(slot);if(f==city.figures.figures.end())return false;
            if(std::find(waiting.begin(),waiting.end(),job)==waiting.end() && !originalCanalDetachedJobValid(city,job,f->second))return false;
            if(f->second.alive==0 && f->second.type==0 && f->second.subtype==0 && f->second.action==0 && f->second.owner==0 &&
               f->second.delivery==0 && f->second.route==0 && std::count(city.figures.freeSlots.begin(),city.figures.freeSlots.end(),slot)==1)continue;
            if(f->second.alive!=1 || f->second.type!=10 || f->second.subtype!=102)return false;
        }
        size_t campId=0,live=0;bool primaryValid=false;
        for(const auto& [slot,f]:city.figures.figures){
            if(f.alive!=1 || f.type!=10)continue;
            if(f.owner<=0 || (campId && campId!=size_t(f.owner)))return false;
            campId=size_t(f.owner);++live;
            const bool stageReturn=city.canalWork->phaseOneWorkerStage && (f.action==15||f.action==16) && f.route>0 && f.route<1000 &&
                city.figures.services && city.figures.services->routeOwners[size_t(f.route)]==int(f.slot);
            if(!linked.count(slot) && !stageReturn && !unlinkedReloadReturn(f) && !originalCanalActiveRetiredJob(city,f,true)){
                const auto camp=city.buildings.find(campId);
                if(f.action!=16 || f.delivery!=f.owner || camp==city.buildings.end() ||
                   camp->second.state.inputs.supplierStatus.value_or(0)!=2 || city.canalWork->assignedJobs.size()!=1 ||
                   camp->second.state.inputs.primaryFigure!=int(city.canalWork->assignedJobs.begin()->second))return false;
            }
        }
        if(campId){const auto camp=city.buildings.find(campId);
            if(camp==city.buildings.end() || camp->second.state.building.type!=233 ||
               camp->second.state.inputs.supplierStatus.value_or(-1)!=int(live))return false;
            const int primary=camp->second.state.inputs.primaryFigure;primaryValid=primary==0;
            if(primary>0){const auto f=city.figures.figures.find(size_t(primary));
                primaryValid=f!=city.figures.figures.end() && f->second.alive==1 && f->second.type==10 && f->second.owner==int(campId);}
            if(!primaryValid)return false;
        }else{
            for(const auto& [id,b]:city.buildings)if(b.state.building.type==233 &&
                (b.state.inputs.alive==1 || b.state.inputs.alive==3) &&
                (b.state.inputs.supplierStatus.value_or(-1)!=0 || b.state.inputs.primaryFigure!=0))return false;
            // HYPOTHESIS(canal-idle-recycled-links): each retained +50 link
            // above is independently validated against the cleared free pool;
            // multiple such links do not occupy a live camp worker.
        }
    }
    return true;
}
// HYPOTHESIS(canal-first-dispatch): 567540 selects the nearest part with a
// road. The represented stage-zero queue and a single camp bound this path.
// 56E290's completion target is the same nearest selected project road that
// 56D170's working dispatch and 56EA60's cart destination use; the duplicate
// loop below must stay distance- and tie-compatible with
// originalCombinedCanalJobRoad.
inline std::optional<std::pair<int16_t,int16_t>> originalCombinedCanalCompletionRoad(
    const OriginalCombinedState& city,const OriginalFigure& worker){
    // 56E290 also resolves this road for the phase-two type-82 successors.
    const bool mason=worker.type==kOriginalCanalMasonType&&
        (worker.action==7||worker.action==8||worker.action==10||worker.action==11);
    if(!(worker.action==14||mason) || worker.delivery<=0 || !city.buildingContext ||
       !city.buildingContext->monumentRegistry || !city.buildingContext->poolHookRoadAccess)return std::nullopt;
    const auto active=city.buildings.find(size_t(worker.delivery));
    if(active==city.buildings.end())return std::nullopt;
    int best=INT32_MAX;std::optional<std::pair<int16_t,int16_t>> result;
    for(const auto& part:*city.buildingContext->monumentRegistry){
        const auto b=city.buildings.find(part.slot);
        const auto road=city.buildingContext->poolHookRoadAccess->find(part.slot);
        if(b==city.buildings.end() || road==city.buildingContext->poolHookRoadAccess->end())return std::nullopt;
        if(!road->second.selected)continue;
        // HYPOTHESIS(canal-completed-part-road): 56E290 queries with its
        // first part argument; its second becomes the worker's delivery.
        const int distance=std::abs(int(active->second.state.building.x)-int(b->second.state.building.x))+
            std::abs(int(active->second.state.building.y)-int(b->second.state.building.y));
        if(distance<best){best=distance;result=std::make_pair(road->second.x,road->second.y);}
    }
    return result;
}
// 56D170 walks the ordered +50 queue and skips jobs already present in
// +60. Action-12 workers represent that admitted travel queue here.
inline std::optional<size_t> originalCombinedCanalDispatchJob(const OriginalCombinedState& city){
    if(!city.canalWork||!city.buildingContext||!city.buildingContext->monumentRegistry||city.buildingContext->monumentRegistry->empty())return std::nullopt;
    const int stage=city.buildingContext->monumentRegistry->front().stage;
    if(stage<0||stage>1)return std::nullopt;
    for(size_t job:city.canalWork->waitingParts){
        if(city.canalWork->containersBound){bool inTransit=false;
            for(const auto& [worker,part]:city.canalWork->travelJobs){(void)worker;if(part==job){inTransit=true;break;}}
            if(!inTransit)return job;continue;}
        const auto phase=city.canalWork->waitingPhases.find(job);
        if(phase==city.canalWork->waitingPhases.end()||phase->second!=stage)return std::nullopt;
        bool traveling=false;
        for(const auto& entry:city.figures.figures){const auto& worker=entry.second;
            if(worker.alive==1&&worker.type==10&&worker.action==12&&size_t(worker.delivery)==job){
                const auto link=city.canalWork->assignedJobs.find(job);
                if(worker.subtype!=102||link==city.canalWork->assignedJobs.end()||link->second!=worker.slot)return std::nullopt;
                traveling=true;
            }}
        if(!traveling)return job;
    }
    return std::nullopt;
}
// 56D703..56D7ED initializes the shared construction worker and then selects
// action 7 for a specialist or 12/subtype 102 for a canal laborer.
inline bool originalCombinedAllocateConstructionWorker(OriginalCombinedState& city,size_t job,size_t campId,
    int busy,const OriginalBuildingRoadAccess& target,uint8_t type,int requirement=102){
    auto& c=*city.buildingContext;
    auto& f=city.figures;
    auto& inputs=city.buildings.at(campId).state.inputs;
    c.figures.emplace();c.figureStationary.emplace();
    for(const auto& e:f.figures){if(e.first!=c.figures->size())return false;
        c.figures->push_back(e.second);c.figureStationary->operator[](e.first)=e.second.formationStationary;}
    c.figureServices=f.services;c.figureCellHeads=f.cellHeads;c.freeFigureSlots=f.freeSlots;
    c.highestFigureSlot=f.highestLiveSlot;c.figureSpeechCounters=f.speechCounters;c.figureSpeechCounts=f.speechCounts;
    c.allocationEvents.clear();
    const size_t before=c.allocatedFigures.size();
    auto allocated=originalBuildingAllocateService(c,type,1,inputs.roadX,inputs.roadY,4);
    if(!allocated || !*allocated)return false;
    if(type!=80&&city.canalWork&&!city.canalWork->containersBound)
        for(const auto& assignment:city.canalWork->assignedJobs)
            if(assignment.first!=job&&assignment.second==*allocated)return false;
    const size_t slot=*allocated;f.services=c.figureServices;f.cellHeads=*c.figureCellHeads;
    f.freeSlots=c.freeFigureSlots;f.highestLiveSlot=c.highestFigureSlot;f.speechCounters=c.figureSpeechCounters;
    for(const auto& figure:*c.figures)f.figures.at(figure.slot)=figure;
    auto& worker=f.figures.at(slot);worker.owner=int16_t(campId);worker.delivery=int16_t(job);
    worker.destinationX=target.x;worker.destinationY=target.y;worker.roamLimit=1000;
    worker.roamTurn=2;worker.movementMode=1;worker.action=type==kOriginalCanalLaborerType?(requirement==102?12:requirement==101?17:7):7;
    if(type==kOriginalCanalLaborerType){worker.subtype=uint8_t(requirement);if(requirement==100)worker.amount=100;}
    if(!originalFigureGenerateRoute(worker,f))return false;
    const bool sharedEntrance=worker.direction==8&&originalGenericMonumentConstructionType(city.buildings.at(job).state.building.type);
    if(!worker.route&&!sharedEntrance){
        if(type==kOriginalCanalLaborerType&&requirement==102)return false;
        worker.movementMode=19;
        if(!originalFigureGenerateRoute(worker,f))return false;
    }
    inputs.primaryFigure=int16_t(slot);inputs.supplierStatus=std::max(busy,0)+1;f.buildings->at(campId).primaryFigure=int16_t(slot);
    f.buildings->at(campId).canalCampWorkers=*inputs.supplierStatus;
    f.allocationEvents.insert(f.allocationEvents.end(),c.allocationEvents.begin(),c.allocationEvents.end());
    for(size_t n=before;n<c.allocatedFigures.size();++n)f.allocatedSlots.insert(c.allocatedFigures[n]);
    ++f.allocationCount;++f.buildingAllocationCount;f.primaryImageInputs.erase(slot);
    return true;
}
inline bool originalCombinedCanalAllocateWorker(OriginalCombinedState& city,size_t job,size_t campId,
    int busy,const OriginalBuildingRoadAccess& target,uint8_t type){
    if(!originalCombinedAllocateConstructionWorker(city,job,campId,busy,target,type))return false;
    const size_t slot=size_t(city.buildings.at(campId).state.inputs.primaryFigure);
    city.canalWork->assignedJobs[job]=slot;
    return !city.canalWork->containersBound||city.canalWork->travelJobs.emplace(slot,job).second;
}
inline std::optional<OriginalBuildingRoadAccess> originalCombinedCanalJobRoad(
    const OriginalCombinedState& city,const std::vector<OriginalBuildingMonumentRecord>& parts,size_t job){
    const auto& c=*city.buildingContext;
    if(!c.poolHookRoadAccess)return std::nullopt;
    auto jobBuilding=city.buildings.find(job);if(jobBuilding==city.buildings.end())return std::nullopt;
    int best=INT32_MAX;std::optional<OriginalBuildingRoadAccess> target;
    for(const auto& part:parts){const auto b=city.buildings.find(part.slot);const auto road=c.poolHookRoadAccess->find(part.slot);
        if(b==city.buildings.end()||road==c.poolHookRoadAccess->end())return std::nullopt;
        if(!road->second.selected)continue;
        const int distance=std::abs(int(jobBuilding->second.state.building.x)-int(b->second.state.building.x))+
                           std::abs(int(jobBuilding->second.state.building.y)-int(b->second.state.building.y));
        if(distance<best){best=distance;target=road->second;}}
    return target;
}
// 56D4D0 starts at capacity three for camp 233 and one for guild 235.
// The staffing adjustment carries forward as it scans buildings in slot order.
inline std::optional<size_t> originalCombinedWorkerSource(const OriginalCombinedState& city,
    const OriginalBuildingRoadAccess& target,int ownerType,const OriginalPostFigureRecordScalars& profile,
    bool sameNetwork=false){
    const auto& c=*city.buildingContext;
    size_t campId=0;
    int limit=ownerType==233?3:1,distanceBest=INT32_MAX;
    for(const auto& [id,b]:city.buildings){const auto& in=b.state.inputs;
        if(b.state.building.type!=ownerType||(in.alive!=1&&in.alive!=3)||!in.enabled)continue;
        if(sameNetwork){
            if(!c.cropBase||!target.network||c.roadNetworks.size()!=51984)return std::nullopt;
            const int cell=int(*c.cropBase)+in.roadX+228*in.roadY;
            if(!in.workers||in.laborDisabled||cell<0||cell>=51984||c.roadNetworks[cell]!=*target.network)continue;
        }
        // 56D5B4 compares the signed +78 with the staffing limit.
        if(!in.supplierStatus)return std::nullopt;
        if(profile.field0x20<500){
            if(!c.employmentModel)return std::nullopt;
            const auto model=c.employmentModel->find(ownerType);
            if(model==c.employmentModel->end()||model->second<=0)return std::nullopt;
            const int percent=in.laborDisabled?0:int(int64_t(in.workers)*100/model->second);
            if(percent<50)limit-=3;else if(percent<70)limit-=2;else if(percent<80)--limit;}
        if(*in.supplierStatus>=limit)continue;
        const int dx=std::abs(int(target.x)-int(b.state.building.x)),dy=std::abs(int(target.y)-int(b.state.building.y));
        const int distance=std::max(dx,dy)/2+std::min(dx,dy);
        if(distance<distanceBest){distanceBest=distance;campId=id;}
    }
    return campId;
}

inline bool originalCombinedGenericMonumentPhases(OriginalCombinedState& city){
    if(!city.buildingContext||!city.buildingContext->monumentRegistry)return true;
    for(auto& row:*city.buildingContext->monumentRegistry){
        if(!originalGenericMonumentConstructionType(row.type)||!city.figures.buildings)continue;
        const auto link=city.figures.buildings->find(row.slot);
        if(link==city.figures.buildings->end()||!link->second.canalConstruction)continue;
        const auto phase=link->second.canalConstruction->phase;
        if(link->second.type!=row.type||phase<row.phase||phase>row.phase+1)return false;
        row.phase=phase;
    }
    return true;
}

// 56C880 queues each pending phase; 56D170 tries workers before the material
// orders. HYPOTHESIS(generic-monument-dispatch): unresolved joined-part and
// stock batching rules use one complete order per part and one dispatch of
// each kind per manager pass. Both links survive reload in the existing pool.
inline std::string originalCombinedGenericMonumentDispatch(OriginalCombinedState& city,size_t slot){
    auto& c=*city.buildingContext;
    auto& f=city.figures;
    auto& parts=*c.monumentRegistry;
    const auto head=std::lower_bound(parts.begin(),parts.end(),slot,
        [](const auto& row,size_t at){return row.slot<at;});
    if(head==parts.end()||head->slot!=slot||head->part)return "generic_monument_root";
    if(!originalGenericMonumentConstructionType(head->type))return {};
    const auto& stages=c.genericMonumentStages.at(head->type);
    if(std::none_of(stages.begin(),stages.end(),[&](const auto& row){return row.stage==head->stage;}))return {};
    if(!c.monumentDefinitions||!c.monumentDefinitions->count(head->type)||!c.poolHookRoadAccess||
        !c.cropBase||c.roadNetworks.size()!=51984||!f.buildings||!f.goods)
        return "generic_monument_dispatch_inputs";
    const auto& kinds=c.monumentDefinitions->at(head->type);
    if(kinds.size()>size_t(parts.end()-head))return "generic_monument_part_range";
    const std::vector<OriginalBuildingMonumentRecord> project(head,head+kinds.size());
    std::set<size_t> inTransit;
    for(const auto& [_,figure]:f.figures){
        if(figure.type==19&&figure.alive==1&&figure.delivery>0&&(figure.action==19||figure.action==20))
            inTransit.insert(size_t(figure.delivery));
    }
    bool sentWorker=false,sentCart=false;
    for(const auto& stage:stages){
        if(stage.stage!=head->stage)continue;
        if(stage.beg<0||stage.end<stage.beg||size_t(stage.end)>=kinds.size())return "generic_monument_stage_range";
        for(int ordinal=stage.beg;ordinal<=stage.end;++ordinal){
            auto& row=head[ordinal];
            if(row.slot!=slot+size_t(ordinal)||row.type!=head->type||row.part!=ordinal)return "generic_monument_part_order";
            if((row.state!=1&&row.state!=3)||row.phase>=stage.work||inTransit.count(row.slot))continue;
            auto link=f.buildings->find(row.slot);
            if(link==f.buildings->end())return "generic_monument_part_link";
            auto& part=link->second;
            // 56C996 -> 56C9B3 sends a phase below the interval to the
            // end-phase setter. Great Wall road virtual 7B99F0+24 is
            // 571090, and 576C40 admits phase 2. The archived stage-8
            // roads start at zero with no constructed worker state.
            if(row.type==253&&kinds[ordinal]==17&&row.phase==0&&stage.dir==1&&stage.work==2&&
               !part.canalConstruction&&!part.canalPartWorker.value_or(0)){
                // HYPOTHESIS(campaign-wall-road-phase-reset): no +25
                // pending-request flag survives the fresh MAP reconstruction.
                row.phase=stage.work;
                continue;
            }
            const size_t index=size_t(ordinal-stage.beg);
            if(row.phase<stage.dir||index>=stage.durations.size()||index>=stage.elevations.size()||
                size_t(row.phase-stage.dir)>=stage.durations[index].size())return "generic_monument_work_model";
            // HYPOTHESIS(generic-monument-wall-variant): the installed
            // earthen artwork identifies +5C=2; the stone model uses 3.
            const bool earthen=originalBuildingGreatWall(row.type)&&c.resourceGrowth&&
                part.cell<c.resourceGrowth->surface.image.size()&&
                (c.resourceGrowth->surface.image.at(part.cell)>>14)==8;
            const auto req=originalGenericMonumentRequirement(kinds[ordinal],row.phase,stage.elevations[index],earthen);
            if(!req)return "generic_monument_requirement";
            if(part.canalPartWorker.value_or(0))continue;
            if(!req->worker){
                ++row.phase;
                if(part.canalConstruction)part.canalConstruction->phase=row.phase;
                continue;
            }
            auto road=originalCombinedCanalJobRoad(city,project,row.slot);
            if(!road)continue;
            const int roadCell=int(*c.cropBase)+road->x+228*road->y;
            if(roadCell<0||roadCell>=51984)return "generic_monument_road_cell";
            road->network=c.roadNetworks[roadCell];
            if(!*road->network)continue;
            if(!part.canalConstruction)part.canalConstruction=OriginalFigureBuildingLink::CanalConstruction{row.phase,0,0,0,0,true,0};
            if(!part.canalPartWorker)part.canalPartWorker=0;
            auto& work=*part.canalConstruction;
            if(work.phase!=row.phase||!work.materialBalance||*work.materialBalance<0)return "generic_monument_part_balance";
            const int needed=req->resource>0&&req->resource<100?req->amount-*work.materialBalance:0;
            if(needed>0){
                if(sentCart||f.goods->warehouse.at(size_t(req->resource))<unsigned(needed)||
                    !originalMonumentMaterialSource(f,row.slot,needed,req->resource,row.type,road))continue;
                OriginalCanalCartOrder order;
                const auto error=originalMonumentDispatchCart(f,row.slot,needed,order,req->resource,row.type,road);
                if(!error.empty())return error;
                originalCombinedCanalPublishWarehouseDebit(city,order.warehouse);
                sentCart=true;
            }else if(!sentWorker){
                OriginalPostFigureRecordScalars profile;originalPostFigureRecordProfile0x56A910(profile);
                const auto source=originalCombinedWorkerSource(city,*road,originalGenericMonumentGuild(req->worker),profile,true);
                if(!source)return "generic_monument_guild_inputs";
                if(!*source)continue;
                const int ticks=stage.durations[index][row.phase-stage.dir];
                if(ticks<0)return "generic_monument_work_duration";
                const auto busy=city.buildings.at(*source).state.inputs.supplierStatus;
                if(!busy||!originalCombinedAllocateConstructionWorker(city,row.slot,*source,*busy,*road,
                    uint8_t(req->worker),req->resource))return "generic_monument_worker_allocation";
                work.workTicks=std::max(1,ticks); // Empty movement scripts still complete the claimed phase.
                part.canalPartWorker=city.buildings.at(*source).state.inputs.primaryFigure;
                sentWorker=true;
            }
        }
    }
    return {};
}

inline std::optional<size_t> originalCombinedCanalWorkerSource(const OriginalCombinedState& city,
    const OriginalBuildingRoadAccess& target,int ownerType){
    return originalCombinedWorkerSource(city,target,ownerType,city.canalWork->profile);
}

// 56BB40 appends a worker job for each supplied part. 56D170 admits at most
// one new worker before it examines material orders, including on a scan
// where other parts still need deliveries. The caller owns the tick transaction.
inline std::string originalCombinedCanalMasonDispatch(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& f=city.figures;
    if(!city.canalWork || !city.canalWork->containersBound || !city.buildingContext ||
       !f.buildings || parts.empty() || parts.front().stage!=2)return "canal_mason_stage_inputs";
    auto& work=*city.canalWork;
    std::set<size_t> traveling,active;
    for(const auto& entry:work.travelJobs)traveling.insert(entry.second);
    for(const auto& entry:work.activeJobs)active.insert(entry.second);
    for(const auto& part:parts){
        const auto link=f.buildings->find(part.slot);
        if(link==f.buildings->end()||!link->second.canalConstruction)return "canal_mason_part_inputs";
        const auto& state=*link->second.canalConstruction;
        if(state.phase!=part.phase||!state.materialBalance)return "canal_mason_part_inputs";
        if(part.phase!=2||*state.materialBalance<kOriginalCanalStonePerSection||
           active.count(part.slot)||traveling.count(part.slot))continue;
        if(work.waitingPhases.emplace(part.slot,2).second)work.waitingParts.push_back(part.slot);
    }
    // 56CF40 counts the specialist records in +60 and +70, excluding returns.
    // HYPOTHESIS(canal-mason-dispatch): the installed ungrouped [2,3) row
    // has only masons in these two containers after the labor stage ends.
    if(int(work.travelJobs.size()+work.activeJobs.size())>=work.profile.field0x14)return {};
    for(const size_t job:work.waitingParts){
        if(traveling.count(job))continue;
        const auto phase=work.waitingPhases.find(job);
        if(phase==work.waitingPhases.end()||phase->second!=2||active.count(job))return "canal_mason_job_inputs";
        const auto target=originalCombinedCanalJobRoad(city,parts,job);
        if(!target){
            const auto& roads=city.buildingContext->poolHookRoadAccess;
            if(roads && std::all_of(parts.begin(),parts.end(),[&](const auto& part){
                const auto road=roads->find(part.slot);
                return city.buildings.count(part.slot) && road!=roads->end() && !road->second.selected;
            }))return {};
            return "canal_mason_access_inputs";
        }
        const auto source=originalCombinedCanalWorkerSource(city,*target,235);
        if(!source)return "canal_mason_guild_inputs";
        if(!*source)continue;
        if(!f.services||!f.speechCounters||!f.speechCounts||!f.passability||!f.buildings->count(*source)||
           f.figures.size()!=2000||f.cellHeads.size()!=51984)return "canal_mason_allocation_inputs";
        const auto busy=*city.buildings.at(*source).state.inputs.supplierStatus;
        if(!originalCombinedCanalAllocateWorker(city,job,*source,busy,*target,kOriginalCanalMasonType))
            return "canal_mason_allocation_inputs";
        break;
    }
    return {};
}
inline bool originalCombinedCanalFirstDispatch(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& c=*city.buildingContext;auto& f=city.figures;
    const auto selected=originalCombinedCanalDispatchJob(city);
    // 56D298 skips each +50 entry already represented in +60. With no
    // remaining candidate, 56D35E continues without allocating a worker.
    if(!selected)return city.canalWork && city.canalWork->containersBound &&
        originalCombinedCanalContainersWaiting(city,parts,true);
    if(!c.employmentModel || !c.poolHookRoadAccess || !f.services || !f.passability || !f.buildings ||
       !f.speechCounters || !f.speechCounts || f.figures.size()!=2000 || f.cellHeads.size()!=51984)return false;
    const size_t job=*selected;
    const auto target=originalCombinedCanalJobRoad(city,parts,job);
    if(!target)return false;
    OriginalCombinedBuilding* camp=nullptr;size_t campId=0;int busy=0;
    if(city.canalWork->containersBound){
        const auto owner=originalCombinedCanalWorkerSource(city,*target,233);
        if(!owner||!*owner||!f.buildings->count(*owner))return false;
        campId=*owner;camp=&city.buildings.at(campId);busy=*camp->state.inputs.supplierStatus;
    }else{
    for(auto& e:city.buildings)if(e.second.state.building.type==233 &&
        (e.second.state.inputs.alive==1 || e.second.state.inputs.alive==3)){
        if(camp)return false;camp=&e.second;campId=e.first;
    }
    if(!camp || !camp->state.inputs.enabled || camp->state.inputs.laborDisabled ||
       !camp->state.inputs.supplierStatus || !f.buildings->count(campId))return false;
    const auto model=c.employmentModel->find(233);if(model==c.employmentModel->end() || model->second<=0)return false;
    const int percent=int(int64_t(camp->state.inputs.workers)*100/model->second);
    const int limit=percent>=80?3:percent>=70?2:percent>=50?1:0;
    busy=*camp->state.inputs.supplierStatus;
    if(busy<0 || busy>=limit)return false;
    size_t live=0;bool primaryValid=camp->state.inputs.primaryFigure==0;
    for(const auto& e:f.figures){const auto& worker=e.second;
        if(!worker.alive || worker.type!=10)continue;
        if(worker.alive!=1 || worker.subtype!=102 || worker.owner!=int(campId) ||
           (worker.action!=12 && worker.action!=13 && worker.action!=14 && worker.action!=15 && worker.action!=16))return false;
        if(worker.action==12){const auto assigned=city.canalWork->assignedJobs.find(size_t(worker.delivery));
            if(worker.delivery<=0 || assigned==city.canalWork->assignedJobs.end() || assigned->second!=worker.slot)return false;}
        if((worker.action==13 || worker.action==14) && !originalCanalActivePartValid(city,worker))return false;
        if(worker.action==16 && worker.delivery!=int(campId))return false;
        if(camp->state.inputs.primaryFigure==int(worker.slot))primaryValid=true;
        ++live;
    }
    if(int(live)!=busy || !primaryValid)return false;
    // Retained +50 links may refer to a working or returning worker. Their
    // independent figure/part or return route must survive overwriting the job.
    for(const auto& assignment:city.canalWork->assignedJobs){
        if(!assignment.second)return false;
        const auto old=f.figures.find(assignment.second);if(old==f.figures.end())return false;
        if(std::find(city.canalWork->waitingParts.begin(),city.canalWork->waitingParts.end(),assignment.first)==city.canalWork->waitingParts.end() &&
           !originalCanalDetachedJobValid(city,assignment.first,old->second))return false;
        if(old->second.alive==1){if(old->second.type!=10 || old->second.owner!=int(campId) || old->second.subtype!=102)return false;}
        else if(old->second.alive!=0 || old->second.type!=0 || old->second.action!=0 || old->second.owner!=0 ||
                old->second.delivery!=0 || std::count(f.freeSlots.begin(),f.freeSlots.end(),assignment.second)!=1)return false;
    }
    }
    const auto& in=camp->state.inputs;
    bool reached=false;
    const auto route=originalFigureEngineRoute(*f.passability,in.roadX,in.roadY,target->x,target->y,0xb0c,4,&reached);
    if(!route || !reached || route->empty())return false;
    return originalCombinedCanalAllocateWorker(city,job,campId,busy,*target,kOriginalCanalLaborerType);
}
// HYPOTHESIS(canal-worker-stage-rollover): 56B920 accepts the installed
// [0,1) interval when every part reaches 1; 56CD18 advances the root stage.
// Retiring +50 associations are rebuilt as phase-one jobs. Live work or an
// unsupported worker shape refuses before changing either stage or queue.
inline bool originalCombinedCanalAdvanceWorkerStage(OriginalCombinedState& city){
    if(!city.canalWork||!city.canalWork->phaseOnePlan||!city.buildingContext||
       !city.buildingContext->monumentRegistry||!city.figures.buildings)return false;
    auto& rows=*city.buildingContext->monumentRegistry;auto& work=*city.canalWork;
    if(rows.empty()||rows.size()!=work.plannedParts||rows.front().stage!=0)return false;
    for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto b=city.figures.buildings->find(row.slot);
        if(row.type!=83||row.slot!=rows.front().slot+i||row.part!=int(i)||row.stage!=0||row.phase!=1||
           b==city.figures.buildings->end()||!b->second.canalConstruction||b->second.canalConstruction->phase!=1||
           !b->second.canalPartWorker||*b->second.canalPartWorker!=0)return false;}
    for(const auto& entry:city.figures.figures){const auto& f=entry.second;
        if(f.alive!=1||f.type!=10)continue;
        if(f.subtype!=102||(f.action!=15&&f.action!=16)||f.owner<=0||!city.figures.services||f.route<=0||f.route>=1000||
           city.figures.services->routeOwners[size_t(f.route)]!=int(f.slot))return false;}
    for(const auto& association:work.assignedJobs){const auto f=city.figures.figures.find(association.second);
        if(f==city.figures.figures.end()||!association.second)return false;
        if(f->second.alive==1){if(f->second.type!=10||f->second.subtype!=102||(f->second.action!=15&&f->second.action!=16))return false;}
        else if(f->second.alive!=0||f->second.type!=0||f->second.action!=0||
                std::count(city.figures.freeSlots.begin(),city.figures.freeSlots.end(),association.second)!=1)return false;}
    rows.front().stage=1;work.waitingParts.clear();work.waitingPhases.clear();work.assignedJobs.clear();
    for(const auto& row:rows){work.waitingParts.push_back(row.slot);work.waitingPhases.emplace(row.slot,1);}
    return true;
}
// HYPOTHESIS(canal-material-stage-rollover): for a fully settled installed
// [2,3) row, 56B920 accepts phase 3 and 56CD18 increments the root. The
// process-only queues must be empty; other lifecycle shapes remain refused.
inline bool originalCombinedCanalMaterialStageComplete(const OriginalCombinedState& city){
    if(!city.canalWork||!city.canalWork->phaseTwoPlan||!city.buildingContext||
       !city.buildingContext->monumentRegistry||!city.buildingContext->statistics||
       !city.buildingContext->statistics->religionBonusEnabled||
       (*city.buildingContext->statistics->religionBonusEnabled&&!city.buildingContext->statistics->religionBonus)||
       !city.figures.buildings)return false;
    const auto& work=*city.canalWork;const auto& rows=*city.buildingContext->monumentRegistry;
    if(rows.empty()||rows.size()!=work.plannedParts||rows.front().stage!=2||
       !work.waitingParts.empty()||!work.waitingPhases.empty()||!work.assignedJobs.empty()||
       !work.travelJobs.empty()||!work.activeJobs.empty()||!work.materialRequests.empty())return false;
    for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto link=city.figures.buildings->find(row.slot);
        if(row.type!=83||row.slot!=rows.front().slot+i||row.part!=int(i)||row.stage!=(i?0:2)||row.phase!=3||
           link==city.figures.buildings->end()||link->second.type!=83||!link->second.canalConstruction||
           link->second.canalConstruction->phase!=3||link->second.canalConstruction->remainingResetFieldsZero!=true||
           link->second.canalPartWorker!=int32_t(0))return false;}
    return true;
}
// HYPOTHESIS(canal-automatic-completion): the installed straight SB_CANAL
// rows use 56D170's two ordered +80 traversals. The setter runs for every
// part first; 563FD0 then stamps C02 and restores each installed road strip.
// Other terrain, partial queues and undecoded reset words remain unbound.
inline bool originalCombinedCanalAutomatic(OriginalCombinedState& city){
    if(!city.canalWork||!city.buildingContext||!city.buildingContext->monumentRegistry||!city.figures.buildings)return false;
    auto candidate=city;auto& work=*candidate.canalWork;auto& c=*candidate.buildingContext;
    auto& rows=*c.monumentRegistry;auto& f=candidate.figures;
    if(rows.empty()||rows.size()!=work.plannedParts||!work.phaseThreePlan||!work.phaseFourPlan||
       !work.roadParts||work.roadParts->size()!=rows.size()||!work.completedImageBase||
       !work.waitingParts.empty()||!work.waitingPhases.empty()||!work.assignedJobs.empty()||
       !work.travelJobs.empty()||!work.activeJobs.empty()||!work.materialRequests.empty())return false;
    const int stage=rows.front().stage,phase=rows.front().phase;
    if((stage!=3&&stage!=4)||(stage==3&&phase!=3&&phase!=4)||(stage==4&&phase!=4))return false;
    for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto link=f.buildings->find(row.slot);
        if(row.type!=83||row.slot!=rows.front().slot+i||row.part!=int(i)||row.stage!=(i?0:stage)||row.phase!=phase||
           link==f.buildings->end()||link->second.type!=83||!link->second.canalConstruction||
           link->second.canalConstruction->phase!=phase||
           (stage==3&&link->second.canalConstruction->remainingResetFieldsZero!=true)||
           link->second.canalPartWorker!=int32_t(0))return false;}
    // 56C880 accepts the completed row on the next due scan. Its same-value
    // setter is a no-op only under the zero-reset guard above.
    if(stage==3&&phase==4){rows.front().stage=4;city=std::move(candidate);return true;}
    if(f.view!=0||!c.resourceGrowth||!c.terrain||!c.terrainOwners||!f.cropBase||!f.activeSide||
       !f.passability||!f.passability->fullMovementMasks||!c.movement||!c.movement->fullMovementMasks||
       !candidate.rebuiltMovementTerrain)return false;
    auto& surface=c.resourceGrowth->surface;
    if(surface.image.size()!=51984||surface.draw.size()!=51984||surface.subTile.size()!=51984||
       surface.terrain.size()!=51984||c.terrain->size()!=51984||c.terrainOwners->size()!=51984||
       c.resourceGrowth->owners.size()!=51984||f.terrain.size()!=51984||f.buildingOwners.size()!=51984||
       f.movementMasks.size()!=51984||f.passability->cells.size()!=51984||c.movement->cells.size()!=51984||
       candidate.rebuiltMovementTerrain->size()!=51984||
       (c.irrigation&&(c.irrigation->image.size()!=51984||c.irrigation->subTile.size()!=51984)))return false;
    struct Cell {size_t index,slot;uint32_t terrain,image;uint8_t draw,sub;uint16_t mask;};std::vector<Cell> cells;
    for(size_t i=0;i<rows.size();++i){const auto& row=rows[i];const auto building=candidate.buildings.find(row.slot);
        if(building==candidate.buildings.end()||row.orientation>3||row.slot>UINT16_MAX)return false;
        const auto& b=building->second.state.building;
        if(b.size!=4||unsigned(b.x)+4>*f.activeSide||unsigned(b.y)+4>*f.activeSide)return false;
        const size_t origin=size_t(*f.cropBase)+size_t(b.y)*228+b.x;
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){const size_t at=origin+y*228+x;if(at>=51984)return false;
            uint32_t t=c.terrain->at(at);
            if(t!=f.terrain[at]||t!=candidate.rebuiltMovementTerrain->at(at)||
               c.terrainOwners->at(at)!=row.slot||f.buildingOwners[at]!=row.slot)return false;
            if(work.roadParts->at(i)){
                const bool strip=(row.orientation&1)?y==2:x==2;
                t=(t&~uint32_t(0x40))|(strip?0x40u:0u);
            }
            t=(t&0x938727d0u)|8u;const bool road=(t&0x40)!=0;
            if(!(t&0x10000000u)||(t&(0x100u|0x800u|0x80000u|0x10004u|0x400u|0x20u|0x200u)))return false;
            const uint32_t image=*work.completedImageBase+((row.orientation&1)?0u:1u);
            cells.push_back({at,row.slot,t,image,uint8_t(x+8*y+(x==0&&y==3?0x40:0)),
                uint8_t((surface.subTile[at]&0xe0)|3),uint16_t(road?4:0x20)});
        }
    }
    if(stage==3)for(auto& row:rows){row.phase=4;f.buildings->at(row.slot).canalConstruction->phase=4;}
    for(const auto& cell:cells){const auto at=cell.index;
        surface.image[at]=cell.image;surface.draw[at]=cell.draw;surface.subTile[at]=cell.sub;surface.terrain[at]=cell.terrain;
        c.terrain->at(at)=f.terrain[at]=candidate.rebuiltMovementTerrain->at(at)=cell.terrain;
        c.terrainOwners->at(at)=f.buildingOwners[at]=c.resourceGrowth->owners[at]=uint16_t(cell.slot);
        f.movementMasks[at]=f.passability->cells[at]=c.movement->cells[at]=cell.mask;
        if(c.irrigation){c.irrigation->image[at]=cell.image;c.irrigation->subTile[at]=cell.sub;}}
    f.routeTerrainClasses.reset();work.redraws+=unsigned(rows.size());city=std::move(candidate);return true;
}
// Installed palace, stage zero. Each unsupplied edge or entrance stays in
// +30 with a 25-unit timber request (574360, constant 7B8F58). The center
// jobs stay in +80. 56D371 cannot run them while material is outstanding.
inline std::string originalPalaceWaitForTimber(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& work=*city.palaceWork;
    if(!city.figures.buildings||work.timberParts.empty())return "palace_foundation_inputs";
    if(!parts.empty()&&parts.front().stage==0&&work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
       std::none_of(parts.begin(),parts.end(),[](const auto& row){return row.phase==1;}))work.timberQueue=work.timberParts;
    if(work.timberQueue.empty())return {};
    size_t inFlight=0;for(const auto& batch:work.timberOrders)inFlight+=batch.parts.size();
    if(inFlight>size_t(std::max(work.profile.field0x10,0)))return {}; // 56E66F: +40 request count
    const size_t count=std::min<size_t>(work.timberQueue.size(),16);
    const size_t first=work.timberQueue.front();
    bool enough=false;
    for(const auto& [slot,b]:*city.figures.buildings){
        (void)slot;if((b.type!=54&&b.type!=56&&b.type!=58)||b.alive!=1)continue;
        if(!b.storage)return "palace_warehouse_inputs";
        uint64_t stock=0;for(const auto& bay:*b.storage){
            if(bay.amount>bay.capacity)return "palace_warehouse_inputs";
            if(bay.resource==10)stock+=bay.amount;
        }
        if(stock>=count*25)enough=true;
    }
    if(!enough){std::rotate(work.timberQueue.begin(),work.timberQueue.begin()+count,work.timberQueue.end());return {};}
    if(!city.buildingContext||!city.buildingContext->poolHookRoadAccess)
        return "palace_timber_access_inputs";
    for(const auto& part:parts)if(!city.buildings.count(part.slot)||
        !city.buildingContext->poolHookRoadAccess->count(part.slot))return "palace_timber_access_inputs";
    const auto access=originalCombinedCanalJobRoad(city,parts,first);
    if(!access){std::rotate(work.timberQueue.begin(),work.timberQueue.begin()+count,work.timberQueue.end());return {};}
    // HYPOTHESIS(palace-timber-source): the shared 5D3730 selector uses the
    // same reachable-warehouse ordering as the canal; verify a live trace.
    // HYPOTHESIS(palace-timber-road): use the first request's nearest project
    // road for the group; compare 56EA60's selected point in the original.
    if(!city.figures.goods||!city.figures.passability||!city.figures.cropBase||
       city.figures.roadNetworks.size()!=51984)return "palace_timber_source_inputs";
    auto next=city.figures;OriginalCanalCartOrder order;
    const auto status=originalMonumentDispatchCart(next,first,int32_t(count*25),order,10,82,access);
    if(status=="canal_material_no_stone_source"){
        std::rotate(work.timberQueue.begin(),work.timberQueue.begin()+count,work.timberQueue.end());return {};
    }
    if(!status.empty())return "palace_timber_"+status;
    OriginalPalaceTimberOrder batch;batch.cart=order.cart;batch.warehouse=order.warehouse;
    batch.parts.assign(work.timberQueue.begin(),work.timberQueue.begin()+count);
    work.timberQueue.erase(work.timberQueue.begin(),work.timberQueue.begin()+count);
    work.timberOrders.push_back(std::move(batch));city.figures=std::move(next);
    originalCombinedCanalPublishWarehouseDebit(city,order.warehouse);
    return {};
}
// 580DE0 uses a 2x2 directional image for the two center courtyard parts,
// and 5724E0 stamps four independent random tiles for each corner.
inline bool originalCombinedPalaceCourtyard(OriginalCombinedState& city){
    if(!city.palaceWork||!city.buildingContext||!city.buildingContext->monumentRegistry||!city.figures.buildings)return false;
    auto& work=*city.palaceWork;auto& c=*city.buildingContext;auto& rows=*c.monumentRegistry;auto& f=city.figures;
    if(rows.size()!=153||rows.front().stage!=14||!work.bodyPhaseOneImage||!work.foundationPositions||
       work.foundationPositions->size()!=153||!c.resourceGrowth||!c.terrain||!c.terrainOwners||!c.movement||!c.irrigation||
       !f.cropBase||!f.activeSide||!f.passability||!city.rebuiltMovementTerrain||f.view>6||(f.view&1))return false;
    auto& g=*c.resourceGrowth;auto& s=g.surface;auto& irrigation=*c.irrigation;
    if(s.image.size()!=51984||s.draw.size()!=51984||s.subTile.size()!=51984||s.randomByte.size()!=51984||
       s.terrain.size()!=51984||s.gBEBF3A.size()!=51984||g.owners.size()!=51984||c.terrain->size()!=51984||
       c.terrainOwners->size()!=51984||c.movement->cells.size()!=51984||irrigation.image.size()!=51984||
       irrigation.subTile.size()!=51984||irrigation.owners.size()!=51984||f.terrain.size()!=51984||f.buildingOwners.size()!=51984||
       f.elevation.size()!=51984||f.movementMasks.size()!=51984||f.passability->cells.size()!=51984||
       city.rebuiltMovementTerrain->size()!=51984)return false;
    struct Cell{size_t at,row;uint32_t image,terrain;uint8_t draw,sub,height;};std::vector<Cell> cells;
    for(size_t n=79;n<=84;++n){const auto& row=rows[n];const auto b=city.buildings.find(row.slot);const auto link=f.buildings->find(row.slot);
        if(row.phase!=0||row.orientation>3||!row.baseElevation||b==city.buildings.end()||link==f.buildings->end()||
           link->second.type!=82||b->second.state.building.size!=2)return false;
        const bool center=n==80||n==83;const auto pos=work.foundationPositions->at(n);
        if(center&&(pos>=8||(pos&1)))return false;
        const unsigned rotated=(unsigned(pos)+16-unsigned(f.view)-2*unsigned(row.orientation))%8;
        unsigned offset=43;if(center){if(rotated==0)offset=45;else if(rotated==2)offset=44;else if(rotated==6)offset=46;else if(rotated!=4)return false;}
        const auto& foot=b->second.state.building;if(unsigned(foot.x)+2>*f.activeSide||unsigned(foot.y)+2>*f.activeSide)return false;
        const size_t origin=*f.cropBase+size_t(foot.y)*228+foot.x;
        const unsigned anchorX=f.view>=4?1:0,anchorY=(f.view==0||f.view==6)?1:0;
        for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t at=origin+y*228+x;if(at>=51984)return false;
            const uint32_t old=c.terrain->at(at);if(old!=f.terrain[at]||old!=city.rebuiltMovementTerrain->at(at)||
               c.terrainOwners->at(at)!=row.slot||f.buildingOwners[at]!=row.slot)return false;
            const uint32_t terrain=center?(old&0x938727d0u)|8u:old|8u;
            if(!(terrain&0x40))return false;
            const uint32_t image=*work.bodyPhaseOneImage+(center?offset:47+(s.randomByte[at]&3));
            const uint8_t draw=center?uint8_t(x+8*y+((x==anchorX&&y==anchorY)?0x40:0)):0x40;
            const uint8_t sub=uint8_t((s.subTile[at]&0xe0)|(center?1:0));
            cells.push_back({at,n,image,terrain,draw,sub,uint8_t(uint32_t(*row.baseElevation)+1u)});}}
    for(size_t n=79;n<=84;++n){auto& row=rows[n];auto& link=f.buildings->at(row.slot);if(!link.canalConstruction)link.canalConstruction.emplace();
        auto& state=*link.canalConstruction;row.phase=state.phase=1;state.animationTick=state.workTicks=0;
        state.materialBalance=0;state.palaceLaborBalance=0;if(state.palaceClayBalance)state.palaceClayBalance=0;state.remainingResetFieldsZero=true;}
    for(const auto& cell:cells){const size_t at=cell.at,slot=rows[cell.row].slot;
        s.image[at]=irrigation.image[at]=cell.image;s.draw[at]=cell.draw;s.subTile[at]=irrigation.subTile[at]=cell.sub;
        s.terrain[at]=c.terrain->at(at)=f.terrain[at]=city.rebuiltMovementTerrain->at(at)=cell.terrain;
        c.terrainOwners->at(at)=f.buildingOwners[at]=g.owners[at]=irrigation.owners[at]=uint16_t(slot);
        s.gBEBF3A[at]=f.elevation[at]=cell.height;c.movement->cells[at]=f.movementMasks[at]=f.passability->cells[at]=4;}
    f.routeTerrainClasses.reset();++city.resourceRedraws;return true;
}
// 56D170 advances the other members only after the main part's job clears;
// 57FC40/5802D0 and 563DD0 redraw each component in plan order.
// HYPOTHESIS(palace-causeway-stage-order): companions follow each completed
// main phase; compare the +80 queue on the first mixed-phase original scan.
inline bool originalCombinedPalaceBodyCompanions(OriginalCombinedState& city){
    if(!city.palaceWork||!city.buildingContext||!city.buildingContext->monumentRegistry||!city.figures.buildings)return false;
    auto& work=*city.palaceWork;auto& c=*city.buildingContext;auto& rows=*c.monumentRegistry;auto& f=city.figures;
    if(rows.size()!=153||rows.front().stage<5||rows.front().stage>13||!work.bodyPhaseOneImage||
       !work.foundationPositions||work.foundationPositions->size()!=153||!c.resourceGrowth||!f.cropBase||f.view>6||(f.view&1)||
       !work.timberQueue.empty()||!work.timberOrders.empty()||!work.timberBalances.empty()||
       (work.timberJobs&&!work.timberJobs->empty())||!work.carpenterTravel.empty()||!work.carpenterActive.empty())return false;
    auto& s=c.resourceGrowth->surface;
    if(s.image.size()!=51984||s.draw.size()!=51984||s.subTile.size()!=51984||s.terrain.size()!=51984||
       (c.irrigation&&c.irrigation->image.size()!=51984))return false;
    const bool causeway=rows.front().stage==13;
    const int phase=causeway?rows[77].phase-1:(rows.front().stage-5)/2;
    const size_t group=causeway?76:(rows.front().stage&1)?64:70,main=group+(causeway?1:3),count=causeway?3:6;
    if(phase<0||phase>(causeway?2:3)||rows[main].phase!=phase+1)return false;
    struct Stamp{size_t row,origin;uint32_t image;};std::vector<Stamp> stamps;
    for(size_t n=group;n<group+count;++n){if(n==main)continue;auto& row=rows[n];const auto b=city.buildings.find(row.slot);
        const auto link=f.buildings->find(row.slot);if(row.phase!=phase||row.orientation>3||b==city.buildings.end()||
           link==f.buildings->end()||link->second.type!=82||b->second.state.building.size!=2)return false;
        const auto pos=work.foundationPositions->at(n);if(!causeway&&pos>=8)return false;
        const unsigned rotated=(unsigned(pos)+16-unsigned(f.view)-2*unsigned(row.orientation))%8;
        const unsigned view=(unsigned(f.view)+8-2*unsigned(row.orientation))%8;unsigned offset=32;
        if(rotated==1)offset=(view==0||view==4)?19:3;else if(rotated==2)offset=18;
        else if(rotated==3)offset=(view==0||view==4)?17:2;else if(rotated==4)offset=1;
        else if(rotated==5)offset=(view==0||view==4)?16:0;
        if(causeway)offset=(view==0||view==4?39u:36u)+unsigned(phase+1);
        else if(offset!=32)offset+=unsigned(phase)*4;
        const auto& foot=b->second.state.building;const size_t origin=*f.cropBase+size_t(foot.y)*228+foot.x;
        for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t at=origin+y*228+x;
            if(at>=51984||((s.terrain[at]&0x938727d0u)|8u)!=s.terrain[at])return false;}
        stamps.push_back({n,origin,*work.bodyPhaseOneImage+offset});}
    const unsigned anchorX=f.view>=4?1:0,anchorY=(f.view==0||f.view==6)?1:0;
    for(const auto& stamp:stamps){auto& row=rows[stamp.row];auto& link=f.buildings->at(row.slot);
        if(!link.canalConstruction)link.canalConstruction.emplace();auto& state=*link.canalConstruction;
        row.phase=state.phase=phase+1;state.animationTick=state.workTicks=0;state.materialBalance=0;
        state.palaceLaborBalance=0;if(state.palaceClayBalance)state.palaceClayBalance=0;state.remainingResetFieldsZero=true;
        for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t at=stamp.origin+y*228+x;
            s.image[at]=stamp.image;s.subTile[at]=uint8_t((s.subTile[at]&0xe0)|1);
            s.draw[at]=uint8_t(x+8*y+((x==anchorX&&y==anchorY)?0x40:0));
            if(c.irrigation)c.irrigation->image[at]=stamp.image;}}
    ++city.resourceRedraws;return true;
}
// HYPOTHESIS(palace-body-full-load): 5800A0 requires 400 minus credited
// timber; admit one complete warehouse load until short splitting is bound.
// HYPOTHESIS(palace-clay-full-load): the phase-three 50-clay request uses
// the same bounded full-load source selection; compare partial-stock behavior.
inline std::string originalPalaceStageFiveTimber(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& work=*city.palaceWork;if(parts.size()!=153||parts.front().stage<5||parts.front().stage>13||parts[89].phase!=9999)return "palace_body_inputs";
    const bool causeway=parts.front().stage==13;const int phase=causeway?parts[77].phase:(parts.front().stage-5)/2;
    if(phase<0||phase>(causeway?2:3))return "palace_body_inputs";
    const bool clay=causeway?phase==2:phase==3;const int amount=clay?(causeway?25:50):400,resource=clay?18:10;
    const size_t body=parts.front().slot+(causeway?77:(parts.front().stage&1)?67:73);
    if(!work.timberOrders.empty()||work.timberBalances.count(body))return {};
    if(!city.buildingContext||!city.buildingContext->poolHookRoadAccess||!city.figures.buildings)return "palace_body_access_inputs";
    for(const auto& part:parts)if(!city.buildings.count(part.slot)||
       !city.buildingContext->poolHookRoadAccess->count(part.slot))return "palace_body_access_inputs";
    const auto road=originalCombinedCanalJobRoad(city,parts,body);if(!road)return {};
    if(!city.figures.goods||!city.figures.passability||!city.figures.cropBase||
       city.figures.roadNetworks.size()!=51984)return "palace_body_source_inputs";
    auto next=city.figures;OriginalCanalCartOrder order;
    const auto status=originalMonumentDispatchCart(next,body,amount,order,resource,82,road);
    if(status=="canal_material_no_stone_source")return {};
    if(!status.empty())return "palace_body_"+status;
    work.timberOrders.push_back({order.cart,order.warehouse,{body}});city.figures=std::move(next);
    originalCombinedCanalPublishWarehouseDebit(city,order.warehouse);return {};
}
// HYPOTHESIS(palace-final-stone-batching): the four 25-stone requests use
// the same ordered warehouse grouping as the traced timber path. Compare
// the first +30/+40 scan and partial stock behavior with the original.
inline std::string originalPalaceFinalStone(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    if(!city.palaceWork||parts.size()!=153||parts.front().stage!=15)return "palace_final_stone_inputs";
    auto& work=*city.palaceWork;
    if(work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
       (!work.timberJobs||work.timberJobs->empty())&&work.carpenterTravel.empty()&&work.carpenterActive.empty()&&
       std::all_of(parts.begin()+85,parts.begin()+89,[](const auto& row){return row.phase==0;}))
        for(size_t n=85;n<89;++n)work.timberQueue.push_back(parts[n].slot);
    if(work.timberQueue.empty())return {};
    if(!city.buildingContext||!city.buildingContext->poolHookRoadAccess||!city.figures.buildings)return "palace_final_stone_access_inputs";
    for(const auto& row:parts)if(!city.buildings.count(row.slot)||!city.buildingContext->poolHookRoadAccess->count(row.slot))
        return "palace_final_stone_access_inputs";
    const size_t first=work.timberQueue.front(),count=std::min<size_t>(16,work.timberQueue.size());
    const auto road=originalCombinedCanalJobRoad(city,parts,first);if(!road)return {};
    if(!city.figures.goods||!city.figures.passability||!city.figures.cropBase||city.figures.roadNetworks.size()!=51984)
        return "palace_final_stone_source_inputs";
    auto next=city.figures;OriginalCanalCartOrder order;
    const auto status=originalMonumentDispatchCart(next,first,int32_t(count*25),order,20,82,road);
    if(status=="canal_material_no_stone_source")return {};
    if(!status.empty())return "palace_final_stone_"+status;
    std::vector<size_t> requests(work.timberQueue.begin(),work.timberQueue.begin()+count);
    work.timberQueue.erase(work.timberQueue.begin(),work.timberQueue.begin()+count);
    work.timberOrders.push_back({order.cart,order.warehouse,std::move(requests)});city.figures=std::move(next);
    originalCombinedCanalPublishWarehouseDebit(city,order.warehouse);return {};
}
inline void originalPalaceBindTimberJobs(OriginalPalaceWork& work){
    if(work.timberJobs)return;
    // HYPOTHESIS(palace-legacy-job-order): d55785c checkpoints saved credits
    // but omitted +50; reconstruct completed jobs in part-slot order.
    auto& jobs=work.timberJobs.emplace();for(const auto& [part,balance]:work.timberBalances)
        if(balance==25)jobs.push_back(part);
}
// 56D170 tries at most one type-80 job before the material search.
// HYPOTHESIS(palace-carpenter-dispatch): the installed type-52 guild uses
// the shared 56D690 allocation and 567540 access selection; compare a live trace.
inline std::string originalCombinedPalaceCarpenterDispatch(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& work=*city.palaceWork;originalPalaceBindTimberJobs(work);
    const bool stageFour=!parts.empty()&&parts.front().stage==4;
    if(stageFour&&!work.stageFourJobs)return "palace_stage_four_jobs_inputs";
    const auto& jobs=stageFour?*work.stageFourJobs:*work.timberJobs;
    if(int(work.carpenterTravel.size()+work.carpenterActive.size())>=work.profile.field0x14)return {};
    for(size_t job:jobs){
        if(std::any_of(work.carpenterTravel.begin(),work.carpenterTravel.end(),
            [job](const auto& entry){return entry.second==job;}))continue;
        if(!city.buildingContext||!city.buildingContext->poolHookRoadAccess||!city.figures.buildings)
            return "palace_carpenter_inputs";
        for(const auto& part:parts)if(!city.buildings.count(part.slot)||
            !city.buildingContext->poolHookRoadAccess->count(part.slot))return "palace_carpenter_access_inputs";
        const auto road=originalCombinedCanalJobRoad(city,parts,job);if(!road)continue;
        // HYPOTHESIS(palace-final-mason-source): use the shared 56D4D0
        // specialist guild search; compare the first original dispatch.
        const bool mason=parts.front().stage==15;
        const bool potter=parts.front().stage==11||parts.front().stage==12||
            (parts.front().stage==13&&parts[77].phase==2);
        const auto source=originalCombinedWorkerSource(city,*road,mason?235:potter?236:52,work.profile);
        if(!source)return "palace_carpenter_guild_inputs";
        if(!*source)continue;
        if(!city.figures.services||!city.figures.speechCounters||!city.figures.speechCounts||!city.figures.passability||
           !city.figures.buildings->count(*source)||city.figures.figures.size()!=2000||city.figures.cellHeads.size()!=51984)
            return "palace_carpenter_allocation_inputs";
        auto next=city;const int busy=*next.buildings.at(*source).state.inputs.supplierStatus;
        if(!originalCombinedAllocateConstructionWorker(next,job,*source,busy,*road,mason?82:potter?81:80))
            return "palace_carpenter_allocation_inputs";
        const size_t worker=size_t(next.buildings.at(*source).state.inputs.primaryFigure);
        if(!next.palaceWork->carpenterTravel.emplace(worker,job).second)return "palace_carpenter_allocation_inputs";
        city.figures=std::move(next.figures);*city.buildingContext=std::move(*next.buildingContext);
        for(auto& [slot,building]:next.buildings)city.buildings.at(slot)=std::move(building);
        *city.palaceWork=std::move(*next.palaceWork);return {};
    }
    return {};
}
// 56D371 advances +80 only when material and all worker queues are empty.
inline std::string originalCombinedPalaceAutomaticFoundation(OriginalCombinedState& city){
    auto& work=*city.palaceWork;auto& c=*city.buildingContext;
    if(!c.monumentRegistry)return "palace_automatic_foundation_inputs";
    auto& rows=*c.monumentRegistry;if(!originalPalaceFoundationBound(work,rows))return "palace_automatic_foundation_inputs";
    const int stage=rows.front().stage;if(stage!=0&&stage!=2&&stage!=4)return "palace_automatic_foundation_inputs";
    const int phase=stage==4?6:stage==2?3:0,completed=phase+1;
    if(!work.timberQueue.empty()||!work.timberOrders.empty()||!work.carpenterTravel.empty()||
       !work.carpenterActive.empty()||(work.timberJobs&&!work.timberJobs->empty())||
       (stage==4&&(!work.stageFourJobs||!work.stageFourJobs->empty())))return {};
    for(size_t slot:work.timberParts)if(rows.at(slot-rows.front().slot).phase!=completed)return {};
    if(!c.resourceGrowth||!city.figures.buildings||!city.figures.cropBase||!work.foundationPositions||
       (stage==0&&!work.foundationCenterImage)||(stage==2&&!work.stageTwoPhaseFourImages)||
       (stage==4&&!work.stageFourPhaseSevenImages))return "palace_automatic_foundation_inputs";
    const uint32_t center=stage==4?work.stageFourPhaseSevenImages->at(2)+11:
        stage==2?work.stageTwoPhaseFourImages->at(2):*work.foundationCenterImage;
    auto& surface=c.resourceGrowth->surface;
    if(surface.image.size()!=51984||surface.draw.size()!=51984||surface.subTile.size()!=51984||
       surface.randomByte.size()!=51984||(c.irrigation&&c.irrigation->image.size()!=51984))
        return "palace_automatic_foundation_inputs";
    struct Stamp{size_t row,cell;uint32_t image;};std::vector<Stamp> stamps;
    for(size_t slot:work.automaticParts){const size_t index=slot-rows.front().slot;const auto& row=rows.at(index);
        if(row.phase==completed)continue;if(row.phase!=phase||row.part<0||size_t(row.part)>=work.foundationPositions->size()||
           work.foundationPositions->at(size_t(row.part))!=8)return "palace_automatic_foundation_inputs";
        const auto building=city.buildings.find(slot);const auto link=city.figures.buildings->find(slot);
        if(building==city.buildings.end()||link==city.figures.buildings->end()||link->second.type!=82||
           building->second.state.building.size!=1)return "palace_automatic_foundation_inputs";
        const auto& foot=building->second.state.building;
        const size_t cell=*city.figures.cropBase+size_t(foot.x)+size_t(foot.y)*228;if(cell>=51984)return "palace_automatic_foundation_inputs";
        stamps.push_back({index,cell,center+surface.randomByte[cell]%3});}
    for(const auto& stamp:stamps){auto& row=rows[stamp.row];row.phase=completed;
        auto& link=city.figures.buildings->at(row.slot);if(!link.canalConstruction)link.canalConstruction.emplace();
        link.canalConstruction->phase=completed;if(stage>=2){auto& state=*link.canalConstruction;
            state.materialBalance=0;state.palaceLaborBalance=0;
            state.remainingResetFieldsZero=true;state.palaceRedrawDelay=stage==4?50:30;}
        surface.image[stamp.cell]=stamp.image;surface.draw[stamp.cell]=0x40;
        surface.subTile[stamp.cell]&=0xe0;if(c.irrigation)c.irrigation->image[stamp.cell]=stamp.image;}
    return {};
}
// 5742B0/574360 select laborer 10 and requirement 100 for each
// stage-one temple step. 56D170 dispatches at most one per due scan.
// HYPOTHESIS(palace-stage-one-source): reuse 567540 project-road and
// 56D4D0 labor-camp selection; compare the first live stage-one dispatch.
inline std::string originalCombinedPalaceStageOneDispatch(OriginalCombinedState& city,
    const std::vector<OriginalBuildingMonumentRecord>& parts){
    auto& work=*city.palaceWork;if(!work.stageOneJobs)return "palace_stage_one_jobs_inputs";
    if(int(work.stageOneTravel.size()+work.stageOneActive.size())>=work.profile.field0x18)return {};
    for(size_t job:*work.stageOneJobs){
        if(std::any_of(work.stageOneTravel.begin(),work.stageOneTravel.end(),
            [job](const auto& entry){return entry.second==job;}))continue;
        if(!city.buildingContext||!city.buildingContext->poolHookRoadAccess||!city.figures.buildings)
            return "palace_stage_one_access_inputs";
        for(const auto& part:parts)if(!city.buildings.count(part.slot)||
            !city.buildingContext->poolHookRoadAccess->count(part.slot))return "palace_stage_one_access_inputs";
        const auto road=originalCombinedCanalJobRoad(city,parts,job);if(!road)continue;
        const auto source=originalCombinedWorkerSource(city,*road,233,work.profile);
        if(!source)return "palace_stage_one_camp_inputs";if(!*source)continue;
        if(!city.figures.services||!city.figures.speechCounters||!city.figures.speechCounts||!city.figures.passability||
           !city.figures.buildings->count(*source)||city.figures.figures.size()!=2000||city.figures.cellHeads.size()!=51984)
            return "palace_stage_one_allocation_inputs";
        const auto& row=parts.at(job-parts.front().slot);
        const int laborFirst=parts.front().stage==3?4:1;
        if(row.slot!=job||(row.phase!=laborFirst&&row.phase!=laborFirst+1))return "palace_stage_one_jobs_inputs";
        const int requirement=row.phase==laborFirst?100:101;
        auto next=city;const int busy=*next.buildings.at(*source).state.inputs.supplierStatus;
        if(!originalCombinedAllocateConstructionWorker(next,job,*source,busy,*road,10,requirement))
            return "palace_stage_one_allocation_inputs";
        const size_t worker=size_t(next.buildings.at(*source).state.inputs.primaryFigure);
        if(!next.palaceWork->stageOneTravel.emplace(worker,job).second)return "palace_stage_one_allocation_inputs";
        city.figures=std::move(next.figures);*city.buildingContext=std::move(*next.buildingContext);
        for(auto& [slot,building]:next.buildings)city.buildings.at(slot)=std::move(building);
        *city.palaceWork=std::move(*next.palaceWork);return {};
    }
    return {};
}
// The shared specialist manager's transient containers are rebuilt from the
// palace's separately persisted +50/+60/+70 records on every figure pass.
inline bool originalCombinedPreparePalaceCarpenters(OriginalCombinedState& city){
    if(!city.palaceWork)return true;auto& work=*city.palaceWork;
    originalPalaceBindTimberJobs(work);
    if(work.carpenterTravel.empty()&&work.carpenterActive.empty())return true;
    if(city.canalWork||!city.figures.buildings||!city.buildingContext||
       !city.buildingContext->monumentRegistry||city.buildingContext->monumentRegistry->empty()||!work.foundationDurations||
       (city.buildingContext->monumentRegistry->front().stage==2&&!work.stageThreeDurations)||
       (city.buildingContext->monumentRegistry->front().stage==4&&!work.stageSixDurations)||
       !city.buildingContext->statistics||!city.buildingContext->statistics->religionBonusEnabled||
       (*city.buildingContext->statistics->religionBonusEnabled&&!city.buildingContext->statistics->religionBonus))return false;
    const auto& stats=*city.buildingContext->statistics;
    const int stage=city.buildingContext->monumentRegistry->front().stage;
    const bool finalSteps=stage==15;if(finalSteps&&!work.finalStepDurations)return false;
    const bool stageTwo=stage==2,stageFour=stage==4,stageFive=stage>=5&&stage<=13,causeway=stage==13;
    const int bodyPhase=causeway?city.buildingContext->monumentRegistry->at(77).phase:stageFive?(stage-5)/2:0;
    if(causeway&&(bodyPhase<0||bodyPhase>2||!work.causewayDurations))return false;
    const auto& bodyDuration=bodyPhase==0?work.bodyPhaseZeroDurations:bodyPhase==1?work.bodyPhaseOneDurations:
        bodyPhase==2?work.bodyPhaseTwoDurations:work.bodyPhaseThreeDurations;
    if(stageFive&&!causeway&&!bodyDuration)return false;
    if(stageFour&&!work.stageFourJobs)return false;
    city.figures.canalWorkDuration=(finalSteps?*work.finalStepDurations:causeway?work.causewayDurations->at(size_t(bodyPhase)):stageFive?*bodyDuration:stageFour?*work.stageSixDurations:stageTwo?*work.stageThreeDurations:*work.foundationDurations).at(
        *stats.religionBonusEnabled&&*stats.religionBonus==3);
    auto& f=city.figures;f.canalWaitingParts=stageFour?*work.stageFourJobs:*work.timberJobs;f.canalTravelJobs=work.carpenterTravel;
    f.canalActiveJobs=work.carpenterActive;auto& assigned=f.canalAssignedJobs.emplace();
    for(const auto& [worker,part]:work.carpenterTravel)if(!assigned.emplace(part,worker).second)return false;
    for(size_t part:work.timberParts){
        const auto balance=work.timberBalances.find(part);if(!stageFour&&balance==work.timberBalances.end())continue;
        const auto link=f.buildings->find(part);if(link==f.buildings->end()||link->second.type!=82)return false;
        if(!link->second.canalConstruction){link->second.canalConstruction.emplace();
            link->second.canalConstruction->phase=stageFour?6:stageTwo?3:0;link->second.canalPartWorker=0;}
        link->second.canalConstruction->materialBalance=stageFour?0:balance->second;
    }
    if(stageFive){const size_t part=city.buildingContext->monumentRegistry->front().slot+(causeway?77:(stage&1)?67:73);
        const auto balance=work.timberBalances.find(part);const auto link=f.buildings->find(part);
        const bool clay=causeway?bodyPhase==2:bodyPhase==3;const int required=clay?(causeway?25:50):400;
        if(balance==work.timberBalances.end()||balance->second!=required||link==f.buildings->end()||link->second.type!=82)return false;
        if(!link->second.canalConstruction)link->second.canalConstruction.emplace();
        link->second.canalConstruction->phase=bodyPhase;
        if(clay)link->second.canalConstruction->palaceClayBalance=required;
        else link->second.canalConstruction->materialBalance=400;
        if(!link->second.canalPartWorker)link->second.canalPartWorker=0;}
    f.canalJobRoads.clear();
    for(const auto& [worker,part]:work.carpenterActive){
        const auto road=originalCombinedCanalJobRoad(city,*city.buildingContext->monumentRegistry,part);
        if(!road)return false;f.canalJobRoads[worker]={road->x,road->y};
    }
    f.canalWorkPhase=stageFive?bodyPhase:stageFour?6:stageTwo?3:0;return true;
}
inline void originalCombinedCommitPalaceCarpenters(OriginalCombinedState& city,OriginalFigureUpdateContext& f){
    if(!city.palaceWork||(city.palaceWork->carpenterTravel.empty()&&city.palaceWork->carpenterActive.empty())||
       (!f.canalWaitingParts&&!f.canalTravelJobs&&!f.canalActiveJobs))return;
    if(f.canalWaitingParts){
        if(city.buildingContext&&city.buildingContext->monumentRegistry&&!city.buildingContext->monumentRegistry->empty()&&
           city.buildingContext->monumentRegistry->front().stage==4)city.palaceWork->stageFourJobs=*f.canalWaitingParts;
        else city.palaceWork->timberJobs=*f.canalWaitingParts;}
    if(f.canalTravelJobs)city.palaceWork->carpenterTravel=*f.canalTravelJobs;
    if(f.canalActiveJobs)city.palaceWork->carpenterActive=*f.canalActiveJobs;
    f.canalWaitingParts.reset();f.canalAssignedJobs.reset();f.canalTravelJobs.reset();f.canalActiveJobs.reset();
}
// Rebuild the stage-one manager queues for each figure pass, including after
// loading an older checkpoint. Canal and carpenter managers use these same
// transient fields and cannot own them at the same time.
inline bool originalCombinedPreparePalaceLaborers(OriginalCombinedState& city){
    if(!city.palaceWork)return true;auto& work=*city.palaceWork;
    if(work.stageOneTravel.empty()&&work.stageOneActive.empty())return true;
    if(city.canalWork||!work.carpenterTravel.empty()||!work.carpenterActive.empty()||
       !work.stageOneJobs||!city.figures.buildings||!city.buildingContext||
       !city.buildingContext->monumentRegistry)return false;
    auto& f=city.figures;f.canalWaitingParts=*work.stageOneJobs;
    f.canalTravelJobs=work.stageOneTravel;f.canalActiveJobs=work.stageOneActive;
    f.palaceLaborFirstPhase=city.buildingContext->monumentRegistry->front().stage==3?4:1;
    const bool working=std::any_of(work.stageOneActive.begin(),work.stageOneActive.end(),[&](const auto& entry){
        const auto figure=f.figures.find(entry.first);return figure!=f.figures.end()&&figure->second.action==9;});
    if(working){const auto& stats=city.buildingContext->statistics;
        const auto& durations=f.palaceLaborFirstPhase==4?work.stageFourDurations:work.stageOneDurations;
        if(!durations||!stats||!stats->religionBonusEnabled||
           (*stats->religionBonusEnabled&&!stats->religionBonus))return false;
        f.canalWorkDuration=durations->at(*stats->religionBonusEnabled&&*stats->religionBonus==3);}
    const bool working101=std::any_of(work.stageOneActive.begin(),work.stageOneActive.end(),[&](const auto& entry){
        const auto figure=f.figures.find(entry.first);return figure!=f.figures.end()&&figure->second.action==19;});
    if(working101){const auto& stats=city.buildingContext->statistics;
        const auto& durations=f.palaceLaborFirstPhase==4?work.stageFiveDurations:work.stageTwoDurations;
        if(!durations||!stats||!stats->religionBonusEnabled||
           (*stats->religionBonusEnabled&&!stats->religionBonus))return false;
        f.palaceStageTwoDuration=durations->at(*stats->religionBonusEnabled&&*stats->religionBonus==3);
        f.palaceLaborerLimit=work.profile.field0x18;f.palaceJobsPerWorkerLimit=work.profile.field0x1C;}

    for(size_t part:*work.stageOneJobs){auto link=f.buildings->find(part);
        if(link==f.buildings->end()||link->second.type!=82)return false;
        if(!link->second.canalConstruction){link->second.canalConstruction.emplace();
            link->second.canalConstruction->phase=f.palaceLaborFirstPhase;link->second.canalPartWorker=0;}
        if(!link->second.canalPartWorker)link->second.canalPartWorker=0;
        if(link->second.canalConstruction->phase==f.palaceLaborFirstPhase&&!link->second.canalConstruction->palaceLaborBalance)
            link->second.canalConstruction->palaceLaborBalance=0;}
    f.canalJobRoads.clear();f.canalCompletionRoots.clear();
    for(const auto& [worker,part]:work.stageOneActive){
        const auto road=originalCombinedCanalJobRoad(city,*city.buildingContext->monumentRegistry,part);
        if(!road)return false;f.canalJobRoads[worker]={road->x,road->y};
        f.canalCompletionRoots[worker]=city.buildingContext->monumentRegistry->front().slot;
    }
    // Checkpoints written before the +30 field was represented can have a
    // selected worker still walking to a phase-one part. Its foundation reset
    // left this field at zero; a worker already claiming the part is not such
    // a legacy state and must not be guessed.
    for(const auto& [worker,part]:work.stageOneActive){auto link=f.buildings->find(part);
        const auto figure=f.figures.find(worker);
        if(link==f.buildings->end()||!link->second.canalConstruction||figure==f.figures.end())return false;
        if(link->second.canalConstruction->phase==f.palaceLaborFirstPhase&&!link->second.canalConstruction->palaceLaborBalance){
            if(figure->second.action!=8||
               (link->second.canalPartWorker&&*link->second.canalPartWorker!=0))return false;
            link->second.canalPartWorker=0;link->second.canalConstruction->palaceLaborBalance=0;}}
    return true;
}
inline void originalCombinedCommitPalaceLaborers(OriginalCombinedState& city,OriginalFigureUpdateContext& f){
    if(!city.palaceWork||(city.palaceWork->stageOneTravel.empty()&&city.palaceWork->stageOneActive.empty()))return;
    if(f.canalWaitingParts)city.palaceWork->stageOneJobs=*f.canalWaitingParts;
    if(f.canalTravelJobs)city.palaceWork->stageOneTravel=*f.canalTravelJobs;
    if(f.canalActiveJobs)city.palaceWork->stageOneActive=*f.canalActiveJobs;
    f.palaceStageTwoDuration.reset();f.palaceLaborerLimit.reset();f.palaceJobsPerWorkerLimit.reset();f.palaceLaborFirstPhase=1;
    f.canalWaitingParts.reset();f.canalAssignedJobs.reset();f.canalTravelJobs.reset();f.canalActiveJobs.reset();
}
inline bool originalCombinedPreparePalaceTimber(OriginalCombinedState& city){
    if(!city.palaceWork)return true;
    originalPalaceBindTimberJobs(*city.palaceWork);
    if(city.palaceWork->timberOrders.empty())return true;
    auto& f=city.figures;auto& work=*city.palaceWork;
    if(!f.buildings||!city.buildingContext||!city.buildingContext->monumentRegistry||
       !originalPalaceFoundationBound(work,*city.buildingContext->monumentRegistry))return false;
    auto& requests=f.palaceTimberRequests.emplace();f.palaceTimberBalances=work.timberBalances;f.palaceTimberReady.emplace();
    for(const auto& order:work.timberOrders)for(size_t part:order.parts){
        const int balance=work.timberBalances.count(part)?work.timberBalances.at(part):0;
        const int stage=city.buildingContext->monumentRegistry->front().stage;
        if(stage==15){auto link=f.buildings->find(part);if(link==f.buildings->end()||link->second.type!=82)return false;
            if(!link->second.canalConstruction)link->second.canalConstruction.emplace();
            link->second.canalConstruction->phase=0;if(!link->second.canalConstruction->palaceStoneBalance)link->second.canalConstruction->palaceStoneBalance=0;}
        const int capacity=stage==13?(city.buildingContext->monumentRegistry->at(77).phase==2?25:400):
            (stage>=11&&stage<=12)?50:(stage>=5&&stage<=10)?400:25;
        requests.emplace_back(part,capacity-balance);
    }
    const size_t root=city.buildingContext->monumentRegistry->front().slot;
    auto main=f.buildings->find(root);if(main==f.buildings->end()||main->second.type!=82)return false;
    // HYPOTHESIS(palace-timber-root-flags): freshly placed palace has zero
    // failure flags; earlier checkpoints had no represented value.
    if(!main->second.canalConstruction){main->second.canalConstruction.emplace();
        main->second.canalConstruction->resourceFlags=0;}
    return true;
}
inline void originalCombinedCommitPalaceTimber(OriginalCombinedState& city,OriginalFigureUpdateContext& f){
    if(!city.palaceWork||!f.palaceTimberRequests||!f.palaceTimberBalances||!f.palaceTimberReady)return;
    auto& work=*city.palaceWork;originalPalaceBindTimberJobs(work);
    for(size_t part:*f.palaceTimberReady)if(std::find(work.timberJobs->begin(),work.timberJobs->end(),part)==work.timberJobs->end())
        work.timberJobs->push_back(part);
    work.timberBalances=*f.palaceTimberBalances;
    const auto& remaining=*f.palaceTimberRequests;
    for(auto& batch:work.timberOrders){auto& jobs=batch.parts;
        jobs.erase(std::remove_if(jobs.begin(),jobs.end(),[&](size_t part){
            return std::none_of(remaining.begin(),remaining.end(),[&](const auto& r){return r.first==part;});}),jobs.end());}
    work.timberOrders.erase(std::remove_if(work.timberOrders.begin(),work.timberOrders.end(),
        [](const auto& batch){return batch.parts.empty();}),work.timberOrders.end());
    f.palaceTimberRequests.reset();f.palaceTimberBalances.reset();f.palaceTimberReady.reset();
}

// 56CEA9 hides the inner foundation and redraws the 25 body parts in order.
// HYPOTHESIS(palace-legacy-base-elevation): old checkpoints lack +28;
// the outer root step retains the height captured at placement.
inline bool originalCombinedPalaceStageFiveEntry(OriginalCombinedState& city){
    if(!city.palaceWork||!city.buildingContext||!city.buildingContext->monumentRegistry)return false;
    auto& c=*city.buildingContext;auto& f=city.figures;auto& work=*city.palaceWork;auto& rows=*c.monumentRegistry;
    if(rows.size()!=153||rows.front().stage!=4||!work.foundationCenterImage||
       !work.stageFourPhaseSevenImages||!work.foundationPositions||work.foundationPositions->size()!=153||
       !c.resourceGrowth||!c.terrain||!c.terrainOwners||!c.movement||!c.irrigation||!f.buildings||
       !f.cropBase||!f.activeSide||!f.passability||!city.rebuiltMovementTerrain||f.view>6||(f.view&1))return false;
    auto& g=*c.resourceGrowth;auto& s=g.surface;auto& i=*c.irrigation;
    const auto ground=g.imageBases.find(0x603);if(ground==g.imageBases.end())return false;
    if(s.image.size()!=51984||s.draw.size()!=51984||s.subTile.size()!=51984||s.randomByte.size()!=51984||
       s.terrain.size()!=51984||s.gBEBF3A.size()!=51984||g.owners.size()!=51984||c.terrain->size()!=51984||
       c.terrainOwners->size()!=51984||c.movement->cells.size()!=51984||i.image.size()!=51984||
       i.subTile.size()!=51984||i.owners.size()!=51984||f.terrain.size()!=51984||f.buildingOwners.size()!=51984||
       f.elevation.size()!=51984||f.movementMasks.size()!=51984||f.passability->cells.size()!=51984||
       city.rebuiltMovementTerrain->size()!=51984)return false;
    const auto root=city.buildings.find(rows.front().slot);if(root==city.buildings.end())return false;
    const auto& rootFoot=root->second.state.building;const size_t rootCell=*f.cropBase+size_t(rootFoot.y)*228+rootFoot.x;
    if(rootCell>=51984)return false;
    const int byteHeight=s.gBEBF3A[rootCell];const int32_t baseHeight=rows.front().baseElevation.value_or(byteHeight<128?byteHeight:byteHeight-256);
    struct Cell {size_t at,slot;uint32_t image,terrain;uint8_t height;uint16_t mask;};std::vector<Cell> cells;
    for(size_t n=89;n<153;++n){const auto& row=rows[n];const auto link=f.buildings->find(row.slot);
        if(row.phase!=7||link==f.buildings->end()||!link->second.canalConstruction||
           link->second.canalConstruction->phase!=7)return false;}
    for(size_t n=64;n<=88;++n){const auto& row=rows[n];const auto b=city.buildings.find(row.slot);
        if(b==city.buildings.end()||row.phase!=0||row.orientation>3||
           (row.baseElevation&&*row.baseElevation!=baseHeight))return false;
        const auto& foot=b->second.state.building;const unsigned size=n<85?2:1;
        if(foot.size!=size||unsigned(foot.x)+size>*f.activeSide||unsigned(foot.y)+size>*f.activeSide)return false;
        const size_t origin=*f.cropBase+size_t(foot.y)*228+foot.x;
        const unsigned pos=work.foundationPositions->at(n);
        if(n>=85&&(pos>=8||((pos+16-f.view-2*row.orientation)%8)%2))return false;
        for(unsigned y=0;y<size;++y)for(unsigned x=0;x<size;++x){const size_t at=origin+y*228+x;if(at>=51984)return false;
            uint32_t terrain=c.terrain->at(at);if(terrain!=f.terrain[at]||terrain!=city.rebuiltMovementTerrain->at(at))return false;
            uint32_t image;
            if(n<79)image=*work.foundationCenterImage;
            else if(n<85)image=ground->second+s.randomByte[at]%9;
            else {const unsigned rotated=(pos+16-f.view-2*row.orientation)%8;image=work.stageFourPhaseSevenImages->at(1)+11+rotated/2;}
            if(n<85)terrain|=0x10000008u|(n>=76?0x40u:0u);
            else terrain=(terrain&0x938727d0u)|8u;
            const uint8_t height=n<85?uint8_t(uint32_t(baseHeight)+1u):s.gBEBF3A[at];
            cells.push_back({at,row.slot,image,terrain,height,uint16_t(terrain&0x40?4:0x20)});
        }}
    for(size_t n=89;n<153;++n){auto& row=rows[n];row.phase=9999;auto& state=*f.buildings->at(row.slot).canalConstruction;
        state.phase=9999;state.animationTick=state.workTicks=0;state.materialBalance=0;state.palaceLaborBalance=0;state.remainingResetFieldsZero=true;}
    for(const auto& cell:cells){const size_t at=cell.at;s.image[at]=i.image[at]=cell.image;s.draw[at]=0x40;s.subTile[at]&=0xe0;
        i.subTile[at]=s.subTile[at];s.terrain[at]=c.terrain->at(at)=f.terrain[at]=city.rebuiltMovementTerrain->at(at)=cell.terrain;
        c.terrainOwners->at(at)=f.buildingOwners[at]=g.owners[at]=i.owners[at]=uint16_t(cell.slot);
        s.gBEBF3A[at]=f.elevation[at]=cell.height;c.movement->cells[at]=f.movementMasks[at]=f.passability->cells[at]=cell.mask;}
    for(auto& row:rows)if(!row.baseElevation)row.baseElevation=baseHeight;
    f.routeTerrainClasses.reset();++city.resourceRedraws;rows.front().stage=5;return true;
}

inline std::string originalCombinedAfterFigures(OriginalCombinedState& city,std::vector<uint32_t>& order){
    auto& p=city.process;
    // 56CEA9 changes phases 89..152 and redraws the revealed body on entry
    // to stage five. Refuse before changing the frame until both are bound.
    if(p.cityMode&&*p.cityMode==0&&p.wildlifeCounter&&p.wildlifePeriod&&p.wildlifePause&&p.wildlifeMode&&
       originalBuildingI32(*p.wildlifeCounter+1u)>originalBuildingI32(*p.wildlifePeriod)&&
       *p.wildlifePause==0&&*p.wildlifeMode!=86&&city.palaceWork&&city.buildingContext&&
       city.buildingContext->monumentRegistry){
        const auto& rows=*city.buildingContext->monumentRegistry;const auto& work=*city.palaceWork;
        if(!rows.empty()&&rows.front().stage==4&&originalPalaceFoundationBound(work,rows)&&
           work.stageFourJobs&&work.stageFourJobs->empty()&&work.carpenterTravel.empty()&&work.carpenterActive.empty()&&
           std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){return rows.at(slot-rows.front().slot).phase==7;})&&
           std::all_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){return rows.at(slot-rows.front().slot).phase==7;}))
            {auto probe=city;if(!originalCombinedPalaceStageFiveEntry(probe))return "palace_stage_five_entry_unbound";}
    }
    p.randomHistory=city.figures.services->randomHistory;
    order.push_back(0x564b50);
    OriginalPostFigurePassInputs inputs;inputs.gate0x88EC38=p.cityMode&&*p.cityMode<=255?std::optional<uint8_t>(uint8_t(*p.cityMode)):std::nullopt;
    inputs.pause0x10DE0D0=p.wildlifePause;inputs.mode0x10DE045=p.wildlifeMode;
    inputs.counterInitial0x12A6E78=p.wildlifeCounter;inputs.periodInitial0x859DA0=p.wildlifePeriod;
    if(!originalPostFigurePassInputsComplete(inputs))return originalPostFigurePassStatusName(OriginalPostFigurePassStatus::RefusedMissingSessionInput);
    for(const auto& e:city.buildings){if(e.first>=city.postFigureRegistry.size())return "post_figure_building_registry_required";
        auto& o=city.postFigureRegistry[e.first];o.type0x14=int16_t(e.second.state.building.type);o.word0x16=e.second.state.inputs.model;o.live0x04=e.second.state.inputs.alive;}
    const bool due=originalBuildingI32(*p.wildlifeCounter+1u)>originalBuildingI32(*p.wildlifePeriod);
    const auto* monuments=city.buildingContext&&city.buildingContext->monumentRegistry?
        &*city.buildingContext->monumentRegistry:nullptr;
    size_t nextMonument=0;
    for(size_t n=0;n<city.postFigureRegistry.size();++n){
        auto& slot=city.postFigureRegistry[n];
        if(due&&n&&originalPostFigureWhitelisted(uint32_t(int32_t(slot.type0x14)))&&!city.buildings.count(n)){
            // A complete building table supplies rows in ascending slot order, including
            // dead buildings and secondary parts. 564BA4/564BAF skips both.
            if(!monuments)return "post_figure_registry_live_fields_required";
            while(nextMonument<monuments->size()&&(*monuments)[nextMonument].slot<n)++nextMonument;
            if(nextMonument==monuments->size())return "post_figure_registry_live_fields_required";
            const auto& row=(*monuments)[nextMonument];
            if(row.slot!=n||row.type!=slot.type0x14)return "post_figure_registry_live_fields_required";
            slot.word0x16=row.part;
            slot.live0x04=row.state;
        }
        inputs.registry.push_back(&slot);
    }
    if(due&&monuments&&!monuments->empty()&&city.buildingContext->monumentDefinitions){
        // 564880 creates the definition records. 5653C0 looks up their type and
        // 567610 returns the part count used to advance past the other slots.
        auto& records=inputs.recordTable0x12A5DD0.emplace().records;
        for(const auto& [type,parts]:*city.buildingContext->monumentDefinitions)
            records.push_back({type,static_cast<int32_t>(parts.size())});
    }
    bool dispatchFailed=false,materialRollover=false,automaticPending=false;
    const bool activeMonumentPass=due&&*p.wildlifePause==0&&*p.wildlifeMode!=86;
    const bool completedMaterial=activeMonumentPass&&monuments&&originalCombinedCanalMaterialStageComplete(city);
    if(activeMonumentPass&&monuments&&!monuments->empty()&&city.canalWork&&
       monuments->front().type==83&&monuments->front().stage>=3){
        auto probe=city;if(!originalCombinedCanalAutomatic(probe))return "canal_automatic_phase_redraw_unbound";
    }
    const bool beginMaterial=activeMonumentPass&&monuments&&!monuments->empty()&&
        monuments->front().stage==1&&std::all_of(monuments->begin(),monuments->end(),
            [](const auto& row){return row.type==83&&row.phase==2;});
    const bool materialScan=activeMonumentPass&&monuments&&!monuments->empty()&&city.canalWork&&
        monuments->front().type==83&&(beginMaterial||monuments->front().stage==2)&&!completedMaterial;
    std::unique_ptr<OriginalCombinedState> materialCity;
    std::string materialBlocker;
    if(due&&monuments&&!monuments->empty()&&monuments->front().stage==0&&
       std::all_of(monuments->begin(),monuments->end(),[](const auto& p){return p.type==83&&p.phase==1;}))
        if(!originalCombinedCanalAdvanceWorkerStage(city))return "canal_worker_stage_rollover_inputs";
    if(activeMonumentPass&&monuments&&!monuments->empty()&&city.canalWork&&
       monuments->front().type==83&&monuments->front().stage>=3){
        inputs.updateRecord0x56C880=[&](const void*,uint32_t slot){
            if(slot!=monuments->front().slot){dispatchFailed=true;return;}
            originalPostFigureRecordProfile0x56A910(city.canalWork->profile);
            if(city.buildingContext->statistics&&city.buildingContext->statistics->religionBonusEnabled&&
               city.buildingContext->statistics->religionBonus&&*city.buildingContext->statistics->religionBonusEnabled&&
               *city.buildingContext->statistics->religionBonus==3)originalPostFigureRecordProfile0x56A940(city.canalWork->profile);
            automaticPending=true;
        };
        inputs.stepRecord0x56D170=[](const void*,uint32_t){return false;};
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&(monuments->front().stage==1||monuments->front().stage==3)&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            // HYPOTHESIS(palace-stage-one-queue-refresh): append newly eligible
            // parts in registry order while retaining the existing +50 order.
            // Compare the first mixed-phase manager scan with the original.
            if(!work.stageOneJobs)work.stageOneJobs.emplace();
            auto& jobs=*work.stageOneJobs;const int laborFirst=monuments->front().stage==3?4:1;
            for(const auto& row:*monuments)if((row.part<64||row.part>88)&&(row.phase==laborFirst||row.phase==laborFirst+1)&&
                std::find(jobs.begin(),jobs.end(),row.slot)==jobs.end()&&
                std::none_of(work.stageOneActive.begin(),work.stageOneActive.end(),
                    [&](const auto& assignment){return assignment.second==row.slot;}))jobs.push_back(row.slot);
            const int stage=monuments->front().stage;
            const bool complete=jobs.empty()&&work.stageOneTravel.empty()&&work.stageOneActive.empty()&&
                std::all_of(monuments->begin(),monuments->end(),[&](const auto& row){
                    return (row.part>=64&&row.part<=88)||row.phase==laborFirst+2;});
            if(complete)city.buildingContext->monumentRegistry->front().stage=stage+1;
        };
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==2||monuments->front().stage==4)return false;
            materialBlocker=originalCombinedPalaceStageOneDispatch(city,*monuments);
            return materialBlocker.empty()&&city.palaceWork->stageOneJobs&&!city.palaceWork->stageOneJobs->empty();
        };
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&monuments->front().stage==2&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            if(work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
               std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
                   return monuments->at(slot-monuments->front().slot).phase==3;}))work.timberQueue=work.timberParts;
            const bool clear=work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
                work.carpenterTravel.empty()&&work.carpenterActive.empty()&&work.timberJobs&&work.timberJobs->empty();
            if(clear&&std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
                   return monuments->at(slot-monuments->front().slot).phase==4;})&&
               std::all_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){
                   return monuments->at(slot-monuments->front().slot).phase==4;}))
                city.buildingContext->monumentRegistry->front().stage=3;
        };
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==3)return false;
            materialBlocker=originalCombinedPalaceCarpenterDispatch(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalPalaceWaitForTimber(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalCombinedPalaceAutomaticFoundation(city);
            return materialBlocker.empty()&&(!city.palaceWork->timberQueue.empty()||
                (city.palaceWork->timberJobs&&!city.palaceWork->timberJobs->empty()));
        };
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&monuments->front().stage==4&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            if(!work.stageFourJobs)work.stageFourJobs=work.timberParts;
            if(work.stageFourJobs->empty()&&work.carpenterTravel.empty()&&work.carpenterActive.empty()&&
               std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
                   return monuments->at(slot-monuments->front().slot).phase==7;})&&
               std::all_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){
                   return monuments->at(slot-monuments->front().slot).phase==7;}))
                if(!originalCombinedPalaceStageFiveEntry(city))materialBlocker="palace_stage_five_entry_unbound";
        };
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==5)return false;
            materialBlocker=originalCombinedPalaceCarpenterDispatch(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalCombinedPalaceAutomaticFoundation(city);
            return materialBlocker.empty()&&city.palaceWork->stageFourJobs&&!city.palaceWork->stageFourJobs->empty();
        };
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&
             monuments->front().stage>=5&&monuments->front().stage<=13){
        if(monuments->size()!=153||monuments->at(89).phase!=9999||!originalPalaceFoundationBound(*city.palaceWork,*monuments))return "palace_stage_five_unbound";
        const int stage=monuments->front().stage,phase=stage==13?monuments->at(77).phase:(stage-5)/2;
        const size_t group=stage==13?76:(stage&1)?64:70,body=stage==13?77:group+3,count=stage==13?3:6;
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&,stage,phase,group,count](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            const int done=stage==13?3:phase+1;
            if(std::all_of(monuments->begin()+group,monuments->begin()+group+count,[done](const auto& row){return row.phase==done;}))
                city.buildingContext->monumentRegistry->front().stage=stage+1;
        };
        inputs.stepRecord0x56D170=[&,stage,phase,body,group](const void*,uint32_t){
            if(monuments->front().stage!=stage)return false;
            if((stage==13&&monuments->at(group).phase<phase)||(stage!=13&&monuments->at(body).phase==phase+1)){
                if(!originalCombinedPalaceBodyCompanions(city))materialBlocker="palace_body_companions_unbound";return false;}
            if(stage==13&&phase==3)return false;
            materialBlocker=originalCombinedPalaceCarpenterDispatch(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalPalaceStageFiveTimber(city,*monuments);
            return materialBlocker.empty()&&work.timberJobs&&!work.timberJobs->empty();};
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&monuments->front().stage==14&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            if(std::all_of(monuments->begin()+79,monuments->begin()+85,[](const auto& row){return row.phase==1;}))
                city.buildingContext->monumentRegistry->front().stage=15;};
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==15)return false;
            if(!originalCombinedPalaceCourtyard(city))materialBlocker="palace_courtyard_inputs";return false;};
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&monuments->front().stage==15&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            if(work.timberQueue.empty()&&work.timberOrders.empty()&&work.timberBalances.empty()&&
               work.carpenterTravel.empty()&&work.carpenterActive.empty()&&(!work.timberJobs||work.timberJobs->empty())&&
               std::all_of(monuments->begin()+85,monuments->begin()+89,[](const auto& row){return row.phase==1;}))
                city.buildingContext->monumentRegistry->front().stage=16;};
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==16)return false;
            if(work.timberJobs&&!work.timberJobs->empty()){
                materialBlocker=originalCombinedPalaceCarpenterDispatch(city,*monuments);return false;}
            materialBlocker=originalPalaceFinalStone(city,*monuments);return false;};
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&!monuments->empty()&&monuments->front().stage==16&&
             originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        // HYPOTHESIS(palace-final-manager-idle): stage 16 has no remaining
        // interval; compare a completed palace's next original update.
        const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&](const void*,uint32_t){originalPostFigureRecordProfile0x56A910(city.palaceWork->profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(city.palaceWork->profile);};
        inputs.stepRecord0x56D170=[](const void*,uint32_t){return false;};
    }else if(activeMonumentPass&&city.palaceWork&&monuments&&originalPalaceFoundationBound(*city.palaceWork,*monuments)){
        auto& work=*city.palaceWork;
        const auto& stats=city.buildingContext->statistics;
        if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus))
            return "palace_profile_inputs";
        inputs.updateRecord0x56C880=[&work,&stats,&city,&monuments](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)originalPostFigureRecordProfile0x56A940(work.profile);
            const bool clear=work.timberQueue.empty()&&work.timberOrders.empty()&&work.carpenterTravel.empty()&&
                work.carpenterActive.empty()&&work.timberJobs&&work.timberJobs->empty();
            if(clear&&std::all_of(work.timberParts.begin(),work.timberParts.end(),[&](size_t slot){
                    return monuments->at(slot-monuments->front().slot).phase==1;})&&
               std::all_of(work.automaticParts.begin(),work.automaticParts.end(),[&](size_t slot){
                    return monuments->at(slot-monuments->front().slot).phase==1;}))
                city.buildingContext->monumentRegistry->front().stage=1;
        };
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(monuments->front().stage==1)return false;
            materialBlocker=originalCombinedPalaceCarpenterDispatch(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalPalaceWaitForTimber(city,*monuments);
            if(materialBlocker.empty())materialBlocker=originalCombinedPalaceAutomaticFoundation(city);
            return materialBlocker.empty()&&(!city.palaceWork->timberQueue.empty()||
                (city.palaceWork->timberJobs&&!city.palaceWork->timberJobs->empty()));
        };
    }else if(completedMaterial){
        inputs.updateRecord0x56C880=[&](const void*,uint32_t slot){
            if(slot!=monuments->front().slot){dispatchFailed=true;return;}
            originalPostFigureRecordProfile0x56A910(city.canalWork->profile);
            const auto& stats=*city.buildingContext->statistics;
            if(*stats.religionBonusEnabled&&*stats.religionBonus==3)
                originalPostFigureRecordProfile0x56A940(city.canalWork->profile);
            materialRollover=true;
        };
        inputs.stepRecord0x56D170=[](const void*,uint32_t){return false;};
    }else if(materialScan){
        // 56CD18 selects the next installed interval after all parts reach its
        // predecessor's end phase. Keep that write, both job lists, the figure
        // pool and the warehouse debit in the same post-figure transaction.
        inputs.updateRecord0x56C880=[&](const void*,uint32_t slot){
            if(slot!=monuments->front().slot||materialCity){materialBlocker="canal_material_registry";return;}
            materialCity=std::make_unique<OriginalCombinedState>(city);
            auto& candidate=*materialCity;
            auto& work=*candidate.canalWork;
            const auto& stats=candidate.buildingContext->statistics;
            if(!stats||!stats->religionBonusEnabled||(*stats->religionBonusEnabled&&!stats->religionBonus)){
                materialBlocker="canal_mason_profile_inputs";return;
            }
            originalPostFigureRecordProfile0x56A910(work.profile);
            if(*stats->religionBonusEnabled&&*stats->religionBonus==3)
                originalPostFigureRecordProfile0x56A940(work.profile);
            if(beginMaterial){
                // HYPOTHESIS(canal-material-stage-rollover): +50 association
                // fields belong to the previous labor row. Returning workers
                // keep their own routes and camp occupancy.
                if(!work.phaseTwoPlan||!work.waitingParts.empty()||!work.waitingPhases.empty()||
                   !work.travelJobs.empty()||!work.activeJobs.empty()){
                    materialBlocker="canal_material_rollover_inputs";return;
                }
                work.assignedJobs.clear();
                candidate.buildingContext->monumentRegistry->front().stage=2;
            }
        };
        inputs.stepRecord0x56D170=[&](const void*,uint32_t){
            if(!materialBlocker.empty()||!materialCity)return false;
            auto& candidate=*materialCity;
            const auto& rows=*candidate.buildingContext->monumentRegistry;
            if(candidate.canalWork->containersBound){
                materialBlocker=originalCombinedCanalMasonDispatch(candidate,rows);
                if(!materialBlocker.empty())return false;
            }
            const auto material=originalCombinedCanalMaterialBoundary(candidate,rows);
            if(material!="canal_material_dispatched"&&material!="canal_material_transport_pending"&&
               material!="canal_material_source_wait"&&
               !(candidate.canalWork->containersBound&&material=="canal_materials_complete_worker_unbound")){
                materialBlocker=material.empty()?"canal_material_inputs":material;return false;
            }
            // 56D48D tests the +50 and +30 counts. 564C2D resets the counter
            // and chooses the next period even when all warehouses are empty.
            return !candidate.canalWork->waitingParts.empty()||!candidate.canalWork->materialRequests.empty();
        };
    }else if(due && monuments && originalCombinedCanalWaiting(city,*monuments,true)){
        auto& work=*city.canalWork;
        const bool waitingOnly=originalCombinedCanalWaiting(city,*monuments);
        const auto& stats=*city.buildingContext->statistics;
        inputs.updateRecord0x56C880=[&,work=&work,stats=&stats](const void*,uint32_t){
            originalPostFigureRecordProfile0x56A910(work->profile);
            if(*stats->religionBonusEnabled && *stats->religionBonus==3)
                originalPostFigureRecordProfile0x56A940(work->profile);
            // 56BCD3 tests the existing queue by part and phase before insertion.
            // HYPOTHESIS(canal-saved-job-assignment): in the traced reload a
            // single worker on a later part retains the first queued job.
            if(work->waitingParts.empty()){
                const OriginalFigure* active=nullptr;
                for(const auto& e:city.figures.figures)if(!work->containersBound && e.second.alive==1 && e.second.type==10 && e.second.action==14){
                    if(active){dispatchFailed=true;return;}active=&e.second;}
                const int stage=monuments->front().stage;
                for(const auto& part:*monuments)if(part.phase==stage && (!active || part.slot!=size_t(active->delivery)) &&
                    (!work->containersBound || std::none_of(work->activeJobs.begin(),work->activeJobs.end(),
                        [&](const auto& record){return record.second==part.slot;})))work->waitingParts.push_back(part.slot);
                if(active){if(work->waitingParts.empty() || monuments->front().slot==size_t(active->delivery)){dispatchFailed=true;return;}
                    work->assignedJobs.emplace(work->waitingParts.front(),active->slot);}
            }
            // 56C98E..9AC admits only phases in the active stage's [lo,hi)
            // interval. Both supported worker stages use the corresponding
            // one-phase interval from the installed plan.
            work->waitingPhases.clear();
            for(size_t slot:work->waitingParts){const auto part=std::find_if(monuments->begin(),monuments->end(),
                [&](const auto& row){return row.slot==slot;});
                if(part==monuments->end()){dispatchFailed=true;return;}work->waitingPhases.emplace(slot,part->phase);}
        };
        inputs.stepRecord0x56D170=[&,waitingOnly,work=&work](const void*,uint32_t){
            if(!waitingOnly && !originalCombinedCanalFirstDispatch(city,*monuments))dispatchFailed=true;
            return !work->waitingParts.empty();};
    }
    if(due&&city.buildingContext&&!city.buildingContext->genericMonumentStages.empty()){
        const auto dedicatedUpdate=inputs.updateRecord0x56C880;
        const auto dedicatedStep=inputs.stepRecord0x56D170;
        inputs.updateRecord0x56C880=[&,dedicatedUpdate](const void* record,uint32_t slot){
            if(!city.buildingContext->genericMonumentStages.count(city.postFigureRegistry.at(slot).type0x14)){
                if(dedicatedUpdate)(*dedicatedUpdate)(record,slot);else dispatchFailed=true;
            }
        };
        inputs.stepRecord0x56D170=[&,dedicatedStep](const void* record,uint32_t slot){
            if(!city.buildingContext->genericMonumentStages.count(city.postFigureRegistry.at(slot).type0x14))
                return dedicatedStep&&(*dedicatedStep)(record,slot);
            auto& target=materialCity?*materialCity:city;
            const auto progressed=originalBuildingAdvanceGenericMonument(*target.buildingContext,slot);
            if(!progressed)dispatchFailed=true;
            else if(!*progressed&&materialBlocker.empty())materialBlocker=originalCombinedGenericMonumentDispatch(target,slot);
            return progressed.value_or(false);
        };
        // HYPOTHESIS(generic-monument-tumulus-service): until the 564EA0
        // terrain/guide callbacks are bound, the authored parts remain live.
        inputs.handleTypes76_77_0x564EA0=[](const auto&,uint32_t){};
    }
    auto state=*originalPostFigurePassSessionState(inputs);city.postFigureResult=advanceOriginalPostFigurePass(state,inputs);
    if(!materialBlocker.empty())return materialBlocker;
    if(materialCity&&city.postFigureResult->status==OriginalPostFigurePassStatus::Ok){
        city.figures=std::move(materialCity->figures);
        // Dispatch changes existing guilds and warehouses. Publish their
        // values in place so callers can retain references to building slots.
        for(auto& [slot,building]:materialCity->buildings)
            city.buildings.at(slot)=std::move(building);
        city.canalWork=std::move(materialCity->canalWork);
        city.buildingContext=std::move(materialCity->buildingContext);
    }
    p.wildlifeCounter=state.counter;p.wildlifePeriod=state.period;
    p.randomHistory=city.figures.services->randomHistory;
    if(dispatchFailed)return "canal_first_dispatch_unbound";
    if(city.postFigureResult->status==OriginalPostFigurePassStatus::Ok && automaticPending &&
       !originalCombinedCanalAutomatic(city))return "canal_automatic_phase_redraw_unbound";
    if(city.postFigureResult->status==OriginalPostFigurePassStatus::Ok && materialRollover)
        city.buildingContext->monumentRegistry->front().stage=3;
    return city.postFigureResult->status==OriginalPostFigurePassStatus::Ok?"":originalPostFigurePassStatusName(city.postFigureResult->status);
}
inline std::optional<OriginalFigurePassability> originalSceneMovementPassability(const OriginalBuildingScene& scene,
    const OriginalBuildingProfile& buildings,const OriginalSavedGround& saved,const OriginalFigureSpawnServices& spawn,
    const OriginalMonumentPartDefinitions* definitions=nullptr,bool freshMapRiver=false){
    if(!scene.accepted||!scene.groundRebuilt||scene.rebuiltMovementTerrain.size()!=51984||!saved.valid())return std::nullopt;
    // Saved-city playback keeps the historical refusal on the saved words
    // before the rebuild; the fresh campaign path instead validates the
    // rebuilt words it will actually use (originalFigureRiverMovementBound).
    if(!freshMapRiver&&std::any_of(saved.state.terrain.begin(),saved.state.terrain.end(),
        [](uint32_t t){return (t&0x10000)!=0;}))return std::nullopt;
    auto surface=scene.surface;surface.terrain=scene.rebuiltMovementTerrain;
    return originalFigureMovementPassability(surface,buildings,saved.owner,spawn,definitions,freshMapRiver);
}
// 5F0800 -> 42A700(target,1,0). Build the flames within the current
// figure candidate so subsequently numbered slots see the actual new pool.
// The outer combined transaction commits the building input only when the
// whole ordered pass succeeds.
inline bool originalCombinedCriminalFallback(const OriginalCombinedState& city,OriginalFigureUpdateContext& f,
    OriginalFigure& old,std::map<size_t,int16_t>& pendingSpeech){
    if((old.type!=16&&old.type!=17)||old.owner<=0||!city.buildingContext||!f.buildings||!f.services||
       !f.figures.count(old.slot)||f.figures.size()!=2000||!city.buildings.count(size_t(old.owner)))return false;
    const size_t owner=size_t(old.owner);auto house=f.buildings->find(owner);
    if(house==f.buildings->end()||house->second.type<2||house->second.type>17)return false;
    auto c=std::make_unique<OriginalBuildingUpdateContext>(*city.buildingContext);
    if(!c->buildingInputs||!c->buildingInputs->count(owner))return false;
    auto& input=c->buildingInputs->at(owner);input=city.buildings.at(owner).state.inputs;
    input.primaryFigure=0;input.direction=house->second.roamDirection;
    house->second.primaryFigure=0;old.alive=2;f.figures.at(old.slot)=old;
    c->buildingLinks=f.buildings;c->figureServices=f.services;c->figureCellHeads=f.cellHeads;
    c->freeFigureSlots=f.freeSlots;c->highestFigureSlot=f.highestLiveSlot;
    c->figureSpeechCounters=f.speechCounters;c->figureSpeechCounts=f.speechCounts;
    c->terrain=f.terrain;c->terrainOwners=f.buildingOwners;c->terrainRandom=f.randomByte;
    c->activeSide=f.activeSide;c->cropBase=f.cropBase;c->figures.emplace();c->figureStationary.emplace();
    for(const auto& [slot,figure]:f.figures){if(slot!=c->figures->size())return false;
        c->figures->push_back(figure);c->figureStationary->operator[](slot)=figure.formationStationary;}
    c->allocatedFigures.clear();c->allocationEvents.clear();
    if(originalBuildingSpawnHouseOffender(owner,15,*c)!=OriginalBuildingUpdateBlocker::None)return false;
    c->buildingLinks->at(owner).roamDirection=c->buildingInputs->at(owner).direction;
    for(const auto& figure:*c->figures)f.figures.at(figure.slot)=figure;
    old=f.figures.at(old.slot);f.buildings=c->buildingLinks;f.services=c->figureServices;
    f.cellHeads=*c->figureCellHeads;f.freeSlots=c->freeFigureSlots;f.highestLiveSlot=c->highestFigureSlot;
    f.speechCounters=c->figureSpeechCounters;
    f.allocationEvents.insert(f.allocationEvents.end(),c->allocationEvents.begin(),c->allocationEvents.end());
    for(size_t slot:c->allocatedFigures){f.allocatedSlots.insert(slot);f.primaryImageInputs.erase(slot);
        const auto speech=c->figureSpeechChoices.find(slot);if(speech==c->figureSpeechChoices.end())return false;
        pendingSpeech[slot]=speech->second;}
    f.allocationCount+=c->allocatedFigures.size();return true;
}
inline bool originalCombinedBanditIgnite(const OriginalCombinedState& city,OriginalFigureUpdateContext& f,size_t target,
    std::map<size_t,OriginalBuildingUpdateInputs>& pending,bool legacyCounters){
    if(!city.buildingContext||!city.buildingContext->disasters||!f.services||!f.buildings||
       !f.buildings->count(target)||f.buildings->at(target).type!=209||f.figures.size()!=2000||
       !city.buildings.count(target))return false;
    if(!f.services->arsonCounters){
        // HYPOTHESIS(legacy-checkpoint-no-arson-or-fire): older native checkpoints did
        // not retain these counters; ordinary playback starts them at zero.
        // Strict playback withholds this premise and refuses the ignition.
        if(!legacyCounters)return false;f.services->arsonCounters=std::array<uint32_t,3>{};}
    if(f.services->arsonCounters->at(0)>65535)return false;
    auto c=std::make_unique<OriginalBuildingUpdateContext>(*city.buildingContext);
    if(!c->buildings||!c->buildingInputs||!c->buildings->count(target)||!c->buildingInputs->count(target))return false;
    c->buildingInputs->at(target)=pending.count(target)?pending.at(target):city.buildings.at(target).state.inputs;
    c->figureServices=f.services;c->buildingLinks=f.buildings;c->figureCellHeads=f.cellHeads;
    c->freeFigureSlots=f.freeSlots;c->highestFigureSlot=f.highestLiveSlot;c->figureStationary.emplace();c->figures.emplace();
    for(const auto& [slot,figure]:f.figures){if(slot!=c->figures->size())return false;
        c->figures->push_back(figure);c->figureStationary->operator[](slot)=figure.formationStationary;}
    c->terrain=f.terrain;c->terrainRandom=f.randomByte;c->cropBase=f.cropBase;
    c->allocatedFigures.clear();c->allocationEvents.clear();c->createdFigureRecords.clear();c->disasters->figureEffects.clear();
    auto& counts=*c->figureServices->arsonCounters;
    counts[0]=uint16_t(counts[0]+1);++counts[1];
    if(originalBuildingIgnite(*c,target)!=OriginalBuildingUpdateBlocker::None)return false;
    for(const auto& effect:c->disasters->figureEffects)c->figures->at(effect.slot).effectAnimation=effect.animation;
    for(const auto& figure:*c->figures)f.figures.at(figure.slot)=figure;
    f.services=c->figureServices;f.cellHeads=*c->figureCellHeads;f.freeSlots=c->freeFigureSlots;f.highestLiveSlot=c->highestFigureSlot;
    f.allocationEvents.insert(f.allocationEvents.end(),c->allocationEvents.begin(),c->allocationEvents.end());
    for(size_t slot:c->allocatedFigures)f.allocatedSlots.insert(slot);
    f.allocationCount+=c->allocatedFigures.size();f.buildingAllocationCount+=c->allocatedFigures.size();
    const auto& input=c->buildingInputs->at(target);auto& link=f.buildings->at(target);
    link.fireRisk=input.fireRisk;link.damageRisk=input.damageRisk;link.workers=input.workers;link.roadDistance=input.distance;
    f.buildingBurning[target]=input.burning;
    if(f.inspectorFireFields&&f.inspectorFireFields->count(target))f.inspectorFireFields->at(target)={input.fireSuppressed,input.word34};
    pending[target]=input;return true;
}
// One frame-loop iteration: 536B4D captures animation time,418AA0 computes
// flags,53A130 separately samples admission,then0..10000 ordered updates,
// then the caller's explicitly observed building draws. No catch-up premise.
struct OriginalSceneTimelineFrame {
    uint32_t animationClock=0;
    bool flameSpeed3EligibleHypothesis=false; // transient; strict callers retain observed flags.
    bool legacyArsonCountersHypothesis=false; // strict playback retains absent old-checkpoint counters.
    bool captureFigureSharedState=true;
    OriginalFigureAdmissionInputs admission;
    std::vector<bool> continueAfterPass;
    std::vector<size_t> buildingDraws;
    std::vector<uint32_t> figureDrawCells;
    // App opt-in: only the first frame may carry initial combined process state.
    std::optional<OriginalCombinedProcessInputs> combinedProcess;
    std::optional<uint32_t> farmerWallClock; //766DA0 caller observation for this frame;absent retains explicit process input
    std::optional<std::vector<std::pair<uint8_t,uint32_t>>> farmerClockReads; //task and 766DA0 time per allocation
    std::function<uint32_t(uint8_t)> farmerClockSample; // transient, never persisted in a replay
    std::shared_ptr<std::vector<std::pair<uint8_t,uint32_t>>> farmerClockCaptured;
    std::optional<std::vector<uint32_t>> marketClockReads; // 546A45 reads, in allocation order
    std::function<uint32_t()> marketClockSample;
    std::shared_ptr<std::vector<uint32_t>> marketClockCaptured;
};
struct OriginalSceneTimeline {
    bool complete=false;
    unsigned updates=0,refusedUpdate=0;
    size_t frames=0,buildingDraws=0,buildingAdvances=0;
    size_t buildingImageReselections=0;
    size_t preyDeaths=0,preyCollections=0;
    uint32_t admissionClock=0;
    OriginalAnimationClock animationClock;
    std::map<size_t,uint8_t> buildingPhases;
    std::optional<OriginalFigureUpdateContext> context;
    std::map<size_t,std::vector<OriginalStorageCompartment>> buildingStorage;
    std::map<size_t,std::pair<uint16_t,int16_t>> buildingHouses; //518DE0 type conversion and resident selector input.
    OriginalFigureOrderedPass lastPass;
    std::string refusal;
    std::optional<OriginalCombinedState> combinedState;
    std::vector<uint32_t> lastUpdateOrder;
    size_t buildingOutcomes=0;
    size_t createdBuildings=0,destroyedBuildings=0;
    size_t figureAllocations=0,buildingFigureAllocations=0;
    std::map<size_t,OriginalBuildingFootprint> buildingSelections;
};
//4711A9->469580 sorts and REWRITES +10/cell heads before drawing.
// Preserve that mutation for the next admitted pass; a draw is not read-only.
inline bool originalFigureSortDrawCell(OriginalFigureUpdateContext& context,uint32_t cell){
    if(context.cellHeads.size()!=51984||cell>=51984)return false;
    std::vector<std::pair<int,size_t>> order;std::set<size_t> visited;
    for(size_t slot=context.cellHeads[cell];slot;){const auto found=context.figures.find(slot);
        if(found==context.figures.end()||!visited.insert(slot).second||visited.size()>256||
            originalFigureDrawCell(found->second)!=cell)return false;
        const auto score=originalFigureDepthScore(found->second);if(!score)return false;
        order.emplace_back(*score,slot);slot=found->second.next;}
    std::sort(order.begin(),order.end());
    context.cellHeads[cell]=order.empty()?0:uint16_t(order.front().second);
    for(size_t n=0;n<order.size();++n)context.figures.at(order[n].second).next=n+1<order.size()?uint16_t(order[n+1].second):0;
    return true;
}
// 4891C6 -> 494D20 and 489134 -> 494920 install outgoing events.
// HYPOTHESIS(trade-departure-after-pool): these bounded initial event calls
// do not affect later figures in the same pass. Strict mode withholds them.
inline bool originalCombinedDiplomacyDeparture(OriginalCombinedState& city,const OriginalFigure& envoy){
    if(city.process.partnerEventHypotheses!=true||!city.process.diplomacyShortRoutes||!city.scenarioMessages||
       !city.buildingContext||!city.buildingContext->trade||!city.buildingContext->statistics||
       !city.buildingContext->month||!city.buildingContext->elapsedYears||!city.buildingContext->scenarioStartYears)return false;
    auto& c=*city.buildingContext;auto& messages=*city.scenarioMessages;const int current=c.statistics->currentFaction;
    const unsigned target=envoy.emissaryPayload[0];if(current<0||current>=22||target>=22||target==unsigned(current)||
       envoy.faction!=current||(envoy.linkedBuilding!=4&&envoy.linkedBuilding!=1)||city.process.diplomacyShortRoutes->at(target)!=3||
       messages.count>messages.records.size())return false;
    const auto& partner=c.trade->partners[target];if(!partner.alive||!partner.enabled||(partner.blocked&4)||partner.kind==6||partner.faction!=target)return false;
    const bool gift=envoy.linkedBuilding==1;const unsigned resource=uint16_t(envoy.variant),amount=envoy.emissaryPayload[1];
    const bool cashGift=gift&&resource==29;
    if(gift&&((cashGift?(amount!=500&&amount!=1000&&amount!=2500):
        ((resource<1||resource>28||resource==27)||(amount!=400&&amount!=800&&amount!=1600)))||partner.relationTimers.size()!=22||
        partner.relationTimers[size_t(current)][1][resource]<0||partner.relationTimers[size_t(current)][1][resource]>=40))return false;
    if(cashGift&&(!c.treasury||!c.accounting||!c.accounting->buckets))return false;
    // 491E70(flag=0) keeps the 0x77 cap closed and returns the first completed
    // record accepted by 491EA7..1F2F; only when none qualifies does the pool
    // grow (count>0x8B refuses). 494D20 then runs 499040 on that same record.
    unsigned slot=unsigned(messages.count);bool reused=false;
    for(unsigned n=0;n<messages.count&&!reused;++n){
        const auto& candidate=messages.records[n];const uint32_t flags=detail::u32(candidate.data()+40);
        if((flags&0x100)==0||(flags&0x4)==0||candidate[50])continue;
        // HYPOTHESIS(message-reuse-0x20000): 497940's 0xC7EDC8 gate is not
        // modelled, so records carrying 0x20000 stay ineligible.
        if(flags&0x20000)continue;
        // HYPOTHESIS(message-reuse-empire-scan): 4A0B70's live-empire exemption
        // is not modelled; every record must pass 4A0CE0's twelve-day age.
        if(candidate[0x84])continue;
        const int64_t eventYear=detail::i16(candidate.data()+20);
        const int64_t nowMonth=int64_t(*c.month),eventMonth=candidate[3]?int64_t(candidate[3]):12;
        const int64_t days=12*((int64_t(*c.elapsedYears)-int64_t(*c.scenarioStartYears))-eventYear)+
            (nowMonth?nowMonth:12)-eventMonth;
        if(days<12)continue;
        // HYPOTHESIS(message-reuse-type2-slots): the 0x11A2C25 slot table that
        // guards type-2 records is not modelled; never reuse those records.
        if(candidate[2]==2)continue;
        slot=n;reused=true;
    }
    if(!reused&&messages.count>=140)return false;
    const int year=originalBuildingSub32(*c.elapsedYears,*c.scenarioStartYears);
    auto& r=messages.records[slot];const auto word=[&](size_t at,int v){const uint16_t x=uint16_t(v);r[at]=uint8_t(x);r[at+1]=uint8_t(x>>8);};
    const auto fixed=[&](size_t at,int v){word(at+2,v);word(at+4,-1);word(at+6,-1);};
    word(0,int(slot));r[2]=gift?1:40;r[3]=uint8_t(*c.month);fixed(4,gift?int(resource):1);
    word(14,-1);word(16,5);word(18,10);word(20,year);fixed(20,year);
    if(gift){const int units=cashGift?int(amount):int(amount/100);word(4,int(resource));word(12,units);fixed(12,units);word(28,target);fixed(28,target);}
    else {word(30,-1);word(32,1);word(34,8);}
    word(36,-1);word(38,-1);
    for(unsigned n=0;n<4;++n)r[40+n]=uint8_t(0x100u>>(8*n));
    word(44,2);word(46,2);word(48,gift?3:0);r[50]=r[51]=0;word(52,-1);r[54]=0;word(56,-1);
    for(unsigned at:{58u,60u,62u,64u,66u,68u,70u,74u,76u})word(at,0);
    word(58,current);word(60,target);word(78,5);word(80,-1);word(82,-1);word(84,-1);
    fixed(88,0);r[96]=gift?10:1;word(114,target);r[116]=0;r[120]=255;r[121]=0;
    for(unsigned at:{124u,128u,136u,140u,144u})for(unsigned n=0;n<4;++n)
        r[at+n]=(at==128||at==136||at==140)?255:0;
    r[132]=r[133]=0;std::fill(r.begin()+148,r.begin()+258,0);if(!reused)++messages.count;
    if(cashGift){ // 494B05 -> 49D1D0 -> 591AC0, on reaching the exit.
        auto& a=*c.accounting;a.buckets->expense11400=originalBuildingAdd32(a.buckets->expense11400,int(amount));
        a.expensesOther=originalBuildingAdd32(a.expensesOther,int(amount));originalCityRefreshActualBudget(a);
        *c.treasury=originalBuildingSub32(*c.treasury,int(amount));}
    return true;
}
inline OriginalSceneTimeline originalSceneTimelineImpl(const OriginalFigureUpdateContext& initial,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalBuildingScene& scene,const SG3Archive& general,
    const OriginalBuildingEmployment* employment,uint32_t previousAdmission,OriginalAnimationClock animationClock,
    const std::vector<OriginalSceneTimelineFrame>& frames,const OriginalCombinedState* combined=nullptr){
    OriginalSceneTimeline out;out.admissionClock=previousAdmission;out.animationClock=animationClock;
    for(size_t n=0;n<frames.size();++n)if(frames[n].combinedProcess&&(!combined||n)){
        out.refusal="combined_initial_saved_state_required_on_first_frame";return out;}
    if(!scene.accepted||scene.animationTickMs||initial.figures.size()!=2000||initial.terrain.size()!=51984||initial.terrain!=scene.surface.terrain||
        frames.size()>10000){out.refusal="timeline_inputs";return out;}
    std::map<size_t,const SG3Sprite*> bases;
    // Market/service/crop-link writes do not feed a cited image selector.
    // Warehouse/station resource+amount DO: rebind their existing components
    // after every successful pass changing those inputs, then install atomically.
    for(const auto& p:scene.placed){if(p.footprint.type==161||p.components.size()!=1)continue;
        if(!p.binding.physicalId||p.binding.physicalId>general.sprites.size()){out.refusal="building_base";return out;}
        const auto& base=general.sprites[p.binding.physicalId-1];if(!base.animationSpriteCount)continue;
        const auto enabled=originalBuildingAnimationEnabled(p.footprint,employment);
        if(!enabled){out.refusal="building_animation_gate";return out;}
        if(!*enabled)continue;
        if(!p.footprint.animationInputs||!p.footprint.animationInputs->phase||
            !originalBuildingAnimationState(base,*p.footprint.animationInputs->phase)||
            !bases.emplace(p.footprint.slot,&base).second){out.refusal="building_animation_phase";return out;}
        out.buildingPhases.emplace(p.footprint.slot,*p.footprint.animationInputs->phase);
    }
    auto context=initial;std::vector<OriginalKernelAllocation> committedAllocations;std::optional<OriginalCombinedState> city;
    if(combined){city=*combined;context.workerRoadExits=combined->figures.workerRoadExits;
        if(context.buildings&&combined->figures.buildings)for(auto& entry:*context.buildings)if(entry.second.type==193){
            const auto saved=combined->figures.buildings->find(entry.first);
            if(saved!=combined->figures.buildings->end())entry.second.storage=saved->second.storage;}
        context.buildingBurning=combined->figures.buildingBurning;
        context.animalRegistry=combined->figures.animalRegistry;
        for(auto& entry:context.figures){auto& f=entry.second;const auto found=combined->figures.figures.find(entry.first);
            if(f.type==2&&!f.effectAnimation&&found!=combined->figures.figures.end())f.effectAnimation=found->second.effectAnimation;}
        context.migrationRoadEndpoints=combined->figures.migrationRoadEndpoints;
        context.traderStationGoodsHypothesis=combined->figures.traderStationGoodsHypothesis;
        context.traderExportLimitHypothesis=combined->figures.traderExportLimitHypothesis;
        context.stationPartialReturnHypothesis=combined->figures.stationPartialReturnHypothesis;
        context.stallFoodPickupEmptyHypothesis=combined->figures.stallFoodPickupEmptyHypothesis;
        context.wellRankedReturn=combined->figures.wellRankedReturn;
        context.house6RoadVirtualHypothesis=combined->figures.house6RoadVirtualHypothesis;
        context.traderScenarioNetworkMode=combined->figures.traderScenarioNetworkMode;
        if(combined->process.crtRandom)context.crtRandom=combined->process.crtRandom;
        if(combined->process.soundEffectsEnabled)context.soundEffectsEnabled=combined->process.soundEffectsEnabled;
        if(combined->process.buildingEditMode)context.buildingEditMode=combined->process.buildingEditMode;city->figures=context;
        if(!city->process.cityClocks){out.refusal="city_clocks_529990_initial_values_required";return out;}}
    for(const auto& frame:frames){
        const bool goalsPreviouslyComplete = city && (city->goalCompletionObserved||city->bankruptcyObserved);
        if(city&&frame.farmerWallClock){city->process.wallClock=frame.farmerWallClock;
            if(city->buildingContext)city->buildingContext->wallClock=frame.farmerWallClock;}
        if(city&&city->buildingContext){city->buildingContext->farmerClockReads=frame.farmerClockReads;
            city->buildingContext->farmerClockCursor=0;city->buildingContext->farmerClockSample=frame.farmerClockSample;}
        if(frame.buildingDraws.size()>40000||frame.figureDrawCells.size()>4*51984){out.refusal="draw_budget";return out;}
        out.animationClock=originalAnimationClockFrame(out.animationClock,frame.animationClock);
        auto input=frame.admission;input.last=out.admissionClock;
        const auto admitted=originalFigureAdmission(input);
        const auto count=originalFigureUpdatesBeforeDraw(admitted,frame.continueAfterPass);
        if(!count||*count>10000-out.updates){out.refusal="admitted_update_observations";return out;}
        out.admissionClock=admitted.last;
        for(unsigned step=0;step<*count;++step){
            context.allocationEvents.clear();
            if(city){city->figures=context;
                out.refusal=originalCombinedBeforeFigures(*city,out.lastUpdateOrder);
                out.figureAllocations=city->figures.allocationCount;out.buildingFigureAllocations=city->figures.buildingAllocationCount;
                if(!out.refusal.empty()){
                    //Diagnostic events include constructors reached before a
                    //later required process input refuses the atomic phase.
                    if(city->buildingContext&&city->buildingContext->allocatedFigures.size()>out.buildingFigureAllocations){
                        out.figureAllocations+=city->buildingContext->allocatedFigures.size()-out.buildingFigureAllocations;
                        out.buildingFigureAllocations=city->buildingContext->allocatedFigures.size();}
                    out.refusedUpdate=out.updates+1;out.lastPass={};return out;}
                if(auto e=originalKernelAuthorityIssue(*city);!e.empty()){out.refusal=e;out.refusedUpdate=out.updates+1;return out;}
                OriginalBuildingProfile selectionProfile;
                for(const auto& e:city->buildings)selectionProfile.footprints.push_back(e.second.state.building);
                for(const auto& p:scene.placed){const auto& footprint=city->buildings.at(p.footprint.slot).state.building;
                    const auto alive=city->buildings.at(p.footprint.slot).state.inputs.alive;
                    if((alive!=1&&alive!=3)||footprint.type==161){
                        bases.erase(p.footprint.slot);out.buildingPhases.erase(p.footprint.slot);
                        out.buildingSelections.erase(p.footprint.slot);continue;}
                    const auto previous=out.buildingSelections.find(p.footprint.slot);
                    const auto before=bindOriginalBuildingComponents(previous==out.buildingSelections.end()?p.footprint:previous->second,"DATA/China_General.sg3",general,&selectionProfile);
                    const auto after=bindOriginalBuildingComponents(footprint,"DATA/China_General.sg3",general,&selectionProfile);
                    if(!before||!after){out.refusal="combined_building_image_inputs_slot_"+std::to_string(p.footprint.slot)+
                        "_type_"+std::to_string(footprint.type)+(before?"_after":"_before");out.refusedUpdate=out.updates+1;return out;}
                    bool changed=before->size()!=after->size();
                    if(!changed)for(size_t k=0;k<before->size();++k)changed|=before->at(k).binding.physicalId!=after->at(k).binding.physicalId;
                    if(changed){++out.buildingImageReselections;
                        const auto animated=bases.find(p.footprint.slot);
                        if(animated!=bases.end()){
                            if(after->size()!=1||!after->front().binding.physicalId||after->front().binding.physicalId>general.sprites.size()){
                                out.refusal="combined_reselected_animation_base";out.refusedUpdate=out.updates+1;return out;}
                            const auto& base=general.sprites[after->front().binding.physicalId-1];
                            if(!originalBuildingAnimationState(base,out.buildingPhases.at(p.footprint.slot))){
                                out.refusal="combined_reselected_animation_phase";out.refusedUpdate=out.updates+1;return out;}
                            animated->second=&base;
                        }}
                    out.buildingSelections[p.footprint.slot]=footprint;}
                city->figures.animalRegion=city->buildingContext?city->buildingContext->engineRegion:std::nullopt;
                if(city->canalWork && city->canalWork->phaseZeroDurations){
                    const auto& stats=city->buildingContext->statistics;
                    city->figures.canalWorkDuration.reset();
                    const auto& rows=city->buildingContext->monumentRegistry;
                    const int stage=rows&&!rows->empty()?rows->front().stage:0;
                    const bool second=stage==1,third=stage==2;
                    city->figures.canalWorkPhase=third?2:second?1:0;
                    const auto& durations=third?city->canalWork->phaseTwoDurations:
                        second?city->canalWork->phaseOneDurations:city->canalWork->phaseZeroDurations;
                    if(durations && stats && stats->religionBonusEnabled && (!*stats->religionBonusEnabled || stats->religionBonus))
                        city->figures.canalWorkDuration=durations->at(
                            *stats->religionBonusEnabled && *stats->religionBonus==3);
                }
                if(city->canalWork){
                    city->figures.canalWaitingParts=city->canalWork->waitingParts;
                    city->figures.canalAssignedJobs=city->canalWork->assignedJobs;
                    city->figures.canalTravelJobs=city->canalWork->travelJobs;
                    city->figures.canalActiveJobs=city->canalWork->activeJobs;
                    city->figures.canalJobRoads.clear();
                    city->figures.canalCompletionRoots.clear();
                    for(const auto& entry:city->figures.figures){
                        const auto& worker=entry.second;
                        if(worker.alive!=1 || worker.type!=10 || worker.subtype!=102)continue;
                        if(worker.action==15){
                            const auto assignment=std::find_if(city->canalWork->assignedJobs.begin(),city->canalWork->assignedJobs.end(),
                                [&](const auto& item){return item.second==worker.slot;});
                            if(assignment!=city->canalWork->assignedJobs.end()){
                                const auto root=originalCombinedCanalRoot(*city,assignment->first);
                                if(root)city->figures.canalCompletionRoots[worker.slot]=*root;
                            }
                            continue;
                        }
                        if(worker.action!=14)continue;
                        const bool activeContainer=city->canalWork->containersBound && city->canalWork->activeJobs.count(worker.slot) &&
                            city->canalWork->activeJobs.at(worker.slot)==size_t(worker.delivery);
                        const bool linked=std::any_of(city->canalWork->assignedJobs.begin(),city->canalWork->assignedJobs.end(),
                            [&](const auto& assignment){return assignment.second==worker.slot;});
                        // HYPOTHESIS(canal-independent-active-job): +70 keeps
                        // the active worker after the pending +50 link changes.
                        if(!activeContainer && !linked && !originalCanalActiveRetiredJob(*city,worker,true))continue;
                        const auto road=originalCombinedCanalCompletionRoad(*city,worker);
                        const auto root=worker.delivery>0?originalCombinedCanalRoot(*city,size_t(worker.delivery)):std::nullopt;
                        if(road && root){city->figures.canalJobRoads[worker.slot]=*road;
                            city->figures.canalCompletionRoots[worker.slot]=*root;}
                    }
                    // 56E290 resolves the phase-two successor road for type 82;
                    // the work action keeps the completed part as its delivery.
                    for(const auto& entry:city->figures.figures){
                        const auto& worker=entry.second;
                        if(worker.alive!=1 || worker.type!=kOriginalCanalMasonType || worker.delivery<=0)continue;
                        if(worker.action!=7 && worker.action!=8 && worker.action!=10 && worker.action!=11)continue;
                        const auto road=originalCombinedCanalCompletionRoad(*city,worker);
                        if(road)city->figures.canalJobRoads[worker.slot]=*road;
                    }
                }
                if(!originalCombinedPreparePalaceCarpenters(*city)){
                    out.refusal="palace_carpenter_transit_inputs";out.refusedUpdate=out.updates+1;return out;
                }
                if(!originalCombinedPreparePalaceLaborers(*city)){
                    out.refusal="palace_laborer_transit_inputs";out.refusedUpdate=out.updates+1;return out;
                }
                if(!originalCombinedPreparePalaceTimber(*city)){
                    out.refusal="palace_timber_transit_inputs";out.refusedUpdate=out.updates+1;return out;
                }
                auto& fireFields=city->figures.inspectorFireFields.emplace();
                if(city->figures.inspectorFireRegistry)for(size_t slot:*city->figures.inspectorFireRegistry){
                    const auto target=city->buildings.find(slot);
                    if(target!=city->buildings.end()){
                        const auto& input=target->second.state.inputs;
                        fireFields.emplace(slot,std::make_pair(input.fireSuppressed,input.word34));
                    }
                }
                originalCombinedPrepareTrader(*city);context=city->figures;out.lastUpdateOrder.push_back(0x4e27e0);}
            if(step==0){context.marketClockReads=frame.marketClockReads;context.marketClockCursor=0;context.marketClockSample=frame.marketClockSample;}
            const auto priorArrival=city?originalCombinedBeginFigureArrivals(context):std::optional<uint32_t>{};
            context.animationFlags=out.animationClock.flags;context.flameSpeed3EligibleHypothesis=frame.flameSpeed3EligibleHypothesis;
            auto* growth=city&&city->buildingContext&&city->buildingContext->resourceGrowth?
                &*city->buildingContext->resourceGrowth:nullptr;
            std::map<size_t,OriginalBuildingUpdateInputs> pendingArsons;
            std::map<size_t,int16_t> pendingCriminalSpeech;
            if(city)context.banditIgnite=[&](OriginalFigureUpdateContext& f,size_t target){
                return originalCombinedBanditIgnite(*city,f,target,pendingArsons,frame.legacyArsonCountersHypothesis);};
            if(city)context.criminalFallback=[&](OriginalFigureUpdateContext& f,OriginalFigure& actor){
                return originalCombinedCriminalFallback(*city,f,actor,pendingCriminalSpeech);};
            out.lastPass=originalFigureOrderedNextPass(context,archives,growth?&growth->flags[0]:nullptr,
                frame.captureFigureSharedState);
            if(city){out.figureAllocations=out.lastPass.allocationCount;out.buildingFigureAllocations=out.lastPass.buildingAllocationCount;}
            if(!out.lastPass.complete||!out.lastPass.context){out.refusedUpdate=out.updates+1;
                out.refusal=out.lastPass.firstBlockedSlot?originalFigureUpdateStatusName(out.lastPass.figures.at(out.lastPass.firstBlockedSlot).status):"ordered_pool_inputs";
                if(city&&out.lastPass.firstBlockedSlot){const auto& blocked=context.figures.at(out.lastPass.firstBlockedSlot);
                    out.refusal+="_slot_"+std::to_string(blocked.slot)+"_type_"+std::to_string(blocked.type)+"_action_"+std::to_string(blocked.action);}
                return out;}
            out.lastPass.context->banditIgnite={};context.banditIgnite={};
            out.lastPass.context->criminalFallback={};context.criminalFallback={};
            if(city&&city->buildingContext)for(const auto& [slot,speech]:pendingCriminalSpeech){
                city->buildingContext->figureSpeechChoices[slot]=speech;
                city->buildingContext->highestEverFigureSlot=std::max(city->buildingContext->highestEverFigureSlot,slot);
            }
            if(city&&!pendingArsons.empty()&&city->buildingContext)
                city->buildingContext->highestEverFigureSlot=std::max(city->buildingContext->highestEverFigureSlot,out.lastPass.context->highestLiveSlot);
            if(city)for(const auto& [slot,input]:pendingArsons){
                auto& dst=city->buildings.at(slot).state.inputs;
                dst.fireRisk=input.fireRisk;dst.damageRisk=input.damageRisk;dst.distance=input.distance;
                dst.word34=input.word34;dst.workers=input.workers;dst.suppression=input.suppression;
                dst.burning=input.burning;dst.fireproof=input.fireproof;dst.fireSuppressed=input.fireSuppressed;
                if(city->buildingContext&&city->buildingContext->buildingInputs)
                    city->buildingContext->buildingInputs->at(slot)=dst;
            }
            if(city)for(const auto& entry:out.lastPass.figures)if(entry.second.diplomacyDeparture&&
                !originalCombinedDiplomacyDeparture(*city,*entry.second.diplomacyDeparture)){
                out.refusal="diplomacy_departure_event_inputs";out.refusedUpdate=out.updates+1;return out;}
            for(const auto& e:context.figures){const auto& before=e.second;const auto& after=out.lastPass.context->figures.at(e.first);
                if(before.type==76&&before.alive==1&&before.action!=10&&after.action==10)++out.preyDeaths;
                if(before.type==40&&before.action==9&&after.type==40&&after.action==8&&before.target>0){
                    const auto prey=context.figures.find(size_t(before.target));
                    if(prey!=context.figures.end()&&prey->second.type==76&&prey->second.action==10)++out.preyCollections;}}
            if(context.buildings&&out.lastPass.context->buildings)for(const auto& p:scene.placed){
                const auto before=context.buildings->find(p.footprint.slot),after=out.lastPass.context->buildings->find(p.footprint.slot);
                if(before==context.buildings->end()||after==out.lastPass.context->buildings->end())continue;
                if(before->second.type>=2&&before->second.type<18&&
                    before->second.type!=after->second.type){
                    auto footprint=p.footprint;if(!footprint.imageInputs){out.refusal="house_image_inputs";return out;}
                    footprint.type=after->second.type;footprint.imageInputs->word20=after->second.residents;
                    if(!bindOriginalBuildingComponents(footprint,"DATA/China_General.sg3",general)){out.refusal="house_image_reselection";return out;}
                    out.buildingHouses[p.footprint.slot]={after->second.type,after->second.residents};++out.buildingImageReselections;}
                if(!after->second.storage||after->second.type==193)continue;
                bool changed=!before->second.storage||before->second.storage->size()!=after->second.storage->size();
                if(!changed)for(size_t k=0;k<after->second.storage->size();++k){const auto& a=before->second.storage->at(k);const auto& b=after->second.storage->at(k);
                    changed|=a.resource!=b.resource||a.amount!=b.amount;}
                if(changed){auto footprint=p.footprint;if(!footprint.imageInputs){out.refusal="storage_image_inputs";return out;}
                    footprint.imageInputs->compartments=after->second.storage;
                    if(!bindOriginalBuildingComponents(footprint,"DATA/China_General.sg3",general)){out.refusal="storage_image_reselection";return out;}
                    out.buildingStorage[p.footprint.slot]=*after->second.storage;++out.buildingImageReselections;}}
            if(city&&out.lastPass.context->buildings)for(const auto& e:*out.lastPass.context->buildings){
                if(e.second.storage&&e.second.type!=193)out.buildingStorage[e.first]=*e.second.storage;}
            if(city){
                if(!originalCombinedTreeRedraw(*city,*out.lastPass.context)){
                    out.refusal="tree_redraw_inputs";out.refusedUpdate=out.updates+1;return out;}
                if(!originalCombinedQuarryRedraw(*city,*out.lastPass.context)){
                    out.refusal="quarry_redraw_inputs";out.refusedUpdate=out.updates+1;return out;}
                if(!originalCombinedCanalPhaseRedraw(*city,context,*out.lastPass.context)){
                    out.refusal="canal_phase_redraw_inputs";out.refusedUpdate=out.updates+1;return out;
                }
                if(!originalCombinedPalacePhaseRedraw(*city,context,*out.lastPass.context)){
                    out.refusal="palace_foundation_phase_redraw_inputs";out.refusedUpdate=out.updates+1;return out;
                }
                if(city->palaceWork&&!city->canalWork)originalCombinedCommitPalaceCarpenters(*city,*out.lastPass.context);
                if(city->palaceWork&&!city->canalWork)originalCombinedCommitPalaceLaborers(*city,*out.lastPass.context);
                originalCombinedCommitPalaceTimber(*city,*out.lastPass.context);
                city->figures=*out.lastPass.context;city->figures.flameSpeed3EligibleHypothesis=false;
                if(city->figures.inspectorFireFields)for(const auto& [slot,fields]:*city->figures.inspectorFireFields){
                    const auto building=city->buildings.find(slot);if(building!=city->buildings.end())building->second.state.inputs.word34=fields.second;
                }
                if(city->canalWork && city->figures.canalWaitingParts && city->figures.canalAssignedJobs){
                    city->canalWork->waitingParts=*city->figures.canalWaitingParts;
                    city->canalWork->assignedJobs=*city->figures.canalAssignedJobs;
                    if(city->canalWork->containersBound){auto& phases=city->canalWork->waitingPhases;
                        for(auto it=phases.begin();it!=phases.end();)
                            if(std::find(city->canalWork->waitingParts.begin(),city->canalWork->waitingParts.end(),it->first)==city->canalWork->waitingParts.end())it=phases.erase(it);
                            else ++it;}
                    if(city->figures.canalTravelJobs)city->canalWork->travelJobs=*city->figures.canalTravelJobs;
                    if(city->figures.canalActiveJobs)city->canalWork->activeJobs=*city->figures.canalActiveJobs;
                }
                out.lastPass.context->flameSpeed3EligibleHypothesis=false;
                originalCombinedCommitFigureArrivals(*city,priorArrival);
                if(city->figures.services&&city->figures.services->population)
                    *out.lastPass.context->services->population=*city->figures.services->population;
                if(!originalCombinedCommitTrader(*city))out.refusal="trader_accounting_commit_required";
                if(out.refusal.empty())out.refusal=originalCombinedSyncBuildings(*city);
                if(out.refusal.empty())out.refusal=originalKernelAuthorityIssue(*city);
                if(out.refusal.empty()&&!originalCombinedGenericMonumentPhases(*city))out.refusal="generic_monument_phase_sync";
                if(out.refusal.empty())out.refusal=originalCombinedAfterFigures(*city,out.lastUpdateOrder);
                if(!out.refusal.empty()){out.refusedUpdate=out.updates+1;out.lastPass={};return out;}
                // The post-figure manager may allocate a laborer. Publish its
                // writes after the ordered pass, so the next update sees the
                // same figure pool and building links as the combined city.
                *out.lastPass.context=city->figures;
                out.lastPass.context->harvestProductionDelta.reset();
                out.lastPass.context->quarryExtractions.reset();city->figures.quarryExtractions.reset();
                out.lastPass.context->treeExtractions.reset();city->figures.treeExtractions.reset();
                for(const auto& p:scene.placed){const auto& b=city->buildings.at(p.footprint.slot).state;
                    if((b.inputs.alive==1||b.inputs.alive==3)&&b.building.type!=161)
                        out.buildingSelections[p.footprint.slot]=b.building;}}
            context=*out.lastPass.context;committedAllocations.insert(committedAllocations.end(),context.allocationEvents.begin(),context.allocationEvents.end());++out.updates;
        }
        if(frame.marketClockReads&&context.marketClockCursor!=frame.marketClockReads->size()){
            out.refusal="market_clock_observation_count";return out;}
        context.marketClockReads.reset();context.marketClockCursor=0;context.marketClockSample={};
        if(city){city->figures.marketClockReads.reset();city->figures.marketClockCursor=0;city->figures.marketClockSample={};}
        if(city&&city->buildingContext&&city->buildingContext->farmerClockReads){auto& c=*city->buildingContext;
            if(c.farmerClockCursor!=c.farmerClockReads->size()){out.refusal="farmer_clock_observation_count";return out;}
            c.farmerClockReads.reset();c.farmerClockCursor=0;}
        if(city&&city->buildingContext)city->buildingContext->farmerClockSample={};
        // At zoom3 N=9792 the ordered figure pass precedes the mode-66 panel
        // branch. Neither city figure drawing nor cell sorting runs before
        // the checkpoint poll. HYPOTHESIS(victory-skips-city-draw) extends
        // this ordering to other frames that first observe goal completion.
        if(city && (city->goalCompletionObserved||city->bankruptcyObserved) && !goalsPreviouslyComplete){
            ++out.frames;
            continue;
        }
        // One supplied slot means one actual draw, repetitions are meaningful.
        for(size_t slot:frame.buildingDraws){const auto base=bases.find(slot);
            if(city&&city->buildings.count(slot)&&city->buildings.at(slot).state.inputs.alive!=1&&city->buildings.at(slot).state.inputs.alive!=3)continue;
            if(base==bases.end()){
                // App draw requests originate at load; a later staffing or
                // suppression change may disable an initially animated building.
                const auto placed=std::find_if(scene.placed.begin(),scene.placed.end(),[&](const auto& p){return p.footprint.slot==slot;});
                if(city&&city->buildings.count(slot)&&city->buildings.at(slot).state.building.type==161)continue;
                if(placed!=scene.placed.end()){const auto enabled=originalBuildingAnimationEnabled(placed->footprint,employment);
                    if(enabled&&!*enabled)continue;}
                out.refusal="unbound_building_draw_slot_"+std::to_string(slot);return out;}
            const auto phase=originalBuildingAnimationDraw(*base->second,out.buildingPhases.at(slot),out.animationClock.flags);
            if(!phase){out.refusal="building_animation_draw";return out;}
            out.buildingAdvances+=out.animationClock.flags[base->second->animationSpeedId];
            out.buildingPhases.at(slot)=*phase;++out.buildingDraws;
        }
        for(uint32_t cell:frame.figureDrawCells)if(!originalFigureSortDrawCell(context,cell)){
            out.refusal="figure_draw_cell_sort";return out;}
        ++out.frames;
    }
    context.allocationEvents=std::move(committedAllocations);
    if(city){city->figures=context;city->process.crtRandom=context.crtRandom;
        if(auto e=originalKernelAuthorityIssue(*city);!e.empty()){out.refusal=e;return out;}
        for(auto& e:city->buildings){const auto phase=out.buildingPhases.find(e.first);
            if(phase!=out.buildingPhases.end()&&e.second.state.building.animationInputs)e.second.state.building.animationInputs->phase=phase->second;}
        if(city->buildingContext&&city->buildingContext->disasters){out.createdBuildings=city->buildingContext->disasters->createdBuildings.size();
            out.destroyedBuildings=city->buildingContext->disasters->destroyedBuildings.size();}
        out.buildingOutcomes=combined->buildings.size();out.combinedState=std::move(city);}
    out.context=std::move(context);out.complete=true;return out;
}
inline OriginalSceneTimeline originalSceneTimeline(const OriginalFigureUpdateContext& initial,
    const std::map<uint32_t,const SG3Archive*>& archives,const OriginalBuildingScene& scene,const SG3Archive& general,
    const OriginalBuildingEmployment* employment,uint32_t previousAdmission,OriginalAnimationClock animationClock,
    const std::vector<OriginalSceneTimelineFrame>& frames,const OriginalCombinedState* combined=nullptr){
    auto out=originalSceneTimelineImpl(initial,archives,scene,general,employment,previousAdmission,animationClock,frames,combined);
    if(combined&&!out.complete){out.context.reset();out.combinedState.reset();out.lastPass={};
        out.buildingPhases.clear();out.buildingStorage.clear();out.buildingHouses.clear();out.buildingSelections.clear();}
    return out;
}
// Install an entirely completed timeline only. Figure placement and building
// phase replacement are atomic; failed later passes cannot paint a stale prefix.
inline bool installOriginalSceneTimeline(OriginalBuildingScene& scene,const OriginalMapTerrain& terrain,
    const OriginalFigureProfile& saved,const std::map<uint32_t,const SG3Archive*>& archives,
    const OriginalBuildingProfile& buildings,const SG3Archive& general,const OriginalSceneTimeline& timeline,
    const SG3Archive* terrainArchive=nullptr){
    if(!scene.accepted||!timeline.complete||!timeline.context||timeline.context->figures.size()!=2000||
        (!timeline.combinedState&&timeline.context->terrain!=terrain.flags))return false;
    auto updated=saved;updated.live.clear();updated.slots.clear();updated.cellHeads=timeline.context->cellHeads;
    for(const auto& e:timeline.context->figures){updated.slots.push_back(e.second);if(originalFigureHasLiveRecord(e.second))updated.live.push_back(e.second);}
    const size_t outcomes=saved.live.size()+(timeline.combinedState?timeline.figureAllocations:timeline.context->allocatedSlots.size());
    if(updated.live.size()>outcomes)return false;
    auto next=scene;
    if(timeline.combinedState&&timeline.combinedState->buildingContext){const auto& c=*timeline.combinedState->buildingContext;
        if(c.disasters&&!c.disasters->destroyedBuildings.empty()){
            next.placed.erase(std::remove_if(next.placed.begin(),next.placed.end(),[&](const auto& p){
                const auto& state=timeline.combinedState->buildings.at(p.footprint.slot).state;
                // A prior demolition keeps this filter active on every later
                // frame. Moving in or changing tier preserves the plot. Let
                // buildingSelections below rebind its new house components.
                const auto& old=p.footprint;
                const auto& live=state.building;
                const bool samePlot=originalBuildingIsHouse(old.type)&&originalBuildingIsHouse(live.type)&&
                    (old.type<11)==(live.type<11)&&old.size==live.size;
                return (state.inputs.alive!=1&&state.inputs.alive!=3)||(live.type!=old.type&&!samePlot)||
                    state.building.x!=p.footprint.x||state.building.y!=p.footprint.y;}),next.placed.end());
            next.overlays.erase(std::remove_if(next.overlays.begin(),next.overlays.end(),[&](const auto& p){
                return p.mode!=4&&std::find(c.disasters->destroyedBuildings.begin(),c.disasters->destroyedBuildings.end(),p.sourceSlot)!=c.disasters->destroyedBuildings.end();}),next.overlays.end());
            next.surface=c.resourceGrowth->surface;next.surface.terrain=timeline.context->terrain;
            next.rebuiltMovementTerrain=timeline.context->terrain;
            next.buildingOccupancy.assign(51984,0);for(size_t cell=0;cell<51984;++cell)next.buildingOccupancy[cell]=timeline.context->buildingOwners.at(cell)!=0;}
        if(c.resourceGrowth&&(c.resourceGrowth->calls||c.desirabilityCalls)){const auto& s=c.resourceGrowth->surface;
            if(s.image.size()!=51984||s.subTile.size()!=51984)return false;next.surface.image=s.image;next.surface.subTile=s.subTile;}
        if((timeline.combinedState->canalWork && timeline.combinedState->canalWork->redraws)||timeline.combinedState->resourceRedraws){
            if(!c.resourceGrowth)return false;
            const auto& s=c.resourceGrowth->surface;
            if(s.image.size()!=51984 || s.draw.size()!=51984 || s.subTile.size()!=51984)return false;
            next.surface.image=s.image;next.surface.draw=s.draw;next.surface.subTile=s.subTile;
        }
        if(timeline.combinedState->palaceWork&&c.monumentRegistry&&!c.monumentRegistry->empty()&&
           c.monumentRegistry->front().stage>=5){
            if(!c.resourceGrowth||!timeline.combinedState->rebuiltMovementTerrain||timeline.context->buildingOwners.size()!=51984)return false;
            next.surface.terrain=timeline.context->terrain;next.surface.gBEBF3A=c.resourceGrowth->surface.gBEBF3A;
            next.rebuiltMovementTerrain=*timeline.combinedState->rebuiltMovementTerrain;
            next.buildingOccupancy.assign(51984,0);for(size_t cell=0;cell<51984;++cell)next.buildingOccupancy[cell]=timeline.context->buildingOwners[cell]!=0;
        }
        if(c.irrigation&&c.irrigationCalls){if(c.irrigation->image.size()!=51984)return false;next.surface.image=c.irrigation->image;}
        for(auto& p:next.placed){if(p.footprint.type==161)continue;
            const auto selected=timeline.buildingSelections.find(p.footprint.slot);
            if(selected==timeline.buildingSelections.end()){
                // HYPOTHESIS(vacant-house-pending-removal): leave the existing tiles
                // in place between 518AB2 marking the slot and 428DA5 clearing it.
                const auto b=timeline.combinedState->buildings.find(p.footprint.slot);
                if(b!=timeline.combinedState->buildings.end() &&
                   originalCombinedPendingVacantHouse(b->second.state,b->second.state.inputs))continue;
                return false;
            }
            const auto components=bindOriginalBuildingComponents(selected->second,"DATA/China_General.sg3",general,&buildings);if(!components)return false;
            p.footprint=selected->second;p.components=*components;p.binding=components->front().binding;
            for(const auto& component:p.components){if(!timeline.context->cropBase||component.binding.physicalId<201)return false;
                for(unsigned y=0;y<component.side;++y)for(unsigned x=0;x<component.side;++x){
                    const size_t cell=*timeline.context->cropBase+(p.footprint.y+component.y+y)*228+p.footprint.x+component.x+x;
                    if(cell>=next.surface.image.size())return false;next.surface.image[cell]=(component.binding.tileset<<14)|(component.binding.physicalId-201);}}}}
    for(auto& p:next.placed){const auto house=timeline.buildingHouses.find(p.footprint.slot);if(house==timeline.buildingHouses.end())continue;
        if(timeline.combinedState){const auto b=timeline.combinedState->buildings.find(p.footprint.slot);
            if(b!=timeline.combinedState->buildings.end()&&b->second.state.inputs.alive==0)continue;}
        if(!p.footprint.imageInputs||!timeline.context->cropBase)return false;
        p.footprint.type=house->second.first;p.footprint.imageInputs->word20=house->second.second;
        const auto components=bindOriginalBuildingComponents(p.footprint,"DATA/China_General.sg3",general);if(!components)return false;
        p.components=*components;p.binding=components->front().binding;
        if(p.binding.physicalId<201)return false;
        for(unsigned y=0;y<originalFootprintHeight(p.footprint);++y)for(unsigned x=0;x<originalFootprintWidth(p.footprint);++x){
            const size_t cell=*timeline.context->cropBase+(p.footprint.y+y)*228+p.footprint.x+x;
            if(cell>=next.surface.image.size())return false;
            next.surface.image[cell]=(p.binding.tileset<<14)|(p.binding.physicalId-201);}}
    for(auto& p:next.placed){const auto storage=timeline.buildingStorage.find(p.footprint.slot);if(storage==timeline.buildingStorage.end())continue;
        if(!p.footprint.imageInputs||!timeline.context->cropBase)return false;
        p.footprint.imageInputs->compartments=storage->second;
        const auto components=bindOriginalBuildingComponents(p.footprint,"DATA/China_General.sg3",general);if(!components)return false;
        p.components=*components;p.binding=components->front().binding;
        for(const auto& c:p.components){const size_t cell=*timeline.context->cropBase+(p.footprint.y+c.y)*228+p.footprint.x+c.x;
            if(cell>=next.surface.image.size()||c.binding.physicalId<201)return false;
            next.surface.image[cell]=(c.binding.tileset<<14)|(c.binding.physicalId-201);}}
    if(timeline.combinedState&&timeline.combinedState->buildingContext&&timeline.combinedState->buildingContext->disasters){
        const auto& c=*timeline.combinedState->buildingContext;
        for(const auto& ruin:c.disasters->createdBuildings){if(!terrainArchive||!ruin.imageInputs||ruin.type!=161||ruin.size!=1)return false;
            const auto& state=timeline.combinedState->buildings.at(ruin.slot).state;if(state.inputs.alive!=1&&state.inputs.alive!=3)continue;
            if(state.building.type!=161||state.building.x!=ruin.x||state.building.y!=ruin.y)continue;
            if(std::any_of(next.placed.begin(),next.placed.end(),[&](const auto& p){return p.footprint.slot==ruin.slot;}))continue;
            const uint32_t word=next.surface.image.at(ruin.imageInputs->gridIndex),id=(word&0x3fff)+201;
            if(word>>14!=3||id>terrainArchive->sprites.size())return false;
            const auto& sprite=terrainArchive->sprites[id-1];if(sprite.type!=30||sprite.width!=78||sprite.uncompressedLength!=3200)return false;
            OriginalBuildingImageBinding binding;binding.archive="DATA/China_Terrain.sg3";binding.tileset=3;binding.imageCode=0x612;
            binding.variant=uint16_t(*ruin.imageInputs->randomByte&7);binding.physicalId=id;binding.archiveIndex=id-1;
            next.placed.push_back({state.building,binding,ruin.x,ruin.y,{{binding,0,0,1}}});}
        next.liveRecords=scene.liveRecords+timeline.createdBuildings-timeline.destroyedBuildings;}
    next.overlays.erase(std::remove_if(next.overlays.begin(),next.overlays.end(),[](const auto& o){return o.mode==3;}),next.overlays.end());
    next.animationSelected=0;
    for(const auto& p:next.placed){const auto found=timeline.buildingPhases.find(p.footprint.slot);if(found==timeline.buildingPhases.end())continue;
        const unsigned frame=found->second&127;if(!frame)continue;
        const size_t id=p.binding.physicalId+frame;if(id>general.sprites.size())return false;
        const auto offset=originalBuildingAnimationOffset(general.sprites[p.binding.physicalId-1],general.sprites[id-1],p.footprint.size);
        if(!offset)return false;
        next.overlays.push_back({"DATA/China_General.sg3",uint32_t(id),2,uint16_t(p.drawX),uint16_t(p.drawY),offset->first,offset->second,
            {p.drawX+p.drawY,p.drawX,2,p.footprint.slot},0,3,p.footprint.slot});++next.animationSelected;
    }
    auto currentTerrain=terrain;currentTerrain.flags=timeline.context->terrain;
    installOriginalFigureOverlays(next,currentTerrain,updated,archives,0,OriginalFigureRenderSource::Saved,&buildings);
    next.figureRemoved=outcomes-updated.live.size();next.figureLive=outcomes;
    next.figurePostLoadK1=timeline.updates==1;next.timelineUpdates=timeline.updates;next.timelineFrames=timeline.frames;
    next.timelineCombined=timeline.combinedState.has_value();
    scene=std::move(next);return true;
}
}
