// SPDX-License-Identifier: MIT
#pragma once
#include "original_campaign_cold_start.hpp"
#include "original_world_checkpoint_codec.hpp"

namespace game_lab {
inline bool originalCampaignDiplomacyFieldsMissing(const OriginalWorldSnapshot& world){
    if(!world.city.buildingContext||!world.city.buildingContext->trade||!world.city.buildingContext->accounting)return false;
    if(!world.city.buildingContext->accounting->diplomaticFeeRaised)return true;
    for(const auto& partner:world.city.buildingContext->trade->partners)
        for(const auto& relation:partner.relations)if(!relation.pendingRequests)return true;
    return false;
}
// HYPOTHESIS(qin-legacy-diplomacy-projection): this exact cold-start and
// transition lineage ran in a port which did not represent or write child5's
// request slots or the trade-fee flag. Recover the slots from the bound PAK
// and assume the omitted fee flag remained at its fresh zero default, not the
// original executable's potentially different diplomatic history. The predecessor is
// mandatory; all validation precedes any mutation. Strict callers pass false.
inline bool originalCampaignRestoreLegacyDiplomacy(OriginalAppWorld& target,const OriginalAppWorld& predecessor,
    const std::vector<uint8_t>& package,bool allowHypothesis){
    constexpr const char* path="Campaigns/4 Qin Dynasty.pak";
    if(!allowHypothesis||!target.loadHypotheses||!predecessor.loadHypotheses||!target.opening||!predecessor.opening||
       target.sourceKind!=2||predecessor.sourceKind!=2||target.opening->mission!=1||!target.opening->transition||
       predecessor.opening->mission!=0||predecessor.opening->transition||!predecessor.world.city.goalCompletionObserved||
       target.world.source.source.relative!=path||predecessor.world.source.source.relative!=path||
       target.opening->assets.source.relative!=path||predecessor.opening->assets.source.relative!=path||
       target.world.source.source.digest!=predecessor.world.source.source.digest||
       target.world.source.source.digest!=target.opening->assets.source.digest||
       target.world.source.source.digest!=predecessor.opening->assets.source.digest||
       target.world.source.source.bytes!=package.size()||originalWorldDigest(package.data(),package.size())!=target.world.source.source.digest||
       target.world.continuation.updates<=predecessor.world.continuation.updates||
       !originalCampaignDiplomacyFieldsMissing(target.world)||!originalCampaignDiplomacyFieldsMissing(predecessor.world)||
       !predecessor.world.city.buildingContext->cycleTail||
       !predecessor.world.city.figures.services)return false;
    const auto& prior=*predecessor.world.city.figures.services;const auto& transition=*target.opening->transition;
    if(!prior.allocationSerial||*prior.allocationSerial!=transition.allocationSerial||prior.serviceGrid!=transition.serviceGrid||
       !predecessor.world.city.buildingContext->cycleTail->waterMode||
       *predecessor.world.city.buildingContext->cycleTail->waterMode!=transition.waterMode)return false;
    original_world_codec_detail::Writer a,b;a.v2=b.v2=true;
    a.value(target.opening->initialSession);b.value(predecessor.world.continuation.session);if(a.bytes!=b.bytes)return false;
    const auto noTravel=[](const OriginalWorldSnapshot& world){
        for(const auto& [_,f]:world.city.figures.figures)if(f.alive&&(f.type==43||f.type==44))return false;
        if(!world.city.scenarioMessages||world.city.scenarioMessages->count>world.city.scenarioMessages->records.size())return false;
        for(unsigned n=0;n<world.city.scenarioMessages->count;++n){const auto type=world.city.scenarioMessages->records[n][2];
            if(type>=41&&type<=43)return false;}
        return true;
    };
    if(!noTravel(target.world)||!noTravel(predecessor.world))return false;
    auto& dest=*target.world.city.buildingContext->trade;
    auto& account=*target.world.city.buildingContext->accounting;
    if(account.diplomaticFeeRaised&&*account.diplomaticFeeRaised!=0)return false;
    if(predecessor.world.city.buildingContext->accounting->diplomaticFeeRaised)return false;
    for(const auto& p:predecessor.world.city.buildingContext->trade->partners)for(const auto& r:p.relations)if(r.pendingRequests)return false;
    const auto mission=originalCampaignMission(package,0);const auto next=originalCampaignMission(package,1);
    if(!mission||!next||mission->faction!=13||next->faction!=0)return false;
    const auto stream=originalCampaignColdEmpireStream(*mission);if(!stream)return false;
    auto original=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    original->statistics.emplace();original->statistics->currentFaction=int(mission->faction);
    if(!originalBuildingSavedEmpireStates(*stream,0,original.get())||!original->trade)return false;
    for(const auto& p:original->trade->partners)for(const auto& r:p.relations){
        if(!r.pendingRequests)return false;
        for(unsigned n=0;n<3;++n){const auto type=detail::u32(r.pendingRequests->data()+28*n);if(type>=1&&type<=4)return false;}}
    for(size_t p=0;p<22;++p)for(size_t r=0;r<22;++r){const auto& value=dest.partners[p].relations[r].pendingRequests;
        if(value&&value!=original->trade->partners[p].relations[r].pendingRequests)return false;}
    for(size_t p=0;p<22;++p)for(size_t r=0;r<22;++r)
        if(!dest.partners[p].relations[r].pendingRequests)
            dest.partners[p].relations[r].pendingRequests=original->trade->partners[p].relations[r].pendingRequests;
    if(!account.diplomaticFeeRaised)account.diplomaticFeeRaised=0;
    return true;
}
}
