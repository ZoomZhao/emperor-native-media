// SPDX-License-Identifier: MIT
// Fractional zoom, construction ghost sprites, placement validity and drag
// paths. Synthetic checks always run; GameData checks read
// EMPEROR_GAMEDATA_ROOT and print SKIP when it is unset.
#include "building_preview_helper.hpp"
#include "map_surface.hpp"
#include "../original_pak.hpp"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>

using namespace game_lab;
namespace {
int checks=0;
void need(bool ok,const std::string& what){
    ++checks;
    if(!ok){std::cerr<<"FAIL: "<<what<<"\n";std::exit(1);}
}
size_t opaque(const DecodedImage& image){
    return size_t(std::count_if(image.pixelsBGRA.begin(),image.pixelsBGRA.end(),[](uint32_t p){return (p>>24)!=0;}));
}
bool sameImage(const DecodedImage& a,const DecodedImage& b){
    return a.valid()&&b.valid()&&a.width==b.width&&a.height==b.height&&a.pixelsBGRA==b.pixelsBGRA;
}
// Exact 2x2 box average of a scale-1 frame rendered at twice the size.
bool halfOfDouble(const DecodedImage& half,const DecodedImage& full){
    if(!half.valid()||!full.valid()||full.width!=2*half.width||full.height!=2*half.height)return false;
    for(uint32_t y=0;y<half.height;++y)for(uint32_t x=0;x<half.width;++x){
        float acc[4]={0,0,0,0};
        for(uint32_t yy=0;yy<2;++yy)for(uint32_t xx=0;xx<2;++xx){
            const uint32_t p=full.pixelsBGRA[size_t(2*y+yy)*full.width+2*x+xx];
            for(unsigned c=0;c<4;++c)acc[c]+=0.25f*float((p>>(8*c))&255u);
        }
        const uint32_t got=half.pixelsBGRA[size_t(y)*half.width+x];
        for(unsigned c=0;c<4;++c){
            const int want=int(std::floor(acc[c]+.5f)),have=int((got>>(8*c))&255u);
            if(std::abs(want-have)>1)return false;
        }
    }
    return true;
}
constexpr double zooms[]={0.5,0.75,1.0,1.5,2.0};

OriginalMapTerrain syntheticTerrain(){
    OriginalMapTerrain t;t.activeSide=84;t.flags.assign(228u*228u,0x80000u);
    const uint32_t origin=(228-84)/2;
    for(uint32_t y=0;y<84;++y)for(uint32_t x=0;x<84;++x)t.flags[size_t(y+origin)*228+x+origin]=0x80u;
    return t;
}
void setFlag(OriginalMapTerrain& t,int x,int y,uint32_t flags){t.flags[size_t(y+72)*228+size_t(x+72)]=flags;}
OriginalTerrainState stateFor(const OriginalMapTerrain& t){
    OriginalTerrainState s;const size_t n=OriginalTerrainState::cells;
    s.image.assign(n,0);s.draw.assign(n,0);s.terrain=t.flags;s.feature.assign(n,0);s.subTile.assign(n,0);
    s.randomByte.assign(n,0);s.gF05160.assign(n,0);s.gEAC3F0.assign(n,0);s.roadDistance.assign(n,0);
    s.fertility.assign(n,0);s.gBEBF3A.assign(n,0);s.gBF8A4A.assign(n,0);
    return s;
}
std::vector<BuildingPreviewCell> cells(std::initializer_list<BuildingPreviewCell> list){return list;}

void syntheticZoom(){
    const auto terrain=syntheticTerrain();
    for(double z:zooms){
        OriginalMapCamera c;c.centerX=41.5;c.centerY=40.25;c.width=640;c.height=480;c.zoom=z;
        need(originalMapZoomValid(c)&&originalMapEffectiveScale(c)==z,"zoom accepted");
        double worst=0;
        for(int y=0;y<84;y+=7)for(int x=0;x<84;x+=5){
            const auto p=originalMapProjectTile(c,x+.3,y-.2);const auto q=originalMapUnprojectPoint(c,p.x,p.y);
            worst=std::max({worst,std::abs(q.x-(x+.3)),std::abs(q.y-(y-.2))});
            const auto centre=projectOriginalMapCell(terrain,c,uint32_t(x),uint32_t(y));
            if(centre&&centre->x>=0&&centre->y>=0&&centre->x<c.width&&centre->y<c.height){
                const auto hit=originalMapCellAtPoint(terrain,c,centre->x,centre->y);
                need(hit&&hit->first==uint32_t(x)&&hit->second==uint32_t(y),"picking returns the projected cell at zoom "+std::to_string(z));
            }
        }
        need(worst<0.01,"projection round trip < 0.01 tile at zoom "+std::to_string(z));
        const auto image=renderOriginalMapSpatialFlags(terrain,c,-1);
        need(image.valid()&&image.width==640&&image.height==480&&opaque(image)>640u*480u/4,"zoomed diagnostic frame is non-empty");
    }
    OriginalMapCamera base;base.centerX=41.5;base.centerY=40.25;base.width=400;base.height=300;
    auto one=base;one.zoom=1.0;
    need(sameImage(renderOriginalMapSpatialFlags(terrain,base,-1),renderOriginalMapSpatialFlags(terrain,one,-1)),"zoom 1.0 is identical to the integer path");
    auto two=base;two.scale=2;auto twoZoom=base;twoZoom.zoom=2.0;
    need(sameImage(renderOriginalMapSpatialFlags(terrain,two,-1),renderOriginalMapSpatialFlags(terrain,twoZoom,-1)),"zoom 2.0 is identical to scale 2");
    auto half=base;half.zoom=0.5;auto full=base;full.width=800;full.height=600;
    need(halfOfDouble(renderOriginalMapSpatialFlags(terrain,half,-1),renderOriginalMapSpatialFlags(terrain,full,-1)),
        "zoom 0.5 is the exact 2x2 box average of the scale-1 frame");
    auto big=base;big.width=2048;big.height=1200;big.zoom=0.5;
    const auto chunked=renderOriginalMapZoomed(big,[](const OriginalMapCamera& c){DecodedImage i;i.width=c.width;i.height=c.height;i.pixelsBGRA.assign(size_t(c.width)*c.height,0xff000000u);return i;});
    need(chunked.chunks>1&&!chunked.refusedChunks&&chunked.image.width==2048&&opaque(chunked.image)==2048u*1200u,"wide zoom-out splits into chunks with no seams");
    auto bad=base;bad.zoom=0.3;need(!originalMapZoomValid(bad)&&!renderOriginalMapSpatialFlags(terrain,bad,-1).valid(),"zoom below 0.5 refuses");
    bad.zoom=std::nan("");need(!originalMapZoomValid(bad),"NaN zoom refuses");
    need(originalMapZoomStep(base,-1)==0.75&&originalMapZoomStep(base,1)==1.5,"zoom steps around 1");
    auto low=base;low.zoom=0.5;need(originalMapZoomStep(low,-1)==0.5,"zoom step clamps at 0.5");
}

void syntheticPaths(){
    need(buildingPreviewLPath(10,10,13,12)==cells({{10,10},{11,10},{12,10},{13,10},{13,11},{13,12}}),"horizontal-first L path");
    need(buildingPreviewLPath(10,10,13,12,false)==cells({{10,10},{10,11},{10,12},{11,12},{12,12},{13,12}}),"vertical-first L path");
    need(buildingPreviewLPath(5,5,3,4)==cells({{5,5},{4,5},{3,5},{3,4}}),"reverse L path");
    need(buildingPreviewLPath(7,7,7,7)==cells({{7,7}}),"single-cell path");
    need(buildingPreviewSnappedGrid(20,20,25,21,2,2)==cells({{20,20},{22,20},{24,20}}),"2x2 housing row");
    need(buildingPreviewSnappedGrid(20,20,17,23,2,2)==cells({{20,20},{18,20},{20,22},{18,22}}),"2x2 housing block toward negative x");
    need(buildingPreviewSnappedGrid(3,3,5,4,1,1)==cells({{3,3},{4,3},{5,3},{3,4},{4,4},{5,4}}),"1x1 field sweep");
    need(buildingPreviewRect(4,4,3,5)==cells({{3,4},{4,4},{3,5},{4,5}}),"demolish rectangle");
    need(buildingPreviewDragShape(22)==BuildingPreviewDragShape::LPath&&buildingPreviewDragShape(129)==BuildingPreviewDragShape::LPath&&
        buildingPreviewDragShape(202)==BuildingPreviewDragShape::LPath&&buildingPreviewDragShape(23)==BuildingPreviewDragShape::Rect&&
        buildingPreviewDragShape(2)==BuildingPreviewDragShape::Grid&&buildingPreviewDragShape(195)==BuildingPreviewDragShape::Grid&&
        buildingPreviewDragShape(72)==BuildingPreviewDragShape::Single,"drag shapes per tool");
    const auto market=buildingPreviewFootprint(59,1),palace=buildingPreviewFootprint(110,0),gate=buildingPreviewFootprint(130,1);
    need(market&&market->width==7&&market->height==4&&palace&&palace->width==5&&palace->height==10&&gate&&gate->width==3&&gate->height==5,
        "rotated multi-part footprints");
    need(!buildingPreviewFootprint(76,0),"monuments are not previewed");
}

void syntheticValidity(){
    auto terrain=syntheticTerrain();
    setFlag(terrain,10,10,4);setFlag(terrain,12,10,2);setFlag(terrain,14,10,1);
    setFlag(terrain,16,10,0xc0);setFlag(terrain,18,10,0x88);
    const auto state=stateFor(terrain);
    const auto house=[&](int x,int y){return evaluateBuildingPlacement(terrain,state,2,x,y,2,2,0);};
    const auto open=house(30,30);
    need(open.allValid&&open.tiles.size()==4&&open.reason.empty(),"open flat grass is valid");
    const auto wet=house(10,10);
    need(!wet.allValid&&wet.tiles[0].state==TilePreviewState::Blocked&&std::string(wet.tiles[0].reason)=="不能建在水上"&&
        wet.tiles[1].state==TilePreviewState::Valid&&wet.reason=="不能建在水上","water cell blocks only itself");
    need(std::string(house(12,10).tiles[0].reason)=="有岩石阻挡","rock blocks");
    need(std::string(house(14,10).tiles[0].reason)=="有树木阻挡","trees block");
    need(std::string(house(18,10).tiles[0].reason)=="已被占用","building flag blocks");
    need(std::string(house(16,10).tiles[0].reason)=="已有道路","road blocks a house");
    const auto edge=house(83,83);
    need(!edge.allValid&&edge.tiles[0].state==TilePreviewState::Valid&&std::string(edge.tiles[1].reason)=="超出地图边界","off-map cells block");
    std::vector<uint16_t> owners(228u*228u,0);owners[size_t(30+72)*228+31+72]=7;BuildingPreviewOptions options;options.owners=&owners;
    const auto owned=evaluateBuildingPlacement(terrain,state,2,30,30,2,2,0,options);
    need(!owned.allValid&&owned.tiles[1].state==TilePreviewState::Blocked&&std::string(owned.tiles[1].reason)=="已被占用","owner grid blocks");
    need(evaluateBuildingPlacement(terrain,state,232,16,10,1,1,0).allValid,"residential gate on road");
    need(evaluateBuildingPlacement(terrain,state,232,20,10,1,1,0).reason=="需建在道路上","residential gate off road");
    need(evaluateBuildingPlacement(terrain,state,31,8,10,2,2,0).allValid,"fishing quay beside water");
    need(evaluateBuildingPlacement(terrain,state,31,30,30,2,2,0).reason=="需要临水","fishing quay away from water");
    const auto road=evaluateBuildingDrag(terrain,state,22,15,10,17,10,0,2);
    need(road.plots.size()==3&&road.allValid&&road.validPlots==3&&road.chargedPlots==2&&road.totalCost==4&&road.plots[1].tiles[0].existing,
        "road drag reuses the existing road at no cost");
    const auto blocked=evaluateBuildingDrag(terrain,state,22,9,10,11,10,0,2);
    need(!blocked.allValid&&blocked.validPlots==2&&blocked.totalCost==4&&blocked.reason=="不能建在水上","road drag reports the water cell");
    const auto clear=evaluateBuildingDrag(terrain,state,23,13,10,14,10,0,2);
    need(clear.plots.size()==2&&!clear.plots[0].allValid&&clear.plots[0].reason=="无可拆除"&&clear.plots[1].allValid,"demolish needs something to clear");
    for(unsigned type:{59u,60u})for(unsigned o=0;o<2;++o){
        auto street=terrain;
        const int span=type==60?6:4;
        for(int n=0;n<span;++n){
            const auto incomplete=marketPlacementAt(street,stateFor(street),type,33,33,o);
            need(!incomplete.allValid,"a market cannot use a partial aisle");
            setFlag(street,30+(o?3:n),30+(o?n:3),0xc0);
        }
        for(int n=0;n<span;++n){
            const auto snap=marketPlacementAt(street,stateFor(street),type,30+(o?3:n),30+(o?n:3),1-o);
            need(snap.allValid&&snap.originX==30&&snap.originY==30&&snap.rotation==o,
                 "clicking any aisle cell aligns the preview to the same market");
        }
        setFlag(street,32,32,0xc0);
        need(!marketPlacementAt(street,stateFor(street),type,33,33,o).allValid,"side paving cannot swallow a crossing");
    }
    const auto zone=evaluateBuildingDrag(terrain,state,2,30,30,33,31,0,0);
    need(zone.plots.size()==2&&zone.plots[0].originX==30&&zone.plots[1].originX==32&&zone.allValid,"housing drag zones two plots");
}

void syntheticFengShui(){
    auto terrain=syntheticTerrain();
    setFlag(terrain,16,16,2); // rock: reaches precisely one cell of house (20,20)-(21,21)
    setFlag(terrain,36,36,0x100002); // ore is metal, not generic rock earth
    setFlag(terrain,46,46,1); // tree
    setFlag(terrain,50,46,2); // equal distance: rock over tree
    const auto state=stateFor(terrain);
    BuildingPreviewModels models{{2,{}},{22,{}},{72,{}},{124,{}}};
    models.at(2)[12]=4;models.at(72)[12]=3;models.at(124)[12]=1;
    BuildingPreviewOptions options;options.models=&models;
    const auto house=[&](int x,int y){return evaluateBuildingPlacement(terrain,state,2,x,y,2,2,0,options);};
    const auto warn=house(20,20),green=house(21,21),red=house(16,16);
    need(warn.allValid&&warn.fengShuiWarning&&warn.reason.empty(),"single inauspicious cell warns for an otherwise legal footprint");
    need(green.allValid&&!green.fengShuiWarning,"footprint just outside the measured range is not warned");
    need(!red.allValid&&!red.fengShuiWarning&&red.reason=="有岩石阻挡","building on a rock is red, not legal yellow");
    need(house(13,13).fengShuiWarning&&!house(11,11).fengShuiWarning,"asymmetric influence reaches three cells up-axis, not four");
    need(house(40,40).fengShuiWarning,"wood is warned near copper");
    const auto check=[&](uint16_t type,int x,int y){
        return evaluateBuildingPlacement(terrain,state,type,x,y,1,1,0,options);
    };
    need(check(72,40,40).allValid&&!check(72,40,40).fengShuiWarning,"water is compatible with copper; distinguish metal from earth");
    need(check(72,48,46).fengShuiWarning,"earth takes precedence over wood in a true tie");
    need(check(124,60,60).allValid&&check(124,60,60).fengShuiWarning,"earth association can warn on simple grass without any strong source");
    need(check(22,20,20).allValid&&!check(22,20,20).fengShuiWarning,"unassociated road tool does not warn");
    need(!evaluateBuildingPlacement(terrain,state,2,20,20,2,2,0).fengShuiWarning,"missing source models do not invent association");
    const auto drag=evaluateBuildingDrag(terrain,state,2,20,20,22,20,0,15,true,options);
    need(drag.allValid&&drag.chargedPlots==2&&drag.totalCost==30&&drag.plots[0].fengShuiWarning&&!drag.plots[1].fengShuiWarning,
         "mixed green and yellow drag remains fully legal at the same price");
    // Test the actual compositing at the clean footprint cell (not near rock).
    OriginalMapCamera c;c.centerX=20.5;c.centerY=20.5;c.width=440;c.height=240;c.zoom=.75;
    DecodedImage frame;frame.width=c.width;frame.height=c.height;frame.pixelsBGRA.assign(size_t(c.width)*c.height,0u);
    paintBuildingPreview(frame,c,warn,nullptr);
    const auto tile=originalMapProjectTile(c,21,21);
    const uint32_t fill=frame.pixelsBGRA[size_t(tile.y)*frame.width+size_t(tile.x)];
    need(fill==buildingPreviewWarningColor&&((fill>>16)&255u)==((fill>>8)&255u)&&((fill>>8)&255u)>(fill&255u)*3,
         "the whole legal footprint composites a yellow diamond");
    need(buildingPreviewGhostTint(warn)==0xFFFFFF00u&&buildingPreviewGhostTint(red)==0xFFFF0000u&&
         buildingPreviewGhostTint(green)==0xFF00FF00u,"sprite tint distinguishes red, yellow and green");
    // Partially blocked multi-cell placement keeps valid cells green and blocked cells red.
    auto partialState=state;
    const size_t roadAt=size_t(20+(228-terrain.activeSide)/2)*228u+size_t(20+(228-terrain.activeSide)/2);
    partialState.terrain[roadAt]=0xc0u;
    const auto partial=evaluateBuildingPlacement(terrain,partialState,59,20,20,4,7,0,options);
    need(!partial.allValid,"market over a road cell is partially blocked");
    OriginalMapCamera pc;pc.centerX=22.0;pc.centerY=23.5;pc.width=640;pc.height=480;pc.zoom=1.0;
    DecodedImage pframe;pframe.width=pc.width;pframe.height=pc.height;pframe.pixelsBGRA.assign(size_t(pc.width)*pc.height,0u);
    paintBuildingPreview(pframe,pc,partial,nullptr);
    const auto badCell=originalMapProjectTile(pc,20,20);
    const auto okCell=originalMapProjectTile(pc,21,21);
    const uint32_t badPx=pframe.pixelsBGRA[size_t(badCell.y)*pframe.width+size_t(badCell.x)];
    const uint32_t okPx=pframe.pixelsBGRA[size_t(okCell.y)*pframe.width+size_t(okCell.x)];
    need(((badPx>>16)&255u)>((badPx>>8)&255u)&&((okPx>>8)&255u)>((okPx>>16)&255u),
         "partially blocked market paints blocked cells red and valid cells green");
}

int realData(const char* env){
    const auto root=ResourceRoot::fromAbsolute(std::filesystem::absolute(env).string());
    const std::string pakPath=root.resolve("Campaigns/1 Xia Dynasty - Tutorials.pak");
    const auto pak=loadOriginalPak(pakPath);
    need(pak.status==OriginalPakStatus::Loaded,"Xia tutorial package loads");
    const OriginalPakPart* mission=nullptr;
    for(const auto& part:pak.parts)if(part.map.status==OriginalMapStatus::LoadedTerrain&&part.surfaceState&&
        std::find(part.missions.begin(),part.missions.end(),0u)!=part.missions.end()){mission=&part;break;}
    need(mission,"Xia mission 0 city map");
    const auto& terrain=mission->map.terrain;const auto& state=*mission->surfaceState;
    std::vector<uint8_t> modelData;
    need(detail::readFile(root.resolve("Model/EmperorBuildingModels.txt"),1048576,modelData),"read installed Feng Shui building column");
    const auto models=originalBuildingModels(std::string(modelData.begin(),modelData.end()),2);
    need(models&&previewBuildingFengElement(&*models,124)==PreviewFengElement::Earth&&
         previewBuildingFengElement(&*models,58)==PreviewFengElement::Metal&&
         previewBuildingFengElement(&*models,72)==PreviewFengElement::Water&&
         previewBuildingFengElement(&*models,33)==PreviewFengElement::Wood&&
         previewBuildingFengElement(&*models,43)==PreviewFengElement::Fire&&
         previewBuildingFengElement(&*models,22)==PreviewFengElement::None,
         "installed model representatives resolve all five elements and neutral");
    BuildingPreviewOptions feng;feng.models=&*models;
    size_t greenHouseSites=0,yellowHouseSites=0,blockedHouseSites=0;
    for(int y=0;y<int(terrain.activeSide);++y)for(int x=0;x<int(terrain.activeSide);++x){
        const auto p=evaluateBuildingPlacement(terrain,state,2,x,y,2,2,0,feng);
        if(!p.allValid)++blockedHouseSites;
        else if(p.fengShuiWarning)++yellowHouseSites;
        else ++greenHouseSites;
    }
    need(greenHouseSites&&yellowHouseSites&&blockedHouseSites,"native prediction distinguishes legal yellow from green and blocked on stock Xia");
    std::cout<<"Xia housing predictions (not original-runtime parity): "<<greenHouseSites<<" green, "
             <<yellowHouseSites<<" yellow, "<<blockedHouseSites<<" blocked\n";
    const auto general=loadSG3(root.resolve("DATA/China_General.sg3")),ground=loadSG3(root.resolve("DATA/China_Terrain.sg3")),
        elevation=loadSG3(root.resolve("DATA/China_Elevation.sg3"));
    need(general.numImages&&ground.numImages&&elevation.numImages,"SG3 archives load");
    const std::vector<MapImageGridTileset> tilesets{{2,&general,root.resolve("DATA/China_General.555"),201},
        {3,&ground,root.resolve("DATA/China_Terrain.555"),201},{16,&elevation,root.resolve("DATA/China_Elevation.555"),201}};
    const std::vector<MapImageGridTileset> surfaceTilesets{tilesets[1],tilesets[2]};

    // Fractional zoom over the real surface renderer.
    OriginalMapCamera camera;camera.centerX=terrain.activeSide/2.0;camera.centerY=terrain.activeSide/2.0;
    camera.width=400;camera.height=300;camera.outlines=false;
    const auto integer=renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,camera).image;
    need(integer.valid()&&opaque(integer)>0,"integer-scale Xia frame");
    for(double z:zooms){
        auto c=camera;c.zoom=z;
        const auto frame=renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,c).image;
        const size_t painted=frame.valid()?opaque(frame):0;
        std::cout<<"zoom "<<z<<": "<<frame.width<<"x"<<frame.height<<" painted "<<painted<<"\n";
        need(frame.valid()&&frame.width==400&&frame.height==300&&painted>400u*300u/3,"non-empty Xia frame at zoom "+std::to_string(z));
        if(z==1.0)need(sameImage(frame,integer),"Xia zoom 1.0 is identical to the integer path");
    }
    {
        auto half=camera;half.zoom=0.5;auto full=camera;full.width=800;full.height=600;
        need(halfOfDouble(renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,half).image,
            renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,full).image),"Xia zoom 0.5 is the exact box average of the scale-1 frame");
        auto wide=camera;wide.width=1600;wide.height=1000;wide.zoom=0.5;
        const auto frame=renderOriginalMapZoomed(wide,[&](const OriginalMapCamera& c){return renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,c).image;});
        std::cout<<"zoom 0.5 1600x1000: chunks "<<frame.chunks<<" refused "<<frame.refusedChunks<<"\n";
        need(frame.image.valid()&&frame.chunks>1&&!frame.refusedChunks&&opaque(frame.image)>1600u*1000u/3,"chunked Xia zoom-out");
        auto two=camera;two.scale=2;auto twoZoom=camera;twoZoom.zoom=2.0;
        need(sameImage(renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,two).image,
            renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,twoZoom).image),"Xia zoom 2.0 is identical to scale 2");
    }

    // Ghost sprites.
    BuildingPreviewSpriteResolver resolver(tilesets);
    const std::pair<uint16_t,const char*> common[]={{2,"Housing"},{33,"Hunter's Tent"},{59,"Common Market"},{72,"Well"},
        {124,"Inspector's Tower"},{127,"Watchtower"},{110,"Palace"},{193,"Farm"},{54,"Warehouse"},{22,"Road"}};
    for(const auto& [type,name]:common){
        const auto sprite=resolver.resolve(type,0);
        need(sprite&&sprite->boundsWidth&&sprite->boundsHeight&&!sprite->layers.empty(),std::string("ghost sprite for ")+name);
        std::cout<<"ghost "<<name<<" type "<<type<<": "<<sprite->boundsWidth<<"x"<<sprite->boundsHeight<<" layers "<<sprite->layers.size()
            <<" anchor ("<<sprite->anchorX()<<","<<sprite->anchorY()<<") via "<<sprite->source<<(sprite->hypothesis?" [hypothesis]":"")<<"\n";
        const auto flat=sprite->composite();need(flat.valid()&&opaque(flat)>0,std::string("composited ghost for ")+name);
    }
    for(int y=50;y<=51;++y)for(int x=56;x<=57;++x){
        const auto garden=resolver.resolve(115,0,x,y);
        need(garden&&garden->layers.size()==1&&garden->layers.front().imageCode==0x401&&
             garden->layers.front().variant==2*(y-50)+x-56,"garden cursor follows the planted tile");
    }
    size_t types=0,resolved=0,viaBinder=0;std::string missing;
    for(const auto& row:originalBuildingCatalogRows()){
        if(row.siteKind==OriginalBuildingSiteKind::Monument)continue;
        ++types;bool all=true;
        for(unsigned rotation=0;rotation<4;++rotation){const auto s=resolver.resolve(row.type,rotation);
            if(!s||!s->boundsWidth){all=false;break;}if(!rotation&&std::string(s->source)=="binder")++viaBinder;}
        if(all)++resolved;else missing+=" "+std::to_string(row.type);
    }
    std::cout<<"ghost sprites: "<<resolved<<"/"<<types<<" non-monument catalog types (binder "<<viaBinder<<")"<<(missing.empty()?"":"; missing"+missing)<<"\n";
    need(resolved==types,"every non-monument catalog type resolves a ghost in all rotations");
    std::cout<<"sprite cache: "<<resolver.cachedImages()<<" images, "<<resolver.cacheBytes()<<" bytes\n";

    // Validity on the real terrain.
    const uint32_t origin=(228-terrain.activeSide)/2;
    const auto flag=[&](int x,int y){return state.terrain[size_t(y+int(origin))*228+size_t(x+int(origin))];};
    std::optional<std::pair<int,int>> flat,water,rock,tree,road;
    for(int y=2;y+3<int(terrain.activeSide);++y)for(int x=2;x+3<int(terrain.activeSide);++x){
        const auto f=flag(x,y);if(f&0x80000u)continue;
        if(!water&&(f&4u)&&!(f&8u))water={{x,y}};
        if(!rock&&(f&2u)&&!(f&4u))rock={{x,y}};
        if(!tree&&(f&1u)&&!(f&4u))tree={{x,y}};
        if(!road&&f==0xc0u)road={{x,y}};
        if(!flat){
            bool ok=true;
            const uint8_t h0=state.gBEBF3A[size_t(y+int(origin))*228+size_t(x+int(origin))];
            for(int dy=-1;dy<=4&&ok;++dy)for(int dx=-1;dx<=4&&ok;++dx){
                const int xx=x+dx,yy=y+dy;
                if(xx<1||yy<1||xx+1>=int(terrain.activeSide)||yy+1>=int(terrain.activeSide)){ok=false;break;}
                const size_t cidx=size_t(yy+int(origin))*228+size_t(xx+int(origin));
                if(dx>=0&&dx<4&&dy>=0&&dy<4)ok=state.terrain[cidx]==0x80u;
                else ok=!(state.terrain[cidx]&0x94800u)&&state.gBEBF3A[cidx]==h0;
            }
            if(ok)flat={{x,y}};
        }
    }
    need(flat&&water,"Xia map has open grass and water");
    const auto grass=evaluateBuildingPlacement(terrain,state,2,flat->first,flat->second,2,2,0);
    need(grass.allValid,"Xia open grass is valid for housing");
    const auto wet=evaluateBuildingPlacement(terrain,state,2,water->first,water->second,2,2,0);
    need(!wet.allValid&&wet.tiles[0].state==TilePreviewState::Blocked&&std::string(wet.tiles[0].reason)=="不能建在水上","Xia water blocks housing");
    std::cout<<"Xia validity: grass ("<<flat->first<<","<<flat->second<<") valid; water ("<<water->first<<","<<water->second<<") "<<wet.reason;
    if(rock){const auto r=evaluateBuildingPlacement(terrain,state,72,rock->first,rock->second,2,2,0);need(!r.allValid&&r.tiles[0].state==TilePreviewState::Blocked,"Xia rock blocks");std::cout<<"; rock "<<r.reason;}
    if(tree){const auto r=evaluateBuildingPlacement(terrain,state,72,tree->first,tree->second,2,2,0);need(!r.allValid&&r.tiles[0].state==TilePreviewState::Blocked,"Xia trees block");std::cout<<"; trees "<<r.reason;}
    if(road){const auto r=evaluateBuildingPlacement(terrain,state,2,road->first,road->second,2,2,0);need(!r.allValid&&r.tiles[0].state==TilePreviewState::Blocked,"Xia road blocks a house");std::cout<<"; road "<<r.reason;}
    std::cout<<"\n";

    // Road drag across open grass with neighbour-aware art.
    const int sx=flat->first,sy=flat->second;
    const auto drag=evaluateBuildingDrag(terrain,state,22,sx,sy,sx+3,sy+3,0,2);
    need(drag.plots.size()==7&&drag.allValid&&drag.totalCost==14,"Xia L-shaped road drag");
    std::set<std::pair<int,int>> planned;for(const auto& p:drag.plots)planned.insert({p.originX,p.originY});
    size_t selectorTiles=0;
    for(const auto& p:drag.plots){const auto s=resolver.resolvePathTile(22,p.originX,p.originY,terrain,state,planned);
        need(s&&!s->layers.empty(),"road path tile art");selectorTiles+=std::string(s->source)=="ground-selector";}
    std::cout<<"road drag: "<<drag.plots.size()<<" tiles, cost "<<drag.totalCost<<", selector art "<<selectorTiles<<"/"<<drag.plots.size()<<"\n";
    for(uint16_t type:{uint16_t(202),uint16_t(129),uint16_t(231)}){
        const auto s=resolver.resolvePathTile(type,sx,sy,terrain,state,planned);need(s&&!s->layers.empty(),"linear path tile art for type "+std::to_string(type));}

    // Ghost compositing on a zoomed frame.
    auto c=camera;c.centerX=sx+1;c.centerY=sy+1;c.zoom=0.75;
    auto frame=renderMapSurfaceCandidateViewport(terrain,state,surfaceTilesets,c).image;need(frame.valid(),"frame for ghost");
    const auto before=frame.pixelsBGRA;
    const auto house=*resolver.resolve(2,0);
    paintBuildingPreview(frame,c,grass,&house);
    size_t changed=0;for(size_t n=0;n<before.size();++n)changed+=before[n]!=frame.pixelsBGRA[n];
    need(changed>200,"ghost changes the zoomed frame");
    const auto ghosted=frame.pixelsBGRA;
    auto clay=resolver.resolve(35,0);
    need(clay&&clay->layers.size()==1,"clay pit has a preview image");
    DecodedImage mask;mask.width=c.width;mask.height=c.height;mask.pixelsBGRA.assign(size_t(c.width)*c.height,0);
    auto legal=grass;legal.fengShuiWarning=false;
    paintBuildingPreview(mask,c,legal,&*clay);
    std::set<unsigned> shades;
    for(auto px:mask.pixelsBGRA)if((px>>24)==255&&!(px&0xff00ff))shades.insert((px>>8)&255);
    need(shades.size()>8,"a green construction mask keeps distinct sprite shades");
    auto bad=grass;bad.tiles[0].state=TilePreviewState::Blocked;bad.allValid=false;
    paintBuildingPreview(frame,c,bad,&house);
    const auto centre=originalMapProjectTile(c,sx,sy);
    const uint32_t red=frame.pixelsBGRA[size_t(std::floor(centre.y))*frame.width+size_t(std::floor(centre.x))];
    need(((red>>16)&255u)>((red>>8)&255u)+80,"blocked cell shows a red diamond");
    (void)ghosted;
    std::cout<<"ghost composite: "<<changed<<" pixels changed at zoom 0.75\n";
    return 0;
}
}

int main(){
    syntheticZoom();
    syntheticPaths();
    syntheticValidity();
    syntheticFengShui();
    std::cout<<"synthetic building preview checks passed ("<<checks<<")\n";
    const char* env=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!env||!*env){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset; GameData checks not run\n";return 0;}
    realData(env);
    std::cout<<"building preview tests passed ("<<checks<<" checks)\n";
    return 0;
}
