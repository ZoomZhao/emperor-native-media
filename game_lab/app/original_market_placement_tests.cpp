// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../original_world_checkpoint_io.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>
using namespace game_lab;
static void need(bool value,const std::string& what){if(!value)throw std::runtime_error(what);}
int main(int argc,char** argv){try{
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||!*rootPath){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
    need(argc==4,"source checkpoint, output path and mode required");std::string error;
    const auto root=ResourceRoot::fromAbsolute(rootPath);
    AppMapSurface surface(root);AppCitySessionState session;std::unique_ptr<AppCityPlayback> player;
    if(std::string(argv[3])=="parent-save"||std::string(argv[3])=="parent-road"){
        const auto bound=bindOriginalWorldSource(root,argv[1],error,true);need(bool(bound),error);
        AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error);
        session.crtRandom=1;player=std::make_unique<AppCityPlayback>(surface,bound->save,bound->payload,prefs,1,0,false,&session,false,&*bound);
        need(player->prepared(),surface.cityPlaybackError());
    }else{
        const auto bytes=readOriginalWorldCheckpointFile(argv[1],rootPath,error);need(bool(bytes),error);
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error);
        player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error);
    }
    if(std::string(argv[3])=="child"){
        const auto saved=player->appWorld(error);need(bool(saved),error);
        unsigned parents=0,children=0;for(const auto& e:saved->world.city.buildings){
            if(e.second.state.building.type==59)++parents;
            if(e.second.state.building.type==62&&e.second.state.inputs.parentSlot)++children;}
        need(parents&&children>=4,"restored market and its children");
        for(unsigned n=0;n<100;++n)need(player->step(0),"continued update "+std::to_string(n+1)+": "+player->status().refusal);
        std::cout<<"market fresh-process reload and 100 updates passed\n";return 0;
    }
    const auto* initial=surface.cityPlaybackState();need(initial&&initial->buildingContext,"building context");
    const auto& c=*initial->buildingContext;need(c.terrain&&c.terrainOwners&&c.cropBase&&c.activeSide&&c.treasury&&c.buildingModels,"site inputs");
    const auto money=*c.treasury;const int price=c.buildingModels->at(59)[0];
    bool placed=false;unsigned px=0,py=0;
    for(unsigned y=0;!placed&&y+7<*c.activeSide;++y)for(unsigned x=0;!placed&&x+4<*c.activeSide;++x){
        bool dry=true,road=false;for(unsigned dy=0;dy<7&&dry;++dy)for(unsigned dx=0;dx<4;++dx){const size_t cell=*c.cropBase+x+dx+228u*(y+dy);
            const auto terrain=c.terrain->at(cell);const bool pavement=dy>=2&&dy<=4;
            if((terrain!=0x80&&!(pavement&&terrain==0xc0))||c.terrainOwners->at(cell)){dry=false;break;}
            if(dy==3&&(dx==0||dx==3)&&(terrain&0x40))road=true;}
        if(dry&&(std::string(argv[3])!="parent-road"||road)&&player->placeMarket(uint16_t(x),uint16_t(y))){placed=true;px=x;py=y;}}
    need(placed,"market placement rejected all dry sites");
    const auto* after=surface.cityPlaybackState();need(after&&after->buildingContext&&*after->buildingContext->treasury==money-price,"market price");
    size_t parent=0;for(const auto& e:after->buildings)if(e.second.state.building.type==59&&e.second.state.building.x==px&&e.second.state.building.y==py)parent=e.first;
    need(parent!=0,"parent record");const auto& m=after->buildings.at(parent).state.building;
    need(m.width==4&&m.height==7&&m.imageInputs&&m.imageInputs->marketStalls[0],"parent rectangle and links");
    for(unsigned n=0;n<4;++n){const auto id=m.imageInputs->marketStalls[n];const auto& child=after->buildings.at(id).state;
        need(child.building.type==62&&child.inputs.parentSlot==parent&&child.inputs.stallResourceIndex==int32_t(n),"empty child registration");}
    bool entertainment=false;for(const auto& e:after->buildings)if(e.second.state.building.type==71&&e.second.state.inputs.parentSlot==parent)entertainment=true;
    need(entertainment,"entertainment child registration");
    const auto placedDigest=surface.installedSceneDigest(),placedRevision=surface.worldRevision();
    need(!player->placeMarket(uint16_t(px),uint16_t(py))&&surface.installedSceneDigest()==placedDigest&&surface.worldRevision()==placedRevision,
         "overlapping market refuses atomically");
    const auto saved=player->appWorld(error);need(bool(saved),error);
    const auto result=writeOriginalAppWorldNew(argv[2],rootPath,*saved);need(result.state==OriginalWorldPublication::PublishedDurable,result.error);
    const auto pid=fork();need(pid>=0,"fork");if(!pid){execl(argv[0],argv[0],argv[2],argv[2],"child",static_cast<char*>(nullptr));_exit(42);}
    int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh process reload");
    std::cout<<"market placement "<<px<<","<<py<<" reload passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
