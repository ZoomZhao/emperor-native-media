#pragma once
#include "asset_bytes.hpp"
#include <optional>
#include <string>
#include <vector>

namespace game_lab {
// 42E864..878 and 534B35 set 10DE118 from Scenario6 runtime+410; 534FDA
// then calls 55F120([C5CEF0]-1), selecting that member as the live goal list.
inline std::optional<unsigned> originalSavedMissionIndex(const std::vector<uint8_t>& data,size_t side){
    constexpr size_t startBack=28,missionWire=1031;
    if(side<startBack||side>data.size()||data.size()-(side-startBack)<=missionWire||detail::u16(data.data()+side-startBack)!=6)return std::nullopt;
    const unsigned number=data[side-startBack+missionWire];if(number==0||number>10)return std::nullopt;
    return number-1;
}
struct OriginalGoalWalk {
    struct Item {unsigned member=0;std::string name;size_t payload=0;bool reference=false;};
    size_t end=0,cacheEntries=0;std::vector<Item> items;
};
inline std::optional<OriginalGoalWalk> originalWalkGoalLists(const std::vector<uint8_t>& data,size_t start,unsigned members=10){
    if(members>10)return std::nullopt;
    size_t at=start,items=0;std::vector<std::string> cache(1);OriginalGoalWalk result;
    const auto take=[&](size_t n){if(at>16384||at>data.size()||n>16384-at||n>data.size()-at)return false;at+=n;return true;};
    const auto word=[&](uint16_t& v){if(!take(2))return false;v=detail::u16(data.data()+at-2);return true;};
    for(unsigned member=0;member<members;++member){
        uint16_t version=0;if(!word(version)||version!=1||!take(4))return std::nullopt;
        const uint32_t count=detail::u32(data.data()+at-4);if(count>128-items)return std::nullopt;
        for(uint32_t ordinal=0;ordinal<count;++ordinal){
            ++items;uint16_t tag=0;if(!word(tag))return std::nullopt;
            uint32_t id=tag&0x7fff;bool classTag=(tag&0x8000)!=0;
            if(tag==0x7fff){
                if(!take(4))return std::nullopt;
                const auto extended=detail::u32(data.data()+at-4);
                classTag=(extended&0x80000000u)!=0;id=extended&0x7fffffffu;
            }
            std::string name;
            if(tag==0xFFFF){
                uint16_t schema=0,length=0;if(!word(schema)||schema||!word(length)||!length||length>=64||!take(length))return std::nullopt;
                name.assign(reinterpret_cast<const char*>(data.data()+at-length),length);
                cache.push_back(name);
            }else if(classTag){if(id>=cache.size()||cache[id].empty())return std::nullopt;name=cache[id];}
            else {if(!id||id>=cache.size()||!cache[id].empty())return std::nullopt;result.items.push_back({member,{},0,true});continue;}
            if(cache.size()>=256)return std::nullopt;cache.emplace_back();
            uint16_t baseVersion=0,ownVersion=0;
            if(!word(baseVersion)||baseVersion!=1||!take(4)||!word(ownVersion))return std::nullopt;
            size_t bytes=0;
            if(name=="cHousingGoal"||name=="cYearlyProductionGoal"){if(ownVersion!=1)return std::nullopt;bytes=12;}
            else if(name=="cTradingPartnersGoal"||name=="cPopulationGoal"||name=="cTreasuryGoal"){if(ownVersion!=1)return std::nullopt;bytes=4;}
            else if(name=="cHomageGoal"||name=="cAlliedCitiesGoal"){if(ownVersion!=3)return std::nullopt;bytes=8;}
            else if(name=="cYearlyProfitGoal"){if(ownVersion!=1)return std::nullopt;bytes=8;}
            else if(name=="cConquerGoal"||name=="cMonumentGoal"){if(ownVersion!=2)return std::nullopt;bytes=8;}
            else if(name=="cMenagerieGoal"){if(ownVersion!=3)return std::nullopt;bytes=8;}
            else return std::nullopt;
            result.items.push_back({member,name,at,false});if(!take(bytes))return std::nullopt;
        }
    }
    result.end=at;result.cacheEntries=cache.size();return result;
}
}
