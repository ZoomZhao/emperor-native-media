// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
int main(int argc,char** argv){
    const auto* dataRoot=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!dataRoot||(argc!=3&&argc!=4&&argc!=5)){std::cout<<"SKIP: data root, source and reference required\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(dataRoot);std::string error;AppCityPlaybackPreferences preferences;
    if(!readAppCityPlaybackPreferences(root,preferences,error))return 2;
    std::vector<uint8_t> bytes,referenceBytes;
    if(!detail::readFile(argv[1],8u<<20,bytes)||!detail::readFile(argv[2],8u<<20,referenceBytes))return 2;
    const auto save=decodeOriginalSave(bytes),reference=decodeOriginalSave(referenceBytes);
    const auto payload=decodeOriginalMapContainer(bytes),refPayload=decodeOriginalMapContainer(referenceBytes);
    AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
    AppCityPlayback player(surface,save,payload.payload,preferences,1,0,false,&session);
    if(!player.prepared()){std::cerr<<"prepare: "<<player.status().error<<'\n';return 3;}
    const auto* before=surface.cityPlaybackState();const auto& c=*before->buildingContext;
    if(!c.disasters||!c.disasters->freeBuildingSlots||c.disasters->freeBuildingSlots->empty()||!c.accounting||!c.treasury)return 4;
    const auto slot=c.disasters->freeBuildingSlots->front();const auto serial=*c.disasters->buildingSerial;
    const auto money=*c.treasury,expenses=c.accounting->buckets->expense10534;
    const auto expensesOther=c.accounting->expensesOther;
    const auto digest=surface.installedSceneDigest(),revision=surface.worldRevision();
    if(player.placeIronworks(0,0)||surface.installedSceneDigest()!=digest||surface.worldRevision()!=revision){std::cerr<<"invalid transaction changed scene\n";return 5;}
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("fault");});
    if(player.placeIronworks(43,73)||surface.installedSceneDigest()!=digest||surface.worldRevision()!=revision){std::cerr<<"fault changed scene\n";return 5;}
    surface.setCityPublicationProbe({});
    if(!player.placeIronworks(43,73)){std::cerr<<"ironworks placement refused\n";return 6;}
    const auto& city=*surface.cityPlaybackState();const auto& state=city.buildings.at(slot).state;
    if(state.building.type!=40||state.building.size!=3||state.inputs.identity!=slot||state.inputs.serialLowWord!=uint16_t(serial)||
       state.inputs.output!=15||!state.inputs.hookIndustry||!state.production||
       *city.buildingContext->treasury!=money-90||city.buildingContext->accounting->buckets->expense10534!=expenses+90||
       city.buildingContext->accounting->expensesOther!=expensesOther+90){
        std::cerr<<"created record or ledger mismatch\n";return 7;}
    const auto after=surface.installedSceneDigest(),rev=surface.worldRevision();
    if(after==digest||player.placeIronworks(43,73)||surface.installedSceneDigest()!=after||surface.worldRevision()!=rev){std::cerr<<"overlap not atomic\n";return 8;}
    const auto found=std::find_if(reference.buildings.footprints.begin(),reference.buildings.footprints.end(),[](const auto& f){return f.type==40;});
    const auto inputs=originalBuildingUpdateInputs(refPayload.payload,reference.buildings);
    const auto production=originalBuildingProductionInputs(refPayload.payload,reference.buildings);
    if(found==reference.buildings.footprints.end()||!inputs||!inputs->count(found->slot)||
       !production||!production->count(found->slot))return 9;
    const auto& expected=inputs->at(found->slot);unsigned mismatch=0;
#define CHECK(field) if(state.inputs.field!=expected.field){std::cerr<<#field<<" differs\n";++mismatch;}
    CHECK(alive);CHECK(faction);CHECK(enabled);CHECK(output);CHECK(random);CHECK(direction);CHECK(hookIndustry);
    CHECK(model);CHECK(operational);CHECK(workers);CHECK(distance);CHECK(roadX);CHECK(roadY);CHECK(network);
    CHECK(primaryFigure);CHECK(fireRisk);CHECK(damageRisk);CHECK(sentimentBuildingWeight);CHECK(modelUpgrade);
#undef CHECK
    const auto& expectedProduction=production->at(found->slot);
    if(state.production->industry!=expectedProduction.industry||state.production->primaryResource!=expectedProduction.primaryResource||
       state.production->operational!=expectedProduction.operational||state.production->primaryStock!=expectedProduction.primaryStock||
       state.production->secondaryResource!=expectedProduction.secondaryResource||state.production->secondaryStock!=expectedProduction.secondaryStock||
       state.production->workers!=expectedProduction.workers||state.production->enabled!=expectedProduction.enabled){
        std::cerr<<"industrial data differs\n";++mismatch;}
    const auto& ground=*reference.layers.ground;const auto& surfaceState=city.buildingContext->resourceGrowth->surface;
    for(unsigned dy=0;dy<3;++dy)for(unsigned dx=0;dx<3;++dx){auto cell=*city.figures.cropBase+228*(73+dy)+43+dx;
        if(surfaceState.image[cell]!=35265||city.figures.terrain[cell]!=reference.terrain.flags[cell]||ground.owner[cell]!=found->slot||city.figures.buildingOwners[cell]!=slot||
           surfaceState.draw[cell]!=ground.state.draw[cell]||surfaceState.subTile[cell]!=ground.state.subTile[cell]||
           surfaceState.feature[cell]!=ground.state.feature[cell]||surfaceState.randomByte[cell]!=ground.state.randomByte[cell]||
           surfaceState.fertility[cell]!=ground.state.fertility[cell]||surfaceState.roadDistance[cell]!=ground.state.roadDistance[cell]){
            std::cerr<<"footprint cell "<<cell<<" differs\n";++mismatch;}}
    const auto interval=std::max(1u,player.status().intervalMs);
    const unsigned steps=argc>=4?unsigned(std::stoul(argv[3])):3;
    for(unsigned n=1;n<=steps;++n)if(!player.step(uint64_t(n)*interval)){std::cerr<<"later playback refusal "<<n<<" "<<player.status().refusal<<'\n';return 10;}
    if(argc==5){
        std::vector<uint8_t> laterBytes;if(!detail::readFile(argv[4],8u<<20,laterBytes))return 12;
        const auto later=decodeOriginalSave(laterBytes);const auto data=decodeOriginalMapContainer(laterBytes);
        const auto laterInputs=originalBuildingUpdateInputs(data.payload,later.buildings);
        const auto laterBuilding=std::find_if(later.buildings.footprints.begin(),later.buildings.footprints.end(),[](const auto& f){return f.type==40;});
        if(!laterInputs||laterBuilding==later.buildings.footprints.end()||!laterInputs->count(laterBuilding->slot))return 12;
        const auto& expectedLater=laterInputs->at(laterBuilding->slot);
        const auto& got=surface.cityPlaybackState()->buildings.at(slot).state.inputs;
        if(got.distance!=expectedLater.distance||got.roadX!=expectedLater.roadX||got.roadY!=expectedLater.roadY||got.network!=expectedLater.network){
            std::cerr<<"later road differs: "<<got.roadX<<","<<got.roadY<<"/"<<expectedLater.roadX<<","<<expectedLater.roadY
                     <<" distance "<<got.distance<<"/"<<expectedLater.distance<<" network "<<int(got.network)<<"/"<<int(expectedLater.network)<<"\n";++mismatch;}
    }
    std::cout<<"ironworks differences="<<mismatch<<" slot="<<slot<<" serial="<<serial<<"\n";return mismatch?11:0;
}
