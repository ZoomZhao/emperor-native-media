#pragma once
#include "original_pak.hpp"
#include "original_terrain.hpp"
#include "original_goal_walk.hpp"
#include "asset_bytes.hpp"
#include "../file_io/include/city19_empire2_layout.hpp"
#include "../file_io/include/city19_empire_grid15_layout.hpp"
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
// EventList2 stores 150 fixed records and a live count. The DATA1024
// 4AA7DA reader for version 8 omits the final two version-9 dwords.
inline std::optional<size_t> originalCampaignEventListBytes(const std::vector<uint8_t>& data,size_t at){
    if(at>data.size()||data.size()-at<4||detail::u16(data.data()+at)!=2)return std::nullopt;
    const auto version=detail::u16(data.data()+at+2);
    if(version!=8&&version!=9)return std::nullopt;
    const size_t stride=version==8?255:263,bytes=6+150*stride;
    if(bytes>data.size()-at||detail::u32(data.data()+at+bytes-4)>150)return std::nullopt;
    for(size_t n=0;n<150;++n)if(detail::u16(data.data()+at+2+n*stride)!=version)return std::nullopt;
    return bytes;
}
inline std::vector<uint8_t> originalCampaignEventList(
    const std::vector<uint8_t>& data,size_t at,size_t bytes){
    if(bytes==6+150*263)return {data.begin()+at,data.begin()+at+bytes};
    std::vector<uint8_t> events{2,0};
    events.reserve(6+150*263);
    for(size_t n=0;n<150;++n){
        const auto start=data.begin()+at+2+n*255;
        events.insert(events.end(),start,start+255);
        events[2+n*263]=9;
        events.insert(events.end(),8,0);
    }
    events.insert(events.end(),data.begin()+at+bytes-4,data.begin()+at+bytes);
    return events;
}
// 52F4D0 reads GoalsLoader3/Goals4 and the ten goal lists, then
// MissionLoader2/Scenario6 and the dump marker before the two RNG words.
inline std::optional<OriginalCampaignEmpireStartup> originalCampaignEmpireStartupData(const std::vector<uint8_t>& data){
    constexpr size_t goals=4+1760+88+88+1320,scenarioBytes=1479;
    if(data.size()<goals||detail::u16(data.data())!=3||detail::u16(data.data()+2)!=4)return std::nullopt;
    const auto walk=originalWalkGoalLists(data,goals);if(!walk)return std::nullopt;
    const size_t at=walk->end;if(at>data.size()||data.size()-at<2+scenarioBytes+16||
       detail::u16(data.data()+at)!=2||detail::u16(data.data()+at+2)!=6)return std::nullopt;
    const size_t marker=at+2+scenarioBytes;
    if(detail::u32(data.data()+marker)!=0x737||detail::u16(data.data()+marker+12)!=3)return std::nullopt;
    const auto eventBytes=originalCampaignEventListBytes(data,marker+14);
    if(!eventBytes)return std::nullopt;
    OriginalCampaignEmpireStartup result;result.seeds={detail::u32(data.data()+marker+4),detail::u32(data.data()+marker+8)};
    result.scenario.assign(data.begin()+at+2,data.begin()+at+2+scenarioBytes);
    result.eventEnd=marker+14+*eventBytes;
    result.events=originalCampaignEventList(data,marker+14,*eventBytes);return result;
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
struct OriginalCampaignEmpireGridSpan {
    size_t places=0,grids=0,end=0,gridBytes=0;
    unsigned version=0;
    std::array<unsigned,22> visibleCities{};
};
inline std::optional<OriginalCampaignEmpireGridSpan> originalCampaignEmpireGrid(
    const std::vector<uint8_t>& data,size_t start,size_t end){
    using namespace emperor::file_io::research;
    if(start>end||end>data.size()||end-start<37||detail::u16(data.data()+start+11)!=1||
       detail::u16(data.data()+start+29)!=1||detail::u16(data.data()+start+31)!=3)return std::nullopt;
    OriginalCampaignEmpireGridSpan span;span.places=start+31;span.end=end;
    const auto count=detail::u32(data.data()+start+33);
    size_t at=start+37;
    if(count>8192)return std::nullopt;
    for(size_t n=0;n<count;++n){
        if(end-at<2||detail::u16(data.data()+at)!=2)return std::nullopt;
        at+=2;
        unsigned type=0,visible=0,faction=0;
        for(const auto& field:empire2_fields){
            if(field.bytes>end-at)return std::nullopt;
            if(field.receiver_offset==4)type=data[at];
            if(field.receiver_offset==5)visible=data[at];
            if(field.receiver_offset==28)faction=data[at];
            at+=field.bytes;
        }
        if(type==1&&visible&&faction<22)++span.visibleCities[faction];
    }
    if(end-at<2)return std::nullopt;
    span.grids=at;span.version=detail::u16(data.data()+at);
    if(span.version!=14&&span.version!=15)return std::nullopt;
    const auto width=[](const auto& layout){size_t bytes=0;for(const auto& f:layout)bytes+=f.bytes;return bytes;};
    // Grid14 (43EB2C) skips +3AF3 and the 128 bytes at +3AF4.
    span.gridBytes=2+width(empire_grid15_pre)+22*(2+width(empire_grid_child5_fields))+
        width(empire_grid15_post)-(span.version==14?129:0);
    if(end-at!=22*span.gridBytes+4)return std::nullopt;
    for(unsigned n=0;n<22;++n)if(detail::u16(data.data()+at+n*span.gridBytes)!=span.version)return std::nullopt;
    return span;
}

// The campaign stream starts with ten Scenario6/EventList2 pairs. These
// spans are source archive data; no saved endpoint participates in selection.
struct OriginalCampaignMission {
    std::vector<uint8_t> scenario,events,empirePayload,mapPayload;
    std::string externalMap;
    std::optional<unsigned> savedCitySource;
    size_t mapPart=0;
    std::array<uint8_t,11> populationFlags{};
    uint32_t cashGiftDivisor=0,reserveBase=0;
    uint8_t popupMode=0,faction=0;
};
// 500440 -> 43AAC0 -> 534660 loads Cities/<Grid+3B74>.map for the
// selected player faction of a multiplayer package. An embedded city
// takes precedence when the package supplies one for this mission.
inline bool originalCampaignExternalCity(const ResourceRoot& root,OriginalCampaignMission& mission){
    constexpr size_t tail=232*0x144+0x90+4+0x2260+4;
    const auto& data=mission.empirePayload;
    const auto archive=originalCampaignEmpireStartupData(data);
    if(!archive||data.size()<tail)return false;
    const auto end=data.size()-tail;
    const auto span=originalCampaignEmpireGrid(data,archive->eventEnd,end);
    if(!span||detail::u32(data.data()+end)!=0x818)return false;
    const auto mapName=[&](unsigned n)->std::string{
        if(n>=22||!span->visibleCities[n])return {};
        const auto* row=data.data()+span->grids+n*span->gridBytes;
        if(!row[2]||row[4]!=0)return {};
        const auto* first=row+span->gridBytes-136;
        const auto* nul=std::find(first,first+128,0);
        if(nul==first||nul==first+128||std::any_of(first,nul,[](uint8_t c){
            return c<32||c=='/'||c=='\\'||c==':';}))return {};
        return "Cities/"+std::string(first,nul)+".map";
    };
    unsigned faction=mission.faction;
    auto path=mapName(faction);
    // HYPOTHESIS(campaign-local-player-faction): with no usable authored
    // faction, stand in for the lobby selection with the first live player
    // and send its map through the ordinary local entry services.
    if(path.empty())for(unsigned n=0;n<22;++n){
        path=mapName(n);
        if(!path.empty()){faction=n;break;}
    }
    std::vector<uint8_t> bytes;
    if(path.empty()||!detail::readFile(root.resolve(path),4u*1024u*1024u,bytes))return false;
    auto map=decodeOriginalMapContainer(bytes);
    if(!map.complete||parseOriginalMapPayload(map.payload).status!=OriginalMapStatus::LoadedTerrain)return false;
    mission.faction=uint8_t(faction);mission.externalMap=std::move(path);
    mission.mapPayload=std::move(map.payload);return true;
}
struct OriginalCampaignIdentity {std::string relativePath;unsigned currentMission=0;};
// HYPOTHESIS(xia-tutorial-live-city): manual pp. 6-7 continue Banpo for
// tutorials 2-4. These Mode 2 slots have a MAP *as well*, unlike the six
// checkpoint selectors. Slot 4 reuses that MAP but starts a different city.
// Restrict the exception to evidenced edges. A legacy save may have a later
// fresh origin (1 or 2), which remains the immutable scene baseline.
inline bool originalXiaCarryRange(const OriginalCampaignIdentity& active,unsigned origin){
    return active.relativePath=="Campaigns/1 Xia Dynasty - Tutorials.pak"&&
        origin<active.currentMission&&active.currentMission<=3;
}
inline bool originalXiaCarryMission(const OriginalCampaignMission& mission){
    return !mission.savedCitySource&&!mission.mapPayload.empty()&&mission.externalMap.empty()&&
        mission.faction==0&&mission.scenario.size()==1479&&detail::u32(mission.scenario.data()+1107)==2;
}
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
inline std::optional<OriginalCampaignMission> originalCampaignMissionData(
    const std::vector<uint8_t>& bytes,unsigned mission,std::string* error=nullptr,const ResourceRoot* root=nullptr){
    if(error)*error="campaign_mission_archive";
    constexpr size_t footerBytes=68,scenarioBytes=1479,maxPackage=128u*1024u*1024u;
    if(mission>=10){if(error)*error="campaign_mission_out_of_range";return std::nullopt;}
    if(bytes.size()<footerBytes+4||bytes.size()>maxPackage)return std::nullopt;
    if(decodeOriginalPak(bytes).status!=OriginalPakStatus::Loaded)return std::nullopt;
    const size_t footer=bytes.size()-footerBytes;const auto* table=bytes.data()+footer;
    if(detail::u32(bytes.data())!=0xfedcbaaa||detail::u32(table)!=0xaaabcdef||detail::u32(table+4)!=60||
       detail::u32(table+56)!=0xaaabcdef||detail::u32(table+60)!=4||detail::u32(table+64)!=0xaaaabbcc)return std::nullopt;
    const uint32_t last=detail::u32(table+52);if(last>=11)return std::nullopt;
    if(mission+1>last){if(error)*error="campaign_mission_out_of_range";return std::nullopt;}
    std::vector<size_t> bounds{4};
    for(unsigned i=0;i<=last;++i){const size_t v=detail::u32(table+8+4*i);
        if(v<bounds.back()||v>footer)return std::nullopt;if(v!=bounds.back())bounds.push_back(v);}
    if(bounds.back()!=footer)bounds.push_back(footer);
    if(bounds.size()<3)return std::nullopt;
    const auto decode=[&](size_t start,size_t end){std::vector<uint8_t> framed(bytes.begin(),bytes.begin()+4);
        framed.insert(framed.end(),bytes.begin()+start,bytes.begin()+end);return decodeOriginalMapContainer(framed);};
    const auto settings=decode(bounds[0],bounds[1]);if(!settings.complete||settings.payload.size()<2)return std::nullopt;
    const auto version=detail::u16(settings.payload.data());
    if(version<14||version>16){if(error)*error="campaign_settings_version";return std::nullopt;}
    // 43398C (14), 433652 (15), 4332C7 (16) enter the scenario loop.
    constexpr std::array<size_t,3> starts{4683,4684,4688};
    size_t cursor=starts[version-14];OriginalCampaignMission result;
    // HYPOTHESIS(campaign-empire-span): 43ACE4 loads the empire/mission
    // stream before the city MAP; the traced v16 campaign uses this span.
    const auto empire=decode(bounds[1],bounds[2]);if(!empire.complete)return std::nullopt;
    result.empirePayload=empire.payload;
    for(unsigned n=0;n<10;++n){
        if(cursor>settings.payload.size()||scenarioBytes>settings.payload.size()-cursor||
           detail::u16(settings.payload.data()+cursor)!=6)return std::nullopt;
        const size_t events=cursor+scenarioBytes;
        const auto eventBytes=originalCampaignEventListBytes(settings.payload,events);
        if(!eventBytes)return std::nullopt;
        if(n==mission){result.scenario.assign(settings.payload.begin()+cursor,settings.payload.begin()+events);
            result.events=originalCampaignEventList(settings.payload,events,*eventBytes);}
        cursor=events+*eventBytes;
    }
    // The v14/v15 tail reads +7DC2C before the population flags (433B1A,
    // 4337E0). v16 already read that dword in the settings header.
    constexpr size_t flags=24592,popup=24702,mapFlags=27344,factions=27354,tailBytes=27374;
    const size_t tail=cursor+(version==16?0:4);
    if(tail>settings.payload.size()||tailBytes>settings.payload.size()-tail)return std::nullopt;
    // 4333A6/4333B6 (v16) read the arrays used by 43B1F0/43B200.
    result.reserveBase=detail::u32(settings.payload.data()+cursor+44+4*mission);
    result.cashGiftDivisor=detail::u32(settings.payload.data()+cursor+84+4*mission);
    std::copy_n(settings.payload.begin()+tail+flags+mission*11,11,result.populationFlags.begin());
    result.popupMode=settings.payload[tail+popup+mission];result.faction=settings.payload[tail+factions+mission];
    // HYPOTHESIS(campaign-footer-selector): the live +676B4 table is
    // refreshed from active footer slots 1..10. The fixed-clock mission-1
    // trace observes every table entry and its seek matching those slots;
    // verify other campaign versions and mission indices.
    const size_t selected=detail::u32(table+8+4*(mission+1));
    // 42E746 enters the saved-city loader when Scenario6 +45C is nonzero.
    // 43A1AE leaves the MAP offset at the footer. 43B549 reads +7DC00,
    // twenty decoded settings bytes after the per-slot MAP flag at +7DBEC.
    // HYPOTHESIS(saved-city-direct-link): the six local mode-2 slots point
    // directly to an earlier authored MAP. Keep other 43B500 chain and
    // empty-name branches outside the explicit checkpoint contract.
    constexpr size_t savedCityMode=1107; // Scenario6 runtime +45C
    if(selected==footer&&detail::u32(settings.payload.data()+6)==0&&
       !settings.payload[tail+mapFlags+mission]&&detail::u32(result.scenario.data()+savedCityMode)==2){
        const unsigned source=settings.payload[tail+mapFlags+20+mission];
        if(source>=mission||!settings.payload[tail+mapFlags+source]||
           detail::u32(table+8+4*(source+1))>=footer){
            if(error)*error="campaign_saved_city_source_slot";
            return std::nullopt;
        }
        result.savedCitySource=source;
        if(error)error->clear();
        return result;
    }
    const auto found=std::find(bounds.begin(),bounds.end(),selected);
    if(found==bounds.end()||found+1==bounds.end()){
        if(error)*error="campaign_embedded_map_missing";
        if(!root||detail::u32(settings.payload.data()+6)!=1)return std::nullopt; // 4331E0: settings +258
        if(error)*error="campaign_external_city_missing";
        if(!originalCampaignExternalCity(*root,result))return std::nullopt;
        result.mapPart=bounds.size()-1;
        if(error)error->clear();return result;
    }
    result.mapPart=size_t(found-bounds.begin());const auto map=decode(*found,*(found+1));
    if(!map.complete||parseOriginalMapPayload(map.payload).status!=OriginalMapStatus::LoadedTerrain)return std::nullopt;
    result.mapPayload=map.payload;if(error)error->clear();return result;
}
inline std::optional<OriginalCampaignMission> originalCampaignMission(
    const std::vector<uint8_t>& bytes,unsigned mission,std::string* error=nullptr,const ResourceRoot* root=nullptr){
    auto result=originalCampaignMissionData(bytes,mission,error,root);
    if(result&&result->savedCitySource){
        if(error)*error="campaign_saved_city_required";
        return std::nullopt;
    }
    return result;
}
inline std::optional<unsigned> originalCampaignSavedCitySourceMission(
    const std::vector<uint8_t>& bytes,unsigned targetMission){
    const auto mission=originalCampaignMissionData(bytes,targetMission);
    return mission?mission->savedCitySource:std::nullopt;
}
}
