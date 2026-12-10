// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <limits>
#include <map>
#include <array>
#include <algorithm>
#include <cstdlib>

namespace game_lab {

using BuildingPreviewModels = std::map<uint16_t,std::array<int32_t,13>>;

// Column m of the installed EmperorBuildingModels.txt is "Feng Shue Value".
// Representative rows: Inspector 124, Trading Station 58, Well 72,
// Hunter 33, Kiln 43. Roads and instruments without an association use 0.
enum class PreviewFengElement : uint8_t { None, Earth, Metal, Water, Wood, Fire };
inline PreviewFengElement previewBuildingFengElement(const BuildingPreviewModels* models,uint16_t type){
    if(!models)return PreviewFengElement::None;
    const auto it=models->find(type);
    if(it==models->end()||it->second[12]<1||it->second[12]>5)return PreviewFengElement::None;
    return static_cast<PreviewFengElement>(it->second[12]);
}

inline PreviewFengElement previewFengStrongTerrain(uint32_t flags){
    // Accept recognized natural features, not built, off-map, deep-water,
    // salt marsh, dunes or pinnacles (their compound bits are not sources).
    if(flags&(0x80000u|0x08u|0x04u|0x10000u|0x40000u|0x2000000u|0x80000000u))
        return PreviewFengElement::None;
    if((flags&0x380002u)==0x100002u||(flags&0x380002u)==0x200002u)
        return PreviewFengElement::Metal;
    // Leave the disputed 0x20000 ground family unclassified: the public
    // map annotation calls it quarry, but the native ground binder treats
    // this bit as forest terrain. Do not infer its element from that label.
    if(flags&(0x2u|0x200u))return PreviewFengElement::Earth;
    if(flags&1u)return PreviewFengElement::Wood;
    return PreviewFengElement::None;
}
inline int previewFengStrongPriority(PreviewFengElement element){
    switch(element){
    case PreviewFengElement::Earth:return 3;
    case PreviewFengElement::Metal:return 2;
    case PreviewFengElement::Wood:return 1;
    default:return 0;
    }
}

// HYPOTHESIS(feng-shui-placement-terrain): First-hand original-game scans on
// emperor.biancavanschaik.nl/fengshui_detail.shtml used isolated rocks, trees
// and differently associated statues. Strong sources reach -3..+4 cells
// from their own tile along both positive (southward) map axes. Invert that
// footprint when looking around the candidate tile. Absolute distance and
// overlap geometry are not established; only use a winner where two common
// grid metrics agree. Never infer a terrain element from desirability.
template<class TerrainAt>
inline PreviewFengElement previewFengTerrain(int x,int y,TerrainAt terrainAt){
    struct Closest {
        int distance=std::numeric_limits<int>::max();
        PreviewFengElement element=PreviewFengElement::None;
        void consider(PreviewFengElement candidate,int d){
            if(d<distance||(d==distance&&previewFengStrongPriority(candidate)>previewFengStrongPriority(element))){
                distance=d;element=candidate;
            }
        }
    };
    Closest chebyshev,manhattan;
    for(int dy=-4;dy<=3;++dy)for(int dx=-4;dx<=3;++dx){
        const auto source=terrainAt(x+dx,y+dy);
        if(!source)continue;
        const auto element=previewFengStrongTerrain(*source);
        if(element==PreviewFengElement::None)continue;
        const int a=std::abs(dx),b=std::abs(dy);
        chebyshev.consider(element,std::max(a,b));
        manhattan.consider(element,a+b);
    }
    if(chebyshev.element!=manhattan.element)return PreviewFengElement::None;
    if(chebyshev.element!=PreviewFengElement::None)return chebyshev.element;
    const auto base=terrainAt(x,y);
    if(!base)return PreviewFengElement::None;
    if(*base==0x80u)return PreviewFengElement::Water; // grassy land, not surface water
    if(*base==0)return PreviewFengElement::Fire;     // bare earth
    return PreviewFengElement::None;
}

// The original-game terrain compatibility table treats the two directions
// of the disruptive cycle as inauspicious. This is just ghost feedback.
inline bool previewFengInauspicious(PreviewFengElement building,PreviewFengElement terrain){
    switch(building){
    case PreviewFengElement::Earth:return terrain==PreviewFengElement::Water||terrain==PreviewFengElement::Wood;
    case PreviewFengElement::Metal:return terrain==PreviewFengElement::Fire||terrain==PreviewFengElement::Wood;
    case PreviewFengElement::Water:return terrain==PreviewFengElement::Fire||terrain==PreviewFengElement::Earth;
    case PreviewFengElement::Wood:return terrain==PreviewFengElement::Earth||terrain==PreviewFengElement::Metal;
    case PreviewFengElement::Fire:return terrain==PreviewFengElement::Metal||terrain==PreviewFengElement::Water;
    default:return false;
    }
}

} // namespace game_lab
