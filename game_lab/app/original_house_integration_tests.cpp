// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
int main(int argc,char**argv){const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!rootPath||argc!=3){std::cout<<"SKIP: data root and source/reference required\n";return 0;}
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
 CHECK(alive);CHECK(faction);CHECK(enabled);CHECK(random);CHECK(direction);CHECK(houseInUse);CHECK(house);CHECK(watchRisk);CHECK(fireRisk);CHECK(damageRisk);CHECK(residents);CHECK(free);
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
     actual.fireRisk!=want.fireRisk||actual.damageRisk!=want.damageRisk||!next.buildingContext->houses->count(id)||
     !next.figures.workerRoadExits.count(id)){std::cerr<<"house slot "<<id<<" differs\n";++differences;}
  for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){const size_t cell=*next.figures.cropBase+228*(later[index][2]+dy)+later[index][1]+dx;
   if(next.figures.terrain[cell]!=reference.terrain.flags[cell]||next.figures.buildingOwners[cell]!=id||ground.owner[cell]!=expectedSlot||
      cells.draw[cell]!=ground.state.draw[cell]||cells.subTile[cell]!=ground.state.subTile[cell])++differences;}
 }
 std::cout<<"house differences="<<differences<<" slot="<<slot<<" serial="<<serial<<" price="<<price<<"\n";return differences?12:0;}
