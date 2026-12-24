// SPDX-License-Identifier: MIT
#pragma once
#include "../original_building_update.hpp"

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

// The installed EmperorText.eng "Allowed Structures" group gives rows 1–56
// in this nonalphabetic order. Scenario6 at wire 885 stores each row number
// at its explicit index, or zero when deselected. All 74 active local PAK
// mission slots have this layout; the inactive placeholders do not.
using AppMissionStructureFlags=std::array<bool,57>;
inline std::optional<AppMissionStructureFlags> cityMissionStructureFlags(const uint8_t* scenario,size_t size) {
    if(!scenario||size!=1479||detail::u16(scenario)!=6)return std::nullopt;
    AppMissionStructureFlags flags{};
    constexpr size_t base=885;
    for(size_t n=0;n<flags.size();++n){
        const unsigned row=detail::u16(scenario+base+2*n);
        if(row&&row!=n)return std::nullopt;
        flags[n]=row!=0;
    }
    return flags;
}
inline std::optional<AppMissionStructureFlags> cityMissionStructureFlags(const std::vector<uint8_t>& scenario) {
    return cityMissionStructureFlags(scenario.data(),scenario.size());
}
inline unsigned cityMissionStructureRow(unsigned type) {
    constexpr std::array<uint16_t,57> primary{0,
        126,11,203,48,49,44,47,42,43,45,46,53,59,60,54,58,211,212,213,
        214,215,217,216,218,219,72,207,208,124,127,113,111,115,116,117,118,
        119,120,121,122,231,209,110,125,123,210,131,129,130,226,220,221,224,225,223,75};
    // HYPOTHESIS(irrigation-menu-permission): the pump and channel
    // share one group and Scenario6 has no separate channel permission.
    if(type==202)return 3;
    if(type==56)return 16;  // Trade Buildings: both trade station and quay.
    if(type==232)return 41; // Residential Walls: gates form where they cross roads.
    if(!type)return 0;
    const auto row=std::find(primary.begin(),primary.end(),type);
    return row==primary.end()?0:unsigned(row-primary.begin());
}

// Campaign Creator User's Guide, pp. 23–24: first validate the selected
// mission's structure permission, then applicable local resource/supply
// gates. The production array is replaced at city bind, not inferred from
// the map or from what one player happened to build.
inline AppMissionConstructionRefusal cityMissionConstructionRefusal(
    const OriginalBuildingUpdateContext& c,unsigned type,const AppMissionStructureFlags* flags=nullptr) {
    using Refusal=AppMissionConstructionRefusal;
    if(const auto row=cityMissionStructureRow(type);row&&flags&&!flags->at(row))return Refusal::Mission;
    if(originalMarketStallDescriptor(type)&&flags&&!flags->at(13)&&!flags->at(14))return Refusal::Mission;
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
    // HYPOTHESIS(mission-shop-supply): the six retail shops require the
    // product they sell. Food is prepared by the buyer, never imported as 28.
    if(originalMarketGoodsStall(type))return supply(originalMarketStallDescriptor(type)->resource);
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
        return originalBuildingHasFoodCrop(*c.empireProduction)?Refusal::None:Refusal::LocalResource;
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
    case 226:return hasSupply(11)||hasSupply(15)||hasSupply(16)?Refusal::None:Refusal::Supply;
    default:return Refusal::None; // tool is not one of the resource-gated producers
    }
}
}
