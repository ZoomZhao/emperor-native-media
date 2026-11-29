// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
int main(int argc,char**argv){const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!rootPath||(argc!=3&&argc!=4&&argc!=5)){std::cout<<"SKIP: data root and source/reference required\n";return 0;}
 const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;AppCityPlaybackPreferences prefs;if(!readAppCityPlaybackPreferences(root,prefs,error))return 2;
 std::vector<uint8_t>b,r;if(!detail::readFile(argv[1],8u<<20,b)||!detail::readFile(argv[2],8u<<20,r))return 2;
 auto save=decodeOriginalSave(b),reference=decodeOriginalSave(r);auto payload=decodeOriginalMapContainer(b),refPayload=decodeOriginalMapContainer(r);
 AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;AppCityPlayback player(surface,save,payload.payload,prefs,1,0,false,&session);
 if(!player.prepared()){std::cerr<<"prepare "<<player.status().error<<'\n';return 3;}
 const unsigned interval=std::max(1u,player.status().intervalMs);
 for(unsigned n=1;n<=60;++n){if(!player.step(uint64_t(n)*interval)){std::cerr<<"before house refusal="<<n<<" "<<player.status().refusal<<'\n';return 4;}
  if(n==43&&!player.placeInspectorTower(49,63)){std::cerr<<"tower placement refused\n";return 4;}}
 const auto& initial=*surface.cityPlaybackState();const auto& c=*initial.buildingContext;
 if(!c.disasters||!c.disasters->freeBuildingSlots||c.disasters->freeBuildingSlots->empty()||!c.accounting||!c.treasury||!c.buildingModels)return 5;
 const auto slot=c.disasters->freeBuildingSlots->front();const auto serial=*c.disasters->buildingSerial;
 const auto money=*c.treasury,expense=c.accounting->buckets->expense10534,other=c.accounting->expensesOther,price=c.buildingModels->at(2)[0];
 const auto digest=surface.installedSceneDigest(),revision=surface.worldRevision();
 if(player.placeHouse(0,0)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=digest)return 6;
 surface.setCityPublicationProbe([](const char*){throw std::runtime_error("injected");});
 if(player.placeHouse(52,64)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=digest)return 6;
 surface.setCityPublicationProbe({});if(!player.placeHouse(52,64)){std::cerr<<"house placement refused\n";return 7;}
 const auto& city=*surface.cityPlaybackState();const auto& made=city.buildings.at(slot).state;const auto& link=city.figures.buildings->at(slot);
 if(made.building.type!=2||made.building.size!=2||made.inputs.identity!=slot||made.inputs.serialLowWord!=uint16_t(serial)||
    !made.inputs.house||made.inputs.houseInUse!=1||!link.accepting||!link.houseGoods||!link.religion||!link.entertainment||
    !link.waterService||!link.herbalist||!link.foodQuality||!city.buildingContext->houses->count(slot)||
    !city.figures.workerRoadExits.count(slot)||*city.buildingContext->treasury!=money-price||
    city.buildingContext->accounting->buckets->expense10534!=expense+price||city.buildingContext->accounting->expensesOther!=other+price){std::cerr<<"house record/registry/ledger mismatch\n";return 8;}
 if(!city.buildingContext->resourceGrowth||!city.buildingContext->resourceGrowth->imageBases.count(0x602)){
  std::cerr<<"new house lacks the terrain group for its vacant footprint\n";return 8;
 }
 if(made.inputs.watchRisk!=10||link.watchRisk!=10)return 8;
 for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
  const size_t cell=*city.figures.cropBase+228*(64+dy)+52+dx;
  if(city.buildingContext->movement->cells.at(cell)!=2||city.figures.movementMasks.at(cell)!=2||
     city.figures.passability->cells.at(cell)!=2||city.rebuiltMovementTerrain->at(cell)!=0x88){
   std::cerr<<"new house movement grid differs at "<<cell<<'\n';return 8;}
 }
 const auto after=surface.installedSceneDigest(),rev=surface.worldRevision();
 if(after==digest||player.placeHouse(52,64)||surface.installedSceneDigest()!=after||surface.worldRevision()!=rev)return 9;
 const std::array<std::array<unsigned,3>,5> later{{{{72,49,65}},{{75,47,65}},{{76,54,65}},{{77,45,65}},{{78,47,72}}}};
 for(unsigned n=61;n<=80;++n){
  if(!player.step(uint64_t(n)*interval)){std::cerr<<"first later refusal="<<n<<" "<<player.status().refusal<<'\n';return 10;}
  for(const auto& item:later)if(n==item[0]&&!player.placeHouse(uint16_t(item[1]),uint16_t(item[2]))){
   std::cerr<<"later house refused at "<<n<<" ("<<item[1]<<","<<item[2]<<")\n";return 10;}}

 const auto inputs=originalBuildingUpdateInputs(refPayload.payload,reference.buildings);const auto found=std::find_if(reference.buildings.footprints.begin(),reference.buildings.footprints.end(),[](const auto& f){return f.type==2&&f.x==52&&f.y==64;});
 if(!inputs||found==reference.buildings.footprints.end()||!inputs->count(found->slot))return 11;
 const auto& got=surface.cityPlaybackState()->buildings.at(slot).state.inputs;const auto& expected=inputs->at(found->slot);unsigned differences=0;
#define CHECK(field) if(got.field!=expected.field){std::cerr<<#field<<" differs\n";++differences;}
 CHECK(alive);CHECK(faction);CHECK(enabled);CHECK(random);CHECK(direction);CHECK(houseInUse);CHECK(house);CHECK(watchRisk);CHECK(fireRisk);CHECK(damageRisk);CHECK(residents);CHECK(free);CHECK(sentimentBuildingWeight);
#undef CHECK
 const auto& next=*surface.cityPlaybackState();const auto& ground=*reference.layers.ground;const auto& cells=next.buildingContext->resourceGrowth->surface;
 for(unsigned y=64;y<66;++y)for(unsigned x=52;x<54;++x){auto cell=*next.figures.cropBase+228*y+x;
  if(next.figures.terrain[cell]!=reference.terrain.flags[cell]||next.figures.buildingOwners[cell]!=slot||ground.owner[cell]!=found->slot||cells.draw[cell]!=ground.state.draw[cell]||cells.subTile[cell]!=ground.state.subTile[cell])++differences;}
 for(size_t index=0;index<later.size();++index){
  const size_t id=slot+index+1;const auto expectedSlot=found->slot+index+1;
  const auto present=next.buildings.find(id);if(present==next.buildings.end()||!inputs->count(expectedSlot)){++differences;continue;}
  const auto& actual=present->second.state.inputs;const auto& want=inputs->at(expectedSlot);
  if(actual.alive!=want.alive||actual.identity!=want.identity||actual.serialLowWord!=want.serialLowWord||
     actual.faction!=want.faction||actual.enabled!=want.enabled||actual.random!=want.random||actual.direction!=want.direction||
     actual.houseInUse!=want.houseInUse||actual.house!=want.house||actual.watchRisk!=want.watchRisk||
     actual.fireRisk!=want.fireRisk||actual.damageRisk!=want.damageRisk||actual.sentimentBuildingWeight!=want.sentimentBuildingWeight||!next.buildingContext->houses->count(id)||
     !next.figures.workerRoadExits.count(id)){std::cerr<<"house slot "<<id<<" differs\n";++differences;}
  for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){const size_t cell=*next.figures.cropBase+228*(later[index][2]+dy)+later[index][1]+dx;
   if(next.figures.terrain[cell]!=reference.terrain.flags[cell]||next.figures.buildingOwners[cell]!=id||ground.owner[cell]!=expectedSlot||
      cells.draw[cell]!=ground.state.draw[cell]||cells.subTile[cell]!=ground.state.subTile[cell])++differences;}
 }
 if(argc>=4){
  const std::array<std::array<unsigned,3>,6> more{{{{92,56,65}},{{93,58,65}},{{94,60,65}},{{95,62,65}},{{96,64,65}},{{97,66,65}}}};
  for(unsigned n=81;n<=160;++n){
   if(!player.step(uint64_t(n)*interval)){std::cerr<<"first later refusal="<<n<<" "<<player.status().refusal<<"\n";return 13;}
   for(const auto& item:more)if(n==item[0]&&!player.placeHouse(uint16_t(item[1]),uint16_t(item[2]))){std::cerr<<"later house refused at "<<n<<"\n";return 13;}
   if(n==140&&!player.placeIronworks(43,73)){std::cerr<<"ironworks placement refused\n";return 13;}
  }
  std::vector<uint8_t> finalBytes;if(!detail::readFile(argv[3],8u<<20,finalBytes))return 14;
  const auto finalSave=decodeOriginalSave(finalBytes);const auto finalPayload=decodeOriginalMapContainer(finalBytes);
  const auto finalInputs=originalBuildingUpdateInputs(finalPayload.payload,finalSave.buildings);
  if(!finalInputs)return 14;const auto& finalCity=*surface.cityPlaybackState();
  OriginalBuildingUpdateContext referenceCity(OriginalBuildingUpdateScope::AdmittedTicks,true);
  if(!originalBuildingSavedCityContext(finalPayload.payload,finalSave.sizeOffset,referenceCity))return 14;
  if(finalCity.buildingContext->treasury!=referenceCity.treasury||
     finalCity.buildingContext->accounting->buckets->expense10534!=referenceCity.accounting->buckets->expense10534){
      std::cerr<<"N160 finances differ\n";++differences;}
  size_t fieldCells=0;
  for(size_t cell=0;cell<51984;++cell)if(finalCity.figures.terrain[cell]!=finalSave.terrain.flags[cell]||
      finalCity.figures.buildingOwners[cell]!=finalSave.layers.ground->owner[cell]||
      finalCity.buildingContext->resourceGrowth->surface.draw[cell]!=finalSave.layers.ground->state.draw[cell]||
      finalCity.buildingContext->resourceGrowth->surface.subTile[cell]!=finalSave.layers.ground->state.subTile[cell])++fieldCells;
  if(fieldCells){std::cerr<<"N160 cell differences="<<fieldCells<<"\n";differences+=fieldCells;}
  size_t figureDiff=0;
  for(const auto& original:finalSave.layers.figures->slots){const auto p=finalCity.figures.figures.find(original.slot);
   if(p==finalCity.figures.figures.end()){++figureDiff;continue;}const auto& f=p->second;
   if(f.alive!=original.alive||f.type!=original.type||f.action!=original.action||f.x!=original.x||f.y!=original.y||
      f.route!=original.route||f.routeCursor!=original.routeCursor||f.progress!=original.progress||f.owner!=original.owner||f.delivery!=original.delivery)++figureDiff;}
  if(figureDiff){std::cerr<<"N160 figure differences="<<figureDiff<<"\n";differences+=figureDiff;}
  for(size_t id=73;id<=84;++id){if(!finalInputs->count(id)||!finalCity.buildings.count(id)){++differences;continue;}
   const auto& value=finalCity.buildings.at(id).state.inputs;const auto& want=finalInputs->at(id);
   if(value.alive!=want.alive||value.identity!=want.identity||value.serialLowWord!=want.serialLowWord||value.house!=want.house||
      value.residents!=want.residents||value.free!=want.free||value.migrant!=want.migrant||value.houseInUse!=want.houseInUse||
      value.watchRisk!=want.watchRisk||value.sentimentBuildingWeight!=want.sentimentBuildingWeight||value.distance!=want.distance||
      value.roadX!=want.roadX||value.roadY!=want.roadY||!finalCity.buildingContext->houses->count(id)||
      !finalCity.figures.workerRoadExits.count(id)){std::cerr<<"N160 house slot "<<id<<" differs: alive="<<int(value.alive)<<"/"<<int(want.alive)
       <<" distance="<<value.distance<<"/"<<want.distance<<" free="<<value.free<<"/"<<want.free<<" migrant="<<value.migrant<<"/"<<want.migrant<<"\n";++differences;}
  }
 }
 if(argc==5){
  const unsigned extra=unsigned(std::stoul(argv[4]));bool assigned=false,arrived=false;
  for(unsigned n=161;n<=160+extra;++n){
   if(!player.step(uint64_t(n)*interval)){std::cerr<<"migration first refusal="<<n<<" "<<player.status().refusal<<"\n";return 15;}
   const auto& c=*surface.cityPlaybackState();for(size_t id=73;id<=84;++id){const auto& h=c.buildings.at(id).state.inputs;
    if(h.migrant>0){const auto person=c.figures.figures.find(size_t(h.migrant));
     if(person==c.figures.figures.end()||person->second.alive!=1||person->second.home!=int(id)){
       std::cerr<<"migrant reciprocal link invalid\n";return 16;}
     if(!assigned)std::cout<<"first migrant update="<<n<<" house="<<id<<" figure="<<h.migrant<<"\n";
     if(n==160+extra){const auto& f=person->second;std::cerr<<"migrant endpoint update="<<n<<" action="<<int(f.action)<<" xy="<<f.x<<","<<f.y<<" destination="<<f.destinationX<<","<<f.destinationY<<" progress="<<int(f.progress)<<" route="<<f.route<<" cursor="<<f.routeCursor<<"/"<<f.routeLength<<"\n";}
     assigned=true;}
    if(h.residents>0){if(!arrived)std::cout<<"first occupancy update="<<n<<" house="<<id<<" residents="<<h.residents<<"\n";arrived=true;}}
   if(assigned&&arrived)break;
  }
  if(!assigned||!arrived){std::cerr<<"migration not observed in horizon\n";return 17;}
 }
 std::cout<<"house differences="<<differences<<" slot="<<slot<<" serial="<<serial<<" price="<<price<<"\n";return differences?12:0;}
