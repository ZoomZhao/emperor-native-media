// SPDX-License-Identifier: MIT
#include "original_player_building.hpp"
#include "app/demolition_preview.hpp"
#include <climits>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
static void need(bool b,const char* message){if(!b)throw std::runtime_error(message);}
int main(){
    {
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.cropBase=228;c.terrainOwners.emplace(51984,0);
        c.buildings.emplace();c.buildingInputs.emplace();
        OriginalBuildingFootprint house;
        house.type=6;house.slot=10;house.x=50;house.y=48;house.size=2;
        OriginalBuildingUpdateInputs old;old.alive=4;
        for(unsigned i=0;i<4;++i){
            auto& f=(*c.buildings)[20+i];f.type=161;f.slot=20+i;
            f.x=house.x+i%2;f.y=house.y+i/2;f.size=1;
            c.terrainOwners->at(*c.cropBase+228*f.y+f.x)=uint16_t(f.slot);
            (*c.buildingInputs)[20+i].alive=i%2?1:3;
        }
        need(originalSavedCollapsedHouse(c,house,old),"all four ruins replace the pending house");
        old.residents=1;
        need(!originalSavedCollapsedHouse(c,house,old),"never retire an occupied home");
        old.residents=0;c.buildingInputs->at(23).alive=4;
        need(!originalSavedCollapsedHouse(c,house,old),"inactive ruins cannot prove removal");
        c.buildingInputs->at(23).alive=1;
        auto& corner=c.terrainOwners->at(*c.cropBase+228*(house.y+1)+house.x+1);
        corner=21;
        need(!originalSavedCollapsedHouse(c,house,old),"a duplicate owner cannot cover another cell");
        corner=0;
        need(!originalSavedCollapsedHouse(c,house,old),"incomplete footprint keeps the refusal");
    }
    {
        // Authored rectangular model with overlapping upper parts.
        std::string plan;
        for(int n=0;n<153;++n){
            if(n>=64&&n<=88)plan+="{0,0,SB_PALACE,0,CENTER,0,}\n";
            else{
                const int tile=n<64?n:n-25;
                plan+="{"+std::to_string(tile%16-7)+","+std::to_string(tile/16-3)+",SB_TEMPLE_STEPS,0,CENTER,0,}\n";
            }
        }
        const auto layout=originalPlayerPalaceParts(plan);
        need(layout&&layout->size()==153&&layout->at(63).foundation&&!layout->at(64).foundation&&
             layout->at(64).size==2&&layout->at(89).foundation,"palace registers upper parts without painting over its foundations");
        plan.replace(plan.rfind("{8,4,"),5,"{7,4,");
        need(!originalPlayerPalaceParts(plan),"duplicate visible foundation tile rejects the site");
    }
    {
        OriginalBuildingScenarioMessages events;
        events.count=2;
        auto& options=events.records[0];options[2]=26;
        options[4]=28;options[6]=10;options[8]=12;options[10]=11;
        auto& selected=events.records[1];selected[2]=26;selected[41]=1;
        selected[4]=20;selected[6]=14;
        const auto resources=originalPlayerEventResources(events);
        need(resources[10]&&resources[11]&&resources[12]&&resources[20]&&resources[21]&&resources[22]&&resources[24],
             "warehouse refresh sees pending choices, selected resources and dependent goods");
        need(!resources[14]&&!resources[23]&&!resources[28],"inactive alternatives do not grant storage access");
    }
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
    need(originalPlayerPerimeterBonus(land,anchor,4)==false,"clear perimeter has no construction bonus");
    land[anchor-228+2]|=4;
    need(originalPlayerPerimeterBonus(land,anchor,4)==true,"perimeter terrain bit 4 grants construction bonus");
    land[anchor-228+2]&=~4u;land[anchor-229]|=4;
    need(originalPlayerPerimeterBonus(land,anchor,4)==false,"diagonal corner is outside the original perimeter");
    land[anchor-229]&=~4u;
    need(!originalPlayerPerimeterBonus(land,0,4),"invalid perimeter is refused");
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
    g.surface.fertility.resize(51984);
    need(!originalPlayerClaySite(ground,0,0),"clay requires a real fertility 100 cell");
    g.surface.fertility[229]=99;
    need(!originalPlayerClaySite(ground,0,0),"nearby fertility below 100 is not clay");
    g.surface.fertility[229]=100;
    need(originalPlayerClaySite(ground,0,0),"one qualifying corner permits a dry clay site");
    ground.terrainOwners->at(1)=7;
    need(!originalPlayerClaySite(ground,0,0),"clay site refuses occupied cells");
    ground.terrainOwners->at(1)=0;
    ground.terrain->at(1)=0x81;
    need(!originalPlayerClaySite(ground,0,0),"clay site refuses unimplemented terrain");
    ground.terrain->at(1)=0x80;
    // 5F3DD0 asks 4BA9E0/4BC140 for a navigable perimeter cell beside the
    // 2x2 dry square. Bit2 is water and bit26 marks the river body; a road
    // alone or plain water alone does not make a berth.
    OriginalBuildingUpdateContext shore(OriginalBuildingUpdateScope::AdmittedTicks,true);
    shore.activeSide=20;shore.cropBase=0;shore.terrain=std::vector<uint32_t>(51984,0x80);
    shore.terrainOwners=std::vector<uint16_t>(51984);
    need(!originalPlayerFishingQuaySite(shore,0,0),"a quay needs navigable water beside its dry square");
    shore.terrain->at(2)=0x4;
    need(originalPlayerFishingQuaySite(shore,0,0),"plain water satisfies the bit2 half of the 0x4000004 test");
    shore.terrain->at(2)=0x400000c;
    need(!originalPlayerFishingQuaySite(shore,0,0),"water already owned by a building is not a raft berth");
    shore.terrain->at(2)=0x4000004;
    need(originalPlayerFishingQuaySite(shore,0,0),"one navigable perimeter cell permits the dry quay square");
    shore.terrainOwners->at(229)=5;
    need(!originalPlayerFishingQuaySite(shore,0,0),"a quay site refuses an occupied footprint cell");
    shore.terrainOwners->at(229)=0;shore.terrain->at(228)=0x84;
    need(!originalPlayerFishingQuaySite(shore,0,0),"a quay site refuses a footprint cell that is not dry land");
    shore.terrain->at(228)=0x80;
    need(originalPlayerFishingQuaySite(shore,0,0),"restoring the dry cell reopens the quay site");
    need(!originalPlayerFishingQuaySite(shore,19,19),"a quay site must fit inside the active side");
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
    auto single=untouched;
    need(originalPlayerBuildingDryFootprint(single,2,2,12,700,1),"one-cell field footprint accepted");
    const size_t singleCell=2+2*228;
    need(single.terrain->at(singleCell)==0x88&&single.terrainOwners->at(singleCell)==12&&
         single.resourceGrowth->surface.draw[singleCell]==0x40&&
         single.resourceGrowth->surface.subTile[singleCell]==0x20&&
         single.terrainOwners->at(singleCell+1)==0,"one-cell footprint leaves its neighbours untouched");
    {auto blocked=untouched;const size_t cell=2+2*228;blocked.terrain->at(cell)=0xc0;blocked.resourceGrowth->surface.terrain[cell]=0xc0;
        need(originalPlayerRoadblockFootprint(blocked,2,2,13,800),"roadblock stamps an unowned road");
        need(blocked.terrain->at(cell)==0xc8&&blocked.terrainOwners->at(cell)==13&&blocked.resourceGrowth->owners[cell]==13&&
             blocked.resourceGrowth->surface.image[cell]==800&&blocked.resourceGrowth->surface.draw[cell]==0x40,
             "roadblock preserves road and records its owner and image");
        auto before=blocked;need(!originalPlayerRoadblockFootprint(blocked,2,2,14,801)&&blocked.terrain==before.terrain&&
            blocked.terrainOwners==before.terrainOwners,"occupied roadblock is refused atomically");
        need(!originalPlayerRoadblockFootprint(blocked,3,3,14,801),"a roadblock needs road terrain");}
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
    for(unsigned orientation=0;orientation<2;++orientation){
        auto admin=untouched;const unsigned width=orientation?8:4,height=orientation?4:8;
        const size_t last=(2+width-1)+228*(2+height-1);admin.terrainOwners->at(last)=77;const auto blocked=admin;
        need(!originalPlayerAdminCityStamp(admin,2,2,31,orientation,{701,702})&&admin.terrain==blocked.terrain&&
             admin.resourceGrowth->surface.image==blocked.resourceGrowth->surface.image,"administrative city rejects occupied far corner atomically");
        admin.terrainOwners->at(last)=0;
        need(originalPlayerAdminCityStamp(admin,2,2,31,orientation,{701,702})&&admin.terrainOwners->at(last)==31&&
             admin.resourceGrowth->surface.image[2+2*228]==701&&
             admin.resourceGrowth->surface.image[(2+(orientation?4:0))+228*(2+(orientation?0:4))]==702&&
             admin.terrainOwners->at(2+width+2*228)==0,"administrative city stamps both 4x4 components in descriptor order");
    }
    for(unsigned orientation=0;orientation<2;++orientation){
        auto market=untouched;const auto layout=originalPlayerMarketLayout(orientation);
        need(layout&&layout->width==(orientation?7:4)&&layout->height==(orientation?4:7)&&
             layout->entertainment==std::make_pair(uint8_t(orientation?2:0),uint8_t(orientation?0:2)),
             "market descriptor selects the four stalls and entertainment origin");
        std::array<uint32_t,28> art;art.fill(321);const std::array<uint16_t,4> stalls{11,12,13,14};
        market.terrainOwners->at(3+3*228)=99;const auto before=market;
        need(!originalPlayerMarketStamp(market,2,2,10,stalls,orientation,art)&&market.terrain==before.terrain&&
             market.resourceGrowth->surface.image==before.resourceGrowth->surface.image,"occupied market site is atomic");
        market.terrainOwners->at(3+3*228)=0;
        const size_t entrance=orientation?(5+2*228):(2+5*228);
        for(unsigned i=0;i<4;++i){
            need(!originalPlayerMarketStamp(market,2,2,10,stalls,orientation,art),"dry or incomplete aisle must refuse");
            const size_t at=entrance+i*(orientation?228:1);
            market.terrain->at(at)=market.resourceGrowth->surface.terrain[at]=0xc0;
        }
        need(originalPlayerMarketStamp(market,2,2,10,stalls,orientation,art),"market straddles a straight street");
        unsigned pavement=0;std::array<unsigned,4> cells{};
        for(unsigned y=0;y<layout->height;++y)for(unsigned x=0;x<layout->width;++x){
            const size_t at=(2+x)+228*(2+y);const auto owner=market.terrainOwners->at(at);
            if(owner==10)++pavement;else for(unsigned n=0;n<4;++n)cells[n]+=owner==stalls[n];
            need(market.terrain->at(at)==((orientation?x:y)==3?0xc8u:0x88u)&&market.resourceGrowth->surface.image[at]==321,"market cells preserve road, ownership and art");}
        need(pavement==12&&cells==std::array<unsigned,4>{4,4,4,4},"four stalls and twelve pavement cells have correct ownership");
    }
    need(!originalPlayerMarketLayout(2),"unsupported market orientation refuses");
    for(unsigned orientation=0;orientation<2;++orientation){
        auto grand=untouched;const auto layout=originalPlayerGrandMarketLayout(orientation);
        need(layout&&layout->width==(orientation?7:6)&&layout->height==(orientation?6:7),"grand market descriptor dimensions");
        std::array<uint32_t,42> art;art.fill(321);const std::array<uint16_t,6> stalls{11,12,13,14,15,16};
        grand.terrainOwners->at(3+3*228)=99;const auto before=grand;
        need(!originalPlayerGrandMarketStamp(grand,2,2,10,stalls,orientation,art)&&grand.terrain==before.terrain&&
             grand.resourceGrowth->surface.image==before.resourceGrowth->surface.image,"occupied grand market remains atomic");
        grand.terrainOwners->at(3+3*228)=0;
        for(unsigned i=0;i<6;++i){
            need(!originalPlayerGrandMarketStamp(grand,2,2,10,stalls,orientation,art),"grand market needs six road cells");
            const size_t at=orientation?5+(2+i)*228:2+i+5*228;
            grand.terrain->at(at)=grand.resourceGrowth->surface.terrain[at]=0xc0;
        }
        need(originalPlayerGrandMarketStamp(grand,2,2,10,stalls,orientation,art),"grand market spans a full street");
        unsigned pavement=0;std::array<unsigned,6> cells{};
        for(unsigned y=0;y<layout->height;++y)for(unsigned x=0;x<layout->width;++x){const auto owner=grand.terrainOwners->at((2+x)+228*(2+y));
            if(owner==10)++pavement;else for(unsigned n=0;n<6;++n)cells[n]+=owner==stalls[n];}
        need(pavement==18&&cells==std::array<unsigned,6>{4,4,4,4,4,4},"six stalls and eighteen pavement cells are owned");
    }
    need(originalBuildingEmploymentCategory(122)==-1,"garden has the original no-employment category");
    auto garden=untouched;
    need(originalPlayerBuildingDryFootprint(garden,2,2,19,800,5),"garden accepts a dry 5x5 footprint");
    need(garden.terrainOwners->at(6+6*228)==19&&garden.terrainOwners->at(7+6*228)==0,
         "garden owns all 25 cells and no adjacent cell");
    need(originalPlayerPlacementWeight(*untouched.terrain,8+8*228,5,4).has_value(),"five-tile garden has a placement weight");
    const auto forest=[]{
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.activeSide=20;c.cropBase=0;c.terrain=std::vector<uint32_t>(51984,0x80);c.terrain->at(5+5*228)=0x81;
        c.terrainOwners=std::vector<uint16_t>(51984);c.resourceGrowth.emplace();
        auto& r=*c.resourceGrowth;r.surface.terrain=*c.terrain;r.owners=*c.terrainOwners;
        r.surface.image.assign(51984,49880);r.surface.subTile.assign(51984,0x30);
        r.surface.draw.assign(51984,0x40);r.surface.gBEBF3A.assign(51984,1);
        c.irrigation.emplace();c.irrigation->image=r.surface.image;c.irrigation->subTile=r.surface.subTile;
        c.irrigation->owners.assign(51984,0);c.movement.emplace();c.movement->cells.assign(51984,0);
        for(unsigned y=0;y<20;++y)for(unsigned x=0;x<20;++x)c.movement->cells[x+228*y]=0x10;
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
    {auto c=forest();c.treasury=-2000;refuses(c,5,5,Refusal::Funds,"debt floor refuses clearing");}
    constexpr uint32_t roadCrop=((228u-20u)/2u)*229u;
    const size_t roadTarget=size_t(roadCrop)+6+6*228,roadNeighbour=size_t(roadCrop)+5+6*228;
    const auto roadCity=[&]{
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.activeSide=20;c.cropBase=roadCrop;c.terrain=std::vector<uint32_t>(51984,0x80);
        c.terrainOwners=std::vector<uint16_t>(51984);c.resourceGrowth.emplace();
        auto& r=*c.resourceGrowth;r.surface.terrain=*c.terrain;r.owners=*c.terrainOwners;
        r.surface.image.assign(51984,49880);r.surface.subTile.assign(51984,0x30);
        r.surface.draw.assign(51984,0x40);r.surface.gBEBF3A.assign(51984,1);
        c.irrigation.emplace();c.irrigation->image=r.surface.image;c.irrigation->subTile=r.surface.subTile;
        c.irrigation->owners.assign(51984,0);c.movement.emplace();c.movement->cells.assign(51984,0);
        for(unsigned y=0;y<20;++y)for(unsigned x=0;x<20;++x)c.movement->cells[roadCrop+x+228*y]=0x10;
        c.buildingModels.emplace();(*c.buildingModels)[22]={2};
        c.roadEndpoints=std::array<int16_t,4>{4,6,0,0};
        c.terrain->at(roadNeighbour)=r.surface.terrain[roadNeighbour]=0xC0;c.movement->cells[roadNeighbour]=4;
        c.treasury=100;c.accounting.emplace();c.accounting->buckets.emplace();
        return c;
    };
    using RoadRefusal=OriginalPlayerRoadRefusal;
    unsigned roadChecks=0;
    const auto roadSame=[](const OriginalBuildingUpdateContext& a,const OriginalBuildingUpdateContext& b){
        const auto& s=a.resourceGrowth->surface;const auto& t=b.resourceGrowth->surface;
        return a.terrain==b.terrain&&s.terrain==t.terrain&&s.image==t.image&&s.subTile==t.subTile&&
            s.draw==t.draw&&a.irrigation->image==b.irrigation->image&&
            a.irrigation->subTile==b.irrigation->subTile&&a.movement->cells==b.movement->cells&&
            a.treasury==b.treasury&&a.accounting->buckets->expense10534==b.accounting->buckets->expense10534;
    };
    {
        auto c=roadCity();(*c.buildingModels)[115]={5};
        c.resourceGrowth->surface.randomByte.assign(51984,2);
        const auto art=[](uint8_t variant)->std::optional<uint32_t>{return 0x8100u+variant;};
        need(originalPlayerPlaceGarden(c,6,6,art),"isolated garden accepted");
        need(c.terrain->at(roadTarget)==0xa0&&c.resourceGrowth->surface.image[roadTarget]==0x8100&&
             c.irrigation->image[roadTarget]==0x8100&&c.resourceGrowth->surface.subTile[roadTarget]==0x30&&
             c.movement->cells[roadTarget]==0x10&&*c.treasury==95&&c.accounting->buckets->expense10534==5,
             "garden updates terrain and art and charges model price");
        need(originalPlayerPlaceGarden(c,7,6,art)&&originalPlayerPlaceGarden(c,6,7,art),
             "adjacent single gardens accepted");
        const auto before=c;
        std::vector<size_t> patch;
        need(!originalPlayerPlaceGarden(c,7,7,[](uint8_t)->std::optional<uint32_t>{return std::nullopt;},&patch)
             &&patch.empty()&&roadSame(c,before),"unresolved composite art changes nothing");
        need(originalPlayerPlaceGarden(c,7,7,art,&patch)&&patch.size()==4&&*c.treasury==80,
             "the fourth garden costs only one cell");
        const auto& ground=c.resourceGrowth->surface;
        need(ground.image[roadTarget]==0x8105&&ground.image[roadTarget+229]==0x8105&&
             ground.draw[roadTarget]==0&&ground.draw[roadTarget+228]==0x48&&
             ground.subTile[roadTarget+229]==0x21,"2x2 uses origin terrain byte and lower left draw marker");
        need(originalPlayerPlaceGarden(c,9,6,art,&patch)&&patch.size()==1,"nearby isolated plot allowed");
        for(auto [x,y]:{std::pair{8,6},{8,7},{6,8},{7,8},{8,8}})
            need(originalPlayerPlaceGarden(c,x,y,art,&patch),"grow the garden into a 3x3");
        need(patch.size()==10&&*c.treasury==50&&ground.image[roadTarget+3]==0x8101,
             "expansion preserves the extra single and charges once per cell");
        for(int dy=0;dy<3;++dy)for(int dx=0;dx<3;++dx){
            const auto at=roadTarget+dy*228+dx;
            need(ground.image[at]==0x8107&&ground.subTile[at]==0x22&&ground.draw[at]==dy*8+dx+(dy==2&&!dx?64:0)&&
                 c.irrigation->image[at]==ground.image[at]&&c.irrigation->subTile[at]==ground.subTile[at],
                 "3x3 garden scene and irrigation use the full stamp");
        }
        need(!originalPlayerPlaceGarden(c,7,7,art)&&*c.treasury==50,"no debit on an occupied garden");
        (*c.buildingModels)[23]={2};
        const auto land=[](const OriginalTerrainState&,size_t)->std::optional<uint32_t>{return 0xc001;};
        const auto road=[](const OriginalTerrainState&,size_t){return OriginalPlayerRoadArt{};};
        const auto intact=c;
        need(originalPlayerDemolishCell(c,6,8,land,road).refusal==OriginalPlayerDemolishRefusal::Ground&&
             roadSame(c,intact),"no partial clearing when the remaining garden cannot be drawn");
        need(originalPlayerDemolishCell(c,6,8,land,road,art).clearedCells==1&&*c.treasury==48&&
             ground.image[roadTarget+456]==0xc001&&ground.draw[roadTarget+456]==0x40&&
             ground.image[roadTarget]==0x8105&&ground.draw[roadTarget+228]==0x48&&
             ground.image[roadTarget+457]==0x8101&&ground.draw[roadTarget+457]==0x40,
             "clear the 3x3 draw origin and republish remaining 2x2 and single gardens");
        auto debt=roadCity();(*debt.buildingModels)[115]={5};debt.treasury=-2000;const auto debtBefore=debt;
        need(!originalPlayerPlaceGarden(debt,6,6,art)&&roadSame(debt,debtBefore),"garden debt floor refuses atomically");
    }
    const auto roadArt=[](const OriginalTerrainState&,size_t cell)->OriginalPlayerRoadArt{
        return {cell==roadTarget?0xC100u:0xC101u,false};
    };
    const auto roadRefuses=[&](OriginalBuildingUpdateContext c,uint16_t x,uint16_t y,RoadRefusal expected,const char* message){
        const auto before=c;
        need(originalPlayerPlaceRoad(c,x,y,roadArt)==expected&&roadSame(c,before),message);++roadChecks;
    };
    {
        auto c=roadCity();const auto ownersBefore=*c.terrainOwners;
        const auto& growthBefore=*c.resourceGrowth;
        need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None,"plain road accepted");++roadChecks;
        const auto& s=c.resourceGrowth->surface;
        need(c.terrain->at(roadTarget)==0xC0&&s.terrain[roadTarget]==0xC0&&s.image[roadTarget]==0xC100&&
             c.irrigation->image[roadTarget]==0xC100&&s.subTile[roadTarget]==0x20&&s.draw[roadTarget]==0x40&&
             c.movement->cells[roadTarget]==4,"road sets terrain bit40 and installs selected art");++roadChecks;
        need(s.image[roadNeighbour]==0xC101&&c.irrigation->image[roadNeighbour]==0xC101&&
             *c.terrainOwners==ownersBefore&&c.resourceGrowth->owners==growthBefore.owners,
             "adjacent road art is reselected without changing owners");++roadChecks;
        need(*c.treasury==98&&c.accounting->buckets->expense10534==2,"road charges model 22 price");++roadChecks;
        need(c.terrain->at(roadTarget+1)==0x80&&s.image[roadTarget+1]==49880,"unrelated neighbours untouched");++roadChecks;
        roadRefuses(c,6,6,RoadRefusal::NotPlain,"built road cannot be built again");
    }
    {
        auto c=roadCity();
        auto& f=c.buildings.emplace()[3];f.type=59;f.x=5;f.y=4;f.slot=3;
        f.imageInputs.emplace().marketOrientation=0;
        c.terrain->at(roadTarget)=c.resourceGrowth->surface.terrain[roadTarget]=0x88;
        c.terrainOwners->at(roadTarget)=c.resourceGrowth->owners[roadTarget]=c.irrigation->owners[roadTarget]=3;
        const auto art=c.resourceGrowth->surface.image[roadTarget];
        roadRefuses(c,6,6,RoadRefusal::NotPlain,"cannot pave beside the market aisle");
        f.y=3;
        need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None&&*c.treasury==98&&
             c.terrain->at(roadTarget)==0xc8&&c.movement->cells[roadTarget]==4&&
             c.terrainOwners->at(roadTarget)==3&&c.resourceGrowth->surface.image[roadTarget]==art,
             "repair preserves market ownership and art at the road price");++roadChecks;
        roadRefuses(c,6,6,RoadRefusal::NotPlain,"repaired aisle cannot be charged twice");
    }
    {auto c=roadCity();c.resourceGrowth->surface.image[roadTarget]=0;c.irrigation->image[roadTarget]=0;
     need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None&&
          c.resourceGrowth->surface.image[roadTarget]==0xC100,"fresh road art overwrites a zero image");++roadChecks;}
    {auto c=roadCity();c.buildingModels->clear();roadRefuses(c,6,6,RoadRefusal::MissingContext,"missing model 22");}
    roadRefuses(roadCity(),0,6,RoadRefusal::OutsideMap,"map edge");
    roadRefuses(roadCity(),19,6,RoadRefusal::OutsideMap,"far map edge");
    {auto c=roadCity();c.terrain->at(roadTarget)=c.resourceGrowth->surface.terrain[roadTarget]=0x88;
     roadRefuses(c,6,6,RoadRefusal::NotPlain,"owned building ground");}
    {auto c=roadCity();c.terrain->at(roadTarget)=c.resourceGrowth->surface.terrain[roadTarget]=0x81;
     roadRefuses(c,6,6,RoadRefusal::NotPlain,"tree is not plain");}
    {auto c=roadCity();c.terrainOwners->at(roadTarget)=3;roadRefuses(c,6,6,RoadRefusal::NotPlain,"nonzero owner");}
    {auto c=roadCity();c.movement->cells[roadTarget]=0;roadRefuses(c,6,6,RoadRefusal::NotPlain,"blocked movement");}
    {auto c=roadCity();c.terrain->at(roadTarget+1)=0x880;roadRefuses(c,6,6,RoadRefusal::WaterOrWall,"adjacent water");}
    {auto c=roadCity();c.resourceGrowth->surface.gBEBF3A[roadTarget+228]=2;
     roadRefuses(c,6,6,RoadRefusal::Elevation,"non-flat neighbour");}
    {auto c=roadCity();c.terrain->at(roadNeighbour)=c.resourceGrowth->surface.terrain[roadNeighbour]=0x80;
     c.movement->cells[roadNeighbour]=0x10;c.roadEndpoints.reset();
     need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None&&
          c.terrain->at(roadTarget)==0xc0&&c.movement->cells[roadTarget]==4&&*c.treasury==98,
          "isolated road is accepted without an existing road or endpoint");++roadChecks;}
    {auto c=roadCity();const auto before=c;
     need(originalPlayerPlaceRoad(c,6,6,[](const OriginalTerrainState&,size_t)->OriginalPlayerRoadArt{return {};})==
          RoadRefusal::Ground&&roadSame(c,before),"unresolved road art refuses atomically");++roadChecks;}
    {auto c=roadCity();
     need(originalPlayerPlaceRoad(c,6,6,[](const OriginalTerrainState&,size_t)->OriginalPlayerRoadArt{
         return {std::nullopt,true};})==RoadRefusal::Ground,
         "the new road itself may not decline its art");++roadChecks;}
    {auto c=roadCity();
     const size_t wall=size_t(roadCrop)+7+7*228; // diagonally adjacent wall-road
     c.terrain->at(wall)=c.resourceGrowth->surface.terrain[wall]=0x100000C8;
     c.movement->cells[wall]=4;const uint32_t wallImage=c.resourceGrowth->surface.image[wall];
     need(originalPlayerPlaceRoad(c,6,6,[&](const OriginalTerrainState&,size_t cell)->OriginalPlayerRoadArt{
         if(cell==roadTarget)return {0xC100u,false};
         if(cell==wall)return {std::nullopt,true}; // 53ECB2 determinate no-write
         return {0xC101u,false};})==RoadRefusal::None&&
         c.resourceGrowth->surface.image[wall]==wallImage&&c.irrigation->image[wall]==wallImage&&
         c.resourceGrowth->surface.image[roadTarget]==0xC100&&*c.treasury==98,
         "a gated neighbour road keeps its art instead of refusing");++roadChecks;}
    {auto c=roadCity();c.treasury=-2000;roadRefuses(c,6,6,RoadRefusal::Funds,"debt floor refuses road");}
    {auto c=roadCity();c.treasury=-1999;
     need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None&&*c.treasury==-2001,
          "one admitted road crosses the debt floor");++roadChecks;}
    need(originalPlayerConstructionFunds(26)&&originalPlayerConstructionFunds(-1999)&&!originalPlayerConstructionFunds(-2000),"construction checks pre-action debt");
    {auto c=roadCity();c.treasury=26;
     need(originalPlayerConstructionFunds(*c.treasury)&&originalPlayerBuildingCharge(c,32)&&*c.treasury==-6,"tower charge from 26 enters debt");
     c.treasury=26;need(originalPlayerConstructionFunds(*c.treasury)&&originalPlayerBuildingCharge(c,140)&&*c.treasury==-114,"station charge from 26 enters debt");}
    need(originalPlayerEmissaryFunds(26,100)&&originalPlayerEmissaryFunds(-1899,100)&&!originalPlayerEmissaryFunds(-1900,100),"emissary checks remaining credit strictly");
    unsigned demolishChecks=0;
    {
        auto c=roadCity();
        c.buildingModels->emplace(23,std::array<int32_t,13>{2});
        c.buildings.emplace();c.buildingInputs.emplace();c.buildingLinks.emplace();
        c.houses.emplace();c.disasters.emplace();c.populationTotal=10;c.populationPeak=10;
        const auto groundArt=[](const OriginalTerrainState&,size_t)->std::optional<uint32_t>{return 0xA001u;};
        // 1. Demolish garden
        const size_t gardenCell=size_t(roadCrop)+8+8*228;
        c.terrain->at(gardenCell)=c.resourceGrowth->surface.terrain[gardenCell]=0xA0;
        c.movement->cells[gardenCell]=0x10;
        auto dr=originalPlayerDemolishCell(c,8,8,groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::None&&dr.clearedCells==1&&
             c.terrain->at(gardenCell)==0x80&&c.resourceGrowth->surface.image[gardenCell]==0xA001u&&*c.treasury==98,
             "demolish clears unowned garden and charges model 23");++demolishChecks;
        // 2. Demolish ordinary road & refuse endpoint road
        need(originalPlayerPlaceRoad(c,6,6,roadArt)==RoadRefusal::None,"place road before demolish");
        const int32_t treasuryBeforeRoadDemolish=*c.treasury;
        dr=originalPlayerDemolishCell(c,6,6,groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::None&&dr.clearedCells==1&&
             c.terrain->at(roadTarget)==0x80&&c.movement->cells[roadTarget]==0x10&&
             *c.treasury==treasuryBeforeRoadDemolish-2,"demolish clears ordinary road and restores movement");++demolishChecks;
        const size_t epCell=size_t(roadCrop)+uint16_t(c.roadEndpoints->at(0))+228u*uint16_t(c.roadEndpoints->at(1));
        c.terrain->at(epCell)=c.resourceGrowth->surface.terrain[epCell]=0xC0;
        const int endpointX=c.roadEndpoints->at(0),endpointY=c.roadEndpoints->at(1);
        const auto endpointPreview=planCityDemolition(c,endpointX,endpointY,endpointX,endpointY);
        need(endpointPreview.targets.empty()&&endpointPreview.protectedCells.size()==1&&endpointPreview.estimate==0,
             "preview refuses scenario endpoint road without a fee");++demolishChecks;
        dr=originalPlayerDemolishCell(c,uint16_t(c.roadEndpoints->at(0)),uint16_t(c.roadEndpoints->at(1)),groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::EndpointRoad,"demolish refuses scenario endpoint road");++demolishChecks;
        // 3. Demolish roadblock restores road 0xC0
        const size_t rbCell=size_t(roadCrop)+5+6*228;
        c.terrain->at(rbCell)=c.resourceGrowth->surface.terrain[rbCell]=0x48;
        c.terrainOwners->at(rbCell)=c.resourceGrowth->owners[rbCell]=c.irrigation->owners[rbCell]=42;
        OriginalBuildingFootprint rb;rb.slot=42;rb.type=126;rb.x=5;rb.y=6;rb.size=1;
        OriginalBuildingUpdateInputs rbi;rbi.identity=42;rbi.alive=3;
        c.buildings->emplace(42,rb);c.buildingInputs->emplace(42,rbi);
        dr=originalPlayerDemolishCell(c,5,6,groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::None&&dr.clearedCells==1&&dr.retiredSlots.size()==1&&
             dr.retiredSlots[0]==42&&c.buildingInputs->at(42).alive==0&&c.terrain->at(rbCell)==0xC0&&
             c.terrainOwners->at(rbCell)==0&&c.movement->cells[rbCell]==4,"demolish roadblock restores road");++demolishChecks;
        // 4. Demolish occupied 2x2 house deducts population and clears 4 cells
        need(originalPlayerBuildingDryFootprint(c,10,10,55,777,2),"place house footprint");
        OriginalBuildingFootprint hf;hf.slot=55;hf.type=3;hf.x=10;hf.y=10;hf.size=2;
        OriginalBuildingUpdateInputs hi;hi.identity=55;hi.alive=3;hi.residents=6;hi.houseInUse=1;
        c.buildings->emplace(55,hf);c.buildingInputs->emplace(55,hi);(*c.houses)[55];
        const int32_t treasuryBeforeHouse=*c.treasury;
        dr=originalPlayerDemolishCell(c,10,10,groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::None&&dr.clearedCells==4&&
             c.buildingInputs->at(55).alive==0&&*c.populationTotal==4&&!c.houses->count(55)&&
             *c.treasury==treasuryBeforeHouse-8,"demolish house clears 4 cells and deducts residents");++demolishChecks;
        // 5. Demolish refuses monument
        need(originalPlayerBuildingDryFootprint(c,13,13,60,888,1),"place monument cell");
        OriginalBuildingFootprint mf;mf.slot=60;mf.type=82;mf.x=13;mf.y=13;mf.size=1;
        OriginalBuildingUpdateInputs mi;mi.identity=60;mi.alive=3;
        c.buildings->emplace(60,mf);c.buildingInputs->emplace(60,mi);
        const auto monumentPreview=planCityDemolition(c,13,13,13,13);
        need(monumentPreview.targets.empty()&&monumentPreview.protectedCells.size()==1&&monumentPreview.estimate==0,
             "preview refuses monument without a fee");++demolishChecks;
        dr=originalPlayerDemolishCell(c,13,13,groundArt,roadArt);
        need(dr.refusal==OriginalPlayerDemolishRefusal::Indestructible&&c.buildingInputs->at(60).alive==3,
             "demolish refuses monument");++demolishChecks;
        // Synthetic market with a root plot and a separate child shop plot.
        for(const auto& [slot,type,x]:std::array<std::array<int,3>,2>{{{71,59,15},{72,66,16}}}){
            need(originalPlayerBuildingDryFootprint(c,x,15,slot,777,1),"place market test cell");
            OriginalBuildingFootprint f;f.slot=slot;f.type=type;f.x=x;f.y=15;f.size=1;
            OriginalBuildingUpdateInputs in;in.alive=3;
            if(slot==72)in.parentSlot=71;
            c.buildings->emplace(slot,f);c.buildingInputs->emplace(slot,in);
        }
        const int beforeMarket=*c.treasury;
        const auto fromShop=planCityDemolition(c,16,15,16,15);
        const auto acrossMarket=planCityDemolition(c,15,15,17,15);
        need(fromShop.targets.size()==1&&acrossMarket.targets.size()==1&&
            fromShop.affected==acrossMarket.affected&&fromShop.affected.size()==2&&
            fromShop.estimate==4&&acrossMarket.estimate==4&&fromShop.includesMarket&&acrossMarket.includesMarket&&
            acrossMarket.protectedCells.empty()&&*c.treasury==beforeMarket,
            "a child previews the whole market and empty land does not count");++demolishChecks;
        const auto market=originalPlayerDemolishCell(c,16,15,groundArt,roadArt);
        need(market.refusal==OriginalPlayerDemolishRefusal::None&&market.clearedCells==2&&
            market.retiredSlots==std::vector<size_t>({71,72})&&beforeMarket-*c.treasury==fromShop.estimate,
            "market demolition matches the preview impact and debit");++demolishChecks;
    }
    std::cout<<"{\"passed\":true,\"construction_ledger_checks\":4,\"footprint_checks\":10,\"identity_checks\":1,"
               "\"placement_weight_checks\":4,\"tree_clear_checks\":"<<clearChecks<<",\"road_checks\":"<<roadChecks<<
               ",\"demolish_checks\":"<<demolishChecks<<"}\n";
}
