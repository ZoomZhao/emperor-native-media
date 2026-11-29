// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../asset_bytes.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
using namespace game_lab;
namespace {
struct Planes {
    std::vector<uint32_t> terrain,surfaceTerrain,image,irrigationImage,figureTerrain,movementTerrain;
    std::vector<uint8_t> draw,subTile,irrigationSubTile;std::vector<uint16_t> movement;
    int32_t treasury=0,expense=0;
};
Planes planes(const AppMapSurface& surface){
    const auto& city=*surface.cityPlaybackState();const auto& c=*city.buildingContext;const auto& s=c.resourceGrowth->surface;
    return {*c.terrain,s.terrain,s.image,c.irrigation->image,city.figures.terrain,*city.rebuiltMovementTerrain,
            s.draw,s.subTile,c.irrigation->subTile,c.movement->cells,*c.treasury,c.accounting->buckets->expense10534};
}
template<class T> size_t differing(const std::vector<T>& a,const std::vector<T>& b,size_t except){
    size_t n=0;for(size_t i=0;i<a.size();++i)n+=i!=except&&a[i]!=b[i];return n;
}
size_t changedPixels(const DecodedImage& a,const DecodedImage& b){
    size_t n=0;for(size_t i=0;i<a.pixelsBGRA.size();++i)n+=a.pixelsBGRA[i]!=b.pixelsBGRA[i];return n;
}
}
int main(int argc,char** argv){
    const char* rootPath=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!rootPath||argc!=2){std::cout<<"SKIP: data root and source path required\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(rootPath);std::string error;AppCityPlaybackPreferences prefs;
    if(!readAppCityPlaybackPreferences(root,prefs,error))return 2;
    std::vector<uint8_t> bytes;if(!detail::readFile(argv[1],8u<<20,bytes))return 2;
    auto save=decodeOriginalSave(bytes);auto payload=decodeOriginalMapContainer(bytes);
    AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
    AppCityPlayback player(surface,save,payload.payload,prefs,1,0,false,&session);
    if(!player.prepared()){std::cerr<<player.status().error<<'\n';return 3;}
    const unsigned interval=std::max(1u,player.status().intervalMs);unsigned n=0;
    const auto step=[&](unsigned count){for(unsigned k=0;k<count;++k){++n;if(!player.step(uint64_t(n)*interval)){
        std::cerr<<"refusal "<<n<<" "<<player.status().refusal<<'\n';return false;}}return true;};
    if(!step(2))return 4;
    const size_t base=*surface.cityPlaybackState()->buildingContext->cropBase;
    const auto at=[&](unsigned x,unsigned y){return base+x+228u*y;};
    unsigned checks=0;
    const auto refused=[&](uint16_t x,uint16_t y,const char* what){
        const auto digest=surface.installedSceneDigest();const auto revision=surface.worldRevision();const auto before=planes(surface);
        const bool ok=!player.clearTrees(x,y)&&surface.worldRevision()==revision&&surface.installedSceneDigest()==digest;
        const auto after=planes(surface);
        if(!ok||after.terrain!=before.terrain||after.image!=before.image||after.draw!=before.draw||after.treasury!=before.treasury||
           after.expense!=before.expense){std::cerr<<what<<" not refused atomically\n";return false;}
        ++checks;return true;
    };
    if(!refused(0,0,"map edge")||!refused(49,55,"meadow")||!refused(51,55,"road"))return 5;
    surface.setCityPublicationProbe([](const char*){throw std::runtime_error("injected publication failure");});
    if(!refused(49,56,"publication failure"))return 5;
    surface.setCityPublicationProbe({});
    OriginalMapCamera camera;camera.centerX=49;camera.centerY=56;
    const auto shown=surface.renderSavedBuildings(camera);if(!shown.image.valid())return 6;
    // N186 original: 4B3659 terrain 129->128, 53EF16 image 49173, draw 0x40,
    // subTile 0, movement 0x10, 4B25D9 charge 2 with flags 4.
    const struct {unsigned x,y;uint32_t image;} cells[]={{49,56,49173},{49,58,0},{50,58,0}};
    const auto cleared=[&](unsigned x,unsigned y,uint32_t image){
        const size_t cell=at(x,y);const auto before=planes(surface);const auto revision=surface.worldRevision();
        if(!player.clearTrees(uint16_t(x),uint16_t(y))){std::cerr<<"clear refused at "<<x<<","<<y<<"\n";return false;}
        const auto after=planes(surface);
        const bool cellOk=before.terrain[cell]==0x81&&after.terrain[cell]==0x80&&after.surfaceTerrain[cell]==0x80&&
            after.figureTerrain[cell]==0x80&&after.movementTerrain[cell]==0x80&&(after.image[cell]>>14)==3&&
            (!image||after.image[cell]==image)&&after.irrigationImage[cell]==after.image[cell]&&after.draw[cell]==0x40&&
            after.subTile[cell]==0&&after.irrigationSubTile[cell]==0&&after.movement[cell]==0x10;
        const size_t others=differing(before.terrain,after.terrain,cell)+differing(before.surfaceTerrain,after.surfaceTerrain,cell)+
            differing(before.image,after.image,cell)+differing(before.irrigationImage,after.irrigationImage,cell)+
            differing(before.figureTerrain,after.figureTerrain,cell)+differing(before.movementTerrain,after.movementTerrain,cell)+
            differing(before.draw,after.draw,cell)+differing(before.subTile,after.subTile,cell)+
            differing(before.irrigationSubTile,after.irrigationSubTile,cell)+differing(before.movement,after.movement,size_t(-1));
        std::cout<<"cleared ("<<x<<","<<y<<") image="<<after.image[cell]<<" treasury="<<before.treasury<<"->"<<after.treasury
                 <<" expense10534="<<before.expense<<"->"<<after.expense<<" other_cell_writes="<<others<<"\n";
        if(!cellOk||others||after.treasury!=before.treasury-2||after.expense!=before.expense+2||
           surface.worldRevision()!=revision+1){std::cerr<<"clear state differs at "<<x<<","<<y<<"\n";return false;}
        ++checks;return true;
    };
    if(!cleared(cells[0].x,cells[0].y,cells[0].image))return 7;
    const auto next=surface.renderSavedBuildings(camera);
    if(!next.image.valid()||next.bases.decodeFailures||next.groundUnresolved||next.overlayDecodeFailures||next.overlayInvalid||
       next.image.width!=shown.image.width||next.image.height!=shown.image.height){std::cerr<<"next frame invalid\n";return 8;}
    const size_t changed=changedPixels(shown.image,next.image);std::cout<<"next frame changed_pixels="<<changed<<"\n";
    if(!changed){std::cerr<<"tree still drawn\n";return 8;}
    ++checks;
    if(!refused(49,56,"cleared cell"))return 5;
    if(!player.placeInspectorTower(49,55)){std::cerr<<"inspector tower refused\n";return 9;}
    if(!refused(49,55,"owned cell"))return 5;
    if(!cleared(cells[1].x,cells[1].y,0)||!cleared(cells[2].x,cells[2].y,0))return 7;
    if(!player.placeStoneworks(49,58)){std::cerr<<"stoneworks refused\n";return 9;}
    if(!step(5))return 10;
    const auto& city=*surface.cityPlaybackState();
    const auto owner=[&](unsigned x,unsigned y){return city.buildingContext->terrainOwners->at(at(x,y));};
    if(!owner(49,55)||owner(49,56)!=owner(49,55)||!owner(49,58)||owner(50,59)!=owner(49,58)){std::cerr<<"buildings missing\n";return 10;}
    const auto later=surface.renderSavedBuildings(camera);
    if(!later.image.valid()||later.bases.decodeFailures||later.groundUnresolved){std::cerr<<"later frame invalid\n";return 10;}
    checks+=2;
    std::cout<<"{\"passed\":true,\"tree_clear_integration_checks\":"<<checks<<",\"updates\":"<<n<<"}\n";
    return 0;
}
