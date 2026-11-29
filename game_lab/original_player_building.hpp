// SPDX-License-Identifier: MIT
#pragma once
#include "original_building_update.hpp"

namespace game_lab {
// 428AC0 stores the registry slot at +B4 and the allocation serial's low
// word at +1A. The two counters can differ after slot reuse.
inline void originalPlayerBuildingIdentity(OriginalBuildingUpdateInputs& input,size_t slot,uint32_t serial){
    input.identity=uint32_t(slot);input.serialLowWord=uint16_t(serial);
}
// 42B090 selects the closest natural element in the surrounding 8×8
// square. Equal distances favor earth, then metal, then wood.
inline std::optional<unsigned> originalPlayerLandElement(const std::vector<uint32_t>& terrain,size_t cell){
    if(terrain.size()!=51984||cell>=terrain.size()||cell%228<4||cell%228+3>=228||
       cell/228<4||cell/228+3>=228)return std::nullopt;
    int earth=INT_MAX,metal=INT_MAX,wood=INT_MAX;
    for(int y=-4;y<4;++y)for(int x=-4;x<4;++x){
        const auto flags=terrain[size_t(int(cell)+228*y+x)];
        if(flags&0x80000)continue;
        const int distance=x*x+y*y;
        const auto ore=flags&0x300002;
        if(flags&1)wood=std::min(wood,distance);
        else if(ore==0x100002||ore==0x200002)metal=std::min(metal,distance);
        else if((flags&0xc20000)||ore==2)earth=std::min(earth,distance);
    }
    if(earth==INT_MAX&&metal==INT_MAX&&wood==INT_MAX)return terrain[cell]&0x4000084?3u:5u;
    if(earth<=metal&&earth<=wood)return 1u;
    return metal<=wood?2u:4u;
}
// 4B2516 -> 42B250 evaluates the installed model's element over the
// ordinary square footprint and stores the signed result at building+A0.
inline std::optional<int> originalPlayerPlacementWeight(const std::vector<uint32_t>& terrain,size_t origin,
        unsigned side,int element){
    if(element==0)return 0;
    if(element==6)return -1;
    if(element==7)return 1;
    if(element<1||element>5||!(side==2||side==3)||origin>=51984)return std::nullopt;
    constexpr unsigned conflicts[][2]={{3,4},{4,5},{1,5},{1,2},{3,2}};
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){
        const auto local=originalPlayerLandElement(terrain,origin+228*y+x);
        if(!local)return std::nullopt;
        if(*local==conflicts[element-1][0]||*local==conflicts[element-1][1])return -1;
    }
    return 1;
}
// 4B72B0: observed dry square placements. The image word is resolved
// from installed assets by the caller. Checks precede every write.
inline bool originalPlayerBuildingDryFootprint(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,uint16_t slot,uint32_t image,unsigned side=2){
    if(!slot||!image||(side!=2&&side!=3)||!city.activeSide||!city.cropBase||!city.terrain||
       !city.terrainOwners||!city.resourceGrowth||unsigned(x)+side>*city.activeSide||unsigned(y)+side>*city.activeSide)return false;
    auto& surface=city.resourceGrowth->surface;
    if(city.terrain->size()!=51984||city.terrainOwners->size()!=51984||
       surface.terrain.size()!=51984||surface.image.size()!=51984||
       surface.subTile.size()!=51984||surface.draw.size()!=51984||
       city.resourceGrowth->owners.size()!=51984)return false;
    std::array<size_t,9> cells{};
    for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx){
        const uint64_t cell=uint64_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(cell>=51984||city.terrain->at(cell)!=0x80||city.terrainOwners->at(cell)!=0)return false;
        cells[dy*side+dx]=size_t(cell);
    }
    for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx){
        const auto cell=cells[dy*side+dx];
        city.terrain->at(cell)|=8;surface.terrain[cell]=city.terrain->at(cell);
        city.terrainOwners->at(cell)=slot;city.resourceGrowth->owners[cell]=slot;
        surface.image[cell]=image;surface.subTile[cell]=uint8_t((surface.subTile[cell]&0xe0)|(side-1));
        surface.draw[cell]=uint8_t(dx+8*dy+(dy+1==side&&dx==0?0x40:0));
    }
    return true;
}
// 4B25CF -> 591AC0(price,4) -> 591BC0. The caller determines the price
// from the installed building model and applies this to a private candidate.
// Missing ledger inputs and negative prices publish no writes.
inline bool originalPlayerBuildingCharge(OriginalBuildingUpdateContext& city,int32_t price){
    if(price<0||!city.treasury||!city.accounting||!city.accounting->buckets)return false;
    auto accounting=*city.accounting;
    auto& bucket=accounting.buckets->expense10534;
    bucket=originalBuildingAdd32(bucket,price);
    accounting.expensesOther=originalBuildingAdd32(accounting.expensesOther,price);
    accounting.income=originalBuildingAdd32(accounting.incomeOther,originalBuildingAdd32(accounting.taxReceived,accounting.taxOther));
    accounting.expenses=originalBuildingAdd32(accounting.expensesOther,accounting.wagesPaid);
    accounting.actualProfit=originalBuildingSub32(accounting.incomeReceived,accounting.expensesPaid);
    accounting.profit=originalBuildingSub32(accounting.income,accounting.expenses);
    accounting.treasuryForecast=originalBuildingAdd32(accounting.treasuryStart,accounting.profit);
    const auto treasury=originalBuildingSub32(*city.treasury,price);
    *city.accounting=std::move(accounting);*city.treasury=treasury;
    return true;
}
} // namespace game_lab
