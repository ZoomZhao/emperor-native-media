// SPDX-License-Identifier: MIT
#pragma once
#include "building_preview_helper.hpp"
#include "../original_player_building.hpp"

namespace game_lab {
struct CityDemolitionPreview {
    std::vector<BuildingPreviewCell> targets;  // one click per building group or separate terrain cell
    std::vector<BuildingPreviewCell> affected; // includes the full footprint outside the drag rectangle
    std::vector<BuildingPreviewCell> protectedCells;
    std::string reason;
    int64_t estimate=0;
    bool includesMarket=false;
};

// HYPOTHESIS(demolish-preview): use amber to mark the estimated impact, not a
// claim about the original cursor colour. The engine still validates redraw
// coverage and artwork when committing each target. Geometry and pricing come
// from the live cells and the same market group selection as the engine.
inline CityDemolitionPreview planCityDemolition(const OriginalBuildingUpdateContext& city,
                                                int sx,int sy,int ex,int ey){
    CityDemolitionPreview out;
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||
       !city.buildingModels||!city.buildingModels->count(23)||!city.treasury||
       city.terrain->size()!=51984||city.terrainOwners->size()!=51984){
        out.reason="地图状态不可用";return out;
    }
    const int side=*city.activeSide;
    const size_t base=*city.cropBase;
    const int32_t price=city.buildingModels->at(23)[0];
    if(side<3||side>228||base+229u*size_t(side-1)>=51984||price<0||
       std::min({sx,sy,ex,ey})<0||std::max({sx,sy,ex,ey})>=side){
        out.reason="超出地图边界";return out;
    }
    if((std::abs(sx-ex)+1)*(std::abs(sy-ey)+1)>4096){
        out.reason="拖动范围过大";return out;
    }
    const auto deny=[&](BuildingPreviewCell p,const char* reason){
        out.protectedCells.push_back(p); if(out.reason.empty())out.reason=reason;
    };
    const auto endpoint=[&](int x,int y){
        return city.roadEndpoints&&((x==city.roadEndpoints->at(0)&&y==city.roadEndpoints->at(1))||
            (x==city.roadEndpoints->at(2)&&y==city.roadEndpoints->at(3)));
    };
    // Index owned map cells at most once, and only if the cursor hits a
    // multi-cell building. Do not rescan the world once per tile in a drag.
    std::map<size_t,std::vector<BuildingPreviewCell>> byOwner;
    std::set<size_t> seen;
    bool indexed=false;
    for(const auto& point:buildingPreviewRect(sx,sy,ex,ey)){
        const auto [x,y]=point;
        const size_t i=base+size_t(x)+228u*y;
        const uint32_t terrain=city.terrain->at(i);
        const uint16_t owner=city.terrainOwners->at(i);
        if((terrain&0x80000u)||x==0||y==0||x==side-1||y==side-1){
            if(owner||terrain==0xc0u)deny(point,"地图边缘不可拆");
            continue;
        }
        std::vector<BuildingPreviewCell> affected{point};
        bool market=false;
        if(!owner){
            const bool tree=(terrain&~0x80u)==1u;
            if(terrain!=0xa0u&&terrain!=0xc0u&&!tree)continue;
            if(terrain==0xc0u&&endpoint(x,y)){deny(point,"出入口道路不可拆");continue;}
        }else{
            if(!city.buildings||!city.buildingInputs||!city.buildings->count(owner)||!city.buildingInputs->count(owner)){
                deny(point,"建筑状态不可用");continue;
            }
            const auto type=city.buildings->at(owner).type;
            if(originalPlayerIsMonumentType(type)){deny(point,"纪念物不可拆");continue;}
            if(type!=126){
                const size_t root=originalPlayerDemolishRoot(city,owner);
                if(!seen.insert(root).second)continue;
                const auto rootType=city.buildings->at(root).type;
                market=rootType==59||rootType==60;
                if(!indexed){
                    indexed=true;
                    for(size_t cell=0;cell<city.terrainOwners->size();++cell){
                        const uint16_t slot=city.terrainOwners->at(cell);
                        if(!slot||cell<base)continue;
                        const size_t local=cell-base;
                        byOwner[slot].push_back({int(local%228),int(local/228)});
                    }
                }
                affected.clear();
                for(const auto slot:originalPlayerDemolishSlots(city,root))
                    if(const auto it=byOwner.find(slot);it!=byOwner.end())
                        affected.insert(affected.end(),it->second.begin(),it->second.end());
                if(affected.empty()||std::any_of(affected.begin(),affected.end(),[&](const auto& p){
                    return p.first>=side||p.second>=side||(city.terrain->at(base+p.first+228u*p.second)&4u);
                })){deny(point,"建筑包含受保护地块");continue;}
            }
        }
        if(int64_t(*city.treasury)-out.estimate<=-2000){deny(point,"国库不足");continue;}
        out.includesMarket=out.includesMarket||market;
        out.targets.push_back(point);
        out.affected.insert(out.affected.end(),affected.begin(),affected.end());
        out.estimate+=int64_t(price)*int64_t(affected.size());
    }
    if(out.targets.empty()&&out.reason.empty())out.reason="无可拆除对象";
    return out;
}
} // namespace game_lab
