// SPDX-License-Identifier: MIT
#pragma once
// Construction preview for the city view: SG3 ghost sprites resolved through
// the existing base-image binders, per-cell placement validity, and drag paths.
// Header-only; link original_ground.cpp, original_map.cpp and sg3.cpp.
// Nothing here writes city state or claims an original preview painter.
#include "../original_building.hpp"
#include "../original_ground.hpp"
#include "../map_reference.hpp"
#include "feng_shui_preview.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace game_lab {

inline constexpr uint16_t buildingPreviewRoadType=22;
// 4B1250 type 23 is the clear-land / demolish tool (see originalPlayerDemolishCell).
inline constexpr uint16_t buildingPreviewDemolishType=23;
inline constexpr uint16_t buildingPreviewDitchType=202;

inline bool buildingPreviewWallType(uint16_t type){return type==129||type==231;}
inline bool buildingPreviewCropField(uint16_t type){return (type>=194&&type<=199)||(type>=26&&type<=28);}

// ---------------------------------------------------------------------------
// Footprints
// ---------------------------------------------------------------------------
struct BuildingPreviewFootprint {
    uint16_t type=0;
    uint8_t side=1,width=1,height=1; // side is the record size the binders expect
    unsigned rotation=0;
};
// Matches AppMapSurface::stagePlayerBuilding and originalPlayerMarketLayout.
// Monuments are not player-previewable here.
inline std::optional<BuildingPreviewFootprint> buildingPreviewFootprint(uint16_t type,unsigned rotation){
    BuildingPreviewFootprint f;f.type=type;f.rotation=rotation&3u;
    const bool odd=(rotation&1u)!=0;
    if(type==buildingPreviewRoadType||type==buildingPreviewDemolishType)return f;
    const auto row=originalBuildingCatalogFind(type);
    if(!row||row->siteKind==OriginalBuildingSiteKind::Monument)return std::nullopt;
    f.side=f.width=f.height=row->side;
    switch(type){
    case 59:f.side=1;f.width=odd?7:4;f.height=odd?4:7;break;
    case 60:f.side=1;f.width=odd?7:6;f.height=odd?6:7;break;
    case 110:f.width=odd?10:5;f.height=odd?5:10;break;
    case 130:f.width=odd?3:5;f.height=odd?5:3;break;
    case 209:f.width=odd?8:4;f.height=odd?4:8;break;
    default:break;
    }
    return f;
}

// ---------------------------------------------------------------------------
// Ghost sprites
// ---------------------------------------------------------------------------
struct BuildingPreviewLayer {
    std::shared_ptr<const DecodedImage> image; // premultiplied BGRA
    int cellX=0,cellY=0;uint8_t side=1;
    // Scale-1 pixel offset of the image's top-left corner from the projected
    // centre of the footprint origin cell. This is the scene-base convention of
    // renderOriginalSceneOverlays: left=-((n-1)*40+39), top=40n-20-height.
    int left=0,top=0;
    uint32_t tileset=2;size_t archiveIndex=0;uint16_t imageCode=0,variant=0;
};
struct BuildingPreviewSprite {
    uint16_t type=0;unsigned rotation=0;uint8_t width=1,height=1;
    std::vector<BuildingPreviewLayer> layers; // back to front
    const char* source="";   // "binder", "catalog-group", "ground-selector", "ditch-table"
    bool hypothesis=false;    // true when any fallback or synthetic input chose the art
    int left=0,top=0;uint32_t boundsWidth=0,boundsHeight=0; // union of layers, scale 1
    int anchorX()const{return -left;}
    int anchorY()const{return -top;}
    // Flattened ghost; the origin cell centre sits at (anchorX(),anchorY()).
    DecodedImage composite()const{
        DecodedImage out;size_t count=0;
        if(!boundsWidth||!boundsHeight||!imagePixelCount(boundsWidth,boundsHeight,count))return out;
        out.width=boundsWidth;out.height=boundsHeight;out.pixelsBGRA.assign(count,0);
        for(const auto& layer:layers){if(!layer.image)continue;const auto& im=*layer.image;
            for(uint32_t y=0;y<im.height;++y)for(uint32_t x=0;x<im.width;++x){
                const uint32_t s=im.pixelsBGRA[size_t(y)*im.width+x],a=s>>24;if(!a)continue;
                auto& d=out.pixelsBGRA[size_t(layer.top-top+int(y))*boundsWidth+size_t(layer.left-left+int(x))];
                if(a==255){d=s;continue;}
                uint32_t m=0;for(unsigned sh:{0u,8u,16u,24u})m|=std::min(255u,((s>>sh)&255u)+(((d>>sh)&255u)*(255-a)+127)/255)<<sh;d=m;}
        }
        return out;
    }
};

namespace building_preview_detail {
inline constexpr int neighbourOffsets[8][2]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}}; // N,NE,E,SE,S,SW,W,NW
inline constexpr int cardinal[4][2]={{0,-1},{1,0},{0,1},{-1,0}}; // N,E,S,W = mask bits 0..3
// 84B408 view-zero ditch variants, as in AppMapSurface::stageSpecialTerrain.
inline constexpr unsigned ditchVariants[16]={0,1,2,7,3,5,8,11,4,10,6,14,9,13,12,15};
inline uint32_t cropOrigin(const OriginalMapTerrain& terrain){return terrain.activeSide<=228?(228-terrain.activeSide)/2:0;}
}

class BuildingPreviewSpriteResolver {
public:
    // Tileset 2 must be China_General; 3 (China_Terrain) and 16 (China_Elevation)
    // are used by road art. Archives must outlive the resolver.
    explicit BuildingPreviewSpriteResolver(std::vector<MapImageGridTileset> tilesets,size_t cacheBudgetBytes=64u<<20)
        :tilesets_(std::move(tilesets)),budget_(cacheBudgetBytes){}
    size_t cacheBytes()const{return bytes_;}
    size_t cachedImages()const{return cache_.size();}
    const MapImageGridTileset* tileset(uint32_t id)const{
        for(const auto& t:tilesets_)if(t.tileset==id&&t.archive&&t.archive->numImages==t.archive->sprites.size())return &t;
        return nullptr;
    }
    std::shared_ptr<const DecodedImage> decode(uint32_t tilesetId,size_t index){
        const auto key=std::make_pair(tilesetId,index);
        if(const auto found=cache_.find(key);found!=cache_.end())return found->second;
        if(failed_.count(key))return nullptr;
        const auto* t=tileset(tilesetId);
        if(!t||index>=t->archive->sprites.size()){failed_.insert(key);return nullptr;}
        auto decoded=decodeSG3Sprite(*t->archive,index,t->internal555);
        if(decoded.status!=SG3DecodeStatus::Decoded||!decoded.image.valid()||!decoded.image.width||
           decoded.image.width>4096||decoded.image.height>4096){failed_.insert(key);return nullptr;}
        const size_t bytes=decoded.image.pixelsBGRA.size()*4;
        auto image=std::make_shared<const DecodedImage>(std::move(decoded.image));
        if(bytes<=budget_-std::min(budget_,bytes_)){bytes_+=bytes;cache_.emplace(key,image);}
        return image;
    }
    // Isolated ghost for the build cursor. Roads, ditches and walls use the
    // stand-alone piece; use resolvePathTile for drag paths.
    std::optional<BuildingPreviewSprite> resolve(uint16_t type,unsigned rotation=0,int x=0,int y=0){
        const auto fp=buildingPreviewFootprint(type,rotation);
        if(!fp||type==buildingPreviewDemolishType)return std::nullopt;
        BuildingPreviewSprite sprite;sprite.type=type;sprite.rotation=fp->rotation;sprite.width=fp->width;sprite.height=fp->height;
        if(type==115){
            const auto* general=tileset(2);
            const auto variant=originalGardenVariant(unsigned(x),unsigned(y),1,0);
            if(!general)return std::nullopt;
            const size_t first=general->archive->imageIndex.at(0x401u&511u);
            if(!first||first+variant>general->archive->sprites.size()||
               !addLayer(sprite,2,first-1+variant,0,0,1,0x401,variant))return std::nullopt;
            sprite.source="garden";
            return finish(std::move(sprite));
        }
        if(type==buildingPreviewRoadType){
            GroundCodeRequest request;request.terrainFlags=0xc0;request.hasNeighbours=true;request.hasLayers=true;
            request.roadDistance=0xff;
            for(size_t i=0;i<8;++i){request.neighbourFlags[i]=0x80;request.neighbourPresent[i]=true;request.neighbourRoadDistance[i]=0xff;}
            if(groundLayer(sprite,request))return finish(std::move(sprite));
            return catalogFallback(std::move(sprite),*fp);
        }
        if(type==buildingPreviewDitchType){if(ditchLayer(sprite,0))return finish(std::move(sprite));return std::nullopt;}
        return bound(std::move(sprite),*fp,0,0,0);
    }
    // One cell of a road / ditch / wall drag. `planned` holds the other active
    // cells of the same drag so neighbour-dependent art matches the result.
    std::optional<BuildingPreviewSprite> resolvePathTile(uint16_t type,int x,int y,const OriginalMapTerrain& terrain,
            const OriginalTerrainState& state,const std::set<std::pair<int,int>>& planned){
        using namespace building_preview_detail;
        if(!terrain.valid()||!state.valid()||x<0||y<0||x>=int(terrain.activeSide)||y>=int(terrain.activeSide))return std::nullopt;
        const auto origin=cropOrigin(terrain);
        const auto flagsAt=[&](int xx,int yy)->std::optional<uint32_t>{
            if(xx<0||yy<0||xx>=int(terrain.activeSide)||yy>=int(terrain.activeSide))return std::nullopt;
            return state.terrain[size_t(yy+int(origin))*228+size_t(xx+int(origin))];};
        const bool roadType=type==buildingPreviewRoadType;
        if(!roadType&&type!=buildingPreviewDitchType&&!buildingPreviewWallType(type))return resolve(type,0);
        BuildingPreviewSprite sprite;sprite.type=type;
        if(roadType){
            const size_t cell=size_t(y+int(origin))*228+size_t(x+int(origin));
            auto request=groundCodeRequest(state,cell);
            // originalPlayerPlaceRoad: after=(before&0x93872790)|0x40, subTile&=0xE0.
            request.terrainFlags=(request.terrainFlags&0x93872790u)|0x40u;request.subTile&=0xe0;
            for(size_t i=0;i<8;++i)if(planned.count({x+neighbourOffsets[i][0],y+neighbourOffsets[i][1]}))
                request.neighbourFlags[i]=(request.neighbourFlags[i]&0x93872790u)|0x40u;
            if(groundLayer(sprite,request))return finish(std::move(sprite));
            return resolve(type,0);
        }
        unsigned mask=0;
        const uint32_t bit=type==buildingPreviewDitchType?0x800u:0x4000u;
        for(unsigned d=0;d<4;++d){const int xx=x+cardinal[d][0],yy=y+cardinal[d][1];
            const auto f=flagsAt(xx,yy);if(planned.count({xx,yy})||(f&&(*f&bit)))mask|=1u<<d;}
        if(type==buildingPreviewDitchType){if(ditchLayer(sprite,mask))return finish(std::move(sprite));return std::nullopt;}
        const auto fp=buildingPreviewFootprint(type,0);if(!fp)return std::nullopt;
        // HYPOTHESIS(preview-wall-mask-order): wall mask bits follow the ditch
        // N,E,S,W order of 84B408; 4153B0's owner-class mask is not yet traced.
        return bound(std::move(sprite),*fp,uint16_t(x),uint16_t(y),uint8_t(mask));
    }
private:
    std::vector<MapImageGridTileset> tilesets_;
    size_t budget_=0,bytes_=0;
    std::map<std::pair<uint32_t,size_t>,std::shared_ptr<const DecodedImage>> cache_;
    std::set<std::pair<uint32_t,size_t>> failed_;

    bool addLayer(BuildingPreviewSprite& sprite,uint32_t tilesetId,size_t index,int cx,int cy,uint8_t side,uint16_t code,uint16_t variant){
        auto image=decode(tilesetId,index);if(!image)return false;
        BuildingPreviewLayer layer;layer.image=image;layer.cellX=cx;layer.cellY=cy;layer.side=side;
        layer.left=(cx-cy)*40-((int(side)-1)*40+39);
        layer.top=(cx+cy)*20+40*int(side)-20-int(image->height);
        layer.tileset=tilesetId;layer.archiveIndex=index;layer.imageCode=code;layer.variant=variant;
        sprite.layers.push_back(std::move(layer));return true;
    }
    std::optional<BuildingPreviewSprite> finish(BuildingPreviewSprite sprite){
        if(sprite.layers.empty())return std::nullopt;
        std::stable_sort(sprite.layers.begin(),sprite.layers.end(),[](const auto& a,const auto& b){
            return std::make_pair(a.cellX+a.cellY+a.side,a.cellX)<std::make_pair(b.cellX+b.cellY+b.side,b.cellX);});
        int l=INT32_MAX,t=INT32_MAX,r=INT32_MIN,bt=INT32_MIN;
        for(const auto& layer:sprite.layers){l=std::min(l,layer.left);t=std::min(t,layer.top);
            r=std::max(r,layer.left+int(layer.image->width));bt=std::max(bt,layer.top+int(layer.image->height));}
        sprite.left=l;sprite.top=t;sprite.boundsWidth=uint32_t(r-l);sprite.boundsHeight=uint32_t(bt-t);
        return sprite;
    }
    bool groundLayer(BuildingPreviewSprite& sprite,const GroundCodeRequest& request){
        const auto selection=selectGroundTileCode(request);
        if(!selection.known||!selection.code)return false;
        const uint32_t tilesetId=selection.code>>9;const auto* t=tileset(tilesetId);size_t index=0;
        if(!t||!resolveGroundTileCode(*t->archive,tilesetId,selection.code,selection.variant,index))return false;
        sprite.source="ground-selector";
        return addLayer(sprite,tilesetId,index,0,0,1,selection.code,selection.variant);
    }
    bool ditchLayer(BuildingPreviewSprite& sprite,unsigned mask){
        // Irrigation base image T(0x435) (original_campaign_cold_start.hpp); a new
        // channel is dry: base+variants[mask]+18.
        const auto* t=tileset(2);if(!t||t->archive->imageIndex[0x35]<1||mask>15)return false;
        const size_t id=size_t(t->archive->imageIndex[0x35])+building_preview_detail::ditchVariants[mask]+18;
        if(id>t->archive->sprites.size())return false;
        sprite.source="ditch-table";
        return addLayer(sprite,2,id-1,0,0,1,0x435,uint16_t(id-t->archive->imageIndex[0x35]));
    }
    // HYPOTHESIS(preview-fresh-inputs): a fresh building is previewed with zeroed
    // image inputs (random byte 0, empty storage, unwatered well, crop stage 0,
    // empty type-62 market stalls). The placed building may vary by random byte.
    std::optional<BuildingPreviewSprite> bound(BuildingPreviewSprite sprite,const BuildingPreviewFootprint& fp,uint16_t x,uint16_t y,uint8_t wallMask){
        const auto* general=tileset(2);
        if(general){
            OriginalBuildingFootprint f;f.type=fp.type;f.x=x;f.y=y;f.size=fp.side;
            if(fp.width!=fp.side||fp.height!=fp.side){f.width=fp.width;f.height=fp.height;}
            auto& in=f.imageInputs.emplace();in.randomByte=0;in.cropWord4=0;in.savedView=0;in.wallMask=wallMask;
            in.marketOrientation=uint8_t((fp.type==232||fp.type==59||fp.type==60)?(fp.rotation&1u):fp.rotation);
            if(fp.type==214)in.religiousCode=0x481;else if(fp.type==215)in.religiousCode=0x49b;else if(fp.type==219)in.religiousCode=0x49f;
            if(fp.type==72||fp.type==124||fp.type==127)f.wellImageInputs.emplace();
            if(fp.type==54||originalBuildingTradingDepot(fp.type))
                in.compartments=std::vector<OriginalStorageCompartment>(size_t(fp.side)*fp.side-1,OriginalStorageCompartment{0,0,400});
            OriginalBuildingProfile profile;
            if(fp.type==59||fp.type==60){
                const bool grand=fp.type==60,rotated=fp.rotation&1u;
                in.marketRandom.assign(grand?42:28,0);in.marketDraw.assign(grand?42:28,0);
                f.slot=1;
                for(unsigned n=0;n<(grand?6u:4u);++n){
                    OriginalBuildingFootprint stall;stall.type=62;stall.size=2;stall.slot=2+n;
                    stall.imageInputs.emplace();stall.imageInputs->randomByte=0;
                    const unsigned columns=grand?3:2;
                    stall.x=uint16_t(rotated?(n/columns)*5:(n%columns)*2);
                    stall.y=uint16_t(rotated?(n%columns)*2:(n/columns)*5);
                    in.marketStalls[n]=stall.slot;profile.footprints.push_back(stall);
                }
            }
            if(const auto parts=bindOriginalBuildingComponents(f,"DATA/China_General.sg3",*general->archive,&profile)){
                bool ok=!parts->empty();
                for(const auto& part:*parts)ok=ok&&addLayer(sprite,2,part.binding.archiveIndex,part.x,part.y,part.side,part.binding.imageCode,part.binding.variant);
                if(ok){sprite.source="binder";
                    sprite.hypothesis=fp.type==59||fp.type==60||buildingPreviewWallType(fp.type);
                    return finish(std::move(sprite));}
                sprite.layers.clear();
            }
        }
        return catalogFallback(std::move(sprite),fp);
    }
    // HYPOTHESIS(preview-catalog-group): with no closed selector (bridge,
    // road without layers), show the first record of the 823598 descriptor group.
    std::optional<BuildingPreviewSprite> catalogFallback(BuildingPreviewSprite sprite,const BuildingPreviewFootprint& fp){
        const auto row=originalBuildingCatalogFind(fp.type);
        if(!row||!row->imageGroup)return std::nullopt;
        const uint32_t tilesetId=row->imageGroup>>9;const size_t group=row->imageGroup&0x1ffu;
        const auto* t=tileset(tilesetId);
        if(!t||group>=t->archive->imageIndex.size()||!t->archive->imageIndex[group])return std::nullopt;
        const size_t id=t->archive->imageIndex[group];if(id>t->archive->sprites.size())return std::nullopt;
        const auto& s=t->archive->sprites[id-1];
        uint8_t side=1;
        if(s.type==30&&s.width>=78){const unsigned n=(unsigned(s.width)+2)/80;if(n>=1&&n<=8&&s.width==int(80*n-2))side=uint8_t(n);}
        sprite.layers.clear();
        if(!addLayer(sprite,tilesetId,id-1,0,0,side,row->imageGroup,0))return std::nullopt;
        sprite.source="catalog-group";sprite.hypothesis=true;
        return finish(std::move(sprite));
    }
};

// ---------------------------------------------------------------------------
// Placement validity
// ---------------------------------------------------------------------------
enum class TilePreviewState : uint8_t { Valid, Blocked };
struct BuildingPreviewTile {
    int x=0,y=0;
    TilePreviewState state=TilePreviewState::Blocked;
    bool existing=false;      // already the dragged road/wall/ditch: valid, no charge
    const char* reason="";    // empty when valid
};
struct BuildingPreviewPlacement {
    uint16_t type=0;int originX=0,originY=0;uint8_t width=1,height=1;unsigned rotation=0;
    std::vector<BuildingPreviewTile> tiles; // row-major over the footprint
    bool allValid=false;
    bool fengShuiWarning=false;              // legal footprint; never blocks placement
    std::string reason;                     // first refusal, empty when allValid
};
struct BuildingPreviewOptions {
    const std::vector<uint16_t>* owners=nullptr; // live 0xFC3750 owner grid, 228x228
    const std::map<size_t,OriginalBuildingFootprint>* buildings=nullptr;
    const BuildingPreviewModels* models=nullptr; // supplied installed building model, not a baked catalog
};

namespace building_preview_detail {
struct Grid {
    const OriginalMapTerrain& terrain;const OriginalTerrainState* state;const std::vector<uint16_t>* owners;uint32_t origin;
    const std::vector<uint32_t>& flags()const{return state?state->terrain:terrain.flags;}
    bool inside(int x,int y)const{
        if(x<0||y<0||x>=int(terrain.activeSide)||y>=int(terrain.activeSide))return false;
        return !(flags()[index(x,y)]&0x80000u);}
    size_t index(int x,int y)const{return size_t(y+int(origin))*228+size_t(x+int(origin));}
    uint32_t at(int x,int y)const{return flags()[index(x,y)];}
    uint16_t owner(int x,int y)const{return owners?(*owners)[index(x,y)]:0;}
    bool dry(int x,int y)const{return inside(x,y)&&at(x,y)==0x80u&&!owner(x,y);}
    bool wet(int x,int y)const{return inside(x,y)&&!owner(x,y)&&(at(x,y)&0x1004cu)==4u;}
};
inline const char* blockedReason(uint32_t flags,bool owned){
    if(owned||(flags&8u))return "已被占用";
    if(flags&4u)return "不能建在水上";
    if(flags&1u)return "有树木阻挡";
    if(flags&2u)return "有岩石阻挡";
    if(flags&0x40u)return "已有道路";
    if(flags&0x4000u)return "已有城墙";
    if(flags&0x800u)return "已有灌溉渠";
    return "地基受阻";
}
// Same tables as originalPlayerShoreSite (4B8200).
inline constexpr int shoreInland[4][4]={{0,1,1,1},{0,0,0,1},{0,0,1,0},{1,0,1,1}};
inline constexpr int shoreX[4][6]={{0,1,-1,2,0,1},{1,1,1,1,2,2},{0,1,-1,2,0,1},{0,0,0,0,-1,-1}};
inline constexpr int shoreY[4][6]={{0,0,0,0,-1,-1},{0,1,-1,2,0,1},{1,1,1,1,2,2},{0,1,-1,2,0,1}};
inline constexpr int shoreEndX[4][2]={{-1,2},{2,2},{-1,2},{-1,-1}};
inline constexpr int shoreEndY[4][2]={{-1,-1},{-1,2},{2,2},{-1,2}};
inline bool shoreSite(const Grid& g,int x,int y,unsigned o){
    if(o>=4)return false;
    for(unsigned n=0;n<6;++n)if(!g.wet(x+shoreX[o][n],y+shoreY[o][n]))return false;
    for(unsigned n=0;n<2;++n)if(!g.wet(x+shoreEndX[o][n],y+shoreEndY[o][n])||!g.dry(x+shoreInland[o][2*n],y+shoreInland[o][2*n+1]))return false;
    return true;
}
inline bool shoreWetCell(int dx,int dy,unsigned o){
    for(unsigned n=0;n<6;++n)if(shoreX[o][n]==dx&&shoreY[o][n]==dy)return true;
    return false;
}
}

// Every footprint cell is evaluated; nothing is written. Rules mirror the
// player placement checks in original_player_building.hpp / map_surface.cpp.
// Road access, funds, scenario availability and trade partners are not tested.
inline BuildingPreviewPlacement evaluateBuildingPlacement(const OriginalMapTerrain& terrain,const OriginalTerrainState& state,
        uint16_t type,int originX,int originY,uint8_t width,uint8_t height,unsigned rotation,
        const BuildingPreviewOptions& options={}){
    using namespace building_preview_detail;
    BuildingPreviewPlacement out;out.type=type;out.originX=originX;out.originY=originY;out.width=width;out.height=height;out.rotation=rotation&3u;
    if(!terrain.valid()||!width||!height){out.reason="地图不可用";return out;}
    if(options.owners&&options.owners->size()!=size_t(228)*228){out.reason="地图不可用";return out;}
    const Grid g{terrain,state.valid()?&state:nullptr,options.owners,cropOrigin(terrain)};
    const auto row=originalBuildingCatalogFind(type);
    const auto kind=row?row->siteKind:OriginalBuildingSiteKind::DrySquare;
    const unsigned o=rotation&3u;
    for(int dy=0;dy<height;++dy)for(int dx=0;dx<width;++dx){
        BuildingPreviewTile t;t.x=originX+dx;t.y=originY+dy;
        const auto block=[&](const char* why){t.state=TilePreviewState::Blocked;t.reason=why;};
        const auto allow=[&](bool existing=false){t.state=TilePreviewState::Valid;t.existing=existing;t.reason="";};
        if(!g.inside(t.x,t.y)){block("超出地图边界");out.tiles.push_back(t);continue;}
        const uint32_t f=g.at(t.x,t.y);const bool owned=g.owner(t.x,t.y)!=0;
        const bool dry=f==0x80u&&!owned;
        if(type==59||type==60){
            if(originalMarketSiteCell(type,o&1u,dx,dy,f,g.owner(t.x,t.y)))allow();
            else if(dry)block("请在一条直路上建造市场");
            else block(blockedReason(f,owned));
        }else if(type==buildingPreviewDemolishType){
            // originalPlayerDemolishCell clears owners, roads, gardens, trees; walls and ditches are owned or flagged.
            if(owned||(f&(1u|8u|0x20u|0x40u|0x800u|0x4000u)))allow();else block("无可拆除");
        }else if(type==buildingPreviewRoadType){
            if(t.x==0||t.y==0||t.x+1>=int(terrain.activeSide)||t.y+1>=int(terrain.activeSide))block("超出地图边界");
            else if((f==0x88||f==0xc8)&&originalOwnedMarketAisle(options.buildings,g.owner(t.x,t.y),t.x,t.y))allow(f==0xc8);
            else if(!owned&&(f==0xc0u||f==0x800640u))allow(true);
            else if(!owned&&f==0x800600u)allow();
            else if(dry){
                if(g.state&&g.state->gBEBF3A.size()==51984){
                    const size_t cell=g.index(t.x,t.y);
                    const int height=int8_t(g.state->gBEBF3A[cell]);
                    bool hasObstacle=false,hasElevationDiff=false,sawRamp=false,flatNearRampOk=true;
                    for(int ndy=-1;ndy<=1;++ndy)for(int ndx=-1;ndx<=1;++ndx){
                        if(!ndx&&!ndy)continue;
                        const size_t n=size_t(int64_t(cell)+228*ndy+ndx);
                        const uint32_t nf=g.flags()[n];
                        const bool ramp=(nf&0x800600u)==0x800600u;
                        const bool cliff=(nf&0x200u)!=0;
                        const bool obs=(nf&0x94800u)!=0;
                        const bool elevDiff=g.state->gBEBF3A[n]!=uint8_t(height);
                        if(obs)hasObstacle=true;
                        if(elevDiff)hasElevationDiff=true;
                        if(ramp)sawRamp=true;
                        if((obs||elevDiff)&&!ramp&&!cliff)flatNearRampOk=false;
                    }
                    if((!hasObstacle&&!hasElevationDiff)||(sawRamp&&flatNearRampOk))allow();
                    else if(hasObstacle)block("附近有障碍");
                    else block("地形起伏受阻");
                }else allow();
            }else block(blockedReason(f,owned));
        }else if(buildingPreviewWallType(type)){
            if(dry)allow();else if((f&0x4000u)&&!(f&4u))allow(true);else block(blockedReason(f,owned));
        }else if(type==buildingPreviewDitchType){
            if(dry)allow();else if((f&0x800u)&&!owned)allow(true);else block(blockedReason(f,owned));
        }else if(kind==OriginalBuildingSiteKind::WaterBridge){
            if(!owned&&(f&0x9004cu)==4u)allow();else block("需建在水面上");
        }else if(type==130){
            const bool road=o&1?dy==2:dx==2,wall=!road&&(o&1?dx==1:dy==1);
            if(road){if(f==0xc0u&&!owned)allow();else block("需建在道路上");}
            else if(wall){if(f&0x4000u)allow();else block("需建在城墙上");}
            else if(dry)allow();else block(blockedReason(f,owned));
        }else if(kind==OriginalBuildingSiteKind::RoadCell){
            if(f==0xc0u&&!owned)allow();else block("需建在道路上");
        }else if(type==203||type==210){
            if(shoreWetCell(dx,dy,o)){if(!owned&&(f&0x1004cu)==4u)allow();else block("需要临水");}
            else if(dry)allow();else block(blockedReason(f,owned));
        }else if(type==37){
            // 5AC760: salt bit 0x40000 on every cell, no road/occupied/0x1000.
            if(!owned&&(f&0x41048u)==0x40000u)allow();else block("需建在盐矿上");
        }else{
            if(dry)allow();else block(blockedReason(f,owned));
        }
        out.tiles.push_back(t);
    }
    out.allValid=std::all_of(out.tiles.begin(),out.tiles.end(),[](const auto& t){return t.state==TilePreviewState::Valid;});
    if(!out.allValid){
        for(const auto& t:out.tiles)if(t.state==TilePreviewState::Blocked){out.reason=t.reason;break;}
        return out;
    }
    // Footprint-level site predicates.
    const auto fail=[&](const char* why){out.allValid=false;out.reason=why;};
    const auto perimeter=[&](unsigned side,auto&& test){
        for(int dy=-1;dy<=int(side);++dy)for(int dx=-1;dx<=int(side);++dx){
            if(dx>=0&&dx<int(side)&&dy>=0&&dy<int(side))continue;
            const int xx=originX+dx,yy=originY+dy;if(g.inside(xx,yy)&&test(xx,yy))return true;}
        return false;};
    if(type==31){
        // originalPlayerFishingQuaySite: one perimeter cell is water, not a building.
        if(!perimeter(2,[&](int xx,int yy){const auto f=g.at(xx,yy);return (f&0x4000004u)&&!(f&8u);}))fail("需要临水");
    }else if(type==203||type==210){
        if(!shoreSite(g,originX,originY,o))fail("需要临水");
    }else if(type==56){
        const auto [lx,ly]=originalQuayLanding[o];
        if(!shoreSite(g,originX+lx,originY+ly,o))fail("需要临水");
    }else if(type==35){
        bool clay=false;
        if(g.state)for(const auto& t:out.tiles)clay|=g.state->fertility[g.index(t.x,t.y)]==100;
        if(!clay)fail("需要黏土地");
    }else if(type==39||type==41){
        const uint32_t ore=originalOreTerrain(type);
        if(!perimeter(row?row->side:3,[&](int xx,int yy){return !g.owner(xx,yy)&&(g.at(xx,yy)&0x380002u)==ore;}))fail("需要临近矿脉");
    }else if(type==110){
        // 5074D0: underground water byte >= 5 somewhere in the footprint.
        bool water=false;
        if(g.state)for(const auto& t:out.tiles)water|=g.state->fertility[g.index(t.x,t.y)]>=5;
        if(!water)fail("需要地下水");
    }else if(type==123){
        const auto [ox,oy]=originalShoreOutward[o];
        const auto bank=[&](int xx,int yy){return g.inside(xx,yy)&&!g.owner(xx,yy)&&(g.at(xx,yy)==0x80u||g.at(xx,yy)==0xc0u);};
        if(!bank(originX-ox,originY-oy))fail("需要河岸");
    }
    // Manual p.21: one inauspicious underlying tile makes the entire legal
    // footprint yellow. Run this only after all real placement exclusions.
    const auto buildingElement=previewBuildingFengElement(options.models,type);
    if(out.allValid&&buildingElement!=PreviewFengElement::None){
        const auto flags=[&](int x,int y)->std::optional<uint32_t>{
            if(!g.inside(x,y))return std::nullopt;
            return g.at(x,y);
        };
        out.fengShuiWarning=std::any_of(out.tiles.begin(),out.tiles.end(),[&](const auto& t){
            return previewFengInauspicious(buildingElement,previewFengTerrain(t.x,t.y,flags));
        });
    }
    return out;
}

// HYPOTHESIS(market-road-snap): align the aisle to the street under the
// pointer. Prefer a centered plot, then slide along that same street, never
// onto a different road. Preview and commit use this identical selection.
inline BuildingPreviewPlacement marketPlacementAt(const OriginalMapTerrain& terrain,const OriginalTerrainState& state,
        uint16_t type,int x,int y,unsigned rotation,const BuildingPreviewOptions& options={}){
    const int span=type==60?6:4;
    const auto plot=[&](int left,int top,unsigned o){
        return evaluateBuildingPlacement(terrain,state,type,left,top,o?7:span,o?span:7,o,options);
    };
    const unsigned preferred=rotation&1u;
    if(!terrain.valid()||!state.valid())return plot(x,y,preferred);
    const building_preview_detail::Grid grid{terrain,&state,options.owners,building_preview_detail::cropOrigin(terrain)};
    if(!grid.inside(x,y)||grid.at(x,y)!=0xc0u)return plot(x,y,preferred);
    BuildingPreviewPlacement best;
    int mostRoad=-1;
    for(unsigned o:{preferred,preferred^1u})for(int n=0;n<span;++n){
        const int offset=span/2+(n%2?n/2:-1-n/2);
        auto candidate=plot(x-(o?3:offset),y-(o?offset:3),o);
        if(candidate.allValid)return candidate;
        int roads=0;
        for(const auto& t:candidate.tiles)
            if(originalMarketAisle(type,o,t.x-candidate.originX,t.y-candidate.originY)&&t.state==TilePreviewState::Valid)++roads;
        if(roads>mostRoad){mostRoad=roads;best=std::move(candidate);}
    }
    return best;
}

// ---------------------------------------------------------------------------
// Drag paths
// ---------------------------------------------------------------------------
using BuildingPreviewCell=std::pair<int,int>;
// L-shaped path: first along x (or y), then along the other axis; no repeats.
inline std::vector<BuildingPreviewCell> buildingPreviewLPath(int sx,int sy,int ex,int ey,bool horizontalFirst=true){
    std::vector<BuildingPreviewCell> out;
    const auto step=[](int a,int b){return a<b?1:a>b?-1:0;};
    int x=sx,y=sy;out.push_back({x,y});
    if(horizontalFirst){while(x!=ex){x+=step(x,ex);out.push_back({x,y});}while(y!=ey){y+=step(y,ey);out.push_back({x,y});}}
    else{while(y!=ey){y+=step(y,ey);out.push_back({x,y});}while(x!=ex){x+=step(x,ex);out.push_back({x,y});}}
    return out;
}
inline std::vector<BuildingPreviewCell> buildingPreviewRect(int sx,int sy,int ex,int ey){
    std::vector<BuildingPreviewCell> out;
    for(int y=std::min(sy,ey);y<=std::max(sy,ey);++y)for(int x=std::min(sx,ex);x<=std::max(sx,ex);++x)out.push_back({x,y});
    return out;
}
// Non-overlapping w x h plot origins snapped to the press cell, stepping toward
// the drag end; every plot that starts within the dragged span is included.
inline std::vector<BuildingPreviewCell> buildingPreviewSnappedGrid(int sx,int sy,int ex,int ey,int w,int h){
    std::vector<BuildingPreviewCell> out;if(w<1||h<1)return out;
    const int nx=std::abs(ex-sx)/w+1,ny=std::abs(ey-sy)/h+1,stepX=ex<sx?-w:w,stepY=ey<sy?-h:h;
    for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)out.push_back({sx+i*stepX,sy+j*stepY});
    return out;
}
enum class BuildingPreviewDragShape : uint8_t { Single, LPath, Rect, Grid };
inline BuildingPreviewDragShape buildingPreviewDragShape(uint16_t type){
    if(type==buildingPreviewRoadType||type==buildingPreviewDitchType||buildingPreviewWallType(type))return BuildingPreviewDragShape::LPath;
    // HYPOTHESIS(demolish-drag-rectangle): clear land sweeps the dragged rectangle.
    if(type==buildingPreviewDemolishType)return BuildingPreviewDragShape::Rect;
    if(type==2||buildingPreviewCropField(type))return BuildingPreviewDragShape::Grid;
    return BuildingPreviewDragShape::Single;
}
struct BuildingPreviewDrag {
    uint16_t type=0;BuildingPreviewDragShape shape=BuildingPreviewDragShape::Single;
    std::vector<BuildingPreviewPlacement> plots; // in drag order
    size_t validPlots=0,chargedPlots=0;
    int64_t totalCost=0;     // unitPrice x charged plots (unitPrice comes from the city's model table)
    bool allValid=false;
    std::string reason;      // first refusal, empty when allValid
};
inline BuildingPreviewDrag evaluateBuildingDrag(const OriginalMapTerrain& terrain,const OriginalTerrainState& state,
        uint16_t type,int sx,int sy,int ex,int ey,unsigned rotation=0,int32_t unitPrice=0,bool horizontalFirst=true,
        const BuildingPreviewOptions& options={}){
    BuildingPreviewDrag out;out.type=type;out.shape=buildingPreviewDragShape(type);
    const auto fp=buildingPreviewFootprint(type,rotation);
    if(!fp){out.reason="不支持的建筑";return out;}
    std::vector<BuildingPreviewCell> origins;
    switch(out.shape){
    case BuildingPreviewDragShape::LPath:origins=buildingPreviewLPath(sx,sy,ex,ey,horizontalFirst);break;
    case BuildingPreviewDragShape::Rect:origins=buildingPreviewRect(sx,sy,ex,ey);break;
    case BuildingPreviewDragShape::Grid:origins=buildingPreviewSnappedGrid(sx,sy,ex,ey,fp->width,fp->height);break;
    case BuildingPreviewDragShape::Single:origins={{ex,ey}};break;
    }
    if(origins.size()>4096){out.reason="拖动范围过大";return out;}
    for(const auto& [x,y]:origins){
        auto plot=evaluateBuildingPlacement(terrain,state,type,x,y,fp->width,fp->height,fp->rotation,options);
        if(plot.allValid){++out.validPlots;
            const bool existing=std::all_of(plot.tiles.begin(),plot.tiles.end(),[](const auto& t){return t.existing;});
            if(!existing){++out.chargedPlots;out.totalCost+=int64_t(unitPrice);}}
        else if(out.reason.empty())out.reason=plot.reason;
        out.plots.push_back(std::move(plot));
    }
    out.allValid=!out.plots.empty()&&out.validPlots==out.plots.size();
    if(out.allValid)out.reason.clear();
    return out;
}

// ---------------------------------------------------------------------------
// Compositing onto a rendered city frame (same camera, any zoom)
// ---------------------------------------------------------------------------
namespace building_preview_detail {
inline uint32_t over(uint32_t src,uint32_t dst){
    const uint32_t a=src>>24;if(!a)return dst;if(a==255)return src;
    uint32_t m=0;for(unsigned sh:{0u,8u,16u,24u})m|=std::min(255u,((src>>sh)&255u)+(((dst>>sh)&255u)*(255-a)+127)/255)<<sh;
    return m;
}
// Projected origin-cell centre, rounded like the integer renderers.
inline std::pair<double,double> anchor(const OriginalMapCamera& camera,int x,int y){
    const auto p=originalMapProjectTile(camera,x,y);
    const double s=originalMapEffectiveScale(camera);
    if(s==std::floor(s))return {std::floor(p.x+.5),std::floor(p.y+.5)};
    return {p.x,p.y};
}
}
// HYPOTHESIS(placement-tint): the DATA1024 4EF692 draw uses a 565
// green mask. The Xia clay preview retains dark detail within green
// and yellow silhouettes. The fallback cell opacity and seams in mixed
// footprints are approximate. Colours are premultiplied.
inline constexpr uint32_t buildingPreviewBlockedColor=0x96960000u;
inline constexpr uint32_t buildingPreviewBlockedBorderColor=0x48480000u;
inline constexpr uint32_t buildingPreviewValidColor=0x84008400u;
inline constexpr uint32_t buildingPreviewValidBorderColor=0x48004800u;
inline constexpr uint32_t buildingPreviewWarningColor=0x90909000u;
inline constexpr uint32_t buildingPreviewWarningBorderColor=0x48484800u;
inline uint32_t buildingPreviewLegalColor(const BuildingPreviewPlacement& p){
    return p.allValid&&p.fengShuiWarning?buildingPreviewWarningColor:buildingPreviewValidColor;
}
inline uint32_t buildingPreviewBorderColor(const BuildingPreviewPlacement& p,TilePreviewState state){
    if(state==TilePreviewState::Blocked)return buildingPreviewBlockedBorderColor;
    return p.allValid&&p.fengShuiWarning?buildingPreviewWarningBorderColor:buildingPreviewValidBorderColor;
}
inline uint32_t buildingPreviewGhostTint(const BuildingPreviewPlacement& p){
    return !p.allValid?0xFFFF0000u:p.fengShuiWarning?0xFFFFFF00u:0xFF00FF00u;
}
// Fills the flat cell diamond of (x,y) with `color`.
inline void paintBuildingPreviewDiamond(DecodedImage& target,const OriginalMapCamera& camera,int x,int y,uint32_t color){
    if(!target.valid()||target.width!=camera.width||target.height!=camera.height)return;
    const double s=originalMapEffectiveScale(camera);if(!(s>0))return;
    const auto [cx,cy]=building_preview_detail::anchor(camera,x,y);
    const double hw=39*s,hh=20*s;
    const int x0=std::max(0,int(std::floor(cx-hw))),x1=std::min(int(target.width),int(std::ceil(cx+hw)));
    const int y0=std::max(0,int(std::floor(cy-hh))),y1=std::min(int(target.height),int(std::ceil(cy+hh)));
    for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px){
        if(std::abs(px+.5-cx)/hw+std::abs(py+.5-cy)/hh>1.0)continue;
        auto& d=target.pixelsBGRA[size_t(py)*target.width+size_t(px)];d=building_preview_detail::over(color,d);
    }
}
// Draws a crisp isometric diamond outline for (x,y) with `color`.
inline void paintBuildingPreviewDiamondBorder(DecodedImage& target,const OriginalMapCamera& camera,int x,int y,uint32_t color,double edgeFraction=0.05){
    if(!target.valid()||target.width!=camera.width||target.height!=camera.height)return;
    const double s=originalMapEffectiveScale(camera);if(!(s>0))return;
    const auto [cx,cy]=building_preview_detail::anchor(camera,x,y);
    const double hw=39*s,hh=20*s;
    const double inner=std::clamp(1.0-edgeFraction,0.0,1.0);
    const int x0=std::max(0,int(std::floor(cx-hw))),x1=std::min(int(target.width),int(std::ceil(cx+hw)));
    const int y0=std::max(0,int(std::floor(cy-hh))),y1=std::min(int(target.height),int(std::ceil(cy+hh)));
    for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px){
        const double dist=std::abs(px+.5-cx)/hw+std::abs(py+.5-cy)/hh;
        if(dist>1.0||dist<inner)continue;
        auto& d=target.pixelsBGRA[size_t(py)*target.width+size_t(px)];d=building_preview_detail::over(color,d);
    }
}
// Draws the ghost at the camera's effective scale (nearest for >=1, box below 1),
// using the selected color channels of each decoded pixel.
inline void blendBuildingPreviewSprite(DecodedImage& target,const OriginalMapCamera& camera,const BuildingPreviewSprite& sprite,
        int originX,int originY,uint32_t mask){
    if(!target.valid()||target.width!=camera.width||target.height!=camera.height)return;
    const double s=originalMapEffectiveScale(camera);if(!(s>0))return;
    const auto [ax,ay]=building_preview_detail::anchor(camera,originX,originY);
    for(const auto& layer:sprite.layers){if(!layer.image)continue;const auto& im=*layer.image;
        const double L=ax+layer.left*s,T=ay+layer.top*s;
        const int x0=std::max(0,int(std::floor(L))),x1=std::min(int(target.width),int(std::ceil(L+im.width*s)));
        const int y0=std::max(0,int(std::floor(T))),y1=std::min(int(target.height),int(std::ceil(T+im.height*s)));
        for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px){
            float acc[4]={0,0,0,0};
            if(s>=1){
                const int sx=int(std::floor((px+.5-L)/s)),sy=int(std::floor((py+.5-T)/s));
                if(sx<0||sy<0||sx>=int(im.width)||sy>=int(im.height))continue;
                const uint32_t p=im.pixelsBGRA[size_t(sy)*im.width+size_t(sx)];
                for(unsigned c=0;c<4;++c)acc[c]=float((p>>(8*c))&255u);
            }else{
                const double u0=(px-L)/s,u1=(px+1-L)/s,v0=(py-T)/s,v1=(py+1-T)/s;
                for(int sy=std::max(0,int(std::floor(v0)));sy<std::min(int(im.height),int(std::ceil(v1)));++sy){
                    const double wy=std::min(v1,sy+1.0)-std::max(v0,double(sy));if(wy<=0)continue;
                    for(int sx=std::max(0,int(std::floor(u0)));sx<std::min(int(im.width),int(std::ceil(u1)));++sx){
                        const double wx=std::min(u1,sx+1.0)-std::max(u0,double(sx));if(wx<=0)continue;
                        const uint32_t p=im.pixelsBGRA[size_t(sy)*im.width+size_t(sx)];
                        for(unsigned c=0;c<4;++c)acc[c]+=float(wx*wy*s*s)*float((p>>(8*c))&255u);
                    }
                }
            }
            if(acc[3]<0.5f)continue;
            uint32_t pixel=0;
            for(unsigned c=0;c<4;++c){
                float v=acc[c];
                if(c<3&&!(mask&(255u<<(8*c))))v=0;
                pixel|=uint32_t(std::min(255.f,std::floor(v+.5f)))<<(8*c);
            }
            auto& d=target.pixelsBGRA[size_t(py)*target.width+size_t(px)];d=building_preview_detail::over(pixel,d);
        }
    }
}
// A valid sprite carries the color itself. An invalid footprint uses
// individual diamonds so a blocked cell cannot obscure an allowed one.
inline void paintBuildingPreview(DecodedImage& target,const OriginalMapCamera& camera,const BuildingPreviewPlacement& placement,
        const BuildingPreviewSprite* sprite){

    for(const auto& t:placement.tiles){
        const auto color=t.state==TilePreviewState::Blocked?buildingPreviewBlockedColor:buildingPreviewLegalColor(placement);
        paintBuildingPreviewDiamond(target,camera,t.x,t.y,color);
        paintBuildingPreviewDiamondBorder(target,camera,t.x,t.y,buildingPreviewBorderColor(placement,t.state));
    }
    if(sprite&&placement.allValid)
        blendBuildingPreviewSprite(target,camera,*sprite,placement.originX,placement.originY,buildingPreviewGhostTint(placement));
}

} // namespace game_lab
