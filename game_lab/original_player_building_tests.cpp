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
    const auto forest=[]{
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.activeSide=20;c.cropBase=0;c.terrain=std::vector<uint32_t>(51984,0x80);c.terrain->at(5+5*228)=0x81;
        c.terrainOwners=std::vector<uint16_t>(51984);c.resourceGrowth.emplace();
        auto& r=*c.resourceGrowth;r.surface.terrain=*c.terrain;r.owners=*c.terrainOwners;
        r.surface.image.assign(51984,49880);r.surface.subTile.assign(51984,0x30);
        r.surface.draw.assign(51984,0x40);r.surface.gBEBF3A.assign(51984,1);
        c.irrigation.emplace();c.irrigation->image=r.surface.image;c.irrigation->subTile=r.surface.subTile;
        c.irrigation->owners.assign(51984,0);c.movement.emplace();c.movement->cells.assign(51984,0x10);
        c.buildingModels.emplace();(*c.buildingModels)[23]={2};
        c.treasury=100;c.accounting.emplace();c.accounting->buckets.emplace();
        return c;
    };
    const auto same=[](const OriginalBuildingUpdateContext& a,const OriginalBuildingUpdateContext& b){
        const auto& s=a.resourceGrowth->surface;const auto& t=b.resourceGrowth->surface;
        return a.terrain==b.terrain&&s.terrain==t.terrain&&s.image==t.image&&s.subTile==t.subTile&&s.draw==t.draw&&
            a.irrigation->image==b.irrigation->image&&a.irrigation->subTile==b.irrigation->subTile&&
            a.treasury==b.treasury&&a.accounting->buckets->expense10534==b.accounting->buckets->expense10534;
    };
    const size_t tree=5+5*228;
    const auto meadow=[](const OriginalTerrainState&,size_t)->std::optional<uint32_t>{return 0xC015u;};
    using Refusal=OriginalPlayerTreeClearRefusal;
    unsigned clearChecks=0;
    const auto refuses=[&](OriginalBuildingUpdateContext c,uint16_t x,uint16_t y,Refusal expected,const char* message){
        const auto before=c;
        need(originalPlayerClearTree(c,x,y,meadow)==expected&&same(c,before),message);++clearChecks;
    };
    {
        auto c=forest();bool sawCleared=false;
        const auto refusal=originalPlayerClearTree(c,5,5,[&](const OriginalTerrainState& s,size_t cell)->std::optional<uint32_t>{
            sawCleared=cell==tree&&s.terrain[cell]==0x80&&s.subTile[cell]==0x30&&s.draw[cell]==0x40&&s.terrain[cell+1]==0x80;
            return 0xC015u;});
        const auto& s=c.resourceGrowth->surface;
        need(refusal==Refusal::None&&sawCleared,"selector sees the cleared cell");++clearChecks;
        need(c.terrain->at(tree)==0x80&&s.terrain[tree]==0x80&&s.image[tree]==0xC015&&c.irrigation->image[tree]==0xC015&&
             s.subTile[tree]==0x30&&c.irrigation->subTile[tree]==0x30&&s.draw[tree]==0x40&&c.movement->cells[tree]==0x10,
             "4B3640 clears the tree bit and installs the meadow image");++clearChecks;
        need(*c.treasury==98&&c.accounting->buckets->expense10534==2,"clearing charges model 23 price");++clearChecks;
        need(s.image[tree+1]==49880&&s.image[tree-228]==49880&&c.terrain->at(tree+229)==0x80,"neighbours untouched");++clearChecks;
        refuses(c,5,5,Refusal::NotTree,"cleared cell cannot be cleared again");
    }
    {
        auto c=forest();c.terrain->at(tree)=c.resourceGrowth->surface.terrain[tree]=0x01;
        c.resourceGrowth->surface.subTile[tree]=c.irrigation->subTile[tree]=0x93;c.resourceGrowth->surface.draw[tree]=0x05;
        need(originalPlayerClearTree(c,5,5,meadow)==Refusal::None&&c.terrain->at(tree)==0&&
             c.resourceGrowth->surface.subTile[tree]==0x10&&c.resourceGrowth->surface.draw[tree]==0x40,
             "low subtile drops the old draw byte");++clearChecks;
        auto d=forest();d.resourceGrowth->surface.draw[tree]=0x05;
        need(originalPlayerClearTree(d,5,5,meadow)==Refusal::None&&d.resourceGrowth->surface.draw[tree]==0x45,
             "zero low subtile keeps the old draw byte");++clearChecks;
        auto e=forest();e.terrain->at(tree+229)=0x82;
        need(originalPlayerClearTree(e,5,5,meadow)==Refusal::None,"diagonal rock does not grow the redraw");++clearChecks;
    }
    {auto c=forest();c.buildingModels->clear();refuses(c,5,5,Refusal::MissingContext,"missing model 23");}
    refuses(forest(),0,5,Refusal::OutsideMap,"map edge");
    refuses(forest(),19,5,Refusal::OutsideMap,"far map edge");
    refuses(forest(),6,5,Refusal::NotTree,"meadow is not a tree");
    {auto c=forest();c.terrainOwners->at(tree)=4;refuses(c,5,5,Refusal::NotTree,"owned tree");}
    {auto c=forest();c.movement->cells[tree]=0;refuses(c,5,5,Refusal::NotTree,"blocked movement");}
    {auto c=forest();c.terrain->at(tree)|=0x40;refuses(c,5,5,Refusal::NotTree,"tree with other terrain bits");}
    {auto c=forest();c.terrain->at(tree+1)=0x82;refuses(c,5,5,Refusal::RedrawExpands,"orthogonal rock grows the redraw");}
    {auto c=forest();c.terrain->at(tree-229)=0x880;refuses(c,5,5,Refusal::WaterOrWall,"diagonal wall");}
    {auto c=forest();c.resourceGrowth->surface.gBEBF3A[tree+228]=2;refuses(c,5,5,Refusal::Elevation,"higher neighbour");}
    {auto c=forest();c.resourceGrowth->surface.gBEBF3A[tree]=5;refuses(c,5,5,Refusal::Elevation,"clamped height");}
    {auto c=forest();c.terrain->at(15+15*228)=0x480;refuses(c,5,5,Refusal::Normalisation,"whole-map normalisation");}
    {auto c=forest();const auto before=c;
     need(originalPlayerClearTree(c,5,5,[](const OriginalTerrainState&,size_t)->std::optional<uint32_t>{return std::nullopt;})==
          Refusal::Ground&&same(c,before),"unresolved ground refuses atomically");++clearChecks;}
    {auto c=forest();c.treasury=1;refuses(c,5,5,Refusal::Funds,"insufficient treasury");}
    std::cout<<"{\"passed\":true,\"construction_ledger_checks\":4,\"footprint_checks\":8,\"identity_checks\":1,"
               "\"placement_weight_checks\":4,\"tree_clear_checks\":"<<clearChecks<<"}\n";
}
