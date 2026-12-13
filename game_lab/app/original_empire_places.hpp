// SPDX-License-Identifier: MIT
#pragma once
#include "../original_campaign.hpp"
#include "../original_building_update.hpp"

namespace game_lab {
// Presentation only: faction, name selector and Empire2 place ordinal are
// three distinct keys. A party may have no unique, visible place.
struct EmpirePlace {
    std::string name;
    unsigned x=0,y=0,width=0,height=0,sprite=0;
};
struct EmpireDirectory {
    unsigned background=0;
    std::array<bool,22> unused{};
    std::array<EmpirePlace,22> places{};
    const EmpirePlace* visible(const OriginalBuildingUpdateContext::Trade& trade,unsigned id)const{
        if(id>=places.size()||places[id].name.empty())return nullptr;
        const auto& p=trade.partners[id];
        return p.alive==1&&p.faction==id&&p.access.placeVisible==1&&
            p.access.visibleCityCount==1&&p.access.sourceGrid==int(id)?&places[id]:nullptr;
    }
};
inline EmpireDirectory empireDirectory(const OriginalCampaignMission& mission,const std::vector<std::string>& lines){
    EmpireDirectory result;
    // Two independently delimited 127-entry tables in this Chinese edition.
    if(lines.size()<=7246||lines[743]!="安息"||lines[776]!="河姆渡"||lines[869]!="巴里克可汗"||
       lines[870].find("//")!=0||lines[7246].find("//")!=0)return result;
    const auto& d=mission.empirePayload;
    constexpr size_t tail=232*0x144+0x90+4+0x2260+4;
    auto archive=originalCampaignEmpireStartupData(d);
    if(!archive||d.size()<tail||detail::u32(d.data()+d.size()-tail)!=0x818)return result;
    const auto grid=originalCampaignEmpireGrid(d,archive->eventEnd,d.size()-tail);
    if(!grid)return result;
    // HYPOTHESIS(empire-map-art): the parent trailer is the one-based
    // China_MapOfChina selector. Do not substitute another map if absent.
    const unsigned bg=detail::u32(d.data()+grid->end-4);
    if(bg>=1&&bg<=4)result.background=bg;
    const auto count=detail::u32(d.data()+grid->places+2);
    if(grid->grids-grid->places!=6+40*count)return {};
    std::array<bool,22> hasPlace{};
    for(unsigned i=0;i<count;++i){
        const auto* p=d.data()+grid->places+6+40*i+2;
        if(p[0]==1&&p[24]<22)hasPlace[p[24]]=true; // includes hidden cities
    }
    for(unsigned id=0;id<22;++id){
        const auto* row=d.data()+grid->grids+id*grid->gridBytes;
        result.unused[id]=!hasPlace[id]&&std::all_of(row+2,row+41,[](uint8_t x){return !x;});
        if(grid->visibleCities[id]!=1)continue;
        const unsigned index=row[5]; // Grid14/15 +7, before the 32-byte custom field
        const int ordinal=detail::i16(row+39); // +42
        if(row[2]!=1||row[38]!=id||row[6]||index>=127||lines[743+index].empty()||
           lines[743+index]!=lines[7119+index]||ordinal<0||unsigned(ordinal)>=count)continue;
        const auto* p=d.data()+grid->places+6+40*ordinal+2;
        if(p[0]!=1||!p[1]||p[24]!=id)continue;
        auto& out=result.places[id];out.name=lines[743+index];
        out.x=detail::u16(p+4);out.y=detail::u16(p+6);
        out.width=detail::u16(p+8);out.height=detail::u16(p+10);
        const unsigned art=detail::u16(p+12);
        // Only observed city records; check actual SG3 dimensions on load.
        if(((art>=17239&&art<=17256)||art==17274)&&out.x<848&&out.y<746&&out.width&&out.height)
            out.sprite=art-16183;
    }
    return result;
}
}
