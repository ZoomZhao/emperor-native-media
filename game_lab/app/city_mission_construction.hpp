// SPDX-License-Identifier: MIT
#pragma once
#include "../original_building_update.hpp"
#include <string_view>

namespace game_lab {

enum class AppMissionConstructionRefusal : uint8_t { None, Mission, LocalResource, Supply };

inline const char* cityMissionConstructionRefusalText(AppMissionConstructionRefusal reason) {
    switch(reason){
    case AppMissionConstructionRefusal::Mission:return "本关不可建造";
    case AppMissionConstructionRefusal::LocalResource:return "本关没有所需的本地资源";
    case AppMissionConstructionRefusal::Supply:return "本关没有所需的本地资源或进口来源";
    case AppMissionConstructionRefusal::None:return nullptr;
    }
    return nullptr;
}

// Campaign Creator User's Guide, pp. 23–24: producer availability derives
// from current-city resource permissions, not terrain, the package name,
// old buildings or today's stock. The live production array is populated
// from the selected Scenario6 resource list whenever a campaign city binds.
inline AppMissionConstructionRefusal cityMissionConstructionRefusal(
    std::string_view campaign,unsigned mission,const OriginalBuildingUpdateContext& c,unsigned type) {
    using Refusal=AppMissionConstructionRefusal;
    // HYPOTHESIS(xia-1-large-market): a stock Banpo playthrough reports this
    // specific restriction in Xia 1. No general Buildings Allowed bit layout
    // is assumed; remove this case once independently decoded.
    if(type==60&&mission==0&&campaign=="Campaigns/1 Xia Dynasty - Tutorials.pak")return Refusal::Mission;
    if(!c.empireProduction)return Refusal::None;
    const auto local=[&](unsigned resource){return c.empireProduction->at(resource);};
    const auto localOnly=[&](unsigned resource){return local(resource)?Refusal::None:Refusal::LocalResource;};
    // HYPOTHESIS(mission-import-source): an authored, available potential
    // seller supplies the prerequisite, without requiring a warehouse or an
    // already-built trading station. Never mistake the partner's buys for
    // goods the player can buy. A missing trade context is not a refusal.
    const auto hasSupply=[&](unsigned resource){
        if(local(resource)||!c.trade||!c.statistics||
           c.statistics->currentFaction<0||c.statistics->currentFaction>=22)return true;
        const auto own=size_t(c.statistics->currentFaction);
        for(size_t n=0;n<c.trade->partners.size();++n){
            const auto& p=c.trade->partners[n];
            if(n==own||!p.alive||!p.enabled||(p.blocked&4)||p.kind==6||
               (p.kind==0&&p.faction==own)||p.access.placeVisible==0)continue;
            if(std::find(p.sells.begin(),p.sells.end(),resource)!=p.sells.end())return true;
        }
        return false;
    };
    const auto supply=[&](unsigned r){return hasSupply(r)?Refusal::None:Refusal::Supply;};
    switch(type){
    case 31:return localOnly(2); // fish
    case 33:return localOnly(4); // game meat (Xia 1 stock Scenario6)
    case 35:return localOnly(18); // clay
    case 36:return localOnly(20); // stone
    case 37:return localOnly(8); // salt; terrain still checked at placement
    case 38:return localOnly(10); // timber
    case 39:return localOnly(11); // bronze
    case 40:return localOnly(15); // iron
    case 41:return localOnly(16); // steel; site/ore still checked at placement
    case 193:
        // Same crop families used by the farmhouse availability pass.
        return local(1)||local(3)||local(5)||local(6)||local(7)?Refusal::None:Refusal::LocalResource;
    case 192:case 194:return localOnly(19);
    case 195:return localOnly(7);
    case 196:return localOnly(5);
    case 197:return localOnly(6);
    case 198:return localOnly(3);
    case 199:return localOnly(1);
    case 26:case 27:case 28:case 237:case 238:case 239:
        return localOnly(originalOrchardResource(type));
    case 42:return hasSupply(11)?supply(18):Refusal::Supply; // bronze and clay
    case 43:return supply(18);
    case 44:return supply(14);
    case 45:return supply(19);
    case 46:return supply(17);
    case 47:return supply(12);
    case 49:return supply(27);
    case 67:return supply(19); // HYPOTHESIS(xia-hemp-shop): newly offered with hemp in Xia 2.
    case 226:return hasSupply(11)||hasSupply(15)||hasSupply(16)?Refusal::None:Refusal::Supply;
    default:return Refusal::None; // decoded building/department flags not yet known
    }
}
}
