// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../original_world_checkpoint_io.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>
using namespace game_lab;
static void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static std::string guilds(const OriginalCombinedState& city){
    std::ostringstream out;unsigned count[3]={};
    for(const auto& [id,b]:city.buildings){const auto type=b.state.building.type;
        const int index=type==52?0:type==235?1:type==233?2:-1;if(index<0||(b.state.inputs.alive!=1&&b.state.inputs.alive!=3))continue;
        ++count[index];const auto worker=b.state.inputs.workers;
        need(city.buildingContext->buildingInputs->at(id).workers==worker,"building pool workers differ");
        need(city.figures.buildings->at(id).workers==worker,"figure building workers differ");
        if(city.buildingContext->buildingLinks)need(city.buildingContext->buildingLinks->at(id).workers==worker,"context link workers differ");
        if(b.state.production)need(b.state.production->workers==worker,"production workers differ");
        out<<id<<':'<<type<<':'<<worker<<',';
    }
    need(count[0]>=2&&count[2],"city needs two carpenter guilds and a laborers camp");return out.str();
}
int main(int argc,char**argv){try{
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||argc<4){std::cout<<"SKIP: data root, source and destination required\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;
    const auto bytes=readOriginalWorldCheckpointFile(argv[2],rootPath,error);need(bool(bytes),error.c_str());
    const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
    AppMapSurface surface(root);AppCitySessionState session;
    auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto priority=player->laborPriorities();need(bool(priority),"priority read");
    const auto& initial=*surface.cityPlaybackState();need(initial.buildingContext&&initial.figures.goods,"city context");
    const auto beforeRandom=initial.process.randomHistory;const auto beforeCrt=initial.process.crtRandom;
    const auto beforeMarket=initial.figures.marketClockCursor;const auto beforeFarmer=initial.buildingContext->farmerClockCursor;
    const auto beforePhase=initial.phase;std::array<int32_t,9> demands{};
    for(unsigned row=0;row<9;++row)demands[row]=initial.buildingContext->cityEmployment->rows[row].demand;
    if(std::string(argv[1])=="child"){
        need(argc==5&&priority->at(8)==5,"priority restored");
        need(initial.buildingContext->goods&&initial.buildingContext->goods->industryPriority[8]==5&&initial.figures.goods->industryPriority[8]==5,"priority mirrors restored");
        need(guilds(initial)==argv[4],"cold restart worker counts differ");
        std::cout<<"cold restart row8=5 workers="<<guilds(initial)<<"\n";return 0;
    }
    const auto before=guilds(initial);const auto revision=surface.worldRevision();
    need(!player->adjustLaborPriority(9,1)&&!player->adjustLaborPriority(8,0)&&surface.worldRevision()==revision,"invalid controls are atomic");
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("publication test");});
    if(priority->at(8)<5)need(!player->adjustLaborPriority(8,1)&&surface.worldRevision()==revision,"failed publication is atomic");
    surface.setCityPublicationProbe({});
    int value=priority->at(8);while(value<5){const auto result=player->adjustLaborPriority(8,1);need(bool(result),"priority increase failed");need(*result==++value,"increase must change by one");}
    for(unsigned row=0;row<9;++row){const auto values=player->laborPriorities();need(bool(values),"all priority rows available");
        const int before=values->at(row),direction=before<5?1:-1;
        const auto changed=player->adjustLaborPriority(row,direction);need(changed&&*changed==before+direction,"row adjustment");
        const auto restored=player->adjustLaborPriority(row,-direction);need(restored&&*restored==before,"row restoration");}
    const auto invalidRevision=surface.worldRevision();
    need(!player->adjustLaborPriority(9,1)&&!player->adjustLaborPriority(0,0)&&surface.worldRevision()==invalidRevision,"invalid action is atomic");
    const auto after=guilds(*surface.cityPlaybackState());const auto& city=*surface.cityPlaybackState();
    need(city.buildingContext->goods&&city.buildingContext->goods->industryPriority[8]==5&&city.figures.goods->industryPriority[8]==5,"priority mirrors");
    need(city.process.crtRandom==beforeCrt&&city.figures.marketClockCursor==beforeMarket&&
         city.buildingContext->farmerClockCursor==beforeFarmer&&city.phase==beforePhase,"priority action consumed historical inputs");
    need(bool(city.process.randomHistory)==bool(beforeRandom),"random history presence changed");
    if(beforeRandom)need(city.process.randomHistory->ring==beforeRandom->ring&&city.process.randomHistory->cursor==beforeRandom->cursor&&
        city.process.randomHistory->previous7==beforeRandom->previous7,"random history changed");
    for(unsigned row=0;row<9;++row)need(city.buildingContext->cityEmployment->rows[row].demand==demands[row],"saved demand changed");

    const auto fullRevision=surface.worldRevision();need(!player->adjustLaborPriority(8,1)&&surface.worldRevision()==fullRevision,"upper bound is atomic");
    const auto saved=player->appWorld(error);need(bool(saved),error.c_str());
    const auto published=writeOriginalAppWorldNew(argv[3],rootPath,*saved);need(published.state==OriginalWorldPublication::PublishedDurable,published.error.c_str());
    const pid_t pid=fork();need(pid>=0,"fork");if(!pid){execl(argv[0],argv[0],"child",argv[3],"-",after.c_str(),static_cast<char*>(nullptr));_exit(42);}
    int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&!WEXITSTATUS(status),"cold restart failed");
    std::cout<<"before="<<before<<" after="<<after<<" row8="<<value<<"\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
