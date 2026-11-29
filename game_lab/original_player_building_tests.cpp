// SPDX-License-Identifier: MIT
#include "original_player_building.hpp"
#include <climits>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
static void need(bool b,const char* message){if(!b)throw std::runtime_error(message);}
int main(){
    OriginalBuildingUpdateContext city(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city.treasury=100;city.accounting.emplace();auto& a=*city.accounting;a.buckets.emplace();
    a.buckets->expense10534=7;a.expensesOther=12;a.wagesPaid=3;a.incomeOther=20;
    a.taxReceived=4;a.taxOther=1;a.treasuryStart=80;a.incomeReceived=9;a.expensesPaid=2;
    need(originalPlayerBuildingCharge(city,16),"construction charge accepted");
    need(*city.treasury==84&&a.buckets->expense10534==23&&a.expensesOther==28&&
         a.income==25&&a.expenses==31&&a.profit==-6&&a.actualProfit==7&&a.treasuryForecast==74,
         "construction charge updates bucket and derived ledger");
    const auto before=city;need(!originalPlayerBuildingCharge(city,-1)&&city.treasury==before.treasury&&
        city.accounting->buckets->expense10534==before.accounting->buckets->expense10534,"negative price is atomic");
    city.accounting->buckets.reset();const auto money=city.treasury;
    need(!originalPlayerBuildingCharge(city,1)&&city.treasury==money,"missing bucket is atomic");
    city.accounting->buckets.emplace();city.treasury=INT32_MIN;
    need(originalPlayerBuildingCharge(city,1)&&*city.treasury==INT32_MAX,"original 32-bit arithmetic wraps");
    std::vector<uint32_t> land(51984,0x80);const size_t anchor=20+20*228;
    need(originalPlayerPlacementWeight(land,anchor,2,4)==1,"vacant housing accepts plain fertile land");
    land[anchor-1]=2;land[anchor+1]=1;
    need(originalPlayerLandElement(land,anchor)==1,"equidistant rock precedes wood");
    need(originalPlayerPlacementWeight(land,anchor,2,4)==-1,"one conflicting cell changes the whole building");
    need(!originalPlayerLandElement(land,1),"neighborhood outside stored terrain is refused");
    OriginalBuildingUpdateInputs identity;
    originalPlayerBuildingIdentity(identity,73,0x10056);
    need(identity.identity==73&&identity.serialLowWord==86,"allocation keeps slot distinct from the low serial word");
    OriginalBuildingUpdateContext ground(OriginalBuildingUpdateScope::AdmittedTicks,true);
    ground.activeSide=20;ground.cropBase=0;ground.terrain=std::vector<uint32_t>(51984,0x80);
    ground.terrainOwners=std::vector<uint16_t>(51984);ground.resourceGrowth.emplace();
    auto& g=*ground.resourceGrowth;g.surface.terrain=*ground.terrain;g.owners=*ground.terrainOwners;
    g.surface.image.resize(51984);g.surface.subTile.resize(51984,0x30);g.surface.draw.resize(51984,0x40);
    const auto untouched=ground;
    ground.terrainOwners->at(229)=7;
    need(!originalPlayerBuildingDryFootprint(ground,0,0,8,321)&&ground.terrain==untouched.terrain&&
         g.surface.image==untouched.resourceGrowth->surface.image,"occupied footprint refuses without partial writes");
    ground.terrainOwners->at(229)=0;
    need(originalPlayerBuildingDryFootprint(ground,0,0,8,321),"dry footprint accepted");
    need(ground.terrain->at(0)==0x88&&ground.terrainOwners->at(229)==8&&g.owners[228]==8&&
         g.surface.image[229]==321&&g.surface.subTile[0]==0x21&&g.surface.draw[0]==0&&
         g.surface.draw[1]==1&&g.surface.draw[228]==0x48&&g.surface.draw[229]==9&&
         ground.terrain->at(2)==0x80,"footprint writes all four cells and preserves neighbours");
    auto three=untouched;
    need(originalPlayerBuildingDryFootprint(three,2,2,13,800,3),"dry three-cell footprint accepted");
    const auto& surface=three.resourceGrowth->surface;const size_t origin=2+2*228;
    need(surface.draw[origin]==0&&surface.draw[origin+2]==2&&surface.draw[origin+456]==0x50&&
         surface.draw[origin+458]==18&&surface.subTile[origin]==0x22&&three.terrainOwners->at(origin+458)==13,
         "three-cell footprint matches original offsets and low subtile");
    const auto serialBefore=three.resourceGrowth->surface.image;
    need(!originalPlayerBuildingDryFootprint(three,1,1,14,801,3)&&three.resourceGrowth->surface.image==serialBefore,
         "overlapping three-cell footprint refuses atomically");
    auto camp=untouched;
    const size_t farCorner=3*228+3;
    camp.terrainOwners->at(farCorner)=7;
    need(!originalPlayerBuildingDryFootprint(camp,0,0,8,321,4)&&camp.terrain==untouched.terrain&&
         camp.resourceGrowth->surface.draw==untouched.resourceGrowth->surface.draw,
         "occupied last camp cell leaves earlier cells untouched");
    camp.terrainOwners->at(farCorner)=0;
    need(originalPlayerBuildingDryFootprint(camp,0,0,8,321,4)&&camp.terrainOwners->at(farCorner)==8&&
         camp.resourceGrowth->surface.draw[3*228]==0x58&&camp.resourceGrowth->surface.draw[farCorner]==27&&
         camp.resourceGrowth->surface.subTile[farCorner]==0x23&&camp.terrainOwners->at(farCorner+1)==0,
         "four-cell camp footprint writes the draw corner and preserves the neighboring cell");
    std::cout<<"{\"passed\":true,\"construction_ledger_checks\":4,\"footprint_checks\":8,\"identity_checks\":1,\"placement_weight_checks\":4}\n";
}
