#include "original_building_update.hpp"
#include "original_player_building.hpp"
#include "original_goal_walk.hpp"
#include "original_save.hpp"
#include "original_pak.hpp"
#include "original_building_scene.hpp"
#include "native_city_context.hpp"
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <memory>
#include <stdexcept>
using namespace game_lab;
namespace {
size_t checks=0;
void need(bool v,const char* message){++checks;if(!v)throw std::runtime_error(message);}
OriginalBuildingUpdateState field(uint16_t type=194,int16_t progress=0,uint16_t flags=0){
    OriginalBuildingUpdateState s;s.building.type=type;s.building.slot=7;s.building.size=1;
    s.building.imageInputs=OriginalBuildingImageInputs{};s.building.imageInputs->randomByte=0;s.building.imageInputs->cropWord4=progress;
    const unsigned resource=type==28?12:type==194?19:type==195?7:type==196?5:type==197?6:type==198?3:type==199?1:1;
    s.inputs.identity=7;s.inputs.alive=1;s.inputs.output=uint8_t(resource);s.inputs.industry.emplace();
    s.inputs.industry->at(0)=uint8_t(progress);s.inputs.industry->at(1)=uint8_t(uint16_t(progress)>>8);
    originalBuildingSetCropFlags(s.inputs,flags);return s;
}
OriginalBuildingUpdateContext context(OriginalBuildingUpdateScope scope){
    OriginalBuildingUpdateContext c(scope,true);c.phase=0;c.monthPart=1;c.cycle=4;c.month=7;c.terrainFlags=8;c.typeDisabled=false;return c;
}
OriginalBuildingUpdateContext tailFixture(){
    auto c=context(OriginalBuildingUpdateScope::AdmittedTicks);c.phase=50;c.monthPart=0;c.cycle=4;
    c.cycleTail.emplace();c.cycleTail->alternateMode=false;c.cycleTail->smoothedHealth=59;c.cycleTail->healthTarget=80;
    c.cycleTail->productionHistory={3,901,2,603};c.cycleTail->currentHealthRating=147;
    c.labor.emplace();c.labor->difficulty=2;c.labor->health=59;c.populationTotal=400;
    c.buildingTotals.emplace();c.buildingTotals->staffedProducers[4]=2;c.buildingTotals->staffedProducers[2]=1;
    c.goodsRecords.emplace();c.goods.emplace();c.trade.emplace();c.statistics.emplace();c.statistics->currentFaction=0;
    c.scenarioMonths=0;c.elapsedYears=-2050;c.scenarioStartYears=-2050;c.monthlyServices=true;
    c.terrain=std::vector<uint32_t>(51984);c.terrainOwners=std::vector<uint16_t>(51984);c.activeSide=1;c.cropBase=229;
    OriginalBuildingFootprint b;b.slot=7;b.type=72;b.size=2;b.wellImageInputs.emplace();b.wellImageInputs->byte6f=2;
    OriginalBuildingUpdateInputs i;i.identity=7;i.alive=1;i.word92=123;i.modelUpgrade=2;
    auto crop=field();crop.inputs.modelUpgrade=0;crop.inputs.word92=45;
    crop.building.slot=8;crop.inputs.identity=8;originalBuildingSetCropFlags(crop.inputs,33);
    c.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,b},{8,crop.building}};
    c.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,i},{8,crop.inputs}};
    c.notificationEffects={1234};c.buildingRedraws={6};return c;
}
// The existing C1 field visitor covers all city-owned tail/trade/forecast data.
// Schedule, Labor, per-building expiry/flags and output buffers have separate
// owners, so include those explicitly rather than claiming a new calendar codec.
std::string tailSnapshot(OriginalBuildingUpdateContext c){
    auto city=captureNativeCityContext(c);native_city_context_detail::Writer w;native_city_context_detail::fields(w,city);
    w.value(c.phase);w.value(c.cycle);w.value(c.monthPart);w.value(c.month);
    w.out<<c.labor.has_value()<<' ';if(c.labor){w.value(c.labor->health);w.value(c.labor->difficulty);}
    if(c.buildingInputs)for(auto& e:*c.buildingInputs){w.value(e.first);w.value(e.second.alive);w.value(e.second.word92);w.value(e.second.modelUpgrade);w.value(e.second.industry);}
    if(c.buildings)for(auto& e:*c.buildings){w.value(e.first);w.out<<e.second.wellImageInputs.has_value()<<' ';if(e.second.wellImageInputs)w.value(e.second.wellImageInputs->byte6f);}
    w.value(c.notificationEffects);for(auto value:c.buildingRedraws)w.value(value);return w.out.str();
}
std::string messageSnapshot(OriginalBuildingScenarioMessages m){
    native_city_context_detail::Writer w;w.value(m.records);w.value(m.count);w.value(m.notificationPending);
    for(auto& n:m.notices){w.value(n.id);w.value(n.slot);w.value(n.faction);w.value(n.resource);w.value(n.amount);w.value(n.title);w.value(n.dialogFlags);}return w.out.str();
}
void refusedTail(OriginalBuildingUpdateContext c,OriginalBuildingUpdateBlocker expected,const char* reason){
    const auto before=tailSnapshot(c);need(originalBuildingCycleTailStep(c)==expected,reason);
    need(tailSnapshot(c)==before,"failed tail preserves all owned state, schedule, Labor, expiry and output buffers");
    need(originalBuildingCycleTailStep(c)==expected&&tailSnapshot(c)==before,"retry of refused tail has no cumulative health/date/expiry effects");
}
void cycleTailTransactions(){
    {std::vector<uint8_t> data(3355);const auto word=[&](unsigned v){data.push_back(uint8_t(v));data.push_back(uint8_t(v>>8));};
        const auto dword=[&](uint32_t v){for(unsigned n=0;n<4;++n)data.push_back(uint8_t(v>>(8*n)));};
        const auto goal=[&](const char* name,unsigned selector,unsigned target,unsigned current){
            const std::string s(name);word(0xffff);word(0);word(unsigned(s.size()));data.insert(data.end(),s.begin(),s.end());
            word(1);dword(0);word(1);dword(selector);dword(target);dword(current);};
        word(1);dword(2);goal("cHousingGoal",7,600,617);goal("cYearlyProductionGoal",25,1200,800);
        for(unsigned n=1;n<10;++n){word(1);dword(0);}
        const auto parsed=originalSavedActiveGoals(data);
        need(parsed&&parsed->size()==2&&parsed->at(0).selector==7&&parsed->at(0).target==600&&parsed->at(0).current==617&&
             parsed->at(1).kind==OriginalScenarioGoal::Kind::YearlyProduction&&parsed->at(1).selector==25&&parsed->at(1).current==800,
             "active scenario goals restore their saved selectors and progress");
        data.resize(3361);need(!originalSavedActiveGoals(data),"truncated active goal list is withheld");}
    {std::vector<uint8_t> data(3355);const auto word=[&](unsigned v){data.push_back(uint8_t(v));data.push_back(uint8_t(v>>8));};
        const auto dword=[&](uint32_t v){for(unsigned n=0;n<4;++n)data.push_back(uint8_t(v>>(8*n)));};
        const auto goal=[&](const char* name,unsigned selector,unsigned target,unsigned current){
            const std::string s(name);word(0xffff);word(0);word(unsigned(s.size()));data.insert(data.end(),s.begin(),s.end());
            word(1);dword(0);word(1);dword(selector);dword(target);dword(current);};
        word(1);dword(1);goal("cHousingGoal",7,600,617);word(1);dword(1);goal("cYearlyProductionGoal",25,1200,800);
        for(unsigned n=2;n<10;++n){word(1);dword(0);}
        const auto outgoing=originalSavedActiveGoals(data),live=originalSavedActiveGoals(data,1);
        need(outgoing&&outgoing->size()==1&&outgoing->at(0).kind==OriginalScenarioGoal::Kind::Housing&&live&&live->size()==1&&
             live->at(0).kind==OriginalScenarioGoal::Kind::YearlyProduction&&live->at(0).selector==25&&live->at(0).target==1200,
             "saved mission index selects its own 55F120 goal member");
        need(!originalSavedActiveGoals(data,2)&&!originalSavedActiveGoals(data,10),"empty or out-of-range saved goal member is withheld");
        std::vector<uint8_t> scenario(1479,0);scenario[0]=6;scenario[1031]=2;
        need(originalSavedMissionIndex(scenario,28)==1u,"saved Scenario6 mission byte selects zero-based goal member");
        scenario[1031]=0;need(!originalSavedMissionIndex(scenario,28),"mission byte 0 is withheld");
        scenario[1031]=11;need(!originalSavedMissionIndex(scenario,28),"mission byte above ten is withheld");
        scenario[1031]=2;scenario[0]=5;need(!originalSavedMissionIndex(scenario,28),"non-Scenario6 record is withheld");}
    {auto ripe=field(194,9625,0x8040);ripe.inputs.primaryFigure=2;
        auto other=field(196,4321,0x8000);other.building.slot=8;other.inputs.identity=8;
        auto c=context(OriginalBuildingUpdateScope::AdmittedTicks);
        c.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,ripe.building},{8,other.building}};
        c.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,ripe.inputs},{8,other.inputs}};
        c.figures.emplace(3);c.figures->at(2).counter=22;
        need(originalBuildingResetHarvestedCrops(c,8)==OriginalBuildingUpdateBlocker::None,"harvest month reset succeeds");
        need(originalBuildingCropProgress(c.buildingInputs->at(7))==0&&originalBuildingCropFlags(c.buildingInputs->at(7))==0&&
             !c.buildingInputs->at(7).primaryFigure&&c.figures->at(2).counter==0,"4C1720 clears progress, flags and linked counter");
        need(originalBuildingCropProgress(c.buildingInputs->at(8))==4321&&originalBuildingCropFlags(c.buildingInputs->at(8))==0x8000,
             "other harvest months retain crop state");}
    {auto c=tailFixture();c.month=2;c.monthPart=1;c.monthlyRolloverHypotheses=true;
        c.figureServices.emplace();c.figureServices->randomHistory.emplace();c.figureServices->randomFirst=123;c.figureServices->randomSecond=456;
        auto expected=*c.figureServices;originalFigureRandomNext(expected);
        need(originalBuildingSeasonalHealthCheck(c)==OriginalBuildingUpdateBlocker::None&&
             c.figureServices->randomFirst==expected.randomFirst&&c.figureServices->randomSecond==expected.randomSecond&&
             c.figureServices->randomHistory->cursor==1,"seasonal health consumes the original saved RNG draw");
        c.month=8;c.monthPart=1;c.monthlyRolloverHypotheses=false;const auto first=c.figureServices->randomFirst;
        need(originalBuildingSeasonalHealthCheck(c)==OriginalBuildingUpdateBlocker::MonthlyCity&&c.figureServices->randomFirst==first,
             "unbound outbreak refuses before consuming RNG in strict mode");
        c.month=3;need(originalBuildingSeasonalHealthCheck(c)==OriginalBuildingUpdateBlocker::None&&c.figureServices->randomFirst==first,
             "other months do not draw");}
    {auto c=tailFixture();c.month=2;c.monthPart=1;c.monthlyRolloverHypotheses=true;
        c.figureServices.emplace();c.figureServices->randomHistory.emplace();
        c.populationTotal=500;
        c.labor->health=0;c.labor->difficulty=2;
        for(size_t slot=1;slot<=5;++slot){
            auto home=field();home.building.type=5;
            home.inputs.alive=1;home.inputs.house.emplace();home.inputs.houseInUse=1;home.inputs.residents=100;
            c.buildings->emplace(slot,home.building);c.buildingInputs->emplace(slot,home.inputs);
        }
        need(originalBuildingSeasonalHealthCheck(c)==OriginalBuildingUpdateBlocker::None&&
            c.buildingInputs->at(1).residents==50&&c.buildingInputs->at(1).house->at(55)==2&&
            c.buildingInputs->at(2).residents==100&&*c.populationTotal==450&&c.notificationEffects.back()==0xdc,
            "positive seasonal outbreak applies bounded household losses and a notice");
        auto& infected=c.buildingInputs->at(1);
        for(unsigned n=0;n<15;++n)
            need(originalBuildingLaborCountdown(c)==OriginalBuildingUpdateBlocker::None,"infected household countdown advances");
        need(infected.house->at(55)==2&&infected.laborCountdown==1&&
            originalBuildingLaborCountdown(c)==OriginalBuildingUpdateBlocker::None&&
            !infected.house->at(55)&&!infected.laborCountdown&&infected.residents==50,
            "household recovers when its infection countdown ends");
    }
    need(originalBuildingUnemploymentSentiment(4,0,false)==1&&originalBuildingUnemploymentSentiment(5,0,false)==0&&
         originalBuildingUnemploymentSentiment(11,349,false)==0&&originalBuildingUnemploymentSentiment(11,350,false)==-1&&
         originalBuildingUnemploymentSentiment(18,0,true)==-2&&originalBuildingUnemploymentSentiment(26,350,false)==-3,
         "591130 unemployment bands and historical population gate");
    need(originalBuildingWageSentiment(0,349,false)==0&&originalBuildingWageSentiment(0,350,false)==-10&&
         originalBuildingWageSentiment(1,0,true)==-5&&originalBuildingWageSentiment(4,0,false)==2&&
         originalBuildingWageSentiment(5,0,false)==4&&!originalBuildingWageSentiment(6,0,false),
         "5911D0 static wage contributions and population gate");
    for(uint32_t part=0;part<=15;++part){auto c=tailFixture();c.monthPart=part;
        //The tail increments the part before its services, so the part read
        //here is one behind the service that runs. Part 7 only acts when a
        //trade partner qualifies. Part 8 calls the unported rating every time.
        //Parts 5, 6 and 11 have no corresponding service here. Part 12
        //(4A90A0, entered from 11) records a request only for a partner at war
        //that has an ally. This fixture has none of those, so they pass
        //through; part 8 and the month rollover do not.
        const bool missing=part==7||part==15;
        if(missing){refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"unknown postincrement monthly service remains refused");continue;}
        need(originalBuildingCycleTailStep(c)==OriginalBuildingUpdateBlocker::None,"already supported ordinary parts remain successful");
        need(c.monthPart==part+1&&c.cycle==5&&c.phase==0&&c.cycleTail->calls==1&&c.cycleTail->smoothedHealth==60&&c.labor->health==60,"successful tail commits one health/date/call update");
        need(c.buildingInputs->at(7).word92==0&&c.buildingInputs->at(7).modelUpgrade==1&&c.buildings->at(7).wellImageInputs->byte6f==1&&originalBuildingCropFlags(c.buildingInputs->at(8))==32,"successful expiry/image and crop decay still use the existing rules");
        need(c.cycleTail->foodForecast==std::array<int32_t,2>{3604,901},"successful tail preserves independent production forecast");
    }
    {auto c=tailFixture();OriginalBuildingFootprint station;station.slot=9;station.type=58;
        OriginalBuildingUpdateInputs input;input.identity=9;input.alive=1;input.workers=9;
        c.buildings->emplace(9,station);c.buildingInputs->emplace(9,input);c.buildingLinks.emplace();
        OriginalFigureBuildingLink link;link.type=58;link.traderFaction=13;link.storagePolicy=1;c.buildingLinks->emplace(9,link);
        c.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(2);c.goodsRecords->at(1).alive=1;c.goodsRecords->at(1).owner=9;
        c.goods->policies.resize(2);auto& policy=c.goods->policies[1];policy.trade[3]=5;policy.limit[3]=100;
        auto& partner=c.trade->partners[13];partner.quota[3]=12;
        need(originalBuildingFoodForecastStep(c)==OriginalBuildingUpdateBlocker::None&&c.cycleTail->foodForecast==std::array<int32_t,2>{4004,1001},
             "food import forecast adds the smaller of monthly partner quota and policy limit");
        OriginalBuildingFoodForecast rows;
        const auto first=c.cycleTail->foodForecast;
        need(originalBuildingCalculateFoodForecast(c,rows)==OriginalBuildingUpdateBlocker::None&&
            rows.totals==first&&rows.monthlyImports[3]==100&&rows.monthlyImports[2]==0&&
            rows.monthlyProduction[4]+rows.monthlyProduction[2]+rows.monthlyProduction[7]+
            rows.monthlyProduction[5]+rows.monthlyProduction[6]+rows.monthlyProduction[3]+rows.monthlyProduction[1]==901,
            "food supply rows separate production from trade and agree with the single-crop forecast");
        policy.limit[3]=400;partner.quotaBonus[3]=1;
        need(originalBuildingFoodForecastStep(c)==OriginalBuildingUpdateBlocker::None&&c.cycleTail->foodForecast==std::array<int32_t,2>{4404,1101},
             "food import forecast uses the doubled twelve-lot bonus");
        need(originalBuildingCalculateFoodForecast(c,rows)==OriginalBuildingUpdateBlocker::None&&
             rows.totals==c.cycleTail->foodForecast&&rows.monthlyImports[3]==200,
             "food supply rows refresh import quota without accumulating the prior reading");
        partner.quota[3]=0;
        need(originalBuildingFoodForecastStep(c)==OriginalBuildingUpdateBlocker::None&&c.cycleTail->foodForecast==std::array<int32_t,2>{3604,901},
             "zero partner quota contributes zero even with a bonus");
        c.trade.reset();need(originalBuildingFoodForecastStep(c)==OriginalBuildingUpdateBlocker::MonthlyCity,
             "active import requires a bound partner quota rather than inventing it");}
    {auto six=tailFixture();six.monthPart=5;six.cycle=15;
        need(originalBuildingCycleTailStep(six)==OriginalBuildingUpdateBlocker::None&&six.monthPart==6,"part 6 has no modulo-16 rating call");
     auto eight=tailFixture();eight.monthPart=7;eight.cycle=4;
        refusedTail(eight,OriginalBuildingUpdateBlocker::MonthlyCity,"part 8 calls the unported rating independently of cycle");}
    for(uint32_t month:{0u,1u,11u}){auto c=tailFixture();c.month=month;c.monthPart=15;c.cycle=UINT32_MAX;
        refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"unimplemented month/year crossing rejects without changing saved dates");}
    auto c=tailFixture();c.cycle=UINT32_MAX;
    need(originalBuildingCycleTailStep(c)==OriginalBuildingUpdateBlocker::None&&c.cycle==0,"existing unsigned cycle wrap is preserved only on successful tail");
    c=tailFixture();c.goods.reset();refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"missing forecast input rolls back prior health and expiry");
    c=tailFixture();c.buildingInputs->at(7).modelUpgrade.reset();refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"missing expiry state rolls back earlier date effects");
    c=tailFixture();c.monthPart=2;c.cycleTail->currentHealthRating=151;refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"missing previous rating rolls back forecast and health effects");
    c=tailFixture();c.monthPart=3;c.monthlyServices.reset();refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"missing fortification service rolls back health/date/expiry");
    {
        auto war=tailFixture();war.monthPart=11;war.treasury=-1;auto& enemy=war.trade->partners[2];enemy.alive=1;enemy.faction=2;enemy.enabled=1;enemy.reserves[4]=0;enemy.relations[0].state=2;enemy.relations[0].value=50;
        auto& warAlly=war.trade->partners[3];warAlly.alive=1;warAlly.faction=3;warAlly.relations[2].state=2;
        refusedTail(war,OriginalBuildingUpdateBlocker::MonthlyCity,"part 12 deficit request retains the unbound request-flag refusal");
        war.treasury=0;need(originalBuildingCycleTailStep(war)==OriginalBuildingUpdateBlocker::None&&war.monthPart==12,
             "part12 allied-war request is skipped when treasury is nonnegative");
        auto other=tailFixture();other.monthPart=11;auto& friendPartner=other.trade->partners[2];friendPartner.alive=1;friendPartner.faction=2;
        friendPartner.enabled=1;friendPartner.relations[0].state=1;
        refusedTail(other,OriginalBuildingUpdateBlocker::MonthlyCity,"strict part12 retains refusal for unbound strength and rating predicates");
        other.partnerEventHypotheses=true;
        need(originalBuildingCycleTailStep(other)==OriginalBuildingUpdateBlocker::None&&other.monthPart==12,
             "part12 normal-play hypothesis admits an empty request candidate set");
    }
    {auto part7=tailFixture();part7.monthPart=6;auto& partner7=part7.trade->partners[2];partner7.alive=1;partner7.faction=2;
        partner7.reserves[4]=1;partner7.enabled=0;
        need(originalBuildingCycleTailStep(part7)==OriginalBuildingUpdateBlocker::None,"part7 ignores a disabled partner despite its nonzero unrelated reserve");
        part7=tailFixture();part7.monthPart=6;auto& enabledPartner=part7.trade->partners[2];enabledPartner.alive=1;enabledPartner.faction=2;
        enabledPartner.reserves[4]=0;enabledPartner.enabled=1;
        refusedTail(part7,OriginalBuildingUpdateBlocker::MonthlyCity,"part7 admits the enabled partner gate even with zero unrelated reserve");
        part7.partnerEventHypotheses=true;part7.scenarioPartnerConflict=0;part7.figureServices.emplace();part7.figureServices->randomHistory.emplace();
        need(originalBuildingCycleTailStep(part7)==OriginalBuildingUpdateBlocker::None&&part7.monthPart==7&&
             part7.figureServices->randomHistory->cursor==1,"part7 hypothetical empty first event preserves its partner selection random draw");
        auto conflict=tailFixture();conflict.monthPart=6;auto& opposing=conflict.trade->partners[2];opposing.alive=1;opposing.faction=2;opposing.enabled=1;
        opposing.relations[0].state=1;opposing.relations[0].value=30;opposing.relations[0].tribute=40;
        conflict.partnerEventHypotheses=true;conflict.scenarioPartnerConflict=1;conflict.figureServices.emplace();conflict.figureServices->randomHistory.emplace();
        need(originalBuildingCycleTailStep(conflict)==OriginalBuildingUpdateBlocker::None&&conflict.figureServices->randomHistory->cursor==3,
             "part7 hypothetical empty conflict preserves all three random draws when the saved relation qualifies");}
    c=tailFixture();c.cycleTail->alternateMode=true;refusedTail(c,OriginalBuildingUpdateBlocker::MonthlyCity,"alternate calendar mode is not silently admitted");
    c=tailFixture();c.monthPart=1;c.scenarioMonths=-1;auto& partner=c.trade->partners[0];partner.alive=1;partner.enabled=1;partner.relationTimers.resize(22);partner.relationTimers[0][0][0]=2;
    refusedTail(c,OriginalBuildingUpdateBlocker::InvalidState,"late invalid scenario age rolls back earlier partner timer decrement");
    c=tailFixture();c.buildings->erase(7);const auto beforeException=tailSnapshot(c);bool threw=false;
    try{(void)originalBuildingCycleTailStep(c);}catch(const std::out_of_range&){threw=true;}
    need(threw&&tailSnapshot(c)==beforeException,"mid-tail exception preserves caller state and retains the original error");
    // One known positive annual message can be computed before a later missing
    // timer service refuses. Both the context AND external records must roll back.
    auto annual=tailFixture();annual.month=1;annual.monthPart=1;auto& own=annual.trade->partners[0];own.alive=1;own.faction=0;own.blocked=1;
    auto& ally=annual.trade->partners[1];ally.alive=1;ally.faction=1;ally.kind=2;ally.enabled=1;ally.relations[0].state=2;ally.relations[0].war=1;own.relations[1].state=2;
    std::array<OriginalBuildingAnnualOffer,22> offers{};offers[1]={100,29};OriginalBuildingScenarioMessages messages;messages.records[0][113]=0xa5;
    const auto prior=tailSnapshot(annual),priorMessages=messageSnapshot(messages);
    for(unsigned retry=0;retry<2;++retry){need(originalBuildingCycleTailWithAnnualStep(annual,offers,&messages,uint8_t(2))==OriginalBuildingUpdateBlocker::MonthlyCity,"annual message followed by missing timers refuses");
        need(tailSnapshot(annual)==prior&&messageSnapshot(messages)==priorMessages,"late annual failure publishes neither notice nor health/date/diplomacy prefix");}
    auto complete=annual;complete.trade->partners[1].relationTimers.resize(22);
    auto noMode=complete;need(originalBuildingCycleTailWithAnnualStep(noMode,offers,&messages)==OriginalBuildingUpdateBlocker::MonthlyCity&&tailSnapshot(noMode)==tailSnapshot(complete)&&messageSnapshot(messages)==priorMessages,"unknown annual response mode remains atomic refusal");
    auto restored=complete;auto replayMessages=messages;
    need(originalBuildingCycleTailWithAnnualStep(complete,offers,&messages,uint8_t(2))==OriginalBuildingUpdateBlocker::None&&messages.count==1&&messages.notices.size()==1&&messages.notificationPending&&complete.cycle==5&&complete.monthPart==2,"supported annual message and date commit together");
    need(messages.records[0][113]==0xa5&&messages.notices[0].resource==29&&messages.notices[0].amount==100,"successful annual record preserves padding and original demand units");
    need(originalBuildingCycleTailWithAnnualStep(restored,offers,&replayMessages,uint8_t(2))==OriginalBuildingUpdateBlocker::None&&tailSnapshot(restored)==tailSnapshot(complete)&&messageSnapshot(replayMessages)==messageSnapshot(messages),"same restored annual input produces identical next state and one notice");
    need(originalBuildingCycleTailWithAnnualStep(complete,offers,&messages,uint8_t(2))==OriginalBuildingUpdateBlocker::None&&messages.count==1&&messages.notices.size()==1,"next ordinary part does not repeat the committed annual demand");
    auto full=annual;full.trade->partners[1].relationTimers.resize(22);OriginalBuildingScenarioMessages capacity;capacity.count=140;
    need(originalBuildingCycleTailWithAnnualStep(full,offers,&capacity,uint8_t(2))==OriginalBuildingUpdateBlocker::None&&capacity.count==140&&capacity.notices.empty(),"existing full-message-pool success semantics remain unchanged");
    // C1 retains its own fields only; the fixture's other owners are copied.
    // No new clock/annual-message schema, source, trigger or scheduler is added.
    auto original=tailFixture();auto checkpoint=captureNativeCityContext(original);std::string error;
    const auto bytes=encodeNativeCityContext(checkpoint,error);need(bool(bytes),"existing C1 owned-state checkpoint encodes");
    const auto decoded=decodeNativeCityContext(*bytes,error);need(bool(decoded),"existing C1 checkpoint decodes");
    auto reloaded=original;reloaded.cycleTail->smoothedHealth=0;applyNativeCityContext(*decoded,reloaded);
    need(tailSnapshot(reloaded)==tailSnapshot(original),"restoring C1 state leaves schedule and Labor with their existing owners");
    need(originalBuildingCycleTailStep(original)==OriginalBuildingUpdateBlocker::None&&originalBuildingCycleTailStep(reloaded)==OriginalBuildingUpdateBlocker::None&&tailSnapshot(original)==tailSnapshot(reloaded),"restored C1 fields yield identical supported next-tail state");
    auto blocked=tailFixture();blocked.monthPart=15;const auto blockedBytes=encodeNativeCityContext(captureNativeCityContext(blocked),error);
    need(originalBuildingCycleTailStep(blocked)==OriginalBuildingUpdateBlocker::MonthlyCity,"blocked tail still refuses");
    const auto afterBlocked=encodeNativeCityContext(captureNativeCityContext(blocked),error);
    if(!afterBlocked||*afterBlocked!=*blockedBytes)throw std::runtime_error(std::string("failed tail C1 changed: ")+error);
    need(!decodeNativeCityContext(bytes->substr(0,bytes->size()/2),error),"truncated existing C1 data stays refused; no implicit repair");
}
__attribute__((noinline)) void singleCropCarrierTest(const OriginalBuildingUpdateContext& cropContext,const OriginalBuildingUpdateState& hold){
    auto singleContextHeap=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& singleContext=*singleContextHeap;
    auto singleHeap=std::make_unique<OriginalBuildingUpdateState>(hold);auto& single=*singleHeap;
    single.inputs.cropWorkers=std::array<int32_t,2>{4,2};single.inputs.stock=100;single.inputs.primaryFigure=0;
    singleContext.industryCarts=true;singleContext.freeFigureSlots={19};singleContext.figures->at(19).alive=0;
    need(originalBuildingCropDispatch(single,singleContext,100)==OriginalBuildingUpdateBlocker::None&&
         single.inputs.stock==0&&single.inputs.primaryFigure==19&&singleContext.figures->at(19).type==19&&
         singleContext.figures->at(19).subtype==19&&singleContext.figures->at(19).amount==100&&
         singleContext.figures->at(19).owner==7,"single crop hold dispatches 100 stored units");
    single.inputs.stock=100;
    need(originalBuildingCropDispatch(single,singleContext,100)==OriginalBuildingUpdateBlocker::None&&single.inputs.stock==100,
         "single crop hold retains less than 400 while its carrier is live");
    auto silkContext=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto shed=hold;
    shed.building.type=239;shed.inputs.cropWorkers=std::array<int32_t,2>{3,3};shed.inputs.stock=100;shed.inputs.primaryFigure=0;
    silkContext->industryCarts=true;silkContext->freeFigureSlots={19};silkContext->figures->at(19).alive=0;
    need(originalBuildingCropDispatch(shed,*silkContext,100)==OriginalBuildingUpdateBlocker::None&&
         shed.inputs.stock==0&&silkContext->figures->at(19).subtype==12&&silkContext->figures->at(19).amount==100,
         "silkworm shed dispatches stored raw silk as resource 12");
}
void authored(){
    {OriginalFigureGoodsServices goods;goods.policies.resize(1);auto& p=goods.policies[0];
        std::vector<OriginalStorageCompartment> bays{{20,100,400},{0,0,400}};p.trade[20]=5;p.limit[20]=400;goods.trade5[20]=100;
        {std::vector<OriginalBuildingGoodsRecord> records(1);records[0].alive=1;
        need(originalPlayerWarehouseSetPolicy(goods,records,0,25,2,400)&&p.accept[25]==2&&records[0].mode[25]==2&&p.limit[25]==400,
            "warehouse get policy updates the Goods1 and registry mirrors");
        need(!originalPlayerWarehouseSetPolicy(goods,records,0,19,2,1300)&&!originalPlayerWarehouseSetPolicy(goods,records,0,24,2,400),
            "warehouse policy rejects unsupported goods and invalid arrow increments");}
        need(originalPlayerStationLimitValid(0)&&originalPlayerStationLimitValid(100)&&originalPlayerStationLimitValid(1200)&&
             originalPlayerStationLimitValid(1600)&&originalPlayerStationLimitValid(6000)&&!originalPlayerStationLimitValid(1300)&&
             !originalPlayerStationLimitValid(6100),"station limits follow the original two arrow step sizes and capacity");
        need(originalPlayerStationSetTrade(goods,0,bays,20,5,100)&&p.limit[20]==100&&goods.trade5[20]==100&&bays[0].amount==100,
             "changing the import limit preserves stock and its active aggregate");
        need(originalPlayerStationSetTrade(goods,0,bays,20,6,100)&&p.trade[20]==6&&p.limit[20]==100&&
             goods.trade5[20]==0&&bays[0].amount==100,"pausing import debits its aggregate but preserves physical stock");
        need(originalPlayerStationSetTrade(goods,0,bays,20,5,100)&&p.trade[20]==5&&bays[0].amount==100,
             "resuming import preserves the existing stock and selected limit");
        need(!originalPlayerStationSetTrade(goods,0,bays,20,7,100)&&p.trade[20]==5&&bays[0].amount==100,
             "switching direction with stock is refused atomically");
        bays[0]={0,0,400};p.trade[25]=7;goods.trade7[25]=0;
        need(originalPlayerStationSetTrade(goods,0,bays,25,8,100)&&p.trade[25]==8&&p.limit[25]==100&&
             originalPlayerStationSetTrade(goods,0,bays,25,7,100)&&p.trade[25]==7,
             "export mode toggles between selling and paused");
        need(!originalPlayerStationSetTrade(goods,0,bays,25,7,1300)&&p.limit[25]==100,
             "invalid station limit leaves the existing policy intact");}
    {auto heap=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*heap;
        c.trade.emplace();c.statistics.emplace();c.statistics->currentFaction=0;c.stationNetworkMode=0;
        auto& p=c.trade->partners[13];p.alive=1;p.kind=2;p.faction=13;p.enabled=1;p.relationship=0;p.sells[0]=20;
        need(originalPlayerLandTradePartnerListed(c,13)&&!originalPlayerLandTradePartnerHasQuota(c,13),
             "trade partner without a positive offer quota is listed but disabled");
        p.quota[20]=12;need(originalPlayerLandTradePartnerHasQuota(c,13),"positive stone quota enables land trade station");
        p.relations[0].state=1;p.relations[0].previousState=0;c.trade->partners[0].relations[13].previousState=1;
        need(originalPlayerLandTradePartnerHasQuota(c,13),"trade gate uses the partner-to-player projected previous state");
        p.relationship=1;need(!originalPlayerLandTradePartnerListed(c,13),"closed partner relation excludes the station entry");
        p.relationship=0;p.sea=1;need(!originalPlayerLandTradePartnerListed(c,13),"sea route is excluded from the land station menu");
        p.sea=0;p.blocked=4;need(!originalPlayerLandTradePartnerListed(c,13),"blocked trade partner is excluded");
        p.blocked=0;p.kind=5;need(!originalPlayerLandTradePartnerListed(c,13),"non-city partner is excluded");
        p.kind=0;need(originalPlayerLandTradePartnerHasQuota(c,13),"a non-player kind-zero partner follows the original self check");
        c.stationNetworkMode=1;need(!originalPlayerLandTradePartnerHasQuota(c,13),"unbound network-mode quota gate refuses");}
    {auto state=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*state;
        c.empireProduction=std::array<bool,36>{};c.trade.emplace();c.stationNetworkMode=0;
        need(originalPlayerAcademyInput(c)==10,"academy selects timber when no paper is produced or advertised");
        c.statistics.emplace();c.statistics->currentFaction=2;c.stationNetworkMode=0;
        auto& own=c.trade->partners[2];own.kind=0;own.faction=2;own.access.production[0]=27;
        c.empireProduction->at(27)=true;own.access.placeVisible=1;c.academyPaperEnabled=0;
        need(originalPlayerAcademyInput(c)==10,"own paper production obeys the scenario paper flag");
        c.academyPaperEnabled=1;
        need(originalPlayerAcademyInput(c)==27,"visible local paper production with scenario permission selects paper");
        own.access.placeVisible=0;auto& foreign=c.trade->partners[3];foreign.kind=2;foreign.faction=3;foreign.enabled=1;
        foreign.sells[0]=27;foreign.access.placeVisible=1;c.academyPaperEnabled=0;
        need(originalPlayerAcademyInput(c)==27,"visible enabled external paper seller selects paper independently of the local flag");
        foreign.blocked=4;need(originalPlayerAcademyInput(c)==10,"blocked external seller does not supply paper");
        foreign.blocked=0;foreign.access.placeVisible=0;need(originalPlayerAcademyInput(c)==10,"hidden seller is excluded");
        foreign.access.placeVisible.reset();need(!originalPlayerAcademyInput(c),"unknown seller visibility is not guessed");
        foreign.access.placeVisible=1;c.stationNetworkMode=1;need(!originalPlayerAcademyInput(c),"unbound network-mode paper query is refused");}

    { // Saved trade fields use independent Grid15 and child5 wire requests.
        using namespace emperor::file_io::research;std::vector<uint8_t> bytes;
        const auto word=[&](uint16_t v){bytes.push_back(uint8_t(v));bytes.push_back(uint8_t(v>>8));};
        const auto dword=[&](uint32_t v){for(unsigned k=0;k<4;++k)bytes.push_back(uint8_t(v>>(8*k)));};
        word(1);dword(0);word(3);dword(1);word(2);
        for(const auto& f:empire2_fields){const auto at=bytes.size();bytes.resize(at+f.bytes);
            if(f.receiver_offset==4||f.receiver_offset==5)bytes[at]=1;
            if(f.receiver_offset==28)bytes[at]=3;}
        for(unsigned grid=0;grid<22;++grid){word(15);
            for(const auto& f:empire_grid15_pre){const auto at=bytes.size();bytes.resize(at+f.bytes);
                if(grid==2&&f.receiver_offset==80)bytes[at+28]=1;
                if(grid==2&&f.receiver_offset==116)bytes[at+8]=1;
                if(grid==3&&f.receiver_offset==40)bytes[at]=3;
                if(grid==3&&f.receiver_offset==1118)bytes[at]=10;
                if(grid==3&&f.receiver_offset==1122)bytes[at]=5;
                if(grid==3&&f.receiver_offset==1088)bytes[at+28]=17;
                if(grid==2&&f.receiver_offset==1052)bytes[at+7]=9;
                if(grid==2&&f.receiver_offset==1126){bytes[at+14]=0xfe;bytes[at+15]=0xff;}}
            for(unsigned child=0;child<22;++child){word(5);
                for(const auto& f:empire_grid_child5_fields){const auto at=bytes.size();bytes.resize(at+f.bytes);
                    if(grid==2&&child==1&&f.receiver_offset==4){bytes[at+32]=0x57;bytes[at+83]=0x89;}
                    if(grid==2&&child==1&&f.receiver_offset==124){bytes[at+14]=0x34;bytes[at+15]=0x12;}
                    if(grid==2&&child==1&&f.receiver_offset==196){bytes[at+14]=0xfd;bytes[at+15]=0xff;}}}
            for(const auto& f:empire_grid15_post)bytes.resize(bytes.size()+f.bytes);}
        dword(0);auto heap_c=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& c=*heap_c;c.statistics.emplace();c.statistics->currentFaction=0;
        const auto states=originalBuildingSavedEmpireStates(bytes,0,&c);
        need(states&&c.trade&&c.trade->partners[2].quotaUsed[7]==9&&c.trade->partners[2].basePrice[7]==-2&&
             c.trade->partners[2].relations[1].price[7]==0x1234&&c.trade->partners[2].relations[1].previousPrice[7]==-3,
             "Empire Grid15 and child5 retain used quota and signed resource prices");
        need(c.trade->partners[2].relations[1].pendingRequests&&
             c.trade->partners[2].relations[1].pendingRequests->at(32)==0x57&&
             c.trade->partners[2].relations[1].pendingRequests->at(83)==0x89,
             "child5 preserves all three diplomatic request records");
        auto& target=c.trade->partners[2];auto& source=c.trade->partners[3];
        need(target.access.buy[28]&&target.access.sell[8]&&target.access.sourceGrid==3&&source.access.production[28]==17&&source.access.placeVisible==1,
             "Grid15 preserves both permission tables and resolves the place to its resource grid");
        target.faction=1;target.enabled=1;source.buys[0]=28;source.sells[0]=14;
        target.access.sell[35]=9;target.access.buy[0]=7;
        originalBuildingRefreshCityAccess(*c.trade,2,0);
        need(target.access.buy[28]&&!target.access.buy[14]&&target.access.sell[14]&&!target.access.sell[8]&&
             target.access.sell[35]==9&&target.access.buy[0]==7,"foreign city refresh uses mapped buys and sells within 1..28");
        target.relations[0].previousState=1;originalBuildingRefreshCityAccess(*c.trade,2,0);
        need(!target.access.buy[28]&&!target.access.sell[14],"unavailable diplomacy clears foreign resource access");
        target.faction=0;originalBuildingRefreshCityAccess(*c.trade,2,0);
        need(target.access.buy[17]&&target.access.sell[17]&&!target.access.sell[14],"own city refresh uses mapped production for both tables");
        need(originalBuildingSavedEmpireStates(bytes,0,&c,true).has_value()&&
             c.trade->partners[3].access.buy[10]&&c.trade->partners[3].access.sell[5]&&
             !c.trade->partners[3].enabled&&c.trade->partners[2].access.buy[28],
             "SAV post-load initializes visible places even for disabled partners and preserves other grids");
    }
    {
        auto annualHeap=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& annual=*annualHeap;
        annual.trade.emplace();annual.statistics.emplace();annual.statistics->currentFaction=3;annual.monthlyServices=true;
        auto& above=annual.trade->partners[0];above.alive=1;above.relations[3].value=60;
        auto& below=annual.trade->partners[2];below.alive=1;below.relations[3].value=45;
        auto& atTarget=annual.trade->partners[6];atTarget.alive=1;atTarget.relations[3].value=50;
        need(originalBuildingHalfYearRelations(annual)==OriginalBuildingUpdateBlocker::None&&
            above.relations[3].value==59&&below.relations[3].value==46&&atTarget.relations[3].value==50&&
            annual.trade->partners[1].relations[3].value==0&&above.relations[2].value==0,
            "semiannual relation adjustment follows occupied slots and the current faction");
        above.alive=below.alive=atTarget.alive=0;
        auto& own=annual.trade->partners[3];own.alive=1;own.faction=3;
        auto& ally=annual.trade->partners[5];ally.alive=1;ally.faction=5;ally.kind=2;ally.enabled=1;
        ally.relations[3].state=2;own.relations[5].state=2;
        need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::None&&ally.relations[3].annualFlag==1,
            "annual alliance state70 with war78 zero sets the first offer flag5D");
        need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::MonthlyCity&&ally.relations[3].annualFlag==1,
            "annual repeated positive offer refuses its scenario service without changing the flag");
        ally.blocked=4;need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::None&&ally.relations[3].annualFlag==0,
            "annual blocked partner clears offer flag before any war branch");
        ally.blocked=0;ally.relations[3].state=0;own.relations[5].state=0;ally.relations[3].annualFlag=1;
        need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::None&&ally.relations[3].annualFlag==0,
            "annual no alliance clears stale flag with complete forward and reverse relations");
        own.relations[5].state=2;need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::None&&ally.relations[3].annualFlag==1,
            "annual reverse alliance also qualifies through444160");
        annual.monthlyServices.reset();need(originalBuildingAnnualDiplomacyStep(annual)==OriginalBuildingUpdateBlocker::MonthlyCity,
            "annual service requires explicit opt in");
        annual.monthlyServices=true;annual.month=1;annual.elapsedYears= -2050;annual.scenarioStartYears= -2050;
        OriginalBuildingScenarioMessages messages;messages.records[0][113]=0xa5;messages.records[0][260]=0x6c;
        const OriginalBuildingAnnualOffer demand{100,29};
        need(originalBuildingAnnualMessage(annual,messages,demand,5,std::nullopt)==OriginalBuildingUpdateBlocker::MonthlyCity&&messages.count==0,
            "annual positive demand requires the caller response mode before allocating or publishing notification");
        need(originalBuildingAnnualMessage(annual,messages,demand,5,2)==OriginalBuildingUpdateBlocker::None&&messages.count==1&&
            messages.records[0][2]==29&&messages.records[0][3]==1&&detail::i16(messages.records[0].data()+4)==29&&
            detail::i16(messages.records[0].data()+12)==100&&detail::i16(messages.records[0].data()+28)==5&&
            detail::u32(messages.records[0].data()+40)==0x100&&messages.records[0][50]==1&&messages.notificationPending&&
            detail::i16(messages.records[0].data()+48)==14&&messages.notices.size()==1&&messages.notices[0].title==558&&
            messages.notices[0].dialogFlags==5&&annual.notificationEffects==std::vector<unsigned>{225},
            "annual demand constructs resource amount faction and pending notification with response14 and no automatic callback");
        need(messages.records[0][113]==0xa5&&messages.records[0][260]==0x6c,
            "annual message reset retains unrequested padding and untouched record extension");
        messages.count=140;need(originalBuildingAnnualMessage(annual,messages,demand,5,2)==OriginalBuildingUpdateBlocker::None&&messages.count==140,
            "annual allocator capacity140 exits without manufacturing another message");
        messages.count=1;messages.records[0][50]=0;messages.records[0][40]=0x10;
        need(originalBuildingAnnualMessage(annual,messages,demand,5,2)==OriginalBuildingUpdateBlocker::MonthlyCity&&messages.count==1,
            "annual recyclable record refuses at the unclosed age and UI predicates");
        std::vector<uint8_t> wire(2000);const size_t side=100;
        const auto word=[&](size_t at,unsigned value){wire[at]=uint8_t(value);wire[at+1]=uint8_t(value>>8);};
        word(side-28,6);word(side+1433,1);word(side+1456,3);word(side+1458,2);
        size_t at=side+1460;
        for(unsigned n=0;n<150;++n){wire.resize(at+263+4);word(at,9);at+=2;
            wire[at]=uint8_t(n);wire[at+113]=0x55;wire[at+113+8+10+56]=0x66;at+=261;}
        wire[at]=2;
        const auto parsed=originalBuildingSavedScenarioMessages(wire,side);
        need(parsed&&parsed->count==2&&parsed->records[149][0]==149&&parsed->records[0][113]==0&&
            parsed->records[0][114]==0x55&&parsed->records[0][214]==0x66,
            "scenario messages parse all150 record9 requests excluding padding and preserving faction array order");
        wire.pop_back();need(!originalBuildingSavedScenarioMessages(wire,side),"scenario messages reject truncated trailing count");
        std::vector<uint8_t> templates(2+150*263+4,0);templates[0]=2;
        for(unsigned n=0;n<150;++n)templates[2+n*263]=9;
        templates[templates.size()-4]=1;const size_t first=4;templates[first+2]=2;
        for(size_t pos:{4u,12u,20u}){templates[first+pos+2]=5;templates[first+pos+4]=templates[first+pos+5]=255;templates[first+pos+6]=templates[first+pos+7]=255;}
        OriginalFigureSavedServices rng;rng.randomFirst=123;rng.randomSecond=456;auto expectedRng=rng;
        const auto d1=originalFigureRandomNext(expectedRng),d2=originalFigureRandomNext(expectedRng);
        const auto initialized=originalInitializeCampaignEvents(templates,rng);
        need(initialized&&initialized->count==1&&detail::i16(initialized->records[0].data()+4)==5&&
            initialized->records[0][97]==4+d1%5&&initialized->records[0][98]==(d2&1)&&initialized->records[0][120]==255&&
            detail::i16(initialized->records[149].data())==149&&initialized->records[140][2]==2&&rng.randomFirst==expectedRng.randomFirst,
            "campaign events initialize ranges, random flags and all ordinals");
        const auto beforeRng=rng.randomFirst;templates[2]=8;
        need(!originalInitializeCampaignEvents(templates,rng)&&rng.randomFirst==beforeRng,"invalid event framing preserves RNG");
        templates[2]=9;templates[first+14]=templates[first+15]=255;
        need(!originalInitializeCampaignEvents(templates,rng)&&rng.randomFirst==beforeRng,"invalid event range preserves RNG");
        templates[first+14]=5;templates[first+15]=0;templates[first+2]=3;
        need(!originalInitializeCampaignEvents(templates,rng)&&rng.randomFirst==beforeRng,"unbound type-3 event preserves RNG");
        auto heap_orderedAnnual=std::make_unique<OriginalBuildingUpdateContext>(annual); auto& orderedAnnual=*heap_orderedAnnual;orderedAnnual.monthPart=1;orderedAnnual.cycle=7;orderedAnnual.populationTotal=0;orderedAnnual.labor.emplace();
        orderedAnnual.cycleTail.emplace();orderedAnnual.cycleTail->alternateMode=false;orderedAnnual.cycleTail->healthTarget=61;orderedAnnual.cycleTail->smoothedHealth=60;
        orderedAnnual.buildingInputs.emplace();orderedAnnual.buildings.emplace();orderedAnnual.trade->partners[5].relations[3].annualFlag=0;
        need(originalBuildingCycleTailWithAnnualStep(orderedAnnual)==OriginalBuildingUpdateBlocker::MonthlyCity&&
            orderedAnnual.cycleTail->smoothedHealth==60&&orderedAnnual.monthPart==1&&orderedAnnual.cycle==7&&
            orderedAnnual.trade->partners[5].relations[3].annualFlag==0,
            "annual tail with missing forecast publishes neither health nor clock prefix before diplomatic flags");
    }
    auto heap_c=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::ProductionPasses)); auto& c=*heap_c;
    {auto tree=field(28,1000,33);tree.inputs.output=12;c.month=4;
        auto grown=originalBuildingStateAfterUpdates(tree,c,1);
        need(grown.state&&originalBuildingCropProgress(grown.state->inputs)==1157,"mulberry grows 157 with a tended flag");
        c.month=8;c.monthPart=0;grown=originalBuildingStateAfterUpdates(tree,c,1);
        need(grown.state&&originalBuildingCropProgress(grown.state->inputs)==1000&&(originalBuildingCropFlags(grown.state->inputs)&0x8000),"final mulberry harvest marks readiness without growth");
        c.month=7;}
    for(uint16_t type:{uint16_t(194),uint16_t(196)})for(uint16_t flags:{uint16_t(0),uint16_t(1),uint16_t(32),uint16_t(33),uint16_t(0x4000),uint16_t(0x8021)}){
        const int delta=(flags&255)>32?(type==194?125:157):(flags&255)?(type==194?63:79):0;
        auto s=field(type,1990,flags);auto r=originalBuildingStateAfterUpdates(s,c,1);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==1990+delta,"literal per-type growth uses LOW byte32 threshold");
        need(originalBuildingCropProgress(s.inputs)==1990&&originalBuildingCropFlags(s.inputs)==flags,"input state is immutable");
        need(r.changedSelectorInputs==unsigned(delta!=0)&&r.selectorChanged==(delta!=0),"existing crop selector reports threshold image change");
    }
    for(uint16_t type:{uint16_t(194),uint16_t(196)}){
        auto s=field(type,9990,33);auto r=originalBuildingStateAfterUpdates(s,c,100);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==10000,"production clamps at10000 for repeated passes");
        c.month=10;r=originalBuildingStateAfterUpdates(field(type,0,33),c,1);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==(type==194?125:0),"millet final harvest month10 differs from hemp");c.month=7;
        auto delay=field(type,100,33);delay.inputs.industry->at(95)=2;
        auto once=originalBuildingStateAfterUpdates(delay,c,1);need(once.state&&originalBuildingCropProgress(once.state->inputs)==100&&once.state->inputs.industry->at(95)==1,"delay decrements before all growth and disabled writes");
        c.typeDisabled=true;once=originalBuildingStateAfterUpdates(delay,c,2);need(once.state&&originalBuildingCropProgress(once.state->inputs)==100,"last delay pass still skips disabled reset");
        once=originalBuildingStateAfterUpdates(delay,c,3);need(once.state&&originalBuildingCropProgress(once.state->inputs)==0,"disabled crop reset after delay expires");c.typeDisabled=false;
        c.terrainFlags=0x108;r=originalBuildingStateAfterUpdates(field(type,500,33),c,10);need(r.state&&originalBuildingCropProgress(r.state->inputs)==500,"terrain100 skips crop production");c.terrainFlags=8;
        r=originalBuildingStateAfterUpdates(field(type,32760,33),c,1);need(r.state&&originalBuildingCropProgress(r.state->inputs)==(type==194?-32651:-32619),"x86 word addition wraps BEFORE signed clamp");
        auto full=originalBuildingStateAfterUpdates(field(type,0,33),c,10),split=originalBuildingStateAfterUpdates(field(type,0,33),c,4);
        auto rest=originalBuildingStateAfterUpdates(*split.state,*split.context,6);need(full.state&&rest.state&&full.state->inputs.industry==rest.state->inputs.industry,"split horizon equals repeated production");
    }
    //4C0600/4C2220: 195..199 share the crop class. 4C2260 grows157/79 except
    //its own 0x7AE19C last month;4C18C0 maps the resource identity.
    for(uint16_t type:{uint16_t(195),uint16_t(196),uint16_t(197),uint16_t(198),uint16_t(199)}){
        c.month=7;c.monthPart=1;auto s=field(type,1990,33);auto r=originalBuildingStateAfterUpdates(s,c,1);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==2147,"shared crop class grows157 at month7");
        need(r.state->inputs.output==(type==195?7:type==196?5:type==197?6:type==198?3:1),"crop resource identity matches 4C18C0");
        const uint32_t harvest[]={6,10,9,11,8};c.month=harvest[type-195];c.monthPart=0;
        r=originalBuildingStateAfterUpdates(field(type,1990,33),c,1);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==1990&&(originalBuildingCropFlags(r.state->inputs)&0x8000),
            "each crop row marks its own harvest month without growth");
        c.monthPart=1;r=originalBuildingStateAfterUpdates(field(type,1990,33),c,1);
        need(r.state&&originalBuildingCropProgress(r.state->inputs)==1990,"growth stays zero on the harvest month after the prepass");
    }
    need(originalBuildingCropRate(195,0)==.7f&&originalBuildingCropRate(196,0)==.7f&&originalBuildingCropRate(197,0)==.45f&&
         originalBuildingCropRate(198,0)==.6f&&originalBuildingCropRate(199,0)==.7f&&originalBuildingCropRate(194,0)==.35f&&
         originalBuildingCropRate(28,0)==.85f,"0x84C564 rows bind 195..199, hemp5 and mulberry8");
    need(originalBuildingCropFestivalBoost(195,0)&&!originalBuildingCropFestivalBoost(195,1)&&
         originalBuildingCropFestivalBoost(196,2)&&originalBuildingCropFestivalBoost(196,4)&&
         originalBuildingCropFestivalBoost(199,1)&&!originalBuildingCropFestivalBoost(197,1)&&
         !originalBuildingCropFestivalBoost(198,0)&&originalBuildingCropFestivalBoost(194,3)&&
         originalBuildingCropFestivalBoost(28,0)&&!originalBuildingCropFestivalBoost(28,2),
         "48E680 deity table maps each field type independently");
    for(uint16_t flags:{uint16_t(0),uint16_t(1),uint16_t(32),uint16_t(33),uint16_t(0x7fff),uint16_t(0xffff)}){
        auto s=field(194,0,flags);originalBuildingDecayCropFlags(s.inputs);
        const unsigned low=flags&255;need(originalBuildingCropFlags(s.inputs)==((flags&0xc000)|(low?low-1:0)),"crop month-part decay preserves C000 and drops middle bits");
    }
    auto house=field();house.building.type=5;house.inputs.industry.reset();house.inputs.house.emplace();house.inputs.house->fill(3);
    auto heap_hc=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::HouseServiceDecayPasses)); auto& hc=*heap_hc;auto h=originalBuildingStateAfterUpdates(house,hc,10);
    need(h.state&&h.serviceDecayCalls==10,"house service operation horizon closes");
    for(unsigned offset=4;offset<=64;++offset){const bool dec=offset==41||offset==42||offset==43||offset==44||offset==45||offset==49||offset==50||offset==51||(offset>=13&&offset<=16);
        need(h.state->inputs.house->at(offset-4)==(dec?0:3),"house literal serializer bytes decay and saturate; adjacent fields stay intact");}
    c=context(OriginalBuildingUpdateScope::AdmittedTicks);auto s=field();c.phase=20;
    auto r=originalBuildingStateAfterUpdates(s,c,1);need(r.state&&r.productionCalls==1&&*r.context->phase==21,"phase20 production precedes next admitted figure pass");
    r=originalBuildingStateAfterUpdates(s,c,2);need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::RoadRefresh,"phase21 refuses atomically, no production prefix");
    c.phase=31;c.monthPart=0;c.month=8;r=originalBuildingStateAfterUpdates(s,c,1);need(r.state&&(originalBuildingCropFlags(r.state->inputs)&0x8000)&&r.virtual20Calls==1,"phase31 hemp harvest flag is not production growth");
    c.scope=OriginalBuildingUpdateScope::ProductionPasses;s.inputs.output=0;r=originalBuildingStateAfterUpdates(s,c,1);
    need(r.state&&(originalBuildingCropFlags(r.state->inputs)&0x8000)&&originalBuildingCropProgress(r.state->inputs)==0,"production season prepass precedes even zero-output crop gate");
    c=context(OriginalBuildingUpdateScope::AdmittedTicks);c.phase=31;auto wall=field();wall.building.type=231;wall.inputs.industry.reset();
    r=originalBuildingStateAfterUpdates(wall,c,1);need(r.state&&r.virtual20Calls==1&&r.changedSelectorInputs==0,"wall virtual20 is cited false no-op, no crop growth substituted");
    c.phase=50;c.monthPart=1;s=field(194,500,0xc021);r=originalBuildingStateAfterUpdates(s,c,1);
    need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::MonthlyCity,"ordinary month-part wrap refuses unported4AC650 city work");
    c.monthPart=15;r=originalBuildingStateAfterUpdates(s,c,1);need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::MonthlyCity,"monthly work cannot masquerade as a closed wrap");
    c=context(OriginalBuildingUpdateScope::ProductionPasses);c.typeDisabled.reset();r=originalBuildingStateAfterUpdates(s,c,1);need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::MissingContext,"missing explicit disabled input refuses");
    c=context(OriginalBuildingUpdateScope::ProductionPasses);c.isolateBuildingWrites=false;r=originalBuildingStateAfterUpdates(s,c,1);need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::ExternalWrites,"intervening city/figure mutation premise required");
    c.isolateBuildingWrites=true;r=originalBuildingStateAfterUpdates(s,c,10001);need(!r.state,"bounded operation budget");
    auto inconsistent=s;inconsistent.building.imageInputs->cropWord4=9999;r=originalBuildingStateAfterUpdates(inconsistent,c,1);
    need(!r.state&&r.blocker==OriginalBuildingUpdateBlocker::InvalidState,"contradictory raw and selector progress refuses");
    // Literal read-order offsets with deliberately contradictory decoys.
    std::vector<uint8_t> globals(1986237+128,0);const size_t terrain=128,side=200;globals[0]=19;
    auto put32=[&](size_t at,uint32_t value){for(unsigned j=0;j<4;++j)globals.at(at+j)=uint8_t(value>>(8*j));};
    put32(terrain+1299328,19);put32(terrain+1299332,1);put32(terrain+1299336,113);put32(side-176,8);
    put32(terrain+1291328,45);put32(terrain+1291332,15);put32(terrain+1291336,999);
    put32(terrain,8);globals[terrain+1985968+194]=1;
    auto gc=originalBuildingSavedUpdateContext(globals,terrain,side,field().building,OriginalBuildingUpdateScope::ProductionPasses,true);
    need(gc&&gc->phase==19&&gc->monthPart==1&&gc->cycle==113&&gc->month==8&&gc->typeDisabled==true&&gc->terrainFlags==8,"literal corrected SAV19 read-order offsets drive context");
    globals.resize(terrain+1985968+268);need(!originalBuildingSavedUpdateContext(globals,terrain,side,field().building,OriginalBuildingUpdateScope::ProductionPasses,true),"missing final disabled-table byte refuses context");
    // Explicit parser fixture: common5 fields must not use neighbouring bytes.
    OriginalBuildingProfile p;p.status=OriginalBuildingStatus::Complete;p.parsedRecords=4000;p.liveTypeCounts[194]=1;p.slotTypes[7]=194;
    auto f=field().building;f.recordOffset=0;p.footprints.push_back(f);
    std::vector<uint8_t> bytes(2+182+140);bytes[0]=1;bytes[1]=128;auto w=[&](size_t at,uint16_t v){bytes.at(at)=uint8_t(v);bytes.at(at+1)=uint8_t(v>>8);};
    w(2,5);w(18,194);bytes[4]=1;bytes[66]=253;bytes[67]=19;bytes[131]=9;bytes[132]=201;w(2+162,7);w(2+21,0x3456);
    w(184,1);w(186,1);w(188,4321);w(314,1);w(316,1);w(322,1);bytes[184+99]=17;w(184+106,0x8021);
    auto parsed=originalBuildingUpdateInputs(bytes,p);need(parsed&&parsed->size()==1&&parsed->at(7).output==19&&parsed->at(7).identity==7&&parsed->at(7).serialLowWord==0x3456,"common5 slot and serial wire fields parsed independently");
    bytes[2+49]=17;bytes[2+50]=18;bytes[2+89]=99;bytes[2+91]=19;w(2+41,123);w(2+43,124);w(2+47,125);
    parsed=originalBuildingUpdateInputs(bytes,p);need(parsed&&parsed->at(7).spawnCounter==17&&parsed->at(7).spawnAux==18&&parsed->at(7).roadFailure==19&&parsed->at(7).primaryFigure==123&&parsed->at(7).word30==124&&parsed->at(7).word34==125,"hook common5 literal bytes avoid adjacent policy and road fields");
    w(2+58,0xfffd);bytes[2+3]=4;bytes[2+51]=6;bytes[2+7]=1;bytes[2+84]=99;bytes[2+85]=0x80;bytes[2+86]=9;bytes[2+87]=11;
    parsed=originalBuildingUpdateInputs(bytes,p);need(parsed&&parsed->at(7).stock==-3&&parsed->at(7).faction==4&&parsed->at(7).direction==6&&parsed->at(7).houseInUse==1&&parsed->at(7).desirability==-128&&parsed->at(7).desirabilityBonus==11&&parsed->at(7).fireSuppressed==99,"common5 desirability and bonus use runtime +5E/+60 independently of neighboring fire suppression");
    need(originalBuildingCropProgress(parsed->at(7))==4321&&originalBuildingCropFlags(parsed->at(7))==0x8021&&parsed->at(7).industry->at(95)==17,"industrial1 byte mapping exact tail4/99/106");
    {auto ironProfile=p;ironProfile.slotTypes[7]=40;ironProfile.footprints[0].type=40;
        auto ironBytes=bytes;ironBytes[18]=40;ironBytes[19]=0;
        ironBytes[184+0x5c]=3;
        auto ironInputs=originalBuildingUpdateInputs(ironBytes,ironProfile);
        auto ironProduction=originalBuildingProductionInputs(ironBytes,ironProfile);
        need(ironInputs&&ironInputs->at(7).hookIndustry&&ironInputs->at(7).hookIndustry->at(0x5c-4)==3 &&
             ironProduction&&ironProduction->count(7),"ironworks preserves its saved industrial worker counter and stocks");}
    bytes.pop_back();need(!originalBuildingUpdateInputs(bytes,p),"late crop tail truncation refuses all update inputs");
    {auto iron=field();iron.building.type=40;iron.inputs.alive=1;iron.inputs.output=1;
        iron.inputs.operational=100;iron.inputs.workers=12;iron.inputs.enabled=1;
        auto ironContext=context(OriginalBuildingUpdateScope::ProductionPasses);
        need(originalBuildingProductionStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None,
             "ironworks virtual 208 prevents generic production writes even when staffed");
        iron.building.type=41;
        need(originalBuildingProductionStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None,
             "steel furnace uses the mine cycle instead of generic production");
        iron.building.type=51; // Sculpture Studio
        need(originalBuildingProductionStep(iron,ironContext)==OriginalBuildingUpdateBlocker::ProductionVirtuals,
             "an unbound industry still refuses generic production");
        iron.building.type=40;iron.inputs.alive=3;
        need(originalBuildingLifecycleStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None&&iron.inputs.alive==1,
             "ironworks lifecycle promotes construction using its no-op virtual A0");
        need(originalBuildingEmploymentCategory(40)==1,"ironworks uses the original industry employment row");
        need(originalBuildingEmploymentCategory(125)==4&&originalBuildingEmploymentCategory(209)==4,"tax office and administrative city use government employment row");
        auto office=iron;office.building.type=125;office.inputs.stock=0;office.inputs.primaryFigure=0;
        ironContext.walkersDisabled=false;ironContext.poolRoadSelected=std::map<size_t,bool>{{office.building.slot,true}};
        ironContext.employmentModel=OriginalBuildingEmployment{{125,8}};office.inputs.workers=8;
        need(originalBuildingHookStep(office,ironContext)==OriginalBuildingUpdateBlocker::None&&office.inputs.spawnCounter==0,"empty tax office does not dispatch");
        need(originalBuildingEmploymentCategory(233)==8&&originalBuildingEmploymentCategory(235)==8,
             "laborers' and masons' guilds share the original guild employment row");
        ironContext.poolRoadSelected=std::map<size_t,bool>{{iron.building.slot,true}};
        ironContext.employmentModel=OriginalBuildingEmployment{{40,10}};
        iron.inputs.operational=0;iron.inputs.workers=0;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None&&iron.inputs.roadFailure==2,
             "unstaffed ironworks records road failure before workforce exit");
        auto stone=iron;stone.building.type=36;stone.inputs.roadFailure=0;
        ironContext.employmentModel->emplace(36,10);
        need(originalBuildingEmploymentCategory(36)==1 &&
             originalBuildingHookStep(stone,ironContext)==OriginalBuildingUpdateBlocker::None && stone.inputs.roadFailure==2,
             "unstaffed stoneworks uses its industry employment row and road gate");
        stone.inputs.workers=4;
        need(originalBuildingHookStep(stone,ironContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "staffed stoneworks requires its quarry selection virtual");
        stone.inputs.workers=2;stone.inputs.hookIndustry.emplace();stone.production.emplace();
        stone.inputs.spawnCounter=7;stone.inputs.spawnAux=9;
        need(originalBuildingHookStep(stone,ironContext)==OriginalBuildingUpdateBlocker::None &&
             stone.inputs.spawnCounter==1 && stone.inputs.spawnAux==10,
             "empty stoneworks advances both counters before the zero-capacity exit");
        stone.production->secondaryStock=1;
        need(originalBuildingHookStep(stone,ironContext)==OriginalBuildingUpdateBlocker::None &&
             stone.inputs.spawnCounter==2 && stone.inputs.spawnAux==10 && stone.production->secondaryStock==1,
             "partial stone load advances only the outbound counter");
        iron.inputs.workers=7;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "staffed ironworks preserves the unbound miner selection guard");
        ironContext.poolRoadSelected->at(iron.building.slot)=false;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None,
             "ironworks without an adjacent road exits before miner selection");
        ironContext.poolRoadSelected->at(iron.building.slot)=true;
        ironContext.poolHookRoadAccess=std::map<size_t,OriginalBuildingRoadAccess>{{iron.building.slot,{}}};
        iron.production.emplace().secondaryStock=25;iron.inputs.hookIndustry.emplace();
        iron.inputs.workers=10;iron.inputs.hookIndustry->at(0x5c-4)=3;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None,
             "three active miners satisfy fully staffed ironworks with a partial ore load");
        iron.production->secondaryStock=100;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None &&
             detail::i16(iron.production->industry.data())==6 && detail::i16(iron.inputs.hookIndustry->data())==6,
             "one hundred ore advances fully staffed smelting by six without consuming ore");
        iron.production->industry[0]=iron.inputs.hookIndustry->at(0)=99;
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::None &&
             detail::i16(iron.production->industry.data())==100 && iron.production->secondaryStock==100,
             "smelting caps progress at one hundred before output allocation");
        need(originalBuildingHookStep(iron,ironContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "completed smelting keeps the cart allocation gate");
        ironContext.terrain=std::vector<uint32_t>(51984);ironContext.movement.emplace();
        ironContext.movement->cells.assign(51984,0);ironContext.movement->fullMovementMasks=true;
        ironContext.resourceGrowth.emplace();ironContext.resourceGrowth->surface.gBEBF3A.assign(51984,0);
        ironContext.activeSide=10;ironContext.cropBase=109*229;ironContext.figures=std::vector<OriginalFigure>(2000);
        ironContext.figureCellHeads=std::vector<uint16_t>(51984);
        const size_t road=*ironContext.cropBase+5*228+5,ore=road-228;
        ironContext.terrain->at(ore)=0x200002;ironContext.movement->cells[road]=4;
        need(originalBuildingIronSourceReachable(ironContext,5,5)==true,
             "reachable empty iron edge supplies a miner source");
        {
            auto quarry=ironContext;quarry.terrain->assign(51984,0);
            quarry.resourceGrowth->surface.roadDistance.assign(51984,255);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
                quarry.terrain->at(size_t(int64_t(road)+dy*228+dx))=0x20000;
            need(originalBuildingStoneSourceReachable(quarry,5,5)==true,
                 "the first stone-source priority accepts a reachable unoccupied interior");
            quarry.poolHookRoadAccess->at(stone.building.slot).x=5;
            quarry.poolHookRoadAccess->at(stone.building.slot).y=5;
            stone.production->secondaryStock=0;stone.inputs.workers=4;stone.inputs.spawnAux=5;
            need(originalBuildingHookStep(stone,quarry)==OriginalBuildingUpdateBlocker::None && stone.inputs.spawnAux==6,
                 "stone dispatch waits through the original strict counter threshold");
            need(originalBuildingHookStep(stone,quarry)==OriginalBuildingUpdateBlocker::MissingContext,
                 "stone dispatch requires real figure-allocation inputs after the threshold");
            quarry.figures->at(10).type=42;quarry.figureCellHeads->at(road)=10;
            need(originalBuildingStoneSourceReachable(quarry,5,5)==false &&
                 originalBuildingHookStep(stone,quarry)==OriginalBuildingUpdateBlocker::None,
                 "occupied source leaves the quarry running without allocating a worker");
            quarry.figures->at(10).type=0;quarry.figures->at(10).next=10;
            need(!originalBuildingStoneSourceReachable(quarry,5,5),
                 "invalid stone-cell list refuses instead of reporting an exhausted search");
            quarry.figureCellHeads->at(road)=0;
            quarry.terrain->assign(51984,0);quarry.terrain->at(road+1)=0x20000;
            quarry.resourceGrowth->surface.roadDistance[road+1]=100;
            quarry.movement->cells[road+1]=0x80;
            need(originalBuildingStoneSourceReachable(quarry,5,5)==true,
                 "exposed distance-100 stone is reachable through the stone-specific movement bit");
            quarry.movement->cells[road+1]=1;
            need(originalBuildingStoneSourceReachable(quarry,5,5)==false,
                 "a tile outside mask B9C cannot connect the quarry to exposed stone");
        }
        ironContext.terrain->at(road+228)=0x200002;
        const auto get=[&](size_t slot)->const OriginalFigure*{return &ironContext.figures->at(slot);};
        const auto tied=originalFigureIronSource(*ironContext.terrain,*ironContext.movement,
            ironContext.resourceGrowth->surface.gBEBF3A,10,*ironContext.cropBase,*ironContext.figureCellHeads,get,5,5);
        need(tied&&tied->x==5&&tied->y==5&&tied->oreX==5&&tied->oreY==6,
             "source search chooses the later candidate when two deposits share the first reachable approach");
        ironContext.terrain->at(road+228)=0;
        ironContext.figures->at(10).type=42;ironContext.figures->at(10).action=8;ironContext.figureCellHeads->at(road)=10;
        need(!originalBuildingIronSourceReachable(ironContext,5,5),
             "a miner occupying the deposit approach prevents this source from being claimed");}
    for(uint16_t type:{uint16_t(33),uint16_t(35),uint16_t(36),uint16_t(38),uint16_t(43),uint16_t(47)}){
        auto industrial=field();industrial.building.type=type;industrial.inputs.industry.reset();industrial.production.emplace();
        auto& ip=*industrial.production;ip.operational=1;ip.workers=8;ip.enabled=1;
        auto heap_pc=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::ProductionPasses)); auto& pc=*heap_pc;pc.unavailable=0;pc.requiredWorkers=8;pc.festivalProductionBoost=false;
        auto pr=originalBuildingStateAfterUpdates(industrial,pc,1);
        need(pr.state&&detail::i16(pr.state->production->industry.data())==10,"industry workforce100 percent produces10 with ordinary divisor10");
        pc.festivalProductionBoost=true;pr=originalBuildingStateAfterUpdates(industrial,pc,1);
        need(pr.state&&detail::i16(pr.state->production->industry.data())==20,"qualified festival doubles production via divisor5");
        pc.festivalProductionBoost=false;pr=originalBuildingStateAfterUpdates(industrial,pc,100);
        need(pr.state&&detail::i16(pr.state->production->industry.data())==(type==43?320:160),"industry caps differ kiln320 versus raw160");
        ip.industry[0x63-4]=2;ip.industry[0x5f-4]=3;pc.requiredWorkers.reset();pc.festivalProductionBoost.reset();
        pr=originalBuildingStateAfterUpdates(industrial,pc,2);
        need(pr.state&&pr.state->production->industry[0x63-4]==0&&pr.state->production->industry[0x5f-4]==3,"industry delay precedes model festival and auxiliary timer");
        pr=originalBuildingStateAfterUpdates(industrial,pc,3);need(!pr.state&&pr.blocker==OriginalBuildingUpdateBlocker::MissingContext,"industry positive growth requires model festival provenance");
        ip.primaryResource=18;ip.primaryStock=99;pr=originalBuildingStateAfterUpdates(industrial,pc,100);
        need(pr.state&&pr.state->production->industry==ip.industry,"input stock99 gate precedes delay");
        ip.primaryStock=100;ip.secondaryResource=1;ip.secondaryStock=99;pr=originalBuildingStateAfterUpdates(industrial,pc,100);
        need(pr.state&&pr.state->production->industry==ip.industry,"secondary stock99 gate is independent");
        ip.secondaryStock=100;pc.unavailable=1;pr=originalBuildingStateAfterUpdates(industrial,pc,100);
        need(pr.state&&pr.state->production->industry==ip.industry,"unavailable output precedes all input and delay writes");
        pc.unavailable.reset();ip.workers=0;pr=originalBuildingStateAfterUpdates(industrial,pc,100);
        need(pr.state&&pr.state->production->industry==ip.industry,"zero workers closes without unavailable model or festival guesses");
        pc.unavailable=0;pc.requiredWorkers=8;pc.festivalProductionBoost=false;ip.workers=8;ip.industry.fill(0);
        ip.industry[0]=0xf8;ip.industry[1]=0x7f;pr=originalBuildingStateAfterUpdates(industrial,pc,1);
        need(pr.state&&detail::i16(pr.state->production->industry.data())==-32766,"industry word wraps before signed cap");
    }
    {
        OriginalBuildingRoadInputs roads;roads.terrain.resize(51984);roads.distance.resize(51984);roads.owners.resize(51984);roads.networks.resize(51984);
        auto admin=field().building;admin.type=209;admin.x=20;admin.y=20;admin.size=2;admin.width=4;admin.height=8;admin.imageInputs->gridIndex=4580;
        const size_t second=19+26*228;roads.terrain[second]=0x40;roads.distance[second]=14;roads.networks[second]=1;roads.rankedNetworks[0]=1;
        auto a=originalBuildingRoadAccess(admin,roads);
        need(a&&a->selected&&a->x==19&&a->y==26&&a->distance==14,"administrative city tries the second descriptor piece when the first has no road");
        const size_t first=20+19*228;roads.terrain[first]=0x40;roads.distance[first]=40;roads.networks[first]=1;
        a=originalBuildingRoadAccess(admin,roads);need(a&&a->x==20&&a->y==19,"administrative city preserves first-piece precedence");
    }
    //Independent literal perimeter order and ranked-network precedence.
    OriginalBuildingRoadInputs road;road.terrain.resize(51984);road.distance.resize(51984);road.owners.resize(51984);road.networks.resize(51984);
    auto rf=field().building;rf.x=20;rf.y=20;rf.size=2;rf.imageInputs->gridIndex=4580;
    road.terrain[4352]=road.terrain[4582]=0x40;road.distance[4352]=2;road.distance[4582]=50;
    road.networks[4352]=1;road.networks[4582]=2;road.rankedNetworks[0]=2;road.rankedNetworks[1]=1;
    auto access=originalBuildingRoadAccess(rf,road);
    need(access&&access->distance==50&&access->x==22&&access->y==20&&access->network==2,"ranked road network beats nearest distance");
    road.rankedNetworks[0]=1;road.rankedNetworks[1]=2;access=originalBuildingRoadAccess(rf,road);
    need(access&&access->distance==2&&access->x==20&&access->y==19,"rank ordering is caller state not fitted nearest road");
    road.networks[4582]=1;road.distance[4582]=1;access=originalBuildingRoadAccess(rf,road);
    need(access&&access->distance==2,"equal network rank preserves clockwise first candidate");
    road.terrain.assign(51984,0);access=originalBuildingRoadAccess(rf,road);
    need(access&&access->distance==1&&access->x==22,"fallback chooses nearest positive distance without terrain or owner gates");
    road.owners[4352]=7;access=originalBuildingRoadAccess(rf,road);need(!access,"unknown owner virtual D0 refuses even before fallback");
    road.ownerTypes.emplace();road.ownerTypes->at(7)=231;access=originalBuildingRoadAccess(rf,road);
    need(access&&access->distance==1,"cited wall owner rejects ranked candidate while fallback remains independent");
    road.ownerTypes->at(7)=40;
    need(bool(originalBuildingRoadAccess(rf,road))&&bool(originalBuildingHouseRoadAccess(rf,road,false)),
         "ironworks owner uses ordinary D0, E4 and 190 road virtuals");
    {auto district=road;
        district.terrain[4352]=0x88; // occupied non-road perimeter cell beside the actual road
        district.terrain[4582]=0x40;
        for(uint16_t type:{11,12,13,14,15,16,17,195,196,197,198,199}){
            district.ownerTypes->at(7)=type;
            const auto ranked=originalBuildingRoadAccess(rf,district);
            const auto adjacent=originalBuildingHouseRoadAccess(rf,district);
            need(ranked&&adjacent&&ranked->selected&&adjacent->selected&&ranked->x==22&&adjacent->x==22&&
                 ranked->y==20&&adjacent->y==20,"neighboring elite houses and grain fields preserve the street exit");
        }}
    road.ownerTypes->at(7)=235;road.terrain[4352]=0x40;
    access=originalBuildingRoadAccess(rf,road);
    need(access&&access->selected&&access->x==20&&access->y==19,
         "masons guild D0 leaves the neighbouring road probe unchanged");
    road.ownerTypes->at(7)=122;road.terrain[4352]=0x88;
    access=originalBuildingRoadAccess(rf,road);
    need(access&&access->selected&&access->x==22&&access->y==20,
         "private garden beside a ruin preserves the perimeter scan and nearest reachable cell");
    for(unsigned type:{4,6,8,9,10}){
        road.ownerTypes->at(7)=type;
        const auto ranked=originalBuildingRoadAccess(rf,road);
        need(ranked&&ranked->selected&&ranked->x==22&&ranked->y==20,
             "ordinary housing beside a ruin preserves its ranked road exit");
    }
    road.ownerTypes->at(7)=122;
    road.terrain[4582]=0x40;
    const auto towerRoad=originalBuildingHouseRoadAccess(rf,road);
    need(towerRoad&&towerRoad->selected&&towerRoad->x==22&&towerRoad->y==20,
         "player placement beside a private garden selects the adjoining road for service walkers");
    road.terrain[4352]=0;
    road.ownerTypes->at(7)=161;road.terrain[4352]=0x88;
    const auto ruinRoad=originalBuildingRoadAccess(rf,road);
    const auto houseByRuin=originalBuildingHouseRoadAccess(rf,road);
    need(ruinRoad&&ruinRoad->selected&&ruinRoad->x==22&&ruinRoad->y==20,
         "a saved ruin leaves the ranked road probe offset intact");
    need(houseByRuin&&houseByRuin->selected&&houseByRuin->x==22&&houseByRuin->y==20,
         "a saved ruin has the ordinary service-neighbor callbacks");
    road.terrain[4352]=0;
    {auto stallRoad=road;stallRoad.terrain.assign(51984,0);stallRoad.owners.assign(51984,0);stallRoad.ownerTypes->at(7)=71;
        stallRoad.terrain[4352]=8;stallRoad.owners[4352]=7;stallRoad.terrain[4353]=stallRoad.terrain[4354]=0x40;
        stallRoad.stallMarketEntrances[7]={4353,4354};
        const auto selected=originalBuildingHouseRoadAccess(rf,stallRoad,false);
        need(selected&&selected->selected&&selected->x==21&&selected->y==19,
             "adjacent road lookup redirects a market stall to its nearest parent entrance");}
    road.networks.assign(51984,0);road.networks[0]=2;road.networks[1]=1;
    auto ranks=originalBuildingRankedRoadNetworks(road.networks);need(ranks&&ranks->at(0)==1&&ranks->at(1)==2,"equal network sizes retain ascending label order");
    std::vector<uint16_t> movement(51984);movement[10000]=movement[10001]=4;movement[10002]=0x40;movement[10229]=0x1000;
    auto distances=originalBuildingRoadDistances(movement,10000);
    need(distances&&distances->at(10000)==1&&distances->at(10001)==2&&distances->at(10002)==3&&distances->at(10229)==0,
        "road flood uses B7C including40 but excludes1000");
    need(!originalBuildingRoadDistances(movement,0),"road flood refuses original out-of-grid access premise");
    auto heap_capacityContext=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& capacityContext=*heap_capacityContext;capacityContext.phase=22;capacityContext.houses.emplace();capacityContext.houseModelCapacity=std::map<int,int>{{0,3},{1,8},{2,15}};
    capacityContext.houses->emplace(7,OriginalBuildingHouseCapacityInputs{3,1,6,99,1,2,0});
    capacityContext.houses->emplace(8,OriginalBuildingHouseCapacityInputs{11,1,12,99,1,10,0});
    capacityContext.houses->emplace(9,OriginalBuildingHouseCapacityInputs{5,1,4,99,1,8,1});
    capacityContext.houses->emplace(10,OriginalBuildingHouseCapacityInputs{5,1,5,99,0,8,0});
    auto capacity=originalBuildingStateAfterUpdates(field(),capacityContext,1);
    need(capacity.state&&capacity.context->cityHouseCapacity==27&&capacity.context->cityHouseFree==5,"capacity totals include model11 next row and labor-disabled resident override");
    need(capacity.context->houses->at(7).free==2&&capacity.context->houses->at(8).free==3&&capacity.context->houses->at(9).free==0&&capacity.context->houses->at(10).free==0,"capacity resets disconnected free space and preserves signed field arithmetic");
    need(capacity.context->houses->at(7).peak==6&&capacity.context->houses->at(9).peak==8,"capacity peak raises only below residents");
    {auto repaired=capacityContext;repaired.houses=std::map<size_t,OriginalBuildingHouseCapacityInputs>{{7,{11,13,25,0,1,25,0}}};
        repaired.houseModelCapacity=std::map<int,int>{{13,20},{14,25}};repaired.buildings.emplace();
        auto live=house.building;live.slot=7;live.type=16;repaired.buildings->emplace(7,live);
        repaired.buildingInputs.emplace();auto inputs=house.inputs;inputs.model=13;inputs.residents=25;inputs.distance=1;
        inputs.house->at(55)=0;repaired.buildingInputs->emplace(7,inputs);auto carrier=field();
        need(originalBuildingHouseCapacityStep(carrier,repaired)==OriginalBuildingUpdateBlocker::None&&
             repaired.houses->at(7).type==16&&repaired.houses->at(7).free==-5&&
             repaired.buildingInputs->at(7).free==-5&&repaired.buildingInputs->at(7).residents==25,
             "capacity reads current house type for old checkpoints and leaves excess residents for phase24");}
    auto heap_rc=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& rc=*heap_rc;rc.phase=21;rc.roadAccess=OriginalBuildingRoadAccess{12,3,4,uint8_t(2)};rc.roadRefreshOrdinaryExit=true;
    auto rr=originalBuildingStateAfterUpdates(field(),rc,1);need(rr.state&&rr.state->roadDistance==12&&rr.state->roadX==3&&rr.state->roadY==4&&rr.state->roadNetwork==2,"phase21 publishes cited road fields on verified ordinary city exit");
    rc.roadRefreshOrdinaryExit=false;rr=originalBuildingStateAfterUpdates(field(),rc,1);need(!rr.state&&rr.blocker==OriginalBuildingUpdateBlocker::RoadRefresh,"road repair branch refuses atomically");
    rc.roadRefreshOrdinaryExit=true;rc.roadAccess.reset();auto inactive=field();inactive.inputs.alive=2;
    rr=originalBuildingStateAfterUpdates(inactive,rc,1);need(rr.state&&!rr.state->roadDistance,"road phase skips nonlive record before per-record road input");
    OriginalBuildingCityEmployment city;city.available=7;city.shortageNotice=false;city.unemploymentNotice=false;
    city.rows[0]={10,99,4,99,5};city.rows[1]={10,99,4,99,5};city.rows[9]={99,98,97,96,95};
    auto account=originalBuildingCityEmploymentStep(city);need(account&&account->state.rows[0].allocated==4&&account->state.rows[1].allocated==3&&account->state.rows[0].preferredAllocated==4&&account->state.rows[1].preferredAllocated==3,"accounting preferred shortage distributes ordered integer remainder");
    need(account->state.rows[9].allocated==98&&account->state.rows[9].priority==95,"accounting touches nine of ten saved category rows");
    city.rows[1].priority=4;account=originalBuildingCityEmploymentStep(city);
    need(account&&account->state.rows[0].allocated==7&&account->state.rows[1].allocated==0&&
        account->state.rows[1].preferredAllocated==0,"reallocation clears preferred workers when a higher priority exhausts labor");
    city.rows[1].priority=5;
    city.available=12;account=originalBuildingCityEmploymentStep(city);need(account&&account->state.rows[0].allocated==6&&account->state.rows[1].allocated==6&&account->state.shortage==8,"accounting ordinary remainder follows preferred allocation");
    city.available=30;city.shortageNotice=true;city.unemploymentNotice=true;account=originalBuildingCityEmploymentStep(city);
    need(account&&account->state.employed==20&&account->state.unemployed==10&&account->state.unemploymentPercent==33&&account->unemploymentNotification&&!account->shortageNotification,"accounting excess labor preserves exact notification branch order");
    city.shortageNotice.reset();need(!originalBuildingCityEmploymentStep(city),"unserialized notification flags are required inputs");
    city.shortageNotice=false;city.rows[0].priority=9;account=originalBuildingCityEmploymentStep(city);need(account&&account->state.rows[0].priority==3,"out-of-range positive priority normalizes to3 before demand test");
    //Independent serializer positions, with adjacent contradictory values.
    std::vector<uint8_t> population(13000);const size_t anchor=12287;population[0]=7;population[anchor-28]=6;
    const auto put=[&](size_t at,uint32_t value){for(unsigned j=0;j<4;++j)population.at(at+j)=uint8_t(value>>(8*j));};
    put(10190,77);put(10194,11);put(10198,12);put(10202,13);put(10206,14);put(10210,15);
    put(10394,21);put(10398,22);put(10402,23);put(10410,24);
    auto restored=originalBuildingSavedCityEmployment(population,anchor);
    need(restored&&restored->available==77&&restored->rows[0].demand==11&&restored->rows[0].allocated==12&&
        restored->rows[0].preferred==13&&restored->rows[0].preferredAllocated==14&&restored->rows[0].priority==15&&
        restored->employed==21&&restored->unemployed==22&&restored->unemploymentPercent==23&&restored->shortage==24,"accounting nested Population7 literal offsets preserve five distinct row fields");
    put(9904+6,0xfffffff9);need(originalBuildingSavedUnavailable(population,anchor,3)==-7,"unavailable uses signed word at Population7 wire9904");
    std::vector<uint8_t> scenario(900);scenario[0]=6;scenario[794]=11;scenario[796]=12;scenario[798]=13;scenario[800]=14;
    need(originalBuildingSavedRoadEndpoints(scenario,28)==std::array<int16_t,4>{11,12,13,14},"road scenario wire794 through800 is not runtime offset31C");
    std::vector<uint8_t> festival(3355+10*6+2+17+51984+83);const size_t festivalAt=3355+60+2+17+51984;
    for(unsigned n=0;n<10;++n)festival[3355+6*n]=1;festival[3355+60]=1;festival[festivalAt]=4;festival[festivalAt+2]=1;
    festival[festivalAt+66]=1;festival[festivalAt+67]=3;festival[festivalAt+71]=2;
    need(originalBuildingSavedProductionBoost(festival,35)==true&&originalBuildingSavedProductionBoost(festival,36)==true&&originalBuildingSavedProductionBoost(festival,43)==true&&originalBuildingSavedProductionBoost(festival,33)==false,"festival production deity2 accepts clay, stone and kiln but never Hunter");
    need(originalBuildingSavedProductionBoost(festival,46)==false,"a saved jade carver has an explicit production rate");
    festival[festivalAt+71]=3;
    need(originalBuildingSavedProductionBoost(festival,42)==true&&originalBuildingSavedProductionBoost(festival,46)==false,
         "saved workshops use the same festival table as runtime production");
    festival[festivalAt+71]=4;need(originalBuildingSavedProductionBoost(festival,35)==false,"Well water override deity4 cannot be substituted for production deity2");
    need(originalBuildingSavedCropFestival(festival)==true,"crop festival restores saved enabled mode3 deity4 rather than production deity2");
    need(originalBuildingSavedHarvestFestival(festival)==4,"harvest festival preserves the saved active deity");
    festival[festivalAt+66]=0;need(originalBuildingSavedCropFestival(festival)==false,"disabled saved Festival4 gates crop ranking bonus");festival[festivalAt+66]=1;
    festival[festivalAt+67]=2;need(originalBuildingSavedCropFestival(festival)==false,"saved Festival4 mode2 does not enable crop ranking bonus");festival[festivalAt+67]=3;
    festival.resize(festivalAt+70);need(!originalBuildingSavedProductionBoost(festival,35),"truncated Festival4 does not invent false boost");
    need(!originalBuildingSavedCropFestival(festival),"truncated Festival4 does not invent false crop ranking bonus");
    need(!originalBuildingSavedHarvestFestival(festival),"truncated Festival4 refuses harvest deity binding");
    //Source6 version6 omits8A..8B and96..97; poison wire148/149.
    std::vector<uint8_t> formationBytes(original_save19::recordsEnd+8);for(unsigned n=0;n<100;++n)formationBytes[original_save19::records+175*n]=6;
    const size_t group=original_save19::records+175*35;formationBytes[group+148]=0xa5;formationBytes[group+149]=0x5a;
    formationBytes[group+150]=0x78;formationBytes[group+151]=0x56;formationBytes[group+152]=0x34;formationBytes[group+153]=0x12;
    const auto groups=originalBuildingSavedFormations(formationBytes,0);
    need(groups&&groups->at(35).lifecycleOwner==0x12345678,"formation lifecycle owner uses wire150 after both omitted padding pairs");
    auto icHeap=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& ic=*icHeap;
    ic.phase=27;ic.monthPart=1;ic.cycle=4;ic.month=7;ic.terrainFlags=8;ic.typeDisabled=false;ic.cropBase=2290;ic.activeSide=3;
    ic.terrain=std::vector<uint32_t>(51984);ic.irrigation.emplace();auto& ir=*ic.irrigation;ir.image.assign(51984,100);ir.subTile.resize(51984);ir.owners.resize(51984);ir.baseImage=100;
    for(size_t at:{2290u,2291u,2518u,2519u,2746u,2747u})ic.terrain->at(at)=0x800;
    ir.subTile[2291]=0x80;ir.owners[2518]=7;ir.ownerTypes[7]=126;ic.terrain->at(2519)|=4;ir.image[2746]=118;ir.image[2747]=117;
    auto irrigation=originalBuildingStateAfterUpdates(field(),ic,1);
    need(irrigation.state&&irrigation.context->irrigationCalls==1&&irrigation.context->irrigation->image[2290]==118&&irrigation.context->irrigation->image[2747]==135,"irrigation dry pass adds18 below base18 threshold");
    need(irrigation.context->irrigation->image[2291]==100&&irrigation.context->irrigation->image[2518]==100&&irrigation.context->irrigation->image[2519]==100&&irrigation.context->irrigation->image[2746]==118,"irrigation dry pass honors subtile80 owner and blocked gates");
    ic.terrain->assign(51984,0);ir.image.assign(51984,118);ir.owners.assign(51984,0);ir.subTile.assign(51984,0);
    ic.terrain->at(2746)=ic.terrain->at(2747)=ic.terrain->at(2748)=0x800;ir.owners[2747]=7;
    ir.sources.push_back({2290,1,0});irrigation=originalBuildingStateAfterUpdates(field(),ic,1);
    need(irrigation.state&&irrigation.context->irrigation->image[2746]==100&&irrigation.context->irrigation->image[2747]==118&&irrigation.context->irrigation->image[2748]==100,"staffed irrigation flood traverses Roadblock without rewriting its image");
    ir.ownerTypes[7]=231;irrigation=originalBuildingStateAfterUpdates(field(),ic,1);
    need(irrigation.state&&irrigation.context->irrigation->image[2748]==118,"irrigation rejects nonRoadblock owner before continuing flood");
    auto heap_wc=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& wc=*heap_wc;wc.phase=28;wc.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,house.inputs}};
    wc.buildingInputs->at(7).house->fill(0);wc.buildingInputs->at(7).house->at(45)=1;wc.buildingInputs->at(7).house->at(47)=1;
    house.inputs=wc.buildingInputs->at(7);auto water=originalBuildingStateAfterUpdates(house,wc,1);
    need(water.state&&water.state->inputs.houseWater==2&&water.state->inputs.houseService==0,"water phase carries common field writes into returned record");
    auto heap_formContext=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& formContext=*heap_formContext;formContext.figures=std::vector<OriginalFigure>(2000);for(unsigned n=0;n<2000;++n)formContext.figures->at(n).slot=n;
    formContext.formations.emplace();formContext.formations->at(35).alive=1;formContext.formations->at(35).skipLifecycle=3;formContext.formations->at(35).kind=76;
    auto& animal=formContext.figures->at(9);animal.alive=1;animal.type=76;animal.formation=35;animal.damage=3;
    formContext.figureModels=std::map<unsigned,std::array<int32_t,18>>{};formContext.figureModels->operator[](76)[1]=17;formContext.figureStationary=std::map<size_t,uint8_t>{{9,1}};
    const auto gathered=originalBuildingFormationStep(*formContext.formations,*formContext.figures,*formContext.figureModels,*formContext.figureStationary);
    need(gathered&&gathered->formations[35].count==1&&gathered->formations[35].members[0]==9&&gathered->formations[35].damage==3&&gathered->formations[35].strength==17&&gathered->figureOrdinals.at(9)==0,"formation gather uses actual figure stationary byte and model column1");
    formContext.formations->at(35).skipLifecycle=0;need(!originalBuildingFormationStep(*formContext.formations,*formContext.figures,*formContext.figureModels,*formContext.figureStationary),"positive formation lifecycle refuses despite nonempty supplied pool");
    formContext.formations->at(35).skipLifecycle=3;formContext.formations->at(35).spawnTimer=26;formContext.engineRegion=1;
    formContext.figureServices.emplace();formContext.figureServices->randomHistory.emplace();
    auto heap_refusedSpawn=std::make_unique<OriginalBuildingUpdateContext>(formContext); auto& refusedSpawn=*heap_refusedSpawn;
    need(originalBuildingFormationPhase(refusedSpawn,true)==OriginalBuildingUpdateBlocker::CityPhase,"unimplemented animal spawn remains selectable as a refusal");
    auto heap_assumedMiss=std::make_unique<OriginalBuildingUpdateContext>(formContext); auto& assumedMiss=*heap_assumedMiss;
    need(originalBuildingFormationPhase(assumedMiss,true,true)==OriginalBuildingUpdateBlocker::None&&
         assumedMiss.formations->at(35).spawnTimer==0&&assumedMiss.figureServices->randomHistory->cursor==1&&
         assumedMiss.figures->at(9).alive==1&&assumedMiss.allocatedFigures.empty(),
         "hypothetical missed animal spawn resets the timer and consumes one engine random value");
    auto heap_spawn=std::make_unique<OriginalBuildingUpdateContext>(formContext);auto& spawn=*heap_spawn;
    spawn.formations->at(35).animalCenter=std::array<int16_t,2>{45,21};spawn.cropBase=0;
    spawn.terrain=std::vector<uint32_t>(51984);spawn.terrainOwners=std::vector<uint16_t>(51984);
    spawn.terrainOwners->at(43+22*228)=1;spawn.figureCellHeads=std::vector<uint16_t>(51984);
    spawn.figureServices->allocationSerial=100;spawn.scenarioFigurePlacementCheck=false;spawn.freshFigureHeapZero=true;spawn.freeFigureSlots={1994};
    need(originalBuildingFormationPhase(spawn,true)==OriginalBuildingUpdateBlocker::None&&spawn.allocatedFigures.size()==1&&
         spawn.figures->at(1994).x==43&&spawn.figures->at(1994).y==21&&spawn.figures->at(1994).formation==35&&
         spawn.figures->at(1994).runtimeClass==OriginalFigureClass::Pheasant&&spawn.figures->at(1994).action==19&&
         spawn.figures->at(1994).home==1800&&spawn.figureServices->randomHistory->cursor==2,
         "animal spawn searches past an occupied candidate and initializes a pheasant with two random draws");
    auto heap_military=std::make_unique<OriginalBuildingUpdateContext>(formContext); auto& military=*heap_military;military.phase=5;military.formations->at(35).skipLifecycle=3;military.figures->at(8).alive=1;military.figures->at(8).type=64;military.figures->at(8).damage=2;
    auto militaryResult=originalBuildingStateAfterUpdates(field(),military,1);
    need(!militaryResult.state&&militaryResult.refusedPhase==5,"formation phase refuses independent military damage writes outside animal domain");
    auto heap_religionContext=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& religionContext=*heap_religionContext;religionContext.phase=18;religionContext.populationTotal=500;
    religionContext.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,field().inputs}};
    religionContext.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,field().building}};religionContext.labor.emplace();religionContext.labor->difficulty=2;
    religionContext.statistics.emplace();religionContext.statistics->religionBonusEnabled=false;religionContext.religion.emplace();
    auto& religion=*religionContext.religion;religion.previousRating=73;religion.selected=3;religion.worship[1].enabled=true;religion.scenarioEnabled[3]=religion.scenarioEnabled[4]=1;
    religion.worship[1].entries={{{0,150,2,3,50},{0,150,1,4,20},{0,150,2,5,3}}};
    // Phase 18 runs in all 16 parts. Only part zero advances favor.
    religionContext.monthPart=0;
    auto worship=originalBuildingStateAfterUpdates(field(),religionContext,1);
    need(worship.state&&worship.context->religion->worship[1].entries[0].value==44&&worship.context->religion->worship[1].entries[1].value==19&&worship.context->religion->worship[1].entries[2].value==0,"religion difficulty decrement precedes aggregate and disabled status reset");
    need(worship.context->religion->worship[1].minimum==0&&worship.context->religion->worship[1].maximum==44&&worship.context->religion->worship[1].average==31,"religion min max includes disabled entry while average excludes it");
    need(worship.context->religion->previousRating==73&&worship.context->religion->selected==3,"ordinary religion mode preserves both process scratch inputs");
    {
        auto& c=*worship.context;
        for(unsigned part=1;part<16;++part){
            c.monthPart=part;
            need(originalBuildingReligionStep(c)==OriginalBuildingUpdateBlocker::None&&
                 c.religion->worship[1].entries[0].value==44&&c.religion->worship[1].entries[1].value==19,
                 "religious favor must not decay again in the same month");
        }
        c.monthPart=0;
        need(originalBuildingReligionStep(c)==OriginalBuildingUpdateBlocker::None&&
             c.religion->worship[1].entries[0].value==38&&c.religion->worship[1].entries[1].value==18,
             "active and ordinary deities decay once at the next month start");
        c.monthPart.reset();
        need(originalBuildingReligionStep(c)==OriginalBuildingUpdateBlocker::CityPhase,
             "missing month part cannot authorize a monthly favor change");
    }
    religionContext.labor->difficulty=-1;worship=originalBuildingStateAfterUpdates(field(),religionContext,1);
    need(!worship.state&&!worship.context&&worship.blocker==OriginalBuildingUpdateBlocker::MissingContext,"active deity needs explicit difficulty and refuses without prefix state");
    std::vector<uint8_t> religionBytes(57000);std::copy(festival.begin(),festival.end(),religionBytes.begin());
    //Rebuild the complete Festival4 followed by Religion1/child3/entry2.
    religionBytes[festivalAt+71]=2;size_t religionAt=festivalAt+83;religionBytes[religionAt++]=1;++religionAt;
    const auto write32=[&](size_t at,uint32_t value){for(unsigned k=0;k<4;++k)religionBytes.at(at+k)=uint8_t(value>>(8*k));};
    for(unsigned n=0;n<4;++n){religionBytes[religionAt]=3;religionAt+=2;for(unsigned k=0;k<3;++k){religionBytes[religionAt]=2;religionAt+=2;
        write32(religionAt,0);write32(religionAt+4,150);write32(religionAt+8,2);write32(religionAt+12,3*n+k);write32(religionAt+16,99);religionAt+=20;}}
    const size_t religionSide=55000;religionBytes[religionSide-28]=6;religionBytes[religionSide-28+12]=119;
    religionBytes[religionSide-28+1461]=1;religionBytes[religionSide-28+1463]=1;religionBytes[religionSide-28+1467]=1;
    const auto savedReligion=originalBuildingSavedReligion(religionBytes,religionSide);
    need(savedReligion&&savedReligion->scenarioEnabled[2]==0,"SAV calendar bytes are not worship flags");
    religionBytes[religionSide-28+1467]=3;
    need(!originalBuildingSavedReligion(religionBytes,religionSide),"reject non-boolean nested religion flag");
    need(savedReligion&&savedReligion->worship[0].entries[0].status==2&&savedReligion->worship[0].entries[0].value==99&&savedReligion->worship[0].entries[1].status==0&&savedReligion->worship[0].entries[1].value==0&&savedReligion->worship[1].entries[0].status==0&&savedReligion->worship[1].entries[0].value==0,"religion load preserves status2 only for enabled worship and figure type");
    auto heap_ac=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& ac=*heap_ac;ac.phase=1;ac.month=7;ac.formations.emplace();ac.figures=std::vector<OriginalFigure>(2000);
    for(unsigned n=0;n<2000;++n)ac.figures->at(n).slot=n;
    ac.figureModels.emplace();ac.figureStationary.emplace();ac.cityEmployment.emplace();ac.cityEmployment->available=10;
    ac.cityEmployment->rows[0]={6,0,0,0,3};ac.cityEmployment->shortageNotice=false;ac.cityEmployment->unemploymentNotice=false;
    auto taxHouse=house;taxHouse.inputs.house->fill(0);taxHouse.inputs.residents=10;taxHouse.inputs.byte52=1;taxHouse.inputs.model=2;
    taxHouse.inputs.house->at(38)=1;taxHouse.inputs.house->at(14)=50;taxHouse.building.imageInputs->word20=10;
    ac.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,taxHouse.inputs}};ac.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,taxHouse.building}};
    ac.houseTaxModel=std::map<int,int>{{2,4}};ac.scenarioFoodOverride=0;ac.populationTotal=10;ac.serviceCoverage=std::array<int32_t,11>{};
    ac.serviceCoverage->at(4)=73;ac.goods.emplace();ac.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(1);ac.buildingLinks=std::map<size_t,OriginalFigureBuildingLink>{{7,{}}};
    ac.storageRoadStatus.emplace();ac.poolRoadSelected.emplace();ac.accounting.emplace();auto& ledger=*ac.accounting;
    need(originalCityTaxRates==std::array<int32_t,7>{0,3,7,9,11,15,20}&&
         originalCityRateBand(8,originalCityTaxRates)==2&&originalCityRateBand(INT32_MAX,originalCityTaxRates)==6,
         "tax controls use the DATA1024 rate table and the lower bracket at a midpoint");
    ledger.taxRate=25;ledger.taxReceived=5;ledger.taxOther=7;ledger.wages=120;ledger.wagesPaid=20;ledger.incomeOther=30;ledger.expensesOther=9;ledger.treasuryStart=100;ledger.festivalCount=13;
    ledger.incomeReceived=99;ledger.expensesPaid=55;
    auto accounted=originalBuildingStateAfterUpdates(taxHouse,ac,1);
    need(accounted.state&&accounted.context->accountingCalls==1&&accounted.context->formationCalls==1,"accounting phase executes complete supplied service chain once");
    const auto& ledgerAfter=*accounted.context->accounting;
    need(ledgerAfter.taxableOrdinary==40&&ledgerAfter.taxableElite==0&&ledgerAfter.taxForecast==72&&ledgerAfter.wageForecast==56,"accounting independent tax and wage forecasts use month7 remaining6");
    need(ledgerAfter.income==42&&ledgerAfter.expenses==29&&ledgerAfter.profit==13&&ledgerAfter.actualProfit==44&&ledgerAfter.treasuryForecast==113&&ledgerAfter.festivalCapacity==9,"accounting income expense profit and festival cap preserve separate saved inputs");
    need(accounted.context->cityDerived->food==50&&accounted.context->cityDerived->foodConsumption==2&&accounted.context->cityDerived->foodMonths==25&&accounted.context->serviceCoverage->at(1)==100&&accounted.context->serviceCoverage->at(4)==73,"accounting food uses house tail18 and preserves untouched coverage columns");
    auto heap_load=std::make_unique<OriginalBuildingUpdateContext>(ac); auto& load=*heap_load;load.phase=0;load.loadAccountingTransition=true;load.applyLoadRoadRefresh=false;
    auto loaded=originalBuildingStateAfterUpdates(taxHouse,load,1);auto continued=originalBuildingStateAfterUpdates(*loaded.state,*loaded.context,1);
    need(loaded.state&&loaded.context->loadAccountingApplied&&loaded.context->accountingCalls==1&&continued.state&&continued.context->accountingCalls==2,"explicit UI load accounting transition is applied once before scheduled phase1");
    auto heap_noLoad=std::make_unique<OriginalBuildingUpdateContext>(load); auto& noLoad=*heap_noLoad;noLoad.loadAccountingTransition=false;auto unloaded=originalBuildingStateAfterUpdates(taxHouse,noLoad,1);
    need(unloaded.state&&unloaded.context->accountingCalls==0&&!unloaded.context->loadAccountingApplied,"false UI transition does not invent load accounting reachability");
    auto heap_incomplete=std::make_unique<OriginalBuildingUpdateContext>(load); auto& incomplete=*heap_incomplete;incomplete.figureStationary.reset();auto rejected=originalBuildingStateAfterUpdates(taxHouse,incomplete,1);
    need(!rejected.state&&!rejected.context&&rejected.operations==0,"load accounting missing dependency refuses atomically");
    auto heap_ec=std::make_unique<OriginalBuildingUpdateContext>(ac); auto& ec=*heap_ec;ec.phase=25;ec.employmentModel=OriginalBuildingEmployment{{194,3},{196,4}};ec.buildingUnavailable=std::map<size_t,bool>{{7,false},{8,false},{9,false}};
    ec.unemploymentTrend=0;ec.shortageNoticeCountdown=0;ec.elapsedYears=0;ec.scenarioStartYears=0;ec.cityEmployment->available=5;
    auto first=field(194);first.inputs.operational=100;first.inputs.enabled=1;
    auto second=field(196);second.building.slot=8;second.inputs.identity=8;second.inputs.operational=100;second.inputs.enabled=1;
    auto suppressed=second;suppressed.building.slot=9;suppressed.inputs.identity=9;suppressed.inputs.suppression=1;suppressed.inputs.workers=99;
    ec.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,first.inputs},{8,second.inputs},{9,suppressed.inputs}};
    ec.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,first.building},{8,second.building},{9,suppressed.building}};
    ec.buildingLinks=std::map<size_t,OriginalFigureBuildingLink>{{7,{}},{8,{}},{9,{}}};
    auto employed=originalBuildingStateAfterUpdates(first,ec,1);
    need(employed.state&&employed.state->inputs.workers==3&&employed.context->buildingInputs->at(8).workers==2&&employed.context->buildingInputs->at(9).workers==0,"employment distributes ordered integer remainder after proportional first pass");
    need(employed.context->cityEmployment->rows[0].demand==7&&employed.context->cityEmployment->shortage==2&&employed.context->buildingLinks->at(8).workers==2,"employment eligibility excludes suppression and synchronizes whole pool workers");
    {auto click=std::make_unique<OriginalBuildingUpdateContext>(*employed.context);
        click->cityEmployment->rows[0].demand=9;click->cityEmployment->rows[0].priority=5;
        click->cityEmployment->rows[9].priority=4;click->unemploymentTrend=37;click->shortageNoticeCountdown=3;
        const auto calls=click->employmentCalls;
        need(originalBuildingEmploymentStep(*click,true)==OriginalBuildingUpdateBlocker::None&&
             click->cityEmployment->rows[0].demand==9&&click->cityEmployment->rows[0].priority==5&&
             click->cityEmployment->rows[9].priority==4&&click->unemploymentTrend==37&&
             click->shortageNoticeCountdown==3&&click->employmentCalls==calls,
             "player priority reallocates saved demand without replaying phase25 bookkeeping");}
    {
        auto canal=std::make_unique<OriginalBuildingUpdateContext>(ec);
        canal->buildings->at(7).type=83;canal->buildings->at(8).type=94;
        canal->employmentModel->emplace(83,4);canal->employmentModel->emplace(94,2);
        canal->buildingInputs->at(7).workers=11;canal->buildingInputs->at(8).workers=12;
        canal->buildingInputs->at(8).operational=0;
        need(originalBuildingEmploymentStep(*canal)==OriginalBuildingUpdateBlocker::None&&
            canal->cityEmployment->rows[8].demand==4&&canal->cityEmployment->rows[5].demand==0&&
            canal->buildingInputs->at(7).employmentCategory==8&&canal->buildingInputs->at(8).employmentCategory==5&&
            canal->buildingInputs->at(7).workers==11&&canal->buildingInputs->at(8).workers==12,
            "canal and marker report employment categories and preserve workers in both allocation passes");
    }
    auto heap_lc=std::make_unique<OriginalBuildingUpdateContext>(ac); auto& lc=*heap_lc;lc.phase=23;lc.labor.emplace();lc.labor->sentiment=100;lc.labor->health=50;lc.labor->difficulty=0;lc.labor->wageBand=3;lc.labor->populationNotices=std::array<bool,10>{};
    lc.buildingInputs->at(7).distance=1;lc.buildingInputs->at(7).free=12;lc.buildingInputs->at(7).random=129;lc.populationTotal=10;lc.populationPeak=10;
    lc.roadEndpoints=std::array<int16_t,4>{3,4,5,6};lc.cropBase=229;lc.terrain=std::vector<uint32_t>(51984);lc.terrain->at(1144)=0x40;
    lc.figureCellHeads=std::vector<uint16_t>(51984);lc.figureServices.emplace();lc.figureServices->allocationSerial=37;lc.figureServices->randomFirst=1;lc.figureServices->randomSecond=2;
    lc.figureSpeechCounters=std::array<int32_t,359>{};lc.figureSpeechCounters->at(265)=7;lc.figureSpeechCounts=std::array<uint32_t,359>{};lc.figureSpeechCounts->at(265)=3;
    lc.freeFigureSlots={19,3};lc.crtRandom=123;lc.scenarioFigurePlacementCheck=false;lc.houseModelCapacity=std::map<int,int>{{2,22}};
    auto migrantHouse=taxHouse;migrantHouse.inputs=lc.buildingInputs->at(7);auto migrated=originalBuildingStateAfterUpdates(migrantHouse,lc,1);
    need(migrated.state&&migrated.context->allocatedFigures==std::vector<size_t>{19}&&migrated.context->freeFigureSlots==std::vector<size_t>{3}&&migrated.state->inputs.migrant==19,"migration uses supplied free queue and publishes reciprocal house link");
    const auto& immigrant=migrated.context->figures->at(19);
    need(immigrant.type==11&&immigrant.action==6&&immigrant.home==7&&immigrant.employmentAmount==6&&immigrant.counter==1&&immigrant.subtype==1&&immigrant.water==1&&immigrant.speed==0&&immigrant.allocationSerial==37,"immigrant constructor and caller writes preserve independent literal fields");
    need(migrated.context->labor->arrivals==6&&migrated.context->labor->unplaced==0&&migrated.context->labor->spacing==50&&migrated.state->inputs.residents==10&&migrated.context->figureCellHeads->at(1144)==19,"migration accounts attempted6 without changing residents before arrival");
    {auto dead=std::make_unique<OriginalBuildingUpdateContext>(lc);auto& h=dead->buildingInputs->at(7);h.alive=4;h.free=12;h.migrant=0;
        need(originalBuildingImmigration(*dead,6)&&dead->allocatedFigures.empty()&&dead->labor->arrivals==0&&dead->labor->unplaced==6&&h.migrant==0,
            "destroyed houses are absent from the live house registry and cannot receive immigrants");}
    {auto retained=std::make_unique<OriginalBuildingUpdateContext>(lc);auto& h=retained->buildingInputs->at(7);
        h.alive=4;h.residents=0;h.free=12;h.migrant=0;retained->houses.emplace();retained->houses->emplace(7,OriginalBuildingHouseCapacityInputs{});
        auto strict=std::make_unique<OriginalBuildingUpdateContext>(*retained);
        need(!originalBuildingImmigration(*strict,6),"strict immigration refuses an inactive house retained in the registry");
        retained->inactiveHouseRegistryHypothesis=true;
        need(originalBuildingImmigration(*retained,6)&&retained->labor->arrivals==6&&retained->labor->unplaced==0&&
            retained->allocatedFigures==std::vector<size_t>{19}&&h.migrant==19,
            "registered inactive house receives an attempted immigrant under the labeled hypothesis");}
    {auto cleanup=std::make_unique<OriginalBuildingUpdateContext>(lc);cleanup->houses.emplace();
        cleanup->houses->emplace(7,OriginalBuildingHouseCapacityInputs{});cleanup->disasters.emplace();
        auto tombstone=migrantHouse;tombstone.inputs.alive=4;
        need(originalBuildingLifecycleStep(tombstone,*cleanup)==OriginalBuildingUpdateBlocker::UnclosedPhase&&tombstone.inputs.alive==4,
            "strict lifecycle refuses unobserved house registry removal");
        cleanup->inactiveHouseRegistryHypothesis=true;
        need(originalBuildingLifecycleStep(tombstone,*cleanup)==OriginalBuildingUpdateBlocker::None&&
            tombstone.inputs.alive==0&&!cleanup->houses->count(7),
            "house lifecycle removes its registry entry when the tombstone becomes inactive");}
    {auto cleanup=std::make_unique<OriginalBuildingUpdateContext>(lc);cleanup->disasters.emplace();
        cleanup->goodsRecords=std::vector<OriginalBuildingGoodsRecord>(4);cleanup->buildingLinks.emplace();
        OriginalFigureBuildingLink mill;mill.type=53;mill.storagePolicy=2;cleanup->buildingLinks->emplace(7,mill);
        cleanup->goodsRecords->at(1)={7,1,{}};cleanup->goodsRecords->at(2)={7,1,{}};cleanup->goodsRecords->at(3)={8,1,{}};
        originalBuildingRepairDuplicateMillGoods(*cleanup,7);
        need(!cleanup->goodsRecords->at(1).alive&&cleanup->goodsRecords->at(2).alive&&cleanup->goodsRecords->at(3).alive,
            "legacy mill duplicate repair preserves its bound record and unrelated goods");
        auto tombstone=migrantHouse;tombstone.building.type=53;tombstone.inputs.alive=4;
        need(originalBuildingLifecycleStep(tombstone,*cleanup)==OriginalBuildingUpdateBlocker::None&&
            tombstone.inputs.alive==0&&!cleanup->goodsRecords->at(2).alive&&*cleanup->buildingLinks->at(7).storagePolicy==0&&cleanup->goodsRecords->at(3).alive,
            "destroyed mill releases its own Goods record on lifecycle removal");}
    need(migrated.context->figureSpeechChoices.at(19)==1&&migrated.context->figureSpeechCounters->at(265)==8&&migrated.context->crtRandom==123&&migrated.context->crtRandomCalls==0,"migrant speech rotation advances saved counter without separate CRT sound call");
    auto heap_chain=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& chain=*heap_chain;chain.figures->at(5).alive=1;chain.figures->at(5).type=11;chain.figures->at(5).cell=1144;chain.figureCellHeads->at(1144)=5;
    auto chained=originalBuildingStateAfterUpdates(migrantHouse,chain,1);
    need(chained.state&&chained.context->figureCellHeads->at(1144)==5&&chained.context->figures->at(5).next==19&&chained.context->figures->at(19).next==0,"migrant registration appends to existing same-cell list");
    {
        auto& debris=chain.figures->at(5);
        debris.type=1;debris.effectKind=1;debris.cell=1144-229;
        auto behindDebris=originalBuildingStateAfterUpdates(migrantHouse,chain,1);
        need(behindDebris.state&&behindDebris.context->figureCellHeads->at(1144)==5&&
             behindDebris.context->figures->at(5).next==19&&behindDebris.state->inputs.migrant==19,
             "immigration appends behind debris on its drawing cell");
        debris.effectKind=18;
        auto wrongCell=originalBuildingStateAfterUpdates(migrantHouse,chain,1);
        need(!wrongCell.state&&debris.next==0&&chain.freeFigureSlots.front()==19,
             "unrelated debris cell refuses the labor step without consuming the migrant slot");
    }
    auto heap_leaving=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& leaving=*heap_leaving;leaving.labor->sentiment=25;leaving.labor->outRemainder=3;leaving.populationTotal=200;leaving.populationPeak=200;
    auto leftHouse=originalBuildingStateAfterUpdates(migrantHouse,leaving,1);
    need(leftHouse.state&&leftHouse.state->inputs.residents==4&&leftHouse.context->populationTotal==194&&leftHouse.context->labor->lastPopulationDelta==-6&&leftHouse.context->labor->departures==6&&
        leftHouse.context->figures->at(19).type==12&&leftHouse.context->figures->at(19).employmentAmount==6,"emigration stores signed last arrival and population before allocating type12");
    {
        auto emptying=std::make_unique<OriginalBuildingUpdateContext>(leaving);
        auto lastFamily=migrantHouse;lastFamily.building.type=5;lastFamily.inputs.residents=6;
        emptying->buildings->at(7)=lastFamily.building;emptying->buildingInputs->at(7)=lastFamily.inputs;
        const auto vacant=originalBuildingStateAfterUpdates(lastFamily,*emptying,1);
        need(vacant.state&&vacant.state->building.type==3&&vacant.state->inputs.model==0&&
             vacant.state->inputs.residents==0&&vacant.context->buildingLinks->at(7).type==3&&
             vacant.context->buildingRedraws.count(7)&&vacant.context->figures->at(19).employmentAmount==6,
             "last emigrating family redraws the ordinary house as a vacant shelter");
    }
    auto heap_excess=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& excess=*heap_excess;excess.phase=24;excess.buildingInputs->at(7).free=-3;excess.labor->excessDepartureTotal=7;excess.figureSpeechCounts->at(254)=4;excess.figureSpeechCounters->at(254)=6;
    auto excessHouse=migrantHouse;excessHouse.inputs=excess.buildingInputs->at(7);auto overflow=originalBuildingStateAfterUpdates(excessHouse,excess,1);
    need(overflow.state&&overflow.state->inputs.residents==7&&overflow.context->populationTotal==7&&overflow.context->labor->excessDepartureTotal==10&&
        overflow.context->figures->at(19).type==13&&overflow.context->figures->at(19).employmentAmount==3&&overflow.context->figureSpeechChoices.at(19)==2,"overflow departure increments separate accounting total only after type13 allocation");
    excess.freeFigureSlots.clear();overflow=originalBuildingStateAfterUpdates(excessHouse,excess,1);
    need(overflow.state&&overflow.state->inputs.residents==7&&overflow.context->populationTotal==10&&overflow.context->labor->excessDepartureTotal==7,"overflow allocation exhaustion still trims house but preserves global population and departure total");
    auto heap_exhausted=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& exhausted=*heap_exhausted;exhausted.freeFigureSlots.clear();exhausted.figureSpeechCounters.reset();auto attempted=originalBuildingStateAfterUpdates(migrantHouse,exhausted,1);
    need(attempted.state&&attempted.context->allocatedFigures.empty()&&attempted.context->labor->arrivals==12&&attempted.state->inputs.migrant==0&&attempted.context->figureServices->allocationSerial==37,"allocation exhaustion counts attempted migrants without consuming constructor inputs");
    auto splitLabor=originalBuildingStateAfterUpdates(*migrated.state,*migrated.context,1);auto wholeLabor=originalBuildingStateAfterUpdates(migrantHouse,lc,2);
    need(splitLabor.state&&wholeLabor.state&&splitLabor.state->inputs.workers==wholeLabor.state->inputs.workers&&splitLabor.context->freeFigureSlots==wholeLabor.context->freeFigureSlots&&splitLabor.context->labor->arrivals==wholeLabor.context->labor->arrivals,"migration split horizon retains global allocation and employment state");
    auto heap_growing=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& growing=*heap_growing;growing.labor->inDelay=1;growing.labor->statisticsPending=0;growing.labor->health=62;growing.labor->populationSum=15;growing.labor->sampleCount=1;growing.populationTotal=100;
    growing.buildingInputs->emplace(6,growing.buildingInputs->at(7));growing.buildings->emplace(6,growing.buildings->at(7));growing.buildingLinks->emplace(6,growing.buildingLinks->at(7));
    growing.cycleTail.emplace();
    need(originalBuildingAnnualPrelude(growing)==OriginalBuildingUpdateBlocker::None&&growing.labor->statisticsPending==1,
         "annual prelude arms the population statistics consumed by phase 23");
    auto grown=originalBuildingStateAfterUpdates(migrantHouse,growing,1);
    need(grown.state&&grown.state->inputs.residents==12&&grown.state->inputs.free==10&&grown.context->populationTotal==102&&grown.context->labor->growthCursor==1&&grown.context->labor->statisticsPending==0&&grown.context->labor->averagePopulation==58,"pending population statistics grows index 1 of the zero-based house registry before sample average");
    growing.labor->growthCursor=99;auto growthWrapped=originalBuildingStateAfterUpdates(migrantHouse,growing,1);
    need(growthWrapped.state&&growthWrapped.state->inputs.residents==12&&growthWrapped.context->buildingInputs->at(6).residents==10&&growthWrapped.context->labor->growthCursor==1,"growth clamps the cursor and wraps to index 1 without visiting index 0");
    {
        auto loss=std::make_unique<OriginalBuildingUpdateContext>(growing);
        loss->labor->health=23;loss->labor->deathCursor=9;
        loss->houses.emplace();loss->houses->emplace(6,OriginalBuildingHouseCapacityInputs{});
        loss->houses->emplace(7,OriginalBuildingHouseCapacityInputs{});
        auto occupied=migrantHouse;occupied.inputs.houseInUse=1;
        loss->buildingInputs->at(7).houseInUse=1;
        auto annual=originalBuildingStateAfterUpdates(occupied,*loss,1);
        need(annual.state&&annual.state->inputs.residents==8&&annual.state->inputs.free==14&&
            annual.context->populationTotal==98&&annual.context->labor->averagePopulation==56&&
            annual.context->labor->deathCursor==1&&annual.context->labor->statisticsPending==0&&
            annual.context->buildingInputs->at(6).residents==10,
            "health 23 removes two percent through the wrapped housing cursor before the annual sample");
        loss->buildingInputs->at(7).houseInUse=0;loss->labor->deathCursor=0;
        need(originalBuildingAnnualPopulationLoss(*loss)&&*loss->populationTotal==100&&
            loss->labor->deathCursor==0,"a full scan without an accepting home leaves the population unchanged");
    }
    auto heap_broken=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& broken=*heap_broken;broken.figureSpeechCounters.reset();auto absent=originalBuildingStateAfterUpdates(migrantHouse,broken,1);
    need(!absent.state&&!absent.context&&lc.freeFigureSlots==std::vector<size_t>({19,3})&&lc.figureServices->allocationSerial==37,"missing speech provenance refuses migration without consuming caller queue or RNG");
    auto heap_storage=std::make_unique<OriginalBuildingUpdateContext>(ac); auto& storage=*heap_storage;storage.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(2);storage.goodsRecords->at(1).alive=1;storage.goodsRecords->at(1).owner=8;
    OriginalFigureBuildingLink mill;mill.type=53;mill.alive=1;mill.storage=std::vector<OriginalStorageCompartment>{{1,300,1000},{2,200,1000},{30,90,1000}};mill.storagePolicy=0;
    storage.buildingLinks->emplace(8,mill);storage.buildingInputs->emplace(8,OriginalBuildingUpdateInputs{});storage.goods->policies.resize(1);storage.storageRoadStatus->emplace(8,2);storage.poolRoadSelected->emplace(8,true);
    storage.goods->warehouse[1]=999;storage.goods->warehouse[35]=77;
    need(originalBuildingStorageStep(storage)==OriginalBuildingUpdateBlocker::None&&storage.goods->warehouse[1]==300&&storage.goods->warehouse[2]==200&&storage.goods->warehouse[30]==90&&storage.goods->warehouse[35]==77&&storage.buildingInputs->at(8).available==2,"storage resets29 counters and preserves high resources while using availability status2");
    need(originalBuildingFoodStep(storage)==OriginalBuildingUpdateBlocker::None&&storage.cityDerived->food==550&&storage.buildingInputs->at(8).available==1&&storage.foodCalls==1,"food rescan overwrites Mill availability with adjacent-road bool and adds house plus nine foods");
    {auto station=std::make_unique<OriginalBuildingUpdateContext>(storage);
        station->goodsRecords->push_back({});station->goodsRecords->at(2).alive=1;station->goodsRecords->at(2).owner=9;
        auto b=mill;b.type=58;b.storagePolicy=1;b.storage=std::vector<OriginalStorageCompartment>{{25,100,400}};
        station->buildingLinks->emplace(9,b);station->buildingInputs->emplace(9,OriginalBuildingUpdateInputs{});
        OriginalBuildingFootprint f;f.slot=9;f.type=58;station->buildings->emplace(9,f);
        station->goods->policies.resize(2);station->goods->policies[1].trade[25]=5;station->poolRoadSelected->emplace(9,true);
        need(originalBuildingStorageStep(*station)==OriginalBuildingUpdateBlocker::CityPhase,"legacy station without road cache refuses accounting");
        originalBuildingRepairPlayerStationRoad(*station,9);
        need(originalBuildingStorageStep(*station)==OriginalBuildingUpdateBlocker::None&&station->storageRoadStatus->at(9)==1&&station->goods->trade5[25]==100,
             "restored player station uses saved road selection and accounts its cargo");
        station->poolRoadSelected->at(9)=false;originalBuildingRepairPlayerStationRoad(*station,9);
        need(station->storageRoadStatus->at(9)==1,"station repair preserves an existing checkpoint status");
        station->storageRoadStatus->erase(9);originalBuildingRepairPlayerStationRoad(*station,9);
        need(station->storageRoadStatus->at(9)==0&&originalBuildingStorageStep(*station)==OriginalBuildingUpdateBlocker::None&&station->goods->trade5[25]==0,
             "unconnected station is retained without inventing a road or cargo availability");}
    auto savedInputs=population;savedInputs.resize(14000);const auto saved32=[&](size_t at,uint32_t v){for(unsigned k=0;k<4;++k)savedInputs.at(at+k)=uint8_t(v>>(8*k));};
    saved32(anchor-180,1234);saved32(9770,71);saved32(9774,0xfffffffd);savedInputs[anchor-28+2]=0x34;savedInputs[anchor-28+3]=0x12;savedInputs[anchor-28+632]=2;savedInputs[anchor-28+905]=0x34;savedInputs[anchor-28+906]=0x12;savedInputs[anchor+1433]=1;saved32(anchor+1452,2);
    auto heap_restoredCity=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& restoredCity=*heap_restoredCity;
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.elapsedYears==1234&&restoredCity.scenarioStartYears==0x1234&&restoredCity.engineRegion==2&&restoredCity.academyPaperEnabled==0x1234,"saved city years and animal region use literal outer and Scenario6 wire offsets");
    need(restoredCity.labor->excessDepartureTotal==71&&restoredCity.labor->lastPopulationDelta==-3,"saved departure total and signed last arrival retain distinct adjacent Population7 words");
    {auto flags=savedInputs;flags[anchor-12287+9984+8]=7;flags[anchor-12287+9994+15]=9;
        auto flagCity=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks));
        need(originalBuildingSavedCityContext(flags,anchor,*flagCity)&&flagCity->warehouseFoodFlags->at(8)==7&&
             flagCity->warehouseResourceFlags->at(15)==9,"warehouse availability arrays restore separate Population7 wire spans");}
    {auto ledgerData=savedInputs;const auto put=[&](size_t wire,uint32_t v){for(unsigned n=0;n<4;++n)ledgerData.at(anchor-12287+wire+n)=uint8_t(v>>(8*n));};
        const std::array<size_t,9> wires{12027,11440,11061,10498,11400,11161,10534,10514,10506};
        for(size_t n=0;n<wires.size();++n)put(wires[n],uint32_t(n+1));auto heap_ledgerCity=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& ledgerCity=*heap_ledgerCity;
        need(originalBuildingSavedCityContext(ledgerData,anchor,ledgerCity)&&ledgerCity.accounting->buckets&&
            ledgerCity.accounting->buckets->exports==4&&ledgerCity.accounting->buckets->imports==9&&
            ledgerCity.accounting->buckets->tribute==1&&ledgerCity.accounting->incomeOther==10&&ledgerCity.accounting->expensesOther==35,
            "saved annual finance buckets remain distinct while forecasts retain their aggregate totals");}
    {auto historyData=savedInputs;const auto put=[&](size_t wire,uint32_t v){for(unsigned n=0;n<4;++n)historyData.at(anchor-12287+wire+n)=uint8_t(v>>(8*n));};
        put(58+4*2399,17);put(9658,2399);put(9662,31);
        auto heap_historyCity=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& historyCity=*heap_historyCity;
        need(originalBuildingSavedCityContext(historyData,anchor,historyCity)&&historyCity.cycleTail->populationHistory->values[2399]==17&&
             historyCity.cycleTail->populationHistory->cursor==2399&&historyCity.cycleTail->populationHistory->count==31,
             "population history binds the saved ring and its distinct cursor and count");
        historyCity.populationTotal=321;
        need(originalBuildingMonthlyPopulationHistory(historyCity)==OriginalBuildingUpdateBlocker::None&&
             historyCity.cycleTail->populationHistory->values[2399]==321&&historyCity.cycleTail->populationHistory->cursor==0&&
             historyCity.cycleTail->populationHistory->count==32,"monthly population history wraps its saved ring");}
    auto heap_availability=std::make_unique<OriginalBuildingUpdateContext>(ec); auto& availability=*heap_availability;availability.empireProduction=std::array<bool,36>{};availability.unavailableResources=std::array<int16_t,36>{};
    availability.buildings->at(7).type=192;availability.buildings->at(8).type=193;availability.buildings->at(9).type=194;
    availability.empireProduction->at(3)=true;
    need(originalBuildingUnavailableStep(availability)==OriginalBuildingUpdateBlocker::None&&availability.buildingUnavailable->at(7)&&!availability.buildingUnavailable->at(8)&&!availability.buildingUnavailable->at(9),"CropHold employment checks Empire production while CropField bypasses unavailable resource table");
    availability.unavailableResources->at(3)=1;availability.empireProduction->at(19)=true;
    need(originalBuildingUnavailableStep(availability)==OriginalBuildingUpdateBlocker::None&&!availability.buildingUnavailable->at(7)&&availability.buildingUnavailable->at(8),"single and multiple CropHold production predicates use independent19 and food lists");
    auto market=field().building;market.type=59;market.x=20;market.y=20;market.imageInputs->gridIndex=4580;market.imageInputs->marketOrientation=0;
    OriginalBuildingRoadInputs marketRoad;marketRoad.distance.resize(51984);marketRoad.networks.resize(51984);marketRoad.distance[5264]=17;marketRoad.networks[5264]=4;
    auto entrance=originalBuildingMarketRoadAccess(market,marketRoad);
    need(entrance&&entrance->distance==17&&entrance->x==20&&entrance->y==23&&entrance->network==4,"Market orientation0 uses descriptor entrance at origin plus684");
    market.imageInputs->marketOrientation=1;marketRoad.distance[4583]=23;marketRoad.networks[4583]=6;entrance=originalBuildingMarketRoadAccess(market,marketRoad);
    need(entrance&&entrance->distance==23&&entrance->x==23&&entrance->y==20,"Market orientation1 uses descriptor entrance at origin plus3");
    OriginalBuildingProfile multipart;market.imageInputs->marketStalls[0]=8;multipart.footprints.push_back(market);auto stall=field().building;stall.type=62;stall.slot=8;
    auto parentRoad=originalBuildingMultipartRoadAccess(stall,multipart,marketRoad,7);
    need(parentRoad&&parentRoad->distance==23&&!parentRoad->network,"Stall copies registered Market road fields and does not dispatch network setter");
    need(!originalBuildingMultipartRoadAccess(stall,multipart,marketRoad,6)&&!originalBuildingMultipartRoadAccess(stall,multipart,marketRoad),"Stall requires saved reciprocal parent to match framed Market child table");
    multipart.footprints[0].slot=9;need(!originalBuildingMultipartRoadAccess(stall,multipart,marketRoad,9),"Stall refuses parent after its own registered slot");
    auto heap_resource=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& resource=*heap_resource;resource.activeSide=4;resource.cropBase=112*229;
    resource.terrain=std::vector<uint32_t>(51984);resource.figureServices.emplace();resource.buildings.emplace();resource.buildingInputs.emplace();
    resource.resourceGrowth.emplace();auto& growth=*resource.resourceGrowth;growth.surface.image.assign(51984,999);
    growth.surface.feature.resize(51984);growth.surface.randomByte.resize(51984);growth.surface.roadDistance.resize(51984);growth.owners.resize(51984);
    growth.imageBases={{0x620,1000},{0x624,2000},{0x625,3000},{0x627,4000}};
    const auto rows=originalBuildingResourceRows(4,112*229);
    need(rows&&rows->at(0)==std::pair<uint32_t,uint32_t>{112*229+1,2}&&rows->at(1).second==4&&rows->at(2).second==4&&rows->at(3).second==2,"resource diamond preserves two full middle rows and top offset");
    const size_t tree=rows->at(1).first,reed=tree+1,farm=tree+2,owned=tree+3;
    resource.terrain->at(tree)=1;resource.terrain->at(reed)=0x40000;resource.terrain->at(farm)=0x80;resource.terrain->at(owned)=1;
    growth.surface.roadDistance[tree]=253;growth.surface.roadDistance[reed]=230;growth.surface.roadDistance[farm]=250;
    growth.surface.feature[tree]=2;growth.surface.randomByte[tree]=10;growth.owners[owned]=7;
    auto heap_seededResource=std::make_unique<OriginalBuildingUpdateContext>(resource); auto& seededResource=*heap_seededResource;seededResource.figureServices->randomFirst=1;seededResource.figureServices->randomSecond=2;
    need(originalBuildingResourceGrowthStep(seededResource)==OriginalBuildingUpdateBlocker::None&&seededResource.figureServices->randomFirst==32769&&seededResource.figureServices->randomSecond==65538&&seededResource.resourceGrowth->surface.roadDistance[owned]==5,"resource positive engine RNG advances all four draws in scan order");
    need(originalBuildingResourceGrowthStep(resource)==OriginalBuildingUpdateBlocker::None,"resource positive growth closes all three masks without process clocks");
    need(growth.surface.roadDistance[tree]==255&&growth.surface.roadDistance[reed]==255&&growth.surface.roadDistance[farm]==255&&growth.surface.roadDistance[owned]==4,"resource unsigned byte overflow saturates at255 and grows owned cells");
    auto heap_sharedImage=std::make_unique<OriginalBuildingUpdateContext>(resource); auto& sharedImage=*heap_sharedImage;sharedImage.resourceGrowth->surface.roadDistance[tree]=253;sharedImage.irrigation.emplace();sharedImage.irrigation->image.assign(51984,777);
    need(originalBuildingResourceGrowthStep(sharedImage)==OriginalBuildingUpdateBlocker::None&&sharedImage.resourceGrowth->surface.image[farm]==777&&sharedImage.irrigation->image[tree]==3001,"resource image writes preserve prior irrigation surface and publish shared grid");
    need(growth.randomCalls==4&&growth.changed==4&&growth.imageWrites==2&&growth.surface.image[tree]==3001&&growth.surface.image[reed]==1000&&growth.surface.image[farm]==999&&growth.surface.image[owned]==999,"resource RNG precedes owner and farm image gates with explicit table offsets");
    need(growth.flags==std::array<uint8_t,6>{0,1,0,1,0,1},"resource resets six presence and routing flags before ordered scan");
    auto heap_orderedResource=std::make_unique<OriginalBuildingUpdateContext>(resource); auto& orderedResource=*heap_orderedResource;orderedResource.phase=20;auto resourceState=field();resourceState.inputs.output=0;
    orderedResource.buildingInputs->emplace(7,resourceState.inputs);orderedResource.buildings->emplace(7,resourceState.building);
    const auto resourceTick=originalBuildingStateAfterUpdates(resourceState,orderedResource,1);
    need(resourceTick.state&&resourceTick.context->resourceGrowth->calls==2&&resourceTick.context->phase==21,"phase20 invokes terrain growth after production through additive public API");
    resource.terrain->at(owned)=0;need(originalBuildingResourceGrowthStep(resource)==OriginalBuildingUpdateBlocker::None&&growth.randomCalls==4&&growth.changed==0&&growth.matureTrees==std::vector<uint32_t>{uint32_t(tree)}&&growth.matureReeds==std::vector<uint32_t>{uint32_t(reed)},"mature resources collect ordered candidates without RNG or image writes");
    {auto timber=std::make_unique<OriginalBuildingUpdateContext>(resource);auto& t=*timber;
        auto mill=field();mill.building.type=38;mill.inputs.alive=1;mill.inputs.workers=8;mill.inputs.roadX=0;mill.inputs.roadY=1;
        t.buildings->emplace(7,mill.building);t.buildingInputs->emplace(7,mill.inputs);
        t.movement.emplace();t.movement->fullMovementMasks=true;t.movement->cells.assign(51984,0);
        need(originalBuildingResourceGrowthStep(t)==OriginalBuildingUpdateBlocker::None&&t.resourceGrowth->flags[0]==1,
             "staffed lumber mill sees a mature tree on its road cell");
        t.buildingInputs->at(7).roadX=2;
        need(originalBuildingResourceGrowthStep(t)==OriginalBuildingUpdateBlocker::None&&t.resourceGrowth->flags[0]==0,
             "disconnected mature trees do not set the timber availability flag");
    }
    {
        OriginalBuildingUpdateContext tax(OriginalBuildingUpdateScope::AdmittedTicks,true);
        tax.accounting.emplace();tax.accounting->buckets.emplace();tax.accounting->taxRate=9;tax.treasury=100;
        tax.houseModels.emplace();tax.houseModels->operator[](0).fill(0);tax.houseModels->at(0)[18]=10;
        tax.employmentModel=OriginalBuildingEmployment{{209,40}};tax.desirability=std::vector<int8_t>(51984);
        auto h=house;h.inputs.alive=1;h.inputs.residents=10;h.inputs.model=0;h.inputs.byte52=50;h.inputs.house.emplace();h.inputs.house->fill(0);h.building.imageInputs.emplace();h.building.imageInputs->gridIndex=10;
        auto admin=field();admin.building.type=209;admin.building.slot=8;admin.inputs.alive=1;admin.inputs.workers=40;
        tax.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,h.building},{8,admin.building}};
        tax.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,h.inputs},{8,admin.inputs}};
        need(originalBuildingMonthlyTaxes(tax)==OriginalBuildingUpdateBlocker::None&&*tax.treasury==109&&tax.accounting->taxReceived==9&&
             detail::u32(tax.buildingInputs->at(7).house->data()+57)==90000,"staffed administrative city credits only visited house tax and retains fractional accumulator");
        tax.buildingInputs->at(8).workers=10;need(originalBuildingMonthlyTaxes(tax)==OriginalBuildingUpdateBlocker::None&&*tax.treasury==114&&
             tax.accounting->taxReceived==14&&tax.accounting->buckets->taxScratchA==5,"quarter staffing pays half and records the uncollected portion");
    }
    auto heap_hook=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& hook=*heap_hook;hook.phase=31;auto ordinary=house;ordinary.building.type=5;
    auto houseHook=originalBuildingStateAfterUpdates(ordinary,hook,1);need(houseHook.state&&houseHook.virtual20Calls==1,"ordinary house hook exits518D90 before road or wall-clock inputs");
    auto well=field();well.building.type=72;well.inputs.industry.reset();well.inputs.operational=100;well.inputs.workers=8;well.inputs.spawnCounter=1;
    hook.figures=std::vector<OriginalFigure>(2000);hook.walkersDisabled=false;hook.poolRoadSelected=std::map<size_t,bool>{{7,true}};hook.employmentModel=OriginalBuildingEmployment{{72,8}};
    {
        auto elite=ordinary;elite.building.type=11;elite.inputs.house.emplace();elite.inputs.spawnCounter=39;
        need(originalBuildingEmploymentCategory(11)==-1&&originalBuildingHookStep(elite,hook)==OriginalBuildingUpdateBlocker::None&&
             elite.inputs.spawnCounter==40,"elite lot is outside employment and reaches its walker threshold");
        need(originalBuildingHookStep(elite,hook)==OriginalBuildingUpdateBlocker::None&&elite.inputs.spawnCounter==41,
             "empty elite house service byte keeps the counter and allocates no walker");
        elite.inputs.house->at(0x2e - 1 - 4)=1;
        need(originalBuildingHookStep(elite,hook)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "served elite house reaches the separate walker allocation");
    }
    auto wellHook=originalBuildingStateAfterUpdates(well,hook,1);need(!wellHook.state&&wellHook.blocker==OriginalBuildingUpdateBlocker::BuildingVirtual20,"Well strict counter greater than1 refuses positive allocation atomically");
    well.inputs.spawnCounter=0;wellHook=originalBuildingStateAfterUpdates(well,hook,1);need(wellHook.state&&wellHook.state->inputs.spawnCounter==1,"Well exact counter boundary advances without premature allocation");
    well.inputs.primaryFigure=13;hook.figures->at(13).alive=1;hook.figures->at(13).type=28;hook.figures->at(13).owner=7;hook.walkersDisabled.reset();hook.employmentModel.reset();
    wellHook=originalBuildingStateAfterUpdates(well,hook,1);need(wellHook.state&&wellHook.state->inputs.spawnCounter==0&&wellHook.state->inputs.primaryFigure==13,"valid Well reciprocal worker bypasses disabled staffing and counter inputs");
    hook.figures->at(13).owner=8;hook.walkersDisabled=true;wellHook=originalBuildingStateAfterUpdates(well,hook,1);need(wellHook.state&&wellHook.state->inputs.primaryFigure==0,"stale Well figure link clears before walkers-disabled early return");
    std::vector<uint8_t> hookBytes(original_save19::buildingDisabled+269);const size_t hookAt=original_save19::criminalCount+20;
    hookBytes[hookAt]=7;hookBytes[hookAt-4]=99;hookBytes[original_save19::buildingDisabled+172]=1;
    auto heap_restoredHook=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& restoredHook=*heap_restoredHook;
    need(originalBuildingSavedHookContext(hookBytes,0,restoredHook)&&restoredHook.buildingHookCountdown==7&&restoredHook.walkersDisabled==true,"hook countdown SAV position follows four independent criminal-adjacent dwords");
    auto heap_preamble=std::make_unique<OriginalBuildingUpdateContext>(hook); auto& preamble=*heap_preamble;preamble.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,well.building}};preamble.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,well.inputs}};
    preamble.buildingInputs->at(7).hookIndustry.emplace();preamble.buildingInputs->at(7).hookIndustry->at(0x5c-4)=255;
    preamble.buildingHookCountdown=2;preamble.highestBuildingSlot=7;preamble.figures->at(13).type=57;preamble.figures->at(13).owner=7;
    need(originalBuildingHookPreamble(preamble)==OriginalBuildingUpdateBlocker::None&&preamble.buildingHookCountdown==1&&preamble.buildingInputs->at(7).hookIndustry->at(0x5c-4)==0,"hook preamble decrements saved countdown and wraps serialized delivery count byte");
    preamble.buildings->at(7).type=52;
    auto& firstCourier=preamble.figures->at(13);firstCourier.action=6;firstCourier.hidden=0;
    auto& excessCourier=preamble.figures->at(14);excessCourier=firstCourier;excessCourier.slot=14;
    need(originalBuildingHookPreamble(preamble)==OriginalBuildingUpdateBlocker::None&&
         preamble.buildingInputs->at(7).hookIndustry->at(0x5c-4)==2&&
         firstCourier.action==6&&!firstCourier.hidden&&excessCourier.action==4&&excessCourier.hidden,
         "guild recount keeps its first courier and retires the excess courier in slot order");
    excessCourier.alive=0;
    need(originalBuildingHookPreamble(preamble)==OriginalBuildingUpdateBlocker::None&&
         preamble.buildingInputs->at(7).hookIndustry->at(0x5c-4)==1,"next guild pass clears the previous courier count");

    auto hunter=field();hunter.building.type=33;hunter.inputs.industry.reset();hunter.inputs.workers=8;hunter.inputs.operational=100;
    auto heap_hunting=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& hunting=*heap_hunting;hunting.phase=31;hunting.poolRoadSelected=std::map<size_t,bool>{{7,true}};hunting.employmentModel=OriginalBuildingEmployment{{33,8}};
    const auto hunterCounter=originalBuildingStateAfterUpdates(hunter,hunting,1);
    need(hunterCounter.state&&hunterCounter.state->inputs.spawnCounter==1,"Hunter hook counter1 closes before its strict greater-than1 allocation branch");
    hunter.inputs.spawnCounter=1;const auto hunterAllocate=originalBuildingStateAfterUpdates(hunter,hunting,1);
    need(!hunterAllocate.state&&hunterAllocate.blocker==OriginalBuildingUpdateBlocker::BuildingVirtual20,"Hunter positive allocation retains exact hook refusal");
    auto heap_trading=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& trading=*heap_trading;trading.phase=32;trading.trade.emplace();trading.statistics.emplace();trading.statistics->currentFaction=0;
    trading.statistics->religionBonusEnabled=false;trading.figures=std::vector<OriginalFigure>(2000);trading.buildings.emplace();trading.buildingInputs.emplace();
    auto& partner=trading.trade->partners[1];partner.alive=1;partner.kind=2;partner.faction=1;partner.enabled=1;partner.buys[0]=3;partner.quota[3]=12;partner.timer=4;
    trading.trade->counters={7,8,2,-3};
    need(originalBuildingTradeStep(trading)==OriginalBuildingUpdateBlocker::None&&partner.timer==3&&trading.trade->counters==std::array<int16_t,4>{0,1,1,0},"active saved trade quota decrements dispatch timer after resetting and saturating four counters");
    partner.blocked=4;need(originalBuildingTradeStep(trading)==OriginalBuildingUpdateBlocker::None&&partner.timer==3&&trading.trade->eligible==0,"saved trade bit4 blocks before quota and timer writes");
    partner.blocked=0;partner.traders[0]=12;trading.figures->at(12).alive=1;
    need(originalBuildingTradeStep(trading)==OriginalBuildingUpdateBlocker::None&&partner.timer==3,"occupied trader link prevents dispatch timer decrement");
    partner.traders[0]=0;partner.timer=0;trading.trade->dispatchDelay=std::array<int32_t,2>{11,19};
    need(originalBuildingTradeStep(trading)==OriginalBuildingUpdateBlocker::None&&partner.timer==19,"land trade expired timer reads explicit process service delay before searching building registry");
    trading.trade->dispatchDelay.reset();partner.timer=0;
    need(originalBuildingTradeStep(trading)==OriginalBuildingUpdateBlocker::None&&partner.timer==4,"trade timer expiry uses the 5DBC60 land delay when no service value was supplied");
    {
        auto city=std::make_unique<OriginalBuildingUpdateContext>(trading);
        auto canal=field(83);canal.inputs.alive=1;canal.inputs.model=0;canal.inputs.identity=7;
        city->buildings->emplace(7,canal.building);city->buildingInputs->emplace(7,canal.inputs);
        city->monumentDefinitions.emplace();city->monumentDefinitions->emplace(83,std::vector<int8_t>{9});
        city->monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{7,83,1,0,7,0,0}};
        need(originalBuildingTradeStep(*city)==OriginalBuildingUpdateBlocker::None,
             "the trade pass ends without a completion notice for an unfinished canal");
        OriginalScenarioGoal goal{OriginalScenarioGoal::Kind::Monument,83,1,1};
        bool satisfied=true;
        need(originalBuildingMonumentGoalResult(*city,goal,satisfied,6)==OriginalBuildingUpdateBlocker::MonumentConstruction,
             "a waiting queue for a different main cannot decide the canal goal");
        need(originalBuildingMonumentGoalResult(*city,goal,satisfied,7)==OriginalBuildingUpdateBlocker::None &&
             !satisfied && goal.current==0,"the queued phase-zero canal clears the saved goal flag");
        city->monumentRegistry->at(0).phase=1;
        need(originalBuildingMonumentGoalResult(*city,goal,satisfied,7)==OriginalBuildingUpdateBlocker::None &&
             !satisfied && goal.current==0, "tracked partial progress is scored and remains below completion");
        city->monumentRegistry->at(0).phase=4;
        need(originalBuildingTradeStep(*city)==OriginalBuildingUpdateBlocker::Trade,
             "a finished state-one canal still requires the completion callback");
        city->monumentRegistry->at(0).completionAnnounced=false;
        city->buildingInputs->at(7).laborDisabled=1;
        bool notice=false;
        auto& gods=city->religion.emplace();gods.scenarioEnabled[0]=gods.scenarioEnabled[6]=1;
        for(size_t group=0;group<4;++group){
            gods.worship[group].enabled=true;
            for(size_t n=0;n<3;++n)gods.worship[group].entries[n]={-50,100,1,int(group*3+n),-5};
        }
        need(originalBuildingTradeStep(*city,&notice)==OriginalBuildingUpdateBlocker::None&&notice&&
             city->monumentRegistry->at(0).completionAnnounced==true&&city->buildingInputs->at(7).laborDisabled==0&&
             city->notificationEffects.back()==224&&gods.worship[0].entries[0].value==100&&
             gods.worship[2].entries[0].value==100&&gods.worship[3].entries[2].value==-5,
             "the first completed canal sets its saved notice flag and rewards enabled deities 0 and 6");
        const auto notices=city->notificationEffects.size();notice=false;
        gods.worship[0].entries[0].value=-2;gods.worship[2].entries[0].value=71;
        need(originalBuildingTradeStep(*city,&notice)==OriginalBuildingUpdateBlocker::None&&!notice&&
             city->notificationEffects.size()==notices&&gods.worship[0].entries[0].value==0&&
             gods.worship[2].entries[0].value==71,"later scans floor negative favor without repeating the completion notice");
        city->buildingInputs->at(7).alive=3;
        need(originalBuildingTradeStep(*city)==OriginalBuildingUpdateBlocker::None,
             "the monument completion notification examines only state one");
        city->buildings->at(7).type=82;
        city->buildingInputs->at(7).alive=1;
        city->monumentDefinitions->emplace(82,std::vector<int8_t>{9});
        auto& palace=city->monumentRegistry->at(0);
        palace.type=82;palace.completionAnnounced=false;
        gods.scenarioEnabled.fill(1);
        for(auto& group:gods.worship)for(auto& deity:group.entries)deity.value=-5;
        need(originalBuildingTradeStep(*city,&notice)==OriginalBuildingUpdateBlocker::None&&notice&&
             palace.completionAnnounced==true&&city->notificationEffects.size()==notices+1&&
             gods.worship[0].entries[2].value==100&&gods.worship[1].entries[1].value==100&&
             gods.worship[2].entries[2].value==100&&gods.worship[0].entries[0].value==-5,
             "the palace completion scan rewards deities 2, 4 and 8 and posts the notice once");
    }
    std::vector<uint8_t> tradeBytes(13000);tradeBytes[0]=7;tradeBytes[11091]=9;tradeBytes[11093]=8;tradeBytes[11095]=7;tradeBytes[11097]=6;tradeBytes[11090]=99;
    need(originalBuildingSavedTradeContext(tradeBytes,12287,trading)&&trading.trade->counters==std::array<int16_t,4>{9,8,7,6},"nested Population7 trade shorts use four literal offsets and skip neighboring byte");
    tradeBytes[0]=6;need(!originalBuildingSavedTradeContext(tradeBytes,12287,trading),"trade globals reject wrong nested Population version");
    partner.timer=0;trading.trade->dispatchDelay=std::array<int32_t,2>{11,19};auto station=field();station.building.type=58;station.inputs.model=1;
    trading.buildings->emplace(7,station.building);trading.buildingInputs->emplace(7,station.inputs);trading.trade->counters[3]=0;
    const auto tradeRefusal=originalBuildingStateAfterUpdates(station,trading,1);
    need(!tradeRefusal.state&&!tradeRefusal.context&&tradeRefusal.blocker==OriginalBuildingUpdateBlocker::Trade&&partner.timer==0,"positive trader creation refuses atomically after tentative timer service");
    auto heap_caravan=std::make_unique<OriginalBuildingUpdateContext>(trading); auto& caravan=*heap_caravan;caravan.landTraderDispatch=true;caravan.roadEndpoints=std::array<int16_t,4>{3,4,5,6};caravan.cropBase=229;
    caravan.scenarioFigurePlacementCheck=false;caravan.figureCellHeads=std::vector<uint16_t>(51984);caravan.figureStationary.emplace();
    caravan.figureServices.emplace();caravan.figureServices->allocationSerial=20;caravan.figureServices->randomHistory.emplace();
    caravan.figureServices->traderLedgers.emplace();caravan.figureServices->traderLedgerCursor=99;
    caravan.figureServices->traderLedgers->at(99).soldGoods[24]=4;
    caravan.figureSpeechCounters=std::array<int32_t,359>{};caravan.figureSpeechCounts=std::array<uint32_t,359>{};caravan.figureSpeechCounts->at(262)=3;
    caravan.freeFigureSlots={19,18,17};caravan.buildingInputs->at(7).identity=7;
    {auto unknown=std::make_unique<OriginalBuildingUpdateContext>(caravan);unknown->figureServices->traderLedgerCursor.reset();
     need(!originalBuildingAllocateService(*unknown,45,1,3,4,0)&&unknown->freeFigureSlots==caravan.freeFigureSlots,
          "unknown trader ledger cursor refuses before consuming a figure slot");}
    {auto sea=std::make_unique<OriginalBuildingUpdateContext>(caravan);
        sea->buildings->at(7).type=56;sea->trade->partners[1].sea=1;
        sea->trade->seaEntry=std::array<int16_t,2>{4,5};sea->trade->counters[2]=0;sea->figureSpeechCounts->at(261)=3;
        need(originalBuildingTradeStep(*sea)==OriginalBuildingUpdateBlocker::None&&
             sea->trade->partners[1].traders[0]==19&&sea->trade->partners[1].timer==11&&
             sea->figures->at(19).type==46&&sea->figures->at(19).delivery==7&&
             sea->figures->at(19).x==4&&sea->figures->at(19).y==5&&sea->figures->at(19).counter==10&&
             sea->figures->at(19).traderLedgerIndex==99&&sea->freeFigureSlots==std::vector<size_t>{18,17},
             "sea dispatch allocates one ship and ledger at the Scenario6 sea entrance");
    }
    need(originalBuildingTradeStep(caravan)==OriginalBuildingUpdateBlocker::None&&caravan.trade->partners[1].traders[0]==19&&
         caravan.figures->at(19).type==45&&caravan.figures->at(19).delivery==7&&caravan.figures->at(19).faction==1&&
         caravan.figures->at(19).counter==10&&caravan.figures->at(19).traderLedgerIndex==99&&
         caravan.figureServices->traderLedgerCursor==0&&caravan.figureServices->traderLedgers->at(99).soldGoods[24]==0&&
         caravan.figures->at(19).follower==18&&caravan.figures->at(18).leaderLink==19&&
         caravan.figures->at(18).follower==17&&caravan.figures->at(17).leaderLink==18&&caravan.figures->at(17).type==47,
         "land dispatch allocates its merchant and two reciprocal followers at the entrance");
    auto heap_totals=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& totals=*heap_totals;totals.phase=33;totals.figures=std::vector<OriginalFigure>(2000);totals.employmentModel=OriginalBuildingEmployment{{194,0},{71,0}};
    auto totalCrop=field();totalCrop.inputs.workers=2;totalCrop.inputs.migrant=12;totals.figures->at(12).alive=1;totals.figures->at(12).delivery=7;totals.figures->at(12).home=99;
    auto totalHouse=house;totalHouse.building.slot=8;totalHouse.inputs.identity=8;totalHouse.inputs.houseInUse=1;totalHouse.inputs.residents=4;
    auto music=field();music.building.type=71;music.building.slot=9;music.inputs.identity=9;music.inputs.hookIndustry.emplace();music.inputs.hookIndustry->at(0x5d-4)=2;music.inputs.hookIndustry->at(0x5f-4)=1;
    totals.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,totalCrop.building},{8,totalHouse.building},{9,music.building}};
    totals.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,totalCrop.inputs},{8,totalHouse.inputs},{9,music.inputs}};
    totals.buildingTotals.emplace();totals.buildingTotals->producers.fill(9);totals.buildingTotals->staffedProducers.fill(8);totals.serviceCoverage=std::array<int32_t,11>{};totals.serviceCoverage->fill(73);
    need(originalBuildingTotalsStep(totals)==OriginalBuildingUpdateBlocker::None&&totals.buildingTotals->total[194]==1&&totals.buildingTotals->staffed[194]==0&&totals.buildingTotals->producers[19]==1&&totals.buildingTotals->staffedProducers[19]==1&&totals.buildingTotals->total[5]==1&&totals.buildingTotals->staffed[5]==1,"phase33 counts type and crop resource independently of model workforce");
    need(totals.buildingInputs->at(7).migrant==12&&totals.buildingTotals->producers[30]==9&&totals.serviceCoverage->at(0)==73&&totals.buildingInputs->at(9).hookIndustry->at(0x5c-4)==2&&totals.buildingInputs->at(9).hookIndustry->at(0x5d-4)==1,"totals preserves high resource rows and coverage and validates figure delivery link rather than home");
    totals.figures->at(12).delivery=8;need(originalBuildingTotalsStep(totals)==OriginalBuildingUpdateBlocker::None&&totals.buildingInputs->at(7).migrant==0,"phase33 clears mismatched reciprocal delivery link");
    auto aggregate=house.inputs;aggregate.house->fill(0);for(unsigned wire:{41u,42u,43u,44u,45u,49u,51u})aggregate.house->at(wire-4)=1;aggregate.house->at(53-4)=90;
    originalBuildingAggregateHouseServices(aggregate);
    need(aggregate.house->at(55-4)==100&&aggregate.house->at(54-4)==99&&aggregate.house->at(53-4)==90,"House1 aggregation writes literal service55 religion54 and preserves entertainment53");
    aggregate.house->at(51-4)=0;aggregate.house->at(53-4)=29;originalBuildingAggregateHouseServices(aggregate);
    need(aggregate.house->at(55-4)==60,"house service aggregate uses lower water band and strict entertainment30 boundary");
    std::string modelFixture="BUILDING MODS\n";
    for(unsigned row=0;row<5;++row){modelFixture+="{,";for(unsigned col=0;col<13;++col)modelFixture+=std::to_string(row==2?150:100)+",";modelFixture+="}\n";}
    modelFixture+="ALL BUILDINGS\n";
    for(unsigned row=0;row<269;++row){modelFixture+="{,";for(unsigned col=0;col<13;++col)modelFixture+=std::to_string(col==1?-3:int(col))+",";modelFixture+="}\n";}modelFixture+="HOUSE MODS\n";
    const auto adjusted=originalBuildingModels(modelFixture,2);
    need(adjusted&&adjusted->size()==269&&adjusted->at(268)[1]==-4&&adjusted->at(0)[5]==7,"building model difficulty multiplies thirteen independent columns with signed truncation");
    need(!originalBuildingModels(modelFixture,5)&&!originalBuildingModels(modelFixture.substr(0,modelFixture.find("HOUSE MODS")),2),"building model requires selected difficulty and complete section framing");
    need(originalBuildingInfluenceRing(1,1)==std::vector<std::pair<int,int>>{{-1,-1},{0,-1},{1,-1},{-1,0},{1,0},{-1,1},{0,1},{1,1}}&&originalBuildingInfluenceRing(2,1).front()==std::pair<int,int>{0,-1}&&originalBuildingInfluenceRing(2,2).size()==20,"desirability size1 row order and larger clockwise ring match independent generators");
    auto heap_desire=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& desire=*heap_desire;desire.activeSide=20;desire.cropBase=104*229;desire.terrain=std::vector<uint32_t>(51984);desire.terrainOwners=std::vector<uint16_t>(51984);desire.resourceGrowth.emplace();desire.resourceGrowth->surface.feature.resize(51984);desire.resourceGrowth->surface.subTile.resize(51984);
    auto emitter=field();emitter.building.x=10;emitter.building.y=10;emitter.building.imageInputs->gridIndex=*desire.cropBase+2290;emitter.building.type=72;
    desire.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,emitter.building}};desire.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,emitter.inputs}};desire.buildingModels.emplace();desire.buildingModels->operator[](72)={0,6,2,-2,3};
    const size_t origin=emitter.building.imageInputs->gridIndex;
    need(originalBuildingDesirabilityStep(desire)==OriginalBuildingUpdateBlocker::None&&desire.desirability->at(origin-228)==6&&desire.desirability->at(origin-456)==6&&desire.desirability->at(origin-684)==4&&desire.desirability->at(origin)==0,"square influence applies step count before delta and excludes source footprint");
    desire.buildings->at(7).size=2;desire.buildingInputs->at(7).desirabilityBonus=1;desire.desirability->at(origin)=-20;desire.desirability->at(origin+229)=95;
    need(originalBuildingApplyDesirability(desire)==OriginalBuildingUpdateBlocker::None&&desire.buildingInputs->at(7).desirability==105,"phase38 takes signed maximum over footprint then applies uncapped bonus10");
    auto heap_emptyDesire=std::make_unique<OriginalBuildingUpdateContext>(desire); auto& emptyDesire=*heap_emptyDesire;emptyDesire.desirability.reset();emptyDesire.buildingInputs->clear();
    need(originalBuildingApplyDesirability(emptyDesire)==OriginalBuildingUpdateBlocker::None,
         "phase38 needs no desirability grid when no live building reads it");
    emptyDesire.buildingInputs=desire.buildingInputs;
    need(originalBuildingApplyDesirability(emptyDesire)==OriginalBuildingUpdateBlocker::MissingContext,
         "phase38 still requires the grid for a live building");
    desire.buildings->at(7)=emitter.building;desire.buildings->at(7).x=0;desire.buildings->at(7).y=0;desire.buildingModels->at(72)={0,1,1,0,2};
    need(originalBuildingDesirabilityStep(desire)==OriginalBuildingUpdateBlocker::None&&desire.desirability->at(*desire.cropBase)==7&&desire.desirability->at(*desire.cropBase-228)==1,"clipped influence tests perimeter bounds but repeats original source-origin write");
    desire.buildings->at(7)=emitter.building;desire.buildings->at(7).type=59;desire.buildings->at(7).imageInputs->marketOrientation=0;desire.buildingModels->operator[](59)={0,-4,3,1,3};
    need(originalBuildingDesirabilityStep(desire)==OriginalBuildingUpdateBlocker::None&&desire.desirability->at(origin-228)==-4&&desire.desirability->at(origin+228*7+3)==-4&&desire.desirability->at(origin-456)==-4&&desire.desirability->at(origin-684)==-3&&desire.desirability->at(origin)==0,"Market rectangle uses inclusive descriptor bounds and initial counter1 delta schedule");
    desire.buildingModels->at(59)[1]=4;need(originalBuildingDesirabilityStep(desire)==OriginalBuildingUpdateBlocker::MissingContext,"positive rectangle requires named process8254E4 shadow premise");
    desire.buildings->clear();desire.buildingInputs->clear();const auto desireRows=originalBuildingResourceRows(20,*desire.cropBase);const size_t stale=desireRows->at(0).first;desire.resourceGrowth->surface.subTile[stale]=0x85;
    need(originalBuildingDesirabilityStep(desire)==OriginalBuildingUpdateBlocker::None&&desire.resourceGrowth->surface.subTile[stale]==5,"terrain desirability clears stale bit80 while preserving other subtile bits");
    auto heap_service=std::make_unique<OriginalBuildingUpdateContext>(lc); auto& service=*heap_service;service.phase=31;service.activeSide=20;service.terrainOwners=std::vector<uint16_t>(51984);service.terrainRandom=std::vector<uint8_t>(51984);service.walkersDisabled=false;service.terrain->at(1145)=0x40;
    service.figureSpeechCounts->at(271)=3;service.figureSpeechCounters->at(271)=7;service.employmentModel=OriginalBuildingEmployment{{72,8}};
    service.poolRoadSelected=std::map<size_t,bool>{{7,true}};service.poolHookRoadAccess=std::map<size_t,OriginalBuildingRoadAccess>{{7,{}}};service.poolHookRoadAccess->at(7).x=3;service.poolHookRoadAccess->at(7).y=4;
    service.poolRoadAccess=std::map<size_t,OriginalBuildingRoadAccess>{{7,{}}};service.poolRoadAccess->at(7).x=9;service.poolRoadAccess->at(7).y=9;
    service.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,well.inputs}};service.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,well.building}};
    service.buildingLinks=std::map<size_t,OriginalFigureBuildingLink>{{7,{}}};service.buildingLinks->at(7).type=72;service.buildingLinks->at(7).roadX=3;service.buildingLinks->at(7).roadY=4;
    {auto initial=std::make_unique<OriginalBuildingUpdateContext>(service);
        initial->statistics.emplace();initial->statistics->religionBonusEnabled=false;
        initial->figureSpeechCounts->at(256)=3;initial->figureSpeechCounters->at(256)=7;
        initial->figureModels.emplace();initial->figureModels->operator[](14)[15]=12;
        auto& h=initial->buildingInputs->at(7);h.identity=7;h.primaryFigure=0;h.random=0xab;h.roadX=3;h.roadY=4;
        initial->buildingLinks->at(7).type=11;initial->freeFigureSlots={19,18};
        for(unsigned type=14;type<=17;++type){auto c=std::make_unique<OriginalBuildingUpdateContext>(*initial);
            need(originalBuildingSpawnHouseOffender(7,type,*c)==OriginalBuildingUpdateBlocker::None,"house offender allocation succeeds");
            const auto& f=c->figures->at(19);
            need(f.type==type&&f.action==6&&f.owner==7&&f.x==3&&f.y==4&&f.counter==21&&f.roamState==1&&f.roamSteps==0&&
                 (type!=14||f.roamLimit==1152)&&c->buildingInputs->at(7).primaryFigure==19&&c->buildingLinks->at(7).primaryFigure==19&&
                 c->figureSpeechChoices.at(19)==1&&c->figureSpeechCounters->at(256)==8,"house offender initializes reciprocal links, road roam and speech");
            need(originalBuildingSpawnHouseOffender(7,type,*c)==OriginalBuildingUpdateBlocker::None&&c->allocatedFigures.size()==1,"existing primary prevents duplicate");}
        auto forced=std::make_unique<OriginalBuildingUpdateContext>(*initial);forced->statistics->religionBonusEnabled=true;forced->statistics->religionBonus=5;
        need(originalBuildingSpawnHouseOffender(7,17,*forced)==OriginalBuildingUpdateBlocker::None&&forced->figures->at(19).type==14,"active deity five forces offender type14");
        auto full=std::make_unique<OriginalBuildingUpdateContext>(*initial);full->freeFigureSlots.clear();
        need(originalBuildingSpawnHouseOffender(7,14,*full)==OriginalBuildingUpdateBlocker::None&&full->buildingInputs->at(7).primaryFigure==0,"full figure pool leaves house unchanged");
        auto missing=std::make_unique<OriginalBuildingUpdateContext>(*initial);missing->figureModels.reset();
        need(originalBuildingSpawnHouseOffender(7,14,*missing)==OriginalBuildingUpdateBlocker::MissingContext&&missing->freeFigureSlots==initial->freeFigureSlots&&missing->allocatedFigures.empty(),"missing model refuses without partial allocation");}
    auto allocatingWell=well;allocatingWell.inputs.primaryFigure=0;allocatingWell.inputs.spawnCounter=1;service.buildingInputs->at(7)=allocatingWell.inputs;
    auto created=originalBuildingStateAfterUpdates(allocatingWell,service,1);
    need(created.state&&created.state->inputs.primaryFigure==19&&created.state->inputs.spawnCounter==0&&created.context->allocatedFigures==std::vector<size_t>{19}&&created.context->figures->at(19).type==28&&created.context->figures->at(19).action==6&&created.context->figures->at(19).owner==7&&created.context->figures->at(19).counter==30,"Well positive allocation publishes reciprocal identity action and delay after strict counter gate");
    need(created.context->figures->at(19).cell==1144&&created.context->figureCellHeads->at(1144)==19&&created.context->figures->at(19).roamState==1&&created.context->figureSpeechChoices.at(19)==1&&created.context->figureSpeechCounters->at(271)==8&&created.context->crtRandomCalls==0,"service allocation registers cell and speech and starts cited roam without CRT or clock input");
    {auto academy=field();academy.building.type=219;academy.inputs.alive=1;academy.inputs.workers=10;
        academy.inputs.hookIndustry.emplace();academy.inputs.stock=100;academy.inputs.hookIndustry->at(0)=99;
        auto ctx=std::make_unique<OriginalBuildingUpdateContext>(service);ctx->employmentModel=OriginalBuildingEmployment{{219,10}};
        need(originalBuildingLifecycleStep(academy,*ctx)==OriginalBuildingUpdateBlocker::None&&academy.inputs.stock==0&&
             academy.inputs.hookIndustry->at(0)==0,"academy consumes one hundred input after accumulated staffed cycles");
        academy.inputs.spawnCounter=6;academy.inputs.primaryFigure=0;
        need(originalBuildingHookStep(academy,*ctx)==OriginalBuildingUpdateBlocker::None&&academy.inputs.spawnCounter==6,
             "empty academy stock prevents teacher dispatch without advancing the counter");}
    auto venue=field();venue.building.type=71;venue.inputs.parentSlot=50;venue.inputs.hookIndustry.emplace();venue.inputs.primaryFigure=0;
    auto heap_venueContext=std::make_unique<OriginalBuildingUpdateContext>(service);auto& venueContext=*heap_venueContext;
    venueContext.buildings->operator[](50)=field().building;venueContext.buildings->at(50).type=59;
    venue.inputs.hookIndustry->at(0x5e - 4)=15;
    need(originalBuildingHookStep(venue,venueContext)==OriginalBuildingUpdateBlocker::None&&venue.inputs.spawnCounter==1,
         "active entertainment descriptor increments the counter with a selected adjacent road");
    venue.inputs.hookIndustry->at(0x5e - 4)=0;
    need(originalBuildingHookStep(venue,venueContext)==OriginalBuildingUpdateBlocker::None&&venue.inputs.spawnCounter==1,
         "an entertainment stall without active descriptors does not advance its counter");
    venue.inputs.hookIndustry->at(0x5e - 4)=15;venue.inputs.spawnCounter=3;
    venueContext.additionalWalkers=true;venueContext.figureSpeechCounts->at(254)=3;
    venueContext.buildingLinks->at(7).type=71;venueContext.freeFigureSlots={19};
    auto expectedVenueRandom=*venueContext.figureServices;originalFigureRandomNext(expectedVenueRandom); // allocator
    const int expectedVenueDelay=200+originalFigureRandomNext(expectedVenueRandom)%50;
    need(originalBuildingHookStep(venue,venueContext)==OriginalBuildingUpdateBlocker::None&&
        venue.inputs.primaryFigure==19&&venueContext.figures->at(19).counter==expectedVenueDelay,
        "entertainment allocation draws its 200..249 delay after constructor RNG");
    {auto grandContext=std::make_unique<OriginalBuildingUpdateContext>(service);auto grand=field();
        grand.building.type=71;grand.inputs.parentSlot=50;grand.inputs.hookIndustry.emplace();grand.inputs.hookIndustry->at(0x5e - 4)=15;
        grand.inputs.primaryFigure=17;grand.inputs.hookIndustry->at(0x6a-4)=18;grand.inputs.spawnCounter=3;
        grandContext->buildings->operator[](50)=field().building;grandContext->buildings->at(50).type=60;
        grandContext->additionalWalkers=true;grandContext->figureSpeechCounts->at(254)=3;grandContext->buildingLinks->at(7).type=71;
        for(unsigned n:{17u,18u}){auto& f=grandContext->figures->at(n);f.alive=1;f.type=36;f.owner=7;}
        grandContext->freeFigureSlots={19};
        need(originalBuildingHookStep(grand,*grandContext)==OriginalBuildingUpdateBlocker::None&&
             detail::i16(grand.inputs.hookIndustry->data()+0x6c-4)==19&&grandContext->figures->at(19).type==36,
             "grand-market entertainment uses its third walker link");}
    auto heap_harvesting=std::make_unique<OriginalBuildingUpdateContext>(service); auto& harvesting=*heap_harvesting;auto allocatingHunter=hunter;allocatingHunter.inputs.hookIndustry.emplace();allocatingHunter.production.emplace();allocatingHunter.production->secondaryStock=0;
    harvesting.employmentModel=OriginalBuildingEmployment{{33,8}};harvesting.figureSpeechCounts->at(254)=3;harvesting.figureSpeechCounters->at(254)=0;harvesting.freeFigureSlots={19,18,17};
    harvesting.buildings->at(7)=allocatingHunter.building;harvesting.buildingInputs->at(7)=allocatingHunter.inputs;
    created=originalBuildingStateAfterUpdates(allocatingHunter,harvesting,1);
    need(created.state&&created.state->inputs.hookIndustry->at(0x5c-4)==3&&created.context->allocatedFigures==std::vector<size_t>({19,18,17})&&created.context->figures->at(17).type==40&&created.context->figures->at(17).action==12&&created.context->figures->at(17).counter>=20&&created.context->figures->at(17).counter<=51,"Hunter staffing100 creates three hunters below executable400 capacity with independent engine delays");
    {auto timber=std::make_unique<OriginalBuildingUpdateContext>(harvesting);auto& t=*timber;
        auto mill=field();mill.building.type=38;mill.inputs.alive=1;mill.inputs.operational=100;mill.inputs.enabled=1;mill.inputs.workers=8;
        mill.inputs.output=10;mill.inputs.spawnCounter=2;mill.inputs.hookIndustry.emplace();mill.production.emplace();
        t.employmentModel=OriginalBuildingEmployment{{38,8}};t.unavailableResources=std::array<int16_t,36>{};t.industryCarts=true;
        t.activeSide=20;t.cropBase=104*229;t.terrain=std::vector<uint32_t>(51984);t.movement.emplace();t.movement->fullMovementMasks=true;t.movement->cells.assign(51984,0);
        t.resourceGrowth.emplace();t.resourceGrowth->flags[0]=1;t.figureCellHeads=std::vector<uint16_t>(51984);
        auto& road=t.poolHookRoadAccess->at(7);road.x=6;road.y=4;const size_t cell=*t.cropBase+4*228+6;t.terrain->at(cell)=1;
        t.freeFigureSlots={19,18,17};
        need(originalBuildingHookStep(mill,t)==OriginalBuildingUpdateBlocker::None&&mill.inputs.hookIndustry->at(0x5c-4)==3&&
             t.figures->at(19).type==41&&t.figures->at(19).action==6&&mill.inputs.spawnCounter==0,
             "a staffed mill dispatches three woodcutters to a reachable tree");
        mill.inputs.spawnCounter=2;mill.production->secondaryStock=100;t.freeFigureSlots={16};
        need(originalBuildingHookStep(mill,t)==OriginalBuildingUpdateBlocker::None&&mill.production->secondaryStock==0&&
             mill.inputs.primaryFigure==16&&t.figures->at(16).type==19&&t.figures->at(16).subtype==10&&
             t.figures->at(16).amount==100&&t.dispatchedProduction[10]==100,
             "one hundred timber dispatches a linked cart and records output");
    }
    {auto heap_shores=std::make_unique<OriginalBuildingUpdateContext>(harvesting);auto& shores=*heap_shores;
        shores.employmentModel=OriginalBuildingEmployment{{31,10}};shores.industryCarts=true;shores.freeFigureSlots={19,18};
        shores.activeSide=20;shores.cropBase=104*229;shores.terrain=std::vector<uint32_t>(51984);
        shores.terrainOwners=std::vector<uint16_t>(51984);shores.figureCellHeads=std::vector<uint16_t>(51984);
        auto quay=field();quay.building.type=31;quay.building.slot=7;quay.building.size=2;
        quay.building.x=6;quay.building.y=6;
        quay.inputs.alive=1;quay.inputs.operational=100;quay.inputs.enabled=1;quay.inputs.workers=3;
        quay.inputs.output=2;quay.inputs.hookIndustry.emplace();quay.production.emplace();
        shores.buildings->operator[](7)=quay.building;shores.buildingInputs->operator[](7)=quay.inputs;
        auto& quayRoad=shores.poolHookRoadAccess->at(7);quayRoad.x=6;quayRoad.y=4;
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&shores.allocatedFigures.empty(),
             "a dry quay without a navigable berth allocates no raft");
        for(unsigned n=0;n<=3;++n)shores.terrain->at(*shores.cropBase+8u+n+228u*6)=0x4000004;
        quay.inputs.workers=0;
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&shores.allocatedFigures.empty(),
             "an unstaffed quay allocates no raft");
        quay.inputs.workers=3;
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&
             shores.allocatedFigures==std::vector<size_t>{19},
             "a staffed quay beside water allocates figure49 at its berth");
        need(shores.figures->at(19).type==49&&shores.figures->at(19).owner==7&&
             shores.figures->at(19).action==6&&shores.figures->at(19).counter==10&&
             shores.figures->at(19).homeX==8&&shores.figures->at(19).homeY==6,
             "the raft starts berthed with the cited action6 and counter10");
        need(quay.inputs.hookIndustry->at(0x6a-4)==19&&quay.inputs.hookIndustry->at(0x6a-3)==0,
             "the quay keeps the raft slot in the original +6A payload word");
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&
             shores.allocatedFigures==std::vector<size_t>{19},
             "a live raft holds the quay at one hull");
        quay.production->industry[0]=100;quay.production->industry[1]=0;
        shores.buildingLinks->at(7).type=31;shores.buildingLinks->at(7).raftLoad=100;
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&
             shores.allocatedFigures.size()==2&&shores.dispatchedProduction[2]==100,
             "a completed raft load dispatches the fish cart");
        need(shores.figures->at(18).type==19&&shores.figures->at(18).subtype==2&&
             shores.figures->at(18).owner==7&&shores.figures->at(18).amount==100&&
             quay.production->industry[0]==0&&quay.production->industry[1]==0&&
             !shores.buildingLinks->at(7).raftLoad,
             "the cart clears the load word and the one-shot link write");
        need(quay.inputs.hookIndustry->at(0x6a-4)==19,
             "the cart leaves the raft link intact");
        for(unsigned n=0;n<60;++n)need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None,
            "a live cart holds the quay at one load");
        need(shores.allocatedFigures.size()==2&&shores.dispatchedProduction[2]==100,
             "the quay does not stack a second cart while its first is alive");
        shores.figures->at(18).alive=0;shores.figures->at(19).alive=0;
        shores.freeFigureSlots={20};
        need(originalBuildingHookStep(quay,shores)==OriginalBuildingUpdateBlocker::None&&
             shores.allocatedFigures.back()==20&&shores.figures->at(20).type==49&&
             quay.inputs.hookIndustry->at(0x6a-4)==20,
             "a lost raft is reallocated on the next staffed cycle");
    }
    { // 0x4CFBC0: the raft sails, harvests by staff tier and writes +0x40.
        auto raftContext=std::make_unique<OriginalFigureUpdateContext>();auto& r=*raftContext;
        r.cropBase=104*229u;r.activeSide=20;r.terrain=std::vector<uint32_t>(51984);
        r.cellHeads=std::vector<uint16_t>(51984);
        r.buildings.emplace();auto& quay=(*r.buildings)[7];quay.type=31;quay.alive=1;quay.workers=10;
        r.buildingEmployment[31]=10;
        const size_t berth=*r.cropBase+8u+228u*6;
        for(unsigned n=0;n<=3;++n)r.terrain.at(berth+n)=0x4000004;
        OriginalFigure raft;raft.slot=19;raft.type=49;raft.alive=1;raft.owner=7;raft.action=6;raft.counter=10;
        raft.x=raft.homeX=raft.destinationX=8;raft.y=raft.homeY=raft.destinationY=6;raft.cell=uint32_t(berth);
        r.figures[19]=raft;r.cellHeads[berth]=19;
        OriginalFigure spot;spot.slot=3;spot.type=1;spot.alive=1;spot.effectKind=13;
        spot.cell=uint32_t(berth+3);r.figures[3]=spot;
        r.cellHeads[berth+3+229]=3; // type1 effectKind13 draws one row below its water cell.

        SG3Archive raftArchive;raftArchive.version=214;raftArchive.numImages=512;raftArchive.sprites.resize(512);
        raftArchive.imageIndex.fill(1);raftArchive.bitmaps.resize(1);raftArchive.bitmaps[0].filename="China_Figure.bmp";
        raftArchive.sprites[0].animationSpriteCount=8;raftArchive.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> raftRefs{{38,&raftArchive}};
        unsigned ticks=0;auto current=raft;
        while(ticks<600&&!(r.buildings->at(7).raftLoad&&current.action==9)){
            const auto moved=originalFigureFirstUpdate(current,raftRefs,&r,r.terrain[current.cell]);
            need(moved.state&&moved.status==OriginalFigureUpdateStatus::Computed,
                 "the raft updater completes every voyage step");
            current=*moved.state;r.figures[19]=current;
            if(moved.cellHeads)r.cellHeads=*moved.cellHeads;
            if(moved.buildings)r.buildings=moved.buildings;++ticks;
        }
        need(ticks>51&&ticks<600&&current.action==9&&r.buildings->at(7).raftLoad==100,
             "51 wait ticks, three sail steps and 408 harvest ticks complete the load");
        need(current.x==11&&current.y==6&&current.destinationX==8&&current.destinationY==6,
             "the raft harvests at the fish spot and turns for its berth");
        unsigned home=0;while(home<8&&current.action!=6){
            const auto moved=originalFigureFirstUpdate(current,raftRefs,&r,r.terrain[current.cell]);
            need(bool(moved.state),"the return leg completes");current=*moved.state;r.figures[19]=current;
            if(moved.cellHeads)r.cellHeads=*moved.cellHeads;if(moved.buildings)r.buildings=moved.buildings;++home;}
        need(current.action==6&&current.x==8&&current.y==6&&current.counter==0,
             "the returning raft berths again with a fresh counter");
    }
    {auto supply=std::make_unique<OriginalFigureUpdateContext>();auto& d=*supply;
        d.cropBase=229u;d.activeSide=20;d.terrain=std::vector<uint32_t>(51984);
        d.buildingOwners=std::vector<uint16_t>(51984);
        d.goods.emplace();d.goods->storageSearch=std::array<uint8_t,36>{};d.goods->godGate=0;
        d.goods->policies.assign(2,OriginalFigureStoragePolicy{});
        d.goods->policies[1].accept[2]=2;d.goods->policies[1].limit[2]=400;
        d.passability.emplace();d.passability->fullMovementMasks=true;d.passability->cells.assign(51984,0);
        d.services.emplace();d.services->directions.assign(500000,0);
        d.roadNetworks.assign(51984,0);
        OriginalFigure cart;cart.slot=19;cart.type=19;cart.alive=1;cart.subtype=2;cart.action=6;
        cart.amount=100;cart.owner=7;cart.movementMode=1;cart.x=cart.y=cart.homeX=cart.homeY=4;
        cart.cell=uint32_t(*d.cropBase+4+228*4);d.figures[19]=cart;
        for(auto [rx,ry]:std::vector<std::pair<int,int>>{{4,4},{5,4},{6,4},{6,5},{6,6}})
            d.passability->cells[*d.cropBase+rx+228*ry]=0xb0c;
        d.roadNetworks[*d.cropBase+4+228*4]=1;
        OriginalFigureBuildingLink granary;granary.type=53;granary.alive=1;granary.roadAccess=1;
        granary.roadDistance=3;granary.workers=8;granary.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        granary.storagePolicy=1;granary.roadX=6;granary.roadY=6;granary.category=1;
        d.buildings.emplace();(*d.buildings)[53]=granary;
        d.buildingEmployment[53]=6;
        auto selected=originalFigureGoodsSupplier(d.figures.at(19),d);
        need(selected&&*selected==53&&d.figures.at(19).delivery==53,
             "the resource2 cart selects the granary53 as its supplier destination");
        const auto delivered=originalFigureWarehouseDeliver(d.buildings->at(53),2,100,*d.goods);
        need(delivered&&*delivered==100&&d.goods->warehouse[2]==100,
             "the granary53 food gate accepts one hundred fish into real storage");
        unsigned fish=0;for(const auto& bay:*d.buildings->at(53).storage)if(bay.resource==2)fish+=bay.amount;
        need(fish==100,"one hundred fish are physically present in the granary bays");
        const auto refused=originalFigureWarehouseDeliver(d.buildings->at(53),19,100,*d.goods);
        need(refused&&*refused==0,"the same granary refuses a non-food resource at its 555230 gate");
    }
    {auto smeltContext=std::make_unique<OriginalBuildingUpdateContext>(harvesting);auto& smelt=*smeltContext;
        smelt.employmentModel=OriginalBuildingEmployment{{40,8}};smelt.industryCarts=true;smelt.freeFigureSlots={19};
        auto iron=field();iron.building.type=40;iron.inputs.alive=1;iron.inputs.operational=100;iron.inputs.workers=8;
        iron.inputs.output=11;iron.inputs.hookIndustry.emplace();iron.inputs.hookIndustry->at(0)=100;
        iron.inputs.hookIndustry->at(0x5c-4)=3;iron.production.emplace();iron.production->secondaryStock=100;
        iron.production->industry[0]=100;
        {auto noSlotContext=std::make_unique<OriginalBuildingUpdateContext>(smelt);noSlotContext->freeFigureSlots.clear();auto noSlot=iron;
            need(originalBuildingHookStep(noSlot,*noSlotContext)==OriginalBuildingUpdateBlocker::None &&
                 noSlot.production->secondaryStock==100 && noSlot.production->industry[0]==100 && noSlot.inputs.primaryFigure==0,
                 "failed output allocation preserves both ore and completed smelting progress");}
        need(originalBuildingHookStep(iron,smelt)==OriginalBuildingUpdateBlocker::None &&
             iron.production->secondaryStock==0 && iron.production->industry[0]==0 && iron.inputs.hookIndustry->at(0)==0 &&
             iron.inputs.primaryFigure==19 && smelt.figures->at(19).type==19 && smelt.figures->at(19).action==21 &&
             smelt.figures->at(19).amount==100 && smelt.figures->at(19).subtype==11 && smelt.dispatchedProduction[11]==100,
             "completed iron smelting consumes one hundred ore only after allocating its output cart");
    }
    {
        auto quarryContext=std::make_unique<OriginalBuildingUpdateContext>(harvesting);
        auto& q=*quarryContext;
        q.employmentModel=OriginalBuildingEmployment{{36,8}};q.industryCarts=true;
        auto stone=field();stone.building.type=36;stone.inputs.workers=8;
        stone.inputs.hookIndustry.emplace();stone.inputs.hookIndustry->at(0x5c-4)=1;
        stone.inputs.spawnCounter=15;stone.production.emplace().secondaryStock=800;
        need(originalBuildingHookStep(stone,q)==OriginalBuildingUpdateBlocker::None &&
             stone.production->secondaryStock==800 && q.allocatedFigures.empty(),
             "the quarry retains its returned stone at the exact dispatch threshold");
        need(originalBuildingHookStep(stone,q)==OriginalBuildingUpdateBlocker::None &&
             stone.production->secondaryStock==700 && q.dispatchedProduction[20]==100 &&
             stone.inputs.hookIndustry->at(0x5d-4)==1 && stone.inputs.primaryFigure==0 &&
             q.figures->at(19).subtype==20 && q.figures->at(19).action==17 && q.figures->at(19).amount==100 &&
             q.figures->at(19).owner==int(stone.building.slot) && q.figures->at(19).counter==30,
             "the quarry counts the outbound stone cart separately from its worker");
        stone.inputs.spawnCounter=16;
        need(originalBuildingHookStep(stone,q)==OriginalBuildingUpdateBlocker::None &&
             q.allocatedFigures.size()==1 && stone.production->secondaryStock==700,
             "an outstanding stone shipment holds the next load at the quarry");
        stone.inputs.hookIndustry->at(0x5d-4)=0;stone.inputs.upgrade=1;q.freeFigureSlots.clear();
        need(originalBuildingHookStep(stone,q)==OriginalBuildingUpdateBlocker::None &&
             stone.inputs.spawnCounter==0 && stone.inputs.upgrade==0 && stone.production->secondaryStock==700 &&
             q.dispatchedProduction[20]==100,"a full figure pool leaves quarry stock available for dispatch");
        stone.inputs.spawnCounter=16;stone.inputs.upgrade=1;q.freeFigureSlots={18};
        need(originalBuildingHookStep(stone,q)==OriginalBuildingUpdateBlocker::None &&
             stone.production->secondaryStock==300 && q.figures->at(18).amount==400 && q.dispatchedProduction[20]==500,
             "an upgraded stone shipment consumes and records four hundred units");
    }
    auto heap_dispatch=std::make_unique<OriginalBuildingUpdateContext>(harvesting); auto& dispatch=*heap_dispatch;dispatch.industryCarts=true;auto stockedHunter=allocatingHunter;stockedHunter.production->secondaryStock=100;
    stockedHunter.inputs.output=4;stockedHunter.inputs.upgrade=1;stockedHunter.inputs.hookIndustry->at(0x5c-4)=3;
    dispatch.freeFigureSlots={19};
    need(originalBuildingHunterDispatchStep(stockedHunter,dispatch)==OriginalBuildingUpdateBlocker::None&&
        stockedHunter.production->secondaryStock==0&&stockedHunter.inputs.primaryFigure==19&&stockedHunter.inputs.upgrade==0&&
        dispatch.figures->at(19).type==19&&dispatch.figures->at(19).amount==400&&dispatch.figures->at(19).subtype==4&&
        dispatch.figures->at(19).action==6&&dispatch.dispatchedProduction[4]==100,
        "Hunter positive cart preserves upgraded400 cargo while debiting and accounting literal100 only");
    dispatch=harvesting;dispatch.industryCarts=true;dispatch.freeFigureSlots.clear();stockedHunter=allocatingHunter;stockedHunter.production->secondaryStock=100;
    stockedHunter.inputs.output=4;stockedHunter.inputs.hookIndustry->at(0x5c-4)=3;
    need(originalBuildingHunterDispatchStep(stockedHunter,dispatch)==OriginalBuildingUpdateBlocker::None&&
        stockedHunter.production->secondaryStock==100&&stockedHunter.inputs.primaryFigure==0,
        "Hunter allocator exhaustion retains stock and leaves reciprocal cart link zero");
    saved32(22,69);saved32(26,68);saved32(11408,3);saved32(11412,901);saved32(11420,2);saved32(11424,603);
    saved32(12099,151);saved32(11392,999);saved32(anchor-28+1449,48);
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.cycleTail->healthTarget==69&&restoredCity.cycleTail->smoothedHealth==68&&restoredCity.cycleTail->currentHealthRating==151&&restoredCity.scenarioMonths==48,"cycle tail saved health rating uses final59501B wire12099 rather than11392 decoy");
    need(restoredCity.cycleTail->productionHistory==std::array<int32_t,4>{3,901,2,603},"production history retains four independently serialized counters and amounts");
    //Exact Common5 accessors distinguish adjacent runtime fields.
    std::vector<uint8_t> exact(184+140);exact[0]=1;exact[1]=128;
    const auto exact16=[&](size_t at,uint16_t value){exact.at(at)=uint8_t(value);exact.at(at+1)=uint8_t(value>>8);};
    exact16(2,5);exact16(18,194);exact[4]=1;exact[164]=7;
    for(size_t at:{184u,186u,314u,316u,322u})exact16(at,1);
    exact16(70,123);exact16(72,456);exact16(74,0xffff);exact16(132,0x1234);
    exact[86]=11;exact[87]=0xf4;exact[88]=13;exact[89]=14;exact[101]=15;exact[102]=16;
    const auto exactParsed=originalBuildingUpdateInputs(exact,p);
    need(exactParsed&&exactParsed->at(7).fireRisk==123&&exactParsed->at(7).damageRisk==456&&exactParsed->at(7).burning==-1&&exactParsed->at(7).word92==0x1234,"Common5 risk and serialized92 use68 70 72 130 with adjacent poison");
    need(exactParsed->at(7).desirability==-12&&exactParsed->at(7).desirabilityBonus==14&&exactParsed->at(7).upgrade==15&&exactParsed->at(7).modelDesirability==-12&&exactParsed->at(7).modelDesirabilityBonus==14&&exactParsed->at(7).modelUpgrade==16,"Common5 desirability accessors agree on exact runtime5E and60 fields");
    auto bayProfile=p;bayProfile.slotTypes[7]=193;bayProfile.liveTypeCounts={{193,1}};bayProfile.footprints[0].type=193;
    exact.resize(184+222);exact16(18,193);exact16(314,1);exact16(324,1);
    const auto bay32=[&](size_t at,uint32_t value){for(unsigned n=0;n<4;++n)exact.at(at+n)=uint8_t(value>>(8*n));};
    bay32(316,3);bay32(320,2);
    for(unsigned n=0;n<5;++n){const size_t at=184+142+16*n;exact16(at,1);bay32(at+2,n+1);bay32(at+6,99+n);bay32(at+10,400);exact16(at+14,1);}
    const auto bays=originalBuildingUpdateInputs(exact,bayProfile);
    need(bays&&bays->at(7).cropWorkers==std::array<int32_t,2>{3,2}&&bays->at(7).cropBays->at(4).resource==5&&bays->at(7).cropBays->at(4).amount==103&&bays->at(7).cropBays->at(4).capacity==400,"MultipleCropHold five framed bays follow both saved farmer counts and own1");
    exact16(184+142+16*4+14,2);need(!originalBuildingUpdateInputs(exact,bayProfile),"last crop bay trailing wrapper version is mandatory");
    //Farmer grouping:one harvest worker reserves all four grouped fields.
    auto heap_cropContext=std::make_unique<OriginalBuildingUpdateContext>(harvesting); auto& cropContext=*heap_cropContext;cropContext.buildingLinks.reset();cropContext.productionInputs.reset();cropContext.buildings->clear();cropContext.buildingInputs->clear();
    auto hold=field();hold.building.type=192;hold.building.size=2;hold.building.x=3;hold.building.y=4;hold.building.imageInputs->gridIndex=1144;
    hold.inputs.industry.reset();hold.inputs.output=0;hold.inputs.enabled=1;hold.inputs.workers=8;hold.inputs.operational=100;hold.inputs.roadX=3;hold.inputs.roadY=4;hold.inputs.spawnCounter=1;hold.inputs.cropWorkers=std::array<int32_t,2>{3,2};
    cropContext.employmentModel=OriginalBuildingEmployment{{192,8}};cropContext.unavailableResources=std::array<int16_t,36>{};cropContext.typeDisabled=false;
    cropContext.cropDispatchModel=std::array<int32_t,14>{5,3,4,2,3,2,10,6,8,4,3,4,50,8};cropContext.cropDispatchRadius=std::array<int32_t,2>{3,3};cropContext.cropServices.emplace();
    cropContext.cropFestival=false;cropContext.movement.emplace();cropContext.movement->cells.resize(51984);cropContext.cycleTail.emplace();cropContext.cycleTail->cropQuality.resize(51984,100);
    for(unsigned n=0;n<4;++n){auto target=field(194,5000,0x8000);target.building.slot=8+n;target.inputs.identity=8+n;target.inputs.enabled=1;target.building.x=3+n;target.building.y=4;target.building.imageInputs->gridIndex=1144+n;
        cropContext.buildings->emplace(8+n,target.building);cropContext.buildingInputs->emplace(8+n,target.inputs);cropContext.movement->cells[1144+n]=1;}
    cropContext.buildingInputs->at(9).industry->at(0)=0x50;cropContext.buildingInputs->at(9).industry->at(1)=0x14; //5200:score24+distance2 ties field8's25+1.
    cropContext.buildings->emplace(7,hold.building);cropContext.buildingInputs->emplace(7,hold.inputs);cropContext.wallClock=1000;cropContext.freeFigureSlots={19,18};
    {auto outsideHeap=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& outside=*outsideHeap;auto farm=hold;
        outside.buildingInputs->at(8).industry->at(0)=0;outside.buildingInputs->at(8).industry->at(1)=0;
        outside.buildings->at(8).x=10;outside.buildings->at(9).x=10;
        need(originalBuildingCropDispatch(farm,outside,100)==OriginalBuildingUpdateBlocker::None&&
             (originalBuildingCropFlags(outside.buildingInputs->at(8))&0x8000)==0&&
             (originalBuildingCropFlags(outside.buildingInputs->at(9))&0x8000)!=0,
             "reachable empty harvest field clears before radius rejects nonempty fields");}
    cropContext.figures->at(19).effectKind=9;cropContext.figures->at(19).effectHeight=-123;cropContext.figures->at(19).effectVelocityZ=234;
    {auto silkHeap=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& silk=*silkHeap;auto shed=hold;
        shed.building.type=239;shed.inputs.cropWorkers=std::array<int32_t,2>{2,3};
        silk.buildings->at(7).type=239;
        for(unsigned n=8;n<12;++n)silk.buildings->at(n).type=28;
        need(originalBuildingCropDispatch(shed,silk,100)==OriginalBuildingUpdateBlocker::None&&
             shed.inputs.cropWorkers->at(0)==3&&silk.figures->at(19).owner==7&&
             silk.buildingInputs->at(8).primaryFigure==19,
             "silkworm shed assigns a harvest farmer to mature mulberries");}
    const std::vector<std::pair<int32_t,size_t>> rankedInput{{5,1},{6,2},{5,3},{6,4}};
    need(originalBuildingRankCropCandidates(rankedInput)==std::vector<std::pair<int32_t,size_t>>{{5,1},{5,3},{6,4},{6,2}},
        "crop ranking inserts before an equal candidate when approached from below");
    {auto zeroHeapOwner=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& zeroHeap=*zeroHeapOwner;zeroHeap.freshFigureHeapZero=true;const auto zeroed=originalBuildingStateAfterUpdates(hold,zeroHeap,1);
        need(zeroed.state&&zeroed.context->figures->at(19).effectKind==0&&zeroed.context->figures->at(19).effectHeight==0,
            "fresh zeroed figure heap does not inherit the replaced slot payload");
        zeroHeap.freshFigureHeapZero.reset();const auto unknownHeap=originalBuildingStateAfterUpdates(hold,zeroHeap,1);
        need(!unknownHeap.state&&!unknownHeap.context,"missing figure heap policy refuses allocation");}
    {auto observedClockHeap=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& observedClock=*observedClockHeap;observedClock.wallClock=0;
        observedClock.farmerClockReads=std::vector<std::pair<uint8_t,uint32_t>>{{2,1000}};
        const auto observed=originalBuildingStateAfterUpdates(hold,observedClock,1);
        need(observed.state&&observed.context->figures->at(19).variant==1&&observed.context->farmerClockCursor==1,
            "harvest farmer consumes its own observed clock instead of the frame time");
        observedClock.farmerClockReads->at(0).first=1;
        const auto wrongTask=originalBuildingStateAfterUpdates(hold,observedClock,1);
        need(!wrongTask.state&&wrongTask.blocker==OriginalBuildingUpdateBlocker::FarmerWallClock,
            "farmer clock observation for another task refuses");}
    {auto sampledClockHeap=std::make_unique<OriginalBuildingUpdateContext>(cropContext);auto& sampledClock=*sampledClockHeap;unsigned calls=0;uint8_t task=0;
        sampledClock.farmerClockSample=[&](uint8_t kind){++calls;task=kind;return 1000u;};
        const auto sampled=originalBuildingStateAfterUpdates(hold,sampledClock,1);
        need(sampled.state&&calls==1&&task==2&&sampled.context->figures->at(19).variant==1,
            "successful farmer allocation samples the caller clock once with its task kind");
        calls=0;sampledClock.farmerClockReads=std::vector<std::pair<uint8_t,uint32_t>>{{2,1000}};
        const auto replay=originalBuildingStateAfterUpdates(hold,sampledClock,1);
        need(replay.state&&calls==0&&replay.context->farmerClockCursor==1,
            "recorded farmer clocks take precedence over the live clock sampler");}
    auto farmers=originalBuildingStateAfterUpdates(hold,cropContext,1);
    need(farmers.state&&farmers.state->inputs.cropWorkers->at(0)==4&&farmers.context->allocatedFigures==std::vector<size_t>{19}&&farmers.context->figures->at(19).action==10&&farmers.context->figures->at(19).stationary==2&&farmers.context->farmerTasks.at(19)==2,"harvest staffing allocates one missing farmer and writes its saved task byte");
    need(farmers.context->buildingInputs->at(8).primaryFigure==19&&farmers.context->buildingInputs->at(9).primaryFigure==19&&farmers.context->buildingInputs->at(10).primaryFigure==19&&farmers.context->buildingInputs->at(11).primaryFigure==19,"farmer grouping assigns skipped candidates to the latest allocated farmer");
    need(farmers.context->figures->at(19).counter==0&&farmers.context->figures->at(19).owner==7&&farmers.context->figures->at(19).variant==1&&farmers.context->crtRandomCalls==0,"farmer local LCG consumes explicit wall time after constructor and no CRT draws");
    need(farmers.context->figures->at(19).effectKind==9&&farmers.context->figures->at(19).effectHeight==-123&&farmers.context->figures->at(19).effectVelocityZ==234,"reused farmer slot retains the saved effect payload that its constructor does not touch");
    auto heap_missingClock=std::make_unique<OriginalBuildingUpdateContext>(cropContext); auto& missingClock=*heap_missingClock;missingClock.wallClock.reset();auto farmerRefusal=originalBuildingStateAfterUpdates(hold,missingClock,1);
    need(!farmerRefusal.state&&!farmerRefusal.context&&farmerRefusal.refusedPhase==31&&farmerRefusal.operations==0&&farmerRefusal.blocker==OriginalBuildingUpdateBlocker::FarmerWallClock&&missingClock.freeFigureSlots==std::vector<size_t>({19,18})&&missingClock.figures->at(19).alive==0,"farmer clock refusal names766DA0 and publishes no allocator or field prefix");
    missingClock.freeFigureSlots.clear();farmers=originalBuildingStateAfterUpdates(hold,missingClock,1);
    need(farmers.state&&farmers.context->allocatedFigures.empty()&&farmers.state->inputs.cropWorkers->at(0)==3,"exhausted farmer FIFO does not require an unconsumed wall clock");
    auto heap_legacyCrop=std::make_unique<OriginalBuildingUpdateContext>(cropContext); auto& legacyCrop=*heap_legacyCrop;legacyCrop.cropDispatchModel.reset();const auto legacyBoundary=originalBuildingStateAfterUpdates(hold,legacyCrop,1);
    need(!legacyBoundary.state&&legacyBoundary.blocker==OriginalBuildingUpdateBlocker::BuildingVirtual20,"legacy crop hook context keeps virtual20 refusal until additive farmer model is supplied");
    {auto heap_availability=std::make_unique<OriginalBuildingUpdateContext>(cropContext); auto& availability=*heap_availability;availability.buildings->clear();availability.buildingInputs->clear();
        auto hunter=field(33);hunter.inputs.alive=1;hunter.inputs.available=7;hunter.inputs.roadX=3;hunter.inputs.roadY=4;
        availability.buildings->emplace(7,hunter.building);availability.buildingInputs->emplace(7,hunter.inputs);
        availability.productionInputs.emplace();auto& production=availability.productionInputs->operator[](7);production.secondaryStock=100;
        availability.poolRoadSelected=std::map<size_t,bool>{{7,true}};
        need(originalBuildingAvailabilityStep(availability)==OriginalBuildingUpdateBlocker::None&&availability.buildingInputs->at(7).available==7,
            "an output-only Hunter preserves its availability byte even when stored output is nonzero");
        production.primaryResource=18;need(originalBuildingAvailabilityStep(availability)==OriginalBuildingUpdateBlocker::None&&availability.buildingInputs->at(7).available==1,
            "an input resource invokes the road availability check even when its input stock is zero");}
    {
        auto city=std::make_unique<OriginalBuildingUpdateContext>(cropContext);
        city->buildings->clear();city->buildingInputs->clear();
        city->monumentDefinitions.emplace();city->monumentDefinitions->emplace(83,std::vector<int8_t>{9,9});
        city->poolHookRoadAccess.emplace();
        for(size_t ordinal=0;ordinal<2;++ordinal){
            const auto slot=7+ordinal;auto part=field(83);
            part.building.slot=slot;part.building.size=4;part.inputs.identity=slot;
            part.inputs.alive=1;part.inputs.model=int16_t(ordinal);
            city->buildings->emplace(slot,part.building);city->buildingInputs->emplace(slot,part.inputs);
            (*city->poolHookRoadAccess)[slot].selected=false;
        }
        need(originalBuildingMonumentHasRoad(*city,7)==false,"all canal parts lack an adjacent road");
        city->poolHookRoadAccess->at(8).selected=true;
        need(originalBuildingMonumentHasRoad(*city,7)==true,"a road at a secondary part serves the main canal");
        city->buildingInputs->at(8).model=0;
        need(!originalBuildingMonumentHasRoad(*city,7),"duplicate part ordinal cannot stand in for the adjoining canal part");
        city->buildingInputs->at(8).model=1;city->poolHookRoadAccess->erase(8);
        need(!originalBuildingMonumentHasRoad(*city,7),"missing road observation cannot be counted as an inaccessible part");
    }
    auto heap_cropBayContext=std::make_unique<OriginalBuildingUpdateContext>(cropContext); auto& cropBayContext=*heap_cropBayContext;cropBayContext.buildings->clear();cropBayContext.buildingInputs->clear();auto multi=hold;multi.building.type=193;multi.inputs.cropWorkers=std::array<int32_t,2>{5,2};multi.inputs.cropBays.emplace();
    for(auto& bay:*multi.inputs.cropBays)bay={1,99,400};cropBayContext.buildings->emplace(7,multi.building);cropBayContext.buildingInputs->emplace(7,multi.inputs);cropBayContext.employmentModel=OriginalBuildingEmployment{{193,8}};
    need(originalBuildingCropDispatch(multi,cropBayContext,100)==OriginalBuildingUpdateBlocker::None,"all five crop bays below100 close without cart allocation");
    multi.inputs.cropBays->at(4).amount=100;need(originalBuildingCropDispatch(multi,cropBayContext,100)==OriginalBuildingUpdateBlocker::BuildingVirtual20,"fifth crop bay at100 reaches named positive cart boundary");
    cropBayContext.industryCarts=true;cropBayContext.figureSpeechCounts->at(254)=3;cropBayContext.freeFigureSlots={19};
    need(originalBuildingCropDispatch(multi,cropBayContext,100)==OriginalBuildingUpdateBlocker::None&&
        multi.inputs.primaryFigure==19&&multi.inputs.cropBays->at(4).amount==0&&multi.inputs.cropBays->at(4).resource==0&&
        cropBayContext.figures->at(19).type==19&&cropBayContext.figures->at(19).owner==7&&
        cropBayContext.figures->at(19).subtype==1&&cropBayContext.figures->at(19).amount==100,
        "stocked multi-crop bay dispatches a carrier and consumes its selected 100 units");
    singleCropCarrierTest(cropContext,hold);
    //Ordinary house failure delays,goods consumption,and supported conversion.
    {auto vacant=house;vacant.building.type=2;vacant.inputs.alive=1;vacant.inputs.model=7;vacant.inputs.residents=0;vacant.inputs.house->fill(0);
        need(originalBuildingLoadVacantHouse(vacant)&&vacant.building.type==3&&vacant.inputs.model==0,
            "load redraw converts an empty small house to type3 and model0");
        vacant.building.type=2;vacant.inputs.residents=1;
        need(!originalBuildingLoadVacantHouse(vacant)&&vacant.building.type==2,"occupied house skips vacant load redraw");
        vacant.inputs.residents=0;vacant.inputs.house->at(55)=1;
        need(!originalBuildingLoadVacantHouse(vacant)&&vacant.building.type==2,"house data gate skips vacant load redraw");}
    auto heap_evolution=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& evolution=*heap_evolution;evolution.cropBase=229;evolution.activeSide=20;evolution.terrainOwners=std::vector<uint16_t>(51984);evolution.terrainOwners->at(1144)=7;
    evolution.evolutionDisabled=false;evolution.forceHouseEvolution=false;evolution.houseModels.emplace();for(unsigned n=0;n<15;++n)evolution.houseModels->operator[](n)={};
    auto evolving=house;evolving.building.size=2;evolving.building.x=3;evolving.building.y=4;evolving.building.imageInputs->gridIndex=1144;evolving.inputs.model=2;evolving.inputs.modelDesirability=0;evolving.inputs.house->fill(0);evolving.inputs.residents=10;
    evolution.houseModels->at(2)[0]=0;evolving.inputs.house->at(56-4)=8;
    need(originalBuildingHouseEvolutionStep(evolving,evolution)==OriginalBuildingUpdateBlocker::None&&evolving.building.type==5&&evolving.inputs.house->at(56-4)==9,"house failed requirement waits through old delay8 before conversion");
    evolving.building.imageInputs->randomByte=0;evolving.building.imageInputs->word20=10;
    need(originalBuildingHouseEvolutionStep(evolving,evolution)==OriginalBuildingUpdateBlocker::None&&evolving.building.type==4&&evolving.inputs.model==1&&
        originalBuildingBaseSelection(evolving.building)->variant==0&&originalBuildingEmploymentCategory(4)==-1&&originalFigureBuildingPassThroughFalse(4),
        "type5 downgrades to the occupied even type4 variant with ordinary house predicates");evolution.houseConversions=0;
    {auto emptyHut=evolving.building;emptyHut.imageInputs->word20=0;
        emptyHut.imageInputs->houseByte3c=2;
        const auto retained=originalBuildingBaseSelection(emptyHut);
        emptyHut.imageInputs->houseByte3c=0;
        const auto vacant=originalBuildingBaseSelection(emptyHut);
        need(retained&&retained->code==0x472&&vacant&&vacant->code==0x471,
             "an empty type4 house selects the retained or vacant image from its house flag");}
    {auto downgraded=evolving;downgraded.building.type=7;downgraded.inputs.model=4;downgraded.inputs.modelDesirability=0;
        downgraded.inputs.house->at(56-4)=9;evolution.houseModels->at(4)[0]=0;
        const auto priorConversions=evolution.houseConversions;
        need(originalBuildingHouseEvolutionStep(downgraded,evolution)==OriginalBuildingUpdateBlocker::None&&downgraded.building.type==6&&
            downgraded.inputs.model==3&&evolution.houseConversions==priorConversions+1&&originalBuildingEmploymentCategory(6)==-1&&
            originalFigureBuildingPassThroughFalse(6)&&originalFigureBuildingPassThroughFalse(8),
            "delayed type7 downgrade selects type6 and retains its no-employment category");evolution.houseConversions=priorConversions;}
    {
        auto elite=evolving;elite.building.type=13;elite.building.size=4;elite.inputs.model=10;
        evolution.houses=std::map<size_t,OriginalBuildingHouseCapacityInputs>{{elite.building.slot,{13,10,10,0,1,10,0}}};
        elite.inputs.house->at(56-4)=48;
        need(originalBuildingHouseEvolutionStep(elite,evolution)==OriginalBuildingUpdateBlocker::None&&
             elite.building.type==13&&elite.inputs.house->at(56-4)==49,"occupied elite house keeps its last grace tick");
        need(originalBuildingHouseEvolutionStep(elite,evolution)==OriginalBuildingUpdateBlocker::None&&
             elite.building.type==12&&elite.inputs.model==9&&evolution.houses->at(elite.building.slot).type==12&&
             evolution.houses->at(elite.building.slot).model==9,"unsupported living conditions downgrade the elite house");
        elite.inputs.modelDesirability=90;
        for(int type=13;type<=17;++type)
            need(originalBuildingHouseEvolutionStep(elite,evolution)==OriginalBuildingUpdateBlocker::None&&
                 elite.building.type==type&&elite.inputs.model==type-3&&elite.building.size==4&&
                 evolution.houses->at(elite.building.slot).type==type&&evolution.houses->at(elite.building.slot).model==type-3,
                 "satisfied elite house conditions progress by one model with the same footprint");
        evolution.houseConversions=0;evolution.houses.reset();
    }
    evolving.building.type=2;evolving.inputs.model=0;evolving.inputs.modelDesirability=10;evolution.houseModels->at(0)[1]=1;
    need(originalBuildingHouseEvolutionStep(evolving,evolution)==OriginalBuildingUpdateBlocker::None&&evolving.building.type==3&&evolving.inputs.model==0&&evolution.houseConversions==1,"supported type2 to3 evolution retains existing selector and model0");
    evolution.monthPart=7;evolution.evolutionDisabled=true;evolution.houseModels->at(0)[10]=3;evolving.inputs.house->at(0x16-1-4)=5;evolving.inputs.house->at(0x18-1-4)=77;
    need(originalBuildingHouseEvolutionStep(evolving,evolution)==OriginalBuildingUpdateBlocker::None&&evolving.inputs.house->at(0x16-1-4)==2&&evolving.inputs.house->at(0x18-1-4)==77,"house part7 consumes model goods at exact omitted-padding offset and preserves decoy");
    auto upgraded=well;upgraded.building.wellImageInputs.emplace();upgraded.inputs.model=0;upgraded.inputs.modelUpgrade=0;upgraded.inputs.modelDesirability=10;auto heap_lifecycle=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& lifecycle=*heap_lifecycle;lifecycle.buildingModels.emplace();lifecycle.buildingModels->operator[](72)[10]=10;
    need(originalBuildingLifecycleStep(upgraded,lifecycle)==OriginalBuildingUpdateBlocker::None&&upgraded.inputs.model==1&&upgraded.building.wellImageInputs->word16==1&&lifecycle.buildingRedraws.count(7)==1,"phase40 inclusive desirability threshold upgrades model and existing Well selector");
    //Risk draw order:the eligible slot's damage draw precedes phase mismatch.
    auto heap_risks=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& risks=*heap_risks;risks.evolutionDisabled=false;risks.figureServices.emplace();risks.engineRegion=0;risks.terrain=std::vector<uint32_t>(51984);risks.terrainRandom=std::vector<uint8_t>(51984);risks.buildingModels.emplace();risks.buildingModels->operator[](33)[6]=2;risks.buildingModels->at(33)[7]=3;
    auto riskBuilding=field();riskBuilding.building.type=33;riskBuilding.building.imageInputs->gridIndex=1144;riskBuilding.inputs.industry.reset();riskBuilding.inputs.output=0;riskBuilding.inputs.fireRisk=5;riskBuilding.inputs.damageRisk=7;
    risks.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,riskBuilding.building}};risks.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,riskBuilding.inputs}};
    risks.terrainRandom->at(1144)=1;
    need(originalBuildingRiskStep(risks)==OriginalBuildingUpdateBlocker::None&&risks.buildingInputs->at(7).fireRisk==8&&risks.buildingInputs->at(7).damageRisk==12,"risk phase0 region0 adds collapse model7=3 and ignition model6=2 plus fixed3");
    risks.phase=44;risks.buildingInputs->at(7).damageRisk=999;riskBuilding.inputs=risks.buildingInputs->at(7);const auto riskRefusal=originalBuildingStateAfterUpdates(riskBuilding,risks,1);
    need(!riskRefusal.state&&!riskRefusal.context&&riskRefusal.refusedPhase==44&&risks.buildingInputs->at(7).damageRisk==999,"positive risk disaster remains atomic at44 instead of suppressing threshold1000");
    risks.buildingInputs->at(7).burning=risks.buildingInputs->at(7).suppression=-2;
    need(originalBuildingFireStep(risks)==OriginalBuildingUpdateBlocker::None&&risks.buildingInputs->at(7).burning==0&&
        risks.buildingInputs->at(7).suppression==0,"fire pass normalizes both aliases of negative burning before zero-fire exit");
    {auto scan=std::make_unique<OriginalBuildingUpdateContext>(risks);scan->disasters.emplace();
        for(size_t slot:{7u,10u,9u}){auto input=riskBuilding.inputs;input.alive=1;input.burning=1;
            input.parent=0;input.fireSuppressed=slot==9;
            scan->buildingInputs->insert_or_assign(slot,input);scan->buildings->insert_or_assign(slot,riskBuilding.building);}
        std::vector<size_t> slots{19};
        need(originalBuildingFireStep(*scan,&slots)==OriginalBuildingUpdateBlocker::None&&
            slots==std::vector<size_t>{7,10}&&scan->fireTotals[0]==2,
            "the fire scan replaces the prior list in slot order and excludes suppressed targets");}
    risks.effectDecayCounter=7;risks.effectGrid=std::vector<uint32_t>(51984,0);risks.activeSide=4;risks.cropBase=112*229;const size_t effectCell=112*229+1;
    risks.effectGrid->at(effectCell)=0xf8000039;
    need(originalBuildingMonumentStep(risks)==OriginalBuildingUpdateBlocker::None&&risks.effectGrid->at(effectCell)==0xf8000030&&risks.effectDecayCounter==0,"eighth monument pass decays packed3-bit lanes and preserves upper five bits");
    {auto heap_monument=std::make_unique<OriginalBuildingUpdateContext>(risks);auto& monument=*heap_monument;
        OriginalBuildingUpdateInputs crowded;crowded.house.emplace();crowded.alive=1;crowded.houseInUse=1;crowded.residents=400;crowded.watchRisk=70;
        monument.buildingInputs->emplace(9,crowded);monument.monthPart=3;monument.month=5;monument.elapsedYears=2;
        monument.houseRegistry=OriginalBuildingUpdateContext::HouseRegistry{120,{0,3,5,2}};
        need(originalBuildingMonumentStep(monument)==OriginalBuildingUpdateBlocker::None&&monument.houseRegistry->population==120&&
             monument.houseRegistry->date==std::array<int32_t,4>{0,3,5,2},"monument 350 threshold reads the same-part cached 517CC0 total");
        monument.monthPart=4;
        need(originalBuildingMonumentStep(monument)==OriginalBuildingUpdateBlocker::UnclosedPhase&&monument.houseRegistry->population==400&&
             monument.houseRegistry->date==std::array<int32_t,4>{45,4,5,2},"next month part recounts the registry before the threshold");
        monument.houseRegistry.reset();monument.monthPart.reset();
        need(originalBuildingMonumentStep(monument)==OriginalBuildingUpdateBlocker::UnclosedPhase&&!monument.houseRegistry,"undated monument context keeps a fresh count");}
    {
        OriginalFigureSavedServices draw;draw.randomHistory.emplace();
        need(originalBuildingHouseOffenderType(69,false,draw)==0&&draw.randomHistory->cursor==0,
            "house risk below 70 takes no random draw");
        for(const auto& [risk,expected]:std::array<std::pair<int,unsigned>,4>{{{70,14},{80,15},{85,16},{90,17}}}){
            need(originalBuildingHouseOffenderType(risk,false,draw)==expected,
                "first successful draw selects the highest eligible risk row");
        }
        need(originalBuildingHouseOffenderType(90,true,draw)==14&&draw.randomHistory->cursor==5,
            "deity five tests only the lowest risk row");
        draw.randomFirst=123;auto oracle=draw;
        for(int n=0;n<4;++n)need(originalFigureRandomNext(oracle)%1000>=5,"fixture misses all four checks");
        need(!originalBuildingHouseOffenderType(90,false,draw)&&draw.randomFirst==oracle.randomFirst&&
            draw.randomHistory->cursor==oracle.randomHistory->cursor,"unsuccessful risk draws consume all eligible rows");
    }
    auto heap_resetCounters=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& resetCounters=*heap_resetCounters;resetCounters.phase=47;resetCounters.phase47Counters={1,2,3,4};
    const auto resetResult=originalBuildingStateAfterUpdates(riskBuilding,resetCounters,1);
    need(resetResult.state&&resetResult.context->phase47Counters==std::array<int32_t,4>{}&&resetResult.context->counterCalls==1&&resetResult.context->phase==48,"phase47 clears four literal counters and advances to48");
    //An ordinary cycle tail with two independent production averages.
    auto heap_tailContext=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& tailContext=*heap_tailContext;tailContext.phase=50;tailContext.monthPart=0;tailContext.cycleTail.emplace();tailContext.cycleTail->alternateMode=false;tailContext.cycleTail->smoothedHealth=59;tailContext.cycleTail->healthTarget=80;
    tailContext.labor.emplace();tailContext.labor->difficulty=2;tailContext.populationTotal=400;tailContext.buildingTotals.emplace();tailContext.buildingTotals->staffedProducers[4]=2;tailContext.buildingTotals->staffedProducers[2]=1;tailContext.cycleTail->productionHistory={3,901,2,603};
    tailContext.buildings=std::map<size_t,OriginalBuildingFootprint>{{7,upgraded.building}};tailContext.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{7,upgraded.inputs}};tailContext.goodsRecords.emplace();tailContext.goods.emplace();tailContext.buildingInputs->at(7).word92=123;tailContext.buildingInputs->at(7).modelUpgrade=1;
    auto expiring=upgraded;expiring.inputs=tailContext.buildingInputs->at(7);auto wrapped=originalBuildingStateAfterUpdates(expiring,tailContext,1);
    need(wrapped.state&&wrapped.context->phase==0&&wrapped.context->monthPart==1&&wrapped.context->cycle==5&&wrapped.context->cycleTail->smoothedHealth==60&&wrapped.context->notificationEffects==std::vector<unsigned>{0xcf},"ordinary phase50 increments both clocks smooths health59 to60 and resets phase");
    need(wrapped.context->cycleTail->foodForecast==std::array<int32_t,2>{3604,901}&&wrapped.context->buildingInputs->at(7).word92==0&&wrapped.context->buildingInputs->at(7).modelUpgrade==0&&wrapped.context->buildingRedraws.count(7)==1,"cycle tail uses production averages and25 denominators then expires exact6F and saved92");
    auto heap_part2=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& part2=*heap_part2;part2.monthPart=1;part2.trade.emplace();part2.scenarioMonths=0;part2.statistics.emplace();part2.statistics->currentFaction=21;
    auto& timed=part2.trade->partners[0];timed.alive=1;timed.enabled=1;timed.reserveCountdown=1;timed.reserveAmount=2;timed.reserves={0,0,3,0,10};timed.relationTimers.resize(22);timed.relationTimers[21][0][32]=2;timed.relationTimers[21][1][32]=50;timed.relationTimers[21][0][33]=77;timed.relationTimers[21][1][33]=88;
    timed.relationTimers[0][0][32]=13;timed.relationTimers[0][1][32]=17;timed.relationTimers[20][0][0]=23;timed.relationTimers[20][1][0]=29;
    auto heap_savedPart2=std::make_unique<OriginalBuildingUpdateContext>(part2); const auto& savedPart2=*heap_savedPart2;
    need(originalBuildingCycleTailStep(part2)==OriginalBuildingUpdateBlocker::None&&part2.trade->partners[0].relationTimers[21][0][32]==1&&part2.trade->partners[0].relationTimers[21][1][32]==48&&part2.trade->partners[0].reserves[0]==3&&part2.trade->partners[0].reserves[2]==1,"part2 current faction21 decrements last timer and releases reserves before capacity increment");
    need(part2.trade->partners[0].relationTimers[21][0][33]==77&&part2.trade->partners[0].relationTimers[21][1][33]==88,"part2 preserves serialized34th timer outside33-entry decrement loop");
    need(part2.trade->partners[0].relationTimers[0]==savedPart2.trade->partners[0].relationTimers[0]&&part2.trade->partners[0].relationTimers[20]==savedPart2.trade->partners[0].relationTimers[20],"part2 preserves other faction child timers selected neither by592360 nor442040");
    auto heap_firstFaction=std::make_unique<OriginalBuildingUpdateContext>(savedPart2); auto& firstFaction=*heap_firstFaction;firstFaction.statistics->currentFaction=0;
    need(originalBuildingCycleTailStep(firstFaction)==OriginalBuildingUpdateBlocker::None&&firstFaction.trade->partners[0].relationTimers[0][0][32]==12&&firstFaction.trade->partners[0].relationTimers[0][1][32]==16&&firstFaction.trade->partners[0].relationTimers[21]==savedPart2.trade->partners[0].relationTimers[21],"part2 current faction0 selects first child and preserves last child");
    auto heap_missingFaction=std::make_unique<OriginalBuildingUpdateContext>(savedPart2); auto& missingFaction=*heap_missingFaction;missingFaction.statistics.reset();const auto missingFactionResult=originalBuildingStateAfterUpdates(expiring,missingFaction,1);
    need(!missingFactionResult.state&&!missingFactionResult.context&&missingFactionResult.blocker==OriginalBuildingUpdateBlocker::MonthlyCity&&missingFaction.monthPart==1,"part2 missing consumed faction refuses atomically through public API");
    auto heap_invalidFaction=std::make_unique<OriginalBuildingUpdateContext>(savedPart2); auto& invalidFaction=*heap_invalidFaction;invalidFaction.statistics->currentFaction=22;const auto invalidFactionResult=originalBuildingStateAfterUpdates(expiring,invalidFaction,1);
    need(!invalidFactionResult.state&&!invalidFactionResult.context&&invalidFactionResult.blocker==OriginalBuildingUpdateBlocker::InvalidState,"part2 out of range current faction refuses before child indexing");
    auto heap_part3=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& part3=*heap_part3;part3.monthPart=2;part3.cycleTail->currentHealthRating=147;
    auto heap_sentiment=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& sentiment=*heap_sentiment;sentiment.sentimentHypotheses=true;sentiment.populationTotal=100;sentiment.populationPeak=100;sentiment.treasury=10;
    sentiment.cityEmployment.emplace();sentiment.labor->sentiment=60;sentiment.labor->previousSentiment=60;
    sentiment.labor->sentimentReached350=0;sentiment.labor->wageBand=3;sentiment.houseModels.emplace();
    auto& sentimentModel=(*sentiment.houseModels)[0];sentimentModel.fill(0);sentimentModel[8]=1;sentimentModel[14]=2;
    sentiment.buildings->at(7).type=2;auto& sentimentHouse=sentiment.buildingInputs->at(7);sentimentHouse.alive=1;
    sentimentHouse.model=0;sentimentHouse.residents=100;sentimentHouse.houseInUse=1;sentimentHouse.house.emplace();sentimentHouse.house->fill(0);
    sentimentHouse.house->at(53-4)=1;sentimentHouse.sentimentFoodDelay=0;sentimentHouse.sentimentBuildingWeight=0;sentimentHouse.watchRisk=20;
    auto heap_monthlyFood=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& monthlyFood=*heap_monthlyFood;monthlyFood.scenarioFoodOverride=0;
    originalHouseSetGoodsWord(monthlyFood.buildingInputs->at(7).house->data(),originalHousePayloadBytes,0,12);
    need(originalBuildingMonthlyHouseFood(monthlyFood)==OriginalBuildingUpdateBlocker::None&&monthlyFood.labor->monthlyFoodConsumed==12&&
         *originalHouseGoodsWord(monthlyFood.buildingInputs->at(7).house->data(),originalHousePayloadBytes,0)==0&&
         monthlyFood.buildingInputs->at(7).house->at(53-4)==0,"monthly house food consumes available stock and clears its quality when exhausted");
    monthlyFood=sentiment;monthlyFood.scenarioFoodOverride=1;
    need(originalBuildingMonthlyHouseFood(monthlyFood)==OriginalBuildingUpdateBlocker::None&&
         *originalHouseGoodsWord(monthlyFood.buildingInputs->at(7).house->data(),originalHousePayloadBytes,0)==25&&
         monthlyFood.buildingInputs->at(7).house->at(53-4)==20,"scenario food override sets a quarter of residents and quality20");
    auto heap_wages=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& wages=*heap_wages;wages.accounting.emplace();wages.accounting->wages=30;wages.accounting->wagesPaid=10;
    wages.accounting->incomeOther=300;wages.accounting->expensesOther=20;wages.accounting->treasuryStart=500;
    wages.cityEmployment->employed=240;wages.treasury=400;
    need(originalBuildingMonthlyWages(wages,false)==OriginalBuildingUpdateBlocker::None&&*wages.treasury==340&&
         wages.accounting->wagesPaid==70&&wages.accounting->expenses==90&&wages.accounting->treasuryForecast==710,
         "monthly wages charge employed workers and refresh accounting totals");
    need(originalBuildingMonthlyWages(wages,true)==OriginalBuildingUpdateBlocker::None&&*wages.treasury==340,
         "monthly wages preserve the editor-mode early return");
    auto heap_deficit=std::make_unique<OriginalBuildingUpdateContext>(wages); auto& deficit=*heap_deficit;deficit.treasury=-1;deficit.labor->debtMonths=11;deficit.labor->sentimentShortages=2;
    need(originalBuildingMonthlyDebt(deficit)==OriginalBuildingUpdateBlocker::None&&deficit.labor->debtMonths==12&&
         deficit.labor->sentimentShortages==3&&deficit.notificationEffects.back()==224,"monthly debt advances its saved counter and emits the annual notice");
    need(originalBuildingTreasuryCounters(deficit)==OriginalBuildingUpdateBlocker::None&&deficit.cityCountA==12&&deficit.cityCountB==3&&
         deficit.labor->debtMonths==12&&deficit.labor->sentimentShortages==3,"negative treasury preserves both saved debt counters at phase4");
    auto heap_recovered=std::make_unique<OriginalBuildingUpdateContext>(deficit); auto& recovered=*heap_recovered;recovered.treasury=0;
    need(originalBuildingTreasuryCounters(recovered)==OriginalBuildingUpdateBlocker::None&&recovered.cityCountA==0&&recovered.cityCountB==0&&
         recovered.labor->debtMonths==0&&recovered.labor->sentimentShortages==0,"nonnegative treasury clears the saved counters and their phase4 mirrors");
    deficit.treasury=0;need(originalBuildingMonthlyDebt(deficit)==OriginalBuildingUpdateBlocker::None&&
         deficit.labor->debtMonths==0&&deficit.labor->sentimentShortages==0,"nonnegative treasury clears both debt counters");
    auto heap_productionRoll=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& productionRoll=*heap_productionRoll;productionRoll.cycleTail->monthlyProduction={17,23};
    productionRoll.cycleTail->monthlyStatistics={1,2,3,4,5,6,7,8,9};
    productionRoll.buildingTotals->producers[4]=4;productionRoll.buildingTotals->producers[2]=2;productionRoll.buildingTotals->producers[8]=8;
    need(originalBuildingMonthlyProduction(productionRoll)==OriginalBuildingUpdateBlocker::None&&
         productionRoll.cycleTail->productionHistory==std::array<int32_t,4>{4,17,2,23}&&
         productionRoll.cycleTail->monthlyProduction==std::array<int32_t,2>{0,0}&&
         productionRoll.cycleTail->monthlyStatistics==std::array<int32_t,9>{8,3,0,0,6,0,0,9,0},
         "monthly production rolls saved counters and clears current values");
    auto heap_rollover=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& rollover=*heap_rollover;rollover.monthPart=15;rollover.month=7;rollover.monthlyRolloverHypotheses=true;
    rollover.statistics.emplace();rollover.statistics->religionBonusEnabled=false;
    rollover.serviceCoverage=std::array<int32_t,11>{};
    rollover.scenarioMonths=11;rollover.scenarioMonthCounter=7;rollover.shortageNoticeCountdown=2;rollover.scenarioFoodOverride=0;rollover.labor->yearArrivals=17;
    rollover.cycleTail->populationHistory.emplace();rollover.labor->monthlyTimerActive=1;rollover.labor->monthlyTimerRemaining=4;
    rollover.accounting.emplace();rollover.accounting->wages=30;rollover.cityEmployment->employed=240;rollover.treasury=400;
    {auto health=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& first=health->buildingInputs->at(7);
        first.alive=1;first.residents=450;first.house->at(51)=8;first.house->at(40)=1;first.house->at(49)=20;
        auto second=first;second.residents=450;second.house->at(51)=2;second.house->at(40)=second.house->at(49)=0;
        health->buildingInputs->emplace(8,second);health->buildings->emplace(8,health->buildings->at(7));
        auto dead=first;dead.alive=4;dead.residents=100;health->buildingInputs->emplace(9,dead);health->buildings->emplace(9,health->buildings->at(7));
        health->cycleTail->healthScratch11392=9;health->cycleTail->healthScratch12067=10;
        need(originalBuildingMonthlyHealth(*health)==OriginalBuildingUpdateBlocker::None&&health->cycleTail->healthTarget==15&&
            health->cycleTail->healthHighPopulation==450&&health->cycleTail->healthHerbalistPopulation==450&&
            health->cycleTail->healthScratch11392==0&&health->cycleTail->healthScratch12067==0,
            "monthly health recount weights live houses and clears both saved scratch counters");
        health->statistics->religionBonusEnabled=true;health->statistics->religionBonus=6;
        need(originalBuildingMonthlyHealth(*health)==OriginalBuildingUpdateBlocker::None&&health->cycleTail->healthTarget==25,
            "health deity bonus adds ten after the population-weighted recount");}
    originalHouseSetGoodsWord(rollover.buildingInputs->at(7).house->data(),originalHousePayloadBytes,0,40);
    auto heap_strictRollover=std::make_unique<OriginalBuildingUpdateContext>(rollover); auto& strictRollover=*heap_strictRollover;strictRollover.monthlyRolloverHypotheses.reset();
    need(originalBuildingCycleTailStep(strictRollover)==OriginalBuildingUpdateBlocker::MonthlyCity&&strictRollover.monthPart==15&&strictRollover.labor->yearArrivals==17,
         "strict rollover refuses and preserves its calendar");
    {auto context=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*context;
        c.elapsedYears=-100;c.scenarioStartYears=-103;c.month=1;c.trade.emplace();
        auto& target=c.trade->partners[6];target.alive=1;target.kind=2;target.blocked=5;target.access.buy[7]=target.access.sell[25]=1;
        OriginalBuildingScenarioMessages messages;messages.count=2;auto& r=messages.records[1];
        r[2]=22;r[3]=2;r[20]=3;r[28]=6;r[36]=r[37]=255;r[96]=20;
        const auto notices=c.notificationEffects.size();
        originalBuildingMonthlyEventCounters(c,&messages);
        need(!r[40]&&target.blocked==5&&target.access.buy[7]&&target.access.sell[25],"city status waits for its scheduled month");
        c.month=2;originalBuildingMonthlyEventCounters(c,&messages);
        need(r[40]==4&&target.blocked==1&&!target.enabled&&!target.access.buy[7]&&!target.access.sell[25]&&messages.notificationPending&&
             c.notificationEffects.size()==notices+1&&c.notificationEffects.back()==224,
             "monthly unblock completes the event, preserves other target flags and emits OK");
        originalBuildingMonthlyEventCounters(c,&messages);
        need(c.notificationEffects.size()==notices+1,"completed status does not emit a second notice");}
    {auto context=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*context;
        c.elapsedYears=c.scenarioStartYears=-1934;c.month=4;c.trade.emplace();c.statistics->currentFaction=0;
        auto& target=c.trade->partners[13];target.alive=1;target.enabled=1;target.kind=2;target.faction=13;
        target.blocked=4;target.access.placeVisible=1;target.access.sourceGrid=13;
        target.relationship=target.relations[0].previousState=1;target.sells={6,17,0,0};target.access.sell[17]=1;
        auto& other=c.trade->partners[3];other=target;other.faction=3;other.access.sourceGrid=3;
        OriginalBuildingScenarioMessages messages;messages.count=2;auto& r=messages.records[0];
        r[2]=22;r[3]=5;r[28]=13;r[36]=r[37]=255;r[96]=20;
        auto& later=messages.records[1];later=r;later[3]=10;later[28]=3;const auto future=later;
        const auto notices=c.notificationEffects.size();
        const auto wait=[&]{
            originalBuildingMonthlyEventCounters(c,&messages);
            need(!r[40]&&target.blocked==4&&target.access.sell[17]&&c.notificationEffects.size()==notices,
                 "scheduled embargo remains intact outside admitted foreign city events");
        };
        wait();c.month=6;c.monthlyRolloverHypotheses=false;wait();
        c.monthlyRolloverHypotheses=true;target.access.placeVisible=0;wait();
        target.access.placeVisible=1;target.faction=12;wait();target.faction=13;
        c.statistics->currentFaction=13;wait();c.statistics->currentFaction=0;
        r[96]=21;wait();r[96]=20;r[42]=2;wait();r[42]=0;
        originalBuildingMonthlyEventCounters(c,&messages);
        need(r[40]==4&&!target.blocked&&target.enabled==1&&target.relationship==1&&
             target.relations[0].previousState==1&&!target.access.sell[17]&&messages.notificationPending&&
             c.notificationEffects.size()==notices+1&&c.notificationEffects.back()==224,
             "due visible foreign city event lifts embargo without granting trade");
        originalBuildingMonthlyEventCounters(c,&messages);
        need(c.notificationEffects.size()==notices+1&&later==future&&other.blocked==4&&other.enabled==1&&
             other.relationship==1&&other.access.sell[17],"one notice and no change to the future partner or event");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*eventContext;c.trade.emplace();
        c.monthlyRolloverHypotheses=true;c.statistics->currentFaction=0;c.labor->difficulty=2;
        auto& partner=c.trade->partners[5];partner.alive=1;partner.enabled=1;partner.kind=2;partner.faction=5;
        auto& relation=partner.relations[0];relation.state=1;relation.previousState=1;relation.value=50;
        c.trade->partners[0].relations[5].previousState=1;
        OriginalBuildingScenarioMessages m;m.count=1;auto& r=m.records[0];r[2]=40;r[46]=1;r[60]=5;r[96]=1;
        need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&(r[40]&4)&&
             relation.previousState==1&&m.notificationPending,"trade reply at relation 50 is refused and event completes");
        r[40]=0;r[46]=1;relation.value=51;m.notificationPending=false;
        need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&relation.previousState==0&&
             c.trade->partners[0].relations[5].previousState==0&&partner.relationship==0&&m.notificationPending,
             "trade reply above 50 opens both relations and emits its notice");
        r[40]=0;r[46]=1;relation.value=5;relation.tribute=41;
        need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::MonthlyCity&&r[46]==1&&!(r[40]&4),
             "unbound low-relation random reply remains atomic");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*eventContext;
     c.trade.emplace();c.statistics->currentFaction=0;c.labor->difficulty=2;c.treasury=19968;
     auto& p=c.trade->partners[5];p.alive=1;p.enabled=1;p.kind=2;p.faction=5;p.relationTimers.resize(22);p.cashGiftDivisor=0;
     auto& rel=p.relations[0];rel.state=1;rel.value=25;
     OriginalBuildingScenarioMessages m;m.count=1;auto& gift=m.records[0];gift[2]=1;gift[4]=29;gift[12]=0xc4;gift[13]=9;gift[46]=1;gift[48]=3;gift[60]=5;gift[96]=10;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==55&&
          p.relationTimers[0][1][29]==12&&(gift[40]&4),"cash gift applies the treasury-dependent factor to its real amount");
     rel.value=25;p.cashGiftDivisor=3;p.relationTimers[0][1][29]=0;gift[40]=0;gift[46]=1;gift[48]=3;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==35,
          "Qin P5 cash divisor reduces a 2500 gift to ten relation points");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*eventContext;
     c.trade.emplace();c.statistics->currentFaction=0;c.labor->difficulty=2;
     auto& p=c.trade->partners[10];p.alive=1;p.enabled=1;p.kind=2;p.faction=10;p.relationTimers.resize(22);
     auto& rel=p.relations[0];rel.state=1;rel.value=50;rel.previousState=1;c.trade->partners[0].relations[10].previousState=1;
     OriginalBuildingScenarioMessages m;m.count=2;auto& gift=m.records[0];gift[2]=1;gift[4]=10;gift[12]=8;gift[46]=1;gift[48]=3;gift[60]=10;gift[96]=10;
     auto& trade=m.records[1];trade[2]=40;trade[46]=1;trade[60]=10;trade[96]=1;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==52&&
          p.relationTimers[0][1][10]==12&&rel.previousState==0&&(gift[40]&4)&&(trade[40]&4),
          "an 800-wood gift changes the later same-month trade decision in event order");
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==52,
          "completed wood gift and trade reply do not repeat");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*eventContext;
     c.trade.emplace();c.statistics->currentFaction=0;c.labor->difficulty=2;
     auto& p=c.trade->partners[5];p.alive=1;p.enabled=1;p.kind=2;p.faction=5;p.relationTimers.resize(22);p.buys[0]=25;
     auto& rel=p.relations[0];rel.state=1;rel.value=42;
     OriginalBuildingScenarioMessages m;m.count=1;auto& gift=m.records[0];gift[2]=1;gift[4]=25;gift[12]=8;gift[46]=1;gift[48]=3;gift[60]=5;gift[96]=10;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==50&&p.relationTimers[0][1][25]==12,
          "800 pottery for a buyer uses its initial price and buyer multiplier");
     gift[40]=0;gift[46]=1;gift[48]=3;p.relationTimers[0][1][25]=16;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==54&&p.relationTimers[0][1][25]==28,
          "repeat pottery gift uses its own timer and half multiplier");
     gift[40]=0;gift[4]=24;gift[46]=1;gift[48]=3;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::None&&rel.value==59&&p.relationTimers[0][1][24]==12&&p.relationTimers[0][1][25]==28,
          "silk uses its initial price and independent timer");
     gift[40]=0;gift[4]=27;gift[46]=1;gift[48]=3;const auto before=rel.value;
     need(originalBuildingMonthlyEventCounters(c,&m)==OriginalBuildingUpdateBlocker::MonthlyCity&&rel.value==before&&gift[46]==1,
          "unsupported resource refuses without changing relation or event");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& events=*eventContext;events.trade.emplace();
        events.trade->partners[3].enabled=1;OriginalBuildingScenarioMessages messages;messages.count=4;
        auto& request=messages.records[0];request[2]=1;request[4]=25;request[28]=3;request[46]=2;request[48]=1;request[50]=1;
        auto& emissary=messages.records[1];emissary[2]=40;emissary[46]=235;emissary[47]=255;
        auto& disabled=messages.records[2];disabled=request;disabled[40]=1;
        auto& expiry=messages.records[3];expiry[2]=40;expiry[46]=1;
        need(originalBuildingMonthlyEventCounters(events,&messages)==OriginalBuildingUpdateBlocker::None&&
             detail::i16(request.data()+46)==1&&detail::i16(emissary.data()+46)==-22&&
             detail::i16(disabled.data()+46)==2&&detail::i16(expiry.data()+46)==1,
             "monthly event scan applies traced non-expiring counters and preserves unsupported branches");
        request[46]=2;events.trade->partners[3].blocked=4;
        need(originalBuildingMonthlyEventCounters(events,&messages)==OriginalBuildingUpdateBlocker::None&&request[46]==2,
             "blocked city does not enter admitted request branch");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& events=*eventContext;events.trade.emplace();
        events.statistics->currentFaction=13;auto& city=events.trade->partners[0];city.alive=1;city.enabled=1;city.kind=2;
        city.relations[13].state=1;city.relations[13].value=31;
        OriginalBuildingScenarioMessages messages;messages.count=1;auto& request=messages.records[0];
        request[2]=1;request[4]=25;request[38]=request[39]=255;request[46]=1;request[48]=1;request[50]=1;
        need(originalBuildingMonthlyEventCounters(events,&messages)==OriginalBuildingUpdateBlocker::None&&
             detail::i16(request.data()+46)==0&&detail::i16(request.data()+48)==5&&request[50]==0&&
             city.relations[13].value==6&&events.notificationEffects.back()==224,
             "admitted request expiry applies its relation penalty and notice");
        events.labor->difficulty=2;events.monthPart=0;originalBuildingQuarterlyLowRelation(events);
        need(city.relations[13].tribute==2,"quarterly low-relation update follows the expiry penalty");
        events.monthPart=3;originalBuildingQuarterlyLowRelation(events);
        need(city.relations[13].tribute==2,"low-relation update does not run on other parts");
        events.monthPart=4;originalBuildingQuarterlyLowRelation(events);
        need(city.relations[13].tribute==4,"next quarterly low-relation update adds again");
        city.relations[13].value=18;city.relations[13].tribute=0;
        originalBuildingQuarterlyLowRelation(events);originalBuildingQuarterlyLowRelation(events);
        need(city.relations[13].tribute==2,"quarterly relation 18 adds one on each admitted call");
        city.relations[13].value=6;
        need(originalBuildingMonthlyEventCounters(events,&messages)==OriginalBuildingUpdateBlocker::None&&
             (request[40]&4)&&detail::i16(request.data()+48)==5&&city.relations[13].value==6,
             "completed request marks its observed completion flag on the next scan");
        request[40]=0;
        request[46]=request[48]=request[50]=1;city.relations[13].value=31;
        auto& other=events.trade->partners[2];other.alive=1;other.enabled=1;other.kind=2;
        need(originalBuildingMonthlyEventCounters(events,&messages)==OriginalBuildingUpdateBlocker::None&&
             request[46]==1&&request[48]==1&&request[50]==1&&city.relations[13].value==31,
             "request expiry with another eligible city stays outside the admitted branch");}
    {auto context=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& c=*context;c.trade.emplace();
        c.statistics->currentFaction=4;c.elapsedYears=3;c.scenarioStartYears=0;c.month=0;
        auto& partner=c.trade->partners[7];partner.faction=7;partner.kind=2;auto& relation=partner.relations[4];
        relation.state=1;relation.value=6;relation.tribute=28;partner.access.buy[10]=partner.access.sell[5]=1;
        OriginalBuildingScenarioMessages m;m.count=3;
        for(unsigned n:{1u,2u}){auto& r=m.records[n];r[2]=40;r[3]=8;r[20]=1;r[40]=4;r[41]=1;}
        m.records[1][20]=3; // younger than one year: allocation advances to record 2.
        need(originalBuildingPartnerType22(c,&m,7)&&m.records[1][2]==40&&m.records[2][2]==22&&
             detail::u16(m.records[2].data())==2&&detail::i16(m.records[2].data()+28)==7&&
             detail::u32(m.records[2].data()+40)==0x124&&relation.value==18&&relation.tribute==0&&
             relation.previousState==1&&c.trade->partners[4].relations[7].previousState==1&&c.notificationEffects.back()==224&&
             !partner.access.buy[10]&&!partner.access.sell[5],
             "partner notice reuses first old eligible record and applies relation callback");
        relation.tribute=20;const auto before=m.records[2];
        need(!originalBuildingPartnerType22(c,&m,7)&&m.records[2]==before,"partner notice rejects unobserved threshold without mutation");}
    {auto eventContext=std::make_unique<OriginalBuildingUpdateContext>(rollover);auto& events=*eventContext;
        events.elapsedYears=3;events.scenarioStartYears=0;events.figureServices.emplace();
        events.figureServices->randomFirst=0x1234567;events.figureServices->randomSecond=0x7654321;
        events.figureServices->randomHistory=OriginalFigureRandomHistory{};
        OriginalBuildingScenarioMessages messages;messages.count=1;auto& record=messages.records[0];
        const auto put=[&](size_t at,int value){const auto bits=uint16_t(value);record[at]=uint8_t(bits);record[at+1]=uint8_t(bits>>8);};
        record[2]=26;record[3]=7;record[40]=6;record[44]=2;put(4,29);put(6,29);put(8,-1);put(10,-1);
        put(12,786);put(14,-1);put(16,700);put(18,1100);put(20,3);put(22,3);put(24,-1);put(26,-1);
        put(46,1);put(48,14);put(52,-1);put(100,-1);record[97]=6;record[98]=1;
        auto expected=*events.figureServices;const int amount=700+originalFigureRandomNext(expected)%401;
        const int setup=4+originalFigureRandomNext(expected)%5,variant=originalFigureRandomNext(expected)&1;
        need(originalBuildingMonthlyGiftRearm(events,&messages)==OriginalBuildingUpdateBlocker::None&&
             detail::i16(record.data()+12)==amount&&detail::i16(record.data()+20)==6&&detail::i16(record.data()+22)==6&&
             detail::i16(record.data()+46)==10&&detail::u16(record.data()+48)==0&&record[40]==2&&
             record[97]==setup&&record[98]==variant&&events.figureServices->randomFirst==expected.randomFirst&&
             events.figureServices->randomHistory->cursor==3,
             "repeatable completed gift re-arms its range and consumes the three observed setup draws");
        const auto unchanged=events.figureServices->randomFirst;
        need(originalBuildingMonthlyGiftRearm(events,&messages)==OriginalBuildingUpdateBlocker::None&&events.figureServices->randomFirst==unchanged,
             "a gift whose completed flag was cleared does not re-arm twice");}
    auto heap_yearBoundary=std::make_unique<OriginalBuildingUpdateContext>(rollover); auto& yearBoundary=*heap_yearBoundary;yearBoundary.month=0;yearBoundary.elapsedYears=12;
    yearBoundary.buildingLinks.emplace();OriginalFigureBuildingLink ordinaryHouse;ordinaryHouse.type=7;ordinaryHouse.alive=1;ordinaryHouse.accepting=true;ordinaryHouse.residents=12;
    auto eliteHouse=ordinaryHouse;eliteHouse.type=11;eliteHouse.residents=8;yearBoundary.buildingLinks->emplace(7,ordinaryHouse);yearBoundary.buildingLinks->emplace(8,eliteHouse);
    yearBoundary.buildingInputs->emplace(8,yearBoundary.buildingInputs->at(7));yearBoundary.buildings->emplace(8,yearBoundary.buildings->at(7));yearBoundary.accounting->buckets.emplace();
    yearBoundary.trade.emplace();yearBoundary.figureServices.emplace();yearBoundary.figureServices->randomHistory=OriginalFigureRandomHistory{};yearBoundary.disasters.emplace();
    need(originalBuildingAnnualPrelude(yearBoundary)==OriginalBuildingUpdateBlocker::None&&yearBoundary.cycleTail->annualHousePopulation==20&&
         yearBoundary.cycleTail->annualElitePopulation==8&&yearBoundary.cycleTail->annualUiFlag==0&&yearBoundary.cycleTail->annualManagerFlag==0&&
         yearBoundary.labor->statisticsPending==1,
         "annual prelude sets pending statistics and recounts accepting ordinary and elite houses");
    {auto narrow=std::make_unique<OriginalBuildingUpdateContext>(yearBoundary);narrow->labor.reset();
        need(originalBuildingAnnualPrelude(*narrow)==OriginalBuildingUpdateBlocker::None&&narrow->cycleTail->annualHouseRegistryFlag==1,
             "annual prelude retains its narrower context when labor is absent");}
    yearBoundary.labor->statisticsPending=0;
    {auto heap_finance=std::make_unique<OriginalBuildingUpdateContext>(yearBoundary); auto& finance=*heap_finance;auto& a=*finance.accounting;auto& b=*a.buckets;a.taxReceived=3;a.taxOther=4;a.wagesPaid=8;
        b.exports=5;b.otherIncome11440=6;b.otherIncome11061=7;b.imports=9;b.expense10534=10;b.expense11161=11;
        b.expense10514=12;b.expense11400=13;b.tribute=14;a.tributeIncomeComponent=14;finance.dispatchedProduction[35]=27;
        finance.buildingInputs->at(7).house->at(57)=42;
        need(originalBuildingAnnualFinance(finance)==OriginalBuildingUpdateBlocker::None&&b.priorTax==7&&b.priorWages==8&&b.priorExports==5&&
             b.priorImports==9&&b.priorExpense10514==12&&b.priorExpense11400==13&&b.priorTribute==14&&
             a.incomeReceived==25&&a.expensesPaid==38&&a.actualProfit==-13&&a.treasuryStart==400&&
             finance.previousYearProduction[35]==27&&finance.dispatchedProduction[35]==0&&finance.buildingInputs->at(7).house->at(57)==0,
             "annual finance rolls distinct saved buckets, accepting house ledger and production before quota reset");}
    {auto heap_quota=std::make_unique<OriginalBuildingUpdateContext>(yearBoundary); auto& quota=*heap_quota;quota.trade->partners[0].alive=1;quota.trade->partners[0].quotaUsed.fill(9);quota.trade->partners[1].quotaUsed.fill(7);
        auto expected=*quota.figureServices;const unsigned wind=originalFigureRandomNext(expected)&7u;
        need(originalBuildingAnnualQuotaAndWind(quota)==OriginalBuildingUpdateBlocker::None&&quota.trade->partners[0].quotaUsed[0]==9&&
             quota.trade->partners[0].quotaUsed[1]==0&&quota.trade->partners[0].quotaUsed[28]==0&&quota.trade->partners[0].quotaUsed[29]==9&&
             quota.trade->partners[1].quotaUsed[1]==7&&quota.disasters->windDirection==wind&&quota.figureServices->randomFirst==expected.randomFirst,
             "annual reset clears the live partner's 28 resource quotas and draws wind once from the saved RNG");}
    {auto annual=std::make_unique<OriginalBuildingUpdateContext>(yearBoundary);
        annual->figureServices->arsonCounters=std::array<uint32_t,3>{5,6,7};annual->figureServices->population.emplace();
        annual->figureServices->population->theftsMonth=8;annual->figureServices->population->theftsYear=9;
        need(originalBuildingCycleTailStep(*annual)==OriginalBuildingUpdateBlocker::None&&annual->month==1&&
             annual->monthPart==0&&annual->elapsedYears==13&&annual->labor->statisticsPending==1&&
             annual->figureServices->arsonCounters==std::optional<std::array<uint32_t,3>>({0,0,0})&&
             annual->figureServices->population->theftsMonth==0&&annual->figureServices->population->theftsYear==0,
             "year rollover resets both theft and arson counters in the annual branch");}
    // Campaign Creator guide p.26: yearly production starts in February;
    // annual rollover, stock imports and victory are different predicates.
    {
        using Kind=OriginalScenarioGoal::Kind;
        auto fiscal=std::make_unique<OriginalBuildingUpdateContext>(yearBoundary);
        std::vector<OriginalScenarioGoal> goals{{Kind::YearlyProduction,26,400,0},{Kind::Treasury,0,INT32_MAX,0}};
        bool victory=false;
        const auto close=[&](unsigned month){
            fiscal->month=uint8_t(month);fiscal->monthPart=15;
            need(originalBuildingCycleTailWithAnnualStep(*fiscal,std::nullopt,nullptr,std::nullopt,&goals,&victory)==
                OriginalBuildingUpdateBlocker::None,"explicit synthetic monthly boundary should run production rollover");
        };
        fiscal->dispatchedProduction[26]=300; // three loads of carved jade
        fiscal->dispatchedProduction[17]=800; // raw jade; not the goal commodity
        fiscal->dispatchedProduction[7]=500;  // wheat; not the goal commodity
        fiscal->accounting->buckets->imports=28;
        close(0); // January -> February
        need(fiscal->month==1&&fiscal->previousYearProduction[26]==300&&
            fiscal->dispatchedProduction[26]==0&&goals[0].current==300&&!victory,
            "January closes 300 carved jade into the prior production year, not raw jade, wheat or imports");
        fiscal->dispatchedProduction[26]=100;
        close(1); // February -> March
        need(fiscal->month==2&&fiscal->previousYearProduction[26]==300&&
            fiscal->dispatchedProduction[26]==100&&goals[0].current==300&&!victory,
            "a new February load must not add to January's separate yearly target");
        fiscal->dispatchedProduction[26]=400;close(0);
        need(fiscal->previousYearProduction[26]==400&&goals[0].current==400&&!victory,
            "one qualifying carved-jade year earns the goal without claiming campaign victory");
        fiscal->dispatchedProduction[26]=100;close(0);
        need(fiscal->previousYearProduction[26]==100&&goals[0].current==400&&!victory,
            "a later below-target year does not revoke the earned best-year amount");
    }
    yearBoundary.figureServices->randomHistory.reset();
    need(originalBuildingCycleTailStep(yearBoundary)==OriginalBuildingUpdateBlocker::MissingContext&&yearBoundary.month==0&&
         yearBoundary.monthPart==15&&yearBoundary.elapsedYears==12&&yearBoundary.treasury==400&&yearBoundary.labor->statisticsPending==0,
         "year rollover with missing RNG history retains the whole unpublished transaction");
    // 55B915: the debt loss is evaluated after the monthly balance and after victory.
    const auto checkDebtOutcome=[&](int initialDebt,int cash,int target,bool expectedLoss,bool expectedVictory){
        auto city=std::make_unique<OriginalBuildingUpdateContext>(rollover);
        city->phase=50;city->elapsedYears=1;city->populationTotal=200;city->treasury=cash;
        city->labor->debtMonths=initialDebt;
        std::vector<OriginalScenarioGoal> goals{{OriginalScenarioGoal::Kind::Population,0,target,0}};
        bool victory=false,loss=false;
        const auto result=originalBuildingCycleTailWithAnnualStep(*city,std::nullopt,nullptr,std::nullopt,&goals,&victory,std::nullopt,&loss);
        if(result!=OriginalBuildingUpdateBlocker::None||loss!=expectedLoss||victory!=expectedVictory)
            std::cerr<<"debt case "<<initialDebt<<" cash "<<cash<<" target "<<target<<" result "<<int(result)<<" loss "<<loss<<" victory "<<victory<<"\n";
        need(result==OriginalBuildingUpdateBlocker::None&&loss==expectedLoss&&victory==expectedVictory,
             "monthly debt loss respects threshold, nonnegative reset and victory priority");
    };
    checkDebtOutcome(34,-1000,201,false,false);
    checkDebtOutcome(35,-1000,201,true,false);
    checkDebtOutcome(35,1000,201,false,false);
    checkDebtOutcome(35,-1000,100,false,true);
    // The goal check follows the wage payment. Displayed population can already
    // exceed the target while the count in accepting houses is still short.
    const auto checkGoalRollover=[&](int populationTarget,int treasuryTarget,bool expectedVictory){
        auto city=std::make_unique<OriginalBuildingUpdateContext>(rollover);
        city->phase=50;city->elapsedYears=1;city->populationTotal=200;
        auto& house=city->buildingInputs->at(7);
        house.word92=9;
        std::vector<OriginalScenarioGoal> goals{
            {OriginalScenarioGoal::Kind::Population,0,populationTarget,0},
            {OriginalScenarioGoal::Kind::Treasury,0,treasuryTarget,0}};
        bool victory=false;
        const auto outcome=originalBuildingCycleTailWithAnnualStep(*city,std::nullopt,nullptr,std::nullopt,&goals,&victory);
        need(outcome==OriginalBuildingUpdateBlocker::None&&city->month==8&&city->monthPart==0&&
             goals[0].current==200&&goals[1].current==340&&victory==expectedVictory&&
             city->buildingInputs->at(7).word92==(expectedVictory?9:0),
             "month-end victory requires both registry population and post-wage treasury before the ordinary tail");
    };
    checkGoalRollover(101,340,false);
    checkGoalRollover(100,341,false);
    checkGoalRollover(100,340,true);
    for(const bool heroPresent:{false,true}){
        auto city=std::make_unique<OriginalBuildingUpdateContext>(rollover);
        city->trade.emplace();
        city->statistics->currentFaction=0;
        city->statistics->religionBonusEnabled=heroPresent;
        city->statistics->religionBonus=0;
        city->statistics->alternateBuilding=8;
        OriginalBuildingFootprint palace;palace.slot=8;palace.type=110;
        city->buildings->emplace(8,palace);
        auto& animals=city->buildingInputs->operator[](8);
        animals.alive=3;animals.menagerieAnimals=std::array<uint8_t,9>{1,0,2,0,0,1};
        animals.modelUpgrade=0;
        for(unsigned faction:{1u,2u}){
            auto& partner=city->trade->partners[faction];
            partner.alive=1;partner.faction=uint8_t(faction);
            partner.access.visibleCityCount=1;
        }
        auto& conquered=city->trade->partners[2].relations[0];
        conquered.state=2;conquered.war=1;
        std::vector<OriginalScenarioGoal> goals{{OriginalScenarioGoal::Homage,0,2,1},
            {OriginalScenarioGoal::AlliedCities,0,1,0},{OriginalScenarioGoal::Conquer,0,1,0},
            {OriginalScenarioGoal::Menagerie,0,3,0}};
        bool victory=false;
        const auto outcome=originalBuildingCycleTailWithAnnualStep(*city,std::nullopt,nullptr,std::nullopt,&goals,&victory);
        need(outcome==OriginalBuildingUpdateBlocker::None&&goals[0].current==1+int(heroPresent)&&
             goals[1].current==1&&goals[2].current==1&&goals[3].current==3&&victory==heroPresent,
             "four goal predicates share the rollover gate, after the resident hero month is credited");
        city->trade->partners[2].relations[0].war=2;
        need(originalBuildingCampaignGoalCurrent(*city,goals[1])==0&&originalBuildingCampaignGoalCurrent(*city,goals[2])==0,
             "the player city becoming a vassal suppresses both diplomatic counts");
    }
    // 55B6A0's required monument arm: 5604C0 fails without a live matching
    // main part, wins once 565410 reaches 100, and refuses a partial one.
    const auto checkMonumentRollover=[&](std::optional<std::vector<OriginalBuildingMonumentRecord>> registry,
        OriginalBuildingUpdateBlocker expected,bool expectedVictory,const char* message,bool defined=true){
        auto city=std::make_unique<OriginalBuildingUpdateContext>(rollover);
        city->phase=50;city->elapsedYears=1;city->populationTotal=200;city->monumentRegistry=std::move(registry);
        city->buildingInputs->at(7).word92=9;
        if(defined)city->monumentDefinitions=std::map<uint16_t,std::vector<int8_t>>{{0x101,{14,16,17}}};
        std::vector<OriginalScenarioGoal> goals{{OriginalScenarioGoal::Kind::Treasury,0,340,0},{OriginalScenarioGoal::Kind::Monument,0x56,1,1}};
        bool victory=false;const auto month=city->month;
        const auto outcome=originalBuildingCycleTailWithAnnualStep(*city,std::nullopt,nullptr,std::nullopt,&goals,&victory);
        const bool published=outcome==OriginalBuildingUpdateBlocker::None;
        need(outcome==expected&&victory==expectedVictory&&goals[0].current==(published?340:0)&&goals[1].current==(published?int(expectedVictory):1)&&
             city->month==(published?8:*month)&&(!published||city->buildingInputs->at(7).word92==(expectedVictory?9:0)),message);
    };
    using Wall=std::vector<OriginalBuildingMonumentRecord>;
    checkMonumentRollover(Wall{},OriginalBuildingUpdateBlocker::None,false,
        "monument goal without a registry monument fails and clears its saved flag");
    checkMonumentRollover(Wall{{0,0x101,1,0,0,10},{5,0x101,1,2,5,2},{6,0x101,0,0,6,10},{7,0x50,1,0,7,8}},
        OriginalBuildingUpdateBlocker::None,false,"slot 0, later parts, dead mains and other types are not 565410 candidates");
    const Wall complete{{8,0x101,3,0,8,10},{9,0x101,1,1,9,11},{10,0x101,1,2,10,2}};
    checkMonumentRollover(complete,OriginalBuildingUpdateBlocker::None,true,
        "a complete wall-range monument meets the goal at month end and wins with the treasury");
    auto partial=complete;partial[2].phase=1;
    checkMonumentRollover(partial,OriginalBuildingUpdateBlocker::MonumentConstruction,false,
        "a partially built candidate refuses: unmodeled construction can still finish it");
    checkMonumentRollover(complete,OriginalBuildingUpdateBlocker::MissingContext,false,"a live candidate needs the startup part definitions",false);
    checkMonumentRollover(std::nullopt,OriginalBuildingUpdateBlocker::MissingContext,false,"unknown monument registry refuses");
    need(originalBuildingCycleTailStep(rollover)==OriginalBuildingUpdateBlocker::None&&rollover.monthPart==0&&rollover.month==8&&
         rollover.scenarioMonths==12&&rollover.scenarioMonthCounter==8&&*rollover.treasury==340&&rollover.labor->monthlyFoodConsumed==25&&
         rollover.labor->monthlyTimerRemaining==3&&rollover.shortageNoticeCountdown==1&&
         rollover.cycleTail->populationHistory->values[0]==100&&rollover.cycleTail->populationHistory->cursor==1&&
         rollover.cycleTail->previousMonthArrivals==17&&rollover.labor->yearArrivals==0,
         "month rollover publishes wages, food, saved counters, population history and new calendar together");
    auto heap_strictSentiment=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& strictSentiment=*heap_strictSentiment;strictSentiment.sentimentHypotheses.reset();
    need(originalBuildingSentimentStep(strictSentiment)==OriginalBuildingUpdateBlocker::MonthlyCity&&strictSentiment.labor->sentiment==60,"strict sentiment refuses before publishing any assumed inputs");
    need(originalBuildingSentimentStep(sentiment)==OriginalBuildingUpdateBlocker::None&&sentiment.labor->sentiment==64&&
         sentiment.buildingInputs->at(7).watchRisk==12&&sentiment.buildingInputs->at(7).sentimentFoodDelay==0,
         "sentiment reconciles houses, updates their state and combines food and unemployment contributions");
    auto heap_sentimentTail=std::make_unique<OriginalBuildingUpdateContext>(sentiment); auto& sentimentTail=*heap_sentimentTail;sentimentTail.monthPart=7;sentimentTail.labor->sentiment=60;sentimentTail.labor->previousSentiment=60;
    sentimentTail.buildingInputs->at(7).watchRisk=90;sentimentTail.cycleTail->currentHealthRating=149;
    need(originalBuildingCycleTailStep(sentimentTail)==OriginalBuildingUpdateBlocker::None&&sentimentTail.monthPart==8&&
         sentimentTail.cycleTail->previousHealthRating==149&&sentimentTail.cycleTail->currentHealthRating==148&&
         sentimentTail.labor->sentimentHouseRating==19,"part8 publishes the post-sentiment house rating and its previous value");
    const auto taxTable=originalBuildingSentimentTaxTable("{0,0,0,0,0,0}{3,0,0,0,0,0}{7,0,0,-3,0,0}{9,0,0,0,0,0}{11,0,0,0,0,0}{15,0,0,0,0,0}{20,0,0,0,0,0}");
    auto heap_taxSentiment=std::make_unique<OriginalBuildingUpdateContext>(strictSentiment); auto& taxSentiment=*heap_taxSentiment;taxSentiment.sentimentHypotheses=true;taxSentiment.sentimentTaxTable=taxTable;
    taxSentiment.accounting.emplace();taxSentiment.accounting->taxRate=7;taxSentiment.labor->sentimentTaxable=11;
    taxSentiment.labor->sentimentReached350=1;
    need(taxTable&&originalBuildingSentimentStep(taxSentiment)==OriginalBuildingUpdateBlocker::None&&taxSentiment.labor->sentiment==61,
         "saved tax model selects nearest rate and difficulty contribution before applying sentiment");
    auto eventSentimentHeap=std::make_unique<OriginalBuildingUpdateContext>(strictSentiment);auto& eventSentiment=*eventSentimentHeap;eventSentiment.sentimentHypotheses=true;eventSentiment.accounting.emplace();
    eventSentiment.labor->sentimentEventAdjustment=-120;
    need(originalBuildingSentimentStep(eventSentiment)==OriginalBuildingUpdateBlocker::None&&
        eventSentiment.labor->sentimentReason==6&&eventSentiment.accounting->festivalCount==6,
        "saved event adjustment participates in worst sentiment reason before buildings");
    need(!originalBuildingSentimentTaxTable("{0,0,0,0,0,0}"),"incomplete tax model is unavailable rather than padded");
    need(originalBuildingCycleTailStep(part3)==OriginalBuildingUpdateBlocker::None&&part3.notificationEffects.back()==0xd6,"part3 rating147 needs no unused previous-rating premise");
    part3=tailContext;part3.monthPart=2;part3.cycleTail->currentHealthRating=151;
    need(originalBuildingCycleTailStep(part3)==OriginalBuildingUpdateBlocker::MonthlyCity,"part3 rating151 requires previous notification rating when consumed");
    auto heap_forecast=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& forecast=*heap_forecast;forecast.engineRegion=0;forecast.activeSide=20;forecast.cropBase=229;forecast.terrain=std::vector<uint32_t>(51984);forecast.cycleTail->cropQuality=std::vector<uint8_t>(51984,100);
    auto cropForecast=field(196).building;cropForecast.x=3;cropForecast.y=4;cropForecast.imageInputs->gridIndex=1144;
    need(originalBuildingCropForecast(cropForecast,forecast)==69,"forecast preserves single precision .01 rounding before extended rate multiplication");
    {auto hemp=field(194,3750,0x8000);hemp.building.x=3;hemp.building.y=4;hemp.building.imageInputs->gridIndex=1144;
        auto harvest=forecast;harvest.engineRegion=1;harvest.elapsedYears=-1603;harvest.harvestFestivalDeity=-1;
        harvest.harvestYieldHostRounding=true;harvest.cycleTail->cropQuality.assign(51984,65);
        need(originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest)==13,"harvest yield uses traced progress, region and field quality");
        hemp.inputs.industry->at(0)=uint8_t(4252);hemp.inputs.industry->at(1)=uint8_t(4252>>8);
        need(originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest)==15,"harvest yield truncates the second observed progress");
        hemp.inputs.industry->at(0)=uint8_t(9875);hemp.inputs.industry->at(1)=uint8_t(9875>>8);
        need(originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest)==35,"harvest yield reproduces the observed mature field");
        hemp.inputs.industry->at(0)=uint8_t(4190);hemp.inputs.industry->at(1)=uint8_t(4190>>8);
        need(originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest)==14,"harvest yield reproduces the observed fourth field");
        harvest.harvestFestivalDeity.reset();need(!originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest),
            "strict harvest refuses an unbound festival mode");harvest.harvestFestivalDeity=-1;
        harvest.harvestYieldHostRounding.reset();need(!originalBuildingHarvestYield(hemp.building,hemp.inputs,harvest),
            "strict harvest refuses the unverified host rounding premise");}
    {auto wheat=field(195,7000,0);wheat.building.x=3;wheat.building.y=4;wheat.building.imageInputs->gridIndex=1144;
        auto harvest=forecast;harvest.engineRegion=0;harvest.elapsedYears=-1603;harvest.harvestFestivalDeity=-1;
        harvest.harvestYieldHostRounding=true;harvest.cycleTail->cropQuality.assign(51984,80);
        need(originalBuildingHarvestYield(wheat.building,wheat.inputs,harvest)==39,"wheat harvest uses row0 rate and quality");
        harvest.harvestFestivalDeity=0;
        need(originalBuildingHarvestYield(wheat.building,wheat.inputs,harvest)==78,"wheat festival boost comes from deity0 only");
        harvest.harvestFestivalDeity=1;
        need(originalBuildingHarvestYield(wheat.building,wheat.inputs,harvest)==39,"deity1 does not boost wheat");
        harvest.harvestFestivalDeity=2;
        need(originalBuildingHarvestYield(wheat.building,wheat.inputs,harvest)==39,"deity2 does not boost wheat");}
    //Stall road query walks parent-owned pavement;bay ordinal is a saved
    //index,not the requested resource number or the parent's total stock.
    auto heap_stallContext=std::make_unique<OriginalBuildingUpdateContext>(context(OriginalBuildingUpdateScope::AdmittedTicks)); auto& stallContext=*heap_stallContext;stallContext.cropBase=229;stallContext.terrain=std::vector<uint32_t>(51984);stallContext.terrainOwners=std::vector<uint16_t>(51984);stallContext.roadNetworks.resize(51984);stallContext.rankedNetworks[0]=2;
    auto stallState=field();stallState.building.type=66;stallState.building.size=2;stallState.building.x=3;stallState.building.y=4;stallState.building.imageInputs->gridIndex=1144;
    stallState.inputs.industry.reset();stallState.inputs.parentSlot=6;stallState.inputs.stallResourceIndex=2;stallState.inputs.workers=8;stallState.inputs.spawnCounter=2;
    auto stallParent=stallState.building;stallParent.slot=6;stallParent.type=59;stallParent.imageInputs->marketOrientation=0;
    stallContext.buildings=std::map<size_t,OriginalBuildingFootprint>{{6,stallParent},{7,stallState.building}};stallContext.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{6,{}},{7,stallState.inputs}};stallContext.buildingInputs->at(6).operational=100;
    stallContext.terrainOwners->at(916)=6;stallContext.roadNetworks[1828]=2;stallContext.employmentModel=OriginalBuildingEmployment{{66,8}};stallContext.goods.emplace();stallContext.goods->policies.resize(1);stallContext.buildingLinks=std::map<size_t,OriginalFigureBuildingLink>{{6,{}},{7,{}}};
    stallContext.buildingLinks->at(6).storagePolicy=0;stallContext.buildingLinks->at(6).marketStorage=std::vector<OriginalStorageCompartment>(6);stallContext.buildingLinks->at(6).marketStorage->at(2)={28,400,400};
    need(originalBuildingStallHook(stallState,stallContext)==OriginalBuildingUpdateBlocker::None&&stallState.inputs.network==2&&stallState.inputs.spawnCounter==3&&stallContext.stallHookRoadAccess->at(7).x==3&&stallContext.stallHookRoadAccess->at(7).y==7,"Stall parent pavement maps to actual Market entrance and resource28 capacity400");
    stallContext.stallHookOrdinal=0;stallContext.buildingLinks->at(6).marketStorage->at(2).amount=399;
    need(originalBuildingStallHook(stallState,stallContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,"Stall saved bay399 reaches supplier boundary below resource28 capacity400");
    OriginalFigureBuildingLink exportBay;exportBay.storagePolicy=0;exportBay.storage=std::vector<OriginalStorageCompartment>{{19,20,400}};OriginalFigureGoodsServices exportGoods;exportGoods.policies.resize(1);exportGoods.policies[0].accept[19]=3;
    need(originalBuildingStorageExport(exportBay,exportGoods,50,true)==19&&originalBuildingStorageExport(exportBay,exportGoods,49,true)==-1,"storage export accepts earliest mode3 bay only from staffing50");
    exportGoods.policies[0].accept[1]=2;exportGoods.policies[0].limit[1]=1;
    need(originalBuildingStorageExport(exportBay,exportGoods,50,true)==0,"storage mode2 unmet limit precedes a stocked mode3 resource");
    auto hookStation=well;hookStation.building.type=58;hookStation.inputs.hookIndustry.emplace();hookStation.inputs.hookIndustry->fill(0);hookStation.inputs.model=0;hookStation.inputs.workers=8;hookStation.inputs.available=0;hookStation.inputs.suppression=99;
    auto heap_stationContext=std::make_unique<OriginalBuildingUpdateContext>(service); auto& stationContext=*heap_stationContext;stationContext.employmentModel=OriginalBuildingEmployment{{58,8}};stationContext.buildingLinks->at(7).storagePolicy=0;stationContext.buildingLinks->at(7).storage.emplace();stationContext.goods.emplace();stationContext.goods->policies.resize(1);stationContext.trade.emplace();
    need(originalBuildingStorageHook(hookStation,stationContext)==OriginalBuildingUpdateBlocker::None&&hookStation.inputs.available==1&&hookStation.inputs.suppression==99,"TradingStation hook writes runtime48 availability while preserving legacy suppression contract");
    stationContext.trade->partners[0].buys[0]=19;stationContext.goods->policies[0].trade[19]=5;
    stationContext.buildingLinks->at(7).storage->push_back({19,100,400});
    need(originalBuildingStorageHook(hookStation,stationContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20&&
         originalBuildingStorageHook(hookStation,stationContext,true)==OriginalBuildingUpdateBlocker::None,
         "station cargo permission hypothesis remains opt-in and strict calls refuse");
    for(const unsigned resource:{14u,17u,20u}){
        auto state=hookStation;
        auto ctx=std::make_unique<OriginalBuildingUpdateContext>(stationContext);
        ctx->stationNetworkMode=0;
        ctx->figureSpeechCounts->at(254)=1;
        ctx->freeFigureSlots={19,18};
        ctx->trade->partners[0].buys.fill(0);
        ctx->trade->partners[0].sells[0]=resource;
        ctx->goods->policies.resize(2);
        ctx->goods->policies[0].trade[resource]=5;
        ctx->goods->trade5[resource]=500;
        auto& station=ctx->buildingLinks->at(7);
        station.type=58;
        station.storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
        station.storage->at(0)={resource,400,400};
        station.storage->at(1)={resource,100,400};
        auto& warehouse=(*ctx->buildingLinks)[8];
        warehouse.type=54;warehouse.alive=1;warehouse.workers=4;warehouse.category=station.category;
        warehouse.roadAccess=1;warehouse.roadDistance=1;warehouse.storagePolicy=1;
        warehouse.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        auto& receiver=ctx->goods->policies[1];
        receiver.limit[resource]=399;
        need(originalBuildingStorageHook(state,*ctx,true,resource==17)==OriginalBuildingUpdateBlocker::None&&
            ctx->allocatedFigures.empty()&&ctx->goods->trade5[resource]==500,
            "import station waits for warehouse space for a whole 400-unit load");
        receiver.limit[resource]=400;
        if(resource==17){
            need(originalBuildingStorageHook(state,*ctx,false)==OriginalBuildingUpdateBlocker::BuildingVirtual20&&
                originalBuildingStorageHook(state,*ctx,true)==OriginalBuildingUpdateBlocker::None&&
                ctx->allocatedFigures.empty()&&ctx->goods->trade5[17]==500,"strict and nonplayable paths do not issue jade");
            receiver.accept[17]=1;
            need(originalBuildingStorageHook(state,*ctx,true,true)==OriginalBuildingUpdateBlocker::None&&
                ctx->allocatedFigures.empty(),"jade needs an accepting warehouse");
            receiver.accept[17]=0;++warehouse.category;
            need(originalBuildingStorageHook(state,*ctx,true,true)==OriginalBuildingUpdateBlocker::None&&
                ctx->allocatedFigures.empty(),"jade cannot dispatch across networks");
            --warehouse.category;
        }
        need(originalBuildingStorageHook(state,*ctx,true,resource==17)==OriginalBuildingUpdateBlocker::None&&
            ctx->allocatedFigures==std::vector<size_t>{19}&&station.cargoFigures[0]==19&&
            state.inputs.hookIndustry->at(0x70-4)==19,"import station registers a single outbound cart");
        const auto& load=ctx->figures->at(19);
        need(load.type==21&&load.owner==7&&load.subtype==resource&&load.resource==0&&load.amount==400&&
            load.action==(resource==20?15:14)&&load.effectAnimation==0&&station.storage->at(0).amount==100&&
            station.storage->at(1).resource==0&&ctx->goods->trade5[resource]==100&&ctx->goods->warehouse[resource]==0,
            "outbound stone, jade and lacquer use their own team and debit only the station");
        need(originalBuildingStorageHook(state,*ctx,true,resource==17)==OriginalBuildingUpdateBlocker::None&&
            ctx->allocatedFigures.size()==1&&ctx->goods->trade5[resource]==100,
            "occupied station cargo slot prevents a second withdrawal");
    }
    {auto state=hookStation;auto ctx=std::make_unique<OriginalBuildingUpdateContext>(stationContext);
        ctx->stationNetworkMode=0;ctx->figureSpeechCounts->at(254)=1;ctx->freeFigureSlots={19,18};
        ctx->trade->partners[0].buys.fill(0);ctx->trade->partners[0].sells.fill(0);
        ctx->trade->partners[0].buys[0]=19;ctx->trade->partners[0].buys[1]=24;
        ctx->goods->policies.resize(2);ctx->goods->policies[0].trade[24]=7;ctx->goods->policies[0].limit[24]=400;
        auto& station=ctx->buildingLinks->at(7);station.type=58;station.roadX=5;station.roadY=6;
        station.storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
        auto& warehouse=(*ctx->buildingLinks)[8];warehouse.type=54;warehouse.alive=1;warehouse.roadAccess=1;
        warehouse.roadDistance=1;warehouse.category=3;warehouse.storagePolicy=1;warehouse.roadX=7;warehouse.roadY=6;
        warehouse.storage=std::vector<OriginalStorageCompartment>{{24,400,400}};
        ctx->cropBase=0;ctx->movement.emplace();ctx->movement->cells.assign(51984,0);ctx->roadNetworks.assign(51984,3);
        need(originalBuildingStorageHook(state,*ctx,true)==OriginalBuildingUpdateBlocker::None&&
             ctx->allocatedFigures==std::vector<size_t>{19}&&station.cargoFigures[1]==19,
             "silk export dispatches on the second partner resource ordinal");
        const auto& cart=ctx->figures->at(19);
        need(cart.type==21&&cart.resource==24&&cart.action==6&&cart.effectAnimation==1&&cart.amount==0&&
             warehouse.storage->at(0).amount==400,"silk export records ordinal and leaves source stock until arrival");}
    auto millHook=well;millHook.building.type=53;millHook.inputs.hookIndustry.emplace();millHook.inputs.hookIndustry->fill(0);
    millHook.inputs.primaryFigure=0;millHook.inputs.workers=8;
    auto millContext=service;millContext.employmentModel=OriginalBuildingEmployment{{53,8}};
    millContext.goods.emplace();millContext.goods->policies.resize(1);millContext.goods->policies[0].accept[5]=2;millContext.goods->policies[0].limit[5]=100;
    millContext.buildingLinks->at(7).type=53;millContext.buildingLinks->at(7).storagePolicy=0;
    millContext.buildingLinks->at(7).storage=std::vector<OriginalStorageCompartment>{{5,0,400}};
    OriginalFigureBuildingLink cropHold;cropHold.type=193;cropHold.alive=1;cropHold.storage=std::vector<OriginalStorageCompartment>{{5,139,400}};
    millContext.buildingLinks->operator[](8)=cropHold;
    need(originalBuildingStorageHook(millHook,millContext)==OriginalBuildingUpdateBlocker::None,
         "multiple-crop-hold bays are not mistaken for a Mill supplier inventory");
    millContext.buildingLinks->at(8).type=54;
    need(originalBuildingStorageHook(millHook,millContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
         "a stocked warehouse still reaches the Mill supplier boundary");
    auto marketHook=well;marketHook.building.type=59;marketHook.inputs.hookIndustry.emplace();marketHook.inputs.hookIndustry->fill(0);marketHook.inputs.primaryFigure=0;marketHook.inputs.spawnCounter=2;
    stationContext.buildingLinks->at(7).marketStorage=std::vector<OriginalStorageCompartment>(6);
    need(originalBuildingHookStep(marketHook,stationContext)==OriginalBuildingUpdateBlocker::None&&marketHook.inputs.spawnCounter==2,
         "empty Market leaves peddler dispatch timer unchanged");
    stationContext.buildingLinks->at(7).marketStorage->at(0)={28,100,400};
    auto staffedStall=marketHook.building;staffedStall.type=66;staffedStall.slot=8;stationContext.buildings->operator[](8)=staffedStall;
    stationContext.buildingInputs->operator[](8)=marketHook.inputs;stationContext.buildingInputs->at(8).alive=1;stationContext.buildingInputs->at(8).workers=8;
    stationContext.employmentModel->operator[](66)=8;marketHook.building.imageInputs->marketStalls[0]=8;
    need(originalBuildingHookStep(marketHook,stationContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
         "stocked Market retains peddler dispatch refusal");
    marketHook.inputs.spawnCounter=2;stationContext.buildingInputs->at(8).alive=0;
    need(originalBuildingHookStep(marketHook,stationContext)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
         "Market staffing counts the linked nonempty Stall regardless of its live byte");
    {auto twoSlot=marketHook;twoSlot.inputs.hookIndustry.emplace();twoSlot.inputs.hookIndustry->fill(0);
        twoSlot.inputs.spawnCounter=0;twoSlot.inputs.primaryFigure=19;
        auto slotsHeap=std::make_unique<OriginalBuildingUpdateContext>(stationContext);auto& slots=*slotsHeap;slots.figures->at(19).alive=1;slots.figures->at(19).type=23;slots.figures->at(19).owner=7;
        need(originalBuildingHookStep(twoSlot,slots)==OriginalBuildingUpdateBlocker::None&&twoSlot.inputs.spawnCounter==1,
            "Market with occupied primary and empty secondary advances its dispatch timer");
        twoSlot.inputs.hookIndustry->at(0x6a-4)=18;slots.figures->at(18).alive=1;slots.figures->at(18).type=23;slots.figures->at(18).owner=7;
        need(originalBuildingHookStep(twoSlot,slots)==OriginalBuildingUpdateBlocker::None&&twoSlot.inputs.spawnCounter==1,
            "Market with both walker slots occupied stops its dispatch timer");}
    std::string houseFixture="HOUSE MODS\n";
    for(unsigned row=0;row<5;++row){houseFixture+="{,";for(unsigned col=0;col<24;++col)houseFixture+=std::to_string(row==2?5:0)+",";houseFixture+="}\n";}
    houseFixture+="ALL HOUSES\n";for(unsigned row=0;row<15;++row){houseFixture+="{,";for(unsigned col=0;col<24;++col)houseFixture+=std::to_string(col==0?-110:col==1?110:10)+",";houseFixture+="}\n";}
    const auto houseAdjusted=originalBuildingHouseModels(houseFixture,2);
    need(houseAdjusted&&houseAdjusted->at(14)[0]==-99&&houseAdjusted->at(14)[1]==100&&houseAdjusted->at(14)[23]==15&&!originalBuildingHouseModels(houseFixture,5),"HOUSE MODS adds selected row then clamps all24 independent model columns");
    auto heap_missedPhase=std::make_unique<OriginalBuildingUpdateContext>(risks); auto& missedPhase=*heap_missedPhase;missedPhase.figureServices->randomFirst=1;missedPhase.figureServices->randomSecond=2;missedPhase.figureServices->randomHistory.emplace();missedPhase.figureServices->randomHistory->cursor=0;
    missedPhase.buildingInputs->at(7).damageRisk=10;missedPhase.terrainRandom->at(1144)=0;missedPhase.buildingInputs->at(7).burning=0;
    need(originalBuildingRiskStep(missedPhase)==OriginalBuildingUpdateBlocker::None&&missedPhase.figureServices->randomHistory->cursor==2&&missedPhase.buildingInputs->at(7).damageRisk==10,"risk consumes damage RNG even when slot phase comparison fails");
    auto heap_modelContinuation=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& modelContinuation=*heap_modelContinuation;modelContinuation.phase=40;modelContinuation.buildingModels=lifecycle.buildingModels;
    auto unupgraded=upgraded;unupgraded.inputs.model=0;unupgraded.inputs.modelUpgrade=0;unupgraded.building.wellImageInputs->word16=0;
    modelContinuation.buildingInputs->at(7)=unupgraded.inputs;modelContinuation.buildings->at(7)=unupgraded.building;
    const auto modelStep=originalBuildingStateAfterUpdates(unupgraded,modelContinuation,1);
    need(modelStep.state&&modelStep.context->buildings->at(7).wellImageInputs->word16==1,"phase40 publishes changed Well selector into continued building pool");
    auto modelTailHeap=std::make_unique<OriginalBuildingUpdateContext>(*modelStep.context);auto& modelTail=*modelTailHeap;modelTail.phase=50;const auto keptModel=originalBuildingStateAfterUpdates(*modelStep.state,modelTail,1);
    need(keptModel.state&&keptModel.state->building.wellImageInputs->word16==1&&keptModel.state->inputs.model==1,"phase50 preserves phase40 model selection through copied continuation");
    auto heap_positiveRisk=std::make_unique<OriginalBuildingUpdateContext>(service); auto& positiveRisk=*heap_positiveRisk;positiveRisk.phase=44;positiveRisk.disasters.emplace();positiveRisk.evolutionDisabled=false;positiveRisk.engineRegion=0;
    positiveRisk.figureServices->randomFirst=positiveRisk.figureServices->randomSecond=0;
    positiveRisk.buildingModels.emplace();positiveRisk.buildingModels->operator[](33)[6]=2;
    positiveRisk.terrainRandom->at(1144)=1;positiveRisk.buildings->at(7)=riskBuilding.building;
    riskBuilding.inputs.damageRisk=999;riskBuilding.inputs.fireRisk=0;riskBuilding.inputs.fireDirection=5;riskBuilding.inputs.workers=8;
    positiveRisk.buildingInputs->at(7)=riskBuilding.inputs;positiveRisk.freeFigureSlots={19};
    const auto ignited=originalBuildingStateAfterUpdates(riskBuilding,positiveRisk,1);
    need(ignited.state&&ignited.state->inputs.damageRisk==0&&ignited.state->inputs.fireRisk==0&&ignited.state->inputs.distance==0&&ignited.state->inputs.burning==6&&ignited.state->inputs.workers==0&&ignited.state->inputs.fireproof==1,"ignition counter threshold calls42A700 and initializes burning from saved direction low bits");
    need(ignited.context&&ignited.context->notificationEffects==std::vector<unsigned>{220}&&ignited.context->disasters->fireNotices==1,"risk-triggered ignition queues the fire notice");
    need(ignited.context->fireLocationSerial==1&&ignited.context->lastFireLocation==std::pair<int,int>{int(riskBuilding.building.x),int(riskBuilding.building.y)},"risk-triggered notice retains the issuing building coordinates");
    auto fireNoticeHeap=std::make_unique<OriginalBuildingUpdateContext>(*ignited.context);auto& fireNoticeState=*fireNoticeHeap;
    originalBuildingQueueFireNotice(fireNoticeState);
    need(fireNoticeState.disasters->fireNotices==1&&fireNoticeState.disasters->fireNoticeCooldown==12&&fireNoticeState.notificationEffects==std::vector<unsigned>({220,220}),"a second fire is recorded without repeating the cooldown-gated popup");
    fireNoticeState.disasters->fireNoticeCooldown=0;originalBuildingQueueFireNotice(fireNoticeState);
    need(fireNoticeState.disasters->fireNotices==2&&fireNoticeState.disasters->fireNoticeCooldown==12,"fire popups become eligible after the countdown expires");
    need(ignited.context->createdFigureRecords.size()==1&&ignited.context->createdFigureRecords[0].slot==19&&ignited.context->createdFigureRecords[0].type==2&&ignited.context->createdFigureRecords[0].delivery==7&&ignited.context->createdFigureRecords[0].subtype==33&&ignited.context->createdFigureRecords[0].speed==1&&ignited.context->disasters->figureEffects[0].animation==1,"ignition publishes finalized type2 figure and separate16C animation without speech or CRT draws");
    {auto shared=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk);auto& debris=shared->figures->at(18);
        debris.slot=18;debris.alive=1;debris.type=1;debris.effectKind=0;debris.cell=0;
        shared->figureCellHeads->at(229)=18;
        const auto flame=originalBuildingStateAfterUpdates(riskBuilding,*shared,1);
        need(flame.state&&flame.context->figures->at(18).next==19&&flame.context->figures->at(19).cell==229,
            "ignition appends a flame after debris occupying the same drawing cell");}
    auto heap_exhaustedFire=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk); auto& exhaustedFire=*heap_exhaustedFire;exhaustedFire.freeFigureSlots.clear();exhaustedFire.figureSpeechCounters.reset();exhaustedFire.figureSpeechCounts.reset();
    const auto noFlame=originalBuildingStateAfterUpdates(riskBuilding,exhaustedFire,1);
    need(noFlame.state&&noFlame.state->inputs.burning==6&&noFlame.context->createdFigureRecords.empty(),"fire allocation exhaustion preserves ignition and requires no unused speech inputs");
    auto ignitionHeap=std::make_unique<OriginalBuildingUpdateContext>(*ignited.context);auto& ignitionContinuation=*ignitionHeap;ignitionContinuation.phase=46;
    const auto afterIgnition=originalBuildingStateAfterUpdates(*ignited.state,ignitionContinuation,1);
    need(afterIgnition.state&&afterIgnition.context->createdFigureRecords.empty()&&afterIgnition.context->removedFigureRecords.empty()&&afterIgnition.context->allocatedFigures==std::vector<size_t>{19},"created records describe only this call while cumulative allocator bookkeeping survives continuation");
    auto cart=allocatingHunter;cart.building.type=43;cart.inputs.output=11;cart.inputs.primaryFigure=0;cart.inputs.upgrade=1;cart.production->industry[0]=0x40;cart.production->industry[1]=1;
    cart.production->primaryResource=18;cart.production->primaryStock=150;cart.production->secondaryResource=20;cart.production->secondaryStock=200;
    auto heap_cartContext=std::make_unique<OriginalBuildingUpdateContext>(harvesting); auto& cartContext=*heap_cartContext;cartContext.industryCarts=true;cartContext.freeFigureSlots={19};cartContext.productionInputs=std::map<size_t,OriginalBuildingProductionInputs>{{7,*cart.production}};
    cartContext.buildings->at(7)=cart.building;cartContext.buildingInputs->at(7)=cart.inputs;
    const auto shipped=originalBuildingStateAfterUpdates(cart,cartContext,1);
    need(shipped.state&&shipped.state->production->industry[0]==0&&shipped.state->production->industry[1]==0&&shipped.state->production->primaryStock==50&&shipped.state->production->secondaryStock==100&&shipped.state->inputs.upgrade==0,"Kiln cart consumes progress and both100 input stocks before allocation using literal runtime70 flag");
    need(shipped.context->createdFigureRecords.size()==1&&shipped.context->createdFigureRecords[0].type==19&&shipped.context->createdFigureRecords[0].amount==400&&shipped.context->createdFigureRecords[0].subtype==11&&shipped.context->createdFigureRecords[0].action==21&&shipped.context->createdFigureRecords[0].counter==30&&shipped.state->inputs.primaryFigure==19&&shipped.context->dispatchedProduction[11]==400,"Kiln publishes finalized cart19 amount400 pottery action21 reciprocal link and production total");
    {auto weaver=cart;weaver.building.type=47;weaver.inputs.output=24;weaver.inputs.upgrade=0;
        weaver.production->primaryResource=12;weaver.production->primaryStock=100;weaver.production->secondaryResource=0;
        weaver.production->secondaryStock=0;weaver.production->industry[0]=160;weaver.production->industry[1]=0;
        auto contextCopy=std::make_unique<OriginalBuildingUpdateContext>(cartContext);contextCopy->buildings->at(7)=weaver.building;contextCopy->buildingInputs->at(7)=weaver.inputs;
        const auto result=originalBuildingStateAfterUpdates(weaver,*contextCopy,1);
        need(result.state&&result.state->production->primaryStock==0&&result.context->createdFigureRecords.size()==1&&
             result.context->createdFigureRecords[0].subtype==24&&result.context->createdFigureRecords[0].amount==100&&
             result.context->createdFigureRecords[0].action==6,"Weaver consumes raw silk and dispatches a silk cart at progress160");}
    {auto maker=cart;maker.building.type=44;maker.inputs.output=22;maker.inputs.upgrade=0;
        maker.production->primaryResource=14;maker.production->primaryStock=100;maker.production->secondaryResource=0;
        maker.production->secondaryStock=0;maker.production->industry[0]=160;maker.production->industry[1]=0;
        auto contextCopy=std::make_unique<OriginalBuildingUpdateContext>(cartContext);contextCopy->buildings->at(7)=maker.building;contextCopy->buildingInputs->at(7)=maker.inputs;
        const auto result=originalBuildingStateAfterUpdates(maker,*contextCopy,1);
        need(result.state&&result.state->production->primaryStock==0&&result.context->createdFigureRecords.size()==1&&
             result.context->createdFigureRecords[0].subtype==22&&result.context->createdFigureRecords[0].amount==100,
             "lacquerware maker consumes input and dispatches its output cart");}
    auto heap_exhaustedCart=std::make_unique<OriginalBuildingUpdateContext>(cartContext); auto& exhaustedCart=*heap_exhaustedCart;exhaustedCart.freeFigureSlots.clear();exhaustedCart.figureSpeechCounts.reset();const auto lostShipment=originalBuildingStateAfterUpdates(cart,exhaustedCart,1);
    need(lostShipment.state&&lostShipment.state->production->primaryStock==50&&lostShipment.context->createdFigureRecords.empty()&&lostShipment.context->dispatchedProduction[11]==0,"exhausted cart allocator still consumes industry inputs without publishing shipment totals or unused speech");
    auto clay=cart;clay.building.type=35;clay.inputs.upgrade=0;clay.inputs.output=18;clay.production->industry[0]=160;clay.production->industry[1]=0;
    cartContext.buildings->at(7)=clay.building;cartContext.buildingInputs->at(7)=clay.inputs;
    const auto rawShipment=originalBuildingStateAfterUpdates(clay,cartContext,1);
    need(rawShipment.state&&rawShipment.context->createdFigureRecords[0].amount==100&&rawShipment.context->createdFigureRecords[0].action==17,"Clay160 threshold dispatches100 raw resource18 with action17 rather than generic delivery6");
    auto heap_legacyCart=std::make_unique<OriginalBuildingUpdateContext>(cartContext); auto& legacyCart=*heap_legacyCart;legacyCart.industryCarts.reset();const auto refusedCart=originalBuildingStateAfterUpdates(clay,legacyCart,1);
    need(!refusedCart.state&&refusedCart.blocker==OriginalBuildingUpdateBlocker::BuildingVirtual20,"positive industry cart remains opt in for legacy callers");
    auto heap_supplier=std::make_unique<OriginalBuildingUpdateContext>(service); auto& supplier=*heap_supplier;supplier.stallSuppliers=true;supplier.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(2);supplier.goods.emplace();supplier.goods->policies.resize(2);supplier.movement.emplace();supplier.movement->cells.resize(51984);
    auto hempStall=stallState;hempStall.building.type=67;hempStall.inputs.parentSlot=6;hempStall.inputs.spawnCounter=9;
    supplier.stallHookRoadAccess=std::map<size_t,OriginalBuildingRoadAccess>{{7,{1,3,4,std::nullopt,true}}};
    supplier.buildings->emplace(6,stallParent);supplier.buildingInputs->emplace(6,OriginalBuildingUpdateInputs{});supplier.buildingLinks->emplace(6,OriginalFigureBuildingLink{});supplier.buildingLinks->at(6).marketStorage=std::vector<OriginalStorageCompartment>(1);
    need(originalBuildingStallSupplier(hempStall,supplier,19)==OriginalBuildingUpdateBlocker::None&&hempStall.inputs.supplierStatus==1&&hempStall.inputs.spawnCounter==0&&supplier.allocatedFigures.empty(),"empty qualified supplier search resets counter and reports status1 without fabricated stock");
    supplier.goods->unavailable[19]=1;
    need(originalBuildingStallSupplier(hempStall,supplier,19)==OriginalBuildingUpdateBlocker::None&&hempStall.inputs.supplierStatus==3,"unavailable resource19 reports supplier status3 before allocation");
    supplier.goods->unavailable[19]=0;auto sourceBay=hempStall.building;sourceBay.type=54;sourceBay.slot=8;sourceBay.x=4;
    supplier.buildings->emplace(8,sourceBay);supplier.buildingInputs->emplace(8,OriginalBuildingUpdateInputs{});auto& sourceLink=supplier.buildingLinks->operator[](8);sourceLink.type=54;sourceLink.alive=1;sourceLink.roadAccess=1;sourceLink.roadDistance=1;sourceLink.roadX=4;sourceLink.roadY=4;sourceLink.storage=std::vector<OriginalStorageCompartment>{{19,100,400}};
    supplier.goodsRecords->at(1).alive=1;supplier.goodsRecords->at(1).owner=8;supplier.movement->cells[1145]=4;supplier.poolHookRoadAccess->operator[](8)={1,4,4,std::nullopt,true};supplier.figureSpeechCounts->at(254)=3;supplier.figureSpeechCounts->at(266)=5;supplier.figureSpeechCounters->at(266)=7;supplier.freeFigureSlots={19};
    {auto absentHeap=std::make_unique<OriginalBuildingUpdateContext>(supplier);auto& absent=*absentHeap;
        auto stall=hempStall;absent.goodsRecords->at(1).alive=0;absent.goods->trade7[19]=300;
        need(originalBuildingStallSupplier(stall,absent,19)==OriginalBuildingUpdateBlocker::None&&stall.inputs.supplierStatus==2,
             "unavailable warehouse with goods in a trading station reports supplier status 2");
        absent.goods->trade7[19]=0;stall.inputs.supplierStatus=0;
        need(originalBuildingStallSupplier(stall,absent,19)==OriginalBuildingUpdateBlocker::None&&stall.inputs.supplierStatus==1,
             "no eligible warehouse or station stock reports supplier status 1");}
    auto heap_foodSupplier=std::make_unique<OriginalBuildingUpdateContext>(supplier); auto& foodSupplier=*heap_foodSupplier;auto foodStall=hempStall;foodStall.building.type=66;
    {auto empty=foodStall;empty.inputs.spawnCounter=8;
        need(originalBuildingStallSupplier(empty,foodSupplier,28)==OriginalBuildingUpdateBlocker::None&&
            empty.inputs.supplierStatus==1&&!empty.inputs.spawnCounter&&foodSupplier.allocatedFigures.empty(),
            "food shop with a warehouse and no mill records the empty search");}
    foodSupplier.scenarioFoodOverride=0;foodSupplier.buildings->at(8).type=53;auto& foodMill=foodSupplier.buildingLinks->at(8);
    foodMill.type=53;
    foodMill.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
    {auto empty=foodStall;empty.inputs.spawnCounter=8;foodMill.storage->at(0)={5,0,400};
        need(originalBuildingStallSupplier(empty,foodSupplier,28)==OriginalBuildingUpdateBlocker::None&&
            empty.inputs.supplierStatus==1&&!empty.inputs.spawnCounter&&foodSupplier.allocatedFigures.empty(),
            "new mill with empty grain compartments reports no food before grade selection");}
    foodMill.category=foodStall.inputs.network;foodMill.storage=std::vector<OriginalStorageCompartment>{{4,400,400},{4,400,400},{4,400,400},{4,400,400}};
    foodSupplier.buildingLinks->at(6).storagePolicy=0;foodSupplier.goods->policies[0].limit[28]=800;
    for(int minimum:{1,2})for(CityStockpiles holds:{CityStockpiles{true,false},CityStockpiles{false,true},CityStockpiles{true,true}}){
        auto test=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier);
        auto& m=test->buildingLinks->at(6);m.type=59;m.marketFoodGrade=minimum;m.marketFoodPolicy=3;
        auto& bays=*test->buildingLinks->at(8).storage;bays[1].resource=5;
        auto stall=foodStall;
        const bool dispatch=minimum==1&&holds[0]!=holds[1];
        need(originalBuildingStallSupplier(stall,*test,28,true,{},holds)==OriginalBuildingUpdateBlocker::None&&
            (dispatch?stall.inputs.word30==19&&test->figures->at(19).delivery==8:
                        !stall.inputs.word30&&test->allocatedFigures.empty())&&
            bays[0].amount==400&&bays[1].amount==400,"food dispatch counts only unreserved varieties");
        if(!dispatch)need(originalBuildingStallSupplier(stall,*test,28,true)==OriginalBuildingUpdateBlocker::None&&
            stall.inputs.word30==19&&test->figures->at(19).delivery==8,"food dispatch resumes when both holds clear");
    }
    for(int minimum:{2,3}){
        auto gated=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier);
        auto& m=gated->buildingLinks->at(6);m.type=59;m.marketFoodGrade=minimum;m.marketFoodPolicy=3;
        auto& bays=*gated->buildingLinks->at(8).storage;auto stall=foodStall;
        if(minimum==3)bays[1].resource=5;
        bays[2]={7,99,400};
        need(originalBuildingStallSupplier(stall,*gated,28,true)==OriginalBuildingUpdateBlocker::None&&
             !stall.inputs.word30&&gated->allocatedFigures.empty(),"no buyer for repeated varieties and a partial load below floor");
        bays[2].amount=100;
        need(originalBuildingStallSupplier(stall,*gated,28,true)==OriginalBuildingUpdateBlocker::None&&
             stall.inputs.word30==19&&gated->figures->at(19).delivery==8,"one more complete variety meets purchase floor");
    }
    {
        auto capped=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier);
        auto& m=capped->buildingLinks->at(6);m.type=59;m.marketFoodGrade=1;m.marketFoodPolicy=2;
        auto stall=foodStall;
        need(originalBuildingStallSupplier(stall,*capped,28,true)==OriginalBuildingUpdateBlocker::None&&
             stall.inputs.word30==19&&capped->figures->at(19).delivery==8,
             "desired grade two is not a minimum: single-food mill still dispatches");
    }
    auto heap_strictFood=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier); auto& strictFood=*heap_strictFood;auto strictStall=foodStall;
    need(originalBuildingStallSupplier(strictStall,strictFood,28)==OriginalBuildingUpdateBlocker::BuildingVirtual20,"food supplier remains refused without the explicit grade hypothesis");
    {
        auto distant=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier);
        auto stall=foodStall;stall.inputs.spawnCounter=8;
        distant->buildings->at(8).x=stall.building.x+40;
        need(originalBuildingStallSupplier(stall,*distant,28,true)==OriginalBuildingUpdateBlocker::None&&
            !stall.inputs.spawnCounter&&stall.inputs.supplierStatus==1&&distant->allocatedFigures.empty()&&
            distant->buildingLinks->at(8).storage->front().amount==400,
            "a stocked mill at distance forty leaves the food stall without an eligible supplier");
    }
    auto heap_twoMills=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier); auto& twoMills=*heap_twoMills;auto secondMill=twoMills.buildings->at(8);secondMill.slot=9;twoMills.buildings->emplace(9,secondMill);
    twoMills.buildingLinks->emplace(9,twoMills.buildingLinks->at(8));twoMills.goodsRecords->push_back({});twoMills.goodsRecords->back().alive=1;twoMills.goodsRecords->back().owner=9;
    {
        auto& parent=twoMills.buildingLinks->at(6);
        const auto initial=parent;parent.type=59;parent.marketFoodPolicy=3;parent.marketFoodGrade=2;
        auto stall=foodStall;
        need(originalBuildingStallSupplier(stall,twoMills,28,true)==OriginalBuildingUpdateBlocker::BuildingVirtual20&&
             !stall.inputs.word30,"raised floor must not rank multiple suppliers");
        parent=initial;
    }
    auto competingStall=foodStall;need(originalBuildingStallSupplier(competingStall,twoMills,28,true)==OriginalBuildingUpdateBlocker::BuildingVirtual20,"two food Mills retain the unported ranking refusal");
    need(originalBuildingStallSupplier(foodStall,foodSupplier,28,true)==OriginalBuildingUpdateBlocker::None&&
         foodStall.inputs.word30==19&&foodSupplier.figures->at(19).delivery==8&&
         foodSupplier.supplierRequests.at(19)==std::array<int32_t,7>{0,-1,-1,-1,-1,-1,-1},
         "hypothetical single-Mill food selection publishes the first food request and supplier link");
    foodSupplier.buildingInputs->at(7)=foodStall.inputs;
    need(originalBuildingSynchronizePool(foodSupplier)&&foodSupplier.buildingLinks->at(7).stallSupplier==19,
         "stall supplier link is visible to the figure pool after allocation");
    {auto heap_venue=std::make_unique<OriginalBuildingUpdateContext>(foodSupplier);auto& venue=*heap_venue;
        venue.buildings->at(7).type=71;venue.buildingInputs->at(7).hookIndustry.emplace();
        venue.buildingInputs->at(7).hookIndustry->at(0x69-4)=1;venue.buildingLinks->at(7).entertainmentRoad=0;
        need(originalBuildingSynchronizePool(venue)&&venue.buildingLinks->at(7).entertainmentRoad==1,
            "entertainment venue bridge publishes the enabled byte from its building payload");
        venue.buildingInputs->at(7).hookIndustry->at(0x69-4)=0;
        need(originalBuildingSynchronizePool(venue)&&venue.buildingLinks->at(7).entertainmentRoad==0,
            "entertainment venue bridge preserves a disabled venue");}
    {auto silkHeap=std::make_unique<OriginalBuildingUpdateContext>(supplier);auto& silk=*silkHeap;
        auto stall=hempStall;stall.building.type=69;silk.buildingLinks->at(8).storage->at(0).resource=24;
        silk.figureSpeechCounts->at(259)=5;silk.figureSpeechCounters->at(259)=7;
        need(originalBuildingStallSupplier(stall,silk,24,false,{},{},true)==OriginalBuildingUpdateBlocker::None&&
             !stall.inputs.word30&&silk.allocatedFigures.empty(),"silk hold blocks a new silk buyer without debiting the source");
        need(originalBuildingStallSupplier(stall,silk,24,false,{true,true},{},false)==OriginalBuildingUpdateBlocker::None&&stall.inputs.word30==19&&
             silk.figures->at(19).delivery==8&&silk.figures->at(19).action==6&&
             silk.supplierRequests.at(19)==std::array<int32_t,7>{3,-1,-1,-1,-1,-1,-1}&&
             silk.figureSpeechCounters->at(259)==8,"silk stall dispatches to stocked warehouse with category3 and descriptor speech");}
    for(unsigned type:{64u,68u}){
        auto held=std::make_unique<OriginalBuildingUpdateContext>(supplier);
        auto stall=hempStall;stall.building.type=type;
        const auto row=originalMarketStallDescriptor(type).value();
        auto& bay=held->buildingLinks->at(8).storage->at(0);bay.resource=row.resource;
        const auto amount=bay.amount;
        held->figureSpeechCounts->at(row.speech)=5;
        need(originalBuildingStallSupplier(stall,*held,row.resource,false,{},{},false,cityFinishedHoldMask)==
             OriginalBuildingUpdateBlocker::None&&!stall.inputs.word30&&held->allocatedFigures.empty()&&bay.amount==amount,
             "finished hold blocks new buyer without touching physical stock");
        const auto peer=cityFinishedHoldMask^cityFinishedHoldBit(row.resource);
        need(originalBuildingStallSupplier(stall,*held,row.resource,false,{},{},true,peer)==OriginalBuildingUpdateBlocker::None&&
             stall.inputs.word30==19&&held->figures->at(19).delivery==8&&held->supplierRequests.at(19)[0]==row.category,
             "releasing one finished good admits its buyer while silk and its peer remain held");
    }
    {auto lacquerHeap=std::make_unique<OriginalBuildingUpdateContext>(supplier);auto& lacquer=*lacquerHeap;
        auto stall=hempStall;stall.building.type=68;lacquer.buildingLinks->at(8).storage->at(0).resource=22;
        lacquer.figureSpeechCounts->at(259)=5;lacquer.figureSpeechCounters->at(259)=7;
        need(originalBuildingStallSupplier(stall,lacquer,22)==OriginalBuildingUpdateBlocker::None&&stall.inputs.word30==19&&
             lacquer.figures->at(19).delivery==8&&lacquer.supplierRequests.at(19)==std::array<int32_t,7>{5,-1,-1,-1,-1,-1,-1}&&
             lacquer.figureSpeechCounters->at(259)==8,"lacquerware stall selects stocked warehouse and descriptor category5");}
    for(unsigned resource:{19u,25u}){
        auto held=std::make_unique<OriginalBuildingUpdateContext>(supplier);
        auto stall=hempStall;if(resource==25)stall.building.type=65;
        held->buildingLinks->at(8).storage->at(0).resource=resource;
        held->figureSpeechCounts->at(267)=5;
        CityStockpiles orders{};const size_t index=*cityStockpileIndex(resource);orders[index]=true;
        need(originalBuildingStallSupplier(stall,*held,resource,false,orders)==OriginalBuildingUpdateBlocker::None&&
             !stall.inputs.word30&&held->allocatedFigures.empty(),"held city commodity cannot dispatch a new buyer");
        orders[index]=false;orders[1-index]=true;
        need(originalBuildingStallSupplier(stall,*held,resource,false,orders)==OriginalBuildingUpdateBlocker::None&&
             stall.inputs.word30==19&&held->figures->at(19).delivery==8,"release dispatches independently of the other hold");
    }
    {auto potteryHeap=std::make_unique<OriginalBuildingUpdateContext>(supplier);auto& pottery=*potteryHeap;
        auto stall=hempStall;stall.building.type=65;pottery.buildingLinks->at(8).storage->at(0).resource=25;
        pottery.figureSpeechCounts->at(267)=5;pottery.figureSpeechCounters->at(267)=7;
        need(originalBuildingStallSupplier(stall,pottery,25)==OriginalBuildingUpdateBlocker::None&&stall.inputs.word30==19&&
             pottery.figures->at(19).delivery==8&&pottery.figures->at(19).action==6&&
             pottery.supplierRequests.at(19)==std::array<int32_t,7>{2,-1,-1,-1,-1,-1,-1}&&
             pottery.figureSpeechCounters->at(267)==8,"pottery stall dispatches to stocked warehouse with category2 and descriptor speech");}
    need(originalBuildingStallSupplier(hempStall,supplier,19)==OriginalBuildingUpdateBlocker::None&&hempStall.inputs.word30==19&&supplier.figures->at(19).delivery==8&&supplier.figures->at(19).destinationX==4&&supplier.figures->at(19).action==6&&supplier.supplierRequests.at(19)==std::array<int32_t,7>{1,-1,-1,-1,-1,-1,-1},"positive supplier flood chooses stocked Warehouse and publishes type24 delivery request category1");
    need(supplier.figures->at(19).threat==1&&supplier.figures->at(19).projectileDistance==1&&
         supplier.figures->at(19).threatDistance==UINT32_MAX&&supplier.figures->at(19).projectileTargetHeight==-1&&
         supplier.figures->at(19).projectileEndHeight==-1&&supplier.figures->at(19).herdTarget==UINT32_MAX&&
         supplier.figures->at(19).herdDistance==UINT32_MAX,"supplier requests update the shared Figure7 dwords and signed word views");
    need(supplier.figureSpeechCounters->at(254)==1&&supplier.figureSpeechCounters->at(266)==8&&supplier.figureSpeechChoices.at(19)==2,"Stall supplier applies constructor254 then descriptor266 speech rotation");
    auto heap_burning=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk); auto& burning=*heap_burning;burning.phase=43;burning.buildingInputs->at(7)=ignited.state->inputs;burning.buildingInputs->at(7).burning=3;burning.buildingInputs->at(7).fireDirection=0;
    auto spreading=*ignited.state;spreading.inputs=burning.buildingInputs->at(7);
    const auto missingWind=originalBuildingStateAfterUpdates(spreading,burning,1);
    need(!missingWind.state&&!missingWind.context&&missingWind.blocker==OriginalBuildingUpdateBlocker::FireWind&&missingWind.refusedPhase==43&&burning.buildingInputs->at(7).burning==3,"positive spread requires actual process wind only after periodic and random gates and refuses atomically");
    auto heap_collapse=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk); auto& collapse=*heap_collapse;collapse.phase=44;collapse.buildingModels->at(33)[7]=1;collapse.resourceGrowth.emplace();auto& ruinSurface=collapse.resourceGrowth->surface;
    ruinSurface.image.resize(51984);ruinSurface.subTile.resize(51984,0x9f);ruinSurface.draw.resize(51984);ruinSurface.feature.resize(51984,4);
    collapse.irrigation.emplace();collapse.irrigation->image.resize(51984);collapse.irrigation->owners.resize(51984);collapse.disasters->freeBuildingSlots=std::vector<size_t>{8};collapse.disasters->buildingSerial=37;collapse.disasters->ruinImageBase=100;collapse.disasters->effectPlacementCulled=true;collapse.freeFigureSlots={19};
    auto destroyed=riskBuilding;destroyed.building.size=1;destroyed.inputs.damageRisk=0;destroyed.inputs.fireRisk=999;collapse.buildings->at(7)=destroyed.building;collapse.buildingInputs->at(7)=destroyed.inputs;collapse.terrainOwners->at(1144)=7;
    const auto ruins=originalBuildingStateAfterUpdates(destroyed,collapse,1);
    need(ruins.state&&ruins.state->inputs.alive==4&&ruins.context->disasters->createdBuildings.size()==1&&ruins.context->disasters->destroyedBuildings==std::vector<size_t>{7}&&ruins.context->buildingInputs->at(8).alive==3&&ruins.context->buildingInputs->at(8).burning==0&&ruins.context->disasters->buildingSerial==38,"collapse counter threshold replaces original with ascending free-slot ruin161 and retains original tombstone identity");
    need(ruins.context->buildingInputs->at(8).employmentCategory==0&&ruins.context->buildingInputs->at(8).supplierStatus==0,
        "new ruin retains zero-initialized category and serialized supplier status until later passes");
    need(ruins.context->terrainOwners->at(1144)==8&&ruins.context->terrain->at(1144)==0x1008&&ruins.context->resourceGrowth->surface.image[1144]==101&&ruins.context->createdFigureRecords.empty(),"ruin terrain612 image and owner use threshold argument0 without flames while viewport culling skips debris");
    for(const bool rotated:{false,true}){
        auto admin=std::make_unique<OriginalBuildingUpdateContext>(collapse);
        auto building=destroyed.building;building.type=209;building.width=rotated?8:4;building.height=rotated?4:8;building.size=2;
        admin->buildings->at(7)=building;admin->buildingInputs->at(7)=destroyed.inputs;
        admin->disasters->freeBuildingSlots->clear();for(size_t n=100;n<132;++n)admin->disasters->freeBuildingSlots->push_back(n);
        for(unsigned y=0;y<building.height;++y)for(unsigned x=0;x<building.width;++x)admin->terrainOwners->at(1144+228*y+x)=7;
        need(originalBuildingDestroy(*admin,7,false,false)==OriginalBuildingUpdateBlocker::None&&
             admin->disasters->createdBuildings.size()==32&&admin->buildingInputs->at(7).alive==4,
             "administrative destruction creates all 32 ordered ruin records");
        bool cleared=true;for(unsigned y=0;y<building.height;++y)for(unsigned x=0;x<building.width;++x){
            const size_t n=rotated?x*4+y:y*4+x;const auto cell=1144+228*y+x;
            cleared&=admin->terrainOwners->at(cell)==100+n&&(admin->terrain->at(cell)&0x1008)==0x1008;}
        need(cleared,"administrative descriptor order clears both four-by-four components in either orientation");
    }
    {auto reuse=std::make_unique<OriginalBuildingUpdateContext>(collapse);auto old=destroyed.building;old.slot=4;
        reuse->buildings->emplace(4,old);auto dead=destroyed.inputs;dead.alive=0;reuse->buildingInputs->emplace(4,dead);
        reuse->houses.emplace();reuse->houses->emplace(4,OriginalBuildingHouseCapacityInputs{});
        reuse->disasters->destroyedBuildings.push_back(4);
        auto strict=std::make_unique<OriginalBuildingUpdateContext>(*reuse);
        need(originalBuildingDestroy(*strict,7,false)==OriginalBuildingUpdateBlocker::RiskAndFire,
            "a newly inactive slot with unknown reservation retains strict disaster refusal");
        reuse->disasters->destroyedSlotUnreservedHypothesis=true;
        reuse->disasters->freeBuildingSlots->clear();
        const auto onlyRetired=originalBuildingNextSlot(*reuse);
        need(onlyRetired&&onlyRetired->first==4&&onlyRetired->second,
            "creation still finds a retired building after the saved free list is exhausted");
        reuse->buildingInputs->at(4).alive=3;
        need(!originalBuildingNextSlot(*reuse),"a reused live slot stays allocated despite its earlier destruction");
        reuse->buildingInputs->at(4).alive=0;
        reuse->disasters->freeBuildingSlots=std::vector<size_t>{8};
        need(originalBuildingDestroy(*reuse,7,false)==OriginalBuildingUpdateBlocker::None&&
            reuse->buildingInputs->at(4).alive==3&&reuse->buildings->at(4).type==161&&
            reuse->terrainOwners->at(1144)==4&&reuse->disasters->freeBuildingSlots->front()==8&&!reuse->houses->count(4),
            "ruin allocation reuses the earlier destroyed inactive slot before the saved free slots");}
    need(ruins.context->buildingInputs->at(8).sentimentBuildingWeight==0,
        "monthly sentiment can count a newly allocated ruin above 350 residents");
    auto heap_burningRuin=std::make_unique<OriginalBuildingUpdateContext>(collapse); auto& burningRuin=*heap_burningRuin;need(originalBuildingDestroy(burningRuin,7,true)==OriginalBuildingUpdateBlocker::None&&burningRuin.buildingInputs->at(8).burning==2&&burningRuin.figures->at(19).delivery==8&&burningRuin.figures->at(19).subtype==161,"active fire destruction argument1 independently creates burning ruins and flame2");
    need(burningRuin.buildingInputs->at(8).suppression==2&&burningRuin.figures->at(19).progress==20&&
        burningRuin.figures->at(19).effectFrame==20,"new burning ruin and flame retain both aliases of their serialized fields");
    auto heap_musicService=std::make_unique<OriginalBuildingUpdateContext>(service); auto& musicService=*heap_musicService;musicService.additionalWalkers=true;musicService.employmentModel=OriginalBuildingEmployment{{211,8}};musicService.figureSpeechCounts->at(276)=3;
    auto musician=allocatingWell;musician.building.type=211;musician.inputs.spawnCounter=3;musicService.buildings->at(7)=musician.building;musicService.buildingInputs->at(7)=musician.inputs;
    const auto musicWalker=originalBuildingStateAfterUpdates(musician,musicService,1);
    need(musicWalker.state&&musicWalker.context->createdFigureRecords.size()==1&&musicWalker.context->createdFigureRecords[0].type==34&&musicWalker.context->createdFigureRecords[0].counter==30,"Music strict greater than3 allocates shared service34 through opt in without wall time");
    auto heap_annual=std::make_unique<OriginalBuildingUpdateContext>(savedPart2); auto& annual=*heap_annual;annual.month=1;annual.monthlyServices=true;annual.trade->partners[0].faction=1;annual.trade->partners[0].relations[21].annualFlag=9;annual.trade->partners[0].relations[20].annualFlag=7;
    need(originalBuildingCycleTailStep(annual)==OriginalBuildingUpdateBlocker::None&&annual.trade->partners[0].relations[21].annualFlag==0&&annual.trade->partners[0].relations[20].annualFlag==7,"annual false444160 branch clears only current faction annual flag and preserves other children");
    auto heap_annualWar=std::make_unique<OriginalBuildingUpdateContext>(savedPart2); auto& annualWar=*heap_annualWar;annualWar.month=1;annualWar.monthlyServices=true;annualWar.trade->partners[0].faction=1;annualWar.trade->partners[0].relations[21].state=2;annualWar.trade->partners[0].relations[21].war=0;
    need(originalBuildingCycleTailStep(annualWar)==OriginalBuildingUpdateBlocker::MonthlyCity,"positive annual offer or war service remains refused rather than inferred from absent event state");
    hookBytes[hookAt+4-8000]=0x34;hookBytes[hookAt+5-8000]=0x12;hookBytes[hookAt+4]=99;
    need(originalBuildingSavedDisasterContext(hookBytes,0,restoredHook)&&restoredHook.disasters->buildingSerial==0x1234,"saved building allocation serial restores the earlier cursor and excludes the old projected offset");
    exact.resize(184+140);exact16(18,194);exact16(184+130,1);exact16(184+132,1);exact16(184+138,1);exact16(2+56,0x1234);bay32(2+105,0xfffffffd);
    exact[2+83]=3;bay32(2+144,0xfffffffe);
    const auto extraCommon=originalBuildingUpdateInputs(exact,p);
    need(extraCommon&&extraCommon->at(7).nextPart==0x1234&&extraCommon->at(7).supplierStatus==-3,"additive Common5 next3E and supplier74 retain signed56 and105 wire values without legacy changes");
    need(extraCommon->at(7).sentimentFoodDelay==3&&extraCommon->at(7).sentimentBuildingWeight==-2,"Common5 sentiment inputs retain byte83 and signed dword144");
    savedInputs[anchor-12287+11266]=1;saved32(11173,0xfffffffd);
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.labor->sentimentReached350==1&&restoredCity.labor->previousSentiment==-3,"Population7 sentiment latch and previous value use wires11266 and11173");
    savedInputs[anchor-12287+9856]=44;savedInputs[anchor-12287+9857]=1;
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.accounting->goodsWithdrawalSlot==300,"Population7 warehouse withdrawal cursor is restored");
    savedInputs[anchor-12287+9856]=savedInputs[anchor-12287+9857]=0;
    savedInputs[anchor-12287+11279]=1;
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.accounting->diplomaticFeeRaised==1,"Population7 wire11279 retains diplomatic fee flag");
    savedInputs[anchor-12287+11279]=0;
    savedInputs[anchor+1432]=1;need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.scenarioPartnerConflict==1,
         "Scenario6 partner conflict flag uses wire1460");savedInputs[anchor+1432]=0;
    saved32(10722,0x1234);saved32(10722+4*35,0xfffffffd);saved32(10578,99);
    need(originalBuildingSavedCityContext(savedInputs,anchor,restoredCity)&&restoredCity.dispatchedProduction[0]==0x1234&&restoredCity.dispatchedProduction[35]==-3,"nested Population7 production array reads59487B wire10722 independently of prior trade7 array");
    auto heap_fortification=std::make_unique<OriginalBuildingUpdateContext>(tailContext); auto& fortification=*heap_fortification;fortification.monthPart=3;fortification.monthlyServices=true;fortification.trade.emplace();fortification.statistics.emplace();fortification.statistics->currentFaction=0;fortification.trade->partners[0].faction=0;fortification.trade->partners[0].kind=0;fortification.trade->partners[0].fortified=1;fortification.activeSide=1;fortification.cropBase=229;fortification.terrain=std::vector<uint32_t>(51984);fortification.terrainOwners=std::vector<uint16_t>(51984);
    for(unsigned n=0;n<99;++n)fortification.terrain->at(229+n)=0x4000;auto heap_belowFort=std::make_unique<OriginalBuildingUpdateContext>(fortification); const auto& belowFort=*heap_belowFort;
    need(originalBuildingCycleTailStep(fortification)==OriginalBuildingUpdateBlocker::None&&fortification.trade->partners[0].fortified==0,"part4 current city fortification rescans99 wall cells and clears prior flag");
    fortification=belowFort;fortification.terrain->at(328)=0x8000;
    need(originalBuildingCycleTailStep(fortification)==OriginalBuildingUpdateBlocker::None&&fortification.trade->partners[0].fortified==1,"part4 inclusive100 terrain wall cells sets fortified using full228 row scan");
    auto heap_debrisContext=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk); auto& debrisContext=*heap_debrisContext;debrisContext.disasters->effectPlacementCulled=false;debrisContext.disasters->visualEffectCount=2999;debrisContext.freeFigureSlots={19,18};
    need(originalBuildingDebris(debrisContext,3,4,1)==OriginalBuildingUpdateBlocker::None&&debrisContext.disasters->visualEffectCount==3000&&debrisContext.allocatedFigures==std::vector<size_t>{19}&&debrisContext.figures->at(19).effectFlags==2&&debrisContext.figures->at(19).freeMovement==1,"debris respects actual3000 process effect limit between individual allocations");
    auto heap_twoDebris=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk);auto& twoDebris=*heap_twoDebris;
    twoDebris.disasters->effectPlacementCulled=false;twoDebris.disasters->visualEffectCount=2998;twoDebris.freeFigureSlots={19,18};
    need(originalBuildingDebris(twoDebris,3,4,1)==OriginalBuildingUpdateBlocker::None&&twoDebris.figures->at(19).next==18,
        "new debris shares its initial saved-cell list before its first movement");
    auto heap_missingDebrisCount=std::make_unique<OriginalBuildingUpdateContext>(positiveRisk); auto& missingDebrisCount=*heap_missingDebrisCount;missingDebrisCount.disasters->effectPlacementCulled=false;
    need(originalBuildingDebris(missingDebrisCount,3,4,1)==OriginalBuildingUpdateBlocker::MissingContext,"visible debris requires consumed process effect count rather than defaulting it to zero");
}
void original(){
    const char* env=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!env||!*env){std::cout<<"{\"skipped\":true,\"reason\":\"EMPEROR_GAMEDATA_ROOT unset or empty\"}\n";return;}
    auto root=ResourceRoot::fromAbsolute(env);need(root.configured(),"configured original root");
    auto catalog=enumerateOriginalMapSources(root);need(catalog.complete,"complete read-only source catalog");
    auto archive=loadSG3(root.resolve("DATA/China_General.sg3"));
    auto ground=loadSG3(root.resolve("DATA/China_Terrain.sg3")),elevation=loadSG3(root.resolve("DATA/China_Elevation.sg3"));
    const std::map<uint16_t,size_t> expected{{2,10},{3,8},{5,26},{7,26},{33,12},{35,12},{43,8},{53,4},{54,6},{58,2},{59,2},{62,4},{66,2},{67,2},{71,2},{72,2},{124,6},{126,6},{127,2},{192,6},{193,8},{194,287},{196,490},{207,2},{211,2},{214,2},{231,126}};
    std::vector<uint8_t> modelBytes;need(detail::readFile(root.resolve("Model/EmperorBuildingModels.txt"),1048576,modelBytes),"bounded production employment model");
    const auto employment=parseOriginalBuildingEmployment(std::string(modelBytes.begin(),modelBytes.end()));need(bool(employment),"difficulty-invariant production employment parsed");
    const auto houseModels=originalFigureHouseCapacities(std::string(modelBytes.begin(),modelBytes.end()));need(bool(houseModels),"existing cited house capacity model column");
    const auto houseTaxes=originalFigureHouseModelColumn(std::string(modelBytes.begin(),modelBytes.end()),18);need(bool(houseTaxes),"house tax model column18 is difficulty invariant");
    std::vector<uint8_t> figureModelBytes;need(detail::readFile(root.resolve("Model/EmperorFigureModels.txt"),100000,figureModelBytes),"bounded figure model input");
    std::vector<uint8_t> speechBytes;need(detail::readFile(root.resolve("EmperorText.eng"),8u*1024u*1024u,speechBytes),"bounded original speech group metadata");
    const auto speechCounts=originalBuildingSpeechCounts(speechBytes);need(bool(speechCounts),"framed EmperorText group counts");
    for(unsigned count:{1u,10u,20u,48u,51u,100u,153u,200u}){
        std::map<uint16_t,size_t> live,tickComputed,productionComputed,selectorInputs,changedImages,decodedImages;
        std::map<std::string,size_t> tickRefused,productionRefused;size_t saves=0,consistent=0,growthRecords=0,serviceRecords=0,serviceChanged=0,serviceBytes=0;
        size_t roadComputed=0,roadRefused=0,industryChanged=0,industryGated=0,phase21Computed=0,phase22Computed=0,accountingComputed=0;
         std::map<uint16_t,size_t> tickSelectorInputs,tickImages,tickDecoded,industrialChanges;
         std::map<uint16_t,size_t> createdFigures,removedFigures;size_t figureRecordOutcomes=0;
         std::map<std::pair<uint16_t,uint32_t>,size_t> typeRefused;
        std::map<uint32_t,size_t> refusedPhases;std::map<size_t,std::pair<uint32_t,uint32_t>> capacityTotals;
        for(const auto& source:catalog.sources)if(source.kind==OriginalMapSourceKind::SaveFile){++saves;
            auto snapshot=loadOriginalSave(root.resolve(source.relativePath));need(snapshot.status==OriginalSaveStatus::LoadedSnapshot&&snapshot.readStable,"stable original save");
            std::vector<uint8_t> raw;need(detail::readFile(root.resolve(source.relativePath),4194304,raw),"bounded original read");auto container=decodeOriginalMapContainer(raw);need(container.complete,"closed original container");
            auto parsed=originalBuildingUpdateInputs(container.payload,snapshot.buildings);need(bool(parsed),"all original building update records framed from public parser");
            auto industry=originalBuildingProductionInputs(container.payload,snapshot.buildings);need(bool(industry),"all industrial production inputs framed independently");
            auto houses=originalBuildingHouseCapacityInputs(container.payload,snapshot.buildings);need(bool(houses),"all house capacity inputs independently framed");
            auto accounting=originalBuildingSavedCityEmployment(container.payload,snapshot.sizeOffset);need(bool(accounting),"nested Population7 restores city employment block");
            accounting->shortageNotice=false;accounting->unemploymentNotice=false; //explicit notification-history premises, never SAV fields.
            const auto account=originalBuildingCityEmploymentStep(*accounting);need(bool(account),"first accounting service closes on all six original snapshots");++accountingComputed;
            constexpr int32_t available[]={0,234,397,11,0,11},shortage[]={0,154,2,35,0,35};
            need(saves<=6&&accounting->available==available[saves-1]&&account->state.employed==available[saves-1]&&
                account->state.shortage==shortage[saves-1]&&account->state.unemployed==0,"original employment totals derived from nested serialized table");
            if(count==1)std::cout<<"{\"accounting_source\":"<<saves<<",\"available\":"<<accounting->available<<",\"employed_after\":"<<account->state.employed<<",\"unemployed_after\":"<<account->state.unemployed<<",\"shortage_after\":"<<account->state.shortage<<"}\n";
            std::optional<OriginalBuildingRoadInputs> roads;std::optional<OriginalFigurePassability> movement;bool ordinaryRoadExit=false;
            {
                const auto endpoints=originalBuildingSavedRoadEndpoints(container.payload,snapshot.sizeOffset);
                const auto spawn=originalFigureSpawnServices(container.payload,snapshot.sizeOffset);
                need(endpoints&&spawn&&snapshot.layers.ground,"SAV19 scenario road endpoints and existing ground input contract");
                const auto scene=composeOriginalSavedGroundScene(snapshot.terrain,snapshot.buildings,*snapshot.layers.ground,archive,ground,elevation);
                auto surface=scene.surface;surface.terrain=scene.rebuiltMovementTerrain;
                auto masks=originalFigureMovementPassability(surface,snapshot.buildings,snapshot.layers.ground->owner,*spawn);
                if(masks){movement=*masks;const int entry=int(spawn->cropBase)+endpoints->at(0)+228*endpoints->at(1);
                    need(entry>=0&&entry<51984,"saved road entry has valid backing coordinate");
                    auto distances=originalBuildingRoadDistances(masks->cells,uint32_t(entry));need(bool(distances),"original movement grid satisfies road flood memory bounds");
                    OriginalFigureUpdateContext networkContext;networkContext.terrain=surface.terrain;networkContext.passability=masks;networkContext.cropBase=spawn->cropBase;networkContext.activeSide=spawn->side;
                    const auto networks=originalFigureRoadNetworks(networkContext);need(bool(networks),"existing cited network producer");
                    const auto ranked=originalBuildingRankedRoadNetworks(*networks);need(bool(ranked),"ranked road network producer");
                    roads.emplace();roads->cropBase=spawn->cropBase;roads->terrain=surface.terrain;roads->distance=std::move(*distances);
                    roads->owners=snapshot.layers.ground->owner;roads->networks=*networks;roads->rankedNetworks=*ranked;roads->ownerTypes=snapshot.buildings.slotTypes;
                    const int exit=int(spawn->cropBase)+endpoints->at(2)+228*endpoints->at(3);
                    ordinaryRoadExit=exit>=0&&exit<51984&&roads->distance[size_t(exit)]!=0;
                    for(const auto& h:snapshot.buildings.footprints)if(originalBuildingIsHouse(h.type)&&!originalBuildingHouseRoadAccess(h,*roads))ordinaryRoadExit=false;
                    if(ordinaryRoadExit)for(const auto& h:snapshot.buildings.footprints)if(originalBuildingIsHouse(h.type))houses->at(h.slot).distance=int16_t(originalBuildingHouseRoadAccess(h,*roads)->distance);
                    need(ordinaryRoadExit,"five rebuilt original grids reach scenario exit and every house ordinary branch");
                }
            }
            auto buildings=snapshot.buildings.footprints;
            for(const auto& object:snapshot.buildings.objectBuildings){OriginalBuildingFootprint f;f.type=object.type;f.slot=object.slot;f.size=object.size;f.x=object.x;f.y=object.y;f.recordOffset=object.recordOffset;f.imageInputs=OriginalBuildingImageInputs{};f.imageInputs->gridIndex=object.gridIndex;buildings.push_back(f);}
            OriginalBuildingUpdateContext cityContext(OriginalBuildingUpdateScope::AdmittedTicks,true);
            need(originalBuildingSavedCityContext(container.payload,snapshot.sizeOffset,cityContext),"complete nested city context");
            cityContext.cycleTail->alternateMode=false; //10DE044 explicit ordinary live-mode premise.
            cityContext.disasters.emplace(); //opt-in42A700 service;no clock or CRT premise.
            cityContext.stallSuppliers=true;
            cityContext.monthlyServices=true;
            cityContext.additionalWalkers=true;
            cityContext.industryCarts=true;
            cityContext.cycleTail->previousHealthRating=0; //explicitD6241C notification history
            cityContext.disasters->freeBuildingSlots=originalBuildingSavedInactiveSlots(container.payload,snapshot.buildings);
            need(bool(cityContext.disasters->freeBuildingSlots)&&originalBuildingSavedDisasterContext(container.payload,snapshot.terrainOffset,cityContext),"complete framed inactive building slots and nested saved serial for disaster allocations");
            cityContext.disasters->effectPlacementCulled=false; //explicit417460 viewport premise:effect cells visible.
            cityContext.disasters->visualEffectCount=0; //explicit8900E8 process effect count
            if(snapshot.layers.ground){cityContext.cycleTail->cropQuality=snapshot.layers.ground->state.gEAC3F0;cityContext.cycleTail->waterMode=snapshot.layers.ground->waterMode;}
            need(bool(snapshot.layers.figures),"complete original figure pool");cityContext.figures=snapshot.layers.figures->slots;
            cityContext.formations=originalBuildingSavedFormations(container.payload,snapshot.terrainOffset);
            cityContext.figureStationary=originalBuildingSavedFigureStationary(container.payload,*snapshot.layers.figures);
            cityContext.figureModels=originalFigureModels(std::string(figureModelBytes.begin(),figureModelBytes.end()),originalFigureSavedDifficulty(container.payload,snapshot.sizeOffset));
             cityContext.figureServices=originalFigureSavedServices(container.payload,snapshot.terrainOffset);
             cityContext.cropServices=originalFigureSavedCropServices(container.payload,snapshot.terrainOffset,snapshot.sizeOffset);
             need(bool(cityContext.cropServices),"nested SAV crop service restores month unavailable and per-type disabled inputs");
             cityContext.figureSpeechCounters=originalBuildingSavedSpeechCounters(container.payload,snapshot.terrainOffset);cityContext.figureSpeechCounts=speechCounts;
             need(bool(cityContext.figureSpeechCounters),"saved speech rotation counters restored without process defaults");
            cityContext.buildingLinks=originalFigureBuildingLinks(container.payload,snapshot.buildings);
            cityContext.goods=originalFigureSavedGoodsServices(container.payload,snapshot.layers.figures->end,snapshot.sizeOffset,snapshot.terrainOffset);
            cityContext.goodsRecords=originalBuildingSavedGoodsRecords(container.payload,snapshot.layers.figures->end);
            cityContext.religion=originalBuildingSavedReligion(container.payload,snapshot.sizeOffset);need(bool(cityContext.religion),"framed saved religion entries and scenario enabled bytes");
            cityContext.religion->previousRating=0;cityContext.religion->selected=-1; //explicit scratch inputs1312F78/85D720.
            const auto empireStates=originalBuildingSavedEmpireStates(container.payload,snapshot.layers.figures->end,&cityContext);
            need(bool(empireStates),"complete framed Empire3 states for phase13");cityContext.statistics->empireState=*empireStates;
            need(originalBuildingSavedTradeContext(container.payload,snapshot.sizeOffset,cityContext),"nested Population7 restores trade counters independently of Empire grids");
            cityContext.statistics->religionBonusEnabled=false; //explicit10BFB50 process premise.
            need(cityContext.formations&&cityContext.figureStationary&&cityContext.figureModels&&cityContext.figureServices&&cityContext.buildingLinks&&cityContext.goods,"all independent formation model storage services supplied");
            cityContext.buildingInputs=*parsed;cityContext.buildings.emplace();for(const auto& b:buildings)cityContext.buildings->emplace(b.slot,b);
            cityContext.houseTaxModel=*houseTaxes;cityContext.poolRoadAccess.emplace();cityContext.poolRoadReachable.emplace();cityContext.storageRoadStatus.emplace();cityContext.poolRoadSelected.emplace();cityContext.poolHookRoadAccess.emplace();cityContext.productionInputs=*industry;
            cityContext.employmentModel=*employment;cityContext.buildingUnavailable.emplace();
            //Explicit initial process scratch:30..35 survive phase33 reset.
            cityContext.buildingTotals.emplace();
            cityContext.buildingModels=originalBuildingModels(std::string(modelBytes.begin(),modelBytes.end()),unsigned(cityContext.labor->difficulty));
            cityContext.houseModels=originalBuildingHouseModels(std::string(modelBytes.begin(),modelBytes.end()),unsigned(cityContext.labor->difficulty));
            cityContext.evolutionDisabled=false;cityContext.forceHouseEvolution=false;
            cityContext.cropDispatchModel=std::array<int32_t,14>{5,3,4,2,3,2,10,6,8,4,3,4,50,8};
            cityContext.cropDispatchRadius=std::array<int32_t,2>{3,3};cityContext.cropFestival=originalBuildingSavedCropFestival(container.payload);
            need(bool(cityContext.cropFestival),"nested Festival4 restores crop ranking predicate without process premise");
            cityContext.effectDecayCounter=0;cityContext.effectGrid.emplace(51984);
            for(size_t n=0;n<51984;++n)cityContext.effectGrid->at(n)=detail::u32(container.payload.data()+snapshot.terrainOffset+original_save19::serviceGrid+4*n);
            need(bool(cityContext.buildingModels),"building thirteen-column model applies explicit saved difficulty");
            for(const auto& b:buildings){const auto& i=parsed->at(b.slot);const auto resource=originalBuildingSavedUnavailable(container.payload,snapshot.sizeOffset,i.output);
                need(bool(resource),"per-building output availability");cityContext.buildingUnavailable->emplace(b.slot,!i.enabled||*resource!=0);}
            need(originalBuildingSavedNoticeCountdown(container.payload,snapshot.terrainOffset,cityContext),"saved shortage notification countdown");
             cityContext.highestEverBuildingSlot=0;cityContext.buildingRegistrySize=4000;cityContext.highestBuildingSlot=0;
             for(const auto& b:buildings)*cityContext.highestBuildingSlot=std::max(*cityContext.highestBuildingSlot,uint32_t(b.slot));
            cityContext.cityEmployment->shortageNotice=false;cityContext.cityEmployment->unemploymentNotice=false;
            cityContext.labor->populationNotices=std::array<bool,10>{};
            for(unsigned n=0;n<10;++n)cityContext.labor->populationNotices->at(n)=container.payload.at(snapshot.terrainOffset+1363680+n)!=0;
             //Explicit isolated process inputs: notification flags false,coverage
             //scratch0,migrant spacing0,placement check false. CRT/wall clock remain absent;
             //migrant allocation does not consume either input.
             //Animal region and shortage countdown are restored SAV values.
             cityContext.serviceCoverage=std::array<int32_t,11>{};cityContext.labor->spacing=0;cityContext.scenarioFigurePlacementCheck=false;
            cityContext.figureCellHeads=snapshot.layers.figures->cellHeads;
            need(originalBuildingSavedHookContext(container.payload,snapshot.terrainOffset,cityContext),"hook countdown and walker-disabled byte restored by SAV readers");
             if(count==1)std::cout<<"{\"city_source\":"<<saves<<",\"buildings\":"<<buildings.size()<<",\"population\":"<<*cityContext.populationTotal<<",\"pending_statistics\":"<<cityContext.labor->statisticsPending<<",\"health\":"<<cityContext.labor->health<<",\"sentiment\":"<<cityContext.labor->sentiment<<",\"tax_rate\":"<<cityContext.accounting->taxRate<<",\"phase\":"<<detail::u32(container.payload.data()+snapshot.terrainOffset+original_save19::c82ef8)<<",\"month_part\":"<<detail::u32(container.payload.data()+snapshot.terrainOffset+original_save19::c82ef0)<<",\"month\":"<<detail::u32(container.payload.data()+snapshot.sizeOffset-176)<<"}\n";
            for(size_t n=1999;n>0;--n)if(!cityContext.figures->at(n).alive)cityContext.freeFigureSlots.push_back(n);
            if(roads){cityContext.cropBase=roads->cropBase;cityContext.terrain=roads->terrain;cityContext.movement=movement;cityContext.activeSide=originalFigureSpawnServices(container.payload,snapshot.sizeOffset)->side;
                cityContext.terrainOwners=snapshot.layers.ground->owner;cityContext.terrainRandom=snapshot.layers.ground->state.randomByte;
                for(const auto& b:buildings){const auto access=b.type==59||b.type==62||b.type==66||b.type==67?
                     originalBuildingMultipartRoadAccess(b,snapshot.buildings,*roads,parsed->at(b.slot).parentSlot):originalBuildingIsHouse(b.type)?originalBuildingHouseRoadAccess(b,*roads):originalBuildingRoadAccess(b,*roads);
                     need(bool(access),"complete pool road output");cityContext.poolRoadAccess->emplace(b.slot,*access);cityContext.poolRoadReachable->emplace(b.slot,access->distance!=0);
                     if(b.type==33||b.type==35||b.type==43||b.type==53||b.type==72||b.type==124||b.type==127||b.type==192||b.type==193||b.type==207||b.type==211||b.type==214||b.type==71){const auto adjacent=originalBuildingHouseRoadAccess(b,*roads,false);if(adjacent){cityContext.poolRoadSelected->emplace(b.slot,adjacent->selected);cityContext.poolHookRoadAccess->emplace(b.slot,*adjacent);}else if(b.type==33||b.type==35||b.type==43||b.type==53)need(false,"complete pool virtual58 adjacent-road selection");}
                     if(b.type==53||b.type==54||b.type==58){const auto ranked=originalBuildingHouseRoadAccess(b,*roads,false);need(bool(ranked),"storage ranked road query closes");
                     cityContext.poolRoadSelected->operator[](b.slot)=ranked->selected;cityContext.poolHookRoadAccess->operator[](b.slot)=*ranked;
                    uint8_t status=ranked->selected?1:0;
                    if(!status&&b.type==53){auto fallback=b;fallback.size=5;const auto wider=originalBuildingHouseRoadAccess(fallback,*roads,false);need(bool(wider),"Mill model width5 storage fallback");if(wider->selected)status=2;}
                    cityContext.storageRoadStatus->emplace(b.slot,status);}
                    }
                cityContext.applyLoadRoadRefresh=true;
                cityContext.irrigation.emplace();auto& irrigation=*cityContext.irrigation;
                const auto scene=composeOriginalSavedGroundScene(snapshot.terrain,snapshot.buildings,*snapshot.layers.ground,archive,ground,elevation);
                irrigation.image=scene.surface.image;irrigation.subTile=scene.surface.subTile;irrigation.owners=roads->owners;irrigation.ownerTypes=snapshot.buildings.slotTypes;
                need(archive.imageIndex[0x35]>=201,"irrigation435 archive table handle");irrigation.baseImage=(2u<<14)|uint32_t(archive.imageIndex[0x35]-201);
                //524360 registration is the cIrrigation class only (vtable7B6844).
                for(const auto& b:buildings)need(b.type!=57,"original irrigation registry is empty by complete type pool");}
             if(roads){cityContext.resourceGrowth.emplace();auto& gr=*cityContext.resourceGrowth;
                 gr.surface=snapshot.layers.ground->state;gr.surface.image=cityContext.irrigation->image;gr.owners=snapshot.layers.ground->owner;
                  for(uint16_t code:{uint16_t(0x620),uint16_t(0x624),uint16_t(0x625),uint16_t(0x627)}){size_t index=0;need(resolveGroundTileCode(ground,code,index)&&index>=200,"resource image uses the trimmed terrain table lookup");gr.imageBases.emplace(code,(3u<<14)|uint32_t(index-200));}
                  size_t ruinIndex=0;need(resolveGroundTileCode(ground,0x612,ruinIndex),"disaster replacement uses existing cited terrain612 selector");cityContext.disasters->ruinImageBase=(3u<<14)|uint32_t(ruinIndex);}
             for(const auto& f:buildings){++live[f.type];OriginalBuildingUpdateState state{f,parsed->at(f.slot),std::nullopt};
                const auto ip=industry->find(f.slot);if(ip!=industry->end())state.production=ip->second;
                const auto access=roads?(f.type==59||f.type==62||f.type==66||f.type==67?
                     originalBuildingMultipartRoadAccess(f,snapshot.buildings,*roads,parsed->at(f.slot).parentSlot):originalBuildingIsHouse(f.type)?originalBuildingHouseRoadAccess(f,*roads):originalBuildingRoadAccess(f,*roads)):std::nullopt;
                if(count==1){if(access)++roadComputed;else ++roadRefused;}
                need(state.inputs.identity==f.slot,"saved building identity equals table slot");
                auto ctx=originalBuildingSavedUpdateContext(container.payload,snapshot.terrainOffset,snapshot.sizeOffset,f,OriginalBuildingUpdateScope::AdmittedTicks,true);need(bool(ctx),"explicit saved city phase and terrain context");
                const auto local=*ctx;*ctx=cityContext;ctx->phase=local.phase;ctx->monthPart=local.monthPart;ctx->cycle=local.cycle;ctx->month=local.month;ctx->terrainFlags=local.terrainFlags;ctx->typeDisabled=local.typeDisabled;
                ctx->unavailable=originalBuildingSavedUnavailable(container.payload,snapshot.sizeOffset,state.inputs.output);
                const auto required=employment->find(f.type);if(required!=employment->end())ctx->requiredWorkers=required->second;
                if(state.production){ctx->festivalProductionBoost=originalBuildingSavedProductionBoost(container.payload,f.type);need(bool(ctx->festivalProductionBoost),"Festival4 production predicate supplied");}
                if(roads){ctx->roadAccess=access;ctx->roadRefreshOrdinaryExit=ordinaryRoadExit;}
                ctx->houses=*houses;ctx->houseModelCapacity=*houseModels;
                if(count==1&&roads&&ordinaryRoadExit){auto passContext=*ctx;passContext.phase=21;
                    auto pass=originalBuildingStateAfterUpdates(state,passContext,1);if(pass.state){++phase21Computed;
                        need(pass.state->roadDistance&&pass.state->roadX&&pass.state->roadY,"road pass publishes every retained road field");}
                    passContext.phase=22;pass=originalBuildingStateAfterUpdates(state,passContext,1);need(bool(pass.state),"complete house capacity pass returns");++phase22Computed;
                    capacityTotals[saves]={*pass.context->cityHouseCapacity,*pass.context->cityHouseFree};
                    const std::array<std::pair<uint32_t,uint32_t>,6> totals{{{0,0},{572,0},{1066,69},{98,70},{0,0},{28,0}}};
                    need(capacityTotals[saves]==totals[saves-1],"phase22 original city capacity and free totals lock all supported sources");}
                if(state.inputs.industry){need(f.imageInputs&&f.imageInputs->cropWord4==originalBuildingCropProgress(state.inputs),"raw industrial progress equals independent existing selector input");++consistent;}
                 auto result=originalBuildingStateAfterUpdates(state,*ctx,count);
                  if(count==1&&f.slot==buildings.front().slot){auto growth=*ctx;
                      const auto resource=originalBuildingResourceGrowthStep(growth);
                      need(resource==OriginalBuildingUpdateBlocker::None,"complete original terrain-resource phase closes with saved engine random");
                      std::cout<<"{\"resource_source\":"<<saves<<",\"changed\":"<<growth.resourceGrowth->changed<<",\"image_writes\":"<<growth.resourceGrowth->imageWrites<<",\"random_draws\":"<<growth.resourceGrowth->randomCalls<<",\"mature_trees\":"<<growth.resourceGrowth->matureTrees.size()<<",\"mature_reeds\":"<<growth.resourceGrowth->matureReeds.size()<<"}\n";}
                   if(result.state){++tickComputed[f.type];tickSelectorInputs[f.type]+=result.changedSelectorInputs;
                       createdFigures[f.type]+=result.context->createdFigureRecords.size();removedFigures[f.type]+=result.context->removedFigureRecords.size();++figureRecordOutcomes;
                       need(result.context->createdFigureRecords.size()==result.context->allocatedFigures.size()&&result.context->removedFigureRecords.empty(),"complete original call publishes every new figure record and no unexecuted removals");
                       if(f.slot==buildings.front().slot)std::cout<<"{\"N\":"<<count<<",\"source\":"<<saves<<",\"created_figures\":"<<result.context->createdFigureRecords.size()<<",\"removed_figures\":"<<result.context->removedFigureRecords.size()<<",\"new_ruins\":"<<result.context->disasters->createdBuildings.size()<<",\"supplier_calls\":"<<result.context->stallSupplierCalls<<"}\n";
                       if(count==100&&saves==4){std::map<unsigned,size_t> effectTypes;for(const auto& effect:result.context->createdFigureRecords)++effectTypes[effect.type];
                           need(effectTypes==std::map<unsigned,size_t>{{1,72}}&&result.context->disasters->createdBuildings.size()==25&&result.context->disasters->destroyedBuildings==std::vector<size_t>{5},"original Mill threshold produces25 nonburning ruins72 debris and original slot5 tombstone");}
                       if(f.type==67&&count>=100)need(result.state->inputs.supplierStatus==1&&result.context->stallSupplierCalls>0&&result.context->supplierRequests.empty(),"original Stall67 qualified resource19 search finds no supplier and preserves explicit status1");
                      if(count==1&&f.slot==buildings.front().slot){auto later=*result.context;
                          need(originalBuildingTradeStep(later)==OriginalBuildingUpdateBlocker::None&&later.trade->calls==1&&later.trade->eligible==(saves==2||saves==3?1u:0u),"original nonempty trade context closes four cities with exact eligible partner count");
                          size_t quotas=0;for(const auto& partner:later.trade->partners)for(auto quota:partner.quota)quotas+=quota!=0;
                          need(quotas>0&&later.trade->timersChanged==0&&!later.trade->dispatchDelay,"original trade preserves nonempty quotas and saved timers without assumed dispatch delays");
                          need(originalBuildingTotalsStep(later)==OriginalBuildingUpdateBlocker::None&&later.buildingTotals->calls==1,"original phase33 complete retained type and resource totals close all four cities");
                          need(originalBuildingDesirabilityStep(later)==OriginalBuildingUpdateBlocker::None&&originalBuildingApplyDesirability(later)==OriginalBuildingUpdateBlocker::None,"original square rectangular and terrain influences apply to all four complete pools");
                          size_t affected=0,changedDesirability=0;for(auto value:*later.desirability)affected+=value!=0;
                          for(const auto& entry:*later.buildingInputs)changedDesirability+=entry.second.desirability!=parsed->at(entry.first).desirability;
                          std::cout<<"{\"later_services_source\":"<<saves<<",\"trade_eligible\":"<<later.trade->eligible<<",\"nonzero_quotas\":"<<quotas<<",\"timers_changed\":"<<later.trade->timersChanged<<",\"desirability_cells\":"<<affected<<",\"building_desirability_changed\":"<<changedDesirability<<"}\n";}
                       if((count==10||count>=51)&&f.slot==buildings.front().slot){const unsigned prefixCount=count==10?4:count==51?32:count==100?51:102;const auto prefix=originalBuildingStateAfterUpdates(state,*ctx,prefixCount);
                          need(bool(prefix.state),"original split prefix closes");const auto suffix=originalBuildingStateAfterUpdates(*prefix.state,*prefix.context,count-prefixCount);
                          need(suffix.state&&suffix.context->phase==result.context->phase&&suffix.context->accountingCalls==result.context->accountingCalls&&
                              suffix.context->networkCalls==result.context->networkCalls&&suffix.context->allocatedFigures==result.context->allocatedFigures&&
                              suffix.context->freeFigureSlots==result.context->freeFigureSlots&&suffix.context->populationTotal==result.context->populationTotal,
                               "original split through N200 preserves load order city services and allocator state");
                           need(prefix.context->createdFigureRecords.size()+suffix.context->createdFigureRecords.size()==result.context->createdFigureRecords.size()&&suffix.context->removedFigureRecords.empty(),"split continuation publishes disjoint per-call figure deltas without duplicate allocations");
                          need(suffix.state->inputs.model==result.state->inputs.model&&suffix.state->inputs.modelUpgrade==result.state->inputs.modelUpgrade&&suffix.state->inputs.fireRisk==result.state->inputs.fireRisk&&suffix.state->inputs.damageRisk==result.state->inputs.damageRisk&&suffix.context->cycle==result.context->cycle&&suffix.context->monthPart==result.context->monthPart&&suffix.context->notificationEffects==result.context->notificationEffects,"split continuation retains late-phase model risk cycle and notification writes");}
                      if(count==1&&f.slot==buildings.front().slot){auto serviceContext=*result.context;serviceContext.phase=1;serviceContext.applyLoadRoadRefresh=false;
                          const auto accountState=originalBuildingStateAfterUpdates(*result.state,serviceContext,1);need(bool(accountState.state),"full accounting phase closes original source after road initialization");
                          serviceContext.phase=23;const auto laborState=originalBuildingStateAfterUpdates(*result.state,serviceContext,1);need(bool(laborState.state),"labor and pending population statistics close original source");
                           serviceContext=*laborState.context;serviceContext.phase=25;const auto jobs=originalBuildingStateAfterUpdates(*laborState.state,serviceContext,1);need(bool(jobs.state),"employment distribution closes original source");
                           constexpr int32_t populations[]={0,572,1012,28,0,28},laborAvailable[]={0,234,406,11,0,11},employedTotals[]={0,234,399,11,0,11};
                           need(laborState.context->populationTotal==populations[saves-1]&&jobs.context->cityEmployment->available==laborAvailable[saves-1]&&
                               jobs.context->cityEmployment->employed==employedTotals[saves-1]&&laborState.context->allocatedFigures.empty(),"original labor population and employment totals use complete saved city inputs");
                           need(!laborState.context->crtRandom&&!laborState.context->wallClock&&laborState.context->crtRandomCalls==0,"original reached labor needs no fabricated CRT seed or wall clock");
                          const auto& a=*accountState.context->accounting;const auto& d=*accountState.context->cityDerived;
                          std::cout<<"{\"city_services_source\":"<<saves<<",\"taxable_ordinary\":"<<a.taxableOrdinary<<",\"taxable_elite\":"<<a.taxableElite<<",\"food\":"<<d.food<<",\"labor_available\":"<<jobs.context->cityEmployment->available<<",\"employed\":"<<jobs.context->cityEmployment->employed<<",\"allocated_figures\":"<<laborState.context->allocatedFigures.size()<<",\"population_after\":"<<*laborState.context->populationTotal<<"}\n";}
                     if(result.selectorChanged){++tickImages[f.type];const auto bound=bindOriginalBuildingBaseImage(result.state->building,"DATA/China_General.sg3",archive);
                         need(bool(bound),"admitted changed selector binds existing archive");const auto image=decodeSG3Sprite(archive,bound->archiveIndex,root.resolve("DATA/China_General.555"));
                         need(image.status==SG3DecodeStatus::Decoded&&image.image.valid(),"admitted changed image decodes");++tickDecoded[f.type];}
                     if(count==1)need(result.changedSelectorInputs==0&&!result.selectorChanged,"N1 admitted tick keeps all existing image selectors");
                  }else {++tickRefused[originalBuildingUpdateBlockerName(result.blocker)];need(bool(result.refusedPhase),"admitted refusal names its exact phase");++refusedPhases[*result.refusedPhase];
                       ++typeRefused[{f.type,*result.refusedPhase}];
                      need(result.operations<count&&result.operations%51==(*result.refusedPhase+51-*ctx->phase)%51&&!result.context,"atomic refusal reports exact executed prefix without publishing state");
                      if(count>=100&&result.operations>=51){const auto prefix=originalBuildingStateAfterUpdates(state,*ctx,51);need(bool(prefix.state),"later-cycle refusal has a complete first51 prefix");
                          const auto suffix=originalBuildingStateAfterUpdates(*prefix.state,*prefix.context,count-51);
                          need(!suffix.state&&!suffix.context&&suffix.blocker==result.blocker&&suffix.refusedPhase==result.refusedPhase&&suffix.operations+51==result.operations,"second-cycle split refusal preserves exact total completed operations and phase");}}
                ctx->scope=OriginalBuildingUpdateScope::ProductionPasses;result=originalBuildingStateAfterUpdates(state,*ctx,count);
                if(!result.state){++productionRefused[originalBuildingUpdateBlockerName(result.blocker)];continue;}
                ++productionComputed[f.type];selectorInputs[f.type]+=result.changedSelectorInputs;
                if(state.production){if(state.production->industry!=result.state->production->industry){++industryChanged;++industrialChanges[f.type];}else ++industryGated;}
                if(state.inputs.industry&&originalBuildingCropProgress(state.inputs)!=originalBuildingCropProgress(result.state->inputs))++growthRecords;
                if(result.selectorChanged){++changedImages[f.type];auto bound=bindOriginalBuildingBaseImage(result.state->building,"DATA/China_General.sg3",archive);
                    need(bool(bound),"changed crop selector binds existing archive API");auto image=decodeSG3Sprite(archive,bound->archiveIndex,root.resolve("DATA/China_General.555"));need(image.status==SG3DecodeStatus::Decoded&&image.image.valid(),"changed production image word decodes");++decodedImages[f.type];}
                if(originalBuildingIsHouse(f.type)){ctx->scope=OriginalBuildingUpdateScope::HouseServiceDecayPasses;auto service=originalBuildingStateAfterUpdates(state,*ctx,count);need(bool(service.state),"original house service decay closes");++serviceRecords;
                    bool changedService=false;for(unsigned n=0;n<61;++n)if(state.inputs.house->at(n)!=service.state->inputs.house->at(n)){++serviceBytes;changedService=true;}
                    serviceChanged+=changedService;}
            }
        }
        need(saves==6&&live==expected&&consistent==777,"six-source1065/type and777 crop consistency denominators");
        size_t ticks=0,production=0,changed=0,decoded=0,inputs=0;for(const auto& e:tickComputed)ticks+=e.second;for(const auto& e:productionComputed)production+=e.second;
        for(const auto& e:changedImages)changed+=e.second;for(const auto& e:decodedImages)decoded+=e.second;for(const auto& e:selectorInputs)inputs+=e.second;
         need(production==1065&&productionComputed==expected&&productionComputed[194]==287&&productionComputed[196]==490&&productionComputed[59]==2,"production closes all27 types including32 industrial records");
        need(ticks==(count<=20?1065u:1063u),"exact retained admissions through N200 with genuine farmer wall time refusals");
        need(growthRecords==137&&inputs==137&&selectorInputs[194]==114&&selectorInputs[196]==23,"real growth and selector-input changes from saved flags, never fitted deltas");
        if(count==1||count==10||count==100)need(changed==(count==1?9u:count==10?82u:137u)&&changedImages[194]==(count==1?6u:count==10?63u:114u)&&
            changedImages[196]==(count==1?3u:count==10?19u:23u),"per-type image-stage transition denominator locks");
        need(serviceRecords==70,"all70 house service records close");
        need(serviceChanged==52&&serviceBytes==208,"52 of70 saved houses change208 service bytes without selector changes");
         std::map<std::string,size_t> refused;if(count>=48)refused["farmer_wall_clock_766da0_required"]=2;
         need(tickRefused==refused&&productionRefused.empty(),"exact admitted and isolated refusal partitions");
          need(ticks+std::accumulate(refusedPhases.begin(),refusedPhases.end(),size_t(0),[](size_t total,const auto& e){return total+e.second;})==1065,"exact reached scheduler phase partitions");
         std::map<std::pair<uint16_t,uint32_t>,size_t> expectedTypeRefused;
         if(count>=48)expectedTypeRefused[{192,31}]=2;
         need(typeRefused==expectedTypeRefused,"all27 semantic types retain exact refused-phase partitions");
         std::map<uint32_t,size_t> phaseExpected;if(count>=48)phaseExpected[31]=2;
         need(refusedPhases==phaseExpected,"exact first-refused scheduler phases through second cycle");
         for(const auto& e:expected){size_t typeMissing=0;for(const auto& r:expectedTypeRefused)if(r.first.first==e.first)typeMissing+=r.second;
             need(tickComputed[e.first]==e.second-typeMissing,"per-type admitted denominator includes every success and precise refusal");
             const size_t expectedInputs=count<48?0:e.first==194?114:e.first==196?23:e.first==7?3:0;
             const size_t expectedImages=count<48?0:e.first==194?(count==200?25:count==153?19:count==100?11:6):e.first==196?(count>=153?4:3):0;
             need(tickSelectorInputs[e.first]==expectedInputs&&tickImages[e.first]==expectedImages&&tickDecoded[e.first]==expectedImages,"per-type admitted selector inputs image changes and decodes stay independently exact");}
         std::map<uint16_t,size_t> expectedCreated;
         if(count>=48)expectedCreated={{33,4},{72,1},{124,1}};
         if(count>=100){expectedCreated[2]=720;expectedCreated[3]=288;expectedCreated[33]=148;expectedCreated[53]=72;}
         if(count>=153){expectedCreated[33]=149;expectedCreated[211]=1;}
         if(count==200){expectedCreated[35]=1;expectedCreated[43]=1;}
         for(const auto& e:expected)need(createdFigures[e.first]==expectedCreated[e.first]&&removedFigures[e.first]==0,"all27 types assert exact exported figure records across successful independent outcomes");
        need(industryChanged==20&&industryGated==12,"20 of32 industrial records mutate and12 remain gated or saturated");
        need(industrialChanges==std::map<uint16_t,size_t>{{33,4},{35,8},{43,8}},"industrial mutation counts partition exactly by Hunter Clay Kiln");
        need(accountingComputed==6,"accounting allocation service closes6 of6 original cities");
        if(count==1)need(roadComputed==1065&&roadRefused==0&&phase21Computed==1065&&phase22Computed==1065,"road helper and ordinary phase21 close all10 multipart overrides;phase22 covers1065");
        need(changed==decoded,"all changed image words decoded denominator");
        std::cout<<"{\"N\":"<<count<<",\"buildings\":1065,\"admitted_ticks_computed\":"<<ticks<<",\"production_passes_computed\":"<<production<<",\"crop_progress_records_changed\":"<<growthRecords<<",\"image_selector_inputs_changed\":"<<inputs<<",\"image_words_changed\":"<<changed<<",\"image_words_decoded\":"<<decoded<<",\"crop_raw_selector_consistency\":"<<consistent<<",\"house_service_records\":"<<serviceRecords<<",\"house_service_records_changed\":"<<serviceChanged<<",\"house_service_bytes_changed\":"<<serviceBytes<<"}\n";
        need(figureRecordOutcomes==ticks,"figure output denominator equals successful retained outcomes");
        for(const auto& e:live)std::cout<<"{\"N\":"<<count<<",\"type\":"<<e.first<<",\"live\":"<<e.second<<",\"ticks_computed\":"<<tickComputed[e.first]<<",\"tick_selector_inputs_changed\":"<<tickSelectorInputs[e.first]<<",\"tick_images_changed\":"<<tickImages[e.first]<<",\"tick_images_decoded\":"<<tickDecoded[e.first]<<",\"created_figures\":"<<createdFigures[e.first]<<",\"removed_figures\":"<<removedFigures[e.first]<<",\"production_computed\":"<<productionComputed[e.first]<<",\"industry_records_changed\":"<<industrialChanges[e.first]<<",\"selector_inputs_changed\":"<<selectorInputs[e.first]<<",\"images_changed\":"<<changedImages[e.first]<<",\"images_decoded\":"<<decodedImages[e.first]<<"}\n";
         for(const auto& e:tickRefused)std::cout<<"{\"N\":"<<count<<",\"scope\":\"admitted_ticks\",\"blocker\":\""<<e.first<<"\",\"refused\":"<<e.second<<"}\n";
         for(const auto& e:typeRefused)std::cout<<"{\"N\":"<<count<<",\"type\":"<<e.first.first<<",\"refused_phase\":"<<e.first.second<<",\"refused\":"<<e.second<<"}\n";
        for(const auto& e:productionRefused)std::cout<<"{\"N\":"<<count<<",\"scope\":\"production_passes\",\"blocker\":\""<<e.first<<"\",\"refused\":"<<e.second<<"}\n";
        std::cout<<"{\"N\":"<<count<<",\"industry_changed\":"<<industryChanged<<",\"industry_unchanged\":"<<industryGated<<",\"road_service_computed\":"<<roadComputed<<",\"road_service_refused\":"<<roadRefused<<"}\n";
        for(const auto& total:capacityTotals)std::cout<<"{\"phase22_source\":"<<total.first<<",\"city_130F994_capacity\":"<<total.second.first<<",\"city_130F998_free\":"<<total.second.second<<"}\n";
    }
}
}
int main(){try{cycleTailTransactions();authored();const size_t authoredChecks=checks;original();std::cout<<"{\"passed\":true,\"authored_checks\":"<<authoredChecks<<",\"all_checks\":"<<checks<<"}\n";return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
