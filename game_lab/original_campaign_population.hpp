#pragma once
#include "original_campaign.hpp"
#include "original_building_update.hpp"

namespace game_lab {
inline void originalCampaignApplyReligionFlags(OriginalBuildingUpdateContext::Religion& religion,const OriginalCampaignReligionFlags& flags){
    religion.scenarioEnabled=flags.deity;
    for(unsigned n=0;n<4;++n)religion.worship[n].enabled=flags.worship[n]!=0;
}
// Older PAK openings copied bytes 6..21 of the first MAP Scenario6 instead
// of the nested record. Repair only the impossible (>1) signature exactly
// matching that bound source. All values, ratings and counters stay intact.
inline bool originalCampaignRepairLegacyReligion(OriginalBuildingUpdateContext::Religion& religion,
    const std::vector<uint8_t>& firstMapScenario,const OriginalCampaignReligionFlags& flags){
    if(firstMapScenario.size()!=1479||detail::u16(firstMapScenario.data())!=6)return false;
    bool impossible=false;
    for(unsigned n=0;n<4;++n)if(religion.worship[n].enabled!=(firstMapScenario[6+n]!=0))return false;
    for(unsigned n=0;n<12;++n){if(religion.scenarioEnabled[n]!=firstMapScenario[10+n])return false;
        impossible|=religion.scenarioEnabled[n]>1;}
    if(!impossible)return false;originalCampaignApplyReligionFlags(religion,flags);return true;
}
// HYPOTHESIS(campaign-population-reset): the represented Population7 values
// start from 590A70's reset, followed by campaign finance, 592240 priorities
// and the empty-house 53BB30 branch. Other city services are caller-owned.
inline bool originalCampaignBindFreshPopulation(const OriginalCampaignMission& mission,unsigned difficulty,
    OriginalBuildingUpdateContext& context){
    const auto finance=originalCampaignFinanceStart(mission.scenario,difficulty);
    if(!finance||mission.faction>=22)return false;
    auto c=context;c.populationTotal=0;c.populationPeak=0;c.treasury=finance->treasury;
    c.houseRegistry.reset(); //52E7C0 -> 42D790 -> 5178A0 resets the registry date to year -10000.
    c.elapsedYears=finance->year;c.scenarioStartYears=finance->year;c.scenarioMonths=0;c.scenarioMonthCounter=0;
    c.unemploymentTrend=0;c.shortageNoticeCountdown=0;c.serviceCombinedRating=0;c.cityCountA=c.cityCountB=0;
    c.unavailableResources=std::array<int16_t,36>{};c.dispatchedProduction.fill(0);c.previousYearProduction.fill(0);
    OriginalBuildingUpdateContext::Accounting accounting;accounting.taxRate=9;accounting.wages=30;
    accounting.diplomaticFeeRaised=0;accounting.goodsWithdrawalSlot=0; // 590A80 clears Population.
    accounting.treasuryStart=finance->treasury;accounting.tributeIncomeComponent=0;accounting.buckets.emplace();c.accounting=accounting;
    OriginalBuildingCityEmployment employment;for(unsigned n=0;n<9;++n)employment.rows[n].priority=3;
    if(context.cityEmployment){employment.shortageNotice=context.cityEmployment->shortageNotice;employment.unemploymentNotice=context.cityEmployment->unemploymentNotice;}
    c.cityEmployment=employment;
    OriginalBuildingUpdateContext::Labor labor;labor.sentiment=60;labor.health=80;labor.difficulty=int32_t(difficulty);labor.wageBand=3;
    labor.sentimentReached350=0;labor.previousSentiment=0;labor.sentimentHouseRating=23;labor.populationNotices=std::array<bool,10>{};c.labor=labor;
    auto stats=context.statistics.value_or(OriginalBuildingUpdateContext::Statistics{});
    if(c.religion&&c.religion->lastOfferingMonth){
        for(auto& worship:c.religion->worship)for(auto& entry:worship.entries)
            if(entry.status==2)entry.status=1;
        c.religion->lastOfferingMonth.reset();
        stats.religionBonusEnabled=false;stats.religionBonus.reset();
    }
    stats.primaryBuilding=stats.alternateBuilding=stats.emptyCycles=stats.capacity=0;stats.primaryPresent=0;
    stats.currentFaction=mission.faction;stats.demand.fill(0);stats.groups.fill(0);c.statistics=stats;
    OriginalBuildingUpdateContext::CycleTail tail;tail.populationHistory.emplace();tail.healthTarget=tail.smoothedHealth=80;tail.currentHealthRating=152;
    if(context.cycleTail){tail.alternateMode=context.cycleTail->alternateMode;tail.previousHealthRating=context.cycleTail->previousHealthRating;
        tail.annualUiFlag=context.cycleTail->annualUiFlag;tail.annualManagerFlag=context.cycleTail->annualManagerFlag;
        tail.annualHouseRegistryFlag=context.cycleTail->annualHouseRegistryFlag;tail.annualHousePopulation=0;tail.annualElitePopulation=0;
        tail.waterMode=context.cycleTail->waterMode;tail.cropQuality=context.cycleTail->cropQuality;}
    c.cycleTail=std::move(tail);context=std::move(c);return true;
}
// 52D201..5E4 restores the MAP Scenario6; selected campaign settings later
// replace the mission year and funds. The remaining city inputs come from MAP.
// 52C9C0 restores the conflict byte from the empire stream's Scenario6 after
// loading the MAP scenario.
inline bool originalCampaignBindMapScenario(const std::vector<uint8_t>& map,const OriginalCampaignMission& mission,OriginalBuildingUpdateContext& c){
    constexpr size_t start=56,bytes=1479;if(map.size()<start+bytes||detail::u16(map.data()+start)!=6)return false;
    const auto empire=originalCampaignEmpireStartupData(mission.empirePayload);if(!empire)return false;
    const auto religion=originalCampaignReligionFlags(empire->scenario);if(!religion)return false;
    if(c.religion)originalCampaignApplyReligionFlags(*c.religion,*religion);
    const auto* p=map.data()+start;c.engineRegion=detail::i16(p+632);c.scenarioFoodOverride=originalBuildingI32(detail::u32(p+704));c.academyPaperEnabled=detail::i16(p+905);
    c.scenarioPartnerConflict=empire->scenario[1460];std::array<int16_t,4> roads{};
    for(unsigned n=0;n<4;++n)roads[n]=detail::i16(p+794+2*n);c.roadEndpoints=roads;
    return true;
}
}
