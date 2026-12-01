#pragma once
#include "original_pak.hpp"
#include "original_terrain.hpp"
#include "original_goal_walk.hpp"
#include "asset_bytes.hpp"
#include <array>

namespace game_lab {
struct OriginalCampaignFinanceStart {int32_t treasury=0,year=0;};
struct OriginalCampaignEmpireStartup {std::array<uint32_t,2> seeds{};std::vector<uint8_t> scenario,events;size_t eventEnd=0;};
struct OriginalCampaignReligionFlags {std::array<uint8_t,4> worship{};std::array<uint8_t,12> deity{};};
// Scenario6 ends in the nested version1 record read by 52D1B5 -> 52C480.
inline std::optional<OriginalCampaignReligionFlags> originalCampaignReligionFlags(const std::vector<uint8_t>& scenario){
    if(scenario.size()!=1479||detail::u16(scenario.data())!=6||detail::u16(scenario.data()+1461)!=1)return std::nullopt;
    OriginalCampaignReligionFlags flags;std::copy_n(scenario.begin()+1463,4,flags.worship.begin());
    std::copy_n(scenario.begin()+1467,12,flags.deity.begin());
    if(std::any_of(flags.worship.begin(),flags.worship.end(),[](uint8_t v){return v>1;})||
       std::any_of(flags.deity.begin(),flags.deity.end(),[](uint8_t v){return v>1;}))return std::nullopt;
    return flags;
}
// 53D592..5D1 applies the difficulty table to Scenario6's starting funds,
// then copies the resulting treasury and signed start year into city state.
inline std::optional<OriginalCampaignFinanceStart> originalCampaignFinanceStart(
    const std::vector<uint8_t>& scenario,unsigned difficulty){
    constexpr std::array<uint32_t,5> percent{{150,100,100,100,80}};
    if(scenario.size()!=1479||detail::u16(scenario.data())!=6||difficulty>=percent.size())return std::nullopt;
    const uint32_t product=detail::u32(scenario.data()+18)*percent[difficulty];
    const int64_t signedProduct=product<=INT32_MAX?int64_t(product):int64_t(product)-4294967296LL;
    return OriginalCampaignFinanceStart{int32_t(signedProduct/100),detail::i16(scenario.data()+2)};
}
// 52F4D0 reads GoalsLoader3/Goals4 and the ten goal lists, then
// MissionLoader2/Scenario6 and the dump marker before the two RNG words.
inline std::optional<OriginalCampaignEmpireStartup> originalCampaignEmpireStartupData(const std::vector<uint8_t>& data){
    constexpr size_t goals=4+1760+88+88+1320,scenarioBytes=1479,eventBytes=2+150*263+4;
    if(data.size()<goals||detail::u16(data.data())!=3||detail::u16(data.data()+2)!=4)return std::nullopt;
    const auto walk=originalWalkGoalLists(data,goals);if(!walk)return std::nullopt;
    const size_t at=walk->end;if(at>data.size()||data.size()-at<2+scenarioBytes+16||
       detail::u16(data.data()+at)!=2||detail::u16(data.data()+at+2)!=6)return std::nullopt;
    const size_t marker=at+2+scenarioBytes;
    if(data.size()-marker<14+eventBytes||detail::u32(data.data()+marker)!=0x737||detail::u16(data.data()+marker+12)!=3||
       detail::u16(data.data()+marker+14)!=2)return std::nullopt;
    OriginalCampaignEmpireStartup result;result.seeds={detail::u32(data.data()+marker+4),detail::u32(data.data()+marker+8)};
    result.scenario.assign(data.begin()+at+2,data.begin()+at+2+scenarioBytes);
    result.eventEnd=marker+14+eventBytes;
    result.events.assign(data.begin()+marker+14,data.begin()+result.eventEnd);return result;
}
inline std::optional<std::array<uint32_t,2>> originalCampaignRandomSeeds(const std::vector<uint8_t>& data){
    const auto startup=originalCampaignEmpireStartupData(data);return startup?std::make_optional(startup->seeds):std::nullopt;
}
// 5356BC -> 4C1D00 -> 4C1C20 recomputes crop quality inside the
// centered city rectangle after loading the MAP. 4BFC71 supplies base 10.
inline bool originalCampaignInitializeCropQuality(OriginalTerrainState& state,unsigned side){
    constexpr size_t width=OriginalTerrainState::storageSide,cells=OriginalTerrainState::cells;
    if(!side||side>width||state.gEAC3F0.size()!=cells||state.fertility.size()!=cells)return false;
    const size_t origin=(width-side)/2;
    for(size_t y=0;y<side;++y)for(size_t x=0;x<side;++x){const size_t cell=(origin+y)*width+origin+x;
        state.gEAC3F0[cell]=uint8_t(10+55*unsigned(state.fertility[cell])/100);}
    return true;
}
// The v16 campaign stream starts with ten Scenario6/EventList2 pairs. These
// spans are source archive data; no saved endpoint participates in selection.
struct OriginalCampaignMission {
    std::vector<uint8_t> scenario,events,empirePayload,mapPayload;
    size_t mapPart=0;
    std::array<uint8_t,11> populationFlags{};
    uint8_t popupMode=0,faction=0;
};
struct OriginalCampaignIdentity {std::string relativePath;unsigned currentMission=0;};
// 42E864..878 restores the current mission from Scenario6 runtime+410;
// 42E880..8A8 copies runtime+461 to 10DE2EA, the 436570 package stem.
inline std::optional<OriginalCampaignIdentity> originalSavedCampaignIdentity(
    const std::vector<uint8_t>& data,size_t side){
    constexpr size_t startBack=28,nameWire=1112,nameBytes=260;
    if(side<startBack||side>data.size())return std::nullopt;const size_t start=side-startBack;
    if(data.size()-start<nameWire+nameBytes)return std::nullopt;
    const auto mission=originalSavedMissionIndex(data,side);if(!mission)return std::nullopt;
    const auto first=data.begin()+start+nameWire,last=first+nameBytes,end=std::find(first,last,0);
    if(end==first||end==last||std::find_if(first,end,[](uint8_t c){return c=='/'||c=='\\';})!=end)return std::nullopt;
    return OriginalCampaignIdentity{"Campaigns/"+std::string(first,end)+".pak",*mission};
}
inline std::optional<OriginalCampaignMission> originalCampaignMission(
    const std::vector<uint8_t>& bytes,unsigned mission){
    constexpr size_t footerBytes=68,scenarioBytes=1479,eventBytes=2+150*263+4;
    constexpr size_t scenarioStart=4688,maxPackage=128u*1024u*1024u;
    if(mission>=10||bytes.size()<footerBytes+4||bytes.size()>maxPackage)return std::nullopt;
    if(decodeOriginalPak(bytes).status!=OriginalPakStatus::Loaded)return std::nullopt;
    const size_t footer=bytes.size()-footerBytes;const auto* table=bytes.data()+footer;
    if(detail::u32(bytes.data())!=0xfedcbaaa||detail::u32(table)!=0xaaabcdef||detail::u32(table+4)!=60||
       detail::u32(table+56)!=0xaaabcdef||detail::u32(table+60)!=4||detail::u32(table+64)!=0xaaaabbcc)return std::nullopt;
    const uint32_t last=detail::u32(table+52);if(last>=11||mission+1>last)return std::nullopt;
    std::vector<size_t> bounds{4};
    for(unsigned i=0;i<=last;++i){const size_t v=detail::u32(table+8+4*i);
        if(v<bounds.back()||v>footer)return std::nullopt;if(v!=bounds.back())bounds.push_back(v);}
    if(bounds.back()!=footer)bounds.push_back(footer);
    if(bounds.size()<3)return std::nullopt;
    const auto decode=[&](size_t start,size_t end){std::vector<uint8_t> framed(bytes.begin(),bytes.begin()+4);
        framed.insert(framed.end(),bytes.begin()+start,bytes.begin()+end);return decodeOriginalMapContainer(framed);};
    const auto settings=decode(bounds[0],bounds[1]);if(!settings.complete||settings.payload.size()<scenarioStart||detail::u16(settings.payload.data())!=16)return std::nullopt;
    size_t cursor=scenarioStart;OriginalCampaignMission result;
    // HYPOTHESIS(campaign-empire-span): 43ACE4 loads the empire/mission
    // stream before the city MAP; the traced v16 campaign uses this span.
    const auto empire=decode(bounds[1],bounds[2]);if(!empire.complete)return std::nullopt;
    result.empirePayload=empire.payload;
    for(unsigned n=0;n<10;++n){
        if(cursor>settings.payload.size()||scenarioBytes+eventBytes>settings.payload.size()-cursor||
           detail::u16(settings.payload.data()+cursor)!=6||detail::u16(settings.payload.data()+cursor+scenarioBytes)!=2)return std::nullopt;
        const size_t events=cursor+scenarioBytes;
        for(unsigned k=0;k<150;++k)if(detail::u16(settings.payload.data()+events+2+k*263)!=9)return std::nullopt;
        if(detail::u32(settings.payload.data()+events+eventBytes-4)>150)return std::nullopt;
        if(n==mission){result.scenario.assign(settings.payload.begin()+cursor,settings.payload.begin()+events);
            result.events.assign(settings.payload.begin()+events,settings.payload.begin()+events+eventBytes);}
        cursor+=scenarioBytes+eventBytes;
    }
    // 4332F6..4334C8 reads the fixed v16 campaign settings tail.
    constexpr size_t flags=24592,popup=24702,factions=27354,tailBytes=27374;
    if(cursor>settings.payload.size()||tailBytes>settings.payload.size()-cursor)return std::nullopt;
    std::copy_n(settings.payload.begin()+cursor+flags+mission*11,11,result.populationFlags.begin());
    result.popupMode=settings.payload[cursor+popup+mission];result.faction=settings.payload[cursor+factions+mission];
    // HYPOTHESIS(campaign-footer-selector): the live +676B4 table is
    // refreshed from active footer slots 1..10. The fixed-clock mission-1
    // trace observes every table entry and its seek matching those slots;
    // verify other campaign versions and mission indices.
    const size_t selected=detail::u32(table+8+4*(mission+1));
    const auto found=std::find(bounds.begin(),bounds.end(),selected);
    if(found==bounds.end()||found+1==bounds.end())return std::nullopt;
    result.mapPart=size_t(found-bounds.begin());const auto map=decode(*found,*(found+1));
    if(!map.complete||parseOriginalMapPayload(map.payload).status!=OriginalMapStatus::LoadedTerrain)return std::nullopt;
    result.mapPayload=map.payload;return result;
}
}
