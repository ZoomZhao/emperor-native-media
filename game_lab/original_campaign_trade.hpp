#pragma once
#include "original_campaign.hpp"
#include "original_building_update.hpp"
#include <cmath>

namespace game_lab {

struct OriginalCampaignTrade {
    OriginalBuildingUpdateContext::Trade trade;
    std::array<uint8_t,22> states{};
    std::array<bool,36> production{};
};
// Both mission entry paths install the selected Scenario6's 29 production
// and quota bytes (42E9C9..42E9EA and 42EF68..42EF8C).
inline bool originalCampaignApplyProduction(const OriginalCampaignMission& mission,
    OriginalBuildingUpdateContext::Trade::Partner& city,std::array<bool,36>& production){
    for(size_t n=0;n<city.access.production.size();++n){
        const unsigned resource=mission.scenario[1375+n];
        if(resource>=production.size())return false;
        production[resource]=true;
        city.access.production[n]=uint8_t(resource);
        city.quota[n]=mission.scenario[1413+n];
    }
    return true;
}
// 481DB0 replays the local relation for each Grid15 in index order.
// 440C10 writes both state words. Its notified 1 -> 2 path also updates
// the direction of the vassal relation and relations with third parties.
inline void originalCampaignReplayRelations(OriginalBuildingUpdateContext::Trade& trade,unsigned current){
    auto& partners=trade.partners;
    auto& own=partners[current];
    for(unsigned n=0;n<partners.size();++n){
        if(n==current)continue;
        auto& partner=partners[n];
        auto& direct=partner.relations[current];
        auto& reverse=own.relations[n];
        const bool vassal=(direct.state==2||reverse.state==2)&&direct.war!=2;
        if(!vassal&&direct.state!=0)continue;
        direct.annualFlag=reverse.annualFlag=0;
        direct.state=reverse.state=vassal?2:0;
        direct.previousState=reverse.previousState=vassal?1:0;
        if(!vassal)continue;
        direct.war=1;reverse.war=2; // 440F26..440F3F
        for(unsigned third=0;third<partners.size();++third){
            auto& other=partners[third];
            if(third==current||third==n||!other.alive||(!other.enabled&&((other.blocked&4)||other.kind==6)))continue;
            auto& toPartner=other.relations[n];
            auto& fromPartner=partner.relations[third];
            if(toPartner.state==2||fromPartner.state==2){
                if(toPartner.war==2)toPartner.state=fromPartner.state=1;
                toPartner.war=fromPartner.war=0;
            }
            auto& toOwn=other.relations[current];
            auto& fromOwn=own.relations[third];
            if(toOwn.state!=0&&toOwn.state!=2&&fromOwn.state!=2){
                toPartner.state=fromPartner.state=1;
            }else{
                toPartner.state=fromPartner.state=0;
                toPartner.previousState=fromPartner.previousState=0;
                toPartner.annualFlag=fromPartner.annualFlag=0;
            }
        }
    }
}

// 494D20 -> 483410 -> 483450. The largest DATA1024 multiplier is 9.0.
// HYPOTHESIS(campaign-diplomacy-route-month-rounding): truncate the scaled
// route length to whole months before applying 494E04's minimum of three.
// Only admit routes whose upper bound still fits that minimum.
// HYPOTHESIS(campaign-diplomacy-route-carry): normal campaign transitions keep
// the authored route geometry; strict callers withhold this projection.
inline std::optional<std::array<uint8_t,22>> originalCampaignShortDiplomacyRoutes(
    const OriginalCampaignMission& mission,bool legacyProjection=false,const OriginalCampaignIdentity* active=nullptr){
    constexpr size_t routeBytes=0x144,routeCount=232,routeTail=routeCount*routeBytes+0x90+4;
    const auto& data=mission.empirePayload;if(mission.faction>=22||data.size()<routeTail+0x2260+4)return std::nullopt;
    const size_t marker=data.size()-routeTail-0x2260-4;if(detail::u32(data.data()+marker)!=0x818)return std::nullopt;
    const auto* routes=data.data()+marker+4+0x2260;std::array<uint8_t,22> result{};std::array<bool,22> found{};
    for(size_t n=1;n<routeCount;++n){const auto* r=routes+n*routeBytes;if(r[0x141]<=1||!r[0x142])continue;
        const int a=detail::i16(r+0x13c),b=detail::i16(r+0x13e);
        const int target=a==mission.faction?b:b==mission.faction?a:-1;
        if(target<0||target>=22||found[size_t(target)])continue;found[size_t(target)]=true;
        const int32_t length=originalBuildingI32(detail::u32(r+0x134));
        const int upperLimit=legacyProjection?2700:3600;
        if(length>=0&&int64_t(r[0])*length*9<upperLimit)result[size_t(target)]=3;
        // HYPOTHESIS(xia-iv-hemudu-observed-months): original Chinese
        // footage records the ceramic gift (June -> September) and agreement
        // request (August -> November) on this exact land route in 1934 BCE.
        // Apply the three-month window only to the matching authored mission
        // and route. Neither sub-month phase nor another long route is inferred.
        if(!legacyProjection&&active&&active->relativePath=="Campaigns/1 Xia Dynasty - Tutorials.pak"&&
           active->currentMission==3&&mission.faction==0&&a==13&&b==0&&target==13&&
           r[0]==5&&length==82&&r[0x140]==1)result[size_t(target)]=3;
    }
    return result;
}

// HYPOTHESIS(campaign-trade-carry): ordinary local missions retain the outgoing
// live Grid15 records and use the unchanged authored places and route geometry.
// A changed place/route topology or an active diplomacy callback needs its own binding.
inline std::optional<OriginalCampaignTrade> originalCampaignTradeStart(
    const OriginalCampaignMission& mission, const OriginalBuildingUpdateContext::Trade& outgoing,
    unsigned difficulty) {
    constexpr size_t routeBytes=0x144, routeCount=232;
    constexpr size_t routeTail=routeCount*routeBytes+0x90+4;
    const auto& data=mission.empirePayload;
    const auto archive=originalCampaignEmpireStartupData(data);
    if(!archive||difficulty>=5||mission.faction>=22||mission.scenario.size()!=1479||
       detail::u16(mission.scenario.data())!=6||mission.mapPayload.size()<56+1479||detail::u16(mission.mapPayload.data()+56)!=6||
       data.size()<routeTail+0x2260+4)return std::nullopt;

    const size_t marker=data.size()-routeTail-0x2260-4;
    const auto grids=originalCampaignEmpireGrid(data,archive->eventEnd,marker);
    if(!grids||detail::u32(data.data()+marker)!=0x818)return std::nullopt;
    const auto& visibleCities=grids->visibleCities;
    std::array<bool,22> routeFound{},sea{};
    const unsigned current=mission.faction;
    if(!visibleCities[current])return std::nullopt;
    const auto firstRoute=data.data()+marker+4+0x2260;
    for(size_t i=1;i<routeCount;++i){
        const auto* r=firstRoute+i*routeBytes;
        if(r[0x141]<=1||!r[0x142])continue;
        const int a=detail::i16(r+0x13c), b=detail::i16(r+0x13e);
        const int other=a==int(current)?b:b==int(current)?a:-1;
        if(other>=0&&other<22&&!routeFound[other]){
            routeFound[other]=true;sea[other]=r[0x140]==2;
        }
    }

    OriginalCampaignTrade result{outgoing};
    auto& trade=result.trade;
    if(!originalCampaignApplyProduction(mission,trade.partners[current],result.production))return std::nullopt;
    const int elapsed=originalBuildingI32(detail::u32(mission.mapPayload.data()+56+1449));
    if(elapsed<0)return std::nullopt;
    constexpr std::array<long double,5> factors{3,4,4.5L,5,6};
    const long double factor=std::sqrt(std::min(30.L,elapsed/12.L+0.5L))*factors[difficulty];
    trade.counters.fill(0);
    for(unsigned n=0;n<22;++n){
        auto& p=trade.partners[n];
        if(n==current)p.kind=0;
        else if(!p.kind)p.kind=2; // 43ABA8..43ABD9
    }
    originalCampaignReplayRelations(trade,current);
    for(unsigned n=0;n<22;++n){
        auto& p=trade.partners[n];p.access.placeVisible=uint8_t(visibleCities[n]!=0);
        p.access.visibleCityCount=visibleCities[n];
        p.relationship=p.relations[current].previousState;
        const auto& direct=p.relations[current];
        const bool vassal=(direct.state==2||trade.partners[current].relations[n].state==2)&&direct.war!=2;
        if(!vassal)p.blocked&=uint8_t(~1u); // 42EF3F..42EF51
        if(visibleCities[n]){
            if(p.faction!=n)return std::nullopt;
            p.sea=sea[n];p.suspended=0;p.traders.fill(0);
            // 481905 passes true to 5DBC60. The fresh city has no active god bonus.
            p.timer=originalBuildingSignedWord(uint16_t(trade.dispatchDelay?trade.dispatchDelay->at(1):4));
            // 481891..4818FB initializes the visible place's own grid.
            // The current city advertises its production in +116 only.
            p.access.sourceGrid=int(n);
            originalBuildingInitializePlaceAccess(p,int(current));
            for(unsigned r=1;r<29;++r){
                const bool buys=std::find(p.buys.begin(),p.buys.end(),r)!=p.buys.end();
                const bool sells=std::find(p.sells.begin(),p.sells.end(),r)!=p.sells.end();
                if(buys||sells)p.quotaUsed[r]=0;
            }
            if(n!=current){
                const long double strength=factor*p.reserves[4];
                if(strength>INT32_MAX||strength<INT32_MIN)return std::nullopt;
                p.reserves[0]=int32_t(strength);p.reserveAmount=p.reserveCountdown=p.state=0;
            }
        }
        result.states[n]=p.state;
    }
    return result;
}
}
