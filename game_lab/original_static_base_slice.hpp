#pragma once
#include "original_building_scene.hpp"

namespace game_lab {
// A deliberately narrow, non-live layer. Callers explicitly supply only
// complete, independent square stamps; never reinterpret a saved city view.
// One call can sample the same raster through the normal scene alpha picker.
struct OriginalStaticBaseSlice {
    DecodedImage image;
    OriginalSceneHit hit{};
    size_t decodedCells=0;
};
struct OriginalDisplayBases {
    OriginalMapTerrain grid;
    OriginalBuildingScene scene;
    std::vector<uint16_t> owners;
    size_t cells=0;
};
inline std::optional<OriginalDisplayBases> prepareOriginalDisplayBases(
    const OriginalMapTerrain& terrain,const std::vector<OriginalBuildingFootprint>& stamps,
    const SG3Archive& archive,FlatMapTurn turn){
    const auto crop=analyzeOriginalMap(terrain);
    if(!crop.cropValid()||stamps.size()>4000)return {};
    const auto display=[&](double x,double y){return flatMapDisplayPoint(turn,crop.cropSide,{x,y});};
    // SAV.md: (0,s-1), (0,0), (s-1,0), (s-1,s-1) for view 0,2,4,6.
    // In each display basis the draw cell is the leftmost corner. Thus
    // clockwise display selects the world SE corner (6), not view 2.
    const auto displayView=flatMapDisplayView(turn);if(!displayView)return {};
    const unsigned code=*displayView;
    const auto index=[&](unsigned x,unsigned y){return (crop.cropOrigin+y)*228u+crop.cropOrigin+x;};
    auto grid=terrain;
    for(unsigned y=0;y<crop.cropSide;++y)for(unsigned x=0;x<crop.cropSide;++x){
        const auto p=display(x,y);
        grid.flags[index(unsigned(p->x),unsigned(p->y))]=terrain.flags[index(x,y)];
    }
    OriginalBuildingProfile empty;empty.status=OriginalBuildingStatus::Complete;
    auto layer=composeOriginalBuildingScene(grid,empty,archive);
    if(!layer.accepted)return {};
    auto& s=layer.surface;
    std::vector<uint16_t> owners(terrain.flags.size());
    std::set<size_t> slots;
    size_t cells=0;
    for(const auto& f:stamps){
        // 0x5566C0 and 0x51BAC0 select invariant bases; 0x4153B0 uses
        // the original world coordinates and neighbour mask, not the
        // temporary display coordinates. No gates, composite parents,
        // animation frames, inherited terrain images or figure overlays.
        if((f.type!=53&&f.type!=72&&f.type!=231)||!f.slot||f.slot>=4000||
           !slots.insert(f.slot).second||!validOriginalBuildingFootprint(terrain,f))return {};
        const auto binding=bindOriginalBuildingBaseImage(f,"DATA/China_General.sg3",archive,f.type==231?code:0);
        const auto corner=originalBuildingDrawCorner(f,code);
        if(!binding||!corner||binding->physicalId<201||binding->physicalId-201>0x3fff||
           archive.sprites[binding->physicalId-1].mirrorOffset)return {};
        const auto draw=display(corner->first,corner->second);
        if(!draw||draw->y+1<f.size||draw->x+f.size>crop.cropSide)return {};
        for(unsigned y=0;y<f.size;++y)for(unsigned x=0;x<f.size;++x){
            const auto cell=index(unsigned(draw->x)+x,unsigned(draw->y)+1-f.size+y);
            if(owners[cell]||(grid.flags[cell]&0x80008u)!=8)return {};
            owners[cell]=uint16_t(f.slot);
            s.image[cell]=(2u<<14)|(binding->physicalId-201);
            s.subTile[cell]=f.size-1;
            s.draw[cell]=uint8_t(x+8*y+(x==0&&y+1==f.size?64:0));
            ++cells;
        }
    }
    return OriginalDisplayBases{std::move(grid),std::move(layer),std::move(owners),cells};
}
inline OriginalStaticBaseSlice renderOriginalStaticBaseSlice(
    const OriginalMapTerrain& terrain,const std::vector<OriginalBuildingFootprint>& stamps,
    const SG3Archive& archive,const std::string& companion,const OriginalMapCamera& camera,
    FlatMapTurn turn,std::optional<std::pair<unsigned,unsigned>> sample=std::nullopt){
    if(stamps.empty()||camera.zoom!=0||
       (sample&&(sample->first>=camera.width||sample->second>=camera.height)))return {};
    const auto centre=flatMapDisplayPoint(turn,terrain.activeSide,{camera.centerX,camera.centerY});
    if(!centre)return {};
    auto view=camera;view.centerX=centre->x;view.centerY=centre->y;
    auto prepared=prepareOriginalDisplayBases(terrain,stamps,archive,turn);
    if(!prepared)return {};
    auto& [grid,layer,owners,cells]=*prepared;
    const auto& s=layer.surface;
    const std::vector<MapImageGridTileset> sets{{2,&archive,companion,201}};
    auto base=renderMapImageGridViewport(grid,s,sets,view,MapImageGridOrder::View0DrawCorner);
    if(!base.image.valid()||base.stats.decodedCells!=cells)return {};
    OriginalStaticBaseSlice result;
    if(sample){
        OriginalScenePointPick pick{int(sample->first),int(sample->second),&owners};
        OriginalBuildingSceneView stats;
        if(!renderOriginalSceneOverlays(grid,layer,sets,view,stats,base.image,nullptr,nullptr,false,&pick))return {};
        result.hit=pick.hit;
    }
    result.image=std::move(base.image);result.decodedCells=cells;
    return result;
}
} // namespace game_lab
