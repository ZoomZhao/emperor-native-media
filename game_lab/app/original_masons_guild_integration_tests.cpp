// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include "../emperor_assets.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
namespace {
void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
}
int main(int argc,char** argv){
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||argc!=2){std::cout<<"SKIP: data root and source SAV required\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;AppCityPlaybackPreferences prefs;
    if(!readAppCityPlaybackPreferences(root,prefs,error))return 2;
    std::vector<uint8_t> bytes;if(!detail::readFile(argv[1],8u<<20,bytes))return 2;
    const auto save=decodeOriginalSave(bytes);
    const auto payload=decodeOriginalMapContainer(bytes);
    AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
    AppCityPlayback player(surface,save,payload.payload,prefs,1,0,false,&session);
    if(!player.prepared()){std::cerr<<"prepare: "<<player.status().error<<'\n';return 3;}
    const auto* prepared=surface.cityPlaybackState();const auto& c=*prepared->buildingContext;
    if(!c.disasters||!c.disasters->freeBuildingSlots||c.disasters->freeBuildingSlots->empty()||
       !c.accounting||!c.treasury||!c.buildingModels||!c.employmentModel||
       !c.buildingModels->count(235)||!c.employmentModel->count(235))return 4;
    // Static row 823598+235*24 and installed China_General group 0x4B2.
    need(c.buildingModels->at(235)[0]==55,"Masons' Guild cost row");
    need(c.employmentModel->at(235)==27,"Masons' Guild employment row");
    constexpr uint32_t guildImage=(2u<<14)|(2331u-201u);
    const std::string archivePath="DATA/China_General.sg3";const auto archive=loadSG3(root.resolve(archivePath));
    OriginalBuildingFootprint staticGuild;staticGuild.type=235;staticGuild.size=2;
    const auto base=bindOriginalBuildingBaseImage(staticGuild,archivePath,archive);
    need(base&&base->imageCode==0x4b2&&base->physicalId==2331,"installed guild image row");

    const auto slot=c.disasters->freeBuildingSlots->front();const auto serial=*c.disasters->buildingSerial;
    const auto money=*c.treasury,expenses=c.accounting->buckets->expense10534,other=c.accounting->expensesOther;
    const auto digest=surface.installedSceneDigest(),revision=surface.worldRevision();
    if(player.placeMasonsGuild(0,0)||surface.installedSceneDigest()!=digest||surface.worldRevision()!=revision)
        throw std::runtime_error("invalid guild transaction changed the scene");
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("fault");});
    if(player.placeMasonsGuild(1,1)||surface.installedSceneDigest()!=digest||surface.worldRevision()!=revision)
        throw std::runtime_error("failed guild publication changed the scene");
    surface.setCityPublicationProbe({});

    // Prefer an empty dry 2x2 with at least one perimeter road cell so the
    // normal road refresh can publish a selected exit.
    const unsigned side=*c.activeSide;uint16_t gx=0,gy=0;bool placed=false;
    for(unsigned y=1;y+2<side&&!placed;++y)for(unsigned x=1;x+2<side&&!placed;++x){
        const size_t at=size_t(*c.cropBase)+x+228u*y;bool dry=true;
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
            const auto flags=c.terrain->at(at+dx+228u*dy);
            if(flags!=0x80u||c.terrainOwners->at(at+dx+228u*dy))dry=false;}
        if(!dry)continue;
        const int offsets[]={-228,-227,2,230,457,456,229,227};
        bool road=false;for(int d:offsets)if((c.terrain->at(size_t(int(at)+d))&0x44u)==0x40u)road=true;
        if(!road)continue;
        if(player.placeMasonsGuild(uint16_t(x),uint16_t(y))){gx=uint16_t(x);gy=uint16_t(y);placed=true;}
    }
    if(!placed)throw std::runtime_error("no road-adjacent dry 2x2 site admitted the guild");
    const auto& city=*surface.cityPlaybackState();
    const auto found=city.buildings.find(slot);
    need(found!=city.buildings.end(),"guild uses the first free slot");
    const auto& state=found->second.state;
    need(state.building.type==235&&state.building.size==2&&state.building.x==gx&&state.building.y==gy,
         "guild identity and 2x2 footprint");
    need(state.inputs.identity==slot&&state.inputs.serialLowWord==uint16_t(serial),"guild allocation identity");
    need(*city.buildingContext->treasury==money-55&&
         city.buildingContext->accounting->buckets->expense10534==expenses+55&&
         city.buildingContext->accounting->expensesOther==other+55,"guild construction charge");
    need(city.buildingContext->employmentModel->at(235)==27,"guild labor demand");
    need(city.buildingContext->poolRoadSelected->at(slot),"guild starts on a selected road exit");
    const size_t at=size_t(*c.cropBase)+gx+228u*gy;
    for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
        need(city.buildingContext->resourceGrowth->surface.image[at+dx+228u*dy]==guildImage,"guild base image cells");
        need(city.figures.buildingOwners[at+dx+228u*dy]==slot,"guild occupies its 2x2 cells");}
    const auto after=surface.installedSceneDigest(),rev=surface.worldRevision();
    if(player.placeMasonsGuild(gx,gy)||surface.installedSceneDigest()!=after||surface.worldRevision()!=rev)
        throw std::runtime_error("overlapping guild placement was not atomic");

    const unsigned interval=std::max(1u,player.status().intervalMs);
    bool promoted=false;unsigned promotedAt=0;
    for(unsigned n=1;n<=200;++n){
        if(!player.step(uint64_t(n)*interval)){
            std::cerr<<"playback refusal "<<n<<" "<<player.status().refusal<<'\n';
            const auto& live=*surface.cityPlaybackState();const auto& now=live.buildings.at(slot).state;
            std::cerr<<"guild alive "<<int(now.inputs.alive)<<" workers "<<now.inputs.workers
                     <<" category "<<int(now.inputs.employmentCategory)<<" operational "<<now.inputs.operational<<'\n';
            return 5;
        }
        const auto& live=*surface.cityPlaybackState();const auto& now=live.buildings.at(slot).state;
        if(!promoted&&now.inputs.alive==1){promoted=true;promotedAt=n;
            need(now.inputs.employmentCategory==8,"guild receives the original guild employment category");
            need(now.inputs.roadX>0&&now.inputs.roadY>0&&now.inputs.distance>0,"guild road refresh publishes a route");}
    }
    const auto& live=*surface.cityPlaybackState();const auto& now=live.buildings.at(slot).state;
    need(promoted&&now.inputs.alive==1&&now.inputs.employmentCategory==8&&now.inputs.operational>0,
         "guild remains live and staffable through 200 updates");
    std::cout<<"masons guild slot="<<slot<<" at="<<gx<<","<<gy<<" promoted="<<promotedAt<<" workers="<<now.inputs.workers
             <<"/"<<city.buildingContext->employmentModel->at(235)<<" calendar="
             <<(live.buildingContext->month?*live.buildingContext->month:0)<<'\n';
    return 0;
}
