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

// 494D20 -> 483410 -> 483450. For these short routes even the largest
// DATA1024 multiplier (9.0) yields less than three after division by 900;
// 494E04 therefore selects three regardless of the unavailable mode index.
// HYPOTHESIS(campaign-diplomacy-route-carry): normal campaign transitions keep
// the authored route geometry; strict callers withhold this projection.
inline std::optional<std::array<uint8_t,22>> originalCampaignShortDiplomacyRoutes(const OriginalCampaignMission& mission){
    constexpr size_t routeBytes=0x144,routeCount=232,routeTail=routeCount*routeBytes+0x90+4;
    const auto& data=mission.empirePayload;if(mission.faction>=22||data.size()<routeTail+0x2260+4)return std::nullopt;
    const size_t marker=data.size()-routeTail-0x2260-4;if(detail::u32(data.data()+marker)!=0x818)return std::nullopt;
    const auto* routes=data.data()+marker+4+0x2260;std::array<uint8_t,22> result{};std::array<bool,22> found{};
    for(size_t n=1;n<routeCount;++n){const auto* r=routes+n*routeBytes;if(r[0x141]<=1||!r[0x142])continue;
        const int a=detail::i16(r+0x13c),b=detail::i16(r+0x13e);
        const int target=a==mission.faction?b:b==mission.faction?a:-1;
        if(target<0||target>=22||found[size_t(target)])continue;found[size_t(target)]=true;
        const int32_t length=originalBuildingI32(detail::u32(r+0x134));
        if(length>=0&&int64_t(r[0])*length*9<2700)result[size_t(target)]=3;
    }
    return result;
}

// HYPOTHESIS(campaign-trade-carry): ordinary local missions retain the outgoing
// live Grid15 records and use the unchanged authored places and route geometry.
// A changed place/route topology or an active diplomacy callback needs its own binding.
inline std::optional<OriginalCampaignTrade> originalCampaignTradeStart(
    const OriginalCampaignMission& mission, const OriginalBuildingUpdateContext::Trade& outgoing,
    unsigned difficulty) {
    using namespace emperor::file_io::research;
    constexpr size_t routeBytes=0x144, routeCount=232;
    constexpr size_t routeTail=routeCount*routeBytes+0x90+4;
    const auto& data=mission.empirePayload;
    const auto archive=originalCampaignEmpireStartupData(data);
    if(!archive||difficulty>=5||mission.faction>=22||mission.scenario.size()!=1479||
       detail::u16(mission.scenario.data())!=6||mission.mapPayload.size()<56+1479||detail::u16(mission.mapPayload.data()+56)!=6||
       data.size()<routeTail+0x2260+4)return std::nullopt;

    // 493FB6..494013 reads the 11-byte manager trailer and its v1 rectangle.
    // 52F2D6 then opens EmpireLoader1 and the embedded Empire3 places.
    size_t at=archive->eventEnd;
    if(data.size()-at<37||detail::u16(data.data()+at+11)!=1||
       detail::u16(data.data()+at+29)!=1||detail::u16(data.data()+at+31)!=3)return std::nullopt;
    const auto placeCount=detail::u32(data.data()+at+33);at+=37;
    if(placeCount>8192)return std::nullopt;
    std::array<bool,22> active{};
    for(size_t n=0;n<placeCount;++n){
        if(data.size()-at<2||detail::u16(data.data()+at)!=2)return std::nullopt;
        at+=2;
        unsigned type=0,visible=0,faction=0;
        for(const auto& field:empire2_fields){
            if(field.bytes>data.size()-at)return std::nullopt;
            if(field.receiver_offset==4)type=data[at];
            if(field.receiver_offset==5)visible=data[at];
            if(field.receiver_offset==28)faction=data[at];
            at+=field.bytes;
        }
        if(type==1&&visible&&faction<22)active[faction]=true; // 48185C and 481C80
    }
    // Verify the precise grid boundary against the end of the v1 non-brief
    // archive (52F3E2..52F490). The maps can have different numbers of places.
    const auto width=[](const auto& layout){size_t bytes=0;for(const auto& f:layout)bytes+=f.bytes;return bytes;};
    const size_t gridBytes=2+width(empire_grid15_pre)+22*(2+width(empire_grid_child5_fields))+width(empire_grid15_post);
    const size_t marker=data.size()-routeTail-0x2260-4;
    if(at>marker||marker-at!=22*gridBytes+4||detail::u32(data.data()+marker)!=0x818)return std::nullopt;
    for(unsigned n=0;n<22;++n)if(detail::u16(data.data()+at+n*gridBytes)!=15)return std::nullopt;
    std::array<bool,22> routeFound{},sea{};
    const unsigned current=mission.faction;
    if(!active[current])return std::nullopt;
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
    // 42EF68..42EF8C copies the first 29 selected-mission resources and quotas.
    for(size_t i=0;i<29;++i){
        const unsigned resource=mission.scenario[1375+i];
        if(resource>=result.production.size())return std::nullopt;
        result.production[resource]=true;
        trade.partners[current].access.production[i]=uint8_t(resource);
        trade.partners[current].quota[i]=mission.scenario[1413+i];
    }
    const int elapsed=originalBuildingI32(detail::u32(mission.mapPayload.data()+56+1449));
    if(elapsed<0)return std::nullopt;
    constexpr std::array<long double,5> factors{3,4,4.5L,5,6};
    const long double factor=std::sqrt(std::min(30.L,elapsed/12.L+0.5L))*factors[difficulty];
    trade.counters.fill(0);
    for(unsigned n=0;n<22;++n){
        auto& p=trade.partners[n];p.access.placeVisible=uint8_t(active[n]);
        if(n==current)p.kind=0;
        else if(!p.kind)p.kind=2; // 43ABA8..43ABD9
        p.relationship=p.relations[current].previousState;
        auto& direct=p.relations[current];
        const bool allied=(direct.state==2||trade.partners[current].relations[n].state==2)&&direct.war!=2;
        if(allied)return std::nullopt; // 481DF4 alliance callback remains unbound
        if(n!=current&&direct.state==0){
            // 481E1D -> 440C10(state 1, silent), then state 0 with
            // updates: 441250 clears the previous state and 444320 clears
            // the annual flag on both sides. 481DBF excludes network mode,
            // so 444320's network-only notices cannot run here.
            auto& reverse=trade.partners[current].relations[n];
            direct.state=reverse.state=0;direct.previousState=reverse.previousState=0;
            direct.annualFlag=reverse.annualFlag=0;
        }
        p.blocked&=uint8_t(~1u); // 42EF3F..42EF51, ordinary non-allied branch
        if(active[n]){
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
