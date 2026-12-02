// SPDX-License-Identifier: MIT
// Private-snapshot check of the original per-building Working toggle.
// Manual p.54: right-click dialog, Working / Not Working, no cost, separate
// from the industry-wide switch. DATA1024 428EB0 suppresses the model's
// worker demand while common +0x6E is set; the next employment pass frees
// those workers without touching figures already dispatched.
#include "city_playback.hpp"
#include "../original_world_checkpoint_io.hpp"
#include <cstdlib>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>
using namespace game_lab;
static void need(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static size_t findSlot(const OriginalCombinedState& city,uint16_t type,int minimum,size_t skip=0){
    for(const auto& [slot,b]:city.buildings){if(b.state.building.type!=type)continue;
        if(b.state.inputs.alive!=1&&b.state.inputs.alive!=3)continue;
        if(b.state.inputs.workers<minimum)continue;
        if(skip){--skip;continue;}
        return slot;}
    throw std::runtime_error("private snapshot lacks the required building");
}
static int32_t rowAllocated(const OriginalCombinedState& city,unsigned row){
    return city.buildingContext->cityEmployment->rows[row].allocated;
}
static int32_t rowDemand(const OriginalCombinedState& city,unsigned row){
    return city.buildingContext->cityEmployment->rows[row].demand;
}
static int32_t allocatedTotal(const OriginalCombinedState& city){
    int32_t total=0;for(unsigned row=0;row<9;++row)total+=rowAllocated(city,row);return total;
}
static int childCheck(const char* path,const char* expected){
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");std::string error;
    const auto root=ResourceRoot::fromAbsolute(rootPath);
    const auto bytes=readOriginalWorldCheckpointFile(path,rootPath,error);need(bool(bytes),error.c_str());
    const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
    AppMapSurface surface(root);AppCitySessionState session;
    auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto* city=surface.cityPlaybackState();need(bool(city)&&city->buildingContext,"child city context");
    const int want=std::atoi(expected);size_t camp=0,carpenters=0;
    for(const auto& [slot,b]:city->buildings){const auto type=b.state.building.type;
        if(type==233&&b.state.inputs.workers==want&&int(b.state.inputs.laborDisabled)==(want==0)) {camp=slot;continue;}
        if(type==52&&b.state.inputs.workers>=20)++carpenters;}
    need(camp&&carpenters>=2,"child building state");
    const auto& state=city->buildings.at(camp).state;
    const auto info=player->inspectBuildingWorking(state.building.x,state.building.y);
    need(info&&info->slot==camp&&info->working==(want!=0),"child inspection");
    std::cout<<"reopen camp="<<want<<" carpenters="<<carpenters<<"\n";return 0;
}
int main(int argc,char**argv){try{
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||argc<3){std::cout<<"SKIP: data root, source and destination required\n";return 0;}
    if(std::string(argv[1])=="child")return childCheck(argv[2],argv[3]);
    const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;
    const auto bytes=readOriginalWorldCheckpointFile(argv[2],rootPath,error);need(bool(bytes),error.c_str());
    const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
    AppMapSurface surface(root);AppCitySessionState session;
    auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto* city=surface.cityPlaybackState();need(bool(city)&&city->buildingContext,"city context");
    const auto first=findSlot(*city,52,20);
    const auto second=findSlot(*city,52,20,1);
    const auto camp=findSlot(*city,233,20);
    const auto palace=findSlot(*city,82,0);
    const auto firstWorkers=city->buildings.at(first).state.inputs.workers;
    const auto secondWorkers=city->buildings.at(second).state.inputs.workers;
    const auto campWorkers=city->buildings.at(camp).state.inputs.workers;
    const auto campX=city->buildings.at(camp).state.building.x;
    const auto campY=city->buildings.at(camp).state.building.y;
    const auto palaceX=city->buildings.at(palace).state.building.x;
    const auto palaceY=city->buildings.at(palace).state.building.y;
    const auto revision=surface.worldRevision();
    need(!player->inspectBuildingWorking(palaceX,palaceY),"palace parts have no independent labor");
    need(!player->setBuildingWorking(palaceX,palaceY,false)&&surface.worldRevision()==revision,
        "ineligible toggle is atomic");
    const auto info=player->inspectBuildingWorking(campX,campY);
    need(info&&info->slot==camp&&info->working&&info->required>0,"camp inspection");
    need(info->required==campWorkers,"camp is fully staffed");

    const int32_t demand8=rowDemand(*city,8),allocated8=rowAllocated(*city,8),total=allocatedTotal(*city);
    const auto figureBuildings=city->figures.buildings->size();
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("publication test");});
    need(!player->setBuildingWorking(campX,campY,false),"failed publication is atomic");
    surface.setCityPublicationProbe({});
    const auto stopped=player->setBuildingWorking(campX,campY,false);
    need(stopped&&!*stopped,"stop request");
    city=surface.cityPlaybackState();
    need(city->buildings.at(camp).state.inputs.workers==campWorkers,"toggle does not cancel current work");
    need(city->figures.buildings->size()==figureBuildings,"toggle does not remove figures");
    need(player->inspectBuildingWorking(campX,campY)->working==false,"stopped state readable");

    // Employment is phase 25; a stop becomes visible on that phase's pass, at
    // most one city cycle later.
    unsigned steps=0;
    while(city->buildings.at(camp).state.inputs.workers!=0&&steps<60){
        need(player->step(6000000+uint64_t(steps)*1000),"step after stop");
        city=surface.cityPlaybackState();++steps;
    }
    city=surface.cityPlaybackState();need(bool(city)&&city->buildingContext,"city after stop");
    need(city->buildings.at(camp).state.inputs.workers==0,"camp workers released");
    need(city->buildings.at(first).state.inputs.workers==firstWorkers&&city->buildings.at(first).state.inputs.workers>=20,
        "first carpenter keeps its workers");
    need(city->buildings.at(second).state.inputs.workers==secondWorkers&&city->buildings.at(second).state.inputs.workers>=20,
        "second carpenter keeps its workers");
    need(rowDemand(*city,8)==demand8-info->required,"category 8 demand drops by the camp requirement");
    need(rowAllocated(*city,8)==allocated8-info->required,"category 8 allocation drops by the camp requirement");
    need(allocatedTotal(*city)==total,"released workers stay allocated elsewhere");

    const auto saved=player->appWorld(error);need(bool(saved),error.c_str());
    const auto published=writeOriginalAppWorldNew(argv[3],rootPath,*saved);
    need(published.state==OriginalWorldPublication::PublishedDurable,published.error.c_str());
    const auto reopen=[&](const char* expected)->void{
        const pid_t pid=fork();need(pid>=0,"fork");
        if(!pid){execl(argv[0],argv[0],"child",argv[3],expected,static_cast<char*>(nullptr));_exit(42);}
        int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&!WEXITSTATUS(status),"cold reopen failed");};
    reopen("0");

    const auto resumed=player->setBuildingWorking(campX,campY,true);
    need(resumed&&*resumed,"resume request");
    steps=0;
    while(city->buildings.at(camp).state.inputs.workers!=campWorkers&&steps<60){
        need(player->step(6000000+uint64_t(steps)*1000),"step after resume");
        city=surface.cityPlaybackState();++steps;
    }
    city=surface.cityPlaybackState();need(bool(city)&&city->buildingContext,"city after resume");
    need(city->buildings.at(camp).state.inputs.workers==campWorkers,"camp workers restored");
    need(city->buildings.at(first).state.inputs.workers>=20&&city->buildings.at(second).state.inputs.workers>=20,
        "carpenter guilds keep 20 workers after resume");
    need(rowDemand(*city,8)==demand8&&rowAllocated(*city,8)==allocated8,"category 8 restored");
    const auto finalSave=player->appWorld(error);need(bool(finalSave),error.c_str());
    std::remove(argv[3]);
    const auto finalPublished=writeOriginalAppWorldNew(argv[3],rootPath,*finalSave);
    need(finalPublished.state==OriginalWorldPublication::PublishedDurable,finalPublished.error.c_str());
    reopen(std::to_string(campWorkers).c_str());
    std::cout<<"carpenters="<<firstWorkers<<','<<secondWorkers<<" camp="<<campWorkers
        <<" row8="<<demand8<<"->"<<rowDemand(*city,8)<<"/"<<rowAllocated(*city,8)<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
