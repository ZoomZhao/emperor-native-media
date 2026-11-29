// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
int main(int argc,char** argv){
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||(argc!=3&&argc!=4)){std::cout<<"SKIP: data root and source/reference paths required\n";return 0;}
    std::vector<uint8_t> reloadBytes;
    if(argc==4){
        if(!detail::readFile(argv[3],8u<<20,reloadBytes))return 2;
        const auto reload=decodeOriginalSave(reloadBytes);const auto data=decodeOriginalMapContainer(reloadBytes);
        OriginalBuildingUpdateContext saved(OriginalBuildingUpdateScope::AdmittedTicks,true);
        if(!originalBuildingSavedDisasterContext(data.payload,reload.terrainOffset,saved)||saved.disasters->buildingSerial!=86){
            std::cerr<<"reload serial differs from captured 86\n";return 2;}
    }
    const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;AppCityPlaybackPreferences prefs;
    if(!readAppCityPlaybackPreferences(root,prefs,error))return 2;
    std::vector<uint8_t> bytes,refBytes;
    if(!detail::readFile(argv[1],8u<<20,bytes)||!detail::readFile(argv[2],8u<<20,refBytes))return 2;
    auto save=decodeOriginalSave(bytes);auto payload=decodeOriginalMapContainer(bytes);
    auto reference=decodeOriginalSave(refBytes);auto refPayload=decodeOriginalMapContainer(refBytes);
    AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
    AppCityPlayback player(surface,save,payload.payload,prefs,1,0,false,&session);
    if(!player.prepared()){std::cerr<<player.status().error<<'\n';return 3;}
    const unsigned interval=std::max(1u,player.status().intervalMs);
    for(unsigned n=1;n<=43;++n)if(!player.step(uint64_t(n)*interval)){
        std::cerr<<"refusal "<<n<<" "<<player.status().refusal<<'\n';return 4;}
    auto before=surface.installedSceneDigest();auto revision=surface.worldRevision();
    if(player.placeInspectorTower(0,0)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=before){
        std::cerr<<"invalid placement not atomic\n";return 5;}
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("injected publication failure");});
    if(player.placeInspectorTower(49,63)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=before){
        std::cerr<<"publication failure not atomic\n";return 5;}
    surface.setCityPublicationProbe({});
    if(!player.placeInspectorTower(49,63)){std::cerr<<"placement refused\n";return 6;}
    if(surface.cityPlaybackState()->buildingContext->disasters->buildingSerial!=73){
        std::cerr<<"created serial differs\n";return 5;}
    revision=surface.worldRevision();before=surface.installedSceneDigest();
    if(player.placeInspectorTower(49,63)||surface.worldRevision()!=revision||surface.installedSceneDigest()!=before){
        std::cerr<<"occupied placement not atomic\n";return 5;}
    for(unsigned n=44;n<=46;++n)if(!player.step(uint64_t(n)*interval)){
        std::cerr<<"refusal "<<n<<" "<<player.status().refusal<<'\n';return 7;}
    const auto refInputs=originalBuildingUpdateInputs(refPayload.payload,reference.buildings);
    if(!refInputs||!refInputs->count(72)||!surface.cityPlaybackState()->buildings.count(72))return 8;
    const auto& actual=surface.cityPlaybackState()->buildings.at(72).state.inputs;const auto& expected=refInputs->at(72);
    unsigned differences=0;
#define CHECK(field) if(actual.field!=expected.field){std::cerr<<#field<<" differs\n";++differences;}
    CHECK(alive);CHECK(identity);CHECK(serialLowWord);CHECK(faction);CHECK(enabled);CHECK(random);CHECK(direction);CHECK(model);CHECK(workers);
    CHECK(distance);CHECK(roadX);CHECK(roadY);CHECK(network);CHECK(primaryFigure);CHECK(fireRisk);CHECK(damageRisk);
    CHECK(burning);CHECK(modelDesirability);CHECK(modelUpgrade);CHECK(supplierStatus);CHECK(hookIndustry);
    CHECK(output);CHECK(byte52);CHECK(upgrade);CHECK(residents);CHECK(free);CHECK(migrant);CHECK(available);
    CHECK(laborCountdown);CHECK(operational);CHECK(parent);CHECK(suppression);CHECK(laborDisabled);CHECK(employmentCategory);
    CHECK(houseWater);CHECK(houseService);CHECK(spawnCounter);CHECK(spawnAux);CHECK(roadFailure);CHECK(word30);CHECK(word34);
    CHECK(stock);CHECK(houseInUse);CHECK(desirability);CHECK(desirabilityBonus);CHECK(word92);CHECK(fireproof);
    CHECK(fireDirection);CHECK(fireSuppressed);CHECK(watchRisk);CHECK(sentimentFoodDelay);CHECK(sentimentBuildingWeight);
    CHECK(modelDesirabilityBonus);CHECK(nextPart);
    if(actual.hookIndustry&&expected.hookIndustry)for(size_t z=0;z<126;++z)if((*actual.hookIndustry)[z]!=(*expected.hookIndustry)[z])
        std::cerr<<"tail offset="<<z<<" actual="<<int((*actual.hookIndustry)[z])<<" expected="<<int((*expected.hookIndustry)[z])<<"\n";
#undef CHECK
    const auto& city=*surface.cityPlaybackState();const auto& ground=*reference.layers.ground;
    OriginalBuildingUpdateContext refCity(OriginalBuildingUpdateScope::AdmittedTicks,true);
    if(!originalBuildingSavedCityContext(refPayload.payload,reference.sizeOffset,refCity))return 8;
    if(city.buildingContext->treasury!=refCity.treasury){std::cerr<<"treasury differs\n";++differences;}
    if(city.buildingContext->accounting->buckets->expense10534!=refCity.accounting->buckets->expense10534){std::cerr<<"expense differs\n";++differences;}
    size_t buildingDifferences=0;
    for(const auto& [slot,input]:*refInputs){auto found=city.buildings.find(slot);if(found==city.buildings.end()){++buildingDifferences;continue;}
        const auto& got=found->second.state.inputs;
        if(got.alive!=input.alive||got.identity!=input.identity||got.workers!=input.workers||
           got.enabled!=input.enabled||got.primaryFigure!=input.primaryFigure||got.fireRisk!=input.fireRisk||got.damageRisk!=input.damageRisk)++buildingDifferences;}
    if(buildingDifferences){std::cerr<<"building common differences="<<buildingDifferences<<"\n";differences+=buildingDifferences;}
    size_t figureDifferences=0;
    for(const auto& ref:reference.layers.figures->slots){const auto found=city.figures.figures.find(ref.slot);if(found==city.figures.figures.end()){++figureDifferences;continue;}
        const auto& got=found->second;
        if(got.alive!=ref.alive||got.type!=ref.type||got.action!=ref.action||got.x!=ref.x||got.y!=ref.y||
           got.route!=ref.route||got.routeCursor!=ref.routeCursor||got.progress!=ref.progress||got.owner!=ref.owner||got.delivery!=ref.delivery)++figureDifferences;}
    if(figureDifferences){std::cerr<<"figure differences="<<figureDifferences<<"\n";differences+=figureDifferences;}
    for(unsigned y=63;y<65;++y)for(unsigned x=49;x<51;++x){const auto cell=*city.figures.cropBase+228*y+x;
        if(city.figures.terrain[cell]!=reference.terrain.flags[cell]||city.figures.buildingOwners[cell]!=ground.owner[cell]||
           city.buildingContext->resourceGrowth->surface.image[cell]!=34185||
           city.buildingContext->resourceGrowth->surface.draw[cell]!=ground.state.draw[cell]||
           city.buildingContext->resourceGrowth->surface.subTile[cell]!=ground.state.subTile[cell]){
            std::cerr<<"cell "<<cell<<" image "<<city.buildingContext->resourceGrowth->surface.image[cell]<<"/"<<34185<<" draw "<<int(city.buildingContext->resourceGrowth->surface.draw[cell])<<"/"<<int(ground.state.draw[cell])<<" subtile "<<int(city.buildingContext->resourceGrowth->surface.subTile[cell])<<"/"<<int(ground.state.subTile[cell])<<"\n";++differences;}}
    size_t groundDifferences=0;
    for(size_t cell=0;cell<51984;++cell)if(city.figures.terrain[cell]!=reference.terrain.flags[cell]||
        city.figures.buildingOwners[cell]!=ground.owner[cell]||
        city.buildingContext->resourceGrowth->surface.draw[cell]!=ground.state.draw[cell]||
        city.buildingContext->resourceGrowth->surface.subTile[cell]!=ground.state.subTile[cell])++groundDifferences;
    if(groundDifferences){std::cerr<<"ground differences="<<groundDifferences<<"\n";differences+=groundDifferences;}
    if(argc==4){
        const auto reload=decodeOriginalSave(reloadBytes);const auto data=decodeOriginalMapContainer(reloadBytes);
        AppMapSurface reloadedSurface(root);AppCitySessionState reloadedSession;reloadedSession.crtRandom=1;
        AppCityPlayback reloaded(reloadedSurface,reload,data.payload,prefs,1,0,false,&reloadedSession);
        if(!reloaded.prepared())return 10;
        const auto* initial=reloadedSurface.cityPlaybackState();
        const auto& context=*initial->buildingContext;const auto slot=context.disasters->freeBuildingSlots->front();
        if(slot==86||context.disasters->buildingSerial!=86)return 11;
        bool placed=false;const unsigned side=*context.activeSide;
        for(unsigned y=0;!placed&&y+1<side;++y)for(unsigned x=0;!placed&&x+1<side;++x){
            const auto cell=*context.cropBase+228*y+x;
            if(context.terrain->at(cell)!=0x80||context.terrain->at(cell+1)!=0x80||
               context.terrain->at(cell+228)!=0x80||context.terrain->at(cell+229)!=0x80||
               context.terrainOwners->at(cell)||context.terrainOwners->at(cell+1)||
               context.terrainOwners->at(cell+228)||context.terrainOwners->at(cell+229))continue;
            placed=reloaded.placeInspectorTower(uint16_t(x),uint16_t(y));
        }
        if(!placed){std::cerr<<"different-slot placement refused\n";return 12;}
        const auto& made=reloadedSurface.cityPlaybackState()->buildings.at(slot).state.inputs;
        if(made.identity!=slot||made.serialLowWord!=86||reloadedSurface.cityPlaybackState()->buildingContext->disasters->buildingSerial!=87){
            std::cerr<<"slot and serial allocation mismatch\n";return 13;}
    }
    std::cout<<"N46 differences="<<differences<<'\n';return differences?9:0;
}
