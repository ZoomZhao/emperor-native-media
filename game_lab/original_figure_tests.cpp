#include "original_building_scene.hpp"
#include "original_figure_update.hpp"
#include "original_player_building.hpp"
#include "original_scene_timeline.hpp"
#include "original_world_checkpoint_test_fixture.hpp"
#include "original_pak.hpp"
#include "app/map_surface.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <tuple>
#include <unistd.h>
using namespace game_lab;
namespace {
size_t checks=0;
std::vector<unsigned> timelineHorizons{1,83,84,100,150,178,192,200,300,500,1000};
std::vector<bool> timelineAudio{false,true};
bool combinedMode=false;
std::optional<OriginalCityClocks> combinedClocks;
std::optional<uint32_t> farmerWallClock;
std::optional<uint32_t> combinedCrt;
const std::vector<unsigned> combinedHorizons{1,20,22,40,51,77,83,100,120,153,180,200};
void need(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
void watchMeleeHitTest(){
    OriginalFigureUpdateContext c;c.services.emplace();c.soundEffectsEnabled=false;
    c.models[29]={};c.models[29][1]=25;c.models[29][2]=6;c.models[29][3]=1;
    c.models[15]={};c.models[15][1]=10;c.models[15][2]=5;c.models[15][3]=1;
    OriginalFigure guard;guard.type=29;guard.alive=1;guard.action=5;guard.counter=9;
    OriginalFigure bandit;bandit.type=15;bandit.alive=1;bandit.action=5;bandit.counter=7;bandit.flags120=2;
    bandit.damage=4;
    need(originalFigureMeleeHit(guard,bandit,c)&&bandit.damage==10&&bandit.action==5&&bandit.counter==7,
         "watch hit leaves equal health alive");
    need(originalFigureMeleeHit(guard,bandit,c)&&bandit.damage==16&&bandit.action==4&&bandit.counter==0&&bandit.flags120==18,
         "watch lethal hit sets death flag and resets death counter");
    guard.damage=20;
    need(originalFigureMeleeHit(bandit,guard,c)&&guard.damage==25&&guard.action==5,
         "bandit hit uses its model attack and guard defense");
    need(originalFigureMeleeHit(bandit,guard,c)&&guard.damage==30&&guard.action==4&&guard.counter==0,
         "bandit lethal hit resets guard death counter");
    guard.damage=0x7fffffffu;guard.action=5;
    need(originalFigureMeleeHit(bandit,guard,c)&&guard.damage==0x80000004u&&guard.action==5,
         "damage wraps and death comparison is signed");
    bandit.formation=1;const auto before=guard.damage;
    need(!originalFigureMeleeHit(bandit,guard,c)&&guard.damage==before,"unbound formation refuses atomically");
    bandit.formation=0;c.models[15][2]=INT32_MIN;
    need(!originalFigureMeleeHit(bandit,guard,c)&&guard.damage==before,"missing model column refuses atomically");
}
OriginalCombinedProcessInputs combinedTestProcess(){
    OriginalCombinedProcessInputs p;p.cityClocks=combinedClocks;
    p.randomHistory=OriginalFigureRandomHistory{{},0,0};p.eventGate17=0;
    p.cityMode=0;p.schedulerGate16=0;p.eventSlots=std::array<uint32_t,8>{};p.eventProgress=0;
    p.managerGate8=0;p.wildlifeCounter=0;p.wildlifePeriod=30;p.wildlifePause=0;p.wildlifeMode=1;
    p.shortageNotice=false;p.unemploymentNotice=false;p.serviceCoverage=std::array<int32_t,11>{};
    p.religionBonusEnabled=false;p.religionPreviousRating=0;p.religionSelected=-1;p.highestEverBuildingSlot=0;
    p.migrantSpacing=0;p.scenarioFigurePlacementCheck=false;p.producerTail=std::array<int32_t,6>{};p.staffedProducerTail=std::array<int32_t,6>{};
    p.forceHouseEvolution=false;p.alternateMode=false;p.effectDecayCounter=0;
    p.wallClock=farmerWallClock;p.effectPlacementCulled=false;p.visualEffectCount=0;p.previousHealthRating=0;
    p.crtRandom=combinedCrt;
    p.soundEffectsEnabled=false;p.buildingEditMode=false;p.annualDemandResponseMode=2;
    p.cropDispatchModel=std::array<int32_t,14>{5,3,4,2,3,2,10,6,8,4,3,4,50,8};p.cropDispatchRadius=std::array<int32_t,2>{3,3};return p;
}
void marketPickupOddRoomTest(){
    OriginalFigureUpdateContext c;c.buildings.emplace();c.goods.emplace();c.goods->policies.resize(3);
    c.goods->policies[2].limit[28]=800;c.goods->warehouse[4]=400;c.goods->warehouse[5]=400;
    OriginalFigureBuildingLink market;market.type=59;market.marketFoodPolicy=3;market.marketFoodGrade=1;market.storagePolicy=2;
    market.marketStorage=std::vector<OriginalStorageCompartment>{{28,281,800}};c.buildings->emplace(32,market);
    OriginalFigureBuildingLink source;source.type=53;source.storagePolicy=0;
    source.storage=std::vector<OriginalStorageCompartment>{{4,400,400},{5,400,400}};c.buildings->emplace(31,source);
    c.stallParents[33]=32;c.services.emplace();c.services->allocationSerial=1;c.speechCounters.emplace();c.speechCounts.emplace();
    c.speechCounts->at(260)=1;c.marketClockReads=std::vector<uint32_t>{1,2,3,4};c.cellHeads.assign(51984,0);
    OriginalFigure buyer;buyer.slot=10;buyer.owner=33;buyer.delivery=31;buyer.cell=1000;buyer.type=24;buyer.alive=1;
    buyer.threatDistance=buyer.herdTarget=buyer.herdDistance=UINT32_MAX;c.figures[10]=buyer;c.cellHeads[1000]=10;
    c.freeSlots={1,2,3,4};for(size_t n:c.freeSlots)c.figures[n]=OriginalFigure{};
    for(int floor:{1,2})for(CityStockpiles holds:{CityStockpiles{true,false},CityStockpiles{false,true},CityStockpiles{true,true}}){
        auto trial=c;auto testBuyer=buyer;trial.foodStockpiles=holds;
        auto& m=trial.buildings->at(32);m.marketFoodGrade=floor;
        auto& mill=trial.buildings->at(31);mill.alive=1;
        const bool canBuy=floor==1&&holds[0]!=holds[1];
        const auto result=originalFigureMarketFoodPickup(testBuyer,trial);
        need(result==(canBuy?OriginalMarketPickup::Completed:OriginalMarketPickup::Unsupported)&&
            testBuyer.marketPickupAmounts[0]==(canBuy?400:0)&&trial.marketClockCursor==(canBuy?4u:0u)&&
            mill.storage->at(0).amount==(canBuy&&!holds[0]?0u:400u)&&mill.storage->at(1).amount==(canBuy&&!holds[1]?0u:400u)&&
            trial.goods->warehouse[4]==mill.storage->at(0).amount&&trial.goods->warehouse[5]==mill.storage->at(1).amount&&
            (!canBuy||trial.figures.at(1).subtype==1),"rank and debit only released food; never combine held stock");
    }
    {auto trial=c;auto testBuyer=buyer;
     auto& m=trial.buildings->at(32);m.marketFoodGrade=2;m.marketStorage->at(0).amount=0;
     auto& mill=trial.buildings->at(31);mill.alive=1;
     mill.storage->at(0).amount=trial.goods->warehouse[4]=100;
     mill.storage->at(1).amount=trial.goods->warehouse[5]=99;
     auto refused=[&]{
        need(originalFigureMarketFoodPickup(testBuyer,trial)==OriginalMarketPickup::Unsupported&&
             !testBuyer.marketPickupCount&&!trial.allocationCount&&!trial.marketClockCursor&&
             trial.goods->warehouse[4]==100&&mill.storage->at(0).amount==100,"floor refusal must not consume food or buyer");
     };
     refused();mill.storage->at(1).amount=trial.goods->warehouse[5]=100;
     m.marketFoodGrade=3;refused();m.marketFoodGrade=2;
     trial.buildings->emplace(34,mill);refused();
     auto& empty=trial.buildings->at(34);empty.storage->clear();
     need(!originalPotentialFoodMill(empty),"an empty second mill cannot outrank a stocked one");
     mill.storage->push_back({8,100,400});refused();mill.storage->pop_back();
     m.marketFoodPolicy=1;refused();m.marketFoodPolicy=3;
     need(originalFigureMarketFoodPickup(testBuyer,trial)==OriginalMarketPickup::Completed&&
          testBuyer.marketPickupAmounts[0]==200&&trial.figures.at(1).subtype==2&&trial.figures.at(2).subtype==2&&
          !trial.goods->warehouse[4]&&!trial.goods->warehouse[5],"first feasible grade two even below one-third preference");}
    for(int desired:{1,2})for(bool mixed:{false,true}){
     auto trial=c;auto testBuyer=buyer;auto& m=trial.buildings->at(32);
     m.marketFoodPolicy=desired;m.marketStorage->at(0).amount=400;
     auto& mill=trial.buildings->at(31);mill.alive=1;
     if(!mixed)mill.storage->at(1).amount=trial.goods->warehouse[5]=0;
     unsigned grade=mixed&&desired==2?2:1;
     need(originalFigureMarketFoodPickup(testBuyer,trial)==OriginalMarketPickup::Completed&&
          testBuyer.marketPickupAmounts[0]==400&&trial.figures.at(1).subtype==grade&&trial.figures.at(4).subtype==grade&&
          trial.goods->warehouse[4]==(grade==2?200u:0u)&&trial.goods->warehouse[5]==(mixed?(grade==2?200u:400u):0u),
          "cap restricts higher grades without requiring unavailable varieties");}
    {auto trial=c;auto testBuyer=buyer;trial.buildings->at(32).marketFoodGrade=3;
     auto& mill=trial.buildings->at(31);mill.alive=1;mill.storage->push_back({7,100,400});trial.goods->warehouse[7]=100;
     need(originalFigureMarketFoodPickup(testBuyer,trial)==OriginalMarketPickup::Completed&&
          testBuyer.marketPickupAmounts[0]==300&&trial.figures.at(3).subtype==3,"three varieties meet grade three");}
    {auto extra=c;auto twoBuyer=buyer;
     extra.buildings->at(31).storage->push_back({7,50,400});extra.goods->warehouse[7]=50;
     need(originalFigureMarketFoodPickup(twoBuyer,extra)==OriginalMarketPickup::Completed&&
          twoBuyer.marketPickupAmounts[0]==400&&extra.figures.at(1).subtype==2&&extra.figures.at(4).subtype==2&&
          extra.buildings->at(31).storage->at(2).amount==50&&extra.goods->warehouse[7]==50,
          "two selected foods retain grade two when a third is below the grade-three threshold");
     auto higher=c;auto higherBuyer=buyer;higher.buildings->at(31).storage->push_back({7,100,400});
     higher.goods->warehouse[7]=100;
     need(originalFigureMarketFoodPickup(higherBuyer,higher)==OriginalMarketPickup::Completed&&
          higherBuyer.marketPickupAmounts[0]==300&&higher.figures.at(3).subtype==3&&
          higher.buildings->at(32).marketPendingFoods==((1<<4)|(1<<5)|(1<<7))&&
          higher.goods->warehouse[4]==300&&higher.goods->warehouse[5]==300&&higher.goods->warehouse[7]==0,
          "third food above the grade-three threshold supplies an equal 100-unit share");}
    {auto single=c;auto oneBuyer=buyer;
     single.buildings->at(32).marketStorage->at(0).amount=0;
     single.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{5,100,400}};
     single.goods->warehouse[5]=100;single.marketClockReads=std::vector<uint32_t>{1};
     need(originalFigureMarketFoodPickup(oneBuyer,single)==OriginalMarketPickup::Completed&&
          oneBuyer.marketPickupAmounts[0]==100&&single.goods->warehouse[5]==0&&
          single.buildings->at(32).marketPendingFoods==(1<<5)&&!single.buildings->at(32).marketServedFoods&&
          single.buildings->at(31).storage->at(0).amount==0&&single.allocationCount==1&&single.figures.at(1).subtype==1,
          "single 100-unit millet stock produces one food companion");}
    {auto two=c;auto buyer2=buyer;two.buildings->at(32).marketStorage->at(0).amount=0;
     two.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{5,100,400},{7,100,400}};
     two.goods->warehouse[5]=two.goods->warehouse[7]=100;two.marketClockReads=std::vector<uint32_t>{1};
     need(originalFigureMarketFoodPickup(buyer2,two)==OriginalMarketPickup::Completed&&buyer2.marketPickupAmounts[0]==100&&
          two.figures.at(1).subtype==1&&two.goods->warehouse[5]==0&&two.goods->warehouse[7]==100,
          "two 100-unit foods at room800 select grade one and the first food");}
    {auto mixed=c;auto buyerMixed=buyer;mixed.buildings->at(32).marketStorage->at(0).amount=0;
     mixed.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{5,400,400},{5,100,400},{7,100,400}};
     mixed.goods->warehouse[5]=500;mixed.goods->warehouse[7]=100;mixed.marketClockReads=std::vector<uint32_t>{1,2,3,4,5};
     mixed.freeSlots={1,2,3,4,5};mixed.figures[5]=OriginalFigure{};
     need(originalFigureMarketFoodPickup(buyerMixed,mixed)==OriginalMarketPickup::Completed&&buyerMixed.marketPickupAmounts[0]==500&&
          mixed.allocationCount==5&&mixed.figures.at(1).subtype==1&&mixed.goods->warehouse[5]==0&&mixed.goods->warehouse[7]==100,
          "500 millet and 100 wheat at room800 select five grade-one millet loads");}
    {auto single=c;auto buyerSingle=buyer;single.buildings->at(32).marketStorage->at(0).amount=0;
     single.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{5,400,400},{5,100,400}};
     single.goods->warehouse[5]=500;single.marketClockReads=std::vector<uint32_t>{1,2,3,4,5};
     single.freeSlots={1,2,3,4,5};single.figures[5]=OriginalFigure{};
     need(originalFigureMarketFoodPickup(buyerSingle,single)==OriginalMarketPickup::Completed&&buyerSingle.marketPickupAmounts[0]==500&&
          single.allocationCount==5&&single.figures.at(1).subtype==1&&single.goods->warehouse[5]==0,
          "single 500-unit food stock yields five grade-one loads");}
    {auto three=c;auto buyer3=buyer;three.buildings->at(32).marketStorage->at(0).amount=0;
     three.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{1,100,400},{5,100,400},{7,100,400}};
     three.goods->warehouse[1]=three.goods->warehouse[5]=three.goods->warehouse[7]=100;three.marketClockReads=std::vector<uint32_t>{1,2,3};
     need(originalFigureMarketFoodPickup(buyer3,three)==OriginalMarketPickup::Completed&&buyer3.marketPickupAmounts[0]==300&&
          three.figures.at(1).subtype==3&&three.goods->warehouse[1]==0&&three.goods->warehouse[5]==0&&three.goods->warehouse[7]==0,
          "three 100-unit foods at room800 select grade three");}
    {auto three=c;auto threeBuyer=buyer;
     three.buildings->at(32).marketStorage->at(0).amount=0;
     three.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{1,200,400},{5,200,400},{7,200,400}};
     three.goods->warehouse[1]=three.goods->warehouse[5]=three.goods->warehouse[7]=200;
     three.marketClockReads=std::vector<uint32_t>{1,2,3,4,5,6};three.freeSlots={1,2,3,4,5,6};
     for(size_t n:three.freeSlots)three.figures[n]=OriginalFigure{};
     need(originalFigureMarketFoodPickup(threeBuyer,three)==OriginalMarketPickup::Completed&&
          threeBuyer.marketPickupAmounts[0]==600&&three.allocationCount==6&&three.figures.at(1).subtype==3&&
          three.goods->warehouse[1]==0&&three.goods->warehouse[5]==0&&three.goods->warehouse[7]==0,
          "three 200-unit foods create six grade-three companions");}
    {auto four=c;auto fourBuyer=buyer;
     four.buildings->at(32).type=60;four.buildings->at(32).marketFoodPolicy=5;
     four.buildings->at(32).marketStorage->at(0).amount=0;
     four.buildings->at(31).storage=std::vector<OriginalStorageCompartment>{{1,100,400},{2,100,400},{5,100,400},{7,100,400}};
     for(unsigned r:{1u,2u,5u,7u})four.goods->warehouse[r]=100;
     four.marketClockReads=std::vector<uint32_t>{1,2,3,4};
     {auto toppings=four;auto untouched=fourBuyer;toppings.buildings->at(31).storage->push_back({8,100,400});
      need(originalFigureMarketFoodPickup(untouched,toppings)==OriginalMarketPickup::Unsupported,
           "unmodeled food-eight topping retains refusal");}
     {auto surplus=four;auto abundantBuyer=fourBuyer;
      surplus.buildings->at(31).storage->push_back({5,400,400});surplus.goods->warehouse[5]+=400;
      need(originalFigureMarketFoodPickup(abundantBuyer,surplus)==OriginalMarketPickup::Completed&&
           abundantBuyer.marketPickupAmounts[0]==400&&surplus.figures.at(4).subtype==4&&surplus.goods->warehouse[5]==400,
           "a surplus of millet preserves the four basic food shares");}
     need(originalFigureMarketFoodPickup(fourBuyer,four)==OriginalMarketPickup::Completed&&
          fourBuyer.marketPickupAmounts[0]==400&&four.allocationCount==4&&four.figures.at(1).subtype==4&&
          four.goods->warehouse[1]==0&&four.goods->warehouse[2]==0&&four.goods->warehouse[5]==0&&four.goods->warehouse[7]==0,
          "grand market buys four distinct foods at grade four");}
    need(originalFigureMarketFoodPickup(buyer,c)==OriginalMarketPickup::Completed&&c.marketClockCursor==4&&
        buyer.marketPickupAmounts[0]==400&&buyer.marketPickupSources[0]==31&&buyer.marketPickupCount==1&&
        c.buildings->at(31).storage->at(0).amount==200&&c.buildings->at(31).storage->at(1).amount==200&&
        c.goods->warehouse[4]==200&&c.goods->warehouse[5]==200&&c.allocationCount==4,
        "five-load room selects two 200-unit foods and creates four companions");
}
void stockpileExportsTest(){
    for(unsigned r:{4u,5u,19u,22u,23u,24u,25u})for(unsigned type:{56u,58u}){
        OriginalFigureUpdateContext c;c.buildings.emplace();c.goods.emplace();
        c.services.emplace();c.services->traderLedgers.emplace();c.tradeBridge.emplace();
        auto& t=*c.tradeBridge;t.noGodPriceEffects=true;
        auto& p=t.partners[1];p.kind=1;p.enabled=1;p.buys[0]=r;p.quota[r]=12;
        p.basePrice[r]=40;p.price[r]=p.previousPrice[r]=30;
        c.goods->policies.resize(1);auto& policy=c.goods->policies[0];
        policy.trade[r]=7;policy.limit[r]=400;c.goods->trade7[r]=200;
        c.buildingEmployment[type]=10;auto& b=(*c.buildings)[7];
        b.type=type;b.alive=1;b.workers=10;b.traderFaction=1;b.storagePolicy=0;
        b.storage=std::vector<OriginalStorageCompartment>{{r,200,400}};
        OriginalFigure f;f.faction=1;f.delivery=7;f.traderLedgerIndex=3;
        auto& ledger=c.services->traderLedgers->at(3);
        need(originalTraderExportCandidates(f,c)==true,"stocked export is initially eligible");
        auto& orders=r<=5?c.foodStockpiles:c.stockpiles;
        const auto index=r<=5?cityFoodStockpileIndex(r):cityStockpileIndex(r);
        const auto bit=cityFinishedHoldBit(r);
        if(bit)c.finishedHolds=bit;
        else if(r==24)c.silkStockpiled=true;else orders.at(index.value())=true;
        if(bit){
            need(!cityStockpiled(c,14)&&!cityStockpiled(c,11)&&!cityStockpiled(c,13)&&!cityStockpiled(c,UINT32_MAX),
                 "finished holds never freeze raw lacquer, bronze, tea or unknown resources");
            auto incoming=c;auto purchasing=f;
            incoming.traderStationGoodsHypothesis=true;
            incoming.tradeBridge->partners[1].sells[0]=r;
            incoming.goods->policies[0].trade[r]=5;incoming.goods->trade7[r]=0;
            incoming.buildings->at(7).storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
            need(originalTraderImportCandidates(purchasing,incoming)==true&&originalTraderStationPurchase(purchasing,incoming)&&
                 incoming.goods->trade5[r]==100&&incoming.tradeBridge->importExpense==30&&
                 incoming.tradeBridge->partners[1].quotaUsed[r]==1&&cityStockpiled(incoming,r),
                 "a finished hold permits paid imports and charges one quota at the station or quay");
        }
        need(cityStockpiled(c,r)&&!cityStockpiled(c,12),"the silk hold does not reserve its raw input");
        const auto cursor=policy.tradeCursor;
        need(originalTraderExportCandidates(f,c)==false&&!originalTraderStationSale(f,c)&&
            !p.quotaUsed[r]&&!t.partners[0].quotaUsed[r]&&!t.changed&&!t.exportIncome&&!f.traderSold&&
            !ledger.sold&&!ledger.income&&policy.tradeCursor==cursor&&c.goods->trade7[r]==200&&
            b.storage->front().amount==200,"stockpile prevents both sale and candidate without side effects");
        if(bit)c.finishedHolds=cityFinishedHoldMask^bit;
        else if(r==24){c.silkStockpiled=false;orders={true,true};}
        else {orders.at(index.value())=false;orders.at(1-index.value())=true;c.silkStockpiled=true;}
        need(originalTraderExportCandidates(f,c)==true&&originalTraderStationSale(f,c)&&
            p.quotaUsed[r]==1&&t.partners[0].quotaUsed[r]==1&&t.exportIncome==30&&ledger.soldGoods[r]==1&&
            f.traderSold==1&&c.goods->trade7[r]==100&&b.storage->front().amount==100,
            "lifting one hold restores sale while another commodity remains held");
    }
}
void marketGoodsPickupTest(){
    stockpileExportsTest();
    need(originalFigureCropInSeason(28,3)==true&&originalFigureCropInSeason(28,5)==false&&
         originalFigureCropInSeason(28,6)==true&&originalFigureCropInSeason(28,8)==false,
         "mulberry has two half-open growing intervals");
  for(const unsigned marketType:{59u,60u}) for(const unsigned resource:{19u,22u,23u,24u,25u}){
    const unsigned category=resource==23?4:resource==22?5:resource==24?3:resource==25?2:1;
    OriginalFigureUpdateContext c;c.buildings.emplace();c.goods.emplace();c.goods->policies.resize(3);
    c.goods->policies[2].limit[resource]=800;c.goods->warehouse[resource]=250;
    OriginalFigureBuildingLink market;market.type=marketType;market.storagePolicy=2;
    market.marketStorage=std::vector<OriginalStorageCompartment>{{resource,100,400}};c.buildings->emplace(32,market);
    OriginalFigureBuildingLink stall;stall.type=resource==23?64:resource==22?68:resource==24?69:resource==25?65:67;c.buildings->emplace(33,stall);
    OriginalFigureBuildingLink source;source.type=54;source.storagePolicy=0;
    source.storage=std::vector<OriginalStorageCompartment>{{resource,250,400}};c.buildings->emplace(31,source);
    c.stallParents[33]=32;c.services.emplace();c.services->allocationSerial=1;c.speechCounters.emplace();c.speechCounts.emplace();
    c.speechCounts->at(260)=1;c.marketClockReads=std::vector<uint32_t>{1,2};c.cellHeads.assign(51984,0);
    OriginalFigure buyer;buyer.slot=10;buyer.owner=33;buyer.delivery=31;buyer.cell=1000;buyer.type=24;buyer.alive=1;buyer.threat=category;
    buyer.threatDistance=buyer.herdTarget=buyer.herdDistance=UINT32_MAX;c.figures[10]=buyer;c.cellHeads[1000]=10;
    c.freeSlots={1,2,3};for(size_t n:c.freeSlots)c.figures[n]=OriginalFigure{};
    const auto bit=cityFinishedHoldBit(resource);
    if(auto index=cityStockpileIndex(resource);index||resource==24||bit){
        if(bit)c.finishedHolds=bit;else if(index)c.stockpiles[*index]=true;else c.silkStockpiled=true;
        for(unsigned type:{54u,56u,58u}){
            auto atSource=c;auto travelling=buyer;atSource.buildings->at(31).type=type;
            need(originalFigureMarketGoodsPickup(travelling,atSource)==OriginalMarketPickup::Completed&&
                !travelling.marketPickupAmounts[0]&&!atSource.marketClockCursor&&!atSource.allocationCount&&
                atSource.buildings->at(31).storage->front().amount==250&&atSource.goods->warehouse[resource]==250,
                "already dispatched buyer returns empty from held commodity without a debit");
        }
        if(bit)c.finishedHolds=cityFinishedHoldMask^bit;
        else if(index){c.stockpiles[*index]=false;c.stockpiles[1-*index]=true;c.silkStockpiled=true;}
        else {c.silkStockpiled=false;c.stockpiles={true,true};}
    }
    for(unsigned mode:{5u,7u,8u}){
        auto station=c;auto stationBuyer=buyer;
        station.buildings->at(31).type=58;
        station.goods->policies[0].trade[resource]=uint8_t(mode);
        station.goods->trade5[resource]=mode==5?250:0;
        station.goods->trade7[resource]=mode==7?250:0;
        need(originalFigureMarketGoodsPickup(stationBuyer,station)==OriginalMarketPickup::Completed&&
             stationBuyer.marketPickupAmounts[0]==200&&station.buildings->at(31).storage->at(0).amount==50&&
             station.goods->trade5[resource]==(mode==5?50:0)&&station.goods->trade7[resource]==(mode==7?50:0)&&
             station.goods->warehouse[resource]==250&&station.allocationCount==2,
             "nonfood market pickup takes stock from a station and debits only its active trade pool");
    }
    need(originalFigureMarketGoodsPickup(buyer,c)==OriginalMarketPickup::Completed&&c.marketClockCursor==2&&
        buyer.marketPickupAmounts[0]==200&&buyer.marketPickupSources[0]==31&&buyer.marketPickupCount==1&&
        c.buildings->at(31).storage->at(0).amount==50&&c.goods->warehouse[resource]==50&&c.allocationCount==2&&
        c.figures.at(1).resource==resource&&c.figures.at(2).leaderLink==1,
        "goods stall takes bounded warehouse stock and creates the corresponding companion chain");
    c.stallFoodPickupEmptyHypothesis=true;c.figures.at(10).alive=2;c.buildings->at(32).marketGoods=100;
    SG3Archive archive;archive.version=214;archive.numImages=512;archive.sprites.resize(512);archive.bitmaps.resize(1);archive.imageIndex.fill(1);
    archive.sprites[0].animationSpriteCount=12;archive.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> refs{{39,&archive}};
    c.stockpiles={true,true};c.silkStockpiled=true;c.finishedHolds=cityFinishedHoldMask; // A later order never takes back cargo.
    for(unsigned type:{24u,25u}){
        auto next=c;auto moving=c.figures.at(1);moving.type=type;
        moving.effectFrame=3;moving.progress=4;
        OriginalFigureFirstUpdate issued;
        originalFigurePublishWrites(issued,moving,c,next);
        need(issued.state&&issued.state->effectFrame==4&&next.figures.at(1).effectFrame==4,
             "market movement updates both views of Figure7 +41 before a checkpoint");
    }
    if(resource==19&&marketType==59){
        auto strict=c;strict.stallFoodPickupEmptyHypothesis.reset();
        strict.buildings->at(33).alive=1;
        auto& bay=strict.buildings->at(32).marketStorage->at(0);
        bay.amount=46;strict.buildings->at(32).marketGoods=486;
        const auto trip=originalMarketCompanionFirstUpdate(strict.figures.at(1),refs,&strict,0);
        need(trip.state&&trip.state->alive==2&&trip.buildings&&trip.buildings->at(32).marketGoods==586&&
             trip.buildings->at(32).marketStorage->at(0).amount==146&&bay.amount==46,
             "ramie returns to its existing reserved bay after the buyer retires");
        for(unsigned unavailable:{0u,301u,UINT32_MAX}){
            bay.amount=unavailable;
            need(!originalMarketCompanionFirstUpdate(strict.figures.at(1),refs,&strict,0).state,
                 "strict delivery must not infer an empty, overflowing or full bay");
        }
    }
    const auto delivered=originalMarketCompanionFirstUpdate(c.figures.at(1),refs,&c,0);
    need(delivered.state&&delivered.state->alive==2&&delivered.buildings&&
         delivered.buildings->at(32).marketStorage->at(0).amount==200&&
         *delivered.buildings->at(32).marketGoods==200,
         "returning goods companion credits 100 units to its parent market");
  }
}
std::unique_ptr<OriginalCombinedState> canalMaterialCity(int savedStage,const std::vector<int32_t>& balances,
    bool withBalances){
    auto state=std::make_unique<OriginalCombinedState>();
    auto& city=*state;
    city.figures.services.emplace();
    city.figures.buildings.emplace();
    city.process.cityMode=0;city.process.wildlifePause=0;city.process.wildlifeMode=1;
    city.process.wildlifeCounter=30;city.process.wildlifePeriod=30;
    const size_t count=balances.size();
    city.postFigureRegistry.resize(count+1);
    city.canalWork.emplace().plannedParts=count;
    city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city.buildingContext->monumentDefinitions.emplace()[83]=std::vector<int8_t>(count,9);
    city.buildingContext->statistics.emplace().religionBonusEnabled=false;
    auto& parts=city.buildingContext->monumentRegistry.emplace();
    for(size_t i=0;i<count;++i){
        const size_t slot=1+i;
        city.postFigureRegistry[slot].type0x14=83;
        parts.push_back({slot,83,1,int16_t(i),uint32_t(slot),int32_t(savedStage==0?0:2),
            int32_t(i==0?savedStage:0)});
        OriginalFigureBuildingLink link;link.type=83;link.canalConstruction.emplace();
        link.canalConstruction->phase=savedStage==0?0:2;
        if(withBalances)link.canalConstruction->materialBalance=balances[i];
        city.figures.buildings->emplace(slot,link);
    }
    return state;
}
void palaceFoundationWaitTest(){
    auto cityState=std::make_unique<OriginalCombinedState>();auto& city=*cityState;auto& work=city.palaceWork.emplace();
    city.figures.buildings.emplace();city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
    auto& roads=city.buildingContext->poolHookRoadAccess.emplace();
    std::vector<OriginalBuildingMonumentRecord> rows;
    for(size_t i=0;i<153;++i){
        const size_t slot=i+2;rows.push_back({slot,82,3,int16_t(i),uint32_t(slot),0,0,0,false});
        if(i<44)work.timberParts.push_back(slot);else if(i<64||i>88)work.automaticParts.push_back(slot);
        OriginalFigureBuildingLink link;link.type=82;link.alive=3;link.traderFaction=int16_t(i);link.x=2;link.y=2;city.figures.buildings->emplace(slot,link);
        OriginalBuildingFootprint footprint;footprint.slot=slot;footprint.type=82;footprint.size=1;footprint.x=2;footprint.y=2;
        OriginalBuildingUpdateInputs partInput;partInput.alive=3;partInput.model=int16_t(i);
        city.buildings.emplace(slot,OriginalCombinedBuilding{{footprint,partInput,std::nullopt},
            OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
        roads[slot]={0,2,2,uint8_t(1),true};
    }
    need(originalPalaceFoundationBound(work,rows),"opening palace plan covers each foundation once");
    auto& f=city.figures;auto& warehouse=(*f.buildings)[180];warehouse.type=54;warehouse.alive=1;
    warehouse.roadX=4;warehouse.roadY=4;warehouse.storagePolicy=0;
    warehouse.storage=std::vector<OriginalStorageCompartment>{{10,399,400},{10,0,400}};
    need(originalPalaceWaitForTimber(city,rows).empty()&&work.timberQueue.size()==44&&
         work.timberQueue.front()==18&&work.timberQueue.back()==17,"short warehouse requeues the first 400 timber in order");
    need(originalPalaceWaitForTimber(city,rows).empty()&&work.timberQueue.front()==34,
         "next search starts after the previous group without duplicating requests");
    f.goods.emplace();f.goods->policies.resize(1);f.goods->warehouse[10]=400;
    f.activeSide=10;f.cropBase=((228-10)/2)*229;f.passability.emplace();
    f.passability->fullMovementMasks=true;f.passability->cells.assign(51984,4);f.passability->spawn.cropBase=*f.cropBase;
    f.roadNetworks.assign(51984,1);f.services.emplace();f.services->allocationSerial=1;
    f.cellHeads.assign(51984,0);f.freeSlots={20,21,22,23,24,25};
    for(size_t n:f.freeSlots)f.figures[n]=OriginalFigure{};
    warehouse.storage->front().amount=400;
    const auto before=work.timberQueue;
    {auto failed=city;failed.figures.freeSlots={20,21};
        need(!originalPalaceWaitForTimber(failed,rows).empty()&&failed.palaceWork->timberQueue==before&&
             failed.palaceWork->timberOrders.empty()&&failed.figures.buildings->at(180).storage->front().amount==400&&
             failed.figures.figures.at(20).alive==0,"failed companion allocation rolls back the batch and warehouse");}
    need(originalPalaceWaitForTimber(city,rows).empty()&&work.timberOrders.size()==1&&
         work.timberOrders[0].parts==std::vector<size_t>(before.begin(),before.begin()+16)&&
         work.timberQueue==std::vector<size_t>(before.begin()+16,before.end())&&
         city.figures.buildings->at(180).storage->front().amount==0&&city.figures.goods->warehouse[10]==0,
         "funded group moves in order to an in-flight cart and debits real timber");
    const auto cart=city.figures.figures.at(work.timberOrders[0].cart);
    need(cart.type==19&&cart.subtype==10&&cart.amount==400&&cart.delivery==int(before.front())&&
         city.figures.figures.at(cart.follower).type==20&&originalPalaceFoundationBound(work,rows),
         "timber leader and companions preserve all outstanding palace requests");
    need(originalPalaceWaitForTimber(city,rows).empty()&&work.timberOrders.size()==1,
         "the in-flight requests cannot be ordered twice");
    city.buildingContext->monumentRegistry=rows;
    // Construct and decode a complete app checkpoint with the previous
    // five-field in-flight palace record, then advance its restored leader.
    {for(size_t slot=0;slot<2000;++slot)if(!city.figures.figures.count(slot)){
         OriginalFigure empty;empty.slot=slot;city.figures.figures.emplace(slot,empty);}
     for(auto& [slot,figure]:city.figures.figures)if(!figure.alive)figure.slot=slot;
     city.figures.terrain.assign(51984,0);
     city.figures.freeSlots.clear();for(size_t slot=1;slot<2000;++slot)
         if(!city.figures.figures.at(slot).alive)city.figures.freeSlots.push_back(slot);
     auto oldState=std::make_unique<OriginalAppWorld>();auto& old=*oldState;old.world=world_test::fixture();old.world.city.palaceWork=work;
     old.world.city.buildingContext=city.buildingContext;old.world.city.figures=city.figures;
     old.world.continuation.initialFigures=old.world.city.figures;
     std::string error;const auto ids=OriginalKernelIdentities::loaded(old.world.city.figures.figures,error);
     need(bool(ids),"cold checkpoint figure identities");old.world.ledger=ids->persistent();
     const auto bytes=encodeOriginalAppWorld(old,error);if(!bytes)throw std::runtime_error(error);
     const auto restored=decodeOriginalAppWorld(*bytes,error);if(!restored)throw std::runtime_error(error);
     need(restored->world.city.palaceWork->timberBalances.empty()&&
          restored->world.city.palaceWork->timberOrders.front().parts==work.timberOrders.front().parts,
          "old app checkpoint restores the in-flight batch without invented credits");
     *city.palaceWork=*restored->world.city.palaceWork;city.figures=restored->world.city.figures;}
    // Rebuild manager data as a cold .emworld resume does before a figure pass.
    city.buildingContext->monumentRegistry=rows;
    city.figures.services->directions.assign(500000,255);
    city.figures.terrain.assign(51984,0x40);city.figures.movementMasks.assign(51984,4);
    city.figures.elevation.assign(51984,0);city.figures.buildingOwners.assign(51984,0);
    city.figures.modelSpeeds[19]=6;city.figures.models[19][0]=0;city.figures.models[20][0]=0;
    need(originalCombinedPreparePalaceTimber(city)&&city.figures.palaceTimberRequests->size()==16,
         "a restored in-flight batch reconstructs the ordered request list");
    SG3Archive group;group.version=214;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
    group.bitmaps.emplace_back();group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> archives{{38,&group},{39,&group}};
    const auto first=originalGoodsFirstUpdate(city.figures.figures.at(cart.slot),archives,&city.figures,0x40);
    need(first.state&&first.state->amount==400&&first.state->action==19,
         "the restored timber leader completes its first movement update");
    const auto nextFrame=originalFigureOrderedNextPass(city.figures,archives);
    need(nextFrame.complete&&nextFrame.context&&nextFrame.context->figures.at(cart.slot).amount==400&&
         nextFrame.context->palaceTimberRequests&&nextFrame.context->palaceTimberRequests->size()==16,
         "the complete ordered next frame after cold recovery preserves cargo and in-flight requests");
    {auto failed=city.figures;auto arriving=cart;arriving.action=20;arriving.amount=400;
        failed.services->directions.clear();
        need(!originalPalaceCartUnload(failed,arriving)&&arriving.amount==400&&
             failed.palaceTimberBalances->empty()&&failed.palaceTimberRequests->size()==16,
             "failed return routing rolls back every material credit");}
    {auto partial=city.figures;auto arriving=cart;arriving.action=20;arriving.amount=24;
        need(!originalPalaceCartUnload(partial,arriving)&&arriving.amount==24&&
             partial.palaceTimberBalances->empty()&&partial.palaceTimberRequests->size()==16,
             "an unsupported split request refuses without losing cargo");}
    {auto selected=city.figures;auto arriving=cart;arriving.action=20;arriving.amount=50;
        const auto& requests=*selected.palaceTimberRequests;
        const size_t near=requests[5].first,next=requests[8].first;
        selected.buildings->at(near).x=arriving.x;selected.buildings->at(near).y=arriving.y;
        selected.buildings->at(next).x=arriving.x-1;selected.buildings->at(next).y=arriving.y;
        need(originalPalaceCartUnload(selected,arriving)&&selected.palaceTimberBalances->size()==2&&
             selected.palaceTimberBalances->at(near)==25&&selected.palaceTimberBalances->at(next)==25&&
             selected.palaceTimberRequests->size()==14,
             "a short complete-prefix load selects the nearest distinct parts and retains the rest");}
    {auto delivered=city.figures;auto arriving=cart;arriving.action=20;arriving.amount=400;
        need(originalPalaceCartUnload(delivered,arriving)&&arriving.amount==0&&arriving.action==13&&
             delivered.palaceTimberBalances->size()==16&&delivered.palaceTimberRequests->empty(),
             "full arrival credits 25 timber to each of sixteen parts and routes the empty cart home");
        int total=arriving.amount;for(const auto& entry:*delivered.palaceTimberBalances)total+=entry.second;
        need(total==400,"cart cargo equals the sum credited to palace parts");
        const auto ready=*delivered.palaceTimberReady;auto committedState=std::make_unique<OriginalCombinedState>(city);auto& committed=*committedState;originalCombinedCommitPalaceTimber(committed,delivered);
        need(committed.palaceWork->timberOrders.empty()&&committed.palaceWork->timberBalances.size()==16&&committed.palaceWork->timberJobs&&
             committed.palaceWork->timberJobs->size()==16&&
             *committed.palaceWork->timberJobs==ready&&
             originalPalaceFoundationBound(*committed.palaceWork,rows)&&!delivered.palaceTimberRequests,
             "completed parts persist without reordering or duplicating requests");
        committed.figures=delivered;auto& c=*committed.buildingContext;auto& f=committed.figures;
        c.cropBase=*f.cropBase;c.scenarioFigurePlacementCheck=false;c.freshFigureHeapZero=true;
        c.employmentModel.emplace()[52]=25;originalPostFigureRecordProfile0x56A910(committed.palaceWork->profile);
        f.speechCounters.emplace();f.speechCounts.emplace().at(254)=1;
        OriginalBuildingFootprint guild;guild.slot=190;guild.type=52;guild.x=4;guild.y=4;
        OriginalBuildingUpdateInputs input;input.alive=1;input.enabled=1;input.identity=190;
        input.roadX=4;input.roadY=4;input.supplierStatus=0;
        committed.buildings.emplace(190,OriginalCombinedBuilding{{guild,input,std::nullopt},
            OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
        auto& link=(*f.buildings)[190];link.type=52;link.alive=1;link.x=4;link.y=4;link.roadX=input.roadX;link.roadY=input.roadY;
        need(originalCombinedPalaceCarpenterDispatch(committed,rows).empty()&&
             committed.palaceWork->carpenterTravel.empty(),"unemployed guild keeps supplied jobs waiting");
        committed.buildings.at(190).state.inputs.workers=25;f.buildings->at(190).workers=25;
        need(originalCombinedPalaceCarpenterDispatch(committed,rows).empty()&&
             committed.palaceWork->carpenterTravel.size()==1,
             "staffed carpenters' guild dispatches one supplied job");
        const auto [worker,job]=*committed.palaceWork->carpenterTravel.begin();
        need(job==ready.front()&&committed.figures.figures.at(worker).type==80&&
             committed.figures.figures.at(worker).action==7&&committed.figures.figures.at(worker).owner==190&&
             committed.figures.figures.at(worker).delivery==int(job)&&
             committed.buildings.at(190).state.inputs.supplierStatus==1,
             "56D690 creates a type-80 worker and retains its job while traveling");
        original_world_codec_detail::Writer writer;writer.v2=true;writer.value(*committed.palaceWork);
        original_world_codec_detail::Reader reader(writer.bytes);reader.v2=true;OriginalPalaceWork restored;
        reader.value(restored);need(restored.carpenterTravel==committed.palaceWork->carpenterTravel&&
             restored.timberJobs==committed.palaceWork->timberJobs,
             "traveling carpenter and pending jobs survive checkpoint encoding");
        need(originalCombinedPalaceCarpenterDispatch(committed,rows).empty()&&
             committed.palaceWork->carpenterTravel.size()==1,"a busy guild cannot duplicate a worker");
        committed.palaceWork->foundationDurations=std::array<int,2>{50,25};
        committed.palaceWork->foundationPositions=std::vector<uint8_t>(153,2);
        committed.palaceWork->foundationPhaseOneImages=std::array<uint32_t,2>{(4u<<14)|100,(4u<<14)|200};
        auto& surface=committed.buildingContext->resourceGrowth.emplace().surface;
        surface.image.assign(51984,1);surface.draw.assign(51984,0x40);surface.subTile.assign(51984,0);
        committed.buildingContext->statistics.emplace().religionBonusEnabled=false;
        committed.figures.modelSpeeds[80]=6;committed.figures.models[80][0]=1;
        need(originalCombinedPreparePalaceCarpenters(committed),"cold carpenter manager state is reconstructed");
        auto moving=committed.figures;bool reached=false;
        for(int tick=0;tick<200&&!reached;++tick){
            const auto update=originalPalaceCarpenterFirstUpdate(moving.figures.at(worker),archives,&moving,0x40);
            need(bool(update.state),"carpenter movement is computable");moving.figures.at(worker)=*update.state;
            if(update.services)moving.services=update.services;if(update.buildings)moving.buildings=update.buildings;
            if(update.cellHeads)moving.cellHeads=*update.cellHeads;
            for(const auto& write:update.linkedWrites)moving.figures.at(write.first)=write.second;
            if(update.canalWaitingParts)moving.canalWaitingParts=update.canalWaitingParts;
            if(update.canalAssignedJobs)moving.canalAssignedJobs=update.canalAssignedJobs;
            if(update.canalTravelJobs)moving.canalTravelJobs=update.canalTravelJobs;
            if(update.canalActiveJobs)moving.canalActiveJobs=update.canalActiveJobs;
            reached=moving.figures.at(worker).action==9;
        }
        need(reached&&moving.buildings->at(job).canalPartWorker==int32_t(worker),
             "carpenter reaches and claims the supplied palace part");
        {auto next=committed;originalCombinedCommitPalaceCarpenters(next,moving);next.figures=moving;
         need(originalCombinedPreparePalaceCarpenters(next),"active work binds its return road on the next frame");
         moving=std::move(next.figures);}
        {auto workState=moving;
         const auto start=originalPalaceCarpenterFirstUpdate(workState.figures.at(worker),archives,&workState,0x40);
         need(start.state&&start.state->action==10,"a supplied claimed part starts real carpenter work");
         workState.figures.at(worker)=*start.state;if(start.buildings)workState.buildings=start.buildings;
         for(int tick=0;tick<49;++tick){
             const auto update=originalPalaceCarpenterFirstUpdate(workState.figures.at(worker),archives,&workState,0x40);
             need(bool(update.state),"each installed foundation work tick is computable");
             workState.figures.at(worker)=*update.state;if(update.buildings)workState.buildings=update.buildings;
         }
         const auto& partial=*workState.buildings->at(job).canalConstruction;
         need(partial.workTicks==49&&partial.phase==0&&partial.materialBalance==25,
              "forty-nine work ticks retain the credited timber and phase zero");
         auto coldState=std::make_unique<OriginalCombinedState>(committed);auto& cold=*coldState;originalCombinedCommitPalaceCarpenters(cold,workState);
         auto snapshotState=std::make_unique<OriginalAppWorld>();auto& snapshot=*snapshotState;snapshot.world=world_test::fixture();snapshot.world.city.palaceWork=cold.palaceWork;
         snapshot.world.city.buildingContext=cold.buildingContext;snapshot.world.city.figures=workState;
         snapshot.world.terrain.map.flags=workState.terrain;snapshot.world.scene.shown.surface.terrain=workState.terrain;
         snapshot.world.continuation.initialFigures=workState;
         std::string error;const auto ids=OriginalKernelIdentities::loaded(workState.figures,error);
         need(bool(ids),"working carpenter checkpoint identities");snapshot.world.ledger=ids->persistent();
         const auto bytes=encodeOriginalAppWorld(snapshot,error);if(!bytes)throw std::runtime_error(error);
         const auto restored=decodeOriginalAppWorld(*bytes,error);if(!restored)throw std::runtime_error(error);
         auto resumedState=std::make_unique<OriginalCombinedState>(cold);auto& resumed=*resumedState;resumed.figures=restored->world.city.figures;resumed.palaceWork=restored->world.city.palaceWork;
         need(originalCombinedPreparePalaceCarpenters(resumed),"working carpenter state restores manager bindings");
         const auto before=resumed.figures;
         const auto finish=originalPalaceCarpenterFirstUpdate(before.figures.at(worker),archives,&before,0x40);
         need(finish.state&&finish.state->action==11&&finish.buildings&&
              finish.buildings->at(job).canalConstruction->phase==1&&finish.buildings->at(job).canalPartWorker==0,
              "the fiftieth work tick advances the part, clears its claim and starts return");
         auto after=before;after.figures.at(worker)=*finish.state;after.buildings=finish.buildings;
         if(finish.services)after.services=finish.services;if(finish.canalActiveJobs)after.canalActiveJobs=finish.canalActiveJobs;
         auto invalid=resumed;invalid.palaceWork->foundationPositions.reset();
         need(!originalCombinedPalacePhaseRedraw(invalid,before,after)&&
              invalid.buildingContext->monumentRegistry->at(job-2).phase==0,
              "missing installed image inputs refuse without publishing the phase");
         {auto simultaneous=resumed;auto two=after;const size_t other=ready.at(1);
          two.buildings->at(other).canalConstruction->phase=1;
          need(originalCombinedPalacePhaseRedraw(simultaneous,before,two)&&
               simultaneous.buildingContext->monumentRegistry->at(job-2).phase==1&&
               simultaneous.buildingContext->monumentRegistry->at(other-2).phase==1,
               "two completions in one pass publish both phase-one stamps");}
         need(originalCombinedPalacePhaseRedraw(resumed,before,after)&&
              resumed.buildingContext->monumentRegistry->at(job-2).phase==1&&
              !resumed.palaceWork->timberBalances.count(job)&&
              resumed.buildingContext->resourceGrowth->surface.image.at(*after.cropBase+2+2*228)==((4u<<14)|201),
              "phase-one stamp and timber reset publish together");
         originalCombinedCommitPalaceCarpenters(resumed,after);
         need(resumed.palaceWork->carpenterActive.empty()&&
              originalPalaceFoundationBound(*resumed.palaceWork,*resumed.buildingContext->monumentRegistry),
              "completed job leaves the active manager without requeueing timber");
         {auto automatic=resumed;auto& plan=*automatic.palaceWork;auto& registry=*automatic.buildingContext->monumentRegistry;
          auto& terrain=automatic.buildingContext->resourceGrowth->surface;terrain.randomByte.assign(51984,2);
          plan.foundationCenterImage=(4u<<14)|300;for(size_t slot:plan.automaticParts)
              plan.foundationPositions->at(slot-registry.front().slot)=8;
          auto waiting=automatic;need(originalCombinedPalaceAutomaticFoundation(waiting).empty()&&
              waiting.buildingContext->monumentRegistry->at(plan.automaticParts.front()-registry.front().slot).phase==0,
              "automatic foundations wait for every supplied carpenter job");
          for(size_t slot:plan.timberParts){registry.at(slot-registry.front().slot).phase=1;
              auto& link=automatic.figures.buildings->at(slot);if(!link.canalConstruction)link.canalConstruction.emplace();
              link.canalConstruction->phase=1;}
          plan.timberQueue.clear();plan.timberOrders.clear();plan.timberBalances.clear();plan.timberJobs->clear();
          plan.carpenterTravel.clear();plan.carpenterActive.clear();
          auto missing=automatic;missing.palaceWork->foundationCenterImage.reset();
          need(originalCombinedPalaceAutomaticFoundation(missing)=="palace_automatic_foundation_inputs"&&
               missing.buildingContext->monumentRegistry->at(plan.automaticParts.front()-registry.front().slot).phase==0,
               "missing center art leaves all automatic foundations untouched");
          automatic.buildingContext->monumentDefinitions.emplace()[82]=std::vector<int8_t>(153,1);
          automatic.process.cityMode=0;automatic.process.wildlifePause=0;automatic.process.wildlifeMode=1;
          automatic.process.wildlifeCounter=30;automatic.process.wildlifePeriod=30;automatic.postFigureRegistry.resize(191);
          std::vector<uint32_t> managerOrder;
          need(originalCombinedAfterFigures(automatic,managerOrder).empty()&&registry.front().stage==0&&
               std::all_of(plan.automaticParts.begin(),plan.automaticParts.end(),[&](size_t slot){
                   return registry.at(slot-registry.front().slot).phase==1;})&&
               terrain.image.at(*automatic.figures.cropBase+2+2*228)==((4u<<14)|302),
               "the due manager advances the 84 center parts and stamps group 803");
          automatic.process.wildlifeCounter=automatic.process.wildlifePeriod;managerOrder.clear();
          const auto advance=originalCombinedAfterFigures(automatic,managerOrder);
          need(advance.empty()&&registry.front().stage==1&&originalPalaceFoundationBound(plan,registry),
               "the next manager scan advances the fully completed foundation stage");
          original_world_codec_detail::Writer stageWriter;stageWriter.v2=true;stageWriter.value(plan);
          original_world_codec_detail::Reader stageReader(stageWriter.bytes);stageReader.v2=true;OriginalPalaceWork loadedPlan;
          stageReader.value(loadedPlan);need(loadedPlan.foundationCenterImage==plan.foundationCenterImage&&
               originalPalaceFoundationBound(loadedPlan,registry),"stage-one foundation metadata survives a checkpoint");
          auto saved=snapshot;saved.world.city.palaceWork=plan;saved.world.city.buildingContext=automatic.buildingContext;
          saved.world.city.figures=after;saved.world.continuation.initialFigures=after;
          const auto stageBytes=encodeOriginalAppWorld(saved,error);if(!stageBytes)throw std::runtime_error(error);
          const auto stageWorld=decodeOriginalAppWorld(*stageBytes,error);if(!stageWorld)throw std::runtime_error(error);
          need(stageWorld->world.city.buildingContext->monumentRegistry->front().stage==1&&
               stageWorld->world.city.palaceWork->foundationCenterImage==plan.foundationCenterImage,
               "stage-one foundation and its installed center image survive full cold recovery");
          automatic.process.wildlifeCounter=automatic.process.wildlifePeriod;
          managerOrder.clear();need(originalCombinedAfterFigures(automatic,managerOrder).empty()&&plan.stageOneJobs&&
               plan.stageOneJobs->size()==128&&plan.stageOneJobs->front()==2&&plan.stageOneJobs->at(64)==91&&
               plan.stageOneJobs->back()==154&&plan.stageOneTravel.empty(),
               "stage one publishes 128 ordered labor jobs and waits without a camp");
          plan.stageOneDurations=std::array<int,2>{20,10};plan.stageTwoDurations=std::array<int,2>{50,25};
          plan.stageOnePhaseThreeImages=std::array<uint32_t,3>{(4u<<14)|700,(4u<<14)|800,(4u<<14)|900};
          plan.stageOnePhaseTwoImages=std::array<uint32_t,3>{(4u<<14)|400,(4u<<14)|500,(4u<<14)|600};
          auto& laborContext=*automatic.buildingContext;auto& laborFigures=automatic.figures;
          laborContext.employmentModel->operator[](233)=25;
          OriginalBuildingFootprint camp;camp.slot=191;camp.type=233;camp.x=4;camp.y=4;
          OriginalBuildingUpdateInputs campInput;campInput.alive=1;campInput.enabled=1;campInput.identity=191;
          campInput.roadX=4;campInput.roadY=4;campInput.supplierStatus=0;campInput.workers=25;
          automatic.buildings.emplace(191,OriginalCombinedBuilding{{camp,campInput,std::nullopt},
              OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
          auto& campLink=(*laborFigures.buildings)[191];campLink.type=233;campLink.alive=1;campLink.x=4;campLink.y=4;
          campLink.roadX=4;campLink.roadY=4;campLink.workers=25;
          need(originalCombinedPalaceStageOneDispatch(automatic,registry).empty()&&plan.stageOneTravel.size()==1,
               "a staffed labor camp dispatches one stage-one job");
          const auto labor=plan.stageOneTravel.begin()->first;const auto part=plan.stageOneTravel.begin()->second;
          need(part==2&&automatic.figures.figures.at(labor).type==10&&automatic.figures.figures.at(labor).action==7&&
               automatic.figures.figures.at(labor).subtype==100&&automatic.figures.figures.at(labor).amount==100,
               "stage-one laborer starts the original requirement-100 approach");
          original_world_codec_detail::Writer jobsWriter;jobsWriter.v2=true;jobsWriter.value(plan);
          original_world_codec_detail::Reader jobsReader(jobsWriter.bytes);jobsReader.v2=true;OriginalPalaceWork resumedJobs;
          jobsReader.value(resumedJobs);need(resumedJobs.stageOneJobs==plan.stageOneJobs&&
               resumedJobs.stageOneTravel==plan.stageOneTravel,"stage-one waiting and travel queues survive checkpoint encoding");
          automatic.figures.modelSpeeds[10]=6;automatic.figures.models[10][0]=1;automatic.figures.models[10][15]=50;
          auto stageOneSnapshot=snapshot;stageOneSnapshot.world.city.palaceWork=plan;
          stageOneSnapshot.world.city.buildingContext=automatic.buildingContext;
          stageOneSnapshot.world.city.buildings=automatic.buildings;
          stageOneSnapshot.world.city.figures=automatic.figures;
          for(const auto& [slot,building]:stageOneSnapshot.world.city.buildings){
              const auto& in=building.state.inputs;auto& link=stageOneSnapshot.world.city.figures.buildings->at(slot);
              link.type=building.state.building.type;link.alive=in.alive;link.primaryFigure=in.primaryFigure;
              link.worker=in.migrant;link.workers=in.workers;link.roadDistance=in.distance;link.roadX=in.roadX;link.roadY=in.roadY;
              link.upgrade=in.upgrade;link.fireRisk=in.fireRisk;link.damageRisk=in.damageRisk;link.watchRisk=in.watchRisk;
              link.industryInput=in.stock;link.roamDirection=in.direction;link.serviceCount=in.operational;
              link.destinationEnabled=in.enabled;link.outputResource=in.output;link.roadAccess=in.available;link.category=in.network;}
          stageOneSnapshot.world.continuation.initialFigures=stageOneSnapshot.world.city.figures;
          const auto laborIds=OriginalKernelIdentities::loaded(automatic.figures.figures,error);
          need(bool(laborIds),"stage-one checkpoint identities");stageOneSnapshot.world.ledger=laborIds->persistent();
          const auto laborBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!laborBytes)throw std::runtime_error(error);
          const auto laborWorld=decodeOriginalAppWorld(*laborBytes,error);if(!laborWorld)throw std::runtime_error(error);
          need(laborWorld->world.city.palaceWork->stageOneTravel==plan.stageOneTravel,
               "full cold recovery retains the stage-one laborer assignment");
          auto arrivedCity=laborWorld->world.city;
          need(originalCombinedPreparePalaceLaborers(arrivedCity),"cold labor manager queues are rebuilt");
          auto& walking=arrivedCity.figures;bool arrived=false;for(int tick=0;tick<200&&!arrived;++tick){
              const auto update=originalPalaceLaborerFirstUpdate(walking.figures.at(labor),archives,&walking,0x40);
              need(bool(update.state),"laborer moves and selects a phase-one part");
              walking.figures.at(labor)=*update.state;if(update.services)walking.services=update.services;
              if(update.buildings)walking.buildings=update.buildings;if(update.cellHeads)walking.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)walking.canalWaitingParts=update.canalWaitingParts;
              if(update.canalTravelJobs)walking.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)walking.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)walking.figures.at(write.first)=write.second;
              arrived=walking.figures.at(labor).action==8;
          }
          need(arrived&&walking.canalTravelJobs->empty()&&walking.canalActiveJobs->at(labor)==part&&
               walking.canalWaitingParts->size()==127,"arrival selects a part and transfers +60 to +70");
          originalCombinedCommitPalaceLaborers(arrivedCity,walking);
          stageOneSnapshot.world.city=arrivedCity;stageOneSnapshot.world.continuation.initialFigures=walking;
          const auto activeBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!activeBytes)throw std::runtime_error(error);
          const auto activeWorld=decodeOriginalAppWorld(*activeBytes,error);if(!activeWorld)throw std::runtime_error(error);
          auto activeCity=activeWorld->world.city;
          activeCity.figures.buildings->at(part).canalConstruction->palaceLaborBalance.reset();
          need(activeCity.palaceWork->stageOneActive.at(labor)==part&&
               originalCombinedPreparePalaceLaborers(activeCity),"legacy selected work restores the zero labor balance");
          bool claimed=false;for(int tick=0;tick<200&&!claimed;++tick){
              const auto update=originalPalaceLaborerFirstUpdate(activeCity.figures.figures.at(labor),archives,&activeCity.figures,0x40);
              need(bool(update.state),"laborer reaches and claims its part");
              activeCity.figures.figures.at(labor)=*update.state;if(update.services)activeCity.figures.services=update.services;
              if(update.buildings)activeCity.figures.buildings=update.buildings;
              if(update.cellHeads)activeCity.figures.cellHeads=*update.cellHeads;
              for(const auto& write:update.linkedWrites)activeCity.figures.figures.at(write.first)=write.second;
              claimed=activeCity.figures.figures.at(labor).action==9;
          }
          need(claimed&&activeCity.palaceWork->stageOneActive.at(labor)==part&&
               activeCity.figures.buildings->at(part).canalPartWorker==int32_t(labor)&&
               activeCity.figures.buildings->at(part).canalConstruction->palaceLaborBalance==100,
               "part arrival writes requirement-100 balance and the worker claim");
          stageOneSnapshot.world.city=activeCity;stageOneSnapshot.world.continuation.initialFigures=activeCity.figures;
          const auto claimBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!claimBytes)throw std::runtime_error(error);
          const auto claimWorld=decodeOriginalAppWorld(*claimBytes,error);if(!claimWorld)throw std::runtime_error(error);
          need(claimWorld->world.city.figures.buildings->at(part).canalConstruction->palaceLaborBalance==100&&
               claimWorld->world.city.figures.buildings->at(part).canalPartWorker==int32_t(labor),
               "labor balance and claim survive cold recovery");
          auto working=claimWorld->world.city;need(originalCombinedPreparePalaceLaborers(working),
               "cold work binds the installed phase-one duration");
          for(int tick=0;tick<19;++tick){
              const auto update=originalPalaceLaborerFirstUpdate(working.figures.figures.at(labor),archives,&working.figures,0x40);
              need(bool(update.state)&&bool(update.buildings),"laborer advances its work animation");
              working.figures.figures.at(labor)=*update.state;working.figures.buildings=update.buildings;
              need(working.figures.buildings->at(part).canalConstruction->workTicks==tick+1,
                   "phase-one work counter advances once per update");
              if(tick==9){stageOneSnapshot.world.city=working;stageOneSnapshot.world.continuation.initialFigures=working.figures;
                  const auto workingBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!workingBytes)throw std::runtime_error(error);
                  const auto workingWorld=decodeOriginalAppWorld(*workingBytes,error);if(!workingWorld)throw std::runtime_error(error);
                  working=workingWorld->world.city;need(originalCombinedPreparePalaceLaborers(working),
                      "mid-work checkpoint rebinds the worker and duration");}
          }
          const auto beforeFinish=working.figures;
          const auto finished=originalPalaceLaborerFirstUpdate(beforeFinish.figures.at(labor),archives,&beforeFinish,0x40);
          need(bool(finished.state)&&bool(finished.buildings)&&finished.state->action==10&&
               finished.buildings->at(part).canalConstruction->phase==2&&
               finished.buildings->at(part).canalConstruction->palaceRedrawDelay==30&&
               finished.buildings->at(part).canalPartWorker==0&&finished.state->palaceCompletedJobs==1&&finished.canalActiveJobs->empty(),
               "twentieth update completes the part and sends the laborer toward the road");
          auto afterFinish=beforeFinish;afterFinish.figures.at(labor)=*finished.state;afterFinish.buildings=finished.buildings;
          if(finished.services)afterFinish.services=finished.services;if(finished.cellHeads)afterFinish.cellHeads=*finished.cellHeads;
          afterFinish.canalActiveJobs=finished.canalActiveJobs;afterFinish.canalTravelJobs=finished.canalTravelJobs;
          afterFinish.canalWaitingParts=finished.canalWaitingParts;
          auto noArt=working;noArt.palaceWork->stageOnePhaseTwoImages.reset();
          need(!originalCombinedPalacePhaseRedraw(noArt,beforeFinish,afterFinish)&&
               noArt.buildingContext->monumentRegistry->at(part-2).phase==1,
               "missing phase-two art rolls back the phase stamp");
          need(originalCombinedPalacePhaseRedraw(working,beforeFinish,afterFinish)&&
               working.buildingContext->monumentRegistry->at(part-2).phase==2&&
               working.buildingContext->resourceGrowth->surface.image.at(*afterFinish.cropBase+2+2*228)==((4u<<14)|501),
               "phase-two edge redraw advances the correct part and group");
          originalCombinedCommitPalaceLaborers(working,afterFinish);working.figures=afterFinish;
          need(working.palaceWork->stageOneActive.empty()&&originalPalaceFoundationBound(*working.palaceWork,
               *working.buildingContext->monumentRegistry),"completed phase remains bound without duplicating timber");
          stageOneSnapshot.world.city=working;stageOneSnapshot.world.continuation.initialFigures=working.figures;
          const auto phaseBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!phaseBytes)throw std::runtime_error(error);
          const auto phaseWorld=decodeOriginalAppWorld(*phaseBytes,error);if(!phaseWorld)throw std::runtime_error(error);
          need(phaseWorld->world.city.buildingContext->monumentRegistry->at(part-2).phase==2&&
               phaseWorld->world.city.figures.buildings->at(part).canalConstruction->palaceRedrawDelay==30&&
               phaseWorld->world.city.figures.figures.at(labor).palaceCompletedJobs==1,
               "phase-two image metadata and delay survive cold recovery");
          auto nextManager=phaseWorld->world.city;nextManager.postFigureRegistry.resize(192);
          nextManager.process=automatic.process;nextManager.process.wildlifeCounter=nextManager.process.wildlifePeriod;
          std::vector<uint32_t> nextOrder;
          need(originalCombinedAfterFigures(nextManager,nextOrder).empty()&&nextManager.palaceWork->stageOneJobs&&
               std::find(nextManager.palaceWork->stageOneJobs->begin(),nextManager.palaceWork->stageOneJobs->end(),part)!=
                   nextManager.palaceWork->stageOneJobs->end(),
               "the next due manager scan queues the completed part for resource 101");
          auto returnCity=phaseWorld->world.city;bool retired=false,reloaded=false;
          for(int tick=0;tick<300&&!retired;++tick){
              auto& context=returnCity.figures;
              const auto update=originalPalaceLaborerFirstUpdate(context.figures.at(labor),archives,&context,0x40);
              need(bool(update.state),"completed laborer returns to its camp");
              context.figures.at(labor)=*update.state;if(update.services)context.services=update.services;
              if(update.buildings)context.buildings=update.buildings;if(update.cellHeads)context.cellHeads=*update.cellHeads;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              if(update.state->action==11&&!reloaded){
                  stageOneSnapshot.world.city=returnCity;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  const auto loaded=decodeOriginalAppWorld(*bytes,error);if(!loaded)throw std::runtime_error(error);
                  returnCity=loaded->world.city;reloaded=true;
              }
              retired=returnCity.figures.figures.at(labor).alive==2;
          }
          need(retired&&reloaded&&returnCity.figures.buildings->at(191).canalCampWorkers==0&&
               returnCity.figures.buildings->at(191).primaryFigure==0,
               "return survives cold recovery and releases the camp worker count");
          // Isolate the completed part as the remaining manager job; phase-one
          // work is covered above, and no warehouse or material is fabricated.
          returnCity.buildings.at(191).state.inputs.supplierStatus=0;
          returnCity.buildings.at(191).state.inputs.primaryFigure=0;
          *returnCity.palaceWork->stageOneJobs={part};
          const auto& phaseRows=*returnCity.buildingContext->monumentRegistry;
          need(originalCombinedPalaceStageOneDispatch(returnCity,phaseRows).empty()&&
               returnCity.palaceWork->stageOneTravel.size()==1,"resource 101 dispatches from the staffed camp");
          const auto worker101=returnCity.palaceWork->stageOneTravel.begin()->first;
          need(returnCity.figures.figures.at(worker101).subtype==101&&returnCity.figures.figures.at(worker101).action==17&&
               returnCity.figures.figures.at(worker101).amount==0,"resource 101 is a zero-quantity labor assignment");
          returnCity.palaceWork->stageOneJobs->insert(returnCity.palaceWork->stageOneJobs->begin(),part+1);
          stageOneSnapshot.world.city=returnCity;stageOneSnapshot.world.continuation.initialFigures=returnCity.figures;
          const auto ids101=OriginalKernelIdentities::loaded(returnCity.figures.figures,error);need(bool(ids101),"resource-101 identities");
          stageOneSnapshot.world.ledger=ids101->persistent();
          const auto bytes101=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes101)throw std::runtime_error(error);
          const auto cold101=decodeOriginalAppWorld(*bytes101,error);if(!cold101)throw std::runtime_error(error);
          auto arrived101=cold101->world.city;need(originalCombinedPreparePalaceLaborers(arrived101),
              "resource-101 travel manager restores from disk");
          bool claimed101=false;for(int tick=0;tick<300&&!claimed101;++tick){
              auto& context=arrived101.figures;
              const auto update=originalPalaceLaborer101FirstUpdate(context.figures.at(worker101),archives,&context,0x40);
              need(bool(update.state),"resource-101 laborer walks to and claims a phase-two part");
              context.figures.at(worker101)=*update.state;if(update.services)context.services=update.services;
              if(update.buildings)context.buildings=update.buildings;if(update.cellHeads)context.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              claimed101=update.state->action==19;
          }
          need(claimed101&&arrived101.figures.buildings->at(part).canalPartWorker==int32_t(worker101)&&
               arrived101.figures.figures.at(worker101).amount==0&&arrived101.figures.canalActiveJobs->at(worker101)==part,
               "resource-101 arrival claims the part without inventing material");
          originalCombinedCommitPalaceLaborers(arrived101,arrived101.figures);
          stageOneSnapshot.world.city=arrived101;stageOneSnapshot.world.continuation.initialFigures=arrived101.figures;
          const auto claim101Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!claim101Bytes)throw std::runtime_error(error);
          const auto claim101=decodeOriginalAppWorld(*claim101Bytes,error);if(!claim101)throw std::runtime_error(error);
          need(claim101->world.city.palaceWork->stageOneActive.at(worker101)==part&&
               claim101->world.city.figures.buildings->at(part).canalPartWorker==int32_t(worker101),
               "resource-101 claim survives cold recovery");
          auto working101=claim101->world.city;need(originalCombinedPreparePalaceLaborers(working101),
               "resource-101 work restores its installed duration and manager limits");
          for(int tick=0;tick<49;++tick){auto& context=working101.figures;
              const auto update=originalPalaceLaborer101FirstUpdate(context.figures.at(worker101),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"resource-101 work advances");
              context.figures.at(worker101)=*update.state;context.buildings=update.buildings;
              need(context.buildings->at(part).canalConstruction->workTicks==tick+1,"resource-101 work advances once");
              if(tick==24){originalCombinedCommitPalaceLaborers(working101,context);
                  stageOneSnapshot.world.city=working101;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  const auto cold=decodeOriginalAppWorld(*bytes,error);if(!cold)throw std::runtime_error(error);
                  working101=cold->world.city;need(originalCombinedPreparePalaceLaborers(working101),"resource-101 mid-work cold recovery");}
          }
          {auto reselection=working101.figures;
              reselection.buildings->at(part+1).canalConstruction->phase=2;
              const auto next=originalPalaceLaborer101FirstUpdate(reselection.figures.at(worker101),archives,&reselection,0x40);
              need(bool(next.state)&&next.state->action==18&&next.state->delivery==int(part+1)&&
                   next.canalActiveJobs->at(worker101)==part+1,"resource-101 completion reselects a matching queued part");
              reselection.figures.at(worker101).palaceCompletedJobs=6;
              const auto limit=originalPalaceLaborer101FirstUpdate(reselection.figures.at(worker101),archives,&reselection,0x40);
              need(bool(limit.state)&&limit.state->action==20&&limit.state->palaceCompletedJobs==7,
                   "resource-101 worker returns after the original seven-job limit");}
          const auto before101=working101.figures;
          const auto done101=originalPalaceLaborer101FirstUpdate(before101.figures.at(worker101),archives,&before101,0x40);
          need(bool(done101.state)&&bool(done101.buildings)&&done101.state->action==20&&
               done101.state->palaceCompletedJobs==1&&done101.buildings->at(part).canalConstruction->phase==3&&
               done101.buildings->at(part).canalPartWorker==0,"resource-101 completion advances the part and returns to road");
          auto after101=before101;after101.figures.at(worker101)=*done101.state;after101.buildings=done101.buildings;
          if(done101.services)after101.services=done101.services;if(done101.cellHeads)after101.cellHeads=*done101.cellHeads;
          after101.canalWaitingParts=done101.canalWaitingParts;after101.canalTravelJobs=done101.canalTravelJobs;
          after101.canalActiveJobs=done101.canalActiveJobs;
          auto noPhaseThreeArt=working101;noPhaseThreeArt.palaceWork->stageOnePhaseThreeImages.reset();
          need(!originalCombinedPalacePhaseRedraw(noPhaseThreeArt,before101,after101)&&
               noPhaseThreeArt.buildingContext->monumentRegistry->at(part-2).phase==2,
               "missing phase-three images rolls back the stage stamp");
          need(originalCombinedPalacePhaseRedraw(working101,before101,after101)&&
               working101.buildingContext->monumentRegistry->at(part-2).phase==3&&
               working101.buildingContext->resourceGrowth->surface.image.at(*after101.cropBase+2+2*228)==((4u<<14)|801),
               "resource-101 completion stamps the phase-three edge image");
          originalCombinedCommitPalaceLaborers(working101,after101);working101.figures=after101;
          stageOneSnapshot.world.city=working101;stageOneSnapshot.world.continuation.initialFigures=working101.figures;
          const auto doneBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!doneBytes)throw std::runtime_error(error);
          const auto doneWorld=decodeOriginalAppWorld(*doneBytes,error);if(!doneWorld)throw std::runtime_error(error);
          need(doneWorld->world.city.buildingContext->monumentRegistry->at(part-2).phase==3&&
               doneWorld->world.city.figures.figures.at(worker101).action==20,
               "phase-three part and returning resource-101 worker survive cold recovery");
          auto returning101=doneWorld->world.city;bool retired101=false;
          for(int tick=0;tick<300&&!retired101;++tick){auto& context=returning101.figures;
              const auto update=originalPalaceLaborer101FirstUpdate(context.figures.at(worker101),archives,&context,0x40);
              need(bool(update.state),"resource-101 worker returns");context.figures.at(worker101)=*update.state;
              if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
              if(update.cellHeads)context.cellHeads=*update.cellHeads;retired101=update.state->alive==2;}
          need(retired101&&returning101.figures.buildings->at(191).canalCampWorkers==0,
               "resource-101 return releases the camp worker");
          // Synthetic full-stage state: all visible model parts reached phase 3.
          auto rollover=doneWorld->world.city;for(auto& row:*rollover.buildingContext->monumentRegistry)
              if(row.part<64||row.part>88){row.phase=3;auto& link=rollover.figures.buildings->at(row.slot);
                  if(!link.canalConstruction)link.canalConstruction.emplace();link.canalConstruction->phase=3;}
          rollover.palaceWork->stageOneJobs->clear();rollover.palaceWork->stageOneTravel.clear();rollover.palaceWork->stageOneActive.clear();
          rollover.postFigureRegistry.resize(192);rollover.process=automatic.process;
          rollover.process.wildlifeCounter=rollover.process.wildlifePeriod;std::vector<uint32_t> rolloverOrder;
          need(originalCombinedAfterFigures(rollover,rolloverOrder).empty()&&
               rollover.buildingContext->monumentRegistry->front().stage==2&&
               originalPalaceFoundationBound(*rollover.palaceWork,*rollover.buildingContext->monumentRegistry),
               "the next due scan advances the fully completed model interval to stage two");
          stageOneSnapshot.world.city=rollover;stageOneSnapshot.world.continuation.initialFigures=rollover.figures;
          const auto rolloverBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!rolloverBytes)throw std::runtime_error(error);
          const auto rolloverWorld=decodeOriginalAppWorld(*rolloverBytes,error);if(!rolloverWorld)throw std::runtime_error(error);
          auto resumedStageTwo=rolloverWorld->world.city;need(resumedStageTwo.buildingContext->monumentRegistry->front().stage==2&&
               resumedStageTwo.palaceWork->stageOnePhaseThreeImages==rollover.palaceWork->stageOnePhaseThreeImages,
               "stage-two rollover and phase-three metadata survive cold recovery");
          // Authored supply is local to this test; the production path reads
          // real warehouse compartments and never manufactures stock.
          auto& warehouse2=resumedStageTwo.figures.buildings->at(180);
          for(auto& bay:*warehouse2.storage)bay.amount=0;
          resumedStageTwo.figures.goods->warehouse[10]=0;
          resumedStageTwo.process.wildlifeCounter=resumedStageTwo.process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(resumedStageTwo,rolloverOrder).empty()&&
               resumedStageTwo.palaceWork->timberQueue.size()==44&&resumedStageTwo.palaceWork->timberOrders.empty()&&
               originalPalaceFoundationBound(*resumedStageTwo.palaceWork,*resumedStageTwo.buildingContext->monumentRegistry),
               "stage two queues 44 timber requests and waits without supply");
          stageOneSnapshot.world.city=resumedStageTwo;stageOneSnapshot.world.continuation.initialFigures=resumedStageTwo.figures;
          const auto queuedBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!queuedBytes)throw std::runtime_error(error);
          auto queuedWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*queuedBytes,error));
          if(!*queuedWorld)throw std::runtime_error(error);
          auto fundedState=std::make_unique<OriginalCombinedState>((*queuedWorld)->world.city);auto& funded=*fundedState;
          auto& stock=*funded.figures.buildings->at(180).storage;
          stock.front().resource=10;stock.front().amount=400;funded.figures.goods->warehouse[10]=400;
          auto failedState=std::make_unique<OriginalCombinedState>(funded);auto& failedDispatch=*failedState;
          failedDispatch.figures.freeSlots.clear();
          const auto initialQueue=funded.palaceWork->timberQueue;
          need(!originalPalaceWaitForTimber(failedDispatch,*failedDispatch.buildingContext->monumentRegistry).empty()&&
               failedDispatch.palaceWork->timberQueue==initialQueue&&
               failedDispatch.figures.buildings->at(180).storage->front().amount==400,
               "failed stage-two cart allocation preserves queue and warehouse stock");
          need(originalPalaceWaitForTimber(funded,*funded.buildingContext->monumentRegistry).empty()&&
               funded.palaceWork->timberOrders.size()==1&&funded.palaceWork->timberQueue.size()==28&&
               funded.figures.buildings->at(180).storage->front().amount==0&&funded.figures.goods->warehouse[10]==0&&
               originalPalaceFoundationBound(*funded.palaceWork,*funded.buildingContext->monumentRegistry),
               "stage-two batch debits 400 timber and retains 16 ordered requests");
          const auto cart2=funded.palaceWork->timberOrders.front().cart;
          stageOneSnapshot.world.city=funded;stageOneSnapshot.world.continuation.initialFigures=funded.figures;
          const auto ids2=OriginalKernelIdentities::loaded(funded.figures.figures,error);need(bool(ids2),"stage-two cart identities");
          stageOneSnapshot.world.ledger=ids2->persistent();
          const auto travelBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!travelBytes)throw std::runtime_error(error);
          auto travelWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*travelBytes,error));
          if(!*travelWorld)throw std::runtime_error(error);
          auto deliveredState=std::make_unique<OriginalCombinedState>((*travelWorld)->world.city);auto& delivered2=*deliveredState;
          need(originalCombinedPreparePalaceTimber(delivered2),
               "stage-two in-flight batch reconstructs its requests");
          auto cart=delivered2.figures.figures.at(cart2);cart.action=20;
          need(originalPalaceCartUnload(delivered2.figures,cart)&&cart.amount==0&&
               delivered2.figures.palaceTimberBalances->size()==16,
               "stage-two arrival credits all 16 requests and conserves timber");
          delivered2.figures.figures.at(cart2)=cart;originalCombinedCommitPalaceTimber(delivered2,delivered2.figures);
          need(delivered2.palaceWork->timberJobs&&delivered2.palaceWork->timberJobs->size()==16&&
               delivered2.palaceWork->timberOrders.empty()&&originalPalaceFoundationBound(*delivered2.palaceWork,
                   *delivered2.buildingContext->monumentRegistry),"stage-two credits bind the carpenter queue");
          delivered2.palaceWork->stageThreeDurations=std::array<int,2>{50,25};
          delivered2.palaceWork->stageTwoPhaseFourImages=std::array<uint32_t,3>{(4u<<14)|1000,(4u<<14)|1100,(4u<<14)|1200};
          auto& guild2=delivered2.buildings.at(190).state.inputs;guild2.supplierStatus=0;guild2.primaryFigure=0;
          delivered2.figures.buildings->at(190).canalCampWorkers=0;delivered2.figures.buildings->at(190).primaryFigure=0;
          need(originalCombinedPalaceCarpenterDispatch(delivered2,*delivered2.buildingContext->monumentRegistry).empty()&&
               delivered2.palaceWork->carpenterTravel.size()==1,"stage-two supplied job dispatches a carpenter");
          const auto [worker2,job2]=*delivered2.palaceWork->carpenterTravel.begin();
          need(originalCombinedPreparePalaceCarpenters(delivered2)&&delivered2.figures.canalWorkPhase==3&&
               delivered2.figures.canalWorkDuration==50,"stage-two carpenter binds the phase-three duration");
          auto& moving2=delivered2.figures;bool reached2=false;
          for(int tick=0;tick<300&&!reached2;++tick){
              const auto update=originalPalaceCarpenterFirstUpdate(moving2.figures.at(worker2),archives,&moving2,0x40);
              need(bool(update.state),"stage-two carpenter walks to the supplied part");moving2.figures.at(worker2)=*update.state;
              if(update.services)moving2.services=update.services;if(update.buildings)moving2.buildings=update.buildings;
              if(update.cellHeads)moving2.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)moving2.canalWaitingParts=update.canalWaitingParts;
              if(update.canalAssignedJobs)moving2.canalAssignedJobs=update.canalAssignedJobs;
              if(update.canalTravelJobs)moving2.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)moving2.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)moving2.figures.at(write.first)=write.second;
              reached2=update.state->action==9;
          }
          need(reached2&&moving2.buildings->at(job2).canalPartWorker==int32_t(worker2),"stage-two carpenter claims the part");
          originalCombinedCommitPalaceCarpenters(delivered2,moving2);
          need(originalCombinedPreparePalaceCarpenters(delivered2),"stage-two active manager binds its return road");
          const auto start2=originalPalaceCarpenterFirstUpdate(moving2.figures.at(worker2),archives,&moving2,0x40);
          need(start2.state&&start2.state->action==10,"stage-two carpenter starts with delivered timber");
          moving2.figures.at(worker2)=*start2.state;if(start2.buildings)moving2.buildings=start2.buildings;
          for(int tick=0;tick<49;++tick){
              const auto update=originalPalaceCarpenterFirstUpdate(moving2.figures.at(worker2),archives,&moving2,0x40);
              need(bool(update.state)&&bool(update.buildings),"stage-two carpenter advances its work");
              moving2.figures.at(worker2)=*update.state;moving2.buildings=update.buildings;
              if(tick==24){stageOneSnapshot.world.city=delivered2;stageOneSnapshot.world.continuation.initialFigures=moving2;
                  const auto identities=OriginalKernelIdentities::loaded(moving2.figures,error);need(bool(identities),"stage-two carpenter identities");
                  stageOneSnapshot.world.ledger=identities->persistent();
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  auto restored=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
                  if(!*restored)throw std::runtime_error(error);
                  moving2=(*restored)->world.city.figures;*delivered2.palaceWork=*(*restored)->world.city.palaceWork;
                  need(originalCombinedPreparePalaceCarpenters(delivered2),"stage-two carpenter resumes after cold recovery");}
          }
          // A second real warehouse batch can remain in flight while the first
          // carpenter finishes. Its transient balance snapshot must not restore
          // the first part's consumed timber after the phase redraw.
          delivered2.figures.buildings->at(180).storage->front().resource=10;
          delivered2.figures.buildings->at(180).storage->front().amount=400;
          delivered2.figures.goods->warehouse[10]=400;
          need(originalPalaceWaitForTimber(delivered2,*delivered2.buildingContext->monumentRegistry).empty()&&
               delivered2.palaceWork->timberOrders.size()==1&&originalCombinedPreparePalaceTimber(delivered2),
               "a second stage-two batch remains in flight during carpenter work");
          const auto before2=std::make_unique<OriginalFigureUpdateContext>(moving2);
          const auto finish2=originalPalaceCarpenterFirstUpdate(before2->figures.at(worker2),archives,before2.get(),0x40);
          need(finish2.state&&finish2.state->action==11&&finish2.buildings&&
               finish2.buildings->at(job2).canalConstruction->phase==4&&
               finish2.buildings->at(job2).canalConstruction->palaceRedrawDelay==30,"stage-two carpenter completes phase four");
          auto after2=std::make_unique<OriginalFigureUpdateContext>(*before2);after2->figures.at(worker2)=*finish2.state;
          after2->buildings=finish2.buildings;if(finish2.services)after2->services=finish2.services;
          if(finish2.canalActiveJobs)after2->canalActiveJobs=finish2.canalActiveJobs;
          need(originalCombinedPalacePhaseRedraw(delivered2,*before2,*after2)&&
               delivered2.buildingContext->monumentRegistry->at(job2-2).phase==4&&
               !delivered2.palaceWork->timberBalances.count(job2),"phase-four redraw and timber consumption commit together");
          originalCombinedCommitPalaceCarpenters(delivered2,*after2);originalCombinedCommitPalaceTimber(delivered2,*after2);
          delivered2.figures=*after2;
          need(!delivered2.palaceWork->timberBalances.count(job2)&&delivered2.palaceWork->timberOrders.size()==1&&
               originalPalaceFoundationBound(*delivered2.palaceWork,*delivered2.buildingContext->monumentRegistry),
               "in-flight cart state cannot restore consumed stage-two timber");
          // Synthetic completed edge jobs exercise the original automatic
          // center pass and the following stage transition independently.
          auto automatic2=std::make_unique<OriginalCombinedState>(delivered2);auto& auto2=*automatic2;
          for(size_t edge:auto2.palaceWork->timberParts){auto2.buildingContext->monumentRegistry->at(edge-2).phase=4;
              auto2.figures.buildings->at(edge).canalConstruction->phase=4;}
          auto2.palaceWork->timberQueue.clear();auto2.palaceWork->timberOrders.clear();auto2.palaceWork->timberBalances.clear();
          auto2.palaceWork->timberJobs->clear();auto2.palaceWork->carpenterTravel.clear();auto2.palaceWork->carpenterActive.clear();
          need(originalPalaceWaitForTimber(auto2,*auto2.buildingContext->monumentRegistry).empty()&&
               auto2.palaceWork->timberQueue.empty()&&auto2.palaceWork->timberOrders.empty(),
               "completed stage-two edges leave the timber queue clear for automatic center work");
          const size_t center2=auto2.palaceWork->automaticParts.front();
          auto2.figures.buildings->at(center2).canalConstruction->workTicks=5;
          auto2.figures.buildings->at(center2).canalConstruction->materialBalance=7;
          auto missing2=std::make_unique<OriginalCombinedState>(auto2);missing2->palaceWork->stageTwoPhaseFourImages.reset();
          need(originalCombinedPalaceAutomaticFoundation(*missing2)=="palace_automatic_foundation_inputs"&&
               missing2->buildingContext->monumentRegistry->at(auto2.palaceWork->automaticParts.front()-2).phase==3,
               "missing phase-four art rolls back automatic center work");
          need(originalCombinedPalaceAutomaticFoundation(auto2).empty()&&
               std::all_of(auto2.palaceWork->automaticParts.begin(),auto2.palaceWork->automaticParts.end(),[&](size_t slot){
                   return auto2.buildingContext->monumentRegistry->at(slot-2).phase==4;})&&
               auto2.figures.buildings->at(center2).canalConstruction->workTicks==5&&
               auto2.figures.buildings->at(center2).canalConstruction->materialBalance==0,
               "stage-two automatic parts reset material while preserving the untouched work counter");
          auto2.process.wildlifeCounter=auto2.process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(auto2,rolloverOrder).empty()&&auto2.buildingContext->monumentRegistry->front().stage==3,
               "the next scan advances the complete phase-four interval to stage three");
          stageOneSnapshot.world.city=auto2;stageOneSnapshot.world.continuation.initialFigures=auto2.figures;
          const auto finalIds=OriginalKernelIdentities::loaded(auto2.figures.figures,error);need(bool(finalIds),"stage-three identities");
          stageOneSnapshot.world.ledger=finalIds->persistent();
          const auto stage3Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!stage3Bytes)throw std::runtime_error(error);
          auto stage3World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage3Bytes,error));
          if(!*stage3World)throw std::runtime_error(error);
          auto stage3=std::make_unique<OriginalCombinedState>((*stage3World)->world.city);
          need(stage3->buildingContext->monumentRegistry->front().stage==3&&
               stage3->palaceWork->stageTwoPhaseFourImages==auto2.palaceWork->stageTwoPhaseFourImages,
               "stage-three rollover and installed image bases survive cold recovery");
          stage3->palaceWork->stageFourDurations=std::array<int,2>{30,15};
          stage3->palaceWork->stageFiveDurations=std::array<int,2>{50,25};
          stage3->palaceWork->stageThreePhaseFiveImages=std::array<uint32_t,3>{(4u<<14)|1300,(4u<<14)|1400,(4u<<14)|1500};
          stage3->palaceWork->stageThreePhaseSixImages=std::array<uint32_t,3>{(4u<<14)|1600,(4u<<14)|1700,(4u<<14)|1800};
          stage3->process.wildlifeCounter=stage3->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage3,rolloverOrder).empty()&&stage3->palaceWork->stageOneJobs&&
               stage3->palaceWork->stageOneJobs->size()==128&&stage3->palaceWork->stageOneTravel.size()==1,
               "stage three queues 128 phase-four labor jobs and dispatches a worker");
          const auto labor3=stage3->palaceWork->stageOneTravel.begin()->first;
          const auto part3=stage3->palaceWork->stageOneTravel.begin()->second;
          need(stage3->figures.figures.at(labor3).subtype==100&&stage3->figures.figures.at(labor3).action==7,
               "stage-three phase four requests a requirement-100 laborer");
          stageOneSnapshot.world.city=*stage3;stageOneSnapshot.world.continuation.initialFigures=stage3->figures;
          const auto ids3=OriginalKernelIdentities::loaded(stage3->figures.figures,error);need(bool(ids3),"stage-three labor identities");
          stageOneSnapshot.world.ledger=ids3->persistent();
          const auto bytes3=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes3)throw std::runtime_error(error);
          auto cold3=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes3,error));if(!*cold3)throw std::runtime_error(error);
          auto travel3=std::make_unique<OriginalCombinedState>((*cold3)->world.city);
          need(originalCombinedPreparePalaceLaborers(*travel3)&&travel3->figures.palaceLaborFirstPhase==4,
               "stage-three cold recovery reconstructs phase-four manager bindings");
          bool claimed3=false;for(int tick=0;tick<300&&!claimed3;++tick){auto& context=travel3->figures;
              const auto update=originalPalaceLaborerFirstUpdate(context.figures.at(labor3),archives,&context,0x40);
              need(bool(update.state),"stage-three laborer approaches and claims a phase-four part");
              context.figures.at(labor3)=*update.state;if(update.services)context.services=update.services;
              if(update.buildings)context.buildings=update.buildings;if(update.cellHeads)context.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              claimed3=update.state->action==9;
          }
          need(claimed3&&travel3->figures.buildings->at(part3).canalPartWorker==int32_t(labor3)&&
               travel3->figures.buildings->at(part3).canalConstruction->palaceLaborBalance==100,
               "stage-three laborer claims the phase-four part without warehouse material");
          originalCombinedCommitPalaceLaborers(*travel3,travel3->figures);
          need(originalCombinedPreparePalaceLaborers(*travel3)&&travel3->figures.canalWorkDuration==30,
               "stage-three laborer binds the installed 30-update work duration");
          for(int tick=0;tick<29;++tick){auto& context=travel3->figures;
              const auto update=originalPalaceLaborerFirstUpdate(context.figures.at(labor3),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"stage-three laborer advances phase-four work");
              context.figures.at(labor3)=*update.state;context.buildings=update.buildings;
              if(tick==14){originalCombinedCommitPalaceLaborers(*travel3,context);
                  stageOneSnapshot.world.city=*travel3;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  auto saved=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
                  if(!*saved)throw std::runtime_error(error);*travel3=(*saved)->world.city;
                  need(originalCombinedPreparePalaceLaborers(*travel3),"phase-four work survives cold recovery");}
          }
          auto before3=std::make_unique<OriginalFigureUpdateContext>(travel3->figures);
          const auto finish3=originalPalaceLaborerFirstUpdate(before3->figures.at(labor3),archives,before3.get(),0x40);
          need(finish3.state&&finish3.state->action==10&&finish3.buildings&&
               finish3.buildings->at(part3).canalConstruction->phase==5&&
               finish3.buildings->at(part3).canalConstruction->palaceRedrawDelay==50,
               "30th stage-three labor update advances the part to phase five");
          auto after3=std::make_unique<OriginalFigureUpdateContext>(*before3);after3->figures.at(labor3)=*finish3.state;
          after3->buildings=finish3.buildings;if(finish3.services)after3->services=finish3.services;
          if(finish3.canalActiveJobs)after3->canalActiveJobs=finish3.canalActiveJobs;
          need(originalCombinedPalacePhaseRedraw(*travel3,*before3,*after3)&&
               travel3->buildingContext->monumentRegistry->at(part3-2).phase==5,
               "phase-five redraw publishes the completed part");
          originalCombinedCommitPalaceLaborers(*travel3,*after3);travel3->figures=*after3;
          travel3->process.wildlifeCounter=travel3->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*travel3,rolloverOrder).empty()&&
               std::find(travel3->palaceWork->stageOneJobs->begin(),travel3->palaceWork->stageOneJobs->end(),part3)!=
                   travel3->palaceWork->stageOneJobs->end(),"the next scan queues the phase-five resource-101 job");
          auto phase5=std::make_unique<OriginalCombinedState>(*travel3);
          // Isolate this job and a free camp slot in the authored fixture.
          phase5->buildings.at(191).state.inputs.supplierStatus=0;phase5->buildings.at(191).state.inputs.primaryFigure=0;
          phase5->figures.buildings->at(191).canalCampWorkers=0;phase5->figures.buildings->at(191).primaryFigure=0;
          *phase5->palaceWork->stageOneJobs={part3};phase5->palaceWork->stageOneTravel.clear();
          phase5->palaceWork->stageOneActive.clear();
          need(originalCombinedPalaceStageOneDispatch(*phase5,*phase5->buildingContext->monumentRegistry).empty()&&
               phase5->palaceWork->stageOneTravel.size()==1,"phase-five resource-101 work dispatches");
          const size_t labor5=phase5->palaceWork->stageOneTravel.begin()->first;
          need(phase5->figures.figures.at(labor5).subtype==101&&phase5->figures.figures.at(labor5).amount==0&&
               originalCombinedPreparePalaceLaborers(*phase5),"phase-five worker has zero cargo and phase-four manager bindings");
          bool claimed5=false;for(int tick=0;tick<300&&!claimed5;++tick){auto& context=phase5->figures;
              const auto update=originalPalaceLaborer101FirstUpdate(context.figures.at(labor5),archives,&context,0x40);
              need(bool(update.state),"phase-five laborer approaches its part");context.figures.at(labor5)=*update.state;
              if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
              if(update.cellHeads)context.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              claimed5=update.state->action==19;
          }
          need(claimed5&&phase5->figures.buildings->at(part3).canalPartWorker==int32_t(labor5),
               "phase-five laborer claims the matching part");
          originalCombinedCommitPalaceLaborers(*phase5,phase5->figures);
          need(originalCombinedPreparePalaceLaborers(*phase5)&&phase5->figures.palaceStageTwoDuration==50,
               "phase-five laborer binds the installed 50-update duration");
          for(int tick=0;tick<49;++tick){auto& context=phase5->figures;
              const auto update=originalPalaceLaborer101FirstUpdate(context.figures.at(labor5),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"phase-five laborer advances work");
              context.figures.at(labor5)=*update.state;context.buildings=update.buildings;
              if(tick==24){originalCombinedCommitPalaceLaborers(*phase5,context);
                  stageOneSnapshot.world.city=*phase5;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto ids=OriginalKernelIdentities::loaded(context.figures,error);need(bool(ids),"phase-five identities");
                  stageOneSnapshot.world.ledger=ids->persistent();
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  auto saved=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
                  if(!*saved)throw std::runtime_error(error);*phase5=(*saved)->world.city;
                  need(originalCombinedPreparePalaceLaborers(*phase5),"phase-five work restores after cold recovery");}
          }
          auto before5=std::make_unique<OriginalFigureUpdateContext>(phase5->figures);
          const auto finish5=originalPalaceLaborer101FirstUpdate(before5->figures.at(labor5),archives,before5.get(),0x40);
          need(finish5.state&&finish5.state->action==20&&finish5.buildings&&
               finish5.buildings->at(part3).canalConstruction->phase==6&&
               finish5.buildings->at(part3).canalConstruction->palaceRedrawDelay==50,
               "phase-five completion advances to phase six and starts return");
          auto after5=std::make_unique<OriginalFigureUpdateContext>(*before5);after5->figures.at(labor5)=*finish5.state;
          after5->buildings=finish5.buildings;if(finish5.services)after5->services=finish5.services;
          if(finish5.canalActiveJobs)after5->canalActiveJobs=finish5.canalActiveJobs;
          need(originalCombinedPalacePhaseRedraw(*phase5,*before5,*after5)&&
               phase5->buildingContext->monumentRegistry->at(part3-2).phase==6,"phase-six image stamp advances the part");
          originalCombinedCommitPalaceLaborers(*phase5,*after5);phase5->figures=*after5;
          // Authored completed parts exercise the interval rollover without
          // changing the state of an actual played city.
          for(auto& row:*phase5->buildingContext->monumentRegistry)if(row.part<64||row.part>88){
              row.phase=6;phase5->figures.buildings->at(row.slot).canalConstruction->phase=6;}
          phase5->palaceWork->stageOneJobs->clear();phase5->palaceWork->stageOneTravel.clear();phase5->palaceWork->stageOneActive.clear();
          phase5->process.wildlifeCounter=phase5->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*phase5,rolloverOrder).empty()&&
               phase5->buildingContext->monumentRegistry->front().stage==4,"finished phase-six parts advance stage three to four");
          stageOneSnapshot.world.city=*phase5;stageOneSnapshot.world.continuation.initialFigures=phase5->figures;
          const auto stage4Ids=OriginalKernelIdentities::loaded(phase5->figures.figures,error);need(bool(stage4Ids),"stage-four identities");
          stageOneSnapshot.world.ledger=stage4Ids->persistent();
          const auto stage4Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!stage4Bytes)throw std::runtime_error(error);
          auto stage4World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage4Bytes,error));
          if(!*stage4World)throw std::runtime_error(error);auto stage4=std::make_unique<OriginalCombinedState>((*stage4World)->world.city);
          need(stage4->buildingContext->monumentRegistry->front().stage==4,"stage-four entrance survives cold recovery");
          // Isolate an available guild in the authored fixture; no stock is added.
          stage4->palaceWork->stageSixDurations=std::array<int,2>{50,25};
          stage4->palaceWork->stageFourPhaseSevenImages=std::array<uint32_t,3>{(4u<<14)|1900,(4u<<14)|2000,(4u<<14)|2100};
          stage4->buildings.at(190).state.inputs.supplierStatus=0;stage4->buildings.at(190).state.inputs.primaryFigure=0;
          stage4->figures.buildings->at(190).canalCampWorkers=0;stage4->figures.buildings->at(190).primaryFigure=0;
          const auto stockBefore=stage4->figures.goods->warehouse[10];
          stage4->process.wildlifeCounter=stage4->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage4,rolloverOrder).empty()&&stage4->palaceWork->stageFourJobs&&
               stage4->palaceWork->stageFourJobs->size()==44&&stage4->palaceWork->carpenterTravel.size()==1&&
               stage4->figures.goods->warehouse[10]==stockBefore,
               "stage four queues 44 zero-material carpenter jobs without debiting a warehouse");
          const auto [worker4,part4]=*stage4->palaceWork->carpenterTravel.begin();
          stageOneSnapshot.world.city=*stage4;stageOneSnapshot.world.continuation.initialFigures=stage4->figures;
          const auto ids4=OriginalKernelIdentities::loaded(stage4->figures.figures,error);need(bool(ids4),"stage-four carpenter identities");
          stageOneSnapshot.world.ledger=ids4->persistent();
          const auto bytes4=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes4)throw std::runtime_error(error);
          auto cold4=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes4,error));if(!*cold4)throw std::runtime_error(error);
          auto moving4=std::make_unique<OriginalCombinedState>((*cold4)->world.city);
          need(originalCombinedPreparePalaceCarpenters(*moving4)&&moving4->figures.canalWorkPhase==6,
               "stage-four travel restores its distinct phase-six job manager");
          bool claimed4=false;for(int tick=0;tick<300&&!claimed4;++tick){auto& context=moving4->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker4),archives,&context,0x40);
              need(bool(update.state),"stage-four carpenter approaches its part");context.figures.at(worker4)=*update.state;
              if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
              if(update.cellHeads)context.cellHeads=*update.cellHeads;
              if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;
              if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              claimed4=update.state->action==9;
          }
          need(claimed4&&moving4->figures.buildings->at(part4).canalPartWorker==int32_t(worker4)&&
               moving4->figures.buildings->at(part4).canalConstruction->materialBalance==0,
               "stage-four carpenter claims its part without material");
          originalCombinedCommitPalaceCarpenters(*moving4,moving4->figures);
          stageOneSnapshot.world.city=*moving4;stageOneSnapshot.world.continuation.initialFigures=moving4->figures;
          const auto claim4Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!claim4Bytes)throw std::runtime_error(error);
          auto claim4=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*claim4Bytes,error));
          if(!*claim4)throw std::runtime_error(error);
          auto working4=std::make_unique<OriginalCombinedState>((*claim4)->world.city);
          need(originalCombinedPreparePalaceCarpenters(*working4)&&working4->palaceWork->carpenterActive.at(worker4)==part4,
               "stage-four claim survives cold recovery");
          need(working4->figures.canalWorkDuration==50,"stage-four carpenter binds the installed phase-six duration");
          const auto start4=originalPalaceCarpenterFirstUpdate(working4->figures.figures.at(worker4),archives,&working4->figures,0x40);
          need(start4.state&&start4.state->action==10,"zero-material stage-four work starts without warehouse supply");
          working4->figures.figures.at(worker4)=*start4.state;if(start4.buildings)working4->figures.buildings=start4.buildings;
          for(int tick=0;tick<49;++tick){auto& context=working4->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker4),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"stage-four carpenter advances phase-six work");
              context.figures.at(worker4)=*update.state;context.buildings=update.buildings;
              if(tick==24){originalCombinedCommitPalaceCarpenters(*working4,context);
                  stageOneSnapshot.world.city=*working4;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes)throw std::runtime_error(error);
                  auto saved=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
                  if(!*saved)throw std::runtime_error(error);*working4=(*saved)->world.city;
                  need(originalCombinedPreparePalaceCarpenters(*working4),"stage-four work survives cold recovery");}
          }
          auto before4=std::make_unique<OriginalFigureUpdateContext>(working4->figures);
          const auto finish4=originalPalaceCarpenterFirstUpdate(before4->figures.at(worker4),archives,before4.get(),0x40);
          need(finish4.state&&finish4.state->action==11&&finish4.buildings&&
               finish4.buildings->at(part4).canalConstruction->phase==7&&
               finish4.buildings->at(part4).canalConstruction->palaceRedrawDelay==50,
               "stage-four carpenter completes phase seven");
          auto after4=std::make_unique<OriginalFigureUpdateContext>(*before4);after4->figures.at(worker4)=*finish4.state;
          after4->buildings=finish4.buildings;if(finish4.services)after4->services=finish4.services;
          if(finish4.canalActiveJobs)after4->canalActiveJobs=finish4.canalActiveJobs;
          auto missing4=std::make_unique<OriginalCombinedState>(*working4);missing4->palaceWork->stageFourPhaseSevenImages.reset();
          need(!originalCombinedPalacePhaseRedraw(*missing4,*before4,*after4)&&
               missing4->buildingContext->monumentRegistry->at(part4-2).phase==6,"missing phase-seven art rolls back");
          need(originalCombinedPalacePhaseRedraw(*working4,*before4,*after4)&&
               working4->buildingContext->monumentRegistry->at(part4-2).phase==7&&
               working4->buildingContext->resourceGrowth->surface.image.at(*after4->cropBase+2+2*228)==((4u<<14)|2012),
               "phase-seven edge redraw uses the original group and 11-image offset");
          originalCombinedCommitPalaceCarpenters(*working4,*after4);working4->figures=*after4;
          auto automatic4=std::make_unique<OriginalCombinedState>(*working4);
          for(size_t edge:automatic4->palaceWork->timberParts){automatic4->buildingContext->monumentRegistry->at(edge-2).phase=7;
              automatic4->figures.buildings->at(edge).canalConstruction->phase=7;}
          automatic4->palaceWork->stageFourJobs->clear();automatic4->palaceWork->carpenterTravel.clear();automatic4->palaceWork->carpenterActive.clear();
          need(originalCombinedPalaceAutomaticFoundation(*automatic4).empty()&&
               std::all_of(automatic4->palaceWork->automaticParts.begin(),automatic4->palaceWork->automaticParts.end(),[&](size_t slot){
                   return automatic4->buildingContext->monumentRegistry->at(slot-2).phase==7;}),
               "stage-four centers advance after the zero-material carpenter queue clears");
          automatic4->process.wildlifeCounter=automatic4->process.wildlifePeriod;rolloverOrder.clear();
          const auto entryImage=automatic4->buildingContext->resourceGrowth->surface.image;
          const auto entryCounter=automatic4->process.wildlifeCounter;
          need(originalCombinedAfterFigures(*automatic4,rolloverOrder)=="palace_stage_five_entry_unbound"&&
               automatic4->buildingContext->monumentRegistry->front().stage==4&&
               automatic4->buildingContext->resourceGrowth->surface.image==entryImage&&
               automatic4->process.wildlifeCounter==entryCounter&&rolloverOrder.empty(),
               "stage-five entry refuses before changing the frame");
          automatic4->buildingContext->monumentRegistry->front().baseElevation=-2;
          stageOneSnapshot.world.city=*automatic4;stageOneSnapshot.world.continuation.initialFigures=automatic4->figures;
          const auto ids5=OriginalKernelIdentities::loaded(automatic4->figures.figures,error);need(bool(ids5),"stage-five identities");
          stageOneSnapshot.world.ledger=ids5->persistent();
          const auto bytes5=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bytes5)throw std::runtime_error(error);
          auto world5=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes5,error));
          if(!*world5)throw std::runtime_error(error);auto stage5=std::make_unique<OriginalCombinedState>((*world5)->world.city);
          need(stage5->buildingContext->monumentRegistry->front().stage==4&&
               stage5->buildingContext->monumentRegistry->front().baseElevation==-2,"stage-four boundary and signed base elevation survive cold recovery");
          stage5->process.wildlifeCounter=stage5->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage5,rolloverOrder)=="palace_stage_five_entry_unbound",
               "cold recovery refuses the same stage-five entry frame");
          auto entry=std::make_unique<OriginalCombinedState>(*stage5);auto& ec=*entry->buildingContext;auto& ef=entry->figures;
          ef.activeSide=40;ef.cropBase=((228-40)/2)*229;ef.elevation.assign(51984,0);ef.terrain.assign(51984,0x10000008);
          ec.activeSide=*ef.activeSide;ec.cropBase=*ef.cropBase;
          ef.buildingOwners.assign(51984,2);ef.movementMasks.assign(51984,0x20);ef.passability->cells.assign(51984,0x20);
          entry->rebuiltMovementTerrain=ef.terrain;ec.terrain=ef.terrain;ec.terrainOwners=ef.buildingOwners;
          ec.movement=ef.passability;ec.irrigation.emplace();ec.irrigation->image.assign(51984,0);
          ec.irrigation->subTile.assign(51984,0);ec.irrigation->owners=ef.buildingOwners;
          auto& eg=*ec.resourceGrowth;auto& es=eg.surface;eg.owners=ef.buildingOwners;eg.imageBases[0x603]=(3u<<14)|100;
          es.terrain=ef.terrain;es.gBEBF3A.assign(51984,0);es.image.assign(51984,0);es.draw.assign(51984,0);
          es.subTile.assign(51984,0);es.randomByte.assign(51984,5);
          for(size_t n=64;n<=88;++n){auto& row=ec.monumentRegistry->at(n);row.baseElevation=-2;
              auto& foot=entry->buildings.at(row.slot).state.building;foot.size=n<85?2:1;
              foot.x=uint16_t(2+2*((n-64)%7));foot.y=uint16_t(n<85?2+2*((n-64)/7):12+(n-85));}
          entry->palaceWork->foundationPositions->at(85)=entry->palaceWork->foundationPositions->at(86)=2;
          entry->palaceWork->foundationPositions->at(87)=entry->palaceWork->foundationPositions->at(88)=6;
          entry->palaceWork->foundationPositions->at(80)=0;entry->palaceWork->foundationPositions->at(83)=4;
          auto incomplete=std::make_unique<OriginalCombinedState>(*entry);incomplete->palaceWork->foundationCenterImage.reset();
          need(!originalCombinedPalaceStageFiveEntry(*incomplete)&&incomplete->buildingContext->monumentRegistry->front().stage==4&&
               incomplete->buildingContext->resourceGrowth->surface.image==es.image,"missing entry art leaves every grid untouched");
          auto legacy=std::make_unique<OriginalCombinedState>(*entry);
          for(auto& row:*legacy->buildingContext->monumentRegistry)row.baseElevation.reset();
          legacy->buildingContext->resourceGrowth->surface.gBEBF3A.at(*ef.cropBase+2+2*228)=254;
          need(originalCombinedPalaceStageFiveEntry(*legacy)&&legacy->buildingContext->monumentRegistry->front().baseElevation==-2,
               "legacy entry recovers its foundation height from the root tile");
          rolloverOrder.clear();entry->process.wildlifeCounter=entry->process.wildlifePeriod;
          need(originalCombinedAfterFigures(*entry,rolloverOrder).empty()&&ec.monumentRegistry->front().stage==5&&
               ec.monumentRegistry->at(89).phase==9999&&ef.buildings->at(91).canalConstruction->phase==9999,
               "stage-five entry hides the 64 inner foundation parts");
          const auto bodyCell=*ef.cropBase+2+2*228;const auto causeCell=*ef.cropBase+12+4*228;
          need(es.image[bodyCell]==*entry->palaceWork->foundationCenterImage&&es.gBEBF3A[bodyCell]==255&&
               ef.elevation[bodyCell]==255&&ec.terrainOwners->at(bodyCell)==66&&
               (ec.terrain->at(causeCell)&0x40)&&ef.movementMasks[causeCell]==4,
               "body entry synchronizes art, signed height, owner and causeway movement");
          stageOneSnapshot.world.city=*entry;stageOneSnapshot.world.continuation.initialFigures=ef;
          stageOneSnapshot.world.terrain.map.flags=ef.terrain;stageOneSnapshot.world.scene.shown.surface.terrain=ef.terrain;
          const auto entryIds=OriginalKernelIdentities::loaded(ef.figures,error);need(bool(entryIds),"stage-five entry identities");
          stageOneSnapshot.world.ledger=entryIds->persistent();
          const auto entryBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!entryBytes)throw std::runtime_error(error);
          auto entryWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*entryBytes,error));
          if(!*entryWorld)throw std::runtime_error(error);auto coldEntry=std::make_unique<OriginalCombinedState>((*entryWorld)->world.city);
          need(coldEntry->buildingContext->monumentRegistry->at(89).phase==9999&&
               coldEntry->figures.elevation[bodyCell]==255,"stage-five entry survives cold recovery");
          auto oldStage5=std::make_unique<OriginalCombinedState>(*coldEntry);
          for(size_t n=89;n<153;++n)oldStage5->buildingContext->monumentRegistry->at(n).phase=7;
          need(originalPalaceFoundationBound(*oldStage5->palaceWork,*oldStage5->buildingContext->monumentRegistry),
               "older stage-five foundation records remain decodable");
          auto& bodyStock=*coldEntry->figures.buildings->at(180).storage;
          // This fixture's authored road access uses (2,2) and (4,4).
          coldEntry->figures.passability->cells.assign(51984,4);
          for(auto& bay:bodyStock)bay.amount=0;coldEntry->figures.goods->warehouse[10]=0;
          coldEntry->process.wildlifeCounter=coldEntry->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*coldEntry,rolloverOrder).empty()&&coldEntry->palaceWork->timberOrders.empty(),
               "cold-recovered body waits without timber");
          bodyStock.front().resource=10;bodyStock.front().amount=399;coldEntry->figures.goods->warehouse[10]=399;
          need(originalPalaceStageFiveTimber(*coldEntry,*coldEntry->buildingContext->monumentRegistry).empty()&&
               coldEntry->palaceWork->timberOrders.empty()&&bodyStock.front().amount==399,"short body stock remains in the warehouse");
          bodyStock.front().amount=400;coldEntry->figures.goods->warehouse[10]=400;
          auto failedBody=std::make_unique<OriginalCombinedState>(*coldEntry);failedBody->figures.freeSlots.clear();
          need(!originalPalaceStageFiveTimber(*failedBody,*failedBody->buildingContext->monumentRegistry).empty()&&
               failedBody->figures.buildings->at(180).storage->front().amount==400&&failedBody->palaceWork->timberOrders.empty(),
               "failed body cart allocation rolls back warehouse and request");
          const size_t body=ec.monumentRegistry->front().slot+67;
          need(originalPalaceStageFiveTimber(*coldEntry,*coldEntry->buildingContext->monumentRegistry).empty()&&
               coldEntry->palaceWork->timberOrders.size()==1&&coldEntry->palaceWork->timberOrders.front().parts==std::vector<size_t>{body}&&
               coldEntry->figures.buildings->at(180).storage->front().amount==0&&coldEntry->figures.goods->warehouse[10]==0,
               "body order debits exactly 400 timber");
          const auto bodyCart=coldEntry->palaceWork->timberOrders.front().cart;
          stageOneSnapshot.world.city=*coldEntry;stageOneSnapshot.world.continuation.initialFigures=coldEntry->figures;
          const auto cartIds=OriginalKernelIdentities::loaded(coldEntry->figures.figures,error);need(bool(cartIds),"body cart identities");
          stageOneSnapshot.world.ledger=cartIds->persistent();
          const auto bodyTravelBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!bodyTravelBytes)throw std::runtime_error(error);
          auto travel=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bodyTravelBytes,error));
          if(!*travel)throw std::runtime_error(error);auto arrival=std::make_unique<OriginalCombinedState>((*travel)->world.city);
          need(originalCombinedPreparePalaceTimber(*arrival)&&arrival->figures.palaceTimberRequests->front().second==400,
               "cold recovery reconstructs the in-flight body request");
          const auto bodyFirst=originalGoodsFirstUpdate(arrival->figures.figures.at(bodyCart),archives,&arrival->figures,0x40);
          need(bodyFirst.state&&bodyFirst.state->amount==400&&bodyFirst.state->action==19,
               "body cart advances its first update after cold recovery without losing cargo");
          auto arrivalCart=arrival->figures.figures.at(bodyCart);arrivalCart.action=20;
          need(originalPalaceCartUnload(arrival->figures,arrivalCart)&&arrivalCart.amount==0&&arrival->figures.palaceTimberBalances->at(body)==400,
               "body delivery credits all 400 timber");
          arrival->figures.figures.at(bodyCart)=arrivalCart;originalCombinedCommitPalaceTimber(*arrival,arrival->figures);
          arrival->palaceWork->bodyPhaseZeroDurations=std::array<int,2>{970,485};
          arrival->palaceWork->bodyPhaseOneImage=(6u<<14)|3000;
          auto& bodyGuild=arrival->buildings.at(190).state.inputs;bodyGuild.supplierStatus=0;bodyGuild.primaryFigure=0;
          arrival->figures.buildings->at(190).canalCampWorkers=0;arrival->figures.buildings->at(190).primaryFigure=0;
          arrival->process.wildlifeCounter=arrival->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*arrival,rolloverOrder).empty()&&arrival->palaceWork->carpenterTravel.size()==1,
               "delivered body timber dispatches a staffed carpenter");
          const auto bodyWorker=arrival->palaceWork->carpenterTravel.begin()->first;
          stageOneSnapshot.world.city=*arrival;stageOneSnapshot.world.continuation.initialFigures=arrival->figures;
          const auto workerIds=OriginalKernelIdentities::loaded(arrival->figures.figures,error);need(bool(workerIds),"body worker identities");
          stageOneSnapshot.world.ledger=workerIds->persistent();
          const auto workerBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!workerBytes)throw std::runtime_error(error);
          auto workerWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*workerBytes,error));
          if(!*workerWorld)throw std::runtime_error(error);auto bodyWorking=std::make_unique<OriginalCombinedState>((*workerWorld)->world.city);
          need(originalCombinedPreparePalaceCarpenters(*bodyWorking)&&bodyWorking->figures.canalWorkDuration==970,
               "cold recovery binds the installed body work duration");
          // Earlier synthetic jobs used another crop base; isolate this
          // worker's cell chain in the new authored 40x40 map.
          bodyWorking->figures.cellHeads.assign(51984,0);
          auto& isolatedWorker=bodyWorking->figures.figures.at(bodyWorker);isolatedWorker.next=0;
          bodyWorking->figures.cellHeads.at(originalFigureDrawCell(isolatedWorker))=uint16_t(bodyWorker);
          bool bodyClaimed=false;for(int tick=0;tick<300&&!bodyClaimed;++tick){auto& context=bodyWorking->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(bodyWorker),archives,&context,0x40);
              if(!update.state){const auto& w=context.figures.at(bodyWorker);
                  throw std::runtime_error("body carpenter tick "+std::to_string(tick)+" action "+std::to_string(w.action)+
                      " status "+std::to_string(int(update.status))+" x "+std::to_string(w.x)+" y "+std::to_string(w.y)+
                      " cell "+std::to_string(w.cell)+" base "+std::to_string(*context.cropBase)+
                      " draw "+std::to_string(originalFigureDrawCell(w))+" head "+std::to_string(context.cellHeads.at(originalFigureDrawCell(w))));}
              context.figures.at(bodyWorker)=*update.state;
              if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
              if(update.cellHeads)context.cellHeads=*update.cellHeads;if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;
              bodyClaimed=update.state->action==9;}
          need(bodyClaimed&&bodyWorking->figures.buildings->at(body).canalPartWorker==int32_t(bodyWorker),
               "body carpenter reaches and claims its supplied part");
          originalCombinedCommitPalaceCarpenters(*bodyWorking,bodyWorking->figures);
          need(originalCombinedPreparePalaceCarpenters(*bodyWorking),"claimed body job restores its manager");
          auto startBody=originalPalaceCarpenterFirstUpdate(bodyWorking->figures.figures.at(bodyWorker),archives,&bodyWorking->figures,0x40);
          need(startBody.state&&startBody.state->action==10,"supplied body carpenter starts work");
          bodyWorking->figures.figures.at(bodyWorker)=*startBody.state;if(startBody.buildings)bodyWorking->figures.buildings=startBody.buildings;
          for(int tick=0;tick<969;++tick){auto& context=bodyWorking->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(bodyWorker),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"body carpenter advances one installed work tick");
              context.figures.at(bodyWorker)=*update.state;context.buildings=update.buildings;
              if(tick==484){originalCombinedCommitPalaceCarpenters(*bodyWorking,context);
                  stageOneSnapshot.world.city=*bodyWorking;stageOneSnapshot.world.continuation.initialFigures=context;
                  const auto ids=OriginalKernelIdentities::loaded(context.figures,error);need(bool(ids),"working body identities");
                  stageOneSnapshot.world.ledger=ids->persistent();const auto saved=encodeOriginalAppWorld(stageOneSnapshot,error);
                  if(!saved)throw std::runtime_error(error);auto restored=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*saved,error));
                  if(!*restored)throw std::runtime_error(error);*bodyWorking=(*restored)->world.city;
                  need(originalCombinedPreparePalaceCarpenters(*bodyWorking),"body work resumes its counter after cold recovery");}}
          auto beforeEnd=std::make_unique<OriginalFigureUpdateContext>(bodyWorking->figures);
          const auto endBody=originalPalaceCarpenterFirstUpdate(beforeEnd->figures.at(bodyWorker),archives,beforeEnd.get(),0x40);
          need(beforeEnd->buildings->at(body).canalConstruction->workTicks==969&&endBody.state&&endBody.state->action==11&&
               endBody.buildings&&endBody.buildings->at(body).canalConstruction->phase==1,"the 970th update finishes the body main part");
          auto afterEnd=std::make_unique<OriginalFigureUpdateContext>(*beforeEnd);afterEnd->figures.at(bodyWorker)=*endBody.state;
          afterEnd->buildings=endBody.buildings;if(endBody.services)afterEnd->services=endBody.services;
          if(endBody.canalActiveJobs)afterEnd->canalActiveJobs=endBody.canalActiveJobs;
          auto missingBody=std::make_unique<OriginalCombinedState>(*bodyWorking);missingBody->palaceWork->bodyPhaseOneImage.reset();
          need(!originalCombinedPalacePhaseRedraw(*missingBody,*beforeEnd,*afterEnd)&&
               missingBody->buildingContext->monumentRegistry->at(67).phase==0&&missingBody->palaceWork->timberBalances.at(body)==400,
               "missing body phase-one art rolls back phase and timber consumption");
          const auto& bodyFoot=bodyWorking->buildings.at(body).state.building;
          const size_t finishedCell=*afterEnd->cropBase+bodyFoot.x+228*bodyFoot.y;
          need(originalCombinedPalacePhaseRedraw(*bodyWorking,*beforeEnd,*afterEnd)&&
               bodyWorking->buildingContext->monumentRegistry->at(67).phase==1&&!bodyWorking->palaceWork->timberBalances.count(body)&&
               bodyWorking->buildingContext->resourceGrowth->surface.image[finishedCell]==((6u<<14)|3018),
               "body phase-one redraw and timber consumption commit together");
          originalCombinedCommitPalaceCarpenters(*bodyWorking,*afterEnd);bodyWorking->figures=*afterEnd;
          stageOneSnapshot.world.city=*bodyWorking;stageOneSnapshot.world.continuation.initialFigures=*afterEnd;
          const auto doneIds=OriginalKernelIdentities::loaded(afterEnd->figures,error);need(bool(doneIds),"finished body identities");
          stageOneSnapshot.world.ledger=doneIds->persistent();const auto bodyDoneBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!bodyDoneBytes)throw std::runtime_error(error);auto done=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bodyDoneBytes,error));
          if(!*done)throw std::runtime_error(error);need((*done)->world.city.buildingContext->monumentRegistry->at(67).phase==1,
               "finished body main part survives cold recovery");
          auto companions=std::make_unique<OriginalCombinedState>((*done)->world.city);
          auto missingCompanions=std::make_unique<OriginalCombinedState>(*companions);missingCompanions->palaceWork->bodyPhaseOneImage.reset();
          need(!originalCombinedPalaceBodyCompanions(*missingCompanions)&&
               missingCompanions->buildingContext->monumentRegistry->at(64).phase==0,"missing companion art leaves all parts unchanged");
          companions->process.wildlifeCounter=companions->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*companions,rolloverOrder).empty()&&
               companions->buildingContext->monumentRegistry->front().stage==5&&
               std::all_of(companions->buildingContext->monumentRegistry->begin()+64,
                   companions->buildingContext->monumentRegistry->begin()+70,[](const auto& row){return row.phase==1;}),
               "stage-five scan advances all five body companions");
          stageOneSnapshot.world.city=*companions;stageOneSnapshot.world.continuation.initialFigures=companions->figures;
          const auto companionsBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!companionsBytes)throw std::runtime_error(error);
          auto companionsWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*companionsBytes,error));
          if(!*companionsWorld)throw std::runtime_error(error);auto stage6=std::make_unique<OriginalCombinedState>((*companionsWorld)->world.city);
          stage6->process.wildlifeCounter=stage6->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage6,rolloverOrder).empty()&&
               stage6->buildingContext->monumentRegistry->front().stage==6&&
               originalPalaceFoundationBound(*stage6->palaceWork,*stage6->buildingContext->monumentRegistry),
               "recovered completed body group advances to stage six");
          stageOneSnapshot.world.city=*stage6;stageOneSnapshot.world.continuation.initialFigures=stage6->figures;
          const auto stage6Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!stage6Bytes)throw std::runtime_error(error);
          auto stage6World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage6Bytes,error));
          if(!*stage6World)throw std::runtime_error(error);*stage6=(*stage6World)->world.city;
          need(stage6->buildingContext->monumentRegistry->front().stage==6,"stage-six entry survives cold recovery");
          auto& stock6=*stage6->figures.buildings->at(180).storage;for(auto& bay:stock6)bay.amount=0;
          stock6.front().resource=10;stock6.front().amount=400;stage6->figures.goods->warehouse[10]=400;
          stage6->process.wildlifeCounter=stage6->process.wildlifePeriod;rolloverOrder.clear();
          const size_t body6=stage6->buildingContext->monumentRegistry->front().slot+73;
          need(originalCombinedAfterFigures(*stage6,rolloverOrder).empty()&&stage6->palaceWork->timberOrders.size()==1&&
               stage6->palaceWork->timberOrders.front().parts==std::vector<size_t>{body6}&&
               stage6->figures.buildings->at(180).storage->front().amount==0,"stage six debits its own 400-timber body request");
          const auto cart6=stage6->palaceWork->timberOrders.front().cart;
          stageOneSnapshot.world.city=*stage6;stageOneSnapshot.world.continuation.initialFigures=stage6->figures;
          const auto cart6Ids=OriginalKernelIdentities::loaded(stage6->figures.figures,error);need(bool(cart6Ids),"stage-six cart identities");
          stageOneSnapshot.world.ledger=cart6Ids->persistent();const auto cart6Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!cart6Bytes)throw std::runtime_error(error);auto cart6World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*cart6Bytes,error));
          if(!*cart6World)throw std::runtime_error(error);auto body6City=std::make_unique<OriginalCombinedState>((*cart6World)->world.city);
          need(originalCombinedPreparePalaceTimber(*body6City)&&body6City->figures.palaceTimberRequests->front().second==400,
               "stage-six cart request survives cold recovery");
          auto arrived6=body6City->figures.figures.at(cart6);arrived6.action=20;
          need(originalPalaceCartUnload(body6City->figures,arrived6)&&arrived6.amount==0&&
               body6City->figures.palaceTimberBalances->at(body6)==400,"stage-six arrival credits its own part");
          body6City->figures.figures.at(cart6)=arrived6;originalCombinedCommitPalaceTimber(*body6City,body6City->figures);
          // Isolate an available authored guild for the second body group.
          auto& guild6=body6City->buildings.at(190).state.inputs;guild6.supplierStatus=0;guild6.primaryFigure=0;
          body6City->figures.buildings->at(190).canalCampWorkers=0;body6City->figures.buildings->at(190).primaryFigure=0;
          body6City->process.wildlifeCounter=body6City->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*body6City,rolloverOrder).empty()&&body6City->palaceWork->carpenterTravel.size()==1,
               "stage-six supplied body dispatches a carpenter");
          const auto worker6=body6City->palaceWork->carpenterTravel.begin()->first;
          need(originalCombinedPreparePalaceCarpenters(*body6City)&&body6City->figures.canalWorkDuration==970,
               "stage-six worker binds the body model duration");
          body6City->figures.cellHeads.assign(51984,0);auto& isolated6=body6City->figures.figures.at(worker6);isolated6.next=0;
          body6City->figures.cellHeads.at(originalFigureDrawCell(isolated6))=uint16_t(worker6);
          bool claimed6=false;for(int tick=0;tick<300&&!claimed6;++tick){auto& context=body6City->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker6),archives,&context,0x40);
              need(bool(update.state),"stage-six carpenter moves to its part");context.figures.at(worker6)=*update.state;
              if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
              if(update.cellHeads)context.cellHeads=*update.cellHeads;if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
              if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
              if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;claimed6=update.state->action==9;}
          need(claimed6&&body6City->figures.buildings->at(body6).canalPartWorker==int32_t(worker6),"stage-six body part is claimed");
          originalCombinedCommitPalaceCarpenters(*body6City,body6City->figures);
          need(originalCombinedPreparePalaceCarpenters(*body6City),"claimed stage-six job restores its return road");
          auto start6=originalPalaceCarpenterFirstUpdate(body6City->figures.figures.at(worker6),archives,&body6City->figures,0x40);
          need(start6.state&&start6.state->action==10,"stage-six carpenter starts work");body6City->figures.figures.at(worker6)=*start6.state;
          if(start6.buildings)body6City->figures.buildings=start6.buildings;
          for(int tick=0;tick<969;++tick){auto& context=body6City->figures;
              const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker6),archives,&context,0x40);
              need(bool(update.state)&&bool(update.buildings),"stage-six body work advances");context.figures.at(worker6)=*update.state;context.buildings=update.buildings;}
          auto before6=std::make_unique<OriginalFigureUpdateContext>(body6City->figures);
          const auto finish6=originalPalaceCarpenterFirstUpdate(before6->figures.at(worker6),archives,before6.get(),0x40);
          need(finish6.state&&finish6.buildings&&finish6.buildings->at(body6).canalConstruction->phase==1,"stage-six main part finishes");
          auto after6=std::make_unique<OriginalFigureUpdateContext>(*before6);after6->figures.at(worker6)=*finish6.state;
          after6->buildings=finish6.buildings;if(finish6.services)after6->services=finish6.services;
          if(finish6.canalActiveJobs)after6->canalActiveJobs=finish6.canalActiveJobs;
          need(originalCombinedPalacePhaseRedraw(*body6City,*before6,*after6),"stage-six main part redraws");
          originalCombinedCommitPalaceCarpenters(*body6City,*after6);body6City->figures=*after6;
          body6City->process.wildlifeCounter=body6City->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*body6City,rolloverOrder).empty()&&
               std::all_of(body6City->buildingContext->monumentRegistry->begin()+70,
                   body6City->buildingContext->monumentRegistry->begin()+76,[](const auto& row){return row.phase==1;}),
               "stage-six companions advance");
          body6City->process.wildlifeCounter=body6City->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*body6City,rolloverOrder).empty()&&body6City->buildingContext->monumentRegistry->front().stage==7,
               "stage-six completion reaches stage seven");
          stageOneSnapshot.world.city=*body6City;stageOneSnapshot.world.continuation.initialFigures=body6City->figures;
          const auto final6Ids=OriginalKernelIdentities::loaded(body6City->figures.figures,error);need(bool(final6Ids),"stage-seven identities");
          stageOneSnapshot.world.ledger=final6Ids->persistent();const auto final6Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!final6Bytes)throw std::runtime_error(error);auto final6World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*final6Bytes,error));
          if(!*final6World)throw std::runtime_error(error);auto stage7=std::make_unique<OriginalCombinedState>((*final6World)->world.city);
          stage7->palaceWork->bodyPhaseOneDurations=std::array<int,2>{1295,645};
          stage7->palaceWork->bodyPhaseTwoDurations=std::array<int,2>{535,267};
          for(int stage=7;stage<=10;++stage){const int phase=(stage-5)/2,duration=phase==1?1295:535;
              const size_t group=(stage&1)?64:70,bodySlot=stage7->buildingContext->monumentRegistry->front().slot+group+3;
              auto& stock=*stage7->figures.buildings->at(180).storage;for(auto& bay:stock)bay.amount=0;
              stock.front().resource=10;stock.front().amount=400;stage7->figures.goods->warehouse[10]=400;
              stage7->process.wildlifeCounter=stage7->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage7,rolloverOrder).empty()&&stage7->palaceWork->timberOrders.size()==1&&
                   stage7->palaceWork->timberOrders.front().parts==std::vector<size_t>{bodySlot},"later body phase requests real timber");
              const auto bodyCartSlot=stage7->palaceWork->timberOrders.front().cart;
              stageOneSnapshot.world.city=*stage7;stageOneSnapshot.world.continuation.initialFigures=stage7->figures;
              const auto transitIds=OriginalKernelIdentities::loaded(stage7->figures.figures,error);need(bool(transitIds),"later body cart identities");
              stageOneSnapshot.world.ledger=transitIds->persistent();const auto transitBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
              if(!transitBytes)throw std::runtime_error(error);auto transitWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*transitBytes,error));
              if(!*transitWorld)throw std::runtime_error(error);*stage7=(*transitWorld)->world.city;
              need(originalCombinedPreparePalaceTimber(*stage7),"later body request survives cold recovery");
              auto deliveredCart=stage7->figures.figures.at(bodyCartSlot);deliveredCart.action=20;
              need(originalPalaceCartUnload(stage7->figures,deliveredCart)&&deliveredCart.amount==0&&
                   stage7->figures.palaceTimberBalances->at(bodySlot)==400,"later body delivery conserves 400 timber");
              stage7->figures.figures.at(bodyCartSlot)=deliveredCart;originalCombinedCommitPalaceTimber(*stage7,stage7->figures);
              auto& guild=stage7->buildings.at(190).state.inputs;guild.supplierStatus=0;guild.primaryFigure=0;
              stage7->figures.buildings->at(190).canalCampWorkers=0;stage7->figures.buildings->at(190).primaryFigure=0;
              stage7->process.wildlifeCounter=stage7->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage7,rolloverOrder).empty()&&stage7->palaceWork->carpenterTravel.size()==1,
                   "later body phase dispatches its carpenter");
              const auto worker=stage7->palaceWork->carpenterTravel.begin()->first;
              need(originalCombinedPreparePalaceCarpenters(*stage7)&&stage7->figures.canalWorkDuration==duration&&
                   stage7->figures.canalWorkPhase==phase,"later body phase binds its own model duration");
              stage7->figures.cellHeads.assign(51984,0);auto& isolated=stage7->figures.figures.at(worker);isolated.next=0;
              stage7->figures.cellHeads.at(originalFigureDrawCell(isolated))=uint16_t(worker);
              bool claimedBody=false;for(int tick=0;tick<300&&!claimedBody;++tick){auto& context=stage7->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker),archives,&context,0x40);
                  need(bool(update.state),"later body carpenter approaches");context.figures.at(worker)=*update.state;
                  if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
                  if(update.cellHeads)context.cellHeads=*update.cellHeads;if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
                  if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
                  if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
                  for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;claimedBody=update.state->action==9;}
              need(claimedBody,"later body carpenter claims its part");originalCombinedCommitPalaceCarpenters(*stage7,stage7->figures);
              need(originalCombinedPreparePalaceCarpenters(*stage7),"later body work restores its return road");
              const auto start=originalPalaceCarpenterFirstUpdate(stage7->figures.figures.at(worker),archives,&stage7->figures,0x40);
              need(start.state&&start.state->action==10,"later body carpenter starts");stage7->figures.figures.at(worker)=*start.state;
              if(start.buildings)stage7->figures.buildings=start.buildings;
              for(int tick=0;tick<duration-1;++tick){auto& context=stage7->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker),archives,&context,0x40);
                  need(bool(update.state)&&bool(update.buildings),"later body work advances");context.figures.at(worker)=*update.state;context.buildings=update.buildings;}
              auto before=std::make_unique<OriginalFigureUpdateContext>(stage7->figures);
              const auto finish=originalPalaceCarpenterFirstUpdate(before->figures.at(worker),archives,before.get(),0x40);
              need(finish.state&&finish.buildings&&finish.buildings->at(bodySlot).canalConstruction->phase==phase+1,
                   "later body work completes at its installed duration");
              auto after=std::make_unique<OriginalFigureUpdateContext>(*before);after->figures.at(worker)=*finish.state;after->buildings=finish.buildings;
              if(finish.services)after->services=finish.services;if(finish.canalActiveJobs)after->canalActiveJobs=finish.canalActiveJobs;
              need(originalCombinedPalacePhaseRedraw(*stage7,*before,*after),"later body main part redraws");
              originalCombinedCommitPalaceCarpenters(*stage7,*after);stage7->figures=*after;
              stage7->process.wildlifeCounter=stage7->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage7,rolloverOrder).empty()&&
                   std::all_of(stage7->buildingContext->monumentRegistry->begin()+group,
                       stage7->buildingContext->monumentRegistry->begin()+group+6,[phase](const auto& row){return row.phase==phase+1;}),
                   "later body companions advance");
              stage7->process.wildlifeCounter=stage7->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage7,rolloverOrder).empty()&&
                   stage7->buildingContext->monumentRegistry->front().stage==stage+1,"later body group reaches its next stage");}
          stageOneSnapshot.world.city=*stage7;stageOneSnapshot.world.continuation.initialFigures=stage7->figures;
          const auto stage11Ids=OriginalKernelIdentities::loaded(stage7->figures.figures,error);need(bool(stage11Ids),"stage-eleven identities");
          stageOneSnapshot.world.ledger=stage11Ids->persistent();const auto stage11Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!stage11Bytes)throw std::runtime_error(error);auto stage11World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage11Bytes,error));
          if(!*stage11World)throw std::runtime_error(error);auto stage11=std::make_unique<OriginalCombinedState>((*stage11World)->world.city);
          auto& clayStock=*stage11->figures.buildings->at(180).storage;for(auto& bay:clayStock)bay.amount=0;
          clayStock.front().resource=18;clayStock.front().amount=49;stage11->figures.goods->warehouse[18]=49;
          stage11->process.wildlifeCounter=stage11->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage11,rolloverOrder).empty()&&stage11->palaceWork->timberOrders.empty()&&
               clayStock.front().amount==49,"short clay remains in the warehouse");
          clayStock.front().amount=50;stage11->figures.goods->warehouse[18]=50;
          auto failedClay=std::make_unique<OriginalCombinedState>(*stage11);failedClay->figures.freeSlots.clear();
          need(!originalPalaceStageFiveTimber(*failedClay,*failedClay->buildingContext->monumentRegistry).empty()&&
               failedClay->figures.buildings->at(180).storage->front().amount==50&&failedClay->palaceWork->timberOrders.empty(),
               "failed clay cart allocation preserves stock and order");
          const size_t clayPart=stage11->buildingContext->monumentRegistry->front().slot+67;
          need(originalPalaceStageFiveTimber(*stage11,*stage11->buildingContext->monumentRegistry).empty()&&
               stage11->palaceWork->timberOrders.size()==1&&stage11->figures.goods->warehouse[18]==0,
               "stage-eleven clay order debits exactly 50");
          const auto clayCart=stage11->palaceWork->timberOrders.front().cart;
          need(stage11->figures.figures.at(clayCart).subtype==18&&stage11->figures.figures.at(clayCart).amount==50,
               "the three-cart leader carries real clay");
          stageOneSnapshot.world.city=*stage11;stageOneSnapshot.world.continuation.initialFigures=stage11->figures;
          const auto clayIds=OriginalKernelIdentities::loaded(stage11->figures.figures,error);need(bool(clayIds),"clay cart identities");
          stageOneSnapshot.world.ledger=clayIds->persistent();const auto clayBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!clayBytes)throw std::runtime_error(error);auto clayWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*clayBytes,error));
          if(!*clayWorld)throw std::runtime_error(error);auto clayArrival=std::make_unique<OriginalCombinedState>((*clayWorld)->world.city);
          need(originalCombinedPreparePalaceTimber(*clayArrival)&&clayArrival->figures.palaceTimberRequests->front().second==50,
               "clay cart and amount survive cold recovery");
          const auto firstClay=originalGoodsFirstUpdate(clayArrival->figures.figures.at(clayCart),archives,&clayArrival->figures,0x40);
          need(firstClay.state&&firstClay.state->amount==50,"restored clay cart advances without losing cargo");
          auto landedClay=clayArrival->figures.figures.at(clayCart);landedClay.action=20;
          need(originalPalaceCartUnload(clayArrival->figures,landedClay)&&landedClay.amount==0&&
               clayArrival->figures.palaceTimberBalances->at(clayPart)==50&&
               clayArrival->figures.buildings->at(clayPart).canalConstruction->palaceClayBalance==50,
               "clay delivery credits the original +34 balance");
          clayArrival->figures.figures.at(clayCart)=landedClay;originalCombinedCommitPalaceTimber(*clayArrival,clayArrival->figures);
          stageOneSnapshot.world.city=*clayArrival;stageOneSnapshot.world.continuation.initialFigures=clayArrival->figures;
          const auto clayDoneBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!clayDoneBytes)throw std::runtime_error(error);
          auto clayDone=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*clayDoneBytes,error));
          if(!*clayDone)throw std::runtime_error(error);auto suppliedClay=std::make_unique<OriginalCombinedState>((*clayDone)->world.city);
          need(suppliedClay->figures.buildings->at(clayPart).canalConstruction->palaceClayBalance==50,
               "credited clay survives cold recovery");
          suppliedClay->palaceWork->bodyPhaseThreeDurations=std::array<int,2>{310,155};
          suppliedClay->figures.modelSpeeds[81]=suppliedClay->figures.modelSpeeds.at(80);
          suppliedClay->figures.models[81]=suppliedClay->figures.models.at(80);
          suppliedClay->buildingContext->employmentModel->operator[](236)=suppliedClay->buildingContext->employmentModel->at(52);
          suppliedClay->buildings.at(190).state.building.type=236;suppliedClay->figures.buildings->at(190).type=236;
          for(int stage=11;stage<=12;++stage){const size_t group=(stage&1)?64:70,part=suppliedClay->buildingContext->monumentRegistry->front().slot+group+3;
              if(stage==12){auto& stock=*suppliedClay->figures.buildings->at(180).storage;for(auto& bay:stock)bay.amount=0;
                  stock.front().resource=18;stock.front().amount=50;suppliedClay->figures.goods->warehouse[18]=50;
                  suppliedClay->process.wildlifeCounter=suppliedClay->process.wildlifePeriod;rolloverOrder.clear();
                  need(originalCombinedAfterFigures(*suppliedClay,rolloverOrder).empty()&&suppliedClay->palaceWork->timberOrders.size()==1,
                       "second body group requests its own clay");
                  const auto cartSlot=suppliedClay->palaceWork->timberOrders.front().cart;
                  need(originalCombinedPreparePalaceTimber(*suppliedClay),"second clay request binds to its cart");
                  auto cartState=suppliedClay->figures.figures.at(cartSlot);cartState.action=20;
                  need(originalPalaceCartUnload(suppliedClay->figures,cartState)&&cartState.amount==0&&
                       suppliedClay->figures.palaceTimberBalances->at(part)==50,"second clay delivery credits its part");
                  suppliedClay->figures.figures.at(cartSlot)=cartState;originalCombinedCommitPalaceTimber(*suppliedClay,suppliedClay->figures);}
              auto& guild=suppliedClay->buildings.at(190).state.inputs;guild.supplierStatus=0;guild.primaryFigure=0;
              suppliedClay->figures.buildings->at(190).canalCampWorkers=0;suppliedClay->figures.buildings->at(190).primaryFigure=0;
              suppliedClay->process.wildlifeCounter=suppliedClay->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*suppliedClay,rolloverOrder).empty()&&suppliedClay->palaceWork->carpenterTravel.size()==1,
                   "supplied clay dispatches a specialist");
              const auto potter=suppliedClay->palaceWork->carpenterTravel.begin()->first;
              need(suppliedClay->figures.figures.at(potter).type==81&&suppliedClay->figures.figures.at(potter).owner==190,
                   "type-81 potter comes from the type-236 guild");
              stageOneSnapshot.world.city=*suppliedClay;stageOneSnapshot.world.continuation.initialFigures=suppliedClay->figures;
              const auto ids=OriginalKernelIdentities::loaded(suppliedClay->figures.figures,error);need(bool(ids),"potter identities");
              stageOneSnapshot.world.ledger=ids->persistent();const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
              if(!bytes)throw std::runtime_error(error);auto loaded=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
              if(!*loaded)throw std::runtime_error(error);*suppliedClay=(*loaded)->world.city;
              need(originalCombinedPreparePalaceCarpenters(*suppliedClay)&&suppliedClay->figures.canalWorkDuration==310&&
                   suppliedClay->figures.buildings->at(part).canalConstruction->palaceClayBalance==50,
                   "potter and clay recover with the installed work duration");
              suppliedClay->figures.cellHeads.assign(51984,0);auto& isolated=suppliedClay->figures.figures.at(potter);isolated.next=0;
              suppliedClay->figures.cellHeads.at(originalFigureDrawCell(isolated))=uint16_t(potter);
              bool claimedPotter=false;for(int tick=0;tick<300&&!claimedPotter;++tick){auto& context=suppliedClay->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(potter),archives,&context,0x40);
                  need(bool(update.state),"potter walks to the supplied body part");context.figures.at(potter)=*update.state;
                  if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
                  if(update.cellHeads)context.cellHeads=*update.cellHeads;if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
                  if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
                  if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
                  for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;claimedPotter=update.state->action==9;}
              need(claimedPotter,"potter claims its body part");originalCombinedCommitPalaceCarpenters(*suppliedClay,suppliedClay->figures);
              need(originalCombinedPreparePalaceCarpenters(*suppliedClay),"potter claim restores its return road");
              const auto startPotter=originalPalaceCarpenterFirstUpdate(suppliedClay->figures.figures.at(potter),archives,&suppliedClay->figures,0x40);
              need(startPotter.state&&startPotter.state->action==10,"potter starts with delivered clay");
              suppliedClay->figures.figures.at(potter)=*startPotter.state;if(startPotter.buildings)suppliedClay->figures.buildings=startPotter.buildings;
              for(int tick=0;tick<309;++tick){auto& context=suppliedClay->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(potter),archives,&context,0x40);
                  need(bool(update.state)&&bool(update.buildings),"potter advances model-timed work");context.figures.at(potter)=*update.state;context.buildings=update.buildings;}
              auto beforePotter=std::make_unique<OriginalFigureUpdateContext>(suppliedClay->figures);
              const auto finishPotter=originalPalaceCarpenterFirstUpdate(beforePotter->figures.at(potter),archives,beforePotter.get(),0x40);
              need(finishPotter.state&&finishPotter.buildings&&finishPotter.buildings->at(part).canalConstruction->phase==4&&
                   finishPotter.buildings->at(part).canalConstruction->palaceClayBalance==0,"310th potter update consumes clay and finishes the part");
              auto afterPotter=std::make_unique<OriginalFigureUpdateContext>(*beforePotter);afterPotter->figures.at(potter)=*finishPotter.state;
              afterPotter->buildings=finishPotter.buildings;if(finishPotter.services)afterPotter->services=finishPotter.services;
              if(finishPotter.canalActiveJobs)afterPotter->canalActiveJobs=finishPotter.canalActiveJobs;
              need(originalCombinedPalacePhaseRedraw(*suppliedClay,*beforePotter,*afterPotter),"potter-completed body part redraws");
              originalCombinedCommitPalaceCarpenters(*suppliedClay,*afterPotter);suppliedClay->figures=*afterPotter;
              suppliedClay->process.wildlifeCounter=suppliedClay->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*suppliedClay,rolloverOrder).empty()&&
                   std::all_of(suppliedClay->buildingContext->monumentRegistry->begin()+group,
                       suppliedClay->buildingContext->monumentRegistry->begin()+group+6,[](const auto& row){return row.phase==4;}),
                   "pottery-stage companions advance");
              suppliedClay->process.wildlifeCounter=suppliedClay->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*suppliedClay,rolloverOrder).empty()&&
                   suppliedClay->buildingContext->monumentRegistry->front().stage==stage+1,"pottery body group reaches its next stage");}
          stageOneSnapshot.world.city=*suppliedClay;stageOneSnapshot.world.continuation.initialFigures=suppliedClay->figures;
          const auto stage13Ids=OriginalKernelIdentities::loaded(suppliedClay->figures.figures,error);need(bool(stage13Ids),"stage-thirteen identities");
          stageOneSnapshot.world.ledger=stage13Ids->persistent();const auto stage13Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!stage13Bytes)throw std::runtime_error(error);auto stage13World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage13Bytes,error));
          if(!*stage13World)throw std::runtime_error(error);auto stage13=std::make_unique<OriginalCombinedState>((*stage13World)->world.city);
          stage13->palaceWork->causewayDurations=std::array<std::array<int,2>,3>{{{{1060,530}},{{1240,620}},{{600,300}}}};
          const size_t causeway=stage13->buildingContext->monumentRegistry->front().slot+77;
          for(int phase=0;phase<3;++phase){const bool clay=phase==2;const int amount=clay?25:400,duration=phase==0?1060:phase==1?1240:600;
              auto& stock=*stage13->figures.buildings->at(180).storage;for(auto& bay:stock)bay.amount=0;
              stock.front().resource=clay?18:10;stock.front().amount=amount;stage13->figures.goods->warehouse[clay?18:10]=amount;
              stage13->process.wildlifeCounter=stage13->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage13,rolloverOrder).empty()&&stage13->palaceWork->timberOrders.size()==1&&
                   stage13->palaceWork->timberOrders.front().parts==std::vector<size_t>{causeway},"causeway phase requests its real material");
              const auto cartSlot=stage13->palaceWork->timberOrders.front().cart;
              stageOneSnapshot.world.city=*stage13;stageOneSnapshot.world.continuation.initialFigures=stage13->figures;
              const auto ids=OriginalKernelIdentities::loaded(stage13->figures.figures,error);need(bool(ids),"causeway cart identities");
              stageOneSnapshot.world.ledger=ids->persistent();const auto bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
              if(!bytes)throw std::runtime_error(error);auto loaded=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*bytes,error));
              if(!*loaded)throw std::runtime_error(error);*stage13=(*loaded)->world.city;
              need(originalCombinedPreparePalaceTimber(*stage13)&&stage13->figures.palaceTimberRequests->front().second==amount,
                   "causeway material request survives cold recovery");
              auto delivered=stage13->figures.figures.at(cartSlot);delivered.action=20;
              need(originalPalaceCartUnload(stage13->figures,delivered)&&delivered.amount==0&&
                   stage13->figures.palaceTimberBalances->at(causeway)==amount,"causeway arrival conserves its cargo");
              stage13->figures.figures.at(cartSlot)=delivered;originalCombinedCommitPalaceTimber(*stage13,stage13->figures);
              auto& guild=stage13->buildings.at(190).state;guild.building.type=clay?236:52;guild.inputs.supplierStatus=0;guild.inputs.primaryFigure=0;
              auto& guildLink=stage13->figures.buildings->at(190);guildLink.type=clay?236:52;guildLink.canalCampWorkers=0;guildLink.primaryFigure=0;
              stage13->process.wildlifeCounter=stage13->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage13,rolloverOrder).empty()&&stage13->palaceWork->carpenterTravel.size()==1,
                   "causeway material dispatches its specialist");
              const auto worker=stage13->palaceWork->carpenterTravel.begin()->first;
              need(stage13->figures.figures.at(worker).type==(clay?81:80)&&originalCombinedPreparePalaceCarpenters(*stage13)&&
                   stage13->figures.canalWorkDuration==duration,"causeway specialist uses the installed model duration");
              stage13->figures.cellHeads.assign(51984,0);auto& isolated=stage13->figures.figures.at(worker);isolated.next=0;
              stage13->figures.cellHeads.at(originalFigureDrawCell(isolated))=uint16_t(worker);
              bool claimedCauseway=false;for(int tick=0;tick<300&&!claimedCauseway;++tick){auto& context=stage13->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker),archives,&context,0x40);
                  need(bool(update.state),"causeway specialist approaches");context.figures.at(worker)=*update.state;
                  if(update.services)context.services=update.services;if(update.buildings)context.buildings=update.buildings;
                  if(update.cellHeads)context.cellHeads=*update.cellHeads;if(update.canalWaitingParts)context.canalWaitingParts=update.canalWaitingParts;
                  if(update.canalAssignedJobs)context.canalAssignedJobs=update.canalAssignedJobs;
                  if(update.canalTravelJobs)context.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)context.canalActiveJobs=update.canalActiveJobs;
                  for(const auto& write:update.linkedWrites)context.figures.at(write.first)=write.second;claimedCauseway=update.state->action==9;}
              need(claimedCauseway,"causeway part is claimed");originalCombinedCommitPalaceCarpenters(*stage13,stage13->figures);
              need(originalCombinedPreparePalaceCarpenters(*stage13),"causeway claim restores its return road");
              const auto start=originalPalaceCarpenterFirstUpdate(stage13->figures.figures.at(worker),archives,&stage13->figures,0x40);
              need(start.state&&start.state->action==10,"causeway specialist starts");stage13->figures.figures.at(worker)=*start.state;
              if(start.buildings)stage13->figures.buildings=start.buildings;
              for(int tick=0;tick<duration-1;++tick){auto& context=stage13->figures;
                  const auto update=originalPalaceCarpenterFirstUpdate(context.figures.at(worker),archives,&context,0x40);
                  need(bool(update.state)&&bool(update.buildings),"causeway work advances");context.figures.at(worker)=*update.state;context.buildings=update.buildings;}
              auto before=std::make_unique<OriginalFigureUpdateContext>(stage13->figures);
              const auto finish=originalPalaceCarpenterFirstUpdate(before->figures.at(worker),archives,before.get(),0x40);
              need(finish.state&&finish.buildings&&finish.buildings->at(causeway).canalConstruction->phase==phase+1,"causeway main phase completes");
              auto after=std::make_unique<OriginalFigureUpdateContext>(*before);after->figures.at(worker)=*finish.state;after->buildings=finish.buildings;
              if(finish.services)after->services=finish.services;if(finish.canalActiveJobs)after->canalActiveJobs=finish.canalActiveJobs;
              need(originalCombinedPalacePhaseRedraw(*stage13,*before,*after),"causeway main phase redraws");
              originalCombinedCommitPalaceCarpenters(*stage13,*after);stage13->figures=*after;
              stage13->process.wildlifeCounter=stage13->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*stage13,rolloverOrder).empty()&&
                   std::all_of(stage13->buildingContext->monumentRegistry->begin()+76,
                       stage13->buildingContext->monumentRegistry->begin()+79,[phase](const auto& row){return row.phase==phase+1;}),
                   "causeway companion phases advance");}
          stage13->process.wildlifeCounter=stage13->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage13,rolloverOrder).empty()&&stage13->buildingContext->monumentRegistry->front().stage==14,
               "completed causeway reaches stage fourteen");
          stageOneSnapshot.world.city=*stage13;stageOneSnapshot.world.continuation.initialFigures=stage13->figures;
          const auto stage14Ids=OriginalKernelIdentities::loaded(stage13->figures.figures,error);need(bool(stage14Ids),"stage-fourteen identities");
          stageOneSnapshot.world.ledger=stage14Ids->persistent();const auto stage14Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!stage14Bytes)throw std::runtime_error(error);auto stage14World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage14Bytes,error));
          if(!*stage14World)throw std::runtime_error(error);auto stage14=std::make_unique<OriginalCombinedState>((*stage14World)->world.city);
          auto missingCourtyard=std::make_unique<OriginalCombinedState>(*stage14);missingCourtyard->palaceWork->bodyPhaseOneImage.reset();
          need(!originalCombinedPalaceCourtyard(*missingCourtyard)&&missingCourtyard->buildingContext->monumentRegistry->at(79).phase==0,
               "missing courtyard art leaves all six parts unchanged");
          stage14->process.wildlifeCounter=stage14->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage14,rolloverOrder).empty()&&
               std::all_of(stage14->buildingContext->monumentRegistry->begin()+79,
                   stage14->buildingContext->monumentRegistry->begin()+85,[](const auto& row){return row.phase==1;}),
               "courtyard advances all six automatic parts");
          const auto& cornerFoot=stage14->buildings.at(stage14->buildingContext->monumentRegistry->at(79).slot).state.building;
          const auto& centerFoot=stage14->buildings.at(stage14->buildingContext->monumentRegistry->at(80).slot).state.building;
          const size_t corner=*stage14->figures.cropBase+cornerFoot.x+228*cornerFoot.y,center=*stage14->figures.cropBase+centerFoot.x+228*centerFoot.y;
          const auto& ground14=stage14->buildingContext->resourceGrowth->surface;
          need(ground14.image[corner]==((6u<<14)|3048)&&ground14.draw[corner]==0x40&&(ground14.subTile[corner]&31)==0&&
               ground14.image[center]==((6u<<14)|3045)&&(ground14.subTile[center]&31)==1,
               "courtyard corners and directional center use distinct original draw modes");
          stageOneSnapshot.world.city=*stage14;stageOneSnapshot.world.continuation.initialFigures=stage14->figures;
          stageOneSnapshot.world.terrain.map.flags=stage14->figures.terrain;stageOneSnapshot.world.scene.shown.surface.terrain=stage14->figures.terrain;
          const auto courtBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!courtBytes)throw std::runtime_error(error);
          auto courtWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*courtBytes,error));
          if(!*courtWorld)throw std::runtime_error(error);*stage14=(*courtWorld)->world.city;
          stage14->process.wildlifeCounter=stage14->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage14,rolloverOrder).empty()&&stage14->buildingContext->monumentRegistry->front().stage==15,
               "recovered courtyard advances to stage fifteen");
          stageOneSnapshot.world.city=*stage14;stageOneSnapshot.world.continuation.initialFigures=stage14->figures;
          const auto stage15Bytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!stage15Bytes)throw std::runtime_error(error);
          auto stage15World=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stage15Bytes,error));
          if(!*stage15World)throw std::runtime_error(error);auto stage15=std::make_unique<OriginalCombinedState>((*stage15World)->world.city);
          auto& stoneStock=*stage15->figures.buildings->at(180).storage;for(auto& bay:stoneStock)bay.amount=0;
          stoneStock.front().resource=20;stoneStock.front().amount=99;stage15->figures.goods->warehouse[20]=99;
          stage15->process.wildlifeCounter=stage15->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*stage15,rolloverOrder).empty()&&stage15->palaceWork->timberQueue.size()==4&&
               stage15->palaceWork->timberOrders.empty()&&stoneStock.front().amount==99,"short stone preserves the four ordered requests");
          stoneStock.front().amount=100;stage15->figures.goods->warehouse[20]=100;
          auto failedStone=std::make_unique<OriginalCombinedState>(*stage15);failedStone->figures.freeSlots.clear();
          need(!originalPalaceFinalStone(*failedStone,*failedStone->buildingContext->monumentRegistry).empty()&&
               failedStone->figures.buildings->at(180).storage->front().amount==100&&failedStone->palaceWork->timberQueue.size()==4,
               "failed stone cart allocation preserves all stock and requests");
          need(originalPalaceFinalStone(*stage15,*stage15->buildingContext->monumentRegistry).empty()&&
               stage15->palaceWork->timberOrders.size()==1&&stage15->palaceWork->timberOrders.front().parts.size()==4&&
               stage15->figures.goods->warehouse[20]==0,"final stone order debits 100 and retains four parts");
          const auto stoneCart=stage15->palaceWork->timberOrders.front().cart;
          need(stage15->figures.figures.at(stoneCart).subtype==20&&stage15->figures.figures.at(stoneCart).amount==100,
               "final cart carries real stone");
          stageOneSnapshot.world.city=*stage15;stageOneSnapshot.world.continuation.initialFigures=stage15->figures;
          const auto stoneIds=OriginalKernelIdentities::loaded(stage15->figures.figures,error);need(bool(stoneIds),"stone cart identities");
          stageOneSnapshot.world.ledger=stoneIds->persistent();const auto stoneBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!stoneBytes)throw std::runtime_error(error);auto stoneWorld=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stoneBytes,error));
          if(!*stoneWorld)throw std::runtime_error(error);auto stoneArrival=std::make_unique<OriginalCombinedState>((*stoneWorld)->world.city);
          need(originalCombinedPreparePalaceTimber(*stoneArrival)&&stoneArrival->figures.palaceTimberRequests->size()==4,
               "final stone requests survive cold recovery");
          const auto firstStone=originalGoodsFirstUpdate(stoneArrival->figures.figures.at(stoneCart),archives,&stoneArrival->figures,0x40);
          need(firstStone.state&&firstStone.state->amount==100,"restored final stone cart advances without losing cargo");
          auto landedStone=stoneArrival->figures.figures.at(stoneCart);landedStone.action=20;
          need(originalPalaceCartUnload(stoneArrival->figures,landedStone)&&landedStone.amount==0&&
               stoneArrival->figures.palaceTimberBalances->size()==4,"final stone delivery credits all four parts");
          for(size_t n=85;n<89;++n){const auto part=stoneArrival->buildingContext->monumentRegistry->at(n).slot;
              need(stoneArrival->figures.palaceTimberBalances->at(part)==25&&
                   stoneArrival->figures.buildings->at(part).canalConstruction->palaceStoneBalance==25,"each final part receives 25 stone at +38");}
          stoneArrival->figures.figures.at(stoneCart)=landedStone;originalCombinedCommitPalaceTimber(*stoneArrival,stoneArrival->figures);
          stageOneSnapshot.world.city=*stoneArrival;stageOneSnapshot.world.continuation.initialFigures=stoneArrival->figures;
          const auto stoneDoneBytes=encodeOriginalAppWorld(stageOneSnapshot,error);if(!stoneDoneBytes)throw std::runtime_error(error);
          auto stoneDone=std::make_unique<std::optional<OriginalAppWorld>>(decodeOriginalAppWorld(*stoneDoneBytes,error));
          if(!*stoneDone)throw std::runtime_error(error);auto suppliedStone=std::make_unique<OriginalCombinedState>((*stoneDone)->world.city);
          auto& masonGuild=suppliedStone->buildings.at(190).state;masonGuild.building.type=235;
          masonGuild.inputs.supplierStatus=0;masonGuild.inputs.primaryFigure=0;masonGuild.inputs.workers=27;
          auto& masonLink=suppliedStone->figures.buildings->at(190);masonLink.type=235;masonLink.workers=27;
          masonLink.canalCampWorkers=0;masonLink.primaryFigure=0;
          suppliedStone->buildingContext->employmentModel->operator[](235)=27;suppliedStone->figures.modelSpeeds[82]=6;
          suppliedStone->palaceWork->finalStepDurations=std::array<int,2>{160,80};
          suppliedStone->palaceWork->finalStepImage=(4u<<14)|3100;
          suppliedStone->process.wildlifeCounter=suppliedStone->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*suppliedStone,rolloverOrder).empty()&&suppliedStone->palaceWork->carpenterTravel.size()==1,
               "supplied final stone dispatches a mason from the staffed guild");
          const auto mason=suppliedStone->palaceWork->carpenterTravel.begin()->first;
          const auto finalPart=suppliedStone->palaceWork->carpenterTravel.begin()->second;
          need(suppliedStone->figures.figures.at(mason).type==82&&originalCombinedPreparePalaceCarpenters(*suppliedStone),
               "final mason and manager are bound");
          auto& masonContext=suppliedStone->figures;masonContext.cellHeads.assign(51984,0);
          auto& isolatedMason=masonContext.figures.at(mason);isolatedMason.next=0;
          masonContext.cellHeads.at(originalFigureDrawCell(isolatedMason))=uint16_t(mason);
          bool masonClaimed=false;for(int tick=0;tick<300&&!masonClaimed;++tick){
              const auto update=originalStoneMasonFirstUpdate(masonContext.figures.at(mason),archives,&masonContext,0x40);
              need(bool(update.state),"final mason approaches the supplied part");masonContext.figures.at(mason)=*update.state;
              if(update.services)masonContext.services=update.services;if(update.buildings)masonContext.buildings=update.buildings;
              if(update.cellHeads)masonContext.cellHeads=*update.cellHeads;if(update.canalWaitingParts)masonContext.canalWaitingParts=update.canalWaitingParts;
              if(update.canalAssignedJobs)masonContext.canalAssignedJobs=update.canalAssignedJobs;
              if(update.canalTravelJobs)masonContext.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)masonContext.canalActiveJobs=update.canalActiveJobs;
              for(const auto& write:update.linkedWrites)masonContext.figures.at(write.first)=write.second;masonClaimed=update.state->action==9;}
          need(masonClaimed&&masonContext.buildings->at(finalPart).canalPartWorker==int32_t(mason),"final mason claims its part");
          originalCombinedCommitPalaceCarpenters(*suppliedStone,masonContext);
          need(originalCombinedPreparePalaceCarpenters(*suppliedStone)&&masonContext.canalWorkDuration==160,
               "final mason uses the installed step duration");
          auto startMason=originalStoneMasonFirstUpdate(masonContext.figures.at(mason),archives,&masonContext,0x40);
          need(startMason.state&&startMason.state->action==10,"supplied final step starts masonry");
          masonContext.figures.at(mason)=*startMason.state;if(startMason.buildings)masonContext.buildings=startMason.buildings;
          for(int tick=0;tick<159;++tick){const auto update=originalStoneMasonFirstUpdate(masonContext.figures.at(mason),archives,&masonContext,0x40);
              need(bool(update.state),"final masonry advances its model timer");masonContext.figures.at(mason)=*update.state;
              if(update.buildings)masonContext.buildings=update.buildings;}
          const auto& unfinished=*masonContext.buildings->at(finalPart).canalConstruction;
          need(unfinished.workTicks==159&&unfinished.phase==0&&unfinished.palaceStoneBalance==25,
               "unfinished final step retains its stone and phase");
          stageOneSnapshot.world.city=*suppliedStone;stageOneSnapshot.world.continuation.initialFigures=masonContext;
          const auto masonIds=OriginalKernelIdentities::loaded(masonContext.figures,error);need(bool(masonIds),"final mason identities");
          stageOneSnapshot.world.ledger=masonIds->persistent();const auto masonBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!masonBytes)throw std::runtime_error(error);auto masonWorld=decodeOriginalAppWorld(*masonBytes,error);
          if(!masonWorld)throw std::runtime_error(error);auto recoveredMason=std::make_unique<OriginalCombinedState>(masonWorld->world.city);
          need(originalCombinedPreparePalaceCarpenters(*recoveredMason)&&
               recoveredMason->figures.buildings->at(finalPart).canalConstruction->workTicks==159&&
               recoveredMason->figures.canalWorkDuration==160,"final masonry timer and manager survive cold recovery");
          const auto finalTick=originalStoneMasonFirstUpdate(masonContext.figures.at(mason),archives,&masonContext,0x40);
          need(finalTick.state&&finalTick.state->action==11&&finalTick.buildings,"final masonry finishes and starts the return route");
          auto finalContext=masonContext;finalContext.figures.at(mason)=*finalTick.state;finalContext.buildings=finalTick.buildings;
          if(finalTick.services)finalContext.services=finalTick.services;if(finalTick.canalActiveJobs)finalContext.canalActiveJobs=finalTick.canalActiveJobs;
          auto missingStep=std::make_unique<OriginalCombinedState>(*suppliedStone);missingStep->palaceWork->finalStepImage.reset();
          need(!originalCombinedPalacePhaseRedraw(*missingStep,masonContext,finalContext)&&
               missingStep->buildingContext->monumentRegistry->at(finalPart-missingStep->buildingContext->monumentRegistry->front().slot).phase==0,
               "missing final step art preserves the part phase");
          need(originalCombinedPalacePhaseRedraw(*suppliedStone,masonContext,finalContext)&&
               suppliedStone->buildingContext->monumentRegistry->at(finalPart-suppliedStone->buildingContext->monumentRegistry->front().slot).phase==1&&
               finalContext.buildings->at(finalPart).canalConstruction->palaceStoneBalance==0&&
               !suppliedStone->palaceWork->timberBalances.count(finalPart),"final redraw advances the phase and consumes its real stone");
          const auto& stepFoot=suppliedStone->buildings.at(finalPart).state.building;
          const size_t stepCell=*masonContext.cropBase+stepFoot.x+228*stepFoot.y;
          const size_t ordinal=finalPart-suppliedStone->buildingContext->monumentRegistry->front().slot;
          need(suppliedStone->buildingContext->resourceGrowth->surface.image.at(stepCell)==((4u<<14)|3100)+(ordinal==85||ordinal==87?2:3),
               "final step selects its directional entrance image");
          originalCombinedCommitPalaceCarpenters(*suppliedStone,finalContext);suppliedStone->figures=std::move(finalContext);
          const auto goalCount=[&](){auto goalContext=*suppliedStone->buildingContext;
              auto& kinds=goalContext.monumentDefinitions->at(82);kinds.assign(153,1);
              std::fill(kinds.begin()+64,kinds.begin()+76,9);std::fill(kinds.begin()+76,kinds.begin()+79,13);
              std::fill(kinds.begin()+79,kinds.begin()+89,3);
              goalContext.buildings.emplace();goalContext.buildingInputs.emplace();
              OriginalScenarioGoal goal;goal.kind=OriginalScenarioGoal::Kind::Monument;goal.selector=82;
              bool satisfied=false;const auto status=originalBuildingMonumentGoalResult(goalContext,goal,satisfied,2);
              need(status==OriginalBuildingUpdateBlocker::None,"palace goal is computable");return goal.current;};
          for(int completed=1;completed<4;++completed){
              auto& ctx=suppliedStone->figures;const size_t previous=completed==1?mason:size_t(suppliedStone->buildings.at(190).state.inputs.primaryFigure);
              bool retired=false;for(int tick=0;tick<300&&!retired;++tick){const auto update=originalStoneMasonFirstUpdate(ctx.figures.at(previous),archives,&ctx,0x40);
                  need(bool(update.state),"final mason returns to its guild");ctx.figures.at(previous)=*update.state;
                  if(update.buildings)ctx.buildings=update.buildings;if(update.services)ctx.services=update.services;
                  if(update.cellHeads)ctx.cellHeads=*update.cellHeads;for(const auto& write:update.linkedWrites)ctx.figures.at(write.first)=write.second;
                  retired=update.state->alive==2;}
              need(retired&&originalFigureRemoveArrivedWorkerWrites(ctx.figures.at(previous),ctx),"returned mason releases its figure slot");
              suppliedStone->buildings.at(190).state.inputs.supplierStatus=0;suppliedStone->buildings.at(190).state.inputs.primaryFigure=0;
              suppliedStone->process.wildlifeCounter=suppliedStone->process.wildlifePeriod;rolloverOrder.clear();
              need(originalCombinedAfterFigures(*suppliedStone,rolloverOrder).empty()&&suppliedStone->palaceWork->carpenterTravel.size()==1,
                   "remaining supplied step dispatches a mason");
              const size_t next=suppliedStone->palaceWork->carpenterTravel.begin()->first;
              const size_t nextPart=suppliedStone->palaceWork->carpenterTravel.begin()->second;
              if(completed==3)need(goalCount()==0,"a palace missing one step does not satisfy its goal");
              need(originalCombinedPreparePalaceCarpenters(*suppliedStone),"remaining mason manager binds");
              bool arrived=false;for(int tick=0;tick<300&&!arrived;++tick){const auto update=originalStoneMasonFirstUpdate(ctx.figures.at(next),archives,&ctx,0x40);
                  need(bool(update.state),"remaining mason reaches its step");ctx.figures.at(next)=*update.state;
                  if(update.buildings)ctx.buildings=update.buildings;if(update.services)ctx.services=update.services;
                  if(update.cellHeads)ctx.cellHeads=*update.cellHeads;if(update.canalWaitingParts)ctx.canalWaitingParts=update.canalWaitingParts;
                  if(update.canalAssignedJobs)ctx.canalAssignedJobs=update.canalAssignedJobs;
                  if(update.canalTravelJobs)ctx.canalTravelJobs=update.canalTravelJobs;if(update.canalActiveJobs)ctx.canalActiveJobs=update.canalActiveJobs;
                  for(const auto& write:update.linkedWrites)ctx.figures.at(write.first)=write.second;arrived=update.state->action==9;}
              need(arrived,"remaining mason claims its step");originalCombinedCommitPalaceCarpenters(*suppliedStone,ctx);
              need(originalCombinedPreparePalaceCarpenters(*suppliedStone),"remaining active step binds");
              for(int tick=0;tick<160;++tick){const auto update=originalStoneMasonFirstUpdate(ctx.figures.at(next),archives,&ctx,0x40);
                  need(bool(update.state),"remaining mason completes work");ctx.figures.at(next)=*update.state;if(update.buildings)ctx.buildings=update.buildings;}
              auto before=std::make_unique<OriginalFigureUpdateContext>(ctx);
              const auto done=originalStoneMasonFirstUpdate(ctx.figures.at(next),archives,&ctx,0x40);
              need(done.state&&done.buildings&&done.state->action==11,"remaining step completes");
              auto after=std::make_unique<OriginalFigureUpdateContext>(ctx);after->figures.at(next)=*done.state;after->buildings=done.buildings;
              if(done.services)after->services=done.services;if(done.canalActiveJobs)after->canalActiveJobs=done.canalActiveJobs;
              need(originalCombinedPalacePhaseRedraw(*suppliedStone,*before,*after)&&
                   after->buildings->at(nextPart).canalConstruction->palaceStoneBalance==0,"remaining step consumes and redraws");
              originalCombinedCommitPalaceCarpenters(*suppliedStone,*after);suppliedStone->figures=*after;
          }
          suppliedStone->process.wildlifeCounter=suppliedStone->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*suppliedStone,rolloverOrder).empty()&&
               suppliedStone->buildingContext->monumentRegistry->front().stage==16&&goalCount()==1,
               "four completed steps advance the palace manager and satisfy the goal");
          stageOneSnapshot.world.city=*suppliedStone;stageOneSnapshot.world.continuation.initialFigures=suppliedStone->figures;
          const auto completeIds=OriginalKernelIdentities::loaded(suppliedStone->figures.figures,error);need(bool(completeIds),"completed palace identities");
          stageOneSnapshot.world.ledger=completeIds->persistent();const auto completeBytes=encodeOriginalAppWorld(stageOneSnapshot,error);
          if(!completeBytes)throw std::runtime_error(error);auto completeWorld=decodeOriginalAppWorld(*completeBytes,error);
          if(!completeWorld)throw std::runtime_error(error);auto completeCity=std::make_unique<OriginalCombinedState>(completeWorld->world.city);
          completeCity->process.wildlifeCounter=completeCity->process.wildlifePeriod;rolloverOrder.clear();
          need(originalCombinedAfterFigures(*completeCity,rolloverOrder).empty()&&completeCity->buildingContext->monumentRegistry->front().stage==16,
               "completed palace manager survives recovery and its next scan");
          const size_t returning=size_t(completeCity->buildings.at(190).state.inputs.primaryFigure);
          const auto resumedReturn=originalStoneMasonFirstUpdate(completeCity->figures.figures.at(returning),archives,&completeCity->figures,0x40);
          need(bool(resumedReturn.state),"the last returning mason advances on the first frame after recovery");}

         snapshot.world.city.palaceWork=resumed.palaceWork;snapshot.world.city.buildingContext=resumed.buildingContext;
         snapshot.world.city.figures=after;snapshot.world.continuation.initialFigures=after;
         const auto completedBytes=encodeOriginalAppWorld(snapshot,error);if(!completedBytes)throw std::runtime_error(error);
         const auto completed=decodeOriginalAppWorld(*completedBytes,error);if(!completed)throw std::runtime_error(error);
         need(completed->world.city.buildingContext->monumentRegistry->at(job-2).phase==1&&
              completed->world.city.palaceWork->foundationPhaseOneImages==resumed.palaceWork->foundationPhaseOneImages&&
              completed->world.city.figures.figures.at(worker).action==11,
              "cold recovery retains the redrawn phase and returning carpenter");
         after=completed->world.city.figures;
         bool retired=false;for(int tick=0;tick<300&&!retired;++tick){
             const auto update=originalPalaceCarpenterFirstUpdate(after.figures.at(worker),archives,&after,0x40);
             need(bool(update.state),"returning carpenter update is computable");after.figures.at(worker)=*update.state;
             if(update.services)after.services=update.services;if(update.buildings)after.buildings=update.buildings;
             if(update.cellHeads)after.cellHeads=*update.cellHeads;
             for(const auto& write:update.linkedWrites)after.figures.at(write.first)=write.second;
             retired=after.figures.at(worker).alive==2;
         }
         need(retired&&after.buildings->at(190).canalCampWorkers==0&&after.buildings->at(190).primaryFigure==0,
              "the carpenter returns to the guild and releases its busy count");
         auto retiredWorker=after.figures.at(worker);
         need(originalFigureRemoveArrivedWorkerWrites(retiredWorker,after)&&retiredWorker.alive==0,
              "the returned carpenter leaves the live figure pool through generic cleanup");
        }
        originalCombinedCommitPalaceCarpenters(committed,moving);
        need(committed.palaceWork->carpenterTravel.empty()&&committed.palaceWork->carpenterActive.at(worker)==job&&
             std::find(committed.palaceWork->timberJobs->begin(),committed.palaceWork->timberJobs->end(),job)==committed.palaceWork->timberJobs->end(),
             "claimed job moves from waiting and traveling to the persisted active queue");
        original_world_codec_detail::Writer activeWriter;activeWriter.v2=true;activeWriter.value(*committed.palaceWork);
        original_world_codec_detail::Reader activeReader(activeWriter.bytes);activeReader.v2=true;OriginalPalaceWork resumed;
        activeReader.value(resumed);need(resumed.carpenterActive==committed.palaceWork->carpenterActive,
             "active carpenter assignment survives checkpoint encoding");}
    work.timberQueue.back()=work.timberOrders.front().parts.front();
    need(!originalPalaceFoundationBound(work,rows),"duplicate in-flight timber request rejected");
}

void canalMaterialRequestTest(){
    // 5799B0: plan phases 0/1 ask for subtype102 and no material; the phase-two
    // row asks for resource20 and 400.0 minus the saved integer balance.
    const auto first=originalCanalStageRequirement(0,std::nullopt);
    const auto second=originalCanalStageRequirement(1,std::nullopt);
    need(first&&first->workerType==kOriginalCanalLaborerType&&
         first->requirement==kOriginalCanalWorkerRequirement&&first->amount==0&&
         second&&second->workerType==kOriginalCanalLaborerType&&
         second->requirement==kOriginalCanalWorkerRequirement&&second->amount==0,
         "worker stages keep the traced zero-material requirement without a balance");
    const auto full=originalCanalStageRequirement(2,0);
    const auto partial=originalCanalStageRequirement(2,137);
    const auto complete=originalCanalStageRequirement(2,400);
    const auto over=originalCanalStageRequirement(2,401);
    need(full&&full->workerType==kOriginalCanalMasonType&&full->requirement==kOriginalCanalStoneResource&&
         full->amount==400&&partial&&partial->amount==263&&complete&&complete->amount==0&&
         over&&over->amount==-1,
         "phase two subtracts the saved balance from 400 and keeps the signed result");
    need(!originalCanalStageRequirement(2,std::nullopt)&&!originalCanalStageRequirement(3,0)&&
         !originalCanalStageRequirement(2,INT32_MIN),
         "an undecoded balance, another phase or an overflowing subtraction refuses");
    need(originalCanalCartCount(0)==0&&originalCanalCartCount(-1)==0&&
         originalCanalCartCount(1)==1&&originalCanalCartCount(400)==1&&
         originalCanalCartCount(401)==2&&originalCanalCartCount(800)==2,
         "a cart carries 400 stone and a non-positive requirement orders nothing");
    std::vector<int32_t> balances(33,400);
    balances[0]=0;balances[1]=137;balances[2]=399;balances[4]=401;balances[5]=300;
    auto city=canalMaterialCity(2,balances,true);
    const auto& parts=*city->buildingContext->monumentRegistry;
    const auto plan=originalCanalPlanMaterialRequests({},parts,*city->figures.buildings);
    need(plan.status==OriginalCanalMaterialPlanStatus::Ok&&plan.added==4&&plan.pending==4&&
         plan.requests.size()==4&&plan.requests[0].part==1&&plan.requests[0].amount==400&&
         plan.requests[0].carts==1&&plan.requests[1].part==2&&plan.requests[1].amount==263&&
         plan.requests[2].part==3&&plan.requests[2].amount==1&&plan.requests[3].part==6&&
         plan.requests[3].amount==100,
         "the 33-part phase-two scan orders only parts below400 in each section's own balance");
    const auto repeat=originalCanalPlanMaterialRequests(plan.requests,parts,*city->figures.buildings);
    bool same=true;for(size_t i=0;i<plan.requests.size();++i){const auto& a=plan.requests[i];const auto& b=repeat.requests[i];
        same&=a.part==b.part&&a.stage==b.stage&&a.resource==b.resource&&a.amount==b.amount&&a.carts==b.carts;}
    need(repeat.status==OriginalCanalMaterialPlanStatus::Ok&&repeat.added==0&&
         repeat.pending==4&&repeat.requests.size()==plan.requests.size()&&same,
         "a second scan leaves the four pending section orders unchanged");
    auto missing=canalMaterialCity(2,balances,false);
    const auto noBalance=originalCanalPlanMaterialRequests({},
        *missing->buildingContext->monumentRegistry,*missing->figures.buildings);
    need(noBalance.status==OriginalCanalMaterialPlanStatus::MissingBalance&&noBalance.requests.empty()&&
         noBalance.added==0,"an undecoded tail+56 balance cannot stand in for the saved material count");
    auto wrongShape=canalMaterialCity(2,balances,true);
    wrongShape->buildingContext->monumentRegistry->at(6).part=7;
    need(originalCanalPlanMaterialRequests({},*wrongShape->buildingContext->monumentRegistry,
         *wrongShape->figures.buildings).status==OriginalCanalMaterialPlanStatus::InconsistentPart,
         "a part ordinal that no longer matches its section refuses the scan");
    std::vector<uint32_t> order;
    auto refused=canalMaterialCity(2,balances,true);
    need(originalCombinedAfterFigures(*refused,order).empty()&&
         refused->canalWork->materialRequests.size()==4&&
         refused->canalWork->cartOrders.empty()&&
         refused->process.wildlifeCounter==0&&refused->process.wildlifePeriod==50&&
         refused->buildingContext->monumentRegistry->size()==33&&
         refused->buildingContext->monumentRegistry->front().stage==2,
         "the due phase-two pass publishes the four +30 jobs and waits without a stone source");
    auto covered=canalMaterialCity(2,std::vector<int32_t>(33,400),true);
    need(originalCombinedAfterFigures(*covered,order)=="canal_materials_complete_worker_unbound"&&
         covered->canalWork->materialRequests.empty(),
         "a fully delivered section boundary stops before any unmasked worker dispatch");
    auto rollover=canalMaterialCity(1,balances,true);
    need(originalCombinedAfterFigures(*rollover,order)=="canal_material_rollover_inputs"&&
         rollover->canalWork->materialRequests.empty()&&rollover->process.wildlifeCounter==30&&
         rollover->buildingContext->monumentRegistry->front().stage==1,
         "a missing material plan keeps the previous stage and the due timer");
    rollover->canalWork->phaseTwoPlan=true;
    need(originalCombinedAfterFigures(*rollover,order).empty()&&
         rollover->canalWork->materialRequests.size()==4&&
         rollover->buildingContext->monumentRegistry->front().stage==2&&rollover->process.wildlifeCounter==0,
         "the installed [2,3) row begins when all sections finish the labor interval");
    auto labor=canalMaterialCity(0,balances,true);
    need(originalCombinedCanalMaterialBoundary(*labor,*labor->buildingContext->monumentRegistry).empty(),
         "the phase-zero worker scans are not intercepted by the material boundary");
    // Synthetic state: no original save has yet reached this stage.
    auto finished=canalMaterialCity(2,balances,true);finished->canalWork->phaseTwoPlan=true;
    finished->buildingContext->statistics.emplace();finished->buildingContext->statistics->religionBonusEnabled=false;
    // AppCityPlayback leaves the bonus value unbound when religion bonuses are disabled.
    for(auto& row:*finished->buildingContext->monumentRegistry){row.phase=3;
        auto& part=finished->figures.buildings->at(row.slot);part.canalConstruction->phase=3;
        part.canalConstruction->materialBalance=0;part.canalConstruction->remainingResetFieldsZero=true;part.canalPartWorker=0;
        finished->postFigureRegistry[row.slot].type0x14=83;}
    auto enabledWithoutBonus=*finished;
    enabledWithoutBonus.buildingContext->statistics->religionBonusEnabled=true;
    need(!originalCombinedCanalMaterialStageComplete(enabledWithoutBonus),
         "the enabled religion bonus requires its value before choosing the monument profile");
    auto blocked=*finished;blocked.canalWork->travelJobs.emplace(9,1);
    need(!originalCombinedCanalMaterialStageComplete(blocked)&&
         blocked.buildingContext->monumentRegistry->front().stage==2,
         "a live process queue prevents the material rollover");
    need(originalCombinedAfterFigures(*finished,order).empty()&&
         finished->buildingContext->monumentRegistry->front().stage==3,
         "the due pass advances the completed installed material row once");
    auto& work=*finished->canalWork;work.phaseThreePlan=work.phaseFourPlan=true;
    work.completedImageBase=(6u<<14)|100u;work.roadParts=std::vector<uint8_t>(33,0);work.roadParts->at(1)=1;
    auto& ground=*finished->buildingContext;ground.resourceGrowth.emplace();auto& surface=ground.resourceGrowth->surface;
    surface.image.assign(51984,55);surface.draw.assign(51984,0);surface.subTile.assign(51984,0xa0);
    surface.terrain.assign(51984,0);ground.resourceGrowth->owners.assign(51984,0);
    ground.terrain=std::vector<uint32_t>(51984,0);ground.terrainOwners=std::vector<uint16_t>(51984,0);
    ground.movement.emplace().cells.assign(51984,0);finished->figures.passability.emplace().cells.assign(51984,0);
    ground.movement->fullMovementMasks=true;finished->figures.passability->fullMovementMasks=true;
    finished->figures.cropBase=0;finished->figures.activeSide=228;finished->figures.terrain.assign(51984,0);
    finished->figures.buildingOwners.assign(51984,0);finished->figures.movementMasks.assign(51984,0);
    finished->rebuiltMovementTerrain=std::vector<uint32_t>(51984,0);
    for(size_t i=0;i<33;++i){const auto slot=i+1;OriginalBuildingFootprint building;
        building.slot=slot;building.type=83;building.x=uint16_t(i*4);building.y=0;building.size=4;
        OriginalBuildingUpdateInputs input;input.alive=1;input.identity=slot;input.model=int16_t(i);
        finished->buildings.emplace(slot,OriginalCombinedBuilding{{building,input,std::nullopt},
            OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){const size_t at=i*4+x+y*228;
            surface.terrain[at]=ground.terrain->at(at)=finished->figures.terrain[at]=finished->rebuiltMovementTerrain->at(at)=0x10000088u;
            ground.terrainOwners->at(at)=finished->figures.buildingOwners[at]=ground.resourceGrowth->owners[at]=uint16_t(slot);}}
    work.phaseOnePlan=work.containersBound=true;
    need(originalCombinedTrackedCanal(*finished)==1,"a month end between material rollover and automatic work recognizes the stage-three registry");
    auto rejected=*finished;rejected.canalWork->roadParts.reset();
    need(!originalCombinedCanalAutomatic(rejected)&&rejected.buildingContext->monumentRegistry->front().phase==3&&
         rejected.buildingContext->resourceGrowth->surface.image[0]==55,
         "missing installed road inputs roll back the complete automatic batch");
    rejected.process.wildlifeCounter=50;
    need(originalCombinedAfterFigures(rejected,order)=="canal_automatic_phase_redraw_unbound"&&
         rejected.process.wildlifeCounter==50&&rejected.buildingContext->monumentRegistry->front().phase==3&&
         rejected.buildingContext->resourceGrowth->surface.image[0]==55,
         "the normal due pass refuses missing redraw inputs before publishing any batch writes");
    finished->process.wildlifeCounter=50;
    need(originalCombinedAfterFigures(*finished,order).empty()&&
         finished->buildingContext->monumentRegistry->front().stage==3&&
         finished->buildingContext->monumentRegistry->back().phase==4&&
         finished->figures.buildings->at(33).canalConstruction->phase==4&&
         finished->buildingContext->resourceGrowth->surface.image[0]==((6u<<14)|101u)&&
         finished->figures.movementMasks[4+2]==4&&finished->figures.movementMasks[4]==0x20,
         "the due automatic batch sets all 33 phases before stamping their installed road strips");
    finished->process.wildlifeCounter=50;
    need(originalCombinedAfterFigures(*finished,order).empty()&&finished->buildingContext->monumentRegistry->front().stage==4,
         "the next due scan accepts the completed phase-three plan");
    const auto completeImage=finished->buildingContext->resourceGrowth->surface.image;
    finished->process.wildlifeCounter=50;
    need(originalCombinedAfterFigures(*finished,order).empty()&&finished->buildingContext->monumentRegistry->front().stage==4&&
         finished->buildingContext->monumentRegistry->front().phase==4&&
         finished->buildingContext->resourceGrowth->surface.image==completeImage,
         "the phase-four automatic row redraws without advancing to phase five");
}
void canalMasonDispatchTest(){
    auto state=canalMaterialCity(2,{399,400},true);
    auto& city=*state;auto& work=*city.canalWork;work.containersBound=true;
    auto& c=*city.buildingContext;auto& f=city.figures;
    c.cropBase=10000;c.scenarioFigurePlacementCheck=false;c.freshFigureHeapZero=true;
    c.statistics.emplace().religionBonusEnabled=false;
    c.employmentModel.emplace()[235]=27;c.poolHookRoadAccess.emplace();
    city.postFigureRegistry.resize(4);
    OriginalBuildingUpdateContext context(OriginalBuildingUpdateScope::AdmittedTicks,true);
    for(size_t slot=1;slot<=3;++slot){
        OriginalBuildingFootprint footprint;footprint.slot=slot;footprint.type=slot==3?235:83;
        footprint.x=int16_t(slot+1);footprint.y=5;
        OriginalBuildingUpdateInputs input;input.alive=1;input.enabled=1;input.identity=slot;
        input.model=slot==2?1:0;input.roadX=footprint.x;input.roadY=5;
        city.buildings.emplace(slot,OriginalCombinedBuilding{{footprint,input,std::nullopt},context});
        if(slot<=2)(*c.poolHookRoadAccess)[slot]={1,int16_t(footprint.x),5,1,true};
    }
    auto& guild=city.buildings.at(3).state.inputs;
    guild.workers=21;guild.supplierStatus=0;
    f.buildings->operator[](3).type=235;
    originalPostFigureRecordProfile0x56A910(work.profile);
    const auto& parts=*c.monumentRegistry;
    need(originalCombinedCanalMasonDispatch(city,parts).empty() &&
        work.waitingParts==std::vector<size_t>{2} && work.travelJobs.empty(),
        "a fully supplied section waits for guild staffing while its neighbor still needs a stone");
    f.services->allocationSerial=61;f.services->directions.resize(500000);
    f.speechCounters.emplace();f.speechCounts.emplace().at(254)=1;
    f.cellHeads.resize(51984);f.freeSlots={8,9};
    for(size_t n=0;n<2000;++n)f.figures[n].slot=n;
    auto& map=f.passability.emplace();map.fullMovementMasks=true;map.spawn.cropBase=*c.cropBase;
    map.cells.resize(51984);
    for(unsigned x=2;x<=4;++x)map.cells.at(*c.cropBase+5*228+x)=0xb0c;
    guild.workers=22;
    f.buildings->at(1).canalConstruction->materialBalance=400;
    std::vector<uint32_t> order;
    work.phaseOnePlan=true;
    need(originalCombinedTrackedCanal(city)==1,"the monthly goal check tracks a verified stage-two section registry");
    f.buildings->at(2).canalConstruction->materialBalance.reset();
    need(!originalCombinedTrackedCanal(city),"stage-two tracking requires each section's decoded balance");
    f.buildings->at(2).canalConstruction->materialBalance=400;
    const auto error=originalCombinedAfterFigures(city,order);
    need(error.empty() && work.waitingParts==std::vector<size_t>({2,1}) &&
        work.travelJobs.size()==1 && work.travelJobs.at(8)==2 && work.assignedJobs.at(2)==8,
        "the due manager admits one specialist, preserving the order in which sections were supplied");
    const auto& worker=f.figures.at(8);
    need(worker.type==82 && worker.alive==1 && worker.action==7 && worker.subtype==0 &&
        worker.owner==3 && worker.delivery==2 && worker.destinationX==3 && worker.destinationY==5 &&
        worker.route>0 && f.services->routeOwners.at(worker.route)==8 && guild.primaryFigure==8 &&
        guild.supplierStatus==1 && f.speechCounters->at(254)==1 && f.freeSlots==std::vector<size_t>{9},
        "the guild allocates a routed mason, consumes one speech choice and links the worker");
    need(originalCombinedCanalMasonDispatch(city,parts).empty() && f.freeSlots==std::vector<size_t>{9} &&
        work.travelJobs.size()==1,"a busy guild cannot dispatch a second mason");
}
OriginalFigureUpdateContext canalStoneSourceCity(){
    OriginalFigureUpdateContext f;f.buildings.emplace();f.goods.emplace();f.goods->policies.resize(1);
    f.goods->policies[0].accept[20]=0;f.goods->policies[0].trade[20]=0;
    f.activeSide=10;f.cropBase=((228-10)/2)*229;
    f.passability.emplace();f.passability->fullMovementMasks=true;
    f.passability->cells.assign(51984,4);f.passability->spawn.cropBase=*f.cropBase;
    f.roadNetworks.assign(51984,0);
    for(unsigned y=0;y<10;++y)for(unsigned x=0;x<10;++x)
        f.roadNetworks[size_t(*f.cropBase)+y*228+x]=1;
    OriginalFigureBuildingLink part;part.type=83;part.alive=1;part.roadX=2;part.roadY=2;
    part.canalConstruction.emplace();part.canalConstruction->phase=2;part.canalConstruction->materialBalance=0;
    part.canalConstruction->resourceFlags=0;
    f.buildings->emplace(1,part);
    const auto warehouse=[](int16_t x,int16_t y,uint32_t amount){
        OriginalFigureBuildingLink b;b.type=54;b.alive=1;b.roadAccess=1;b.roadX=x;b.roadY=y;b.storagePolicy=0;
        b.storage=std::vector<OriginalStorageCompartment>{{20,std::min<uint32_t>(amount,400),400},
            {20,amount>400?amount-400:0,400}};
        return b;};
    f.buildings->emplace(10,warehouse(4,4,700));
    f.buildings->emplace(11,warehouse(6,6,800));
    return f;
}
void canalMaterialWarehouseTest(){
    auto city=canalStoneSourceCity();
    const auto nearest=originalCanalStoneSource(city,1,400);
    need(nearest&&nearest->warehouse==10&&nearest->roadX==4&&nearest->roadY==4&&nearest->stock==700,
         "the phase-two search keeps the nearest reachable warehouse with enough stone");
    city.buildings->at(10).storage->at(0).amount=100;city.buildings->at(10).storage->at(1).amount=0;
    const auto farther=originalCanalStoneSource(city,1,400);
    need(farther&&farther->warehouse==11,
         "a warehouse with less than the cart load is skipped for the next stock");
    city.buildings->at(10).storage->at(0).amount=400;city.buildings->at(10).storage->at(1).amount=300;
    city.goods->policies[0].accept[20]=2;
    need(originalCanalStoneSource(city,1,400)&&originalCanalStoneSource(city,1,400)->warehouse==10,
         "the canal caller's flag1 still admits an accept byte of2");
    city.goods->policies[0].accept[20]=0;
    for(unsigned x=0;x<228;++x)city.passability->cells[size_t(*city.cropBase)+3*228+x]=0;
    need(!originalCanalStoneSource(city,1,400),
         "a warehouse cut off from the part by the movement grid is not a transport source");
    for(unsigned x=0;x<228;++x)city.passability->cells[size_t(*city.cropBase)+3*228+x]=4;
    city.roadNetworks[size_t(*city.cropBase)+4+228*4]=2;
    const auto other=originalCanalStoneSource(city,1,400);
    need(other&&other->warehouse==11,
         "a warehouse on another road component is not selected");
    city.roadNetworks[size_t(*city.cropBase)+4+228*4]=1;
    city.goods->unavailable[20]=1;
    need(!originalCanalStoneSource(city,1,400),
         "an unavailable resource stops the warehouse search before any debit");
    city.goods->unavailable[20]=0;
    city.buildings->at(10).storage->at(0).capacity=399;
    need(!originalCanalStoneSource(city,1,400),
         "an undecoded storage bay refuses instead of guessing capacity");
}
void genericMonumentConstructionTest(){
    struct Case {uint16_t type;int kind,phase,worker,resource,amount;bool sharedEntrance=false;};
    constexpr Case cases[]={{254,14,9,82,20,200},{256,14,8,10,0,0},{76,8,1,10,0,0},
        {92,19,5,80,16,400},{93,21,9,81,18,25},{76,8,0,10,0,0,true}};
    SG3Archive group;group.version=214;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
    group.bitmaps.emplace_back();group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> archives{{38,&group},{39,&group}};
    for(const auto& test:cases){
        OriginalCombinedState city;
        auto& c=city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
        auto& f=city.figures=canalStoneSourceCity();
        c.cropBase=f.cropBase;c.roadNetworks=f.roadNetworks;c.freshFigureHeapZero=true;c.scenarioFigurePlacementCheck=false;
        c.monumentRegistry.emplace().push_back({1,test.type,1,0,1,test.phase,0});
        c.monumentDefinitions.emplace()[test.type]={int8_t(test.kind)};
        c.genericMonumentStages[test.type]={{0,0,0,0,0,test.phase,test.phase+1,{{3}},{0}}};
        c.poolHookRoadAccess.emplace()[1]={1,2,2,std::nullopt,true};
        OriginalCombinedBuilding root{{},{OriginalBuildingUpdateScope::AdmittedTicks,true}};
        root.state.building.type=test.type;root.state.building.slot=1;
        root.state.inputs.alive=1;root.state.inputs.identity=1;
        city.buildings.emplace(1,root);
        const int guildType=originalGenericMonumentGuild(test.worker);
        auto guild=root;guild.state.building.type=uint16_t(guildType);guild.state.building.slot=2;
        guild.state.inputs.identity=2;guild.state.inputs.enabled=1;guild.state.inputs.supplierStatus=0;
        guild.state.building.x=guild.state.inputs.roadX=test.sharedEntrance?2:4;
        guild.state.building.y=guild.state.inputs.roadY=2;
        city.buildings.emplace(2,guild);c.employmentModel.emplace()[guildType]=10;
        auto& part=f.buildings->at(1);part.type=test.type;part.canalConstruction.reset();
        auto& source=f.buildings->operator[](2);source.type=uint16_t(guildType);source.alive=1;
        source.roadX=guild.state.inputs.roadX;source.roadY=2;
        f.buildings->erase(11);f.goods->warehouse.fill(0);
        if(test.resource){
            f.buildings->at(10).storage=std::vector<OriginalStorageCompartment>{{unsigned(test.resource),400,400}};
            f.goods->warehouse[test.resource]=400;
        }
        f.services.emplace().allocationSerial=1;f.services->directions.assign(500000,255);
        f.speechCounters.emplace();f.speechCounts.emplace().at(254)=1;
        for(size_t slot=0;slot<2000;++slot)f.figures[slot].slot=slot;
        f.freeSlots={20,21,22,23,24};f.cellHeads.assign(51984,0);
        f.terrain.assign(51984,0x40);f.movementMasks.assign(51984,4);
        f.elevation.assign(51984,0);f.buildingOwners.assign(51984,0);
        f.modelSpeeds[19]=f.modelSpeeds[test.worker]=6;
        f.models[19][0]=0;f.models[20][0]=0;f.models[test.worker][0]=1;
        need(originalBuildingAdvanceGenericMonument(c,1)==false,"a pending range cannot roll over early");
        auto dispatch=[&]{const auto error=originalCombinedGenericMonumentDispatch(city,1);need(error.empty(),error.c_str());};
        auto tick=[&]{
            const auto pass=originalFigureOrderedNextPass(f,archives);
            if(!pass.complete)throw std::runtime_error("generic monument "+std::to_string(test.type)+" walker "+
                std::to_string(pass.firstBlockedSlot)+" "+(pass.firstBlockedSlot?
                    originalFigureUpdateStatusName(pass.figures.at(pass.firstBlockedSlot).status):"pool inputs"));
            f=*pass.context;
            need(originalCombinedGenericMonumentPhases(city),"synchronize the constructed part");
        };
        dispatch();
        need(!city.buildings.at(2).state.inputs.primaryFigure,"an unstaffed guild cannot dispatch");
        if(test.resource){
            need(f.figures.at(20).type==19&&f.figures.at(20).amount==test.amount&&
                f.goods->warehouse[test.resource]==unsigned(400-test.amount),"material order debits the warehouse once");
            dispatch();need(f.freeSlots==std::vector<size_t>({23,24}),"an in-flight cart owns its part order");
            for(int n=0;n<200&&f.figures.at(20).alive;++n)tick();
            need(!f.figures.at(20).alive&&f.buildings->at(1).canalConstruction->materialBalance==test.amount,
                "cart credits the part and returns to the warehouse");
        }
        city.buildings.at(2).state.inputs.workers=10;
        dispatch();
        const auto worker=size_t(city.buildings.at(2).state.inputs.primaryFigure);
        need(worker&&f.figures.at(worker).type==test.worker,"the staffed guild dispatches a construction worker");
        need(test.sharedEntrance?f.figures.at(worker).direction==8:f.figures.at(worker).route>0,
            "the construction worker reaches a shared road directly or routes to the part");
        dispatch();need(f.buildings->at(1).canalPartWorker==int32_t(worker),"the claimed phase keeps its existing worker");
        for(int n=0;n<200&&f.figures.at(worker).alive;++n)tick();
        need(!f.figures.at(worker).alive&&f.buildings->at(2).canalCampWorkers==0&&
            f.buildings->at(1).canalConstruction->materialBalance==0&&c.monumentRegistry->front().phase==test.phase+1,
            "the worker completes its phase, consumes the material and releases the guild on return");
        need(originalBuildingAdvanceGenericMonument(c,1)==true&&c.monumentRegistry->front().stage==1,
            "the completed range rolls over on the manager's next scan");
        const auto percent=originalMonumentConstructionPercent(*c.monumentRegistry,&*c.monumentDefinitions,1);
        const int completed=test.sharedEntrance?50:test.type==256?90:100;
        need(percent&&*percent==completed,"completion scoring uses the updated part phase");
    }
}
void canalMaterialDispatchTest(){
    auto city=canalStoneSourceCity();
    city.services.emplace();city.services->allocationSerial=1;
    city.services->directions.assign(500000,255);
    city.goods->warehouse[20]=1500;
    city.figures.clear();for(size_t n=0;n<2000;++n){OriginalFigure f;f.slot=n;city.figures[n]=f;}
    city.freeSlots={20,21,22,23,24,25};city.cellHeads.assign(51984,0);
    OriginalCanalCartOrder order;
    need(originalCanalDispatchCart(city,1,400,order).empty()&&order.cart==20&&order.warehouse==10&&
         order.loaded==400,"a phase-two cart withdraws its full load from the selected warehouse");
    const auto& cart=city.figures.at(order.cart);
    need(cart.type==19&&cart.alive==1&&cart.action==19&&cart.subtype==20&&cart.amount==400&&
         cart.owner==10&&cart.delivery==1&&cart.movementMode==7&&cart.counter==30&&
         cart.homeX==4&&cart.homeY==4&&cart.destinationX==2&&cart.destinationY==2,
         "the leader carries the traced type/action/subtype/owner/delivery fields");
    const auto& second=city.figures.at(cart.follower);
    need(second.type==20&&second.alive==1&&second.action==6&&second.leaderLink==int16_t(order.cart)&&
         second.owner==0,"the first companion follows the leader on the traced nonzero branch");
    const auto& third=city.figures.at(second.follower);
    need(third.type==20&&third.alive==1&&third.action==8&&third.leaderLink==int16_t(second.slot)&&
         third.subtype==20,"the second companion carries the resource and follows the first");
    uint32_t stock=0;for(const auto& bay:*city.buildings->at(10).storage)if(bay.resource==20)stock+=bay.amount;
    need(stock==300&&city.goods->warehouse[20]==1100,
         "the warehouse bays and the resource pool both debit the withdrawn stone");
    OriginalFigure arriving=cart;arriving.action=20;arriving.amount=400;arriving.x=arriving.y=2;
    {auto unbound=city;auto rollback=arriving;unbound.services->directions.clear();
        need(!originalCanalCartUnload(unbound,rollback)&&rollback.action==20&&rollback.amount==400&&
             unbound.buildings->at(1).canalConstruction->materialBalance==0,
             "a missing return-route pool rolls back both the stone credit and cart fields");}
    {auto empty=city;auto returning=arriving;returning.amount=0;
        empty.buildings->at(1).canalConstruction->remainingResetFieldsZero=true;
        need(originalCanalCartUnload(empty,returning)&&
             empty.buildings->at(1).canalConstruction->remainingResetFieldsZero==true,
             "an empty cart preserves the section's reset fields");}
    need(originalCanalCartUnload(city,arriving)&&arriving.amount==0&&arriving.alive==1&&arriving.action==13&&
         arriving.delivery==10&&arriving.route>0&&arriving.counter==1&&arriving.direction==4&&
         city.buildings->at(1).canalConstruction->materialBalance==400,
         "the action-20 unload credits part +0x38 and routes the empty cart home");
    need(!originalCanalCartUnload(city,arriving)&&
         city.buildings->at(1).canalConstruction->materialBalance==400,
         "a retired cart cannot credit the same part twice");
}
// Synthetic normal ordered ticks: one warehouse order, one part and the
// two allocated followers. No original late-stage save is implied.
void canalMaterialOrderedCartTest(){
    auto city=canalStoneSourceCity();city.services.emplace();city.services->allocationSerial=1;
    city.services->directions.assign(500000,255);city.goods->warehouse[20]=1500;
    city.figures.clear();for(size_t n=0;n<2000;++n){OriginalFigure f;f.slot=n;city.figures[n]=f;}
    city.freeSlots={20,21,22,23,24};city.cellHeads.assign(51984,0);
    city.terrain.assign(51984,0x40);city.movementMasks.assign(51984,4);
    city.elevation.assign(51984,0);city.buildingOwners.assign(51984,0);
    city.modelSpeeds[19]=6;city.models[19][0]=0;city.models[20][0]=0;
    OriginalCanalCartOrder order;need(originalCanalDispatchCart(city,1,400,order).empty(),"ordered cart fixture dispatches normally");
    city.buildings->at(order.warehouse).secondaryFigures[1]=int16_t(order.cart);
    SG3Archive group;group.version=214;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
    group.bitmaps.emplace_back();
    group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> archives{{38,&group},{39,&group}};
    bool credited=false,returned=false,retired=false;
    for(int tick=0;tick<200&&!retired;++tick){
        const auto pass=originalFigureOrderedNextPass(city,archives);
        if(!pass.complete)throw std::runtime_error("ordered canal cart tick "+std::to_string(tick)+
            " slot "+std::to_string(pass.firstBlockedSlot)+" "+
            (pass.figures.count(pass.firstBlockedSlot)?originalFigureUpdateStatusName(pass.figures.at(pass.firstBlockedSlot).status):"missing"));
        need(pass.complete&&pass.context,"the full ordered stone cart tick must complete");
        city=*pass.context;const auto& leader=city.figures.at(order.cart);
        const int balance=*city.buildings->at(1).canalConstruction->materialBalance;
        need(balance==0||balance==400,"ordered ticks credit the 400 stone at most once");
        if(balance==400&&!credited){credited=true;
            need(leader.alive==1&&leader.action==13&&leader.delivery==10&&leader.amount==0&&leader.direction==4&&
                 city.figures.at(21).alive==1&&city.figures.at(22).alive==1,
                 "the credited cart returns with both companions alive");}
        if(credited&&leader.alive==1&&leader.action==12){
            returned=true;
            auto timber=city;
            timber.figures.at(order.cart).subtype=10;
            timber.figures.at(22).subtype=10;
            const auto removed=originalFigureOrderedNextPass(timber,archives);
            need(removed.complete&&removed.context&&!removed.context->figures.at(order.cart).alive&&
                 !removed.context->figures.at(21).alive&&!removed.context->figures.at(22).alive&&
                 removed.context->buildings->at(order.warehouse).secondaryFigures[1]==0&&
                 removed.context->goods->warehouse==timber.goods->warehouse,
                 "empty palace convoy releases its warehouse link and both companions without changing inventory");
        }
        if(credited&&!leader.alive){retired=true;
            need(!city.figures.at(21).alive&&!city.figures.at(22).alive&&balance==400&&
                 city.buildings->at(order.warehouse).secondaryFigures[1]==0,
                 "return retirement releases the cart chain without another credit");}
    }
    need(credited&&returned&&retired,"mode7 delivery, empty return and ordered retirement complete");
}
void canalMaterialBoundaryTest(){
    OriginalCombinedState city;
    city.figures=canalStoneSourceCity();
    city.figures.services.emplace();city.figures.services->allocationSerial=1;
    city.figures.services->directions.assign(500000,255);
    city.figures.figures.clear();
    for(size_t n=0;n<2000;++n){OriginalFigure f;f.slot=n;city.figures.figures[n]=f;}
    city.figures.freeSlots={20,21,22,23,24,25};city.figures.cellHeads.assign(51984,0);
    city.figures.goods->warehouse[20]=1500;
    city.canalWork.emplace().plannedParts=1;
    city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
    city.buildingContext->monumentRegistry.emplace().push_back({1,83,1,0,1,2,2});
    const auto& parts=*city.buildingContext->monumentRegistry;
    need(originalCombinedCanalMaterialBoundary(city,parts)=="canal_material_dispatched"&&
         city.canalWork->materialRequests.size()==1&&city.canalWork->materialRequests[0].amount==400&&
         city.canalWork->cartOrders.size()==1&&city.canalWork->cartOrders.at(1).loaded==400,
         "the due boundary orders one 400-stone cart for the part and records the +40 order");
    const auto cart=city.canalWork->cartOrders.at(1).cart;
    need(originalCombinedCanalMaterialBoundary(city,parts)=="canal_material_transport_pending"&&
         city.canalWork->cartOrders.size()==1&&city.figures.figures.at(20).alive==1,
         "a second scan does not order the same part again while its cart is live");
    auto arriving=city.figures.figures.at(cart);arriving.action=20;arriving.x=arriving.y=2;
    need(originalCanalCartUnload(city.figures,arriving)&&arriving.alive==1&&arriving.action==13&&
         city.figures.buildings->at(1).canalConstruction->materialBalance==400,
         "the arriving action-20 cart credits the part balance");
    city.figures.figures.at(cart)=arriving;
    need(originalCombinedCanalMaterialBoundary(city,parts)=="canal_materials_complete_worker_unbound"&&
         city.canalWork->materialRequests.empty()&&city.canalWork->cartOrders.empty(),
         "a completed part leaves the +30 and +40 queues and stops before the unported worker stage");
}
void canalMaterialProjectRoadTest(){
    OriginalCombinedState city;
    city.figures=canalStoneSourceCity();
    auto& f=city.figures;
    f.services.emplace();f.services->allocationSerial=1;
    f.figures.clear();for(size_t n=0;n<2000;++n){OriginalFigure figure;figure.slot=n;f.figures[n]=figure;}
    f.freeSlots={20,21,22,23,24,25};f.cellHeads.assign(51984,0);
    f.goods->warehouse[20]=1500;
    auto second=f.buildings->at(1);second.roadX=4;second.roadY=5;f.buildings->emplace(2,second);
    // The first section is one of the majority with no road of its own: its
    // saved point is stale and labels no road seed.
    f.buildings->at(1).roadX=0;f.buildings->at(1).roadY=0;
    f.roadNetworks[size_t(*f.cropBase)+0+228*0]=0;
    city.canalWork.emplace().plannedParts=2;
    city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
    auto& c=*city.buildingContext;
    c.poolHookRoadAccess.emplace();
    (*c.poolHookRoadAccess)[1]={0,0,0,std::nullopt,false};
    (*c.poolHookRoadAccess)[2]={1,4,5,uint8_t(1),true};
    c.monumentRegistry.emplace();
    c.monumentRegistry->push_back({1,83,1,0,1,2,2});
    c.monumentRegistry->push_back({2,83,1,1,2,2,0});
    OriginalBuildingUpdateContext context(OriginalBuildingUpdateScope::AdmittedTicks,true);
    for(size_t slot=1;slot<=2;++slot){
        OriginalBuildingFootprint footprint;footprint.slot=slot;footprint.type=83;
        footprint.x=int16_t(slot+1);footprint.y=5;footprint.imageInputs.emplace();
        OriginalBuildingUpdateInputs input;input.alive=1;input.enabled=1;input.identity=slot;
        input.model=int(slot-1);input.roadX=footprint.x;input.roadY=footprint.y;
        city.buildings.emplace(slot,OriginalCombinedBuilding{{footprint,input,std::nullopt},context});
    }
    for(size_t slot:std::array<size_t,2>{10,11}){
        OriginalBuildingFootprint footprint;footprint.slot=slot;footprint.type=54;
        footprint.imageInputs.emplace();
        footprint.imageInputs->compartments=f.buildings->at(slot).storage;
        city.buildings.emplace(slot,OriginalCombinedBuilding{{footprint,OriginalBuildingUpdateInputs{},std::nullopt},context});
    }
    const auto& parts=*c.monumentRegistry;
    need(originalCombinedCanalMaterialBoundary(city,parts)=="canal_material_dispatched"&&
         city.canalWork->materialRequests.size()==2&&city.canalWork->cartOrders.size()==2,
         "both supplied sections order a cart through the project access road");
    const auto& firstOrder=city.canalWork->cartOrders.at(1);
    const auto& secondOrder=city.canalWork->cartOrders.at(2);
    need(firstOrder.warehouse==10&&secondOrder.warehouse==11&&
         city.figures.figures.at(firstOrder.cart).destinationX==4&&
         city.figures.figures.at(firstOrder.cart).destinationY==5&&
         city.figures.figures.at(secondOrder.cart).destinationX==4&&
         city.figures.figures.at(secondOrder.cart).destinationY==5,
         "the cart destination is the nearest selected project road, not the section's stale point");
    const auto stock=[&](size_t slot){uint32_t total=0;for(const auto& bay:*f.buildings->at(slot).storage)
        if(bay.resource==20)total+=bay.amount;return total;};
    const auto sameBays=[](const std::vector<OriginalStorageCompartment>& a,
        const std::vector<OriginalStorageCompartment>& b){
        if(a.size()!=b.size())return false;
        for(size_t k=0;k<a.size();++k)if(a[k].resource!=b[k].resource||
            a[k].amount!=b[k].amount||a[k].capacity!=b[k].capacity)return false;
        return true;};
    need(stock(10)==300&&stock(11)==400&&
         sameBays(*city.buildings.at(10).state.building.imageInputs->compartments,*f.buildings->at(10).storage)&&
         sameBays(*city.buildings.at(11).state.building.imageInputs->compartments,*f.buildings->at(11).storage),
         "the withdrawal mirrors the debited bays into the saved warehouse records");
    need(originalCombinedCanalMaterialBoundary(city,parts)=="canal_material_transport_pending"&&
         city.canalWork->cartOrders.size()==2,
         "a second scan does not order either live cart again");
    OriginalFigure completed;completed.action=14;completed.delivery=1;
    const auto completion=originalCombinedCanalCompletionRoad(city,completed);
    need(completion&&completion->first==4&&completion->second==5,
         "56E290 reaches the same project access road as 56EA60");
}
void canalMaterialMasonOrderTest(){
    auto state=canalMaterialCity(2,{0,400},true);
    auto& city=*state;auto& work=*city.canalWork;work.containersBound=true;
    auto& c=*city.buildingContext;auto& f=city.figures;
    c.cropBase=10000;c.scenarioFigurePlacementCheck=false;c.freshFigureHeapZero=true;
    c.statistics.emplace().religionBonusEnabled=false;
    c.employmentModel.emplace()[235]=27;c.poolHookRoadAccess.emplace();
    city.postFigureRegistry.resize(4);
    OriginalBuildingUpdateContext context(OriginalBuildingUpdateScope::AdmittedTicks,true);
    for(size_t slot=1;slot<=3;++slot){
        OriginalBuildingFootprint footprint;footprint.slot=slot;footprint.type=slot==3?235:83;
        footprint.x=int16_t(slot+1);footprint.y=5;
        OriginalBuildingUpdateInputs input;input.alive=1;input.enabled=1;input.identity=slot;
        input.model=slot==2?1:0;input.roadX=footprint.x;input.roadY=5;
        city.buildings.emplace(slot,OriginalCombinedBuilding{{footprint,input,std::nullopt},context});
        if(slot<=2)(*c.poolHookRoadAccess)[slot]={1,int16_t(footprint.x),5,1,true};
    }
    auto& guild=city.buildings.at(3).state.inputs;guild.workers=22;guild.supplierStatus=0;
    f.buildings->operator[](3).type=235;
    f.services->allocationSerial=61;f.services->directions.resize(500000);
    f.speechCounters.emplace();f.speechCounts.emplace().at(254)=1;
    f.cellHeads.resize(51984);f.freeSlots={6,7,8,9,10,11};
    for(size_t n=0;n<2000;++n)f.figures[n].slot=n;
    auto& map=f.passability.emplace();map.fullMovementMasks=true;map.spawn.cropBase=*c.cropBase;
    map.cells.resize(51984);
    for(unsigned x=2;x<=4;++x)map.cells.at(*c.cropBase+5*228+x)=0xb0c;
    f.cropBase=10000;f.activeSide=10;f.roadNetworks.assign(51984,0);
    for(unsigned x=2;x<=4;++x)f.roadNetworks[size_t(*c.cropBase)+5*228+x]=1;
    for(size_t slot=1;slot<=2;++slot){auto& part=f.buildings->at(slot);part.roadX=int16_t(slot+1);part.roadY=5;}
    f.goods.emplace();f.goods->policies.resize(1);f.goods->warehouse[20]=700;
    OriginalFigureBuildingLink warehouse;warehouse.type=54;warehouse.alive=1;warehouse.roadAccess=1;
    warehouse.roadX=4;warehouse.roadY=5;warehouse.storagePolicy=0;
    warehouse.storage=std::vector<OriginalStorageCompartment>{{20,400,400},{20,300,400}};
    f.buildings->emplace(10,warehouse);
    std::vector<uint32_t> order;
    need(originalCombinedAfterFigures(city,order).empty()&&work.travelJobs.size()==1&&
         work.travelJobs.at(6)==2&&work.assignedJobs.at(2)==6&&
         work.cartOrders.size()==1&&work.cartOrders.at(1).warehouse==10&&
         work.cartOrders.at(1).loaded==400,
         "the due scan admits the supplied section's mason before it orders its neighbor's cart");
    need(city.process.wildlifeCounter==0&&city.process.wildlifePeriod==50,"material jobs schedule the next due scan");
    city.process.wildlifeCounter=50;
    need(originalCombinedAfterFigures(city,order).empty()&&work.travelJobs.size()==1&&
         work.cartOrders.size()==1&&f.figures.at(6).alive==1&&f.figures.at(7).alive==1,
         "a second due scan neither duplicates the mason nor orders the live cart again");
}
void combinedAuthored(){
    need(originalLoadServiceRoad(33,1)&&originalLoadServiceRoad(211,1)&&
         originalLoadServiceRoad(211,3)&&!originalLoadServiceRoad(33,0)&&
         !originalLoadServiceRoad(211,4)&&!originalLoadServiceRoad(54,1),
         "refresh connected lodge and school on load without reviving abandoned records");
    need(originalPendingRoadActivation(72,3)&&originalPendingRoadActivation(207,3)&&
         originalPendingRoadActivation(161,3)&&!originalPendingRoadActivation(161,4)&&
         originalPendingRoadActivation(35,3)&&originalPendingRoadActivation(43,3)&&
         originalPendingRoadActivation(211,3)&&!originalPendingRoadActivation(211,1)&&
         !originalPendingRoadActivation(211,4)&&!originalPendingRoadActivation(54,3),
         "pending clay pits, kilns and schools join post-load activation, warehouses retain their state");
    watchMeleeHitTest();marketPickupOddRoomTest();marketGoodsPickupTest();canalMaterialRequestTest();canalMasonDispatchTest();
    canalMaterialWarehouseTest();genericMonumentConstructionTest();canalMaterialDispatchTest();canalMaterialOrderedCartTest();canalMaterialBoundaryTest();
    canalMaterialProjectRoadTest();canalMaterialMasonOrderTest();
    {OriginalCombinedState city;city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
        city.figures.harvestProductionDelta=std::make_shared<std::vector<std::pair<uint8_t,uint32_t>>>();
        city.figures.harvestProductionDelta->emplace_back(5,57);
        city.buildingContext->dispatchedProduction[5]=100;
        need(originalCombinedSyncBuildings(city).empty()&&city.buildingContext->dispatchedProduction[5]==157&&
             !city.figures.harvestProductionDelta,"harvest production commits once to the saved annual counter");
        need(originalCombinedSyncBuildings(city).empty()&&city.buildingContext->dispatchedProduction[5]==157,
             "repeated building sync does not duplicate harvest production");}
    {OriginalCombinedState c;c.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);c.buildingContext->labor.emplace();
        c.figures.services.emplace();c.figures.services->population.emplace();c.figures.services->population->lastArrival=10;
        c.buildingContext->labor->lastPopulationDelta=-3;
        auto previous=originalCombinedBeginFigureArrivals(c.figures);originalCombinedCommitFigureArrivals(c,previous);
        need(c.buildingContext->labor->lastPopulationDelta==-3&&c.figures.services->population->lastArrival==10,
            "no figure arrival preserves a later building population write");
        previous=originalCombinedBeginFigureArrivals(c.figures);c.figures.services->population->lastArrival=10;
        originalCombinedCommitFigureArrivals(c,previous);
        need(c.buildingContext->labor->lastPopulationDelta==10,"repeated equal figure arrival publishes its population write");
        c.buildingContext->labor->excessDepartureTotal=44;
        previous=originalCombinedBeginFigureArrivals(c.figures);c.figures.services->population->rehousedExcess=8;
        originalCombinedCommitFigureArrivals(c,previous);
        need(c.buildingContext->labor->excessDepartureTotal==36&&c.buildingContext->labor->lastPopulationDelta==10&&
            c.figures.services->population->rehousedExcess==0,"rehousing subtracts excess departures without writing the last-arrival field");}
    {OriginalFigureUpdateContext base;base.figures[1].slot=1;base.figures[1].counter=7;base.services.emplace();base.services->randomFirst=9;
        {OriginalFigureCandidate outer(base);outer.get().figures.at(1).counter=11;
            {OriginalFigureCandidate inner(outer.get());inner.get().figures.at(1).counter=13;inner.get().services->randomFirst=15;}
            need(outer.get().figures.at(1).counter==11&&outer.get().services->randomFirst==9&&base.figures.at(1).counter==7,
                 "nested figure candidates isolate speculative mutations");}
        OriginalFigureCandidate reused(base);need(reused.get().figures.at(1).counter==7&&reused.get().services->randomFirst==9,
            "reused figure candidate discards refused writes before the next lease");
        OriginalFigureUpdateContext different;different.figures[2].slot=2;different=base;
        need(different.figures.size()==1&&different.figures.count(1)&&!different.figures.count(2)&&different.services->randomFirst==9,
            "figure candidate assignment replaces different slot keys and copies other state");}
    OriginalCombinedState city;city.process=combinedTestProcess();city.figures.services.emplace();
    city.figures.services->randomFirst=1;city.figures.services->randomSecond=2;
    city.figures.goods.emplace();city.phase=0;
    std::vector<uint32_t> order;auto next=city;
    need(originalCombinedBeforeFigures(next,order).empty()&&next.phase==1&&next.figures.goods->savedPhase==1&&
        next.process.cityClocks->value[0]==(combinedClocks->value[0]+1u>=4?0:combinedClocks->value[0]+1u)&&
        next.process.randomHistory->cursor==1&&next.process.randomHistory->ring[0]==0,
        "combined prelude advances engine RNG,clocks and exactly one shared phase");
    need(order==std::vector<uint32_t>{0x4189b0,0x529990,0x5ef190,0x5eff20,0x4ac2b0,0x466e90},
        "combined prelude preserves executable call order");
    auto unknown=city;unknown.process.cityClocks.reset();
    need(originalCombinedBeforeFigures(unknown,order)=="city_clocks_529990_initial_values_required","combined city clock input has no fallback");
    unknown=city;unknown.process.eventGate17=1;unknown.process.eventGate16=1;
    need(originalCombinedBeforeFigures(unknown,order)=="event_ui_5eff20_not_closed"&&unknown.phase==0,
        "positive event UI gate refuses before scheduler");
    unknown=city;unknown.process.eventSlots->at(3)=1;
    need(originalCombinedBeforeFigures(unknown,order)=="scenario_slot_467680_not_closed","nonempty scenario slot refuses before figures");
    unknown=city;unknown.process.managerGate8=1;unknown.process.eventRecordModes=std::vector<uint8_t>{5};
    need(originalCombinedBeforeFigures(unknown,order)=="scenario_manager_492430_4ed3b0","positive scenario manager mode5 refuses");
    auto events=city;events.process.managerGate8.reset();events.process.eventRecordModes.reset();
    events.process.eventProgress.reset();events.scenarioMessages.emplace();
    need(originalCombinedScenarioEvents(events).empty()&&events.process.eventProgress==0&&events.process.scenarioFigurePlacementCheck==false,
        "loaded empty scenario registry and progress write need no invented input");
    events.scenarioMessages->records[0][2]=5;
    need(originalCombinedScenarioEvents(events).empty(),"scenario manager ignores slots beyond the live count");
    events.scenarioMessages->count=1;
    need(originalCombinedScenarioEvents(events)=="scenario_manager_492430_4ed3b0",
        "new live mode5 record is read immediately and unknown manager still refuses");
    events.process.eventRecordModes=std::vector<uint8_t>{};
    need(originalCombinedScenarioEvents(events)=="scenario_manager_492430_4ed3b0","external empty modes cannot hide loaded mode5");
    events.scenarioMessages->records[0][2]=4;events.process.eventProgress=1;
    need(originalCombinedScenarioEvents(events).empty()&&events.process.eventProgress==0,"non-mode5 table overwrites old progress");
    events.scenarioMessages->count=151;
    need(originalCombinedScenarioEvents(events)=="scenario_manager_492430_records_required","invalid scenario count refuses before indexing");
    events.scenarioMessages->count=0;events.process.eventSlots.reset();
    need(originalCombinedScenarioEvents(events)=="scenario_events_466e90_slots_required","loaded records do not imply empty event slots");
    events.process.eventSlots=std::array<uint32_t,8>{};events.process.eventSlots->at(0)=1;
    need(originalCombinedScenarioEvents(events)=="scenario_slot_467680_not_closed","nonempty slot callback remains refused");
    unknown=city;unknown.phase=19;
    need(originalCombinedBeforeFigures(unknown,order).empty()&&unknown.phase==20&&
        originalCombinedBeforeFigures(unknown,order)=="combined_shared_building_context_required",
        "combined phase20 requires shared terrain resource context");
    unknown=city;unknown.phase=50;
    need(originalCombinedBeforeFigures(unknown,order)=="combined_shared_building_context_required"&&unknown.phase==50,
        "phase wrap requires its public monthly tail context");
    unknown=next;unknown.figures.services->randomHistory=unknown.process.randomHistory;
    unknown.process.wildlifeCounter=29;
    need(originalCombinedAfterFigures(unknown,order).empty()&&*unknown.process.wildlifeCounter==30,
        "wildlife tail retains increment on inclusive period boundary");
    need(originalCombinedAfterFigures(unknown,order).empty()&&*unknown.process.wildlifeCounter==0&&unknown.postFigureResult->due,
        "wildlife public pass completes a proven empty registry scan");
    auto rng=*city.figures.services;rng.randomHistory=OriginalFigureRandomHistory{{},99,17};
    originalFigureRandomNext(rng);
    need(rng.randomHistory->ring[99]==17&&rng.randomHistory->cursor==0&&rng.randomHistory->previous7==(rng.randomFirst&127),
        "engine RNG history stores old7bit value and wraps cursor99");
    need(originalCombinedPhaseBlocker(40).empty()&&originalCombinedPhaseBlocker(35).empty()&&
        originalCombinedPhaseBlocker(51)=="unported_city_phase_51_4ac2b0",
        "committed lifecycle phase is delegated and unknown phases refuse by name");
    auto initial=city;initial.figures.terrain.assign(51984,0);initial.figures.cellHeads.assign(51984,0);
    for(size_t n=0;n<2000;++n){OriginalFigure f;f.slot=n;initial.figures.figures.emplace(n,f);}
    OriginalBuildingScene scene;scene.accepted=true;scene.surface.terrain=initial.figures.terrain;SG3Archive archive;
    OriginalSceneTimelineFrame frame;frame.animationClock=37;frame.admission.now=37;frame.admission.speed=80;frame.continueAfterPass={false};
    const auto one=originalSceneTimeline(initial.figures,{},scene,archive,nullptr,0,{}, {frame},&initial);
    need(one.complete&&one.combinedState&&one.updates==1&&one.context->services->randomHistory->cursor==1&&
        one.lastUpdateOrder.back()==0x564b50,"combined timeline executes the full admitted order");
    frame.animationClock=74;frame.admission.now=74;auto first=frame;first.animationClock=37;first.admission.now=37;
    const auto two=originalSceneTimeline(initial.figures,{},scene,archive,nullptr,0,{}, {first,frame},&initial);
    need(!two.complete&&two.updates==1&&two.refusedUpdate==2&&!two.context&&!two.combinedState&&!two.lastPass.context&&
        two.refusal=="combined_shared_building_context_required","combined refusal cannot publish a completed prefix as requestedN");
    OriginalBuildingFootprint house;house.slot=8;house.type=3;OriginalBuildingUpdateInputs input;input.identity=8;input.house.emplace();
    OriginalBuildingUpdateContext bc(OriginalBuildingUpdateScope::AdmittedTicks,true);
    initial.buildings.emplace(8,OriginalCombinedBuilding{{house,input,std::nullopt},bc});
    initial.figures.buildings.emplace();OriginalFigureBuildingLink link;link.type=3;link.alive=1;link.residents=7;link.freeSlots=4;
    link.houseModel=2;link.religion=std::array<uint8_t,4>{1,2,3,4};link.entertainment=std::array<uint8_t,3>{5,6,7};
    link.herbalist=8;link.waterService=std::array<uint8_t,2>{9,10};link.houseGoods=std::array<int16_t,12>{-1,200};link.foodQuality=11;
    initial.figures.buildings->emplace(8,link);
    need(originalCombinedSyncBuildings(initial).empty(),"figure-written house services bridge to next building state");
    const auto& synced=initial.buildings.at(8).state;const auto& h=*synced.inputs.house;
    {auto fireCase=std::make_unique<OriginalCombinedState>(initial);
     auto& inputs=fireCase->buildings.at(8).state.inputs;
     auto& link=fireCase->figures.buildings->at(8);
     inputs.suppression=6;inputs.burning=6;link.suppress=6;
     for(int severity:{0,32}){
         fireCase->figures.buildingBurning[8]=severity;
         need(originalCombinedSyncBuildings(*fireCase).empty()&&inputs.burning==severity&&
              inputs.suppression==severity&&link.suppress==severity,
              "ordered figure fire writes update the building fire and employment aliases");}}
    need(synced.inputs.residents==7&&synced.inputs.free==4&&synced.inputs.model==2&&h.at(9)==1&&h.at(12)==4&&
        h.at(13)==255&&h.at(14)==255&&h.at(15)==200&&h.at(38)==5&&h.at(39)==6&&h.at(41)==7&&
        h.at(40)==8&&h.at(45)==9&&h.at(47)==10&&h.at(49)==11,
        "shared bridge preserves signed goods and exact independent house wire offsets");
    auto countdown=city;countdown.figures=initial.figures;countdown.figures.buildings->clear();countdown.phase=48;
    OriginalBuildingFootprint wall;wall.slot=8;wall.type=231;OriginalBuildingUpdateInputs wi;wi.identity=8;wi.alive=1;wi.byte52=2;
    bc.phase=48;bc.monthPart=1;bc.cycle=1;bc.month=1;countdown.buildings.emplace(8,OriginalCombinedBuilding{{wall,wi,std::nullopt},bc});
    OriginalFigureBuildingLink wl;wl.type=231;wl.alive=1;countdown.figures.buildings->emplace(8,wl);
    countdown.buildingContext=bc;countdown.buildingContext->buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{8,wi}};
    countdown.buildingContext->buildings=std::map<size_t,OriginalBuildingFootprint>{{8,wall}};countdown.buildingContext->productionInputs.emplace();
    countdown.figures.workerRoadExits[8]=std::make_pair(int16_t(7),int16_t(9));
    countdown.postFigureRegistry.resize(9);
    const auto counted=originalSceneTimeline(countdown.figures,{},scene,archive,nullptr,0,{}, {first},&countdown);
    need(counted.complete&&counted.buildingOutcomes==1&&counted.combinedState->phase==49&&
        counted.combinedState->buildings.at(8).state.inputs.byte52==1&&counted.context->workerRoadExits==countdown.figures.workerRoadExits,
        "combined phase48 calls the public building API once before the figure pass");
    auto scan=countdown;scan.process.wildlifeCounter=30;scan.postFigureRegistry.at(8)={76,0,1};
    scan.buildings.at(8).state.building.type=76;scan.buildings.at(8).state.inputs.model=0;
    need(originalCombinedAfterFigures(scan,order)=="refused_unported_5653c0"&&scan.postFigureResult->index==8&&
        scan.postFigureResult->visited==8&&scan.process.wildlifeCounter==31,
        "combined post figure public API exposes first unported callee and stored counter");
    {
        auto parts=countdown;parts.process.wildlifeCounter=30;
        parts.postFigureRegistry[1].type0x14=0x50;parts.postFigureRegistry[2].type0x14=0x50;
        parts.buildingContext->monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{1,0x50,0,0},{2,0x50,1,1}};
        parts.buildingContext->monumentDefinitions=std::map<uint16_t,std::vector<int8_t>>{{0x50,{0,1}}};
        auto site=parts;site.buildingContext->monumentRegistry->front().state=1;
        need(originalCombinedAfterFigures(parts,order).empty()&&parts.process.wildlifeCounter==0,
             "the periodic scan skips a saved dead main and a live secondary part");
        auto paused=site;paused.process.wildlifePause=1;
        need(originalCombinedAfterFigures(paused,order).empty()&&paused.process.wildlifePeriod==30,
             "a paused temple uses the installed definition to advance over its two parts");
        need(originalCombinedAfterFigures(site,order)=="refused_unported_56c880"&&site.postFigureResult->index==1,
             "an active temple reaches the construction service through its installed definition");
        parts.process.wildlifeCounter=30;parts.buildingContext->monumentRegistry->clear();
        need(originalCombinedAfterFigures(parts,order)=="post_figure_registry_live_fields_required",
             "a missing source row still refuses when its live fields are needed");
    }
    {
        OriginalBuildingUpdateInputs house;house.alive=1;house.roadX=12;house.roadY=15;house.distance=8;
        int16_t misses=3;
        need(originalCombinedVacantHouseRoadMiss(house,misses)&&misses==4&&house.alive==1&&
             !house.distance&&!house.roadX&&!house.roadY,"fourth road miss clears vacant house access");
        need(originalCombinedVacantHouseRoadMiss(house,misses)&&misses==5&&house.alive==2,
             "fifth road miss marks an empty house for removal");
        house.residents=2;misses=4;house.alive=1;
        need(!originalCombinedVacantHouseRoadMiss(house,misses)&&misses==4&&house.alive==1,
             "occupied house departure needs its own service before any writes");
    }
    {
        auto state=countdown.buildings.at(8).state;auto& b=state.building;
        b.type=3;b.slot=8;b.size=2;b.x=b.y=5;b.imageInputs.emplace();
        const size_t origin=5+5*228;b.imageInputs->gridIndex=uint32_t(origin);
        state.inputs.alive=2;state.inputs.residents=0;state.roadFailureCount=5;
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.activeSide=112;c.cropBase=0;c.disasters.emplace();c.houses.emplace();(*c.houses)[8]={};
        auto& growth=c.resourceGrowth.emplace();growth.imageBases[0x602]=0xc010;
        auto& surface=growth.surface;
        for(auto* grid:{&surface.terrain,&surface.image,&surface.feature})grid->resize(51984);
        for(auto* grid:{&surface.draw,&surface.subTile,&surface.randomByte,&surface.gF05160,&surface.gEAC3F0,
            &surface.roadDistance,&surface.fertility,&surface.gBEBF3A,&surface.gBF8A4A})grid->resize(51984);
        const std::array<size_t,4> cells{origin,origin+1,origin+228,origin+229};
        growth.owners.resize(51984);
        for(auto cell:cells){surface.terrain[cell]=0x88;surface.randomByte[cell]=8;surface.subTile[cell]=0x21;growth.owners[cell]=8;}
        c.terrain=surface.terrain;c.terrainOwners=growth.owners;c.movement.emplace().cells.resize(51984);
        c.irrigation.emplace().owners=growth.owners;c.irrigation->image.resize(51984);
        surface.feature[cells.back()]=1;
        c.terrainOwners->at(cells.back())=9;
        need(originalCombinedRemoveVacantFarmHouse(state,c)==OriginalBuildingUpdateBlocker::UnclosedPhase &&
            state.inputs.alive==2 && surface.terrain[origin]==0x88 && c.houses->count(8),
            "a conflicting final owner preserves the whole vacant house");
        c.terrainOwners->at(cells.back())=8;
        need(originalCombinedRemoveVacantFarmHouse(state,c)==OriginalBuildingUpdateBlocker::None &&
            state.inputs.alive==0 && !c.houses->count(8) && c.disasters->destroyedBuildings==std::vector<size_t>{8} &&
            std::all_of(cells.begin(),cells.end(),[&](size_t n){return surface.terrain[n]==0x80 &&
                surface.draw[n]==0x40 && surface.subTile[n]==0x20 && surface.image[n]==0xc018 &&
                surface.feature[n]==unsigned(n==cells.back()) &&
                c.terrainOwners->at(n)==0 && c.movement->cells[n]==0x10;}),
            "phase 40 clears each owned farm tile and retires the vacant house");
    }
    {
        need(originalCanalPhaseOneVariant(0,0,false,0)==10 && originalCanalPhaseOneVariant(1,0,false,0)==1 &&
             originalCanalPhaseOneVariant(0,1,false,0)==3 && originalCanalPhaseOneVariant(1,1,false,1)==8 &&
             originalCanalPhaseOneVariant(1,1,true,1)==5 && !originalCanalPhaseOneVariant(-1,0,false,0),
             "phase-one image table follows neighbor phases, orientation and origin random byte");
        auto site=countdown;site.buildings.clear();site.canalWork.emplace().isolatedPhaseOneImage=(6u<<14)|10;
        auto& c=*site.buildingContext;c.monumentRegistry.emplace();c.resourceGrowth.emplace();
        auto& surface=c.resourceGrowth->surface;surface.image.assign(51984,0);surface.draw.assign(51984,0x40);
        surface.subTile.assign(51984,0x20);surface.randomByte.assign(51984,0);
        OriginalFigureUpdateContext before,after;before.cropBase=after.cropBase=0;before.buildings.emplace();after.buildings.emplace();
        for(size_t slot=1;slot<=4;++slot){
            auto building=countdown.buildings.at(8);auto& f=building.state.building;f.type=83;f.slot=slot;f.size=4;f.x=uint16_t(6+4*slot);f.y=10;f.imageInputs.emplace().gridIndex=f.x+228*f.y;
            site.buildings.emplace(slot,std::move(building));const int phase=slot==2?1:0;
            c.monumentRegistry->push_back({slot,83,1,int16_t(slot-1),uint32_t(slot),phase,0,0});
            OriginalFigureBuildingLink link;link.type=83;link.canalConstruction.emplace().phase=phase;
            before.buildings->emplace(slot,link);after.buildings->emplace(slot,link);
        }
        c.poolHookRoadAccess.emplace();
        OriginalBuildingRoadAccess road;road.selected=true;road.x=14;road.y=9;
        for(size_t slot=1;slot<=4;++slot)c.poolHookRoadAccess->emplace(slot,OriginalBuildingRoadAccess{});
        c.poolHookRoadAccess->at(2)=road;road.x=18;c.poolHookRoadAccess->at(3)=road;
        OriginalFigure worker;worker.action=14;worker.delivery=2;
        need(originalCombinedCanalCompletionRoad(site,worker)==std::make_pair(int16_t(14),int16_t(9)),
             "the first completed canal part selects its own nearest road");
        worker.delivery=3;
        need(originalCombinedCanalCompletionRoad(site,worker)==std::make_pair(int16_t(18),int16_t(9)),
             "a later completed part selects its road independently of the linked job");
        need(originalCombinedCanalRoot(site,3)==1 && originalCombinedCanalRoot(site,2)==1,
             "different canal parts resolve to the same main part");
        c.poolHookRoadAccess->erase(4);
        need(!originalCombinedCanalCompletionRoad(site,worker),"an incomplete road scan is not published");
        after.buildings->at(3).canalConstruction->phase=1;
        auto bad=after;bad.buildings->erase(4);const auto unchanged=surface.image;
        need(!originalCombinedCanalPhaseRedraw(site,before,bad) && surface.image==unchanged && c.monumentRegistry->at(2).phase==0,
             "missing neighbor refuses without publishing any phase or image writes");
        need(originalCombinedCanalPhaseRedraw(site,before,after) && c.monumentRegistry->at(2).phase==1,
             "adjacent canal completion publishes its phase");
        const size_t left=14+10*228,changed=18+10*228;
        for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x){
            need(surface.image[left+y*228+x]==((6u<<14)|1u) && surface.image[changed+y*228+x]==((6u<<14)|3u),
                 "both phase-one neighbors use the installed image group and the correct edge variant");
        }
        need(surface.image[10+10*228]==0 && surface.image[22+10*228]==0,
             "phase-zero neighbors retain their ground images");
        site.canalWork->phaseTwoImageBase=(6u<<14)|100u;
        for(auto& row:*c.monumentRegistry){row.phase=1;row.stage=row.part==0?1:0;
            before.buildings->at(row.slot).canalConstruction->phase=1;after.buildings->at(row.slot).canalConstruction->phase=1;}
        after.buildings->at(3).canalConstruction->phase=2;
        need(originalCombinedCanalPhaseRedraw(site,before,after)&&c.monumentRegistry->at(2).phase==2&&
             c.monumentRegistry->front().stage==1&&surface.image[changed]==((6u<<14)|111u),
             "phase-one completion publishes phase-two art without clearing the root stage");
        for(auto& row:*c.monumentRegistry){
            auto& foot=site.buildings.at(row.slot).state.building;
            std::swap(foot.x,foot.y);
            foot.imageInputs->gridIndex=foot.x+228*foot.y;
            row.orientation=1;
            row.phase=row.slot==2?2:1;
            before.buildings->at(row.slot).canalConstruction->phase=row.phase;
            after.buildings->at(row.slot).canalConstruction->phase=row.slot==3?2:row.phase;
        }
        need(originalCombinedCanalPhaseRedraw(site,before,after)&&surface.image[10+18*228]==*site.canalWork->phaseTwoImageBase,
             "the phase-two vertical edge stamps the base image from group C09");
    }
    {
        // 566B30 -> 563FD0 restamps the completed part at the group the
        // installed phase-three images use; no neighbor or terrain cell moves.
        auto site=countdown;site.buildings.clear();
        auto& work=site.canalWork.emplace();
        work.completedImageBase=(6u<<14)|200u;work.phaseThreePlan=true;
        auto& c=*site.buildingContext;c.monumentRegistry.emplace();c.resourceGrowth.emplace();
        c.irrigation.reset();
        auto& surface=c.resourceGrowth->surface;
        surface.image.assign(51984,0);surface.draw.assign(51984,0);
        surface.subTile.assign(51984,0x20);surface.randomByte.assign(51984,0);
        auto building=countdown.buildings.at(8);auto& foot=building.state.building;
        foot.type=83;foot.slot=1;foot.size=4;foot.x=20;foot.y=30;
        site.buildings.emplace(1,std::move(building));
        c.monumentRegistry->push_back({1,83,1,0,1,2,0,0});
        OriginalFigureUpdateContext before,after;before.cropBase=after.cropBase=0;
        before.buildings.emplace();after.buildings.emplace();
        OriginalFigureBuildingLink link;link.type=83;link.canalConstruction.emplace().phase=2;
        before.buildings->emplace(1,link);
        link.canalConstruction->phase=3;after.buildings->emplace(1,link);
        const size_t origin=20+30*228;
        need(originalCombinedCanalPhaseRedraw(site,before,after)&&c.monumentRegistry->at(0).phase==3&&
             surface.image[origin]==((6u<<14)|201u)&&surface.image[origin+3*228+3]==((6u<<14)|201u)&&
             surface.subTile[origin]==0x23&&surface.draw[origin+3*228]==0x58,
             "a phase-two part completion stamps the phase-three group and advances the registry row");
        need(!originalCombinedCanalPhaseRedraw(site,before,after)&&c.monumentRegistry->at(0).phase==3,
             "an already advanced registry row refuses a second phase-two stamp");
    }
    {
        std::array<uint8_t,141> tail{};
        need(originalCanalRemainingResetFieldsZero(tail.data()),"zero canal reset fields admit the bounded phase setter");
        for(const size_t offset:{16u,20u,44u,48u,52u,56u,60u,64u,68u,72u,76u,80u}){
            tail[offset]=1;
            need(!originalCanalRemainingResetFieldsZero(tail.data()),"each nonzero saved reset field refuses the bounded setter");
            tail[offset]=0;
        }
        tail[24]=1;tail[28]=1;tail[84]=1;
        need(originalCanalRemainingResetFieldsZero(tail.data()),"unrelated worker, animation and orientation bytes do not trigger the guard");
        const std::string row="{0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,24,5,4,4,4,4}";
        const auto durations=originalCanalPhaseZeroDurations("; Phase 0\n{2}(@)\n"+row+"\n"+row+"\n{0}(@)");
        need(durations && *durations==std::array<int,2>{10,4} &&
             !originalCanalPhaseZeroDurations("{2}(@)\n"+row),"phase duration sums each row, halving individual durations for the bonus");
        const auto secondDuration=originalCanalPhaseDurations("{1}(@)\n"+row+"\n{2}(@)\n"+row+"\n"+row,1);
        need(secondDuration && *secondDuration==std::array<int,2>{10,4} &&
             !originalCanalPhaseDurations("{1}(@)\n"+row,1),"the second installed animation phase has its own duration");
        const auto thirdDuration=originalCanalPhaseDurations(
            "{1}(@)\n"+row+"\n{1}(@)\n"+row+"\n{2}(@)\n"+row+"\n"+row,2);
        need(thirdDuration && *thirdDuration==std::array<int,2>{10,4} &&
             !originalCanalPhaseDurations("{1}(@)\n"+row+"\n{1}(@)\n"+row,2),
             "the installed phase-two work duration sums its own five-row block");
        need(originalCanalInitialPlan("<0,0,0,0,1,0,1,>\n<1,0,0,0,1,1,2,>")==2 &&
             !originalCanalInitialPlan("<0,1,0,0,1,0,1,>") && !originalCanalInitialPlan("<0,0,0,0,99999,0,1,>"),
             "only a complete phase-zero ungrouped canal interval enters the waiting queue");
        need(originalCanalPhaseOnePlan("<0,0,0,0,1,0,1,>\n<1,0,0,0,1,1,2,>",2) &&
             !originalCanalPhaseOnePlan("<1,0,0,0,2,1,2,>",2),
             "phase-one work requires the installed ungrouped interval covering all parts");
        auto site=countdown;site.buildings.clear();site.process.wildlifeCounter=30;
        auto& c=*site.buildingContext;c.statistics.emplace();c.statistics->religionBonusEnabled=false;
        c.monumentDefinitions.emplace();(*c.monumentDefinitions)[83]={9,9};
        c.monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{1,83,1,0,1,0,0},{2,83,1,1,2,0,0}};
        site.canalWork.emplace().plannedParts=2;
        for(const auto& part:*c.monumentRegistry){
            auto b=countdown.buildings.at(8);b.state.building.type=83;b.state.building.slot=part.slot;
            b.state.inputs.model=part.part;b.state.inputs.identity=part.slot;
            site.buildings.emplace(part.slot,std::move(b));
        }
        need(originalCombinedAfterFigures(site,order).empty() && site.canalWork->waitingParts==std::vector<size_t>({1,2}) &&
             site.canalWork->profile.field0x10==2 && site.process.wildlifePeriod==50,
             "due canal scan queues both parts in model order and selects the work period");
        {auto rollover=site;rollover.canalWork->phaseOnePlan=true;
            for(auto& row:*rollover.buildingContext->monumentRegistry){row.phase=1;
                auto& part=rollover.figures.buildings->operator[](row.slot);part.type=83;part.canalPartWorker=0;
                part.canalConstruction.emplace().phase=1;}
            auto throughScan=rollover;throughScan.process.wildlifeCounter=50;
            need(originalCombinedAfterFigures(throughScan,order).empty()&&
                 throughScan.buildingContext->monumentRegistry->front().stage==1&&
                 throughScan.canalWork->waitingPhases.at(1)==1,
                 "normal post-figure scan advances and binds the next canal worker stage");
            need(originalCombinedCanalAdvanceWorkerStage(rollover)&&rollover.buildingContext->monumentRegistry->front().stage==1&&
                 rollover.canalWork->waitingParts==std::vector<size_t>({1,2})&&rollover.canalWork->waitingPhases.at(1)==1,
                 "completed phase-zero parts advance the root and rebuild the installed worker stage");
            need(originalCombinedCanalWaiting(rollover,*rollover.buildingContext->monumentRegistry),
                 "phase-one queue admits the same bounded idle worker lifecycle");
            auto full=site;full.canalWork->phaseOnePlan=true;full.canalWork->plannedParts=33;
            full.buildingContext->monumentRegistry->clear();full.canalWork->assignedJobs.clear();
            for(size_t slot=1;slot<=33;++slot){full.buildingContext->monumentRegistry->push_back({slot,83,1,int16_t(slot-1),uint32_t(slot),1,0});
                auto& part=full.figures.buildings->operator[](slot);part.type=83;part.canalPartWorker=0;part.canalConstruction.emplace().phase=1;}
            need(originalCombinedCanalAdvanceWorkerStage(full)&&full.canalWork->waitingParts.size()==33&&
                 full.canalWork->waitingParts.front()==1&&full.canalWork->waitingParts.back()==33&&
                 full.canalWork->waitingPhases.at(33)==1,"all 33 completed parts enter the next installed worker queue in order");
            auto invalid=site;invalid.canalWork->phaseOnePlan=true;
            need(!originalCombinedCanalAdvanceWorkerStage(invalid)&&invalid.buildingContext->monumentRegistry->front().stage==0,
                 "an incomplete canal cannot publish the next worker stage");}
        site.process.wildlifeCounter=50;c.statistics->religionBonusEnabled=true;c.statistics->religionBonus=3;
        need(originalCombinedAfterFigures(site,order).empty() && site.canalWork->waitingParts==std::vector<size_t>({1,2}) &&
             site.canalWork->profile.field0x10==4,"a repeat scan preserves pending jobs and refreshes the doubled profile");
        auto camp=site.buildings.at(1);
        camp.state.building.type=233;
        site.buildings.emplace(3,camp);
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),
             "a newly placed camp invalidates the waiting premise before the next registry scan");
        auto& campInputs=site.buildings.at(3).state.inputs;
        campInputs.identity=3;campInputs.enabled=1;campInputs.laborDisabled=0;campInputs.supplierStatus=0;
        c.employmentModel.emplace();(*c.employmentModel)[233]=35;
        campInputs.workers=17;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"below half staffing the camp cannot take any queued part");
        {
            auto idle=site;auto& registry=*idle.buildingContext->monumentRegistry;
            registry[0].phase=1;idle.canalWork->waitingParts.clear();idle.canalWork->waitingPhases.clear();
            idle.process.wildlifeCounter=50;
            need(originalCombinedAfterFigures(idle,order).empty() && idle.canalWork->waitingParts==std::vector<size_t>({2}) &&
                 idle.canalWork->assignedJobs.empty(),"idle reload rebuilds only unfinished canal jobs");
            idle.buildings.at(3).state.inputs.supplierStatus=1;
            need(!originalCombinedCanalWaiting(idle,registry),"idle reload requires an idle camp");
        }
        auto house=camp;
        house.state.building.type=3;house.state.building.slot=4;house.state.inputs.identity=4;
        site.buildings.emplace(4,std::move(house));site.postFigureRegistry[4]={3,0,1};
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"a shelter cannot supply a canal worker");
        auto ruin=camp;ruin.state.building.type=161;ruin.state.building.slot=5;
        ruin.state.inputs.identity=5;ruin.state.inputs.alive=3;
        site.buildings.emplace(5,ruin);site.postFigureRegistry[5]={161,0,3};
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),
             "a live ruin is neither a monument nor a canal worker camp");
        site.buildings.at(5).state.inputs.identity=4;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a ruin requires its live slot identity");
        site.buildings.at(5).state.inputs.identity=5;site.postFigureRegistry[5].live0x04=1;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a ruin registry must agree with its live state");
        site.postFigureRegistry[5].live0x04=3;site.buildings.at(5).state.building.type=162;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"an unrelated building type remains unbound");
        site.buildings.at(5).state.building.type=161;site.postFigureRegistry[5].type0x14=3;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a ruin registry must identify the ruin type");
        site.buildings.at(5).state.building.type=124;site.postFigureRegistry[5].type0x14=124;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"an inspector tower is skipped by the canal camp search");
        site.postFigureRegistry[5].type0x14=125;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"an inspector tower must match the live registry type");
        site.postFigureRegistry[5].type0x14=124;site.buildings.at(5).state.inputs.identity=4;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"an inspector tower must retain its slot identity");
        site.buildings.at(5).state.inputs.identity=5;site.buildings.at(5).state.building.type=40;
        site.postFigureRegistry[5].type0x14=40;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"an ironworks is skipped by the canal camp search");
        site.postFigureRegistry[5].live0x04=1;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"an ironworks must match its live registry state");
        site.postFigureRegistry[5].live0x04=3;site.buildings.at(5).state.building.type=54;
        site.postFigureRegistry[5].type0x14=54;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"warehouse54 is not a canal part or laborers camp");
        site.postFigureRegistry[5].type0x14=55;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"warehouse54 requires its actual registry type");
        site.buildings.at(5).state.building.type=36;site.postFigureRegistry[5].type0x14=36;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"a stoneworks is skipped by the canal camp search");
        site.postFigureRegistry[5].live0x04=1;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a stoneworks must match its live registry state");
        site.postFigureRegistry[5].live0x04=3;site.postFigureRegistry[5].type0x14=55;
        site.buildings.at(5).state.building.type=55;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"unknown types remain refused");
        site.buildings.erase(5);site.postFigureRegistry[5]={};
        campInputs.workers=18;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"the first eligible worker requires the dispatch path");
        campInputs.workers=20;campInputs.supplierStatus=1;
        auto& assigned=site.figures.figures[9];
        assigned.slot=9;assigned.alive=1;assigned.type=10;assigned.action=14;assigned.subtype=102;
        assigned.owner=3;assigned.delivery=2;
        auto& claimed=(*site.figures.buildings)[2];
        claimed.type=83;claimed.canalPartWorker=9;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"a staffed camp at its one-worker limit preserves the claimed part");
        {
            auto early=std::make_unique<OriginalCombinedState>(site);
            auto& inputs=early->buildings.at(3).state.inputs;
            inputs.workers=26;inputs.supplierStatus=2;inputs.primaryFigure=10;
            early->canalWork->waitingParts={1};early->canalWork->waitingPhases={{1,0}};
            early->canalWork->assignedJobs={{1,10}};
            auto& incoming=early->figures.figures[10];incoming=assigned;
            incoming.slot=10;incoming.action=12;incoming.delivery=1;
            if(!early->figures.services)early->figures.services.emplace();
            const auto& parts=*early->buildingContext->monumentRegistry;
            need(originalCombinedCanalWaiting(*early,parts),
                 "before the first completed part the displaced worker keeps its active claim");
            early->figures.buildings->at(2).canalPartWorker=10;
            need(!originalCombinedCanalWaiting(*early,parts),
                 "the replacement cannot claim the displaced worker's part");
        }
        {auto detached=site;auto& labor=detached.figures.figures.at(9);labor.action=13;labor.route=2;
            labor.destinationX=detached.figures.buildings->at(2).x;labor.destinationY=detached.figures.buildings->at(2).y;
            detached.figures.buildings->at(2).canalPartWorker=0;
            if(!detached.figures.services)detached.figures.services.emplace();detached.figures.services->routeOwners[2]=9;
            need(originalCanalDetachedJobValid(detached,2,labor),"a worker may keep its own selected job while travelling to the part");
            detached.figures.services->routeOwners[2]=8;
            need(!originalCanalDetachedJobValid(detached,2,labor),"a detached job requires the worker's own route");
            labor.action=14;detached.figures.buildings->at(2).canalPartWorker=9;
            need(originalCanalDetachedJobValid(detached,2,labor),"a selected own job remains associated with its claimed part");
            labor.alive=0;need(!originalCanalDetachedJobValid(detached,2,labor),"a recycled worker cannot retain a detached live job");}
        claimed.canalPartWorker=8;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a working figure requires the reciprocal part claim");
        claimed.canalPartWorker=9;campInputs.workers=25;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a second worker becomes available above seventy percent staffing");
        campInputs.workers=20;assigned.action=15;assigned.delivery=1;
        c.monumentRegistry->at(1).phase=1;
        site.canalWork->waitingParts={1};site.canalWork->waitingPhases={{1,0}};site.canalWork->assignedJobs={{1,9}};
        site.process.wildlifeCounter=50;
        need(originalCombinedAfterFigures(site,order).empty() && site.canalWork->waitingParts==std::vector<size_t>({1}) &&
             site.canalWork->waitingPhases==std::map<size_t,int>({{1,0}}) && site.canalWork->assignedJobs.at(1)==9,
             "stage zero retains the linked phase-zero job and excludes a phase-one part");
        site.canalWork->waitingParts.push_back(2);site.canalWork->waitingPhases[2]=1;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a phase-one job is outside the active stage-zero interval");
        site.canalWork->waitingParts.pop_back();site.canalWork->waitingPhases.erase(2);
        assigned.action=16;assigned.delivery=3;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),"the same association survives the return to camp");
        auto reloaded=std::make_unique<OriginalCombinedState>(site);
        reloaded->canalWork->waitingParts.clear();reloaded->canalWork->waitingPhases.clear();
        reloaded->canalWork->assignedJobs.clear();
        reloaded->buildings.at(3).state.inputs.workers=11;
        reloaded->buildings.at(3).state.inputs.primaryFigure=9;
        reloaded->process.wildlifeCounter=50;
        need(originalCombinedAfterFigures(*reloaded,order).empty() &&
             reloaded->canalWork->waitingParts==std::vector<size_t>({1}) &&
             reloaded->canalWork->assignedJobs.empty(),
             "reload reconstructs phase-zero jobs without linking the returning worker");
        need(originalCombinedCanalWaiting(*reloaded,*reloaded->buildingContext->monumentRegistry),
             "a later scan retains the unlinked return when the camp has no capacity");
        reloaded->buildings.at(3).state.inputs.primaryFigure=10;
        need(!originalCombinedCanalWaiting(*reloaded,*reloaded->buildingContext->monumentRegistry),
             "an unlinked return requires its own camp association");
        assigned.delivery=1;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"a returning worker must target its camp");
        assigned.action=15;assigned.delivery=2;site.canalWork->assignedJobs={{2,9}};
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"the phase-one job cannot stand in for the worker's earlier assignment");
        assigned.action=16;assigned.delivery=3;site.canalWork->assignedJobs={{1,10}};
        auto& approaching=site.figures.figures[10];approaching.slot=10;approaching.alive=1;approaching.type=10;
        approaching.subtype=102;approaching.action=12;approaching.owner=3;approaching.delivery=1;
        campInputs.workers=25;campInputs.supplierStatus=2;campInputs.primaryFigure=10;
        need(originalCombinedCanalWaiting(site,*c.monumentRegistry),
             "an overwritten job link retains one returning worker beside its new approaching worker");
        auto afterReturnState=std::make_unique<OriginalCombinedState>(site);
        auto& afterReturn=*afterReturnState;afterReturn.figures.figures.erase(9);
        afterReturn.buildings.at(3).state.inputs.supplierStatus=1;
        afterReturn.buildings.at(3).state.inputs.primaryFigure=0;
        need(originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry,true) &&
             !originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry),
             "after the first return, the linked approaching worker remains and a free camp slot needs dispatch");
        afterReturn.buildings.at(3).state.inputs.primaryFigure=10;
        need(originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry,true)&&
             !originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry),
             "the linked traveling worker permits a second dispatch when staffing allows it");
        afterReturn.buildings.at(3).state.inputs.workers=20;
        need(originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry),
             "a camp with one slot keeps its traveling worker as primary");
        afterReturn.buildings.at(3).state.inputs.primaryFigure=11;
        need(!originalCombinedCanalWaiting(afterReturn,*afterReturn.buildingContext->monumentRegistry,true),
             "a primary pointing to an unrelated worker remains unbound");
        afterReturn.buildings.at(3).state.inputs.workers=25;
        afterReturn.buildings.at(3).state.inputs.primaryFigure=10;
        auto twoApproachingState=std::make_unique<OriginalCombinedState>(afterReturn);
        auto& twoApproaching=*twoApproachingState;
        auto& tc=*twoApproaching.buildingContext;
        // Move the camp away from the contiguous three-part registry.
        twoApproaching.buildings.erase(4);
        twoApproaching.buildings.emplace(4,twoApproaching.buildings.at(3));
        twoApproaching.buildings.at(4).state.inputs.identity=4;
        twoApproaching.buildings.erase(3);
        twoApproaching.postFigureRegistry[3]={};
        twoApproaching.postFigureRegistry[4]={233,0,1};
        auto third=twoApproaching.buildings.at(2);
        third.state.inputs.identity=3;third.state.inputs.model=2;
        twoApproaching.buildings.emplace(3,third);
        tc.monumentDefinitions->at(83).push_back(9);
        tc.monumentRegistry->push_back({3,83,1,2,3,0,0});
        twoApproaching.canalWork->plannedParts=3;
        twoApproaching.canalWork->waitingParts={1,3};
        twoApproaching.canalWork->waitingPhases={{1,0},{3,0}};
        twoApproaching.canalWork->assignedJobs={{1,10},{3,11}};
        twoApproaching.figures.figures.at(10).owner=4;
        auto second=twoApproaching.figures.figures.at(10);
        second.slot=11;second.delivery=3;twoApproaching.figures.figures[11]=second;
        twoApproaching.buildings.at(4).state.inputs.supplierStatus=2;
        twoApproaching.buildings.at(4).state.inputs.primaryFigure=11;
        need(originalCombinedCanalWaiting(twoApproaching,*tc.monumentRegistry),
             "two approaching workers preserve distinct ordered stage-zero job links");
        twoApproaching.figures.figures.at(11).owner=3;
        need(!originalCombinedCanalWaiting(twoApproaching,*tc.monumentRegistry),
             "the second approaching worker must belong to the same camp");
        auto mixedState=std::make_unique<OriginalCombinedState>(twoApproaching);
        auto& mixed=*mixedState;auto& mc=*mixed.buildingContext;
        mixed.buildings.emplace(5,mixed.buildings.at(4));mixed.buildings.at(5).state.inputs.identity=5;
        mixed.buildings.erase(4);auto fourth=mixed.buildings.at(3);
        fourth.state.inputs.identity=4;fourth.state.inputs.model=3;mixed.buildings.emplace(4,fourth);
        mixed.postFigureRegistry[4]={83,3,1};mixed.postFigureRegistry[5]={233,0,1};
        mc.monumentDefinitions->at(83).push_back(9);mc.monumentRegistry->push_back({4,83,1,3,4,0,0});
        mixed.canalWork->plannedParts=4;mixed.canalWork->waitingParts={1,4};
        mixed.canalWork->waitingPhases={{1,0},{4,0}};mixed.canalWork->assignedJobs={{1,10},{4,11}};
        auto& working=mixed.figures.figures.at(10);working.owner=5;working.action=13;working.delivery=3;
        auto& incoming=mixed.figures.figures.at(11);incoming.owner=5;incoming.delivery=4;
        auto& workPart=(*mixed.figures.buildings)[3];workPart.type=83;workPart.canalPartWorker=0;
        need(originalCombinedCanalWaiting(mixed,*mc.monumentRegistry),
             "the active part is omitted while its linked worker approaches and another job remains assigned");
        need(originalCombinedCanalDispatchJob(mixed)==size_t(1),
             "ordered pending selection retains a working job while skipping a separate traveling job");
        mixed.canalWork->waitingParts={4,1};
        need(originalCombinedCanalDispatchJob(mixed)==size_t(1),
             "pending selection skips the active travel entry before choosing the next job");
        mixed.canalWork->assignedJobs[4]=10;
        need(!originalCombinedCanalDispatchJob(mixed),"a travel entry with the wrong worker link is rejected");
        mixed.canalWork->assignedJobs[4]=11;mixed.canalWork->waitingParts={1,4};
        working.action=14;workPart.canalPartWorker=10;
        need(originalCombinedCanalWaiting(mixed,*mc.monumentRegistry),
             "the same queue survives the worker's transition to construction");
        {auto separate=mixed;auto& work=*separate.canalWork;work.containersBound=true;
            work.travelJobs={{11,4}};work.activeJobs={{10,3}};
            if(!separate.figures.services)separate.figures.services.emplace();
            auto& travel=separate.figures.figures.at(11);travel.route=2;separate.figures.services->routeOwners[2]=11;
            for(const auto& row:*separate.buildingContext->monumentRegistry){auto& link=separate.figures.buildings->operator[](row.slot);
                link.type=83;link.canalConstruction.emplace().phase=row.phase;}
            need(originalCombinedCanalWaiting(separate,*separate.buildingContext->monumentRegistry,true),
                 "separate pending, travel and active records admit independent worker links");
            {
                auto last=separate;auto& rows=*last.buildingContext->monumentRegistry;
                rows.front().phase=1;
                last.figures.buildings->at(1).canalConstruction->phase=1;
                last.canalWork->waitingParts={4};last.canalWork->waitingPhases={{4,0}};
                last.canalWork->assignedJobs={{4,11}};
                const auto freeBefore=last.figures.freeSlots;
                need(originalCombinedCanalFirstDispatch(last,rows)&&last.figures.freeSlots==freeBefore&&
                     last.canalWork->travelJobs.at(11)==4&&last.canalWork->assignedJobs.at(4)==11,
                     "an eligible camp waits while the only pending job already has a traveler");
                last.figures.services->routeOwners[2]=10;
                need(!originalCombinedCanalFirstDispatch(last,rows),"a mismatched traveler cannot consume the last dispatch opportunity");
            }
            separate.buildingContext->monumentRegistry->at(2).phase=1;
            separate.figures.buildings->at(3).canalConstruction->phase=1;
            separate.figures.buildings->at(3).canalPartWorker=0;
            separate.canalWork->activeJobs[10]=4;separate.figures.figures.at(10).delivery=4;
            separate.figures.buildings->at(4).canalPartWorker=10;
            separate.canalWork->waitingParts={1};separate.canalWork->waitingPhases={{1,0}};
            separate.canalWork->assignedJobs.erase(4);
            need(originalCombinedCanalWaiting(separate,*separate.buildingContext->monumentRegistry,true),
                 "a copied +60 job remains in transit when its +50 part is active for another worker");
            separate.figures.services->routeOwners[2]=10;
            need(!originalCombinedCanalWaiting(separate,*separate.buildingContext->monumentRegistry,true),
                 "the copied in-transit record still requires its worker's route");
            separate.figures.services->routeOwners[2]=11;separate.canalWork->travelJobs[11]=99;travel.delivery=99;
            need(!originalCombinedCanalWaiting(separate,*separate.buildingContext->monumentRegistry,true),
                 "a copied job cannot refer outside this monument");}
        workPart.canalPartWorker=11;
        need(!originalCombinedCanalWaiting(mixed,*mc.monumentRegistry),
             "the active part must reciprocally identify its working laborer");
        workPart.canalPartWorker=10;
        {auto threeState=std::make_unique<OriginalCombinedState>(mixed);auto& three=*threeState;
            auto& camp3=three.buildings.at(5).state.inputs;camp3.workers=28;camp3.supplierStatus=3;camp3.primaryFigure=12;
            auto newest=three.figures.figures.at(11);newest.slot=12;newest.delivery=1;
            three.figures.figures[12]=newest;three.canalWork->assignedJobs[1]=12;
            need(originalCanalActiveRetiredJob(three,three.figures.figures.at(10),true)==size_t(1) &&
                 originalCombinedCanalWaiting(three,*three.buildingContext->monumentRegistry),
                 "a displaced builder keeps its part beside two separately linked travelers");
            three.figures.figures.at(11).action=16;three.figures.figures.at(11).delivery=5;
            need(originalCombinedCanalWaiting(three,*three.buildingContext->monumentRegistry),
                 "a linked returning worker coexists with a displaced builder and a new traveler");
            {auto detached=three;auto& returning=detached.figures.figures.at(12);
                detached.canalWork->assignedJobs={{1,10},{4,11}};detached.canalWork->waitingParts={1};
                detached.canalWork->waitingPhases={{1,0}};detached.buildings.at(5).state.inputs.primaryFigure=11;
                auto& own=detached.figures.figures.at(11);own.action=13;own.delivery=4;own.route=2;
                auto& ownPart=detached.figures.buildings->operator[](4);ownPart.type=83;ownPart.canalPartWorker=0;
                own.destinationX=ownPart.x;own.destinationY=ownPart.y;
                returning.action=15;returning.delivery=1;returning.route=3;
                if(!detached.figures.services)detached.figures.services.emplace();
                detached.figures.services->routeOwners[2]=11;detached.figures.services->routeOwners[3]=12;
                need(originalCanalActiveRetiredJob(detached,returning,true)==size_t(4) &&
                     originalCombinedCanalWaiting(detached,*detached.buildingContext->monumentRegistry),
                     "an unlinked return coexists with a live worker on its own removed job");
                detached.figures.services->routeOwners[2]=12;
                need(!originalCombinedCanalWaiting(detached,*detached.buildingContext->monumentRegistry),
                     "the detached peer must own its route");}
            three.figures.buildings->at(3).canalPartWorker=11;
            need(!originalCombinedCanalWaiting(three,*three.buildingContext->monumentRegistry),
                 "displaced construction still requires the reciprocal worker");
        }
        mixed.buildings.at(5).state.inputs.workers=28;
        need(!originalCombinedCanalWaiting(mixed,*mc.monumentRegistry) &&
             originalCombinedCanalWaiting(mixed,*mc.monumentRegistry,true),
             "a fully staffed camp requests another dispatch instead of silently waiting");
        auto paired=mixed;auto& pc=*paired.buildingContext;
        paired.buildings.emplace(6,paired.buildings.at(5));paired.buildings.at(6).state.inputs.identity=6;
        paired.buildings.at(6).state.inputs.workers=25;paired.buildings.erase(5);
        auto fifth=paired.buildings.at(4);fifth.state.inputs.identity=5;fifth.state.inputs.model=4;
        paired.buildings.emplace(5,fifth);paired.postFigureRegistry[5]={83,4,1};paired.postFigureRegistry[6]={233,0,1};
        pc.monumentDefinitions->at(83).push_back(9);pc.monumentRegistry->push_back({5,83,1,4,5,0,0});
        paired.canalWork->plannedParts=5;paired.figures.figures.at(10).owner=6;
        auto& other=paired.figures.figures.at(11);other.owner=6;other.delivery=5;other.action=13;
        auto& otherPart=(*paired.figures.buildings)[5];otherPart.type=83;otherPart.canalPartWorker=0;
        need(originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "two linked jobs remain pending while distinct selected parts are being reached or worked");
        other.action=14;otherPart.canalPartWorker=11;
        need(originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "both selected parts may be under construction with reciprocal workers");
        paired.buildings.at(6).state.inputs.primaryFigure=0;
        need(originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "a retired worker may have cleared primary while two linked builders remain");
        paired.buildings.at(6).state.inputs.primaryFigure=9;
        need(!originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "an unrelated nonzero primary remains rejected with two builders");
        paired.buildings.at(6).state.inputs.primaryFigure=11;
        other.delivery=3;
        need(!originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "two jobs cannot reserve the same selected part");
        other.delivery=5;otherPart.canalPartWorker=10;
        need(!originalCombinedCanalWaiting(paired,*pc.monumentRegistry),
             "each construction part must identify its own linked worker");
        otherPart.canalPartWorker=11;paired.buildings.at(6).state.inputs.workers=28;
        need(!originalCombinedCanalWaiting(paired,*pc.monumentRegistry) &&
             originalCombinedCanalWaiting(paired,*pc.monumentRegistry,true),
             "two workers do not hide a newly eligible camp slot");
        auto returningPair=paired;auto& rc=*returningPair.buildingContext;
        returningPair.buildings.at(6).state.inputs.workers=25;
        rc.monumentRegistry->at(2).phase=1;
        auto& done=returningPair.figures.figures.at(10);done.action=15;done.delivery=1;
        returningPair.figures.buildings->at(3).canalPartWorker=0;
        need(originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry),
             "multiple completed parts stay out of stage zero while a linked worker returns beside active work");
        done.action=16;done.delivery=6;
        need(originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry),
             "the same association survives the walk back to camp");
        returningPair.canalWork->waitingParts.insert(returningPair.canalWork->waitingParts.begin()+1,3);
        need(!originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry),
             "a second completed part cannot reenter the stage-zero queue");
        returningPair.canalWork->waitingParts.erase(returningPair.canalWork->waitingParts.begin()+1);
        returningPair.figures.figures.at(11).owner=5;
        need(!originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry),
             "returning and active workers must belong to the same camp");
        returningPair.figures.figures.at(11).owner=6;
        returningPair.buildings.at(6).state.inputs.workers=28;
        need(!originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry) &&
             originalCombinedCanalWaiting(returningPair,*rc.monumentRegistry,true),
             "the mixed return scan still detects additional staffing capacity");
        auto bothReturn=returningPair;auto& br=*bothReturn.buildingContext;
        bothReturn.buildings.at(6).state.inputs.workers=25;br.monumentRegistry->at(4).phase=1;
        bothReturn.figures.buildings->at(5).canalPartWorker=0;
        auto& lastReturn=bothReturn.figures.figures.at(11);lastReturn.action=15;lastReturn.delivery=1;
        need(originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry),
             "two returning laborers retain their distinct ordered pending jobs");
        lastReturn.delivery=4;
        need(!originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry),
             "return delivery names the main part rather than the linked pending job");
        lastReturn.action=16;lastReturn.delivery=6;
        need(originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry),
             "both job associations survive the walk to their camp");
        lastReturn.owner=5;
        need(!originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry),
             "returning laborers must share their assigned camp");
        lastReturn.owner=6;bothReturn.canalWork->assignedJobs.at(4)=10;
        need(!originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry),
             "returning jobs cannot both reference the same worker");
        bothReturn.canalWork->assignedJobs.at(4)=11;bothReturn.buildings.at(6).state.inputs.workers=28;
        need(!originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry) &&
             originalCombinedCanalWaiting(bothReturn,*br.monumentRegistry,true),
             "two returning workers do not hide a newly eligible camp slot");
        auto laterRetired=bothReturn;auto& lr=*laterRetired.buildingContext;
        laterRetired.buildings.at(6).state.inputs.workers=0;
        laterRetired.buildings.at(6).state.inputs.supplierStatus=1;
        laterRetired.buildings.at(6).state.inputs.primaryFigure=0;
        laterRetired.figures.figures.at(11)=OriginalFigure{};laterRetired.figures.figures.at(11).slot=11;
        auto& retiredPool=laterRetired.figures.freeSlots;
        retiredPool.erase(std::remove(retiredPool.begin(),retiredPool.end(),11),retiredPool.end());retiredPool.push_back(11);
        const auto& survivor=laterRetired.figures.figures.at(10);
        need(originalCanalRetiredAssociation(laterRetired,survivor)==4 &&
             !originalCanalRetiredPendingJob(laterRetired,survivor) &&
             originalCombinedCanalWaiting(laterRetired,*lr.monumentRegistry),
             "an ineligible camp preserves a retired later job while its earlier worker returns");
        laterRetired.buildings.at(6).state.inputs.workers=25;
        need(originalCombinedCanalWaiting(laterRetired,*lr.monumentRegistry,true) &&
             !originalCombinedCanalWaiting(laterRetired,*lr.monumentRegistry) &&
             !originalCanalRetiredPendingJob(laterRetired,survivor),
             "available capacity still requires the separately bounded dispatch selection");
        laterRetired.buildings.at(6).state.inputs.workers=0;
        laterRetired.figures.figures.at(11).alive=1;laterRetired.figures.figures.at(11).type=19;
        need(!originalCanalRetiredAssociation(laterRetired,survivor) &&
             !originalCombinedCanalWaiting(laterRetired,*lr.monumentRegistry,true),
             "a reused later slot cannot be inferred to be the retired worker");
        auto idle=bothReturn;auto& idleContext=*idle.buildingContext;
        idle.buildings.at(6).state.inputs.workers=0;
        idle.buildings.at(6).state.inputs.supplierStatus=0;
        idle.buildings.at(6).state.inputs.primaryFigure=0;
        for(size_t slot:{size_t(10),size_t(11)}){
            idle.figures.figures.at(slot)=OriginalFigure{};idle.figures.figures.at(slot).slot=slot;
            auto& free=idle.figures.freeSlots;free.erase(std::remove(free.begin(),free.end(),slot),free.end());free.push_back(slot);
        }
        need(originalCombinedCanalWaiting(idle,*idleContext.monumentRegistry),
             "an ineligible camp retains two cleared pending links after its last worker retires");
        idle.buildings.at(6).state.inputs.workers=25;
        need(originalCombinedCanalWaiting(idle,*idleContext.monumentRegistry,true) &&
             !originalCombinedCanalWaiting(idle,*idleContext.monumentRegistry),
             "two independently cleared pending links allow an eligible dispatch scan");
        auto singleIdle=idle;auto& singleContext=*singleIdle.buildingContext;
        singleIdle.canalWork->assignedJobs.erase(4);
        need(originalCombinedCanalWaiting(singleIdle,*singleContext.monumentRegistry,true) &&
             !originalCombinedCanalWaiting(singleIdle,*singleContext.monumentRegistry),
             "a single cleared first job admits a capacity-backed dispatch scan");
        singleIdle.figures.figures.at(10).alive=1;singleIdle.figures.figures.at(10).type=19;
        need(!originalCombinedCanalWaiting(singleIdle,*singleContext.monumentRegistry,true),
             "a recycled live slot cannot be overwritten as a retired job");
        idle.buildings.at(6).state.inputs.workers=0;
        idle.figures.figures.at(11).alive=1;idle.figures.figures.at(11).type=19;
        need(!originalCombinedCanalWaiting(idle,*idleContext.monumentRegistry,true),
             "idle retained links refuse a recycled figure slot");
        idle.figures.figures.at(11).alive=0;idle.figures.figures.at(11).type=0;
        idle.canalWork->assignedJobs.at(4)=10;
        need(!originalCombinedCanalWaiting(idle,*idleContext.monumentRegistry,true),
             "idle retained jobs cannot both name the same cleared slot");
        auto afterRetire=bothReturn;auto& ar=*afterRetire.buildingContext;
        afterRetire.buildings.at(6).state.inputs.workers=25;
        afterRetire.buildings.at(6).state.inputs.supplierStatus=1;
        afterRetire.buildings.at(6).state.inputs.primaryFigure=0;
        afterRetire.figures.figures.at(10)=OriginalFigure{};afterRetire.figures.figures.at(10).slot=10;
        afterRetire.figures.freeSlots.push_back(10);
        need(originalCanalRetiredPendingJob(afterRetire,afterRetire.figures.figures.at(11))==1 &&
             originalCombinedCanalWaiting(afterRetire,*ar.monumentRegistry,true) &&
             !originalCombinedCanalWaiting(afterRetire,*ar.monumentRegistry),
             "a cleared free slot preserves its first pending job while the other worker returns and the camp can dispatch");
        afterRetire.figures.figures.at(10).alive=1;afterRetire.figures.figures.at(10).type=19;
        need(!originalCanalRetiredPendingJob(afterRetire,afterRetire.figures.figures.at(11)) &&
             !originalCombinedCanalWaiting(afterRetire,*ar.monumentRegistry,true),
             "a reused figure slot cannot be treated as the retired laborer");
        afterRetire.figures.figures.at(10).alive=0;afterRetire.figures.figures.at(10).type=0;
        afterRetire.figures.freeSlots.pop_back();
        need(!originalCanalRetiredPendingJob(afterRetire,afterRetire.figures.figures.at(11)),
             "a cleared slot must still belong to the free pool before its association is replaced");
        auto redispatched=afterRetire;
        auto& replacement=redispatched.figures.figures.at(10);replacement.alive=1;replacement.type=10;
        replacement.subtype=102;replacement.owner=6;replacement.action=12;replacement.delivery=1;
        redispatched.buildings.at(6).state.inputs.supplierStatus=2;
        redispatched.buildings.at(6).state.inputs.primaryFigure=10;
        need(originalCombinedCanalWaiting(redispatched,*redispatched.buildingContext->monumentRegistry),
             "a replacement on the earlier pending job coexists with the later job's returning worker");
        auto independent=returningPair;auto& ic=*independent.buildingContext;
        independent.buildings.at(6).state.inputs.workers=25;
        independent.buildings.at(6).state.inputs.supplierStatus=1;
        independent.buildings.at(6).state.inputs.primaryFigure=0;
        auto& active=independent.figures.figures.at(10);active.action=13;active.delivery=5;active.route=1;
        auto& activePart=independent.figures.buildings->at(5);activePart.canalPartWorker=0;
        active.destinationX=activePart.x;active.destinationY=activePart.y;
        independent.figures.services->routeOwners[1]=10;
        independent.figures.figures.at(11)=OriginalFigure{};independent.figures.figures.at(11).slot=11;
        auto& free=independent.figures.freeSlots;free.erase(std::remove(free.begin(),free.end(),11),free.end());free.push_back(11);
        need(originalCanalActiveRetiredJob(independent,active,false)==1 &&
             originalCombinedCanalWaiting(independent,*ic.monumentRegistry,true) &&
             !originalCombinedCanalWaiting(independent,*ic.monumentRegistry),
             "an active part and a retired pending link admit the eligible camp dispatch");
        independent.figures.services->routeOwners[1]=12;
        need(!originalCanalActiveRetiredJob(independent,active,false),"the active worker must own its existing route");
        independent.figures.services->routeOwners[1]=10;
        independent.figures.figures.at(11).alive=1;independent.figures.figures.at(11).type=19;
        need(!originalCanalActiveRetiredJob(independent,active,false),"a reused retained slot remains unbound");
        independent.figures.figures.at(11)=OriginalFigure{};independent.figures.figures.at(11).slot=11;
        auto replacementState=independent;auto& next=replacementState.figures.figures.at(12);
        next.slot=12;next.alive=1;next.type=10;next.subtype=102;next.owner=6;next.action=12;next.delivery=1;
        replacementState.canalWork->assignedJobs.at(1)=12;
        replacementState.buildings.at(6).state.inputs.supplierStatus=2;
        replacementState.buildings.at(6).state.inputs.primaryFigure=12;
        need(originalCombinedCanalWaiting(replacementState,*replacementState.buildingContext->monumentRegistry),
             "a replaced pending link leaves the old worker's route and active part intact");
        replacementState.figures.figures.at(10).action=14;
        replacementState.figures.buildings->at(5).canalPartWorker=10;
        need(originalCombinedCanalWaiting(replacementState,*replacementState.buildingContext->monumentRegistry),
             "the independently active worker may begin construction after reassignment");
        auto cycle=replacementState;auto& cc=*cycle.buildingContext;
        cycle.buildings.emplace(7,cycle.buildings.at(6));cycle.buildings.at(7).state.inputs.identity=7;
        cycle.buildings.erase(6);auto sixth=cycle.buildings.at(5);
        sixth.state.inputs.identity=6;sixth.state.inputs.model=5;cycle.buildings.emplace(6,sixth);
        cycle.postFigureRegistry[6]={83,5,1};cycle.postFigureRegistry[7]={233,0,1};
        cc.monumentDefinitions->at(83).push_back(9);cc.monumentRegistry->push_back({6,83,1,5,6,0,0});
        cc.monumentRegistry->at(4).phase=1;cycle.canalWork->plannedParts=6;
        auto& former=cycle.figures.figures.at(10);former.action=16;former.owner=7;former.delivery=7;
        cycle.figures.buildings->at(5).canalPartWorker=0;
        auto& selected=cycle.figures.figures.at(12);selected.action=13;selected.owner=7;selected.delivery=6;selected.route=2;
        auto& selectedPart=(*cycle.figures.buildings)[6];selectedPart.type=83;selectedPart.canalPartWorker=0;
        selected.destinationX=selectedPart.x;selected.destinationY=selectedPart.y;cycle.figures.services->routeOwners[2]=12;
        need(originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),
             "an unlinked returning laborer coexists with the linked worker travelling to a distinct part");
        selected.action=14;selectedPart.canalPartWorker=12;
        need(originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),
             "the linked worker can begin construction while the earlier worker returns");
        selected.owner=6;
        need(!originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),"both independent workers must share a camp");
        selected.owner=7;cycle.figures.figures.at(11).alive=1;cycle.figures.figures.at(11).type=19;
        need(!originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),"a reused stale slot remains unsupported");
        cycle.figures.figures.at(11)=OriginalFigure{};cycle.figures.figures.at(11).slot=11;
        former.action=15;former.delivery=1;
        need(originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),"the independent return uses the monument root");
        former.delivery=4;
        need(!originalCombinedCanalWaiting(cycle,*cc.monumentRegistry),"an unrelated return target is refused");
        auto unsupported=cycle;auto& uc=*unsupported.buildingContext;
        uc.monumentRegistry->at(4).phase=0;
        auto& orphan=unsupported.figures.figures.at(10);orphan.action=13;orphan.delivery=5;
        orphan.destinationX=unsupported.figures.buildings->at(5).x;orphan.destinationY=unsupported.figures.buildings->at(5).y;
        need(originalCombinedCanalWaiting(unsupported,*uc.monumentRegistry),
             "two independently validated part routes survive a replaced job link and a retired peer");
        unsupported.figures.services->routeOwners[1]=9;
        need(!originalCombinedCanalWaiting(unsupported,*uc.monumentRegistry),
             "the displaced worker must retain ownership of its part route");
        unsupported.figures.services->routeOwners[1]=10;
        auto multiple=std::make_unique<OriginalCombinedState>(unsupported);auto& many=*multiple;
        auto newcomer=many.figures.figures.at(12);newcomer.slot=13;newcomer.action=12;newcomer.delivery=1;newcomer.route=3;
        many.figures.services->routeOwners[3]=13;many.figures.figures[13]=newcomer;many.canalWork->assignedJobs[1]=13;
        many.buildings.at(7).state.inputs.supplierStatus=3;many.buildings.at(7).state.inputs.primaryFigure=13;
        need(originalCombinedCanalWaiting(many,*many.buildingContext->monumentRegistry),
             "each displaced worker retains a separately validated part beside a new traveler");
        many.figures.buildings->at(6).canalPartWorker=10;
        need(!originalCombinedCanalWaiting(many,*many.buildingContext->monumentRegistry),
             "each displaced construction claim must still identify its own worker");
        assigned.owner=4;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),"the unlinked return must still belong to the same camp");
        site.figures.figures.erase(10);assigned.owner=3;campInputs.primaryFigure=0;
        c.monumentRegistry->at(1).phase=0;site.canalWork->waitingParts={1,2};site.canalWork->waitingPhases={{1,0},{2,0}};site.canalWork->assignedJobs.clear();
        site.figures.figures.erase(9);
        site.buildings.erase(3);
        site.buildings.at(1).state.inputs.identity=3;
        need(!originalCombinedCanalWaiting(site,*c.monumentRegistry),
             "a replaced site cannot supply the pending main to the monthly goal");
        site.buildings.at(1).state.inputs.identity=1;
        site.process.wildlifeCounter=50;site.postFigureRegistry[3]={233,0,1};
        need(originalCombinedAfterFigures(site,order)=="refused_unported_56c880","a live worker camp requires dispatch");
    }
    scan=countdown;scan.process.wildlifePause.reset();
    need(originalCombinedAfterFigures(scan,order)=="refused_missing_session_input",
        "combined post figure process bytes have no library fallback");
    auto accounting=countdown;accounting.phase=1;auto& ac=*accounting.buildingContext;
    ac.month=7;ac.formations.emplace();ac.cityEmployment.emplace();ac.cityEmployment->available=10;
    ac.cityEmployment->rows[0]={6,0,0,0,3};ac.cityEmployment->shortageNotice=false;ac.cityEmployment->unemploymentNotice=false;
    ac.houseTaxModel.emplace();ac.scenarioFoodOverride=0;ac.populationTotal=0;ac.populationPeak=0;ac.serviceCoverage=std::array<int32_t,11>{};
    ac.goodsRecords=std::vector<OriginalBuildingGoodsRecord>(1);ac.storageRoadStatus.emplace();ac.poolRoadSelected.emplace();ac.accounting.emplace();
    ac.accounting->wages=120;ac.accounting->wagesPaid=20;ac.accounting->festivalCount=13;
    auto second=accounting.buildings.at(8);second.state.building.slot=9;second.state.inputs.identity=9;
    accounting.buildings.emplace(9,second);accounting.figures.buildings->emplace(9,wl);
    ac.buildingInputs->emplace(9,second.state.inputs);ac.buildings->emplace(9,second.state.building);
    need(originalCombinedBeforeFigures(accounting,order).empty()&&ac.accountingCalls==1&&ac.formationCalls==1&&accounting.phase==2&&
        ac.accounting->wageForecast==56&&ac.accounting->festivalCapacity==9,
        "combined accounting runs once for the whole pool through public building services");
    auto absent=accounting;absent.phase=1;absent.buildingContext->cityEmployment->shortageNotice.reset();
    need(originalCombinedBeforeFigures(absent,order)=="city_accounting_4f1560_4ac2fa",
        "combined accounting does not invent notification history");
    auto diagnostic=accounting;diagnostic.phase=1;diagnostic.buildingContext->cityEmployment->shortageNotice.reset();
    const auto oldCalls=diagnostic.buildingContext->accountingCalls;
    std::vector<OriginalRefusalCensusEvent> census;originalRefusalCensus=&census;
    const auto censusResult=originalCombinedBeforeFigures(diagnostic,order);originalRefusalCensus=nullptr;
    need(censusResult.empty()&&diagnostic.phase==2&&diagnostic.buildingContext->accountingCalls==oldCalls&&
         census.size()==1&&census[0].refusal=="city_accounting_4f1560_4ac2fa"&&census[0].phase==1,
         "diagnostic no-op records the refused accounting phase without publishing its writes");
    auto resources=countdown;resources.phase=20;auto& rc=*resources.buildingContext;
    rc.activeSide=4;rc.cropBase=112*229;resources.figures.cropBase=rc.cropBase;resources.figures.activeSide=4;
    rc.resourceGrowth.emplace();auto& growth=*rc.resourceGrowth;growth.surface.image.assign(51984,999);
    growth.surface.feature.resize(51984);growth.surface.randomByte.resize(51984);growth.surface.roadDistance.resize(51984);growth.owners.resize(51984);
    growth.imageBases={{0x620,1000},{0x624,2000},{0x625,3000},{0x627,4000}};
    const size_t resourceCell=112*229+228;resources.figures.terrain.at(resourceCell)=1;growth.surface.roadDistance.at(resourceCell)=253;
    resources.buildings.emplace(9,second);resources.figures.buildings->emplace(9,wl);
    rc.buildingInputs->emplace(9,second.state.inputs);rc.buildings->emplace(9,second.state.building);
    need(originalCombinedBeforeFigures(resources,order).empty()&&growth.calls==1&&growth.randomCalls==1&&
        resources.process.randomHistory->cursor==2&&resources.figures.services->randomHistory->cursor==2&&
        growth.surface.roadDistance.at(resourceCell)==255,
        "combined phase20 resource scan runs once after all records and carries engine RNG history");
    resources.phase=20;resources.buildingContext->resourceGrowth.reset();
    need(originalCombinedBeforeFigures(resources,order)=="explicit_phase_terrain_disabled_context_required",
        "combined phase20 refuses missing terrain growth instead of skipping it");
    std::vector<uint8_t> wire{1,0,1,0,0,0,255,255,0,0,6,0,'F','i','g','u','r','e',7,0};
    for(const auto& field:emperor::file_io::research::figure7_fields)for(size_t n=0;n<field.bytes;++n){
        const auto offset=field.receiver_offset+n;wire.push_back(offset==108?7:offset==109?1:0);}
    wire.push_back(0);const auto formed=parseOriginalSavedFigures(wire,0,wire.size(),17,0);
    need(formed.status==OriginalFigureStatus::Complete&&formed.slots.at(0).formationOrdinal==7&&formed.slots.at(0).formationStationary==1,
        "combined formation bytes retain independent Figure7 receiver108 and109");
    auto network=countdown;network.phase=7;network.figures.cropBase=112*229;network.figures.activeSide=4;
    network.figures.passability.reset();network.buildingContext->movement.reset();
    need(originalCombinedBeforeFigures(network,order).empty()&&network.buildingContext->networkCalls==1&&
        network.figures.roadNetworks==std::vector<uint8_t>(51984),
        "combined phase7 empty terrain seed set clears networks through the committed rank API without movement");
    network.phase=7;network.figures.terrain.at(112*229)=0x40;
    need(originalCombinedBeforeFigures(network,order)=="road_refresh_4acfc0_426df0_1391fe0",
        "combined phase7 positive road seed still requires full movement masks");
    OriginalFigureUpdateContext projected;projected.cropBase=112*229;projected.activeSide=4;
    projected.terrain.assign(51984,0);projected.buildingOwners.assign(51984,0);projected.buildings.emplace();
    projected.buildings->emplace(0,OriginalFigureBuildingLink{});
    const size_t projectedBase=*projected.cropBase;projected.terrain[projectedBase]=0x40;
    projected.terrain[projectedBase+1]=0x10000;projected.terrain[projectedBase+2]=0x40;
    const auto projectedLabels=originalFigureRoadNetworks(projected);
    need(projectedLabels&&projectedLabels->at(projectedBase)==1&&projectedLabels->at(projectedBase+1)==0&&
        projectedLabels->at(projectedBase+2)==2&&!projected.passability,
        "combined network B0C projection excludes river pointer outcomes without claiming full movement masks");
    projected.terrain[projectedBase+1]=0x40;const auto connectedLabels=originalFigureRoadNetworks(projected);
    need(connectedLabels&&connectedLabels->at(projectedBase+2)==1,
        "combined network B0C projection retains water4 between road seeds");
    OriginalFigureUpdateContext waiting;waiting.buildings.emplace();waiting.modelSpeeds[11]=8;
    OriginalFigure migrant;migrant.slot=2;migrant.type=11;migrant.alive=1;migrant.home=8;migrant.action=6;
    migrant.counter=2;migrant.frame=9;migrant.direction=2;migrant.progress=20;migrant.cell=10000;
    migrant.image=123;migrant.secondaryImage=456;waiting.figures.emplace(2,migrant);
    auto& migrantHouse=waiting.buildings->operator[](8);migrantHouse.type=3;migrantHouse.alive=3;migrantHouse.accepting=1;migrantHouse.worker=2;
    SG3Archive walking;walking.version=214;walking.numImages=128;walking.sprites.resize(128);walking.imageIndex.fill(1);
    walking.bitmaps.resize(1);walking.bitmaps[0].filename="China_Figure.bmp";
    walking.sprites[0].animationSpriteCount=12;walking.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> walkingRefs{{38,&walking}};
    {
        auto heroArt=walking;heroArt.imageIndex[1]=97;
        const std::map<uint32_t,const SG3Archive*> heroRefs{{26,&heroArt}};
        OriginalFigure hero;hero.runtimeClass=OriginalFigureClass::FriendlyHero;hero.slot=4;
        hero.type=79;hero.alive=1;hero.action=6;hero.movementMode=3;hero.frame=4;
        hero.x=hero.destinationX=35;hero.y=hero.destinationY=41;
        need(originalSavedNuWaPose(hero,heroRefs,0,false)&&hero.image==(26u<<14)+96&&hero.frame==4,
             "standing NuWa uses her own single frame without losing the walking counter");
        hero.destinationX=36;
        need(originalSavedNuWaPose(hero,heroRefs,0,false)&&hero.image==(26u<<14)+32,
             "a walking hero uses the frame-major direction group");
        hero.subtype=1;
        need(!originalSavedNuWaPose(hero,heroRefs,0,false),"another hero cannot borrow NuWa's image");
        OriginalFigureProfile pool;pool.cellHeads.assign(51984,0);
        OriginalFigure cleared;cleared.slot=7;cleared.alive=2;
        need(originalSavedEmptyEffect(cleared,pool),"unlinked cleared effect is a persistent marker");
        pool.status=OriginalFigureStatus::Complete;pool.declared=pool.parsed=2000;
        pool.slots.resize(2000);
        for(size_t i=0;i<pool.slots.size();++i)pool.slots[i].slot=i;
        pool.slots[7]=cleared;pool.slots[7].recordOffset=100;
        const std::vector<uint32_t> terrain(51984,0);
        need(!originalFigurePostLoadContext(pool,{},terrain).complete,"strict post-load still refuses the marker");
        const auto loaded=originalFigurePostLoadContext(pool,{},terrain,{},nullptr,nullptr,nullptr,nullptr,{},std::nullopt,{},nullptr,true);
        need(loaded.complete&&loaded.context&&loaded.context->figures.at(7).alive==2&&
            std::find(loaded.context->freeSlots.begin(),loaded.context->freeSlots.end(),7)==loaded.context->freeSlots.end(),
            "the empty marker retains state 2 and stays out of the allocation queue");
        const auto stepped=originalFigureOrderedNextPass(*loaded.context,{});
        need(stepped.complete&&stepped.context&&stepped.context->figures.at(7).alive==2&&
             !stepped.context->figures.at(7).age&&!stepped.figures.count(7),
             "no drawing, update or retirement runs on the preserved slot");
        auto linked=*stepped.context;
        linked.cellHeads[101]=7;
        need(!originalFigureOrderedNextPass(linked,{}).complete,"a new cell reference prevents skipping the slot");
        pool.slots[8].alive=1;pool.slots[8].target=7;
        need(!originalSavedEmptyEffect(cleared,pool),"a targeted slot cannot be treated as empty");
        pool.slots[8].alive=0;
        pool.cellHeads[101]=7;
        need(!originalSavedEmptyEffect(cleared,pool),"a linked pending effect cannot be skipped");
        pool.cellHeads[101]=0;cleared.type=9;
        need(!originalSavedEmptyEffect(cleared,pool),"real effects still require their removal pass");
    }
    {
        OriginalFigure envoy;envoy.runtimeClass=OriginalFigureClass::Emissary;envoy.type=44;
        envoy.alive=1;envoy.owner=43;envoy.action=6;envoy.counter=85;envoy.linkedBuilding=1;
        envoy.variant=25;envoy.emissaryPayload={3,800};
        need(originalSavedWaitingEnvoy(envoy),"paused outbound gift precedes its first walking image");
        envoy.emissaryPayload[1]=0;
        need(!originalSavedWaitingEnvoy(envoy),"a goods gift requires a quantity");
        envoy.emissaryPayload[1]=800;envoy.action=8;
        need(!originalSavedWaitingEnvoy(envoy),"an active route cannot borrow the initial wait");
        envoy.action=6;envoy.linkedBuilding=4;envoy.hidden=1;envoy.image=10;
        need(!originalSavedWaitingEnvoy(envoy),"a trade request cannot carry a gift");
        envoy.emissaryPayload[1]=0;
        need(originalSavedWaitingEnvoy(envoy),"waiting trade requests still require a resolved image");
    }
    const auto held=originalFigureFirstUpdate(migrant,walkingRefs,&waiting);
    need(held.state&&held.state->counter==1&&held.state->frame==0&&held.state->hidden==1&&held.state->action==6&&
        held.state->progress==20&&held.state->image!=123&&held.state->secondaryImage==0,
        "combined allocated worker countdown holds position and selects frame0 before road lookup");
    migrant.counter=1;waiting.workerRoadExits[8]=std::make_pair(int16_t(7),int16_t(9));
    const auto departing=originalFigureFirstUpdate(migrant,walkingRefs,&waiting);
    need(departing.state&&departing.state->counter==0&&departing.state->action==7&&departing.state->destinationX==7&&
        departing.state->destinationY==9&&departing.state->hidden==1&&departing.state->progress==20,
        "combined worker countdown expiry uses cited road exit without moving in the transition call");
    waiting.workerRoadExits[8]=std::nullopt;const auto stranded=originalFigureFirstUpdate(migrant,walkingRefs,&waiting);
    need(stranded.state&&stranded.state->alive==2&&stranded.state->action==6,
        "combined worker countdown expiry removes when complete road scan finds no exit");
    waiting.workerRoadExits.clear();need(!originalFigureFirstUpdate(migrant,walkingRefs,&waiting).state,
        "combined worker countdown expiry refuses an unknown road scan");
    // Compare the interior fast path to the full candidate publication, and
    // exercise both a zero-step schedule and actual in-cell movement.
    for(int speed:{0,1,8})for(int phase:{0,1}){
        auto walkingWorker=migrant;walkingWorker.action=7;walkingWorker.route=1;walkingWorker.progress=3;
        walkingWorker.direction=2;walkingWorker.routePhase=uint8_t(phase);walkingWorker.state85=0;
        auto source=waiting;source.modelSpeeds[11]=speed;source.figures.at(2)=walkingWorker;source.roadblockGate=7;
        auto local=source;auto expected=walkingWorker;expected.image=expected.secondaryImage=0;expected.movementMode=3;expected.hidden=0;
        expected.frame=uint8_t(expected.frame+1);if(expected.frame>=12)expected.frame=0;
        const auto movement=originalFigureFollowRouteCandidate(expected,unsigned(speed),0,local);
        need(bool(movement.state),"worker candidate interior movement");expected=*movement.state;
        need(originalFigureWriteWalkingImage(expected,0x4c15,walkingRefs,source.view,false,false),"worker interior image");
        OriginalFigureFirstUpdate reference;originalFigurePublishWrites(reference,expected,source,local);
        for(bool captureSharedState:{true,false}){
            const auto actual=originalWorkerFirstUpdate(walkingWorker,walkingRefs,&source,0,captureSharedState);
            need(actual.state&&actual.state->progress==expected.progress&&actual.state->routePhase==expected.routePhase&&
                actual.state->subX==expected.subX&&actual.state->subY==expected.subY&&actual.state->image==expected.image&&
                actual.state->frame==expected.frame&&
                // A sparse interior update leaves the gate untouched on a
                // zero-step phase. Apply the same optional write as the ordered pass.
                (actual.roadblockGate?actual.roadblockGate:source.roadblockGate)==reference.roadblockGate&&
                (captureSharedState||bool(actual.roadblockGate)==(!speed||originalFigureMovementSteps(speed,phase).first))&&
                actual.linkedWrites.empty()&&actual.cellHeads==reference.cellHeads&&
                actual.ownFigureOnly==!captureSharedState&&bool(actual.buildings)==captureSharedState,
                "worker interior path matches the full candidate with or without a shared-state snapshot");
        }
    }
    auto removed=*stranded.state;waiting.services.emplace();waiting.cellHeads.assign(51984,0);waiting.cellHeads[10000]=2;
    waiting.buildings->operator[](0).worker=77;waiting.figures.at(2)=removed;
    need(originalFigureRemoveArrivedWorker(removed,waiting)&&!removed.alive&&waiting.cellHeads[10000]==0&&
        waiting.buildings->at(0).worker==0&&waiting.freeSlots==std::vector<size_t>{2},
        "combined rejected worker cleanup clears owner slot0 then unlinks and enqueues the figure");
    auto wellContext=waiting;wellContext.models[28]={};wellContext.models[28][15]=4;wellContext.modelSpeeds[28]=6;
    OriginalFigure well;migrantHouse={};migrantHouse.type=72;migrantHouse.alive=1;migrantHouse.primaryFigure=2;
    well.slot=2;well.type=28;well.alive=1;well.owner=8;well.action=6;well.counter=30;well.frame=0;well.direction=2;well.cell=10000;
    wellContext.buildings->at(8)=migrantHouse;wellContext.figures[2]=well;
    const auto begun=originalFigureFirstUpdate(well,walkingRefs,&wellContext);
    need(begun.state&&begun.state->action==1&&begun.state->counter==30&&begun.state->frame==1&&
        begun.state->cell==well.cell&&begun.state->progress==well.progress,
        "combined allocated Well service enters action1 without countdown or movement");
    {auto returning=wellContext;auto walker=well;walker.action=1;walker.roamSteps=384;walker.route=0;returning.figures[2]=walker;
        auto& building=returning.buildings->at(8);building.x=5;building.y=5;building.size=1;building.serviceCount=1;building.roadX=4;building.roadY=5;
        returning.cropBase=0;returning.activeSide=20;returning.terrain.assign(51984,0);returning.buildingOwners.assign(51984,0);returning.roadNetworks.assign(51984,0);
        returning.terrain[1144]=0x40;returning.roadNetworks[1144]=1;
        need(!originalFigureFirstUpdate(walker,walkingRefs,&returning).state,"strict Well return remains withheld");
        returning.wellRankedReturn=true;const auto result=originalFigureFirstUpdate(walker,walkingRefs,&returning);
        need(result.state&&result.state->action==2&&result.state->destinationX==4&&result.state->destinationY==5&&result.state->roamSteps==0,
             "Well return uses ranked road selected from saved owner road coordinates");}
    for(int action:{1,2}){
        auto destroyed=wellContext;auto walker=well;walker.action=action;walker.route=action==1?0:4;
        destroyed.buildings->at(8).alive=4;destroyed.figures[2]=walker;
        destroyed.cellHeads[walker.cell]=2;if(walker.route)destroyed.services->routeOwners[4]=2;destroyed.freeSlots.clear();
        need(!originalFigureFirstUpdate(walker,walkingRefs,&destroyed).state,"strict Well collapse remains withheld");
        destroyed.wellRankedReturn=true;
        destroyed.buildings->at(8).primaryFigure=3;
        need(!originalFigureFirstUpdate(walker,walkingRefs,&destroyed).state,"do not retire a different well walker");
        destroyed.buildings->at(8).primaryFigure=2;
        const auto result=originalFigureFirstUpdate(walker,walkingRefs,&destroyed);
        need(result.state&&result.state->alive==2,"patrolling or returning Well walker retires after its owner collapses");
        auto removed=*result.state;destroyed.figures[2]=removed;
        need(originalFigureRemoveArrivedWorker(removed,destroyed)&&!destroyed.buildings->at(8).primaryFigure&&
             !destroyed.services->routeOwners[4]&&!destroyed.cellHeads[walker.cell],
             "retired Well walker releases its owner, route and cell links");}
    {auto departure=wellContext;auto person=well;person.type=12;person.action=6;person.counter=3;person.direction=2;
        departure.figures[2]=person;auto heldDeparture=originalFigureFirstUpdate(person,walkingRefs,&departure);
        need(heldDeparture.state&&heldDeparture.state->counter==4&&heldDeparture.state->frame==0&&heldDeparture.state->hidden==1,
             "type12 emigrant waits through counter four before finding a road");
        person.counter=4;departure.figures[2]=person;
        departure.cropBase=0;departure.activeSide=20;departure.terrain.assign(51984,0);departure.buildingOwners.assign(51984,0);departure.roadNetworks.assign(51984,0);
        person.x=person.y=4;person.subX=person.subY=80;person.cell=916;departure.figures[2]=person;
        departure.terrain[917]=0x40;departure.roadNetworks[917]=1;
        auto road=originalFigureFirstUpdate(person,walkingRefs,&departure);
        need(road.state&&road.state->counter==5&&road.state->action==7&&road.state->destinationX==5&&road.state->destinationY==4,
             "type12 emigrant starts free movement toward the first ranked nearby road at counter five");
        departure.buildingOwners[915]=8;
        for(uint16_t type:{82,233}){
            departure.buildings->at(8).type=type;
            const auto besideConstruction=originalFigureFirstUpdate(person,walkingRefs,&departure);
            need(besideConstruction.state&&besideConstruction.state->action==7&&
                 besideConstruction.state->destinationX==5&&besideConstruction.state->destinationY==4,
                 "emigrant finds the road alongside a palace part or laborers' camp");
        }
        departure.terrain[917]=0;departure.roadNetworks[917]=0;
        need(!originalFigureFirstUpdate(person,walkingRefs,&departure).state,
             "type12 no-road branch remains strict without a bound scratch target");
        for(int counter:{5,127}){
            person.action=4;person.counter=int16_t(counter);person.frame=11;
            const auto struck=originalFigureFirstUpdate(person,walkingRefs,&departure);
            const auto death=originalFigureImageGroup(0x4c08,walkingRefs);
            need(death&&struck.state&&struck.state->counter==std::min(counter+1,127)&&
                 struck.state->alive==(counter==127?2:1)&&struck.state->frame==0&&
                 struck.state->image==death->first+unsigned(std::min(counter+1,11)),
                 "struck emigrant advances the corpse timer and selects the direct death frame");}
        // 4CA7AE marks the emigrant at the exit. 4C9110 selects 4C8D4C,
        // which skips building writes for a zero owner and home.
        person.action=8;person.direction=8;person.alive=2;person.owner=person.home=0;
        person.route=46;departure.figures[2]=person;departure.cellHeads[person.cell]=2;
        departure.services->routeOwners[46]=2;departure.freeSlots.clear();
        need(originalFigureRemoveArrivedWorker(person,departure)&&!person.alive&&
             departure.cellHeads[916]==0&&departure.services->routeOwners[46]==0&&
             departure.freeSlots==std::vector<size_t>{2},
             "type12 city exit releases its route and recycles the emigrant slot");}
    auto emigrantContext=wellContext;emigrantContext.modelSpeeds[13]=6;auto emigrant=well;emigrant.type=13;emigrant.counter=50;emigrant.frame=9;
    emigrantContext.figures[2]=emigrant;const auto waitingEmigrant=originalFigureFirstUpdate(emigrant,walkingRefs,&emigrantContext);
    need(waitingEmigrant.state&&waitingEmigrant.state->counter==51&&waitingEmigrant.state->frame==0&&waitingEmigrant.state->action==6&&
        waitingEmigrant.state->cell==emigrant.cell,"combined allocated emigrant waits through inclusive51 with no movement");
    emigrant.counter=51;
    const auto expiredEmigrant=originalFigureFirstUpdate(emigrant,walkingRefs,&emigrantContext);
    need(!expiredEmigrant.state&&expiredEmigrant.status==OriginalFigureUpdateStatus::MigrantHouseSearch,
         "combined emigrant wait expiry requires serialized exit coordinates when no house qualifies");
    emigrantContext.migrationRoadEndpoints=std::array<int16_t,4>{2,3,8,9};
    const auto departingEmigrant=originalFigureFirstUpdate(emigrant,walkingRefs,&emigrantContext);
    need(departingEmigrant.state&&departingEmigrant.state->action==9&&departingEmigrant.state->counter==0&&
        departingEmigrant.state->destinationX==8&&departingEmigrant.state->destinationY==9&&departingEmigrant.state->cell==emigrant.cell,
        "combined emigrant no-house branch targets serialized exit without moving or fitting a timestamp");
    auto nearestContext=emigrantContext;OriginalFigureBuildingLink vacant;vacant.type=3;vacant.alive=1;vacant.accepting=1;
    vacant.roadDistance=1;vacant.freeSlots=2;vacant.x=emigrant.x+2;vacant.y=emigrant.y+2;
    nearestContext.buildings->emplace(10,vacant);vacant.x=emigrant.x+3;vacant.y=emigrant.y;
    nearestContext.buildings->emplace(11,vacant);vacant.x=emigrant.x+2;vacant.y=emigrant.y;
    nearestContext.buildings->emplace(12,vacant);
    need(originalFigureNearestHouse(emigrant,nearestContext)==10,"combined nearest house uses Chebyshev distance and first strict tie");
    nearestContext.buildings->at(10).worker=4;
    need(originalFigureNearestHouse(emigrant,nearestContext)==12,"combined nearest house excludes an existing worker reservation");
    nearestContext.workerRoadExits[12]=std::make_pair(int16_t(7),int16_t(6));
    const auto reservedEmigrant=originalFigureFirstUpdate(emigrant,walkingRefs,&nearestContext);
    need(reservedEmigrant.state&&reservedEmigrant.state->action==7&&reservedEmigrant.state->home==12&&
        reservedEmigrant.buildings->at(12).worker==2&&reservedEmigrant.state->destinationX==7&&reservedEmigrant.state->destinationY==6,
         "combined emigrant reserves selected house and uses the cited complete road query");
    auto arrivingContext=nearestContext;arrivingContext.cropBase=0;arrivingContext.services->population.emplace();
    {
        auto city=nearestContext;
        auto traveler=*reservedEmigrant.state;
        traveler.owner=0;traveler.alive=2;traveler.route=24;traveler.progress=3;traveler.direction=2;
        city.buildings->at(0).worker=77;city.buildings->at(12).worker=2;
        city.services->routeOwners[24]=2;city.cellHeads[traveler.cell]=2;city.figures[2]=traveler;
        auto last=originalFigureFirstUpdate(traveler,walkingRefs,&city);
        need(last.state&&last.state->action==7&&last.state->alive==2&&last.state->progress>3,
             "retiring migrant still moves toward its reserved house in its final pool update");
        auto retired=*last.state;
        need(originalFigureRemoveArrivedWorker(retired,city)&&city.services->routeOwners[24]==0&&
             city.cellHeads[traveler.cell]==0&&city.buildings->at(0).worker==0&&city.buildings->at(12).worker==2,
             "retirement releases the route and clears the owner worker field selected by the home gate");
    }
    arrivingContext.services->population->total=10;arrivingContext.services->population->peak=11;
    auto arriving=emigrant;arriving.action=8;arriving.home=12;arriving.x=arriving.y=1;arriving.cell=229;
    arriving.subX=arriving.subY=20;arriving.freeRemainingX=arriving.freeRemainingY=0;arriving.employmentAmount=5;
    arrivingContext.figures[2]=arriving;arrivingContext.cellHeads.assign(51984,0);arrivingContext.cellHeads[229]=2;
    auto& arrivalHouse=arrivingContext.buildings->at(12);arrivalHouse.worker=2;arrivalHouse.houseModel=0;arrivalHouse.residents=6;
    arrivalHouse.laborDisabled=false;arrivingContext.houseCapacities[0]=8;
    const auto arrived=originalFigureFirstUpdate(arriving,walkingRefs,&arrivingContext);
    need(arrived.state&&arrived.state->alive==2&&arrived.state->employmentAmount==2&&arrived.state->home==12&&
        arrived.buildings->at(12).residents==8&&arrived.buildings->at(12).freeSlots==0&&arrived.buildings->at(12).worker==0&&
        arrived.services->population->total==12&&arrived.services->population->peak==12&&
        !arrived.services->population->lastArrival&&arrived.services->population->rehousedExcess==2,
        "combined emigrant free arrival clamps vacancy and publishes exact house and population writes");
    auto cleanupContext=arrivingContext;cleanupContext.buildings=arrived.buildings;
    auto cleaned=*arrived.state;cleanupContext.figures[2]=cleaned;cleanupContext.buildings->at(8).worker=77;
    need(originalFigureRemoveArrivedWorker(cleaned,cleanupContext)&&cleanupContext.buildings->at(12).worker==0&&
        cleanupContext.buildings->at(8).worker==0&&cleanupContext.cellHeads[229]==0,
        "combined emigrant cleanup retains arrival release and clears owner62 under nonzero home64");
    arrivingContext.figures[2]=arriving;arrivingContext.cellHeads[229]=2;arrivalHouse.residents=0;
    for(unsigned type:{3u,11u}){
        auto empty=arrivingContext;
        auto& home=empty.buildings->at(12);
        home.type=type;
        empty.houseCapacities[11]=3;
        const auto settled=originalFigureFirstUpdate(arriving,walkingRefs,&empty);
        need(settled.state&&settled.state->alive==2&&settled.buildings&&settled.services,
            "rehousing publishes an empty house arrival");
        const auto& occupied=settled.buildings->at(12);
        const int amount=type==3?5:3;
        need(occupied.type==(type==3?2:13)&&occupied.houseModel==(type==3?0:10)&&
            occupied.residents==amount&&occupied.freeSlots==(type==3?3:0)&&!occupied.worker&&
            settled.services->population->rehousedExcess==uint32_t(amount)&&settled.services->population->total==10+amount&&
            !settled.services->population->lastArrival&&home.residents==0,
            "empty house arrival selects the family conversion and credits its prior capacity once");
    }
    arrivalHouse.alive=0;const auto invalidArrival=originalFigureFirstUpdate(arriving,walkingRefs,&arrivingContext);
    need(invalidArrival.state&&invalidArrival.state->action==6&&invalidArrival.state->alive==1&&
        invalidArrival.state->cell==229,"combined emigrant invalid house returns to action6 without moving");
    auto venues=nearestContext;venues.services.emplace();venues.services->directions.assign(500000,0);venues.cropBase=0;
    venues.passability.emplace();venues.passability->fullMovementMasks=true;venues.passability->cells.assign(51984,0);
    auto musician=emigrant;musician.type=34;musician.x=musician.y=1;musician.cell=229;musician.movementMode=1;
    venues.figures[2]=musician;venues.buildings->clear();OriginalFigureBuildingLink stage;stage.type=71;stage.alive=1;
    stage.entertainmentRoad=1;stage.entertainment=std::array<uint8_t,3>{0,9,0};stage.roadX=1;stage.roadY=1;
    venues.buildings->emplace(10,stage);stage.entertainment->at(1)=8;stage.roadX=3;venues.buildings->emplace(11,stage);
    venues.passability->cells[230]=venues.passability->cells[231]=4;
    need(originalFigureMusicVenue(musician,venues)==11&&musician.destinationX==3&&musician.route>0,
        "combined music venue first nonempty score8 tier wins before closer second tier and publishes B0C route");
    venues.buildings->at(10).entertainment->at(1)=0;venues.passability->cells[230]=0;musician.route=0;
    need(originalFigureMusicVenue(musician,venues)==10,"combined music venue weighted route admits a reachable current cell");
    auto mills=venues;mills.buildings->clear();mills.goods.emplace();mills.goods->godGate=0;
    mills.goods->storageSearch=std::array<uint8_t,36>{};mills.goods->industrySearch=std::array<uint8_t,36>{};
    mills.goods->policies.resize(1);mills.goods->policies[0].limit[4]=400;mills.roadNetworks.assign(51984,3);mills.buildingEmployment[53]=10;
    OriginalFigureBuildingLink mill;mill.type=53;mill.alive=mill.roadAccess=1;mill.roadDistance=1;mill.workers=10;mill.category=3;
    mill.storagePolicy=0;mill.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});mill.roadX=3;mill.roadY=1;
    mills.buildings->emplace(10,mill);mill.roadX=2;mills.buildings->emplace(11,mill);
    auto cart=musician;cart.type=19;cart.subtype=4;cart.amount=100;cart.route=0;mills.figures[cart.slot]=cart;
    mills.passability->cells[230]=mills.passability->cells[231]=4;
    need(originalFigureGoodsSupplier(cart,mills)==11&&cart.delivery==11&&mills.buildings->at(11).incomingFigures==1&&
        mills.buildings->at(11).incomingAmount==100&&mills.buildings->at(10).incomingFigures==0&&mills.goods->storageSearch->at(4)==2,
        "combined Mill search chooses first reachable road cell and reserves exact original cargo before returning");
    mills.goods->storageSearch->at(4)=0;mills.buildings->at(11).category=2;cart.route=0;
    need(originalFigureGoodsSupplier(cart,mills)==10,"combined Mill search rejects a different road network before route selection");
    mills.goods->storageSearch->at(4)=0;mills.buildings->at(10).incomingFigures=1;mills.buildings->at(10).incomingAmount= -400;
    need(originalFigureGoodsSupplier(cart,mills)==0,"combined Mill signed incoming amount and limit gate rejects zero remaining reservation");
    auto stores=mills;stores.buildings->clear();stores.buildingEmployment[54]=10;stores.goods->storageSearch->fill(0);
    auto warehouseTarget=mill;warehouseTarget.type=54;warehouseTarget.roadX=3;stores.buildings->emplace(10,warehouseTarget);
    warehouseTarget.roadX=2;warehouseTarget.storagePolicy=1;stores.buildings->emplace(11,warehouseTarget);
    stores.goods->policies.resize(2);stores.goods->policies[0].accept[4]=2;stores.goods->policies[1].limit[4]=400;
    cart.route=0;cart.delivery=0;
    need(originalFigureGoodsSupplier(cart,stores)==10&&cart.delivery==10&&cart.destinationX==3&&
        stores.buildings->at(10).incomingFigures==0&&stores.buildings->at(10).incomingAmount==0,
        "combined ordinary Warehouse mode2 wins before closer mode0 without Mill incoming reservations");
    stores.buildings->at(10).category=2;stores.goods->storageSearch->fill(0);cart.route=0;
    need(originalFigureGoodsSupplier(cart,stores)==11&&cart.delivery==11&&cart.destinationX==2,
        "combined ordinary Warehouse mode0 fallback follows complete mode2 network rejection");
    {auto stone=stores;stone.buildings->erase(11);stone.goods->storageSearch->fill(0);stone.goods->industrySearch->fill(0);
        stone.buildings->at(10).category=3;
        stone.goods->policies[0].accept[20]=0;stone.goods->policies[0].limit[20]=400;
        OriginalFigureBuildingLink quarry;quarry.type=36;quarry.alive=quarry.destinationEnabled=1;
        stone.buildings->emplace(8,quarry);auto cargo=cart;cargo.subtype=20;cargo.amount=100;cargo.route=0;cargo.delivery=0;
        need(originalFigureGoodsSupplier(cargo,stone)==10&&cargo.delivery==10&&cargo.destinationX==3,
             "stone carrier skips inputless stoneworks and selects an accepting reachable warehouse");
        const auto accepted=originalFigureWarehouseDeliver(stone.buildings->at(10),20,100,*stone.goods);
        need(accepted&&*accepted==100&&stone.buildings->at(10).storage->at(0).amount==100&&stone.goods->warehouse[20]==100,
             "warehouse records delivered stone in its bay and resource total");}
    OriginalBuildingUpdateContext annual(OriginalBuildingUpdateScope::AdmittedTicks,true);annual.month=1;annual.elapsedYears= -2050;annual.scenarioStartYears= -2050;
    OriginalBuildingScenarioMessages messages;const OriginalBuildingAnnualOffer demand{100,29};
    need(originalBuildingAnnualMessage(annual,messages,demand,5,std::nullopt)==OriginalBuildingUpdateBlocker::MonthlyCity&&messages.count==0,
        "combined annual positive demand refuses absent response preference before allocating");
    need(originalBuildingAnnualMessage(annual,messages,demand,5,2)==OriginalBuildingUpdateBlocker::None&&messages.count==1&&
        messages.records[0][2]==29&&detail::i16(messages.records[0].data()+12)==100&&detail::i16(messages.records[0].data()+28)==5&&
        messages.records[0][50]==1&&detail::i16(messages.records[0].data()+48)==14&&annual.notificationEffects==std::vector<unsigned>{225},
        "combined annual demand retains constructor fields and publishes pending notice225");
    auto proof=countdown;proof.buildings.clear();proof.figures=projected;proof.buildingContext->roadEndpoints=std::array<int16_t,4>{0,0,2,0};
    proof.figures.terrain[projectedBase+1]=0;proof.rebuiltMovementTerrain=proof.figures.terrain;const auto clearExit=originalCombinedEmptyCityRoadExit(proof);
    need(clearExit==true,"combined city road flood admits plain terrain between road endpoints using B7C");
    proof.figures.terrain[projectedBase+1]=0x80000;
    proof.figures.terrain[projectedBase+228]=0x80000;proof.figures.terrain[projectedBase-228]=0x80000;proof.figures.terrain[projectedBase-1]=0x80000;
    proof.rebuiltMovementTerrain=proof.figures.terrain;
    need(originalCombinedEmptyCityRoadExit(proof)==false,"combined city road flood preserves blocked terrain and cannot invent an exit");
    auto lifecycle=countdown;lifecycle.phase=40;lifecycle.buildingContext->buildingModels=std::map<uint16_t,std::array<int32_t,13>>{{72,{}}};
    lifecycle.buildingContext->buildingModels->at(72)[10]=10;
    auto& evolvingWell=lifecycle.buildings.at(8).state;evolvingWell.building.type=72;evolvingWell.building.wellImageInputs.emplace();
    evolvingWell.inputs.modelDesirability=10;evolvingWell.inputs.modelUpgrade=0;evolvingWell.inputs.model=0;
    lifecycle.figures.buildings->at(8).type=72;lifecycle.figures.buildings->at(8).traderFaction=0;
    need(originalCombinedBeforeFigures(lifecycle,order).empty()&&lifecycle.buildingContext->lifecycleCalls==1&&
        lifecycle.buildings.at(8).state.inputs.model==1&&lifecycle.figures.buildings->at(8).traderFaction==1&&
        lifecycle.buildings.at(8).state.building.wellImageInputs->word16==1,
        "combined lifecycle uses shared model threshold and publishes selector and figure model together");
    auto risk=countdown;risk.phase=44;risk.figures.buildingEditMode=false;risk.buildingContext->evolutionDisabled=false;
    risk.buildingContext->buildingModels=std::map<uint16_t,std::array<int32_t,13>>{{231,{}}};
    risk.buildingContext->terrainRandom=std::vector<uint8_t>(51984);risk.buildingContext->engineRegion=0;
    risk.buildings.at(8).state.building.imageInputs.emplace();risk.buildings.at(8).state.building.imageInputs->gridIndex=10000;
    risk.figures.buildings->at(8).fireRisk=23;
    need(originalCombinedBeforeFigures(risk,order).empty()&&risk.buildingContext->riskCalls==1&&
        risk.buildings.at(8).state.inputs.fireRisk==23&&risk.figures.buildings->at(8).fireRisk==23,
        "combined risk phase runs once and retains figure-written risk through both bridges");
    auto fire=countdown;fire.phase=43;fire.figures.services->fireCount=9;
    need(originalCombinedBeforeFigures(fire,order).empty()&&fire.buildingContext->fireCalls==1&&fire.figures.services->fireCount==0,
        "combined fire pass publishes C82F28 reset before same-update Inspector consumer");
    auto tail=countdown;tail.phase=50;auto& tc=*tail.buildingContext;tc.cycleTail.emplace();tc.cycleTail->alternateMode=false;
    tc.labor.emplace();tc.populationTotal=0;tc.populationPeak=0;tc.buildingTotals.emplace();tc.goodsRecords.emplace();
    tc.monthPart=0;tc.cycle=4;tail.figures.goods.emplace();tail.buildings.at(8).state.inputs.modelUpgrade=0;
    need(originalCombinedBeforeFigures(tail,order).empty()&&tail.phase==0&&tail.figures.goods->savedPhase==0&&
        tc.cycle==5&&tc.monthPart==1&&tc.cycleTail->calls==1,
        "combined phase50 completes monthly service before wrapping scheduler phase and Goods cache");
    auto speculative=tail;speculative.phase=50;speculative.buildingContext->monthPart=7;
    census.clear();originalRefusalCensus=&census;
    const auto speculativeResult=originalCombinedBeforeFigures(speculative,order);originalRefusalCensus=nullptr;
    need(speculativeResult.empty()&&speculative.phase==0&&speculative.buildingContext->monthPart==8&&
         speculative.buildingContext->cycle==6&&census.size()==1&&census[0].phase==50,
         "diagnostic monthly no-op advances only the calendar and records its refusal");
    auto year=tail;year.phase=50;year.buildingContext->month=11;year.buildingContext->monthPart=15;
    census.clear();originalRefusalCensus=&census;
    const auto yearResult=originalCombinedBeforeFigures(year,order);originalRefusalCensus=nullptr;
    need(yearResult=="monthly_city_4ac650"&&census.empty(),"unimplemented year rollover remains a hard census refusal");
    auto tombstone=countdown;tombstone.phase=49;tombstone.figures.buildings->at(8).alive=4;
    need(originalCombinedBeforeFigures(tombstone,order)=="combined_building_removal_4b7660_not_closed"&&tombstone.phase==49,
        "combined building tombstone refuses before stale footprint and reciprocal links can publish");
    SG3Archive destruction=walking;destruction.sprites[0].animationSpriteCount=9;destruction.sprites[0].animationDirections=1;
    const std::map<uint32_t,const SG3Archive*> effects{{17,&destruction}};
    auto effectContext=countdown.figures;effectContext.cropBase=10000;effectContext.visualEffectCount=2;effectContext.animationFlags=std::array<bool,51>{};
    OriginalFigure debris;debris.slot=2;debris.type=1;debris.alive=1;debris.effectKind=0;debris.effectFlags=2;debris.freeMovement=1;
    debris.x=debris.y=2;debris.cell=10458;debris.subX=debris.subY=40;debris.destinationX=3;debris.destinationY=2;
    debris.speed=2;debris.effectAnimation=4;originalFigureFreeTarget(debris);effectContext.figures[2]=debris;
    {
        auto saved=debris;saved.effectAnimation.reset();saved.speed=4;saved.frame=18;
        saved.image=(17u<<14)+4;
        need(!originalSavedDebrisAnimation(saved,effects),"ambiguous debris image is not guessed");
        for(unsigned i=0;i<10;++i)destruction.imageIndex[i]=1+10*i;
        saved.image=(17u<<14)+94;
        need(originalSavedDebrisAnimation(saved,effects)==0,"debris animation zero uses group ten");
        saved.image=(17u<<14)+34;
        need(originalSavedDebrisAnimation(saved,effects)==4,"debris selects group by image and speed");
        saved.speed=0;
        need(!originalSavedDebrisAnimation(saved,effects),"zero-speed debris cannot be recovered");
        destruction.imageIndex=walking.imageIndex;
    }
    effectContext.cellHeads.assign(51984,0);effectContext.cellHeads[10687]=2;
    const auto movedDebris=originalFigureFirstUpdate(debris,effects,&effectContext);
    need(movedDebris.state&&movedDebris.state->subX==42&&movedDebris.state->subY==40&&movedDebris.state->frame==1&&
        movedDebris.state->raise==30&&movedDebris.state->effectDraw==0&&movedDebris.state->image==(17u<<14)&&originalFigureDrawCell(*movedDebris.state)==10687,
        "combined debris moves by speed without changing effectDraw and selects independent16C animation");
    auto stationaryDebris=debris;stationaryDebris.freeRemainingX=stationaryDebris.freeRemainingY=0;effectContext.figures[2]=stationaryDebris;
    const auto stationaryResult=originalFigureFirstUpdate(stationaryDebris,effects,&effectContext);
    need(stationaryResult.state&&stationaryResult.state->alive==1,"debris ignores free-movement arrival until animation expires");
    {auto culled=effectContext;culled.effectViewportRequired=true;culled.effectViewportCenter=std::array<int32_t,2>{10,0};
        culled.goods.emplace();culled.goods->savedPhase=15;auto f=stationaryDebris;f.allocationSerial=63;culled.figures[2]=f;
        const auto offscreen=originalFigureFirstUpdate(f,effects,&culled);
        need(offscreen.state&&offscreen.state->alive==2,"matching phase retires debris outside the effect viewport");
        need(culled.figures.at(2).alive==1&&*culled.visualEffectCount==2,"viewport retirement remains transactional");
        culled.effectViewportCenter=std::array<int32_t,2>{5,0};
        const auto edge=originalFigureFirstUpdate(f,effects,&culled);
        need(edge.state&&edge.state->alive==1,"effect viewport includes its 200 pixel boundary");
        culled.effectViewportCenter=std::array<int32_t,2>{10,0};
        culled.goods->savedPhase=14;const auto deferred=originalFigureFirstUpdate(f,effects,&culled);
        need(deferred.state&&deferred.state->alive==1,"other phases retain the same offscreen debris");
        culled.goods->savedPhase=15;culled.effectViewportCenter.reset();
        need(!originalFigureFirstUpdate(f,effects,&culled).state,"strict effect viewport remains unbound");}
    debris.frame=17;effectContext.figures[2]=debris;const auto expiredDebris=originalFigureFirstUpdate(debris,effects,&effectContext);
    need(expiredDebris.state&&expiredDebris.state->alive==2,"combined debris expires at nine times explicit speed");
    auto removedDebris=*expiredDebris.state;effectContext.figures[2]=removedDebris;
    need(originalFigureRemoveArrivedWorker(removedDebris,effectContext)&&effectContext.visualEffectCount==1&&effectContext.cellHeads[10687]==0,
        "combined debris removal decrements process count and releases shifted cell chain");
    auto unknownEffect=debris;unknownEffect.effectAnimation.reset();
    need(!originalFigureFirstUpdate(unknownEffect,effects,&effectContext).state,"combined debris requires runtime16C metadata");
    OriginalFigure flame=debris;flame.type=2;flame.subtype=161;flame.delivery=8;flame.effectAnimation=3;flame.effectFrame=7;
    {auto loaded=effectContext;auto savedFlame=flame;savedFlame.effectAnimation.reset();loaded.figures[2]=savedFlame;
        loaded.randomByte.assign(51984,0);loaded.randomByte[flame.cell]=13;
        originalCombinedBindSavedFlames(loaded,false);need(!loaded.figures.at(2).effectAnimation,"strict load retains unknown flame animation");
        originalCombinedBindSavedFlames(loaded,true);need(loaded.figures.at(2).effectAnimation==3,"normal load supplies the labelled creation-cell hypothesis");}
    const auto flamePostLoad=originalFigurePostLoadImages(flame.slot,originalFigureImageInputs(flame),effects);
    need(flamePostLoad.images&&flamePostLoad.images->first==0&&flamePostLoad.images->second==0&&flamePostLoad.callbackVA==0x4d6cf0,
        "saved flame uses the type2 post-load image-clearing callback");
    flame.frame=33;flame.effectFlags=0;flame.cell=10458;effectContext.figures[2]=flame;effectContext.buildings->at(8).type=161;
    effectContext.buildingBurning[8]=4;effectContext.animationFlags->at(0)=true;
    const auto selectedFlame=originalFigureFirstUpdate(flame,effects,&effectContext);
    need(selectedFlame.state&&selectedFlame.state->effectFrame==8&&selectedFlame.state->progress==8&&
        selectedFlame.state->frame==33&&selectedFlame.state->image==(17u<<14)+8,
        "combined flame advances both aliases of byte41 independently from ambient counter5");
    effectContext.buildingBurning[8]=0;need(originalFigureFirstUpdate(flame,effects,&effectContext).state->alive==2,
        "combined flame removes when reciprocal building stops burning");
    auto warehouseContext=bc;warehouseContext.buildingInputs.emplace();warehouseContext.buildingLinks.emplace();warehouseContext.goods.emplace();
    warehouseContext.employmentModel=OriginalBuildingEmployment{{54,10}};
    OriginalBuildingUpdateState warehouse;warehouse.building.slot=4;warehouse.building.type=54;warehouse.inputs.hookIndustry.emplace();warehouse.inputs.workers=10;
    auto& wb=warehouseContext.buildingLinks->operator[](4);wb.type=54;wb.category=2;wb.storage=std::vector<OriginalStorageCompartment>{{18,100,400}};wb.storagePolicy=0;
    warehouseContext.goods->policies.resize(1);warehouseContext.goods->policies[0].accept.fill(9);
    auto& kiln=warehouseContext.buildingInputs->operator[](5);kiln.alive=1;kiln.workers=10;kiln.enabled=1;kiln.stock=200;
    auto& kl=warehouseContext.buildingLinks->operator[](5);kl.type=43;kl.category=2;kl.incomingFigures=2;
    {auto monthly=warehouseContext;monthly.figures=std::vector<OriginalFigure>(4);
        auto& target=monthly.buildingLinks->at(5);target.alive=1;target.incomingAmount=99;
        monthly.figures->at(1).alive=1;monthly.figures->at(1).amount=100;monthly.figures->at(1).delivery=5;
        monthly.figures->at(2).alive=0;monthly.figures->at(2).amount=100;monthly.figures->at(2).delivery=5;
        monthly.figures->at(3).alive=1;monthly.figures->at(3).delivery=5;
        originalCombinedRebuildKilnReservations(monthly);
        need(target.incomingFigures==1&&target.incomingAmount==0,
             "monthly kiln reservations rebuild from live figures with cargo");
        target.alive=3;target.incomingFigures=7;originalCombinedRebuildKilnReservations(monthly);
        need(target.incomingFigures==1,"monthly kiln reservations include active state 3");}
    need(originalCombinedWarehouseHook(warehouse,warehouseContext)==OriginalBuildingUpdateBlocker::None,
        "combined warehouse supplier excludes fully reserved kiln before network comparison");
    kl.incomingFigures=1;need(originalCombinedWarehouseHook(warehouse,warehouseContext)==OriginalBuildingUpdateBlocker::MissingContext,
        "combined warehouse positive supplier requires explicit allocator and road context");
    kl.category=3;need(originalCombinedWarehouseHook(warehouse,warehouseContext)==OriginalBuildingUpdateBlocker::None&&warehouseContext.storageSupplierMismatch[4]==1,
        "combined warehouse supplier publishes mismatched network flag");
    auto stocked=warehouseContext;stocked.buildingLinks->at(5).category=2;stocked.figures=std::vector<OriginalFigure>(2000);
    for(size_t slot=0;slot<2000;++slot)stocked.figures->at(slot).slot=slot;
    stocked.figureServices.emplace();stocked.figureServices->allocationSerial=7;stocked.cropBase=10000;
    stocked.figureCellHeads=std::vector<uint16_t>(51984);stocked.figureStationary.emplace();stocked.scenarioFigurePlacementCheck=false;
    stocked.industryCarts=true;stocked.figureSpeechCounters.emplace();stocked.figureSpeechCounts.emplace();stocked.figureSpeechCounts->at(254)=3;
    stocked.freeFigureSlots={7};stocked.goods->warehouse[18]=100;auto withdrawing=warehouse;
    {auto raw=std::make_unique<OriginalBuildingUpdateContext>(stocked);auto weaverWarehouse=warehouse;
        raw->buildingLinks->at(5).type=47;raw->buildingLinks->at(4).storage->front().resource=12;
        raw->goods->warehouse[12]=100;raw->goods->warehouse[18]=0;
        raw->poolRoadSelected=std::map<size_t,bool>{{4,true}};
        raw->buildings.emplace();OriginalBuildingFootprint weaverFootprint;weaverFootprint.slot=5;weaverFootprint.type=47;
        raw->buildings->emplace(5,weaverFootprint);
        raw->buildingInputs->at(5).stock=400;
        need(originalBuildingStorageHook(weaverWarehouse,*raw)==OriginalBuildingUpdateBlocker::None,
             "a full weaver does not request raw silk");
        raw->buildingInputs->at(5).stock=200;
        need(originalBuildingStorageHook(weaverWarehouse,*raw)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "raw silk demand enters the combined warehouse supplier path");
        need(originalCombinedWarehouseHook(weaverWarehouse,*raw)==OriginalBuildingUpdateBlocker::None&&
             raw->figures->at(7).type==22&&raw->figures->at(7).subtype==12&&raw->figures->at(7).action==6&&raw->figures->at(7).amount==100&&
             raw->goods->warehouse[12]==0,"warehouse dispatches raw silk with action6 to the weaver without creating stock");}
    {auto raw=std::make_unique<OriginalBuildingUpdateContext>(stocked);auto source=warehouse;
        auto& studio=raw->buildingLinks->at(5);studio.type=46;studio.incomingFigures=0;
        auto& bay=raw->buildingLinks->at(4).storage->front();bay.resource=17;bay.amount=400;
        raw->goods->warehouse[17]=400;raw->goods->warehouse[18]=0;
        raw->buildings=std::map<size_t,OriginalBuildingFootprint>{{4,{}},{5,{}}};raw->buildings->at(5).type=46;
        raw->poolRoadSelected=std::map<size_t,bool>{{4,true}};
        auto& demand=raw->buildingInputs->at(5);demand.stock=0;
        const auto admit=[&]{return originalBuildingStorageHook(source,*raw,false,true);};
        const auto none=OriginalBuildingUpdateBlocker::None;
        need(originalBuildingStorageHook(source,*raw)==none,"strict hook does not opt into playable jade supply");
        demand.workers=0;need(admit()==none,"unstaffed studio does not request jade");demand.workers=9;
        demand.stock=400;need(admit()==none,"full studio does not request jade");demand.stock=0;
        raw->goods->unavailable[17]=1;need(admit()==none,"reserved raw jade stays in warehouse");raw->goods->unavailable[17]=0;
        bay.resource=26;need(admit()==none,"finished jade is not raw material");bay.resource=17;
        studio.category=3;
        need(admit()==OriginalBuildingUpdateBlocker::BuildingVirtual20&&originalCombinedWarehouseHook(source,*raw)==none&&
             raw->storageSupplierMismatch.at(4)==1&&bay.amount==400&&raw->goods->warehouse[17]==400,
             "disconnected studio does not debit jade");
        studio.category=2;
        need(admit()==OriginalBuildingUpdateBlocker::BuildingVirtual20&&originalCombinedWarehouseHook(source,*raw)==none&&
             raw->figures->at(7).type==22&&raw->figures->at(7).owner==4&&raw->figures->at(7).subtype==17&&
             raw->figures->at(7).action==6&&raw->figures->at(7).amount==400&&
             raw->goods->warehouse[17]==0&&demand.stock==0&&raw->dispatchedProduction[26]==0,
             "warehouse loads raw jade into a real supplier, not directly into studio or annual production");}
    {auto raw=std::make_unique<OriginalBuildingUpdateContext>(stocked);auto makerWarehouse=warehouse;
        raw->buildingLinks->at(5).type=44;raw->buildingLinks->at(4).storage->front().resource=14;
        raw->goods->warehouse[14]=100;raw->goods->warehouse[18]=0;
        raw->buildings=std::map<size_t,OriginalBuildingFootprint>{{4,{}},{5,{}}};raw->buildings->at(5).type=44;
        raw->poolRoadSelected=std::map<size_t,bool>{{4,true}};
        need(originalBuildingStorageHook(makerWarehouse,*raw)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "warehouse hook forwards staffed lacquerware maker demand to the combined dispatcher");
        need(originalCombinedWarehouseHook(makerWarehouse,*raw)==OriginalBuildingUpdateBlocker::None&&
             raw->figures->at(7).type==22&&raw->figures->at(7).subtype==14&&raw->figures->at(7).action==11&&raw->figures->at(7).amount==100&&
             raw->goods->warehouse[14]==0,"warehouse dispatches raw lacquer without creating stock");}
    for(uint16_t type:{uint16_t(125),uint16_t(219)}){auto academy=std::make_unique<OriginalBuildingUpdateContext>(stocked);auto source=warehouse;
        academy->buildingLinks->at(5).type=type;academy->buildingInputs->at(5).model=10;
        // Match the combined pass, which mirrors a non-house model into the building link.
        academy->buildingLinks->at(5).traderFaction=academy->buildingInputs->at(5).model;
        academy->buildingLinks->at(4).storage->front().resource=10;
        academy->goods->warehouse[10]=100;academy->goods->warehouse[18]=0;
        academy->buildings=std::map<size_t,OriginalBuildingFootprint>{{4,{}},{5,{}}};
        academy->buildings->at(5).type=type;academy->poolRoadSelected=std::map<size_t,bool>{{4,true}};
        need(originalBuildingStorageHook(source,*academy)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
             "warehouse storage hook forwards a staffed academy wood demand to the combined dispatcher");
        need(originalCombinedWarehouseHook(source,*academy)==OriginalBuildingUpdateBlocker::None&&
             academy->figures->at(7).type==22&&academy->figures->at(7).subtype==10&&academy->figures->at(7).action==10&&
             academy->figures->at(7).amount==100&&academy->goods->warehouse[10]==0,
             "warehouse dispatches actual timber to an academy accepting wood");}
    for(uint16_t type:{uint16_t(125),uint16_t(219)}){auto paper=std::make_unique<OriginalBuildingUpdateContext>(stocked);auto source=warehouse;
        paper->buildingLinks->at(5).type=type;paper->buildingInputs->at(5).model=27;
        paper->buildingLinks->at(5).traderFaction=paper->buildingInputs->at(5).model;
        paper->buildingLinks->at(4).storage->front().resource=27;
        paper->goods->warehouse[27]=100;paper->goods->warehouse[18]=0;
        need(originalCombinedWarehouseHook(source,*paper)==OriginalBuildingUpdateBlocker::None&&
             paper->figures->at(7).subtype==27&&paper->figures->at(7).action==11&&paper->goods->warehouse[27]==0,
             "warehouse sends actual paper in the original two-companion cart mode");}
    auto noSlots=stocked;noSlots.freeFigureSlots.clear();auto noSlotsWarehouse=warehouse;
    need(originalCombinedWarehouseHook(noSlotsWarehouse,noSlots)==OriginalBuildingUpdateBlocker::None&&
        noSlots.buildingLinks->at(4).storage->front().amount==100&&noSlots.goods->warehouse[18]==100&&
        noSlots.allocatedFigures.empty()&&detail::i16(noSlotsWarehouse.inputs.hookIndustry->data()+0x6a-4)==0,
        "exhausted warehouse exporter allocator leaves stock and in-transit ownership untouched");
    auto noAllocator=stocked;noAllocator.figureSpeechCounts.reset();auto noAllocatorWarehouse=warehouse;
    need(originalCombinedWarehouseHook(noAllocatorWarehouse,noAllocator)==OriginalBuildingUpdateBlocker::MissingContext&&
        noAllocator.buildingLinks->at(4).storage->front().amount==100&&noAllocator.goods->warehouse[18]==100&&
        noAllocator.allocatedFigures.empty(),
        "allocator context failure before exporter creation cannot debit warehouse stock");
    need(originalCombinedWarehouseHook(withdrawing,stocked)==OriginalBuildingUpdateBlocker::None&&stocked.figures->at(7).type==22&&
        stocked.figures->at(7).action==10&&stocked.figures->at(7).amount==100&&stocked.figures->at(7).owner==4&&
        detail::i16(withdrawing.inputs.hookIndustry->data()+0x6a-4)==7&&stocked.buildingLinks->at(4).storage->front().amount==0&&
        stocked.goods->warehouse[18]==0&&stocked.allocatedFigures==std::vector<size_t>{7},
        "combined warehouse positive supplier allocates22 withdraws exact stock and publishes embedded6A");
    auto inspectorContext=wellContext;inspectorContext.models[39]={};inspectorContext.models[39][15]=4;inspectorContext.modelSpeeds[39]=6;
    auto inspector=well;inspector.type=39;inspector.counter=30;inspectorContext.figures[2]=inspector;
    inspectorContext.buildings->at(8).type=124;inspectorContext.buildings->at(8).primaryFigure=2;
    const auto waitingInspector=originalFigureFirstUpdate(inspector,walkingRefs,&inspectorContext);
    need(waitingInspector.state&&waitingInspector.state->counter==29&&waitingInspector.state->action==6&&waitingInspector.state->hidden==1,
        "combined inspector constructor countdown hides before movement and decrements once");
    auto explicitInput=combinedTestProcess();explicitInput.wallClock.reset();
    need(!explicitInput.wallClock,"combined farmer time has no implicit caller default");
    explicitInput.wallClock=0;need(explicitInput.wallClock.has_value(),"combined farmer zero time remains explicitly present");
    auto carts=countdown.figures;carts.cropBase=10000;carts.services->allocationSerial=7;carts.speechCounters.emplace();carts.speechCounts.emplace();carts.speechCounts->at(254)=3;
    carts.freeSlots={7,6};carts.buildings->at(8).type=54;carts.buildings->at(8).alive=1;carts.buildings->at(8).secondaryFigures[0]=2;
    auto supplier=well;supplier.type=22;supplier.owner=8;supplier.subtype=18;supplier.amount=300;supplier.action=10;supplier.cell=10000;
    supplier.x=supplier.y=0;supplier.direction=4;supplier.counter=0;carts.figures[2]=supplier;carts.cellHeads.assign(51984,0);carts.cellHeads[10000]=2;
    const auto cartChain=originalFigureFirstUpdate(supplier,walkingRefs,&carts);
    need(cartChain.state&&cartChain.state->action==6&&cartChain.state->counter==30&&cartChain.linkedWrites.at(7).type==20&&
        cartChain.linkedWrites.at(7).action==6&&cartChain.linkedWrites.at(7).leaderLink==2&&cartChain.linkedWrites.at(6).action==8&&
        cartChain.linkedWrites.at(6).leaderLink==7&&cartChain.allocationCount==2&&cartChain.freeSlots->empty()&&
        cartChain.state->next==7&&cartChain.linkedWrites.at(7).next==6&&cartChain.speechCounters==carts.speechCounters,
        "combined warehouse bulk supplier creates two FIFO followers before wait30");
    auto normal=carts;normal.buildings->at(8).type=43;normal.buildings->at(8).primaryFigure=2;
    normal.services->directions.assign(500000,0);
    normal.goods.emplace();normal.goods->godGate=0;normal.goods->storageSearch=std::array<uint8_t,36>{};normal.goods->industrySearch=std::array<uint8_t,36>{};
    auto producer=supplier;producer.type=19;producer.action=21;producer.counter=30;producer.subtype=20;producer.resource=0;
    normal.figures[2]=producer;
    const std::map<uint32_t,const SG3Archive*> producerRefs{{38,&walking},{39,&walking}};
    const auto producerChain=originalFigureFirstUpdate(producer,producerRefs,&normal);
    need(producerChain.state&&producerChain.state->action==6&&producerChain.state->counter==30&&producerChain.state->stationary==1&&
        producerChain.allocationCount==2&&producerChain.linkedWrites.at(7).action==7&&producerChain.linkedWrites.at(6).action==9&&
        producerChain.linkedWrites.at(7).direction==0&&producerChain.linkedWrites.at(6).direction==0,
        "non-bulk carrier creates two followers with default direction before restoring action6 and wait30");
    {auto exporting=normal;exporting.buildings->at(8).type=36;exporting.buildings->at(8).primaryFigure=0;
        exporting.buildings->at(8).quarryCartCount=1;exporting.buildings->at(8).outputResource=20;
        exporting.goods->storageSearch->fill(0);exporting.goods->industrySearch->fill(0);
        auto stone=producer;stone.action=17;stone.counter=30;stone.subtype=20;stone.amount=100;stone.leaderLink=0;
        exporting.figures[2]=stone;const auto chain=originalFigureFirstUpdate(stone,producerRefs,&exporting);
        need(chain.state&&chain.state->action==6&&chain.state->counter==30&&chain.state->amount==100&&
             chain.linkedWrites.at(7).action==6&&chain.linkedWrites.at(6).action==8&&chain.allocationCount==2,
             "stoneworks exporter uses its cart count and initializes bulk followers without a primary figure link");}
    {auto quarryCarts=carts;quarryCarts.buildings->at(8).type=36;quarryCarts.buildings->at(8).primaryFigure=0;
        auto worker=supplier;worker.slot=3;worker.type=42;worker.owner=8;worker.alive=1;quarryCarts.figures[3]=worker;
        auto load=producer;load.action=17;load.counter=0;load.leaderLink=3;load.subtype=20;load.amount=800;quarryCarts.figures[2]=load;
        const auto chain=originalFigureFirstUpdate(load,producerRefs,&quarryCarts);
        need(chain.state&&chain.state->action==6&&chain.state->counter==30&&chain.state->leaderLink==3&&
             chain.linkedWrites.at(7).action==6&&chain.linkedWrites.at(6).action==8&&chain.allocationCount==2,
             "quarry bulk carrier initializes two attached carts before its caller selects action18");}
    {auto quarryCarts=carts;quarryCarts.buildings->at(8).type=36;quarryCarts.freeSlots={7,6,5};
        quarryCarts.terrain.assign(51984,0);quarryCarts.quarryRoadDistance.assign(51984,255);
        auto worker=supplier;worker.slot=3;worker.type=42;worker.owner=8;worker.alive=1;worker.x=worker.y=0;worker.cell=10000;worker.next=0;
        quarryCarts.figures[3]=worker;quarryCarts.cellHeads[10000]=3;
        auto completion=quarryCarts;auto finishing=worker;finishing.action=8;finishing.counter=2040;
        completion.figures[3]=finishing;
        const auto completed=originalFigureFirstUpdate(finishing,producerRefs,&completion);
        need(completed.state&&completed.state->action==9&&completed.state->counter==2041&&
             completed.linkedWrites.at(7).action==18&&completed.linkedWrites.at(7).amount==800&&
             completed.quarryExtractions&&completed.quarryExtractions->size()==1,
             "quarry work threshold publishes the returning worker and attached cargo together");
        need(originalFigureQuarryCreateCart(worker,quarryCarts,producerRefs)&&quarryCarts.figures.at(7).action==18&&
             quarryCarts.figures.at(7).amount==800&&quarryCarts.figures.at(7).leaderLink==3&&
             quarryCarts.figures.at(6).leaderLink==7&&quarryCarts.figures.at(5).leaderLink==6&&
             quarryCarts.quarryRoadDistance[10000]==100&&quarryCarts.quarryExtractions&&quarryCarts.quarryExtractions->size()==1,
             "quarry completion initializes the 800-unit carrier and both attached carts");
        quarryCarts.figures[3].action=9;quarryCarts.figures[3].progress=20;
        const auto following=originalFigureFirstUpdate(quarryCarts.figures.at(7),producerRefs,&quarryCarts);
        need(following.state&&following.state->action==18&&following.state->progress==20&&
             following.state->leaderLink==3&&following.state->amount==800,
             "quarry carrier waits behind its returning worker at the shared origin");
        quarryCarts.figures[3].progress=15;quarryCarts.figures[3].direction=2;
        const auto moving=originalFigureFirstUpdate(quarryCarts.figures.at(7),producerRefs,&quarryCarts);
        need(moving.state&&moving.state->progress==1&&moving.state->direction==2&&moving.state->amount==800,
             "quarry carrier follows the worker at fourteen substeps and copies its direction");
        {
            auto slope=quarryCarts;
            auto leader=slope.figures.at(3);leader.x=1;leader.progress=4;
            need(originalFigureRelink(leader,10001,slope),"quarry worker enters the adjacent road slope");
            auto& carrier=slope.figures.at(7);carrier.progress=1;carrier.direction=2;
            slope.terrain[10001]=0x640;slope.elevation.assign(51984,0);slope.elevation[10002]=1;
            const auto onSlope=originalFigureFirstUpdate(carrier,producerRefs,&slope);
            need(onSlope.state&&onSlope.state->cell==10001&&onSlope.state->priorCell==10000&&
                 onSlope.state->progress==10&&onSlope.state->state85==19&&onSlope.state->height==2&&
                 onSlope.state->amount==800,"a loaded quarry cart crosses its leader's sloped road and rises two units");
            slope.elevation.clear();
            need(originalFigureFirstUpdate(carrier,producerRefs,&slope).status==OriginalFigureUpdateStatus::MovementHeight,
                 "cart slope movement requires the elevation of the adjacent tiles");
            slope.terrain[10001]=0x100000c8;slope.buildingOwners.assign(51984,0);slope.buildingOwners[10001]=9;
            auto& part=(*slope.buildings)[9];part.type=83;part.canalConstruction.emplace().phase=1;
            const auto crossing=originalFigureFirstUpdate(carrier,producerRefs,&slope);
            need(crossing.state && crossing.state->progress==10 && crossing.state->state85==101 &&
                 crossing.state->height==23,"quarry carrier uses its own progress on the first canal span");
            auto follower=carrier;follower.type=20;follower.cell=10001;follower.state85=101;
            follower.direction=2;follower.progress=10;
            need(originalCartFollowHeight(follower,slope.terrain[10001],slope) && follower.height==23,
                 "outbound trailer follows the same canal height profile");

        }
        {auto returned=quarryCarts;returned.buildings->at(8).quarryCartCount=1;
            OriginalFigureBuildingLink warehouse;warehouse.type=54;returned.buildings->emplace(10,warehouse);
            auto empty=returned.figures.at(7);empty.action=12;empty.alive=2;empty.amount=0;empty.delivery=10;
            returned.figures[7]=empty;
            auto ironReturned=returned;auto& smelter=ironReturned.buildings->at(8);
            smelter.type=40;smelter.primaryFigure=7;smelter.quarryCartCount.reset();
            auto ironCart=empty;ironCart.subtype=15;ironReturned.figures[7]=ironCart;
            need(originalFigureRemoveArrivedWorker(ironCart,ironReturned)&&!ironCart.alive&&ironReturned.buildings->at(8).primaryFigure==0,
                 "a returned empty iron cart releases the smelter for its next shipment");
            auto lacquerReturned=returned;auto& maker=lacquerReturned.buildings->at(8);
            maker.type=44;maker.primaryFigure=7;maker.quarryCartCount.reset();
            auto lacquerCart=empty;lacquerCart.subtype=22;lacquerReturned.figures[7]=lacquerCart;
            need(originalFigureRemoveArrivedWorker(lacquerCart,lacquerReturned)&&!lacquerCart.alive&&lacquerReturned.buildings->at(8).primaryFigure==0,
                 "an empty lacquerware cart clears its maker link after warehouse delivery");
            auto ruinReturned=returned;auto& ruin=ruinReturned.buildings->at(8);
            ruin.type=161;ruin.alive=1;ruin.primaryFigure=0;ruin.quarryCartCount.reset();
            auto potteryCart=empty;potteryCart.subtype=25;ruinReturned.figures[7]=potteryCart;
            need(originalFigureRemoveArrivedWorker(potteryCart,ruinReturned)&&!potteryCart.alive&&
                 ruinReturned.buildings->at(8).primaryFigure==0&&ruinReturned.buildings->at(10).incomingFigures==0,
                 "empty pottery cart retires after its kiln slot becomes a live ruin");
            auto timberReturned=returned;auto& shed=timberReturned.buildings->at(8);
            shed.type=38;shed.primaryFigure=7;shed.delegatedCount=1;
            auto timberCart=empty;timberCart.subtype=10;timberReturned.figures[7]=timberCart;
            need(originalFigureRemoveArrivedWorker(timberCart,timberReturned)&&!timberCart.alive&&
                 timberReturned.buildings->at(8).primaryFigure==0&&timberReturned.buildings->at(8).delegatedCount==1,
                 "returned timber cart releases its primary link while the logging worker stays dispatched");
            {auto struck=returned;auto& shed=struck.buildings->at(8);shed.type=38;shed.primaryFigure=7;shed.delegatedCount=1;
                auto cart=empty;cart.action=4;cart.subtype=10;cart.amount=100;struck.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,struck)&&!cart.alive&&shed.primaryFigure==0&&*shed.delegatedCount==1,
                     "struck timber cart releases its shed without changing the dispatched worker count");}
            for(uint8_t bonus:{0,1}){
                auto lost=returned;auto& shed=lost.buildings->at(8);shed.type=38;shed.primaryFigure=7;
                auto& office=lost.buildings->at(10);office.type=125;office.traderPriceBonus=bonus;
                office.industryInput=300;office.incomingFigures=1;office.incomingAmount=0;
                auto cart=empty;cart.subtype=10;cart.amount=100;cart.action=4;lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&!shed.primaryFigure&&
                     office.incomingFigures==bonus&&office.incomingAmount==0&&office.industryInput==300,
                     "lost timber cart releases only the tax office's eligible inbound reservation");}
            for(int count:{0,1,2}){
                auto lost=returned;auto& shed=lost.buildings->at(8);shed.type=38;shed.primaryFigure=7;
                auto& academy=lost.buildings->at(10);academy.type=219;academy.incomingFigures=count;
                academy.incomingAmount=40;academy.industryInput=300;
                auto cart=empty;cart.subtype=10;cart.amount=100;cart.action=4;lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&!shed.primaryFigure&&
                     academy.incomingFigures==std::max(0,count-1)&&academy.incomingAmount==40&&academy.industryInput==300,
                     "struck timber cart releases one positive academy reservation without changing stock");}
            for(uint8_t bonus:{0,1}){
                auto lost=returned;auto& warehouse=lost.buildings->at(8);warehouse.type=54;
                // 4C8DD6 clears only embedded+6C (secondary1); the dispatched
                // +6A (secondary0) stays for phase31's stale-link check.
                warehouse.secondaryFigures[0]=7;warehouse.secondaryFigures[1]=0;
                auto& office=lost.buildings->at(10);office.type=125;office.traderPriceBonus=bonus;
                office.industryInput=300;office.incomingFigures=1;office.incomingAmount=0;
                auto cart=empty;cart.type=22;cart.subtype=10;cart.amount=100;cart.action=4;cart.delivery=10;lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&
                     warehouse.secondaryFigures[0]==7&&warehouse.secondaryFigures[1]==0&&
                     office.incomingFigures==bonus&&office.incomingAmount==0&&office.industryInput==300,
                     "struck loaded warehouse cart releases the tax office reservation only when +6F is zero");}
            for(int count:{0,1,2})for(int amount:{300,400}){
                auto lost=returned;auto& warehouse=lost.buildings->at(8);warehouse.type=54;
                warehouse.secondaryFigures={7,0};auto& kiln=lost.buildings->at(10);
                kiln.type=43;kiln.incomingFigures=count;kiln.incomingAmount=50;kiln.industryInput=300;
                auto cart=empty;cart.type=22;cart.subtype=18;cart.amount=int16_t(amount);cart.action=4;cart.delivery=10;lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&warehouse.secondaryFigures[0]==7&&
                     kiln.incomingFigures==std::max(0,count-1)&&kiln.incomingAmount==50&&kiln.industryInput==300,
                     "struck clay supplier releases one positive kiln reservation without changing input stock");}
            {auto lost=returned;auto& pit=lost.buildings->at(8);pit.type=35;pit.primaryFigure=7;
                auto& kiln=lost.buildings->at(10);kiln.type=43;kiln.incomingFigures=1;kiln.industryInput=300;
                auto cart=empty;cart.type=19;cart.action=4;cart.subtype=18;cart.amount=100;cart.delivery=10;
                lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&!pit.primaryFigure&&
                     !kiln.incomingFigures&&kiln.industryInput==300,
                     "robbed clay pit cart releases the kiln reservation before recycling");}
            for(int count:{0,1,2})for(int ownerType:{239,54}){
                auto lost=returned;auto& owner=lost.buildings->at(8);owner.type=ownerType;
                owner.primaryFigure=ownerType==239?7:0;owner.secondaryFigures={7,0};
                auto& weaver=lost.buildings->at(10);weaver.type=47;weaver.incomingFigures=count;
                weaver.incomingAmount=50;weaver.industryInput=300;
                auto cart=empty;cart.type=ownerType==239?19:22;cart.action=4;cart.subtype=12;
                cart.amount=100;cart.delivery=10;lost.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,lost)&&!cart.alive&&
                     (ownerType!=239||!owner.primaryFigure)&&
                     weaver.incomingFigures==std::max(0,count-1)&&weaver.incomingAmount==50&&weaver.industryInput==300,
                     "struck raw silk cart releases only the weaver's positive inbound count");}
            {auto fishReturned=returned;auto& quay=fishReturned.buildings->at(8);auto& mill=fishReturned.buildings->at(10);
                quay.type=31;quay.primaryFigure=0;quay.secondaryFigures[1]=7;mill.type=53;mill.incomingFigures=2;mill.incomingAmount=300;
                auto fish=empty;fish.subtype=2;fishReturned.figures[7]=fish;
                need(originalFigureRemoveArrivedWorker(fish,fishReturned)&&!fish.alive&&quay.secondaryFigures[1]==0&&
                    mill.incomingFigures==2&&mill.incomingAmount==300,"empty fish cart clears its matching quay link without a second granary debit");
                auto absent=returned;absent.buildings->at(8).type=31;absent.buildings->at(8).primaryFigure=0;
                absent.buildings->at(8).secondaryFigures[1]=77;absent.buildings->at(10).type=53;
                fish=empty;fish.subtype=2;absent.figures[7]=fish;
                need(originalFigureRemoveArrivedWorker(fish,absent)&&absent.buildings->at(8).secondaryFigures[1]==77,
                     "empty fish cart with no matching owner link leaves unrelated links unchanged");}
            for(int link=0;link<3;++link){auto lost=returned;auto& quay=lost.buildings->at(8);
                quay.type=31;quay.alive=4;quay.primaryFigure=link==1?7:0;
                quay.secondaryFigures={7,int16_t(link==2?7:0)};
                auto raft=empty;raft.type=49;raft.action=8;raft.amount=0;raft.home=0;lost.figures[7]=raft;
                need(originalFigureRemoveArrivedWorker(raft,lost)&&!raft.alive&&quay.primaryFigure==0&&
                     quay.secondaryFigures[0]==7&&quay.secondaryFigures[1]==0,
                     "destroyed quay raft clears only matching primary or +6C and preserves +6A");}
            {auto struck=returned;auto& dock=struck.buildings->at(8);dock.type=31;dock.primaryFigure=0;dock.secondaryFigures[1]=0;
                auto& granary=struck.buildings->at(10);granary.type=53;granary.incomingFigures=2;granary.incomingAmount=100;
                auto cart=empty;cart.action=4;cart.subtype=2;cart.amount=0;struck.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,struck)&&!cart.alive&&!dock.primaryFigure&&
                    granary.incomingFigures==2&&granary.incomingAmount==100,
                    "struck empty fish cart with no matching dock link retires without debiting granary reservations");}
            {auto struck=returned;auto& dock=struck.buildings->at(8);dock.type=31;dock.primaryFigure=0;dock.secondaryFigures[1]=0;
                auto& granary=struck.buildings->at(10);granary.type=53;granary.incomingFigures=2;granary.incomingAmount=200;
                auto cart=empty;cart.action=4;cart.subtype=2;cart.amount=100;struck.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,struck)&&!cart.alive&&
                    granary.incomingFigures==1&&granary.incomingAmount==100,
                    "struck loaded fish cart releases its granary reservation exactly once");}
            for(int link=0;link<3;++link){
                auto searching=returned;auto& dock=searching.buildings->at(8);dock.type=31;
                dock.primaryFigure=link==1?7:0;dock.secondaryFigures[1]=link==2?7:77;
                auto& granary=searching.buildings->at(10);granary.type=53;
                granary.incomingFigures=2;granary.incomingAmount=200;
                auto cart=empty;cart.action=4;cart.subtype=2;cart.amount=100;cart.delivery=0;
                searching.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,searching)&&!cart.alive&&
                     dock.primaryFigure==0&&dock.secondaryFigures[1]==(link==2?0:77)&&
                     granary.incomingFigures==2&&granary.incomingAmount==200,
                     "a struck fish cart without a destination releases only a matching quay link");
            }
            for(int link=0;link<3;++link){
                auto reused=returned;auto& school=reused.buildings->at(8);
                school.type=211;school.alive=3;school.primaryFigure=link==1?7:11;school.secondaryFigures[1]=link==2?7:77;
                auto cart=empty;cart.action=6;cart.subtype=4;cart.amount=100;cart.delivery=0;cart.age=4278;
                reused.figures[7]=cart;
                need(originalFigureRemoveArrivedWorker(cart,reused)&&!cart.alive&&
                     school.primaryFigure==(link==1?0:11)&&school.secondaryFigures[1]==(link==2?0:77),
                     "replaced hunter retires its searching cart without touching new school links");
            }
            auto academyReturned=returned;
            academyReturned.buildings->at(10).type=219;
            academyReturned.buildings->at(10).incomingFigures=2;
            academyReturned.buildings->at(8).type=38;
            academyReturned.buildings->at(8).primaryFigure=7;
            auto academyCart=empty;academyCart.subtype=10;
            academyReturned.figures[7]=academyCart;
            need(originalFigureRemoveArrivedWorker(academyCart,academyReturned)&&!academyCart.alive&&
                 !academyReturned.buildings->at(8).primaryFigure&&academyReturned.buildings->at(10).incomingFigures==2,
                 "empty direct timber cart releases the shed without debiting the academy reservation twice");
            need(originalFigureRemoveArrivedWorker(empty,returned)&&!empty.alive&&*returned.buildings->at(8).quarryCartCount==0,
                 "empty stone exporter releases the quarry cart count after warehouse delivery");}
        {auto ordered=quarryCarts;ordered.figures.clear();ordered.cellHeads.assign(51984,0);
            ordered.terrain.assign(51984,0xc0);ordered.movementMasks.assign(51984,4);ordered.freeSlots.clear();
            ordered.goods.emplace();ordered.goods->warehouse[20]=700;
            OriginalFigureBuildingLink untouchedWarehouse;untouchedWarehouse.type=54;
            untouchedWarehouse.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
            untouchedWarehouse.storage->at(0)={20,100,400};(*ordered.buildings)[10]=untouchedWarehouse;
            for(size_t slot=0;slot<2000;++slot){OriginalFigure empty;empty.slot=slot;ordered.figures.emplace(slot,empty);}
            auto stone=producer;stone.slot=7;stone.type=19;stone.action=6;stone.alive=1;stone.owner=8;
            stone.subtype=20;stone.amount=100;stone.delivery=0;stone.counter=7;stone.leaderLink=0;
            stone.home=0;stone.route=0;stone.cell=10000;stone.x=stone.y=0;stone.next=8;
            OriginalFigure follower;follower.slot=8;follower.type=20;follower.alive=1;follower.action=6;
            follower.leaderLink=7;follower.cell=10000;follower.x=follower.y=0;
            ordered.figures[7]=stone;ordered.figures[8]=follower;ordered.cellHeads[10000]=7;ordered.highestLiveSlot=8;
            auto& lostOwner=ordered.buildings->at(8);lostOwner.alive=4;lostOwner.type=36;
            lostOwner.primaryFigure=7;lostOwner.secondaryFigures[1]=77;lostOwner.quarryCartCount=2;
            const auto retired=originalFigureOrderedNextPass(ordered,producerRefs);
            need(retired.accepted&&retired.complete&&retired.context&&retired.context->figures.at(7).alive==0&&
                retired.context->figures.at(8).alive==0&&retired.context->cellHeads[10000]==0&&
                retired.context->buildings->at(8).primaryFigure==0&&retired.context->buildings->at(8).secondaryFigures[1]==77&&
                *retired.context->buildings->at(8).quarryCartCount==1&&retired.context->goods->warehouse[20]==700&&
                retired.context->buildings->at(10).storage->at(0).amount==100&&
                retired.context->freeSlots==std::vector<size_t>({7,8}),
                "ordered pass retires the loaded quarry export and its orphan follower after owner destruction");
            auto blocked=ordered;auto unknown=stone;unknown.slot=9;unknown.cell=51984;blocked.figures[9]=unknown;blocked.highestLiveSlot=9;
            const auto rolledBack=originalFigureOrderedNextPass(blocked,producerRefs);
            need(rolledBack.accepted&&!rolledBack.complete&&!rolledBack.context&&blocked.figures.at(7).amount==100&&
                blocked.buildings->at(8).primaryFigure==7&&*blocked.buildings->at(8).quarryCartCount==2&&
                blocked.goods->warehouse[20]==700&&blocked.buildings->at(10).storage->at(0).amount==100&&blocked.freeSlots.empty(),
                "a later ordered refusal rolls back quarry export and follower cleanup together");
            auto unknownDelivery=ordered;auto bad=stone;bad.alive=2;bad.delivery=9;unknownDelivery.figures[7]=bad;
            need(!originalFigureRemoveArrivedWorker(bad,unknownDelivery),"loaded cart with an unbound destination stays guarded");}
        {auto ordered=quarryCarts;ordered.figures.clear();ordered.cellHeads.assign(51984,0);
            ordered.terrain.assign(51984,0xc0);ordered.movementMasks.assign(51984,0x8c);ordered.freeSlots.clear();
            for(size_t slot=0;slot<2000;++slot){OriginalFigure empty;empty.slot=slot;ordered.figures.emplace(slot,empty);}
            auto cart=producer;cart.slot=7;cart.type=19;cart.action=6;cart.alive=1;cart.owner=8;
            cart.subtype=7;cart.amount=100;cart.delivery=0;cart.counter=19;cart.age=19584;
            cart.leaderLink=0;cart.home=0;cart.route=0;cart.cell=10000;cart.x=cart.y=0;cart.next=0;
            ordered.figures[7]=cart;ordered.cellHeads[10000]=7;ordered.highestLiveSlot=7;
            auto& farm=ordered.buildings->at(8);farm.type=193;farm.alive=1;farm.primaryFigure=77;farm.secondaryFigures[1]=7;
            const auto expired=originalFigureOrderedNextPass(ordered,producerRefs);
            need(expired.complete&&expired.context&&!expired.context->figures.at(7).alive&&
                expired.context->buildings->at(8).primaryFigure==77&&!expired.context->buildings->at(8).secondaryFigures[1]&&
                expired.context->cellHeads[10000]==0&&expired.context->freeSlots==std::vector<size_t>{7},
                "expired loaded farm search executes its virtual and releases the owner and pool links");
            ordered.figures[7].counter=30;
            const auto threshold=originalFigureOrderedNextPass(ordered,producerRefs);
            need(!threshold.complete&&!threshold.context,"expired search at the supplier threshold remains guarded");}
        auto recycled=quarryCarts;recycled.figures[3]=OriginalFigure{};recycled.figures[3].slot=3;
        recycled.freeSlots.push_back(3);recycled.cellHeads[10000]=7;recycled.buildings->at(8).alive=4;
        recycled.buildings->at(8).quarryCartCount=1;recycled.buildings->at(8).primaryFigure=7;
        const auto lost=originalFigureFirstUpdate(recycled.figures.at(7),producerRefs,&recycled);
        need(lost.state&&lost.state->alive==2&&lost.state->amount==800,
             "quarry carrier retires after following its recycled worker slot");
        if(lost.state){auto removed=*lost.state;recycled.figures[7]=removed;
            need(originalFigureRemoveArrivedWorker(removed,recycled)&&!removed.alive&&*recycled.buildings->at(8).quarryCartCount==0&&
                 recycled.buildings->at(8).primaryFigure==0,
                 "loaded quarry carrier removal decrements the owner's cart count");
            const auto orphan=originalCartFirstUpdate(recycled.figures.at(6),producerRefs,&recycled,0);
            need(orphan.state&&orphan.state->alive==2,"first attached cart retires after its cargo root is removed");
            if(orphan.state){auto first=*orphan.state;recycled.figures[6]=first;
                need(originalFigureRemoveArrivedWorker(first,recycled),"first orphaned cart is unlinked");
                const auto last=originalCartFirstUpdate(recycled.figures.at(5),producerRefs,&recycled,0);
                need(last.state&&last.state->alive==2,"second attached cart retires after its leader is removed");}}}
    {SG3Archive archive;archive.sprites.resize(1000);
        constexpr uint16_t codes[]={0x620,0x624,0x625,0x627,0x603,0x622,0x626,0x628};
        for(unsigned n=0;n<8;++n)archive.imageIndex[codes[n]&511]=uint16_t(301+n);
        OriginalBuildingUpdateContext::ResourceGrowth g;
        need(originalBindResourceImageBases(g,archive)&&g.imageBases.at(0x624)==((3u<<14)|101u)&&
             g.imageBases.at(0x628)==((3u<<14)|107u),"resource art bases exclude the 200 system records");
        auto old=g;old.imageBases[0x624]=(3u<<14)|301u;old.imageBases[0x625]=123;
        need(originalBindResourceImageBases(old,archive,true)&&old.imageBases.at(0x624)==g.imageBases.at(0x624)&&
             old.imageBases.at(0x625)==123&&old.imageBases.at(0x627)==g.imageBases.at(0x627),
             "restore repairs exactly the legacy untrimmed base and preserves other inputs");
        const auto before=g.imageBases;archive.imageIndex[0x20]=0;
        need(!originalBindResourceImageBases(g,archive)&&g.imageBases==before,"missing required art leaves all bases untouched");}
    {auto world=std::make_unique<OriginalCombinedState>();world->buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& growth=world->buildingContext->resourceGrowth.emplace();
        auto& s=growth.surface;const size_t n=51984,center=72*229+40*228+40;
        s.terrain.assign(n,0);s.image.assign(n,0);s.draw.assign(n,0x12);s.subTile.assign(n,0xab);
        s.feature.assign(n,0);s.randomByte.assign(n,0);s.gF05160.assign(n,0);s.gEAC3F0.assign(n,0);
        s.roadDistance.assign(n,255);s.fertility.assign(n,0);s.gBEBF3A.assign(n,0);s.gBF8A4A.assign(n,0);
        for(int dy=-5;dy<=5;++dy)for(int dx=-5;dx<=5;++dx)s.terrain[size_t(int64_t(center)+228*dy+dx)]=0x20000;
        OriginalFigureUpdateContext after;after.activeSide=84;after.quarryExtractions=std::make_shared<std::vector<std::pair<int16_t,int16_t>>>();
        after.quarryExtractions->emplace_back(40,40);
        need(!originalCombinedQuarryRedraw(*world,after)&&s.roadDistance[center]==255&&world->resourceRedraws==0,
             "unbound quarry art refuses before publishing the scene");
        growth.imageBases={{0x603,1000},{0x622,2000},{0x626,3000},{0x628,4000}};
        need(originalCombinedQuarryRedraw(*world,after)&&growth.surface.roadDistance[center]==100&&
             growth.surface.image[center]==3037&&growth.surface.draw[center]==0x52&&world->resourceRedraws==1,
             "quarry extraction publishes its selected ground cells into the city scene");
        growth.owners.assign(n,0);growth.surface.terrain[center]=1;growth.surface.randomByte[center]=5;
        after.treeExtractions=std::make_shared<std::vector<size_t>>(1,center);
        const auto beforeTree=growth.surface.image[center];
        need(!originalCombinedTreeRedraw(*world,after)&&growth.surface.roadDistance[center]==100&&growth.surface.image[center]==beforeTree,
             "missing tree art rolls back the depletion");
        growth.imageBases[0x627]=5000;
        need(originalCombinedTreeRedraw(*world,after)&&growth.surface.roadDistance[center]==0&&
             growth.surface.image[center]==5005&&world->resourceRedraws==2,"tree extraction publishes growth and immature art");}
    auto noIndustry=carts;noIndustry.services->directions.assign(500000,0);noIndustry.goods=normal.goods;noIndustry.crops.emplace();noIndustry.roadNetworks.assign(51984,1);
    noIndustry.passability.emplace();noIndustry.passability->fullMovementMasks=true;noIndustry.passability->cells.assign(51984,4);
    OriginalFigureBuildingLink storage;storage.type=54;storage.alive=storage.roadAccess=1;storage.roadDistance=1;storage.workers=1;
    storage.storagePolicy=0;storage.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});storage.category=1;
    noIndustry.buildings->emplace(10,storage);noIndustry.goods->policies.resize(1);noIndustry.goods->policies[0].limit[18]=400;
    noIndustry.buildingEmployment[54]=1;
    auto retry=supplier;retry.action=6;retry.counter=2;noIndustry.figures[2]=retry;
    const auto homeward=originalFigureFirstUpdate(retry,walkingRefs,&noIndustry);
    need(homeward.state&&homeward.state->action==9&&homeward.state->delivery==8&&homeward.state->counter==0&&
        homeward.goods->storageSearch->at(18)==0,"combined type22 empty industry query returns home before ordinary storage fallbacks");
    auto delivering=supplier;delivering.action=8;delivering.counter=3;delivering.delivery=9;delivering.homeX=4;delivering.homeY=7;
    auto& target=carts.buildings->operator[](9);target.type=43;target.alive=1;target.industryInput=100;target.incomingFigures=1;
    carts.figures[2]=delivering;const auto supplierWait=originalFigureFirstUpdate(delivering,walkingRefs,&carts);
    need(supplierWait.state&&supplierWait.state->counter==4&&supplierWait.buildings->at(9).industryInput==100,
        "combined supplier action8 waits through counter4 before delivery");
    delivering.counter=4;const auto supplierDelivery=originalFigureFirstUpdate(delivering,walkingRefs,&carts);
    need(supplierDelivery.state&&supplierDelivery.state->action==9&&supplierDelivery.state->amount==0&&supplierDelivery.state->destinationX==4&&
        supplierDelivery.buildings->at(9).industryInput==400&&supplierDelivery.buildings->at(9).incomingFigures==0,
        "combined supplier action8 credits stock debits reservation and returns empty");
    for(uint16_t type:{uint16_t(125),uint16_t(219)}){auto academy=carts;academy.buildings->at(9).type=type;academy.buildings->at(9).traderFaction=10;
        auto timber=delivering;timber.subtype=10;academy.figures[2]=timber;
        const auto delivered=originalFigureFirstUpdate(timber,walkingRefs,&academy);
        need(delivered.state&&delivered.state->amount==0&&delivered.buildings->at(9).industryInput==400&&
             delivered.buildings->at(9).incomingFigures==0,"supplier delivers real timber to academy and clears reservation");}
    auto partialDelivery=carts;partialDelivery.buildings->at(9).industryInput=300;
    delivering.routePhase=1;delivering.watchCoverage=0;partialDelivery.figures[2]=delivering;
    const auto supplierPartial=originalFigureFirstUpdate(delivering,walkingRefs,&partialDelivery);
    need(supplierPartial.state&&supplierPartial.state->action==6&&supplierPartial.state->amount==200&&
        supplierPartial.state->watchCoverage==3&&supplierPartial.state->routePhase==1,
        "partial supplier delivery writes Figure+70 and preserves the movement phase");
    auto harvest=carts;harvest.crops.emplace();harvest.buildings->at(8).type=193;harvest.buildings->at(8).cropSearchComplete=true;
    harvest.buildings->at(8).suppliers=0;harvest.buildings->at(8).harvestFarmers=1;harvest.buildings->at(8).roadX=4;
    auto& field=harvest.buildings->at(9);field.type=196;field.alive=1;field.primaryFigure=2;field.destinationEnabled=1;field.x=3;field.y=2;
    auto farmer=supplier;farmer.type=26;farmer.action=10;farmer.counter=1;farmer.resource=0;harvest.figures[2]=farmer;
    const std::map<uint32_t,const SG3Archive*> harvestRefs{{39,&walking}};
    const auto harvestTarget=originalFigureFirstUpdate(farmer,harvestRefs,&harvest);
    need(harvestTarget.state&&harvestTarget.state->action==11&&harvestTarget.state->delivery==9&&harvestTarget.state->destinationX==3&&
        harvestTarget.state->destinationY==2&&harvestTarget.state->hidden==1,
        "combined farmer harvest wait selects the first enabled reciprocal field without moving");
    {auto silk=harvest;silk.buildings->at(8).type=239;silk.buildings->at(9).type=28;
        const auto targetSilk=originalFigureFirstUpdate(farmer,harvestRefs,&silk);
        need(targetSilk.state&&targetSilk.state->action==11&&targetSilk.state->delivery==9,
            "silkworm farmer selects assigned mulberry");}
    field.cropDelivery=OriginalFigureBuildingLink::CropDelivery{0x8000,9};field.cropDelivery->progress=3750;
    field.cropDelivery->monthly.emplace();field.cropDelivery->harvestYield=13;
    farmer.action=12;farmer.counter=0;farmer.delivery=9;harvest.figures[2]=farmer;
    const auto harvestRetry=originalFigureFirstUpdate(farmer,harvestRefs,&harvest);
    need(harvestRetry.state&&harvestRetry.state->action==10&&harvestRetry.state->counter==-1&&harvestRetry.state->traderSold==13&&
         harvestRetry.buildings->at(9).primaryFigure==0&&harvestRetry.buildings->at(9).cropDelivery->flags==0x4000&&
         *harvestRetry.buildings->at(9).cropDelivery->progress==0&&harvestRetry.buildings->at(9).cropDelivery->monthly->at(0)==13,
        "completed harvest credits the farmer and resets the assigned field");
    field.cropDelivery->harvestYield.reset();need(!originalFigureFirstUpdate(farmer,harvestRefs,&harvest).state,
        "harvest refuses an unbound yield before publishing the callback");
    farmer.action=10;farmer.counter=1;field.primaryFigure=0;harvest.figures[2]=farmer;
    const auto harvestHome=originalFigureFirstUpdate(farmer,harvestRefs,&harvest);
    need(harvestHome.state&&harvestHome.state->action==9&&harvestHome.state->destinationX==4&&harvestHome.buildings->at(8).harvestFarmers==0,
        "combined exhausted harvest scan returns to owner road and debits harvest count");
    farmer.traderSold=57;harvest.figures[2]=farmer;
    const auto loadedHome=originalFigureFirstUpdate(farmer,harvestRefs,&harvest);
    need(loadedHome.state&&loadedHome.state->action==13&&loadedHome.state->traderSold==57&&
         loadedHome.state->destinationX==4&&loadedHome.buildings->at(8).harvestFarmers==0,
        "loaded harvest farmer returns with cargo and debits its hold's worker count");
    farmer.traderSold=-1;harvest.figures[2]=farmer;
    const auto negativeHome=originalFigureFirstUpdate(farmer,harvestRefs,&harvest);
    need(negativeHome.state&&negativeHome.state->action==9,"nonpositive harvest cargo uses empty return");
    auto released=supplier;released.alive=2;released.action=9;released.amount=0;released.home=0;carts.figures[2]=released;
    need(originalFigureRemoveArrivedWorker(released,carts)&&carts.buildings->at(8).secondaryFigures[0]==2,
        "combined supplier removal retains embedded6A until next hook validates the stale reference");
}
void canalMaterialBalanceLoadTest(){
    OriginalBuildingProfile buildings;buildings.status=OriginalBuildingStatus::Complete;
    buildings.parsedRecords=4000;buildings.slotTypes[8]=83;
    OriginalBuildingFootprint record;record.slot=8;record.recordOffset=0;buildings.footprints.push_back(record);
    for(uint16_t version:{uint16_t{9},uint16_t{10}}){
        const size_t tailBytes=version==9?140:141;
        std::vector<uint8_t> data(2+182+tailBytes,0);
        data[0]=1;data[1]=0x80;data[2]=5;data[18]=0x53;
        const size_t tail=2+182;
        data[tail+2]=uint8_t(version);
        data[tail+8]=2;   // construction phase
        data[tail+56]=version==9?137:7; // material balance at embedded +0x38
        data[tail+88]=6;  // crossing height
        const auto links=originalFigureBuildingLinks(data,buildings);
        need(links&&links->at(8).canalConstruction&&
             links->at(8).canalConstruction->phase==2&&
             links->at(8).canalConstruction->materialBalance==(version==9?137:7)&&
             links->at(8).canalConstruction->crossingHeight==6,
             "SAV monument tail+56 restores the phase-two material balance for both tail versions");
    }
}
void stoneMasonLifecycleTest(){
    SG3Archive walking;walking.version=214;walking.numImages=128;walking.sprites.resize(128);
    walking.imageIndex.fill(1);walking.bitmaps.resize(1);walking.bitmaps[0].filename="China_Figure.bmp";
    walking.sprites[0].animationSpriteCount=12;walking.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> refs{{38,&walking}};
    OriginalFigureUpdateContext c;
    c.services.emplace();c.services->directions.resize(500000);
    // 0xB0C (mode1), 0x51C (default) and the mode19 class mask all admit 0xFF.
    c.passability.emplace().cells.assign(51984,0xff);c.passability->fullMovementMasks=true;
    c.routeTerrainClasses=std::vector<uint32_t>(51984,2);
    c.terrain.assign(51984,0);c.elevation.assign(51984,0);c.movementMasks.assign(51984,0);
    c.cellHeads.assign(51984,0);c.cropBase=0; // cells are x+228*y; 4E57A0 needs a bound base.
    c.modelSpeeds[82]=6;
    c.buildings.emplace();
    auto& guild=c.buildings->operator[](5);guild.type=235;guild.alive=1;guild.x=5;guild.y=8;guild.roadX=5;guild.roadY=8;
    guild.primaryFigure=9;guild.canalCampWorkers=1;
    {
        auto home=c;auto& building=home.buildings->at(5);building.roadX=6;building.canalCampWorkers=0;
        OriginalFigure returning;returning.owner=5;returning.alive=1;returning.x=6;returning.y=8;
        need(originalSpecialistHomeArrival(returning,home)==OriginalFigureUpdateStatus::Computed&&
             returning.alive==2&&building.primaryFigure==0&&building.canalCampWorkers==-1,
             "guild road arrival clears the link and decrements an already zero signed busy count");
    }
    auto& part=c.buildings->operator[](6);part.type=83;part.alive=1;part.x=9;part.y=8;
    part.canalPartWorker=0;part.canalConstruction.emplace();
    part.canalConstruction->phase=2;part.canalConstruction->materialBalance=400;
    part.canalConstruction->remainingResetFieldsZero=false; // A supplied part loaded from a SAV.
    c.canalWaitingParts=std::vector<size_t>{6};
    c.canalAssignedJobs=std::map<size_t,size_t>{{6,9}};
    c.canalTravelJobs=std::map<size_t,size_t>{{9,6}};
    c.canalActiveJobs=std::map<size_t,size_t>{};
    c.canalWorkPhase=2;
    c.canalWorkDuration=3;
    c.canalJobRoads=std::map<size_t,std::pair<int16_t,int16_t>>{{9,{11,8}}};
    OriginalFigure worker;worker.slot=9;worker.type=82;worker.alive=1;worker.subtype=0;worker.action=7;
    worker.owner=5;worker.delivery=6;worker.x=5;worker.y=8;worker.homeX=5;worker.homeY=8;
    worker.destinationX=7;worker.destinationY=8;worker.movementMode=1;
    worker.cell=5+228*8;worker.direction=8;worker.previousDirection=0;
    c.figures[9]=worker;c.cellHeads[worker.cell]=9;
    {
        OriginalFigureUpdateContext current=c;
        OriginalFigure running=worker;
        const auto apply=[&](const OriginalFigureFirstUpdate& update){
            current.figures[9]=*update.state;current.buildings=*update.buildings;
            if(update.services)current.services=*update.services;
            current.canalTravelJobs=*update.canalTravelJobs;current.canalActiveJobs=*update.canalActiveJobs;
            current.canalWaitingParts=*update.canalWaitingParts;current.canalAssignedJobs=*update.canalAssignedJobs;
            if(update.cellHeads)current.cellHeads=*update.cellHeads;};
        // Drives the ordinary first-update entry until the predicate holds. The
        // walking fixtures give speed 6 one substep per update, so one cell
        // takes twenty updates.
        const auto runUntil=[&](const auto& done,int limit){
            for(int i=0;i<limit;++i){
                if(done(running))return true;
                const auto update=originalFigureFirstUpdate(running,refs,&current);
                if(!update.state)return false;
                running=*update.state;apply(update);}
            return done(running);};
        need(runUntil([](const OriginalFigure& f){return f.action==8;},200),
            "the mason walks from the guild to its dispatch road and selects the supplied section");
        need(running.delivery==6&&running.destinationX==9&&running.destinationY==8&&
            running.x==7&&running.y==8&&running.cell==7+228*8&&running.movementMode==19&&
            (running.image>>14)==38u&&
            (running.image&0x3fff)==unsigned(running.frame)*8+
                unsigned(running.direction<8?running.direction:running.previousDirection),
            "56DD30 starts action8 toward the part cell, releases the old route and draws 4C5E with the advanced frame");
        need(current.canalTravelJobs->empty()&&current.canalActiveJobs->at(9)==6&&
            current.canalWaitingParts->empty()&&current.canalAssignedJobs->empty(),
            "the dispatch link leaves the manager +60 list, the +50 entry is consumed and +70 holds the active job");
        need(runUntil([](const OriginalFigure& f){return f.action==9;},200)&&
            current.buildings->at(6).canalPartWorker==9,
            "arriving at the supplied section writes the part +18 claim and starts action9");
        {
            const auto direction=unsigned(running.direction<8?running.direction:running.previousDirection);
            need(running.image==((38u<<14)+10*8+direction),
                "action9 draws group 4C5E at frame 10 without touching the walk frame");
        }
        need(runUntil([](const OriginalFigure& f){return f.action==10;},3)&&
            current.buildings->at(6).canalConstruction->workTicks==0&&
            current.buildings->at(6).canalConstruction->phase==2,
            "4D64E0 admits the claimed, supplied section and starts the hidden work action");
        need(runUntil([&](const OriginalFigure&){return current.buildings->at(6).canalConstruction->workTicks==1;},3)&&
            running.action==10&&running.hidden==1&&
            current.buildings->at(6).canalConstruction->phase==2,
            "the first 570670 tick marks the worker hidden and increments the part work counter");
        need(runUntil([&](const OriginalFigure&){return current.buildings->at(6).canalConstruction->workTicks==2;},3)&&
            running.action==10&&current.buildings->at(6).canalConstruction->phase==2,
            "the second tick stays below the installed phase-two duration");
        need(runUntil([&](const OriginalFigure& f){return f.action==11;},3)&&
            running.hidden==0&&running.destinationX==11&&running.destinationY==8&&
            current.buildings->at(6).canalConstruction->phase==3&&
            current.buildings->at(6).canalConstruction->materialBalance==0&&
            current.buildings->at(6).canalConstruction->remainingResetFieldsZero==true&&
            current.buildings->at(6).canalConstruction->workTicks==0&&
            current.buildings->at(6).canalConstruction->animationTick==0&&
            current.buildings->at(6).canalPartWorker==0&&
            current.canalActiveJobs->empty(),
            "the installed duration advances the supplied section from phase 2 to 3, clears the +38 stone balance and the +18 claim");
        need(runUntil([](const OriginalFigure& f){return f.action==12;},200)&&
            running.delivery==5&&running.destinationX==5&&running.destinationY==8&&
            running.movementMode==1,
            "the completed section road sends the mason home to the guild point");
        need(runUntil([](const OriginalFigure& f){return f.alive==2;},300)&&
            running.action==12&&current.buildings->at(5).primaryFigure==0&&
            current.buildings->at(5).canalCampWorkers==0,
            "the guild point retires the mason and clears the primary link and busy count");
        // 4C8BBC sends types 80 through 82 to the same specialist cleanup.
        auto potterPool=current;
        auto potter=running;
        potter.type=81;
        potterPool.figures.at(potter.slot)=potter;
        potterPool.buildings->at(potter.owner).type=236;
        need(originalFigureRemoveArrivedWorker(potter,potterPool)&&
             !potterPool.figures.at(9).alive&&
             std::count(potterPool.freeSlots.begin(),potterPool.freeSlots.end(),9)==1&&
             potterPool.buildings->at(5).canalCampWorkers==0,
             "a returned palace potter releases its slot after its guild has cleared the busy count");
        OriginalFigure removing=running;
        need(originalFigureRemoveArrivedWorker(removing,current)&&current.figures.at(9).alive==0&&
            current.figures.at(9).type==0&&std::count(current.freeSlots.begin(),current.freeSlots.end(),9)==1,
            "the generic type82 cleanup releases the cell list and pool slot");
        {
            // 56D8A0 finds no +60 entry for this slot and falls to 56E390.
            auto idle=c;idle.canalTravelJobs->clear();
            auto w=worker;w.x=7;w.y=8;w.cell=7+228*8;w.destinationX=7;w.destinationY=8;
            idle.figures[9]=w;idle.cellHeads.assign(51984,0);idle.cellHeads[w.cell]=9;
            const auto home=originalFigureFirstUpdate(w,refs,&idle);
            need(home.state&&home.state->action==12&&home.state->delivery==5&&
                home.state->destinationX==5&&home.state->destinationY==8,
                "a mason with no +60 dispatch link goes home instead of taking a queued part");
        }
        {
            // 56DB50 compares every +50 entry; the first list position does
            // not win when the applied scan starts with a farther part.
            auto g=c;g.canalWaitingParts=std::vector<size_t>{7,6};
            g.canalAssignedJobs->clear();g.canalActiveJobs->clear();
            g.canalTravelJobs=std::map<size_t,size_t>{{9,7}};
            auto& far=g.buildings->operator[](7);far.type=83;far.alive=1;far.x=20;far.y=8;
            far.canalConstruction.emplace().phase=2;
            auto w=worker;w.action=7;w.x=7;w.y=8;w.cell=7+228*8;w.destinationX=7;w.destinationY=8;
            g.figures[9]=w;g.cellHeads.assign(51984,0);g.cellHeads[w.cell]=9;
            const auto nearest=originalFigureFirstUpdate(w,refs,&g);
            need(nearest.state&&nearest.state->action==8&&nearest.state->delivery==6&&
                 nearest.state->destinationX==9&&nearest.state->destinationY==8,
                 "the +50 scan keeps the nearest part instead of the first list entry");
            auto pref=g;pref.buildings->at(7).x=8;pref.buildings->at(7).y=8;
            pref.canalAssignedJobs=std::map<size_t,size_t>{{6,9}};
            pref.canalTravelJobs=std::map<size_t,size_t>{{9,6}};
            pref.figures[9]=w;
            const auto preferred=originalFigureFirstUpdate(w,refs,&pref);
            need(preferred.state&&preferred.state->action==8&&preferred.state->delivery==6,
                 "the 56D690 dispatch link keeps its section against a nearer neighbour");
        }
        {
            // 568B40 -> 571C00: 5799B0 returns 400.0 - [+38] and 571C00
            // subtracts [+38] again, so 199 waits and 200 admits.
            const auto gate=[&](std::optional<int32_t> balance,uint8_t action){
                OriginalFigureUpdateContext g=c;
                g.canalWaitingParts->clear();g.canalAssignedJobs->clear();g.canalActiveJobs->clear();
                auto& link=g.buildings->at(6);
                link.canalConstruction->materialBalance=balance;
                link.canalConstruction->workTicks=0;link.canalConstruction->animationTick=0;
                link.canalPartWorker=9;
                auto w=worker;w.action=action;w.delivery=6;w.counter=0;w.hidden=0;
                w.x=9;w.y=8;w.cell=9+228*8;w.destinationX=9;w.destinationY=8;
                w.route=w.routeCursor=w.routeLength=0;w.direction=8;w.previousDirection=0;
                g.figures[9]=w;g.cellHeads.assign(51984,0);g.cellHeads[w.cell]=9;
                return originalFigureFirstUpdate(w,refs,&g);};
            const auto wait=gate(199,9);
            need(wait.state&&wait.state->action==9&&
                 wait.state->image==((38u<<14)+10*8+
                     unsigned(wait.state->direction<8?wait.state->direction:wait.state->previousDirection))&&
                 wait.state->counter==0&&wait.state->hidden==0&&
                 wait.buildings->at(6).canalConstruction->workTicks==0,
                 "action9 waits below the 571C00 half-load threshold and keeps frame 10");
            const auto half=gate(200,9);
            need(half.state&&half.state->action==10,"200 stone admits the phase-two work");
            const auto almost=gate(399,9);
            need(almost.state&&almost.state->action==10,"399 stone still admits the phase-two work");
            const auto full=gate(400,9);
            need(full.state&&full.state->action==10,"the full 400 stone load admits the phase-two work");
            const auto missing=gate(std::nullopt,9);
            need(!missing.state&&missing.status==OriginalFigureUpdateStatus::StoneMasonMaterialField,
                 "a missing part +38 is a missing field, not short supply");
            const auto idle=gate(199,10);
            need(idle.state&&idle.state->action==10&&idle.state->counter==1&&
                 idle.buildings->at(6).canalConstruction->workTicks==0&&
                 idle.buildings->at(6).canalConstruction->animationTick==1,
                 "action10 with too little stone idles on +3E without advancing the work counter");
            const auto absent=gate(std::nullopt,10);
            need(!absent.state&&absent.status==OriginalFigureUpdateStatus::StoneMasonMaterialField,
                 "action10 without a +38 field refuses instead of idling");
        }
    }
    {
        auto action4=c;auto w=worker;w.action=4;w.counter=0;action4.figures[9]=w;
        const auto idle=originalFigureFirstUpdate(w,refs,&action4);
        need(idle.state&&idle.state->counter==1&&idle.state->frame==0&&
            idle.state->image==((38u<<14)+7*8)&&idle.buildings&&idle.buildings->at(5).canalCampWorkers==0,
            "action4 zeroes the guild count and draws group 4C62 frame 7 without advancing it");
    }
    {
        auto struckContext=c;auto laborer=worker;
        laborer.type=10;laborer.subtype=100;laborer.action=4;laborer.counter=0;laborer.direction=0;
        struckContext.buildings->at(5).type=233;struckContext.buildings->at(5).canalCampWorkers=1;
        struckContext.models[10][15]=50;struckContext.canalTravelJobs=std::map<size_t,size_t>{{9,6}};
        struckContext.figures[9]=laborer;
        const auto struck=originalFigureFirstUpdate(laborer,refs,&struckContext);
        need(struck.state&&struck.state->counter==1&&struck.state->image==((38u<<14)+7*8)&&
             struck.buildings->at(5).canalCampWorkers==-1&&struck.canalTravelJobs->empty(),
             "a struck traveling laborer releases the assignment and decrements camp occupancy twice");
        laborer.alive=2;laborer.counter=127;
        const auto marked=originalFigureFirstUpdate(laborer,refs,&struckContext);
        need(marked.state&&marked.state->counter==127&&marked.state->alive==2&&
             marked.buildings->at(5).canalCampWorkers==0&&marked.canalTravelJobs->count(9),
             "a laborer already marked for removal skips the manager release");
        laborer.action=11;laborer.counter=0;struckContext.figures[9]=laborer;
        struckContext.buildings->at(5).primaryFigure=77;
        struckContext.buildings->at(5).secondaryFigures[1]=9;
        struckContext.buildings->at(5).stallSupplier=9;
        const auto walkingMarked=originalFigureFirstUpdate(laborer,refs,&struckContext);
        need(walkingMarked.state&&walkingMarked.state->alive==2&&walkingMarked.state->action==4&&
             walkingMarked.state->counter==1&&walkingMarked.buildings->at(5).canalCampWorkers==0&&
             walkingMarked.canalTravelJobs->count(9),
             "marked returning laborer enters action4, decrements once and retains manager state");
        auto cleanup=struckContext;auto retired=*walkingMarked.state;
        cleanup.buildings=walkingMarked.buildings;cleanup.figures[9]=retired;
        cleanup.services.emplace();cleanup.cellHeads.assign(51984,0);cleanup.cellHeads[retired.cell]=9;
        cleanup.freeSlots.clear();cleanup.highestLiveSlot=9;
        for(size_t slot=1;slot<9;++slot)if(!cleanup.figures.count(slot)){
            OriginalFigure empty;empty.slot=slot;cleanup.figures.emplace(slot,empty);
        }
        need(originalFigureRemoveArrivedWorker(retired,cleanup)&&!retired.alive&&
             cleanup.buildings->at(5).primaryFigure==77&&cleanup.buildings->at(5).secondaryFigures[1]==0&&
             cleanup.buildings->at(5).stallSupplier==9&&cleanup.freeSlots==std::vector<size_t>{9},
             "marked returning laborer clears only the camp embedded link and recycles its slot");
    }
    {
        auto action4=c;auto w=worker;w.type=80;w.action=4;w.counter=-2;w.hidden=1;w.secondaryImage=99;
        action4.buildings->at(5).type=52;action4.buildings->at(5).canalCampWorkers=3;
        action4.modelSpeeds[80]=6;action4.canalTravelJobs=std::map<size_t,size_t>{{9,6}};
        action4.canalActiveJobs=std::map<size_t,size_t>{{9,6}};action4.figures[9]=w;
        const std::map<uint32_t,const SG3Archive*> carpenterRefs{{38,&walking},{39,&walking}};
        const auto struck=originalFigureFirstUpdate(w,carpenterRefs,&action4);
        need(struck.state&&struck.state->counter==1&&!struck.state->hidden&&!struck.state->secondaryImage&&
             struck.state->image==((39u<<14)+7*8)&&struck.buildings->at(5).canalCampWorkers==0&&
             struck.canalTravelJobs&&struck.canalTravelJobs->empty()&&struck.canalActiveJobs&&struck.canalActiveJobs->empty(),
             "struck carpenter clears its guild and manager assignment before the shared death timer");
        auto deathArchive=walking;deathArchive.sprites[0].animationDirections=1;w.direction=6;
        const std::map<uint32_t,const SG3Archive*> oneDirection{{39,&deathArchive}};
        const auto actualLayout=originalFigureFirstUpdate(w,oneDirection,&action4);
        need(actualLayout.state&&actualLayout.state->image==(39u<<14)+7,
             "carpenter death image clamps direction to the original single-direction group");
        w.alive=2;w.counter=127;const auto expired=originalFigureFirstUpdate(w,carpenterRefs,&action4);
        need(expired.state&&expired.state->alive==2&&expired.state->counter==127&&
             expired.canalTravelJobs&&expired.canalTravelJobs->count(9),
             "carpenter marked for removal still updates its death timer without cancelling a live manager job");
    }
    {
        auto wrong=c;wrong.buildings->at(5).type=0xec;auto w=worker;w.action=6;wrong.figures[9]=w;
        const auto retired=originalFigureFirstUpdate(w,refs,&wrong);
        need(retired.state&&retired.state->alive==2&&retired.state->action==6&&
            retired.state->image!=0&&retired.canalTravelJobs&&retired.canalTravelJobs->size()==1,
            "a non-guild owner retires without the alive!=2 manager release");
        auto orphan=c;auto o=worker;o.owner=0;orphan.figures[9]=o;
        const auto gone=originalFigureFirstUpdate(o,refs,&orphan);
        need(gone.state&&gone.state->alive==2&&gone.state->image==0&&gone.state->hidden==0,
            "owner zero retires without selecting an image");
        auto unbound=c;unbound.canalWaitingParts.reset();unbound.canalTravelJobs.reset();unbound.canalActiveJobs.reset();
        auto atRoad=worker;atRoad.x=7;atRoad.y=8;atRoad.cell=7+228*8;
        unbound.figures[9]=atRoad;unbound.cellHeads.assign(51984,0);unbound.cellHeads[atRoad.cell]=9;
        const auto blocked=originalFigureFirstUpdate(atRoad,refs,&unbound);
        need(!blocked.state&&blocked.status==OriginalFigureUpdateStatus::StoneMasonManager,
            "an unbound manager container withholds action7 arrival");
        auto unproven=c;auto w2=worker;w2.action=5;unproven.figures[9]=w2;
        const auto refused=originalFigureFirstUpdate(w2,refs,&unproven);
        need(!refused.state&&refused.status==OriginalFigureUpdateStatus::StoneMasonUnprovenAction,
            "action5 remains a named refusal outside the type80/type81 branch");
    }
}
void criminalFallbackBridgeTest(){
    auto city=std::make_unique<OriginalCombinedState>();
    city->buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*city->buildingContext;
    c.buildingInputs.emplace();c.statistics.emplace();c.statistics->religionBonusEnabled=false;
    c.scenarioFigurePlacementCheck=false;c.freshFigureHeapZero=true;
    city->buildings.emplace(7,OriginalCombinedBuilding{OriginalBuildingUpdateState{},OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
    auto& input=city->buildings.at(7).state.inputs;input.identity=7;input.random=0xab;input.roadX=3;input.roadY=4;input.primaryFigure=18;
    c.buildingInputs->operator[](7)=input;
    OriginalFigureUpdateContext f;f.services.emplace();f.services->allocationSerial=9;f.speechCounters.emplace();f.speechCounts.emplace();
    f.speechCounters->at(256)=7;f.speechCounts->at(256)=3;f.buildings.emplace();auto& house=(*f.buildings)[7];
    house.type=3;house.primaryFigure=18;house.roadX=3;house.roadY=4;house.roamDirection=4;
    f.terrain.assign(51984,0x40);f.buildingOwners.assign(51984,0);f.randomByte.assign(51984,0);
    f.cellHeads.assign(51984,0);f.cropBase=0;f.activeSide=20;f.freeSlots={19};f.highestLiveSlot=18;
    for(size_t i=0;i<2000;++i)f.figures[i].slot=i;
    OriginalFigure old;old.slot=18;old.type=17;old.alive=1;old.action=6;old.owner=7;old.x=3;old.y=4;old.cell=915;
    f.figures[18]=old;f.cellHeads[915]=18;std::map<size_t,int16_t> speech;
    need(originalCombinedCriminalFallback(*city,f,old,speech)&&old.alive==2&&old.next==19&&
         f.figures.at(19).type==15&&f.figures.at(19).owner==7&&f.figures.at(19).counter==21&&
         f.figures.at(19).roamState==1&&f.figures.at(19).direction==0&&
         f.buildings->at(7).primaryFigure==19&&f.buildings->at(7).roamDirection==4&&
         f.speechCounters->at(256)==8&&speech.at(19)==1&&f.allocationEvents.size()==1,
         "fallback allocates a normal mugger before recycling the old linked bandit");
    need(originalFigureRemoveArrivedWorkerWrites(old,f)&&f.buildings->at(7).primaryFigure==19&&
         f.cellHeads[915]==19&&f.figures.at(19).alive==1&&f.freeSlots.back()==18,
         "bandit cleanup preserves the replacement and unlinks only the old slot");
}
void banditArsonTransactionTest(){
    auto city=std::make_unique<OriginalCombinedState>();
    city->buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*city->buildingContext;
    c.disasters.emplace();c.buildings.emplace();c.buildingInputs.emplace();c.scenarioFigurePlacementCheck=false;
    city->buildings.emplace(7,OriginalCombinedBuilding{OriginalBuildingUpdateState{},OriginalBuildingUpdateContext(OriginalBuildingUpdateScope::AdmittedTicks,true)});
    auto& target=city->buildings.at(7).state;target.building.slot=7;target.building.type=209;target.building.size=1;
    target.building.x=target.building.y=1;target.building.imageInputs.emplace();target.building.imageInputs->gridIndex=229;
    target.inputs.identity=7;target.inputs.alive=1;target.inputs.fireDirection=5;target.inputs.workers=9;
    c.buildings->operator[](7)=target.building;c.buildingInputs->operator[](7)=target.inputs;
    OriginalFigureUpdateContext f;f.services.emplace();f.services->allocationSerial=9;
    f.services->arsonCounters=std::array<uint32_t,3>{65535,4,9};f.buildings.emplace();
    f.buildings->operator[](7).type=209;f.buildings->at(7).alive=1;
    f.terrain.assign(51984,0);f.randomByte.assign(51984,1);f.cellHeads.assign(51984,0);f.cropBase=0;f.freeSlots={19};
    for(size_t i=0;i<2000;++i)f.figures[i].slot=i;
    std::map<size_t,OriginalBuildingUpdateInputs> pending;
    c.scenarioFigurePlacementCheck.reset();auto refused=f;
    need(!originalCombinedBanditIgnite(*city,refused,7,pending,false)&&pending.empty()&&
         refused.services->arsonCounters==f.services->arsonCounters&&refused.freeSlots==f.freeSlots,
         "unbound ignition allocator retains counters and free slots");
    c.scenarioFigurePlacementCheck=false;
    need(originalCombinedBanditIgnite(*city,f,7,pending,false)&&pending.at(7).burning==6&&pending.at(7).workers==0&&
         f.figures.at(19).type==2&&f.figures.at(19).delivery==7&&f.figures.at(19).effectAnimation==1&&
         f.services->arsonCounters==std::optional<std::array<uint32_t,3>>({0,5,10})&&f.cellHeads.at(229)==19&&f.freeSlots.empty(),
         "arson allocates a flame and updates original counters with monthly wrap");
    OriginalFigureUpdateContext dispatch;dispatch.services.emplace();dispatch.services->allocationSerial=9;
    dispatch.services->arsonCounters=std::array<uint32_t,3>{};dispatch.buildings.emplace();
    dispatch.buildings->operator[](7).type=209;dispatch.buildings->at(7).alive=1;
    dispatch.buildings->at(7).x=dispatch.buildings->at(7).y=1;dispatch.buildings->operator[](4).type=3;
    dispatch.terrain.assign(51984,0);dispatch.randomByte.assign(51984,1);dispatch.cellHeads.assign(51984,0);
    dispatch.cropBase=0;dispatch.freeSlots={19};for(size_t i=0;i<2000;++i)dispatch.figures[i].slot=i;
    OriginalFigure bandit;bandit.slot=18;bandit.type=17;bandit.action=10;bandit.owner=4;
    bandit.alive=1;bandit.delivery=7;bandit.counter=0;dispatch.figures[18]=bandit;
    dispatch.models[17][15]=40;dispatch.modelSpeeds[17]=8;pending.clear();
    dispatch.banditIgnite=[&](auto& local,size_t slot){return originalCombinedBanditIgnite(*city,local,slot,pending,false);};
    SG3Archive art;art.version=214;art.numImages=512;art.sprites.resize(512);art.imageIndex.fill(1);
    art.bitmaps.emplace_back();art.bitmaps[0].filename="China_Figure.bmp";
    art.sprites[0].animationSpriteCount=4;art.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> refs{{38,&art}};
    const auto result=originalFigureFirstUpdate(bandit,refs,&dispatch);
    need(result.state&&result.state->alive==2&&result.state->counter==-1&&result.linkedWrites.at(19).type==2&&
         result.services->arsonCounters->at(2)==1&&result.buildingBurning->at(7)==6&&
         dispatch.figures.at(19).alive==0&&dispatch.services->arsonCounters->at(2)==0,
         "expired action10 publishes flame and criminal atomically without mutating its input");
}
void criminalUpdateTest(){
    {OriginalFigureUpdateContext t;t.services.emplace();t.services->population.emplace();
        OriginalFigureBuildingLink h;h.type=13;h.accepting=1;h.houseModel=5;h.houseGoods.emplace();
        *h.houseGoods={100,10,3,100,20,1,8,77,0,0,0,0};
        for(unsigned col=9;col<=13;++col)t.houseMarketModels[col][5]=8;t.houseCapacities[5]=20;
        need(originalThiefSteal(h,t)&&*h.houseGoods==std::array<int16_t,12>{90,6,0,75,15,0,4,77,0,0,0,0}&&
             t.services->population->theftsMonth==1&&t.services->population->theftsYear==1,
             "thief deducts each original model or quarter-stock amount and increments both totals");
        t.houseMarketModels.erase(11);const auto before=*h.houseGoods;
        need(!originalThiefSteal(h,t)&&*h.houseGoods==before&&t.services->population->theftsYear==1,
             "missing theft model refuses before any inventory or statistics write");}
    SG3Archive archive;archive.version=214;archive.numImages=512;archive.sprites.resize(512);archive.imageIndex.fill(1);
    archive.bitmaps.emplace_back();archive.bitmaps[0].filename="China_Figure.bmp";
    archive.sprites[0].animationSpriteCount=4;archive.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> refs{{38,&archive}};
    OriginalFigureUpdateContext c;c.buildings.emplace();c.buildings->operator[](4).type=3;
    {
        auto street=c;
        OriginalFigure guard;guard.slot=8;guard.type=29;guard.alive=1;guard.action=5;
        guard.owner=9;guard.previousAction=8;guard.combatOpponent=7;guard.attackers[0]=7;
        guard.attackerCount=1;guard.progress=5;guard.direction=2;guard.attackDirection=4;
        guard.frame=11;guard.attackFrame=11;guard.subX=20;
        street.figures[8]=guard;
        auto& tower=(*street.buildings)[9];tower.type=127;tower.alive=1;tower.primaryFigure=8;
        street.models[29][15]=40;street.modelSpeeds[29]=8;
        OriginalFigure mugger;mugger.slot=7;mugger.type=15;mugger.alive=1;mugger.action=5;mugger.owner=4;
        street.figures[7]=mugger;
        const auto engaged=originalFigureFirstUpdate(guard,refs,&street);
        const auto group=originalFigureImageGroup(0x4c1c,refs);
        need(engaged.state&&group&&engaged.state->action==5&&engaged.state->progress==6&&
             engaged.state->subX==21&&engaged.state->frame==0&&engaged.state->attackFrame==12&&
             engaged.state->image==group->first+4,"engaged watchman advances the substep, animation and melee cycle");
        guard.progress=6;guard.route=12;guard.routeCursor=2;guard.routeLength=4;
        street.services.emplace();street.services->routeOwners[12]=8;
        street.figures[8]=guard;street.figures[7].action=4;
        const auto ended=originalFigureFirstUpdate(guard,refs,&street);
        need(ended.state&&ended.state->action==8&&ended.state->attackerCount==0&&
             ended.state->combatOpponent==0&&ended.state->attackers[0]==0&&ended.state->route==0&&
             ended.state->routeCursor==2&&ended.state->routeLength==4&&ended.services&&ended.services->routeOwners[12]==0,
             "watchman resumes patrol and releases the matching route when the opponent falls");
    }
    {auto targetCity=c;
        auto& admin=(*targetCity.buildings)[10];admin.type=209;admin.alive=3;admin.roadX=8;admin.roadY=5;
        targetCity.buildingBurning[10]=0;
        OriginalFigure rioter;rioter.slot=7;rioter.type=17;rioter.alive=1;rioter.action=6;rioter.owner=4;rioter.roamSteps=9;
        targetCity.figures[7]=rioter;targetCity.models[17][15]=40;targetCity.modelSpeeds[17]=8;
        const auto selected=originalFigureFirstUpdate(rioter,refs,&targetCity);
        need(selected.state&&selected.state->action==7&&selected.state->delivery==10&&selected.state->roamSteps==0&&
             selected.state->destinationX==8&&selected.state->destinationY==5,
             "rioter selects the live administrative city's road entrance before ordinary target search");
        targetCity.buildingBurning[10]=1;
        need(!originalFigureFirstUpdate(rioter,refs,&targetCity).state,
             "a burning administrative city requires fallback target selection");
        rioter.action=10;rioter.delivery=10;rioter.counter=1;rioter.x=1;rioter.y=1;
        admin.x=6;admin.y=1;targetCity.figures[7]=rioter;
        const auto countdown=originalFigureFirstUpdate(rioter,refs,&targetCity);
        need(countdown.state&&countdown.state->counter==0&&countdown.state->direction==2&&countdown.state->alive==1,
             "rioter faces its active target and waits through timer one");
        targetCity.figures[7]=*countdown.state;
        need(!originalFigureFirstUpdate(*countdown.state,refs,&targetCity).state,
             "expired rioter requires transactional ignition effects");}
    for(unsigned type:{14u,15u}){OriginalFigure f;f.slot=7;f.type=uint8_t(type);f.alive=1;f.action=6;f.owner=4;
        f.direction=2;f.frame=2;f.counter=23;f.roamSteps=9;f.secondaryImage=123;
        c.figures[7]=f;c.models[type][15]=40;c.modelSpeeds[type]=8;
        const auto start=originalFigureFirstUpdate(f,refs,&c);
        need(start.state&&start.state->action==1&&start.state->movementMode==1&&start.state->roamLimit==3840&&
             start.state->roamSteps==9&&start.state->counter==23&&start.state->secondaryImage==0&&
             start.state->frame==3&&start.state->image==((38u<<14)+26),
             "a spawned beggar or mugger enters roaming and advances its walking image");
        auto missing=refs;missing.clear();const auto denied=originalFigureFirstUpdate(f,missing,&c);
        need(!denied.state&&denied.status==OriginalFigureUpdateStatus::MissingGroup&&c.figures.at(7).action==6,
             "missing criminal walking art rejects the update without publishing it");
        const size_t base=((228-20)/2)*229,cell=base+3+3*228;
        c.cropBase=base;c.activeSide=20;c.terrain.assign(51984,0);c.feature.assign(51984,0);
        c.buildingOwners.assign(51984,0);c.services.emplace();c.services->serviceGrid.assign(51984,0);
        c.terrain[cell]=c.terrain[cell-1]=c.terrain[cell+1]=0x40;c.buildingOwners[cell]=4;
        c.buildings->at(4).serviceCount=10;
        f=*start.state;f.x=f.y=3;f.subX=f.subY=60;f.cell=uint32_t(cell);f.roamState=1;f.roamOriginX=f.roamOriginY=0;
        f.progress=20;f.previousDirection=f.direction=2;f.roamTurn=2;f.roamSteps=9;c.figures[7]=f;
        const auto moving=originalFigureFirstUpdate(f,refs,&c,0x40);
        need(moving.state&&moving.state->action==1&&moving.state->progress==0&&moving.state->roamSteps==18&&
             moving.buildings&&moving.buildings->at(4).serviceCount==12&&moving.services&&
             moving.services->serviceGrid[cell]==(type==15?(7u<<15):0),
             "criminal roaming publishes home service and its original road coverage");
        if(type==15){OriginalFigure victim;victim.slot=8;victim.type=11;victim.alive=1;victim.action=4;c.figures[8]=victim;
            f.action=8;f.counter=2;f.target=8;c.figures[7]=f;
            const auto waiting=originalFigureFirstUpdate(f,refs,&c);
            need(waiting.state&&waiting.state->action==8&&waiting.state->counter==1&&waiting.linkedWrites.empty(),
                 "mugging countdown leaves the victim alive until it expires");
            c.figures[7]=*waiting.state;const auto finish=originalFigureFirstUpdate(*waiting.state,refs,&c);
            need(finish.state&&finish.state->action==6&&finish.state->counter==0&&finish.linkedWrites.count(8)&&
                 finish.linkedWrites.at(8).alive==2&&c.figures.at(8).alive==1,
                 "mugging expiry marks the linked victim for normal pool cleanup atomically");
            auto cleared=*waiting.state;cleared.target=0;c.figures[7]=cleared;OriginalFigure sentinel;sentinel.slot=0;c.figures[0]=sentinel;
            const auto emptyTarget=originalFigureFirstUpdate(cleared,refs,&c);
            need(emptyTarget.state&&emptyTarget.state->action==6&&emptyTarget.linkedWrites.count(0)&&
                 emptyTarget.linkedWrites.at(0).alive==2&&c.figures.at(0).alive==0,
                 "expired mugger with cleared target still writes the slot0 sentinel through virtual F4");
            auto missing=c;missing.figures.erase(8);const auto deniedVictim=originalFigureFirstUpdate(*waiting.state,refs,&missing);
            need(!deniedVictim.state&&missing.figures.at(7).counter==1,"missing mugging victim refuses without consuming the timer");
        }
        f.action=7;c.figures[7]=f;const auto refused=originalFigureFirstUpdate(f,refs,&c);
        need(!refused.state&&refused.status==OriginalFigureUpdateStatus::CriminalService,
             "unbound criminal target travel remains an explicit refusal");
    }
    {const size_t base=((228-20)/2)*229;OriginalFigureUpdateContext t;t.cropBase=base;t.activeSide=20;
        t.buildings.emplace();t.buildings->operator[](4).type=3;t.services.emplace();t.services->directions.assign(500000,0);
        t.passability.emplace();t.passability->fullMovementMasks=true;t.passability->cells.assign(51984,4);t.passability->spawn.cropBase=base;
        OriginalFigure f;f.slot=7;f.type=16;f.alive=1;f.action=6;f.owner=4;f.x=3;f.y=3;f.cell=uint32_t(base+3+3*228);
        f.direction=f.previousDirection=2;f.roamSteps=7;f.counter=17;f.secondaryImage=99;t.figures[7]=f;t.models[16][15]=40;t.modelSpeeds[16]=10;
        auto& empty=(*t.buildings)[8];empty.type=13;empty.alive=1;empty.accepting=1;empty.roadX=4;empty.roadY=3;empty.houseGoods.emplace();
        auto& stocked=(*t.buildings)[9];stocked=empty;stocked.roadX=5;stocked.houseGoods->at(3)=10;
        t.criminalFallback=[](OriginalFigureUpdateContext&,OriginalFigure& old){old.alive=2;return true;};
        f.route=1;t.services->routeOwners[1]=7;t.figures[7]=f;
        for(unsigned type:{16u,17u}){
            f.type=uint8_t(type);t.models[type][15]=40;t.modelSpeeds[type]=10;t.figures[7]=f;
            const auto searched=originalFigureFirstUpdate(f,refs,&t);
            need(searched.state&&searched.state->action==6&&searched.state->alive==2&&searched.state->delivery==0&&
                 searched.state->destinationX==5&&searched.state->destinationY==3&&searched.state->route==1&&
                 searched.state->routeLength==2&&searched.state->roamSteps==0&&searched.services&&
                 searched.services->routeOwners[1]==7&&searched.services->directions[500]==2,
                 "discarded rich-house selection retains the road search and calls the replacement spawner");
        }
        t.buildings->at(9).houseGoods->fill(0);const auto noTarget=originalFigureFirstUpdate(f,refs,&t);
        need(noTarget.state&&noTarget.state->alive==2&&noTarget.state->destinationX==f.destinationX&&
             noTarget.state->route==f.route&&noTarget.services->directions==t.services->directions,
             "empty rich-house search replaces the offender without touching its route");
        auto& palace=(*t.buildings)[12];palace.type=110;palace.alive=1;palace.roadX=10;palace.roadY=11;
        t.buildingBurning[12]=0;f.action=10;f.delivery=8;f.counter=20;t.buildings->at(8).alive=0;t.figures[7]=f;
        const auto retargeted=originalFigureFirstUpdate(f,refs,&t);
        need(retargeted.state&&retargeted.state->action==7&&retargeted.state->delivery==12&&
             retargeted.state->destinationX==10&&retargeted.state->counter==20,
             "bandit with a defunct target retargets the registered palace before decrementing the timer");}
    {const size_t base=((228-20)/2)*229,cell=base+3+3*228;c.terrain.assign(51984,0);
     c.services->randomHistory.emplace();c.services->randomHistory->cursor=0;c.services->randomHistory->previous7=0;
     OriginalFigure beggar;beggar.type=14;beggar.x=beggar.y=3;beggar.cell=uint32_t(cell);beggar.destinationX=5;beggar.destinationY=3;
     c.terrain[cell-228]=0x40;const auto initial=*c.services;
     need(originalFigureRoamTargetTurn(beggar,c)&&beggar.direction==0&&beggar.roamTurn==254&&beggar.roamCountdown==5&&
          c.services->randomHistory->cursor==initial.randomHistory->cursor,
          "negative-category turn chooses the closest road without a tie draw");
     c.terrain[cell+228]=0x40;auto rng=*c.services;const bool chooseLeft=(originalFigureRandomNext(rng)&1)!=0;
     need(originalFigureRoamTargetTurn(beggar,c)&&beggar.direction==(chooseLeft?0:4)&&beggar.roamTurn==(chooseLeft?254:2)&&
          c.services->randomHistory->cursor==rng.randomHistory->cursor&&c.services->randomFirst==rng.randomFirst,
          "equal negative-category turns consume exactly one original random draw");}
}
void criminalHomeTest(){
    {OriginalFigureUpdateContext c;c.buildings.emplace();c.services.emplace();c.cellHeads.assign(51984,0);
        auto& home=(*c.buildings)[4];home.type=3;home.primaryFigure=7;
        OriginalFigure f;f.slot=7;f.type=16;f.alive=2;f.owner=4;f.cell=229;f.route=2;
        c.figures[7]=f;c.cellHeads[229]=7;c.services->routeOwners[2]=7;c.highestLiveSlot=7;
        for(size_t i=0;i<7;++i)c.figures[i].slot=i;
        need(originalFigureRemoveArrivedWorkerWrites(f,c)&&!home.primaryFigure&&!c.cellHeads[229]&&
             !c.services->routeOwners[2]&&!f.alive&&c.freeSlots.back()==7,
             "arrived thief clears its source house and route before recycling the slot");}
    SG3Archive archive;archive.version=214;archive.numImages=512;archive.sprites.resize(512);archive.imageIndex.fill(1);
    archive.bitmaps.emplace_back();archive.bitmaps[0].filename="China_Figure.bmp";
    archive.sprites[0].animationSpriteCount=4;archive.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> refs{{38,&archive}};
    for(unsigned type:{14u,15u}){OriginalFigureUpdateContext c;const uint32_t base=((228-20)/2)*229;
        c.cropBase=base;c.activeSide=20;c.terrain.assign(51984,0x40);c.feature.assign(51984,0);
        c.buildingOwners.assign(51984,0);c.movementMasks.assign(51984,4);c.roadNetworks.assign(51984,1);
        c.cellHeads.assign(51984,0);c.services.emplace();c.services->directions.assign(500000,0);
        c.services->serviceGrid.assign(51984,0);c.services->criminalCount=5;c.passability.emplace();
        c.passability->cells.assign(51984,4);c.passability->fullMovementMasks=true;c.passability->spawn.cropBase=base;
        c.buildings.emplace();auto& house=c.buildings->operator[](4);house.type=3;house.x=house.y=3;house.size=1;house.primaryFigure=7;
        c.terrain[base+3+3*228]=0x88;c.buildingOwners[base+3+3*228]=4;
        for(size_t n=0;n<=7;++n){c.figures[n].slot=n;}c.highestLiveSlot=7;
        OriginalFigure f;f.slot=7;f.type=uint8_t(type);f.alive=1;f.owner=4;f.action=1;f.x=f.y=5;f.subX=f.subY=100;
        f.cell=base+5+5*228;f.direction=2;f.roamState=1;f.roamSteps=3840;f.roamOriginX=5;f.roamOriginY=5;
        c.models[type][15]=40;c.modelSpeeds[type]=8;c.figures[7]=f;c.cellHeads[f.cell]=7;
        const auto start=originalFigureFirstUpdate(f,refs,&c,0x40);
        need(start.state&&start.state->action==2&&start.state->destinationX==2&&start.state->destinationY==2&&
             start.state->roamSteps==1&&start.state->alive==1,"expired criminal selects its homeward road without moving");
        c.figures[7]=*start.state;if(start.services)c.services=start.services;if(start.buildings)c.buildings=start.buildings;
        bool retired=false;for(int tick=0;tick<500&&!retired;++tick){const auto fnow=c.figures.at(7);
            const auto update=originalFigureFirstUpdate(fnow,refs,&c,c.terrain.at(fnow.cell));
            need(bool(update.state),"homeward criminal follows its actual route");c.figures[7]=*update.state;
            if(update.services)c.services=update.services;if(update.buildings)c.buildings=update.buildings;
            if(update.cellHeads)c.cellHeads=*update.cellHeads;for(const auto& entry:update.linkedWrites)c.figures[entry.first]=entry.second;
            retired=update.state->alive==2;}
        need(retired&&c.figures.at(7).action==2,"home arrival retires the criminal");
        const auto arrivalCell=c.figures.at(7).cell;
        need(originalFigureRemoveArrivedWorker(c.figures.at(7),c)&&c.figures.at(7).alive==0&&
             c.buildings->at(4).primaryFigure==0&&c.cellHeads[arrivalCell]==0&&c.services->criminalCount==5,
             "pool cleanup clears the matching house link and retains the separately recounted count");
    }
}
// Synthetic storage and road fixture; use production dispatch, movement,
// both ends of the transfer and full ordered cleanup. No cart state is
// injected or advanced by hand, and no market buyer exists in this scene.
enum class GetCase { Strict, Limit, LastBay, Shrink, Empty, EmptyRefused, EmptyChanged };
void storageCartRoundTrip(unsigned type,unsigned resource,GetCase scenario){
    const unsigned other=resource==2?3:2;
    const bool empty=scenario==GetCase::Empty||scenario==GetCase::EmptyRefused||scenario==GetCase::EmptyChanged;
    const bool last=scenario==GetCase::LastBay||scenario==GetCase::Shrink;
    OriginalBuildingUpdateContext c{OriginalBuildingUpdateScope::AdmittedTicks,true};
    c.employmentModel=OriginalBuildingEmployment{{53,10},{54,10}};
    c.buildingInputs.emplace();c.buildingLinks.emplace();c.buildings.emplace();
    c.figures=std::vector<OriginalFigure>(2000);
    for(size_t slot=0;slot<2000;++slot)c.figures->at(slot).slot=slot;
    c.figureServices.emplace();c.figureServices->allocationSerial=7;c.figureServices->directions.assign(500000,255);
    c.cropBase=10000;c.activeSide=20;c.stationNetworkMode=0;c.freshFigureHeapZero=true;
    c.figureCellHeads=std::vector<uint16_t>(51984);c.figureStationary.emplace();c.scenarioFigurePlacementCheck=false;
    c.figureSpeechCounters.emplace();c.figureSpeechCounts.emplace();c.figureSpeechCounts->at(254)=3;
    c.freeFigureSlots={7,8,9};c.poolRoadSelected.emplace();c.poolRoadSelected->emplace(4,true);
    c.movement.emplace();c.movement->fullMovementMasks=true;c.movement->cells.assign(51984,0);
    c.movement->spawn.cropBase=*c.cropBase;
    for(unsigned x=5;x<=8;++x)c.movement->cells[*c.cropBase+228*6+x]=4;
    c.goods.emplace();c.goods->policies.resize(2);
    OriginalBuildingUpdateState b;b.building.slot=4;b.building.type=type;b.inputs.hookIndustry.emplace();b.inputs.workers=10;
    b.inputs.roadX=5;b.inputs.roadY=6;b.inputs.operational=1;
    for(unsigned n=0;n<2;++n) {
        auto& link=(*c.buildingLinks)[4+n];link.type=n?54:type;link.storagePolicy=n;
        link.roadX=n?8:5;link.roadY=6;link.alive=1;link.workers=10;link.roadAccess=1;link.roadDistance=1;
        link.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        c.goods->policies[n].limit[resource]=400;
        (*c.buildings)[4+n].type=link.type;
        (*c.buildingInputs)[4+n].alive=1;
    }
    auto& home=c.buildingLinks->at(4);auto& source=c.buildingLinks->at(5);
    auto& policy=c.goods->policies[0];
    if(empty||scenario==GetCase::Strict){
        // Original orders already present on load; no new player permission.
        policy.accept[resource]=empty?3:2;
    }else{
        c.warehouseFoodFlags.emplace();c.warehouseResourceFlags.emplace();
        if(type==53)c.warehouseFoodFlags->at(resource)=1;
        else c.warehouseResourceFlags->at(resource)=1;
        std::vector<OriginalBuildingGoodsRecord> records(2);records[0].alive=1;records[0].owner=4;
        const unsigned cap=scenario==GetCase::Limit?100:last?800:400;
        need(!originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,2,cap,false)&&
             !originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,2,0,true)&&
             !originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,3,cap,false)&&
             policy.accept[resource]!=2,"Get requires a nonzero limit; Get and Empty require playable mode");
        need(originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,3,cap,true)&&
             policy.accept[resource]==3&&records[0].mode[resource]==3&&policy.limit[resource]==int(cap)&&
             home.storage->front().amount==0&&c.allocatedFigures.empty(),
             "empty store accepts a standing Empty order without creating stock or dispatching");
        need(originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,2,cap,true)&&
             policy.accept[resource]==2&&records[0].mode[resource]==2&&policy.limit[resource]==int(cap),
             "player Get publishes a matching order, limit and goods record");
    }
    c.goods->policies[1].accept[resource]=scenario==GetCase::EmptyRefused?1:0;
    (empty?home:source).storage->at(0)={resource,400,400};c.goods->warehouse[resource]=400;
    source.storage->at(1)={other,100,400};
    for(unsigned k=1;k<=(last?7u:1u);++k)home.storage->at(k)={other,200,400};
    c.goods->warehouse[other]=last?1500:300;
    if(scenario==GetCase::LastBay){home.storage->front()={resource,200,400};c.goods->warehouse[resource]+=200;}
    const auto stored=c.goods->warehouse[resource];
    need(originalBuildingStorageHook(b,c)==OriginalBuildingUpdateBlocker::BuildingVirtual20,
        "positive storage order reaches combined dispatch");
    const bool millHold=type==53&&scenario==GetCase::Limit&&(resource==4||resource==5);
    CityStockpiles hold{};
    if(millHold){
        const unsigned peer=resource==4?5:4;
        hold[*cityFoodStockpileIndex(resource)]=true;
        need(originalCombinedGranaryGet(b,c,hold)==OriginalBuildingUpdateBlocker::None&&
            !b.inputs.primaryFigure&&!home.primaryFigure&&c.allocatedFigures.empty()&&
            source.storage->front().amount==400&&policy.accept[resource]==2,"hold suppresses warehouse dispatch without refusal");
        auto links=*c.buildingLinks;
        auto goods=*c.goods;
        auto find=[&](bool nearest,unsigned ordinal=0){
            return originalWarehouseGetSource(links,goods,*c.movement,*c.cropBase,4,nearest,ordinal,hold);
        };
        for(unsigned sourceType:{53u,56u,58u}){
            links.at(5).type=sourceType;
            need(find(false)==std::make_pair(resource,size_t(5))&&find(true)==find(false),
                "a warehouse hold must not eliminate a mill or trading source");
        }
        links.at(5).type=54;
        goods.policies[0].accept[peer]=2;goods.policies[0].limit[peer]=400;
        links.at(5).storage->at(2)={peer,100,400};
        need(find(false)==std::make_pair(peer,size_t(5))&&find(true)==find(false)&&find(true,1)==find(false),
            "both dispatch slots can still find the unreserved ingredient");
        goods.policies[1].accept[peer]=2;
        need(find(true)==std::make_pair(0u,size_t(0)),"the source warehouse's own Get is a separate exclusion");
    }
    const auto result=type==54?originalCombinedWarehouseHook(b,c):originalCombinedGranaryGet(b,c);
    if(empty){
        need(result==OriginalBuildingUpdateBlocker::BuildingVirtual20&&c.allocatedFigures.empty()&&
             !b.inputs.primaryFigure&&home.storage->front().amount==400&&source.storage->front().amount==0&&
             c.goods->warehouse[resource]==stored,
             "unsupported Empty refuses without a debit, whether or not another store accepts");
        if(type==53)source.type=53;
        std::vector<OriginalBuildingGoodsRecord> records(2);records[0].alive=1;records[0].owner=4;
        policy.accept[resource]=1;
        if(type==54)need(!originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,other,3,400,true)&&
            !originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,other,2,400,true)&&
            !policy.accept[other]&&!records[0].mode[other],
            "stock alone must not authorize unsupported warehouse logistics");
        need(!originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,3,400,false)&&
            originalPlayerStorageIntakeSet(*c.goods,records,0,4,c,home,resource,3,400,true)&&
            records[0].mode[resource]==3,"stocked Empty requires playable order gate");
        need(originalBuildingStorageHook(b,c,false,true)==OriginalBuildingUpdateBlocker::None&&
             b.inputs.primaryFigure==7&&home.primaryFigure==7&&c.figures->at(7).amount==100&&
             home.storage->at(0).amount==300&&c.goods->warehouse[resource]==300,
             "Empty takes one load into a home-owned cart");
        need(originalBuildingStorageHook(b,c,false,true)==OriginalBuildingUpdateBlocker::None&&
             c.allocatedFigures.size()==1&&home.storage->at(0).amount==300,"Empty must not double dispatch");
    }else need(result==OriginalBuildingUpdateBlocker::None&&b.inputs.primaryFigure==7&&home.primaryFigure==7&&
         c.figures->at(7).owner==4&&c.figures->at(7).type==21&&!c.figures->at(7).amount,
         "Get dispatches its own empty cart");
    OriginalFigureUpdateContext f;f.activeSide=c.activeSide;f.cropBase=c.cropBase;f.passability=c.movement;
    f.buildings=c.buildingLinks;f.goods=c.goods;f.services=c.figureServices;f.cellHeads=*c.figureCellHeads;
    f.terrain.assign(51984,0x40);f.movementMasks.assign(51984,4);f.roadNetworks.assign(51984,1);
    f.elevation.assign(51984,0);f.buildingOwners.assign(51984,0);f.roadblockGate=0;
    f.modelSpeeds[21]=6;f.models[21][0]=0;f.models[20][0]=0;
    for(const auto& figure:*c.figures)f.figures.emplace(figure.slot,figure);
    for(size_t n=1;n<2000;++n)if(n!=7)f.freeSlots.push_back(n);
    SG3Archive group;group.version=214;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
    group.bitmaps.emplace_back();group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
    const std::map<uint32_t,const SG3Archive*> archives{{38,&group},{39,&group}};
    f.stationPartialReturnHypothesis=scenario!=GetCase::Strict;
    if(millHold){
        // Fork the same production dispatch before search, on arrival and
        // after loading. The original context below remains the release run.
        for(const int phase:{6,12,10}){
            auto fork=std::make_unique<OriginalFigureUpdateContext>(f);
            bool changed=false,done=false;
            for(unsigned n=0;n<180;++n){
                const auto& prior=fork->figures.at(7);
                if(!changed&&prior.action==phase){
                    need((phase==10)==bool(prior.amount),"wrong cargo at stockpile boundary");
                    fork->foodStockpiles=hold;changed=true;
                }
                auto pass=originalFigureOrderedNextPass(*fork,archives);
                need(pass.complete&&pass.context,"warehouse hold cannot stall an ordered pass");
                *fork=std::move(*pass.context);
                const auto& cart=fork->figures.at(7);
                const auto& mill=fork->buildings->at(4);
                const auto& warehouse=fork->buildings->at(5);
                const auto total=mill.storage->front().amount+warehouse.storage->front().amount;
                need(total+unsigned(cart.amount)==400&&fork->goods->warehouse[resource]==total&&
                    warehouse.storage->front().amount==(phase==10&&(changed||cart.amount)?300u:400u)&&
                    fork->goods->warehouse[other]==300,"hold changed stock or removed a loaded cart's cargo");
                if(!cart.alive){
                    done=changed&&!mill.primaryFigure&&mill.storage->front().amount==(phase==10?100u:0u);
                    break;
                }
            }
            need(done,"held cart must release its owner without a debit, loaded cart still unloads");
        }
        f.foodStockpiles[1-*cityFoodStockpileIndex(resource)]=true;
    }else if(empty||type==54)f.foodStockpiles={true,true};
    if(empty){
        bool received=false,changed=false,reopened=false;
        if(type==54){
            // A nearer mill must never win the non-food dispatch.
            auto mill=source;mill.type=53;mill.roadX=6;
            f.buildings->emplace(6,mill);
        }
        for(unsigned n=1;n<=180;++n){
            auto next=originalFigureOrderedNextPass(f,archives);
            need(next.complete&&next.context,"Empty ordered movement and cleanup");
            f=std::move(*next.context);
            const auto& cart=f.figures.at(7);
            const auto& origin=f.buildings->at(4);const auto& receiver=f.buildings->at(5);
            const auto stock=receiver.storage->at(0).amount;
            need(origin.storage->at(0).amount==300&&stock+unsigned(cart.amount)==100&&
                f.goods->warehouse[resource]==300+stock&&f.goods->warehouse[other]==300&&
                origin.storage->at(1).amount==200&&receiver.storage->at(1).amount==100,
                "Empty conserves both stocks, in-transit load and other commodity");
            if(scenario==GetCase::EmptyRefused&&n<=35){
                need(cart.alive&&cart.owner==4&&cart.amount==100&&cart.action==storageEmptyWaiting&&
                    !cart.delivery&&cart.x==5,"Empty waits loaded without an accepting store");
                if(n==35)f.goods->policies[1].accept[resource]=0;
            }
            if(scenario==GetCase::EmptyChanged){
                if(!changed&&cart.action==storageEmptyOutbound){
                    f.goods->policies[1].accept[resource]=1;changed=true;
                }else if(changed&&!reopened&&cart.action==storageEmptyWaiting){
                    need(cart.x==8&&cart.amount==100&&stock==0,"refusal during transit must retain cargo");
                    f.goods->policies[1].accept[resource]=0;reopened=true;
                }
            }
            if(!received&&stock==100){
                need(cart.x==8&&cart.owner==4&&cart.action==9,"Empty credits recipient only on physical arrival");
                received=true;
            }
            if(!cart.alive){
                need(received&&!origin.primaryFigure&&stock==100&&(scenario!=GetCase::EmptyChanged||reopened),
                    "Empty returns and releases the home cart");
                return;
            }
        }
        need(false,"Empty cart never returned");
    }
    const unsigned expected=scenario==GetCase::Limit?100:scenario==GetCase::LastBay?200:400;
    bool arrived=false,loaded=false,waiting=false;unsigned blockedTicks=0,added=0;
    for(unsigned n=1;n<=180;++n){
        auto next=originalFigureOrderedNextPass(f,archives);
        need(next.complete&&next.context,"storage cart ordered movement and cleanup");
        f=std::move(*next.context);
        const auto& cart=f.figures.at(7);
        auto& dest=f.buildings->at(4);const auto& src=f.buildings->at(5);
        const auto physical=dest.storage->front().amount+src.storage->front().amount;
        need(physical==f.goods->warehouse[resource]&&physical+unsigned(cart.amount)==stored+added&&
             dest.storage->at(1).amount==200&&src.storage->at(1).amount==100&&
             f.goods->warehouse[other]==c.goods->warehouse[other],"stock plus live cargo is conserved on every pass");
        if(!cart.alive){
            need(arrived&&loaded&&!dest.primaryFigure&&src.storage->front().amount==400-expected&&
                 dest.storage->front().amount==stored-400+expected&&
                 (scenario!=GetCase::Shrink||(waiting&&blockedTicks==6&&!added)),
                 "loaded Get returns to its owner and frees the link exactly once");
            return;
        }
        need(cart.owner==4&&cart.type==21&&dest.primaryFigure==7,"Get remains linked to its requester");
        if(cart.action==12&&cart.x==8&&cart.delivery==5&&!cart.amount&&src.storage->front().amount==400)arrived=true;
        if(!loaded&&cart.amount){
            need(arrived&&cart.action==10&&cart.x==8&&cart.delivery==5&&unsigned(cart.amount)==expected&&
                 src.storage->front().amount==400-expected,"pickup debits only the load that can fit");
            loaded=true;
            if(scenario==GetCase::Shrink){
                // An independent delivery fills half of the last free bay in transit.
                need(originalFigureWarehouseDeliver(dest,resource,200,*f.goods)==200,"competing delivery");
                added=200;
            }
        }
        if(scenario==GetCase::Shrink&&added&&dest.storage->front().amount==400){
            need(cart.x==5&&cart.amount==200&&cart.watchCoverage==1&&!cart.delivery,
                 "Get waits with its undelivered balance rather than deleting or duplicating it");
            waiting=true;
            if(++blockedTicks==6){
                need(originalFigureStorageWithdraw(dest,resource,200,true,*f.goods)==0,"free space after waiting");
                added=0;
            }
        }
    }
    need(false,"storage cart did not complete its round trip");
}
void storageCartTests(){
    for(unsigned type:{53u,54u}){
        const unsigned resource=type==53?4:19;
        for(const auto scenario:{GetCase::Strict,GetCase::Limit,GetCase::LastBay,GetCase::Shrink,GetCase::Empty,GetCase::EmptyRefused,GetCase::EmptyChanged})
            storageCartRoundTrip(type,resource,scenario);
        storageCartRoundTrip(type,type==53?1:25,GetCase::Strict);
        if(type==54){
            storageCartRoundTrip(type,25,GetCase::Limit);storageCartRoundTrip(type,25,GetCase::Empty);
        }else for(unsigned r=1;r<=9;++r)if(r!=4){
            storageCartRoundTrip(type,r,GetCase::Limit);storageCartRoundTrip(type,r,GetCase::Empty);
        }
    }
}
void authored(){
    storageCartTests();
    banditArsonTransactionTest();criminalFallbackBridgeTest();
    criminalHomeTest();
    {auto city=std::make_unique<OriginalCombinedState>();city->process.partnerEventHypotheses=true;
     city->process.diplomacyShortRoutes.emplace().at(5)=3;city->scenarioMessages.emplace();
     city->buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*city->buildingContext;
     c.trade.emplace();c.statistics.emplace();c.statistics->currentFaction=0;c.month=9;c.elapsedYears=-213;c.scenarioStartYears=-221;
     auto& p=c.trade->partners[5];p.alive=1;p.enabled=1;p.kind=2;p.faction=5;
     OriginalFigure f;f.type=44;f.faction=0;f.linkedBuilding=4;f.emissaryPayload[0]=5;
     auto strict=*city;strict.process.partnerEventHypotheses=false;
     need(!originalCombinedDiplomacyDeparture(strict,f)&&strict.scenarioMessages->count==0,"strict outgoing event preserves the event table");
     need(originalCombinedDiplomacyDeparture(*city,f)&&city->scenarioMessages->count==1,"outgoing trade creates one event");
     const auto& r=city->scenarioMessages->records[0];
     need(r[2]==40&&r[3]==9&&detail::i16(r.data()+20)==8&&detail::i16(r.data()+46)==2&&
          detail::i16(r.data()+58)==0&&detail::i16(r.data()+60)==5&&r[96]==1,
          "trade departure preserves sender, destination and immediate travel countdown");
     p.relationTimers.resize(22);f.linkedBuilding=1;f.variant=10;f.emissaryPayload[1]=800;
     need(originalCombinedDiplomacyDeparture(*city,f)&&city->scenarioMessages->count==2,"wood gift creates a second outgoing event");
     const auto& g=city->scenarioMessages->records[1];
     need(g[2]==1&&g[96]==10&&detail::i16(g.data()+4)==10&&detail::i16(g.data()+12)==8&&
          detail::i16(g.data()+46)==2&&detail::i16(g.data()+48)==3,"wood gift keeps its real quantity and travel countdown");
     f.variant=25;f.emissaryPayload[1]=400;
     need(originalCombinedDiplomacyDeparture(*city,f)&&detail::i16(city->scenarioMessages->records[2].data()+4)==25&&
          detail::i16(city->scenarioMessages->records[2].data()+12)==4,"pottery departure preserves its goods and quantity");
     f.variant=24;p.relationTimers[0][1][24]=40;
     need(!originalCombinedDiplomacyDeparture(*city,f)&&city->scenarioMessages->count==3,"repeat gift at timer 40 refuses atomically");
     c.treasury=22568;c.accounting.emplace();c.accounting->buckets.emplace();
     c.accounting->incomeOther=20;c.accounting->taxReceived=30;c.accounting->taxOther=2;
     c.accounting->incomeReceived=40;c.accounting->expensesPaid=10;c.accounting->wagesPaid=5;
     c.accounting->treasuryStart=10000;c.accounting->income=-1;c.accounting->actualProfit=-1;
     f.variant=29;f.emissaryPayload[1]=2500;
     need(originalCombinedDiplomacyDeparture(*city,f)&&*c.treasury==20068&&c.accounting->buckets->expense11400==2500&&
          c.accounting->income==52&&c.accounting->expenses==2505&&c.accounting->actualProfit==30&&
          c.accounting->profit==-2453&&c.accounting->treasuryForecast==7547&&
          detail::i16(city->scenarioMessages->records[3].data()+4)==29&&detail::i16(city->scenarioMessages->records[3].data()+12)==2500,
          "cash gift debits on departure and stores its unscaled amount");}
    {const auto make=[](){auto city=std::make_unique<OriginalCombinedState>();city->process.partnerEventHypotheses=true;
        city->process.diplomacyShortRoutes.emplace().at(5)=3;city->scenarioMessages.emplace();
        city->buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& c=*city->buildingContext;
        c.trade.emplace();c.statistics.emplace();c.statistics->currentFaction=0;c.month=9;c.elapsedYears=-213;c.scenarioStartYears=-221;
        auto& p=c.trade->partners[5];p.alive=1;p.enabled=1;p.kind=2;p.faction=5;return city;};
     OriginalFigure f;f.type=44;f.faction=0;f.linkedBuilding=4;f.emissaryPayload[0]=5;
     const auto completed=[](std::array<uint8_t,268>& r,int month,int eventYear,uint32_t flags=0x104,uint8_t type=40){
         std::fill(r.begin(),r.end(),0);r[2]=type;r[3]=uint8_t(month);
         r[20]=uint8_t(eventYear);r[21]=uint8_t(eventYear>>8);
         for(unsigned n=0;n<4;++n)r[40+n]=uint8_t(flags>>(8*n));r[46]=2;};
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],1,6);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==1,"491E70 reuses an eligible completed record in place");
      const auto& r=m.records[0];
      need(detail::u32(r.data()+40)==0x100&&r[0]==0&&r[1]==0&&r[2]==40&&r[3]==9&&
           detail::i16(r.data()+46)==2&&detail::i16(r.data()+58)==0&&detail::i16(r.data()+60)==5&&
           detail::i16(r.data()+36)==-1&&!r[50],"reused record is reset and filled like a fresh event");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],9,8);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==2&&detail::i16(m.records[1].data())==1,
           "records younger than twelve days append instead of reusing");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],1,6);m.records[0][50]=1;
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==2,"a consumed record is not reused");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],1,6,0x100);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==2,"an uncompleted record is not reused");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],1,6,0x104,2);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==2,"a type-2 record waits for its slot registry");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=1;completed(m.records[0],1,6,0x20104);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==2,"0x20000 records keep their unmodelled gate");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=140;for(unsigned n=0;n<140;++n)completed(m.records[n],9,8);
      need(!originalCombinedDiplomacyDeparture(*city,f)&&m.count==140,"a full pool without a reuse candidate refuses atomically");}
     {auto city=make();auto& m=*city->scenarioMessages;m.count=140;for(unsigned n=0;n<140;++n)completed(m.records[n],9,8);
      m.records[7]=m.records[0];completed(m.records[7],1,6);
      need(originalCombinedDiplomacyDeparture(*city,f)&&m.count==140&&detail::i16(m.records[7].data())==7,
           "a full pool still reuses its first eligible record");}
    }
    criminalUpdateTest();
    {SG3Archive group;group.version=214;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);group.bitmaps.emplace_back();
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> archives{{40,&group}};
        OriginalFigureUpdateContext c;c.cropBase=0;c.activeSide=228;c.terrain.assign(51984,0);c.buildingOwners.assign(51984,0);
        c.roadNetworks.assign(51984,0);c.cellHeads.assign(51984,0);c.buildings.emplace();c.buildings->emplace(8,OriginalFigureBuildingLink{});
        c.tradeBridge.emplace();c.tradeBridge->currentFaction=1;c.models[43][15]=2;
        OriginalFigure e;e.slot=7;e.type=43;e.alive=1;e.action=6;e.counter=98;e.owner=8;e.faction=1;
        e.x=e.y=10;e.subX=e.subY=200;e.cell=2290;c.figures.emplace(7,e);c.cellHeads[e.cell]=7;
        auto wait=originalFigureFirstUpdate(e,archives,&c);
        need(wait.state&&wait.state->counter==99&&wait.state->hidden&&wait.state->action==6,"outgoing diplomat waits until counter 100");
        c.terrain[2291]=0x40;c.roadNetworks[2291]=1;e=*wait.state;c.figures[7]=e;
        auto road=originalFigureFirstUpdate(e,archives,&c);
        need(road.state&&road.state->action==7&&road.state->destinationX==11&&road.state->destinationY==10,
             "outgoing diplomat selects a road after waiting");
        c.figures[7]=*road.state;auto walking=originalFigureFirstUpdate(*road.state,archives,&c);
        need(walking.state&&walking.state->action==7&&walking.state->subX==201,"outgoing diplomat walks toward the selected road");
        e=*road.state;e.x=11;e.subX=220;e.cell=2291;e.freeRemainingX=e.freeRemainingY=0;
        c.cellHeads[2290]=0;c.cellHeads[2291]=7;c.figures[7]=e;c.migrationRoadEndpoints=std::array<int16_t,4>{3,4,5,6};
        auto departure=originalFigureFirstUpdate(e,archives,&c);
        need(departure.state&&departure.state->action==8&&departure.state->destinationX==3&&departure.state->destinationY==4,
             "outgoing diplomat starts toward the city exit");
        need(!originalFigureFirstUpdate(*departure.state,archives,&c).state,"empire travel remains a strict boundary");}
    stoneMasonLifecycleTest();
    canalMaterialBalanceLoadTest();
    // Explicit independent frame-major truth tables: 0x5CFDF0 uses metadata
    // count at+20 as direction stride, not frames-per-direction.
    const uint32_t truth[3][8]={{201,202,203,204,205,206,207,208},{209,210,211,212,213,214,215,216},{217,218,219,220,221,222,223,224}};
    for(unsigned f=0;f<3;++f)for(unsigned d=0;d<8;++d)
        need(originalFigureFrameIndex(201,3,8,f,d)==truth[f][d],"frame-major direction-interleaved index truth table");
    need(!originalFigureFrameIndex(201,3,8,3,0)&&!originalFigureFrameIndex(201,3,8,0,8)&&
        !originalFigureFrameIndex(UINT32_MAX,3,8,0,0),"index domain/overflow refusals");
    OriginalFigure f;f.type=11;f.progress=0;
    const int expected[8][2]={{2,-1},{4,0},{2,1},{0,2},{-2,1},{-4,0},{-2,-1},{0,-2}};
    for(unsigned d=0;d<8;++d){f.direction=d;
        need(originalFigureSubcell(f)==std::make_pair(expected[d][0],expected[d][1]),"eight direction progress0 position truth table");
        f.progress=9;need(originalFigureSubcell(f)==std::make_pair(10*expected[d][0],10*expected[d][1]),"last positive step");
        f.progress=10;need(originalFigureSubcell(f)==std::make_pair(-9*expected[d][0],-9*expected[d][1]),"cell transition wraps signed subcell");
        f.progress=20;need(originalFigureSubcell(f)==std::make_pair(0,0),"stationary progress20");f.progress=0;
    }
    f.direction=8;f.previousDirection=6;need(originalFigureSubcell(f)==std::make_pair(-2,-1),"stationary direction uses previous direction");
    f.progress=21;need(!originalFigureSubcell(f),"table bounds refusal");
    f.freeMovement=1;f.subX=47;f.subY=62;f.raise=3;
    need(originalFigureSubcell(f)==std::make_pair(10,6),"free movement modulo20 projected from independent (7,2) example");
    f.subX=-1;need(!originalFigureSubcell(f),"negative modulo table address refused");
    {auto effect=f;effect.type=1;effect.effectKind=13;effect.effectFlags=0x24;effect.alive=1;
        effect.subX=47;effect.subY=62;effect.raise=31;effect.height=4;effect.extraX=-6;effect.extraY=9;
        need(originalFigureSubcell(effect)==std::make_pair(4,-17)&&originalFigureDepthScore(effect)==9,
            "kind13 free placement includes signed extras and both heights while depth ignores all visual offsets");
        effect.action=4;need(originalFigureDepthScore(effect)==-100,"kind13 death depth uses the same minus100 gate");}
    // Literal source wire offsets, decoy values in adjacent enum bytes.
    std::vector<uint8_t> bytes{1,0,1,0,0,0,255,255,0,0,6,0,'F','i','g','u','r','e',7,0};
    std::array<uint8_t,408> raw{};raw[18]=11;raw[22]=1;raw[5]=7;raw[25]=3;raw[26]=6;raw[64]=17;raw[65]=9;
    raw[8]=0x34;raw[9]=0x12;raw[28]=5;raw[30]=6;raw[114]=9;raw[144]=12;raw[122]=3;
    raw[380]=13;raw[381]=2;raw[382]=36;raw[316]=9;
    raw[383]=0xf9;raw[384]=19;raw[386]=0xf8;raw[387]=0xff;raw[388]=3;raw[389]=0xfe;raw[390]=9;raw[132]=6;
    raw[172]=11;raw[176]=12;raw[188]=13;raw[192]=14;raw[204]=199;
    raw[208]=2;raw[212]=1;raw[216]=0xff;raw[217]=raw[218]=raw[219]=0xff;raw[328]=17;raw[128]=5;raw[153]=1;
    raw[66]=3;raw[68]=4;raw[70]=5;raw[368]=2;raw[97]=11;raw[276]=77;raw[400]=19;raw[146]=8;raw[102]=9;
    raw[32]=3;raw[34]=4;raw[52]=7;raw[54]=8;raw[100]=9;raw[104]=10;raw[300]=11;raw[73]=1;
    raw[74]=17;raw[76]=18;raw[78]=1;raw[79]=2;raw[80]=254;raw[81]=5;raw[117]=19;
    raw[86]=20;raw[88]=21;raw[90]=22;raw[92]=23;raw[94]=255;raw[95]=255;raw[96]=2;
    raw[348]=24;raw[350]=25;raw[72]=1;raw[154]=26;raw[156]=27;raw[158]=28;raw[159]=0;raw[112]=37;
    raw[168]=0x78;raw[169]=0x56;raw[170]=0x34;raw[171]=0x12;raw[160]=255;raw[106]=17;
    for(const auto& field:emperor::file_io::research::figure7_fields)
        for(size_t k=0;k<field.bytes;++k)bytes.push_back(std::string(field.helper)=="0x503db0"&&k==1?0xee:raw[field.receiver_offset+k]);
    bytes.push_back(0);
    auto parsed=parseOriginalSavedFigures(bytes,0,bytes.size(),17,0);
    need(parsed.status==OriginalFigureStatus::Complete&&parsed.parsed==1&&parsed.end==bytes.size()&&parsed.live.size()==1,"complete bounded Figure7 wire reuse");
    const auto& p=parsed.live[0];need(p.type==11&&p.frame==7&&p.action==17&&p.progress==9&&p.direction==3&&p.previousDirection==6&&p.image==0x1234&&p.x==5&&p.y==6,"field identities and enum storage width");
    need(p.leaderLink==9&&p.target==12&&p.faction==3,"Figure7 leader, attack target and faction retain distinct cited requests");
    need(p.effectKind==13&&p.effectVariant==2&&p.effectFlags==36&&p.updateOwner==9,"inline effect state and updater gate are retained separately from absent FSA extension");
    need(p.effectX==-7&&p.effectY==19&&p.effectHeight==-8&&p.effectVelocityX==3&&p.effectVelocityY==-2&&
        p.effectVelocityZ==9&&p.effectDraw==6,"inline effect signed fields retain exact Figure7 twenty-byte request offsets");
    need(p.threat==11&&p.threatDistance==12&&p.herdTarget==13&&p.herdDistance==14&&p.idleCounter==199&&
        p.cooldowns==std::array<int32_t,3>{2,1,-1}&&p.linkedBuilding==17&&p.movementMode==5&&p.attackerCount==1,
        "Pheasant dword links, signed cooldowns and idle counter retain separate Figure7 requests");
    need(p.route==3&&p.routeCursor==4&&p.routeLength==5&&p.routePhase==2&&p.speed==11&&p.age==77&&
        p.priorProgress==19&&p.reciprocalTarget==8&&p.follower==9,"route and ordered-pool inputs retain separate Figure7 wire requests");
    need(p.priorX==3&&p.priorY==4&&p.homeX==7&&p.homeY==8&&p.home==9&&p.delivery==10&&p.priorCell==11&&p.water==1,
        "crossing prior coordinates, home/delivery and water byte use separate cited Figure7 reads");
    need(p.roamLimit==17&&p.roamSteps==18&&p.roamState==1&&p.roamTurns==2&&p.roamTurn==254&&p.roamCountdown==5&&p.searchCounter==19&&
        p.roamOriginX==24&&p.roamOriginY==25,"roam counters, origin and search byte retain individual Figure7 receiver requests");
    need(p.freeTargetX==20&&p.freeTargetY==21&&p.freeRemainingX==22&&p.freeRemainingY==23&&p.freeError==-1&&p.freeAxis==2&&
        p.cellMovement==1&&p.attackers==std::array<int16_t,2>{26,27}&&p.combatOpponent==28,
        "free movement error/axis, both attacker slots and 4E5526 +9E combat opponent have distinct signed wire inputs");
    need(p.watchCoverage==37,"watchtower coverage is Figure7 byte112, distinct from building service fields");
    need(p.damage==0x12345678&&p.projectileHits==255&&p.formation==17,
        "combat damage, projectile hit byte and formation read separate Figure7 receiver168/160/106");
    auto bad=bytes;bad.back()=1;need(parseOriginalSavedFigures(bad,0,bad.size(),17,0).status==OriginalFigureStatus::Unsupported,"FSA does not guess a variable extension length");
    bad=bytes;bad.pop_back();need(parseOriginalSavedFigures(bad,0,bad.size(),17,0).status==OriginalFigureStatus::Malformed,"last byte truncation publishes no figures");
    bad=bytes;bad[18]=6;need(parseOriginalSavedFigures(bad,0,bad.size(),17,0).status==OriginalFigureStatus::Unsupported,"unknown Figure version fails closed");
    {auto outgoing=bytes;size_t wire=20;
        for(const auto& field:emperor::file_io::research::figure7_fields){
            if(field.receiver_offset==18)outgoing[wire]=43;
            if(field.receiver_offset==308)outgoing[wire]=5;
            if(field.receiver_offset==312)outgoing[wire]=9;
            wire+=field.bytes;
        }
        const auto parsed=parseOriginalSavedFigures(outgoing,0,outgoing.size(),17,0);
        need(parsed.status==OriginalFigureStatus::Complete&&parsed.slots[0].type==43&&
             parsed.slots[0].emissaryPayload==std::array<uint32_t,2>{5,9},"outgoing diplomat retains its target and argument");}
    {
        auto multiple=bytes;multiple[2]=3;multiple.insert(multiple.end(),{17,128});multiple.insert(multiple.end(),bytes.begin()+18,bytes.end());multiple.insert(multiple.end(),{18,0});
        const auto read=parseOriginalSavedFigures(multiple,0,multiple.size(),17,0);
        need(read.status==OriginalFigureStatus::Complete&&read.live.size()==3&&read.live[2].slot==2&&read.end==multiple.size(),"carried archive class17, object18 and tag-only reference preserve list slots");
        auto extended=multiple;extended.erase(extended.begin()+bytes.size(),extended.begin()+bytes.size()+2);
        extended.insert(extended.begin()+bytes.size(),{255,127,17,0,0,128});
        need(parseOriginalSavedFigures(extended,0,extended.size(),17,0).status==OriginalFigureStatus::Complete,"extended class-reference tag preserves archive identity");
        auto invalidExtended=bytes;invalidExtended[2]=2;invalidExtended.insert(invalidExtended.end(),{255,127,255,255,0,0});
        need(parseOriginalSavedFigures(invalidExtended,0,invalidExtended.size(),17,0).status==OriginalFigureStatus::Malformed,"extended object65535 cannot become a class declaration");
        multiple[bytes.size()]=16;
        need(parseOriginalSavedFigures(multiple,0,multiple.size(),17,0).status==OriginalFigureStatus::Malformed,"class references cannot resolve to opaque preceding archive entries");
        auto pheasant=bytes;pheasant[10]=12;pheasant.erase(pheasant.begin()+12,pheasant.begin()+18);
        const std::string name="cPheasantFig";pheasant[10]=name.size();pheasant.insert(pheasant.begin()+12,name.begin(),name.end());
        pheasant.insert(pheasant.begin()+12+name.size(),{2,0});
        need(parseOriginalSavedFigures(pheasant,0,pheasant.size(),17,0).status==OriginalFigureStatus::Complete,"Pheasant own2 precedes Figure7");
        auto emissary=pheasant;const std::string other="cEmissaryDude";
        emissary.erase(emissary.begin()+12,emissary.begin()+12+name.size());emissary.insert(emissary.begin()+12,other.begin(),other.end());emissary[10]=other.size();
        size_t wire=12+other.size()+4;
        for(const auto& field:emperor::file_io::research::figure7_fields){
            if(field.receiver_offset==308)emissary[wire]=5;
            if(field.receiver_offset==312)emissary[wire]=9;
            wire+=field.bytes;
        }
        emissary.insert(emissary.end(),{3,0,0,0,'a','b',0});
        const auto readEmissary=parseOriginalSavedFigures(emissary,0,emissary.size(),17,0);
        need(readEmissary.status==OriginalFigureStatus::Complete&&readEmissary.end==emissary.size(),"Emissary own2 consumes bounded trailing string bytes");
        need(readEmissary.slots[0].emissaryPayload==std::array<uint32_t,2>{5,9},"Emissary Figure7 retains target and argument");
        emissary.pop_back();need(parseOriginalSavedFigures(emissary,0,emissary.size(),17,0).status==OriginalFigureStatus::Malformed,"Emissary variable tail truncation publishes no prefix");
    }
    OriginalSceneDepth base{5,2,0,0},object1{5,2,1,0},animation{5,2,2,0},figure{5,2,3,0},object2{5,2,4,0},next{5,3,0,0};
    need(base<object1&&object1<animation&&animation<figure&&figure<object2&&object2<next,"city cell phase order: surface, mode1, animation, figure, mode2, next cell");
    // Opaque authored rectangles make selected record, signed offsets, scale and
    // occlusion observable as pixels rather than implementation-mirroring keys.
    const auto work=std::filesystem::temp_directory_path()/("emperor-figure-pixels-"+std::to_string(getpid()));
    std::filesystem::create_directories(work);const auto file=work/"authored.555";
    std::vector<uint8_t> payload;SG3Archive archive;archive.version=214;archive.numImages=2;archive.sprites.resize(2);
    archive.imageIndex[0]=1;archive.bitmaps.push_back({"AuthoredFigures"});
    for(unsigned id=0;id<2;++id){auto& s=archive.sprites[id];s.width=30;s.height=40;s.type=256;s.offset=payload.size();s.animationOffsetX=10;s.animationOffsetY=45;
        for(unsigned y=0;y<40;++y){payload.push_back(30);for(unsigned x=0;x<30;++x){payload.push_back(id?0x1f:0);payload.push_back(id?0:0xfc);}}
        s.length=payload.size()-s.offset;
    }
    {std::ofstream output(file,std::ios::binary);output.write(reinterpret_cast<const char*>(payload.data()),payload.size());need(bool(output),"authored pixels written in temp only");}
    OriginalMapTerrain terrain;terrain.activeSide=84;terrain.flags.assign(51984,0x80000);
    for(unsigned y=72;y<156;++y)for(unsigned x=72;x<156;++x)terrain.flags[y*228+x]=0;
    OriginalBuildingProfile buildings;buildings.status=OriginalBuildingStatus::Complete;
    auto scene=composeOriginalBuildingScene(terrain,buildings,archive);
    OriginalFigure one;one.type=11;one.alive=1;one.image=38u<<14;one.x=0;one.y=0;one.cell=72*229;one.progress=20;one.slot=4;
    OriginalFigureProfile figures;figures.status=OriginalFigureStatus::Complete;figures.live={one};
    figures.cellHeads.assign(51984,0);figures.cellHeads[one.cell]=one.slot;
    const std::map<uint32_t,const SG3Archive*> refs{{38,&archive}};
    {
        // Independent authored group: T(4C15)=physical1-1, 12x8. The
        // selected physical72 is frame8,direction7; saved image is a decoy.
        auto group=archive;group.sprites.resize(100);group.numImages=100;
        for(unsigned i=0;i<21;++i)group.imageIndex[i]=1;
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> supplied{{38,&group}};
        auto input=one;input.frame=8;input.direction=7;input.image=123;
        const auto chosen=figureImage(originalFigureImageInputs(input),supplied);
        need(chosen.status==OriginalFigureImageStatus::Selected&&chosen.code==0x4c15&&chosen.image==((38u<<14)+71),"forward type11 subtype0 selects code4C15 from non-image phase");
        input.image=0;input.secondaryImage=UINT32_MAX;
        need(figureImage(originalFigureImageInputs(input),supplied).image==chosen.image,"forward selector cannot consume either saved image word");
        auto forwardFigures=figures;forwardFigures.live={input};forwardFigures.live[0].secondaryImage=0;
        forwardFigures.cellHeads.assign(51984,0);forwardFigures.cellHeads[input.cell]=input.slot;
        input.image=123;forwardFigures.live[0].image=123;
        auto composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,forwardFigures,supplied,0,OriginalFigureRenderSource::Forward);
        // The authored target record needs valid geometry to exercise binding.
        group.sprites[71]=archive.sprites[0];
        installOriginalFigureOverlays(composed,terrain,forwardFigures,supplied,0,OriginalFigureRenderSource::Forward);
        need(composed.figurePlaced==1&&composed.overlays[0].physicalId==72,"explicit forward scene binds reconstructed primary despite saved-image decoy");
        input.type=76;input.runtimeClass=OriginalFigureClass::Pheasant;input.action=31;input.frame=255;
        for(unsigned i=0;i<45;++i)group.imageIndex[i]=1;
        need(figureImage(originalFigureImageInputs(input),supplied).image==((38u<<14)+95),"5CFDF0 clamps high frame after action31 selects Pheasant entry3");
        input.action=33;
        need(figureImage(originalFigureImageInputs(input),supplied,0x100).code==0x4c2c,
            "Pheasant entry0 actions33/34 bypass terrain substitution just like action5");
        input.type=45;input.action=9;input.frame=8;input.runtimeClass=OriginalFigureClass::Emissary;
        const auto emissaryImage=figureImage(originalFigureImageInputs(input),supplied);
        need(emissaryImage.status==OriginalFigureImageStatus::Selected&&emissaryImage.code==0x4c17&&emissaryImage.image==((38u<<14)+71),
            "serialized Emissary virtual updater overrides semantic type table");
        {auto struck=input;struck.type=44;struck.action=4;struck.alive=2;struck.counter=3;struck.faction=0;
         OriginalFigureUpdateContext ctx;ctx.figures[struck.slot]=struck;ctx.tradeBridge.emplace();ctx.tradeBridge->currentFaction=0;
         const auto pass=originalFigureFirstUpdate(struck,supplied,&ctx);
         const auto base=originalFigureImageGroup(0x4c18,supplied);
         need(base&&pass.state&&pass.state->alive==2&&pass.state->counter==4&&
              pass.state->image==base->first+std::min(4,int(base->second->animationSpriteCount)-1)&&!pass.diplomacyDeparture,
              "struck envoy draws the linear death frame and creates no departure event");}
        input.type=30;input.runtimeClass=OriginalFigureClass::Figure;
        need(figureImage(originalFigureImageInputs(input),supplied).status==OriginalFigureImageStatus::OwnerState,"building virtual selector is refused without owner trace");
        input.type=11;group.imageIndex[3]=0;
        need(figureImage(originalFigureImageInputs(input),supplied).status==OriginalFigureImageStatus::MissingGroup,"sparse lookup compaction cannot silently choose another group");
    }
    {
        auto group=archive;group.numImages=100;group.sprites.resize(100);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=24;group.sprites[0].animationDirections=1;
        const std::map<uint32_t,const SG3Archive*> supplied{{14,&group},{38,&group}};
        OriginalFigure effect=one;effect.type=1;effect.image=0;effect.effectKind=13;effect.effectFlags=36;effect.frame=14;
        const auto first=originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied);
        need(first.status==OriginalFigureImageStatus::Selected&&first.code==0x1c0f&&first.image==((14u<<14)+5),
            "first-tick kind13 increments saved14 to15 then divides by3, independently of saved image");
        effect.x=2;effect.y=3;effect.subX=999;effect.subY=-999;effect.effectX=19;effect.effectY=22;
        effect.effectVelocityX=-3;effect.effectVelocityY=2;effect.effectHeight=16;effect.effectVelocityZ=-1;effect.hidden=1;
        const auto updated=originalFigureFirstUpdate(effect,supplied);
        need(updated.state&&updated.state->subX==32&&updated.state->subY==48&&updated.state->raise==31&&
            updated.state->effectX==16&&updated.state->effectY==24&&updated.state->effectHeight==15&&
            updated.state->frame==15&&updated.state->image==first.image&&updated.state->secondaryImage==0&&
            updated.state->hidden==0&&updated.state->effectDraw==1&&updated.state->action==effect.action&&
            updated.state->direction==effect.direction&&updated.state->counter==effect.counter&&updated.state->cell==effect.cell,
            "kind13 full bounded update moves inline coordinates before height, frame and image writes");
        effect.image=1234;effect.secondaryImage=5678;
        need(originalFigureFirstUpdate(effect,supplied).state->image==updated.state->image&&effect.subX==999&&effect.hidden==1,
            "explicit first update ignores saved image words and preserves the saved snapshot");
        effect.effectHeight=32767;effect.effectVelocityZ=1;
        need(originalFigureFirstUpdate(effect,supplied).state->effectHeight==0,"effect height wraps as i16 BEFORE negative ground clamp");
        effect.effectHeight=0;effect.effectVelocityZ=0;effect.effectX=-7;effect.effectVelocityX=0;
        need(originalFigureFirstUpdate(effect,supplied).state->subX==30,"signed effect division truncates toward zero");
        effect.effectX=119;effect.effectVelocityX=1;
        need(!originalFigureFirstUpdate(effect,supplied).state&&
            originalFigureFirstUpdate(effect,supplied).status==OriginalFigureUpdateStatus::CellListMutation,
            "crossing a cell refuses unimplemented unlink/relink effects");
        effect.frame=71;
        need(originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied).image==(14u<<14),"kind13 first tick wraps at three times SG frame count");
        effect.frame=255;
        need(originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied).image==(14u<<14),"effect counter first wraps as an unsigned byte");
        effect.effectKind=12;
        need(originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied).status==OriginalFigureImageStatus::ExternalState,"linked owner effects do not inherit kind13 first-tick prediction");
        effect.effectKind=13;effect.frame=14;
        effect.updateOwner=1;
        need(originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied).status==OriginalFigureImageStatus::ExternalState,"a nonzero saved update owner skips virtual update, not a guessed first-tick frame");
        effect.updateOwner=0;
        effect.image=0;effect.secondaryImage=0;effect.hidden=0;
        auto zeroFigures=figures;zeroFigures.live={effect};
        auto zeroScene=scene;installOriginalFigureOverlays(zeroScene,terrain,zeroFigures,supplied,0,OriginalFigureRenderSource::Forward);
        need(zeroScene.figurePlaced==0&&zeroScene.figureZeroResolved==1&&zeroScene.figureFirstTickImages.at(effect.slot).image==first.image,
            "a selected first-tick effect remains absent in forward tick-0 overlays");
        effect.type=76;effect.runtimeClass=OriginalFigureClass::Pheasant;effect.action=19;
        need(originalFigureImageClearedAtLoad(originalFigureImageInputs(effect))&&
            originalFigureFirstTickImage(originalFigureImageInputs(effect),supplied).status==OriginalFigureImageStatus::ExternalState,
            "Pheasant action19 load image is cleared but first tick requires actual state transitions");
    }
    {
        OriginalFigureProfile saved;saved.status=OriginalFigureStatus::Complete;saved.declared=saved.parsed=2000;
        auto nonzero=one;nonzero.type=19;nonzero.secondaryImage=(38u<<14)|1;nonzero.frame=17;nonzero.hidden=1;
        auto zero=one;zero.type=76;zero.runtimeClass=OriginalFigureClass::Pheasant;zero.slot=7;zero.image=0;
        auto unknown=one;unknown.type=11;unknown.slot=8;
        saved.live={unknown,zero,nonzero};const auto step=originalFigurePostLoadStep(saved);
        need(step.accepted&&step.computed==2&&step.blocked==1&&step.figures.begin()->first==4,
            "explicit post-load image step accounts for every live slot in ascending pool order");
        need(step.figures.at(nonzero.slot).images==std::make_pair(0u,0u)&&step.figures.at(nonzero.slot).callbackVA==0x4d6cf0,
            "post-load callback clears BOTH nonzero image words even for hidden figures");
        need(step.figures.at(zero.slot).images==std::make_pair(0u,0u),"post-load zero stays zero before any first update");
        need(!step.figures.at(unknown.slot).images&&step.figures.at(unknown.slot).status==OriginalFigurePostLoadStatus::MissingGroup&&
            step.figures.at(unknown.slot).callbackVA==0x4d6d30,"type11 callback requires supplied SG group rather than retaining a snapshot");
        auto group=archive;group.numImages=200;group.sprites.resize(200);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.imageIndex[20]=101;
        const std::map<uint32_t,const SG3Archive*> supplied{{38,&group}};
        {
            OriginalFigure worker;worker.alive=1;worker.type=10;worker.subtype=102;worker.action=12;
            worker.slot=20;worker.delivery=1;worker.x=46;worker.y=67;
            OriginalFigureUpdateContext c;c.buildings.emplace();
            c.canalWaitingParts=std::vector<size_t>{1,2,3};c.canalAssignedJobs=std::map<size_t,size_t>{{1,20}};
            for(size_t slot:*c.canalWaitingParts){auto& part=(*c.buildings)[slot];part.type=83;part.alive=1;part.canalConstruction.emplace();}
            c.buildings->at(1).x=20;c.buildings->at(1).y=68;
            c.buildings->at(2).x=44;c.buildings->at(2).y=68;
            c.buildings->at(3).x=48;c.buildings->at(3).y=68;
            const auto selected=originalCanalArrivalSelection(worker,c);
            need(selected&&selected->assignedJob==1&&selected->part==2&&selected->x==44&&selected->y==68,
                 "canal arrival selects the closest job, preserving ordered ties and the dispatch job");
            {auto stageOne=c;for(auto& part:*stageOne.buildings)part.second.canalConstruction->phase=1;
                const auto secondStage=originalCanalArrivalSelection(worker,stageOne);
                need(secondStage&&secondStage->assignedJob==1&&secondStage->part==2,
                     "phase-one worker selects from the current-phase job list");
                stageOne.buildings->at(2).canalConstruction->phase=2;
                need(!originalCanalArrivalSelection(worker,stageOne),"completed phase-two parts cannot remain in the phase-one queue");}
            {auto retired=c;retired.canalAssignedJobs->emplace(3,21);OriginalFigure old;old.slot=21;
                retired.figures.emplace(21,old);retired.freeSlots.push_back(21);
                need(originalCanalRemoveSelectedJob(retired,3,1)&&retired.canalAssignedJobs->count(1)==1&&
                     !retired.canalAssignedJobs->count(3)&&retired.canalWaitingParts==std::vector<size_t>({1,2}),
                     "removing a selected job also removes only its fully recycled association");
                auto reused=c;reused.canalAssignedJobs->emplace(3,21);old.alive=1;old.type=42;reused.figures.emplace(21,old);
                need(!originalCanalRemoveSelectedJob(reused,3,1)&&reused.canalWaitingParts->size()==3&&reused.canalAssignedJobs->size()==2,
                     "a reused figure refuses selected-job removal without writes");
                auto live=c;live.canalAssignedJobs->emplace(3,21);old.type=10;old.subtype=102;live.figures.emplace(21,old);
                need(originalCanalRemoveSelectedJob(live,3,1)&&live.canalAssignedJobs->at(3)==21,
                     "a separate live worker keeps its independent association");}
            {auto separate=c;separate.canalTravelJobs=std::map<size_t,size_t>{{20,1},{21,2}};
                separate.canalActiveJobs=std::map<size_t,size_t>{};
                need(originalCanalArrivalSelection(worker,separate)->part==2,"+60 selection is independent of stored +50 figure fields");
                separate.canalWaitingParts=std::vector<size_t>{1,3};separate.canalAssignedJobs->erase(2);
                separate.canalTravelJobs->erase(20);separate.canalActiveJobs->emplace(20,2);
                auto peer=worker;peer.slot=21;peer.delivery=2;
                const auto next=originalCanalArrivalSelection(peer,separate);
                need(next&&next->assignedJob==2&&next->part==3,"another worker keeps its copied +60 job after that part leaves +50");}
            c.canalAssignedJobs->emplace(3,21);
            auto other=worker;other.slot=21;other.delivery=3;c.figures.emplace(other.slot,other);
            const auto two=originalCanalArrivalSelection(worker,c);
            need(two && two->assignedJob==1 && two->part==2 && c.canalAssignedJobs->at(3)==21,
                 "two approaching laborers retain both dispatch links and select by ordered distance");
            c.figures.at(21).action=13;
            need(!originalCanalArrivalSelection(worker,c),"an unsupported second-worker state remains unbound");
            c.canalWaitingParts=std::vector<size_t>{1,3};c.buildings->at(2).canalPartWorker=0;
            auto& travelingPeer=c.figures.at(21);travelingPeer.delivery=2;travelingPeer.route=2;
            travelingPeer.destinationX=44;travelingPeer.destinationY=68;c.services.emplace();c.services->routeOwners[2]=21;
            need(originalCanalArrivalSelection(worker,c).has_value(),
                 "an associated worker may travel to a separately selected, removed part");
            c.services->routeOwners[2]=20;
            need(!originalCanalArrivalSelection(worker,c),"the peer must own its part route");
            c.services->routeOwners[2]=21;
            c.figures.at(21).action=14;c.figures.at(21).delivery=2;
            c.buildings->at(2).canalPartWorker=21;c.canalWaitingParts=std::vector<size_t>{1,3};
            const auto workingPeer=originalCanalArrivalSelection(worker,c);
            need(workingPeer && workingPeer->assignedJob==1 && workingPeer->part==3 &&
                 c.buildings->at(2).canalPartWorker==21 && c.canalAssignedJobs->at(3)==21,
                 "an active part remains claimed and the next arriving worker selects from waiting parts");
            c.buildings->at(2).canalPartWorker=20;
            need(!originalCanalArrivalSelection(worker,c),"a mismatched active claim withholds selection");
            c.figures.at(21).owner=worker.owner=30;c.figures.at(21).action=15;c.figures.at(21).delivery=1;
            c.canalCompletionRoots[21]=1;
            need(originalCanalArrivalSelection(worker,c).has_value(),
                 "an associated worker returning to the monument root does not block arrival selection");
            c.canalCompletionRoots[21]=3;
            need(!originalCanalArrivalSelection(worker,c),"a peer must return to its job's monument root");
            c.figures.at(21).action=16;c.figures.at(21).delivery=30;
            (*c.buildings)[30].type=233;
            need(originalCanalArrivalSelection(worker,c).has_value(),
                 "an associated worker returning to the same camp does not block arrival selection");
            c.figures.at(21).delivery=29;
            need(!originalCanalArrivalSelection(worker,c),"a returning peer must target its own camp");
            c.figures.at(21).delivery=30;c.canalWaitingParts=std::vector<size_t>{1,2,3};
            auto third=worker;third.slot=22;third.delivery=2;c.figures[22]=third;c.canalAssignedJobs->emplace(2,22);
            need(originalCanalArrivalSelection(worker,c).has_value(),
                 "arrival accepts three distinct ordered job links with a returning peer");
            c.canalAssignedJobs->at(2)=21;
            need(!originalCanalArrivalSelection(worker,c),"other job links may not alias the same worker");
            c.canalAssignedJobs->erase(2);c.figures.erase(22);c.canalWaitingParts=std::vector<size_t>{1,3};
            c.figures.at(21)=OriginalFigure{};c.figures.at(21).slot=21;c.freeSlots={21};
            const auto recycledPeer=originalCanalArrivalSelection(worker,c);
            need(recycledPeer && recycledPeer->assignedJob==1 && recycledPeer->part==3 &&
                 c.canalAssignedJobs->at(3)==21 && c.freeSlots==std::vector<size_t>{21},
                 "a retained unrelated association to a recycled slot does not alter the arriving worker's selection");
            c.freeSlots.clear();need(!originalCanalArrivalSelection(worker,c),"an unproven free-slot state remains refused");
            c.freeSlots={21};c.figures.at(21).alive=1;c.figures.at(21).type=11;
            need(!originalCanalArrivalSelection(worker,c),"a reused slot remains refused");
            c.figures.at(21)=other;c.freeSlots.clear();
            c.figures.at(21).action=12;c.figures.at(21).delivery=3;c.canalAssignedJobs->at(3)=20;
            need(!originalCanalArrivalSelection(worker,c),"duplicate worker assignments remain unbound");
        }
        {
            auto worker=one;worker.type=10;worker.subtype=102;worker.action=13;worker.owner=3;worker.delivery=8;
            worker.route=1;worker.progress=9;worker.direction=2;worker.x=4;worker.y=4;
            worker.cell=916;worker.destinationX=5;worker.destinationY=4;worker.frame=2;
            auto ctx=std::make_unique<OriginalFigureUpdateContext>();ctx->figures[worker.slot]=worker;ctx->cropBase=0;
            ctx->modelSpeeds[10]=6;ctx->models[10][15]=24;ctx->terrain.assign(51984,0);ctx->cellHeads.assign(51984,0);
            ctx->cellHeads[worker.cell]=worker.slot;ctx->buildings.emplace();
            auto& camp=ctx->buildings->operator[](3);camp.type=233;camp.alive=1;
            auto& part=ctx->buildings->operator[](8);part.type=83;part.alive=1;part.canalPartWorker=0;
            const auto arrived=originalFigureFirstUpdate(worker,supplied,ctx.get());
            need(arrived.state&&arrived.state->action==14&&arrived.state->x==5&&arrived.state->frame==3&&
                arrived.state->roamLimit==2304&&arrived.buildings&&arrived.buildings->at(8).canalPartWorker==int(worker.slot)&&
                part.canalPartWorker==0,"the arriving canal laborer claims its part and selects the work animation");
            {auto blocked=*ctx;auto traveling=worker;const size_t crop=((228-20)/2)*229;
                traveling.movementMode=19;traveling.progress=19;traveling.route=1;traveling.routeLength=2;
                traveling.routeCursor=0;traveling.previousDirection=2;traveling.destinationX=9;
                traveling.cell=uint32_t(crop+4+4*228);blocked.activeSide=20;blocked.cropBase=uint32_t(crop);
                blocked.figures[traveling.slot]=traveling;blocked.cellHeads.assign(51984,0);
                blocked.cellHeads[traveling.cell]=uint16_t(traveling.slot);blocked.terrain.assign(51984,0);
                blocked.movementMasks.assign(51984,0x10);blocked.buildingOwners.assign(51984,0);
                blocked.services.emplace().directions.assign(500000,255);
                blocked.services->routeOwners[1]=int(traveling.slot);blocked.services->directions[500]=2;
                blocked.terrain[traveling.cell+1]=0x100;
                const size_t guildCell=crop+1+228;blocked.terrain[guildCell]=8;blocked.buildingOwners[guildCell]=7;
                blocked.buildings->operator[](7).type=235;blocked.canalActiveJobs=std::map<size_t,size_t>{{traveling.slot,8}};
                const auto stopped=originalFigureFirstUpdate(traveling,supplied,&blocked);
                need(stopped.state&&stopped.state->direction==9&&stopped.state->route==1&&stopped.state->routeCursor==0&&
                     stopped.services&&stopped.services->routeOwners[1]==int(traveling.slot)&&stopped.canalActiveJobs&&
                     stopped.canalActiveJobs->at(traveling.slot)==8,
                     "a blocked action13 preserves its route and active construction claim through 4D5E50");
            }
            ctx->terrain[917]=0x10000088;ctx->elevation.assign(51984,0);ctx->buildingOwners.assign(51984,0);
            ctx->buildingOwners[917]=8;part.canalConstruction.emplace().crossingHeight=7;
            const auto elevated=originalFigureFirstUpdate(worker,supplied,ctx.get());
            need(elevated.state && elevated.state->state85==19 && elevated.state->height==7 &&
                 elevated.state->cartStyle==7,"crossing a canal part reads its own height before decrementing the transition timer");
            auto working=*arrived.state;
            part.canalPartWorker=int32_t(worker.slot);part.canalConstruction.emplace();
            ctx->canalWorkDuration=10;
            auto workTick=originalFigureFirstUpdate(working,supplied,ctx.get());
            need(workTick.state && workTick.state->hidden && workTick.state->action==14 &&
                 workTick.buildings->at(8).canalConstruction->animationTick==1 &&
                 workTick.buildings->at(8).canalConstruction->workTicks==1,
                 "the assigned phase-zero worker advances both construction counters");
            part.canalConstruction->workTicks=9;
            need(!originalFigureFirstUpdate(working,supplied,ctx.get()).state &&
                 part.canalConstruction->animationTick==0,"phase completion withholds the candidate until the phase change is bound");
            ctx->services.emplace();ctx->services->directions.resize(500000);
            ctx->passability.emplace().cells.assign(51984,0x10);
            ctx->passability->fullMovementMasks=true;
            ctx->routeTerrainClasses=std::vector<uint32_t>(51984,2);
            ctx->canalAssignedJobs=std::map<size_t,size_t>{{8,worker.slot}};
            ctx->canalJobRoads[worker.slot]={6,4};
            ctx->canalCompletionRoots[worker.slot]=3;
            part.canalConstruction->remainingResetFieldsZero=false;
            const auto rejected=originalFigureFirstUpdate(working,supplied,ctx.get());
            need(!rejected.state && part.canalConstruction->phase==0 && part.canalConstruction->workTicks==9 &&
                 part.canalPartWorker==int(worker.slot),"a nonzero unmodeled reset field refuses without publishing phase or worker writes");
            part.canalConstruction->remainingResetFieldsZero=true;
            const auto finished=originalFigureFirstUpdate(working,supplied,ctx.get());
            need(finished.state && finished.state->action==15 && finished.state->delivery==3 && finished.buildings->at(8).canalConstruction->phase==1 &&
                 finished.buildings->at(8).canalPartWorker==0,"zero reset fields admit the phase completion and return route");
            part.canalConstruction->phase=1;
            ctx->canalWorkPhase=1;
            const auto phaseOneFinished=originalFigureFirstUpdate(working,supplied,ctx.get());
            need(phaseOneFinished.state&&phaseOneFinished.state->action==15&&
                 phaseOneFinished.buildings->at(8).canalConstruction->phase==2&&
                 phaseOneFinished.buildings->at(8).canalPartWorker==0,
                 "phase-one canal worker completes into phase two with the same transactional return");
            part.canalConstruction->phase=0;
            ctx->canalWorkPhase=0;
            ctx->canalAssignedJobs=std::map<size_t,size_t>{{8,worker.slot+1},{9,worker.slot+2}};
            const auto independentFinish=originalFigureFirstUpdate(working,supplied,ctx.get());
            need(independentFinish.state && independentFinish.state->action==15 && independentFinish.state->delivery==3 &&
                 independentFinish.buildings->at(8).canalConstruction->phase==1 &&
                 independentFinish.canalAssignedJobs && independentFinish.canalAssignedJobs->at(8)==worker.slot+1 &&
                 independentFinish.canalAssignedJobs->at(9)==worker.slot+2 &&
                 part.canalConstruction->phase==0,
                 "a validated active worker completes without reclaiming its reassigned pending job");
            ctx->canalCompletionRoots.clear();
            need(!originalFigureFirstUpdate(working,supplied,ctx.get()).state && part.canalConstruction->phase==0 &&
                 part.canalConstruction->workTicks==9 && part.canalPartWorker==int(worker.slot),
                 "missing completion authority refuses without publishing the part or worker writes");
            ctx->canalCompletionRoots[worker.slot]=3;
            ctx->canalAssignedJobs=std::map<size_t,size_t>{{8,worker.slot}};
            worker.action=12;part.x=6;part.y=4;part.canalPartWorker=0;
            ctx->canalWaitingParts=std::vector<size_t>{8};
            const auto assigned=originalFigureFirstUpdate(worker,supplied,ctx.get());
            need(assigned.state && assigned.state->action==13 && assigned.state->delivery==8 &&
                 assigned.state->destinationX==6 && assigned.state->destinationY==4 &&
                 assigned.canalWaitingParts && assigned.canalWaitingParts->empty() &&
                 assigned.canalAssignedJobs->at(8)==worker.slot && ctx->canalWaitingParts->size()==1,
                 "the dispatched worker takes a part and publishes queue removal transactionally");
            {auto split=*ctx;split.canalTravelJobs=std::map<size_t,size_t>{{worker.slot,8}};
                split.canalActiveJobs=std::map<size_t,size_t>{};
                const auto moved=originalFigureFirstUpdate(worker,supplied,&split);
                need(moved.state&&moved.state->action==13&&moved.canalWaitingParts&&moved.canalWaitingParts->empty()&&
                     moved.canalAssignedJobs&&moved.canalAssignedJobs->empty()&&moved.canalTravelJobs&&moved.canalTravelJobs->empty()&&
                     moved.canalActiveJobs&&moved.canalActiveJobs->at(worker.slot)==8&&split.canalTravelJobs->at(worker.slot)==8,
                     "+60 arrival atomically removes the selected +50 record and publishes the +70 copy");
                split.canalTravelJobs->clear();split.canalActiveJobs->emplace(worker.slot,8);
                split.buildings->at(8).canalPartWorker=int32_t(worker.slot);
                const auto done=originalFigureFirstUpdate(working,supplied,&split);
                need(done.state&&done.state->action==15&&done.canalActiveJobs&&done.canalActiveJobs->empty()&&
                     split.canalActiveJobs->at(worker.slot)==8,"completion removes the +70 record transactionally");}
            worker.action=16;worker.delivery=worker.owner;
            camp.primaryFigure=int16_t(worker.slot);camp.canalCampWorkers=1;
            const auto returning=originalFigureFirstUpdate(worker,supplied,ctx.get());
            need(returning.state && returning.state->alive==2 && returning.buildings &&
                 returning.buildings->at(3).primaryFigure==0 && returning.buildings->at(3).canalCampWorkers==0 &&
                 camp.primaryFigure==int(worker.slot) && camp.canalCampWorkers==1,
                 "camp arrival clears its active worker transactionally");
            auto retired=*ctx;retired.buildings=returning.buildings;retired.services=returning.services;
            if(returning.cellHeads)retired.cellHeads=*returning.cellHeads;
            auto retireFigure=*returning.state;retired.figures.at(worker.slot)=retireFigure;
            for(const auto& [resource,action]:std::array<std::pair<int,int>,2>{{{100,11},{101,21}}}){
                auto palace=retired;auto laborer=retireFigure;
                laborer.subtype=resource;laborer.action=action;palace.figures.at(worker.slot)=laborer;
                need(originalFigureRemoveArrivedWorker(laborer,palace)&&!laborer.alive&&
                     palace.freeSlots.back()==worker.slot&&palace.buildings->at(3).canalCampWorkers==0,
                     "returning palace laborer recycles its slot after the camp count was released");
            }
            need(originalFigureRemoveArrivedWorker(retireFigure,retired) && !retireFigure.alive &&
                 retired.freeSlots.back()==worker.slot,"the arrived canal worker is recycled from its cell and route");
            part.canalPartWorker.reset();
            worker.action=13;
            need(!originalFigureFirstUpdate(worker,supplied,ctx.get()).state&&ctx->cellHeads[worker.cell]==worker.slot,
                "missing canal part data withholds the arrival and its cell crossing");
            worker.action=12;worker.progress=2;worker.destinationX=9;
            const auto walking=originalFigureFirstUpdate(worker,supplied,ctx.get());
            need(walking.state&&walking.state->action==12&&walking.state->progress==3&&!walking.state->drawClass,
                "a canal laborer advances its approach route before the assignment callback");
        }
        auto input11=originalFigureImageInputs(unknown);input11.frame=2;input11.direction=7;input11.subtype=0;
        need(originalFigurePostLoadImages(8,input11,supplied).images==std::make_pair((38u<<14)+23,0u),
            "type11 callback uses fixed4C13 even with subtype0, frame times8 plus raw direction");
        input11.direction=8;input11.previousDirection=1;
        need(originalFigurePostLoadImages(8,input11,supplied).images->first==(38u<<14)+24,
            "callback raw direction8 does not use fallback or SG direction clamp");
        input11.direction=0;input11.action=4;input11.counter=100;
        need(originalFigurePostLoadImages(8,input11,supplied).images->first==(38u<<14)+11,
            "callback death counter clamps without increment");
        input11.counter=2;
        need(originalFigurePostLoadImages(8,input11,supplied,2).images->first==(38u<<14)+1,
            "callback death direction adds stride1 once when view subtraction is negative");
        need(saved.live[2].image==one.image&&saved.live[2].secondaryImage==((38u<<14)|1)&&saved.live[2].frame==17&&saved.live[2].hidden==1,
            "post-load image projection preserves source image words and non-image saved state");
        auto input=originalFigureImageInputs(one);input.type=19;
        need(!originalFigurePostLoadImages(0,input).images&&!originalFigurePostLoadImages(2000,input).images,
            "post-load callback pool excludes slot0 and slots beyond1999");
        input.alive=0;need(!originalFigurePostLoadImages(4,input).images,"dead slots do not reach live callback pass");
        input.alive=2;need(originalFigurePostLoadImages(4,input).images.has_value(),"post-load live gate is nonzero, not state1 only");
        input.type=10;input.action=13;input.subtype=102;
        const auto laborer=originalFigurePostLoadImages(1982,input);
        need(laborer.callbackVA==0x4d6cf0&&laborer.images==std::make_pair(0u,0u),
            "a live canal laborer clears both image words on load through its table callback");
        input.type=42;input.action=7;
        const auto miner=originalFigurePostLoadImages(1992,input);
        need(miner.callbackVA==0x4d6cf0&&miner.images==std::make_pair(0u,0u),
            "an iron miner clears both image words through the type42 load callback");
        for(unsigned type:{24u,25u}){
            input.alive=1;input.type=type;
            const auto buyer=originalFigurePostLoadImages(type==24?1980:1978,input);
            need(buyer.callbackVA==0x4d6cf0&&buyer.images==std::make_pair(0u,0u),
                "loaded market supplier and companion clear both images before the first update");
        }
        input.type=12;need(!originalFigurePostLoadImages(4,input).images&&
            originalFigurePostLoadImages(4,input).status==OriginalFigurePostLoadStatus::TypeUnspecified,
            "uncited type does not inherit clearing from neighbouring callback entries");
        saved.live.push_back(nonzero);const auto duplicate=originalFigurePostLoadStep(saved);
        need(!duplicate.accepted&&duplicate.figures.empty(),"duplicate pool identities publish no partial post-load step");
        saved.live.pop_back();saved.parsed=1999;
        need(!originalFigurePostLoadStep(saved).accepted,"incomplete parsed pool cannot run a post-load image step");
    }
    {
        OriginalFigureAdmissionInputs timing;timing.now=501;timing.speed=10;
        need(!originalFigureAdmission(timing).admitted,"scheduler speed10 interval500 needs extra2ms");
        timing.now=502;const auto due=originalFigureAdmission(timing);
        need(due.admitted&&due.last==502&&due.limit==10000,"scheduler admits at exact wall-clock threshold");
        need(originalFigureUpdatesBeforeDraw(due,{false})==1&&originalFigureUpdatesBeforeDraw(due,{true,true,false})==3,
            "draw follows one ordinary pass or explicit fast-forward observations");
        need(!originalFigureUpdatesBeforeDraw(due,{true})&&originalFigureUpdatesBeforeDraw(due,std::vector<bool>(10000,true))==10000,
            "missing live fast-forward observation stays unknown; maximum loop is10000");
        timing.paused=true;need(originalFigureUpdatesBeforeDraw(originalFigureAdmission(timing),{})==0,"pause admits zero passes before draw");
        timing.paused=false;timing.mode=7;need(!originalFigureAdmission(timing).admitted,"non-city mode gates admission");
        timing.mode=0x12;need(!originalFigureAdmission(timing).admitted,"special mode requires live ready gate");
        timing.specialModeReady=true;need(originalFigureAdmission(timing).admitted,"special mode ready allows clock admission");
        timing.mode=1;timing.speed=100;timing.now=1;timing.last=0;
        need(!originalFigureAdmission(timing).admitted,"fastest speed still needs2ms");
        timing.now=2;need(originalFigureAdmission(timing).admitted,"fastest threshold2ms includes equality");
        timing.now=0;timing.last=1;need(originalFigureAdmission(timing).admitted,"negative signed clock delta substitutes10000ms");
        timing.now=1;timing.last=UINT32_MAX;need(originalFigureAdmission(timing).admitted,"32-bit clock wrap subtracts modulo before signed test");
        std::array<bool,51> flags{};
        need(originalFigureAdvanceFrame(13,12,4,0,flags)->counter==1,"out-of-range counter resets BEFORE unconditional increment");
        need(originalFigureAdvanceFrame(13,12,4,100,flags)->counter==0,"ineligible frame still resets an out-of-range byte");
        need(originalFigureAdvanceFrame(11,12,4,0,flags)->counter==0,"increment reaching group length resets to zero");
        need(originalFigureAdvanceFrame(255,300,4,0,flags)->counter==0,"frame increment stores one byte even for a longer SG group");
        flags[8]=true;const auto advanced=originalFigureAdvanceFrame(3,12,4,50,flags);
        need(advanced&&advanced->counter==4&&advanced->eligibilityIndex==8,"explicit flag index is100 times SG speed divided by argument");
        need(!originalFigureAdvanceFrame(3,12,255,1,flags)&&!originalFigureAdvanceFrame(3,0,4,0,flags),
            "unsafe speed index or empty SG group refuses frame advance");
        auto refused=one;refused.runtimeClass=OriginalFigureClass::Pheasant;refused.type=76;refused.action=31;
        need(originalFigureFirstUpdate(refused,{}).status==OriginalFigureUpdateStatus::PheasantContext&&
            !originalFigureFirstUpdate(refused,{}).state,"saved Pheasant walk frame does not bypass earlier target predicates");
        refused.runtimeClass=OriginalFigureClass::Figure;refused.type=20;
        need(originalFigureFirstUpdate(refused,{}).status==OriginalFigureUpdateStatus::CartLeaderMovement,
            "cart refuses first update until leader order and movement are computed");
        refused.type=11;need(originalFigureFirstUpdate(refused,{}).status==OriginalFigureUpdateStatus::WorkerOwnerMovement,
            "known type11 load image does not imply a complete owner-dependent first update");
    }
    {
        auto group=archive;group.numImages=256;group.sprites.resize(256);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=20;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> supplied{{38,&group}};
        auto bird=one;bird.type=76;bird.runtimeClass=OriginalFigureClass::Pheasant;bird.action=31;
        bird.frame=19;bird.direction=6;bird.idleCounter=198;bird.hidden=1;bird.freeMovement=1;
        bird.herdTarget=4;bird.herdDistance=99;bird.cooldowns={2,1,-1};bird.threat=80;bird.threatDistance=2;
        bird.projectileDistance=80;bird.projectileStartHeight=0;bird.projectileTargetHeight=2;bird.projectileEndHeight=0;
        auto profile=figures;profile.declared=profile.parsed=2000;profile.live={bird};
        profile.slots.resize(2000);for(size_t n=0;n<2000;++n)profile.slots[n].slot=n;profile.slots[bird.slot]=bird;
        auto context=originalFigureUpdateContext(profile);need(bool(context),"complete saved pool supplies explicit Pheasant context");
        const auto result=originalFigureFirstUpdate(bird,supplied,&*context);
        need(result.state&&result.state->action==31&&result.state->frame==0&&result.state->idleCounter==199&&
            result.state->cooldowns==std::array<int32_t,3>{1,0,-1}&&result.state->hidden==0&&result.state->freeMovement==0&&
            result.state->movementMode==5&&result.state->herdTarget==4&&result.state->herdDistance==99&&
            result.state->threat==0&&result.state->threatDistance==100&&result.state->projectileDistance==0&&
            result.state->projectileStartHeight==0&&result.state->projectileTargetHeight==100&&result.state->projectileEndHeight==0&&
            result.state->image==((38u<<14)+6),
            "Pheasant action31 preserves valid self target, decrements positive cooldowns and advances after idle increment");
        bird.cooldowns={0,INT32_MIN,INT32_MAX};
        need(originalFigureFirstUpdate(bird,supplied,&*context).state->cooldowns==std::array<int32_t,3>{0,INT32_MIN,INT32_MAX-1},
            "Pheasant cooldown zero and negative values are retained while positive signed maximum decrements");
        need(originalFigureStateAfterUpdates(bird,supplied,0,&*context).state->image==0&&
            originalFigureStateAfterUpdates(bird,supplied,1,&*context).state->idleCounter==199&&
            originalFigureStateAfterUpdates(bird,supplied,2,&*context).status==OriginalFigureUpdateStatus::OrderedPoolPass,
            "explicit k0 applies clearing callback; k1 advances state; later Pheasant pool passes refuse");
        group.imageIndex[42]=2;group.sprites[1].animationSpriteCount=12;group.sprites[1].animationDirections=8;
        const auto terrain=originalFigureFirstUpdate(bird,supplied,&*context,0x100);
        need(terrain.state&&terrain.state->frame==1&&terrain.state->image==((38u<<14)+15),
            "Pheasant terrain replacement group is resolved before out-of-range frame reset then increment");
        bird.idleCounter=199;const auto transitioned=originalFigureFirstUpdate(bird,supplied,&*context);
        need(transitioned.state&&transitioned.state->action==30&&transitioned.state->idleCounter==200&&transitioned.state->frame==1&&
            transitioned.state->image==((38u<<14)+15),
            "Pheasant signed idle threshold200 changes action before selecting entry9");
        bird.idleCounter=INT32_MAX;need(originalFigureFirstUpdate(bird,supplied,&*context).state->action==31,
            "Pheasant idle counter wraps as32 bits before signed comparison");
        bird.idleCounter=0;bird.herdTarget=0;bird.threat=0;auto other=bird;other.slot=2;other.x=12;other.y=0;other.action=32;
        auto later=other;later.slot=6;later.x=1;auto inactive=OriginalFigure{};inactive.x=25;
        context->figures={{0,inactive},{2,other},{4,bird},{6,later}};
        const auto search=originalFigureFirstUpdate(bird,supplied,&*context);
        need(search.state&&search.state->herdTarget==0&&search.state->herdDistance==25,
            "Pheasant herd search returns vector ordinal0 then rereads inactive pool0; radius12 admits first candidate");
        context->figures.at(2).x=13;
        need(originalFigureFirstUpdate(bird,supplied,&*context).state->herdTarget==2&&
            originalFigureFirstUpdate(bird,supplied,&*context).state->herdDistance==13,
            "Pheasant herd range13 fails and next vector ordinal2 rereads pool2 rather than candidate slot6");
        context->figures[1]=inactive;context->allocatedSlots.insert(6);context->animalRegistry=std::vector<size_t>{4,6,2};
        const auto creationOrder=originalFigureFirstUpdate(bird,supplied,&*context);
        need(creationOrder.state&&creationOrder.state->herdTarget==1&&creationOrder.state->herdDistance==25,
            "herd search returns the recorded animal-vector ordinal rather than sorted pool order");
        context->animalRegistry=std::vector<size_t>{4,2};
        const auto farther=originalFigureFirstUpdate(bird,supplied,&*context);
        need(farther.state&&farther.state->herdTarget==1&&farther.state->herdDistance==25,
            "herd search retains a nonzero nearest ordinal at distance13 through the full scan");
        context->figures.at(2).x=17;
        need(originalFigureFirstUpdate(bird,supplied,&*context).state->herdDistance==100,
            "herd search excludes candidates beyond distance16");
        context->animalRegistry.reset();need(originalFigureFirstUpdate(bird,supplied,&*context).status==OriginalFigureUpdateStatus::PheasantContext,
            "an unbound animal registry refuses once a new animal exists");context->allocatedSlots.clear();context->figures.erase(1);
        context->figures.at(6).action=4;
        need(originalFigureFirstUpdate(bird,supplied,&*context).state->herdTarget==0&&
            originalFigureFirstUpdate(bird,supplied,&*context).state->herdDistance==100,"dead-action herd member and self cannot satisfy new-target search");
        auto threat=other;threat.type=11;threat.x=3;context->figures[2]=threat;
        need(originalFigureFirstUpdate(bird,supplied,&*context).status==OriginalFigureUpdateStatus::PheasantThreat&&
            !originalFigureFirstUpdate(bird,supplied,&*context).state,"nearby non-animal refuses unresolved combat qualification");
        context->figures.at(2).x=4;
        need(originalFigureFirstUpdate(bird,supplied,&*context).state.has_value(),"outside conservative threat radius does not require combat predicate");
        auto threats=*context;threats.cropBase=10000;threats.cellHeads.assign(51984,0);
        threats.models[76][0]=6;threats.models[72][0]=5;threats.models[72][2]=3;
        auto predator=bird;predator.type=72;predator.alive=1;predator.action=32;predator.slot=2;
        predator.x=bird.x+2;predator.y=bird.y-2;predator.cell=10000+predator.x+228*predator.y;
        threats.figures[2]=predator;threats.cellHeads[predator.cell]=2;
        predator.slot=6;predator.x=bird.x-2;predator.y=bird.y;predator.cell=10000+predator.x+228*predator.y;
        threats.figures[6]=predator;threats.cellHeads[predator.cell]=6;
        auto fleeing=bird;fleeing.action=32;
        const auto flight=originalFigureFirstUpdate(fleeing,supplied,&threats);
        need(flight.state&&flight.state->action==30&&flight.state->threat==2&&flight.state->threatDistance==2&&
            flight.state->projectileDistance==2&&flight.state->progress==fleeing.progress,
            "the first hostile ring link wins and action32 leaves its movement untouched");
        fleeing.target=6;
        const auto targeted=originalFigureFirstUpdate(fleeing,supplied,&threats);
        need(targeted.state&&targeted.state->threat==6,"the existing target is qualified ahead of the ring");
        bird.linkedBuilding=1;need(originalFigureFirstUpdate(bird,supplied,&*context).status==OriginalFigureUpdateStatus::PheasantBuilding,
            "linked building validity is refused before publishing a Pheasant state");
        bird.linkedBuilding=0;bird.action=32;bird.herdTarget=bird.slot;context->figures[bird.slot]=bird;context->modelSpeeds[76]=11;
        need(originalFigureFirstUpdate(bird,supplied,&*context).status==OriginalFigureUpdateStatus::RouteGeneration,"action32 refuses route generation without saved route");
        bird.route=2;bird.routeCursor=3;bird.routeLength=4;bird.progress=7;bird.direction=2;bird.routePhase=2;bird.subX=90;bird.subY=40;
        bird.frame=4;bird.idleCounter=37;const auto walking=originalFigureFirstUpdate(bird,supplied,&*context);
        need(walking.state&&walking.state->action==32&&walking.state->progress==8&&walking.state->subX==91&&walking.state->subY==40&&
            walking.state->routePhase==3&&walking.state->route==2&&walking.state->routeCursor==3&&walking.state->idleCounter==37&&
            walking.state->frame==5,"Pheasant action32 halves model11 to schedule5 before route step then frame advance;idle is retained");
        bird.herdTarget=0;context->figures[bird.slot]=bird;
        const auto solitary=originalFigureFirstUpdate(bird,supplied,&*context);
        need(solitary.state&&solitary.state->herdTarget==0&&solitary.state->action==32&&solitary.state->progress==8,
            "Pheasant with no herd target continues along its route");
        bird.herdTarget=bird.slot;context->figures[bird.slot]=bird;
        bird.routePhase=3;const auto pausedWalk=originalFigureFirstUpdate(bird,supplied,&*context);
        need(pausedWalk.state&&pausedWalk.state->progress==7&&pausedWalk.state->subX==90&&pausedWalk.state->routePhase==0&&pausedWalk.state->frame==5,
            "fractional Pheasant pause still advances animation exactly once");
        bird.action=19;need(originalFigureFirstUpdate(bird,supplied,&*context).status==OriginalFigureUpdateStatus::PheasantDestination,
            "action19 refuses destination RNG and map selection after its known action30 assignment");
        profile.slots[1]=profile.slots[0];need(!originalFigureUpdateContext(profile),"duplicate saved slots cannot supply complete updater context");
    }
    {
        std::string model;
        const char* sections[]={"ALL MODS","ALL UNITTYPES","ALL FIGURES","ALL ENEMIES","ALL HEROES"};
        const unsigned counts[]={5,12,83,42,12};
        for(unsigned section=0;section<5;++section){model+=std::string(sections[section])+"\n";
            for(unsigned row=0;row<counts[section];++row){model+="row,{,";
                for(unsigned field=0;field<18;++field)model+=std::to_string(section==2?(field==0?6:field==8?11:0):0)+",";
                model+="}\n";}}
        const auto speeds=originalFigureModelSpeeds(model);
        need(speeds&&speeds->size()==83&&speeds->at(76)==11,"complete authored model reads speed column8 from sequential figure rows");
        need(!originalFigureModelSpeeds(model.substr(0,model.size()-3))&&!originalFigureModelSpeeds(model+"{,}"),
            "truncated or extra model rows withhold all speeds");
        auto badModel=model;badModel.replace(badModel.find("11,"),3,"2147483648,");
        need(!originalFigureModelSpeeds(badModel),"overflowing signed model value refuses instead of narrowing");
        std::string scaled;
        for(unsigned section=0;section<5;++section){scaled+=std::string(sections[section])+"\n";
            for(unsigned row=0;row<counts[section];++row){scaled+="row,{,";
                for(unsigned field=0;field<18;++field){int value=0;
                    if(section==0&&field==2)value=150;
                    if(section==1&&field==2)value=1;
                    if(section==2&&field==2)value=row==41?66:3;
                    scaled+=std::to_string(value)+",";}scaled+="}\n";}}
        need(originalFigureModels(scaled)->at(40)[2]==INT32_MIN&&originalFigureModels(scaled,4)->at(40)[2]==4&&
            originalFigureModels(scaled,4)->at(41)[2]==99,
            "flagged attack requires saved difficulty and truncates150 percent of3 to4 and66 to99 with divisor100");
    }
    {
        // Independent speed-table examples:3/4,1+3/4,2+3/4 cycles.
        const unsigned schedule5[]={1,1,1,0},schedule11[]={2,2,2,1},schedule17[]={3,3,3,2};
        for(unsigned phase=0;phase<4;++phase){
            need(originalFigureMovementSteps(5,phase)==std::make_pair(schedule5[phase],uint8_t(phase==3?0:phase+1)),"speed5 three moves then one pause");
            need(originalFigureMovementSteps(11,phase).first==schedule11[phase]&&originalFigureMovementSteps(17,phase).first==schedule17[phase],"fractional speed11 and17 retain their phase cycles");
        }
        need(originalFigureMovementSteps(15,0)==std::make_pair(3u,uint8_t(1))&&
            originalFigureMovementSteps(15,1)==std::make_pair(2u,uint8_t(0)),"speed15 performs three then two moves, preserving original phase ordering");
        auto walker=one;walker.route=1;walker.direction=7;walker.progress=8;walker.subX=INT16_MIN;walker.subY=50;
        walker.state85=2;walker.height=5;walker.cartStyle=8;walker.drawClass=1;
        const auto moved=originalFigureFollowRoute(walker,5,0);
        need(moved.state&&moved.state->progress==9&&moved.state->subX==INT16_MAX&&moved.state->subY==49&&
            moved.state->state85==1&&moved.state->height==7&&moved.state->routePhase==1,"route step wraps signed subcoordinates and approaches height twice on flat terrain");
        need(originalFigureFollowRoute(walker,5,0x800000).state->height==6,"elevated terrain permits one height approach");
        walker.progress=9;need(originalFigureFollowRoute(walker,5,0).status==OriginalFigureUpdateStatus::RouteBoundary,"cell crossing refuses without publishing partial progress");
        walker.progress=19;need(originalFigureFollowRoute(walker,5,0).status==OriginalFigureUpdateStatus::RouteBoundary,"segment end refuses owner and next-direction mutations");
        walker.routePhase=3;walker.progress=9;need(originalFigureFollowRoute(walker,5,0).state->progress==9,"zero-step fractional phase avoids a crossing");
        auto paused=walker;paused.route=0;paused.direction=8;paused.routePhase=0;
        const auto skipped=originalFigureFollowRoute(paused,1,0);
        need(skipped.state&&skipped.state->route==0&&skipped.state->direction==8&&skipped.state->routePhase==1,
             "fractional speed pause skips route creation and preserves arrival direction");
        need(!originalFigureFollowRoute(paused,0,0).state,"zero speed still invokes route following and requires its context");
        walker.routePhase=0;walker.progress=2;walker.state85=101;
        need(originalFigureFollowRoute(walker,5,0).status==OriginalFigureUpdateStatus::MovementHeight,
             "canal bridge lookup refuses missing table context");
        walker.state85=1;const auto clear=originalFigureFollowRoute(walker,5,0);
        need(clear.state&&clear.state->state85==0&&clear.state->drawClass==0&&clear.state->hidden==0&&clear.state->height==5,"last height transition clears draw overrides without changing height");
        walker.progress=8;walker.state85=0;walker.subX=50;
        const auto crossing=originalFigureFollowRoute(walker,12,0);
        need(!crossing.state&&crossing.status==OriginalFigureUpdateStatus::RouteBoundary&&walker.progress==8&&walker.subX==50,
            "two-step call reaching a crossing withholds the earlier tentative step atomically");
    }
    {
        auto group=archive;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> refs{{38,&group},{39,&group}};
        OriginalFigureUpdateContext context;context.terrain.assign(51984,0xc0);context.cellHeads.assign(51984,0);context.cropBase=8627;
        auto walker=one;walker.type=11;walker.slot=2;walker.x=5;walker.y=6;walker.cell=10000;walker.progress=9;walker.direction=2;
        walker.route=3;walker.routeLength=2;walker.routeCursor=0;walker.subX=90;walker.subY=120;walker.height=19;walker.state85=100;walker.drawClass=1;
        auto old=walker;old.slot=1;old.next=2;auto other=walker;other.slot=3;other.type=13;other.cell=10001;other.x=6;other.next=0;
        walker.next=0;context.figures={{1,old},{2,walker},{3,other}};context.cellHeads[10000]=1;context.cellHeads[10001]=3;
        context.models[11]={};context.models[11][0]=1;
        const auto blocked=originalFigureFollowRoute(walker,6,0xc0,&context);
        need(!blocked.state&&blocked.status==OriginalFigureUpdateStatus::CellCombat&&context.figures.at(1).next==2&&
            context.cellHeads[10000]==1&&context.figures.at(2).cell==10000,"neighbour combat refusal rolls back unlink, position and bridge writes");
        for(uint8_t type:{69,70,71,72,74}){
            auto wildlife=context;
            auto moving=walker;moving.type=type;moving.action=32;moving.state85=0;moving.drawClass=0;
            auto neighbour=other;neighbour.type=type;neighbour.action=32;
            wildlife.figures.at(2)=moving;wildlife.figures.at(3)=neighbour;
            wildlife.models[type][0]=5;wildlife.models[type][2]=12;
            wildlife.services.emplace().randomHistory.emplace();
            const auto moved=originalFigureFollowRoute(moving,6,0xc0,&wildlife);
            need(moved.state&&moved.state->cell==10001&&moved.state->action==32&&wildlife.figures.at(3).next==2&&
                wildlife.figures.at(3).action==32,"regional wildlife share a cell with ordered links and no combat writes");
            need(moved.state->cooldowns[1]==(type==71?250:0)&&wildlife.services->randomHistory->cursor==(type==71?1u:0u),
                "only panda contact draws at 5A035D and sets its cooldown with the zero seed");
        }
        {
            auto wildlife=context;
            auto moving=walker;moving.type=69;moving.action=32;moving.state85=0;moving.drawClass=0;
            auto prey=other;prey.type=76;prey.action=32;
            wildlife.figures.at(2)=moving;wildlife.figures.at(3)=prey;
            wildlife.models[69][0]=5;wildlife.models[76][0]=6;
            const auto contact=originalFigureFollowRoute(moving,6,0xc0,&wildlife);
            need(contact.status==OriginalFigureUpdateStatus::CellCombat&&!contact.state&&
                wildlife.cellHeads[10000]==1&&wildlife.figures.at(3).next==0,
                "positive predator contact keeps its refusal and rolls back the cell crossing");
            auto vulture=prey;vulture.type=70;wildlife.figures.at(3)=vulture;
            need(originalFigureFollowRoute(moving,6,0xc0,&wildlife).state.has_value(),
                "vulture at the cell head terminates 4E57A0 before the model lookup");
        }
        {
            auto wildlife=context;
            auto salamander=walker;salamander.type=72;salamander.action=32;salamander.state85=0;salamander.formation=35;
            auto pheasant=other;pheasant.type=76;pheasant.action=30;pheasant.alive=1;pheasant.formation=36;
            pheasant.frame=3;
            wildlife.figures.at(2)=salamander;wildlife.figures.at(3)=pheasant;
            wildlife.models[72][0]=5;wildlife.models[72][2]=6;
            wildlife.models[76][0]=6;wildlife.models[76][1]=5;
            wildlife.crtRandom=1;wildlife.soundEffectsEnabled=false;wildlife.services.emplace();
            auto retreat=wildlife;
            auto fleeing=salamander;fleeing.cooldowns[1]=200;retreat.figures.at(2)=fleeing;
            const auto pass=originalFigureFollowRoute(fleeing,6,0xc0,&retreat);
            need(pass.state&&pass.state->action==32&&retreat.figures.at(3).action==30&&!retreat.crtRandomCalls,
                 "the flee cooldown suppresses a fresh attack on a pheasant with zero attack columns");
            const auto contact=originalFigureFollowRoute(salamander,6,0xc0,&wildlife);
            need(contact.state&&contact.state->action==5&&contact.state->previousAction==32&&
                 contact.state->combatOpponent==3&&wildlife.crtRandomCalls==1,
                 "salamander crosses into combat and consumes the contact sound draw");
            auto& bird=wildlife.figures.at(3);
            need(bird.action==5&&bird.previousAction==30&&bird.frame==3&&bird.combatOpponent==2,
                 "pheasant enters combat with its flee action saved and its animation frame intact");
            auto attacker=*contact.state;attacker.attackFrame=23;
            need(originalFigureMeleeStep(attacker,wildlife,0xc0)&&bird.action==4&&bird.damage==6,
                 "the model damage on frame 24 kills the pheasant");
            need(originalFigureMeleeStep(attacker,wildlife,0xc0)&&attacker.action==32&&
                 !attacker.attackerCount&&!attacker.combatOpponent&&!attacker.route,
                 "the salamander releases its combat links and resumes action 32");
        }
        { //4E5340 category4 against2 is1;4E57A0 then runs 4E54E0 contact.
            auto combat=context;combat.crtRandom=12345u;combat.crtRandomCalls=0;
            combat.models[15]={};combat.models[15][0]=4;combat.models[29]={};combat.models[29][0]=2;
            auto guard=walker;guard.type=29;guard.action=8;guard.slot=3;guard.cell=10001;guard.x=6;guard.y=6;guard.next=0;
            guard.destinationX=6;guard.destinationY=6;guard.state85=0;guard.combatOpponent=0;guard.attackerCount=0;guard.attackers={0,0};
            auto mugger=walker;mugger.type=15;mugger.action=1;mugger.slot=2;mugger.cell=10000;mugger.x=5;mugger.y=6;mugger.next=0;
            mugger.destinationX=6;mugger.destinationY=6;mugger.state85=0;mugger.combatOpponent=0;mugger.attackerCount=0;mugger.attackers={0,0};
            combat.figures[3]=guard;combat.figures[2]=mugger;
            for(const bool robbed:{true,false}){
                auto street=combat;
                auto& hunter=street.figures.at(3);
                hunter.type=40;hunter.action=7;
                street.models[40]={};street.models[40][0]=2;
                street.services.emplace().randomFirst=robbed?4:1;
                const auto before=street.services->muggings[0];
                const auto moved=originalFigureFollowRoute(mugger,6,0xc0,&street);
                const auto& after=street.figures.at(3);
                need(moved.state&&moved.state->cell==10001,"mugger enters a hunter's cell");
                if(robbed){
                    auto marked=after;marked.alive=2;
                    need(originalFigureCanRunVirtual(marked),"hunter killed by a lower slot receives the final action-4 update");
                    marked.action=7;
                    need(!originalFigureCanRunVirtual(marked),"a removed hunting walker still refuses");
                    need(moved.state->action==8&&moved.state->target==3&&moved.state->counter==20&&
                        after.action==4&&(after.flags120&2)&&street.services->muggings[0]==before+1&&
                        !street.crtRandomCalls,"successful robbery precedes hostile contact and its sound draw");
                }else{
                    need(moved.state->action==5&&moved.state->combatOpponent==3&&after.action==5&&
                        after.previousAction==7&&after.combatOpponent==2&&street.services->muggings[0]==before&&
                        street.crtRandomCalls==1,"failed robbery starts mutual contact with a hunter");
                }
            }
            const auto entered=originalFigureFollowRoute(mugger,6,0xc0,&combat);
            const auto& attacker=combat.figures.at(2);const auto& defender=combat.figures.at(3);
            need(entered.state&&entered.state->cell==10001,"mugger enters a guard cell instead of refusing combat");
            need(attacker.action==5&&attacker.previousAction==1&&attacker.attackDirection==2&&attacker.attackFrame==0&&
                attacker.frame==0&&attacker.attackerCount==1&&attacker.attackers[0]==3&&attacker.attackers[1]==0&&
                attacker.combatOpponent==3,"4E54E0 writes the mover action, opposite octant, attacker link and +9E opponent");
            need(defender.action==5&&defender.previousAction==8&&defender.attackDirection==6&&defender.attackFrame==0&&
                defender.frame==0&&defender.attackerCount==1&&defender.attackers[0]==2&&defender.combatOpponent==2,
                "the guard reciprocates action5, attackDirection+4 and the first attacker slot");
            need(combat.crtRandomCalls==1&&combat.crtRandom==uint32_t(12345u*214013u+2531011u),
                "4EA120 consumes one7665FD draw even when the contact only writes state");
            auto reverse=context;reverse.models[15]={};reverse.models[15][0]=4;reverse.models[29]={};reverse.models[29][0]=2;
            auto sentry=walker;sentry.type=29;sentry.action=8;sentry.slot=2;sentry.cell=10000;sentry.x=5;sentry.y=6;sentry.next=0;
            sentry.state85=0;sentry.combatOpponent=0;sentry.attackerCount=0;sentry.attackers={0,0};
            auto thief=walker;thief.type=15;thief.action=1;thief.slot=3;thief.cell=10001;thief.x=6;thief.y=6;thief.next=0;
            thief.destinationX=6;thief.destinationY=6;thief.state85=0;thief.combatOpponent=0;thief.attackerCount=0;thief.attackers={0,0};
            reverse.figures[2]=sentry;reverse.figures[3]=thief;reverse.crtRandom=12345u;reverse.crtRandomCalls=0;
            const auto enteredReverse=originalFigureFollowRoute(sentry,6,0xc0,&reverse);
            need(enteredReverse.state&&reverse.figures.at(2).action==5&&reverse.figures.at(2).previousAction==8&&
                reverse.figures.at(3).action==5&&reverse.figures.at(3).previousAction==1&&
                reverse.figures.at(2).combatOpponent==3&&reverse.figures.at(3).combatOpponent==2,
                "guard29 entering a mugger cell uses the category2-to4 row and starts the same mutual contact");
            for(unsigned type:{16u,17u}){
                auto pursuit=context;pursuit.crtRandom=12345u;
                auto bandit=thief;bandit.type=uint8_t(type);bandit.action=7;
                pursuit.models[type][0]=4;pursuit.models[29][0]=2;
                pursuit.figures[2]=sentry;pursuit.figures[3]=bandit;
                const auto contact=originalFigureFollowRoute(sentry,6,0xc0,&pursuit);
                need(contact.state&&contact.state->action==5&&pursuit.figures.at(3).previousAction==7&&
                     pursuit.figures.at(3).combatOpponent==2,"watchman interrupts an offender heading for a building");
            }
            auto suppressed=context;suppressed.models[15]={};suppressed.models[15][0]=4;suppressed.models[29]={};suppressed.models[29][0]=2;
            suppressed.crtRandom=12345u;auto busy=guard;busy.action=5;busy.attackerCount=2;
            suppressed.figures[3]=busy;suppressed.figures[2]=mugger;
            const auto skipped=originalFigureFollowRoute(mugger,6,0xc0,&suppressed);
            need(skipped.state&&suppressed.figures.at(2).action==1&&suppressed.figures.at(2).combatOpponent==0&&
                suppressed.crtRandomCalls==0,"4E59A4 drops contact when the neighbour already has two attackers");
            auto unbound=context;unbound.models[15]={};unbound.models[15][0]=1;unbound.models[29]={};unbound.models[29][0]=2;
            unbound.figures[3]=guard;unbound.figures[2]=mugger;
            need(originalFigureFollowRoute(mugger,6,0xc0,&unbound).status==OriginalFigureUpdateStatus::CellCombat,
                "a mugger model outside category4 still refuses instead of guessing the relation row");
        }
        {auto peaceful=context;auto pheasant=walker;pheasant.type=76;pheasant.runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.figures[2]=pheasant;peaceful.figures[3].type=54;peaceful.figures[3].runtimeClass=OriginalFigureClass::Figure;
            peaceful.models[76]={};peaceful.models[76][0]=6;peaceful.models[54]={};
            const auto share=originalFigureFollowRoute(pheasant,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2,
                "pheasant enters a projectile cell when both projectile attack columns are zero");}
        context.models[11][0]=0;
        {auto peaceful=context;peaceful.models[11][0]=1;peaceful.models[54]={};
            peaceful.figures[3].type=54;peaceful.figures[3].action=0;
            const auto share=originalFigureFollowRoute(walker,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2&&
                peaceful.figures.at(3).damage==0,"an immigrant crosses a hunter projectile without entering combat");}
        {auto peaceful=context;peaceful.models[11][0]=1;peaceful.models[13]={};peaceful.models[13][0]=2;
            const auto share=originalFigureFollowRoute(walker,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2,
                "ordinary categories1 and2 share destination after zero combat relation without target writes");}
        {auto city=context;auto inspector=walker;inspector.type=39;city.figures[2]=inspector;
            city.figures[3].type=41;city.figures[3].action=7;
            city.models[39][0]=city.models[41][0]=1;
            const auto entered=originalFigureFollowRoute(inspector,6,0xc0,&city);
            need(entered.state&&entered.state->cell==10001&&city.figures.at(3).next==2&&
                 city.figures.at(3).action==7&&!city.figures.at(3).damage,
                 "returning inspector crosses a logging worker on its way to a tree");}
        {auto peaceful=context;peaceful.figures[3].type=10;peaceful.figures[3].action=12;
            peaceful.models[11][0]=1;peaceful.models[10]={};peaceful.models[10][0]=1;
            const auto share=originalFigureFollowRoute(walker,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2&&
                peaceful.figures.at(3).action==12&&peaceful.figures.at(3).damage==0,
                "migrant crosses a canal laborer cell through the category1 zero relation");
            auto hostile=context;hostile.figures[3].type=10;hostile.models[11][0]=1;hostile.models[10]={};hostile.models[10][0]=3;
            need(originalFigureFollowRoute(walker,6,0xc0,&hostile).status==OriginalFigureUpdateStatus::CellCombat,
                "migrant and laborer still refuse an unsupported combat category");}
        {auto peaceful=context;auto laborer=walker;laborer.type=10;laborer.action=16;peaceful.figures[2]=laborer;
            peaceful.figures[3].type=11;peaceful.models[10]={};peaceful.models[10][0]=1;peaceful.models[11][0]=1;
            const auto share=originalFigureFollowRoute(laborer,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2&&peaceful.figures.at(3).damage==0,
                "returning laborer crosses a migrant cell through the reverse zero relation");
            auto pair=context;pair.figures[2]=laborer;pair.figures[3].type=10;pair.figures[3].action=12;pair.models[10]={};pair.models[10][0]=1;
            const auto together=originalFigureFollowRoute(laborer,6,0xc0,&pair);
            need(together.state&&pair.figures.at(3).next==2&&pair.figures.at(3).action==12&&pair.figures.at(3).damage==0,
                "returning and dispatched laborers share a cell without combat writes");
            auto unknown=context;unknown.figures[2]=laborer;unknown.figures[3].type=18;unknown.models[10]={};unknown.models[10][0]=1;
            unknown.models[18]={};unknown.models[18][0]=1;
            need(originalFigureFollowRoute(laborer,6,0xc0,&unknown).status==OriginalFigureUpdateStatus::CellCombat,
                "laborer still refuses a special-pair callback");}
        {auto peaceful=context;auto laborer=walker;laborer.type=10;peaceful.figures[2]=laborer;
            peaceful.figures[3].type=76;peaceful.figures[3].runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.models[10]={};peaceful.models[10][0]=1;peaceful.models[76]={};peaceful.models[76][0]=6;
            need(originalFigureFollowRoute(laborer,6,0xc0,&peaceful).state.has_value(),
                "laborer enters a pheasant cell through category1 to6 zero relation");
            auto reverse=context;auto pheasant=walker;pheasant.type=76;pheasant.runtimeClass=OriginalFigureClass::Pheasant;
            reverse.figures[2]=pheasant;reverse.figures[3].type=10;reverse.models=peaceful.models;
            need(originalFigureFollowRoute(pheasant,6,0xc0,&reverse).state.has_value(),
                "pheasant enters a laborer cell through category6 to1 zero relation");}
        for(const auto moving:{42,82}){
            auto road=context;auto worker=walker;worker.type=uint8_t(moving);worker.action=7;
            road.figures[2]=worker;road.figures[3].type=uint8_t(moving==42?82:42);road.figures[3].action=7;
            road.models[42][0]=road.models[82][0]=1;
            const auto cross=originalFigureFollowRoute(worker,6,0xc0,&road);
            need(cross.state&&cross.state->cell==10001&&road.figures.at(3).next==2&&
                 road.figures.at(3).damage==0&&road.figures.at(3).action==7,
                 "a miner and a dispatched mason can cross into the same road cell in either order");
        }
        {auto peaceful=context;auto miner=walker;miner.type=42;peaceful.figures[2]=miner;
            peaceful.figures[3].type=76;peaceful.figures[3].runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.models[42]={};peaceful.models[42][0]=1;peaceful.models[76]={};peaceful.models[76][0]=6;
            need(originalFigureFollowRoute(miner,6,0xc0,&peaceful).state.has_value(),
                "a category1 miner crosses a category6 pheasant without combat");
            auto other=context;other.figures[2]=miner;other.figures[3].type=18;other.models[42]=peaceful.models[42];other.models[18]={};other.models[18][0]=1;
            need(originalFigureFollowRoute(miner,6,0xc0,&other).status==OriginalFigureUpdateStatus::CellCombat,
                "miner crossing still refuses an unbound special-pair callback");}
        {auto peaceful=context;auto peddler=walker;peddler.type=23;peaceful.figures[2]=peddler;
            peaceful.figures[3].type=25;peaceful.models[23]={};peaceful.models[23][0]=1;peaceful.models[25]={};
            const auto share=originalFigureFollowRoute(peddler,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2,
                "Market peddler and companion share a cell through the category1-to-0 zero relation");}
        {auto peaceful=context;auto peddler=walker;peddler.type=23;peaceful.figures[2]=peddler;
            peaceful.figures[3].type=54;peaceful.models[23]={};peaceful.models[23][0]=1;peaceful.models[54]={};
            const auto share=originalFigureFollowRoute(peddler,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2,
                "Market peddler crosses a projectile cell through the category1-to-0 zero relation");}
        {auto peaceful=context;peaceful.figures[3].type=76;peaceful.figures[3].runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.models[11][0]=1;peaceful.models[76]={};peaceful.models[76][0]=6;
            const auto share=originalFigureFollowRoute(walker,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2&&peaceful.figures.at(3).damage==0,
                "worker category1 enters a pheasant category6 cell through the zero relation");}
        {auto peaceful=context;auto pheasant=walker;pheasant.type=76;pheasant.runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.figures[2]=pheasant;peaceful.figures[3].type=11;peaceful.models[11][0]=1;
            peaceful.models[76]={};peaceful.models[76][0]=6;
            const auto share=originalFigureFollowRoute(pheasant,6,0xc0,&peaceful);
            need(share.state&&share.state->cell==10001&&peaceful.figures.at(3).next==2&&peaceful.figures.at(3).damage==0,
                "pheasant category6 enters a worker category1 cell through the zero relation");}
        {auto peaceful=context;auto service=walker;service.type=35;peaceful.figures[2]=service;
            peaceful.figures[3].type=76;peaceful.figures[3].runtimeClass=OriginalFigureClass::Pheasant;
            peaceful.models[35]={};peaceful.models[35][0]=1;peaceful.models[76]={};peaceful.models[76][0]=6;
            const auto share=originalFigureFollowRoute(service,6,0xc0,&peaceful);
            need(share.state&&peaceful.figures.at(3).next==2&&peaceful.figures.at(3).damage==0,
                "service walker and pheasant share a cell when their combat relation is zero");
            auto reverse=context;auto pheasant=walker;pheasant.type=76;pheasant.runtimeClass=OriginalFigureClass::Pheasant;
            reverse.figures[2]=pheasant;reverse.figures[3].type=35;reverse.models=peaceful.models;
            const auto back=originalFigureFollowRoute(pheasant,6,0xc0,&reverse);
            need(back.state&&reverse.figures.at(3).next==2&&reverse.figures.at(3).damage==0,
                "pheasant and service walker share a cell through the reverse zero relation");}
        {auto hunt=context;auto hunter=walker;hunter.type=40;hunt.figures[2]=hunter;hunt.figures[3].type=76;
            hunt.figures[3].runtimeClass=OriginalFigureClass::Pheasant;hunt.models[40]={};hunt.models[40][0]=2;
            hunt.models[76]={};hunt.models[76][0]=6;
            const auto entered=originalFigureFollowRoute(hunter,6,0xc0,&hunt);
             need(entered.state&&entered.state->cell==10001&&hunt.figures.at(3).next==2&&hunt.figures.at(3).damage==0,
                 "Hunter category2 enters prey category6 cell through zero relation without collision damage or target mutation");}
        {auto hunt=context;auto hunter=walker;hunter.type=40;hunt.figures[2]=hunter;hunt.figures[3].type=54;
            hunt.models[40]={};hunt.models[40][0]=2;hunt.models[54]={};hunt.models[54][0]=0;
            const auto entered=originalFigureFollowRoute(hunter,6,0xc0,&hunt);
            need(entered.state&&entered.state->cell==10001&&hunt.figures.at(3).next==2&&hunt.figures.at(3).damage==0,
                "hunter category2 enters projectile category0 cell through the zero relation");}
        {auto hunt=context;auto pheasant=walker;pheasant.type=76;pheasant.runtimeClass=OriginalFigureClass::Pheasant;
            hunt.figures[2]=pheasant;hunt.figures[3].type=40;hunt.models[40]={};hunt.models[40][0]=2;
            hunt.models[76]={};hunt.models[76][0]=6;
            const auto entered=originalFigureFollowRoute(pheasant,6,0xc0,&hunt);
            need(entered.state&&entered.state->cell==10001&&hunt.figures.at(3).next==2&&hunt.figures.at(3).damage==0,
                 "Pheasant category6 enters Hunter category2 cell through the zero reverse relation");}
        {auto taxContext=context;auto tax=walker;tax.type=27;tax.action=8;taxContext.figures[2]=tax;taxContext.models[27]={};
            const auto crossedTax=originalFigureFollowRoute(tax,6,0xc0,&taxContext);
            need(crossedTax.state&&crossedTax.state->cell==10001&&crossedTax.state->progress==10,
                "tax official crosses an ordinary road cell through the common movement height path");}
        for (unsigned type : {14u, 15u}) {
            auto street = context;
            auto patroller = walker;
            patroller.type = uint8_t(type);
            patroller.action = 1;
            street.figures.at(2) = patroller;
            street.models[type][0] = type == 14 ? 1 : 4;
            street.models[13][0] = 1;
            if (type == 15) street.cellHeads.at(10001) = 0;
            const auto step = originalFigureFollowRoute(patroller, 6, 0xc0, &street);
            need(step.state && step.state->cell == 10001 && step.state->progress == 10,
                 "beggar shares a civilian cell and mugger crosses an empty street");
        }
        for (bool muggerMoving : {false, true}) {
            for (uint32_t seed : {0u, 1u}) {
                auto street = context;
                street.services.emplace();
                street.services->randomFirst = seed;
                auto entrant = walker;
                entrant.type = muggerMoving ? 15 : 11;
                entrant.alive = 1;
                entrant.action = 1;
                street.figures.at(2) = entrant;
                auto& occupant = street.figures.at(3);
                occupant.type = muggerMoving ? 11 : 15;
                occupant.alive = 1;
                occupant.action = 1;
                street.models[11][0] = 1;
                street.models[15][0] = 4;
                const auto step = originalFigureCrossCell(entrant, street);
                const auto& mugger = street.figures.at(muggerMoving ? 2 : 3);
                const auto& victim = street.figures.at(muggerMoving ? 3 : 2);
                need(step == OriginalFigureUpdateStatus::Computed && entrant.cell == 10001,
                     "a civilian and mugger resolve a crossing in either order");
                if (seed == 0) {
                    need(mugger.action == 8 && mugger.counter == 20 && mugger.target == int(victim.slot) &&
                         victim.action == 4 && (victim.flags120 & 2) &&
                         street.services->muggings == std::array<uint32_t,2>{1,1},
                         "a successful mugging links the victim and records both city counts");
                } else {
                    need(mugger.action == 1 && victim.action == 1 && !street.services->muggings[0] &&
                         street.services->randomFirst != seed,
                         "a failed mugging advances the random stream and leaves both walkers on patrol");
                }
            }
        }
        {auto street=context;street.services.emplace();street.services->randomFirst=0;
            auto entrant=walker;entrant.type=15;entrant.alive=1;entrant.action=1;
            street.figures.at(2)=entrant;auto& victim=street.figures.at(3);
            victim.type=19;victim.alive=1;victim.action=4;street.models[15][0]=4;street.models[19][0]=1;
            const auto before=*street.services;
            need(originalFigureCrossCell(entrant,street)==OriginalFigureUpdateStatus::Computed&&entrant.cell==10001&&
                 entrant.action==1&&victim.action==4&&street.services->randomFirst==before.randomFirst&&
                 street.services->randomSecond==before.randomSecond&&street.services->muggings==before.muggings,
                 "mugger crossing a dying head skips the entire encounter without another draw");}
        for(uint32_t seed:{0u,1u}){auto street=context;street.services.emplace();street.services->randomFirst=seed;
            auto entrant=walker;entrant.type=15;entrant.alive=1;entrant.action=1;street.figures.at(2)=entrant;
            auto& head=street.figures.at(3);head.type=15;head.alive=1;head.action=8;head.next=4;
            auto victim=head;victim.slot=4;victim.type=39;victim.action=4;victim.next=0;street.figures[4]=victim;
            street.models[15][0]=4;street.models[39][0]=1;
            const auto result=originalFigureCrossCell(entrant,street);
            need(result==OriginalFigureUpdateStatus::Computed&&(!seed||street.services->randomFirst!=seed)&&
                 (seed?entrant.action==1:entrant.action==8)&&street.figures.at(4).action==4&&
                 street.services->muggings[0]==(seed?0u:1u),
                 "mugger evaluates a dying later list member after a living head, consuming the original roll");}
        // A model0 walker has the original combat early exit.
        const auto crossed=originalFigureFollowRoute(walker,6,0xc0,&context);
        need(crossed.state&&crossed.state->x==6&&crossed.state->y==6&&crossed.state->cell==10001&&crossed.state->progress==10&&
            crossed.state->priorX==5&&crossed.state->priorY==6&&crossed.state->priorCell==10000&&crossed.state->subX==91&&
            crossed.state->state85==0&&crossed.state->height==0&&crossed.state->drawClass==0&&crossed.state->water==1&&
            context.figures.at(1).next==0&&context.cellHeads[10001]==3&&context.figures.at(3).next==2,
            "crossing unlinks predecessor, appends tail, retains prior position then clears flat bridge state before substep");
        context.services.emplace();context.services->directions.assign(500000,0);context.services->directions[1500]=4;
        context.services->routeOwners[3]=2;context.movementMasks.assign(51984,4);
        walker=*crossed.state;walker.progress=19;walker.movementMode=3;walker.routeCursor=0;
        const auto advanced=originalFigureFollowRoute(walker,6,0xc0,&context);
        need(advanced.state&&advanced.state->progress==0&&advanced.state->direction==4&&advanced.state->previousDirection==4&&
            advanced.state->routeCursor==1&&advanced.state->subY==121,"segment selects before cursor increment, resets progress and moves in the selected direction");
        auto slope=walker;slope.state85=0;slope.height=9;slope.cartStyle=7;slope.priorX=5;slope.priorY=6;
        context.elevation.assign(51984,0);context.terrain[slope.cell]=0x800640;context.elevation[10000]=255;
        need(originalFigureCellHeight(slope,context)&&slope.state85==40&&slope.height==40&&slope.cartStyle==0&&slope.water==1,
            "elevated entry compares signed minus1 prior height and initializes forty-step downward transition");
        slope.state85=0;context.elevation[10000]=0;context.elevation[10457]=1;
        need(originalFigureCellHeight(slope,context)&&slope.state85==40&&slope.height==0&&slope.cartStyle==40,
            "elevated lookahead reads current route direction two cells ahead rather than movement direction");
        slope.state85=12;slope.height=17;slope.cartStyle=40;context.elevation[10457]=0;
        need(originalFigureCellHeight(slope,context)&&slope.state85==12&&slope.height==17&&slope.cartStyle==40,
            "elevated entry preserves an existing transition even when neighboring heights change");
        context.terrain[slope.cell]=0x400;context.elevation[10229]=1;
        need(originalFigureCellHeight(slope,context)&&slope.state85==20&&slope.height==0&&slope.cartStyle==40,
            "ordinary slope replaces transition and uses one-cell lookahead with twenty-step duration");
        {auto bridge=context;bridge.buildings.emplace();bridge.buildingOwners.assign(51984,0);
            bridge.buildings->operator[](8).type=83;bridge.buildings->at(8).canalConstruction.emplace().crossingHeight=7;
            auto worker=walker;worker.type=11;worker.cell=10000;worker.state85=0;worker.height=3;worker.drawClass=0;
            bridge.buildingOwners[worker.cell]=8;bridge.terrain[worker.cell]=0x100000c8;
            need(originalFigureCellHeight(worker,bridge)&&worker.state85==101&&worker.drawClass==1&&worker.height==3&&worker.water==1,
                 "worker crossing a canal-owned road enters the original bridge draw state");
            bridge.buildings->at(8).canalConstruction->phase=1;worker.direction=0;worker.progress=5;
            need(originalFigureCanalBridgeHeight(worker,bridge)&&worker.height==19,
                 "a completed canal road uses the connected-span and progress height profile");
            {auto trailer=worker;trailer.type=20;trailer.direction=8;trailer.previousDirection=4;
                trailer.progress=3;bridge.view=0;
                need(originalCartFollowHeight(trailer,bridge.terrain[trailer.cell],bridge)&&trailer.height==15&&trailer.direction==8,
                     "returning stone trailer samples the arrival profile before its next tile");
                trailer.progress=8;
                need(originalCartFollowHeight(trailer,bridge.terrain[trailer.cell],bridge)&&trailer.height==20,
                     "second iron trailer samples its own arrival substep after unloading");
                trailer.progress=20;need(!originalCartFollowHeight(trailer,bridge.terrain[trailer.cell],bridge),
                     "out-of-range trailer substep refuses before sampling an arrival height");}
            auto patrol=worker;patrol.type=39;patrol.roamState=1;patrol.progress=4;
            const auto crossed=originalFigureRoam(patrol,6,bridge.terrain[worker.cell],bridge);
            need(crossed.state&&crossed.state->progress==5&&crossed.state->height==19,
                 "patrol samples its actual canal bridge height at the new substep");
            bridge.buildings->at(8).canalConstruction->phase=0;worker.height=7;
            need(originalFigureCanalBridgeHeight(worker,bridge)&&worker.height==7,
                 "an unfinished canal road leaves its previous height unchanged");
            worker.state85=101;need(originalFigureCellHeight(worker,bridge)&&worker.drawClass==0,
                 "the previous bridge state clears the draw override in the common tail");
            worker.type=10;worker.state85=0;need(originalFigureCellHeight(worker,bridge)&&worker.state85==20&&worker.height==7,
                 "canal laborer retains its construction height override on a canal road");
            worker.type=11;worker.state85=0;bridge.buildingOwners[worker.cell]=0;bridge.terrain[worker.cell]=0xc4;
            need(originalFigureCellHeight(worker,bridge)&&worker.state85==100&&worker.drawClass==0,
                 "road over bridge terrain uses the earlier bridge predicate");}
        context.elevation.clear();need(!originalFigureCellHeight(slope,context),"elevated height refuses missing same-source grid");
        context.terrain[slope.cell]=0xc0;
        context.movementMasks.clear();context.passability.emplace();context.passability->cells.assign(51984,4);
        need(originalFigureFollowRoute(walker,6,0xc0,&context).status==OriginalFigureUpdateStatus::NextDirection,
            "reduced reachability mask cannot establish bridge and transport gates for next direction");
        context.movementMasks.assign(51984,4);
        walker.routeCursor=2;const auto exhausted=originalFigureFollowRoute(walker,6,0xc0,&context);
        need(exhausted.state&&exhausted.state->direction==8&&exhausted.state->progress==20&&exhausted.state->route==0&&
            context.services->routeOwners[3]==0&&exhausted.state->subY==120,"segment exhaustion releases owner and returns before subcoordinate movement");
        walker.owner=7;need(originalFigureFollowRoute(walker,6,0xc0,&context).status==OriginalFigureUpdateStatus::SegmentService,
            "segment refuses owner virtual service even when route exhaustion is otherwise known");
        {
            auto quarry=context;quarry.buildings.emplace();
            auto& owner=(*quarry.buildings)[7];owner.type=36;owner.serviceCount=301;
            auto outbound=walker;outbound.type=19;outbound.action=7;outbound.subtype=20;
            quarry.services->routeOwners[3]=int(outbound.slot);
            need(originalFigureFollowRoute(outbound,6,0xc0,&quarry).state.has_value() &&
                 quarry.buildings->at(7).serviceCount==300,
                 "a loaded quarry cart applies the ordinary owner service cap on a route segment");
            auto woodRoad=quarry;woodRoad.buildings->at(7).type=38;woodRoad.buildings->at(7).serviceCount=301;
            auto timber=outbound;timber.subtype=10;
            need(originalFigureFollowRoute(timber,6,0xc0,&woodRoad).state.has_value()&&woodRoad.buildings->at(7).serviceCount==300,
                 "timber cart caps its logging shed service count before advancing");
            auto fishRoad=quarry;fishRoad.buildings->at(7).type=31;fishRoad.buildings->at(7).serviceCount=301;
            auto fish=outbound;fish.subtype=2;
            need(originalFigureFollowRoute(fish,6,0xc0,&fishRoad).state.has_value()&&fishRoad.buildings->at(7).serviceCount==300,
                 "the fishing quay cart applies the ordinary owner service cap on its route segment");
            auto lacquerRoad=quarry;lacquerRoad.buildings->at(7).type=44;lacquerRoad.buildings->at(7).serviceCount=301;
            auto lacquer=outbound;lacquer.subtype=22;
            need(originalFigureFollowRoute(lacquer,6,0xc0,&lacquerRoad).state.has_value()&&lacquerRoad.buildings->at(7).serviceCount==300,
                 "lacquerware cart invokes its maker's zero-return service and applies the signed cap");
            auto supplier=outbound;supplier.type=24;supplier.action=6;
            quarry.buildings->at(7).type=65;quarry.buildings->at(7).serviceCount=301;
            need(originalFigureFollowRoute(supplier,6,0xc0,&quarry).state.has_value()&&quarry.buildings->at(7).serviceCount==300,
                 "pottery supplier applies the stall service cap at its route boundary");
            quarry.buildings->at(7).type=51; // Sculpture Studio has no freight service binding.
            need(originalFigureFollowRoute(outbound,6,0xc0,&quarry).status==OriginalFigureUpdateStatus::SegmentService,
                 "an unknown industrial owner cannot use the quarry cart service chain");
            quarry.buildings->at(7).type=161;
            for(const uint8_t state:{3,1}){
                quarry.buildings->at(7).alive=state;
                quarry.buildings->at(7).serviceCount=301;
                need(originalFigureFollowRoute(outbound,6,0xc0,&quarry).state.has_value()&&
                     quarry.buildings->at(7).serviceCount==300,
                     "goods cart applies the ordinary service cap for pending and live ruins");
            }
            quarry.buildings->at(7).alive=0;quarry.buildings->at(7).serviceCount=301;
            need(originalFigureFollowRoute(outbound,6,0xc0,&quarry).status==OriginalFigureUpdateStatus::SegmentService&&
                 quarry.buildings->at(7).serviceCount==301,
                 "unverified ruin lifecycle refuses without publishing service changes");
        }
        auto goods=one;goods.type=19;goods.slot=4;goods.action=7;goods.subtype=10;goods.amount=401;goods.frame=9;goods.progress=5;
        auto cart=one;cart.slot=5;cart.type=20;cart.action=6;cart.leaderLink=4;cart.progress=6;cart.priorProgress=6;cart.homeX=-1;
        context.figures[4]=goods;context.figures[5]=cart;context.figures[4].secondaryImage=123;
        {auto lost=goods;lost.type=22;lost.action=4;lost.alive=2;lost.amount=0;lost.counter=0;
         const auto tick=originalFigureFirstUpdate(lost,refs,&context);
         const auto group=originalFigureImageGroup(0x4ca7,refs);
         need(tick.state&&group&&tick.state->counter==1&&tick.state->alive==2&&
              tick.state->image==group->first+1&&!tick.state->secondaryImage,
              "struck empty warehouse supplier advances the shared cart death frame before removal");}
        const auto followed=originalFigureFirstUpdate(cart,refs,&context,0xc0);
        need(followed.state&&followed.state->progress==7&&followed.state->frame==9&&followed.linkedWrites.at(4).secondaryImage==0&&
            context.figures.at(4).secondaryImage==123,"cart uses leader minus18 modulo20, copies leader frame and publishes cargo clear atomically");
        {auto damage=context;
            auto trailing=cart;trailing.slot=6;trailing.leaderLink=5;trailing.action=4;trailing.counter=1;
            trailing.hidden=1;trailing.secondaryImage=99;damage.figures[6]=trailing;
            damage.animationFlags.emplace();damage.animationFlags->fill(true);
            const auto tick=originalFigureFirstUpdate(trailing,refs,&damage,0xc0);
            need(tick.state&&tick.state->counter==2&&tick.state->alive==1&&tick.state->hidden==1&&
                 tick.state->image==(39u<<14)+16&&tick.state->secondaryImage==0&&
                 tick.linkedWrites.at(4).secondaryImage==0&&tick.state->progress==trailing.progress,
                 "a struck trailing timber cart advances its own animation and clears both cargo images");
            const auto images=originalFigureUpdateImageState(damage);
            need(tick.state&&figureImage(originalFigureImageInputs(*tick.state),refs,4,0,{},&images).image==tick.state->image,
                 "the saved component shows the same death frame after rotating the view");
            trailing.counter=group.sprites[0].animationSpriteCount-1;
            const auto wrapped=originalFigureFirstUpdate(trailing,refs,&damage,0xc0);
            need(wrapped.state&&wrapped.state->counter==0&&wrapped.state->alive==2,
                 "the attached cart retires on animation wrap");}
        cart.homeX=cart.x;cart.homeY=cart.y;cart.progress=20;cart.priorProgress=20;cart.frame=4;
        const auto home=originalFigureFirstUpdate(cart,refs,&context,0xc0);
        need(home.state&&home.state->progress==20&&home.state->frame==4,"cart waiting at home preserves progress20 and its frame");
        OriginalFigure innocent;innocent.type=11;innocent.alive=1;context.models[11][2]=context.models[11][5]=0;
        need(originalFigurePheasantThreat(innocent,context)==false,"zero attack and missile attack prove prey combat qualification false");
        context.models[11][5]=1;need(!originalFigurePheasantThreat(innocent,context),"nonzero missile attack requires the prey category");
        auto worker=one;worker.type=11;worker.action=7;worker.home=8;worker.route=3;worker.progress=3;worker.direction=2;
        worker.frame=11;worker.subtype=1;context.figures[worker.slot]=worker;context.modelSpeeds[11]=8;
        OriginalFigureBuildingLink house;house.type=3;house.alive=3;house.worker=int16_t(worker.slot);house.accepting=1;
        context.buildings=std::map<size_t,OriginalFigureBuildingLink>{{8,house}};
        const auto immigrated=originalFigureFirstUpdate(worker,refs,&context,0xc0);
        need(immigrated.state&&immigrated.state->frame==0&&immigrated.state->progress==4&&immigrated.state->movementMode==3&&
            immigrated.state->secondaryImage==0,"worker validates house live3, reciprocal home link and accepting byte before movement and frame wrap");
        {auto dead=worker;dead.action=4;dead.counter=-3;dead.hidden=1;dead.secondaryImage=99;
            const auto first=originalFigureFirstUpdate(dead,refs,&context,0xc0);
            need(first.state&&first.state->counter==1&&first.state->frame==0&&first.state->hidden==1&&
                 first.state->secondaryImage==0&&first.state->image==(38u<<14)+1,
                 "dying migrant clamps a negative timer, advances it and selects the death image");
            dead.counter=127;dead.subtype=0;
            const auto expired=originalFigureFirstUpdate(dead,refs,&context,0xc0);
            need(expired.state&&expired.state->alive==2&&expired.state->counter==127&&
                 expired.state->image==(38u<<14)+11,
                 "dying migrant expires at 128 and uses the subtype-specific clamped death image");
            auto invalid=context;invalid.buildings->at(8).worker=77;
            const auto rejected=originalFigureFirstUpdate(dead,refs,&invalid,0xc0);
            need(rejected.state&&rejected.state->alive==2&&rejected.state->counter==127&&rejected.state->frame==11,
                 "invalid house removes the dying migrant before its death timer and animation");}
        {auto blocked=context;auto traveler=worker;
            blocked.modelSpeeds[11]=1;traveler.routePhase=0;traveler.direction=9;
            blocked.services.emplace().routeOwners[3]=int(traveler.slot);
            blocked.buildings->at(8).roadDistance=42;
            const auto retry=originalFigureFirstUpdate(traveler,refs,&blocked,0xc0);
            need(retry.state&&retry.state->action==6&&retry.state->counter==1&&retry.state->route==0&&
                 retry.services&&retry.services->routeOwners[3]==0&&retry.buildings->at(8).roadDistance==42,
                 "migrant retries a temporarily blocked road after releasing its own route");
            traveler.direction=10;
            const auto failed=originalFigureFirstUpdate(traveler,refs,&blocked,0xc0);
            need(failed.state&&failed.state->alive==2&&failed.buildings->at(8).worker==0&&
                 failed.buildings->at(8).roadDistance==0&&blocked.buildings->at(8).worker==int(traveler.slot),
                 "failed migrant route clears the target house distance and reservation transactionally");}
        context.buildings->at(8).worker=77;
        const auto rejectedWorker=originalFigureFirstUpdate(worker,refs,&context,0xc0);
        need(rejectedWorker.state&&rejectedWorker.state->alive==2&&rejectedWorker.state->frame==11&&rejectedWorker.state->progress==3,
            "worker rejects a reciprocal mismatch through removal before frame or movement");
        context.buildings->at(8).worker=int16_t(worker.slot);context.buildings->at(8).accepting=0;
        const auto closed=originalFigureFirstUpdate(worker,refs,&context,0xc0);
        need(closed.state&&closed.state->alive==2&&closed.state->movementMode==3&&closed.state->secondaryImage==0,
            "house virtual+B8 false marks worker for removal before movement");
        std::vector<uint8_t> data(184);data[0]=1;data[1]=128;data[2]=5;data[4]=3;data[9]=1;data[18]=3;data[47]=9;
        OriginalBuildingProfile buildings;buildings.status=OriginalBuildingStatus::Complete;buildings.parsedRecords=4000;buildings.slotTypes[8]=3;
        OriginalBuildingFootprint b;b.slot=8;b.recordOffset=0;buildings.footprints.push_back(b);
        const auto links=originalFigureBuildingLinks(data,buildings);
        need(links&&links->at(8).alive==3&&links->at(8).type==3&&links->at(8).worker==9&&links->at(8).accepting==1,
            "framed common5 worker and accepting fields use literal wire45 and7 including version");
        data[2]=4;need(!originalFigureBuildingLinks(data,buildings),"uncited common version cannot publish worker/home validity");
        data[2]=5;data[18]=0x3a;data[20]=4;buildings.slotTypes[8]=0x3a;
        const auto stationLinks=originalFigureBuildingLinks(data,buildings);
        need(stationLinks&&stationLinks->at(8).traderFaction==4&&stationLinks->at(8).currentTrader==0,
            "station frames common faction16 while runtime160 is reconstructed constructor-null without a saved pointer surrogate");
        std::vector<uint8_t> zeroBytes{1,0,0xa0,0x0f,0,0,0xff,0xff,0,0,8,0,'B','u','i','l','d','i','n','g'};
        zeroBytes.resize(202);zeroBytes[20]=5;zeroBytes[65]=0x34;zeroBytes[66]=0x12;
        OriginalBuildingProfile emptyBuildings;emptyBuildings.status=OriginalBuildingStatus::Complete;emptyBuildings.parsedRecords=4000;
        const auto zeroLinks=originalFigureBuildingLinks(zeroBytes,emptyBuildings);
        need(zeroLinks&&zeroLinks->at(0).worker==0x1234,"complete framed Building slot0 restores common32 from wire45 for animal timer cleanup");
        zeroBytes.pop_back();need(!originalFigureBuildingLinks(zeroBytes,emptyBuildings),"truncated Building slot0 cannot supply an invented cleanup word");
        std::vector<uint8_t> empire(12+22*(1194+22*629+334)+4);empire[0]=1;empire[6]=3;
        for(unsigned faction=0;faction<22;++faction){const size_t start=12+faction*(1194+22*629+334);empire[start]=15;
            for(unsigned child=0;child<22;++child)empire[start+1194+child*629]=5;}
        empire[12+41]=0x34;empire[12+42]=0x12;empire[12+43]=0xfe;empire[12+44]=255;empire[12+45]=7;
        empire[12+70]=9;empire[12+1192]=2;
        std::optional<std::array<OriginalFigureProfile::EmpireTraderSlots,22>> traders;
        const auto factionModels=originalFigureFactionModels(empire,0,empire.size(),&traders);
        need(factionModels&&factionModels->at(0)==2&&traders&&traders->at(0).figures==std::array<int16_t,3>{0x1234,-2,7}&&
            traders->at(0).active==9&&traders->at(1).figures==std::array<int16_t,3>{},
            "complete Grid15 restores trader slots at literal wire41 and active word70 independently from model1192");
        traders.reset();empire.pop_back();need(!originalFigureFactionModels(empire,0,empire.size(),&traders)&&!traders,
            "truncated Empire3 trailer publishes neither faction models nor partial trader slots");
        auto carrier=one;carrier.type=22;carrier.action=9;carrier.route=3;carrier.direction=2;carrier.progress=2;
        carrier.subtype=1;carrier.amount=201;carrier.state85=2;carrier.height=7;carrier.cartStyle=8;
        context.figures[carrier.slot]=carrier;context.modelSpeeds[22]=6;
        const auto carried=originalFigureFirstUpdate(carrier,refs,&context,0xc0);
        need(carried.state&&carried.state->height==8&&carried.state->state85==1&&carried.state->secondaryImage==(39u<<14)+10,
            "goods select cargo style before movement reaches equal height, then add resulting direction");
        auto crew=one;crew.slot=2;crew.type=47;crew.action=6;crew.leaderLink=3;crew.x=5;crew.y=6;crew.cell=10000;crew.next=0;
        crew.homeX=crew.homeY=-1;crew.progress=7;crew.state85=0;
        auto trader=crew;trader.slot=3;trader.type=45;trader.action=9;trader.x=6;trader.cell=10001;trader.progress=8;trader.frame=9;trader.faction=0;
        auto predecessor=crew;predecessor.slot=1;predecessor.type=11;predecessor.next=2;
        context.figures={{1,predecessor},{2,crew},{3,trader}};context.cellHeads.assign(51984,0);
        context.cellHeads[10000]=1;context.cellHeads[10001]=3;context.factionModels.emplace();context.factionModels->fill(0);
        auto crewRefs=refs;crewRefs.emplace(14,&group);
        const auto copied=originalFigureFirstUpdate(crew,crewRefs,&context,0xc0);
        need(copied.state&&copied.state->progress==10&&copied.state->x==6&&copied.state->cell==10001&&copied.state->priorX==5&&
            copied.state->priorCell==10000&&copied.state->frame==9&&copied.linkedWrites.at(1).next==0&&copied.linkedWrites.at(3).next==2&&
            context.figures.at(1).next==2&&context.cellHeads[10000]==1,
            "direct trader crew copies leader cell at progress10 and publishes both list edits with prior coordinates atomically");
        {auto struck=crew;struck.action=4;context.figures[2]=struck;
            const auto continued=originalFigureFirstUpdate(struck,crewRefs,&context,0xc0);
            need(continued.state&&continued.state->action==4&&continued.state->alive==1&&
                 continued.state->cell==copied.state->cell&&continued.state->image==copied.state->image,
                 "struck trader crew still follows and animates while its leader is alive");
            struck.alive=2;context.figures[2]=struck;
            const auto removed=originalFigureFirstUpdate(struck,crewRefs,&context,0xc0);
            need(removed.state&&removed.state->alive==2&&removed.state->cell==copied.state->cell,
                 "crew marked for removal finishes the follow update before ordered cleanup");
            context.figures[2]=crew;}
        context.terrain[10001]=4;const auto crewBridge=originalFigureFirstUpdate(crew,crewRefs,&context,0xc0);
        need(!crewBridge.state&&crewBridge.status==OriginalFigureUpdateStatus::MovementHeight&&crewBridge.linkedWrites.empty()&&
            context.figures.at(1).next==2,"unsupported crew bridge height withholds tentative cell and predecessor writes");
        auto returning=trader;returning.owner=returning.home=0;returning.follower=2;returning.route=0;
        returning.destinationX=returning.x;returning.destinationY=returning.y;returning.progress=20;returning.direction=8;
        context.terrain[10001]=0xc0;context.figures[3]=returning;context.modelSpeeds[45]=6;
        {auto dying=returning;dying.action=4;dying.counter=0;context.figures[3]=dying;
            const auto dead=originalFigureFirstUpdate(dying,crewRefs,&context,0xc0);
            need(dead.state&&dead.state->counter==1&&dead.state->action==4&&dead.state->image==(39u<<14),
                "struck land trader advances the death counter and uses the faction death group");
            dying.alive=2;dying.counter=127;context.figures[3]=dying;
            need(originalFigureCanRunVirtual(dying)&&originalFigureFirstUpdate(dying,crewRefs,&context,0xc0).state,
                "dead land trader runs its last image update before ordered cleanup");}
        auto waiting=returning;waiting.action=6;waiting.counter=10;context.figures[3]=waiting;
        const auto waited=originalFigureFirstUpdate(waiting,crewRefs,&context,0xc0);
        need(waited.state&&waited.state->counter==11&&waited.state->hidden==1&&waited.state->frame==0,
             "new land trader waits hidden before selecting a station");
        context.figures[2].action=4;
        const auto lostCrew=originalFigureFirstUpdate(waiting,crewRefs,&context,0xc0);
        need(lostCrew.state&&lostCrew.state->alive==2&&lostCrew.state->counter==11&&lostCrew.state->hidden==1,
             "trader still dispatches its current action when its follower was struck");
        context.figures[2]=crew;
        waiting.counter=20;context.figures[3]=waiting;
        need(!originalFigureFirstUpdate(waiting,crewRefs,&context,0xc0).state,"station selection remains refused after the waiting interval");
        context.traderStationGoodsHypothesis=true;context.buildings.emplace();auto& station=(*context.buildings)[7];
        station.type=56;station.alive=1;station.roadDistance=2;station.serviceCount=60;station.roadX=9;station.roadY=8;
        waiting.delivery=7;context.figures[3]=waiting;
        const auto selected=originalFigureFirstUpdate(waiting,crewRefs,&context,0xc0);
        need(selected.state&&selected.state->action==7&&selected.state->counter==0&&selected.state->destinationX==9&&selected.state->destinationY==8,
             "trader station hypothesis selects the staffed road-connected station after waiting");
        {auto noRoad=context;noRoad.traderStationGoodsHypothesis.reset();noRoad.migrationRoadEndpoints=std::array<int16_t,4>{1,2,17,18};
            auto& unreachable=noRoad.buildings->at(7);unreachable.type=58;unreachable.traderFaction=waiting.faction;unreachable.roadDistance=0;
            const auto rejected=originalFigureFirstUpdate(waiting,crewRefs,&noRoad,0xc0);
            need(rejected.state&&rejected.state->action==9&&rejected.state->counter==0&&rejected.state->destinationX==17&&
                 rejected.state->destinationY==18&&rejected.state->frame==0&&noRoad.figures.at(3).action==6,
                 "unconnected unique station makes waiting trader return without mutating its input");
            noRoad.migrationRoadEndpoints.reset();need(!originalFigureFirstUpdate(waiting,crewRefs,&noRoad,0xc0).state,
                 "unconnected station refuses without the saved return endpoint");
            noRoad.migrationRoadEndpoints=std::array<int16_t,4>{1,2,17,18};(*noRoad.buildings)[8]=unreachable;
            need(!originalFigureFirstUpdate(waiting,crewRefs,&noRoad,0xc0).state,
                 "duplicate faction stations retain the station registry selection boundary");}
        context.buildings->erase(7);
        context.figures[3]=returning;
        context.passability.emplace();context.passability->fullMovementMasks=true;context.passability->cells.assign(51984,0x10);context.passability->spawn.cropBase=0;
        context.services.emplace();context.services->directions.assign(500000,0);context.roadblockGate=0;
        auto travelling=returning;travelling.action=7;travelling.delivery=7;travelling.route=3;travelling.direction=2;travelling.progress=2;
        context.figures[3]=travelling;auto& routeStation=(*context.buildings)[7];routeStation.alive=1;routeStation.workers=9;
        const auto travelStep=originalFigureFirstUpdate(travelling,crewRefs,&context,0xc0);
        need(travelStep.state&&travelStep.state->action==7&&travelStep.state->progress>travelling.progress,
             "land trader follows its station route while the station remains staffed");
        auto arrived=returning;arrived.action=7;arrived.delivery=7;context.figures[3]=arrived;context.traderScenarioNetworkMode=0;
        const auto stationArrival=originalFigureFirstUpdate(arrived,crewRefs,&context,0xc0);
        need(stationArrival.state&&stationArrival.state->action==8,"land trader enters station action8 on route arrival when scenario networking is inactive");
        context.traderScenarioNetworkMode=1;
        need(!originalFigureFirstUpdate(arrived,crewRefs,&context,0xc0).state,"positive scenario network mode retains the trader-arrival refusal");
        context.traderScenarioNetworkMode=0;routeStation.type=58;routeStation.traderFaction=0;
        auto trading=arrived;trading.action=8;trading.counter=9;trading.traderTransactionMode=2;trading.traderTransactionTimer=37;
        context.figures[3]=trading;const auto tradeWait=originalFigureFirstUpdate(trading,crewRefs,&context,0xc0);
        need(tradeWait.state&&tradeWait.state->counter==10&&tradeWait.state->traderTransactionMode==0&&
             tradeWait.state->traderTransactionTimer==0&&tradeWait.state->frame==0,
             "trader clears transaction state and waits at a station while networking is inactive");
        trading.counter=10;context.figures[3]=trading;
        need(!originalFigureFirstUpdate(trading,crewRefs,&context,0xc0).state,"trader buy and sell searches retain their refusal");
        {
            OriginalCombinedState city;city.process.landTraderDispatch=true;city.figures=context;
            city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
            auto& bc=*city.buildingContext;bc.trade.emplace();bc.statistics.emplace();bc.statistics->currentFaction=0;
            bc.treasury=500;bc.accounting.emplace();auto& partner=bc.trade->partners[1];partner.kind=1;partner.enabled=1;
            partner.buys[0]=25;partner.quota[25]=12;partner.basePrice[25]=40;partner.relations[0].price[25]=30;
            partner.relations[0].previousPrice[25]=30;originalCombinedPrepareTrader(city);
            auto& tc=city.figures;tc.goods.emplace();tc.goods->policies.resize(1);auto& policy=tc.goods->policies[0];
            policy.trade[25]=7;policy.limit[25]=400;tc.goods->trade7[25]=200;
            tc.services->traderLedgers.emplace();tc.buildingEmployment[58]=10;
            auto& b=tc.buildings->at(7);b.type=58;b.alive=1;b.workers=10;b.traderFaction=1;b.storagePolicy=0;
            b.storage=std::vector<OriginalStorageCompartment>{{25,200,400}};
            auto sale=trading;sale.faction=1;sale.delivery=7;sale.traderLedgerIndex=3;tc.figures[3]=sale;
            {auto limited=tc;limited.services->traderLedgers->at(3).soldGoods[25]=4;
                const auto strict=originalTraderExportCandidates(sale,limited);
                need(strict&&*strict,"strict export search retains the conservative candidate at the trader limit");
                limited.traderExportLimitHypothesis=true;
                const auto assumed=originalTraderExportCandidates(sale,limited);
                need(assumed&&!*assumed,"labelled export hypothesis excludes stock at the trader limit");}
            {auto closed=tc;closed.tradeBridge->partners[1].relationState=1;
                const auto candidates=originalTraderExportCandidates(sale,closed);
                need(candidates&&!*candidates,"nonzero previous relation state prevents an export candidate");}
            auto candidate=tc;auto sold=sale;
            need(originalTraderStationSale(sold,candidate)&&candidate.buildings->at(7).storage->at(0).amount==100&&
                candidate.goods->trade7[25]==100&&candidate.tradeBridge->partners[1].quotaUsed[25]==1&&
                candidate.tradeBridge->partners[0].quotaUsed[25]==1&&sold.traderSold==1&&
                candidate.services->traderLedgers->at(3).soldGoods[25]==1&&candidate.services->traderLedgers->at(3).income==30,
                "trader sale writes stock, goods, both quotas, figure and ledger on a private candidate");
            const auto stayed=originalFigureFirstUpdate(sale,crewRefs,&tc,0xc0);
            need(stayed.state&&stayed.state->action==8&&stayed.state->counter==0&&
                stayed.buildings->at(7).storage->at(0).amount==100&&tc.buildings->at(7).storage->at(0).amount==200,
                "successful sale with no import keeps the trader at the station without requiring an exit road");
            tc.migrationRoadEndpoints=std::array<int16_t,4>{1,2,8,9};
            const auto complete=originalFigureFirstUpdate(sale,crewRefs,&tc,0xc0);
            need(complete.state&&complete.state->action==8&&complete.state->counter==0&&
                complete.buildings->at(7).storage->at(0).amount==100&&complete.tradeBridge->exportIncome==30&&
                tc.buildings->at(7).storage->at(0).amount==200,
                "empty import search publishes the sale and leaves the trader at the station");
            tc.tradeBridge->partners[1].quotaUsed[25]=12;
            const auto quotaFull=originalFigureFirstUpdate(sale,crewRefs,&tc,0xc0);
            need(quotaFull.state&&quotaFull.state->action==9&&quotaFull.state->traderSold==0&&
                quotaFull.buildings->at(7).storage->at(0).amount==200&&!quotaFull.tradeBridge->changed,
                "trader leaves without a transfer when stocked exports have exhausted partner quota and no import qualifies");
            {auto selection=tc;auto waitingTrader=sale;waitingTrader.action=6;waitingTrader.counter=20;
                selection.figures[3]=waitingTrader;auto& station=selection.buildings->at(7);
                station.serviceCount=100;station.roadDistance=2;station.roadX=9;station.roadY=8;
                const auto noGoods=originalFigureFirstUpdate(waitingTrader,crewRefs,&selection,0xc0);
                need(noGoods.state&&noGoods.state->action==9&&noGoods.state->counter==0&&
                    noGoods.state->destinationX==8&&noGoods.state->destinationY==9&&noGoods.state->progress==waitingTrader.progress,
                    "trader with no modeled station goods starts home after its wait without moving in that update");
                selection.traderStationGoodsHypothesis.reset();
                need(!originalFigureFirstUpdate(waitingTrader,crewRefs,&selection,0xc0).state,
                    "strict station selection still refuses the no-goods hypothesis");}
            tc.tradeBridge->partners[1].quotaUsed[25]=0;
            tc.tradeBridge->partners[1].sells[0]=26;tc.tradeBridge->partners[1].quota[26]=12;tc.goods->policies[0].limit[26]=400;
            {auto unopened=tc;
                unopened.goods->policies[0].trade[26]=9; // 5DEFFD: newly built station
                const auto candidates=originalTraderImportCandidates(sale,unopened);
                need(candidates&&!*candidates,"a newly built station does not buy an unconfigured commodity");
                unopened.goods->policies[0].trade[25]=8;
                const auto paused=originalTraderExportCandidates(sale,unopened);
                need(paused&&!*paused,"a paused sale does not attract a trader to its stored goods");
                unopened.goods->policies[0].trade[25]=7;
                unopened.goods->policies[0].trade[26]=5;
                unopened.buildings->at(7).workers=4;
                const auto buys=originalTraderImportCandidates(sale,unopened);
                const auto sells=originalTraderExportCandidates(sale,unopened);
                need(buys&&!*buys&&sells&&!*sells,"a station below half staffing cannot buy or sell");
            }
            tc.goods->policies[0].trade[26]=5;
            const auto importRefusal=originalFigureFirstUpdate(sale,crewRefs,&tc,0xc0);
            need(!importRefusal.state&&importRefusal.status==OriginalFigureUpdateStatus::TraderImportAfterExport&&
                tc.buildings->at(7).storage->at(0).amount==200,"a possible import keeps both sides of the transaction uncommitted");
            {auto purchase=tc;auto& p=purchase.tradeBridge->partners[1];p.quotaUsed[25]=12;p.sells={14,0,0,0};
                p.quota[14]=12;p.basePrice[14]=120;p.price[14]=p.previousPrice[14]=60;
                auto& policy=purchase.goods->policies[0];policy.trade[14]=5;policy.limit[14]=400;
                purchase.buildings->at(7).storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
                auto buyer=sale;buyer.amount=0;purchase.figures[3]=buyer;
                auto strict=purchase;strict.traderStationGoodsHypothesis.reset();
                const auto withheld=originalFigureFirstUpdate(buyer,crewRefs,&strict,0xc0);
                need(!withheld.state&&withheld.status==OriginalFigureUpdateStatus::TraderImportAfterExport&&strict.goods->trade5[14]==0,
                    "strict caller retains the positive import refusal without writing stock");
                {auto debt=purchase;auto debtBuyer=buyer;debt.tradeBridge->treasuryAtPassStart=-2000;
                 const auto blocked=originalTraderImportCandidates(debtBuyer,debt);
                 need(blocked&&!*blocked&&!originalTraderStationPurchase(debtBuyer,debt)&&debt.goods->trade5[14]==0,"imports at debt floor leave stock untouched");
                 debt.tradeBridge->treasuryAtPassStart=-1999;
                 need(originalTraderStationPurchase(debtBuyer,debt)&&debt.tradeBridge->importExpense==60&&
                      !originalTraderImportFunds(*debt.tradeBridge),"one purchase crosses the floor then stops further buying");}
                {auto dual=purchase;auto& partner=dual.tradeBridge->partners[1];partner.quotaUsed[25]=0;partner.sells={14,19,0,0};
                 partner.quota[19]=12;partner.price[19]=partner.previousPrice[19]=36;partner.basePrice[19]=72;
                 auto& config=dual.goods->policies[0];config.trade[19]=5;config.limit[19]=400;config.tradeCursor[0]=20;
                 dual.buildings->at(7).storage->at(0)={25,200,400};dual.goods->trade7[25]=200;
                 auto both=buyer;dual.figures[3]=both;
                 const auto result=originalFigureFirstUpdate(both,crewRefs,&dual,0xc0);
                 need(result.state&&result.state->traderSold==1&&result.state->amount==1&&result.tradeBridge&&
                      result.tradeBridge->exportIncome==30&&result.tradeBridge->importExpense==60&&
                      result.goods->trade7[25]==100&&result.goods->trade5[14]==100&&result.goods->trade5[19]==0&&
                      result.goods->policies[0].tradeCursor[0]==15&&result.services->traderLedgers->at(3).soldGoods[25]==1&&
                      result.services->traderLedgers->at(3).purchasedGoods[14]==1&&dual.goods->trade7[25]==200,
                      "one trader sells pottery then selects raw lacquer before hemp by the saved import cursor");
                 {auto full=dual;full.buildings->at(7).storage->at(1)={14,400,400};auto select=buyer;
                  need(originalTraderStationPurchase(select,full)&&full.goods->trade5[19]==100&&full.goods->trade5[14]==0,
                       "a full first import candidate is skipped for the next configured commodity");}
                 {auto personal=dual;personal.services->traderLedgers->at(3).purchasedGoods[14]=4;auto select=buyer;
                  need(originalTraderStationPurchase(select,personal)&&personal.goods->trade5[19]==100&&personal.goods->trade5[14]==0,
                       "the current trader's exhausted lacquer allowance advances to hemp");
                  personal=dual;personal.services->traderLedgers->at(4).purchasedGoods[14]=4;select=buyer;
                  need(originalTraderStationPurchase(select,personal)&&personal.goods->trade5[14]==100,
                       "another trader's exhausted allowance does not affect this trader");}
                 auto later=dual;later.goods->policies[0].tradeCursor[0]=15;auto select=buyer;
                 need(originalTraderStationPurchase(select,later)&&later.goods->trade5[19]==100&&later.goods->trade5[14]==0&&
                      later.goods->policies[0].tradeCursor[0]==20,
                      "import cursor selects hemp first when it follows raw lacquer");}
                const auto received=originalFigureFirstUpdate(buyer,crewRefs,&purchase,0xc0);
                need(received.state&&received.state->action==8&&received.state->amount==1&&
                    received.buildings->at(7).storage->at(0).resource==14&&received.buildings->at(7).storage->at(0).amount==100&&
                    received.goods->trade5[14]==100&&received.tradeBridge->importExpense==60&&
                    received.tradeBridge->partners[1].quotaUsed[14]==1&&received.tradeBridge->partners[0].quotaUsed[14]==1&&
                    received.services->traderLedgers->at(3).purchasedGoods[14]==1&&purchase.goods->trade5[14]==0,
                    "single eligible import credits the station, debits its ledger and preserves the input context");
                OriginalCombinedState imported;imported.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
                imported.buildingContext->trade=bc.trade;imported.buildingContext->accounting.emplace();imported.buildingContext->accounting->buckets.emplace();
                imported.buildingContext->treasury=500;imported.figures=purchase;imported.figures.tradeBridge=received.tradeBridge;
                need(originalCombinedCommitTrader(imported)&&*imported.buildingContext->treasury==440&&
                    imported.buildingContext->accounting->expensesOther==60&&imported.buildingContext->accounting->buckets->imports==60,
                    "import transaction publishes its expense and both partner quotas with the completed pass");}
            bc.accounting->buckets.emplace();city.figures=std::move(candidate);need(originalCombinedCommitTrader(city)&&*bc.treasury==530&&
                bc.accounting->incomeOther==30&&bc.accounting->income==30&&bc.trade->partners[1].quotaUsed[25]==1&&
                bc.trade->partners[0].quotaUsed[25]==1&&bc.accounting->buckets->exports==30,"completed figure pass publishes trade quota and accounting together");
        }
        context.buildings->erase(7);context.figures[3]=returning;
        const auto exited=originalFigureFirstUpdate(returning,crewRefs,&context,0xc0);
        need(exited.state&&exited.state->action==6&&exited.state->alive==2,
            "trader action9 entry arrival marks action6 and removal after the same movement call");
        context.empireTraders.emplace();context.empireTraders->at(0).figures={3,77,3};context.empireTraders->at(0).active=5;
        auto removed=*exited.state;context.figures[3]=removed;
        need(originalFigureRemoveArrivedWorker(removed,context)&&!removed.alive&&context.empireTraders->at(0).active==0&&
            context.empireTraders->at(0).figures==std::array<int16_t,3>{0,77,3}&&context.freeSlots.back()==3,
            "trader cleanup clears active empire word and only the first matching of three serialized trader slots");
        auto orphan=crew;orphan.progress=2;orphan.direction=2;orphan.counter=0;context.figures[2]=orphan;context.modelSpeeds[47]=6;
        context.figures.emplace(0,OriginalFigure{});
        context.figures.at(3).x=orphan.x;context.figures.at(3).y=orphan.y;
        const auto orphaned=originalFigureFirstUpdate(orphan,crewRefs,&context,0xc0);
        need(orphaned.state&&orphaned.state->alive==2&&orphaned.state->progress==3&&orphaned.state->image==(14u<<14),
            "crew with removed trader still runs its self-speed substep before state2 death image and dispatcher cleanup");
    }
    {
        auto group=archive;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        group.imageIndex[101]=101;group.sprites[100].animationSpriteCount=12;group.sprites[100].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> refs{{38,&group},{39,&group}};
        OriginalFigureUpdateContext context;context.cropBase=8627;context.terrain.assign(51984,0xc0);context.cellHeads.assign(51984,0);
        auto supplier=one;supplier.type=26;supplier.action=8;supplier.owner=8;supplier.counter=2;supplier.frame=11;supplier.variant=0;
        context.figures[supplier.slot]=supplier;context.buildings.emplace();OriginalFigureBuildingLink owner;owner.type=0xc0;owner.alive=1;
        context.buildings->emplace(8,owner);
        {auto images=group;images.imageIndex[(0x4e68&511)-1]=101;
            const std::map<uint32_t,const SG3Archive*> deathRefs{{39,&images}};
            auto struck=supplier;struck.action=4;struck.counter=3;struck.frame=7;struck.route=3;
            auto c=context;c.figures[struck.slot]=struck;c.buildings->at(8).suppliers=2;
            const auto hit=originalFigureFirstUpdate(struck,deathRefs,&c,0xc0);
            need(hit.state&&hit.state->counter==4&&hit.state->frame==7&&hit.state->route==3&&
                 hit.state->image==(39u<<14)+100+16&&(!hit.buildings||hit.buildings->at(8).suppliers==2),
                 "struck farmer uses the corpse counter and family death image without moving or releasing its farm");
            struck.alive=2;c.figures[struck.slot]=struck;
            const auto dying=originalFigureFirstUpdate(struck,deathRefs,&c,0xc0);
            need(dying.state&&dying.state->alive==2&&dying.state->counter==4&&dying.buildings->at(8).suppliers==1,
                 "farmer marked dead earlier in the pass still runs the virtual and releases its task");
            struck.alive=1;struck.counter=127;struck.stationary=2;c.figures[struck.slot]=struck;c.buildings->at(8).harvestFarmers=3;
            const auto expired=originalFigureFirstUpdate(struck,deathRefs,&c,0xc0);
            need(expired.state&&expired.state->alive==2&&expired.state->counter==127&&expired.buildings->at(8).harvestFarmers==2,
                 "expired farmer corpse releases its harvest task once");}
        {auto food=context;auto companion=supplier;companion.type=25;companion.owner=8;companion.leaderLink=9;
            companion.resource=28;companion.subtype=1;companion.variant=0;food.figures[companion.slot]=companion;
            OriginalFigure leader;leader.slot=9;leader.alive=2;food.figures[9]=leader;food.stallParents[8]=10;food.stallFoodPickupEmptyHypothesis=true;
            OriginalFigureBuildingLink market;market.type=59;market.marketQuality=0;market.marketGoods=0;
            market.marketStorage=std::vector<OriginalStorageCompartment>{{28,0,800}};food.buildings->emplace(10,market);
            const auto credited=originalFigureFirstUpdate(companion,refs,&food,0x88);
            need(credited.state&&credited.state->alive==2&&credited.buildings->at(10).marketStorage->at(0).amount==100&&
                 credited.buildings->at(10).marketQuality==20&&credited.buildings->at(10).marketGoods==100,
                 "first grade-one food companion credits an empty market with quality20");
            {auto struck=companion;struck.action=4;struck.alive=2;struck.counter=6;
             auto active=food;active.figures.at(9).type=24;active.figures.at(9).alive=1;
             active.figures.at(9).progress=16;active.figures.at(9).frame=7;
             active.figures[struck.slot]=struck;
             const auto pass=originalFigureFirstUpdate(struck,refs,&active,0x88);
             const auto group=originalFigureImageGroup(0x4e30,refs);
             need(pass.state&&group&&pass.state->alive==2&&pass.state->frame==7&&
                  pass.state->counter==6&&pass.state->image==group->first+24&&
                  (!pass.buildings||pass.buildings->at(10).marketGoods==0),
                  "struck market companion follows the live buyer and draws its death frame before removal");}
            companion.subtype=2;food.figures[companion.slot]=companion;
            food.buildings->at(10).marketStorage->at(0).amount=100;food.buildings->at(10).marketQuality=20;
            const auto mixed=originalFigureFirstUpdate(companion,refs,&food,0x88);
            need(mixed.state&&mixed.buildings->at(10).marketStorage->at(0).amount==200&&
                 mixed.buildings->at(10).marketQuality==30,"mixed grade-one and grade-two food weights quality by stock");
            companion.subtype=4;food.figures[companion.slot]=companion;food.buildings->at(10).type=60;
            food.buildings->at(10).marketStorage->at(0).amount=0;food.buildings->at(10).marketQuality=0;
            const auto grand=originalFigureFirstUpdate(companion,refs,&food,0x88);
            need(grand.state&&grand.buildings->at(10).marketStorage->at(0).amount==100&&grand.buildings->at(10).marketQuality==80,
                 "first grade-four food companion credits the grand market at quality80");}
        {auto food=context;auto buyer=supplier;buyer.type=24;buyer.action=6;buyer.delivery=9;buyer.direction=2;buyer.progress=19;
            buyer.route=1;buyer.routeCursor=buyer.routeLength=0;buyer.homeX=4;buyer.homeY=5;
            food.figures[buyer.slot]=buyer;food.buildings->at(8).type=66;food.buildings->at(8).stallSupplier=int16_t(buyer.slot);
            (*food.buildings)[9].type=53;food.buildings->at(9).alive=1;food.models[24]={};food.modelSpeeds[24]=6;
            food.services.emplace();food.services->directions.resize(500000);food.services->routeOwners[1]=int16_t(buyer.slot);
            {auto struck=buyer;struck.action=4;struck.counter=3;
                auto images=group;
                images.imageIndex[(0x4c25&511)-1]=101;
                const std::map<uint32_t,const SG3Archive*> deathRefs{{38,&images}};
                const auto update=originalFigureFirstUpdate(struck,deathRefs,&food,0x88);
                need(update.state&&update.state->counter==4&&update.state->frame==0&&
                     update.state->image==(38u<<14)+100+16&&update.state->route==struck.route,
                     "struck food supplier uses its stall death group and half-counter without advancing its route");}
            need(!originalFigureFirstUpdate(buyer,refs,&food,0x88).state,"strict food supplier arrival retains transfer refusal");
            food.stallFoodPickupEmptyHypothesis=true;const auto returned=originalFigureFirstUpdate(buyer,refs,&food,0x88);
            need(returned.state&&returned.state->action==7&&returned.state->alive==1&&returned.state->destinationX==4&&
                 returned.state->destinationY==5&&returned.state->route==0&&returned.state->frame==0,
                 "empty pickup hypothesis returns food supplier home after route release");}
        const auto supplied=originalFigureFirstUpdate(supplier,refs,&context,0x88);
        need(supplied.state&&supplied.state->counter==1&&supplied.state->action==8&&supplied.state->frame==0&&
            supplied.state->movementMode==17&&supplied.state->hidden==0&&supplied.state->freeMovement==0&&
            supplied.state->image==(39u<<14)+100,"supplier countdown2 becomes1 before action8 family and SG wrap");
        {auto lost=context;auto& farm=lost.buildings->at(8);farm.alive=4;farm.type=193;
            farm.suppliers=1;farm.harvestFarmers=2;
            const auto retired=originalFigureFirstUpdate(supplier,refs,&lost,0x88);
            need(retired.state&&retired.state->alive==2&&retired.state->counter==1&&retired.buildings&&
                 retired.buildings->at(8).suppliers==0&&retired.buildings->at(8).harvestFarmers==2,
                 "a tending farmer finishes its countdown step and releases the destroyed farm's tending count");}
        supplier.counter=1;need(!originalFigureFirstUpdate(supplier,refs,&context,0x88).state,
            "supplier expired countdown refuses destination virtual before any state or service output");
        supplier.delivery=9;auto& crop=(*context.buildings)[9];crop.type=0xc4;crop.alive=1;crop.primaryFigure=17;
        crop.cropDelivery=OriginalFigureBuildingLink::CropDelivery{0x103,0x12345678};
        {auto arriving=supplier;arriving.action=7;arriving.route=3;arriving.routeLength=0;arriving.routeCursor=0;arriving.direction=8;arriving.progress=20;
            arriving.destinationX=arriving.x;arriving.destinationY=arriving.y;crop.cell=100;context.modelSpeeds[26]=6;context.figures[arriving.slot]=arriving;
            context.services.emplace();context.services->directions.assign(500000,0);
            const auto entered=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(entered.state&&entered.state->action==8&&entered.state->counter==51,"farmer arriving at an assigned crop waits 51 updates using the destination virtual");
            context.terrain[100]|=0x100;const auto flooded=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(flooded.state&&flooded.state->counter==0,"crop terrain bit100 cancels the arrival wait");context.terrain[100]&=~0x100u;}
        {auto arriving=supplier;arriving.action=11;arriving.route=3;arriving.routeLength=0;arriving.routeCursor=0;arriving.direction=8;arriving.progress=20;
            arriving.destinationX=arriving.x;arriving.destinationY=arriving.y;crop.cell=100;context.modelSpeeds[26]=6;context.figures[arriving.slot]=arriving;
            context.services.emplace();context.services->directions.assign(500000,0);
            const auto entered=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(entered.state&&entered.state->action==12&&entered.state->counter==25,"assigned harvest field starts the 25-update wait");
            context.terrain[100]|=0x100;const auto flooded=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(flooded.state&&flooded.state->counter==0,"flooded harvest field cancels the wait");context.terrain[100]&=~0x100u;}
        for(int action:{7,11})for(int routeOwner:{int(supplier.slot),80}){
            auto blocked=context;blocked.services.emplace().directions.assign(500000,2);
            blocked.modelSpeeds[26]=6;blocked.terrain.assign(51984,0x80);blocked.terrain[10001]=0x108;
            blocked.movementMasks.assign(51984,0x10);
            auto farmer=supplier;farmer.action=uint8_t(action);farmer.direction=2;farmer.previousDirection=3;
            farmer.cell=10000;farmer.progress=19;farmer.route=3;farmer.routeCursor=0;farmer.routeLength=3;
            blocked.services->routeOwners[3]=int16_t(routeOwner);blocked.figures[farmer.slot]=farmer;
            const auto retry=originalFigureFirstUpdate(farmer,refs,&blocked,0x80);
            need(retry.state&&retry.state->alive==1&&retry.state->action==action&&retry.state->delivery==farmer.delivery&&
                 retry.state->route==0&&retry.services&&retry.services->routeOwners[3]==(routeOwner==int(farmer.slot)?0:routeOwner),
                 "a farmer releases a blocked path while retaining its assigned field and another route owner");}
        for(int action:{7,11}){
            auto lost=context;lost.services.emplace().directions.assign(500000,10);
            lost.modelSpeeds[26]=6;lost.buildings->at(8).suppliers=1;lost.buildings->at(8).harvestFarmers=1;
            auto farmer=supplier;farmer.action=uint8_t(action);farmer.stationary=action==11?2:0;
            farmer.direction=2;farmer.previousDirection=3;farmer.progress=19;farmer.route=3;farmer.routeLength=3;
            lost.figures[farmer.slot]=farmer;
            const auto retired=originalFigureFirstUpdate(farmer,refs,&lost,0x80);
            need(retired.state&&retired.state->alive==2&&retired.state->hidden==1&&retired.buildings&&
                 retired.buildings->at(8).suppliers==(action==7?0:1)&&retired.buildings->at(8).harvestFarmers==(action==11?0:1),
                 "a farmer with an unreachable destination hides and releases its matching task");}
        {auto arriving=supplier;arriving.action=13;arriving.route=3;arriving.routeLength=0;arriving.routeCursor=0;arriving.direction=8;arriving.progress=20;
            arriving.destinationX=arriving.x;arriving.destinationY=arriving.y;arriving.traderSold=57;arriving.stationary=2;context.figures[arriving.slot]=arriving;
            context.goods.emplace();context.buildings->at(8).industryInput=0;context.buildings->at(8).harvestFarmers=1;
            const auto returned=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(returned.state&&returned.state->alive==2&&returned.buildings->at(8).industryInput==57&&returned.buildings->at(8).harvestFarmers==0&&
                 returned.harvestProductionDelta&&*returned.harvestProductionDelta==std::vector<std::pair<uint8_t,uint32_t>>{{5,57}}&&context.buildings->at(8).industryInput==0,
                 "loaded farmer arrival credits its hold and production without mutating the input");
            {auto silk=context;silk.buildings->at(8).type=239;silk.buildings->at(9).type=28;
                const auto received=originalFigureFirstUpdate(arriving,refs,&silk,0xc0);
                need(received.state&&received.buildings->at(8).industryInput==57&&received.harvestProductionDelta&&
                     *received.harvestProductionDelta==std::vector<std::pair<uint8_t,uint32_t>>{{12,57}},
                     "silkworm harvest return credits raw silk to its shed");}
            auto full=context;full.buildings->at(8).industryInput=347;full.workerRoadExits[8]=std::make_pair(int16_t(1),int16_t(2));
            full.services->allocationSerial=7;full.speechCounters.emplace();full.speechCounts.emplace();full.speechCounts->at(254)=3;
            OriginalFigure empty;empty.slot=7;full.figures[7]=empty;full.freeSlots={7};
            const auto dispatched=originalFigureFirstUpdate(arriving,refs,&full,0xc0);
            need(dispatched.state&&dispatched.state->alive==2&&dispatched.buildings->at(8).industryInput==4&&
                 dispatched.buildings->at(8).primaryFigure==7&&dispatched.linkedWrites.at(7).type==19&&
                 dispatched.linkedWrites.at(7).amount==400&&dispatched.linkedWrites.at(7).subtype==5&&
                 dispatched.harvestProductionDelta&&dispatched.harvestProductionDelta->at(0).second==0,
                 "full crop hold dispatches a 400-unit cart from the selected road");
            full.workerRoadExits[8]=std::nullopt;
            const auto stranded=originalFigureFirstUpdate(arriving,refs,&full,0xc0);
            need(stranded.state&&stranded.buildings->at(8).industryInput==400&&stranded.allocationCount==0&&
                 stranded.harvestProductionDelta&&stranded.harvestProductionDelta->at(0).second==57,
                 "full crop hold without an adjacent road caps its stock and credits the farmer");
            auto multiFull=full;multiFull.buildings->at(8).type=193;
            multiFull.workerRoadExits[8]=std::make_pair(int16_t(1),int16_t(2));
            multiFull.buildings->at(8).storage=std::vector<OriginalStorageCompartment>{{5,380,400},{0,0,400},{0,0,400},{0,0,400},{0,0,400}};
            const auto multiCart=originalFigureFirstUpdate(arriving,refs,&multiFull,0xc0);
            need(multiCart.state&&multiCart.state->alive==2&&multiCart.buildings->at(8).storage->at(0).resource==0&&
                 multiCart.buildings->at(8).storage->at(0).amount==0&&multiCart.linkedWrites.at(7).subtype==5&&
                 multiCart.linkedWrites.at(7).amount==400&&multiCart.harvestProductionDelta->at(0).second==0,
                 "full multiple-crop bay clamps the deposit and dispatches its 400-unit cart");
            auto multi=context;multi.buildings->at(8).type=193;
            multi.buildings->at(8).storage=std::vector<OriginalStorageCompartment>{{7,100,400},{0,0,400},{5,200,400},{0,0,400},{0,0,400}};
            const auto stored=originalFigureFirstUpdate(arriving,refs,&multi,0xc0);
            need(stored.state&&stored.state->alive==2&&stored.buildings->at(8).storage->at(2).amount==257&&
                 stored.buildings->at(8).storage->at(1).resource==0&&stored.harvestProductionDelta->at(0).second==57,
                 "multiple crop hold prefers a matching bay over an earlier empty bay");
            for(auto& bay:*multi.buildings->at(8).storage)bay={7,100,400};
            const auto noBay=originalFigureFirstUpdate(arriving,refs,&multi,0xc0);
            need(noBay.state&&noBay.state->alive==2&&!noBay.harvestProductionDelta,
                 "multiple crop hold with no matching or empty bay retires the farmer without production credit");
            context.goods.reset();}
        const auto delivered=originalFigureFirstUpdate(supplier,refs,&context,0x88);
        need(delivered.state&&delivered.state->action==6&&delivered.state->counter==0&&delivered.state->hidden==0&&
            delivered.buildings->at(9).primaryFigure==0&&delivered.buildings->at(9).cropDelivery->flags==0x143&&
            delivered.buildings->at(9).cropDelivery->pending==0&&context.buildings->at(9).primaryFigure==17,
            "Millet callback completes delivery preserving unrelated flags and publishes all three building writes atomically");
        std::vector<uint8_t> cropBytes(324);cropBytes[1]=128;cropBytes[2]=5;cropBytes[4]=1;cropBytes[18]=0xc4;
        for(size_t at:{184u,186u,314u,316u,322u})cropBytes[at]=1;
        cropBytes[290]=3;cropBytes[291]=1;cropBytes[318]=0x78;cropBytes[319]=0x56;cropBytes[320]=0x34;cropBytes[321]=0x12;
        cropBytes[127]=0xf9;cropBytes[128]=cropBytes[129]=cropBytes[130]=255;
        OriginalBuildingProfile cropProfile;cropProfile.status=OriginalBuildingStatus::Complete;cropProfile.parsedRecords=4000;
        cropProfile.slotTypes[9]=0xc4;OriginalBuildingFootprint cf;cf.slot=9;cropProfile.footprints.push_back(cf);
        const auto cropLink=originalFigureBuildingLinks(cropBytes,cropProfile);
        need(cropLink&&cropLink->at(9).cropDelivery&&cropLink->at(9).cropDelivery->pending==0x12345678&&
            cropLink->at(9).cropDelivery->flags==0x103&&cropLink->at(9).watchRisk==-7,
            "crop serializer frames embedded flags and full-width pending separately from signed common risk");
        cropBytes[314]=2;cropProfile.liveTypeCounts[0xc4]=1;
        const auto version2Link=originalFigureBuildingLinks(cropBytes,cropProfile);
        const auto version2Inputs=originalBuildingUpdateInputs(cropBytes,cropProfile);
        need(version2Link&&version2Link->at(9).cropDelivery&&version2Link->at(9).cropDelivery->pending==0x12345678&&
             version2Inputs&&version2Inputs->at(9).industry,
             "crop parent version2 retains the same industrial data and delivery fields");
        cropBytes[70]=0xf9;cropBytes[71]=255;cropBytes[72]=0x34;cropBytes[73]=0x12;cropBytes[56]=7;
        const auto riskLink=originalFigureBuildingLinks(cropBytes,cropProfile);
        need(riskLink&&riskLink->at(9).fireRisk==-7&&riskLink->at(9).damageRisk==0x1234&&riskLink->at(9).parent==7,
            "common5 Inspector risk and parent fields use literal68/70/54 wire offsets");
        std::vector<uint8_t> marketBytes(450);marketBytes[1]=128;marketBytes[2]=5;marketBytes[18]=0x3b;
        marketBytes[184]=marketBytes[186]=1;marketBytes[314]=2;marketBytes[400]=6;
        for(unsigned n=0;n<6;++n){marketBytes[316+14*n]=1;marketBytes[326+14*n]=0x90;marketBytes[327+14*n]=1;}
        marketBytes[318]=28;marketBytes[322]=0x23;marketBytes[323]=1;marketBytes[426]=40;marketBytes[264]=0x34;marketBytes[265]=0x12;
        auto marketProfile=cropProfile;marketProfile.slotTypes[9]=0x3b;
        const auto marketLink=originalFigureBuildingLinks(marketBytes,marketProfile);
        need(marketLink&&marketLink->at(9).marketStorage&&marketLink->at(9).marketStorage->at(0).amount==291&&
            marketLink->at(9).marketStorage->at(0).resource==28&&marketLink->at(9).marketDemand->at(1)==0x1234&&*marketLink->at(9).marketQuality==40,
            "Market frames each14-byte compartment and reads demand tail78/quality tail242 after storage2 and child6");
        marketBytes[18]=0x36;marketBytes[292]=0x34;marketBytes[293]=0x12;auto warehouseProfile=marketProfile;warehouseProfile.slotTypes[9]=0x36;
        const auto warehouseLink=originalFigureBuildingLinks(marketBytes,warehouseProfile);
        need(warehouseLink&&warehouseLink->at(9).secondaryFigures[1]==0x1234,
            "warehouse embedded6C figure link uses data1 wire108 after the common5 body");
        auto returning=supplier;returning.action=6;returning.counter=0;context.figures[returning.slot]=returning;
        auto& hold=context.buildings->at(8);hold.type=0xc1;hold.cropSearchComplete=true;hold.suppliers=2;hold.roadX=7;hold.roadY=8;
        crop.primaryFigure=0;context.services.emplace();context.services->directions.assign(500000,0);
        const auto noCrop=originalFigureFirstUpdate(returning,refs,&context,0x88);
        need(noCrop.state&&noCrop.state->action==9&&noCrop.state->hidden==1&&noCrop.state->counter==0&&
            noCrop.state->destinationX==7&&noCrop.state->destinationY==8&&*noCrop.buildings->at(8).suppliers==1,
            "expired supplier with no reciprocally linked crop returns to owner road and decrements carried supplier count");
        crop.primaryFigure=int16_t(returning.slot);
        need(!originalFigureFirstUpdate(returning,refs,&context,0x88).state&&*context.buildings->at(8).suppliers==2,
            "linked crop search refuses missing calendar and availability rather than treating delivery completion as no crop");
        context.crops.emplace();context.crops->month=6;crop.destinationEnabled=1;crop.cell=100;crop.x=9;crop.y=10;
        const auto selectedCrop=originalFigureFirstUpdate(returning,refs,&context,0x88);
        need(selectedCrop.state&&selectedCrop.state->action==7&&selectedCrop.state->delivery==9&&selectedCrop.state->destinationX==9&&
            selectedCrop.state->destinationY==10&&selectedCrop.state->hidden==1&&*selectedCrop.buildings->at(8).suppliers==2&&
            selectedCrop.buildings->at(9).primaryFigure==int(returning.slot),"first available reciprocal Millet selects destination without clearing links or supplier count");
        context.crops->month=10;auto& laterCrop=(*context.buildings)[10];laterCrop=crop;laterCrop.type=0xc6;
        need(originalFigureSupplierCrop(returning,context)==0,"first Millet out of season returns home even when later reciprocal crop is in season");
        context.crops->disabled[0xc4]=1;
        need(originalFigureSupplierCrop(returning,context)==10,"disabled first crop is skipped before selecting later in-season candidate");
        context.crops->unavailable[3]=1;need(originalFigureSupplierCrop(returning,context)==0,"resource availability independently excludes reciprocal candidates");
        context.crops->unavailable[3]=0;context.terrain[100]|=0x100;
        need(originalFigureSupplierCrop(returning,context)==0,"crop terrain100 excludes otherwise qualified reciprocal candidate");
        need(originalFigureCropInSeason(0xc4,6)==true&&originalFigureCropInSeason(0xc4,9)==true&&originalFigureCropInSeason(0xc4,10)==false&&
            originalFigureCropInSeason(0xc4,5)==false&&originalFigureCropInSeason(0xc2,6)==true&&!originalFigureCropInSeason(0xc1,6),"crop month intervals are half-open and unknown rows refuse");
        OriginalFigureBuildingLink market,house;market.type=0x3b;market.marketQuality=60;market.marketDemand=std::array<int16_t,7>{};
        market.marketStorage=std::vector<OriginalStorageCompartment>{{28,3,400},{28,20,400},{19,7,400},{19,30,400},{13,40,400},{0,0,400}};
        house.type=7;house.residents=10;house.accepting=1;house.size=1;house.houseModel=4;house.foodQuality=20;house.houseGoods=std::array<int16_t,12>{};
        for(unsigned col=9;col<=13;++col)context.houseMarketModels[col][5]=col==9?12:0;
        {auto potteryMarket=market,potteryHouse=house;auto potteryContext=context;
            potteryMarket.marketStorage->at(5)={25,100,400};potteryContext.houseMarketModels[10][5]=8;int count=0;
            need(originalFigureMarketHouse(potteryMarket,potteryHouse,potteryContext,count)&&count==1&&
                 potteryHouse.houseGoods->at(2)==10&&potteryMarket.marketStorage->at(5).amount==90,
                 "market walker delivers pottery to the house and debits the market");}
        int served=0;need(originalFigureMarketHouse(market,house,context,served)&&served==1&&house.houseGoods->at(0)==5&&house.houseGoods->at(1)==12&&
            *house.foodQuality==60&&market.marketStorage->at(0).amount==0&&market.marketStorage->at(0).resource==28&&market.marketStorage->at(1).amount==18&&
            market.marketStorage->at(2).amount==0&&market.marketStorage->at(3).amount==25&&market.marketDemand->at(1)==2000&&*market.marketGoods==83,
            "Market distributes food and hemp, consumes smallest compartments first and carries demand/quality atomically without clearing exhausted resource");
        market.marketDemand->at(1)=INT16_MIN;house.residents=0;house.type=7;
        need(originalFigureMarketHouse(market,house,context,served)&&served==1&&market.marketDemand->at(1)==INT16_MIN,
            "Market non-elite empty house returns0 without touching demand");
        house.type=7;house.residents=2;house.houseGoods->fill(0);house.foodQuality=0;market.marketStorage->assign(6,{0,0,400});
        market.marketStorage->at(0)={28,1,800};market.marketQuality=60;
        need(originalFigureMarketHouse(market,house,context,served)&&*market.marketQuality==0&&*house.foodQuality==60,
            "last food allocation clears Market quality but uses entry quality for that house callback");
        auto delegated=one;delegated.type=34;delegated.action=6;delegated.owner=8;delegated.counter=10;delegated.searchCounter=99;
        context.figures[delegated.slot]=delegated;context.buildings->at(8).type=0xd3;context.models[34]={};context.models[34][15]=36;
        const auto waiting=originalFigureFirstUpdate(delegated,refs,&context,0xc0);
        need(waiting.state&&waiting.state->counter==9&&waiting.state->hidden==1&&waiting.state->frame==0&&
            waiting.state->searchCounter==0&&waiting.state->movementMode==18&&waiting.state->roamLimit==3456,
            "D3 countdown clears search byte and writes model15 times96 before hidden image");
        {
            auto tax=context;
            tax.buildings->at(8).type=125;
            auto& admin=(*tax.buildings)[11];admin.type=209;admin.alive=1;admin.workers=1;
            tax.models[27][15]=36;tax.view=4;
            auto official=delegated;official.type=27;official.action=4;official.alive=2;
            official.frame=11;official.counter=126;official.secondaryImage=77;
            official.freeMovement=1;official.hidden=1;official.direction=6;
            tax.figures[official.slot]=official;
            auto deathArchive=group;
            deathArchive.imageIndex[0x42-1]=101;
            const auto death=originalFigureFirstUpdate(official,{{38,&deathArchive}},&tax);
            need(death.state&&death.state->image==(38u<<14)+111&&death.state->secondaryImage==77&&
                 death.state->alive==2&&death.state->counter==127&&death.state->frame==12&&
                 !death.state->freeMovement&&!death.state->hidden&&death.state->movementMode==7,
                 "struck tax official runs its final virtual and clamps the linear death image");
        }
        for(uint8_t type:{23,28}){
            auto service=context;
            auto victim=one;victim.type=type;victim.action=4;victim.alive=2;victim.owner=8;
            victim.frame=11;victim.counter=5;victim.secondaryImage=77;
            auto& home=service.buildings->at(8);home.type=type==23?60:72;
            home.primaryFigure=int16_t(victim.slot);home.alive=1;
            service.figures[victim.slot]=victim;service.models[type][15]=36;
            service.modelSpeeds[type]=6;service.view=6;
            const auto removed=originalFigureFirstUpdate(victim,refs,&service);
            need(removed.state&&removed.state->counter==6&&removed.state->frame==0&&
                 removed.state->image==(38u<<14)+24&&removed.state->secondaryImage==77&&
                 figureImage(originalFigureImageInputs(*removed.state),refs,0,6).image==removed.state->image,
                 "market and water walkers retain the same death image at a rotated view");
        }
        auto roamer=one;roamer.type=30;roamer.progress=7;roamer.direction=2;roamer.roamState=1;roamer.roamSteps=2688;
        roamer.subX=600;roamer.subY=1040;const auto roaming=originalFigureRoam(roamer,6,0xc0,context);
        need(roaming.state&&roaming.state->roamSteps==2694&&roaming.state->progress==8&&roaming.state->subX==601&&
            roaming.state->route==roamer.route,"roam increments distance by speed6 while moving exactly one substep without allocating a route");
        roamer.progress=19;const auto segment=originalFigureRoam(roamer,6,0xc0,context);
        need(!segment.state&&segment.status==OriginalFigureUpdateStatus::SegmentService,
            "roam segment refuses owner/grid service and road choice atomically");
        auto free=one;free.slot=2;free.x=5;free.y=6;free.cell=10000;free.subX=100;free.subY=120;free.next=0;
        free.freeRemainingX=1;free.freeRemainingY=0;free.freeError=-1;free.freeAxis=1;free.freeTargetX=101;free.freeTargetY=120;free.raise=1;
        auto companion=free;companion.slot=3;companion.next=2;context.figures={{2,free},{3,companion}};context.cellHeads[10000]=3;
        const auto walked=originalFigureFreeStep(free,context);
        need(walked&&!walked->second&&walked->first.subX==101&&walked->first.freeRemainingX==0&&walked->first.raise==0&&
            walked->first.x==5&&walked->first.y==6&&walked->first.cell==10000&&context.figures.at(3).next==2,
            "last free step moves and relinks but does not report arrival until next call");
        const auto arrived=originalFigureFreeStep(walked->first,context);
        need(arrived&&arrived->second&&arrived->first.subX==101,"free arrival tests zero remaining before attempting another step");
        need(originalFigureFollowerSteps(13,2)==2&&originalFigureFollowerSteps(13,3)==1&&
            originalFigureMovementSteps(13,3).first==3,"follower speed13 observes two then one rather than mutating leader's route schedule");
        context.models[76]={};context.models[76][0]=6;context.models[40]={};context.models[40][0]=2;context.models[40][2]=3;context.models[40][5]=6;
        auto hunter=one;hunter.type=40;hunter.alive=1;
        need(originalFigurePheasantThreat(hunter,context)==false,"category6 versus category2 relation byte is false even with nonzero Hunter attacks");
        context.models[76][0]=5;need(!originalFigurePheasantThreat(hunter,context),"uncited predator relation does not inherit the prey table fact");
        auto inspector=one;inspector.type=39;inspector.action=8;inspector.owner=8;context.figures[inspector.slot]=inspector;
        context.modelSpeeds[39]=8;
        context.models[39]={};context.buildings->at(8).type=0x7c;context.buildings->at(8).primaryFigure=int16_t(inspector.slot);
        const auto withheld=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(!withheld.state&&withheld.status==OriginalFigureUpdateStatus::InspectorFireContext,
            "inspector action8 requires the serialized count before publishing counter or movement");
        inspector.x=5;inspector.y=6;inspector.cell=10000;inspector.subX=100;inspector.subY=120;
        inspector.next=0;inspector.direction=2;inspector.progress=7;inspector.roamState=1;
        inspector.roamSteps=10;inspector.searchCounter=19;context.models[39][15]=40;
        context.figures={{inspector.slot,inspector}};context.cellHeads[10000]=uint16_t(inspector.slot);context.services.emplace();
        context.services->fireCount=0;
        const auto noFire=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(noFire.state&&noFire.state->searchCounter==19&&noFire.state->roamSteps==18&&noFire.state->progress==8&&
            noFire.state->subX==101&&noFire.state->frame==uint8_t(inspector.frame+1)&&noFire.state->hidden==0&&
            noFire.services->fireCount==0,"serialized zero fire count preserves search byte and performs Inspector action8 roam before SG frame advance");
        inspector.searchCounter=18;context.services->fireCount=1;
        const auto positiveFire=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(positiveFire.state&&positiveFire.state->searchCounter==19&&positiveFire.state->roamSteps==18,
            "positive saved fire count increments search byte before its new-value20 search threshold");
        inspector.searchCounter=19;const auto searchFire=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(!searchFire.state&&searchFire.status==OriginalFigureUpdateStatus::InspectorFireSearch&&context.figures.at(inspector.slot).searchCounter==19,
            "Inspector fire target search at20 remains explicitly unported and publishes no partial counter or movement");
        {
            auto distant=context;
            for(const auto& entry:*distant.buildings)distant.buildingBurning[entry.first]=0;
            auto& site=distant.buildings->at(8);
            site.x=inspector.x+26;site.y=inspector.y+26;distant.buildingBurning[8]=1;
            const auto patrolling=originalFigureFirstUpdate(inspector,refs,&distant,0xc0);
            need(patrolling.state&&patrolling.state->searchCounter==20&&patrolling.state->roamSteps==18,
                 "a fire beyond 25 cells leaves the inspector patrolling with its incremented search counter");
            site.x=inspector.x+25;site.y=inspector.y+25;
            const auto nearby=originalFigureFirstUpdate(inspector,refs,&distant,0xc0);
            need(!nearby.state&&nearby.status==OriginalFigureUpdateStatus::InspectorFireSearch,
                 "a fire at the diagonal Chebyshev limit requires target selection");
            distant.buildingBurning.erase(8);
            need(!originalInspectorOutsideFireRange(inspector,distant),"missing local fire state cannot exclude a target");
        }
        {
            auto response=context;response.inspectorFireRegistry=std::vector<size_t>{8,9};response.inspectorFireFields.emplace();
            auto& first=response.buildings->at(8);first.alive=1;first.parent=0;first.roadDistance=1;
            first.x=10;first.y=10;first.roadX=9;first.roadY=10;response.buildingBurning[8]=5;
            auto second=first;second.x=0;second.y=10;response.buildings->operator[](9)=second;response.buildingBurning[9]=5;
            response.inspectorFireFields->operator[](8)={0,0};response.inspectorFireFields->operator[](9)={0,0};
            need(originalInspectorFireTarget(inspector,response)==size_t(8),
                 "fire target selection retains the original registry order on equal distance");
            response.inspectorFireFields->at(8).second=42;
            need(originalInspectorFireTarget(inspector,response)==size_t(9),
                 "an already assigned fire is skipped in favor of an unassigned one");
            response.inspectorFireFields->at(8).second=0;
            auto dispatched=inspector;response.figures[dispatched.slot]=dispatched;
            need(originalInspectorDispatchFire(dispatched,response,8)&&dispatched.action==10&&dispatched.delivery==8&&
                 dispatched.destinationX==9&&dispatched.destinationY==10&&dispatched.searchCounter==0&&
                 response.inspectorFireFields->at(8).second==int(dispatched.slot),
                 "fire dispatch atomically links the nearest inspector and target road");
            response.figures[22]=dispatched;response.figures[22].slot=22;response.figures[22].type=79;
            need(!originalInspectorDispatchFire(dispatched,response,8),"an unbound formation inspector refuses selection");
        }
        {
            auto fighting=context;auto target=fighting.buildings->at(8);
            target.alive=1;target.x=4;target.y=4;fighting.buildings->operator[](9)=target;
            fighting.buildingBurning[9]=10;
            auto fighter=inspector;fighter.action=11;fighter.delivery=9;fighter.counter=36;fighter.amount=0;
            const auto tick=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(tick.state && tick.state->counter==35 && tick.state->amount==1 &&
                 tick.state->attackDirection==7 && tick.state->direction==fighter.direction,
                 "inspector faces the fire and advances the extinguishing timer without changing movement direction");
            fighter.counter=1;fighter.amount=11;
            need(!originalFigureFirstUpdate(fighter,refs,&fighting,0xc0).state,
                 "missing building chain keeps extinguishing completion transactional");
            fighting.activeSide=84;fighting.buildingOwners.assign(51984,0);
            fighting.buildings->at(9).type=3;fighting.buildings->at(9).nextBuilding=0;
            fighting.buildings->at(8).size=1;fighting.buildings->at(8).x=2;fighting.buildings->at(8).y=3;
            fighting.buildings->at(8).roadX=2;fighting.buildings->at(8).roadY=3;
            const auto finished=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(finished.state && finished.state->action==9 && finished.state->searchCounter==20 &&
                 finished.buildingBurning && finished.buildingBurning->at(9)==0 &&
                 fighting.buildingBurning.at(9)==10,
                 "an unlinked house fire is cleared transactionally before the inspector returns");
            fighting.buildings->at(9).alive=0;fighter.counter=36;
            const auto destroyed=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(destroyed.state && destroyed.state->action==9 && destroyed.buildingBurning &&
                 destroyed.buildingBurning->at(9)==0,
                 "a destroyed target forces the timer to its completion boundary");
            fighting.buildings->at(9).alive=1;fighter.counter=1;
            fighting.buildings->at(9).type=161;
            const auto ruin=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(ruin.state && ruin.state->action==9 && ruin.buildingBurning && ruin.buildingBurning->at(9)==0,
                 "an unlinked burning ruin uses its own type-equality virtual and is extinguished");
            {auto admin=fighting;auto responder=fighter;auto& building=admin.buildings->at(9);
                building.type=209;building.x=62;building.y=84;building.parent=0;building.nextBuilding=0;
                admin.buildingBurning[9]=10;responder.x=66;responder.y=91;responder.counter=36;responder.amount=11;
                const auto cleared=originalFigureFirstUpdate(responder,refs,&admin,0xc0);
                need(cleared.state&&cleared.state->action==9&&cleared.state->counter==0&&
                     cleared.buildingBurning&&cleared.buildingBurning->at(9)==0&&admin.buildingBurning.at(9)==10,
                     "administrative city at its seven-cell road distance clears its unlinked low fire transactionally");
                building.nextBuilding=10;
                need(!originalFigureFirstUpdate(responder,refs,&admin,0xc0).state,
                     "linked administrative fire remains refused without chain handling");
                admin.buildingBurning[9]=17;
                const auto high=originalFigureFirstUpdate(responder,refs,&admin,0xc0);
                need(high.state&&high.buildingBurning&&high.buildingBurning->at(9)==32,
                     "administrative high fire follows the original target-only terminal branch");}
            fighting.buildings->at(9).type=54;fighting.buildings->at(9).x=20;
            fighting.buildingBurning[9]=0;fighter.counter=36;fighter.amount=17;
            const auto reused=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(reused.state&&reused.state->action==9&&reused.state->counter==0&&
                 reused.state->delivery==9&&(!reused.buildingBurning||reused.buildingBurning->at(9)==0)&&
                 fighting.buildingBurning.at(9)==0,
                 "a reused distant nonburning warehouse resolves to itself and returns the inspector");
            fighting.buildings->at(9).alive=0;fighting.buildingBurning[9]=11;fighter.counter=0;fighter.amount=17;
            const auto destroyedWarehouse=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(destroyedWarehouse.state&&destroyedWarehouse.state->action==9&&destroyedWarehouse.state->counter==0&&
                 destroyedWarehouse.state->amount==18&&destroyedWarehouse.buildingBurning&&
                 destroyedWarehouse.buildingBurning->at(9)==0&&fighting.buildingBurning.at(9)==11,
                 "a destroyed warehouse with remaining fire completes its timer and clears the fire transactionally");
            {auto well=fighting;auto responder=fighter;auto& building=well.buildings->at(9);
                building.type=72;building.x=4;building.y=4;building.alive=1;
                well.buildingBurning[9]=5;responder.counter=1;responder.amount=35;
                need(!originalFigureFirstUpdate(responder,refs,&well,0xc0).state,
                     "strict inspector update refuses an unverified Well fire target");
                well.wellRankedReturn=true;
                const auto cleared=originalFigureFirstUpdate(responder,refs,&well,0xc0);
                need(cleared.state&&cleared.state->action==9&&cleared.buildingBurning&&
                     cleared.buildingBurning->at(9)==0&&well.buildingBurning.at(9)==5,
                     "a native unlinked Well fire clears transactionally before the inspector returns");
                building.nextBuilding=10;
                need(!originalFigureFirstUpdate(responder,refs,&well,0xc0).state,
                     "a linked Well still requires fire chain handling");}
            fighting.buildings->at(9).alive=1;fighting.buildingBurning[9]=0;
            for(const auto type:{2,3,17,36,40,53,54,124,161,233,235}){
                fighting.buildings->at(9).type=uint16_t(type);
                const auto result=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
                need(result.state&&result.state->action==9&&result.state->amount==18,
                     "an unlinked known Qin building resolves its low-fire response to itself");
            }
            fighting.buildings->at(9).type=235;fighting.buildings->at(9).parent=10;
            need(!originalFigureFirstUpdate(fighter,refs,&fighting,0xc0).state,
                 "a reused Qin building with a parent still refuses the unported chain");
            fighting.buildings->at(9).parent=0;fighting.buildings->at(9).type=71;
            need(!originalFigureFirstUpdate(fighter,refs,&fighting,0xc0).state,
                 "an unverified special target retains the original refusal");
            fighting.buildings->at(9).alive=1;
            fighting.buildings->at(9).type=161;fighting.buildings->at(9).x=4;fighting.buildingBurning[9]=10;
            fighting.buildings->at(9).nextBuilding=10;
            need(!originalFigureFirstUpdate(fighter,refs,&fighting,0xc0).state,
                 "a linked building fire requires the complete original chain");
            fighting.buildingBurning[9]=17;fighting.buildingBurning[10]=5;
            const auto high=originalFigureFirstUpdate(fighter,refs,&fighting,0xc0);
            need(high.state && high.state->action==9 && high.state->searchCounter==20 &&
                 high.buildingBurning && high.buildingBurning->at(9)==32 &&
                 fighting.buildingBurning.at(9)==17 &&
                 (!high.buildingBurning->count(10)||high.buildingBurning->at(10)==5),
                 "high fire sets only the target to 32 before the inspector returns");

        }
        inspector.searchCounter=255;const auto wrappedFire=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(wrappedFire.state&&wrappedFire.state->searchCounter==0,"Inspector search counter wraps as a byte before the unsigned20 comparison");
        inspector.searchCounter=19;context.services->fireCount=-1;
        need(originalFigureFirstUpdate(inspector,refs,&context,0xc0).state->searchCounter==19,
            "negative serialized fire count uses the signed less-than-one early return");
        context.buildings->at(8).roadAccess=0;context.buildings->at(8).roadX=9;context.buildings->at(8).roadY=6;
        context.buildings->at(8).x=2;context.buildings->at(8).y=3;context.buildings->at(8).size=1;
        context.cropBase=8627;context.activeSide=84;context.terrain.assign(51984,0);
        context.buildingOwners.assign(51984,0);context.terrain[8627+3*228+2]=0x40;
        inspector.route=3;inspector.roamSteps=3840;context.services->routeOwners[3]=int16_t(inspector.slot);
        const auto expiredRoam=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(expiredRoam.state&&expiredRoam.state->action==9&&expiredRoam.state->roamSteps==3848&&expiredRoam.state->progress==8&&
            expiredRoam.state->destinationX==9&&expiredRoam.state->route==0&&expiredRoam.services->routeOwners[3]==0,
            "Inspector queries current road despite stale cached access, then roams and releases its route");
        auto marketWalker=inspector;marketWalker.type=23;marketWalker.action=1;marketWalker.roamSteps=3840;marketWalker.route=3;
        context.models[23]={};context.models[23][15]=40;context.modelSpeeds[23]=6;
        auto& marketOwner=context.buildings->at(8);marketOwner.type=0x3b;marketOwner.size=1;marketOwner.x=2;marketOwner.y=3;marketOwner.marketGoods=10;
        context.cropBase=8627;context.terrain.assign(51984,0);context.terrain[10000]=0x40;context.figures[marketWalker.slot]=marketWalker;
        const auto marketReturn=originalFigureFirstUpdate(marketWalker,refs,&context,0x40);
        need(marketReturn.state&&marketReturn.state->action==2&&marketReturn.state->destinationX==5&&marketReturn.state->destinationY==6&&
            marketReturn.state->roamSteps==0&&marketReturn.state->progress==7&&marketReturn.state->route==0,
            "Market roam expiry chooses fourth role1 pavement at owner plus3,3 without a same-call movement step");
        marketOwner.type=60;marketOwner.x=2;marketOwner.y=3;marketOwner.roadX=2;marketOwner.roadY=6;
        context.terrain.assign(51984,0x80);context.buildingOwners.assign(51984,0);context.roadNetworks.assign(51984,0);
        for(int y=3;y<10;++y)for(int x=2;x<8;++x){const auto cell=8627+y*228+x;context.terrain[cell]=0x88;context.buildingOwners[cell]=8;}
        const size_t entrance=8627+6*228+2;context.terrain[entrance]=0xc8;context.roadNetworks[entrance]=1;
        auto point=marketOwner;point.x=5;point.y=6;
        const auto grandReturn=originalFigureRankedRoadTarget(point,context);
        need(grandReturn&&*grandReturn&&(*grandReturn)->first==2&&(*grandReturn)->second==6,
            "grand market road search maps interior candidates to the nearest descriptor entrance");
        const size_t center=8627+6*228+5;context.terrain[center]=0x40;context.buildingOwners[center]=0;
        auto centerRoad=originalFigureRankedRoadTarget(point,context);
        need(centerRoad&&*centerRoad&&(*centerRoad)->first==5&&(*centerRoad)->second==6,
            "an unowned center road stays at its original cell");
        OriginalFigureBuildingLink ordinaryRoadOwner;ordinaryRoadOwner.type=62;(*context.buildings)[9]=ordinaryRoadOwner;
        context.buildingOwners[center]=9;centerRoad=originalFigureRankedRoadTarget(point,context);
        need(centerRoad&&*centerRoad&&(*centerRoad)->first==5&&(*centerRoad)->second==6,
            "a center road owned by an offset-preserving building stays at its cell");
        context.buildingOwners[center]=8;const size_t right=8627+6*228+7;
        context.terrain[right]=0xc8;context.roadNetworks[right]=1;
        centerRoad=originalFigureRankedRoadTarget(point,context);
        need(centerRoad&&*centerRoad&&(*centerRoad)->first==7&&(*centerRoad)->second==6,
            "a market-owned center road maps to its nearest entrance");
        marketOwner.roadX=5;marketOwner.roadY=3;context.terrain.assign(51984,0x80);
        context.buildingOwners.assign(51984,0);context.roadNetworks.assign(51984,0);
        for(int y=3;y<9;++y)for(int x=2;x<9;++x){const auto cell=8627+y*228+x;context.terrain[cell]=0x88;context.buildingOwners[cell]=8;}
        const size_t upper=8627+3*228+5;context.terrain[upper]=0xc8;context.roadNetworks[upper]=1;
        const auto rotatedReturn=originalFigureRankedRoadTarget(point,context);
        need(rotatedReturn&&*rotatedReturn&&(*rotatedReturn)->first==5&&(*rotatedReturn)->second==3,
            "rotated grand market maps interior candidates to its vertical entrance");
        OriginalBuildingProfile buildings;buildings.status=OriginalBuildingStatus::Complete;buildings.parsedRecords=4000;
        OriginalMapTerrain map;map.activeSide=84;map.flags.assign(51984,0);map.flags[10000]=0xc0;map.flags[10001]=0x81;map.flags[10002]=0x100;
        const auto masks=originalFigureRoadMovementMasks(map,buildings);
        need(masks&&masks->at(10000)==4&&masks->at(10001)==0&&masks->at(10002)==0xffff,
            "route projection proves road4 and clear plain A00 bits while unresolved masks remainFFFF");
        buildings.slotTypes[1]=0xd2;need(!originalFigureRoadMovementMasks(map,buildings),
            "typeD2 final virtual270 can rewrite derived masks and withholds the projection");
    }
    {
        OriginalFigureGoodsServices goods;goods.policies.resize(1);goods.warehouse[25]=1000;
        OriginalFigureBuildingLink warehouse;warehouse.type=0x36;warehouse.storagePolicy=0;
        warehouse.storage=std::vector<OriginalStorageCompartment>{{25,200,400},{25,100,400},{25,100,400},{24,70,400}};
        const auto rest=originalFigureStorageWithdraw(warehouse,25,150,true,goods);
        need(rest==0&&warehouse.storage->at(0).amount==200&&warehouse.storage->at(1).resource==0&&
            warehouse.storage->at(2).amount==50&&goods.warehouse[25]==850,
            "withdrawal consumes smallest positive first tie before larger compartments and debits warehouse accounting");
        const auto shortfall=originalFigureStorageWithdraw(warehouse,25,400,true,goods);
        need(shortfall==150&&warehouse.storage->at(0).resource==0&&warehouse.storage->at(2).resource==0&&
            warehouse.storage->at(3).amount==70&&goods.warehouse[25]==600,
            "withdrawal returns unremoved remainder and clears only exhausted matching identities");
        warehouse.type=0x3a;warehouse.storage=std::vector<OriginalStorageCompartment>{{25,80,400}};
        goods.policies[0].trade[25]=7;goods.trade7[25]=40;
        need(originalFigureStorageWithdraw(warehouse,25,50,false,goods)==0&&goods.trade7[25]==UINT32_MAX-9&&
            warehouse.storage->front().amount==30,"station mode7 accounting retains unsigned x86 subtraction");
        goods.policies[0].trade[25]=5;goods.trade5[25]=30;
        need(originalFigureStorageWithdraw(warehouse,25,30,false,goods)==0&&goods.trade5[25]==0&&warehouse.storage->front().resource==25,
            "station mode5 uses its own accounting and clear false preserves identity");
        warehouse.storage->front().capacity=800;
        need(!originalFigureStorageWithdraw(warehouse,25,1,true,goods),"uncited storage capacity refuses before mutation");
        OriginalFigureBuildingLink receiving;receiving.type=0x36;receiving.alive=1;receiving.workers=1;receiving.storagePolicy=0;
        receiving.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        receiving.storage->at(0)={18,398,400};receiving.storage->at(1)={18,398,400};
        goods.policies[0].accept[18]=0;goods.policies[0].limit[18]=3200;goods.warehouse[18]=796;
        need(originalFigureWarehouseDeliver(receiving,18,3,goods)==3&&receiving.storage->at(0).amount==400&&
            receiving.storage->at(1).amount==399&&goods.warehouse[18]==799,
            "warehouse delivery fills fullest first with first-tie retention and credits every unit");
        goods.policies[0].limit[18]=800;
        need(originalFigureWarehouseDeliver(receiving,18,3,goods)==1&&receiving.storage->at(1).amount==400&&goods.warehouse[18]==800,
            "warehouse delivery applies saved per-resource policy limit before bay allocation");
        goods.policies[0].limit[18]=3200;receiving.storage->at(2)={0,0,400};
        need(originalFigureWarehouseDeliver(receiving,18,2,goods)==2&&receiving.storage->at(2).resource==18&&receiving.storage->at(2).amount==2,
            "warehouse delivery assigns resource identity to the first empty bay after full matching bays");
        auto mill=receiving;mill.type=0x35;mill.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        goods.policies[0].limit[1]=3200;const auto beforeFood=goods.warehouse[1];
        need(originalFigureWarehouseDeliver(mill,1,100,goods)==100&&mill.storage->front().resource==1&&
            mill.storage->front().amount==100&&goods.warehouse[1]==beforeFood+100,
            "Mill food delivery uses fullest-bay acceptance and the common warehouse accounting callback");
        need(originalFigureWarehouseDeliver(mill,18,100,goods)==0&&mill.storage->at(1).amount==0,
            "Mill virtual154 rejects nonfood before common storage acceptance");
        { // Intake edits are scoped to one building and one commodity.
            OriginalBuildingUpdateContext context{OriginalBuildingUpdateScope{},true};
            context.warehouseFoodFlags.emplace();
            context.warehouseFoodFlags->at(1)=context.warehouseFoodFlags->at(4)=1;
            context.warehouseResourceFlags.emplace();context.warehouseResourceFlags->at(25)=1;
            OriginalFigureGoodsServices g;g.policies.resize(2);
            std::vector<OriginalBuildingGoodsRecord> records(2);
            records[0].owner=7;records[1].owner=8;records[0].alive=records[1].alive=1;
            auto warehouse=receiving;warehouse.storagePolicy=0;
            warehouse.storage=std::vector<OriginalStorageCompartment>(8,{25,400,400});
            warehouse.storage->at(6)={1,400,400};
            warehouse.storage->at(7)={4,200,400}; // Free space belongs to game meat.
            auto other=mill;other.storagePolicy=1;
            other.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
            other.storage->front()={1,100,400};
            g.warehouse[1]=500;g.warehouse[4]=200;g.warehouse[25]=2400;
            g.policies[0].limit[1]=g.policies[0].limit[4]=g.policies[1].limit[1]=3200;
            const auto totals=g.warehouse;
            need(originalPlayerStorageIntakeSet(g,records,0,7,context,warehouse,1,1,800)&&
                 g.policies[0].accept[1]==1&&g.policies[0].limit[1]==800&&records[0].mode[1]==1&&
                 g.policies[0].accept[4]==0&&g.policies[0].limit[4]==3200&&
                 g.policies[1].accept[1]==0&&g.policies[1].limit[1]==3200&&records[1].mode[1]==0&&
                 g.warehouse==totals&&warehouse.storage->at(6).amount==400&&other.storage->front().amount==100,
                 "intake edit leaves another row, another store and existing goods unchanged");
            need(originalPlayerStorageIntakeSet(g,records,0,7,context,warehouse,1,0,800)&&
                 originalFigureWarehouseDeliver(warehouse,1,100,g)==0&&
                 g.warehouse==totals&&warehouse.storage->at(7).resource==4&&warehouse.storage->at(7).amount==200,
                 "warehouse cannot use another commodity's partly filled eighth bay for a ninth bay");
            need(originalFigureWarehouseDeliver(warehouse,4,100,g)==100&&
                 g.warehouse[4]==300&&g.warehouse[1]==500&&warehouse.storage->at(7).amount==300,
                 "warehouse can still top up the matching partly filled bay");
        }
        { // Physical exhaustion returns zero even after committing a prefix.
        // Policy-limited delivery reports the committed amount when it fits.
        size_t transferCases=0;
        const auto stockOf=[](const OriginalFigureBuildingLink& b,unsigned r){unsigned n=0;
            for(const auto& bay:*b.storage)if(bay.resource==r)n+=bay.amount;return n;};
        for(const unsigned kind:{53u,54u,58u})for(const unsigned mode:{5u,7u}){
            if(kind!=58&&mode==7)continue;
            const unsigned resource=kind==53?1:25,other=kind==53?2:24;
            for(const unsigned space:{0u,1u,2u,399u,400u})for(const unsigned policyRoom:{0u,1u,3u,400u,3200u})
                for(const unsigned cargo:{0u,1u,2u,3u,400u,401u,32767u}){
                    OriginalFigureBuildingLink b;b.type=uint8_t(kind);b.alive=1;b.workers=1;b.storagePolicy=0;
                    b.storage=std::vector<OriginalStorageCompartment>(kind==58?15:8,{uint8_t(other),400,400});
                    b.storage->back()={uint8_t(space==400?0:resource),400-space,400};
                    OriginalFigureGoodsServices g;g.policies.resize(1);g.policies[0].trade[resource]=uint8_t(mode);
                    const unsigned before=stockOf(b,resource);g.policies[0].limit[resource]=int32_t(before+policyRoom);
                    g.warehouse[resource]=g.trade5[resource]=g.trade7[resource]=before;
                    const unsigned wanted=std::min(cargo,policyRoom);
                    const unsigned expected=std::min(wanted,space);
                    const unsigned reported=wanted>space?0:wanted;
                    const auto accepted=originalFigureWarehouseDeliver(b,resource,cargo,g);++transferCases;
                    need(accepted==reported&&stockOf(b,resource)==before+expected,
                        "physical exhaustion returns zero after writes; policy-limited fit reports its prefix");
                    need(g.warehouse[resource]==before+(kind!=58?expected:0)&&
                        g.trade5[resource]==before+(kind==58&&mode==5?expected:0)&&
                        g.trade7[resource]==before+(kind==58&&mode==7?expected:0),
                        "exact accepted prefix credits only the owning warehouse or trade-mode pool");
                    const unsigned retryCargo=cargo-reported;
                    const unsigned retryWanted=std::min(retryCargo,policyRoom-expected);
                    const unsigned repeatExpected=std::min(retryWanted,space-expected);
                    const unsigned retryReported=retryWanted>space-expected?0:retryWanted;
                    const auto repeated=originalFigureWarehouseDeliver(b,resource,retryCargo,g);
                    need(repeated==retryReported&&stockOf(b,resource)==before+expected+repeatExpected,
                        "retry follows reported remainder while retaining earlier writes");
                }
        }
        for(const unsigned kind:{54u,58u})for(const unsigned mode:{0u,5u,7u})for(const bool clear:{false,true})
            for(const unsigned requested:{0u,1u,50u,100u,150u,450u,451u}){
                OriginalFigureBuildingLink b;b.type=uint8_t(kind);b.storagePolicy=0;
                b.storage=std::vector<OriginalStorageCompartment>{{25,200,400},{25,100,400},{25,100,400},{24,50,400}};
                OriginalFigureGoodsServices g;g.policies.resize(1);g.policies[0].trade[25]=uint8_t(mode);
                g.warehouse[25]=g.trade5[25]=g.trade7[25]=10; // Deliberately represented unsigned pool arithmetic.
                const auto left=originalFigureStorageWithdraw(b,25,requested,clear,g);++transferCases;
                const unsigned removed=std::min(requested,400u);
                need(left==requested-removed&&stockOf(b,25)==400-removed&&stockOf(b,24)==50,
                    "withdrawal remainder plus actual removed cargo equals request without touching another resource");
                need(g.warehouse[25]==uint32_t(10-(kind==54?removed:0))&&
                    g.trade5[25]==uint32_t(10-(kind==58&&mode==5?removed:0))&&
                    g.trade7[25]==uint32_t(10-(kind==58&&mode==7?removed:0)),
                    "withdrawal decrements the owning represented unsigned pool only");
                for(const auto& bay:*b.storage)need(bay.resource||!bay.amount,"withdrawal never leaves positive stock in an empty identity");
            }
        auto invalid=receiving;auto unchanged=goods;
        const auto invalidStock=stockOf(invalid,18);const auto invalidPool=unchanged.warehouse;
        need(!originalFigureWarehouseDeliver(invalid,0,1,unchanged)&&
            !originalFigureStorageWithdraw(invalid,0,1,true,unchanged)&&
            !originalFigureWarehouseDeliver(invalid,29,1,unchanged)&&
            !originalFigureWarehouseDeliver(invalid,18,32768,unchanged)&&
            stockOf(invalid,18)==invalidStock&&unchanged.warehouse==invalidPool,
            "invalid resource identity or oversized cargo rejects without any stock or pool write");
        need(originalFigureWarehouseDeliver(invalid,0,0,unchanged)==0&&
            originalFigureStorageWithdraw(invalid,0,0,true,unchanged)==0,
            "zero empty-resource transfer is a no-op rather than manufacturing a bay identity");
        std::cout<<"{\"storage_transfer_matrix_cases\":"<<transferCases<<"}\n";}
        {auto delivery=one;delivery.slot=2;delivery.type=19;delivery.action=11;delivery.counter=5;delivery.subtype=1;delivery.amount=100;
            delivery.delivery=9;delivery.homeX=5;delivery.homeY=6;delivery.owner=8;delivery.cell=10000;delivery.direction=8;delivery.previousDirection=0;
            auto millArchive=archive;millArchive.numImages=512;millArchive.sprites.resize(512);millArchive.imageIndex.fill(1);
            millArchive.sprites[0].animationSpriteCount=12;millArchive.sprites[0].animationDirections=8;
            const std::map<uint32_t,const SG3Archive*> millRefs{{38,&millArchive},{39,&millArchive},{14,&millArchive}};
            OriginalFigureUpdateContext millContext;millContext.figures[2]=delivery;millContext.goods=goods;millContext.buildings.emplace();
            mill.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});mill.incomingFigures=1;mill.incomingAmount=100;
            millContext.buildings->emplace(9,mill);const auto accepted=originalFigureFirstUpdate(delivery,millRefs,&millContext,0x40);
            need(accepted.state&&accepted.state->action==13&&accepted.state->amount==0&&accepted.state->counter==0&&
                accepted.buildings->at(9).storage->front().amount==100&&accepted.buildings->at(9).incomingFigures==0&&
                accepted.buildings->at(9).incomingAmount==0,
                "Mill arrival at sixth call accepts food,debits both original-cargo reservation words and returns carrier home");
            // A cart can reach the previous occupant's entrance after a fire
            // freed the warehouse slot, even with a new warehouse pending.
            for(const int state:{0,3,1}){
                auto cart=delivery;cart.alive=1;cart.action=7;cart.subtype=19;cart.counter=0;
                cart.progress=19;cart.route=18;cart.routeLength=cart.routeCursor=1;
                cart.direction=6;cart.previousDirection=6;cart.x=cart.destinationX=57;cart.y=cart.destinationY=44;
                auto c=millContext;c.services.emplace();c.services->directions.assign(500000,0);
                c.services->routeOwners[18]=int16_t(cart.slot);c.modelSpeeds[19]=6;
                c.figures[cart.slot]=cart;
                auto& farm=(*c.buildings)[8];farm.alive=1;farm.type=192;farm.primaryFigure=cart.slot;
                auto& warehouse=c.buildings->at(9);warehouse.type=54;warehouse.alive=uint8_t(state);
                warehouse.destinationEnabled=true;
                const auto arrival=originalGoodsFirstUpdate(cart,millRefs,&c,0x40);
                need(arrival.state&&arrival.state->alive==1&&arrival.state->direction==8&&
                    arrival.state->route==0&&arrival.services&&!arrival.services->routeOwners[18]&&
                    arrival.state->action==(state==1?10:6)&&arrival.state->delivery==(state==1?9:0)&&
                    arrival.state->amount==100&&arrival.state->counter==0&&
                    arrival.buildings&&arrival.buildings->at(9).storage->front().amount==0&&
                    arrival.buildings->at(9).incomingFigures==1&&arrival.buildings->at(9).incomingAmount==100,
                    "arriving hemp cart retains cargo and retries only a non-live warehouse");
            }
            {auto waiting=delivery;waiting.action=6;waiting.counter=7;waiting.alive=1;waiting.leaderLink=0;
                auto waitContext=millContext;waitContext.figures[waiting.slot]=waiting;
                auto& owner=(*waitContext.buildings)[8];owner.type=36;owner.alive=4;
                waitContext.movementMasks.assign(51984,4);
                const auto deadOwner=originalFigureFirstUpdate(waiting,millRefs,&waitContext,0xc0);
                need(deadOwner.state&&deadOwner.state->alive==2&&deadOwner.state->counter==8&&deadOwner.state->frame==0,
                    "waiting cargo cart marks a destroyed owner for removal and retains the counter tail");
                owner.alive=1;waitContext.movementMasks[waiting.cell]=0;
                const auto noRoad=originalFigureFirstUpdate(waiting,millRefs,&waitContext,0x80);
                need(noRoad.state&&noRoad.state->alive==2&&noRoad.state->counter==8,
                    "unlinked waiting cargo cart marks an invalid movement cell for removal");
                waiting.leaderLink=3;waitContext.figures[waiting.slot]=waiting;
                const auto linked=originalFigureFirstUpdate(waiting,millRefs,&waitContext,0x80);
                need(linked.state&&linked.state->alive==1&&linked.state->counter==8,
                    "linked waiting cargo cart skips the unlinked movement-cell check");
                waiting.leaderLink=0;waiting.counter=30;waitContext.figures[waiting.slot]=waiting;
                need(!originalFigureFirstUpdate(waiting,millRefs,&waitContext,0x80).state,
                    "retiring cargo at the supplier-search threshold remains guarded");}
            auto partialMill=millContext;partialMill.cropBase=0;partialMill.services.emplace();
            partialMill.services->directions.assign(500000,0);partialMill.goods->storageSearch=std::array<uint8_t,36>{};
            partialMill.goods->industrySearch=std::array<uint8_t,36>{};partialMill.goods->storageSearch->fill(1);
            partialMill.goods->industrySearch->fill(1);partialMill.goods->godGate=0;partialMill.goods->unavailable[1]=1;
            partialMill.buildings->at(9).storage=std::vector<OriginalStorageCompartment>(8,{2,400,400});
            partialMill.buildings->at(9).storage->back()={1,399,400};partialMill.goods->warehouse[1]=399;
            delivery.movementMode=1;partialMill.figures.at(delivery.slot)=delivery;
            const auto millRemainder=originalFigureFirstUpdate(delivery,millRefs,&partialMill,0x40);
            need(millRemainder.state&&millRemainder.state->amount==100&&millRemainder.state->action==6&&
                millRemainder.buildings->at(9).storage->back().amount==400&&millRemainder.goods->warehouse[1]==400&&
                millRemainder.buildings->at(9).incomingFigures==0&&millRemainder.buildings->at(9).incomingAmount==0,
                "Mill physical exhaustion reports zero after writing and releases the reservation");}
        OriginalFigureUpdateContext context;context.cropBase=0;context.goods=goods;context.goods->storageSearch=std::array<uint8_t,36>{};
        context.goods->industrySearch=std::array<uint8_t,36>{};context.goods->godGate=0;context.buildings.emplace();
        context.services.emplace();context.services->directions.assign(500000,0);
        { // The station may dispatch only after its stocked source is reachable.
            OriginalFigurePassability roads;roads.fullMovementMasks=true;roads.spawn.cropBase=0;roads.cells.assign(51984,0);
            for(unsigned x=5;x<=7;++x)roads.cells[x+228*6]=4;
            std::vector<uint8_t> networks(51984,3);OriginalFigureBuildingLink station,source;
            station.type=58;station.roadX=5;station.roadY=6;
            source.type=54;source.alive=1;source.roadAccess=1;source.roadDistance=1;source.category=3;
            source.roadX=7;source.roadY=6;source.storagePolicy=0;source.storage=std::vector<OriginalStorageCompartment>{{25,100,400}};
            std::map<size_t,OriginalFigureBuildingLink> links{{7,station},{8,source}};
            OriginalFigureGoodsServices importGoods;importGoods.policies.resize(1);
            {auto getLinks=links;getLinks.at(7).type=54;getLinks.at(7).alive=1;getLinks.at(7).category=3;
                getLinks.at(7).storagePolicy=1;getLinks.at(7).storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
                auto getGoods=importGoods;getGoods.policies.resize(2);getGoods.policies[1].accept[25]=2;getGoods.policies[1].limit[25]=400;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false)==std::make_pair(25u,size_t(8))&&
                    originalWarehouseGetSource(getLinks,getGoods,roads,0,7,true)==std::make_pair(25u,size_t(8)),
                    "warehouse get uses existence then reachable source selection");
                getGoods.policies[0].accept[25]=2;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,true)==std::make_pair(0u,size_t(0)),
                    "a source also requesting the goods is excluded");
                getGoods.policies[0].accept[25]=0;roads.cells[6+228*6]=0;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false)==std::make_pair(25u,size_t(8))&&
                    originalWarehouseGetSource(getLinks,getGoods,roads,0,7,true)==std::make_pair(25u,size_t(8)),
                    "failed road search retries the original flag-one source query");roads.cells[6+228*6]=4;
                auto linen=getLinks.at(8);linen.storagePolicy=2;linen.storage->at(0)={19,100,400};
                getLinks.emplace(9,linen);getGoods.policies.resize(3);getGoods.policies[1].accept[19]=2;getGoods.policies[1].limit[19]=400;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false,0)==std::make_pair(19u,size_t(9))&&
                    originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false,1)==std::make_pair(25u,size_t(8)),
                    "two equally empty get requests retain commodity order and distinct sources");}
            {auto getLinks=links;getLinks.at(7).type=53;getLinks.at(7).alive=1;
                getLinks.at(7).storagePolicy=1;getLinks.at(7).storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
                getLinks.at(8).type=58;getLinks.at(8).storage->at(0)={3,100,400};
                auto getGoods=importGoods;getGoods.policies.resize(2);getGoods.policies[1].accept[3]=2;
                getGoods.policies[1].limit[3]=800;getGoods.policies[0].trade[3]=5;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false)==std::make_pair(3u,size_t(8))&&
                     originalWarehouseGetSource(getLinks,getGoods,roads,0,7,true)==std::make_pair(3u,size_t(8)),
                     "granary get selects imported food from the station");
                getGoods.policies[0].trade[3]=7;
                need(originalWarehouseGetSource(getLinks,getGoods,roads,0,7,false)==std::make_pair(0u,size_t(0)),
                     "granary get does not withdraw from a station exporting that food");}
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,25)==8,
                "station import finds a stocked warehouse on the same reachable road network");
            links.at(8).storage->at(0)={19,100,400};
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,19)==8&&
                originalFigureStationImportSource(links,importGoods,roads,networks,0,7,25)==0,
                "station importer selects a reachable warehouse for resource 19 and respects the requested resource");
            links.at(8).storage->at(0)={25,100,400};
            roads.cells[6+228*6]=0;
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,25)==8,
                "station flag-one search does not perform a route flood");
            roads.cells[6+228*6]=4;links.emplace(9,source);
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,25)==8,
                "station flag-one search takes the first eligible registry entry");
            links.at(8).storage->at(0)={24,100,400};links.at(9).storage->at(0)={24,200,400};
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,24)==8,
                "silk export selects the first stocked warehouse");
            importGoods.policies.resize(2);links.at(8).storagePolicy=1;
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,24)==9,
                "recycled building slots follow goods registry order rather than building slot order");
            importGoods.policies[0].accept[24]=2;
            importGoods.policies[1].accept[24]=2;
            need(originalFigureStationImportSource(links,importGoods,roads,networks,0,7,24)==0,
                "getting-mode warehouses do not export their reserved silk");
        }
        auto carrier=one;carrier.type=19;carrier.subtype=25;carrier.movementMode=1;carrier.routeCursor=8;carrier.routeLength=20;
        context.figures[carrier.slot]=carrier;context.services->routeOwners[1]=99;
        const auto missing=originalFigureGoodsSupplier(carrier,context);
        need(missing==0&&context.goods->storageSearch->at(25)==24&&context.goods->industrySearch->at(25)==1&&
            carrier.delivery==0&&carrier.watchCoverage==1&&carrier.routeCursor==0&&carrier.routeLength==0&&context.services->routeOwners[1]==0,
            "empty supplier search carries cache bits and allocator stale-owner cleanup despite no destination");
        {auto ironSearch=context;ironSearch.goods->storageSearch->fill(0);ironSearch.goods->industrySearch->fill(0);
            auto& iron=ironSearch.buildings->operator[](30);iron.type=40;iron.alive=1;iron.destinationEnabled=1;
            auto& quarry=ironSearch.buildings->operator[](31);quarry.type=36;quarry.alive=1;quarry.destinationEnabled=1;
            auto output=carrier;output.subtype=15;output.delivery=0;
            need(originalFigureGoodsSupplier(output,ironSearch)==size_t(0),
                 "finished iron skips both the ironworks and quarry when looking for an industry that consumes it");
            iron.type=34;ironSearch.goods->industrySearch->at(15)=0; // Reserved slot in the industry scan.
            need(!originalFigureGoodsSupplier(output,ironSearch),
                 "an unbound neighboring industry type remains guarded");}
        auto absent=context;absent.goods->storageSearch.reset();
        need(!originalFigureGoodsSupplier(carrier,absent),"unknown process cache is unavailable rather than a zeroed premise");
        {auto supply=context;supply.passability.emplace();supply.passability->fullMovementMasks=true;
            supply.passability->cells.assign(51984,0);supply.roadNetworks.assign(51984,3);supply.crops.emplace();
            auto cargo=carrier;cargo.x=5;cargo.y=6;cargo.cell=5+228*6;cargo.subtype=18;cargo.amount=100;
            cargo.direction=8;cargo.progress=20;supply.figures[cargo.slot]=cargo;
            for(unsigned x=5;x<=9;++x)supply.passability->cells[x+228*6]=4;
            OriginalFigureBuildingLink kiln;kiln.type=0x2b;kiln.alive=kiln.destinationEnabled=kiln.roadAccess=1;
            kiln.roadDistance=1;kiln.workers=10;kiln.category=3;kiln.outputResource=20;kiln.industryInput=300;
            kiln.x=kiln.roadX=7;kiln.y=kiln.roadY=6;supply.buildings->emplace(40,kiln);
            kiln.x=kiln.roadX=9;supply.buildings->emplace(41,kiln);supply.buildingEmployment[0x2b]=10;
            auto& shed=supply.buildings->operator[](39);shed.type=38;shed.alive=shed.destinationEnabled=1;
            supply.goods->industryPriority[1]=1;
            const auto selected=originalFigureGoodsSupplier(cargo,supply);
            need(selected==40&&cargo.delivery==40&&cargo.destinationX==7&&cargo.destinationY==6&&cargo.amount==100&&
                cargo.direction==8&&cargo.progress==20&&cargo.routeLength==2&&supply.buildings->at(40).incomingFigures==1&&
                supply.buildings->at(41).incomingFigures==0&&supply.services->routeOwners[cargo.route]==int(cargo.slot),
                "Clay carrier passes a logging shed, reserves the highest-scoring kiln and retains query direction/progress/cargo");
            supply.goods->industrySearch->at(18)=0;supply.buildings->at(40).industryInput=400;
            supply.buildings->at(41).incomingFigures=1;
            need(originalFigureGoodsSupplier(cargo,supply)==0&&cargo.delivery==0&&supply.goods->industrySearch->at(18)==1,
                "Kiln full input and hundred-unit incoming reservation exclude both otherwise reachable candidates");
            supply.goods->industrySearch->at(18)=0;supply.buildings->at(40).industryInput=0;supply.buildings->at(40).category=2;
            need(originalFigureGoodsSupplier(cargo,supply)==0,"supplier category compares current figure road component and refuses different network");}
        auto granary=context;OriginalFigureBuildingLink unported;unported.type=0x38;unported.alive=1;unported.roadAccess=1;unported.roadDistance=1;
        granary.buildings->emplace(10,unported);
        need(!originalFigureGoodsSupplier(carrier,granary),"type38 trade-storage candidate refuses before reporting a no-candidate station search");
        OriginalFigureBuildingLink candidate;candidate.type=0x36;candidate.alive=1;candidate.roadAccess=1;candidate.roadDistance=1;
        candidate.workers=1;candidate.storagePolicy=0;candidate.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
        context.buildings->emplace(8,candidate);context.buildingEmployment[0x36]=1;context.goods->policies[0].limit[25]=400;
        auto group=archive;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> refs{{38,&group},{39,&group}};
        carrier.action=6;carrier.counter=30;carrier.owner=9;carrier.route=0;carrier.resource=25;
        context.buildings->emplace(9,candidate);context.figures[carrier.slot]=carrier;
        const auto refused=originalFigureFirstUpdate(carrier,refs,&context,0xc0);
        need(!refused.state&&!refused.goods&&!refused.services&&!refused.buildings&&carrier.counter==30&&
            context.goods->storageSearch->at(25)==24,"positive warehouse candidate refuses all tentative cache and figure writes");
        context.buildings->erase(8);context.buildings->erase(9);OriginalFigureBuildingLink station;
        station.type=0x3a;station.alive=1;station.cargoFigures[0]=int16_t(carrier.slot);context.buildings->emplace(9,station);
        candidate.type=0x36;candidate.storage->at(0)={25,100,400};context.buildings->emplace(8,candidate);
        // Authored SG metadata exercises the EXISTING storage selector.
        auto general=group;general.version=213;general.numImages=600;general.sprites.resize(600);general.imageIndex.fill(201);
        general.bitmaps.resize(2);general.bitmaps[0].filename="China_StorNDist.bmp";general.bitmaps[1].filename="China_Stor-bays.bmp";
        general.imageIndex[0x454&511]=300;general.imageIndex[0x456&511]=500;
        for(auto& sprite:general.sprites){sprite.type=30;sprite.width=78;sprite.height=40;sprite.uncompressedLength=3200;
            sprite.tileSize=1;sprite.mirrorOffset=0;sprite.animationSpriteCount=0;}
        for(size_t k=299;k<500;++k)general.sprites[k].bitmapId=1;
        OriginalBuildingScene scene;scene.accepted=true;scene.surface.terrain.assign(51984,0xc0);scene.surface.image.assign(51984,0);
        OriginalBuildingPlacement placement;placement.footprint.slot=8;placement.footprint.type=0x36;placement.footprint.size=3;
        placement.footprint.imageInputs.emplace();placement.footprint.imageInputs->compartments=candidate.storage;
        placement.components=*bindOriginalBuildingComponents(placement.footprint,"DATA/China_General.sg3",general);
        placement.binding=placement.components.front().binding;scene.placed.push_back(placement);
        carrier.type=21;carrier.action=12;carrier.counter=3;carrier.delivery=8;carrier.homeX=4;carrier.homeY=7;
        context.figures[carrier.slot]=carrier;context.goods->warehouse[25]=100;
        const auto delay=originalFigureFirstUpdate(carrier,refs,&context,0xc0);
        need(delay.state&&delay.state->counter==4&&delay.state->action==12&&delay.buildings->at(8).storage->front().amount==100,
            "type21 action12 waits through counter4 without withdrawing");
        carrier.counter=4;const auto loaded=originalFigureFirstUpdate(carrier,refs,&context,0xc0);
        need(loaded.state&&loaded.state->action==10&&loaded.state->counter==0&&loaded.state->amount==100&&loaded.state->subtype==25&&
            loaded.state->destinationX==4&&loaded.state->destinationY==7&&loaded.buildings->at(8).storage->front().resource==0&&
            loaded.goods->warehouse[25]==0&&context.buildings->at(8).storage->front().amount==100,
            "type21 withdrawal publishes storage accounting and home route transition together after counter4");
        for(const unsigned resource:{19u,25u}){auto warehouseGet=context;auto& home=warehouseGet.buildings->at(9);home.type=54;home.primaryFigure=int16_t(carrier.slot);
            home.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
            warehouseGet.buildings->at(8).storage->front()={resource,100,400};warehouseGet.goods->warehouse[resource]=100;
            auto getter=carrier;getter.resource=uint8_t(resource);warehouseGet.figures[getter.slot]=getter;
            const auto fetched=originalFigureFirstUpdate(getter,refs,&warehouseGet,0xc0);
            need(fetched.state&&fetched.state->action==10&&fetched.state->amount==100&&fetched.goods->warehouse[resource]==0&&
                 fetched.buildings->at(8).storage->front().amount==0&&warehouseGet.buildings->at(8).storage->front().amount==100,
                "warehouse-owned get cart withdraws actual source stock atomically and returns loaded");}
        context.terrain=scene.surface.terrain;context.cellHeads.assign(51984,0);context.cellHeads[carrier.cell]=uint16_t(carrier.slot);
        for(size_t slot=0;slot<2000;++slot)if(!context.figures.count(slot)){OriginalFigure inactive;inactive.slot=slot;context.figures.emplace(slot,inactive);}
        context.figures[carrier.slot]=carrier;
        OriginalSceneTimelineFrame frame;frame.animationClock=37;frame.admission.now=37;frame.admission.speed=80;frame.continueAfterPass={false};
        const auto timeline=originalSceneTimeline(context,refs,scene,general,nullptr,0,{}, {frame});
        need(timeline.complete&&timeline.buildingImageReselections==1&&timeline.buildingStorage.at(8).front().resource==0,
            "shared timeline reselects a warehouse once when resource and amount change in a successful pool pass");
        OriginalFigureProfile saved;saved.status=OriginalFigureStatus::Complete;saved.declared=saved.parsed=2000;saved.live={carrier};
        saved.slots.resize(2000);for(size_t slot=0;slot<2000;++slot)saved.slots[slot]=context.figures.at(slot);
        OriginalMapTerrain terrain;terrain.activeSide=228;terrain.flags=scene.surface.terrain;
        OriginalBuildingProfile buildings;buildings.slotTypes[8]=0x36;buildings.slotTypes[9]=0x3a;
        auto installed=scene;
        need(installOriginalSceneTimeline(installed,terrain,saved,refs,buildings,general,timeline)&&
            installed.placed.front().components.at(1).binding.imageCode==0x456&&installed.surface.image[1]==((2u<<14)|299u)&&
            scene.placed.front().components.at(1).binding.imageCode==0x454,
            "timeline atomically installs existing empty-bay selector output in component and surface grids");
        auto invalid=timeline;invalid.buildingStorage.at(8).front().capacity=800;auto unchanged=scene;
        need(!installOriginalSceneTimeline(unchanged,terrain,saved,refs,buildings,general,invalid)&&
            unchanged.surface.image==scene.surface.image&&unchanged.placed.front().components.at(1).binding.imageCode==0x454,
            "failed storage reselection leaves the entire original scene unchanged");
        {OriginalFigureUpdateContext shot;shot.services.emplace();shot.services->directions.assign(500000,0);
            shot.services->allocationSerial=17;shot.services->randomFirst=1;shot.services->randomSecond=16;shot.crtRandom=1;
            shot.animationFlags=std::array<bool,51>{};shot.animationFlags->at(2)=true;shot.cropBase=0;
            shot.terrain.assign(51984,0x80);shot.buildingOwners.assign(51984,0);shot.cellHeads.assign(51984,0);
            for(size_t slot=0;slot<2000;++slot){OriginalFigure idle;idle.slot=slot;shot.figures.emplace(slot,idle);}
            auto hunter=one;hunter.slot=2;hunter.type=40;hunter.action=7;hunter.counter=0;hunter.target=1;hunter.owner=9;
            hunter.x=10;hunter.y=10;hunter.cell=2290;hunter.subX=hunter.subY=200;hunter.next=0;
            auto prey=one;prey.slot=1;prey.type=76;prey.action=32;prey.x=5;prey.y=15;prey.cell=3425;prey.updateOwner=1;
            shot.figures.at(1)=prey;shot.figures.at(2)=hunter;shot.cellHeads[2290]=2;shot.cellHeads[3425]=1;
            shot.freeSlots={1999,1998};shot.highestLiveSlot=2;shot.buildings.emplace();shot.buildings->emplace(9,station);
            shot.models[40].fill(0);shot.models[40][6]=5;shot.models[40][7]=30;
            auto projectiles=group;projectiles.numImages=512;projectiles.sprites.resize(512);projectiles.imageIndex.fill(1);
            projectiles.imageIndex[0x6d-1]=101;projectiles.imageIndex[0x6c-1]=201;
            projectiles.sprites[100].animationSpriteCount=projectiles.sprites[200].animationSpriteCount=2;
            projectiles.sprites[100].animationDirections=projectiles.sprites[200].animationDirections=32;
            projectiles.sprites[100].animationSpeedId=projectiles.sprites[200].animationSpeedId=2;
            const std::map<uint32_t,const SG3Archive*> shotRefs{{14,&projectiles},{38,&group},{39,&group}};
            {
                OriginalFigure arrow;arrow.type=54;arrow.alive=1;arrow.owner=2;
                arrow.freeMovement=1;arrow.projectile=true;arrow.image=(14u<<14)+104;
                need(originalSavedIncidentPose(arrow,shot,shotRefs),"saved hunter arrow matches its initial direction");
                arrow.owner=1;
                need(!originalSavedIncidentPose(arrow,shot,shotRefs),"a pheasant cannot own a hunter arrow");
                arrow.owner=2;arrow.direction=1;
                need(!originalSavedIncidentPose(arrow,shot,shotRefs),"stale arrow direction cannot reuse a saved frame");
                OriginalFigure mugger;mugger.type=15;mugger.alive=1;mugger.action=4;mugger.counter=110;
                need(originalFigureWriteDeathImage(mugger,0x4c2a,shotRefs)&&
                     originalSavedIncidentPose(mugger,shot,shotRefs)&&mugger.counter==110,
                     "the saved death frame is checked without ticking its counter");
                ++mugger.image;
                need(!originalSavedIncidentPose(mugger,shot,shotRefs),"a mismatched death image remains unsupported");
                --mugger.image;mugger.counter=128;
                need(!originalSavedIncidentPose(mugger,shot,shotRefs),"expired mugger cannot be restored");
            }
            {auto finishing=hunter;finishing.action=13;finishing.counter=-100;shot.figures.at(1).action=10;shot.figures.at(2)=finishing;
                const auto result=originalFigureFirstUpdate(finishing,shotRefs,&shot,0x80);
                need(result.state&&result.state->action==7&&result.state->counter==-101,
                    "Hunter action13 finishes its animation before validating a dead target on the next update");
                shot.figures.at(1)=prey;shot.figures.at(2)=hunter;}
            {auto close=shot;auto waiting=hunter;waiting.counter=5;waiting.frame=7;waiting.progress=8;waiting.direction=2;waiting.route=3;
                close.figures.at(1).x=12;close.figures.at(1).y=10;close.figures.at(2)=waiting;close.modelSpeeds[40]=6;
                const auto held=originalFigureFirstUpdate(waiting,shotRefs,&close,0x80);
                need(held.state&&held.state->counter==4&&held.state->progress==8&&held.state->frame==7&&held.state->action==7&&
                    held.state->image==(39u<<14)+2&&held.crtRandomCalls==0,
                    "nearby Hunter with positive attack countdown holds route/progress/frame and selects static attack image without allocation");}
            const auto pass=originalFigureOrderedNextPass(shot,shotRefs);
            need(pass.complete&&pass.computed==3&&pass.context->allocatedSlots==std::set<size_t>{1999}&&
                pass.context->freeSlots==std::vector<size_t>{1998}&&pass.context->highestLiveSlot==1999,
                "Hunter uses FIFO1999 allocation and the same ascending ordered pass visits the new projectile");
            const auto& p=pass.context->figures.at(1999);const auto& h=pass.context->figures.at(2);const auto& t=pass.context->figures.at(1);
            need(p.age==1&&p.faction==0&&p.home==1&&p.subX==193&&p.subY==207&&p.raise==3&&p.direction==20&&p.frame==1&&p.attackFrame==0&&
                p.allocationSerial==17&&pass.context->services->allocationSerial==18&&pass.context->crtRandom==2745024&&pass.context->crtRandomCalls==1&&
                h.action==13&&h.counter==30&&h.frame==1&&t.action==18&&t.previousAction==32&&t.counter==100&&t.direction==1,
                "shot carries allocation serial, CRT state, seven free steps, both frame flags and earlier-prey writes atomically");
            need(p.threat==(uint32_t(uint16_t(p.projectileDistance))|(uint32_t(uint16_t(p.projectileStartHeight))<<16))&&
                p.threatDistance==(uint32_t(uint16_t(p.projectileTargetHeight))|(uint32_t(uint16_t(p.projectileEndHeight))<<16)),
                "projectile construction keeps the serialized threat words aliased to its range and height fields");
            // A real CRT consumer (Hunter projectile allocation) must publish
            // its state so splitting two frames into calls cannot reseed it.
            OriginalCombinedState shooting;shooting.figures=shot;shooting.process=combinedTestProcess();
            shooting.process.cityClocks=OriginalCityClocks{};shooting.process.crtRandom=1;shooting.phase=14;
            OriginalBuildingScene shootingScene;shootingScene.accepted=true;shootingScene.surface.terrain=shot.terrain;
            OriginalSceneTimelineFrame shotFrame;shotFrame.admission.now=74;shotFrame.admission.speed=80;
            shotFrame.animationClock=74;shotFrame.continueAfterPass={false};
            const auto shotOne=originalSceneTimeline(shot,shotRefs,shootingScene,group,nullptr,0,{}, {shotFrame},&shooting);
            need(shotOne.complete&&shotOne.context->crtRandomCalls==1&&shotOne.combinedState->process.crtRandom==shotOne.context->crtRandom,
                "combined timeline publishes consumed CRT state instead of startup seed");
            auto shotLater=shotFrame;shotLater.admission.now=148;shotLater.animationClock=148;
            const auto shotBatch=originalSceneTimeline(shot,shotRefs,shootingScene,group,nullptr,0,{}, {shotFrame,shotLater},&shooting);
            const auto shotChain=originalSceneTimeline(*shotOne.context,shotRefs,shootingScene,group,nullptr,
                shotOne.admissionClock,shotOne.animationClock,{shotLater},&*shotOne.combinedState);
            need(shotBatch.complete&&shotChain.complete&&shotBatch.context->crtRandomCalls==shotChain.context->crtRandomCalls&&
                shotBatch.context->crtRandom==shotChain.context->crtRandom&&shotChain.combinedState->process.crtRandom==shotChain.context->crtRandom,
                "two chained frames retain the same consumed CRT state as a batch");
            const auto projectileImages=originalFigureUpdateImageState(*pass.context);
            need(p.image==(14u<<14)+156&&p.secondaryImage==(14u<<14)+224&&
                figureImage(originalFigureImageInputs(p),shotRefs,0,0,std::nullopt,&projectileImages).image==p.image&&originalFigureSubcell(p)==std::make_pair(12,-1),
                "projectile forward primary and secondary use32 directions with the cited four-sector bias and raised free position");
            need(pass.context->primaryImageInputs.at(1).action==32&&pass.context->primaryImageInputs.at(1).direction==prey.direction&&
                pass.context->figures.at(1).action==18&&pass.context->figures.at(1).direction==1,
                "later Hunter turn preserves earlier prey image-write inputs without selecting a replacement image");
            auto arc=p;arc.projectileDistance=6;arc.projectileStartHeight=-8;arc.projectileTargetHeight=-2;arc.projectileEndHeight=18;
            arc.x=10;arc.y=10;arc.destinationX=10;arc.destinationY=16;
            need(originalFigureProjectileArc(arc)==-15,"projectile initial arc truncates separate weighted height terms");
            arc.y=13;need(originalFigureProjectileArc(arc)==-23,"projectile half-distance arc includes both endpoint heights");
            arc.y=16;need(originalFigureProjectileArc(arc)==-2,"projectile endpoint arc retains target height");
            auto draw=p;draw.slot=4;draw.x=draw.y=0;draw.cell=72*229;draw.subX=13;draw.subY=7;
            draw.image=14u<<14;draw.secondaryImage=(14u<<14)+1;draw.projectileDistance=6;draw.projectileEndHeight=18;
            draw.destinationX=0;draw.destinationY=6;
            auto drawProfile=figures;drawProfile.live={draw};drawProfile.cellHeads.assign(51984,0);drawProfile.cellHeads[draw.cell]=4;
            OriginalMapTerrain drawTerrain;drawTerrain.activeSide=84;drawTerrain.flags.assign(51984,0x80000);
            for(unsigned y=72;y<156;++y)for(unsigned x=72;x<156;++x)drawTerrain.flags[y*228+x]=0;
            OriginalBuildingProfile drawBuildings;drawBuildings.status=OriginalBuildingStatus::Complete;
            auto drawScene=composeOriginalBuildingScene(drawTerrain,drawBuildings,archive);
            const std::map<uint32_t,const SG3Archive*> drawRefs{{14,&archive}};
            installOriginalFigureOverlays(drawScene,drawTerrain,drawProfile,drawRefs);
            need(drawScene.figurePlaced==1&&drawScene.overlays.size()==2&&drawScene.overlays[0].offsetX==43&&
                drawScene.overlays[0].offsetY==-23&&drawScene.overlays[1].offsetX==43&&drawScene.overlays[1].offsetY==-6&&
                drawScene.overlays[1].depth<drawScene.overlays[0].depth,
                "projectile primary arc and secondary ground anchor retain selected SG offsets and shadow-before-primary order");
            auto missingShot=shot;missingShot.crtRandom.reset();const auto refusedShot=originalFigureOrderedNextPass(missingShot,shotRefs);
            need(!refusedShot.complete&&!refusedShot.context&&refusedShot.firstBlockedSlot==2&&
                refusedShot.figures.at(2).status==OriginalFigureUpdateStatus::CrtRandomRequired&&
                missingShot.figures.at(1).action==32&&missingShot.freeSlots.size()==2&&missingShot.crtRandomCalls==0,
                "unknown CRT process state withholds projectile allocation and all linked prey writes");
            auto zeroShot=shot;zeroShot.crtRandom=0;const auto zeroPass=originalFigureOrderedNextPass(zeroShot,shotRefs);
            need(zeroPass.complete&&zeroPass.context->crtRandom==2531011&&zeroPass.context->crtRandomCalls==1&&
                zeroPass.context->figures.at(1999).image==p.image,"explicit CRT state zero is valid and advances independently of image selection");
            auto exhausted=missingShot;exhausted.freeSlots.clear();const auto noAllocation=originalFigureOrderedNextPass(exhausted,shotRefs);
            need(noAllocation.complete&&!noAllocation.context->crtRandom&&noAllocation.context->crtRandomCalls==0&&
                noAllocation.context->figures.at(2).action==13,"exhausted FIFO does not reach allocation sound rand and needs no CRT state");
            need(originalFigureProjectileDirection(10,10,5,15)==20&&originalFigureProjectileDirection(10,10,11,15)==16&&
                originalFigureAttackDirection(10,10,11,15)==4,"projectile32 and Hunter8 direction thresholds remain distinct");
            auto arrived=p;arrived.freeRemainingX=arrived.freeRemainingY=0;arrived.home=1;
            auto landing=*pass.context;landing.figures[arrived.slot]=arrived;
            const auto empty=originalFigureFirstUpdate(arrived,shotRefs,&landing,0);
            need(empty.state&&empty.state->home==20&&empty.state->secondaryImage==0&&empty.state->attackFrame==arrived.attackFrame,
                "empty projectile arrival retains ten lifetime calls and clears the shadow without advancing its secondary phase");
            auto occupied=landing;occupied.buildingOwners[arrived.cell]=403;
            const auto buildingArrival=originalFigureFirstUpdate(arrived,shotRefs,&occupied,0);
            need(buildingArrival.state&&buildingArrival.state->home==2&&buildingArrival.state->alive==1&&buildingArrival.state->secondaryImage==0&&
                buildingArrival.crtRandom==empty.crtRandom&&buildingArrival.services->randomFirst==empty.services->randomFirst,
                "Hunter projectile building arrival has no type40 impact case and bypasses empty-cell lifetime clamp");
            auto inFlight=p;inFlight.home=0;occupied.figures[inFlight.slot]=inFlight;
            const auto buildingFlight=originalFigureFirstUpdate(inFlight,shotRefs,&occupied,0);
            need(buildingFlight.state&&buildingFlight.state->home==1&&buildingFlight.state->secondaryImage&&
                buildingFlight.state->subX!=inFlight.subX,"in-flight Hunter projectile crosses an occupied building cell without an arrival impact");
            auto victim=prey;victim.cell=arrived.cell;victim.next=uint16_t(arrived.slot);
            landing.figures[victim.slot]=victim;landing.cellHeads[arrived.cell]=uint16_t(victim.slot);
            const auto collision=originalFigureFirstUpdate(arrived,shotRefs,&landing,0);
            need(!collision.state&&!collision.cellHeads&&!collision.services&&landing.figures.at(victim.slot).action==prey.action,
                "positive projectile collision refuses absent combat models and audio input atomically");
            landing.soundEffectsEnabled=false;landing.models[76].fill(0);landing.models[76][1]=5;landing.models[40][2]=3;
            landing.figures.at(victim.slot).hidden=0;
            landing.figures.at(2).route=4;landing.services->routeOwners[4]=2;
            auto struck=arrived;struck.projectileHits=255;
            const auto hit=originalFigureFirstUpdate(struck,shotRefs,&landing,0);
            need(hit.state&&hit.state->alive==2&&hit.state->projectileHits==0&&hit.state->secondaryImage==0&&
                hit.linkedWrites.at(1).damage==3&&hit.linkedWrites.at(1).action==32&&hit.linkedWrites.at(1).attackerCount==1&&
                hit.linkedWrites.at(1).attackers[0]==2&&hit.crtRandomCalls==landing.crtRandomCalls,
                "positive live Pheasant impact adds model damage, wraps hit byte, links attacker and removes projectile without CRT consumption");
            auto selfCell=landing;selfCell.figures.at(2).cell=arrived.cell;selfCell.figures.at(2).next=uint16_t(victim.slot);
            selfCell.cellHeads[arrived.cell]=2;selfCell.models[40][0]=2;
            const auto selfArrival=originalFigureFirstUpdate(struck,shotRefs,&selfCell,0);
            need(selfArrival.state&&selfArrival.state->alive==1&&selfArrival.state->secondaryImage==0&&
                !selfArrival.linkedWrites.count(victim.slot),
                "shooter selected first has zero self relation and prevents searching later cell figures");
            auto friendlyCell=selfCell;auto friendly=friendlyCell.figures.at(2);friendly.slot=1998;friendly.next=uint16_t(victim.slot);
            friendlyCell.figures[1998]=friendly;friendlyCell.cellHeads[arrived.cell]=1998;
            const auto friendlyArrival=originalFigureFirstUpdate(struck,shotRefs,&friendlyCell,0);
            need(friendlyArrival.state&&friendlyArrival.state->alive==1&&friendlyArrival.state->secondaryImage==0&&
                !friendlyArrival.linkedWrites.count(victim.slot),
                "another Hunter selected first has zero relation and prevents searching later cell figures");
            auto cartCell=friendlyCell;cartCell.figures.at(1998).type=20;cartCell.models[20].fill(0);
            const auto workerArrival=originalFigureFirstUpdate(struck,shotRefs,&cartCell,0);
            need(workerArrival.state&&workerArrival.state->alive==1&&workerArrival.state->secondaryImage==0&&
                !workerArrival.linkedWrites.count(victim.slot),
                "neutral type20 cart selected before a Pheasant stops projectile collision search without an impact");
            auto passerbyCell=cartCell;passerbyCell.figures.at(1998).type=11;passerbyCell.models[11].fill(0);passerbyCell.models[11][0]=1;
            const auto passerbyArrival=originalFigureFirstUpdate(struck,shotRefs,&passerbyCell,0);
            need(passerbyArrival.state&&passerbyArrival.state->alive==1&&!passerbyArrival.linkedWrites.count(victim.slot),
                "category-1 type11 figure stops a Hunter projectile collision search without impact");
            auto artisanCell=passerbyCell;artisanCell.figures.at(1998).type=29;artisanCell.models[29].fill(0);artisanCell.models[29][0]=2;
            const auto artisanArrival=originalFigureFirstUpdate(struck,shotRefs,&artisanCell,0);
            need(artisanArrival.state&&artisanArrival.state->alive==1&&!artisanArrival.linkedWrites.count(victim.slot),
                "category-2 type29 figure stops a Hunter projectile collision search without impact");
            auto farmCell=cartCell;farmCell.figures.at(1998).type=26;farmCell.models[26].fill(0);farmCell.models[26][0]=1;
            const auto farmArrival=originalFigureFirstUpdate(struck,shotRefs,&farmCell,0);
            need(farmArrival.state&&farmArrival.state->alive==1&&farmArrival.state->secondaryImage==0&&
                !farmArrival.linkedWrites.count(1998)&&!farmArrival.linkedWrites.count(victim.slot),
                "category-1 farmer first in the cell prevents impact without looking for the later pheasant");
            auto priestCell=farmCell;
            priestCell.figures.at(1998).type=35;
            priestCell.models[35].fill(0);priestCell.models[35][0]=1;
            const auto priestArrival=originalFigureFirstUpdate(struck,shotRefs,&priestCell,0);
            need(priestArrival.state&&priestArrival.state->alive==1&&priestArrival.state->secondaryImage==0&&
                !priestArrival.linkedWrites.count(1998)&&!priestArrival.linkedWrites.count(victim.slot),
                "a priest first on the cell prevents an impact on a later pheasant");
            // A herbalist (30) preceded a live pheasant in the full-year replay.
            for(const auto& [type,category]:{std::pair{19,1},std::pair{25,0},std::pair{30,1},std::pair{56,2}}){
                auto cell=cartCell;
                cell.figures.at(1998).type=type;
                cell.models[type].fill(0);cell.models[type][0]=category;
                const auto blocked=originalFigureFirstUpdate(struck,shotRefs,&cell,0);
                need(blocked.state&&blocked.state->alive==1&&blocked.state->secondaryImage==0&&
                    blocked.state->projectileHits==struck.projectileHits&&!blocked.linkedWrites.count(1998)&&
                    !blocked.linkedWrites.count(victim.slot)&&blocked.crtRandomCalls==cell.crtRandomCalls,
                    "neutral first target stops Hunter collision by model category without consuming the shot or any RNG");
                cell.figures.at(1998).action=4;
                const auto behind=originalFigureFirstUpdate(struck,shotRefs,&cell,0);
                need(behind.state&&behind.state->alive==2&&behind.linkedWrites.at(victim.slot).damage==3,
                    "a dying civilian is skipped before the live pheasant");
            }
            auto animalCell=cartCell;
            animalCell.figures.at(1998).type=75;animalCell.models[75].fill(0);
            need(!originalFigureFirstUpdate(struck,shotRefs,&animalCell,0).state,
                "an unhandled animal with a zero relation cannot take the civilian path");
            priestCell.models[35][0]=6;
            need(!originalFigureFirstUpdate(struck,shotRefs,&priestCell,0).state,
                "an unexpected priest category is not assumed to be neutral");
            farmCell.models[26][0]=6;
            need(!originalFigureFirstUpdate(struck,shotRefs,&farmCell,0).state,
                "unexpected farmer model category is not treated as neutral");
            farmCell.models.erase(26);
            need(!originalFigureFirstUpdate(struck,shotRefs,&farmCell,0).state,
                "missing farmer model retains the existing refusal");
            cartCell.models.erase(20);
            need(!originalFigureFirstUpdate(struck,shotRefs,&cartCell,0).state,
                "type20 projectile relation remains refused when its model is unavailable");
            auto soldierCell=landing;auto soldier=victim;soldier.slot=1998;soldier.type=58;soldier.hidden=0;soldier.next=0;
            soldierCell.figures[1998]=soldier;soldierCell.figures.at(arrived.slot).next=1998;
            need(!originalFigureFirstUpdate(struck,shotRefs,&soldierCell,0).state,
                "soldier-first collision query refuses an unported soldier even after an earlier eligible animal in the cell list");
            auto& wounded=landing.figures.at(1);wounded.damage=2;wounded.attackerCount=2;wounded.attackers={17,18};
            const auto equal=originalFigureFirstUpdate(struck,shotRefs,&landing,0);
            need(equal.state&&equal.linkedWrites.at(1).damage==5&&equal.linkedWrites.at(1).action==32&&
                equal.linkedWrites.at(1).attackers==std::array<int16_t,2>{17,18},
                "damage equal to health survives and impact preserves existing attacker records");
            wounded.damage=3;
            const auto killed=originalFigureFirstUpdate(struck,shotRefs,&landing,0);
            need(killed.state&&killed.linkedWrites.at(1).damage==6&&killed.linkedWrites.at(1).action==10&&
                killed.linkedWrites.at(2).action==9&&killed.linkedWrites.at(2).destinationX==wounded.x&&
                killed.linkedWrites.at(2).destinationY==wounded.y&&killed.linkedWrites.at(2).route==0&&killed.services->routeOwners[4]==0,
                "damage strictly above health kills prey and redirects linked Hunter with reciprocal route release");
            auto alreadyDead=landing;alreadyDead.figures.at(1).action=10;
            const auto corpseHit=originalFigureFirstUpdate(struck,shotRefs,&alreadyDead,0);
            need(corpseHit.state&&corpseHit.state->alive==2&&corpseHit.linkedWrites.at(1).damage==6&&
                corpseHit.linkedWrites.at(1).action==10&&corpseHit.linkedWrites.at(2).action==9,
                "a second projectile damages an action10 Pheasant and redirects its Hunter");
            auto unknownAudio=landing;unknownAudio.soundEffectsEnabled.reset();
            need(!originalFigureFirstUpdate(struck,shotRefs,&unknownAudio,0).state,
                "impact cannot infer a disabled original sound service from absent process input");
            auto enabledAudio=landing;enabledAudio.soundEffectsEnabled=true;
            const auto audibleHit=originalFigureFirstUpdate(struck,shotRefs,&enabledAudio,0);
            need(audibleHit.state&&audibleHit.linkedWrites.at(1).damage==killed.linkedWrites.at(1).damage&&
                audibleHit.linkedWrites.at(1).action==10&&audibleHit.linkedWrites.at(2).action==9&&
                audibleHit.crtRandom==killed.crtRandom&&audibleHit.crtRandomCalls==killed.crtRandomCalls&&
                audibleHit.services->randomFirst==killed.services->randomFirst&&audibleHit.services->randomSecond==killed.services->randomSecond,
                "enabled impact audio retains identical simulation state and saved/CRT RNG without another random draw");
            auto armored=landing;armored.models[76][3]=20;armored.figures.at(1).damage=0;
            const auto blockedDamage=originalFigureFirstUpdate(struck,shotRefs,&armored,0);
            need(blockedDamage.state&&!blockedDamage.linkedWrites.count(1),
                "armor20 cancels damage through integer attack-minus-armor-times-attack-over20");
            auto formed=landing;formed.figures.at(1).formation=36;formed.figures.at(2).formation=7;struck.formation=11;
            formed.services->formationImpacts[36]={2,99};formed.services->formationImpacts[35]={3,98};
            const auto formationHit=originalFigureFirstUpdate(struck,shotRefs,&formed,0);
            need(formationHit.state&&formationHit.linkedWrites.at(1).damage==6&&
                formationHit.services->formationImpacts[36].alert==6&&formationHit.services->formationImpacts[36].source==11&&
                formationHit.services->formationImpacts[35].alert==3&&formed.services->formationImpacts[36].source==99,
                "impact preserves stub relation damage and writes only victim formation alert6 and projectile formation source");
            formed.figures.at(1).formation=100;
            need(!originalFigureFirstUpdate(struck,shotRefs,&formed,0).state,"impact refuses formation outside restored hundred-record pool atomically");
            auto corpse=killed.linkedWrites.at(1);corpse.runtimeClass=OriginalFigureClass::Pheasant;corpse.counter=0;corpse.updateOwner=0;
            corpse.herdTarget=1;landing.figures.at(1)=corpse;landing.figures.at(arrived.slot).alive=0;
            landing.models[76][0]=6;landing.models[40][0]=2;
            const auto dead=originalFigureFirstUpdate(corpse,shotRefs,&landing,0);
            need(dead.state&&dead.state->action==10&&dead.state->counter==1&&dead.state->image==((38u<<14)+1),
                "Pheasant corpse increments counter and selects linear death frame before collection");
            auto audibleCorpse=landing;audibleCorpse.soundEffectsEnabled=true;
            const auto audibleDead=originalFigureFirstUpdate(corpse,shotRefs,&audibleCorpse,0);
            need(audibleDead.state&&audibleDead.state->action==dead.state->action&&audibleDead.state->counter==dead.state->counter&&
                audibleDead.state->image==dead.state->image&&audibleDead.crtRandomCalls==dead.crtRandomCalls,
                "first corpse update accepts enabled category6 audio with identical counter,image and CRT consumption");
            corpse.counter=499;const auto stillDead=originalFigureFirstUpdate(corpse,shotRefs,&landing,0);
            need(stillDead.state&&stillDead.state->action==10&&stillDead.state->counter==500,"corpse remains action10 at exact signed counter500");
            corpse.counter=500;const auto decay=originalFigureFirstUpdate(corpse,shotRefs,&landing,0);
            need(decay.state&&decay.state->action==4&&decay.state->counter==501,
                "Pheasant corpse enters action4 only after signed counter500");
            corpse.action=4;corpse.counter=127;const auto expired=originalFigureFirstUpdate(corpse,shotRefs,&landing,0);
            need(expired.state&&expired.state->alive==2&&expired.state->counter==127,
                "ordinary death expiry marks removal after127 and clamps its counter");
            auto removedShot=*hit.state;removedShot.home=1;landing.figures[removedShot.slot]=removedShot;
            landing.figures.at(1).next=uint16_t(removedShot.slot);landing.figures.at(2).destinationCell=0x12345678;
            need(originalFigureRemoveArrivedWorker(removedShot,landing)&&!removedShot.alive&&
                landing.figures.at(2).destinationCell==0x5678&&landing.figures.at(1).next==0&&landing.freeSlots.back()==arrived.slot,
                "projectile removal unlinks,queues freed slot and clears only shooter runtime32 high word when lifetime is nonzero");
            auto gather=landing.figures.at(2);gather.action=9;gather.target=1;gather.route=0;gather.home=0;
            gather.x=corpse.x;gather.y=corpse.y;gather.cell=corpse.cell;gather.destinationX=gather.x;gather.destinationY=gather.y;
            landing.passability.emplace();landing.passability->fullMovementMasks=true;landing.passability->cells.assign(51984,0x10);
            landing.movementMasks.assign(51984,0x10);
            corpse.action=10;corpse.alive=1;corpse.counter=3;corpse.next=uint16_t(gather.slot);landing.figures[1]=corpse;
            landing.figures[gather.slot]=gather;landing.cellHeads[gather.cell]=1;landing.modelSpeeds[40]=6;
            const auto collected=originalFigureFirstUpdate(gather,shotRefs,&landing,0);
            need(collected.state&&collected.state->action==8&&collected.state->counter==0&&collected.linkedWrites.at(1).alive==2,
                "Hunter collection marks same-cell action10 prey for its next ordered updater and enters gathering action8");
            auto discarded=collected.linkedWrites.at(1);discarded.owner=discarded.home=0;landing.figures[1]=discarded;
            landing.figures.at(2).target=1;discarded.flags120|=2;
            need(originalFigureRemoveArrivedWorker(discarded,landing)&&!discarded.alive&&landing.figures.at(2).target==0,
                "collected corpse cleanup clears target references before resetting its freed pool slot");
            discarded=collected.linkedWrites.at(1);discarded.home=1800;discarded.owner=0;discarded.next=2;
            landing.figures[1]=discarded;landing.cellHeads[discarded.cell]=1;landing.buildings.emplace();landing.buildings->operator[](0).worker=77;
            need(originalFigureRemoveArrivedWorker(discarded,landing)&&!discarded.alive&&landing.buildings->at(0).worker==0&&
                landing.cellHeads[corpse.cell]==2,"collected animal timer clears owner building32 even when its owner is slot0");}
        {OriginalFigureUpdateContext hunt;hunt.cropBase=0;hunt.passability.emplace();hunt.passability->fullMovementMasks=true;
            hunt.passability->cells.assign(51984,0);auto hunter=one;hunter.cell=2290;hunter.owner=9;
            auto prey=one;prey.type=76;prey.runtimeClass=OriginalFigureClass::Pheasant;prey.cell=2290;prey.slot=5;
            hunt.figures.emplace(5,prey);prey.slot=8;hunt.figures.emplace(8,prey);
            need(originalFigureHunterPrey(hunter,hunt)==8,"Hunter search uses reverse candidate order at the same dequeued cell");
            hunt.figures.at(8).linkedBuilding=10;
            need(originalFigureHunterPrey(hunter,hunt)==5,"Hunter search excludes prey claimed by a different building");
            hunt.figures.at(5).hidden=1;
            need(originalFigureHunterPrey(hunter,hunt)==0,"Hunter search proves no candidate when remaining prey is hidden");}
        carrier.destinationX=6;carrier.destinationY=7;carrier.subX=100;carrier.subY=120;originalFigureFreeTarget(carrier);
        need(carrier.freeRemainingX==20&&carrier.freeRemainingY==20&&carrier.freeError==0&&carrier.freeAxis==1,
            "free target equal axes use zero Bresenham error rather than the unequal-axis expression");
        context.figures[carrier.slot].alive=0;context.goods->storageSearch->at(25)=1;context.goods->industrySearch->at(25)=1;
        context.goods->savedPhase=2;const auto reset=originalFigureOrderedNextPass(context,refs);
        need(reset.complete&&reset.context->goods->storageSearch->at(25)==0&&reset.context->goods->industrySearch->at(25)==0&&
            context.goods->storageSearch->at(25)==1,"saved phase2 clears both persistent search caches on the private ordered pass");
        context.goods->savedPhase=1;const auto retained=originalFigureOrderedNextPass(context,refs);
        need(retained.complete&&retained.context->goods->storageSearch->at(25)==1&&retained.context->goods->industrySearch->at(25)==1,
            "other saved phases retain both process search caches across passes");
        auto watch=one;watch.type=29;watch.action=8;watch.owner=9;watch.frame=11;watch.direction=2;watch.progress=2;
        watch.roamState=1;watch.roamSteps=0;watch.x=5;watch.y=6;watch.cell=10000;watch.subX=100;watch.subY=120;
        context.buildings->at(9).type=0x7f;context.buildings->at(9).primaryFigure=int16_t(watch.slot);
        context.models[29]={};context.models[29][15]=30;context.modelSpeeds[29]=6;context.figures[watch.slot]=watch;
        context.services->criminalCount=0;
        auto waitingWatch=watch;waitingWatch.action=6;waitingWatch.counter=3;waitingWatch.frame=0;context.figures[waitingWatch.slot]=waitingWatch;
        const auto watchWait=originalFigureFirstUpdate(waitingWatch,refs,&context,0xc0);
        need(watchWait.state&&watchWait.state->counter==2&&watchWait.state->hidden==1&&watchWait.state->frame==0,
             "Watchtower walker waits hidden before selecting its road cell");
        {auto minerArchive=archive;minerArchive.numImages=32;minerArchive.sprites.resize(32);
            for(unsigned n=0;n<0x32;++n)minerArchive.imageIndex[n]=1;
            minerArchive.sprites[0].animationSpriteCount=2;
            std::map<uint32_t,const SG3Archive*> minerRefs{{0x4c30>>9,&minerArchive}};
            auto miner=one;miner.type=42;miner.owner=9;miner.action=6;miner.counter=4;miner.direction=2;
            auto minerContext=context;minerContext.buildings->at(9).type=40;minerContext.buildings->at(9).alive=1;
            {auto woodArchive=minerArchive;for(unsigned n=0;n<=0x3b;++n)woodArchive.imageIndex[n]=1;
                woodArchive.sprites[0].animationSpeedId=0;woodArchive.sprites[0].animationDirections=8;
                std::map<uint32_t,const SG3Archive*> woodRefs{{0x4c38>>9,&woodArchive}};
                auto wood=miner;wood.type=41;wood.action=0;wood.counter=99;wood.frame=1;
                auto wc=minerContext;wc.buildings->at(9).type=38;wc.figures[wood.slot]=wood;
                const auto initial=originalWoodcutterFirstUpdate(wood,woodRefs,&wc);
                need(initial.state&&initial.state->action==6&&initial.state->counter==10&&initial.state->frame==1,
                    "woodcutter initializes its ten-tick wait without overwriting its frame");
                wood=*initial.state;wc.figures[wood.slot]=wood;
                const auto tick=originalWoodcutterFirstUpdate(wood,woodRefs,&wc);
                need(tick.state&&tick.state->counter==9&&tick.state->frame==0,"woodcutter counts down with idle frame");
                {auto struck=wood;struck.action=4;struck.counter=0;wc.figures[struck.slot]=struck;
                    const auto dead=originalWoodcutterFirstUpdate(struck,woodRefs,&wc);
                    need(dead.state&&dead.state->counter==1&&dead.state->action==4&&dead.state->image==(38u<<14),
                        "struck woodcutter advances the shared death countdown and selects group 4C3B");
                    struck.alive=2;struck.counter=127;wc.figures[struck.slot]=struck;
                    const auto end=originalFigureFirstUpdate(struck,woodRefs,&wc);
                    need(end.state&&end.state->alive==2&&end.state->counter==127&&originalFigureCanRunVirtual(struck),
                        "dead woodcutter reaches the ordered cleanup after its final death image");}
                wc.activeSide=8;wc.cropBase=((228-8)/2)*229;wc.terrain.assign(51984,0);
                wc.quarryRoadDistance.assign(51984,0);wc.cellHeads.assign(51984,0);
                wc.passability.emplace();wc.passability->fullMovementMasks=true;wc.passability->cells.assign(51984,0);
                wood.x=3;wood.y=3;wood.cell=*wc.cropBase+3*228+3;wood.counter=1;wc.figures[wood.slot]=wood;
                const size_t tree=wood.cell+1;wc.terrain[tree]=1;wc.quarryRoadDistance[tree]=255;wc.passability->cells[tree]=4;
                uint8_t treeAvailability=0;
                const auto unavailable=originalWoodcutterFirstUpdate(wood,woodRefs,&wc,0,&treeAvailability);
                need(unavailable.state&&unavailable.state->alive==2,"a cleared resource flag suppresses a reachable tree");
                treeAvailability=1;
                const auto chosen=originalWoodcutterFirstUpdate(wood,woodRefs,&wc,0,&treeAvailability);
                need(chosen.state&&chosen.state->action==7&&chosen.state->destinationX==4&&chosen.state->destinationY==3,
                    "woodcutter selects a reachable mature tree after the countdown");
                {auto a=wood;a.action=7;a.cell=tree;a.x=4;a.y=3;a.counter=4;a.direction=2;a.previousDirection=3;
                    a.route=1;a.routeLength=a.routeCursor=0;a.progress=20;
                    wc.services.emplace();wc.services->directions.assign(500000,0);wc.services->routeOwners[1]=int(a.slot);
                    wc.modelSpeeds[41]=6;wc.figures[a.slot]=a;wc.feature.assign(51984,0);wc.cellHeads[tree]=uint16_t(a.slot);
                    const auto arrival=originalWoodcutterFirstUpdate(a,woodRefs,&wc);
                    need(arrival.state&&arrival.state->action==8&&arrival.state->counter==0&&arrival.state->direction==3,
                         "woodcutter starts cutting on an unclaimed mature tree");
                    auto rival=a;rival.slot=80;rival.action=8;rival.next=0;wc.figures[80]=rival;wc.cellHeads[tree]=80;
                    const auto busy=originalWoodcutterFirstUpdate(a,woodRefs,&wc);
                    need(busy.state&&busy.state->action==6&&busy.state->counter==0,"occupied tree makes woodcutter retry");
                    wc.cellHeads[tree]=uint16_t(a.slot);wc.figures[a.slot]=a;
                    auto cutting=a;cutting.action=8;cutting.counter=407;cutting.frame=0;
                    const auto still=originalWoodcutterFirstUpdate(cutting,woodRefs,&wc);
                    need(still.state&&still.state->action==8&&still.state->counter==408,"woodcutter cuts through tick 408");
                    wc.feature[tree]=2;wc.buildings->at(9).roadX=3;wc.buildings->at(9).roadY=3;
                    cutting.counter=408;const auto cut=originalWoodcutterFirstUpdate(cutting,woodRefs,&wc);
                    need(cut.state&&cut.state->action==9&&cut.state->subtype==1&&cut.treeExtractions&&
                         cut.treeExtractions->size()==1&&cut.treeExtractions->at(0)==tree&&wc.quarryRoadDistance[tree]==255,
                         "cutting schedules tree depletion transactionally and returns with conifer cargo");
                    auto returning=a;returning.action=9;returning.subtype=1;wc.figures[a.slot]=returning;
                    const auto delivered=originalWoodcutterFirstUpdate(returning,woodRefs,&wc);
                    need(delivered.state&&delivered.state->alive==2&&delivered.buildings->at(9).hunterReturnGoods==20,
                         "woodcutter delivers 20 conifer units before removal");
                    returning.subtype=0;wc.figures[a.slot]=returning;
                    const auto hardwood=originalWoodcutterFirstUpdate(returning,woodRefs,&wc);
                    need(hardwood.state&&hardwood.buildings->at(9).hunterReturnGoods==25,"other trees deliver 25 units");
                }
                {auto large=wc;large.activeSide=100;large.cropBase=((228-100)/2)*229;
                    large.terrain.assign(51984,1);large.quarryRoadDistance.assign(51984,255);
                    large.cellHeads.assign(51984,0);large.passability->cells.assign(51984,4);
                    auto seeker=wood;seeker.x=50;seeker.y=90;seeker.cell=*large.cropBase+90*228+50;
                    std::vector<size_t> first;const unsigned middle=49;
                    for(unsigned y=0;y<100&&first.size()<3999;++y){const unsigned inset=y<=middle?middle-y:y-middle-1;
                        for(unsigned x=inset;x<100-inset&&first.size()<3999;++x)first.push_back(*large.cropBase+y*228+x);}
                    const auto source=originalFigureMatureTree(seeker,large);
                    need(source&&*source&&first.size()==3999&&
                         std::find(first.begin(),first.end(),*large.cropBase+size_t((*source)->second)*228+size_t((*source)->first))!=first.end(),
                         "woodcutter searches the first 3999 candidates before a nearer later batch");
                }
                auto loaded=originalFigureImageInputs(wood);loaded.type=41;loaded.alive=1;
                need(originalFigurePostLoadImages(wood.slot,loaded,woodRefs,0).status==OriginalFigurePostLoadStatus::ImagesCleared,
                     "type 41 clears both saved images on load");
                wc.quarryRoadDistance[tree]=254;
                const auto invalidDraw=originalWoodcutterFirstUpdate(wood,{},&wc,0,&treeAvailability);
                need(!invalidDraw.state&&treeAvailability==1,"failed woodcutter update retains shared availability");
                const auto exhausted=originalWoodcutterFirstUpdate(wood,woodRefs,&wc,0,&treeAvailability);
                need(exhausted.state&&exhausted.state->alive==2&&treeAvailability==0,"exhausted woodcutter clears availability for later workers");
            }
            const auto waiting=originalIronMinerFirstUpdate(miner,minerRefs,&minerContext);
            need(waiting.state&&waiting.state->counter==5&&waiting.state->movementMode==3&&waiting.state->hidden==0,
                 "iron miner waits at its road while its source-search timer advances");
            {
                auto burned=minerContext;
                burned.buildings->at(9).alive=4;
                auto walking=miner;
                walking.action=7;walking.hidden=1;walking.movementMode=11;
                const auto stopped=originalIronMinerFirstUpdate(walking,{},&burned);
                need(stopped.state&&stopped.state->alive==2&&stopped.state->movementMode==3&&
                     stopped.state->hidden==0&&stopped.state->action==walking.action&&
                     stopped.state->progress==walking.progress&&stopped.state->image==walking.image,
                     "a miner retires before moving or drawing when its building is lost");
                burned.buildings->erase(9);
                need(!originalIronMinerFirstUpdate(walking,{},&burned).state,
                     "an absent owner entry cannot establish the miner retirement branch");
            }
            {auto crowded=minerContext;crowded.cellHeads.assign(51984,0);
                auto other=miner;other.slot=80;other.action=8;other.next=0;
                crowded.figures[80]=other;crowded.cellHeads[10000-228]=80;
                need(originalFigureIronOreBusy(crowded,10000)==true,
                     "a working miner beside the ore makes a later arrival retry");
                crowded.figures[80].action=7;
                need(originalFigureIronOreBusy(crowded,10000)==false,
                     "a traveling miner does not claim a deposit before starting work");
                crowded.figures[80].next=80;
                need(!originalFigureIronOreBusy(crowded,10000),"a cyclic figure chain refuses the deposit scan");}
            {auto crowded=minerContext;crowded.activeSide=10;crowded.cropBase=109*229;
                crowded.cellHeads.assign(51984,0);crowded.services.emplace();crowded.services->directions.assign(500000,0);
                auto arriving=miner;arriving.action=7;arriving.counter=11;arriving.frame=1;arriving.x=5;arriving.y=5;
                arriving.cell=*crowded.cropBase+5*229;arriving.home=6;arriving.variant=6;
                arriving.route=1;arriving.routeLength=arriving.routeCursor=0;arriving.progress=20;arriving.direction=2;
                crowded.services->routeOwners[1]=int(arriving.slot);crowded.modelSpeeds[42]=6;crowded.figures[arriving.slot]=arriving;
                auto other=arriving;other.slot=80;other.action=8;other.next=0;
                crowded.figures[80]=other;crowded.cellHeads[arriving.cell]=80;
                const auto retry=originalIronMinerFirstUpdate(arriving,minerRefs,&crowded);
                need(retry.state&&retry.state->action==6&&retry.state->counter==0&&retry.state->frame==1&&retry.state->direction==8,
                     "a miner arriving at occupied ore resets its wait without advancing the saved frame");}
            {
                auto blocked=minerContext;
                blocked.services.emplace().directions.assign(500000,2);
                blocked.modelSpeeds[42]=6;
                auto traveler=miner;
                traveler.action=7;traveler.direction=2;traveler.previousDirection=3;
                traveler.cell=10000;traveler.progress=19;traveler.route=3;traveler.routeCursor=0;traveler.routeLength=3;
                blocked.terrain.assign(51984,0x80);blocked.terrain[10001]=0x108;
                blocked.movementMasks.assign(51984,0x10);
                blocked.services->routeOwners[3]=int(traveler.slot);blocked.figures[traveler.slot]=traveler;
                const auto retry=originalIronMinerFirstUpdate(traveler,minerRefs,&blocked);
                need(retry.state&&retry.state->action==7&&retry.state->direction==3&&retry.state->route==0&&
                     retry.services&&retry.services->routeOwners[3]==0,
                     "an outbound miner releases its route when the next cell is blocked");
                traveler.action=9;traveler.direction=9;
                blocked.services->routeOwners[3]=80;blocked.figures[traveler.slot]=traveler;
                const auto home=originalIronMinerFirstUpdate(traveler,minerRefs,&blocked);
                need(home.state&&home.state->direction==3&&home.state->route==0&&
                     (!home.services||home.services->routeOwners[3]==80),
                     "a returning miner retries before moving and preserves another route owner");
                traveler.direction=10;blocked.figures[traveler.slot]=traveler;
                const auto lost=originalIronMinerFirstUpdate(traveler,minerRefs,&blocked);
                need(lost.state&&lost.state->alive==2&&lost.state->direction==10&&lost.state->progress==19&&
                     (!lost.buildings||lost.buildings->at(9).hunterReturnGoods==blocked.buildings->at(9).hunterReturnGoods),
                     "a failed return retires without crediting ore");
            }
            minerContext.buildings->at(9).type=36;
            for(unsigned n=0;n<0xae;++n)minerArchive.imageIndex[n]=1;
            const auto quarryWait=originalIronMinerFirstUpdate(miner,minerRefs,&minerContext);
            need(quarryWait.state&&quarryWait.state->counter==5&&quarryWait.state->movementMode==11&&quarryWait.state->hidden==0,
                 "quarryman waits using its own movement and image group");
            {
                auto quarry=minerContext;quarry.activeSide=10;quarry.cropBase=109*229;quarry.terrain.assign(51984,0);
                quarry.quarryRoadDistance.assign(51984,255);quarry.cellHeads.assign(51984,0);
                quarry.passability.emplace();quarry.passability->cells.assign(51984,0);quarry.passability->fullMovementMasks=true;
                quarry.models[42]={};quarry.models[42][8]=8;miner.x=5;miner.y=5;miner.counter=10;
                const size_t center=*quarry.cropBase+5*228+5;
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
                    quarry.terrain[size_t(int64_t(center)+dy*228+dx)]=0x20000;
                const auto chosen=originalIronMinerFirstUpdate(miner,minerRefs,&quarry);
                need(chosen.state&&chosen.state->action==7&&chosen.state->destinationX==5&&chosen.state->destinationY==5&&
                     chosen.state->home==8&&chosen.state->variant==0,"quarryman binds the first stone-source witness after waiting");
                auto arriving=miner;arriving.action=7;arriving.cell=center;arriving.destinationX=5;arriving.destinationY=5;
                arriving.route=1;arriving.routeLength=arriving.routeCursor=0;arriving.progress=20;arriving.direction=2;
                quarry.services.emplace();quarry.services->directions.assign(500000,0);quarry.services->routeOwners[1]=int(arriving.slot);
                quarry.modelSpeeds[42]=6;quarry.figures[arriving.slot]=arriving;
                need(!originalIronMinerFirstUpdate(arriving,minerRefs,&quarry).state,"strict quarry arrival requires scratch evidence");
                quarry.stoneArrivalDestinationHypothesis=true;
                const auto started=originalIronMinerFirstUpdate(arriving,minerRefs,&quarry);
                need(started.state&&started.state->action==8&&started.state->counter==0&&started.state->direction==0,
                     "hypothetical matching scratch starts work with the original same-cell direction");
                if(started.state){auto working=*started.state;quarry.figures[working.slot]=working;quarry.crtRandom=1;
                    const auto tick=originalIronMinerFirstUpdate(working,minerRefs,&quarry);
                    need(tick.state&&tick.state->counter==1&&tick.crtRandomCalls==1,"quarry work advances its timer and sound RNG");
                    working.counter=2040;need(!originalIronMinerFirstUpdate(working,minerRefs,&quarry).state,
                         "unbound quarry extraction and cart allocation withhold the work completion");}
                auto other=arriving;other.slot=80;other.action=8;other.next=0;quarry.figures[arriving.slot]=arriving;
                quarry.figures[80]=other;quarry.cellHeads[center]=80;
                const auto retry=originalIronMinerFirstUpdate(arriving,minerRefs,&quarry);
                need(retry.state&&retry.state->action==6&&retry.state->counter==0,"occupied quarry cell retries its source search");
            }
            minerContext.buildings->at(9).type=40;
            miner.counter=10;
            need(!originalIronMinerFirstUpdate(miner,minerRefs,&minerContext).state,
                 "iron miner source selection refuses without a complete terrain service");
            miner.action=8;miner.counter=2;miner.frame=1;minerContext.crtRandom.reset();
            need(!originalIronMinerFirstUpdate(miner,minerRefs,&minerContext).state,
                 "mining sound variation requires its CRT random input");
            minerContext.crtRandom=1;
            const auto working=originalIronMinerFirstUpdate(miner,minerRefs,&minerContext);
            need(working.state&&working.state->counter==3&&working.state->frame==0&&working.crtRandomCalls==1,
                 "working miner advances its animation and consumes the sound variation once");
            miner.counter=408;miner.frame=0;minerContext.buildings->at(9).roadX=7;minerContext.buildings->at(9).roadY=8;
            const auto finished=originalIronMinerFirstUpdate(miner,minerRefs,&minerContext);
            need(finished.state&&finished.state->action==9&&finished.state->destinationX==7&&finished.state->destinationY==8,
                 "a completed mining shift heads back to its owner's road");
            miner=*finished.state;miner.direction=8;miner.frame=0;
            const auto delivered=originalIronMinerFirstUpdate(miner,minerRefs,&minerContext);
            need(delivered.state&&delivered.state->alive==2&&delivered.buildings&&delivered.buildings->at(9).hunterReturnGoods==25,
                 "an arriving iron miner deposits 25 units before retirement");}
        waitingWatch.counter=1;context.figures[waitingWatch.slot]=waitingWatch;
        need(!originalFigureFirstUpdate(waitingWatch,refs,&context,0xc0).state,"Watchtower road-cell selection remains an explicit boundary");
        {auto roads=context;roads.cropBase=8627;roads.activeSide=84;roads.terrain.assign(51984,0);roads.buildingOwners.assign(51984,0);roads.roadNetworks.assign(51984,0);
            auto& b=roads.buildings->at(9);b.x=5;b.y=6;b.roadX=5;b.roadY=6;b.size=1;
            const size_t first=8627+5*228+5,second=first+1;roads.terrain[first]=roads.terrain[second]=0x40;
            roads.roadNetworks[first]=2;roads.roadNetworks[second]=1;roads.roadNetworks[1]=1;roads.figures[waitingWatch.slot]=waitingWatch;
            const auto departure=originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0);
            need(departure.state&&departure.state->action==7&&departure.state->destinationX==6&&departure.state->destinationY==5&&
                 departure.state->counter==0&&departure.state->hidden==1,
                 "Watchtower selects the best ranked road within the first successful radius");
            b.roadX=6;b.roadY=5;roads.roadNetworks[first]=1;roads.roadNetworks[second]=2;
            const auto savedRoad=originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0);
            need(savedRoad.state&&savedRoad.state->destinationX==6&&savedRoad.state->destinationY==5,
                 "Watchtower starts its road search at the saved owner road, even when the footprint has a better-ranked neighbor");
            auto house=b;house.type=4;(*roads.buildings)[10]=house;roads.buildingOwners[second]=10;
            need(originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0).state.has_value(),
                 "type4 house uses the shared 7ABA38 road virtual without the type6 hypothesis");
            auto withRuin=roads;
            withRuin.buildings->at(10).type=161;
            withRuin.terrain[second]=0x1088;
            const auto besideRuin=originalFigureFirstUpdate(waitingWatch,refs,&withRuin,0xc0);
            need(besideRuin.state&&besideRuin.state->action==7&&besideRuin.state->destinationX==5&&besideRuin.state->destinationY==5,
                 "ranked road search beside a dry ruin keeps the adjacent road");
            auto blockedRoad=roads;
            blockedRoad.buildings->at(10).type=126;
            blockedRoad.terrain[first]=0x80;
            blockedRoad.terrain[second]=0xc8;
            const auto ranked=originalFigureRankedRoadTarget(b,blockedRoad);
            need(ranked&&*ranked&&(**ranked).first==6&&(**ranked).second==5,
                 "ranked road search uses the unchanged roadblock cell offset");
            // 5188B0 -> 42D480 -> 7ABA38+D0. Every residential tier
            // uses the same road probe, including a house just upgraded to 6.
            for(uint16_t type=2;type<=17;++type){
                house.type=type;(*roads.buildings)[10]=house;
                const auto target=originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0);
                need(target.state&&target.state->action==7&&target.state->destinationX==6&&target.state->destinationY==5,
                     "all residential tiers leave the saved owner road offset intact");
            }
            house.type=6;(*roads.buildings)[10]=house;
            need(originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0).state.has_value(),
                 "watchman departs beside a type-6 house with no hypothesis set");
            house.type=0xffff;(*roads.buildings)[10]=house;
            need(!originalFigureFirstUpdate(waitingWatch,refs,&roads,0xc0).state,
                 "strict road search refuses an unknown building virtual");}
        context.figures[watch.slot]=watch;
        const auto wrapped=originalFigureFirstUpdate(watch,refs,&context,0xc0);
        need(wrapped.state&&wrapped.state->frame==0&&wrapped.state->progress==3,
            "Watchtower frame wrap uses saved zero criminal count before continuing normal roam");
        context.services->criminalCount.reset();need(!originalFigureFirstUpdate(watch,refs,&context,0xc0).state,
            "Watchtower frame wrap refuses unknown criminal count");
        context.services->criminalCount=1;need(!originalFigureFirstUpdate(watch,refs,&context,0xc0).state,
            "positive criminal count requires target search rather than taking the zero-count branch");
        {auto returned=context;returned.services->criminalCount=0;returned.cropBase=8627;returned.activeSide=84;
            returned.buildingOwners.assign(51984,0);returned.buildingOwners[watch.cell]=9;
            auto entering=watch;entering.action=7;entering.frame=0;entering.freeRemainingX=entering.freeRemainingY=0;
            entering.home=0;returned.figures[entering.slot]=entering;returned.cellHeads.assign(51984,0);returned.cellHeads[watch.cell]=uint16_t(watch.slot);
            const auto home=originalFigureFirstUpdate(entering,refs,&returned,0xc0);
            need(home.state&&home.state->alive==2&&home.state->frame==1&&home.state->hidden==1,
                "Watchtower return free arrival reaches occupied owner cell and removes with its incremented frame");
            entering.frame=7;returned.figures[entering.slot]=entering;
            const auto advancing=originalFigureFirstUpdate(entering,refs,&returned,0xc0);
            need(advancing.state&&advancing.state->frame==8,
                "Watchtower action7 retains the incremented frame during free movement");}
        auto school=watch;school.type=34;school.action=6;school.counter=1;school.owner=9;school.subX=100;school.subY=120;
        context.models[34]={};context.models[34][15]=30;context.buildings->at(9).type=0xd3;
        context.buildings->at(9).x=5;context.buildings->at(9).y=6;context.buildings->at(9).size=1;
        context.buildings->at(9).roadX=5;context.buildings->at(9).roadY=6;context.buildings->at(9).delegatedCount=1;
        context.activeSide=84;context.cropBase=8627;context.buildingOwners.assign(51984,0);context.figures[school.slot]=school;
        {auto struck=school;struck.action=4;struck.counter=0;struck.frame=11;context.figures[struck.slot]=struck;
            const auto dead=originalFigureFirstUpdate(struck,refs,&context,0xc0);
            need(dead.state&&dead.state->counter==1&&dead.state->frame==0&&dead.state->movementMode==18&&
                dead.state->image==(38u<<14)+1,"struck musician advances its death counter and selects school death art");
            struck.alive=2;struck.counter=127;context.figures[struck.slot]=struck;
            need(originalFigureCanRunVirtual(struck)&&originalFigureFirstUpdate(struck,refs,&context,0xc0).state,
                "dead musician completes its death image before delegated-count cleanup");
            context.figures[school.slot]=school;}
        for(bool announcer:{false,true}){
            auto offRoad=context;
            auto exiting=school;
            auto& venue=offRoad.buildings->at(9);
            if(announcer){
                exiting.type=36;venue.type=71;venue.size=2;venue.primaryFigure=int16_t(exiting.slot);
                offRoad.models[36]={};offRoad.models[36][15]=50;
                offRoad.figures[exiting.slot]=exiting;
            }
            offRoad.terrain.assign(51984,0x88);
            const auto result=originalFigureFirstUpdate(exiting,refs,&offRoad,0x88);
            need(result.state&&result.state->alive==2&&result.state->action==6&&
                 result.state->hidden==1&&!result.state->counter&&!result.state->frame,
                 "a school or market walker with no road retires at the end of its countdown");
            if(announcer){
                auto retired=*result.state;
                offRoad.cellHeads.assign(51984,0);offRoad.cellHeads.at(retired.cell)=uint16_t(retired.slot);
                offRoad.figures[retired.slot]=retired;
                need(originalFigureRemoveArrivedWorker(retired,offRoad)&&!venue.primaryFigure,
                     "a stranded announcer releases its venue walker slot");
            }
            offRoad.terrain.clear();
            need(!originalFigureFirstUpdate(exiting,refs,&offRoad,0x88).state,
                 "missing terrain does not prove a walker is stranded");
        }
        const auto departed=originalFigureFirstUpdate(school,refs,&context,0xc0);
        need(departed.state&&departed.state->action==7&&departed.state->counter==0&&departed.state->hidden==1&&
            departed.state->freeRemainingX==0&&departed.state->freeRemainingY==0&&departed.state->destinationX==5,
            "MusicSchool counter1 initializes owner-road free target without moving in the countdown call");
        school=*departed.state;context.figures[school.slot]=school;context.cellHeads.assign(51984,0);context.cellHeads[10000]=uint16_t(school.slot);
        OriginalFigureBuildingLink venue;venue.type=0x47;venue.alive=1;venue.entertainmentRoad=1;venue.entertainment=std::array<uint8_t,3>{0,20,0};
        context.buildings->emplace(10,venue);
        const auto finished=originalFigureFirstUpdate(school,refs,&context,0xc0);
        need(finished.state&&finished.state->alive==2&&finished.state->movementMode==1&&finished.state->hidden==1,
            "MusicSchool excludes venue music20 above both search thresholds before producing removal");
        context.buildings->at(10).entertainment->at(1)=16;
        need(!originalFigureFirstUpdate(school,refs,&context,0xc0).state,
            "qualifying venue music16 refuses positive weighted routing without publishing free-step writes");
        auto schoolWalker=school;schoolWalker.action=8;schoolWalker.route=3;schoolWalker.routePhase=0;
        schoolWalker.direction=2;schoolWalker.progress=7;schoolWalker.subX=100;schoolWalker.alive=1;
        context.figures[schoolWalker.slot]=schoolWalker;context.modelSpeeds[34]=5;
        const auto schoolMoved=originalFigureFirstUpdate(schoolWalker,refs,&context,0xc0);
        need(schoolMoved.state&&schoolMoved.state->routePhase==1&&schoolMoved.state->progress==8&&schoolMoved.state->subX==101,
            "MusicSchool action8 uses model speed5 and advances its fractional phase");
        {auto arriving=schoolWalker;arriving.delivery=10;arriving.direction=8;arriving.progress=20;arriving.routePhase=3;
            arriving.routeLength=arriving.routeCursor=0;arriving.destinationX=arriving.x;arriving.destinationY=arriving.y;
            context.figures[arriving.slot]=arriving;const auto delivered=originalFigureFirstUpdate(arriving,refs,&context,0xc0);
            need(delivered.state&&delivered.state->alive==2&&delivered.buildings->at(10).entertainment->at(1)==32&&
                context.buildings->at(10).entertainment->at(1)==16,
                "musician arrival sets venue music to 32 without mutating the input");}
        {auto acrobat=schoolWalker;acrobat.type=32;acrobat.delivery=10;acrobat.direction=8;acrobat.progress=20;acrobat.routePhase=3;
            acrobat.routeLength=acrobat.routeCursor=0;acrobat.destinationX=acrobat.x;acrobat.destinationY=acrobat.y;
            context.buildings->at(9).type=212;context.models[32]={};context.models[32][15]=30;context.modelSpeeds[32]=5;
            context.figures[acrobat.slot]=acrobat;const auto delivered=originalFigureFirstUpdate(acrobat,refs,&context,0xc0);
            need(delivered.state&&delivered.state->alive==2&&delivered.buildings->at(10).entertainment->at(0)==32&&
                delivered.buildings->at(10).entertainment->at(1)==16,"acrobat arrival supplies only the venue acrobat byte");
            context.buildings->at(9).type=211;}
        auto removed=*finished.state;context.figures[school.slot]=removed;
        need(originalFigureRemoveArrivedWorker(removed,context)&&!removed.alive&&*context.buildings->at(9).delegatedCount==0,
            "MusicSchool removal decrements its owner count and unlinks before resetting the figure");
        {auto retire=context;auto miner=school;miner.type=42;miner.owner=9;miner.alive=2;miner.action=9;miner.route=0;miner.home=5;
            retire.buildings->at(9).type=40;retire.buildings->at(9).delegatedCount=1;retire.buildings->at(9).worker=17;
            retire.figures[miner.slot]=miner;retire.cellHeads[miner.cell]=uint16_t(miner.slot);
            need(originalFigureRemoveArrivedWorker(miner,retire)&&!miner.alive&&*retire.buildings->at(9).delegatedCount==0&&retire.buildings->at(9).worker==0,
                "returning iron miner decrements its owner's active count on removal");}
        {auto retire=context;auto wood=school;wood.type=41;wood.owner=9;wood.alive=2;wood.action=9;wood.route=0;wood.home=0;
            retire.buildings->at(9).type=38;retire.buildings->at(9).delegatedCount=1;
            retire.figures[wood.slot]=wood;retire.cellHeads[wood.cell]=uint16_t(wood.slot);
            need(originalFigureRemoveArrivedWorker(wood,retire)&&!wood.alive&&*retire.buildings->at(9).delegatedCount==0,
                "returning woodcutter decrements its owner count and unlinks");}
        {auto retire=context;auto quarryman=school;quarryman.type=42;quarryman.owner=9;quarryman.alive=2;quarryman.action=9;quarryman.route=0;
            retire.buildings->at(9).type=36;retire.buildings->at(9).delegatedCount=1;
            retire.figures[quarryman.slot]=quarryman;retire.cellHeads[quarryman.cell]=uint16_t(quarryman.slot);
            need(originalFigureRemoveArrivedWorker(quarryman,retire)&&!quarryman.alive&&*retire.buildings->at(9).delegatedCount==0,
                "returning quarryman decrements the stoneworks active count on removal");}
        auto inspector=school;inspector.type=39;inspector.action=7;inspector.alive=1;inspector.home=0;
        context.buildings->at(9).type=0x7c;context.buildings->at(9).primaryFigure=int16_t(inspector.slot);
        context.models[39]={};context.models[39][15]=30;context.modelSpeeds[39]=6;
        context.buildingOwners[inspector.cell]=9;context.figures[inspector.slot]=inspector;
        context.cellHeads[inspector.cell]=uint16_t(inspector.slot);
        const auto inspectionFinished=originalFigureFirstUpdate(inspector,refs,&context,0xc0);
        need(inspectionFinished.state&&inspectionFinished.state->alive==2&&inspectionFinished.state->action==7&&
            inspectionFinished.buildings->at(9).primaryFigure==int(inspector.slot),
            "Inspector owner-cell arrival marks state2 before dispatcher cleanup, preserving action7 and owner link");
        for(bool secondary:{false,true}){auto tax=context;auto returning=*inspectionFinished.state;returning.type=27;
            auto& owner=tax.buildings->at(9);owner.type=125;owner.primaryFigure=secondary?777:int16_t(returning.slot);
            owner.secondaryFigures={778,secondary?int16_t(returning.slot):int16_t(779)};tax.figures[returning.slot]=returning;
            need(originalFigureRemoveArrivedWorker(returning,tax)&&!returning.alive&&
                tax.buildings->at(9).primaryFigure==(secondary?777:0)&&tax.buildings->at(9).secondaryFigures[1]==(secondary?0:779)&&
                tax.cellHeads[inspector.cell]==0&&tax.freeSlots.back()==inspector.slot,
                "returning tax official clears its matching office link and frees its pool slot");}
        {auto clinic=context;auto returning=*inspectionFinished.state;returning.type=31;
            clinic.buildings->at(9).type=208;clinic.figures[returning.slot]=returning;
            need(originalFigureRemoveArrivedWorker(returning,clinic)&&!returning.alive&&
                !clinic.buildings->at(9).primaryFigure&&clinic.freeSlots.back()==returning.slot,
                "returning acupuncturist frees its clinic's walker slot");}
        for(uint8_t type:{30,31}){
            auto clinic=context;auto returning=inspector;returning.type=type;returning.action=9;
            auto& owner=clinic.buildings->at(9);owner.alive=4;owner.type=type==30?207:208;
            clinic.figures[returning.slot]=returning;
            auto stopped=originalFigureFirstUpdate(returning,refs,&clinic,0x40);
            need(stopped.state&&stopped.state->alive==2&&stopped.state->action==9&&
                 stopped.state->frame==returning.frame&&stopped.state->cell==returning.cell&&
                 originalFigureRemoveArrivedWorker(*stopped.state,clinic)&&!clinic.buildings->at(9).primaryFigure,
                 "a collapsed clinic retires its returning walker before movement and clears its owner link");
        }
        auto removedInspector=*inspectionFinished.state;
        need(originalFigureRemoveArrivedWorker(removedInspector,context)&&!removedInspector.alive&&
            context.buildings->at(9).primaryFigure==0&&context.cellHeads[inspector.cell]==0&&context.freeSlots.back()==inspector.slot,
            "Inspector removal clears primary owner, unlinks and appends the freed slot");
        removedInspector=*inspectionFinished.state;context.figures[inspector.slot]=removedInspector;
        context.cellHeads[inspector.cell]=uint16_t(inspector.slot);context.buildings->at(9).primaryFigure=777;
        context.buildings->at(9).secondaryFigures={778,int16_t(inspector.slot)};
        need(originalFigureRemoveArrivedWorker(removedInspector,context)&&context.buildings->at(9).primaryFigure==777&&
            context.buildings->at(9).secondaryFigures==std::array<int16_t,2>{778,0},
            "Inspector removal clears only matching secondary+6C and retains unrelated primary and first secondary");
        {auto returning=school;returning.type=35;returning.action=8;returning.roamSteps=2880;returning.progress=2;
            returning.roamState=1;returning.direction=2;returning.previousDirection=2;returning.route=3;
            context.models[35]={};context.models[35][15]=30;context.buildings->at(9).type=0xd6;
            context.buildings->at(9).primaryFigure=int16_t(returning.slot);context.figures[returning.slot]=returning;
            context.services->routeOwners[3]=int16_t(returning.slot);
            const auto departure=originalFigureFirstUpdate(returning,refs,&context,0xc0);
            need(departure.state&&departure.state->action==9&&departure.state->route==0&&departure.state->progress==3&&
                departure.state->roamSteps==2886&&departure.services->routeOwners[3]==0,
                "delegated roam expiry selects owner road and releases route before the final same-call roam step");
            returning=*departure.state;returning.direction=0;returning.progress=20;returning.route=0;
            returning.destinationX=returning.x;returning.destinationY=returning.y;
            context.passability.emplace();context.passability->fullMovementMasks=true;context.passability->spawn.cropBase=*context.cropBase;
            context.passability->cells.assign(51984,0x12c);context.figures[returning.slot]=returning;
            const auto atRoad=originalFigureFirstUpdate(returning,refs,&context,0xc0);
            need(atRoad.state&&atRoad.state->action==7&&atRoad.state->roamSteps==0&&
                atRoad.state->destinationX==5&&atRoad.state->destinationY==6,
                "delegated return arrival initializes free movement from the road to the owner's occupied cell");
            auto entertainerReturn=returning;entertainerReturn.type=36;context.models[36]={};context.models[36][15]=30;
            context.buildings->at(9).type=0x47;context.figures[entertainerReturn.slot]=entertainerReturn;
            const auto venueArrival=originalFigureFirstUpdate(entertainerReturn,refs,&context,0xc0);
            need(venueArrival.state&&venueArrival.state->alive==2&&venueArrival.state->action==9,
                "entertainer owner predicate removes type36 on road arrival");
            context.buildings->at(9).type=0xd6;
            returning=*atRoad.state;returning.subX=100;returning.subY=120;returning.freeRemainingX=returning.freeRemainingY=0;
            context.figures[returning.slot]=returning;context.cellHeads[returning.cell]=uint16_t(returning.slot);
            const auto home=originalFigureFirstUpdate(returning,refs,&context,0xc0);
            need(home.state&&home.state->alive==2&&home.state->action==7,
                "delegated free arrival on its occupied owner cell marks removal without beginning another roam");
            context.buildings->at(9).delegatedCount=1;
            auto cleared=*home.state;context.figures[cleared.slot]=cleared;
            need(originalFigureRemoveArrivedWorker(cleared,context)&&context.buildings->at(9).primaryFigure==int16_t(returning.slot)&&
                *context.buildings->at(9).delegatedCount==0&&context.cellHeads[returning.cell]==0,
                "shrine walker removal decrements delegated count and preserves the primary link");}
        {auto delivery=carrier;delivery.type=19;delivery.action=10;delivery.counter=10;delivery.amount=3;
            delivery.subtype=18;delivery.owner=9;delivery.delivery=8;delivery.home=0;delivery.homeX=4;delivery.homeY=7;
            context.buildings->at(8)=receiving;context.buildings->at(8).storage->at(2)={0,0,400};
            context.goods->policies[0].limit[18]=3200;context.buildings->at(9).type=0x23;
            context.buildings->at(9).primaryFigure=int16_t(delivery.slot);context.figures[delivery.slot]=delivery;
            const auto delivered=originalFigureFirstUpdate(delivery,refs,&context,0xc0);
            need(delivered.state&&delivered.state->action==13&&delivered.state->amount==0&&delivered.state->counter==0&&
                delivered.state->destinationX==4&&delivered.state->destinationY==7&&delivered.buildings->at(8).storage->at(2).amount==3,
                "full warehouse delivery publishes credited compartments and zero-cargo home continuation together");
            {auto exportStation=context;auto& station=exportStation.buildings->at(8);station.type=0x3a;
                station.storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});station.storage->front()={19,400,400};
                auto& policy=exportStation.goods->policies[0];policy.trade[25]=7;policy.limit[25]=400;
                exportStation.goods->trade7[25]=0;const auto stored=exportStation.goods->warehouse[25];
                auto pottery=delivery;pottery.subtype=25;pottery.amount=100;exportStation.figures[pottery.slot]=pottery;
                const auto exported=originalFigureFirstUpdate(pottery,refs,&exportStation,0xc0);
                need(exported.state&&exported.state->action==13&&!exported.state->amount&&
                     exported.buildings->at(8).storage->at(1).resource==25&&exported.buildings->at(8).storage->at(1).amount==100&&
                     exported.goods->trade7[25]==100&&exported.goods->warehouse[25]==stored&&!exported.buildings->at(8).incomingFigures,
                     "pottery cart unloads into an export station's trade pool and returns empty");}
            {auto quarryDelivery=context;quarryDelivery.buildings->at(9).type=36;quarryDelivery.buildings->at(9).quarryCartCount=1;
                quarryDelivery.buildings->at(8).storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
                quarryDelivery.goods->policies[0].limit[20]=400;auto stone=delivery;stone.subtype=20;stone.amount=100;
                quarryDelivery.figures[stone.slot]=stone;
                const auto deposited=originalFigureFirstUpdate(stone,refs,&quarryDelivery,0xc0);
                need(deposited.state&&deposited.state->action==13&&!deposited.state->amount&&
                     deposited.buildings->at(8).storage->at(0).amount==100&&deposited.goods->warehouse[20]==100,
                     "stoneworks carrier deposits stone and starts its empty return in one update");}
            auto rejectedContext=context;rejectedContext.buildings->at(8).workers=0;
            rejectedContext.goods->industrySearch->fill(1);rejectedContext.goods->storageSearch->fill(1);
            const auto retainedCargo=originalFigureFirstUpdate(delivery,refs,&rejectedContext,0xc0);
            need(retainedCargo.state&&retainedCargo.state->amount==3&&retainedCargo.state->action==6&&retainedCargo.state->counter==0&&
                retainedCargo.state->stationary==1&&retainedCargo.state->delivery==0&&retainedCargo.goods->warehouse[18]==rejectedContext.goods->warehouse[18],
                "rejected delivery retains all cargo and enters stationary search failure without inventing warehouse credit");
            auto partial=context;partial.goods->industrySearch->fill(1);partial.goods->storageSearch->fill(1);
            auto& partialB=partial.buildings->at(8);
            partialB.storage=std::vector<OriginalStorageCompartment>(8,{24,400,400});partialB.storage->back()={18,399,400};
            partial.goods->warehouse[18]=399;
            const auto partialDelivery=originalFigureFirstUpdate(delivery,refs,&partial,0xc0);
            need(partialDelivery.state&&partialDelivery.state->amount==3&&partialDelivery.state->action==6&&
                partialDelivery.buildings->at(8).storage->back().amount==400&&partialDelivery.goods->warehouse[18]==400&&
                partialDelivery.state->amount==delivery.amount,
                "type19 retains cargo when physical exhaustion reports zero after a write");
            const auto missingImage=originalFigureFirstUpdate(delivery,{},&partial,0xc0);
            need(!missingImage.state&&!missingImage.goods&&!missingImage.buildings&&partial.goods->warehouse[18]==399&&
                partial.buildings->at(8).storage->back().amount==399&&partial.figures.at(delivery.slot).amount==3,
                "late image failure publishes none of a tentative partial transfer");
            const auto retryDelivery=originalFigureFirstUpdate(delivery,refs,&partial,0xc0);
            need(retryDelivery.state&&retryDelivery.state->amount==partialDelivery.state->amount&&
                retryDelivery.goods->warehouse==partialDelivery.goods->warehouse,
                "same-input retry after failed image selection is deterministic and cannot double-credit");
            auto orderedInput=partial;orderedInput.figures.clear();orderedInput.cellHeads.assign(51984,0);
            for(size_t slot=0;slot<2000;++slot){OriginalFigure dead;dead.slot=slot;orderedInput.figures.emplace(slot,dead);}
            orderedInput.figures.at(delivery.slot)=delivery;orderedInput.cellHeads[delivery.cell]=uint16_t(delivery.slot);
            orderedInput.terrain.assign(51984,0xc0);
            auto later=delivery;later.slot=delivery.slot+1;later.cell=51984;orderedInput.figures.at(later.slot)=later;
            const auto refusedPass=originalFigureOrderedNextPass(orderedInput,refs);
            need(refusedPass.accepted&&!refusedPass.complete&&!refusedPass.context&&refusedPass.computed==0&&
                refusedPass.prefixComputed==1&&!refusedPass.figures.at(delivery.slot).state&&
                !refusedPass.figures.at(delivery.slot).goods&&orderedInput.goods->warehouse[18]==399&&
                orderedInput.buildings->at(8).storage->back().amount==399,
                "blocked later slot discards an earlier successful cargo transfer and all stock publication");
            auto industrial=delivery;industrial.action=12;industrial.counter=4;industrial.delivery=10;industrial.amount=100;
            auto kilnContext=context;OriginalFigureBuildingLink kiln;kiln.type=0x2b;kiln.alive=1;kiln.industryInput=300;kiln.incomingFigures=1;
            kilnContext.buildings->at(10)=kiln;kilnContext.figures[industrial.slot]=industrial;
            const auto kilnWait=originalFigureFirstUpdate(industrial,refs,&kilnContext,0xc0);
            need(kilnWait.state&&kilnWait.state->action==12&&kilnWait.state->counter==5&&kilnWait.buildings->at(10).industryInput==300,
                "industrial action12 waits through counter5 before delivering retained cargo");
            industrial.counter=5;const auto kilnDelivery=originalFigureFirstUpdate(industrial,refs,&kilnContext,0xc0);
            need(kilnDelivery.state&&kilnDelivery.state->action==13&&kilnDelivery.state->amount==0&&kilnDelivery.state->counter==0&&
                kilnDelivery.buildings->at(10).industryInput==400&&kilnDelivery.buildings->at(10).incomingFigures==0&&
                kilnDelivery.state->destinationX==industrial.homeX&&kilnDelivery.goods->warehouse==kilnContext.goods->warehouse,
                "Kiln accepts100 main input, rounds stock, debits reciprocal reservation and sends empty carrier home without warehouse credit");
            {auto silkContext=kilnContext;auto silkCart=industrial;silkCart.subtype=12;silkContext.buildings->at(10).type=47;silkContext.figures[silkCart.slot]=silkCart;
                const auto accepted=originalFigureFirstUpdate(silkCart,refs,&silkContext,0xc0);
                need(accepted.state&&accepted.state->action==13&&accepted.state->amount==0&&accepted.buildings->at(10).industryInput==400,
                     "weaver receives raw silk with the industrial input callback");}
            delivery=*delivered.state;delivery.action=12;context.figures[delivery.slot]=delivery;
            const auto home=originalFigureFirstUpdate(delivery,refs,&context,0xc0);
            need(home.state&&home.state->alive==2&&home.state->image==0,
                "zero-cargo action12 marks removal before selecting an image");
            auto cleared=*home.state;context.figures[cleared.slot]=cleared;context.cellHeads[cleared.cell]=uint16_t(cleared.slot);
            need(originalFigureRemoveArrivedWorker(cleared,context)&&context.buildings->at(9).primaryFigure==0,
                "zero-cargo delivery removal clears the original production building primary");
            {auto farm=context;auto farmReturn=*home.state;farm.buildings->at(9).type=193;
                farm.buildings->at(9).primaryFigure=int16_t(farmReturn.slot);farm.figures.at(farmReturn.slot)=farmReturn;
                farm.cellHeads.at(farmReturn.cell)=uint16_t(farmReturn.slot);
                need(originalFigureRemoveArrivedWorker(farmReturn,farm)&&!farmReturn.alive&&farm.buildings->at(9).primaryFigure==0,
                    "empty farm goods carrier clears its matching primary link on removal");
                farmReturn=*home.state;farm.buildings->at(9).primaryFigure=777;farm.buildings->at(9).secondaryFigures[1]=int16_t(farmReturn.slot);
                farm.figures.at(farmReturn.slot)=farmReturn;farm.cellHeads.at(farmReturn.cell)=uint16_t(farmReturn.slot);
                need(originalFigureRemoveArrivedWorker(farmReturn,farm)&&farm.buildings->at(9).primaryFigure==777&&
                    farm.buildings->at(9).secondaryFigures[1]==0,"farm carrier clears only its matching embedded secondary link");
                farmReturn=*home.state;farm.figures.at(farmReturn.slot)=farmReturn;farm.cellHeads.at(farmReturn.cell)=uint16_t(farmReturn.slot);
                need(originalFigureRemoveArrivedWorker(farmReturn,farm)&&farm.buildings->at(9).primaryFigure==777,
                    "farm carrier without a matching owner link leaves the other primary untouched");}
            auto cart=delivery;cart.type=20;cart.action=9;cart.owner=cart.home=0;cart.leaderLink=int16_t(delivery.slot+1);
            context.figures[cart.slot]=cart;OriginalFigure gone;gone.slot=size_t(cart.leaderLink);context.figures[gone.slot]=gone;
            const auto orphan=originalFigureFirstUpdate(cart,refs,&context,0xc0);
            need(orphan.state&&orphan.state->alive==2&&orphan.state->image==cart.image,
                "cart with a removed goods root marks state2 before changing its image");
            cleared=*orphan.state;context.figures[cleared.slot]=cleared;context.cellHeads[cleared.cell]=uint16_t(cleared.slot);
            need(originalFigureRemoveArrivedWorker(cleared,context)&&!cleared.alive&&context.freeSlots.back()==cart.slot,
                "orphan cart removal unlinks and appends its original slot to the allocator FIFO");
            auto returned=delivery;returned.type=22;returned.action=9;returned.owner=8;returned.amount=3;returned.subtype=18;
            returned.route=0;returned.routePhase=1;returned.destinationX=returned.x;returned.destinationY=returned.y;
            context.passability->spawn.cropBase=*context.cropBase;context.buildings->at(8).primaryFigure=int16_t(returned.slot);
            context.figures[returned.slot]=returned;context.modelSpeeds[22]=6;
            auto partialReturn=context;partialReturn.buildings->at(8).storage=
                std::vector<OriginalStorageCompartment>(8,{24,400,400});partialReturn.buildings->at(8).storage->back()={18,399,400};
            partialReturn.goods->warehouse[18]=399;
            const auto partialAccepted=originalFigureFirstUpdate(returned,refs,&partialReturn,0xc0);
            need(partialAccepted.state&&partialAccepted.state->alive==1&&partialAccepted.state->action==6&&
                partialAccepted.state->amount==3&&partialAccepted.state->watchCoverage==3&&partialAccepted.state->routePhase==1&&partialAccepted.state->counter==0&&
                partialAccepted.buildings->at(8).storage->back().amount==400&&partialAccepted.goods->warehouse[18]==400&&
                partialReturn.buildings->at(8).storage->back().amount==399&&partialReturn.figures.at(returned.slot).amount==3,
                "type22 physical exhaustion retains cargo and returns to search after a partial write");
            const auto accepted=originalFigureFirstUpdate(returned,refs,&context,0xc0);
            need(accepted.state&&accepted.state->alive==2&&accepted.state->amount==0&&
                accepted.buildings->at(8).storage->at(2).amount==3,
                "type22 return arrival credits remaining goods to its warehouse owner before marking removal");
            cleared=*accepted.state;context.figures[cleared.slot]=cleared;context.cellHeads[cleared.cell]=uint16_t(cleared.slot);
            need(originalFigureRemoveArrivedWorker(cleared,context)&&context.buildings->at(8).primaryFigure==0,
                "type22 full return clears its warehouse primary with zero remaining cargo");
            cleared=*accepted.state;context.figures[cleared.slot]=cleared;context.cellHeads[cleared.cell]=uint16_t(cleared.slot);
            context.buildings->at(8).primaryFigure=777;context.buildings->at(8).secondaryFigures[1]=int16_t(cleared.slot);
            need(originalFigureRemoveArrivedWorker(cleared,context)&&context.buildings->at(8).primaryFigure==777&&
                context.buildings->at(8).secondaryFigures[1]==0,
                "warehouse return removal clears only matching embedded6C when primary belongs to another figure");
            auto traded=returned;traded.type=21;traded.action=10;traded.owner=9;traded.delivery=8;traded.home=0;context.modelSpeeds[21]=6;
            auto& station=context.buildings->at(9);station.type=0x3a;station.alive=1;station.workers=1;station.suppress=0;
            station.storagePolicy=0;station.storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
            station.cargoFigures[0]=station.cargoFigures[2]=int16_t(traded.slot);context.goods->policies[0].trade[18]=7;
            context.goods->policies[0].limit[18]=6000;context.goods->trade7[18]=50;context.figures[traded.slot]=traded;
            auto partialTrade=context;partialTrade.buildings->at(9).storage=
                std::vector<OriginalStorageCompartment>(15,{24,400,400});partialTrade.buildings->at(9).storage->back()={18,399,400};
            partialTrade.goods->trade7[18]=399;
            const auto refusedTrade=originalFigureFirstUpdate(traded,refs,&partialTrade,0xc0);
            need(!refusedTrade.state&&!refusedTrade.goods&&!refusedTrade.buildings&&
                partialTrade.buildings->at(9).storage->back().amount==399&&partialTrade.goods->trade7[18]==399&&
                partialTrade.figures.at(traded.slot).amount==3,
                "type21 partial home return rolls back both stock and mode7 pool instead of discarding residual cargo");
            {auto empty=partialTrade;auto mode3=traded;mode3.movementMode=3;mode3.route=2;
                need(!originalFigureEmptyGoodsRoute(mode3,empty)&&mode3.route==2,
                    "strict mode-3 empty route keeps its refusal without mutation");
                empty.stationPartialReturnHypothesis=true;
                need(originalFigureEmptyGoodsRoute(mode3,empty)&&mode3.route==0,
                    "opted-in empty mode-3 route resets the route through the shared allocator");}
            {auto retry=partialTrade;retry.stationPartialReturnHypothesis=true;
                retry.goods->industrySearch->fill(1);retry.goods->storageSearch->fill(1);
                auto partial=traded;partial.resource=18;retry.figures[partial.slot]=partial;
                const auto continued=originalFigureFirstUpdate(partial,refs,&retry,0xc0);
                need(continued.state&&continued.state->alive==1&&continued.state->action==6&&continued.state->amount==3&&
                    continued.state->counter==0&&continued.state->watchCoverage==1&&continued.state->delivery==0&&
                    continued.buildings->at(9).storage->back().amount==400&&continued.goods->trade7[18]==400&&
                    retry.buildings->at(9).storage->back().amount==399,
                    "type21 station exhaustion writes a prefix but reports zero to the returning cart");}
            {auto routed=context;routed.stationPartialReturnHypothesis=true;auto figure=traded;figure.movementMode=3;
                auto& destination=routed.buildings->at(9);destination.roadAccess=1;destination.roadX=figure.x;destination.roadY=figure.y;
                const auto chosen=originalFigureGoodsRoute(figure,routed,{9});
                need(chosen&&*chosen==9,"opted-in mode-3 first road search can choose a reachable alternate destination");
                auto alternate=traded;alternate.action=7;alternate.destinationX=alternate.x;alternate.destinationY=alternate.y;
                routed.figures[alternate.slot]=alternate;const auto arrived=originalFigureFirstUpdate(alternate,refs,&routed,0xc0);
                need(arrived.state&&arrived.state->action==8,"type21 alternate route arrival waits for its delivery action");}
            {auto alternate=context;alternate.stationPartialReturnHypothesis=true;
                auto delivery=traded;delivery.action=8;delivery.counter=4;delivery.delivery=8;
                alternate.figures[delivery.slot]=delivery;auto& warehouse=alternate.buildings->at(8);
                warehouse.type=0x36;warehouse.alive=1;warehouse.workers=1;warehouse.suppress=0;warehouse.storagePolicy=0;
                warehouse.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
                alternate.goods->policies[0].accept[18]=0;alternate.goods->policies[0].limit[18]=3200;
                const auto complete=originalFigureFirstUpdate(delivery,refs,&alternate,0xc0);
                need(complete.state&&complete.state->action==9&&complete.state->counter==0&&complete.state->amount==0&&
                    complete.buildings->at(8).storage->front().amount==3,
                    "type21 alternate warehouse delivery waits five calls and starts home after full acceptance");
                auto home=*complete.state;home.destinationX=home.x;home.destinationY=home.y;alternate.figures[home.slot]=home;
                const auto removed=originalFigureFirstUpdate(home,refs,&alternate,0xc0);
                need(removed.state&&removed.state->alive==2,"type21 alternate-delivery return removes on home arrival");
                auto rice=delivery;rice.resource=0;rice.subtype=6;rice.amount=300;
                auto food=alternate;food.figures[rice.slot]=rice;
                food.buildings->at(8).type=53;
                food.goods->policies[0].accept[6]=2;food.goods->policies[0].limit[6]=800;
                const auto unloaded=originalFigureFirstUpdate(rice,refs,&food,0xc0);
                need(unloaded.state&&unloaded.state->action==9&&!unloaded.state->amount&&unloaded.buildings&&
                    unloaded.buildings->at(8).storage->front().resource==6&&
                    unloaded.buildings->at(8).storage->front().amount==300&&unloaded.goods&&
                    unloaded.goods->warehouse[6]==food.goods->warehouse[6]+300,
                    "a station cart delivers three rice loads into a mill on the fifth call");
                auto emptyRice=*unloaded.state;emptyRice.alive=2;food.figures[rice.slot]=emptyRice;
                food.cellHeads[emptyRice.cell]=uint16_t(emptyRice.slot);
                need(originalFigureRemoveArrivedWorker(emptyRice,food)&&!food.buildings->at(9).cargoFigures[0]&&
                    !food.buildings->at(9).cargoFigures[2],"station releases the returned mill cart");
                auto invalid=alternate;invalid.buildings->at(8).type=53;invalid.figures[delivery.slot]=delivery;
                need(!originalFigureFirstUpdate(delivery,refs,&invalid,0xc0).state,"a mill cannot receive clay from a station");
                warehouse.type=58;warehouse.storage=std::vector<OriginalStorageCompartment>(15,{0,0,400});
                alternate.goods->policies[0].trade[18]=7;
                alternate.figures[delivery.slot]=delivery;
                const auto depot=originalFigureFirstUpdate(delivery,refs,&alternate,0xc0);
                need(depot.state&&depot.state->action==9&&!depot.state->amount&&depot.buildings&&depot.goods&&
                    depot.buildings->at(8).storage->front().amount==3&&
                    depot.goods->trade7[18]==alternate.goods->trade7[18]+3&&
                    depot.goods->warehouse[18]==alternate.goods->warehouse[18],
                    "type21 alternate depot delivery credits export storage and sends the empty cart home");}
            for(const unsigned resource:{14u,17u,20u}){
                auto outbound=context;
                outbound.stationPartialReturnHypothesis=true;
                outbound.roadNetworks.assign(51984,1);
                auto cart=traded;
                cart.resource=0;cart.subtype=resource;cart.amount=100;cart.action=resource==20?15:14;cart.counter=0;
                cart.next=0;outbound.figures[cart.slot]=cart;
                outbound.services->allocationSerial=101;outbound.freeSlots={1500,1501};
                outbound.cellHeads[cart.cell]=uint16_t(cart.slot);
                const auto team=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                need(team.state&&team.state->action==6&&team.state->counter==30&&team.state->amount==100&&
                    team.linkedWrites.at(1500).action==(resource==20?6:7)&&team.linkedWrites.at(1500).leaderLink==int(cart.slot)&&
                    team.linkedWrites.at(1501).action==(resource==20?8:9)&&team.linkedWrites.at(1501).leaderLink==1500,
                    "stone, jade and lacquer carts create the matching pair of followers before searching");
                cart=*team.state;outbound.figures[cart.slot]=cart;
                for(const auto& [slot,figure]:team.linkedWrites)outbound.figures[slot]=figure;
                const auto loaded=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                need(loaded.state&&loaded.state->action==13&&loaded.state->counter==0,
                    "loaded station cart leaves its initial wait to select a recipient");
                auto& receiver=outbound.buildings->at(8);
                receiver.type=0x36;receiver.alive=1;receiver.workers=1;receiver.roadAccess=1;receiver.roadDistance=1;
                receiver.roadX=cart.x;receiver.roadY=cart.y;receiver.category=outbound.roadNetworks.at(cart.cell);
                receiver.suppress=0;receiver.storagePolicy=0;receiver.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});
                outbound.buildingEmployment[54]=8;outbound.goods->industrySearch->at(resource)=1;
                outbound.goods->storageSearch->at(resource)=0;
                outbound.goods->policies[0].accept[resource]=2;outbound.goods->policies[0].limit[resource]=400;
                cart=*loaded.state;outbound.figures[cart.slot]=cart;
                outbound.buildings->at(size_t(cart.owner)).category=receiver.category;
                const auto selected=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                need(selected.state&&selected.state->action==7&&selected.state->delivery==8&&selected.state->amount==100,
                    "loaded station cart selects a warehouse that accepts its cargo");
                if(resource==17){
                    cart=*selected.state;cart.action=8;cart.counter=4;cart.amount=400;
                    outbound.figures[cart.slot]=cart;
                    const auto delivered=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                    need(delivered.state&&delivered.state->action==9&&!delivered.state->amount&&
                        delivered.buildings->at(8).storage->front().amount==400&&
                        delivered.goods->warehouse[17]==outbound.goods->warehouse[17]+400,
                        "jade cart transfers one load to its receiving warehouse");
                    receiver.storage=std::vector<OriginalStorageCompartment>(8,{18,400,400});
                    receiver.storage->back()={17,200,400};
                    outbound.goods->policies[0].limit[17]=3200;
                    const auto blocked=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                    need(blocked.state&&blocked.state->action==6&&blocked.state->amount==400&&
                        blocked.buildings->at(8).storage->back().amount==200&&
                        blocked.goods->warehouse[17]==outbound.goods->warehouse[17],
                        "insufficient room after departure never credits a partial load twice");
                }
                if(resource==14){
                    receiver.type=44;receiver.industryInput=300;receiver.incomingFigures=1;
                    cart.action=8;cart.counter=4;cart.delivery=8;outbound.figures[cart.slot]=cart;
                    const auto delivered=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                    need(delivered.state&&delivered.state->action==9&&!delivered.state->amount&&
                        delivered.buildings->at(8).industryInput==400&&!delivered.buildings->at(8).incomingFigures,
                        "station load completes the lacquer workshop reservation and returns empty");
                    cart.amount=400;outbound.figures[cart.slot]=cart;
                    const auto partial=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                    need(partial.state&&partial.state->action==6&&partial.state->amount==300&&
                        partial.state->watchCoverage==1&&partial.state->counter==0&&
                        partial.buildings->at(8).industryInput==400&&!partial.buildings->at(8).incomingFigures,
                        "a partially unloaded lacquer cart keeps its balance while waiting for a recipient");
                    receiver.type=54;
                    receiver.storage=std::vector<OriginalStorageCompartment>(8,{18,400,400});
                    receiver.storage->back()={14,200,400};
                    outbound.goods->policies[0].limit[resource]=3200;
                    const auto exhausted=originalFigureFirstUpdate(cart,refs,&outbound,0xc0);
                    need(exhausted.state&&exhausted.state->action==6&&exhausted.state->amount==400&&
                        exhausted.buildings->at(8).storage->back().amount==400&&
                        exhausted.goods->warehouse[resource]==outbound.goods->warehouse[resource]+200,
                        "an exhausted warehouse credits its last space and returns zero to the station cart");


                }
            }
            const auto tradeReturn=originalFigureFirstUpdate(traded,refs,&context,0xc0);
            need(tradeReturn.state&&tradeReturn.state->alive==2&&tradeReturn.state->amount==3&&tradeReturn.state->counter==0&&
                tradeReturn.buildings->at(9).storage->front().amount==3&&tradeReturn.goods->trade7[18]==53,
                "type21 full station return credits mode7 stock and marks removal while retaining cargo until cleanup");
            for(const unsigned resource:{19u,25u}){auto warehouseGet=context;auto& home=warehouseGet.buildings->at(9);home.type=54;home.primaryFigure=int16_t(traded.slot);
                home.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});warehouseGet.goods->policies[0].accept[resource]=2;
                warehouseGet.goods->policies[0].limit[resource]=400;warehouseGet.goods->warehouse[resource]=50;
                auto getter=traded;getter.resource=getter.subtype=uint8_t(resource);warehouseGet.figures[getter.slot]=getter;
                const auto arrived=originalFigureFirstUpdate(getter,refs,&warehouseGet,0xc0);
                need(arrived.state&&arrived.state->alive==2&&arrived.buildings->at(9).storage->front().amount==3&&arrived.goods->warehouse[resource]==53,
                    "warehouse-owned get cart credits its owner on physical return");
                auto done=*arrived.state;warehouseGet.buildings=arrived.buildings;warehouseGet.figures[done.slot]=done;
                warehouseGet.cellHeads[done.cell]=uint16_t(done.slot);
                need(originalFigureRemoveArrivedWorker(done,warehouseGet)&&warehouseGet.buildings->at(9).primaryFigure==0,
                    "warehouse-owned get cart clears its owner link on removal");}
            cleared=*tradeReturn.state;context.figures[cleared.slot]=cleared;context.cellHeads[cleared.cell]=uint16_t(cleared.slot);
            need(originalFigureRemoveArrivedWorker(cleared,context)&&!cleared.alive&&station.cargoFigures[0]==0&&station.cargoFigures[2]==0,
                "station return cleanup clears every matching cargo slot and resets the returned figure");}
        auto migrant=one;migrant.type=13;migrant.action=9;migrant.counter=30;migrant.route=3;migrant.direction=2;migrant.progress=2;
        context.modelSpeeds[13]=0;context.figures[migrant.slot]=migrant;
        {auto dead=migrant;dead.action=4;dead.counter=-2;dead.frame=11;dead.secondaryImage=37;dead.hidden=1;
            const auto dying=originalFigureFirstUpdate(dead,refs,&context,0xc0);
            need(dying.state&&dying.state->counter==1&&dying.state->frame==0&&dying.state->movementMode==3&&
                 dying.state->secondaryImage==37&&dying.state->hidden==1&&dying.state->image==(38u<<14)+1,
                 "type13 corpse advances the shared timer and preserves unrelated fields");
            dead.counter=127;const auto expired=originalFigureFirstUpdate(dead,refs,&context,0xc0);
            need(expired.state&&expired.state->alive==2&&expired.state->counter==127&&expired.state->image==(38u<<14)+11,
                 "type13 corpse expires at 128 and clamps the death image");
            dead.alive=2;dead.counter=4;const auto pending=originalFigureFirstUpdate(dead,refs,&context,0xc0);
            need(pending.state&&pending.state->counter==5&&pending.state->alive==2,
                 "type13 corpse marked for removal still runs its virtual update before pool cleanup");
            auto missing=refs;missing.clear();need(!originalFigureFirstUpdate(dead,missing,&context,0xc0).state,
                 "missing death artwork withholds the type13 update");}
        const auto noVacancy=originalFigureFirstUpdate(migrant,refs,&context,0xc0);
        need(noVacancy.state&&noVacancy.state->counter==0&&noVacancy.state->action==9,
            "type13 post-movement counter31 resets after proving no eligible house vacancy");
        OriginalFigureBuildingLink house;house.type=3;house.alive=3;house.accepting=1;house.roadDistance=1;house.freeSlots=1;
        context.buildings->emplace(11,house);
        need(!originalFigureFirstUpdate(migrant,refs,&context,0xc0).state,
            "positive house vacancy refuses nearest-house and road selection rather than taking no-target branch");
        auto hunter=one;hunter.type=40;hunter.action=8;hunter.owner=9;hunter.counter=12;hunter.route=3;
        context.figures[hunter.slot]=hunter;context.services->routeOwners[3]=int16_t(hunter.slot);
        const auto returnHome=originalFigureFirstUpdate(hunter,refs,&context,0xc0);
        need(returnHome.state&&returnHome.state->action==10&&returnHome.state->counter==13&&returnHome.state->route==0&&
            returnHome.state->destinationX==5&&returnHome.state->destinationY==6&&returnHome.services->routeOwners[3]==0,
            "Hunter action8 counter13 targets owner road and releases route before action10 image without movement");
        hunter=*returnHome.state;hunter.route=0;hunter.destinationX=hunter.x;hunter.destinationY=hunter.y;
        context.buildings->at(9).type=0x21;context.buildings->at(9).hunterReturnGoods=32760;
        context.modelSpeeds[40]=6;context.figures[hunter.slot]=hunter;
        const auto deposited=originalFigureFirstUpdate(hunter,refs,&context,0xc0);
        need(deposited.state&&deposited.state->alive==2&&deposited.buildings->at(9).hunterReturnGoods==-32726&&
            context.buildings->at(9).hunterReturnGoods==32760,
            "Hunter action10 arrival adds50 to signed common72 with x86 wrapping before marking removal");
        {
            auto blocked=context;
            auto loaded=hunter;loaded.route=3;loaded.direction=9;loaded.routePhase=0;
            blocked.modelSpeeds[40]=1;blocked.figures.at(loaded.slot)=loaded;
            blocked.services->routeOwners[3]=int16_t(loaded.slot);
            const auto retry=originalFigureFirstUpdate(loaded,refs,&blocked,0xc0);
            need(retry.state&&retry.state->alive==1&&retry.state->action==10&&retry.state->route==0&&
                retry.services&&retry.services->routeOwners[3]==0&&retry.buildings->at(9).hunterReturnGoods==32760,
                "Hunter with meat releases a blocked homeward route without depositing early");
        }
        hunter.action=7;hunter.target=99;hunter.counter=20;context.models[40][6]=1;
        auto prey=hunter;prey.slot=99;prey.type=76;prey.alive=1;prey.action=32;prey.x=hunter.x+5;
        context.figures[prey.slot]=prey;context.figures[hunter.slot]=hunter;
        const auto retargeted=originalFigureFirstUpdate(hunter,refs,&context,0xc0);
        need(retargeted.state&&retargeted.state->action==7&&retargeted.state->route==0&&
            retargeted.state->destinationX==prey.x&&retargeted.state->destinationY==prey.y,
            "Hunter reaching a stale destination retargets still-qualified prey and releases its ended route");
        context.figures[prey.slot].alive=0;const auto lostPrey=originalFigureFirstUpdate(hunter,refs,&context,0xc0);
        need(lostPrey.state&&lostPrey.state->action==6&&lostPrey.state->counter==0,
            "Hunter whose target is no longer alive resets to the prey search state");
        hunter.action=11;hunter.frame=1;hunter.route=0;hunter.destinationX=hunter.x;hunter.destinationY=hunter.y;
        context.figures[hunter.slot]=hunter;const auto emptyReturn=originalFigureFirstUpdate(hunter,refs,&context,0xc0);
        need(emptyReturn.state&&emptyReturn.state->alive==2&&emptyReturn.state->counter==0,
            "Hunter returning without prey marks removal when the home route ends");
    }
    {
        // Literal Goods1/Population7 inputs, independent of runtime offsets.
        std::vector<uint8_t> data(20000);const size_t population=100,anchor=12387,figuresEnd=10;
        const auto put16=[&](size_t at,uint16_t n){data[at]=uint8_t(n);data[at+1]=uint8_t(n>>8);};
        const auto put32=[&](size_t at,uint32_t n){for(unsigned k=0;k<4;++k)data[at+k]=uint8_t(n>>(8*k));};
        put16(population,7);put16(anchor-28,6);put32(anchor-28+704,0x12345678);
        put16(anchor+1433,1);put32(anchor+1452,4);
        need(originalFigureSavedDifficulty(data,anchor)==4,"difficulty literal follows Scenario6 body1459 and intervening byte");
        put32(anchor+1452,5);need(!originalFigureSavedDifficulty(data,anchor),"difficulty outside five model modifier rows refuses");
        put16(figuresEnd,1);put32(figuresEnd+2,1);put16(figuresEnd+6,1);
        data[figuresEnd+6+12+25]=2;put16(figuresEnd+6+54+2*25,0xfffe);data[figuresEnd+6+198+25]=7;
        data[figuresEnd+6+48]=7;data[figuresEnd+6+49]=11;data[figuresEnd+6+50]=23;
        put32(population+10034+4*25,11);put32(population+10578+4*25,22);put32(population+10722+4*25,33);
        put32(population+10866+4*25,44);data.resize(1400000);put32(1299328,2);
        const auto parsed=originalFigureSavedGoodsServices(data,figuresEnd,anchor,0);
        need(parsed&&parsed->policies.size()==1&&parsed->policies[0].accept[25]==2&&parsed->policies[0].limit[25]==-2&&
            parsed->policies[0].trade[25]==7&&parsed->policies[0].tradeCursor==std::array<uint8_t,3>{7,11,23}&&
            parsed->unavailable[25]==11&&parsed->trade7[25]==22&&parsed->trade5[25]==33&&
            parsed->warehouse[25]==44&&parsed->savedPhase==2&&!parsed->storageSearch&&!parsed->industrySearch&&parsed->godGate==0x12345678,
            "Goods1 policy and all four Population7 arrays read independent literal wire offsets without process defaults");
        put32(anchor-28+704,0);need(originalFigureSavedGoodsServices(data,figuresEnd,anchor,0)->godGate==0,
            "Scenario6 gate preserves an explicitly serialized zero separately from unavailable state");
        put16(figuresEnd+6,2);need(!originalFigureSavedGoodsServices(data,figuresEnd,anchor,0),"uncited Goods1 record version refuses all policies");
        put16(figuresEnd+6,1);put16(population,6);need(!originalFigureSavedGoodsServices(data,figuresEnd,anchor,0),"goods accounting requires Population7 framing");
    }
    {
        // Literal SAV19 terrain-relative addresses, distinct decoys either side.
        std::vector<uint8_t> services(17+1299348,0x5a);const size_t t=17;
        for(size_t n=0;n<100;++n){services[t+1281760+175*n]=6;services[t+1281761+175*n]=0;}
        services[t+779760+6]=0x34;services[t+779760+7]=0x12;
        services[t+781760+1507]=6;
        services[t+1281760+175*36+96]=0x34;services[t+1281760+175*36+97]=0x12;
        services[t+1281760+175*36+98]=0xfe;services[t+1281760+175*36+99]=0xff;
        const auto put=[&](size_t at,uint32_t value){for(unsigned n=0;n<4;++n)services[t+at+n]=uint8_t(value>>(8*n));};
        put(1299340,1);put(1299344,16);
        auto saved=originalFigureSavedServices(services,t);
        need(saved&&saved->routeOwners[3]==0x1234&&saved->directions.size()==500000&&saved->directions[1507]==6&&
            saved->randomFirst==1&&saved->randomSecond==16,"SAV19 route rows500 and two RNG registers use literal independent offsets");
        need(saved->formationImpacts[36].alert==0x1234&&saved->formationImpacts[36].source==-2,
            "formation6 alert and source use literal175-byte record wire96/98 with signed word preservation");
        //31 shifts:single bit0 returns bit0+27;single bit4 adds bit4.
        need(originalFigureRandomNext(*saved)==1&&saved->randomFirst==0x08000001&&saved->randomSecond==0x08000011,
            "RNG performs31 bit4-xor-bit0 shifts on both saved registers");
        need(!originalFigureSavedServices(services,t+1),"truncated second RNG register withholds all saved services");
        saved->randomFirst=saved->randomSecond=0;need(originalFigureRandomNext(*saved)==0&&saved->randomFirst==0&&saved->randomSecond==0,"zero saved RNG is retained rather than reseeded");
        auto walker=one;walker.route=3;walker.routeCursor=7;walker.routeLength=8;
        auto direction=originalFigureSavedRouteDirection(walker,*saved);
        need(direction&&direction->state.direction==6&&direction->state.routeCursor==7,"saved route direction uses row500 plus cursor without advancing cursor");
        walker.routeCursor=8;saved->routeOwners[3]=int16_t(one.slot);
        const auto ended=originalFigureSavedRouteDirection(walker,*saved);
        need(ended&&ended->state.direction==8&&ended->state.route==0&&ended->services.routeOwners[3]==0&&saved->routeOwners[3]==int(one.slot),
            "route exhaustion releases only reciprocal owner and publishes atomic service copy");
        saved->routeOwners[3]=99;need(originalFigureSavedRouteDirection(walker,*saved)->services.routeOwners[3]==99,"route release retains another figure's owner");
        services[t+1281760+175*99]=5;need(!originalFigureSavedServices(services,t),"unknown intervening record version refuses RNG framing");
        services[t+1281760+175*99]=6;
        need(!originalFigureSavedServices(services,t)->fireCount,"absent later fire extent remains unknown rather than defaulting to zero");
        services.resize(t+1363854,0xa5);put(1363846,0x12345678);put(1363850,0xfffffffe);
        need(original_save19::fireCount==1363850&&original_save19::fireBlocks80==1363690&&
            originalFigureSavedServices(services,t)->fireCount==-2,
            "SAV19 read order after shared terrain scalars reaches signed fire count at literal1363850 after two80-byte blocks");
        services.pop_back();need(!originalFigureSavedServices(services,t)->fireCount,"partial saved fire dword cannot publish zero or a truncated count");
        services.resize(t+1391646,0);put(1391638,123);put(1391642,0xfffffffd);
        put(1372830+88*3,17);services[t+1372830+88*3+8+25]=9;put(1372830+88*3+84,41);put(1372830+8800,73);
        const auto ledger=originalFigureSavedServices(services,t);
        need(ledger&&ledger->traderLedgers&&ledger->traderLedgerCursor==73&&ledger->traderLedgers->at(3).sold==17&&
             ledger->traderLedgers->at(3).soldGoods[25]==9&&ledger->traderLedgers->at(3).expense==41,
             "SAV19 restores the 88-byte trader ledger including counts, commodity and value");
        need(original_save19::criminalCount==1391642&&originalFigureSavedServices(services,t)->criminalCount==-3,
            "Watchtower criminal count follows independent SAV19 request cursor to literal1391642");
        services.pop_back();need(!originalFigureSavedServices(services,t)->criminalCount,
            "truncated criminal count remains unknown rather than enabling Watchtower search early return");
        services.resize(t+1770973,0);put(1563037,0x12345678);put(1770969,0x87654321);
        const auto grid=originalFigureSavedServices(services,t);
        need(grid&&grid->serviceGrid.size()==51984&&grid->serviceGrid.front()==0x12345678&&grid->serviceGrid.back()==0x87654321,
            "service grid reads literal T+1563037 through1770973 with unaligned u32 endpoints");
        services.pop_back();need(originalFigureSavedServices(services,t)->serviceGrid.empty(),"truncated service grid publishes no partial cells");
    }
    {
        std::vector<uint8_t> data(1600);const size_t scenario=11,anchor=scenario+28;
        const auto put16=[&](size_t at,uint16_t value){data[at]=uint8_t(value);data[at+1]=uint8_t(value>>8);};
        const auto put32=[&](size_t at,uint32_t value){for(unsigned n=0;n<4;++n)data[at+n]=uint8_t(value>>(8*n));};
        put16(scenario,6);put32(anchor,20);put32(anchor+4,20);put32(anchor+8,104*229);
        for(unsigned n=0;n<4;++n){put16(scenario+853+4*n,uint16_t(2+n));put16(scenario+869+4*n,uint16_t(7+n));}
        const auto spawn=originalFigureSpawnServices(data,anchor);
        need(spawn&&spawn->spawns[2]==std::make_pair(int16_t(4),int16_t(9))&&spawn->cropBase==104*229,
            "scenario6 four dword-spaced signed spawn coordinates use individual wire offsets");
        put16(scenario,5);need(!originalFigureSpawnServices(data,anchor),"uncited scenario version cannot supply spawn defaults");put16(scenario,6);
        OriginalMapTerrain terrain;terrain.activeSide=20;terrain.flags.resize(51984);
        OriginalBuildingProfile buildings;buildings.status=OriginalBuildingStatus::Complete;buildings.parsedRecords=4000;
        std::vector<uint8_t> roads(51984,255);const auto base=spawn->cropBase;
        terrain.flags[base]=0x40;terrain.flags[base+1]=0x100;terrain.flags[base+2]=0x800200;terrain.flags[base+3]=0x400200;
        terrain.flags[base+4]=0x440;terrain.flags[base+5]=0x20000;roads[base+5]=0;
        const auto grid=originalFigurePheasantPassability(terrain,roads,buildings,*spawn);
        need(grid&&grid->cells[base]==4&&grid->cells[base+1]==0&&grid->cells[base+2]==0x400&&grid->cells[base+3]==0&&
            grid->cells[base+4]==0x100&&grid->cells[base+5]==0,"passability respects terrain branch precedence before mask51C");
        terrain.flags[base]=0x10000;need(!originalFigurePheasantPassability(terrain,roads,buildings,*spawn),"river object rebuild cannot be replaced with terrain-only passability");
        terrain.flags[base]=0;buildings.slotTypes[1]=0x21;need(!originalFigurePheasantPassability(terrain,roads,buildings,*spawn),"building virtual passability is withheld for any occupied pool");
        OriginalFigurePassability map;map.spawn=*spawn;map.cells.resize(51984);map.cells[base+1]=0x10;map.cells[base+229]=0x10;map.cells[base+230]=1;
        const auto seen=originalFigureReachableCells(map,0,0);
        need(seen&&(*seen)[base]&&(*seen)[base+1]&&(*seen)[base+229]&&!(*seen)[base+230],"cardinal flood seeds blocked start, reaches via east then south, rejects mask1");
        map.cells[base+1]=0;need(!originalFigureReachableCells(map,0,0)->at(base+229),"cardinal flood cannot cross a diagonal-only connection");
        OriginalTerrainState rebuilt;rebuilt.terrain=terrain.flags;rebuilt.image.resize(51984);rebuilt.draw.resize(51984);rebuilt.subTile.resize(51984);
        rebuilt.randomByte.resize(51984);rebuilt.feature.resize(51984);rebuilt.fertility.resize(51984);rebuilt.roadDistance=roads;
        rebuilt.gF05160.resize(51984);rebuilt.gEAC3F0.resize(51984);rebuilt.gBEBF3A.resize(51984);rebuilt.gBF8A4A.resize(51984);
        std::vector<uint16_t> owners(51984);buildings.slotTypes[1]=0xc1;owners[base+6]=1;rebuilt.terrain[base+6]=8;
        const auto full=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn);
        need(full&&full->fullMovementMasks&&full->cells[base]==0x10&&full->cells[base+1]==2&&full->cells[base+2]==0x400&&
            full->cells[base+3]==2&&full->cells[base+4]==0x100&&full->cells[base+5]==0x80&&full->cells[base+6]==2,
            "full movement words preserve blocked, elevation, transport and forest bits from rebuilt public layers");
        buildings.slotTypes[1]=65;rebuilt.terrain[base+6]=0x88;
        const auto stallMask=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn);
        need(stallMask&&stallMask->cells[base+6]==2&&stallMask->cells[base+2]==0x400,
            "saved pottery stall occupies a solid pad without changing transport masks");
        buildings.slotTypes[1]=0xc1;rebuilt.terrain[base+6]=8;
        // 0x5AD7F8: the 41F400 rebuild stores +0x18=1 objects for own river
        // cells, so 5AD440 never reaches its image arm and exactly 0x10080
        // selects A00 bit 0x10. The grid has no other writer, so a saved MAP
        // object record over the same cell cannot change that word.
        rebuilt.terrain[base]=0x10080;
        need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn),
            "saved-city playback keeps the river refusal until a saved trace exists");
        auto river=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true);
        need(river&&river->fullMovementMasks&&river->cells[base]==0x10&&river->cells[base+1]==2&&river->cells[base+5]==0x80,
            "fresh MAP 0x10080 inside the crop selects the 0x10000 arm without changing neighbour words");
        OriginalBuildingObjectSource record;record.type=0x61b;record.size=1;record.slot=3000;
        buildings.objectBuildings.push_back(record);
        river=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true);
        need(river&&river->cells[base]==0x10,"saved MAP object records never write the 0x890210 grid");
        buildings.objectBuildings.clear();
        rebuilt.terrain[base+10]=0x10080;
        river=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true);
        need(river&&river->cells[base]==0x10&&river->cells[base+10]==0x10,"every fresh 0x10080 cell in the crop shares the 0x10 arm");
        rebuilt.terrain[base+10]=0;
        rebuilt.terrain[228*5+5]=0x10080;need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true),
            "a river cell outside the active rectangle keeps the prior refusal");rebuilt.terrain[228*5+5]=0;
        owners[base]=2;need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true),
            "a river cell carrying a building owner keeps the prior refusal");owners[base]=0;
        rebuilt.terrain[base]=0x10004;need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true),
            "mixed river bits stay refused rather than widening past the traced 0x10080 word");
        rebuilt.terrain[base]=0x10080|0x400;need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,nullptr,true),
            "a stacked 0x10080 word keeps the prior refusal");
        rebuilt.terrain[base]=0;
        buildings.slotTypes[1]=83;buildings.monuments={{1,83,3,0,1,0,0}};
        const OriginalMonumentPartDefinitions canal{{83,{9}}},other{{83,{14}}};
        need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn)&&
             !originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,&other),
             "canal movement requires its installed part kind");
        auto canalMask=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,&canal);
        need(canalMask&&canalMask->cells[base+6]==0x20,"phase-zero canal uses 570DD0 movement mask");
        buildings.monuments.front().phase=1;
        canalMask=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn,&canal);
        need(canalMask&&canalMask->cells[base+6]==2,"later canal phase blocks the cell");
        buildings.slotTypes[1]=235;
        const auto guildMask=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn);
        need(guildMask&&guildMask->cells[base+6]==2,"rebuild the complete movement grid with an occupied masons guild");
        buildings.slotTypes[1]=94;
        const auto markerMask=originalFigureMovementPassability(rebuilt,buildings,owners,*spawn);
        need(markerMask&&markerMask->cells[base+6]==2,"marker bypasses the monument part predicate");
        buildings.slotTypes[1]=0x3b;need(!originalFigureMovementPassability(rebuilt,buildings,owners,*spawn),
            "uncited market pass-through virtual cannot become generic building passability");
        map.fullMovementMasks=true;map.cells.assign(51984,0);for(unsigned y=0;y<5;++y)for(unsigned x=0;x<5;++x)map.cells[base+y*228+x]=0x10;
        const auto route=originalFigureEngineRoute(map,0,0,2,2);
        need(route&&*route==std::vector<uint8_t>({3,3}),"engine backtrack compresses cardinal distances to original eight-direction route");
        map.cells[base+229]=0;const auto detour=originalFigureEngineRoute(map,0,0,2,2);
        need(detour&&*detour==std::vector<uint8_t>({2,3,4}),"engine route follows distance tie ordering around blocked diagonal");
        auto tied=map;tied.cells.assign(51984,0);
        const char* openRows[]={"11101111","11111011","00001111","01111111","11110101","01111010","11111111","11101111"};
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)if(openRows[y][x]=='1')tied.cells[base+y*228+x]=0x10;
        const auto tiedRoute=originalFigureEngineRoute(tied,0,0,7,7);
        need(tiedRoute&&*tiedRoute==std::vector<uint8_t>({2,2,3,3,4,5,3,3,2,3}),
            "engine equal-distance backtrack prefers direction toward source before reversing route bytes");
        map.fullMovementMasks=false;need(!originalFigureEngineRoute(map,0,0,2,2),"reduced51C projection cannot authorize route generation");
        OriginalFigureUpdateContext routeContext;routeContext.passability=map;routeContext.passability->fullMovementMasks=true;
        routeContext.services.emplace();routeContext.services->directions.assign(500000,255);routeContext.terrain.assign(51984,0);
        routeContext.movementMasks=routeContext.passability->cells;
        auto routed=one;routed.type=76;routed.owner=0;routed.movementMode=5;routed.effectDraw=0;routed.x=routed.y=0;
        routed.destinationX=routed.destinationY=2;routed.cell=base;routed.route=0;routeContext.figures.emplace(routed.slot,routed);
        need(originalFigureGenerateRoute(routed,routeContext)&&routed.route==1&&routed.routeLength==3&&routed.routeCursor==0&&routed.progress==20&&
            routed.direction==2&&routeContext.services->routeOwners[1]==int(routed.slot)&&routeContext.services->directions[500]==2,
            "route allocation owns first free buffer and writes exact path without saved route fitting");
        {auto fireRoute=routeContext;fireRoute.services->routeOwners.fill(0);
            auto patrol=routed;patrol.type=39;patrol.movementMode=0;patrol.route=0;patrol.x=patrol.y=0;patrol.cell=base;
            need(originalFigureGenerateRoute(patrol,fireRoute)&&patrol.routeLength==3&&
                 fireRoute.services->directions[500]==2&&fireRoute.services->directions[501]==3&&fireRoute.services->directions[502]==4,
                 "fire response mode zero floods B1D and backtracks around an obstacle");
            patrol.direction=2;need(originalFigureValidateNextDirection(patrol,fireRoute),
                 "fire response mode zero uses ordinary next-cell validation");}
        { // DATA1024 520DE0 followed by 5B18B0(8), isolated authored maps.
            auto mode19=routeContext;mode19.terrain.assign(51984,0);
            mode19.routeTerrainClasses.emplace(51984,0x80000001U);
            for(unsigned y=0;y<5;++y)for(unsigned x=0;x<5;++x)mode19.routeTerrainClasses->at(base+y*228+x)=2;
            auto worker=routed;worker.movementMode=19;worker.route=worker.routeLength=worker.routeCursor=0;
            mode19.services->routeOwners.fill(0);
            need(originalFigureGenerateRoute(worker,mode19)&&worker.routeLength==2&&
                 mode19.services->directions[500]==3&&mode19.services->directions[501]==3,
                 "mode19 uses raw terrain and returns the original diagonal route");
            mode19.services->routeOwners.fill(0);mode19.routeTerrainClasses->at(base+229)=0x80000001U;
            need(originalFigureGenerateRoute(worker,mode19)&&worker.routeLength==3&&
                 mode19.services->directions[500]==2&&mode19.services->directions[501]==3&&mode19.services->directions[502]==4,
                 "mode19 follows the original detour around blocked terrain");
            mode19.services->routeOwners.fill(0);mode19.routeTerrainClasses->at(base+2+2*228)=0x80000001U;
            need(originalFigureGenerateRoute(worker,mode19)&&worker.route==0&&worker.direction==10,
                 "mode19 leaves the route empty when its target is unreachable");
            worker.direction=2;mode19.routeTerrainClasses->at(base+1)=0x2000;
            need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==9,
                 "mode19 blocks category 2000 even when its route flood admits it");
            worker.direction=2;mode19.routeTerrainClasses->at(base+1)=2;
            need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==2,
                 "mode19 permits ordinary category 2 at the next cell");
            for(uint32_t category:{0x80000001U,0x40000010U,0x20000100U,0x40000020U}){
                worker.direction=2;mode19.routeTerrainClasses->at(base+1)=category;
                need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==9,
                     "mode19 applies 5221C0 category blocks");
            }
            worker.direction=2;mode19.routeTerrainClasses->at(base+1)=0x40000020U;mode19.terrain[base+1]=0x40;
            need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==2,
                 "mode19 permits the road form of category 40000020");
            mode19.routeTerrainClasses.reset();
            need(!originalFigureGenerateRoute(worker,mode19)&&!originalFigureValidateNextDirection(worker,mode19),
                 "mode19 refuses without the derived classification grid");
            mode19.activeSide=20;mode19.cropBase=uint32_t(base);mode19.buildingOwners.assign(51984,0);
            mode19.buildings.emplace();mode19.terrain.assign(51984,0);
            const std::array<uint32_t,8> raw{{0,0x80,0x4,0x200,0x4000,0x8000,0x10004,0x400}};
            const std::array<uint32_t,8> expected{{2,2,0x10000200,0x80000001U,0x40000010,0x40000020,0x80000001U,8}};
            for(size_t i=0;i<raw.size();++i)mode19.terrain[base+i]=raw[i];
            const auto classes=originalCanalMode19Classes(mode19);
            need(classes&&std::equal(expected.begin(),expected.end(),classes->begin()+base),
                 "Qin mode19 classifications match isolated 5223B0 terrain cases");
            mode19.terrain[base]=0x1008;mode19.buildingOwners[base]=7;mode19.buildings->emplace(7,OriginalFigureBuildingLink{});
            mode19.buildings->at(7).type=161;
            const auto ruins=originalCanalMode19Classes(mode19);
            need(ruins && ruins->at(base)==2,"type161 ruins take the original mode19 class2 owner branch");
            mode19.buildings->at(7).type=126;
            const auto roadblock=originalCanalMode19Classes(mode19);
            need(roadblock&&roadblock->at(base)==2,"roadblock uses 52272C class2 for mode19");
            mode19.buildings->at(7).type=124;
            const auto tower=originalCanalMode19Classes(mode19);
            need(tower && tower->at(base)==4,"inspector towers take the original blocked mode19 owner branch");
            mode19.buildings->at(7).type=127;
            const auto watchtower=originalCanalMode19Classes(mode19);
            need(watchtower&&watchtower->at(base)==4,"watchtower takes the default false-virtual mode19 branch");
            mode19.buildings->at(7).type=72;
            const auto well=originalCanalMode19Classes(mode19);
            need(well&&well->at(base)==4,"Well72 takes the generic false-virtual mode19 branch");
            mode19.buildings->at(7).type=40;
            const auto ironworks=originalCanalMode19Classes(mode19);
            need(ironworks && ironworks->at(base)==4,"ironworks take the original blocked mode19 owner branch");
            mode19.buildings->at(7).type=235;
            const auto guild=originalCanalMode19Classes(mode19);
            need(guild&&guild->at(base)==4,"the installed masons' guild takes the generic false-virtual mode19 branch");
            mode19.terrain[base]=0;mode19.buildingOwners[base]=0;
            const size_t guildCell=base+4+4*228;mode19.terrain[guildCell]=0x1008;mode19.buildingOwners[guildCell]=7;
            worker.type=10;worker.action=13;worker.cell=uint32_t(base);worker.direction=2;
            need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==2,
                 "an en-route canal worker validates its next cell when a guild exists elsewhere in the city");
            mode19.terrain[guildCell]=0;mode19.buildingOwners[guildCell]=0;
            mode19.terrain[base]=0x1008;mode19.buildingOwners[base]=7;
            for(auto type:{31,36,54,58}){
                mode19.buildings->at(7).type=type;
                auto occupied=originalCanalMode19Classes(mode19);
                need(occupied&&occupied->at(base)==4,"fishing quay, stoneworks, warehouse and station take the class 4 branch");
            }
            mode19.terrain[base]=0;mode19.buildingOwners[base]=0;
            mode19.terrain[guildCell]=0x1008;mode19.buildingOwners[guildCell]=7;mode19.buildings->at(7).type=31;
            worker.type=80;worker.action=12;worker.cell=uint32_t(base);worker.direction=2;worker.movementMode=19;
            need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==2,
                 "a returning palace carpenter validates its route with a fishing quay elsewhere");
            mode19.terrain[guildCell]=0;mode19.buildingOwners[guildCell]=0;
            mode19.terrain[base]=0x1008;mode19.buildingOwners[base]=7;
            for(auto type:{2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,35,38,43,44,47,52,53,59,60,62,65,66,67,68,69,71,82,122,192,193,194,196,207,208,211,212,214,215,219,239}){
                mode19.buildings->at(7).type=uint16_t(type);
                const auto playerCity=originalCanalMode19Classes(mode19);
                need(playerCity&&(playerCity->at(base)&0x4c001cceU)!=0,
                     "player-city owner permits mode19 flood");
                worker.x=0;worker.y=0;worker.cell=uint32_t(base-1);worker.direction=2;worker.movementMode=19;
                need(originalFigureValidateNextDirection(worker,mode19)&&worker.direction==2,
                     "player-city owner permits mode19 next step");
            }
            mode19.buildings->at(7).type=61;
            need(!originalCanalMode19Classes(mode19),"uncited building types withhold the mode19 grid");
        }
        need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==2,"mode5 accepts flat land through full movement validation");
        routeContext.movementMasks[base+1]=0x800;need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==2,
            "transport mask800 reaches original final terrain100 gate without changing direction");
        routeContext.terrain[base+1]=0x100;need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==9,
            "final terrain100 rejection survives the transport800 early branch");
        routeContext.terrain[base+1]=8;routeContext.movementMasks[base+1]=0x10;routeContext.buildingOwners=owners;
        routeContext.buildingOwners[base+1]=7;routeContext.buildings.emplace();routeContext.buildings->emplace(7,OriginalFigureBuildingLink{});
        routeContext.buildings->at(7).type=0xc4;routed.direction=2;
        need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==2,
            "mode3 hunter can follow engine route into a crop field through4C11B0");
        {
            auto stoneCart=routed;stoneCart.type=19;stoneCart.action=19;stoneCart.movementMode=7;
            routeContext.buildings->at(7).type=83;routeContext.movementMasks[base+1]=0x20;
            routeContext.terrain[base+1]=0x10000088;
            need(originalFigureValidateNextDirection(stoneCart,routeContext)&&stoneCart.direction==2,
                 "a loaded stone cart crosses the non-road cell of the Qin canal on its mode-7 route");
            routeContext.terrain[base+1]|=0x100;
            need(originalFigureValidateNextDirection(stoneCart,routeContext)&&stoneCart.direction==9,
                 "the final terrain-100 gate still blocks a cart on the marked footprint");
            routeContext.terrain[base+1]=8;routeContext.movementMasks[base+1]=0x10;
        }
        routeContext.buildings->at(7).type=0x3b;
        need(!originalFigureValidateNextDirection(routed,routeContext),"market virtual pass-through needs its cited specialized predicate");
        {auto market=routeContext;market.buildings->at(7).cell=base;
            for(bool rotated:{false,true}){
                market.buildingOwners[base+2]=rotated?7:8;market.buildingOwners[base+456]=rotated?8:7;
                for(int offset:{2,3,4}){
                    const size_t next=base+(rotated?offset:offset*228)+ (rotated?228:1);
                    market.terrain[next]=0x88;market.movementMasks[next]=0x10;market.buildingOwners[next]=7;
                    auto inspector=routed;inspector.type=39;inspector.movementMode=0;inspector.direction=2;inspector.cell=uint32_t(next-1);
                    need(originalFigureValidateNextDirection(inspector,market)&&inspector.direction==(offset==3?2:9),
                         "fire response crosses only the center aisle of either common market orientation");
                }
            }}
        routeContext.buildings->at(7).type=0xc1;
        need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==9,
            "ordinary building with false pass-through rejects movement after its owner lookup");
        routed.direction=2;routeContext.terrain[base+1]=0xc8;routeContext.movementMasks[base+1]=4;
        routeContext.buildings->at(7).type=0x7e;routeContext.roadblockGate.reset();
        need(!originalFigureValidateNextDirection(routed,routeContext),"roadblock cannot infer unknown1032664 process gate");
        routeContext.roadblockGate=0;
        need(originalFigureValidateNextDirection(routed,routeContext)&&routed.direction==2,"known zero1032664 bypasses roadblock owner predicate");
        routeContext.roadblockGate=1;
        need(!originalFigureValidateNextDirection(routed,routeContext),"positive roadblock process gate needs its separate owner branch");
        auto cropRouteContext=routeContext;cropRouteContext.passability->cells.assign(51984,0);
        for(unsigned x=0;x<3;++x)cropRouteContext.passability->cells[base+x]=0x10;
        cropRouteContext.terrain.assign(51984,0);cropRouteContext.terrain[base+1]=0x10000000;
        cropRouteContext.buildingOwners[base+1]=7;cropRouteContext.services->routeOwners.fill(0);
        auto cropWalker=routed;cropWalker.type=26;cropWalker.movementMode=17;cropWalker.destinationX=2;cropWalker.destinationY=0;cropWalker.route=0;
        need(originalFigureGenerateRoute(cropWalker,cropRouteContext)&&cropWalker.route==0&&cropWalker.direction==10,
            "mode17 flood rejects a non-crop owner on terrain10000000 even when movement mask13D permits it");
        cropRouteContext.buildings->at(7).type=0xc4;
        need(originalFigureGenerateRoute(cropWalker,cropRouteContext)&&cropWalker.route==1&&cropWalker.routeLength==2&&
            cropRouteContext.services->directions[500]==2&&cropRouteContext.services->directions[501]==2,
            "mode17 flood crosses cited Millet owner and allocates the exact two east steps");
        {auto roadContext=routeContext;roadContext.passability->cells.assign(51984,0);
            for(unsigned x=0;x<3;++x)roadContext.passability->cells[base+x]=4;
            roadContext.services->routeOwners.fill(0);auto walker=routed;walker.type=19;walker.movementMode=1;
            walker.route=0;walker.destinationX=2;walker.destinationY=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.route==1&&walker.routeLength==2&&
                roadContext.services->directions[500]==2&&roadContext.services->directions[501]==2,
                "mode1 road-only flood allocates cardinal route through B0C mask4");
            roadContext.cropBase=base;roadContext.terrain.assign(51984,0x40);roadContext.movementMasks.assign(51984,4);
            walker.direction=8;walker.progress=20;walker.owner=0;walker.subX=walker.subY=0;roadContext.figures[walker.slot]=walker;
            const auto restarted=originalFigureFollowRoute(walker,6,0x40,&roadContext);
            need(restarted.state&&restarted.state->direction==2&&restarted.state->progress==0&&restarted.state->routeCursor==1&&
                restarted.state->subX==1,"query-installed route replaces prior arrival direction at progress20 before first substep");
            {auto quarryRoad=roadContext;quarryRoad.buildings.emplace();(*quarryRoad.buildings)[9].type=36;(*quarryRoad.buildings)[9].alive=1;
                auto quarryman=walker;quarryman.type=42;quarryman.owner=9;quarryman.movementMode=11;
                quarryRoad.figures[quarryman.slot]=quarryman;
                const auto moved=originalFigureFollowRoute(quarryman,6,0x40,&quarryRoad);
                need(moved.state&&moved.state->routeCursor==1&&moved.state->subX==1,
                     "stoneworks owner admits a quarryman's ordinary route segment");
                auto quarryArt=archive;quarryArt.numImages=32;quarryArt.sprites.resize(32);
                for(unsigned n=0;n<0xae;++n)quarryArt.imageIndex[n]=1;
                quarryArt.sprites[0].animationSpriteCount=2;
                const std::map<uint32_t,const SG3Archive*> quarryRefs{{0x4cac>>9,&quarryArt}};
                quarryman.action=9;quarryman.direction=2;quarryRoad.modelSpeeds[42]=6;quarryRoad.figures[quarryman.slot]=quarryman;
                const auto returning=originalIronMinerFirstUpdate(quarryman,quarryRefs,&quarryRoad,0x40);
                need(returning.state&&returning.state->action==9&&returning.state->routeCursor==1&&returning.state->subX==1,
                     "returning quarryman advances through the ordinary route updater");
                auto arrived=quarryman;arrived.destinationX=arrived.x;arrived.destinationY=arrived.y;
                arrived.route=1;arrived.routeCursor=arrived.routeLength=2;arrived.progress=20;
                quarryRoad.services->routeOwners[1]=int(arrived.slot);
                quarryRoad.figures[arrived.slot]=arrived;
                const auto atGate=originalIronMinerFirstUpdate(arrived,quarryRefs,&quarryRoad,0x40);
                need(atGate.state&&atGate.state->direction==8&&atGate.state->alive==1&&
                     (!atGate.buildings||atGate.buildings->at(9).hunterReturnGoods==0),
                     "reaching the quarry road waits until the next entry-direction check");
                arrived=*atGate.state;arrived.frame=1;
                quarryRoad.buildings->at(9).hunterReturnGoods=200;
                const auto waiting=originalIronMinerFirstUpdate(arrived,quarryRefs,&quarryRoad,0x40);
                need(waiting.state&&waiting.state->alive==1&&waiting.state->action==9&&waiting.state->direction==8&&
                     waiting.state->frame==1&&waiting.state->routeCursor==arrived.routeCursor&&
                     quarryRoad.buildings->at(9).hunterReturnGoods==200&&
                     (!waiting.buildings||waiting.buildings->at(9).hunterReturnGoods==200),
                     "a quarryman waits with the carrier while the previous load remains");
                quarryRoad.buildings->at(9).hunterReturnGoods=0;
                const auto delivered=originalIronMinerFirstUpdate(*waiting.state,quarryRefs,&quarryRoad,0x40);
                need(delivered.state&&delivered.state->alive==2&&delivered.buildings&&
                     delivered.buildings->at(9).hunterReturnGoods==800&&quarryRoad.buildings->at(9).hunterReturnGoods==0,
                     "emptying the quarry allows the waiting load and retirement in one candidate");}
            roadContext.services->routeOwners.fill(0);roadContext.passability->cells[base+1]=0x10;walker.route=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.route==0&&walker.direction==10,
                "mode1 refuses plain-land51C shortcuts excluded by its B0C road mask");
            roadContext.services->routeOwners.fill(0);walker.movementMode=11;walker.route=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.routeLength==2&&
                 roadContext.services->directions[500]==2&&roadContext.services->directions[501]==2,
                 "quarry mode11 uses its B9C fallback when the road flood fails");
            roadContext.passability->cells[base+1]=0x20;walker.movementMode=7;walker.route=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.routeLength==2,
                "mode7 delegated return flood admits forest20 through the cited12C mask");
            walker.movementMode=18;walker.route=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.route==0&&walker.direction==10,
                "mode18 road return excludes forest20 from its10C flood");
            roadContext.passability->cells[base+1]=4;walker.route=0;
            need(originalFigureGenerateRoute(walker,roadContext)&&walker.routeLength==2,
                "mode18 road return allocates cardinal path through10C road4");}
        {OriginalFigureUpdateContext networks;networks.cropBase=base;networks.activeSide=20;networks.passability.emplace();
            networks.passability->fullMovementMasks=true;networks.passability->cells.assign(51984,0);networks.terrain.assign(51984,0);
            for(unsigned x:{0u,2u,4u}){networks.terrain[base+x]=0x40;networks.passability->cells[base+x]=4;}
            networks.passability->cells[base+1]=8;networks.terrain[base+1]=0x400;
            networks.passability->cells[base+3]=8;
            const auto labels=originalFigureRoadNetworks(networks);
            need(labels&&labels->at(base)==1&&labels->at(base+1)==1&&labels->at(base+2)==1&&labels->at(base+3)==0&&labels->at(base+4)==2,
                "road components use row-major seeds and admit mask8 only on terrain400");}
        auto group=archive;group.numImages=256;group.sprites.resize(256);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> refs{{38,&group}};
        auto bird=one;bird.type=76;bird.runtimeClass=OriginalFigureClass::Pheasant;bird.action=19;bird.herdTarget=bird.slot;
        bird.route=3;bird.frame=0;bird.direction=2;bird.counter=0;
        OriginalFigureUpdateContext context;context.figures[bird.slot]=bird;context.services.emplace();context.services->randomFirst=1;
        context.services->routeOwners[3]=int16_t(bird.slot);context.passability=*grid;
        context.passability->cells.assign(51984,0);for(unsigned y=0;y<20;++y)for(unsigned x=0;x<20;++x)context.passability->cells[base+y*228+x]=0x10;
        context.passability->spawn.spawns={{{2,2},{2,0},{19,19},{-1,-1}}};
        const auto destination=originalFigureFirstUpdate(bird,refs,&context);
        need(destination.state&&destination.services&&destination.state->action==32&&destination.state->destinationX==11&&destination.state->destinationY==11&&
            destination.state->destinationCell==base+11*229&&destination.state->route==0&&destination.state->progress==bird.progress&&
            destination.state->frame==1&&destination.services->randomFirst==0x800001&&destination.services->routeOwners[3]==0&&context.services->randomFirst==1,
            "Pheasant destination uses first equidistant spawn, two RNG draws, releases route then advances frame without movement");
        {auto trapped=context;trapped.animalRegion=1;
            auto isolated=bird;isolated.action=30;isolated.x=isolated.y=4;
            trapped.figures[isolated.slot]=isolated;trapped.passability->cells.assign(51984,0);
            trapped.passability->spawn.spawns.fill({6,4});
            const auto retire=originalFigureFirstUpdate(isolated,refs,&trapped);
            need(retire.state&&retire.state->alive==2&&retire.state->action==30&&retire.state->image==0&&
                 retire.services&&retire.services->randomFirst==trapped.services->randomFirst&&
                 retire.services->routeOwners[3]==int(isolated.slot),
                 "isolated regional pheasant retires before animation, route release or random destination draws");
            trapped.animalRegion=2;
            need(!originalFigureFirstUpdate(isolated,refs,&trapped).state,
                 "isolated nonregional pheasant requires its distinct fallback");}
        auto choosing=bird;choosing.action=30;
        const auto repeatedDestination=originalFigureFirstUpdate(choosing,refs,&context);
        need(repeatedDestination.state&&repeatedDestination.state->action==32&&repeatedDestination.state->destinationX==11&&
             repeatedDestination.services->randomFirst==0x800001,"action30 runs the same ordered destination predicate as initial19");
        choosing.action=18;choosing.counter=100;choosing.idleCounter=47;
        const auto startled=originalFigureFirstUpdate(choosing,refs,&context);
        need(startled.state&&startled.services&&startled.state->action==32&&startled.state->counter==100&&startled.state->idleCounter==47&&
            startled.state->destinationX==11&&startled.state->destinationY==11&&startled.services->randomFirst==0x800001,
            "Pheasant action18 enters the default destination predicates and consumes the observed RNG draws");
        auto distant=bird;distant.slot=9;distant.action=30;distant.x=distant.y=0;distant.herdTarget=0;
        auto remote=distant;remote.slot=10;remote.x=20;remote.route=0;
        auto herdContext=context;herdContext.cropBase=base;herdContext.figures={{1,OriginalFigure{}},{9,distant},{10,remote}};
        herdContext.passability->spawn.spawns.fill({0,0});herdContext.services->routeOwners[3]=9;
        const auto herdDestination=originalFigureFirstUpdate(distant,refs,&herdContext);
        need(herdDestination.state&&herdDestination.state->herdTarget==1&&herdDestination.state->herdDistance==0&&
            herdDestination.state->destinationX==10&&herdDestination.state->destinationY==10&&herdDestination.state->action==32&&
            herdDestination.services->randomFirst==0x800001&&herdDestination.services->routeOwners[3]==0,
            "near spawn, extended herd search rereads ordinal1, retains minus1 destination origin and consumes two random draws");
        herdContext.passability->spawn.spawns.fill({19,19});
        const auto outside=originalFigureFirstUpdate(distant,refs,&herdContext);
        need(outside.state&&outside.state->herdTarget==0&&outside.state->action==32,
            "outside spawn proximity, destination selection precedes the extended herd search");
        choosing.action=32;choosing.routeCursor=choosing.routeLength=1;choosing.progress=19;choosing.route=3;
        auto arrivalContext=context;arrivalContext.services->directions.assign(500000,0);arrivalContext.modelSpeeds[76]=11;
        const auto arrival=originalFigureFirstUpdate(choosing,refs,&arrivalContext);
        need(arrival.state&&arrival.state->action==31&&arrival.state->idleCounter==0&&arrival.state->direction==8&&arrival.state->route==0,
            "Pheasant route exhaustion runs59F1C0, clears idle counter and selects action31 frame");
        auto unreachable=choosing;unreachable.route=0;unreachable.destinationX=19;unreachable.destinationY=19;
        arrivalContext.passability->cells.assign(51984,0);arrivalContext.passability->fullMovementMasks=true;arrivalContext.cropBase=base;
        const auto failedRoute=originalFigureFirstUpdate(unreachable,refs,&arrivalContext);
        need(failedRoute.state&&failedRoute.state->action==30&&failedRoute.state->direction==10&&failedRoute.state->route==0&&
            failedRoute.state->x==unreachable.x&&failedRoute.state->idleCounter==unreachable.idleCounter&&
            failedRoute.services->randomFirst==arrivalContext.services->randomFirst,
            "Pheasant failed route enters action30 without moving or selecting another destination in the same call");
        context.passability->cells[base+11*229]=0;
        const auto retry=originalFigureFirstUpdate(bird,refs,&context);
        need(retry.state&&retry.services->randomFirst==0x44000001&&retry.state->destinationX==5&&retry.state->destinationY==11,
            "destination retries from fixed spawn and consumes RNG for every rejected candidate");
        const auto missingGroup=originalFigureFirstUpdate(bird,{},&context);
        need(!missingGroup.state&&!missingGroup.services,"failed final image resolution withholds tentative RNG and route mutations");
        OriginalFigureProfile pool;pool.status=OriginalFigureStatus::Complete;pool.declared=pool.parsed=2000;
        pool.slots.resize(2000);for(size_t n=0;n<2000;++n)pool.slots[n].slot=n;
        auto first=bird;first.slot=1;first.herdTarget=1;first.route=0;auto second=first;second.slot=2;second.herdTarget=2;
        pool.slots[1]=first;pool.slots[2]=second;pool.live={first,second};context.services->randomFirst=0x12345678;
        context.figures={{1,first},{2,second}};
        context.passability->cells.assign(51984,0);for(unsigned y=0;y<20;++y)for(unsigned x=0;x<20;++x)context.passability->cells[base+y*228+x]=0x10;
        const auto firstExpected=originalFigureFirstUpdate(first,refs,&context);auto nextContext=context;
        nextContext.services=firstExpected.services;nextContext.figures[1]=*firstExpected.state;
        const auto secondExpected=originalFigureFirstUpdate(second,refs,&nextContext);
        const auto ordered=originalFigureOrderedFirstPass(pool,refs,std::vector<uint32_t>(51984),{},&*context.services,&*context.passability);
        need(ordered.complete&&ordered.context&&ordered.context->services->randomFirst==secondExpected.services->randomFirst&&
            ordered.figures.at(1).state->destinationX==1&&ordered.figures.at(1).state->destinationY==2&&
            ordered.figures.at(2).state->destinationX==secondExpected.state->destinationX&&
            ordered.figures.at(2).state->destinationY==secondExpected.state->destinationY&&
            secondExpected.services->randomFirst!=firstExpected.services->randomFirst,
            "ordered destination figures consume prior slot RNG state and publish final service state");
        context.figures[bird.slot]=bird;
        context.passability->cells.assign(51984,0);context.passability->spawn.spawns.fill({0,0});
        context.services->randomFirst=0;context.services->randomSecond=16;
        const auto fallback=originalFigureFirstUpdate(bird,refs,&context);
        auto expected=*context.services;for(unsigned n=0;n<2000;++n)originalFigureRandomNext(expected);
        need(fallback.state&&fallback.state->destinationX==0&&fallback.state->destinationY==0&&fallback.services->randomFirst==expected.randomFirst&&
            fallback.services->randomSecond==expected.randomSecond,
            "attempt1000 uses reachable spawn after exactly2000 RNG calls");
        context.hunterLinks=std::map<size_t,OriginalFigureHunterLink>{{8,{3,1,2}}};bird.linkedBuilding=8;bird.action=31;
        need(originalFigureFirstUpdate(bird,refs,&context).state->linkedBuilding==8,"Hunter live3 enabled positive workers retains linked building");
        context.hunterLinks->at(8).workers=0;need(originalFigureFirstUpdate(bird,refs,&context).state->linkedBuilding==0,"Hunter zero worker link clears before action update");
    }
    {
        auto group=archive;group.numImages=256;group.sprites.resize(256);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=20;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> supplied{{14,&group},{38,&group}};
        OriginalFigureProfile profile;profile.status=OriginalFigureStatus::Complete;profile.declared=profile.parsed=2000;
        profile.slots.resize(2000);for(size_t n=0;n<2000;++n)profile.slots[n].slot=n;
        auto bird=one;bird.slot=1;bird.type=76;bird.runtimeClass=OriginalFigureClass::Pheasant;bird.action=31;bird.herdTarget=1;
        bird.age=UINT32_MAX;bird.progress=20;bird.reciprocalTarget=2;bird.leaderLink=2;
        auto other=bird;other.slot=2;other.herdTarget=2;other.x=40;other.age=5;other.target=0;other.reciprocalTarget=0;other.leaderLink=1;
        profile.slots[1]=bird;profile.slots[2]=other;profile.live={bird,other};
        const std::vector<uint32_t> flags(51984);
        const auto ordered=originalFigureOrderedFirstPass(profile,supplied,flags);
        need(ordered.accepted&&ordered.complete&&ordered.computed==2&&ordered.blocked==0&&ordered.figures.at(1).state->age==0&&
            ordered.figures.at(1).state->reciprocalTarget==0&&ordered.figures.at(1).state->priorProgress==20&&
            ordered.figures.at(1).state->follower==2&&ordered.figures.at(2).state->follower==1&&ordered.figures.at(2).state->age==6,
             "ordered pass wraps age, validates reciprocal link and retains later follower writes to earlier slots");
        const auto repeated=originalFigureOrderedNextPass(*ordered.context,supplied);
        need(repeated.complete&&repeated.context->figures.at(1).age==1&&repeated.context->figures.at(2).age==7&&
            repeated.context->figures.at(1).frame==uint8_t(ordered.context->figures.at(1).frame+1),
            "next ordered pass retains prior state and advances age/frame without replaying load callbacks");
        auto drawContext=*ordered.context;drawContext.cellHeads.assign(51984,0);
        drawContext.figures.at(1).cell=drawContext.figures.at(2).cell=one.cell;
        drawContext.figures.at(1).progress=20;drawContext.figures.at(2).progress=0;drawContext.figures.at(2).direction=0;
        drawContext.cellHeads[one.cell]=1;drawContext.figures.at(1).next=2;
        need(originalFigureSortDrawCell(drawContext,one.cell)&&drawContext.cellHeads[one.cell]==2&&drawContext.figures.at(2).next==1&&
            drawContext.figures.at(1).next==0,"draw sorts and persists cell heads and next links before a later ordered update");
        OriginalBuildingScene empty;empty.accepted=true;empty.surface.terrain=flags;OriginalSceneTimelineFrame frame;
        frame.animationClock=37;frame.admission.now=37;frame.admission.speed=80;frame.continueAfterPass={false};
        const auto timeline=originalSceneTimeline(*ordered.context,supplied,empty,group,nullptr,0,{}, {frame});
        need(timeline.complete&&timeline.updates==1&&timeline.context->figures.at(1).age==1,
            "explicit timeline uses admitted37ms update and the current pool rather than saved inputs");
        frame.admission.now=36;const auto denied=originalSceneTimeline(*ordered.context,supplied,empty,group,nullptr,0,{}, {frame});
        need(denied.complete&&!denied.updates&&denied.context->figures.at(1).age==0,
            "timeline draw at36ms does not admit speed80 update");
        frame.admission.now=37;frame.continueAfterPass.clear();
        need(!originalSceneTimeline(*ordered.context,supplied,empty,group,nullptr,0,{}, {frame}).complete,
            "timeline withholds outputs when the admitted loop observation is absent");
        // Two updates in one fast-forward frame still make only one building
        // draw; two separate frames can make two draws with the same speed flag.
        auto animated=empty;auto footprint=OriginalBuildingFootprint{};footprint.slot=8;footprint.type=0x7c;footprint.size=1;
        footprint.animationInputs=OriginalBuildingAnimationInputs{1,0,0,uint8_t(1),uint8_t(0),uint16_t(8)};
        OriginalBuildingPlacement placement;placement.footprint=footprint;placement.binding.physicalId=1;placement.components.resize(1);
        animated.placed.push_back(placement);group.sprites[0].animationSpeedId=0;
        OriginalBuildingEmployment employment{{0x7c,0}};frame.continueAfterPass={true,false};frame.buildingDraws={8};
        const auto fast=originalSceneTimeline(*ordered.context,supplied,animated,group,&employment,0,{}, {frame});
        need(fast.complete&&fast.updates==2&&fast.buildingPhases.at(8)==2&&fast.buildingDraws==1&&
            fast.context->figures.at(1).age==2,"two admitted fast-forward passes advance figures twice but speed0 building once per observed draw");
        frame.continueAfterPass={false};auto later=frame;later.animationClock=later.admission.now=74;
        const auto regular=originalSceneTimeline(*ordered.context,supplied,animated,group,&employment,0,{}, {frame,later});
        need(regular.complete&&regular.updates==2&&regular.buildingPhases.at(8)==3&&regular.buildingDraws==2,
             "same two updates with two observed draws produce a distinct building phase on one explicit timeline");
        auto suppressed=animated;suppressed.placed[0].footprint.animationInputs->suppress=1;
        const auto staleDraw=originalSceneTimeline(*ordered.context,supplied,suppressed,group,&employment,0,{}, {frame});
        need(staleDraw.complete&&staleDraw.updates==1&&staleDraw.buildingDraws==0,
             "an initially requested draw skips an animation that is now suppressed");
        profile.slots[1].leaderLink=1;profile.slots[2].leaderLink=0;
        need(originalFigureOrderedFirstPass(profile,supplied,flags).figures.at(1).state->follower==1,
            "self leader link writes follower on the same record before virtual dispatch");
        profile.slots[1]=bird;profile.slots[2]=other;
        profile.slots[1].type=11;profile.slots[1].runtimeClass=OriginalFigureClass::Figure;profile.live[0]=profile.slots[1];
        const auto blockedPass=originalFigureOrderedFirstPass(profile,supplied,flags);
        need(blockedPass.accepted&&!blockedPass.complete&&blockedPass.computed==0&&blockedPass.blocked==2&&blockedPass.firstBlockedSlot==1&&
            blockedPass.figures.at(1).status==OriginalFigureUpdateStatus::WorkerOwnerMovement&&
            blockedPass.figures.at(2).status==OriginalFigureUpdateStatus::EarlierSlot&&!blockedPass.figures.at(2).state,
            "unsupported earlier slot prevents later Pheasant saved-context output from masquerading as ordered coverage");
        profile.slots[1]=bird;profile.slots[2].type=11;profile.slots[2].runtimeClass=OriginalFigureClass::Figure;
        profile.live={bird,profile.slots[2]};const auto laterBlocked=originalFigureOrderedFirstPass(profile,supplied,flags);
        need(laterBlocked.prefixComputed==1&&laterBlocked.computed==0&&laterBlocked.blocked==2&&!laterBlocked.context&&
            laterBlocked.figures.at(1).status==OriginalFigureUpdateStatus::LaterSlotEffects&&!laterBlocked.figures.at(1).state,
            "unknown later updater withholds earlier prefix as final pass state because linked writes may return to it");
    }
    {
        OriginalAnimationClock clock;clock=originalAnimationClockFrame(clock,79);
        need(clock.flags[0]&&clock.flags[3]&&!clock.flags[4]&&clock.last[4]==0,"shared clock79 fires speed3 but not speed4");
        clock=originalAnimationClockFrame(clock,80);
        need(clock.flags[4]&&!clock.flags[3]&&clock.last[4]==80,"shared clock equality fires without catching up other slots");
        clock.last.fill(0x7ffffff0);clock=originalAnimationClockFrame(clock,0x7fffffff);
        need(clock.flags[1]&&clock.last[1]==0x7fffffff,"animation signed comparison follows wrapped last plus20");
        SG3Sprite sprite;sprite.animationSpriteCount=3;sprite.animationSpeedId=0;sprite.animationReversible=1;
        std::array<bool,51> flags{};flags[0]=true;uint8_t phase=0;
        for(uint8_t expected:{1,2,3,131,130,129,1}){phase=*originalBuildingAnimationDraw(sprite,phase,flags);
            need(phase==expected,"explicit building draw repeats each reversible endpoint including speed0");}
        flags[0]=false;need(originalBuildingAnimationDraw(sprite,phase,flags)==phase,"ineligible draw preserves building phase");
        sprite.animationReversible=0;sprite.animationSpeedId=5;phase=0;OriginalAnimationClock irregular;
        for(uint32_t now:{99u,100u,999u}){irregular=originalAnimationClockFrame(irregular,now);
            phase=*originalBuildingAnimationDraw(sprite,phase,irregular.flags);}
        need(phase==2&&irregular.last[5]==999,"long gap advances once per draw without elapsed-time catch-up");
    }
    {
        OriginalFigureSchedulerGlobals live;live.previousClock=1234;live.speed=70;live.fastForward=true;live.paused=true;
        const auto single=originalFigureSchedulerAfterLoad(live,80,false),network=originalFigureSchedulerAfterLoad(live,80,true);
        need(single.previousClock==1234&&single.speed==80&&single.fastForward&&!single.paused,
            "SAV load keeps clock and fast-forward, restores personal speed and clears pause");
        need(network.speed==70&&network.previousClock==1234&&network.fastForward&&!network.paused,
            "network-active load preserves effective speed rather than applying personal preference");
    }
    {
        // Exercise missing dependencies and amount thresholds without an oracle.
        auto group=archive;group.sprites.resize(200);group.numImages=200;
        group.imageIndex.fill(1);group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> supplied{{14,&group},{38,&group},{39,&group}};
        OriginalFigure leader;leader.type=19;leader.alive=1;leader.slot=10;leader.subtype=10;leader.amount=800;
        OriginalFigure cart=one;cart.type=20;cart.action=6;cart.leaderLink=10;cart.frame=3;cart.direction=2;
        OriginalFigureProfile profile;profile.live={leader};auto state=originalFigureImageState(profile);
        need(figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state).code==0x4e90,
            "bulk resource and amount over400 choose large direct-cart family");
        state.figures.at(10).amount=400;
        need(figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state).code==0x4e38,
            "amount400 belongs to small direct-cart family");
        state.figures.at(10).type=20;state.figures.at(10).leaderLink=10;
        need(figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state).status==OriginalFigureImageStatus::OwnerState,
            "cyclic cart leader chain refuses after original eight-link bound");
        cart.type=40;cart.action=7;cart.target=10;cart.x=5;cart.y=8;cart.counter=1;
        state.figures.at(10).type=76;state.figures.at(10).x=7;state.figures.at(10).y=8;state.figures.at(10).action=31;
        auto near=figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state);
        need(near.code==0x4ec0&&near.frame==0,"attack target within two cells selects static attack pose");
        state.figures.at(10).x=8;
        need(figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state).code==0x4ebf,
            "attack target three cells away selects moving attack family");
        cart.type=45;state.factionModels=std::array<int16_t,22>{};state.factionModels->at(0)=3;
        need(figureImage(originalFigureImageInputs(cart),supplied,0,0,{},&state).status==OriginalFigureImageStatus::ExternalState,
            "lazy faction model3 remains unresolved instead of choosing a default");
        cart.type=19;cart.action=7;cart.subtype=1;cart.amount=200;cart.direction=2;
        need(figureSecondaryImage(originalFigureImageInputs(cart),supplied).image==((38u<<14)+2),"cargo200 uses first directional band");
        cart.amount=201;
        need(figureSecondaryImage(originalFigureImageInputs(cart),supplied).image==((38u<<14)+10),"cargo201 enters second directional band");
        cart.amount=401;
        need(figureSecondaryImage(originalFigureImageInputs(cart),supplied).image==((38u<<14)+18),"cargo401 enters third directional band");
        cart.subtype=10;
        need(figureSecondaryImage(originalFigureImageInputs(cart),supplied).image==0,"special-resource leader itself does not carry a cargo component");
    }
    installOriginalFigureOverlays(scene,terrain,figures,refs);
    need(scene.figurePlaced==1&&scene.overlays.size()==1&&scene.overlays[0].physicalId==1&&scene.overlays[0].offsetX==31&&scene.overlays[0].offsetY==-15,"v214 no-system-prefix physical1 and selected sprite anchor");
    installOriginalFigureOverlays(scene,terrain,figures,refs);
    need(scene.figurePlaced==1&&scene.overlays.size()==1,"reinstallation replaces figures without duplicate commands or counts");
    OriginalMapCamera camera;camera.width=200;camera.height=200;camera.centerX=0;camera.centerY=0;camera.outlines=false;
    const std::vector<MapImageGridTileset> tilesets{{38,&archive,file.string(),1}};
    for(unsigned scale:{1u,2u}){camera.scale=scale;const auto view=renderOriginalBuildingScene(terrain,scene,archive,file.string(),camera,-1,tilesets);
        const unsigned left=100-8*scale,top=100-35*scale;
        need(view.image.valid()&&view.figureDecoded==1&&view.overlayDrawn==1&&view.overlayInvalid==0&&view.image.pixelsBGRA[top*200+left]==0xffff0000u,"figure blits selected saved image at exact signed scaled position");
        need(view.image.pixelsBGRA[top*200+left-1]!=0xffff0000u,"sprite left edge is exact");
    }
    camera.scale=1;auto ordered=scene;
    {
        auto effects=figures;auto& effect=effects.live[0];effect.type=1;effect.image=14u<<14;effect.effectKind=13;effect.effectFlags=0x24;
        effect.freeMovement=1;effect.subX=7;effect.subY=2;effect.raise=31;effect.height=4;effect.extraX=-6;effect.extraY=9;
        effects.cellHeads[one.cell]=0;effects.cellHeads[one.cell+229]=effect.slot;
        auto composed=composeOriginalBuildingScene(terrain,buildings,archive);
        const std::map<uint32_t,const SG3Archive*> ambient{{14,&archive}};
        installOriginalFigureOverlays(composed,terrain,effects,ambient);
        need(composed.figurePlaced==1&&composed.overlays[0].anchorX==1&&composed.overlays[0].anchorY==1&&
            composed.overlays[0].offsetX==35&&composed.overlays[0].offsetY==-32,
            "kind13 follows the view0 diagonal draw-cell list and exact selected sprite offsets");
        const std::vector<MapImageGridTileset> resources{{14,&archive,file.string(),1}};
        auto view=renderOriginalBuildingScene(terrain,composed,archive,file.string(),camera,-1,resources);
        need(view.figureDecoded==1&&view.overlayDrawn==1&&view.image.pixelsBGRA[88*200+96]==0xffff0000u&&
            view.image.pixelsBGRA[88*200+95]!=0xffff0000u,"kind13 paints exact pixel anchor after diagonal scan displacement");
        camera.width=100;camera.height=100;camera.centerX=1.6;camera.centerY=0;
        view=renderOriginalBuildingScene(terrain,composed,archive,file.string(),camera,-1,resources);
        need(view.overlayDrawn==1&&view.figureDecoded==1&&view.image.pixelsBGRA[20*100+11]==0xffff0000u&&
            view.image.pixelsBGRA[20*100+12]!=0xffff0000u,"kind13 partially clipped sprite keeps twelve visible source columns");
        camera.width=200;camera.height=200;camera.centerX=camera.centerY=0;
        effects.live[0].image=0;installOriginalFigureOverlays(composed,terrain,effects,ambient);
        need(composed.figurePlaced==0&&composed.figureZeroImage==1,"kind13 saved image zero never selects a future frame for playback");
    }
    ordered.overlays.push_back({"DATA/China_General.sg3",2,2,0,0,31,-15,{0,0,2,0},0,3,1});
    auto rendered=renderOriginalBuildingScene(terrain,ordered,archive,file.string(),camera,-1,tilesets);
    need(rendered.image.pixelsBGRA[65*200+92]==0xffff0000u,"figure pixel follows same-cell building animation");
    ordered.overlays.back().mode=2;ordered.overlays.back().depth.phase=4;
    need(renderOriginalBuildingScene(terrain,ordered,archive,file.string(),camera,-1,tilesets).image.pixelsBGRA[65*200+92]==0xff0000ffu,"same-cell mode2 pixel follows figure");
    {
        auto sorted=figures;auto front=one;front.slot=3;front.image=(38u<<14)|1;front.progress=0;front.direction=3;front.height=2;front.next=one.slot;
        sorted.cellHeads[one.cell]=3;sorted.live.push_back(front);
        auto composed=composeOriginalBuildingScene(terrain,buildings,archive);installOriginalFigureOverlays(composed,terrain,sorted,refs);
        const auto view=renderOriginalBuildingScene(terrain,composed,archive,file.string(),camera,-1,tilesets);
        need(view.figureDecoded==2&&view.image.pixelsBGRA[65*200+92]==0xff0000ffu,"larger subcell score draws last despite smaller slot and height cancelling pixel displacement");
        sorted.live.back().progress=20;sorted.live.back().height=0;composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,sorted,refs);
        need(renderOriginalBuildingScene(terrain,composed,archive,file.string(),camera,-1,tilesets).image.pixelsBGRA[65*200+92]==0xffff0000u,"equal subcell score breaks ties by source slot");
    }
    {
        auto pair=figures;pair.live[0].type=20;pair.live[0].secondaryImage=(38u<<14)|1;
        auto composed=composeOriginalBuildingScene(terrain,buildings,archive);installOriginalFigureOverlays(composed,terrain,pair,refs);
        need(composed.figurePlaced==1&&composed.overlays.size()==2&&composed.overlays[0].physicalId==1&&composed.overlays[1].physicalId==2,
            "two-image action keeps primary then secondary");
        const auto view=renderOriginalBuildingScene(terrain,composed,archive,file.string(),camera,-1,tilesets);
        need(view.figureDecoded==2&&view.image.pixelsBGRA[65*200+92]==0xff0000ffu,"type20 secondary overlaps primary at independently equal anchor");
        pair.live[0].extraX=7;pair.live[0].extraY=-4;composed=composeOriginalBuildingScene(terrain,buildings,archive);installOriginalFigureOverlays(composed,terrain,pair,refs);
        need(composed.overlays[1].offsetX==38&&composed.overlays[1].offsetY==-19,"saved secondary extra offset participates");
    }
    {
        auto missing=figures;missing.cellHeads[one.cell]=0;auto composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,missing,refs);need(composed.figurePlaced==0&&composed.figureUnsupported==1,"unlinked live records cannot bypass cell scan");
        auto cycle=figures;cycle.live[0].next=one.slot;composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,cycle,refs);need(composed.figurePlaced==0&&composed.figureUnsupported==1,"cycle after requested slot cannot masquerade as a valid cell list");
        auto suppressed=figures;suppressed.live[0].hidden=1;composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,suppressed,refs);need(composed.figurePlaced==0&&composed.figureHidden==1,"saved hidden gate suppresses image");
        auto unset=figures;unset.live[0].image=0;composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,unset,refs);need(composed.figurePlaced==0&&composed.figureZeroImage==1,"image zero is not an invented initialization frame");
        auto duplicate=figures;duplicate.live.push_back(one);composed=composeOriginalBuildingScene(terrain,buildings,archive);
        installOriginalFigureOverlays(composed,terrain,duplicate,refs);need(composed.figurePlaced==0&&composed.figureUnsupported==2,"duplicate source slots fail before placement");
    }
    {
        auto group=archive;group.numImages=512;group.sprites.resize(512);group.imageIndex.fill(1);
        group.sprites[0].animationSpriteCount=12;group.sprites[0].animationDirections=8;
        const std::map<uint32_t,const SG3Archive*> refs{{38,&group}};
        auto worker=one;worker.slot=2;worker.home=8;worker.action=8;worker.frame=11;worker.employmentAmount=4;
        worker.x=5;worker.y=6;worker.cell=10000;worker.subX=100;worker.subY=120;
        worker.freeRemainingX=worker.freeRemainingY=0;worker.raise=1;
        OriginalFigureUpdateContext context;context.figures[2]=worker;context.cropBase=8627;
        context.cellHeads.assign(51984,0);context.cellHeads[10000]=2;context.modelSpeeds[11]=8;
        context.buildings.emplace();context.buildings->emplace(0,OriginalFigureBuildingLink{});
        auto& house=(*context.buildings)[8];house.type=7;house.alive=1;house.accepting=1;house.worker=2;
        house.residents=31;house.freeSlots=10;house.houseModel=4;house.laborDisabled=0;context.houseCapacities[4]=41;
        context.services.emplace();context.services->population=OriginalFigurePopulation{993,997,0};
        const auto arrived=originalFigureFirstUpdate(worker,refs,&context);
        need(arrived.state&&arrived.state->alive==2&&arrived.state->frame==0&&arrived.state->raise==0&&
            arrived.buildings->at(8).residents==35&&arrived.buildings->at(8).freeSlots==6&&arrived.buildings->at(8).worker==0&&
            arrived.services->population->total==997&&arrived.services->population->peak==997&&arrived.services->population->lastArrival==4,
            "occupied worker arrival adds four residents, subtracts capacity after the store, clears reciprocal link and accounts once");
        need(context.buildings->at(8).residents==31&&context.services->population->total==993,
            "worker arrival publishes building and accounting writes atomically without changing the source");
        house.laborDisabled=1;const auto disabled=originalFigureFirstUpdate(worker,refs,&context);
        need(disabled.state&&disabled.buildings->at(8).residents==31&&disabled.buildings->at(8).worker==0&&disabled.services->population->total==993,
            "labor-disabled house clears arriving worker link but bypasses residents and accounting writes");
        house.laborDisabled=0;context.houseCapacities.clear();const auto absent=originalFigureFirstUpdate(worker,refs,&context);
        need(!absent.state&&!absent.services&&!absent.buildings,"unknown capacity withholds tentative free-step and employment writes");
        context.houseCapacities[4]=41;house.residents=0;
        need(!originalFigureFirstUpdate(worker,refs,&context).state,"empty house notification virtual remains an explicit refusal");
        context.buildingEditMode=false;house.type=2;house.houseModel=0;context.houseCapacities[0]=3;worker.employmentAmount=4;
        const auto settled=originalFigureFirstUpdate(worker,refs,&context);
        need(settled.state&&settled.state->employmentAmount==3&&settled.buildings->at(8).type==3&&
            settled.buildings->at(8).houseModel==0&&settled.buildings->at(8).residents==3&&settled.buildings->at(8).freeSlots==0,
            "explicit nonedit empty-house arrival caps residents and invokes ordinary type3 model0 conversion");
        {
            auto elite=context;
            auto& lot=elite.buildings->at(8);lot.type=11;lot.houseModel=8;elite.houseCapacities[11]=2;
            const auto arrival=originalFigureFirstUpdate(worker,refs,&elite);
            need(arrival.state&&arrival.buildings->at(8).type==13&&arrival.buildings->at(8).houseModel==10&&
                 arrival.buildings->at(8).residents==2&&arrival.services->population->lastArrival==2,
                 "first elite household enters type13 at its pre-conversion arrival capacity");
        }
        context.buildingEditMode=true;const auto editing=originalFigureFirstUpdate(worker,refs,&context);
        need(editing.state&&editing.buildings->at(8).type==2&&editing.buildings->at(8).residents==3&&editing.buildings->at(8).worker==0,
            "explicit edit mode bypasses empty-house conversion while retaining capped arrival accounting and link cleanup");
        context.buildingEditMode=false;
        {auto general=group;general.version=213;general.numImages=512;general.bitmaps.resize(1);general.bitmaps[0].filename="China_Housing.bmp";
            general.imageIndex[0x471&511]=300;auto& sprite=general.sprites[300];sprite.type=30;sprite.width=158;sprite.height=80;
            sprite.uncompressedLength=12800;sprite.tileSize=2;sprite.animationSpriteCount=0;
            OriginalBuildingPlacement p;p.footprint.slot=8;p.footprint.type=2;p.footprint.x=5;p.footprint.y=6;p.footprint.size=2;
            p.footprint.imageInputs.emplace();p.footprint.imageInputs->randomByte=1;
            general.imageIndex[0x47a&511]=299;general.sprites[298]=sprite;
            const auto vacant=bindOriginalBuildingComponents(p.footprint,"DATA/China_General.sg3",general);
            need(vacant&&vacant->size()==1&&vacant->front().binding.physicalId==299,
                 "a vacant lot begins on its flag before the first resident arrives");
            p.components=*vacant;p.binding=p.components.front().binding;
            OriginalBuildingScene scene;scene.accepted=true;scene.surface.terrain.assign(51984,0);scene.surface.image.assign(51984,77);scene.placed={p};
            auto initial=context;initial.terrain=scene.surface.terrain;initial.figures[2]=worker;
            for(size_t slot=0;slot<2000;++slot)if(!initial.figures.count(slot)){OriginalFigure f;f.slot=slot;initial.figures.emplace(slot,f);}
            OriginalSceneTimelineFrame frame;frame.animationClock=37;frame.admission.now=37;frame.admission.speed=80;frame.continueAfterPass={false};
            const auto timeline=originalSceneTimeline(initial,refs,scene,general,nullptr,0,{}, {frame});
            need(timeline.complete&&timeline.buildingImageReselections==1&&timeline.buildingHouses.at(8)==std::make_pair(uint16_t(3),int16_t(3)),
                "empty-house worker conversion reselects the existing house component once in the shared timeline");
            OriginalMapTerrain terrain;terrain.activeSide=84;terrain.flags=scene.surface.terrain;
            OriginalFigureProfile saved;saved.live={worker};OriginalBuildingProfile buildings;buildings.slotTypes[8]=2;
            need(installOriginalSceneTimeline(scene,terrain,saved,refs,buildings,general,timeline)&&scene.placed.front().footprint.type==3&&
                scene.placed.front().footprint.imageInputs->word20==3&&scene.placed.front().binding.physicalId==301&&
                scene.surface.image[10000]==((2u<<14)|100u)&&scene.surface.image[10001]==((2u<<14)|100u)&&
                scene.surface.image[10228]==((2u<<14)|100u)&&scene.surface.image[10229]==((2u<<14)|100u),
                "house conversion installs selector binding,resident input and every two-by-two footprint surface cell atomically");}
        house.type=7;house.houseModel=4;house.residents=31;house.entertainment=std::array<uint8_t,3>{};
        auto loaded=*context.services;loaded.population->total=7;
        need(originalFigurePopulationAfterLoad(loaded,*context.buildings)&&loaded.population->total==31&&loaded.population->peak==997,
            "load recount replaces serialized total from accepting houses while preserving historical peak");
        auto removed=*arrived.state;removed.priorProgress=20;context.figures[2]=removed;context.highestLiveSlot=3;
        auto observer=one;observer.slot=3;observer.cell=10001;observer.target=2;context.figures[3]=observer;removed.flags120=2;
        need(originalFigureRemoveArrivedWorker(removed,context)&&removed.alive==0&&removed.type==0&&removed.image==0&&removed.age==0&&
            removed.priorProgress==20&&context.cellHeads[10000]==0&&context.figures.at(3).target==0&&context.freeSlots==std::vector<size_t>{2},
            "dispatcher removal unlinks arrived worker, clears target references, resets fields and appends free slot");
        auto entertainer=one;entertainer.type=36;entertainer.owner=9;entertainer.x=5;entertainer.y=6;entertainer.cell=10000;
        entertainer.direction=2;entertainer.previousDirection=2;entertainer.progress=19;entertainer.roamState=1;entertainer.roamTurn=2;entertainer.roamCountdown=5;
        entertainer.subX=100;entertainer.subY=120;entertainer.roamSteps=12;entertainer.routeCursor=8;
        context.terrain.assign(51984,0x80);context.terrain[9999]=context.terrain[10228]=0xc0;
        context.feature.assign(51984,0);context.buildingOwners.assign(51984,0);context.activeSide=84;context.festivalVenue=0;
        context.services->serviceGrid.assign(51984,0x80000001);context.figures[2]=entertainer;
        auto& owner=(*context.buildings)[9];owner.type=0x47;owner.alive=1;owner.serviceCount=298;owner.entertainment=std::array<uint8_t,3>{0,7,0};
        context.buildingOwners[9999]=8;context.buildingOwners[9998]=8;
        const auto serviced=originalFigureRoam(entertainer,6,0x80,context);
        need(serviced.state&&serviced.state->direction==4&&serviced.state->progress==0&&serviced.state->subY==121&&
            serviced.state->routeCursor==9&&serviced.state->roamTurns==1&&serviced.state->roamSteps==18&&
            context.buildings->at(8).entertainment==std::array<uint8_t,3>{0,96,0}&&context.buildings->at(9).serviceCount==300&&
            context.services->serviceGrid[10000]==0x80000e01,
            "entertainment segment traverses repeated house cells, caps count, marks category3 preserving other bits, then chooses south road");
        context.feature[9999]=4;context.buildings->at(8).type=0xe7;context.buildings->at(9).serviceCount=17;
        const auto refused=originalFigureRoam(entertainer,6,0x80,context);
        need(refused.state&&context.buildings->at(9).serviceCount==17,"interior wall occlusion skips callbacks without inventing service writes");
        need(originalFigureServiceSector(0,0)==-1&&originalFigureServiceSector(-2,-2)==0&&originalFigureServiceSector(0,-2)==14&&
            originalFigureServiceSector(2,0)==10&&originalFigureServiceSector(0,2)==6&&originalFigureServiceSector(-2,0)==2,
            "service sectors retain executable first-match angular order and the center's minus1 callback path");
        {auto shadow=context;shadow.buildingOwners.assign(51984,0);shadow.feature.assign(51984,0);
            shadow.buildingOwners[10001]=10;shadow.buildingOwners[10002]=8;shadow.feature[10001]=4;
            (*shadow.buildings)[10].type=0xe7;shadow.buildings->at(8).watchRisk=83;shadow.watchMaximum=0;
            shadow.buildings->at(8).type=3;shadow.buildings->at(8).houseModel=2;
            shadow.watchtowerReduction=11;shadow.houseWatchFloors={{2,5}};
            auto covered=entertainer;covered.type=29;shadow.buildings->at(9).type=0x7f;shadow.buildings->at(9).serviceCount=17;
            const auto screened=originalFigureRoam(covered,6,0x80,shadow);
            need(screened.state&&shadow.buildings->at(8).watchRisk==83&&shadow.buildings->at(9).serviceCount==17,
                "radius1 residential wall shadows a distinct house two cells behind it across the repeated radius2 box");}
        {auto heap_schoolGrid=std::make_unique<OriginalFigureUpdateContext>(context);auto& schoolGrid=*heap_schoolGrid;
            auto schoolSegment=entertainer;schoolSegment.type=34;schoolGrid.buildings->at(9).type=211;
            schoolGrid.services->serviceGrid[10000]=0x80000001;
            need(originalFigureEntertainmentSegment(schoolSegment,schoolGrid)&&schoolGrid.services->serviceGrid[10000]==0x80000e01,
                "school service segment marks entertainment category3 while preserving other grid bits");}
        {auto heap_acrobatGrid=std::make_unique<OriginalFigureUpdateContext>(context);auto& acrobatGrid=*heap_acrobatGrid;
            auto performer=entertainer;performer.type=32;acrobatGrid.buildings->at(9).type=212;
            acrobatGrid.buildings->at(8).type=3;acrobatGrid.buildings->at(8).entertainment=std::array<uint8_t,3>{1,2,3};
            need(originalFigureEntertainmentSegment(performer,acrobatGrid)&&
                acrobatGrid.buildings->at(8).entertainment==std::array<uint8_t,3>{96,2,3},
                "acrobat passage writes only the first house entertainment byte");}
        context.feature[9999]=0;context.buildings->at(8).type=3;context.buildings->at(8).houseModel=2;context.buildings->at(8).watchRisk=83;
        context.houseWatchFloors={{2,5}};context.watchtowerReduction=11;context.watchMaximum=0;context.buildings->at(9).type=0x7f;
        auto watch=entertainer;watch.type=29;watch.watchCoverage=7;
        const auto guarded=originalFigureRoam(watch,6,0x80,context);
        need(guarded.state&&guarded.state->watchCoverage==83&&context.watchMaximum==83&&context.buildings->at(8).watchRisk==50&&
            context.services->serviceGrid[10000]==0x80000fc1,
            "watchtower repeated house callbacks reduce risk three times, retain prior maximum and mark category2 separately");
        watch.watchCoverage=90;const auto guardedAgain=originalFigureRoam(watch,6,0x80,context);
        need(guardedAgain.state&&guardedAgain.state->watchCoverage==80&&context.buildings->at(8).watchRisk==17&&context.watchMaximum==83,
            "watchtower maximum persists across calls while coverage decays by ten and risk repeats per cell");
        context.buildings->at(9).type=0xcf;context.buildings->at(8).herbalist=0;
        auto herbalist=entertainer;herbalist.type=30;
        const auto treated=originalFigureRoam(herbalist,6,0x80,context);
        need(treated.state&&context.buildings->at(8).herbalist==96&&context.services->serviceGrid[10000]==0x80000fc7,
            "herbalist writes house service96 and grid category0 preserving entertainment and watchtower categories");
        {auto clinic=context;clinic.buildings->at(9).type=208;clinic.buildings->at(8).acupuncture=0;
            auto practitioner=entertainer;practitioner.type=31;
            need(originalFigureRoam(practitioner,6,0x80,clinic).state&&clinic.buildings->at(8).acupuncture==96&&
                clinic.buildings->at(8).herbalist==96,
                "acupuncturist writes its own house service byte and preserves herbalist service");
            practitioner.next=0;clinic.figures.clear();clinic.figures[practitioner.slot]=practitioner;
            clinic.cellHeads.assign(51984,0);clinic.cellHeads[practitioner.cell]=uint16_t(practitioner.slot);
            need(originalFigureCrossCell(practitioner,clinic)==OriginalFigureUpdateStatus::Computed&&practitioner.cell==10001,
                "acupuncturist crosses into the next ordinary road cell");}
        context.buildings->at(9).type=0x7c;context.inspectorReduction=11;context.inspectorMaximum=std::array<int32_t,2>{0,0};
        context.buildings->at(8).fireRisk=25;context.buildings->at(8).damageRisk=40;
        auto inspector=entertainer;inspector.type=39;inspector.watchCoverage=3;
        const auto inspected=originalFigureRoam(inspector,6,0x80,context);
        need(inspected.state&&inspected.state->watchCoverage==40&&context.inspectorMaximum==std::array<int32_t,2>{25,40}&&
            context.buildings->at(8).fireRisk==0&&context.buildings->at(8).damageRisk==7&&
            (context.services->serviceGrid[10000]&(7u<<3))==(7u<<3),
            "Inspector repeats signed word risk reductions per occupied cell and retains both pre-subtraction process maxima");
        inspector.watchCoverage=60;const auto inspectedAgain=originalFigureRoam(inspector,6,0x80,context);
        need(inspectedAgain.state&&inspectedAgain.state->watchCoverage==50&&context.inspectorMaximum==std::array<int32_t,2>{25,40}&&
            context.buildings->at(8).damageRisk==0,"Inspector maxima persist while figure coverage decays by10");
        {auto deadEnd=context;auto stopped=inspector;stopped.direction=9;stopped.progress=20;
            stopped.roamSteps=stopped.roamLimit=3840;stopped.action=9;
            for(int offset:{-228,1,228,-1})deadEnd.terrain[stopped.cell+offset]&=~0x40u;
            const auto retried=originalFigureRoam(stopped,6,0x80,deadEnd);
            need(retried.state&&retried.state->progress==20&&retried.state->direction==9&&
                 retried.state->roamSteps==3840&&retried.state->roamTurns==uint8_t(stopped.roamTurns+1),
                 "tower patrol repeats the road check when due home at an isolated road");}
        {auto canal=context;canal.buildings->at(8).type=83;canal.buildings->at(8).parent=12;
            auto& main=(*canal.buildings)[12];main.type=83;main.fireRisk=25;main.damageRisk=40;
            canal.inspectorMaximum=std::array<int32_t,2>{0,0};const auto oldCount=canal.buildings->at(9).serviceCount;
            need(originalFigureEntertainmentSegment(inspector,canal)&&main.fireRisk==0&&main.damageRisk==7&&
                canal.inspectorMaximum==std::array<int32_t,2>{25,40}&&canal.buildings->at(9).serviceCount==oldCount,
                "inspector follows a canal part to its parent and reduces its risks without counting a house");
            auto& site=canal.buildings->at(8);
            site.type=main.type=82;main.fireRisk=25;main.damageRisk=40;
            need(originalFigureEntertainmentSegment(inspector,canal)&&main.fireRisk==0&&main.damageRisk==7&&
                canal.buildings->at(9).serviceCount==oldCount,
                "inspector follows palace foundations to their common head");
            site.type=94;site.parent=0;site.fireRisk=25;site.damageRisk=40;
            need(originalFigureEntertainmentSegment(inspector,canal)&&site.fireRisk==0&&site.damageRisk==7&&
                canal.buildings->at(9).serviceCount==oldCount,
                "inspector reduces the type-94 site's own risks without adding a served house");}
        {auto guild=context;auto& target=guild.buildings->at(8);target.type=235;target.parent=0;
            target.fireRisk=25;target.damageRisk=40;guild.inspectorMaximum=std::array<int32_t,2>{0,0};
            const auto oldCount=guild.buildings->at(9).serviceCount;
            need(originalFigureEntertainmentSegment(inspector,guild)&&target.fireRisk==0&&target.damageRisk==7&&
                guild.inspectorMaximum==std::array<int32_t,2>{25,40}&&guild.buildings->at(9).serviceCount==oldCount,
                "inspector applies ordinary risk reduction to a masons guild without counting it as a house");
            target.type=122;target.fireRisk=25;target.damageRisk=40;
            need(originalFigureEntertainmentSegment(inspector,guild)&&target.fireRisk==0&&target.damageRisk==7&&
                guild.buildings->at(9).serviceCount==oldCount,
                "inspector reduces private garden risks without counting a served house");
            target.type=31;target.fireRisk=25;target.damageRisk=40;
            need(originalFigureEntertainmentSegment(inspector,guild)&&target.fireRisk==0&&target.damageRisk==7&&
                guild.buildings->at(9).serviceCount==oldCount,
                "inspector reduces fishing quay risks without counting a served house");
            auto unknown=context;unknown.buildings->at(8).type=234;
            need(!originalFigureEntertainmentSegment(inspector,unknown),"inspector retains refusal for unknown target virtuals");}
        for(unsigned stallType:{62u,65u,66u,67u}){auto stall=context;stall.buildings->at(8).type=stallType;stall.buildings->at(8).fireRisk=90;
            auto& market=(*stall.buildings)[12];market.type=59;market.fireRisk=25;market.damageRisk=40;
            stall.stallParents[8]=12;stall.inspectorMaximum=std::array<int32_t,2>{0,0};
            need(originalFigureEntertainmentSegment(inspector,stall)&&stall.buildings->at(12).fireRisk==0&&
                stall.buildings->at(12).damageRisk==7&&stall.buildings->at(8).fireRisk==90,
                "inspector redirects each stall-cell visit to its parent Market before reducing risk");
            auto missing=stall;missing.stallParents.clear();
            need(!originalFigureEntertainmentSegment(inspector,missing),"inspector withholds a stall visit when its parent is missing");}
        context.buildings->at(9).type=0xd6;context.buildings->at(9).shrineReligion=2;context.buildings->at(9).shrineElite=0;
        context.buildings->at(8).religion=std::array<uint8_t,4>{1,2,3,4};auto priest=entertainer;priest.type=35;
        const auto blessed=originalFigureRoam(priest,6,0x80,context);
        need(blessed.state&&context.buildings->at(8).religion==std::array<uint8_t,4>{1,2,40,4}&&
            (context.services->serviceGrid[10000]&(7u<<15))==(7u<<15),"Shrine writes only its serialized religion service and category5");
        context.buildings->at(9).shrineElite=1;context.buildings->at(8).religion->at(2)=7;
        need(originalFigureRoam(priest,6,0x80,context).state&&context.buildings->at(8).religion->at(2)==7,
            "elite-only Shrine gate skips ordinary occupied houses");
        context.buildings->at(9).shrineReligion=0;context.buildings->at(9).shrineElite=0;
        context.buildings->at(8).religion=std::array<uint8_t,4>{1,2,3,4};
        need(originalFigureRoam(priest,6,0x80,context).state&&
            context.buildings->at(8).religion==std::array<uint8_t,4>{40,2,3,4},
            "ancestral shrine serves the first house religion byte");
        context.buildings->at(9).type=215;context.buildings->at(9).shrineReligion=1;
        context.buildings->at(8).religion=std::array<uint8_t,4>{1,2,3,4};
        need(originalFigureRoam(priest,6,0x80,context).state&&
            context.buildings->at(8).religion==std::array<uint8_t,4>{1,40,3,4},
            "Daoist shrine serves the second house religion byte");
        context.buildings->at(9).type=219;context.buildings->at(9).shrineReligion=3;
        context.buildings->at(8).religion=std::array<uint8_t,4>{1,2,3,4};
        need(originalFigureRoam(priest,6,0x80,context).state&&
            context.buildings->at(8).religion==std::array<uint8_t,4>{1,2,3,40},
            "academy teacher serves only the Confucian religion byte");
        {auto tax=context;auto official=entertainer;official.type=27;tax.buildings->at(9).type=125;
            tax.buildings->at(8).taxService=std::array<uint8_t,2>{1,9};
            need(originalFigureRoam(official,6,0x80,tax).state&&tax.buildings->at(8).taxService==std::array<uint8_t,2>{50,0}&&
                (tax.services->serviceGrid[10000]&(7u<<18))==(7u<<18),"tax official marks inhabited houses and government service grid");
            tax.buildings->at(8).residents=0;tax.buildings->at(8).taxService=std::array<uint8_t,2>{1,9};
            need(originalFigureRoam(official,6,0x80,tax).state&&tax.buildings->at(8).taxService==std::array<uint8_t,2>{1,9},"tax official skips vacant houses");}
        {auto water=context;auto carrier=entertainer;carrier.type=28;
            water.buildings->at(9).type=0x48;water.buildings->at(9).houseModel=0;water.buildings->at(9).upgrade=0;
            water.buildings->at(8).waterService=std::array<uint8_t,2>{3,4};water.waterOverride=false;
            const auto delivered=originalFigureRoam(carrier,6,0x80,water);
            need(delivered.state&&water.buildings->at(8).waterService==std::array<uint8_t,2>{96,4}&&
                (water.services->serviceGrid[10000]&7)==7,"Well basic callback writes embedded32 and category0 through repeated house visits");
            water.waterOverride=true;need(originalFigureRoam(carrier,6,0x80,water).state&&water.buildings->at(8).waterService->at(1)==96,
                "Well global override redirects water to embedded34");
            water.waterOverride.reset();water.buildings->at(9).upgrade=1;
            need(originalFigureRoam(carrier,6,0x80,water).state.has_value(),"upgraded Well short circuits absent global predicate");
            water.buildings->at(9).upgrade=0;const auto before=water.services->serviceGrid;
            need(!originalFigureRoam(carrier,6,0x80,water).state&&water.services->serviceGrid==before,
                "basic Well without an explicit global predicate withholds the tentative callback atomically");}
        {auto roam=context;roam.randomByte.assign(51984,0);auto arrival=priest;arrival.direction=2;arrival.previousDirection=2;
            roam.buildings->at(9).roadX=-1;roam.buildings->at(9).roadY=100;roam.buildings->at(9).roamDirection=7;
            need(originalFigureBeginRoam(arrival,roam)&&arrival.progress==20&&arrival.roamState==1&&arrival.roamCountdown==255&&arrival.roamTurn==2&&
                arrival.roamOriginX==5&&arrival.roamOriginY==6&&arrival.direction==4&&arrival.destinationX==0&&arrival.destinationY==83&&
                roam.buildings->at(9).roamDirection==4,"ordinary roam arrival chooses a nonreverse road and publishes owner turn and clipped home-road target");
            roam.terrain[9999]=0x80;arrival=priest;arrival.previousDirection=0;
            need(originalFigureBeginRoam(arrival,roam)&&arrival.direction==4&&roam.buildings->at(9).roamDirection==4,
                "single initial roam road accepts the reverse direction without an RNG draw");
            {auto junction=roam;auto inspector=arrival;inspector.type=39;
                junction.terrain[9772]=junction.terrain[9999]=junction.terrain[10228]=0xc0;
                junction.terrain[10001]=0x80;junction.randomByte[10000]=5;
                junction.buildings->at(9).roamDirection=6;
                inspector.previousDirection=6;inspector.roamTurns=0;inspector.direction=2;
                inspector.destinationX=5;inspector.destinationY=6;
                need(originalFigureBeginRoam(inspector,junction)&&inspector.direction==4&&
                    junction.buildings->at(9).roamDirection==6&&inspector.roamCountdown==255&&
                    inspector.destinationX==5&&inspector.destinationY==6,
                    "a direct junction turn preserves the rotated owner direction and the spawn target");}
            {auto canal=roam;auto inspector=arrival;inspector.type=39;
                canal.buildings->at(8).type=83;canal.buildingOwners[10228]=8;
                canal.terrain[9772]=canal.terrain[10001]=canal.terrain[9999]=0x80;
                canal.terrain[10228]=0xc8;
                need(originalFigureInitialRoamDirection(inspector,canal)==4,
                    "an inspector can start along the road bit of a canal-owned neighbor");
                canal.terrain[10228]=0x88;canal.terrain[10001]=0xc0;
                need(originalFigureInitialRoamDirection(inspector,canal)==2,
                    "a canal without road bits leaves the inspector on the adjoining road");
                auto beggar=arrival;beggar.type=14;
                canal.buildings->at(8).type=82;
                need(originalFigureInitialRoamDirection(beggar,canal)==2,
                    "a beggar starts along the adjoining road beside a palace part");
                for(unsigned house=2;house<=17;++house){
                    canal.buildings->at(8).type=house;
                    need(originalFigureInitialRoamDirection(inspector,canal)==2,
                         "a patrol starts down its road beside a house at any occupied or vacant level");
                }
                canal.buildings->at(8).type=250;
                need(!originalFigureInitialRoamDirection(inspector,canal),
                    "an unbound neighbor virtual still refuses the initial patrol");}
            roam.terrain[9772]=roam.terrain[10001]=roam.terrain[9999]=0xc0;
            roam.services->serviceGrid.assign(51984,7u<<15);roam.services->serviceGrid[10001]=0;
            arrival=priest;arrival.destinationX=5;arrival.destinationY=6;auto random=*roam.services;originalFigureRandomNext(random);
            need(originalFigureRoamTargetTurn(arrival,roam)&&arrival.direction==2&&arrival.roamCountdown==5&&
                roam.services->randomFirst==random.randomFirst&&roam.services->randomSecond==random.randomSecond,
                "roam turn target uses minimum category5 score and one persisted RNG draw when its minimum is unique");
            auto bandit=priest;bandit.type=17;
            roam.services->serviceGrid.assign(51984,7u<<12);roam.services->serviceGrid[9999]=7u<<15;
            need(originalFigureRoamTargetTurn(bandit,roam)&&bandit.direction==6,
                 "a bandit at its first intersection selects the minimum in service category four");
            auto thief=priest;thief.type=16;auto beggar=thief;beggar.type=14;
            auto matching=roam;
            need(originalFigureRoamTargetTurn(thief,roam)&&originalFigureRoamTargetTurn(beggar,matching)&&
                 thief.direction==beggar.direction&&thief.roamTurn==beggar.roamTurn&&
                 roam.services->randomFirst==matching.services->randomFirst&&roam.services->randomSecond==matching.services->randomSecond,
                 "thief and beggar share the negative-category bearing and random draws");}
        context.terrain[9772]=0xc0;context.services->serviceGrid[9772]=7u<<6;
        context.services->serviceGrid[9999]=7u;context.services->serviceGrid[10228]=0;
        const auto watchRoads=originalFigureRoamRoads(watch,context),herbRoads=originalFigureRoamRoads(herbalist,context);
        need(watchRoads&&herbRoads&&!watchRoads->at(0)&&watchRoads->at(6)&&!herbRoads->at(6)&&herbRoads->at(0),
            "three-exit road filtering reads the walker's cited service category rather than universal entertainment bits");
        context.terrain[9772]=0xc8;context.buildingOwners[9772]=8;
        {auto blocked=context;blocked.buildings->at(8).type=126;auto tax=herbalist;tax.type=27;
            const auto exits=originalFigureRoamRoads(tax,blocked);
            need(exits&&!exits->at(0),"tax officer excludes a roadblock from roaming exits");}
        const auto builtRoad=originalFigureRoamRoads(herbalist,context);
        need(builtRoad&&builtRoad->at(0),"ordinary building road bit survives4B9590 before service-category filtering");
        std::vector<uint8_t> payload(28+152+12107+1461);const size_t size=28+152+12107;
        payload[0]=7;payload[12107+152]=6;payload[38]=0xfe;payload[39]=payload[40]=payload[41]=255;payload[11271]=73;
        const auto population=originalFigureSavedPopulation(payload,size);
        need(population&&population->total==-2&&population->peak==73,"population7 uses complete12107-byte extent and literal38/11271 wire inputs");
        payload[0]=6;need(!originalFigureSavedPopulation(payload,size),"population version6 cannot inherit the version7 extent");
        payload[0]=7;payload.resize(2100000);payload[size-176]=9;payload[9904+10]=0xfe;payload[9904+11]=255;
        payload[1985968+196]=1;
        const auto crops=originalFigureSavedCropServices(payload,0,size);
        need(original_save19::buildingDisabled==1985968&&crops&&crops->month==9&&crops->unavailable[5]==-2&&crops->disabled[196]==1,
            "SAV19 crop inputs follow independent literal wire9904,monthS-176 and disableT+1985968");
        auto truncated=payload;truncated.resize(1985968+268);need(!originalFigureSavedCropServices(truncated,0,size),
            "truncated final disable-table byte withholds every crop input");
        std::string model="HOUSE MODS\n";
        const auto row=[](int capacity){std::string s="row,{,";for(unsigned n=0;n<24;++n)s+=std::to_string(n==17?capacity:0)+",";return s+"\n";};
        for(unsigned n=0;n<5;++n)model+=row(0);model+="ALL HOUSES\n";for(unsigned n=0;n<15;++n)model+=row(int(n)+7);
        need(originalFigureHouseCapacities(model)->at(4)==11,"house capacity parser reads eighteenth column and sequential model row");
        auto changed=model;changed.replace(changed.find("row,{,"),row(0).size(),row(1));
        need(!originalFigureHouseCapacities(changed),"difficulty-dependent house capacity refuses without fitting a difficulty");
        need(originalFigureHouseModelColumn(model,15)->at(4)==0&&!originalFigureHouseModelColumn(model,24),
            "watch risk floor reads sixteenth model column with bounded indices");
        // Independently authored ten empty goal lists, Flood1 and Festival4.
        // The active festival names9, starts one phase ago and lasts one.
        std::vector<uint8_t> festivalBytes(1400000);
        const auto put16=[&](size_t p,unsigned v){festivalBytes[p]=uint8_t(v);festivalBytes[p+1]=uint8_t(v>>8);};
        const auto put32=[&](size_t p,uint32_t v){for(unsigned n=0;n<4;++n)festivalBytes[p+n]=uint8_t(v>>(8*n));};
        for(unsigned n=0;n<10;++n)put16(3355+6*n,1);
        put16(3415,1);const size_t festival=3415+2+17+51984;
        put16(festival,4);put16(festival+2,1);put32(festival+12,1);put32(festival+16,100);
        put32(festival+52,1);festivalBytes[festival+60]=1;put32(festival+62,9);
        const size_t t=100000,dateSize=200000;put32(t+1299324+4,0);put32(t+1299332,1);put32(dateSize-180,100);put32(dateSize-176,1);
        need(originalFigureSavedFestivalVenue(festivalBytes,t,dateSize)==9,"festival date equality remains active at the duration boundary");
        std::optional<bool> water;festivalBytes[festival+66]=1;put32(festival+67,3);put32(festival+71,4);
        need(originalFigureSavedFestivalVenue(festivalBytes,t,dateSize,&water)==9&&water==true,
            "Festival4 wire66/67/71 restores the enabled3/4 water override independently of venue qualification");
        festivalBytes[festival+60]=0;put32(festival+71,3);
        need(originalFigureSavedFestivalVenue(festivalBytes,t,dateSize,&water)==0&&water==false,
            "inactive Festival4 still restores water predicate and rejects the wrong subtype");festivalBytes[festival+60]=1;
        put32(t+1299332,2);need(originalFigureSavedFestivalVenue(festivalBytes,t,dateSize)==0,"expired active flag cannot select festival entertainment branch");
        put16(festival,3);need(!originalFigureSavedFestivalVenue(festivalBytes,t,dateSize),"unknown festival layout withholds venue and service traversal");
    }
    auto elapsed=composeOriginalBuildingScene(terrain,buildings,archive);installOriginalFigureOverlays(elapsed,terrain,figures,refs,1);
    need(elapsed.figurePlaced==0&&elapsed.figureUnsupported==1,"nonzero caller tick refuses unproved simulation phase");
    auto withheld=scene;OriginalFigureOrderedPass incomplete;
    installOriginalFigureOverlays(withheld,terrain,figures,refs,0,OriginalFigureRenderSource::PostLoadK1,&buildings,&incomplete);
    need(!withheld.figurePostLoadK1,"incomplete ordered context cannot label an existing snapshot as post-load k1");
    AppMapSurface absentRoot(ResourceRoot{});
    need(!absentRoot.selectSavedBuildings(terrain,buildings,nullptr,0,&figures,OriginalFigureRenderSource::PostLoadK1),
        "App refuses explicit k1 without a complete ordered pass before reading archives");
    for(unsigned type:{11u,13u,19u,20u,21u,22u,23u,26u,28u,29u,30u,35u,36u,39u,40u,45u,47u,76u}){
        for(unsigned d=0;d<8;++d){auto p=figures;p.live[0].type=type;p.live[0].direction=d;p.live[0].progress=0;
            auto composed=composeOriginalBuildingScene(terrain,buildings,archive);installOriginalFigureOverlays(composed,terrain,p,refs);
            need(composed.figurePlaced==1&&composed.overlays[0].physicalId==1,"all bound types/directions retain saved image at tick0");
        }
    }
    std::filesystem::remove(file);std::filesystem::remove(work);
}
void corpus(){
    const char* env=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!env||!*env){std::cout<<"{\"skipped\":true,\"reason\":\"EMPEROR_GAMEDATA_ROOT unset or empty\"}\n";return;}
    const auto root=ResourceRoot::fromAbsolute(env);const auto catalog=enumerateOriginalMapSources(root);need(catalog.complete,"complete source catalog");
    std::vector<uint8_t> modelBytes;need(detail::readFile(root.resolve("Model/EmperorFigureModels.txt"),100000,modelBytes),"read supplied figure model without library environment access");
    const auto modelSpeeds=originalFigureModelSpeeds(std::string(modelBytes.begin(),modelBytes.end()));
    const auto models=originalFigureModels(std::string(modelBytes.begin(),modelBytes.end()));
    std::vector<uint8_t> buildingModel;need(detail::readFile(root.resolve("Model/EmperorBuildingModels.txt"),1048576,buildingModel),"read supplied house capacity model");
    const auto capacities=originalFigureHouseCapacities(std::string(buildingModel.begin(),buildingModel.end()));
    need(capacities&&capacities->at(4)==41,"same supplied model capacity is derived from all five difficulty rows");
    need(models&&models->at(11)[2]==0&&models->at(11)[5]==0&&models->at(40)[6]==5,"same complete model gives worker zero attacks and Hunter range");
    need(modelSpeeds&&modelSpeeds->at(76)==11,"complete supplied model publishes Pheasant speed11");
    AppMapSurface app(root);size_t sources=0,slots=0,live=0,placed=0,hidden=0,zero=0,unsupported=0,decoded=0,failures=0;
    std::set<unsigned> types,boundTypes;std::map<unsigned,size_t> blocked;size_t focused=0,placedDecoded=0;
    struct Score {size_t matched=0,total=0,selected=0;std::map<std::string,size_t> mismatch;};
    Score score,hiddenScore,cargoScore;size_t cargoNonzero=0,cargoNonzeroMatched=0;
    size_t zeroResolved=0,zeroBlocked=0,firstTickSelected=0,firstTickBlocked=0;std::map<unsigned,size_t> zeroTypes;
    size_t postLoadComputed=0,postLoadBlocked=0,postLoadChanged=0,postLoadOracleMatched=0;
    size_t postLoadPrimaryChanged=0,postLoadSecondaryChanged=0;std::map<unsigned,size_t> postLoadBlockedTypes;
    size_t postLoadSelected=0,postLoadDecoded=0,updateComputed=0,updateDecoded=0,updateConsistent=0,updateCargoDecoded=0;
    std::map<unsigned,size_t> updateCrossedTypes;
    std::map<unsigned,size_t> updateBlockedTypes,updateComputedTypes;std::map<std::string,size_t> updateBlockers;
    std::set<std::pair<size_t,size_t>> refusedSlots;
    size_t orderedComputed=0,orderedPrefix=0,orderedDecoded=0,orderedConsistent=0,orderedComplete=0,servicesParsed=0,routesValidated=0,orderedCargoDecoded=0;
    std::map<unsigned,size_t> orderedComputedTypes,orderedBlockedTypes;std::map<std::string,size_t> orderedBlockers;
    std::array<size_t,6> individualBySource{},orderedBySource{},prefixBySource{};
    size_t k1Placed=0,k1Decoded=0,k1Hidden=0,k1Unsupported=0,k1Removed=0,k1Overlays=0,k1Animation=0,k1Objects=0;
    struct TimelineScore {size_t pools=0,computed=0,outcomes=0,allocated=0,placed=0,decoded=0,consistent=0,primary=0,animation=0,animationCandidates=0,animationAdvanced=0,animationChanged=0,reselected=0,prefixReselected=0;
        std::map<std::string,size_t> refusals;};
    std::map<std::pair<bool,bool>,std::map<unsigned,TimelineScore>> timelineScores;
    struct CombinedScore {size_t pools=0,figures=0,allocated=0,buildings=0,placed=0,components=0,consistent=0,frames=0,reselected=0;
        size_t buildingTotal=0,figureTotal=0;
        size_t attemptedAllocations=0,buildingAllocations=0,installedBuildingAllocations=0,uniqueAllocations=0;
        size_t created=0,destroyed=0,hidden=0,removed=0,unsupported=0,zero=0;
        std::map<std::string,size_t> figureRefusals,buildingRefusals,poolRefusals;};
    std::map<unsigned,CombinedScore> combinedScores;
    std::map<std::pair<unsigned,unsigned>,Score> byAction,hiddenAction;std::set<unsigned> selectors;
    for(const auto& source:catalog.sources){if(source.kind!=OriginalMapSourceKind::SaveFile)continue;
        const auto save=loadOriginalSave(root.resolve(source.relativePath));need(save.readStable&&save.layers.figures.has_value(),"same-source stable figure profile");
        const auto& figures=*save.layers.figures;
        const auto imageState=originalFigureImageState(figures);
        auto decoys=figures;for(auto& f:decoys.live){f.image=UINT32_MAX;f.secondaryImage=UINT32_MAX;}
        for(auto& f:decoys.slots){f.image=UINT32_MAX;f.secondaryImage=UINT32_MAX;}
        const auto decoyState=originalFigureImageState(decoys);
        auto updateContext=originalFigureUpdateContext(figures),decoyUpdateContext=originalFigureUpdateContext(decoys);
        need(updateContext&&decoyUpdateContext,"complete same-source saved context available for per-type virtual updates");
        updateContext->modelSpeeds=decoyUpdateContext->modelSpeeds=*modelSpeeds;
        updateContext->models=decoyUpdateContext->models=*models;
        updateContext->terrain=decoyUpdateContext->terrain=save.terrain.flags;
        updateContext->cropBase=decoyUpdateContext->cropBase=((228-save.terrain.activeSide)/2)*229;
        need(figures.factionModels.has_value(),"complete following Goods1/Empire3/Grid15/child5 publishes faction models");
        std::vector<uint8_t> savedBytes;need(detail::readFile(root.resolve(source.relativePath),4u*1024u*1024u,savedBytes),"read original container for following-layout refusal checks");
        const auto payload=decodeOriginalMapContainer(savedBytes).payload;
        const auto difficulty=originalFigureSavedDifficulty(payload,save.sizeOffset);
        need(difficulty&&*difficulty==detail::u32(payload.data()+save.sizeOffset+1452),"saved difficulty follows complete Scenario6 and5312D9 byte before5312E7");
        const auto sourceModels=originalFigureModels(std::string(modelBytes.begin(),modelBytes.end()),difficulty);
        need(bool(sourceModels),"saved difficulty supplies scaled combat models without a default");
        updateContext->models=decoyUpdateContext->models=*sourceModels;
        auto services=originalFigureSavedServices(payload,save.terrainOffset);
        const auto population=originalFigureSavedPopulation(payload,save.sizeOffset);
        std::optional<bool> waterOverride;const auto festival=originalFigureSavedFestivalVenue(payload,save.terrainOffset,save.sizeOffset,&waterOverride);
        need(population&&festival&&services&&services->serviceGrid.size()==51984,"six sources frame population7, Festival4 venue and the complete service grid");
        constexpr std::array<int32_t,6> totals{0,572,993,28,0,28},peaks{0,1070,997,28,0,28};
        need(population->total==totals[sources]&&population->peak==peaks[sources]&&
            services->serviceGrid.front()==detail::u32(payload.data()+save.terrainOffset+1563037)&&
            services->serviceGrid.back()==detail::u32(payload.data()+save.terrainOffset+1770969),
            "all6 source population totals/peaks and service-grid endpoints agree with independent literal reads");
        services->population=population;
        updateContext->houseCapacities=decoyUpdateContext->houseCapacities=*capacities;
        const auto buildingText=std::string(buildingModel.begin(),buildingModel.end());
        const auto watchFloors=originalFigureHouseModelColumn(buildingText,15);const auto watchReduction=originalFigureWatchtowerReduction(buildingText);
        need(watchFloors&&watchReduction,"same model frames watchtower reduction and house risk floors");
        updateContext->houseWatchFloors=decoyUpdateContext->houseWatchFloors=*watchFloors;
        for(unsigned col=9;col<=13;++col){const auto values=originalFigureHouseModelColumn(buildingText,col);need(bool(values),"same complete model supplies Market demand columns");
            updateContext->houseMarketModels[col]=decoyUpdateContext->houseMarketModels[col]=*values;}
        updateContext->watchtowerReduction=decoyUpdateContext->watchtowerReduction=watchReduction;
        updateContext->elevation=decoyUpdateContext->elevation=save.layers.ground->state.gBEBF3A;
        updateContext->randomByte=decoyUpdateContext->randomByte=save.layers.ground->state.randomByte;
        updateContext->crtRandom=decoyUpdateContext->crtRandom=1; //Explicit reproducible test input;wall-clock seeded,not in SAV.
        need(waterOverride.has_value(),"complete Festival4 carries the saved Well override predicate");
        updateContext->waterOverride=decoyUpdateContext->waterOverride=waterOverride;
        updateContext->watchMaximum=decoyUpdateContext->watchMaximum=0; //declared fresh-process premise, not SAV state.
        updateContext->inspectorReduction=decoyUpdateContext->inspectorReduction=originalFigureWatchtowerReduction(buildingText,124);
        updateContext->inspectorMaximum=decoyUpdateContext->inspectorMaximum=std::array<int32_t,2>{0,0};
        updateContext->crops=decoyUpdateContext->crops=originalFigureSavedCropServices(payload,save.terrainOffset,save.sizeOffset);
        auto goods=originalFigureSavedGoodsServices(payload,figures.end,save.sizeOffset,save.terrainOffset);
        need(bool(goods),"same SAV19 frames Goods1 storage policy and Population7 accounting inputs");
        goods->storageSearch=std::array<uint8_t,36>{};goods->industrySearch=std::array<uint8_t,36>{}; //explicit fresh-process premises.
        updateContext->goods=decoyUpdateContext->goods=goods;
        need(goods->godGate==detail::u32(payload.data()+save.sizeOffset-28+704),
            "six originals restore Scenario6+2C0 from the independently framed wire704 serializer request");
        const auto requiredEmployment=parseOriginalBuildingEmployment(buildingText);need(bool(requiredEmployment),"complete model supplies goods candidate employment");
        updateContext->buildingEmployment=decoyUpdateContext->buildingEmployment=*requiredEmployment;
        need(updateContext->crops.has_value(),"same SAV19 frames month, population resource availability and269 disable bytes");
        updateContext->activeSide=decoyUpdateContext->activeSide=save.terrain.activeSide;
        updateContext->festivalVenue=decoyUpdateContext->festivalVenue=festival;
        updateContext->buildingOwners=decoyUpdateContext->buildingOwners=save.layers.ground->owner;
        for(auto value:save.layers.mapperObjects){updateContext->feature.push_back(uint8_t(value));decoyUpdateContext->feature.push_back(uint8_t(value));}
        need(services.has_value(),"same SAV19 contains complete route storage and persisted RNG state");++servicesParsed;
        need(figures.savedView==detail::u32(payload.data()+save.terrainOffset+1299324)&&figures.savedView==0&&
             services->randomFirst==detail::u32(payload.data()+save.terrainOffset+1299340)&&
             services->randomSecond==detail::u32(payload.data()+save.terrainOffset+1299344),
              "figure view and both RNG words independently equal corrected post-record read sites");
        need(services->fireCount&&*services->fireCount==0&&detail::u32(payload.data()+save.terrainOffset+1363850)==0,
            "same-source framed SAV19 restores C82F28 at the independently cited literal T+1363850");
        need(services->criminalCount&&uint32_t(*services->criminalCount)==detail::u32(payload.data()+save.terrainOffset+1391642),
            "all six saved criminal counts equal independent literal T+1391642 reads");
        need(services->allocationSerial&&*services->allocationSerial==detail::u32(payload.data()+save.terrainOffset+1363858),
            "all six saved allocation serials equal independent literal531580 T+1363858 reads");
        const size_t populationAt=save.sizeOffset-12287;
        need(goods->policies.size()==detail::u32(payload.data()+figures.end+2)&&
            goods->policies.at(0).accept[25]==payload.at(figures.end+6+12+25)&&
            goods->policies.at(0).limit[25]==detail::i16(payload.data()+figures.end+6+54+50)&&
            goods->warehouse[25]==detail::u32(payload.data()+populationAt+10866+100)&&
            goods->trade7[25]==detail::u32(payload.data()+populationAt+10578+100)&&
            goods->trade5[25]==detail::u32(payload.data()+populationAt+10722+100)&&
            goods->unavailable[25]==detail::u32(payload.data()+populationAt+10034+100),
            "six original Goods1 policies and Population7 resource25 arrays match independently framed literal reads");
        std::cout<<"{\"saved_fire_source\":"<<sources+1<<",\"terrain_relative_offset\":1363850,\"fire_count\":"<<*services->fireCount<<"}\n";
        const auto spawn=originalFigureSpawnServices(payload,save.sizeOffset);
        need(spawn.has_value(),"same scenario6 supplies four type76 spawn coordinates and validated crop");
        updateContext->entertainmentAvailable=decoyUpdateContext->entertainmentAvailable=spawn->entertainmentAvailable;
        const auto passability=originalFigurePheasantPassability(save.terrain,save.layers.mapperStone,save.buildings,*spawn);
        updateContext->services=decoyUpdateContext->services=*services;
        updateContext->passability=decoyUpdateContext->passability=passability;
        const auto hunterLinks=originalFigureHunterLinks(payload,save.buildings);
        need(hunterLinks.has_value(),"same-source Hunter common5 and embedded data1 frame linked-building validation");
        updateContext->hunterLinks=decoyUpdateContext->hunterLinks=hunterLinks;
        const auto buildingLinks=originalFigureBuildingLinks(payload,save.buildings);
        need(buildingLinks.has_value(),"same-source framed building common5 provides worker/home validity");
        int64_t loadPopulation=0;for(const auto& entry:*buildingLinks){const auto& h=entry.second;
            if(h.type>=2&&h.type<18&&h.alive&&h.alive!=2&&h.alive!=5&&h.alive!=6&&h.accepting)loadPopulation+=h.residents;}
        constexpr std::array<int32_t,6> loadedTotals{0,572,997,28,0,28};
        need(loadPopulation==loadedTotals[sources],"post-read533E71->517CC0/517DE0 house recount validates all6 sources including993->997");
        updateContext->buildings=decoyUpdateContext->buildings=buildingLinks;
        // 4B38C0 -> 490700 inspects a stall through its saved Market parent.
        // Supply the same framed Stall1 parent links as the combined city path.
        const auto buildingInputs=originalBuildingUpdateInputs(payload,save.buildings);
        need(bool(buildingInputs),"same-source framed building inputs provide stall parent links");
        for(const auto& entry:*buildingInputs){const auto& link=buildingLinks->at(entry.first);
            if(entry.second.parentSlot&&originalFigureUsesStallParent(link.type))
                updateContext->stallParents[entry.first]=decoyUpdateContext->stallParents[entry.first]=*entry.second.parentSlot;}
        need(originalFigurePopulationAfterLoad(*updateContext->services,*buildingLinks)&&
            originalFigurePopulationAfterLoad(*decoyUpdateContext->services,*buildingLinks),"individual context uses post-load population recount before any worker update");
        const auto roadMasks=originalFigureRoadMovementMasks(save.terrain,save.buildings);
        if(roadMasks)updateContext->movementMasks=decoyUpdateContext->movementMasks=*roadMasks;
        for(const auto& f:figures.live)if(f.route>0){need(size_t(f.route)<services->routeOwners.size()&&services->routeOwners[f.route]==int(f.slot)&&
            f.routeLength>=0&&f.routeLength<=500&&f.routeCursor>=0&&f.routeCursor<=f.routeLength,
            "serialized positive route has reciprocal live owner and bounded saved cursor/length");++routesValidated;}
        need(!originalFigureFactionModels(payload,figures.end,figures.end)&&
            !originalFigureFactionModels(payload,figures.end,figures.end+6),"truncated following Goods/Empire cannot publish default faction models");
        need(figures.status==OriginalFigureStatus::Complete&&figures.parsed==figures.declared,"complete serialized figure list");
        ++sources;slots+=figures.declared;live+=figures.live.size();for(const auto& t:figures.liveTypes)types.insert(t.first);
        need(app.selectSavedBuildings(save.terrain,save.buildings,save.layers.ground?&*save.layers.ground:nullptr,0,&figures),"App installs saved figures");
        OriginalMapCamera camera;camera.width=800;camera.height=800;camera.centerX=save.terrain.activeSide/2;camera.centerY=camera.centerX;camera.outlines=false;
        const auto view=app.renderSavedBuildings(camera);need(view.image.valid()&&view.overlayInvalid==0&&view.overlayDecodeFailures==0,"original figure images decode with generic overlay layer");
        placed+=view.figurePlaced;hidden+=view.figureHidden;zero+=view.figureZeroImage;unsupported+=view.figureUnsupported;decoded+=view.figureDecoded;failures+=view.overlayDecodeFailures;
        need(view.figureLive==figures.live.size()&&view.figureLive==view.figurePlaced+view.figureHidden+view.figureZeroImage+view.figureUnsupported,"all live figure outcomes accounted");
        // Recompose explicitly for type and blockage denominators, independent of App cache.
        auto scene=composeOriginalBuildingScene(save.terrain,save.buildings,loadSG3(root.resolve("DATA/China_General.sg3")));
        std::map<uint32_t,SG3Archive> archives;std::map<uint32_t,const SG3Archive*> refs;
        for(unsigned slot:{14u,17u,38u,39u,40u}){archives.emplace(slot,loadSG3(root.resolve(std::string("DATA/")+originalFigureArchiveName(slot))));refs[slot]=&archives.at(slot);}
        const auto postLoad=originalFigurePostLoadStep(figures,refs),postLoadDecoys=originalFigurePostLoadStep(decoys,refs);
        need(postLoad.accepted&&postLoad.figures.size()==figures.live.size()&&
            postLoad.computed+postLoad.blocked==figures.live.size(),"post-load step partitions every original live occurrence");
        postLoadComputed+=postLoad.computed;postLoadBlocked+=postLoad.blocked;
        const auto decodeWord=[&](uint32_t word){auto name=std::filesystem::path(originalFigureArchiveName(word>>14));name.replace_extension(".555");
            return decodeSG3Sprite(archives.at(word>>14),word&0x3fff,root.resolve("DATA/"+name.string())).image.valid();};
        const auto general=loadSG3(root.resolve("DATA/China_General.sg3"));
        const auto employment=parseOriginalBuildingEmployment(std::string(buildingModel.begin(),buildingModel.end()));
        need(bool(employment),"complete employment model supplies timeline building gates");
        const auto groundArchive=loadSG3(root.resolve("DATA/China_Terrain.sg3")),elevationArchive=loadSG3(root.resolve("DATA/China_Elevation.sg3"));
        auto timelineScene=composeOriginalSavedGroundScene(save.terrain,save.buildings,*save.layers.ground,general,groundArchive,elevationArchive,0,&*employment);
        const auto fullPassability=originalSceneMovementPassability(timelineScene,save.buildings,*save.layers.ground,*spawn);
        const auto* timelinePassability=fullPassability?&*fullPassability:passability?&*passability:nullptr;
        const auto timelineMasks=fullPassability?fullPassability->cells:roadMasks?*roadMasks:std::vector<uint16_t>{};
        if(fullPassability){updateContext->passability=decoyUpdateContext->passability=*fullPassability;
            updateContext->movementMasks=decoyUpdateContext->movementMasks=timelineMasks;}
        const auto ordered=originalFigureOrderedFirstPass(figures,refs,save.terrain.flags,*modelSpeeds,&*services,timelinePassability,&*hunterLinks,&*buildingLinks,*sourceModels,spawn->cropBase,timelineMasks,&*updateContext),
            orderedDecoys=originalFigureOrderedFirstPass(decoys,refs,save.terrain.flags,*modelSpeeds,&*services,timelinePassability,&*hunterLinks,&*buildingLinks,*sourceModels,spawn->cropBase,timelineMasks,&*decoyUpdateContext);
        need(ordered.accepted&&ordered.figures.size()==figures.live.size()&&ordered.computed+ordered.blocked==figures.live.size()&&
            ordered.computed==orderedDecoys.computed,"ordered pass partitions complete same-source live pool independent of saved images");
        orderedComputed+=ordered.computed;orderedPrefix+=ordered.prefixComputed;orderedComplete+=ordered.complete;
        orderedBySource.at(sources-1)=ordered.computed;prefixBySource.at(sources-1)=ordered.prefixComputed;
        std::cout<<"{\"ordered_source\":"<<sources<<",\"complete\":"<<(ordered.complete?"true":"false")<<",\"computed\":"<<ordered.computed<<",\"prefix\":"<<ordered.prefixComputed<<",\"live\":"<<figures.live.size()<<",\"first_blocked_slot\":"<<ordered.firstBlockedSlot;
        if(ordered.firstBlockedSlot)std::cout<<",\"first_blocker\":\""<<originalFigureUpdateStatusName(ordered.figures.at(ordered.firstBlockedSlot).status)<<'"';
        std::cout<<"}\n";
        const auto initial=originalFigurePostLoadContext(figures,refs,save.terrain.flags,*modelSpeeds,&*services,timelinePassability,
            &*hunterLinks,&*buildingLinks,*sourceModels,spawn->cropBase,timelineMasks,&*updateContext);
        need(initial.complete&&initial.context.has_value(),"timeline initializes callbacks/population exactly once");
        if(combinedMode){
            auto seed=*initial.context;seed.soundEffectsEnabled=false;seed.buildingEditMode=false;seed.crtRandom.reset();
            auto city=originalCombinedSavedState(seed,save.buildings,payload,save.terrainOffset,save.sizeOffset,combinedTestProcess());
            need(city&&city->buildings.size()==save.buildings.footprints.size()+save.buildings.objectBuildings.size(),
                "combined same-source building pool includes every footprint and static object");
            std::vector<uint8_t> speechBytes;need(detail::readFile(root.resolve("EmperorText.eng"),8u*1024u*1024u,speechBytes),"combined bounded speech groups read");
            need(originalCombinedBindBuildingServices(*city,save.buildings,figures,payload,save.terrainOffset,save.sizeOffset,
                *save.layers.ground,timelineScene,general,groundArchive,std::string(buildingModel.begin(),buildingModel.end()),originalBuildingSpeechCounts(speechBytes)),
                "combined public building services bind complete same-source city inputs");
            for(unsigned n:combinedHorizons){
                std::vector<OriginalSceneTimelineFrame> frames;
                for(unsigned k=1;k<=n;++k){OriginalSceneTimelineFrame frame;frame.animationClock=37*k;
                    frame.admission.now=37*k;frame.admission.speed=80;frame.continueAfterPass={false};
                    for(const auto& p:timelineScene.placed)if(p.components.size()==1&&general.sprites[p.binding.physicalId-1].animationSpriteCount&&
                        originalBuildingAnimationEnabled(p.footprint,&*employment)==true)frame.buildingDraws.push_back(p.footprint.slot);
                    const unsigned origin=(228-save.terrain.activeSide)/2;
                    for(unsigned diagonal=0;diagonal<2*save.terrain.activeSide-1;++diagonal)
                        for(unsigned x=0;x<save.terrain.activeSide;++x)if(diagonal>=x&&diagonal-x<save.terrain.activeSide)
                            frame.figureDrawCells.push_back((origin+diagonal-x)*228+origin+x);
                    frames.push_back(std::move(frame));}
                const auto started=std::chrono::steady_clock::now();
                const auto result=originalSceneTimeline(seed,refs,timelineScene,general,&*employment,0,{},frames,&*city);
                const auto runtime=std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count();
                size_t sourcePlaced=0,sourceComponents=0,sourceConsistent=0,sourceFrames=0,sourceHidden=0,sourceRemoved=0,sourceZero=0;
                if(n==1){auto appFrames=frames;appFrames.front().combinedProcess=combinedTestProcess();
                    const bool selected=app.selectPostLoadTimeline(save,payload,appFrames,0,{});
                    if(!selected)std::cerr<<"combined App refusal "<<app.error()<<'\n';
                    need(selected,"App explicitly selects combined saved building and figure timeline");
                    const auto combinedView=app.renderSavedBuildings(camera);
                    need(combinedView.timelineCombined&&combinedView.timelineUpdates==1&&combinedView.figureDecoded>0&&
                        combinedView.overlayDecodeFailures==0&&combinedView.overlayInvalid==0,
                        "App combined view decodes its complete requested update");
                    appFrames.front().combinedProcess->cityClocks.reset();
                    need(!app.selectPostLoadTimeline(save,payload,appFrames,0,{})&&
                        app.error().find("city_clocks_529990_initial_values_required")!=std::string::npos,
                        "App refuses combined timeline without caller city clocks");}
                auto& total=combinedScores[n];total.figureTotal+=figures.live.size();total.buildingTotal+=city->buildings.size();
                total.attemptedAllocations+=result.figureAllocations;total.buildingAllocations+=result.buildingFigureAllocations;
                need(result.complete?result.updates==n:result.refusedUpdate==result.updates+1,
                    "combined requested horizon or exact refused update closes");
                const unsigned completeThrough[]={200,farmerWallClock?(combinedCrt?200u:177u):31u,200,combinedCrt?200u:84u,200,200};
                const char* refused[]={"",farmerWallClock?"crt_rand_state_required_wall_clock_seeded_not_in_sav_slot_1669_type_40_action_7":"farmer_wall_clock_766da0_required_slot_107_type_192","",
                    "crt_rand_state_required_wall_clock_seeded_not_in_sav_slot_1981_type_40_action_7","",""};
                need(sources<=6&&result.updates==std::min(n,completeThrough[sources-1])&&
                    result.complete==(n<=completeThrough[sources-1])&&result.refusal==(result.complete?"":refused[sources-1]),
                    "combined source horizons and first named refusals are locked independently");
                if(!result.complete){
                    need(!result.context&&!result.combinedState&&!result.lastPass.context,
                        "combined refusal withholds figure,building,clock and RNG prefix state");
                    ++total.poolRefusals[result.refusal];total.figureRefusals[result.refusal]+=figures.live.size()+result.figureAllocations;
                    total.buildingRefusals[result.refusal]+=city->buildings.size();
                    auto unchanged=timelineScene;
                    need(!installOriginalSceneTimeline(unchanged,save.terrain,figures,refs,save.buildings,general,result),
                        "combined refused requested horizon cannot install a successful prefix");
                }else{
                    need(result.lastUpdateOrder==std::vector<uint32_t>{0x4189b0,0x529990,0x5ef190,0x5eff20,0x4ac2b0,0x466e90,0x4e27e0,0x564b50}&&
                        result.combinedState&&result.combinedState->phase==(city->phase+n)%51&&result.buildingOutcomes==city->buildings.size()&&
                        result.context->goods->savedPhase==(city->phase+n)%51,
                        "combined completed order and shared post-scheduler phase match executable");
                    for(const auto& e:result.combinedState->buildings){const auto& b=e.second.state;const auto& link=result.context->buildings->at(e.first);
                        need(b.inputs.alive==link.alive&&b.building.type==link.type&&
                            (!originalBuildingIsHouse(link.type)||(b.inputs.residents==link.residents&&b.inputs.free==link.freeSlots)),
                            "combined retained building fields include same-update figure writes");}
                    ++total.pools;total.figures+=figures.live.size();total.allocated+=result.figureAllocations;
                    total.installedBuildingAllocations+=result.buildingFigureAllocations;total.uniqueAllocations+=result.context->allocatedSlots.size();
                    total.created+=result.createdBuildings;total.destroyed+=result.destroyedBuildings;
                    total.buildings+=result.buildingOutcomes;total.reselected+=result.buildingImageReselections;
                    auto installed=timelineScene;
                    need(installOriginalSceneTimeline(installed,save.terrain,figures,refs,save.buildings,general,result,&groundArchive)&&installed.timelineCombined,
                        "combined completed scene installs atomically with explicit mode");
                    if((n==100&&sources==4)||(n==200&&sources==3)){auto appFrames=frames;appFrames.front().combinedProcess=combinedTestProcess();
                        const bool selected=app.selectPostLoadTimeline(save,payload,appFrames,0,{});
                        if(!selected)std::cerr<<"combined N"<<n<<" App refusal "<<app.error()<<'\n';
                        need(selected,"App installs combined disaster and supplier building selections at N100 and N200");
                        const auto rendered=app.renderSavedBuildings(camera);
                        need(rendered.timelineCombined&&rendered.timelineUpdates==n&&rendered.figurePlaced==installed.figurePlaced&&
                            rendered.overlayInvalid==0&&rendered.overlayDecodeFailures==0,"App extended combined scene decodes every selected component");}
                    for(const auto& p:installed.placed){const auto& state=result.combinedState->buildings.at(p.footprint.slot).state;
                        if(p.footprint.type==161){need(p.binding.tileset==3&&decodeSG3Sprite(groundArchive,p.binding.physicalId-1,root.resolve("DATA/China_Terrain.555")).image.valid(),
                            "combined created ruin footprint places and decodes through terrain612");continue;}
                        const auto components=bindOriginalBuildingComponents(state.building,"DATA/China_General.sg3",general,&save.buildings);
                        bool stamped=components&&components->size()==p.components.size();
                        if(components)for(const auto& component:*components)for(unsigned y=0;y<component.side;++y)for(unsigned x=0;x<component.side;++x){
                            const size_t cell=*result.context->cropBase+(p.footprint.y+component.y+y)*228+p.footprint.x+component.x+x;
                            stamped=stamped&&installed.surface.image.at(cell)==((component.binding.tileset<<14)|(component.binding.physicalId-201));}
                        need(stamped,"combined installed building selection stamps the complete cited component footprint");}
                    total.placed+=installed.figurePlaced;
                    sourcePlaced=installed.figurePlaced;sourceHidden=installed.figureHidden;sourceRemoved=installed.figureRemoved;sourceZero=installed.figureZeroImage;
                    total.hidden+=installed.figureHidden;total.removed+=installed.figureRemoved;total.unsupported+=installed.figureUnsupported;total.zero+=installed.figureZeroImage;
                    need(installed.figureUnsupported==0,"combined every surviving nonzero visible figure places without refusal");
                    need(installed.figurePlaced+installed.figureHidden+installed.figureRemoved+installed.figureUnsupported+installed.figureZeroImage==figures.live.size()+result.figureAllocations,
                        "combined figure allocations including reused FIFO slots close every installed outcome");
                    if(result.createdBuildings){const auto& c=*result.combinedState->buildingContext;
                        for(const auto& b:c.disasters->createdBuildings){const auto cell=b.imageInputs->gridIndex;
                            need(result.context->buildingOwners.at(cell)==b.slot&&result.context->passability->cells.at(cell)==0x4000&&
                                installed.surface.image.at(cell)==c.disasters->ruinImageBase+(result.context->randomByte.at(cell)&7)&&installed.surface.draw.at(cell)==0x40,
                                "combined dry ruins publish reciprocal ownership movement image and draw stamp");}}
                    const auto imageState=originalFigureUpdateImageState(*result.context);
                    for(const auto& e:result.context->figures){const auto& f=e.second;if(!f.alive)continue;
                        if(!f.image){need(result.context->allocatedSlots.count(f.slot)&&f.age==0&&f.secondaryImage==0&&
                            !result.context->primaryImageInputs.count(f.slot),
                            "combined lower FIFO allocation remains undrawn until its next ascending pool visit");continue;}
                        const auto selected=figureImage(result.context->primaryImageInputs.at(f.slot),refs,save.terrain.flags.at(f.cell),figures.savedView,
                            save.buildings.slotTypes.at(size_t(f.owner)),&imageState);
                        need(selected.status==OriginalFigureImageStatus::Selected&&selected.image==f.image,
                             "combined surviving primary agrees with independent selector");++total.consistent;++sourceConsistent;}
                    for(const auto& overlay:installed.overlays){if(overlay.mode==4){
                            need(decodeWord((overlay.tileset<<14)+overlay.physicalId-1),"combined installed primary and cargo components decode");++total.components;++sourceComponents;}
                        if(overlay.mode==3){need(decodeSG3Sprite(general,overlay.physicalId-1,root.resolve("DATA/China_General.555")).image.valid(),
                            "combined installed building frame decodes");++total.frames;++sourceFrames;}}
                }
                std::cout<<"{\"combined_source\":"<<sources<<",\"N\":"<<n<<",\"complete\":"<<(result.complete?"true":"false")
                <<",\"runtime_seconds\":"<<runtime<<",\"completed_updates\":"<<result.updates<<",\"refused_update\":"<<result.refusedUpdate<<",\"initial_phase\":"<<city->phase
                    <<",\"refusal\":\""<<result.refusal<<"\",\"building_total\":"<<city->buildings.size()<<",\"figure_total\":"<<figures.live.size()
                    <<",\"installed_allocations\":"<<(result.complete?result.figureAllocations:0)<<",\"attempted_allocations\":"<<result.figureAllocations
                    <<",\"building_created_figures\":"<<result.buildingFigureAllocations<<",\"created_buildings\":"<<result.createdBuildings<<",\"destroyed_buildings\":"<<result.destroyedBuildings
                    <<",\"placed\":"<<sourcePlaced<<",\"components\":"<<sourceComponents<<",\"consistent\":"<<sourceConsistent<<",\"frames\":"<<sourceFrames
                    <<",\"reselections\":"<<(result.complete?result.buildingImageReselections:0)<<",\"hidden\":"<<sourceHidden<<",\"removed\":"<<sourceRemoved<<",\"zero\":"<<sourceZero<<"}\n";
            }
            continue;
        }
        std::map<std::pair<bool,bool>,OriginalSceneTimeline> checkpoints;
        std::map<std::pair<bool,bool>,double> checkpointRuntime;
        for(bool suppliedCrt:{false,true})for(unsigned n:timelineHorizons)for(bool audio:timelineAudio){
            const auto key=std::make_pair(audio,suppliedCrt);const auto previous=checkpoints.find(key);
            const unsigned completed=previous!=checkpoints.end()&&previous->second.complete?previous->second.updates:0;
            const bool reusableFailure=previous!=checkpoints.end()&&!previous->second.complete;
            std::vector<OriginalSceneTimelineFrame> frames;
            for(unsigned k=completed+1;!reusableFailure&&k<=n;++k){OriginalSceneTimelineFrame frame;frame.animationClock=37*k;
                frame.admission.now=37*k;frame.admission.speed=80;frame.continueAfterPass={false};
                for(const auto& p:timelineScene.placed)if(p.components.size()==1&&general.sprites[p.binding.physicalId-1].animationSpriteCount&&
                    originalBuildingAnimationEnabled(p.footprint,&*employment)==true)frame.buildingDraws.push_back(p.footprint.slot);
                frames.push_back(frame);}
            // Full active-crop draw premise, including empty cells which an
            // admitted movement may populate. Original view0 scan order.
            const unsigned origin=(228-save.terrain.activeSide)/2;
            for(auto& frame:frames)for(unsigned diagonal=0;diagonal<2*save.terrain.activeSide-1;++diagonal)
                for(unsigned x=0;x<save.terrain.activeSide;++x)if(diagonal>=x&&diagonal-x<save.terrain.activeSide)
                    frame.figureDrawCells.push_back((origin+diagonal-x)*228+origin+x);
            if(sources==2&&n==1&&!audio&&!suppliedCrt){
                std::vector<OriginalSceneTimelineFrame> appFrames(9,frames.front());
                for(unsigned k=1;k<=appFrames.size();++k)appFrames[k-1].admission.now=appFrames[k-1].animationClock=37*k;
                const bool selected=app.selectPostLoadTimeline(save,payload,appFrames,0,{});
                if(!selected)std::cerr<<"source 2 App N9 refusal "<<app.error()<<'\n';
                need(selected&&app.renderSavedBuildings(camera).timelineUpdates==9,
                    "App post-load timeline supplies saved stall parents through the inspector visit at update9");}
            auto timelineInitial=*initial.context;timelineInitial.soundEffectsEnabled=audio;timelineInitial.buildingEditMode=false;
            if(suppliedCrt)timelineInitial.crtRandom=1;else timelineInitial.crtRandom.reset();
            auto checkpointScene=timelineScene;
            if(completed){timelineInitial=*previous->second.context;
                for(auto& p:checkpointScene.placed){const auto phase=previous->second.buildingPhases.find(p.footprint.slot);
                    if(phase!=previous->second.buildingPhases.end())p.footprint.animationInputs->phase=phase->second;}}
            const auto start=std::chrono::steady_clock::now();
            auto timeline=previous!=checkpoints.end()&&!previous->second.complete?previous->second:
                originalSceneTimeline(timelineInitial,refs,checkpointScene,general,&*employment,
                    completed?previous->second.admissionClock:0,completed?previous->second.animationClock:OriginalAnimationClock{},frames);
            if(completed){timeline.updates+=completed;if(timeline.refusedUpdate)timeline.refusedUpdate+=completed;
                timeline.frames+=previous->second.frames;timeline.buildingDraws+=previous->second.buildingDraws;
                timeline.buildingAdvances+=previous->second.buildingAdvances;timeline.buildingImageReselections+=previous->second.buildingImageReselections;
                timeline.preyDeaths+=previous->second.preyDeaths;timeline.preyCollections+=previous->second.preyCollections;
                for(const auto& storage:previous->second.buildingStorage)if(!timeline.buildingStorage.count(storage.first))timeline.buildingStorage.insert(storage);
                for(const auto& house:previous->second.buildingHouses)if(!timeline.buildingHouses.count(house.first))timeline.buildingHouses.insert(house);}
            checkpointRuntime[key]+=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
            const auto runtime=checkpointRuntime[key];checkpoints[key]=timeline;
            if(audio){const auto off=checkpoints.find({false,suppliedCrt});if(off!=checkpoints.end()&&off->second.updates==timeline.updates){
                need(off->second.complete==timeline.complete&&off->second.refusal==timeline.refusal&&
                    off->second.lastPass.crtRandomCalls==timeline.lastPass.crtRandomCalls&&off->second.preyDeaths==timeline.preyDeaths&&
                    off->second.preyCollections==timeline.preyCollections,"audio gate preserves pool completion,CRT calls and reached prey transitions");
                if(timeline.context&&off->second.context)need(timeline.context->crtRandom==off->second.context->crtRandom&&
                    timeline.context->services->randomFirst==off->second.context->services->randomFirst&&
                    timeline.context->services->randomSecond==off->second.context->services->randomSecond&&
                    timeline.context->services->allocationSerial==off->second.context->services->allocationSerial&&
                    timeline.context->services->routeOwners==off->second.context->services->routeOwners&&
                    timeline.context->services->directions==off->second.context->services->directions&&
                    timeline.context->freeSlots==off->second.context->freeSlots&&timeline.context->allocatedSlots==off->second.context->allocatedSlots&&
                    timeline.context->cellHeads==off->second.context->cellHeads&&timeline.buildingPhases==off->second.buildingPhases,
                    "audio on/off retain identical saved/CRT RNG,figure cell ordering and building phases");
                if(timeline.context&&off->second.context)for(const auto& e:timeline.context->figures){const auto& a=e.second;const auto& b=off->second.context->figures.at(e.first);
                    need(std::tie(a.type,a.alive,a.action,a.counter,a.frame,a.image,a.secondaryImage,a.x,a.y,a.cell,a.next,a.subX,a.subY,
                            a.direction,a.progress,a.route,a.routeCursor,a.routeLength,a.target,a.damage,a.attackerCount,a.attackers,a.owner,a.home,
                            a.destinationCell,a.destinationX,a.destinationY,a.linkedBuilding,a.herdTarget,a.herdDistance,a.threat,a.threatDistance,
                            a.idleCounter,a.cooldowns,a.flags120,a.age,a.routePhase,a.hidden,a.amount)==
                        std::tie(b.type,b.alive,b.action,b.counter,b.frame,b.image,b.secondaryImage,b.x,b.y,b.cell,b.next,b.subX,b.subY,
                            b.direction,b.progress,b.route,b.routeCursor,b.routeLength,b.target,b.damage,b.attackerCount,b.attackers,b.owner,b.home,
                            b.destinationCell,b.destinationX,b.destinationY,b.linkedBuilding,b.herdTarget,b.herdDistance,b.threat,b.threatDistance,
                            b.idleCounter,b.cooldowns,b.flags120,b.age,b.routePhase,b.hidden,b.amount),
                        "audio on/off preserve every pool slot's movement,combat,links,images and animation state");}}}
            // HYPOTHESIS(pheasant-herd-late-timeline): 0ec49bc matches 0x59F48D..496; the later hunter/pheasant sequence is unverified.
            const unsigned firstFailure[]={0,suppliedCrt?0u:178u,suppliedCrt?0u:525u,suppliedCrt?0u:85u,0,0};
            const size_t firstSlot[]={0,suppliedCrt?0u:1669u,suppliedCrt?0u:285u,suppliedCrt?0u:1981u,0,0};
            const unsigned expected=firstFailure[sources-1];
            auto& total=timelineScores[{audio,suppliedCrt}][n];total.animationCandidates+=timelineScene.animationEnabled;
            const size_t expectedReselections=sources==2?(n<19?0:n<27?1:suppliedCrt&&n>=196?3:2):
                sources==3?(n>=300?8:n<=27?0:n==50?3:5):sources==4&&suppliedCrt?(n>=1000?10:n>=500?7:0):0;
            need(timeline.buildingImageReselections==expectedReselections,
                "timeline warehouse delivery and withdrawal reselect existing components exactly in the completed prefix");
            std::set<size_t> outcomeSlots;for(const auto& f:figures.live)outcomeSlots.insert(f.slot);
            for(size_t slot:timeline.lastPass.allocatedSlots)outcomeSlots.insert(slot);
            if(n==200)need(timeline.preyDeaths==0&&timeline.preyCollections==0,"N200 prefix has no original prey death or collection");
            total.outcomes+=outcomeSlots.size();total.allocated+=timeline.lastPass.allocatedSlots.size();
            std::cout<<"{\"timeline_source\":"<<sources<<",\"sound_effects\":"<<(audio?"true":"false")<<",\"crt_seed\":\""<<(suppliedCrt?"explicit_1":"none")<<"\",\"requested_updates\":"<<n<<",\"complete\":"<<(timeline.complete?"true":"false")
                <<",\"completed_updates\":"<<timeline.updates<<",\"first_refused_update\":"<<timeline.refusedUpdate
                <<",\"first_refused_slot\":"<<timeline.lastPass.firstBlockedSlot<<",\"refusal\":\""<<timeline.refusal
                <<"\",\"building_image_reselections_in_completed_prefix\":"<<timeline.buildingImageReselections
                <<",\"outcome_total\":"<<outcomeSlots.size()<<",\"allocated_slots\":"<<timeline.lastPass.allocatedSlots.size()
                <<",\"prey_deaths_in_prefix\":"<<timeline.preyDeaths<<",\"prey_collections_in_prefix\":"<<timeline.preyCollections
                <<",\"crt_rand_calls_in_prefix\":"<<timeline.lastPass.crtRandomCalls<<",\"runtime_seconds\":"<<runtime<<"}\n";
            need(timeline.complete==(!expected||n<expected)&&timeline.updates==(expected&&n>=expected?expected-1:n)&&
                timeline.refusedUpdate==(expected&&n>=expected?expected:0)&&timeline.lastPass.firstBlockedSlot==(expected&&n>=expected?firstSlot[sources-1]:0),
                "six original timelines retain independently recorded first refusal boundaries and stop there");
            // HYPOTHESIS(pheasant-herd-late-timeline): 0ec49bc fixes 59F48D..496;
            // the old branch produced source3's three N500 draws and one collection.
            const size_t expectedCalls=!suppliedCrt?0:sources==2?(n>=1000?5:n>=500?3:n>=300?2:n>=178?1:0):
                sources==3?(n>=1000?4:0):sources==4?(n>=500?2:n>=85?1:0):0;
            need(timeline.lastPass.crtRandomCalls==expectedCalls&&timeline.lastPass.allocatedSlots.size()==expectedCalls,
                "timeline projectile allocations match expected CRT draws and retain distinct outcome identities");
            const size_t expectedPrey=!suppliedCrt?0:sources==2?(n>=1000?3:n>=500?2:n>=300?1:0):
                sources==3?(n>=1000?2:0):sources==4&&n>=500?1:0;
            if(n==200||n==300||n==500||n==1000)need(timeline.preyDeaths==expectedPrey&&timeline.preyCollections==expectedPrey,
                "scene prey death and collection counts match each source and requested horizon independently of audio gate");
            if(!timeline.complete){need(!timeline.context,"failed timeline publishes no context from an earlier completed update");
                total.prefixReselected+=timeline.buildingImageReselections;
                for(size_t slot:outcomeSlots){const auto found=timeline.lastPass.figures.find(slot);
                    ++total.refusals[found==timeline.lastPass.figures.end()?"prior_removed_outcome_withheld":originalFigureUpdateStatusName(found->second.status)];}
                auto unchanged=timelineScene;need(!installOriginalSceneTimeline(unchanged,save.terrain,figures,refs,save.buildings,general,timeline),
                    "refused timeline cannot install earlier frame as requested N");continue;}
            ++total.pools;total.computed+=outcomeSlots.size();
            if(n==200&&sources==3){const auto& cargo=timeline.context->figures.at(235);const auto& kiln=timeline.context->buildings->at(469);
                need(kiln.industryInput==400&&kiln.incomingFigures==0&&cargo.amount==0&&cargo.action==13,
                    "original retained100 cargo reaches Kiln469,credits stock300 to400,debits one reservation and returns home by N200");}
            if(n==200&&suppliedCrt&&(sources==2||sources==4)){
                const size_t prey=sources==2?1758:19;const auto& animal=timeline.context->figures.at(prey);
                need(animal.damage==3&&animal.alive==1&&animal.attackerCount==1&&
                    timeline.context->services->formationImpacts[size_t(animal.formation)].alert==6&&
                    !timeline.context->figures.at(1999).alive,
                    "original N200 impact preserves live prey with3 damage,attacker,formation alert and removed allocated projectile");
                if(sources==2)need(!timeline.context->figures.at(1702).alive&&
                    timeline.context->goods->trade7[25]==timelineInitial.goods->trade7[25]+100,
                    "original station return credits100 mode7 goods and removes type21 slot1702 before N200");}
            if(n>=300&&sources==3){const auto& mill=timeline.context->buildings->at(101);
                need(mill.incomingFigures==0&&mill.incomingAmount==0&&timeline.context->figures.at(278).amount==0,
                    "original Mill101 delivery clears original-cargo reservations and carrier278 cargo by N300");}
            total.reselected+=timeline.buildingImageReselections;
            total.animationAdvanced+=timeline.buildingAdvances;
            for(const auto& p:timelineScene.placed){const auto found=timeline.buildingPhases.find(p.footprint.slot);
                if(found!=timeline.buildingPhases.end())total.animationChanged+=found->second!=*p.footprint.animationInputs->phase;}
            auto installed=timelineScene;need(installOriginalSceneTimeline(installed,save.terrain,figures,refs,save.buildings,general,timeline),"complete timeline installs figure and building phases atomically");
            total.placed+=installed.figurePlaced;
            const auto finalImages=originalFigureUpdateImageState(*timeline.context);
            for(const auto& e:timeline.context->figures){const auto& u=e.second;if(!u.alive)continue;
                const auto selected=figureImage(timeline.context->primaryImageInputs.at(u.slot),refs,save.terrain.flags.at(u.cell),figures.savedView,
                    save.buildings.slotTypes.at(size_t(u.owner)),&finalImages);
                need(selected.status==OriginalFigureImageStatus::Selected&&selected.image==u.image,"timeline surviving primary agrees with independent selector");
                ++total.consistent;++total.primary;}
            for(const auto& overlay:installed.overlays){if(overlay.mode==4){const auto word=(overlay.tileset<<14)+overlay.physicalId-1;
                    need(decodeWord(word),"every placed timeline primary/cargo component decodes");++total.decoded;}
                if(overlay.mode==3){need(decodeSG3Sprite(general,overlay.physicalId-1,root.resolve("DATA/China_General.555")).image.valid(),"every timeline building frame decodes");++total.animation;}}
        }
        auto k1=scene;installOriginalFigureOverlays(k1,save.terrain,figures,refs,0,OriginalFigureRenderSource::PostLoadK1,&save.buildings,&ordered);
        need(k1.figurePostLoadK1&&k1.figureLive==figures.live.size()&&k1.animationTickMs==0,"explicit k1 scene accepts complete pool and retains building animation tick0");
        need(app.selectPostLoadK1(save,payload),"App computes and installs explicit same-source post-load k1");
        const auto k1View=app.renderSavedBuildings(camera);
        need(k1View.image.valid()&&k1View.figurePostLoadK1&&k1View.timelineUpdates==1&&k1View.timelineFrames==1&&
            k1View.figurePlaced==k1.figurePlaced&&k1View.overlayDecodeFailures==0&&k1View.overlayInvalid==0,
            "k1 App decodes same ordered scene with no invalid overlay or decode failures");
        k1Placed+=k1View.figurePlaced;k1Decoded+=k1View.figureDecoded;k1Hidden+=k1View.figureHidden;k1Unsupported+=k1View.figureUnsupported;
        k1Removed+=k1View.figureRemoved;
        k1Overlays+=k1View.overlayObjects;k1Animation+=k1View.animationDecoded;k1Objects+=k1View.overlayObjects-k1View.figureDecoded-k1View.animationDecoded;
        std::cout<<"{\"k1_scene_source\":"<<sources<<",\"placed\":"<<k1View.figurePlaced<<",\"decoded_components\":"<<k1View.figureDecoded
            <<",\"hidden\":"<<k1View.figureHidden<<",\"unsupported\":"<<k1View.figureUnsupported<<",\"overlays\":"<<k1View.overlayObjects<<"}\n";
        for(const auto& f:figures.live){const auto& result=ordered.figures.at(f.slot);const auto& decoy=orderedDecoys.figures.at(f.slot);
            need(result.status==decoy.status&&bool(result.state)==bool(decoy.state),"ordered statuses ignore both saved image words");
            if(!result.state){++orderedBlockedTypes[f.type];++orderedBlockers[originalFigureUpdateStatusName(result.status)];continue;}
            ++orderedComputedTypes[f.type];const auto& u=*result.state;
            if(!u.alive){need(f.type==11&&u.type==0&&u.image==0&&u.age==0&&ordered.context->freeSlots.back()==f.slot&&
                u.priorProgress==20,"ordered worker removal resets fields and appends the freed slot after employment writes");continue;}
            need(u.image==decoy.state->image&&u.age==f.age+1&&u.priorProgress==u.progress,"ordered computed output contains dispatch age and post-return progress");
            auto finalImages=imageState;if(ordered.context)finalImages=originalFigureUpdateImageState(*ordered.context);
            const auto selected=figureImage(originalFigureImageInputs(u),refs,save.terrain.flags.at(u.cell),figures.savedView,
                save.buildings.slotTypes.at(size_t(u.owner)),&finalImages);
            need(selected.status==OriginalFigureImageStatus::Selected&&selected.image==u.image,"ordered updated image matches independent phase selector");++orderedConsistent;
            need(decodeWord(u.image),"ordered computed primary image decodes");++orderedDecoded;
            if(u.secondaryImage){need(decodeWord(u.secondaryImage),"ordered final cargo image decodes");++orderedCargoDecoded;}
        }
        for(const auto& f:figures.live){
            const auto& after=postLoad.figures.at(f.slot);const auto& decoy=postLoadDecoys.figures.at(f.slot);
            need(after.status==decoy.status&&after.callbackVA==decoy.callbackVA&&after.images==decoy.images,
                "post-load image computation ignores both saved image words on every original figure");
            if(!after.images){++postLoadBlockedTypes[f.type];continue;}
            need(after.images->second==0&&((f.type==11&&after.callbackVA==0x4d6d30&&after.images->first)||
                (f.type!=11&&after.callbackVA==0x4d6cf0&&after.images->first==0)),
                "type11 selects its callback image while the nineteen clearing types clear both words");
            if(*after.images!=std::make_pair(f.image,f.secondaryImage))++postLoadChanged;else ++postLoadOracleMatched;
            if(after.images->first!=f.image)++postLoadPrimaryChanged;
            if(after.images->second!=f.secondaryImage)++postLoadSecondaryChanged;
            if(after.images->first){++postLoadSelected;need(decodeWord(after.images->first),"type11 post-load selected image decodes");++postLoadDecoded;}
            const auto update=originalFigureFirstUpdate(f,refs,&*updateContext,save.terrain.flags.at(f.cell)),
                decoyUpdate=originalFigureFirstUpdate(decoys.live.at(&f-figures.live.data()),refs,&*decoyUpdateContext,save.terrain.flags.at(f.cell));
            need(update.status==decoyUpdate.status&&bool(update.state)==bool(decoyUpdate.state),
            "first-update computation status ignores saved primary and secondary words");
            if(!update.state){++updateBlockedTypes[f.type];++updateBlockers[originalFigureUpdateStatusName(update.status)];
                refusedSlots.emplace(sources,f.slot);
                std::cout<<"{\"update_refusal_source\":"<<sources<<",\"slot\":"<<f.slot<<",\"type\":"<<unsigned(f.type)<<",\"action\":"<<unsigned(f.action)<<",\"blocker\":\""<<originalFigureUpdateStatusName(update.status)<<"\"}\n";continue;}
            ++updateComputed;++updateComputedTypes[f.type];++individualBySource.at(sources-1);const auto& u=*update.state;
            if(sources==2&&f.slot==1750){need(u.direction==4&&u.progress==0&&u.subY==f.subY+1&&u.routeCursor==f.routeCursor+1&&
                update.buildings->at(470).entertainment->at(1)==96&&update.services->serviceGrid[f.cell]==(services->serviceGrid[f.cell]|0xe00),
                "original entertainer publishes house music96, category3 grid bits and south road before image");}
            if(sources==3&&f.slot==320){need(f.employmentAmount==10&&u.alive==2&&update.buildings->at(61).residents==41&&
                update.buildings->at(61).freeSlots==0&&update.buildings->at(61).worker==0&&update.services->population->total==1007&&
                update.services->population->peak==1007,"original worker arrival publishes exact41 residents,0 free slots and1007 population before dispatcher removal");}
            if(u.cell!=f.cell){++updateCrossedTypes[f.type];
                need(u.priorX==f.x&&u.priorY==f.y&&u.priorCell==f.cell&&(update.cellHeads||!update.linkedWrites.empty())&&
                    u.cell==uint32_t(int64_t(spawn->cropBase)+u.x+228LL*u.y),
                    "original crossing output publishes cell heads, prior coordinates and validated crop-derived cell");}
            need(u.image==decoyUpdate.state->image&&u.secondaryImage==decoyUpdate.state->secondaryImage&&
                u.action==decoyUpdate.state->action&&u.x==decoyUpdate.state->x&&u.y==decoyUpdate.state->y&&u.counter==decoyUpdate.state->counter&&
                u.herdTarget==decoyUpdate.state->herdTarget&&u.herdDistance==decoyUpdate.state->herdDistance&&
                u.threat==decoyUpdate.state->threat&&u.threatDistance==decoyUpdate.state->threatDistance&&
                u.idleCounter==decoyUpdate.state->idleCounter&&u.cooldowns==decoyUpdate.state->cooldowns,
                "bounded original virtual update computes state from serialized non-image inputs");
            if(f.action==19&&f.type==76)need(u.action==32&&update.services&&decoyUpdate.services&&
                update.services->randomFirst==decoyUpdate.services->randomFirst&&update.services->randomSecond==decoyUpdate.services->randomSecond&&
                u.destinationX==decoyUpdate.state->destinationX&&u.destinationY==decoyUpdate.state->destinationY,
                "original action19 destination and mutated RNG depend only on same-source non-image services");
            if(f.type==76)need(u.idleCounter==f.idleCounter+(f.action==31)&&u.threat==0&&u.threatDistance==100&&u.movementMode==5&&
                u.hidden==0&&u.freeMovement==0&&u.linkedBuilding==decoyUpdate.state->linkedBuilding&&u.cell==f.cell,
                "original Pheasant computes predicates before its idle or bounded route branch");
            const auto selected=figureImage(originalFigureImageInputs(u),refs,save.terrain.flags.at(u.cell),figures.savedView,
                save.buildings.slotTypes.at(size_t(u.owner)),&imageState);
            need(selected.status==OriginalFigureImageStatus::Selected&&selected.image==u.image,
                "consistency only: figureImage of updated state equals updater image write; no saved post-update oracle");
            ++updateConsistent;need(decodeWord(u.image),"computed first-update image decodes");++updateDecoded;
            if(f.type==39&&f.action==8)need(u.searchCounter==f.searchCounter&&u.roamSteps==f.roamSteps+modelSpeeds->at(39)&&
                u.action==8&&u.hidden==0&&update.services&&update.services->fireCount==0,
                "original Inspector action8 consumes same-source saved zero fire count and publishes its full bounded roam update");
            if(u.secondaryImage){need(decodeWord(u.secondaryImage),"computed first-update cargo image decodes");++updateCargoDecoded;}
        }
        const auto scoreOne=[&](Score& item,const OriginalFigure& f,const OriginalFigureImageSelection& prediction){
            ++item.total;if(prediction.status==OriginalFigureImageStatus::Selected){++item.selected;
                if(prediction.image==f.image)++item.matched;else ++item.mismatch["selected_image_differs"];
            }else ++item.mismatch[originalFigureImageStatusName(prediction.status)];
        };
        for(const auto& f:figures.live){
            std::optional<uint16_t> owner;if(f.owner>=0&&size_t(f.owner)<save.buildings.slotTypes.size())owner=save.buildings.slotTypes[f.owner];
            const auto prediction=figureImage(originalFigureImageInputs(f),refs,save.terrain.flags.at(f.cell),figures.savedView,owner,&imageState);
            if(prediction.selectorVA)selectors.insert(f.type);
            if(!f.image){
                ++zeroTypes[f.type];const auto input=originalFigureImageInputs(f);
                need(originalFigureImageClearedAtLoad(input),"every original zero-image population reaches the cited clearing callback before ticks");
                const auto first=originalFigureFirstTickImage(input,refs);
                if(first.status==OriginalFigureImageStatus::Selected){
                    ++firstTickSelected;
                    need(f.type==1&&f.effectKind==13&&f.effectVariant==0&&f.effectFlags==36&&!f.updateOwner&&first.code==0x1c0f,
                        "all supplied effects use cited kind13, not guessed smoke/fire/flag state");
                    const auto& a=archives.at(first.image>>14);const auto id=first.image&0x3fff;
                    need(a.imageIndex[14]==490&&a.sprites.at(489).animationSpriteCount==24&&a.sprites.at(489).animationDirections==1,
                        "kind13 first-tick group has independently supplied24 by1 metadata");
                    need(decodeSG3Sprite(a,id,root.resolve("DATA/SprAmbient.555")).image.valid(),"first-tick diagnostic effect image decodes without placement");
                }else {++firstTickBlocked;need(f.type==76&&f.action==19,"only Pheasant action19 first-tick prediction remains blocked");}
                auto independent=f;independent.image=UINT32_MAX;independent.secondaryImage=UINT32_MAX;
                need(originalFigureFirstTickImage(originalFigureImageInputs(independent),refs).image==first.image,
                    "first-tick diagnostics exclude primary and secondary saved image words");
                continue;
            }
            if(f.hidden){scoreOne(hiddenScore,f,prediction);scoreOne(hiddenAction[{f.type,f.action}],f,prediction);continue;}
            const auto cargo=figureSecondaryImage(originalFigureImageInputs(f),refs,figures.savedView,&imageState);
            auto cargoOracle=f;cargoOracle.image=f.secondaryImage;scoreOne(cargoScore,cargoOracle,cargo);
            if(f.secondaryImage){++cargoNonzero;if(cargo.image==f.secondaryImage)++cargoNonzeroMatched;}
            scoreOne(score,f,prediction);scoreOne(byAction[{f.type,f.action}],f,prediction);
            auto independent=f;independent.image=UINT32_MAX;independent.secondaryImage=UINT32_MAX;
            need(figureImage(originalFigureImageInputs(independent),refs,save.terrain.flags.at(f.cell),figures.savedView,owner,&decoyState).image==prediction.image&&
                figureSecondaryImage(originalFigureImageInputs(independent),refs,figures.savedView,&decoyState).image==cargo.image,
                "primary and cargo predictions ignore both image words throughout the linked figure context");
        }
        installOriginalFigureOverlays(scene,save.terrain,figures,refs,0,OriginalFigureRenderSource::Saved,&save.buildings);
        zeroResolved+=scene.figureZeroResolved;zeroBlocked+=scene.figureZeroBlocked;
        need(scene.figureFirstTickImages.size()==scene.figureZeroImage&&view.figureZeroResolved==scene.figureZeroResolved&&
            view.figureZeroBlocked==scene.figureZeroBlocked,"App exposes first-tick diagnostics separately from tick-0 placement");
        size_t selectedImages=0;
        for(const auto& overlay:scene.overlays)if(overlay.mode==4){
            ++selectedImages;const auto& sourceFigure=*std::find_if(figures.live.begin(),figures.live.end(),[&](const auto& f){return f.slot==overlay.sourceSlot;});
            const uint32_t selected=overlay.physicalId-1+(overlay.tileset<<14);
            need(selected==sourceFigure.image||selected==sourceFigure.secondaryImage,"independent inverse v214 mapping equals saved image word");
        }
        need(selectedImages==view.figureDecoded,"every installed figure component decodes, including offscreen");
        for(const auto& t:scene.figureBoundTypes)boundTypes.insert(t.first);
        for(const auto& t:scene.figureBlockedTypes)blocked[t.first]+=t.second;
        need(scene.figurePlaced==view.figurePlaced,"direct binder and App agree");
        auto forwardScene=scene;installOriginalFigureOverlays(forwardScene,save.terrain,figures,refs,0,OriginalFigureRenderSource::Forward,&save.buildings);
        need(forwardScene.figureForwardCompared==scene.figureForwardCompared&&forwardScene.figureForwardMatched==scene.figureForwardMatched&&
            forwardScene.figurePlaced==scene.figureForwardSelected,"explicit forward scene places precisely the reconstructible original figures");
        size_t forwardComponents=0;
        for(const auto& overlay:forwardScene.overlays)if(overlay.mode==4){
            ++forwardComponents;const auto& original=*std::find_if(figures.live.begin(),figures.live.end(),[&](const auto& f){return f.slot==overlay.sourceSlot;});
            const uint32_t word=overlay.physicalId-1+(overlay.tileset<<14);
            need(word==original.image||word==original.secondaryImage,"every forward primary and cargo component equals its independently scored oracle");
        }
        need(forwardComponents==selectedImages,"forward scene reconstructs the complete saved component count, including cargo");
        need(app.selectSavedBuildings(save.terrain,save.buildings,save.layers.ground?&*save.layers.ground:nullptr,0,&figures,OriginalFigureRenderSource::Forward),"App exposes opt-in forward reconstruction without replacing saved default");
        const auto forwardView=app.renderSavedBuildings(camera);
        need(forwardView.figurePlaced==forwardScene.figurePlaced&&forwardView.figureForwardMatched==scene.figureForwardMatched&&
            forwardView.figureForwardCompared==scene.figureForwardCompared&&forwardView.figureDecoded==selectedImages&&
            forwardView.overlayInvalid==0&&forwardView.overlayDecodeFailures==0,"forward App source exposes score and decodes all selected primary and cargo images");
        std::set<size_t> focusSlots;
        for(const auto& overlay:scene.overlays)if(overlay.mode==4)focusSlots.insert(overlay.sourceSlot);
        for(const auto slot:focusSlots){
            const auto& f=*std::find_if(figures.live.begin(),figures.live.end(),[&](const auto& item){return item.slot==slot;});
            auto isolated=scene;isolated.overlays.erase(std::remove_if(isolated.overlays.begin(),isolated.overlays.end(),[&](const auto& item){return item.mode!=4||item.sourceSlot!=slot;}),isolated.overlays.end());
            camera.centerX=f.x;camera.centerY=f.y;OriginalBuildingSceneView oneView;DecodedImage canvas;
            canvas.width=800;canvas.height=800;canvas.pixelsBGRA.assign(800*800,0);
            std::vector<MapImageGridTileset> resources{{2,nullptr,"",201}};
            // Only the isolated figure draws; omit the background surface so
            // painted pixels establish that this particular occurrence blits.
            isolated.surface.image.assign(51984,0);
            for(const auto& entry:archives){auto path=std::filesystem::path(std::string("DATA/")+originalFigureArchiveName(entry.first));path.replace_extension(".555");resources.push_back({entry.first,&entry.second,root.resolve(path.string()),1});}
            need(renderOriginalSceneOverlays(save.terrain,isolated,resources,camera,oneView,canvas)&&oneView.figureDecoded==isolated.overlays.size()&&
                oneView.overlayDrawn==isolated.overlays.size()&&oneView.overlayInvalid==0&&oneView.overlayDecodeFailures==0&&
                std::any_of(canvas.pixelsBGRA.begin(),canvas.pixelsBGRA.end(),[](auto pixel){return pixel>>24;}),"each original figure itself paints a focused generic compositor view");
            ++focused;++placedDecoded;
        }
        std::cout<<"{\"figure_source\":"<<sources<<",\"saved_view\":"<<figures.savedView<<",\"slots\":"<<figures.declared<<",\"live\":"<<figures.live.size()<<",\"placed\":"<<view.figurePlaced<<",\"hidden\":"<<view.figureHidden<<",\"zero_image\":"<<view.figureZeroImage<<",\"unsupported\":"<<view.figureUnsupported<<",\"decoded_images\":"<<view.figureDecoded
            <<",\"forward_matched\":"<<view.figureForwardMatched<<",\"forward_compared\":"<<view.figureForwardCompared<<"}\n";
    }
    if(combinedMode){
        for(const auto& row:combinedScores){const auto& t=row.second;
            size_t figureRefused=0,buildingRefused=0,poolRefused=0;
            for(const auto& e:t.figureRefusals)figureRefused+=e.second;
            for(const auto& e:t.buildingRefusals)buildingRefused+=e.second;
            for(const auto& e:t.poolRefusals)poolRefused+=e.second;
            need(sources==6&&t.figureTotal==192&&t.buildingTotal==1065&&t.figures+t.allocated+figureRefused==192+t.attemptedAllocations&&
                t.buildings+buildingRefused==1065&&t.pools+poolRefused==6,"combined exact outcome and refusal denominators close");
            if(row.first==1)need(t.pools==6&&t.figures==192&&t.buildings==1065&&t.placed==185&&t.components==201&&
                t.consistent==191&&t.frames==53&&t.reselected==0,"combined N1 locks installed original outcomes and selectors");
            const unsigned n=row.first;
            //Independent corpus rows: pools,original figures,buildings,placed,
            //components,nonzero primaries,frames,reselections,events,hidden,removed,zero.
            const std::map<unsigned,std::array<size_t,12>> supplied{
                {1,{6,192,1065,185,201,191,53,0,0,6,1,0}},
                {20,{6,192,1065,185,202,188,53,1,0,3,4,0}},
                {22,{6,192,1065,184,201,187,53,11,0,3,5,0}},
                {40,{6,192,1065,182,198,189,53,12,9,7,12,0}},
                {51,{6,192,1065,179,192,186,53,15,9,7,15,0}},
                {77,{6,192,1065,283,296,288,52,25,119,5,23,0}},
                {83,{6,192,1065,285,298,291,52,26,125,6,24,2}},
                {100,{6,192,1065,238,251,244,52,27,126,6,74,0}},
                {120,{6,192,1065,180,193,183,52,27,127,3,136,0}},
                {153,{6,192,1065,181,195,189,52,40,133,8,136,0}},
                {180,{6,192,1065,176,191,178,52,46,134,2,148,0}},
                {200,{6,192,1065,169,184,172,52,47,143,3,163,0}}};
            auto expected=supplied.at(n);
            if(!farmerWallClock&&n>=40){
                const std::map<unsigned,std::array<size_t,12>> farmer{
                    {40,{1,46,568,45,49,47,22,12,3,2,2,0}},
                    {51,{1,46,568,45,49,47,22,12,3,2,2,0}},
                    {77,{1,46,568,45,49,46,22,20,3,1,3,0}},
                    {83,{1,46,568,45,49,46,22,20,3,1,3,0}},
                    {100,{1,46,568,45,49,46,22,20,3,1,3,0}},
                    {120,{1,46,568,44,48,45,22,20,3,1,4,0}},
                    {153,{1,46,568,44,48,46,22,33,4,2,4,0}},
                    {180,{1,46,568,44,49,44,22,39,5,0,7,0}},
                    {200,{1,46,568,39,42,39,22,40,5,0,12,0}}};
                for(size_t k=0;k<expected.size();++k)expected[k]-=farmer.at(n)[k];}
            if(!combinedCrt&&n>=100){
                const std::map<unsigned,std::array<size_t,12>> disaster{
                    {100,{1,32,17,91,91,91,2,0,109,0,50,0}},
                    {120,{1,32,17,32,32,33,2,0,110,1,109,0}},
                    {153,{1,32,17,32,32,33,2,0,110,1,109,0}},
                    {180,{1,32,17,33,33,33,2,0,110,0,109,0}},
                    {200,{1,32,17,33,33,33,2,0,110,0,109,0}}};
                for(size_t k=0;k<expected.size();++k)expected[k]-=disaster.at(n)[k];
                if(farmerWallClock&&n>=180){const auto source2=std::map<unsigned,std::array<size_t,12>>{
                    {180,{1,46,568,44,49,44,22,39,5,0,7,0}},
                    {200,{1,46,568,39,42,39,22,40,5,0,12,0}}}.at(n);
                    for(size_t k=0;k<expected.size();++k)expected[k]-=source2[k];}}
            need(std::array<size_t,12>{t.pools,t.figures,t.buildings,t.placed,t.components,t.consistent,t.frames,t.reselected,
                t.allocated,t.hidden,t.removed,t.zero}==expected,
                "combined every requested horizon locks installed outcomes components consistency and reselections");
            need(t.unsupported==0&&t.attemptedAllocations==t.allocated+(!farmerWallClock&&n>=40?1:0)+(!combinedCrt&&n>=100?108:0)+
                    (farmerWallClock&&!combinedCrt&&n>=180?4:0)&&
                t.created==(n>=77&&(combinedCrt||n<100)?25u:0u)&&t.destroyed==(t.created?1u:0u)&&
                t.installedBuildingAllocations==t.allocated-(n>=200?6:n>=83?2:0)-(combinedCrt&&n>=100?1:0)-
                    (farmerWallClock&&combinedCrt&&n>=180?1:0),
                "combined allocation events building constructors and disaster footprints close independently");
            std::map<std::string,size_t> pools,figures,buildings;
            const auto refusal=[&](const char* name,size_t p,size_t f,size_t b){pools[name]=p;figures[name]=f;buildings[name]=b;};
            if(!farmerWallClock&&n>=40)refusal("farmer_wall_clock_766da0_required_slot_107_type_192",1,47,568);
            if(!combinedCrt&&n>=100)refusal("crt_rand_state_required_wall_clock_seeded_not_in_sav_slot_1981_type_40_action_7",1,140,17);
            if(farmerWallClock&&!combinedCrt&&n>=180)refusal("crt_rand_state_required_wall_clock_seeded_not_in_sav_slot_1669_type_40_action_7",1,50,568);
            need(t.poolRefusals==pools&&t.figureRefusals==figures&&t.buildingRefusals==buildings,
                "combined exact disjoint pool figure and building refusal partitions are locked");
            std::cout<<"{\"combined_N\":"<<row.first<<",\"pools_complete\":"<<t.pools<<",\"pool_total\":6,\"figure_outcomes\":"<<t.figures
                <<",\"farmer_wall_clock\":"<<(farmerWallClock?std::to_string(*farmerWallClock):"null")
                <<",\"crt_random_state\":"<<(combinedCrt?std::to_string(*combinedCrt):"null")
                <<",\"figure_total\":"<<t.figureTotal+t.attemptedAllocations<<",\"building_outcomes\":"<<t.buildings<<",\"building_total\":"<<t.buildingTotal
                <<",\"installed_allocations\":"<<t.allocated<<",\"outcomes_with_allocations\":"<<t.figures+t.allocated
                <<",\"unique_allocated_slots\":"<<t.uniqueAllocations<<",\"installed_building_created_figures\":"<<t.installedBuildingAllocations
                <<",\"placed_and_decoded\":"<<t.placed<<",\"components_decoded\":"<<t.components<<",\"primaries_consistent\":"<<t.consistent
                <<",\"building_frames\":"<<t.frames<<",\"building_frame_candidates\":53,\"reselection_count\":"<<t.reselected
                <<",\"created_buildings\":"<<t.created<<",\"destroyed_buildings\":"<<t.destroyed<<",\"building_created_figures\":"<<t.buildingAllocations
                <<",\"hidden\":"<<t.hidden<<",\"removed\":"<<t.removed<<",\"unsupported\":"<<t.unsupported<<",\"zero_image\":"<<t.zero;
            const auto print=[&](const char* name,const std::map<std::string,size_t>& values){std::cout<<",\""<<name<<"\":{";bool comma=false;
                for(const auto& e:values){if(comma)std::cout<<',';comma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}std::cout<<'}';};
            print("pool_refusals",t.poolRefusals);print("figure_refusals",t.figureRefusals);print("building_refusals",t.buildingRefusals);std::cout<<"}\n";
        }
        return;
    }
    need(sources==6&&slots==12000&&live==192&&types.size()==20&&boundTypes.size()==18&&placed==158&&hidden==6&&zero==28&&unsupported==0&&decoded==174&&failures==0&&focused==158&&placedDecoded==158,"six-source original denominator");
    need(postLoadComputed==192&&postLoadBlocked==0&&postLoadChanged+postLoadOracleMatched==192&&
        postLoadSecondaryChanged==16&&postLoadBlockedTypes.empty()&&postLoadSelected==17&&postLoadDecoded==17,
        "post-load image step computes192/192 and decodes17/17 selected callback images");
    std::cout<<"{\"post_load_step\":\"callback_images_before_simulation\",\"computed\":"<<postLoadComputed<<",\"live_total\":"<<live
        <<",\"blocked\":"<<postLoadBlocked<<",\"blocked_types\":{},\"saved_word_comparison\":{\"equal_pairs\":"<<postLoadOracleMatched
        <<",\"changed_pairs\":"<<postLoadChanged<<",\"primary_changed\":"<<postLoadPrimaryChanged<<",\"secondary_clears\":"<<postLoadSecondaryChanged
        <<"},\"selected_nonzero\":"<<postLoadSelected<<",\"decoded\":"<<postLoadDecoded<<",\"decode_failures\":0,\"post_update_oracle\":\"unmeasured\"}\n";
    std::cout<<"{\"update_measurement\":"<<updateComputed<<",\"cargo\":"<<updateCargoDecoded<<",\"ordered_prefix\":"<<orderedPrefix<<",\"types\":{";
    bool measuredComma=false;for(const auto& e:updateComputedTypes){if(measuredComma)std::cout<<',';measuredComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}std::cout<<"}}\n";
    need(updateComputed==192&&updateDecoded==192&&updateConsistent==192&&updateComputedTypes[76]==69&&
        updateComputedTypes[11]==17&&updateComputedTypes[19]==18&&updateComputedTypes[20]==20&&updateComputedTypes[21]==2&&
        updateComputedTypes[22]==1&&updateComputedTypes[40]==14&&updateCargoDecoded==16,
        "first-update state computes192/192, decodes208/208 including cargo16, selector consistency192/192; Pheasant69/69");
    need(updateComputedTypes==std::map<unsigned,size_t>{{1,7},{11,17},{13,3},{19,18},{20,20},{21,2},{22,1},{23,4},{26,8},{28,1},
        {29,2},{30,2},{34,1},{35,2},{36,4},{39,5},{40,14},{45,4},{47,8},{76,69}},"individual per-type counts close the complete192-occurrence denominator");
    need(individualBySource==std::array<size_t,6>{21,46,65,32,7,21}&&orderedBySource==individualBySource&&
        prefixBySource==individualBySource,"all six ordered pools publish their complete final context");
    std::cout<<"{\"crossed_types\":{";measuredComma=false;for(const auto& e:updateCrossedTypes){if(measuredComma)std::cout<<',';measuredComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}std::cout<<"}}\n";
    need(updateCrossedTypes==std::map<unsigned,size_t>{{20,1},{40,1},{45,1}},
        "original computed first updates publish all crossing prior-cell and list writes");
    need(updateBlockers.empty()&&refusedSlots.empty(),"individual refusals partition exactly0/192 occurrences");
    std::cout<<"{\"first_update_state\":true,\"k\":1,\"computed\":"<<updateComputed<<",\"live_total\":"<<live
        <<",\"decoded\":"<<updateDecoded<<",\"cargo_decoded\":"<<updateCargoDecoded<<",\"image_consistency\":"<<updateConsistent<<",\"decode_failures\":0,\"computed_types\":{";
    bool updateComma=false;for(const auto& e:updateComputedTypes){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}
    std::cout<<"},\"blocked_types\":{";updateComma=false;for(const auto& entry:updateBlockedTypes){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<entry.first<<"\":"<<entry.second;}
    std::cout<<"},\"blockers\":{";updateComma=false;for(const auto& entry:updateBlockers){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<entry.first<<"\":"<<entry.second;}
    std::cout<<"},\"first_draw\":\"after_explicit_k_admitted_updates\",\"ordinary_k\":[0,1],\"fast_forward_max_k\":10000,\"post_update_oracle\":\"unmeasured\"}\n";
    need(orderedComputed==192&&orderedPrefix==192&&orderedDecoded==191&&orderedConsistent==191&&orderedComplete==6&&servicesParsed==6&&routesValidated==78&&
        orderedComputedTypes==updateComputedTypes,"complete ordered pass computes192/192 from6/6 pools,78 reciprocal saved routes");
    need(orderedBlockers.empty(),"ordered refusal names and counts partition exactly0/192 final states");
    need(k1Placed==185&&k1Decoded==201&&k1Hidden==6&&k1Removed==1&&k1Unsupported==0&&k1Overlays==274&&k1Animation==53&&k1Objects==20&&
        k1Placed+k1Hidden+k1Removed+k1Unsupported==192,"k1 scene partitions192 originals:185 placed,6 hidden,1 removed,0 special-placement refusals;274 overlays");
    for(const auto& mode:timelineScores)for(const auto& row:mode.second){
        const bool audio=mode.first.first,suppliedCrt=mode.first.second;
        const auto& t=row.second;size_t refused=0;for(const auto& r:t.refusals)refused+=r.second;
        const unsigned n=row.first;
        // Measured scene corpus outcomes;authored tests above establish branch semantics.
        // pools,computed,outcomes,allocated,placed,components,primaries,building frames,advances,changed,reselected,withheld.
        const std::map<unsigned,std::array<size_t,12>> expectedTimeline{
            {1,{6,192,192,0,185,201,191,53,0,0,0,0}},
            // HYPOTHESIS(scene-original-callback-aggregate): 4CC725/4CC936 retain the farmer visible at N83.
            {83,{6,192,192,0,170,183,171,53,1431,53,7,0}},
            {84,{6,192,192,0,170,183,171,53,1484,47,7,0}},
            {100,{5,160,192,0,138,151,139,50,1650,50,7,0}},
            // HYPOTHESIS(scene-original-callback-aggregate): corrected 4CC725/4CC936 and 4CD41A..48D retain four figures at N150.
            {150,{5,160,192,0,137,150,138,50,2500,50,7,0}},
            {178,{4,114,192,0,91,99,92,28,1652,28,5,2}},
            {192,{4,114,192,0,88,96,88,28,1792,28,5,2}},
            // HYPOTHESIS(scene-original-callback-aggregate): 48B9B0/51D31B remove returning entertainers.
            {200,{4,114,192,0,83,91,83,28,1848,28,5,2}},
            {300,{4,114,192,0,73,78,73,28,2800,21,8,2}},
            // HYPOTHESIS(pheasant-herd-late-timeline): 0ec49bc follows 0x59F48D..496; N500 now completes for source 3.
            {500,{4,114,192,0,61,66,62,28,4648,28,8,2}},
            {1000,{3,49,192,0,49,49,49,3,999,3,0,10}}};
        auto measured=expectedTimeline.at(n);
        if(suppliedCrt&&n>=100){
            const std::map<unsigned,std::array<size_t,12>> seeded{
                {100,{6,193,193,1,170,183,171,53,1749,53,7,0}},
                {150,{6,193,193,1,169,182,170,53,2650,53,7,0}},
                {178,{6,194,194,2,163,176,164,53,3127,53,7,0}},
                {192,{6,194,194,2,159,171,159,53,3392,53,7,0}},
                {200,{6,194,194,2,150,161,150,53,3498,53,8,0}},
                {300,{6,195,195,3,134,142,134,53,5300,43,11,0}},
                // HYPOTHESIS(pheasant-herd-late-timeline): source3 counters use the corrected 59F48D..496 branch.
                {500,{6,197,197,5,104,112,105,53,8798,53,18,0}},
                {1000,{6,203,203,11,83,91,83,53,17649,53,21,0}}};measured=seeded.at(n);}
        const std::array<size_t,12> observed{t.pools,t.computed,t.outcomes,t.allocated,t.placed,t.decoded,t.primary,t.animation,
            t.animationAdvanced,t.animationChanged,t.reselected,t.prefixReselected};
        if(observed!=measured){std::cerr<<"timeline mismatch N="<<n<<" audio="<<audio<<" crt="<<suppliedCrt<<" observed=";
            for(auto value:observed)std::cerr<<value<<',';std::cerr<<" expected=";for(auto value:measured)std::cerr<<value<<',';std::cerr<<'\n';}
        need(observed==measured,
            "perN timeline output denominators and installed building consequences match scene expectations");
        need(t.computed+refused==t.outcomes&&t.consistent==t.primary&&t.animationCandidates==53,
            "perN computed and disjoint refused outcomes close originals plus allocations with every primary consistent");
        std::map<std::string,size_t> expectedRefusals;
        if(!suppliedCrt&&n>=100)expectedRefusals={{"crt_rand_state_required_wall_clock_seeded_not_in_sav",1},
            {"earlier_ordered_slot_uncomputed",10},{"later_ordered_slot_may_write_earlier_figure",21}};
        // HYPOTHESIS(scene-original-callback-aggregate): the 4CC725/4CC936 wait retains four earlier slots.
        if(!suppliedCrt&&n>=178)expectedRefusals={{"crt_rand_state_required_wall_clock_seeded_not_in_sav",2},
            {"earlier_ordered_slot_uncomputed",41},{"later_ordered_slot_may_write_earlier_figure",28},{"prior_removed_outcome_withheld",7}};
        // HYPOTHESIS(pheasant-herd-late-timeline): 0ec49bc follows 0x59F48D..496; source 3 first refuses at N525.
        if(!suppliedCrt&&n>=1000)expectedRefusals={{"crt_rand_state_required_wall_clock_seeded_not_in_sav",3},
            {"earlier_ordered_slot_uncomputed",49},{"later_ordered_slot_may_write_earlier_figure",32},{"prior_removed_outcome_withheld",59}};
        std::cout<<"{\"timeline_N\":"<<row.first<<",\"sound_effects\":"<<(audio?"true":"false")<<",\"crt_seed\":\""<<(suppliedCrt?"explicit_1":"none")<<"\",\"pools_complete\":"<<t.pools<<",\"pool_total\":6,\"computed\":"<<t.computed
            <<",\"original_total\":192,\"outcome_total\":"<<t.outcomes<<",\"allocated_slots\":"<<t.allocated
            <<",\"placed\":"<<t.placed<<",\"decoded_components\":"<<t.decoded<<",\"primary_consistent\":"<<t.consistent
            <<",\"primary_total\":"<<t.primary<<",\"building_frames_decoded\":"<<t.animation<<",\"building_candidates\":"<<t.animationCandidates
            <<",\"building_admitted_advances\":"<<t.animationAdvanced<<",\"building_changed_phases\":"<<t.animationChanged
            <<",\"building_image_reselections\":"<<t.reselected<<",\"withheld_prefix_reselections\":"<<t.prefixReselected<<",\"refusals\":{";
        bool comma=false;for(const auto& r:t.refusals){if(comma)std::cout<<',';comma=true;std::cout<<'"'<<r.first<<"\":"<<r.second;}std::cout<<"}}\n";
        need(t.refusals==expectedRefusals,"perN refusal classes and multiplicities match exact disjoint original-outcome partition");
    }
    std::cout<<"{\"k1_scene\":true,\"placed\":"<<k1Placed<<",\"live_total\":192,\"decoded_components\":"<<k1Decoded<<",\"hidden\":"<<k1Hidden
        <<",\"removed\":"<<k1Removed<<",\"unsupported\":"<<k1Unsupported<<",\"overlays\":"<<k1Overlays<<",\"animation_overlays\":"<<k1Animation<<",\"object_overlays\":"<<k1Objects<<"}\n";
    std::cout<<"{\"ordered_first_pass\":true,\"k\":1,\"computed\":"<<orderedComputed<<",\"live_total\":"<<live
        <<",\"prefix_computed\":"<<orderedPrefix<<",\"decoded\":"<<orderedDecoded<<",\"cargo_decoded\":"<<orderedCargoDecoded<<",\"image_consistency\":"<<orderedConsistent<<",\"decode_failures\":0,\"complete_sources\":"<<orderedComplete
        <<",\"source_total\":6,\"services_parsed\":"<<servicesParsed<<",\"positive_routes_validated\":"<<routesValidated<<",\"computed_types\":{";
    updateComma=false;for(const auto& e:orderedComputedTypes){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}
    std::cout<<"},\"blocked_types\":{";updateComma=false;for(const auto& e:orderedBlockedTypes){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}
    std::cout<<"},\"blockers\":{";updateComma=false;for(const auto& e:orderedBlockers){if(updateComma)std::cout<<',';updateComma=true;std::cout<<'"'<<e.first<<"\":"<<e.second;}
    std::cout<<"},\"post_update_oracle\":\"unmeasured\"}\n";
    const auto printScore=[](const Score& item){
        std::cout<<"\"matched\":"<<item.matched<<",\"compared\":"<<item.total<<",\"selected\":"<<item.selected<<",\"mismatch\":{";
        bool first=true;for(const auto& entry:item.mismatch){if(!first)std::cout<<',';first=false;std::cout<<'"'<<entry.first<<"\":"<<entry.second;}std::cout<<'}';
    };
    for(const auto& entry:byAction){std::cout<<"{\"forward_type\":"<<entry.first.first<<",\"action\":"<<entry.first.second<<',';printScore(entry.second);std::cout<<"}\n";}
    for(const auto& entry:hiddenAction){std::cout<<"{\"forward_hidden_type\":"<<entry.first.first<<",\"action\":"<<entry.first.second<<',';printScore(entry.second);std::cout<<"}\n";}
    std::cout<<"{\"forward_secondary\":true,\"nonzero_matched\":"<<cargoNonzeroMatched<<",\"nonzero_total\":"<<cargoNonzero<<',';printScore(cargoScore);std::cout<<"}\n";
    size_t mismatched=0;for(const auto& entry:score.mismatch)mismatched+=entry.second;
    need(score.total==158&&score.matched+mismatched==158&&hiddenScore.total==6,"forward mismatch classes partition all158 visible nonzero oracles; hidden6 reported separately");
    need(score.matched==158&&score.selected==158&&mismatched==0&&hiddenScore.matched==6&&
        cargoScore.matched==158&&cargoScore.selected==158&&cargoNonzeroMatched==16&&cargoNonzero==16,
        "cited forward selector158/158 with0 misses; hidden6/6");
    need(selectors.size()==20&&zeroResolved==28&&zeroBlocked==0&&zeroTypes[1]==7&&zeroTypes[76]==21&&firstTickSelected==7&&firstTickBlocked==21,
        "zero-image load outcome resolved28/28; first-tick diagnostics selected7, blocked21");
    std::cout<<"{\"zero_image_load\":true,\"resolved\":"<<zeroResolved<<",\"total\":28,\"drawn_before_tick\":0,\"invisible_until_tick\":28,\"blocked\":"<<zeroBlocked<<",\"first_displayed_frame\":\"scheduler_dependent\",\"types\":{\"1\":7,\"76\":21},\"first_tick_image\":{\"selected\":"<<firstTickSelected<<",\"blocked\":"<<firstTickBlocked<<",\"placed\":0}}\n";
    std::cout<<"{\"forward_selector\":true,\"cited_types\":"<<selectors.size()<<",\"live_types\":"<<types.size()<<",\"zero_resolved\":"<<zeroResolved<<",\"zero_total\":28,";printScore(score);std::cout<<",\"hidden\":{";printScore(hiddenScore);std::cout<<"}}\n";
    std::cout<<"{\"sources\":"<<sources<<",\"slots\":"<<slots<<",\"live_figures\":"<<live<<",\"bound_types\":"<<boundTypes.size()<<",\"live_types\":"<<types.size()<<",\"figures_placed\":"<<placed<<",\"figures_placed_and_decoded\":"<<placedDecoded<<",\"focused_figure_blits\":"<<focused<<",\"hidden\":"<<hidden<<",\"zero_image\":"<<zero<<",\"unsupported\":"<<unsupported<<",\"decoded_images\":"<<decoded<<",\"decode_failures\":"<<failures<<",\"tick\":0,\"blocked_types\":{";
    bool first=true;for(const auto& t:blocked){if(!first)std::cout<<',';first=false;std::cout<<'"'<<t.first<<"\":"<<t.second;}std::cout<<"}}\n";
}
}
int main(int argc,char** argv){std::cout.setf(std::ios::unitbuf);try{
    if(argc==2&&std::string(argv[1])=="--mill-stockpile-test"){
        storageCartTests();std::cout<<"PASS: "<<checks<<" storage cart and mill hold checks\n";return 0;
    }
    if(argc==2&&std::string(argv[1])=="--stockpile-test"){
        marketPickupOddRoomTest();marketGoodsPickupTest();std::cout<<"PASS: "<<checks<<" stockpile and goods checks\n";return 0;
    }
    if(argc==2&&std::string(argv[1])=="--generic-monument-test"){
        genericMonumentConstructionTest();std::cout<<"GENERIC MONUMENTS 6/6\n";return 0;
    }
    for(int i=1;i<argc;++i){const std::string option=argv[i];if(++i==argc)throw std::runtime_error("missing timeline option value");
        const std::string value=argv[i];
        if(option=="--timeline-audio"){if(value=="off")timelineAudio={false};else if(value=="on")timelineAudio={true};
            else if(value=="both")timelineAudio={false,true};else throw std::runtime_error("invalid timeline audio");}
        else if(option=="--timeline-mode"){if(value=="combined")combinedMode=true;else if(value!="figure")throw std::runtime_error("invalid timeline mode");}
        else if(option=="--farmer-wall-clock"){size_t end=0;const auto n=std::stoull(value,&end);if(end!=value.size()||n>UINT32_MAX)throw std::runtime_error("invalid farmer wall clock");farmerWallClock=uint32_t(n);}
        else if(option=="--crt-random-state"){size_t end=0;const auto n=std::stoull(value,&end);if(end!=value.size()||n>UINT32_MAX)throw std::runtime_error("invalid CRT state");combinedCrt=uint32_t(n);}
        else if(option=="--city-clocks"){OriginalCityClocks clocks;std::istringstream input(value);std::string item;size_t count=0;
            while(std::getline(input,item,',')){size_t end=0;const auto n=std::stoull(item,&end);if(end!=item.size()||n>UINT32_MAX||count>=10)throw std::runtime_error("invalid city clocks");clocks.value[count++]=uint32_t(n);}
            if(count!=10)throw std::runtime_error("ten city clocks required");combinedClocks=clocks;}
        else if(option=="--timeline-horizons"){timelineHorizons.clear();std::istringstream input(value);std::string item;
            while(std::getline(input,item,',')){size_t end=0;const auto n=std::stoul(item,&end);if(end!=item.size()||n<1||n>10000)throw std::runtime_error("invalid timeline horizon");timelineHorizons.push_back(unsigned(n));}
            if(timelineHorizons.empty())throw std::runtime_error("empty timeline horizons");
            std::sort(timelineHorizons.begin(),timelineHorizons.end());timelineHorizons.erase(std::unique(timelineHorizons.begin(),timelineHorizons.end()),timelineHorizons.end());}
        else throw std::runtime_error("unknown figure test option");}
    if(combinedMode&&!combinedClocks)throw std::runtime_error("combined city clocks required");
    authored();if(combinedMode){palaceFoundationWaitTest();combinedAuthored();}const size_t synthetic=checks;corpus();std::cout<<"{\"passed\":true,\"authored_checks\":"<<synthetic<<",\"all_checks\":"<<checks<<"}\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
