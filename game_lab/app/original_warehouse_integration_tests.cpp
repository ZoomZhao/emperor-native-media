// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
int main(int argc,char**argv){const char* path=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!path||(argc!=3&&argc!=4)){std::cout<<"SKIP: data root and source/reference required\n";return 0;}
 const auto root=ResourceRoot::fromAbsolute(path);std::string error;AppCityPlaybackPreferences prefs;if(!readAppCityPlaybackPreferences(root,prefs,error))return 2;
 std::vector<uint8_t>b,r;if(!detail::readFile(argv[1],8u<<20,b)||!detail::readFile(argv[2],8u<<20,r))return 2;
 auto save=decodeOriginalSave(b),ref=decodeOriginalSave(r);auto payload=decodeOriginalMapContainer(b),refPayload=decodeOriginalMapContainer(r);
 AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;AppCityPlayback player(surface,save,payload.payload,prefs,1,0,false,&session);
 if(!player.prepared()){std::cerr<<"prepare "<<player.status().error<<'\n';return 3;}
 const auto& initial=*surface.cityPlaybackState();const auto& c=*initial.buildingContext;
 if(!c.disasters||!c.disasters->freeBuildingSlots||c.disasters->freeBuildingSlots->empty()||!c.accounting||!c.treasury||!c.buildingModels)return 4;
 const auto slot=c.disasters->freeBuildingSlots->front();const auto serial=*c.disasters->buildingSerial;
 const auto money=*c.treasury,expense=c.accounting->buckets->expense10534,other=c.accounting->expensesOther,price=c.buildingModels->at(54)[0];
 const auto digest=surface.installedSceneDigest(),revision=surface.worldRevision();
 if(player.placeWarehouse(0,0)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=digest)return 5;
 surface.setCityPublicationProbe([](const char*){throw std::runtime_error("injected");});
 if(player.placeWarehouse(46,74)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=digest)return 5;
 surface.setCityPublicationProbe({});if(!player.placeWarehouse(46,74)){std::cerr<<"placement refused\n";return 6;}
 const auto& actual=*surface.cityPlaybackState();const auto& row=actual.buildings.at(slot).state;const auto& link=actual.figures.buildings->at(slot);
 if(row.building.type!=54||row.building.size!=3||row.inputs.identity!=slot||row.inputs.serialLowWord!=uint16_t(serial)||
    !link.storage||link.storage->size()!=8||!link.storagePolicy||!actual.figures.goods||
    *actual.buildingContext->treasury!=money-price||actual.buildingContext->accounting->buckets->expense10534!=expense+price||
    actual.buildingContext->accounting->expensesOther!=other+price)return 7;
 const auto after=surface.installedSceneDigest(),rev=surface.worldRevision();
 if(after==digest||player.placeWarehouse(46,74)||surface.installedSceneDigest()!=after||surface.worldRevision()!=rev)return 8;
 const auto inputs=originalBuildingUpdateInputs(refPayload.payload,ref.buildings);const auto links=originalFigureBuildingLinks(refPayload.payload,ref.buildings);
 const auto figures=*ref.layers.figures;const auto goods=originalFigureSavedGoodsServices(refPayload.payload,figures.end,ref.sizeOffset,ref.terrainOffset);
 const auto goodsRecords=originalBuildingSavedGoodsRecords(refPayload.payload,figures.end);
 const auto found=std::find_if(ref.buildings.footprints.begin(),ref.buildings.footprints.end(),[](const auto& f){return f.type==54;});
 if(found==ref.buildings.footprints.end()||!inputs||!links||!goods||!goodsRecords||!inputs->count(found->slot)||!links->count(found->slot))return 9;
 const auto& expected=inputs->at(found->slot);const auto& expectedLink=links->at(found->slot);unsigned mismatch=0;
 if(!expectedLink.storagePolicy||!expectedLink.storage)return 9;
 AppMapSurface reloadedSurface(root);AppCitySessionState reloadSession;reloadSession.crtRandom=1;
 AppCityPlayback reloaded(reloadedSurface,ref,refPayload.payload,prefs,1,0,false,&reloadSession);
 if(!reloaded.prepared()){std::cerr<<"warehouse reload prepare "<<reloaded.status().error<<"\n";return 9;}
 const auto& loaded=*reloadedSurface.cityPlaybackState();const auto& loadedState=loaded.buildings.at(found->slot).state.inputs;
 const auto& loadedLink=loaded.figures.buildings->at(found->slot);
 // The independent reload trace (5D3CB0 followed by 4ACC40) sets
 // road access and promotes the pending warehouse before its first tick.
 if(expected.alive!=3||loadedState.alive!=1||loadedLink.alive!=1||
    loadedState.available!=1||loadedLink.roadAccess!=1||loadedState.roadX!=46||loadedState.roadY!=73||loadedState.distance!=60||loadedState.network!=1||
    !loadedLink.storage||!loadedLink.storagePolicy||*loadedLink.storagePolicy!=*expectedLink.storagePolicy){
    std::cerr<<"warehouse reload road/registry prediction differs\n";++mismatch;}

#define CHECK(field) if(row.inputs.field!=expected.field){std::cerr<<#field<<" differs\n";++mismatch;}
 CHECK(alive);CHECK(faction);CHECK(enabled);CHECK(output);CHECK(random);CHECK(direction);CHECK(hookIndustry);CHECK(sentimentBuildingWeight);
#undef CHECK
 if(!expectedLink.storagePolicy||!expectedLink.storage){std::cerr<<"reference policy unavailable\n";return 9;}
 const auto& actualPolicy=actual.figures.goods->policies[*link.storagePolicy];const auto& expectedPolicy=goods->policies[*expectedLink.storagePolicy];
 const auto& actualRegistry=actual.buildingContext->goodsRecords->at(*link.storagePolicy);
 const auto& expectedRegistry=goodsRecords->at(*expectedLink.storagePolicy);
 if(actualRegistry.owner!=int16_t(slot)||actualRegistry.alive!=expectedRegistry.alive||actualRegistry.mode!=expectedRegistry.mode){
   std::cerr<<"goods registry differs\n";++mismatch;}
 for(unsigned i=0;i<36;++i)if(actualPolicy.accept[i]!=expectedPolicy.accept[i]||actualPolicy.trade[i]!=expectedPolicy.trade[i]||actualPolicy.limit[i]!=expectedPolicy.limit[i]){
   std::cerr<<"resource "<<i<<" accept "<<int(actualPolicy.accept[i])<<"/"<<int(expectedPolicy.accept[i])<<" trade "<<int(actualPolicy.trade[i])<<"/"<<int(expectedPolicy.trade[i])<<" limit "<<actualPolicy.limit[i]<<"/"<<expectedPolicy.limit[i]<<'\n';++mismatch;}
 for(size_t j=0;j<8;++j)if(link.storage->at(j).resource!=expectedLink.storage->at(j).resource||link.storage->at(j).amount!=expectedLink.storage->at(j).amount||link.storage->at(j).capacity!=expectedLink.storage->at(j).capacity)++mismatch;
 const auto& ground=*ref.layers.ground;const auto& actualGround=actual.buildingContext->resourceGrowth->surface;
 const auto archive=loadSG3(root.resolve("DATA/China_General.sg3"));
 const auto components=bindOriginalBuildingComponents(*found,"DATA/China_General.sg3",archive);
 if(!components||components->size()!=9)return 9;
 for(unsigned dy=0;dy<3;++dy)for(unsigned dx=0;dx<3;++dx){auto cell=*actual.figures.cropBase+228*(74+dy)+46+dx;
  const auto& component=components->at(dy*3+dx);
  const uint32_t image=(component.binding.tileset<<14)|(component.binding.physicalId-201);
  if(actualGround.image[cell]!=image||actual.figures.terrain[cell]!=ref.terrain.flags[cell]||actual.figures.buildingOwners[cell]!=slot||ground.owner[cell]!=found->slot||
     actualGround.draw[cell]!=ground.state.draw[cell]||actualGround.subTile[cell]!=ground.state.subTile[cell]){std::cerr<<"cell "<<cell<<" differs\n";++mismatch;}}
 AppMapSurface controlSurface(root);AppCitySessionState controlSession;controlSession.crtRandom=1;
 AppCityPlayback control(controlSurface,save,payload.payload,prefs,1,0,false,&controlSession);if(!control.prepared())return 11;
 const auto interval=std::max(1u,player.status().intervalMs);const bool controlStep=control.step(interval),placedStep=player.step(interval);
 if(controlStep!=placedStep||(!controlStep&&control.status().refusal!=player.status().refusal)){
   std::cerr<<"warehouse changed first playback boundary: "<<control.status().refusal<<" / "<<player.status().refusal<<"\n";return 12;}
 if(!placedStep)std::cout<<"shared playback boundary="<<player.status().refusal<<"\n";
 const unsigned steps=argc==4?unsigned(std::stoul(argv[3])):1;
 if(placedStep)for(unsigned n=2;n<=steps;++n)if(!player.step(uint64_t(n)*interval)){
   std::cerr<<"first later refusal="<<n<<" "<<player.status().refusal<<"\n";return 13;}
 std::cout<<"warehouse differences="<<mismatch<<" slot="<<slot<<" serial="<<serial<<" price="<<price<<"\n";return mismatch?10:0;}
