// SPDX-License-Identifier: MIT
#include "map_surface.hpp"
#include "city_mission_construction.hpp"
#include "city_playback.hpp"
#include "../original_pak.hpp"
#include "../original_campaign.hpp"
#include "../asset_bytes.hpp"
#include "../cg_image_conversion.hpp"
#include "../sg3_sprite_cache.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <iomanip>
#include <map>
#include <set>
#include <tuple>
#include <sstream>
#include <limits>
#include <sys/wait.h>
#include <sys/stat.h>
#include "../original_world_checkpoint_io.hpp"
#include "../original_player_building.hpp"
#include <zlib.h>
namespace {
using Bytes=std::vector<uint8_t>;
size_t checks=0;
void need(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
using GroupKey=std::tuple<uint32_t,int,int>;
GroupKey storedGroupKey(const game_lab::OriginalTerrainState& state,size_t cell){
    return {state.image[cell],int(cell%228)-int(state.draw[cell]&7),
        int(cell/228)-int((state.draw[cell]>>3)&7)};
}
bool markerConstraint(const game_lab::OriginalTerrainState& state,size_t cell){
    const auto n=uint32_t(state.subTile[cell]&15)+1;
    return bool(state.draw[cell]&64)==((state.draw[cell]&7)==0&&uint32_t((state.draw[cell]>>3)&7)==n-1);
}
struct StoredGroupAudit {
    const game_lab::OriginalMapTerrain& terrain;
    const game_lab::OriginalTerrainState& state;
    uint32_t origin,side;
    std::map<GroupKey,size_t> members;
    StoredGroupAudit(const game_lab::OriginalMapTerrain& t,const game_lab::OriginalTerrainState& s):terrain(t),state(s){
        const auto activity=game_lab::analyzeOriginalMap(t);origin=activity.cropOrigin;side=activity.cropSide;
        for(uint32_t y=origin;y<origin+side;++y)for(uint32_t x=origin;x<origin+side;++x){
            const size_t cell=size_t(y)*228+x;
            if(!(terrain.flags[cell]&0x80000u)&&state.image[cell])++members[storedGroupKey(state,cell)];
        }
    }
    bool touchesInactive(size_t cell)const{
        const auto [word,ax,ay]=storedGroupKey(state,cell);(void)word;
        const int n=int(state.subTile[cell]&15)+1;
        for(int y=0;y<n;++y)for(int x=0;x<n;++x){
            const int px=ax+x,py=ay+y;
            if(px<int(origin)||py<int(origin)||px>=int(origin+side)||py>=int(origin+side)||
                (terrain.flags[size_t(py)*228+size_t(px)]&0x80000u))return true;
        }
        return false;
    }
    bool complete(size_t cell)const{
        const auto key=storedGroupKey(state,cell);const auto [word,ax,ay]=key;
        const uint32_t n=uint32_t(state.subTile[cell]&15)+1;
        if((state.draw[cell]&7)>=n||((state.draw[cell]>>3)&7)>=n||touchesInactive(cell))return false;
        const auto found=members.find(key);if(found==members.end()||found->second!=size_t(n)*n)return false;
        for(uint32_t y=0;y<n;++y)for(uint32_t x=0;x<n;++x){
            const size_t next=size_t(ay+int(y))*228+size_t(ax+int(x));
            if(state.image[next]!=word||uint32_t(state.subTile[next]&15)+1!=n||
                (state.draw[next]&63)!=x+8*y)return false;
        }
        return true;
    }
};
void put(Bytes& b,size_t p,uint32_t n,unsigned width=4){for(unsigned i=0;i<width;++i)b.at(p+i)=uint8_t(n>>(8*i));}
void write(const std::filesystem::path& p,const Bytes& b){std::filesystem::create_directories(p.parent_path());std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());if(!f)throw std::runtime_error("owned fixture write");}
Bytes framed(const Bytes& b){Bytes out(4);put(out,0,0xfedcbaaa);for(size_t p=0;p<b.size();p+=32768){auto n=std::min(size_t(32768),b.size()-p);Bytes z(compressBound(n));uLongf length=z.size();if(compress2(z.data(),&length,b.data()+p,n,9)!=Z_OK)throw std::runtime_error("fixture compression");size_t q=out.size();out.resize(q+12+length);put(out,q,0xabcdefff);put(out,q+4,uint32_t(length));put(out,q+8,uint32_t(n));std::copy(z.begin(),z.begin()+length,out.begin()+q+12);}return out;}
void fixture(const std::filesystem::path& root){
    using game_lab::OriginalTerrainState;
    Bytes map(OriginalTerrainState::flatEnd);map[0]=5;map[2]=254;map[3]=202;map[6]=2;put(map,84,84);
    for(size_t i=0;i<51984;++i)put(map,OriginalTerrainState::terrainOffset+i*4,0x80000);
    const size_t cell=114*228+114;put(map,OriginalTerrainState::terrainOffset+cell*4,128);put(map,OriginalTerrainState::imageOffset+cell*4,3u<<14);
    write(root/"Cities/own.map",framed(map));
    constexpr size_t table=40680;Bytes sg(table+203*64);put(sg,0,uint32_t(sg.size()));put(sg,4,213);put(sg,12,203);put(sg,16,202);
    const size_t record=table+201*64;put(sg,record+4,3200);put(sg,record+8,3200);put(sg,record+20,78,2);put(sg,record+22,40,2);put(sg,record+50,30,2);sg[record+55]=1;
    write(root/"DATA/China_Terrain.sg3",sg);Bytes pixels(3200);for(size_t p=0;p<pixels.size();p+=2)put(pixels,p,0x03e0,2);write(root/"DATA/China_Terrain.555",pixels);
}
void candidateChecks(const std::filesystem::path& root){
    using namespace game_lab;
    auto base=loadOriginalMapTerrain((root/"Cities/own.map").string()).terrain;
    auto state=*loadOriginalTerrainState((root/"Cities/own.map").string());
    auto reset=[&]{std::fill(base.flags.begin(),base.flags.end(),0x80000u);std::fill(state.terrain.begin(),state.terrain.end(),0x80000u);
        std::fill(state.image.begin(),state.image.end(),0);std::fill(state.draw.begin(),state.draw.end(),0);std::fill(state.subTile.begin(),state.subTile.end(),0);};
    const uint32_t origin=analyzeOriginalMap(base).cropOrigin;
    auto cell=[&](uint32_t x,uint32_t y){return size_t(y+origin)*228+x+origin;};
    auto group=[&](uint32_t x,uint32_t y,uint32_t n,uint32_t word){for(uint32_t v=0;v<n;++v)for(uint32_t u=0;u<n;++u){
        const auto i=cell(x+u,y+v);base.flags[i]=state.terrain[i]=128;state.image[i]=word;state.subTile[i]=uint8_t(n-1);state.draw[i]=uint8_t(u+8*v);}};
    SG3Archive archive;archive.version=213;archive.numImages=1;archive.sprites.resize(1);
    auto& sprite=archive.sprites[0];sprite.type=0;sprite.width=sprite.height=2;sprite.length=8;
    const auto pixels=root/"candidate.555";write(pixels,Bytes{0xe0,3,0xe0,3,0xe0,3,0xe0,3});
    std::vector<MapImageGridTileset> tiles{{3,&archive,pixels.string(),1}};
    OriginalMapCamera camera;camera.width=256;camera.height=192;camera.centerX=camera.centerY=40.5;
    auto render=[&]{return renderMapSurfaceCandidateViewport(base,state,tiles,camera);};
    reset();group(40,40,2,3u<<14);auto full=render();
    need(full.verified.decodedCells==0&&full.verified.geometryUnsupported==4&&full.candidate.structuralCells==4&&full.candidate.decodedCells==4&&full.candidate.decodedGroups==1,"candidate retains strict failure but decodes one complete stored group");
    need(full.candidate.paintedPixels==4&&std::count(full.image.pixelsBGRA.begin(),full.image.pixelsBGRA.end(),0xff00ff00u)==4,"regular canvas is painted once,not once per member");
    group(42,40,2,3u<<14);auto adjacent=render();need(adjacent.candidate.decodedCells==8&&adjacent.candidate.decodedGroups==2&&adjacent.candidate.paintedPixels==8,"adjacent same-image groups keep distinct anchors");
    reset();group(40,40,2,3u<<14);base.flags[cell(41,41)]|=0x80000u;need(render().candidate.decodedCells==0,"incomplete inactive group remains unknown");
    reset();group(40,40,2,3u<<14);state.draw[cell(41,41)]=0;need(render().candidate.decodedCells==0,"duplicate offsets cannot manufacture a complete group");
    reset();group(40,40,2,3u<<14);state.subTile[cell(41,41)]=0;need(render().candidate.decodedCells==0,"mixed group sides fail closed");
    reset();group(40,40,2,3u<<14);state.draw[cell(41,41)]=7;need(render().candidate.decodedCells==0,"out-of-side offset is not clamped");
    reset();group(0,0,1,3u<<14);state.draw[cell(0,0)]=7;need(render().candidate.decodedCells==0,"negative inferred anchor is rejected before indexing");
    reset();group(83,83,1,3u<<14);state.subTile[cell(83,83)]=1;need(render().candidate.decodedCells==0,"footprint beyond active crop is rejected");
    reset();group(40,40,16,3u<<14);need(render().candidate.decodedCells==0,"four-bit size cannot bypass three-bit offset range");
    reset();group(40,40,2,3u<<14);const auto oldPath=tiles[0].internal555;tiles[0].internal555=(root/"missing-candidate.555").string();
    auto missing=render();need(missing.candidate.decodedCells==0&&missing.candidate.decodeFailureCells==4&&missing.candidate.paintedPixels==0,"candidate missing payload is not decoded coverage");
    const auto cut=root/"truncated-candidate.555";write(cut,Bytes{0xe0,3});tiles[0].internal555=cut.string();
    need(render().candidate.decodeFailureCells==4&&render().candidate.decodedCells==0,"truncated candidate payload never produces a partial success");
    tiles[0].internal555=(root/"missing-candidate.555").string();
    camera.centerX=camera.centerY=0;missing=render();need(missing.candidate.decodeFailureCells==4&&missing.candidate.decodedCells==0,"offscreen failed payload still validated");
    tiles[0].internal555=oldPath;auto offscreen=render();need(offscreen.candidate.decodedCells==4&&offscreen.candidate.drawnCells==0,"offscreen payload and visible paint counts stay separate");
    camera.centerX=camera.centerY=40.5;camera.centerX=std::numeric_limits<double>::quiet_NaN();need(!render().image.valid(),"invalid camera cannot allocate or paint candidates");camera.centerX=40.5;
    sprite.mirrorOffset=1;need(render().candidate.decodedCells==0,"forward/cyclic mirror is rejected");sprite.mirrorOffset=0;
    // The candidate path follows the logical mirror identity,not a physical-ID cache shortcut.
    SG3Archive mirrored=archive;mirrored.numImages=2;mirrored.sprites.push_back(SG3Sprite{});mirrored.sprites[1].mirrorOffset=-1;
    write(pixels,Bytes{0,0x7c,0xe0,3,0x1f,0,0xff,0x7f});tiles={{3,&mirrored,pixels.string(),1}};reset();group(40,40,1,(3u<<14)|1);
    auto reflected=render();need(reflected.candidate.decodedCells==1&&reflected.image.pixelsBGRA[94*256+127]==0xff00ff00u&&reflected.image.pixelsBGRA[94*256+128]==0xffff0000u,"backward mirror keeps exact reflected candidate pixels");
    tiles={{3,&archive,pixels.string(),1}};
    sprite.type=30;sprite.width=158;sprite.height=80;sprite.length=sprite.uncompressedLength=12800;sprite.tileSize=2;
    write(pixels,Bytes(12800,0));reset();group(40,40,3,3u<<14);auto different=render();
    need(different.candidate.structuralCells==9&&different.candidate.decodedCells==9&&different.candidate.decodedGroups==1&&different.verified.geometryUnsupported==9,"declared 2x2 base remains a full decoded canvas for a candidate 3x3 storage group");
    need(different.candidate.paintedPixels==6400,"SG3 base pixels are not stretched to fit storage group size");
    // Two namespaces share logical index zero but carry different pixels. Their
    // overlapping canvases exercise premultiplied alpha and deterministic order.
    SG3Archive green,red;green.version=red.version=214;green.numImages=red.numImages=1;green.sprites.resize(1);red.sprites.resize(1);
    auto& g=green.sprites[0];g.type=0;g.width=100;g.height=60;g.length=12000;
    auto& r=red.sprites[0];r=g;r.offset=12000;r.alphaLength=6000+24;
    Bytes data(24000);for(size_t i=0;i<6000;++i){put(data,2*i,0x03e0,2);put(data,12000+2*i,0x7c00,2);}
    for(size_t left=6000;left;){const size_t n=std::min(left,size_t(250));data.push_back(uint8_t(n));data.insert(data.end(),n,16);left-=n;}
    write(pixels,data);tiles={{3,&green,pixels.string(),1},{8,&red,pixels.string(),1}};
    reset();group(40,40,1,3u<<14);group(41,40,1,8u<<14);auto blended=render();
    need(blended.candidate.decodedGroups==2&&blended.candidate.drawnGroups==2&&blended.candidate.decodedCells==2,"candidate cache separates same logical ID in different archives");
    need(std::count(blended.image.pixelsBGRA.begin(),blended.image.pixelsBGRA.end(),0xff847b00u)>0,"candidate overlapping alpha uses premultiplied source-over");
    std::reverse(tiles.begin(),tiles.end());need(render().image.pixelsBGRA==blended.image.pixelsBGRA,"candidate painter order does not depend on archive input order");
}

Bytes authoredPackage(const std::vector<Bytes>& payloads){
    Bytes out(4);put(out,0,0xfedcbaaa);std::vector<uint32_t> offsets;
    for(size_t i=0;i<payloads.size();++i){if(i)offsets.push_back(uint32_t(out.size()));auto f=framed(payloads[i]);out.insert(out.end(),f.begin()+4,f.end());}
    if(offsets.empty())offsets.push_back(uint32_t(out.size()));
    const size_t footer=out.size();out.resize(footer+68);put(out,footer,0xaaabcdef);put(out,footer+4,0x3c);
    for(size_t i=0;i<offsets.size();++i)put(out,footer+8+4*i,offsets[i]);
    put(out,footer+52,uint32_t(offsets.size()-1));put(out,footer+56,0xaaabcdef);put(out,footer+60,4);put(out,footer+64,0xaaaabbcc);return out;
}
void pakChecks(const std::filesystem::path& root){
    using namespace game_lab;
    std::ifstream stream(root/"Cities/own.map",std::ios::binary);Bytes compressed((std::istreambuf_iterator<char>(stream)),{});
    auto decoded=decodeOriginalMapContainer(compressed);need(decoded.complete,"owned city has complete source payload");
    auto second=decoded.payload;put(second,OriginalTerrainState::imageOffset+4*(114*228+114),(3u<<14)|1);
    std::filesystem::create_directories(root/"Campaigns");const auto pakPath=root/"Campaigns/own.pak";
    write(pakPath,authoredPackage({Bytes{'x'},decoded.payload,second}));
    auto configured=ResourceRoot::fromAbsolute(root.string());auto source=OriginalMapSource{OriginalMapSourceKind::PakCity,"Campaigns/own.pak","owned package city",1};
    auto selected=loadOriginalMapSource(configured,source);need(selected.surfaceState&&selected.surfaceState->image[114*228+114]==(3u<<14),"PAK selected part keeps its stored image plane");
    AppMapSurface app(configured);need(app.select(source,selected.map.terrain),"App accepts actual package-city source");
    OriginalMapCamera c;c.width=256;c.height=192;c.centerX=c.centerY=42;auto image=app.renderPreview(c);
    need(image.verified.decodedCells==1&&std::count(image.image.pixelsBGRA.begin(),image.image.pixelsBGRA.end(),0xff00ff00u)==1600,"PAK stored surface reaches exact native pixels without substituting a loose MAP");
    source.partIndex=2;selected=loadOriginalMapSource(configured,source);need(selected.surfaceState&&selected.surfaceState->image[114*228+114]==((3u<<14)|1),"same-terrain parts retain distinct stored image identities");
    need(app.select(source,selected.map.terrain)&&app.render(c).stats.decodedCells==0,"part selection does not retain previous part pixels");
    source.partIndex=0;need(!app.select(source,selected.map.terrain)&&!app.available(),"non-city part clears previous PAK surface");
    source.partIndex=99;need(!app.select(source,selected.map.terrain)&&!app.available(),"stale PAK index fails closed");
    source.partIndex=1;source.relativePath="../outside.pak";need(!app.select(source,selected.map.terrain),"PAK source cannot escape root");
    source.relativePath="Campaigns/own.pak";source.kind=OriginalMapSourceKind::PakSummary;need(!app.select(source,selected.map.terrain),"package summary has no invented surface");
    source.kind=OriginalMapSourceKind::SaveFile;need(!app.select(source,selected.map.terrain),"SAV source cannot borrow PAK or MAP image fields");
    source.kind=OriginalMapSourceKind::PakCity;auto wrong=selected.map.terrain;wrong.flags[0]^=1;
    need(!app.select(source,wrong),"PAK surface rejects mismatched expected terrain");
    auto shortCity=decoded.payload;shortCity.resize(OriginalMapCellLayers::mapperFertileOffset+51984);write(pakPath,authoredPackage({Bytes{'x'},shortCity}));
    selected=loadOriginalMapSource(configured,source);need(selected.map.terrain.valid()&&!selected.surfaceState&&!app.select(source,selected.map.terrain),"numerical-only package city remains inspectable without invented surface state");
    auto corrupt=authoredPackage({Bytes{'x'},decoded.payload});corrupt[corrupt.size()-4]^=1;write(pakPath,corrupt);
    need(!app.select(source,wrong)&&!app.available()&&!app.render(c).image.valid(),"corrupt complete container cannot expose a stale or partial scene");
}

void preferenceChecks(const std::filesystem::path& path){
    using namespace game_lab;
    std::filesystem::create_directories(path);
    const auto root=ResourceRoot::fromAbsolute(path.string());
    AppCityPlaybackPreferences missing;std::string error;
    need(!missing.annualDemandResponseMode,"no default annual response mode");
    need(!readAppCityPlaybackPreferences(root,missing,error)&&!missing.annualDemandResponseMode,"missing preference file leaves mode unknown");
    Bytes bytes(0x32C);put(bytes,0x14,80);put(bytes,0x58,80);bytes[0x0B]=1;
    bytes[0x9B]=17;bytes[0x9D]=251;bytes[0x9E]=3;bytes[0x9F]=7;
    for(uint8_t mode:{uint8_t(0),uint8_t(1),uint8_t(2),uint8_t(3),uint8_t(255)}){
        bytes[0x9C]=mode;write(path/"Emperor.inf",bytes);
        AppCityPlaybackPreferences parsed;
        need(readAppCityPlaybackPreferences(root,parsed,error)&&parsed.annualDemandResponseMode==mode,
            "read exact annual response byte without widening or replacing unsupported values");
        need(parsed.speed==80&&parsed.personalSpeed==80&&parsed.soundEffects,"adjacent annual preference does not alter existing preferences");
    }
    bytes.pop_back();write(path/"Emperor.inf",bytes);AppCityPlaybackPreferences shortFile;
    need(!readAppCityPlaybackPreferences(root,shortFile,error)&&!shortFile.annualDemandResponseMode,"short preferences cannot supply an annual response mode");
}
void authored(const std::filesystem::path& root){
    preferenceChecks(root/"preferences");
    const auto westOrigin=game_lab::cityView0EffectOrigin(75,148,140);
    need(westOrigin&&*westOrigin==std::array<int32_t,2>{-10,69},
        "effects retain their signed draw origin when the west edge of the view crosses the city crop");
    need(!game_lab::cityView0EffectOrigin(0,0,140),"an unbound storage origin still refuses projection");
    using namespace game_lab;fixture(root);const auto configured=ResourceRoot::fromAbsolute(root.string());AppMapSurface app(configured);
    auto map=loadOriginalMapTerrain((root/"Cities/own.map").string());need(map.status==OriginalMapStatus::LoadedTerrain,"owned MAP parses");
    need(app.select("Cities/own.map",map.terrain),"App selects same complete MAP");OriginalMapCamera c;c.centerX=c.centerY=42;c.width=256;c.height=192;
    auto image=app.render(c);need(image.image.valid()&&image.stats.nonzeroCells==1&&image.stats.decodedCells==1,"stored surface is rendered rather than numerical flags");
    need(app.diagnostics(image.stats).totalUnknown==0&&app.diagnostics(image.stats).cells.empty(),"complete source has no invented issue coordinates");
    need(std::count(image.image.pixelsBGRA.begin(),image.image.pixelsBGRA.end(),0xff00ff00u)==1600,"owned RGB555 art reaches exact native pixels");
    auto cg=createCGImageFromPremultipliedBGRA(image.image.width,image.image.height,image.image.pixelsBGRA);need(cg!=nullptr,"App CGImage creation");if(cg)CGImageRelease(cg);
    need(!app.select("../outside.map",map.terrain)&&!app.available()&&!app.render(c).image.valid(),"unsafe selection clears previous surface");
    need(app.select("Cities/own.map",map.terrain),"selection recovers after failure");auto wrong=map.terrain;wrong.activeSide=112;
    need(!app.select("Cities/own.map",wrong)&&!app.available(),"different crop cannot reuse old surface");wrong=map.terrain;wrong.flags[0]^=1;
    need(!app.select("Cities/own.map",wrong),"different field snapshot refused");
    AppMapSurface missing(configured);std::filesystem::rename(root/"DATA",root/"assets-absent");need(missing.select("Cities/own.map",map.terrain),"missing assets keep measured unknown surface");
    auto unknown=missing.render(c);need(unknown.image.valid()&&unknown.stats.archiveUnavailable==1&&unknown.stats.decodedCells==0,"missing archive is counted,not substituted");
    const auto missingIssues=missing.diagnostics(unknown.stats);
    need(missingIssues.cells.size()==1&&missingIssues.unlocated==0&&missingIssues.cells[0].x==42&&missingIssues.cells[0].y==42&&missingIssues.cells[0].kind==AppSurfaceIssueKind::ArchiveUnavailable,"missing archive has source-bound active coordinates and class");
    need(describeAppSurfaceDiagnostics(missingIssues).find("活动(42,42)")!=std::string::npos,"diagnostic text exposes zero-based coordinates");
    need(describeAppSurfaceDiagnostics(missingIssues,0).find("0/1")!=std::string::npos,"bounded issue list declares omitted rows");
    missing.clear();need(missing.diagnostics(unknown.stats).cells.empty()&&missing.diagnostics(unknown.stats).unlocated==1,"cleared source cannot reuse old coordinates");
    auto onlyFailure=image.stats;onlyFailure.decodedCells=0;onlyFailure.decodeFailures=1;
    need(app.diagnostics(onlyFailure).unlocated==1&&app.diagnostics(onlyFailure).cells.empty(),"decode failure without per-cell evidence remains explicitly unlocated");
    need(std::all_of(unknown.image.pixelsBGRA.begin(),unknown.image.pixelsBGRA.end(),[](uint32_t p){return p==0;}),"unknown surface remains transparent");
    auto state=*loadOriginalTerrainState((root/"Cities/own.map").string());auto terrain=map.terrain;
    const size_t anchor=114*228+114;
    for(size_t y=0;y<2;++y)for(size_t x=0;x<2;++x){const size_t i=anchor+y*228+x;
        terrain.flags[i]=128;state.image[i]=3u<<14;state.subTile[i]=1;state.draw[i]=uint8_t(x+8*y);}
    need(StoredGroupAudit(terrain,state).complete(anchor+229),"complete stored 2x2 group has one implied anchor");
    auto broken=state;broken.image[anchor+229]++;
    need(!StoredGroupAudit(terrain,broken).complete(anchor),"foreign image breaks stored group");
    broken=state;broken.subTile[anchor+229]=2;
    need(!StoredGroupAudit(terrain,broken).complete(anchor),"mixed stored sides rejected");
    broken=state;broken.draw[anchor+229]=0;
    need(!StoredGroupAudit(terrain,broken).complete(anchor),"duplicate offset rejects missing member");
    broken=state;auto extra=terrain;extra.flags[anchor+2]=128;broken.image[anchor+2]=3u<<14;broken.draw[anchor+2]=2;
    need(!StoredGroupAudit(extra,broken).complete(anchor),"extra cell sharing implied anchor rejected");
    auto inactive=terrain;inactive.flags[anchor+229]|=0x80000u;
    need(!StoredGroupAudit(inactive,state).complete(anchor)&&StoredGroupAudit(inactive,state).touchesInactive(anchor),"inactive footprint cannot be complete");
    broken=state;for(size_t y=0;y<2;++y)for(size_t x=0;x<2;++x)broken.draw[anchor+y*228+x]|=64;
    need(StoredGroupAudit(terrain,broken).complete(anchor),"uninterpreted upper draw bits do not change low-six group constraint");
    broken=state;broken.draw[anchor+228]|=64;
    need(markerConstraint(broken,anchor+228)&&markerConstraint(broken,anchor+229),"marker constraint distinguishes column-zero last row");
    broken=state;broken.draw[anchor+229]|=64;
    need(!markerConstraint(broken,anchor+228)&&!markerConstraint(broken,anchor+229),"bottom-right marker hypothesis is falsifiable");
    for(bool foreign:{false,true}){
        const auto own=root/(foreign?"foreign":"conflict");fixture(own);
        constexpr size_t table=40680,q=table+201*64;Bytes sg(table+203*64);
        put(sg,0,uint32_t(sg.size()));put(sg,4,213);put(sg,12,203);put(sg,16,202);
        put(sg,q+4,foreign?8:12800);put(sg,q+8,foreign?0:12800);put(sg,q+20,foreign?2:158,2);put(sg,q+22,foreign?2:80,2);put(sg,q+50,foreign?0:30,2);sg[q+55]=foreign?0:2;
        write(own/"DATA/China_Terrain.sg3",sg);write(own/"DATA/China_Terrain.555",Bytes(foreign?8:12800,0));
        AppMapSurface inspect(ResourceRoot::fromAbsolute(own.string()));need(inspect.select("Cities/own.map",map.terrain),"owned issue source selects");
        auto rejected=inspect.render(c);auto issues=inspect.diagnostics(rejected.stats);
        need(issues.totalUnknown==1&&issues.cells.size()==1&&issues.unlocated==0&&issues.cells[0].x==42&&issues.cells[0].y==42&&issues.cells[0].kind==(foreign?AppSurfaceIssueKind::BlockGeometryUnsupported:AppSurfaceIssueKind::GroupSideConflict),"geometry issue class and coordinates reflect the actual rejection");
    }
    const auto unused=root/"outside-index";fixture(unused);
    Bytes limited(40680+203*64);put(limited,0,uint32_t(limited.size()));put(limited,4,213);put(limited,12,203);put(limited,16,200);
    write(unused/"DATA/China_Terrain.sg3",limited);AppMapSurface outside(ResourceRoot::fromAbsolute(unused.string()));
    need(outside.select("Cities/own.map",map.terrain),"archive with absent referenced logical ID remains inspectable");
    const auto absent=outside.diagnostics(outside.render(c).stats);
    need(absent.cells.size()==1&&absent.unlocated==0&&absent.cells[0].kind==AppSurfaceIssueKind::IndexUnresolved&&absent.cells[0].x==42&&absent.cells[0].y==42,"invalid logical index is located without inventing geometry");
    candidateChecks(root);
    std::filesystem::rename(root/"assets-absent",root/"DATA");pakChecks(root);
    std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"original_data\":false}\n";
}
// Real SAVs and admitted App playback only. The independent oracle starts
// from the north image in the world, not the turned selector's result.
int walkerTurnTest(const game_lab::ResourceRoot& root){
    using namespace game_lab;
    AppCityPlaybackPreferences preferences;std::string error;
    need(readAppCityPlaybackPreferences(root,preferences,error),"walker preferences");
    const auto catalog=enumerateOriginalMapSources(root);need(catalog.complete,"walker source catalog");
    std::map<unsigned,SG3Archive> archives;std::map<unsigned,std::string> companions;
    for(unsigned slot:{38u,39u,40u}){
        const auto path=root.resolve(std::string("DATA/")+originalFigureArchiveName(slot));
        archives[slot]=loadSG3(path);companions[slot]=std::filesystem::path(path).replace_extension(".555").string();
    }
    size_t sources=0,frames=0,commands=0,picks=0,moved=0,mirrored=0,skipped=0;
    std::set<unsigned> types,headings;
    size_t roadWords=0,mixedFrames=0,walkerHits=0,baseHits=0,roadHits=0;
    std::map<unsigned,unsigned> overlapHits;
    std::set<unsigned> winners;
    std::set<std::pair<size_t,size_t>> overlapSources;
    std::map<unsigned,size_t> byUpdate;
    size_t rawShadowMarkers=0,rawHighBitAliases=0;
    // HYPOTHESIS(figure-shadow-marker): this oracle reads the actual type-256
    // literal words itself. In particular, 0xfc00 decodes to the same RGB as
    // 0x7c00 but is not a shadow marker. This is independent of the production
    // figure shadow transform and preserves generic decoded source pixels.
    const auto shadowOracle=[&](const SG3Archive& archive,size_t index,const std::string& companion){
        const auto source=resolveSG3Sprite(archive,index,companion);
        auto image=decodeSG3Sprite(archive,index,companion).image;
        need(source.status==SG3DecodeStatus::Decoded&&image.valid(),"independent walker SG3 decode");
        const auto& sprite=source.sprite;
        if(sprite.type!=256||sprite.alphaLength)return image;
        need(sprite.offset>=sprite.external,"invalid walker source offset");
        std::vector<uint8_t> bytes;
        need(detail::readRange(source.path,size_t(sprite.offset)-sprite.external,sprite.length,bytes),
            "walker shadow oracle cannot read source payload");
        size_t in=0,out=0;const size_t count=image.pixelsBGRA.size();
        while(in<bytes.size()){
            const unsigned length=bytes[in++];
            if(length==255){
                need(in<bytes.size(),"truncated walker shadow skip");
                const unsigned skip=bytes[in++];need(skip<=count-out,"walker shadow skip outside sprite");out+=skip;
            }else{
                need(length<=count-out&&size_t(length)<=(bytes.size()-in)/2,"walker shadow literals outside sprite");
                for(unsigned n=0;n<length;++n,++out,in+=2){
                    const uint16_t raw=uint16_t(bytes[in])|(uint16_t(bytes[in+1])<<8);
                    if(raw==0xfc00)++rawHighBitAliases;
                    if(raw!=0x7c00)continue;
                    ++rawShadowMarkers;
                    const size_t y=out/image.width,x=out%image.width;
                    const size_t pixel=y*image.width+(source.mirrored?image.width-1-x:x);
                    image.pixelsBGRA[pixel]=0x80000000u;
                }
            }
        }
        return image;
    };
    for(const auto& source:catalog.sources){
        if(source.kind!=OriginalMapSourceKind::SaveFile)continue;
        const auto path=root.resolve(source.relativePath);
        const auto save=loadOriginalSave(path);std::vector<uint8_t> raw;
        need(save.readStable&&save.layers.figures&&save.layers.figures->savedView==0&&
             detail::readFile(path,4u*1024u*1024u,raw),"stable north snapshot");
        AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
        AppCityPlayback play(surface,save,decodeOriginalMapContainer(raw).payload,preferences,1,0,false,&session);
        need(play.prepared(),"real city preparation");++sources;
        std::map<size_t,OriginalFigure> previous;
        for(unsigned n:{0u,1u,20u,100u}){
            while(play.status().updates<n)need(play.step((play.status().updates+1)*uint64_t(play.status().intervalMs)),"live city step");
            const auto& city=*surface.cityPlaybackState();
            const auto digest=surface.installedSceneDigest(),revision=surface.worldRevision();
            const auto& pool=city.figures.figures;
            OriginalMapCamera c;c.width=609;c.height=391;c.scale=n==20?2:1;
            c.centerX=c.centerY=save.terrain.activeSide/2.;
            const auto north=surface.renderCityWalkerPlane(c,FlatMapTurn::North);
            need(north.image.valid(),"valid live walker plane");
            // Only use the residential-wall pair for the mixed oracle.
            // The two saves have stable static stamps, including mills/wells.
            const auto stampCountExpected=std::count_if(save.buildings.footprints.begin(),save.buildings.footprints.end(),
                [](const auto& f){return f.type==53||f.type==72||f.type==231;});
            const auto probe=stampCountExpected==65?surface.renderCityTurnSlice(c,FlatMapTurn::North):AppCityTurnSlice{};
            if(stampCountExpected==65)need(probe.image.valid()&&probe.staticStamps==65&&probe.omittedRoads==8&&
                (probe.roads.size()==197||probe.roads.size()==191)&&probe.omittedBaseCells&&probe.omittedOverlays,"north slice coverage");
            skipped+=north.omittedCommands;byUpdate[n]+=north.commands.size();
            if(north.commands.empty())continue;
            const auto& focus=pool.at(north.commands.front().sourceSlot);
            c.centerX=focus.x+.25;c.centerY=focus.y-.125;
            for(const auto& o:north.commands){
                const auto& f=pool.at(o.sourceSlot);
                if(n==0){
                    const auto& saved=save.layers.figures->live;
                    const auto it=std::find_if(saved.begin(),saved.end(),[&](const auto& a){return a.slot==f.slot;});
                    need(it!=saved.end()&&it->image==f.image,"opening image must match the original SAV");
                }
                const auto old=previous.find(f.slot);
                if(old!=previous.end()&&old->second.type==f.type&&old->second.progress!=f.progress&&old->second.image!=f.image)++moved;
                previous[f.slot]=f;
            }
            std::map<size_t,std::array<std::optional<size_t>,4>> centres;
            const FlatMapTurn turns[]={FlatMapTurn::North,FlatMapTurn::Clockwise,FlatMapTurn::Half,FlatMapTurn::Counterclockwise};
            for(unsigned k=0;k<4;++k){
                const auto plane=surface.renderCityWalkerPlane(c,turns[k]);
                need(plane.image.valid()&&plane.commands.size()==north.commands.size()&&plane.omittedCommands==north.omittedCommands,
                     "turn changed visible actor set");
                std::vector<uint32_t> pixels(size_t(c.width)*c.height);
                std::vector<size_t> owner(pixels.size());
                struct Draw{int row,col,subY;size_t slot;int x,y;DecodedImage image;};
                std::vector<Draw> draws;
                for(size_t i=0;i<plane.commands.size();++i){
                    const auto& o=plane.commands[i];const auto& f=pool.at(north.commands[i].sourceSlot);
                    const unsigned d=(f.direction+2*k)%8,id=(f.image&0x3fff)-f.direction+d;
                    const auto& a=archives.at(f.image>>14);const auto& s=a.sprites.at(id);
                    need(o.sourceSlot==f.slot&&o.physicalId==id+1&&o.tileset==(f.image>>14),"turn selected wrong SG3 facing/frame");
                    mirrored+=s.mirrorOffset<0;headings.insert(f.direction);types.insert(f.type);++commands;
                    auto image=shadowOracle(a,id,companions.at(f.image>>14));
                    const int row[]={f.x+f.y,f.x-f.y,-f.x-f.y,f.y-f.x},col[]={f.x-f.y,-f.x-f.y,f.y-f.x,f.x+f.y};
                    const double x=f.x-c.centerX,y=f.y-c.centerY;
                    const double px[]={x-y,-x-y,y-x,x+y},py[]={x+y,x-y,-x-y,y-x};
                    const int sx[]={2,4,2,0,-2,-4,-2,0},sy[]={-1,0,1,2,1,0,-1,-2};
                    const int step=f.progress<10?f.progress+1:f.progress<20?int(f.progress)-19:0;
                    int rise=10;
                    const auto& surfaceData=*surface.previewTerrainState();
                    if(surfaceData.terrain.at(f.cell)&0x20000){
                        const auto road=surfaceData.roadDistance.at(f.cell);rise+=road==0?8:road==100?4:0;
                    }
                    const int left=int(std::floor(c.width*.5+px[k]*40*c.scale+.5))+(2+sx[d]*step-s.animationOffsetX)*int(c.scale);
                    const int top=int(std::floor(c.height*.5+py[k]*20*c.scale+.5))+(rise+sy[d]*step-f.height-s.animationOffsetY)*int(c.scale);
                    draws.push_back({row[k],col[k],sy[d]*step,f.slot,left,top,std::move(image)});
                }
                constexpr size_t house=10000,road=20000;
                const auto kind=[](size_t key)->unsigned{return key<house?1:key<road?2:4;};
                std::vector<unsigned char> layers(owner.size());
                const auto paint=[&](){
                    std::sort(draws.begin(),draws.end(),[](const auto& a,const auto& b){
                        return std::tie(a.row,a.col,a.subY,a.slot)<std::tie(b.row,b.col,b.subY,b.slot);});
                    for(const auto& draw:draws){
                        const auto& img=draw.image;
                        for(int y=std::max(0,draw.y);y<std::min(int(c.height),draw.y+int(img.height*c.scale));++y)
                        for(int x=std::max(0,draw.x);x<std::min(int(c.width),draw.x+int(img.width*c.scale));++x){
                            const auto p=img.pixelsBGRA[size_t((y-draw.y)/c.scale)*img.width+(x-draw.x)/c.scale];
                            const unsigned alpha=p>>24;if(!alpha)continue;
                            const auto index=size_t(y)*c.width+x;
                            layers[index]|=kind(draw.slot);
                            owner[index]=draw.slot;
                            auto& dst=pixels[index];uint32_t mixed=0;
                            for(unsigned shift:{0u,8u,16u,24u})
                                mixed|=(((p>>shift)&255)+(((dst>>shift)&255)*(255-alpha)+127)/255)<<shift;
                            dst=mixed;
                        }
                    }
                };
                paint();
                need(plane.image.pixelsBGRA==pixels,"walker pixels differ from independent frame, substep and depth");
                const auto hit=std::find_if(owner.begin(),owner.end(),[](size_t slot){return slot!=0;});
                need(hit!=owner.end(),"walker plane should have visible pixels");
                const size_t pixel=size_t(hit-owner.begin());
                const auto picked=surface.renderCityWalkerPlane(c,turns[k],std::make_pair(unsigned(pixel%c.width),unsigned(pixel/c.width)));
                need(picked.hit.figure&&picked.hit.slot==*hit&&picked.image.pixelsBGRA==pixels,"turned walker pick disagrees with compositor");
                ++picks;++frames;
                if(probe.staticStamps!=65)continue;
                // Do not reuse the turned command inputs to locate pavement or
                // buildings. Start with installed north IDs, centre each source
                // on its *world* footprint, then sort together with the independent
                // figure oracle. Keys encode layer identity, not painter depth.
                const auto mixed=surface.renderCityTurnSlice(c,turns[k]);
                need(mixed.image.valid()&&mixed.roads.size()==probe.roads.size()&&mixed.staticStamps==probe.staticStamps&&
                     mixed.walkers==draws.size()&&mixed.omittedBaseCells==probe.omittedBaseCells&&
                     mixed.omittedOverlays==probe.omittedOverlays&&mixed.omittedRoads==probe.omittedRoads,"mixed layer coverage drift");
                const auto& data=*surface.previewTerrainState();
                const auto tiles=surface.previewTilesets();
                const int origin=(228-int(save.terrain.activeSide))/2;
                const auto addBase=[&](unsigned slot,unsigned id,int wx,int wy,int side,size_t key){
                    const auto set=std::find_if(tiles.begin(),tiles.end(),[&](const auto& a){return a.tileset==slot;});
                    need(set!=tiles.end(),"mixed oracle missing archive");
                    const double x=wx+.5*(side-1),y=wy+.5*(side-1);
                    const double row[]={x+y,x-y,-x-y,y-x},col[]={x-y,-x-y,y-x,x+y};
                    const double a=x-c.centerX,b=y-c.centerY;
                    const double px[]={a-b,-a-b,b-a,a+b},py[]={a+b,a-b,-a-b,b-a};
                    const auto& meta=set->archive->sprites.at(id-1);
                    const int left=int(std::floor(c.width*.5+px[k]*40*c.scale+.5))-(40*side-1)*int(c.scale);
                    const int top=int(std::floor(c.height*.5+py[k]*20*c.scale+.5))+(20*side-int(meta.height))*int(c.scale);
                    if(left>=int(c.width)||top>=int(c.height)||left+meta.width*int(c.scale)<=0||top+meta.height*int(c.scale)<=0)return;
                    auto img=decodeSG3Sprite(*set->archive,id-1,set->internal555).image;
                    need(img.valid(),"mixed oracle direct source decode");
                    draws.push_back({int(row[k]),int(col[k])-side+1,-100,key,left,top,std::move(img)});
                };
                for(const auto& [cell,id]:mixed.roads){
                    const unsigned northId=probe.roads.at(cell);
                    need(data.image.at(cell)==((3u<<14)|(northId-201)),"road not installed in north");
                    const auto from=selectOrdinaryRoadTile(groundCodeRequest(data,cell),save.layers.ground->material.at(cell));
                    need(from&&from->known,"missing road family");
                    // Descriptor cycles: axis, outside corners, ends and T-junctions.
                    // Count only cycles independently checked against the installed word.
                    const unsigned v=from->variant;
                    unsigned rotated=v;
                    if(from->code==0x623)rotated=(v&~3u)+((v+k)&3u);
                    else if(v<2)rotated=(v+k)%2;
                    else if(v==12||v==17||v==48)rotated=v;
                    else if((v>=4&&v<=11)||(v>=13&&v<=16)||(v>=18&&v<=37)||(v>=42&&v<=45)){
                        const unsigned base=v<=11?(v&~3u):v<=16?13:18+((v-18)/4)*4;
                        rotated=base+(v-base+k)%4;
                    }else need(false,"unreviewed material pattern in this sample");
                    need(id==northId-v+rotated,"wrong rotated road variant");
                    ++roadWords;
                }
                for(const auto& [cell,id]:mixed.roads)addBase(3,id,int(cell%228)-origin,int(cell/228)-origin,1,road+cell);
                size_t stampCount=0;
                for(const auto& f:save.buildings.footprints){
                    if(f.type!=53&&f.type!=72&&f.type!=231)continue;
                    const size_t cell=(origin+f.y)*228+origin+f.x;
                    unsigned id=(data.image.at(cell)&0x3fff)+201;
                    if(f.type==231){
                        const auto mask=*f.imageInputs->wallMask;
                        id=id-*originalResidentialWallVariant(mask,0,f.x,f.y)+*originalResidentialWallVariant(mask,(8-2*k)%8,f.x,f.y);
                    }
                    addBase(2,id,f.x,f.y,f.size,house+f.slot);++stampCount;
                }
                need(stampCount==mixed.staticStamps,"missing installed static base");
                std::fill(pixels.begin(),pixels.end(),0);
                std::fill(owner.begin(),owner.end(),0);
                std::fill(layers.begin(),layers.end(),0);
                paint();
                need(pixels==mixed.image.pixelsBGRA,"mixed road/building/walker pixels differ from direct depth oracle");
                ++mixedFrames;
                std::map<size_t,size_t> locations;
                for(size_t i=0;i<owner.size();++i)if(owner[i])locations.emplace(owner[i],i);
                const auto map=analyzeOriginalMap(save.terrain);
                for(auto [key,offset]:locations){
                    if(key<road){centres[key][k]=offset;continue;}
                    const auto cell=key-road;
                    const auto screen=projectFlatMapCell(map,c,turns[k],cell%228-origin,cell/228-origin);
                    if(!screen||screen->x<0||screen->x>=c.width||screen->y<0||screen->y>=c.height)continue;
                    const auto back=pickFlatMapCell(map,c,turns[k],screen->x,screen->y);
                    need(back&&(back->second+origin)*228+back->first+origin==cell,"ground inverse missed world road");
                    const size_t centre=size_t(screen->y)*c.width+size_t(screen->x);
                    if(owner.at(centre)==key)centres[key][k]=centre;
                }
                const auto checkHit=[&](unsigned axis,size_t key,size_t p){
                    const auto hit=surface.renderCityTurnSlice(c,turns[axis],std::make_pair(unsigned(p%c.width),unsigned(p/c.width)));
                    need(hit.image.valid(),"combined hit lost the frame");
                    if(key>=road)need(hit.road==key-road&&!hit.object.slot&&!hit.object.figure,"combined road hit");
                    else need(!hit.road&&hit.object.figure==(key<house)&&hit.object.slot==(key<house?key:key-house),"combined object hit");
                };
                std::set<std::pair<unsigned,unsigned>> checked;
                for(size_t p=0;p<owner.size();++p){
                    const auto mask=layers[p];
                    if(mask!=3&&mask!=5&&mask!=6&&mask!=7)continue;
                    const auto key=owner[p];
                    if(!checked.emplace(mask,kind(key)).second)continue;
                    checkHit(k,key,p);
                    ++overlapHits[mask];winners.insert(kind(key));
                    overlapSources.emplace(sources,key);
                }
                if(k==3){
                    std::set<unsigned> tested;
                    for(const auto& [key,points]:centres){
                        const auto group=kind(key);
                        if(tested.count(group)||std::any_of(points.begin(),points.end(),[](auto p){return !p;}))continue;
                        if(key>=road){
                            const auto cell=key-road;
                            if(!(mixed.roads.count(cell-1)&&mixed.roads.count(cell+1))&&
                               !(mixed.roads.count(cell-228)&&mixed.roads.count(cell+228)))continue;
                        }
                        for(unsigned a=0;a<4;++a)checkHit(a,key,*points[a]);
                        tested.insert(group);
                    }
                    walkerHits+=4*tested.count(1);baseHits+=4*tested.count(2);roadHits+=4*tested.count(4);
                }
            }
            need(!surface.renderCityWalkerPlane(c,static_cast<FlatMapTurn>(255)).image.valid()&&
                 !surface.renderCityWalkerPlane(c,FlatMapTurn::Half,std::make_pair(c.width,0u)).image.valid(),"bad display input accepted");
            c.zoom=.75;
            need(!surface.renderCityWalkerPlane(c,FlatMapTurn::Half).image.valid(),"fractional turn must be explicit");
            need(surface.worldRevision()==revision&&surface.installedSceneDigest()==digest&&city.figures.view==0&&
                 play.status().updates==n,"diagnostic changed the live city");
        }
    }
    std::cout<<"walker source shadow markers="<<rawShadowMarkers<<" high-bit red aliases="<<rawHighBitAliases<<'\n';
    need(rawShadowMarkers>0,"walker source did not exercise shadow markers");
    std::cout<<"mixed frames="<<mixedFrames<<" road words="<<roadWords<<" road hits="<<roadHits
        <<" walker hits="<<walkerHits<<" base hits="<<baseHits<<" different overlap winners="<<overlapSources.size()<<" categories="<<winners.size()
        <<" walker/building="<<overlapHits[3]<<" walker/road="<<overlapHits[5]<<" building/road="<<overlapHits[6]<<" triple="<<overlapHits[7]<<'\n';
    need(mixedFrames==28&&roadWords==5420&&roadHits==28&&walkerHits>=4&&baseHits>=4&&
        overlapSources.size()>=2&&overlapHits[5]&&overlapHits[6],"missing mixed overlap or same-source picks");
    std::cout<<"walker turns: sources="<<sources<<" frames="<<frames<<" commands="<<commands
        <<" picks="<<picks<<" changed-progress-and-image="<<moved<<" mirrored="<<mirrored
        <<" north-omissions="<<skipped<<" headings="<<headings.size()<<" types=";
    for(auto type:types)std::cout<<type<<',';
    for(const auto& [n,count]:byUpdate)std::cout<<" N"<<n<<":"<<count;
    std::cout<<'\n';
    need(sources==6&&frames==44&&commands==436&&picks==frames&&moved==60&&mirrored==211&&
         skipped==719&&headings.size()==6&&types==std::set<unsigned>{11,13,23,26,28,30,35,36,39}&&
         byUpdate.at(0)&&byUpdate.at(1)&&byUpdate.at(20)&&byUpdate.at(100),"missing live directional coverage");
    return 0;
}
// Primary metric: the six catalogued original SAV sources, each driven through
// the normal App Play path (experiment off, load hypotheses on) for up to
// `updates` admitted updates (100 unless the caller says otherwise). One line
// per source — updates, the in-game month and month part reached, then the
// first refusal — then PRIMARY X/6. Exit 0 with SKIP when the data root is
// unset; a source that fails to prepare is reported, not thrown.
void primaryMetric(const std::string& path,unsigned updates,bool census=false,int selected=-1,bool stateHash=false){
    using namespace game_lab;
    const auto root=ResourceRoot::fromAbsolute(path);
    if(!root.configured())throw std::runtime_error("explicit existing data root required");
    AppCityPlaybackPreferences preferences;std::string error;
    if(!readAppCityPlaybackPreferences(root,preferences,error))throw std::runtime_error(error);
    const auto catalog=enumerateOriginalMapSources(root);
    if(!catalog.complete)throw std::runtime_error("source catalog incomplete");
    unsigned qualified=0,seen=0;
    for(const auto& source:catalog.sources){
        if(source.kind!=OriginalMapSourceKind::SaveFile)continue;
        const unsigned index=seen++;
        if(selected>=0&&unsigned(selected)!=index)continue;
        const auto save=loadOriginalSave(root.resolve(source.relativePath));
        std::vector<uint8_t> raw;
        if(!detail::readFile(root.resolve(source.relativePath),4u*1024u*1024u,raw))throw std::runtime_error("source bytes");
        const auto payload=decodeOriginalMapContainer(raw).payload;
        AppMapSurface surface(root,std::make_shared<SG3SpriteCache>());AppCitySessionState session;session.crtRandom=1;
        AppCityPlayback playback(surface,save,payload,preferences,1,0,false,&session);
        unsigned reached=0;std::string refusal="not_prepared";
        std::optional<std::pair<uint32_t,uint32_t>> calendar;
        struct CensusRow {unsigned count=0,first=0;uint32_t month=0,part=0;};
        std::map<std::string,CensusRow> censusRows;
        std::vector<OriginalRefusalCensusEvent> events;
        if(census)originalRefusalCensus=&events;
        if(playback.prepared()){
            const auto interval=std::max(1u,playback.status().intervalMs);
            for(unsigned n=1;n<=updates;++n){const bool completed=playback.step(uint64_t(n)*interval);
                for(const auto& event:events){const auto name=event.refusal+"_phase_"+std::to_string(event.phase);
                    auto& row=censusRows[name];if(!row.count){row.first=n;row.month=event.month;row.part=event.part;}++row.count;}
                events.clear();if(!completed)break;}
            reached=playback.status().updates;refusal=playback.status().refusal;calendar=playback.status().calendar;
        }
        originalRefusalCensus=nullptr;
        if(census){for(const auto& entry:censusRows){const auto& row=entry.second;
                std::cout<<source.relativePath<<"\tno-op\t"<<entry.first<<"\tcount "<<row.count<<"\tfirst "<<row.first
                         <<"\tmonth "<<row.month<<" part "<<row.part<<'\n';}
            std::cout<<source.relativePath<<"\t"<<(refusal.empty()?"complete":"hard")<<"\treached "<<reached;
            if(!refusal.empty())std::cout<<"\tfirst "<<(playback.prepared()?reached+1:0)<<"\tcount 1";
            std::cout<<"\t";
            if(calendar)std::cout<<"month "<<calendar->first<<" part "<<calendar->second;else std::cout<<"calendar -";
            std::cout<<'\t'<<(refusal.empty()?"none":refusal)<<'\n';continue;}
        if(reached>=updates&&refusal.empty())++qualified;
        std::cout<<source.relativePath<<'\t'<<reached<<'\t';
        if(calendar)std::cout<<"month "<<calendar->first<<" part "<<calendar->second;else std::cout<<"calendar -";
        std::cout<<'\t'<<(refusal.empty()?"none":refusal);
        if(stateHash){uint64_t h=1469598103934665603ull;const auto mix=[&](uint64_t v){for(unsigned k=0;k<8;++k){h^=uint8_t(v>>(8*k));h*=1099511628211ull;}};
            const auto* city=surface.cityPlaybackState();if(city){mix(city->phase);
                for(const auto& e:city->figures.figures){const auto& f=e.second;mix(e.first);mix(f.type);mix(f.alive);mix(f.action);mix(f.frame);mix(f.cell);mix(uint16_t(f.x));mix(uint16_t(f.y));mix(f.direction);mix(f.progress);mix(uint16_t(f.counter));mix(uint16_t(f.owner));mix(uint16_t(f.target));mix(uint16_t(f.route));mix(uint16_t(f.routeCursor));mix(f.age);mix(f.image);mix(f.secondaryImage);}
                if(city->figures.services){mix(city->figures.services->randomFirst);mix(city->figures.services->randomSecond);}
                for(const auto& e:city->buildings){const auto& s=e.second.state;mix(e.first);mix(s.building.type);mix(s.inputs.alive);mix(uint16_t(s.inputs.workers));mix(uint16_t(s.inputs.stock));mix(uint16_t(s.inputs.primaryFigure));mix(s.inputs.spawnCounter);}}
            std::cout<<'\t'<<std::hex<<h<<std::dec;}
        std::cout<<'\n';
    }
    if(seen!=6)throw std::runtime_error("primary corpus is 6 SAV sources, saw "+std::to_string(seen));
    if(selected>=0)return;
    if(census)std::cout<<"CENSUS speculative; not a primary metric\n";
    else std::cout<<"PRIMARY "<<qualified<<"/6\n";
}
// App-path playback: every source save is driven through AppCityPlayback, the
// same controller the window uses. Strict premises must refuse by name at N=0;
// the labelled experiment premises must complete 100 admitted updates, keep
// pause/resume/step exact and redraw every admitted frame without decode
// failures. Host-clock values come from this process, never from the user.
void playback(const std::string& path,const std::vector<std::string>& selected={},bool observedOnly=false){
    using namespace game_lab;
    const auto root=ResourceRoot::fromAbsolute(path);
    if(!root.configured())throw std::runtime_error("explicit existing data root required");
    AppCityPlaybackPreferences preferences;
    std::string error;
    need(readAppCityPlaybackPreferences(root,preferences,error),"Emperor.inf preference block");
    need(preferences.speed==80&&preferences.personalSpeed==80,"Emperor.inf speed 80");
    unsigned interval=0;
    need(AppCityPlayback::admissionIntervalMs(preferences.personalSpeed,interval)&&interval==37,"speed 80 cadence 37 ms");
    const uint32_t crtSeed=uint32_t(std::time(nullptr));
    const uint32_t farmerMs=0;
    const auto catalog=enumerateOriginalMapSources(root);
    size_t sessions=0,reached=0,strictRefusals=0,decodeFailures=0,replayChecks=0,monthlyBoundaries=0;
    unsigned maxN=0;size_t registryParsed=0,registryNoMode5=0,registryRecords=0,sessionReloads=0,continuousChecks=0;
    std::vector<std::string> rows;
    for(const auto& source:catalog.sources){
        if(source.kind!=OriginalMapSourceKind::SaveFile)continue;
        if(!selected.empty()&&std::find(selected.begin(),selected.end(),source.relativePath)==selected.end())continue;
        ++sessions;
        const auto save=loadOriginalSave(root.resolve(source.relativePath));
        std::vector<uint8_t> raw;
        need(detail::readFile(root.resolve(source.relativePath),4u*1024u*1024u,raw),"source bytes");
        const auto payload=decodeOriginalMapContainer(raw).payload;
        const auto messages=originalBuildingSavedScenarioMessages(payload,save.sizeOffset);
        need(messages.has_value(),"real saved scenario message table parsed");++registryParsed;registryRecords+=messages->count;
        OriginalCombinedState eventStage;eventStage.scenarioMessages=messages;
        // This isolates the registry stage, not a complete city update. Null
        // slots below are an explicit test premise, never supplied by the App.
        eventStage.process.eventSlots=std::array<uint32_t,8>{};
        const bool hasMode5=std::any_of(messages->records.begin(),messages->records.begin()+messages->count,
            [](const auto& row){return row[2]==5;});
        const auto eventRefusal=originalCombinedScenarioEvents(eventStage);
        need(hasMode5?eventRefusal=="scenario_manager_492430_4ed3b0":eventRefusal.empty(),"real registry determines manager branch without duplicate modes");
        if(!hasMode5)++registryNoMode5;
        OriginalMapCamera camera;camera.width=256;camera.height=192;camera.outlines=false;
        camera.centerX=camera.centerY=double(save.terrain.activeSide)/2;
        // Strict default: only documented categories, so the first update must
        // report the exact named missing input instead of inventing a value.
        AppMapSurface strictSurface(root);
        AppCitySessionState strictSession;strictSession.crtRandom=crtSeed;strictSession.admissionClock=1234;
        strictSession.cityClocks.value[0]=2;strictSession.wildlifeCounter=19;strictSession.randomHistory.cursor=7;
        AppCityPlayback strict(strictSurface,save,payload,preferences,crtSeed,farmerMs,false,&strictSession,false,nullptr,true);
        if(!strict.prepared())throw std::runtime_error("strict source="+source.relativePath+" preparation="+strict.status().error);
        need(strict.prepared(),"strict playback prepared");
        need(!strict.status().experiment,"strict default is not the experiment");
        strict.play();
        need(!strict.tick(1234),"load preserves admission clock before cadence");
        need(strict.status().state==AppCityPlaybackState::Playing,"too-early tick is not a refusal");
        need(!strict.tick(1234+interval),"strict premise refuses the first update");
        need(strict.status().state==AppCityPlaybackState::Refused,"strict state refused");
        need(strict.status().refusal=="event_ui_5eff20_not_closed","strict named refusal");
        need(strict.status().updates==0,"strict installs no update");
        need(strictSession.admissionClock==1234&&strictSession.cityClocks.value[0]==2&&strictSession.wildlifeCounter==19&&
            strictSession.randomHistory.cursor==7&&strictSession.crtRandom==crtSeed,"refused tick cannot commit partial process state");
        ++strictRefusals;
        if(sessions==1){AppMapSurface observed(root);AppCitySessionState observedSession;observedSession.crtRandom=crtSeed;
            AppCityPlayback observedPlayback(observed,save,payload,preferences,crtSeed,farmerMs,true,&observedSession,true);
            need(observedPlayback.prepared(),"observed draw playback prepared");const auto revision=observed.worldRevision();
            need(!observed.setCityObservedFigureDrawCells({51984})&&observed.worldRevision()==revision,
                "out-of-range draw cell is rejected without changing playback");
            const std::vector<uint32_t> cells{0,1};
            need(observed.setCityObservedFigureDrawCells(cells)&&observed.worldRevision()==revision+1,
                "observed draw cells advance the prepared playback revision");
            need(observedPlayback.step(0)&&observedPlayback.replayFrames().at(0).figureDrawCells==cells,
                "observed draw cells reach the committed ordered frame");
            need(!observed.setCityObservedFigureDrawCells(cells),"draw observations cannot replace a running replay");}
        if(observedOnly&&source.relativePath=="Save/zoom/载入旧存档自动保存.sav"){
            AppMapSurface normal(root);AppCitySessionState normalSession;normalSession.crtRandom=crtSeed;
            AppCityPlayback normalPlayback(normal,save,payload,preferences,crtSeed,farmerMs,false,&normalSession,true);
            need(normalPlayback.prepared()&&normalPlayback.step(0),"saved-camera playback admits the first update");
            const auto frames=normalPlayback.replayFrames();const auto& visited=frames.at(0).figureDrawCells;
            std::set<uint32_t> actual(visited.begin(),visited.end());
            std::set<uint32_t> expected;const int side=int(save.terrain.activeSide),origin=(228-side)/2;
            for(int y=0;y<side;++y)for(int x=0;x<side;++x)
                if(x+y>=69&&x+y<=135&&x-y>=-50&&x-y<=-17)expected.insert(uint32_t((origin+y)*228+origin+x));
            need(actual==expected&&actual.count(25172),"1024 camera scan includes the original update-2 figure cell");
        }
        if(observedOnly&&source.relativePath=="Save/zoom/历史战役自动保存_1.sav"){
            AppMapSurface normal(root);AppCitySessionState normalSession;normalSession.crtRandom=crtSeed;
            AppCityPlayback normalPlayback(normal,save,payload,preferences,crtSeed,farmerMs,false,&normalSession,true);
            need(normalPlayback.prepared()&&normal.setCityEffectViewport(std::array<int32_t,2>{10,10})&&normalPlayback.step(0),"edge-camera playback admits the first update");
            const auto frames=normalPlayback.replayFrames();const auto& visited=frames.at(0).figureDrawCells;
            const std::set<uint32_t> actual(visited.begin(),visited.end());
            std::set<uint32_t> expected;const int side=int(save.terrain.activeSide),origin=(228-side)/2;
            for(int y=0;y<side;++y)for(int x=0;x<side;++x){const int row=x+y+2*origin+1,col=(230+x-y)/2;
                if(row>=202&&row<=268&&col>=104&&col<=120)expected.insert(uint32_t((origin+y)*228+origin+x));}
            need(actual==expected,"1024 camera uses the wider and taller scan for the second source");
            auto effectCamera=camera;effectCamera.centerX=effectCamera.centerY=10;effectCamera.width=798;effectCamera.height=720;effectCamera.scale=1;
            need(normalPlayback.render(effectCamera).image.valid()&&normal.cityPlaybackState()->figures.effectViewportCenter,
                "matching first camera retains the effect viewport input");
            auto invalid=effectCamera;invalid.width=2049;
            need(!normalPlayback.render(invalid).image.valid()&&normal.cityPlaybackState()->figures.effectViewportCenter,
                "failed draw retains the effect viewport input");
            effectCamera.centerX+=1;
            need(normalPlayback.render(effectCamera).image.valid()&&!normal.cityPlaybackState()->figures.effectViewportCenter,
                "changed camera withdraws the effect viewport input");
            const auto revision=normal.worldRevision();
            need(!normalPlayback.focusDrawOnCell(-1,40)&&normal.worldRevision()==revision,
                "an off-map camera target leaves the replay intact");
            need(normalPlayback.focusDrawOnCell(46,63)&&normalPlayback.step(0),
                "a player camera move between two updates is admitted");
            need(normal.cityPlaybackState()->figures.effectViewportCenter==std::optional<std::array<int32_t,2>>({{32,59}}),
                "debris projects from the top-left table cell of the panned 1024 view");
            const auto panned=normalPlayback.replayFrames();
            const auto& next=panned.at(1).figureDrawCells;
            const auto entry=uint32_t((origin+22)*228+origin+48);
            const auto focus=uint32_t((origin+63)*228+origin+46);
            need(panned.at(0).figureDrawCells==visited&&std::find(next.begin(),next.end(),entry)==next.end()&&
                std::find(next.begin(),next.end(),focus)!=next.end(),"panning affects only subsequent draw visits");
        }
        if(observedOnly){std::cout<<"observed draw playback passed\n";return;}
        // Labelled experiment: the same App code path plays the city.
        AppMapSurface surface(root);
        AppCitySessionState session;session.crtRandom=crtSeed;
        AppCityPlayback playback(surface,save,payload,preferences,crtSeed,farmerMs,true,&session,true);
        need(playback.prepared(),"experiment playback prepared");
        need(playback.status().experiment,"experiment premise labelled");
        need(playback.status().premise.find("实验前提")!=std::string::npos,"experiment premise shown");
        // One explicit step admits exactly one update.
        need(playback.step(0),"first step admitted");
        need(playback.status().updates==1&&playback.status().state==AppCityPlaybackState::Paused,"step is one update");
        auto view=playback.render(camera);
        need(view.image.valid(),"first admitted frame renders");
        need(view.timelineUpdates&&*view.timelineUpdates==1,"first frame shows N=1");
        decodeFailures+=playback.status().decodeFailures;
        // Full value restore and late publication failures use the real App adapter.
        // Test premises above remain explicit; restoring never changes admission inputs.
        const auto checkpoint=surface.cityCheckpoint();need(bool(checkpoint),"complete App checkpoint captured");
        const auto checkpointDigest=surface.installedSceneDigest();const auto checkpointN=surface.cityPlaybackUpdates();
        const auto checkpointSession=*surface.cityPlaybackSession();const auto checkpointNotices=surface.cityNotifications()->report();
        std::optional<OriginalKernelHandle> staleHandle;
        for(const auto& figure:save.layers.figures->live)if((staleHandle=surface.cityFigureHandle(figure.slot)))break;
        for(const char* stage:{"before_pixels","before_publish"}){
            surface.setCityPublicationProbe([stage](const char* point){if(std::string(point)==stage)throw std::runtime_error("injected candidate failure");});
            need(!playback.step(interval),"late candidate exception refuses");
            need(surface.installedSceneDigest()==checkpointDigest&&surface.cityPlaybackUpdates()==checkpointN&&
                surface.cityNotifications()->report()==checkpointNotices&&surface.cityPlaybackSession()->crtRandom==checkpointSession.crtRandom&&
                surface.cityPlaybackSession()->admissionClock==checkpointSession.admissionClock,"late exception preserves scene N notifications RNG and clock");
            surface.setCityPublicationProbe({});need(playback.restoreCheckpoint(*checkpoint,save.snapshotRevision),"restore complete checkpoint after refusal");
            need(playback.status().state==AppCityPlaybackState::Paused&&playback.status().updates==checkpointN&&playback.status().frames==checkpointN,"restore stops host admission at committed N");
        }
        auto invalidCamera=camera;invalidCamera.width=2049;
        need(!playback.render(invalidCamera).image.valid(),"bounded renderer rejects oversized viewport before allocation");
        need(!playback.step(interval)&&playback.status().refusal=="kernel_candidate_pixels_refused"&&surface.installedSceneDigest()==checkpointDigest&&surface.cityPlaybackUpdates()==checkpointN,
            "real pixel preparation failure retains the committed world");
        need(playback.restoreCheckpoint(*checkpoint,save.snapshotRevision),"pixel refusal can restore without granting new rules");
        need(!staleHandle||!surface.cityFigureHandleCurrent(*staleHandle),"pre-restore command identity is stale");
        need(!surface.restoreCityCheckpoint(*checkpoint,save.snapshotRevision+1)&&surface.installedSceneDigest()==checkpointDigest,"wrong source restore leaves prior scene");
        surface.setCityPublicationProbe([](const char* point){if(std::string(point)=="checkpoint_prepared"||std::string(point)=="load_prepared")throw std::runtime_error("injected load failure");});
        need(!surface.restoreCityCheckpoint(*checkpoint,save.snapshotRevision)&&surface.installedSceneDigest()==checkpointDigest,"restore exception atomic");
        need(!surface.prepareCityPlayback(save,payload,{},&checkpointSession)&&surface.installedSceneDigest()==checkpointDigest&&surface.cityPlaybackUpdates()==checkpointN,"failed SAV prepare preserves old playback");
        surface.setCityPublicationProbe({});
        need(playback.step(interval),"retry publishes once after both late failures");const auto continuedDigest=surface.installedSceneDigest();const auto continuedSession=*surface.cityPlaybackSession();
        need(playback.restoreCheckpoint(*checkpoint,save.snapshotRevision)&&playback.step(interval)&&surface.installedSceneDigest()==continuedDigest&&
            surface.cityPlaybackSession()->crtRandom==continuedSession.crtRandom&&surface.cityPlaybackSession()->cityClocks.value==continuedSession.cityClocks.value,"restored next step equals uninterrupted step");
        need(playback.restoreCheckpoint(*checkpoint,save.snapshotRevision),"resume existing test from original checkpoint");
        // A pending play target must not turn a manual step back into Play.
        // The App stops its timer for Step; the controller must agree so that
        // both status and any later timer callback remain paused.
        playback.play(99);
        playback.pause();
        need(playback.step(interval),"step while an unfinished play target exists");
        need(playback.status().updates==2,"manual step advances exactly one update");
        need(playback.status().state==AppCityPlaybackState::Paused,"manual step stays paused before play target");
        need(!playback.tick(interval*2),"timer after manual step admits nothing");
        need(playback.status().updates==2,"timer after manual step keeps N");
        view=playback.render(camera);
        need(view.image.valid(),"manual step frame renders");
        // Pause keeps the picture and the timeline; ticks lose nothing.
        playback.play(18);
        uint64_t clock=interval;unsigned pausedAt=0;
        while(playback.status().state==AppCityPlaybackState::Playing&&playback.status().updates<20){
            clock+=interval;if(!playback.tick(clock))continue;
            view=playback.render(camera);need(view.image.valid(),"admitted frame renders");
        }
        playback.pause();
        pausedAt=playback.status().updates;
        need(pausedAt>=2,"playback advanced before pause");
        const auto pausedView=playback.render(camera);
        need(pausedView.image.valid(),"paused frame renders");
        for(unsigned extra=0;extra<5;++extra){clock+=interval;need(!playback.tick(clock),"paused tick admits nothing");}
        const auto stillView=playback.render(camera);
        need(playback.status().updates==pausedAt,"pause keeps N");
        need(stillView.image.width==pausedView.image.width&&stillView.image.height==pausedView.image.height&&
            stillView.image.pixelsBGRA==pausedView.image.pixelsBGRA,"pause keeps the picture");
        // Resume continues from the paused prefix, never from zero.
        need(playback.status().updates>=pausedAt,"resume keeps the prefix");
        playback.play(100-pausedAt);
        // Chained App playback must equal a full replay of the same admitted
        // frames through the existing selectPostLoadTimeline path.
        const auto checkReplay=[&](){
            const auto frames=playback.replayFrames();
            need(frames.size()==playback.status().updates,"one recorded frame per admitted update");
            AppMapSurface batch(root);
            need(batch.selectPostLoadTimeline(save,payload,frames,0,{}),"batch replay of the App frames");
            const auto chained=playback.render(camera);const auto replayed=batch.renderSavedBuildings(camera);
            need(chained.image.valid()&&replayed.image.valid()&&chained.image.width==replayed.image.width&&
                chained.image.height==replayed.image.height&&chained.image.pixelsBGRA==replayed.image.pixelsBGRA,
                "chained App frame equals batch replay pixels");
            need(surface.installedSceneDigest()==batch.installedSceneDigest(),"chained App scene equals batch replay scene");
            ++replayChecks;
        };
        checkReplay();
        while(playback.status().state==AppCityPlaybackState::Playing){
            clock+=interval;
            if(!playback.tick(clock))continue;
            view=playback.render(camera);need(view.image.valid(),"resumed frame renders");
            const unsigned n=playback.status().updates;
            if(n==22||n==51||n==100)checkReplay();
        }
        const auto finalStatus=playback.status();
        // Declared-input transport regression only. The normal adapter above
        // must still refuse; this does not establish original event semantics.
        AppMapSurface liveSurface(root);
        AppCityPlayback live(liveSurface,save,payload,preferences,crtSeed,farmerMs,true);
        need(live.prepared(),"continuous mechanics prepares");
        live.play();
        uint64_t liveClock=0;
        bool continuousBlocked=false;
        for(unsigned n=1;n<=98;++n){
            liveClock+=interval;
            if(!live.tick(liveClock)){
                need(live.status().state==AppCityPlaybackState::Refused&&live.status().updates==n-1&&
                    finalStatus.state==AppCityPlaybackState::Refused&&finalStatus.updates==n-1&&finalStatus.refusal==live.status().refusal,
                    "continuous mode stops at the same unsupported boundary as bounded mode");continuousBlocked=true;break;}
            need(live.status().updates==n&&live.status().state==AppCityPlaybackState::Playing,
                "continuous play remains active");
            need(live.replayFrames().empty(),"normal storage mode retains no frame journal");
        }
        if(!continuousBlocked){
        live.pause();const auto digest=liveSurface.installedSceneDigest();
        liveClock+=10*interval;
        need(!live.tick(liveClock)&&live.status().updates==98&&liveSurface.installedSceneDigest()==digest,
            "continuous pause retains exact installed state");
        need(live.step(liveClock)&&live.status().updates==99&&live.status().state==AppCityPlaybackState::Paused,
            "step from continuous playback stays paused");
        liveClock+=interval;need(!live.tick(liveClock),"timer cannot resume after step");
        live.play();need(live.tick(liveClock)&&live.status().updates==100,"continuous resume keeps the prefix");
        liveClock+=interval;need(live.tick(liveClock)&&live.status().updates==101&&live.status().state==AppCityPlaybackState::Playing,
            "continuous play stays active beyond the old 100-update target");
        live.pause();need(live.replayFrames().empty(),"resume retains no replay history by default");
        need(live.render(camera).image.valid()&&live.status().decodeFailures==0,"continuous final frame renders");
        ++continuousChecks;
        }
        const auto beforeReload=session;
        if(sessions==1){
            // Deliberately distinct process values make a reset-to-zero bug
            // observable. This is a declared-state wiring fixture only.
            auto marked=session;marked.watchMaximum=123;marked.inspectorMaximum={234,345};
            marked.storageSearch.fill(7);marked.industrySearch.fill(9);
            AppMapSurface heldSurface(root);
            AppCityPlayback held(heldSurface,save,payload,preferences,crtSeed,farmerMs,true,&marked);
            need(held.prepared(),"nonzero process fixture prepares");
            OriginalSceneTimelineFrame heldFrame;heldFrame.admission.now=marked.admissionClock;
            heldFrame.admission.speed=preferences.personalSpeed;heldFrame.animationClock=marked.admissionClock;
            const auto idle=heldSurface.advanceCityPlayback(heldFrame);const auto carried=heldSurface.cityPlaybackSession();
            need(idle.complete&&idle.updates==0&&carried&&carried->watchMaximum==123&&
                carried->inspectorMaximum==marked.inspectorMaximum&&carried->storageSearch==marked.storageSearch&&
                carried->industrySearch==marked.industrySearch&&carried->crtRandomCalls==marked.crtRandomCalls,
                "non-admitted load preserves actual maxima, caches and CRT count through context export");
        }
        AppMapSurface reloadSurface(root);
        AppCityPlayback reloaded(reloadSurface,save,payload,preferences,crtSeed,farmerMs,true,&session,true);
        need(reloaded.prepared(),"same process can load another saved city");
        need(reloaded.step(0),"reloaded city step uses carried admission clock");
        auto expectedClocks=beforeReload.cityClocks;advanceOriginalCityClocks(expectedClocks);
        need(session.cityClocks.value==expectedClocks.value&&session.admissionClock==beforeReload.admissionClock+interval,
            "successful reload preserves process city clocks and admission epoch");
        const auto expectedAnimation=originalAnimationClockFrame(beforeReload.animationClock,session.admissionClock);
        need(session.animationClock.last==expectedAnimation.last&&session.animationClock.flags==expectedAnimation.flags,
            "reload keeps nonzero animation clocks before applying current host time");
        need(session.crtRandomCalls>=beforeReload.crtRandomCalls,"reload never resets CRT consumption count");
        const auto reloadFrames=reloaded.replayFrames();
        need(reloadFrames.size()==1&&reloadFrames[0].combinedProcess->crtRandom==beforeReload.crtRandom&&
            reloadFrames[0].combinedProcess->randomHistory->ring==beforeReload.randomHistory.ring&&
            reloadFrames[0].combinedProcess->randomHistory->cursor==beforeReload.randomHistory.cursor&&
            reloadFrames[0].combinedProcess->wildlifeCounter==beforeReload.wildlifeCounter,
            "reload binds actual carried CRT, engine history and wildlife state");
        ++sessionReloads;
        need(finalStatus.state==AppCityPlaybackState::Paused||finalStatus.state==AppCityPlaybackState::Refused,"playback stopped");
        need(finalStatus.updates==100||!finalStatus.refusal.empty(),"playback reaches 100 or names its refusal");
        need(finalStatus.frames==finalStatus.updates,"one drawn frame per admitted update");
        need(playback.render(camera).image.valid(),"final frame renders");
        decodeFailures+=finalStatus.decodeFailures;
        need(finalStatus.decodeFailures==0,"no decode failures on the App path");
        maxN=std::max(maxN,finalStatus.updates);
        if(finalStatus.updates>=100&&finalStatus.refusal.empty())++reached;
        else {need(finalStatus.refusal=="monthly_city_4ac650","only the existing unported monthly boundary replaces the old N100 premise");++monthlyBoundaries;}
        rows.push_back(std::string("{\"source\":")+std::string("\"")+source.relativePath+"\""+
            ",\"N\":"+std::to_string(finalStatus.updates)+",\"state\":\""+
            (finalStatus.state==AppCityPlaybackState::Paused?"paused":finalStatus.state==AppCityPlaybackState::Refused?"refused":"playing")+
            "\",\"refusal\":\""+finalStatus.refusal+"\",\"frames\":"+std::to_string(finalStatus.frames)+
            ",\"decode_failures\":"+std::to_string(finalStatus.decodeFailures)+"}");
    }
    need(sessions>0,"no SAV sources");
    need(selected.empty()||sessions==selected.size(),"all explicitly selected sources ran");
    need(reached+monthlyBoundaries==sessions,"every source reaches the tested target or the proved existing monthly refusal");
    need(strictRefusals==sessions,"every strict playback refuses by name");
    std::cout<<"{\"passed\":true,\"App_playback_sources\":"<<sessions
        <<",\"App_playback_monthly_boundaries\":"<<monthlyBoundaries<<",\"App_playback_reached_100\":"<<reached<<",\"App_playback_strict_refusals\":"<<strictRefusals
        <<",\"saved_scenario_registries\":"<<registryParsed<<",\"saved_scenario_records\":"<<registryRecords
        <<",\"saved_registry_no_mode5\":"<<registryNoMode5<<",\"mechanics_session_reloads\":"<<sessionReloads
        <<",\"continuous_transport_101\":"<<continuousChecks<<",\"continuous_retained_frames\":0"
        <<",\"App_playback_max_N\":"<<maxN<<",\"App_playback_decode_failures\":"<<decodeFailures
        <<",\"App_playback_replay_equal\":"<<replayChecks<<",\"App_playback_cadence_ms\":"<<interval
        <<",\"App_playback_rows\":[";
    for(size_t i=0;i<rows.size();++i){if(i)std::cout<<',';std::cout<<rows[i];}
    std::cout<<"]}\n";
}
void metrics(const std::string& path){
    using namespace game_lab;namespace fs=std::filesystem;const auto root=ResourceRoot::fromAbsolute(path);if(!root.configured())throw std::runtime_error("explicit existing data root required");
    AppMapSurface app(root);size_t cities=0,complete=0,images=0,nonzero=0,decoded=0,residue=0,excluded=0;
    std::string firstPartial;
    // Inspect unsupported geometry without assigning a guessed placement. Every
    // rejected cell is reclassified individually,not by a component's first reason.
    std::map<uint32_t,SG3Archive> residualArchives;
    std::set<uint32_t> decodedResidualWords;
    std::map<std::tuple<uint32_t,uint16_t,uint32_t,uint32_t>,size_t> residualClasses;
    size_t residualPayloadCells=0,residualClassified=0;
    size_t groupedCells=0,storedGroups=0,mirroredCells=0,cropTouchingCells=0;
    size_t markerMatches=0,controlCities=0,controlCells=0,controlMatches=0,controlGroups=0;
    size_t locatedIssues=0,unlocatedIssues=0,sideIssues=0,blockIssues=0;
    size_t previewCities=0,previewImages=0,candidateCells=0,candidateGroups=0,candidateDecoded=0,candidateFailed=0,combinedCells=0;
    std::map<std::pair<uint32_t,uint8_t>,size_t> controlMarkerFailures;
    std::string firstControlFailure;
    std::vector<std::string> cityConstraints;
    for(const auto& file:fs::directory_iterator(fs::path(root.configuredDirectory())/"Cities")){
        if(file.path().extension()!=".map")continue;
        const auto relative=fs::relative(file.path(),root.configuredDirectory()).generic_string();const auto absolute=root.resolve(relative);if(absolute.empty())throw std::runtime_error("MAP escapes root");
        auto map=loadOriginalMapTerrain(absolute);if(map.status==OriginalMapStatus::UnsupportedRole){++excluded;continue;}
        if(map.status!=OriginalMapStatus::LoadedTerrain||!app.select(relative,map.terrain))throw std::runtime_error("App MAP selection failed: "+relative);
        OriginalMapCamera c;c.centerX=c.centerY=double(map.terrain.activeSide)/2;c.width=256;c.height=192;
        auto out=app.render(c);if(!out.image.valid())throw std::runtime_error("App surface render failed: "+relative);
        auto cg=createCGImageFromPremultipliedBGRA(out.image.width,out.image.height,out.image.pixelsBGRA);if(!cg)throw std::runtime_error("CGImage failed: "+relative);CGImageRelease(cg);++images;++cities;
        const auto& s=out.stats;nonzero+=s.nonzeroCells;decoded+=s.decodedCells;residue+=s.geometryUnsupported+s.unresolvedIndices+s.archiveUnavailable+s.decodeFailures;
        const auto preview=app.renderPreview(c);const auto& candidate=preview.candidate;
        if(!preview.image.valid()||preview.verified.decodedCells!=s.decodedCells||preview.verified.nonzeroCells!=s.nonzeroCells)throw std::runtime_error("preview changed strict accounting");
        if(candidate.decodedCells+candidate.decodeFailureCells!=candidate.structuralCells||candidate.decodedCells>s.geometryUnsupported)throw std::runtime_error("candidate accounting overlaps strict acceptance");
        auto previewCG=createCGImageFromPremultipliedBGRA(preview.image.width,preview.image.height,preview.image.pixelsBGRA);if(!previewCG)throw std::runtime_error("preview CGImage failed");CGImageRelease(previewCG);++previewImages;
        candidateCells+=candidate.structuralCells;candidateGroups+=candidate.structuralGroups;candidateDecoded+=candidate.decodedCells;candidateFailed+=candidate.decodeFailureCells;
        combinedCells+=s.decodedCells+candidate.decodedCells;
        if(s.decodedCells+candidate.decodedCells==s.nonzeroCells)++previewCities;
        const auto diagnostics=app.diagnostics(s);locatedIssues+=diagnostics.cells.size();unlocatedIssues+=diagnostics.unlocated;
        if(diagnostics.cells.size()+diagnostics.unlocated!=diagnostics.totalUnknown)throw std::runtime_error("issue accounting is not exclusive");
        const auto active=analyzeOriginalMap(map.terrain);const auto issueState=diagnostics.cells.empty()?std::optional<OriginalTerrainState>():loadOriginalTerrainState(absolute);
        std::set<std::pair<uint32_t,uint32_t>> positions;
        for(const auto& issue:diagnostics.cells){
            if(!issueState||issue.x>=active.cropSide||issue.y>=active.cropSide||!positions.emplace(issue.x,issue.y).second)throw std::runtime_error("issue coordinate missing,duplicated or out of range");
            const size_t cell=size_t(issue.y+active.cropOrigin)*228+issue.x+active.cropOrigin;
            if((map.terrain.flags[cell]&0x80000u)||issueState->image[cell]!=issue.storedWord)throw std::runtime_error("issue coordinate does not bind the selected MAP");
            if(issue.kind==AppSurfaceIssueKind::GroupSideConflict)++sideIssues;if(issue.kind==AppSurfaceIssueKind::BlockGeometryUnsupported)++blockIssues;
        }
        if(s.decodedCells+s.geometryUnsupported+s.unresolvedIndices+s.archiveUnavailable+s.decodeFailures!=s.nonzeroCells)throw std::runtime_error("surface accounting is not exclusive: "+relative);
        if(s.decodedCells<s.nonzeroCells&&firstPartial.empty())firstPartial=relative;
        std::map<uint32_t,uint32_t> rejectedRecords;
        for(const auto& mismatch:s.compositeMismatches){
            const std::string reason=mismatch.reason;
            if(reason!="subTile group side != record cols"&&reason!="record does not declare an s*s block")
                throw std::runtime_error("residual classification needs an additional geometry reason");
            const auto word=(mismatch.tileset<<14)|(mismatch.recordId-201);
            const auto inserted=rejectedRecords.emplace(word,mismatch.cols);
            if(!inserted.second&&inserted.first->second!=mismatch.cols)throw std::runtime_error("inconsistent residual record geometry");
        }
        if(!rejectedRecords.empty()){
            const auto state=loadOriginalTerrainState(absolute);if(!state)throw std::runtime_error("residual state reload failed");
            const auto activity=analyzeOriginalMap(map.terrain);size_t classified=0;
            StoredGroupAudit groupAudit(map.terrain,*state);std::set<GroupKey> cityGroups;
            size_t cityGrouped=0,cityMirrored=0,cityCrop=0,cityConflict=0,citySingle=0,cityDrawBit6=0,cityMarkerMatches=0;
            for(uint32_t y=0;y<activity.cropSide;++y)for(uint32_t x=0;x<activity.cropSide;++x){
                const size_t cell=size_t(y+activity.cropOrigin)*228+x+activity.cropOrigin;
                if(map.terrain.flags[cell]&0x80000u)continue;
                const auto word=state->image[cell];const auto rejected=rejectedRecords.find(word);if(rejected==rejectedRecords.end())continue;
                const auto cols=rejected->second,side=uint32_t(state->subTile[cell]&15u)+1u;
                if(cols&&side==cols)continue; // accepted cells sharing the same record
                const auto slot=word>>14;auto found=residualArchives.find(slot);
                if(found==residualArchives.end()){
                    const auto leaf=mapImageGridArchiveName(slot);if(!leaf)throw std::runtime_error("unknown residual archive");
                    found=residualArchives.emplace(slot,loadSG3(root.resolve(std::string("DATA/")+leaf))).first;
                }
                const auto& archive=found->second;size_t index=(word&0x3fffu)+200;
                if(index>=archive.sprites.size())throw std::runtime_error("residual record out of bounds");
                if(archive.sprites[index].mirrorOffset)++cityMirrored;
                if(!decodedResidualWords.count(word)){
                    auto companion=fs::path("DATA")/mapImageGridArchiveName(slot);companion.replace_extension(".555");
                    const auto pixels=decodeSG3Sprite(archive,index,root.resolve(companion.generic_string()));
                    if(pixels.status!=SG3DecodeStatus::Decoded||!pixels.image.valid())throw std::runtime_error("residual payload does not decode");
                    decodedResidualWords.insert(word);
                }
                while(archive.sprites[index].mirrorOffset){const auto delta=archive.sprites[index].mirrorOffset;
                    if(delta>=0||int64_t(index)+delta<0)throw std::runtime_error("invalid residual mirror");index=size_t(int64_t(index)+delta);}
                ++residualClasses[{slot,archive.sprites[index].type,cols,cols?side:0}];++classified;++residualPayloadCells;
                if(groupAudit.complete(cell)){++cityGrouped;cityGroups.insert(storedGroupKey(*state,cell));}
                if(groupAudit.touchesInactive(cell))++cityCrop;
                if(cols)++cityConflict;
                if(side==1)++citySingle;
                if(state->draw[cell]&64)++cityDrawBit6;
                if(markerConstraint(*state,cell))++cityMarkerMatches;
            }
            if(classified!=s.geometryUnsupported)throw std::runtime_error("residual per-cell classification does not reconcile");
            residualClassified+=classified;
            groupedCells+=cityGrouped;storedGroups+=cityGroups.size();mirroredCells+=cityMirrored;cropTouchingCells+=cityCrop;
            markerMatches+=cityMarkerMatches;
            std::ostringstream row;row<<"{\"city\":"<<std::quoted(file.path().stem().string())<<",\"cells\":"<<classified
                <<",\"side_conflict_cells\":"<<cityConflict<<",\"complete_group_cells\":"<<cityGrouped<<",\"complete_groups\":"<<cityGroups.size()
                <<",\"mirrored_cells\":"<<cityMirrored<<",\"crop_touching_cells\":"<<cityCrop
                <<",\"singleton_cells\":"<<citySingle<<",\"draw_bit6_cells\":"<<cityDrawBit6
                <<",\"marker_constraint_cells\":"<<cityMarkerMatches<<'}';cityConstraints.push_back(row.str());
        }
        if(s.decodedCells==s.nonzeroCells){
            ++controlCities;const auto state=loadOriginalTerrainState(absolute);if(!state)throw std::runtime_error("control state reload failed");
            const auto activity=analyzeOriginalMap(map.terrain);StoredGroupAudit audit(map.terrain,*state);std::set<GroupKey> groups;
            for(uint32_t y=activity.cropOrigin;y<activity.cropOrigin+activity.cropSide;++y)
                for(uint32_t x=activity.cropOrigin;x<activity.cropOrigin+activity.cropSide;++x){const size_t cell=size_t(y)*228+x;
                    if((map.terrain.flags[cell]&0x80000u)||!state->image[cell]||!audit.complete(cell))continue;
                    ++controlCells;if(markerConstraint(*state,cell))++controlMatches;
                    else{++controlMarkerFailures[{uint32_t(state->subTile[cell]&15)+1,state->draw[cell]}];if(firstControlFailure.empty())firstControlFailure=relative;}
                    groups.insert(storedGroupKey(*state,cell));}
            controlGroups+=groups.size();
        }
        if(s.decodedCells==s.nonzeroCells&&!s.geometryUnsupported&&!s.unresolvedIndices&&!s.archiveUnavailable&&!s.decodeFailures)++complete;
    }
    if(!cities)throw std::runtime_error("no city MAP corpus");
    const auto catalog=enumerateOriginalMapSources(root);if(!catalog.complete)throw std::runtime_error("PAK catalog failed");
    size_t pakCities=0,pakStates=0,pakImages=0,pakNonzero=0,pakStrict=0,pakCandidate=0,pakComplete=0,pakStrictComplete=0,pakGroups=0;
    std::string firstPakLabel;size_t firstPakNonzero=0,firstPakStrict=0;
    for(const auto& source:catalog.sources){if(source.kind!=OriginalMapSourceKind::PakCity)continue;
        ++pakCities;const auto selected=loadOriginalMapSource(root,source);
        if(selected.surfaceState&&selected.surfaceState->terrain==selected.map.terrain.flags)++pakStates;
        if(!app.select(source,selected.map.terrain))throw std::runtime_error("PAK surface selection failed: "+source.label);
        OriginalMapCamera camera;camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(selected.map.terrain.activeSide)/2;
        auto preview=app.renderPreview(camera);if(!preview.image.valid())throw std::runtime_error("PAK scene invalid");
        auto cg=createCGImageFromPremultipliedBGRA(preview.image.width,preview.image.height,preview.image.pixelsBGRA);if(!cg)throw std::runtime_error("PAK CGImage failed");CGImageRelease(cg);++pakImages;
        const auto& s=preview.verified;const auto& c=preview.candidate;
        if(s.decodedCells+s.geometryUnsupported+s.unresolvedIndices+s.archiveUnavailable+s.decodeFailures!=s.nonzeroCells||s.decodedCells+c.decodedCells>s.nonzeroCells)throw std::runtime_error("PAK scene accounting overlaps");
        pakNonzero+=s.nonzeroCells;pakStrict+=s.decodedCells;pakCandidate+=c.decodedCells;
        pakGroups+=c.structuralGroups;
        if(firstPakLabel.empty()){firstPakLabel=source.label;firstPakNonzero=s.nonzeroCells;firstPakStrict=s.decodedCells;}
        if(s.nonzeroCells&&s.decodedCells==s.nonzeroCells)++pakStrictComplete;
        if(s.nonzeroCells&&s.decodedCells+c.decodedCells==s.nonzeroCells)++pakComplete;
    }
    std::cout<<"{\"passed\":true,\"App_surface_sources\":"<<cities<<",\"native_CGImages\":"<<images<<",\"complete_storage_surfaces\":"<<complete<<",\"nonzero_cells\":"<<nonzero<<",\"decoded_cells\":"<<decoded<<",\"residue\":"<<residue<<",\"residual_classified_cells\":"<<residualClassified<<",\"residual_payload_decoded_cells\":"<<residualPayloadCells<<",\"residual_unique_decoded_records\":"<<decodedResidualWords.size()<<",\"residual_classes\":[";
    bool comma=false;for(const auto& entry:residualClasses){const auto& [slot,type,cols,side]=entry.first;
        if(comma)std::cout<<',';comma=true;
        std::cout<<"{\"tileset\":"<<slot<<",\"raw_type_flags\":"<<type<<",\"record_side\":"<<cols<<",\"subTile_side\":"<<side<<",\"cells\":"<<entry.second<<'}';}
    std::cout<<"],\"PAK_surface_sources\":"<<pakCities<<",\"PAK_surface_states\":"<<pakStates
        <<",\"PAK_scene_CGImages\":"<<pakImages<<",\"PAK_nonzero_cells\":"<<pakNonzero
        <<",\"PAK_strict_decoded_cells\":"<<pakStrict<<",\"PAK_candidate_decoded_cells\":"<<pakCandidate
        <<",\"PAK_complete_candidate_scenes\":"<<pakComplete<<",\"PAK_complete_strict_scenes\":"<<pakStrictComplete
        <<",\"PAK_candidate_groups\":"<<pakGroups<<",\"PAK_first_scene_label\":"<<std::quoted(firstPakLabel)
        <<",\"PAK_first_nonzero\":"<<firstPakNonzero<<",\"PAK_first_strict_decoded\":"<<firstPakStrict;
    std::cout<<",\"candidate_structural_cells\":"<<candidateCells<<",\"candidate_structural_groups\":"<<candidateGroups
        <<",\"candidate_decoded_cells\":"<<candidateDecoded<<",\"candidate_failed_cells\":"<<candidateFailed
        <<",\"combined_renderable_cells\":"<<combinedCells<<",\"complete_candidate_previews\":"<<previewCities
        <<",\"candidate_CGImages\":"<<previewImages<<",\"candidate_original_screen_accuracy_measured\":false"
        <<",\"located_issue_cells\":"<<locatedIssues<<",\"unlocated_issue_cells\":"<<unlocatedIssues
        <<",\"side_conflict_issue_cells\":"<<sideIssues<<",\"block_geometry_issue_cells\":"<<blockIssues
        <<",\"residual_complete_group_cells\":"<<groupedCells<<",\"residual_complete_groups\":"<<storedGroups
        <<",\"residual_mirrored_cells\":"<<mirroredCells<<",\"residual_crop_touching_cells\":"<<cropTouchingCells
        <<",\"residual_marker_constraint_cells\":"<<markerMatches
        <<",\"complete_city_marker_controls\":{\"cities\":"<<controlCities<<",\"complete_group_cells\":"<<controlCells
        <<",\"marker_constraint_cells\":"<<controlMatches<<",\"groups\":"<<controlGroups
        <<",\"first_failure_source\":"<<std::quoted(firstControlFailure)<<",\"failure_classes\":[";
    comma=false;for(const auto& entry:controlMarkerFailures){if(comma)std::cout<<',';comma=true;
        std::cout<<"{\"subTile_side\":"<<entry.first.first<<",\"draw\":"<<unsigned(entry.first.second)<<",\"cells\":"<<entry.second<<'}';}
    std::cout<<"]},\"residual_city_constraints\":[";
    std::sort(cityConstraints.begin(),cityConstraints.end());
    for(size_t i=0;i<cityConstraints.size();++i){if(i)std::cout<<',';std::cout<<cityConstraints[i];}
    std::cout<<"],\"excluded_non_city\":"<<excluded<<",\"first_partial_source\":"<<std::quoted(firstPartial)<<",\"selector_accuracy_measured\":false,\"original_screen_accuracy_measured\":false}\n";
}
unsigned parseUpdateCount(const char* argument){
    char* end=nullptr;
    const auto value=std::strtoul(argument,&end,10);
    if(*end||!value||value>1000000ul)throw std::runtime_error("--updates needs 1..1000000");
    return unsigned(value);
}
int campaignMissions(const std::string& directory,unsigned updates,bool allMissions){
    using namespace game_lab;
    const auto root=ResourceRoot::fromAbsolute(directory);
    const auto catalog=enumerateOriginalMapSources(root);
    AppCityPlaybackPreferences preferences;
    std::string error;need(readAppCityPlaybackPreferences(root,preferences,error),error.c_str());
    unsigned reached=0,total=0,continuations=0;
    const auto cache=std::make_shared<SG3SpriteCache>();
    for(const auto& package:catalog.sources){
        if(package.kind!=OriginalMapSourceKind::PakSummary)continue;
        const auto report=[&](unsigned mission,unsigned advanced,const std::string& refusal){
            ++total;
            if(advanced==updates&&refusal.empty())++reached;
            std::cout<<package.relativePath<<'\t';
            if(allMissions)std::cout<<mission<<'\t';
            std::cout<<advanced<<'\t'<<(refusal.empty()?"none":refusal)<<std::endl;
        };
        Bytes bytes;
        if(!detail::readFile(root.resolve(package.relativePath),128u<<20,bytes)){
            report(0,0,"campaign_asset_read");
            continue;
        }
        // Validate each authored slot so a missing MAP is counted as a
        // failure, alongside entries whose city refuses an update.
        struct Mission {unsigned index;size_t part;std::string error;};
        std::vector<Mission> missions;
        for(unsigned index=0;index<(allMissions?10u:1u);++index){
            const auto mission=originalCampaignMission(bytes,index,&error,&root);
            if(index&&error=="campaign_mission_out_of_range")break;
            if(error=="campaign_saved_city_required"&&originalCampaignSavedCitySourceMission(bytes,index)){
                ++continuations;
                continue;
            }
            missions.push_back({index,mission?mission->mapPart:0,error});
        }
        AppMapSurface surface(root,cache);
        AppCitySessionState session;
        session.crtRandom=1;
        std::unique_ptr<AppCityPlayback> playback;
        std::optional<OriginalAppWorld> transition;
        std::string transitionError;
        for(size_t i=0;i<missions.size();++i){
            const auto& mission=missions[i];
            if(!mission.error.empty()){
                report(mission.index,0,mission.error);
                transition.reset();
                continue;
            }
            if(!mission.index){
                const OriginalMapSource source{OriginalMapSourceKind::PakCity,package.relativePath,
                    package.relativePath,mission.part,mission.index};
                playback=AppCityPlayback::fromCampaignOpening(surface,source,2,preferences,2,session,error);
            }else if(transition&&missions[i-1].index+1==mission.index){
                playback=AppCityPlayback::fromAppWorld(surface,*transition,0,&session,error);
                if(playback&&!playback->startNextCampaignCity(2)){
                    error=surface.cityPlaybackError();
                    playback.reset();
                }
            }else{
                error=transitionError.empty()?"campaign_previous_mission_unavailable":transitionError;
                playback.reset();
            }
            transition.reset();
            if(!playback){
                report(mission.index,0,error);
                continue;
            }
            const unsigned start=playback->status().updates;
            for(unsigned tick=1;tick<=updates;++tick){
                if(!playback->step(uint64_t(tick)*playback->status().intervalMs))break;
                // Seed only the victory choice, as in return-city-test. Save
                // the first admitted state so a later refusal here cannot
                // prevent testing the next authored MAP.
                if(tick==1&&i+1<missions.size()){
                    transition=playback->appWorld(transitionError);
                    if(transition){
                        transition->world.city.goalCompletionObserved=true;
                        transition->victoryProceeded=true;
                    }
                }
            }
            const auto& status=playback->status();
            report(mission.index,status.updates-start,status.refusal.empty()?status.error:status.refusal);
        }
    }
    std::cout<<(allMissions?"ALL MISSIONS ":"OPENINGS ")<<reached<<'/'<<total;
    if(allMissions)std::cout<<" ("<<continuations<<" saved-city continuations skipped)";
    std::cout<<'\n';
    // The 31 PAKs have 53 playable embedded MAP slots and 15 faction
    // MAP slots, including the three goal-free Age sandbox openings.
    return catalog.complete&&catalog.pakFiles==31&&total==(allMissions?68u:31u)&&
        continuations==(allMissions?6u:0u)&&reached==total?0:1;
}

constexpr unsigned xiaCheckpointUpdate=1224;
constexpr const char* xiaTutorials="Campaigns/1 Xia Dynasty - Tutorials.pak";

// Compare the city-owned state, not the authored year/cash, next goal
// progress or event queues. A newly decoded empty MAP cannot satisfy this.
void checkXiaCarry(const game_lab::OriginalAppWorld& before,const game_lab::OriginalAppWorld& after,unsigned active){
    using namespace game_lab;
    const auto same=[](const auto& a,const auto& b){
        original_world_codec_detail::Writer left,right;
        left.v2=right.v2=true;left.value(a);right.value(b);return left.bytes==right.bytes;
    };
    const auto& a=before.world;const auto& b=after.world;
    need(after.campaign&&after.campaign->relativePath==xiaTutorials&&after.campaign->currentMission==active&&
        after.opening&&before.opening&&same(before.opening,after.opening)&&!after.victoryProceeded&&
        !b.city.goalCompletionObserved&&!b.city.bankruptcyObserved&&a.continuation.updates==b.continuation.updates,
        "Xia keeps the original entry services without replaying a tick or carrying a victory");
    need(a.city.buildingContext&&b.city.buildingContext&&
        a.city.buildingContext->populationTotal==b.city.buildingContext->populationTotal&&
        same(a.terrain,b.terrain)&&same(a.scene,b.scene)&&same(a.ledger,b.ledger)&&
        same(a.city.buildings,b.city.buildings)&&same(a.city.figures.figures,b.city.figures.figures)&&
        same(a.city.figures.buildings,b.city.figures.buildings)&&same(a.city.figures.goods,b.city.figures.goods)&&
        same(before.construction,after.construction)&&same(a.camera,b.camera),
        "Xia preserves people, roads, construction, market orders, stocks and live entities");
    if(active==1)need(b.city.activeGoals&&b.city.activeGoals->size()==1&&
        b.city.activeGoals->front().kind==OriginalScenarioGoal::Kind::Housing&&
        b.city.activeGoals->front().selector==6&&b.city.activeGoals->front().target==250,
        "Xia II applies the new housing goal to the carried town");
}
int missionConstructionTest(const game_lab::ResourceRoot& root){
    using namespace game_lab;
    using R=AppMissionConstructionRefusal;
    OriginalBuildingUpdateContext fixture(OriginalBuildingUpdateScope::AdmittedTicks,false);
    auto classify=[&](unsigned type){return cityMissionConstructionRefusal(fixture,type);};
    need(classify(43)==R::None,"no installed mission resources is not proof of refusal");
    fixture.empireProduction.emplace();fixture.trade.emplace();fixture.statistics.emplace();
    fixture.statistics->currentFaction=0;
    fixture.empireProduction->at(4)=true;
    need(classify(33)==R::None&&classify(193)==R::LocalResource,"hunting does not enable the crop farmhouse");
    fixture.unavailableResources.emplace();
    for(const unsigned crop:{1u,3u,5u,6u,7u}){
        fixture.empireProduction->at(crop)=true;
        need(classify(193)==R::None&&originalBuildingHasFoodCrop(*fixture.empireProduction,&*fixture.unavailableResources),
             "any one local food crop enables a farmhouse");
        fixture.unavailableResources->at(crop)=1;
        need(!originalBuildingHasFoodCrop(*fixture.empireProduction,&*fixture.unavailableResources),
             "hunting and one disabled crop cannot supply a farmhouse");
        fixture.unavailableResources->at(crop)=0;
        fixture.empireProduction->at(crop)=false;
    }
    need(classify(43)==R::Supply,"kiln needs clay");
    auto& partner=fixture.trade->partners[1];
    partner.alive=1;partner.enabled=1;partner.faction=1;partner.access.placeVisible=1;partner.buys[0]=18;
    need(classify(43)==R::Supply,"an import buyer is not a clay supplier");
    for(unsigned type:{64u,65u,67u,68u,69u,70u}){
        const auto product=originalMarketStallDescriptor(type)->resource;
        partner.buys[0]=product;partner.sells[0]=0;
        need(classify(type)==R::Supply,"retail shops cannot draw on a partner's purchases");
        partner.sells[0]=product;
        need(classify(type)==R::None,"a visible supplier can unlock its own product's shop");
        partner.sells[0]=0;fixture.empireProduction->at(product)=true;
        need(classify(type)==R::None,"a local product unlocks its shop");
        fixture.empireProduction->at(product)=false;
    }
    AppMissionStructureFlags noMarkets{};
    need(cityMissionConstructionRefusal(fixture,66,&noMarkets)==R::Mission,"no market means no stall tools");
    partner.sells[0]=18;
    need(classify(43)==R::None&&classify(35)==R::LocalResource,"visible clay seller enables kiln but cannot unlock local extraction");
    partner.blocked=4;
    need(classify(43)==R::Supply,"blocked seller does not supply the kiln");
    fixture.empireProduction->at(18)=true;
    need(classify(43)==R::None&&classify(35)==R::None,"local clay independently enables clay pit and kiln");

    Bytes pak;std::string error;
    need(detail::readFile(root.resolve(xiaTutorials),128u<<20,pak),"read Xia package");
    const auto mission=originalCampaignMission(pak,0,&error,&root);need(bool(mission),error.c_str());
    const std::array<unsigned,6> expectedCounts{{6,8,13,15,20,24}};
    for(size_t i=0;i<expectedCounts.size();++i){
        const auto member=originalCampaignMissionData(pak,unsigned(i),&error,&root);
        need(bool(member),error.c_str());
        const auto parsed=cityMissionStructureFlags(member->scenario);
        need(bool(parsed),"Xia mission structure table shape");
        need(unsigned(std::count(parsed->begin(),parsed->end(),true))==expectedCounts[i],
            "Xia structure row count must agree with the active slot");
        const auto permits=[&](unsigned type){return parsed->at(cityMissionStructureRow(type));};
        for(unsigned type:{53u,59u,72u,124u,126u,214u})
            need(permits(type),"Xia's initial food, water, safety, and ancestor structures stay allowed");
        need(permits(115)==(i>=1)&&permits(54)==(i>=1)&&permits(127)==(i>=2)&&
             permits(56)==(i>=3)&&permits(58)==(i>=3)&&permits(60)==(i>=4)&&permits(209)==(i>=5),
             "selected structure rows unlock in the correct mission, not by map identity");
    }
    auto wrongRow=mission->scenario;wrongRow[887]=2;
    need(!cityMissionStructureFlags(wrongRow),"malformed flags may not publish a partial whitelist");
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    AppMapSurface surface(root);surface.enforcePlayerMissionConstruction();
    AppCitySessionState session;session.crtRandom=1;
    const OriginalMapSource src{OriginalMapSourceKind::PakCity,xiaTutorials,xiaTutorials,mission->mapPart,0};
    auto player=AppCityPlayback::fromCampaignOpening(surface,src,2,prefs,2,session,error);
    need(bool(player),error.c_str());
    const auto originalSpeed=player->speedPercent();
    need(player->setSpeedPercent(100)&&player->status().intervalMs==2&&
         player->setSpeedPercent(90)&&player->status().intervalMs==22&&
         !player->setSpeedPercent(0)&&player->speedPercent()==90,"use the DATA1024 speed table and bounds");
    const auto speedSave=player->appWorld(error);
    need(speedSave&&speedSave->world.policy.preferences.speed==90&&player->setSpeedPercent(originalSpeed),
         "save the selected speed without modifying Emperor.inf");
    {
        AppMapSurface trial(root);trial.enforcePlayerMissionConstruction();
        AppCitySessionState session;session.crtRandom=1;
        auto pending=*speedSave;
        auto& controller=pending.world.continuation.controller;
        controller.refusal="test_pending_step";
        controller.refusedUpdate=pending.world.continuation.updates+1;
        auto test=AppCityPlayback::fromAppWorld(trial,pending,0,&session,error);
        need(test&&test->status().refusal=="test_pending_step","preserve an outstanding refusal on load");
        need(test->placeHouse(55,70),"place a house for a same-frame demolition");
        const auto oldSlot=trial.cityPlaybackState()->buildings.begin()->first;
        need(test->clearTrees(55,70),"clear the new house");
        const auto& cleared=*trial.cityPlaybackState();
        need(!cleared.buildings.at(oldSlot).state.inputs.alive&&!cleared.figures.buildings->at(oldSlot).alive&&
             !cleared.postFigureRegistry.at(oldSlot).live0x04,"retire the building across the simulation before stepping");
        {
            auto demolished=test->appWorld(error);need(bool(demolished),error.c_str());
            auto bytes=encodeOriginalAppWorld(*demolished,error);need(bool(bytes),error.c_str());
            auto loaded=decodeOriginalAppWorld(*bytes,error);need(bool(loaded),error.c_str());
            const auto& city=loaded->world.city;
            need(!city.buildings.at(oldSlot).state.inputs.enabled&&
                 !city.figures.buildings->at(oldSlot).destinationEnabled&&
                 !city.buildingContext->buildingInputs->at(oldSlot).enabled,
                 "a paused demolition can be saved immediately without a replacement or a tick");
        }
        need(test->placeAncestralShrine(55,70)&&test->step(0),"replace the house on the same frame then update");
        need(!test->status().refusedUpdate&&test->status().refusal.empty(),"a successful update clears the old refusal");
        const auto& placed=*trial.cityPlaybackState();
        const auto& ctx=*placed.buildingContext;
        const auto slot=ctx.terrainOwners->at(*ctx.cropBase+70*228+55);
        need(slot&&placed.buildings.at(slot).state.building.type==214&&placed.figures.buildings->at(slot).alive,
             "replacement shrine remains the live owner on the next frame");
        auto saved=test->appWorld(error);need(bool(saved),error.c_str());
        auto& previous=saved->world.continuation.controller;
        previous.refusedUpdate=saved->world.continuation.updates;
        previous.refusal="test_recovered_step";
        test=AppCityPlayback::fromAppWorld(trial,*saved,0,&session,error);
        need(test&&!test->status().refusedUpdate&&test->status().refusal.empty()&&test->step(0),
             "an older campaign save can resume past a stale refusal on a completed frame");
        need(trial.cityPlaybackState()->buildingContext->normalizedHouseGoods,
             "campaign reload uses the consumption service's household goods layout");
    }
    for(int order=0;order<3;++order){
        AppMapSurface trial(root);trial.enforcePlayerMissionConstruction();
        AppCitySessionState trialSession;trialSession.crtRandom=1;
        auto test=AppCityPlayback::fromAppWorld(trial,*speedSave,0,&trialSession,error);
        need(test&&test->speedPercent()==90&&test->status().intervalMs==22,"restore selected speed");
        if(order==0)need(test->placeRoad(57,71),"shrine road before construction");
        need(test->placeAncestralShrine(55,70)&&test->placeRoad(57,72),"shrine and corner road");
        if(order==1)need(test->placeRoad(57,71),"shrine road after construction");
        const auto& c=*trial.cityPlaybackState()->buildingContext;
        const auto& f=c.buildings->begin()->second;
        const auto& exit=c.poolHookRoadAccess->at(f.slot);
        need(f.type==214&&exit.selected==(order!=2)&&c.poolRoadSelected->at(f.slot)==exit.selected&&
             (!exit.selected||(exit.x==57&&exit.y==71)),"direct roads enable priest dispatch in either build order, corners do not");
    }
    {
        // The player-built scene stores an origin, while a loaded SAV may
        // already have a draw corner. Eight bay sprites must follow the base.
        AppMapSurface trial(root,std::make_shared<SG3SpriteCache>());
        AppCitySessionState trialSession;trialSession.crtRandom=1;
        auto test=AppCityPlayback::fromAppWorld(trial,*speedSave,0,&trialSession,error);
        need(test&&test->placeMill(59,53),"new mill for stock draw order");
        OriginalMapCamera camera;camera.width=720;camera.height=520;camera.centerX=61;camera.centerY=55;
        SceneDrawCapture draw;
        const auto picture=trial.renderSavedBuildings(camera,-1,&draw);
        need(draw.complete()&&!picture.overlayInvalid&&!picture.overlayDecodeFailures,"mill render capture");
        const auto& items=draw.list.items;
        auto base=std::find_if(items.begin(),items.end(),[](const auto& i){return i.width==398&&i.left==161;});
        need(base!=items.end(),"mill base in draw list");
        constexpr int dx[]={40,80,0,40,160,200,120,160},dy[]={-20,0,0,20,40,60,60,80};
        for(unsigned n=0;n<8;++n){
            ++base;
            need(base!=items.end()&&base->width==78&&base->left==161+dx[n]&&base->top+int(base->height)==280+dy[n],
                 "all mill stock sprites follow the base at their physical bay");
        }
    }
    {
        // Exercise the grand layout independently of the Xia I menu lock.
        AppMapSurface trial(root);AppCitySessionState trialSession;trialSession.crtRandom=1;
        auto test=AppCityPlayback::fromAppWorld(trial,*speedSave,0,&trialSession,error);
        need(bool(test),error.c_str());
        for(uint16_t y=63;y<=68;++y)need(test->placeRoad(49,y),"grand market street");
        need(test->placeGrandMarket(46,63,1)&&test->placeFoodStall(51,67),"rotated grand market and sixth bay");
        const auto snapshot=test->appWorld(error);need(bool(snapshot),error.c_str());
        test=AppCityPlayback::fromAppWorld(trial,*snapshot,0,&trialSession,error);
        need(test&&test->step(0),"rotated grand market reopens and advances");
    }
    const auto denied=[&](unsigned t){return surface.missionConstructionRefusal(t);};
    for(unsigned t:{33u,53u,59u,66u})need(denied(t)==R::None,"Xia 1 hunting and food chain must stay selectable");
    for(unsigned t:{192u,193u,194u,196u})need(denied(t)==R::LocalResource,"Xia 1 farm tools require later local resources");
    need(denied(202)==R::Mission&&denied(203)==R::Mission,"Xia I locks both irrigation tools");
    const auto& opening=*surface.cityPlaybackState()->buildingContext;
    for(unsigned r=1;r<=27;++r){
        need(bool(opening.warehouseResourceFlags->at(r))==(r==4),"Xia I commerce lists only game meat");
        if(r<=9)need(bool(opening.warehouseFoodFlags->at(r))==(r==4),"Xia I mill lists only game meat");
    }
    need(denied(67)==R::Supply&&denied(60)==R::Mission&&denied(115)==R::Mission&&denied(54)==R::Mission&&
        denied(127)==R::Mission&&denied(56)==R::Mission&&denied(58)==R::Mission,
        "Xia 1 marks later gardens, warehouses, watchtowers, trade and grand market unavailable");
    for(unsigned type:{64u,65u,67u,68u,69u,70u})need(denied(type)==R::Supply,"Xia I offers only food shops");
    const auto dryRevision=surface.worldRevision();
    need(!player->placeMarket(59,63)&&surface.worldRevision()==dryRevision,"market without a street refuses atomically");
    for(uint16_t x=59;x<=62;++x)need(player->placeRoad(x,66),"pave Xia I's market aisle");
    need(player->placeMarket(59,63)&&player->placeFoodStall(59,63),"Xia 1 common market and food shop still build");
    uint16_t bayX=0,bayY=0;
    for(const auto& [unused,b]:surface.cityPlaybackState()->buildings){
        (void)unused;
        if(b.state.building.type==62){bayX=b.state.building.x;bayY=b.state.building.y;break;}
    }
    const auto revision=surface.worldRevision(),digest=surface.installedSceneDigest();
    const auto funds=surface.cityPlaybackState()->buildingContext->treasury;
    need(bayX&&bayY&&!surface.placeLinenStall(bayX,bayY)&&!surface.placePotteryStall(bayX,bayY)&&
        !surface.placeSilkStall(bayX,bayY)&&!surface.placeBronzewareStall(bayX,bayY)&&
        !surface.placeLacquerwareStall(bayX,bayY)&&!surface.placeTeaStall(bayX,bayY)&&
        !surface.placeBuildingByType(67,bayX,bayY)&&!surface.placeFoodFarm(47,54)&&
        !surface.placeBuildingByType(196,48,58)&&!surface.placeGrandMarket(51,64)&&!surface.placeGarden(55,57),
        "direct named, generic and composite placement APIs reject disallowed tools");
    need(revision==surface.worldRevision()&&digest==surface.installedSceneDigest()&&
        funds==surface.cityPlaybackState()->buildingContext->treasury,
        "permission refusal leaves world, placement, and actual treasury unchanged");
    // Reach the real target mission through a test-seeded victory, not a claimed
    // natural playthrough. Carry the real market and its food shop.
    auto world=player->appWorld(error);need(bool(world),error.c_str());
    world->world.city.goalCompletionObserved=true;world->victoryProceeded=true;
    player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto beforeEnter=surface.worldRevision();
    surface.setCityPublicationProbe([](const char* event){
        if(std::string(event)=="campaign_before_publish")throw std::runtime_error("seeded failure");
    });
    need(!player->startNextCampaignCity(2)&&surface.worldRevision()==beforeEnter&&
        surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity&&surface.installedSceneDigest()==digest,
        "failed carry publishes nothing and stays retryable");
    surface.setCityPublicationProbe({});
    need(player->startNextCampaignCity(2),surface.cityPlaybackError().c_str());
    const auto next=surface.campaignCityView();
    need(next&&next->mission==1&&next->package==xiaTutorials,"test-seeded Xia 1 victory reaches Xia 2");
    for(unsigned t:{33u,53u,54u,59u,66u,67u,115u,192u,193u,194u,196u})
        need(denied(t)==R::None,"Xia 2 local millet/hemp unlock farm tools alongside hunting");
    for(unsigned type:{64u,65u,68u,69u,70u})need(denied(type)==R::Supply,"Xia II adds only hemp to food");
    need(denied(195)==R::LocalResource&&denied(127)==R::Mission&&denied(60)==R::Mission,
        "millet does not unlock wheat, watchtowers or the Grand Market in Xia 2");
    auto reopened=player->appWorld(error);need(bool(reopened),error.c_str());
    checkXiaCarry(*world,*reopened,1);
    player=AppCityPlayback::fromAppWorld(surface,*reopened,0,&session,error);need(bool(player),error.c_str());
    need(denied(115)==R::None&&denied(60)==R::Mission&&denied(196)==R::None,
        "checkpoint reopen rebinds current mission structures and resources");
    auto wrong=*reopened;wrong.campaign->currentMission=4;
    need(!encodeOriginalAppWorld(wrong,error)&&error=="world_campaign_entry","cannot label Banpo as a carried fifth mission");
    wrong.campaign->currentMission=2;
    need(!AppCityPlayback::fromAppWorld(surface,wrong,0,&session,error)&&error=="world_restore_xia_carry",
        "wrong target goals cannot be relabeled as a later tutorial");
    for(unsigned n=2;n<=4;++n){
        reopened->world.city.goalCompletionObserved=true;reopened->victoryProceeded=true;
        player=AppCityPlayback::fromAppWorld(surface,*reopened,0,&session,error);need(bool(player),error.c_str());
        need(player->startNextCampaignCity(2),surface.cityPlaybackError().c_str());
        auto result=player->appWorld(error);need(bool(result),error.c_str());
        if(n==4)need(result->opening&&result->opening->mission==4&&result->campaign&&result->campaign->currentMission==4&&
            !result->construction&&result->world.city.buildings.empty(),"Xia V starts fresh even though the MAP is shared");
        else checkXiaCarry(*reopened,*result,n);
        const auto encoded=encodeOriginalAppWorld(*result,error);need(bool(encoded),error.c_str());
        reopened=decodeOriginalAppWorld(*encoded,error);need(bool(reopened),error.c_str());
        player=AppCityPlayback::fromAppWorld(surface,*reopened,0,&session,error);need(bool(player),error.c_str());
        need(surface.campaignCityView()->mission==n,"reopened Xia mission retains active slot");
    }
    const auto beforeFarm=surface.worldRevision();
    const auto cash=*surface.cityPlaybackState()->buildingContext->treasury;
    need(denied(193)==R::None&&denied(195)==R::None&&denied(196)==R::LocalResource&&
         !player->placeMilletField(75,56)&&surface.worldRevision()==beforeFarm&&
         surface.cityPlaybackState()->buildingContext->treasury==cash,"imported millet cannot unlock local planting");
    need(player->placeFoodFarm(72,56)&&player->placeWheatField(75,56)&&
         *surface.cityPlaybackState()->buildingContext->treasury<cash,"Xia V must permit a paid wheat farm without millet");
    const auto farm=player->appWorld(error);need(bool(farm),error.c_str());
    const auto farmBytes=encodeOriginalAppWorld(*farm,error);need(bool(farmBytes),error.c_str());
    const auto restored=decodeOriginalAppWorld(*farmBytes,error);need(bool(restored),error.c_str());
    player=AppCityPlayback::fromAppWorld(surface,*restored,0,&session,error);need(bool(player),error.c_str());
    for(unsigned n=1;n<=102;++n)need(player->step(uint64_t(n)*player->status().intervalMs),"advance Xia V wheat farm");
    const auto& farming=*surface.cityPlaybackState()->buildingContext;
    const auto farmer=farming.terrainOwners->at(*farming.cropBase+72+228*56);
    const auto wheat=farming.terrainOwners->at(*farming.cropBase+75+228*56);
    need(farming.buildings->at(farmer).type==193&&farming.buildings->at(wheat).type==195&&
         farming.buildingUnavailable&&!farming.buildingUnavailable->at(farmer),
         "the employment pass must keep the wheat farmhouse available");
    std::cout<<"MISSION CONSTRUCTION: Xia I-IV same city, V fresh (seeded), wheat without millet, rollback and v2 reload passed\n";
    return 0;
}

void stepCampaign(game_lab::AppCityPlayback& player,const char* campaign="Xia"){
    const unsigned next=player.status().updates+1;
    if(!player.step(uint64_t(next)*player.status().intervalMs))
        throw std::runtime_error(std::string(campaign)+" update "+std::to_string(next)+" "+player.status().refusal+" "+player.status().error);
    need(player.status().updates==next&&player.status().refusal.empty(),"campaign advances one admitted update");
}

// Run on independent copies of the same earned Xia II city, not a seeded
// goal or synthetic labor roster. The corner road must serve neither farm.
void checkXiaFarmRoads(const game_lab::ResourceRoot& root,const game_lab::OriginalAppWorld& world){
    using namespace game_lab;
    const auto run=[&](bool roadFirst,bool connect){
        AppMapSurface surface(root);surface.enforcePlayerMissionConstruction();
        AppCitySessionState session;session.crtRandom=1;
        std::string error;
        auto player=AppCityPlayback::fromAppWorld(surface,world,0,&session,error);need(bool(player),error.c_str());
        const auto roads=[&]{need(player->placeRoad(57,71)&&player->placeRoad(57,74),"two Xia farm spurs");};
        if(roadFirst)roads();
        need(player->placeHempFarm(55,70)&&player->placeFoodFarm(54,73)&&
             player->placeHempField(54,70)&&player->placeMilletField(53,74),"two farms with nearby fields");
        need(player->placeRoad(57,72),"road beside corners only");
        if(!roadFirst&&connect)roads();
        const auto exits=[&]{
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            std::map<unsigned,std::tuple<int,int,int,int,int,int>> found;
            for(const auto& [slot,b]:*c.buildings){
                if(b.type!=192&&b.type!=193)continue;
                const auto& r=c.poolRoadAccess->at(slot);const auto& hook=c.poolHookRoadAccess->at(slot);
                need(c.poolRoadSelected->at(slot)==connect&&hook.selected==connect,"only direct roads enable dispatch");
                if(connect)need(hook.x==57&&hook.y==(b.type==192?71:74)&&hook.distance&&r.selected&&r.distance,
                                "farm dispatch and labor exits lead to the new road");
                found.emplace(b.type,std::make_tuple(r.x,r.y,r.distance,hook.x,hook.y,hook.distance));
            }
            need(found.size()==2,"both farm types checked");
            return found;
        };
        const auto before=exits();
        for(unsigned n=0;n<100;++n)stepCampaign(*player);
        need(before==exits(),"normal city updates keep the farm exits");
        return before;
    };
    {
        AppMapSurface surface(root);surface.enforcePlayerMissionConstruction();
        AppCitySessionState session;session.crtRandom=1;
        std::string error;
        auto player=AppCityPlayback::fromAppWorld(surface,world,0,&session,error);need(bool(player),error.c_str());
        need(player->placeWarehouse(59,70),"open Xia II warehouse before second mill");
        const auto& c=*surface.cityPlaybackState()->buildingContext;
        for(unsigned r=1;r<=27;++r){
            need(bool(c.warehouseResourceFlags->at(r))==(r==4||r==5||r==19),"Xia II warehouse must not unlock foreign offers");
            if(r<=9)need(bool(c.warehouseFoodFlags->at(r))==(r==4||r==5),"Xia II lists meat and millet");
        }
        bool placed=false;
        for(unsigned y=43;y<=72&&!placed;++y)for(unsigned x=42;x<=72&&!placed;++x)
            if(c.terrain->at(*c.cropBase+228*y+x)==128)placed=player->placeMill(x,y);
        need(placed,"place new Xia II mill after warehouse");
        const auto& city=*surface.cityPlaybackState();
        unsigned mills=0;
        for(const auto& [slot,mill]:*city.figures.buildings){
            if(mill.type!=53||!mill.storagePolicy||mill.alive==0)continue;
            const auto& policy=city.figures.goods->policies.at(*mill.storagePolicy);
            const bool inherited=mill.x==59&&mill.y==53;
            for(unsigned r=1;r<=9;++r)
                need(policy.limit[r]==(inherited?3200:1600)&&policy.accept[r]==(r==4||(!inherited&&r==5)?2:1),
                     "Xia II splits new mill capacity between local foods and preserves inherited orders");
            ++mills;
        }
        need(mills==2,"check both Xia II mills");
    }
    run(false,false);
    const auto reference=run(true,true);
    need(reference==run(false,true),"farm before road matches road before farm");
    std::cout<<"Xia II: hemp/millet road order and disconnected corners, 3 x 100 updates passed\n";
}

// Extended, opt-in continuation of the earned Xia city. Only construction
// and player-issued mill and stall orders are inputs. Never write the simulation state.
int xiaMillet(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player){
    using namespace game_lab;
    need(player.status().updates==7344,"Xia II starts from the earned Xia I checkpoint");
    const auto& goals=surface.cityPlaybackState()->activeGoals;
    need(goals&&goals->size()==1,"Xia II single housing goal");
    const auto goal=goals->front();
    need(goal.kind==OriginalScenarioGoal::Kind::Housing&&goal.selector==6&&goal.target==250&&!goal.current,
         "Xia II starts before the level-six housing goal");
    // The Xia II lesson (磨坊设置) asks the player to order millet before
    // harvest. The existing mill carries its meat-only Xia I order forward.
    need(player.configureCityStorageIntake(59,53,{{4,2,800},{5,2,800}}),
         "Xia II player orders game and millet at the inherited mill");
    need(player.placeFoodFarm(55,48)&&player.placeHempFarm(55,70)&&player.placeWarehouse(59,70)&&
         player.placeLinenStall(61,63)&&player.placeInspectorTower(59,73),"Xia II player farms, storage and linen stall");
    for(unsigned x=52;x<=57;++x)
        for(unsigned y=45;y<=50;++y)if(y<48||x<55)need(player.placeMilletField(x,y),"Xia II millet");
    for(unsigned x=52;x<=57;++x)
        for(unsigned y=68;y<=74;++y)if(x<55||y>72)need(player.placeHempField(x,y),"Xia II hemp");
    for(unsigned x:{52,55})for(unsigned y=54;y<=59;++y)need(player.placeGarden(x,y),"Xia II garden");
    for(auto [x,y]:{std::pair<int,int>{47,68},{47,70},{50,70},{56,68},{59,61}})
        need(player.placeHouse(x,y),"Xia II infill housing");

    struct House {int stock=0,type=0;bool fed=false;};
    std::map<size_t,House> homes;
    unsigned prevMillet=0,prevMeat=0,prevMarket=0,prevQuality=0;
    bool hemp=false,field=false,crop=false,cart=false,mill=false,buyer=false,market=false,delivery=false,paused=false;
    while(player.status().updates<=22500&&surface.pendingCampaignChoice()==AppCampaignChoice::None){
        const unsigned n=player.status().updates;
        const auto& s=*surface.cityPlaybackState();
        const auto& c=*s.buildingContext;
        auto log=[&](const char* tag)->std::ostream&{
            return std::cout<<"Xia II N="<<n<<" year="<<*c.elapsedYears<<" month="<<(*c.month?int(*c.month):12)
                <<" part="<<int(*c.monthPart)<<" "<<tag<<" ";
        };
        unsigned grain=0,millet=0,meat=0,stock=0,quality=0;
        size_t farm=0;
        for(const auto& [slot,l]:*s.figures.buildings){
            if(l.alive!=1&&l.alive!=3)continue;
            if(l.type==193)farm=slot;
            if(!field&&l.type==194&&c.buildingInputs->at(slot).industry&&
               detail::i16(c.buildingInputs->at(slot).industry->data())>0){
                field=true;log("hemp field growing")<<slot<<std::endl;
            }
            if(l.storage)for(const auto& b:*l.storage){
                if(!hemp&&l.type==54&&b.resource==19&&b.amount){
                    need(field,"hemp farm dispatch after the new road");
                    hemp=true;log("warehouse hemp")<<b.amount<<std::endl;
                }
                if(l.type==53&&b.resource==4)meat+=b.amount;
                if(l.type==53&&b.resource==5)millet+=b.amount;
                if(l.type==193&&b.resource==5)grain+=b.amount;
            }
            if(l.type==59&&l.marketStorage){
                quality=l.marketQuality.value_or(0);
                for(const auto& b:*l.marketStorage)if(b.resource==28)stock+=b.amount;
            }
        }
        if(!crop&&grain){crop=true;log("farm millet")<<grain<<std::endl;}
        if((crop&&!cart)||(!buyer&&mill&&millet<prevMillet&&meat<prevMeat))for(const auto& [id,f]:s.figures.figures){
            if(f.alive!=1)continue;
            if(!cart&&f.type==19&&f.subtype==5&&f.amount>0&&size_t(f.owner)==farm){
                cart=true;log("farm cart")<<id<<" millet="<<f.amount<<std::endl;
            }
            if(!buyer&&mill&&millet<prevMillet&&meat<prevMeat&&f.type==25&&f.resource==28&&f.subtype==2){
                buyer=true;log("mixed pickup")<<"millet="<<prevMillet-millet<<" meat="<<prevMeat-meat<<std::endl;
            }
        }
        if(!mill&&millet){
            need(crop&&cart,"a Xia farm harvested and dispatched millet before the mill received it");
            mill=true;log("mill millet")<<millet<<std::endl;
        }
        if(!market&&buyer&&quality>20&&quality>prevQuality&&stock>prevMarket){
            market=true;log("market")<<prevMarket<<"->"<<stock<<" quality="<<quality<<std::endl;
        }
        for(const auto& [slot,l]:*s.figures.buildings){
            if(l.type<2||l.type>10||!l.houseGoods||!l.residents)continue;
            const int amount=l.houseGoods->at(0),q=l.foodQuality.value_or(0);
            auto& h=homes[slot];
            if(market&&amount>h.stock&&q>20&&stock<prevMarket){
                if(!delivery)log("house")<<slot<<" food="<<h.stock<<"->"<<amount<<" quality="<<q<<std::endl;
                delivery=h.fed=true;
            }
            if(h.fed&&q>=30&&l.type==6&&h.type==5){
                need(hemp&&l.houseGoods->at(1)>0,"upgraded house also has hemp");
                log("level 5->6 house")<<slot<<" residents="<<l.residents<<" food="<<amount
                    <<" quality="<<q<<" hemp="<<l.houseGoods->at(1)<<std::endl;
                return 0;
            }
            h.stock=amount;h.type=l.type;
        }
        prevMillet=millet;prevMeat=meat;prevMarket=stock;prevQuality=quality;
        // The 2x2 hemp farm, unlike the 3x3 millet farm, needs one more road tile.
        if(n==13056)need(player.placeRoad(57,71),"connect hemp farm before summer");
        if(n>=16830&&n%102==0){
            const bool hold=n<18462&&(millet<200||meat<200)&&!buyer;
            if(hold!=paused){
                need(player.setBuildingWorking(59,63,!hold)==!hold,"hold food stall for mixed pickup");
                paused=hold;
            }
        }
        stepCampaign(player);
    }
    throw std::runtime_error("Xia II did not deliver mixed food and upgrade an occupied house");
}

// Xia III uses the existing player offering action, not a direct favor,
// hero or goal write. AppKit availability is a separate interaction test.
void developXiaIII(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player){
    using namespace game_lab;
    for(int x=48;x>=45;--x)need(player.placeRoad(x,61),"western service spur");
    need(player.placeMusicSchool(45,62)&&player.placeHerbalist(45,59)&&player.placeMusicSchool(59,50),
         "music schools and western herbalist");
    for(int x=59;x<=62;++x)need(player.placeRoad(x,60),"eastern service spur");
    need(player.placeHerbalist(61,58),"eastern herbalist");
    for(unsigned y:{47,48,49,50,51,52,53,54,55,56,57,58,64,65,66})need(player.placeGarden(46,y),"western gardens");
    for(unsigned x:{52,55,56,57})need(player.placeGarden(x,63),"market gardens");
    for(auto [x,y]:{std::pair<int,int>{53,54},{54,54},{54,56},{53,57},{54,58},{53,59}})
        need(player.placeGarden(x,y),"courtyard gardens");
    need(player.placeClayPit(59,77)&&player.placeKiln(56,77)&&player.placeKiln(56,79),"Xia pottery district");
    const auto pottery=[&]{
        unsigned total=0;
        for(const auto& [slot,l]:*surface.cityPlaybackState()->figures.buildings)
            if(l.type==54&&l.storage)for(const auto& b:*l.storage)if(b.resource==25)total+=b.amount;
        return total;
    };
    need(!pottery(),"no inherited pottery");
    // The warehouse built in Xia II kept its ramie-only orders. Unlocking
    // kilns makes pottery available but does not change that owner's order.
    need(player.configureCityStorageIntake(59,70,25,0,3200),"accept pottery at the inherited Xia II warehouse");
    need(!pottery(),"enabling intake must not create pottery");
    bool offered=false,resident=false;
    while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player.status().updates<36000){
        const auto n=player.status().updates;
        // The first winter ends with 800 game and 600 millet in the
        // mill. Rest the three hunting lodges while the kilns finish.
        if(n==29376){
            unsigned game=0,millet=0;
            for(const auto& [slot,b]:*surface.cityPlaybackState()->figures.buildings)
                if(b.type==53&&b.storage)for(const auto& bay:*b.storage){
                    if(bay.resource==4)game+=bay.amount;
                    if(bay.resource==5)millet+=bay.amount;
                }
            need(game>=800&&millet>=600,"Xia winter food reserve before pausing hunting");
            for(auto [x,y]:{std::pair<int,int>{47,53},{47,57},{50,68}})
                need(player.setBuildingWorking(x,y,false)==false,"pause staffed hunting lodge");
        }
        if(n%51==0){
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            const auto& deity=c.religion->worship[0].entries.at(0);
            const auto stock=pottery();
            if(deity.status==2&&c.statistics->religionBonusEnabled.value_or(false))resident=true;
            if(deity.status==1&&stock>=400&&c.religion->lastOfferingMonth!=c.scenarioMonths){
                need(surface.offerHeroGoods(0,25,400)&&pottery()+400==stock,"offer 400 locally fired pottery from storage");
                std::cout<<"Xia III N="<<n<<" pottery "<<stock<<"->"<<pottery()<<std::endl;
                offered=true;
            }
        }
        stepCampaign(player);
    }
    need(offered&&resident&&surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,
         "Xia III earns victory with a visiting hero after an actual offering");
}

// Two copies of the same earned Xia V city. Only the order of construction
// differs. The first two road cells end at a corner of the shed and weaver.
void checkXiaSilkRoads(const game_lab::ResourceRoot& root,const game_lab::OriginalAppWorld& settled){
    using namespace game_lab;
    const auto run=[&](bool roadFirst){
        AppMapSurface surface(root);surface.enforcePlayerMissionConstruction();
        AppCitySessionState session;session.crtRandom=1;std::string error;
        auto player=AppCityPlayback::fromAppWorld(surface,settled,0,&session,error);need(bool(player),error.c_str());
        const auto ctx=[&]() -> const OriginalBuildingUpdateContext& {return *surface.cityPlaybackState()->buildingContext;};
        const auto buildings=[&]{
            need(player->placeSilkwormShed(61,69)&&player->placeWeaver(61,66),"paid Xia V shed and weaver");
        };
        const auto exits=[&](bool connected){
            const auto& c=ctx();unsigned seen=0;
            for(const auto& [slot,b]:*c.buildings){
                if(b.type!=239&&b.type!=47)continue;
                ++seen;
                const auto& road=c.poolRoadAccess->at(slot);const auto& hook=c.poolHookRoadAccess->at(slot);
                need(c.poolRoadSelected->at(slot)==connected&&hook.selected==connected,connected?"direct road must enable silk dispatch":"a corner road must not enable silk dispatch");
                if(connected)need(road.selected&&road.distance&&road.network.value_or(0)&&road.x==61&&road.y==68&&
                    hook.distance&&hook.x==61&&hook.y==68,"both silk exits must use the new road");
            }
            need(seen==2,"silk production buildings retained");
        };
        if(!roadFirst)buildings();
        need(player->placeRoad(59,68)&&player->placeRoad(60,68),"Xia V corner road");
        if(!roadFirst)exits(false);
        need(player->placeRoad(61,68),"Xia V first direct silk road");
        if(roadFirst)buildings();
        exits(true);
        need(player->adjustLaborPriority(0,1)==4,"prioritize agriculture");
        const auto snapshot=player->appWorld(error);need(bool(snapshot),error.c_str());
        const auto bytes=encodeOriginalAppWorld(*snapshot,error);need(bool(bytes),error.c_str());
        const auto loaded=decodeOriginalAppWorld(*bytes,error);need(bool(loaded),error.c_str());
        player=AppCityPlayback::fromAppWorld(surface,*loaded,0,&session,error);need(bool(player),error.c_str());
        exits(true);
        for(unsigned n=0;n<102;++n)stepCampaign(*player);
        exits(true);
        const auto& c=ctx();unsigned shedWorkers=0;
        for(const auto& [slot,b]:*c.buildings)if(b.type==239||b.type==47){
            const auto& input=c.buildingInputs->at(slot);
            need(input.operational&&input.roadX==61&&input.roadY==68&&input.network,
                 "silk workplaces must operate on the new network after road and employment updates");
            if(b.type==239)shedWorkers=input.workers;
        }
        need(shedWorkers&&c.cityEmployment->rows[0].demand>0,"paid Xia V shed must receive workers");
        return std::make_tuple(*c.treasury,shedWorkers,c.cityEmployment->rows[0].demand);
    };
    const auto first=run(true);
    need(first==run(false),"connecting a shed after construction must recover employment at the same cost");
    std::cout<<"Xia V silk road order, v2 reload and 102 updates: shed workers="<<std::get<1>(first)
             <<" demand="<<std::get<2>(first)<<" funds="<<std::get<0>(first)<<std::endl;
}

// Xia V produces wheat and fish locally. Buy a third food for the elite
// housing route. A trade agreement by itself must not count as a delivery.
void checkXiaMilletImport(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player,bool reload){
    using namespace game_lab;
    constexpr unsigned partnerId=0,millet=5;
    const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
    const auto ctx=[&]() -> const OriginalBuildingUpdateContext& {return *city().buildingContext;};
    need(ctx().trade&&ctx().statistics&&ctx().accounting&&ctx().accounting->buckets&&city().figures.buildings&&
         city().activeGoals->at(1).current>=500&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
         "Xia V import starts with an earned production goal and an unfinished city");
    const auto partner=[&]() -> const auto& {return ctx().trade->partners[partnerId];};
    const auto favor=[&]{return partner().relations.at(ctx().statistics->currentFaction).value;};
    const auto goods=[&]{
        int units=0;
        for(const auto& [slot,b]:*city().figures.buildings)
            if((b.alive==1||b.alive==3)&&b.storage)for(const auto& bay:*b.storage)
                if(bay.resource==millet)units+=bay.amount;
        for(const auto& [slot,f]:city().figures.figures)
            if(f.alive==1&&(f.type==19||f.type==21||f.type==22)&&f.subtype==millet&&f.amount>0)units+=f.amount;
        return units;
    };
    const auto receipt=[&]{
        need(!partner().relationship&&partner().quotaUsed[millet]==1&&goods()==100&&
             ctx().accounting->buckets->imports==27&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
             "first paid millet receipt must agree with inventory, quota and accounts");
    };
    if(reload){
        receipt();
        for(unsigned i=0;i<100;++i)stepCampaign(player);
        std::cout<<"Xia V paid millet 100, cost 27, reload N="<<player.status().updates<<std::endl;
        return;
    }
    need(player.status().updates==58752&&favor()==50&&partner().relationship==1&&partner().access.sell[millet]&&
         !partner().quotaUsed[millet]&&!goods()&&!ctx().accounting->buckets->imports,"no free millet or prior imports");
    const auto request=[&]{
        const auto offer=surface.tradeRequestAvailability(partnerId);
        const int before=*ctx().treasury;
        need(offer.allowed()&&offer.fee==100&&player.requestTrade(partnerId)&&*ctx().treasury==before-100,
             "pay the Xia V envoy fee");
        bool observed=false;
        for(unsigned n=0;n<3*816;++n){
            for(const auto& [slot,f]:city().figures.figures)
                if(f.alive==1&&f.type==44&&f.emissaryPayload[0]==partnerId)observed=true;
            stepCampaign(player);
        }
        need(observed,"Xia V dispatches a real trade envoy");
    };
    request();
    const auto& messages=city().scenarioMessages;
    need(messages&&messages->count>=3&&messages->records[2][2]==40&&(messages->records[2][40]&4)&&
         partner().relationship==1&&favor()==50,"first trade request completes without an agreement");
    const int funds=*ctx().treasury;
    need(surface.payHomage(partnerId,500)&&*ctx().treasury==funds-500&&favor()==55,"pay homage before retrying");
    request();
    const int treasury=*ctx().treasury;
    need(!partner().relationship&&partner().access.sell[millet]&&player.placeTradingStation(68,55,partnerId)&&
         *ctx().treasury==treasury-140&&player.configureStationTrade(68,55,millet,AppTradeDirection::Import,400),
         "the second reply permits a paid station and millet import order");
    bool merchant=false;
    for(unsigned n=0;n<3*816&&!partner().quotaUsed[millet];++n){
        for(const auto& [slot,f]:city().figures.figures)if(f.alive==1&&f.type==45&&f.faction==partnerId)merchant=true;
        const int before=*ctx().treasury;
        stepCampaign(player);
        if(partner().quotaUsed[millet])need(merchant&&*ctx().treasury==before-27,"pay a live merchant on delivery");
    }
    receipt();
}

// The market's stage is west of the estates. The two schools at the far
// end of the street send their performers past the occupied lots en route.
void buildXiaEstateDistrict(game_lab::AppCityPlayback& player){
    const auto build=[&](unsigned type,unsigned x,unsigned y){
        if(!player.placeBuildingByType(type,x,y))
            throw std::runtime_error("Xia V placement "+std::to_string(type)+" at "+std::to_string(x)+","+std::to_string(y));
    };
    const auto houses=[&](unsigned x,unsigned y,unsigned count){
        for(unsigned i=0;i<count;++i)need(player.placeHouse(x+2*i,y),"Xia V workers' housing");
    };
    need(player.setBuildingWorking(61,69,false)==false&&player.setBuildingWorking(65,69,false)==false,
         "release silkworm workers after the annual target");
    build(65,51,72);build(67,49,77);build(69,51,77);
    build(35,72,66);build(43,63,66);build(54,65,60);build(192,62,60);
    for(unsigned y=62;y<=65;++y)for(unsigned x=60;x<=64;++x)
        need(player.placeHempField(x,y),"Xia V hemp fields");
    for(unsigned x=57;x>=40;--x)need(player.placeRoad(x,62),"north residential street");
    for(unsigned y=63;y<=68;++y)need(player.placeRoad(40,y),"connect housing to the old loop");
    build(124,41,60);build(72,48,60);build(124,55,63);
    houses(43,60,2);houses(50,60,3);houses(41,63,7);

    build(11,54,81);build(11,59,81);
    need(player.clearTrees(62,77)&&player.clearTrees(62,78),"clear two trees beside the south road");
    build(11,59,76);build(124,59,85);
    build(126,58,69);build(126,41,74);
    build(11,54,92);build(11,59,87);
    build(211,59,93);build(214,59,91);build(207,59,95);build(212,55,96);build(126,58,99);
    // Keep the original single-tile planting plan and its budget even
    // though the player can now form larger gardens.
    std::set<std::pair<unsigned,unsigned>> gardens;
    for(unsigned y=71;y<=97;++y)for(unsigned x=48;x<=65;++x){
        if(gardens.count({x-1,y})&&gardens.count({x-1,y-1})&&gardens.count({x,y-1}))continue;
        if(player.placeGarden(x,y))gardens.emplace(x,y);
    }
    need(gardens.size()==180,"Xia V south street gardens");

    for(unsigned y=61;y>=57;--y)need(player.placeRoad(40,y),"extend north");
    for(unsigned x=41;x<=56;++x)need(player.placeRoad(x,57),"second residential street");
    for(unsigned y=58;y<62;++y)need(player.placeRoad(56,y),"close the second loop");
    build(124,41,55);houses(43,55,4);houses(41,58,7);
    for(unsigned x=39;x>=31;--x)need(player.placeRoad(x,62),"west residential street");
    build(72,38,60);houses(31,60,3);houses(31,63,4);
    need(player.setBuildingWorking(75,61,false)==false&&player.setBuildingWorking(72,56,false)==false,
         "use food reserves while immigrants arrive");
}

int xiaEstatePopulation(const game_lab::OriginalCombinedState& city){
    int residents=0;
    for(const auto& [slot,b]:city.buildings){
        (void)slot;
        const auto& s=b.state;
        if(s.building.type>=14&&s.building.type<=17&&s.inputs.house&&s.inputs.houseInUse&&
            (s.inputs.alive==1||s.inputs.alive==3))residents+=s.inputs.residents;
    }
    return residents;
}

void winXiaEstates(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player){
    using namespace game_lab;
    const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
    const auto ctx=[&]() -> const OriginalBuildingUpdateContext& {return *city().buildingContext;};
    const auto& first=city().figures.buildings->at(93);
    need(first.type==13&&first.residents>0&&first.foodQuality==60&&
         !xiaEstatePopulation(city())&&!city().activeGoals->at(0).current&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None&&!city().goalCompletionObserved,
         "Xia V starts with an occupied elite lot and unfinished housing");
    const int funds=*ctx().treasury;
    buildXiaEstateDistrict(player);
    need(*ctx().treasury==funds-2863,"paid Xia V estate district and production chain");
    for(unsigned n=0;n<131;++n)stepCampaign(player);
    for(unsigned category:{3u,1u,5u,6u})
        need(player.adjustLaborPriority(category,1)==4,"staff Xia V services and industry");
    const unsigned resume=(1+player.status().updates/9792)*9792-204;
    const unsigned limit=player.status().updates+3*9792;
    while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player.status().updates<limit){
        if(player.status().updates==resume)
            need(player.setBuildingWorking(72,56,true)==true&&player.setBuildingWorking(75,61,true)==true,
                "resume wheat farming and fishing");
        stepCampaign(player);
        if(player.status().updates%816==0){
            std::cout<<"Xia V N="<<player.status().updates<<" population="<<*ctx().populationTotal
                <<" treasury="<<*ctx().treasury<<" qualified residents="<<xiaEstatePopulation(city())
                <<" silk="<<city().activeGoals->at(1).current<<std::endl;
        }
    }
    need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&city().goalCompletionObserved&&
         xiaEstatePopulation(city())>=40&&xiaEstatePopulation(city())==city().activeGoals->at(0).current,
         "Xia V earns Proceed with forty qualifying residents");
}

void enterEarnedXiaSix(const game_lab::ResourceRoot&,game_lab::AppMapSurface&,game_lab::AppCityPlayback&);
void winXiaSix(game_lab::AppMapSurface&,game_lab::AppCityPlayback&);

enum class XiaStage { Opening, Growing, Won, Carried, Millet, WonII, CarriedIII, WonIII, CarriedIV, DevelopIII, DevelopIV,
                      TradeIV, FoodIV, PausedFoodIV, HemuduIV, JadeIV, WonIV, FreshV, DevelopV, SettledV, SilkV, WovenV, AnnualV,
                      ImportV, ImportedV, MealsV, MealsWheatV, MealsMarketV, MealsEliteV, MealsFinalV, EstatesV, WonV, ReturnVI,
                      WonVI, CompleteVI };
int xiaPlaythrough(const char* executable,const char* filename,XiaStage stage){
    using namespace game_lab;
    const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!directory||!*directory){std::cout<<"{\"skipped\":true}\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(directory);
    AppMapSurface surface(root,std::make_shared<SG3SpriteCache>());
    surface.enforcePlayerMissionConstruction(); // Same policy as the player window, also after each exec.
    AppCitySessionState session;session.crtRandom=1;
    std::string error;
    using R=AppMissionConstructionRefusal;
    const auto checkOpeningPolicy=[&]{
        need(surface.missionConstructionRefusal(115)==R::Mission&&
             surface.missionConstructionRefusal(122)==R::Mission&&
             surface.missionConstructionRefusal(33)==R::None,
             "Xia 1 cannot use gardens or private gardens, but can hunt");
    };
    const auto saveAndReload=[&](AppCityPlayback& player,const std::string& path,const char* mode){
        const auto world=player.appWorld(error);need(bool(world),error.c_str());
        const auto receipt=writeOriginalAppWorldNew(path,directory,*world);
        need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
        std::cout<<"Xia mission "<<world->campaign->currentMission<<" checkpoint N="<<player.status().updates<<std::endl;
        const auto pid=fork();need(pid>=0,"fork the Xia checkpoint reload");
        if(!pid){execl(executable,executable,mode,path.c_str(),static_cast<char*>(nullptr));_exit(42);}
        int status=0;
        need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,
             "fresh Xia process resumes the earned campaign state");
    };
    if(stage!=XiaStage::Opening){
        const auto bytes=readOriginalWorldCheckpointFile(filename,directory,error);need(bool(bytes),error.c_str());
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
        auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
        const auto view=surface.campaignCityView();
        if(stage==XiaStage::ReturnVI){
            need(view&&view->package==xiaTutorials&&view->mission==5&&world->opening&&world->opening->mission==5&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::None&&xiaEstatePopulation(world->world.city)>=40,
                 "cold Xia VI reload keeps the qualifying homes");
            winXiaSix(surface,*player);
            saveAndReload(*player,std::string(filename)+".vi-won.emworld","--xia-won-vi");
            return 0;
        }
        if(stage==XiaStage::WonVI){
            const auto& city=*surface.cityPlaybackState();
            const auto& ctx=*city.buildingContext;
            need(view&&view->package==xiaTutorials&&view->mission==5&&city.goalCompletionObserved&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&city.activeGoals&&city.activeGoals->size()==2&&
                 ctx.populationTotal.value_or(0)>=1500&&city.activeGoals->at(0).current>=1500&&
                 city.activeGoals->at(1).current>=2000&&city.activeGoals->at(1).current>=ctx.previousYearProduction[21],
                 "cold Xia VI victory reload preserves both earned goals and Proceed");
            need(!player->startNextCampaignCity(2)&&player->proceedCampaignVictory()&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::CampaignComplete,
                 "Xia VI victory transitions through Proceed to CampaignComplete");
            const auto rev=surface.worldRevision();
            need(!player->startNextCampaignCity(2)&&surface.cityPlaybackError()=="campaign_complete"&&
                 surface.worldRevision()==rev,"completed Xia VI refuses a stale next-city action");
            saveAndReload(*player,std::string(filename)+".complete.emworld","--xia-complete-vi");
            return 0;
        }
        if(stage==XiaStage::CompleteVI){
            need(view&&view->package==xiaTutorials&&view->mission==5&&world->victoryProceeded&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::CampaignComplete,
                 "cold reload of settled Xia VI checkpoint preserves CampaignComplete");
            std::cout<<"Xia VI earned natural victory, CampaignComplete and cold reload N="<<player->status().updates<<std::endl;
            return 0;
        }
        const auto checkThird=[&](const OriginalAppWorld& after){
            const auto& goals=after.world.city.activeGoals;
            need(goals&&goals->size()==2&&goals->at(0).kind==OriginalScenarioGoal::Kind::Housing&&
                 goals->at(0).selector==7&&goals->at(0).target==400&&!goals->at(0).current&&
                 goals->at(1).kind==OriginalScenarioGoal::Homage&&goals->at(1).target==2&&!goals->at(1).current,
                 "Xia III resets both original goals: level-seven housing and hero months");
            need(surface.missionConstructionRefusal(35)==R::None&&surface.missionConstructionRefusal(43)==R::None&&
                 surface.missionConstructionRefusal(127)==R::None&&surface.missionConstructionRefusal(60)==R::Mission,
                 "Xia III unlocks clay, kilns and watchtowers but not the Grand Market");
        };
        const auto checkFourth=[&](const OriginalAppWorld& after){
            const auto& goals=after.world.city.activeGoals;
            using K=OriginalScenarioGoal::Kind;
            need(goals&&goals->size()==3&&goals->at(0).kind==K::Housing&&goals->at(0).selector==8&&
                 goals->at(0).target==500&&goals->at(1).kind==K::TradingPartners&&goals->at(1).target==1&&
                 goals->at(2).kind==K::YearlyProduction&&goals->at(2).selector==26&&goals->at(2).target==400&&
                 std::all_of(goals->begin(),goals->end(),[](const auto& g){return !g.current;}),
                 "Xia IV rebinds housing, trade and annual production targets without retaining a hero goal");
            need(surface.missionConstructionRefusal(56)==R::None&&surface.missionConstructionRefusal(58)==R::None&&
                 surface.missionConstructionRefusal(60)==R::Mission,"Xia IV trade rows unlock before the Grand Market");
        };
        // Direct entry from an earned, pre-dispatch contact checkpoint;
        // an earlier Xia IV opening first runs the shared embargo controls below.
        const bool fifth=stage>=XiaStage::FreshV&&stage<=XiaStage::WonV;
        if((stage==XiaStage::HemuduIV&&player->status().updates==36720)||stage==XiaStage::JadeIV||stage==XiaStage::WonIV||fifth){
            need(view&&view->package==xiaTutorials&&view->mission==(fifth?4u:3u)&&
                 world->opening&&world->opening->mission==(fifth?4u:0u),"earned Xia campaign origin");
            const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
            const auto ctx=[&]() -> const OriginalBuildingUpdateContext& {return *city().buildingContext;};
            const auto partner=[&]() -> const auto& {return ctx().trade->partners[13];};
            const auto step=[&]{stepCampaign(*player);};
            const auto verifyFresh=[&]{
                need(surface.campaignCityView()->mission==4&&!*ctx().populationTotal&&*ctx().treasury==9000&&
                     city().buildings.empty()&&!ctx().previousYearProduction[26]&&!ctx().dispatchedProduction[26]&&
                     !city().figures.goods->warehouse[17]&&!city().figures.goods->warehouse[26]&&
                     city().activeGoals->size()==2&&city().activeGoals->at(0).target==40&&
                     city().activeGoals->at(1).target==500,"Xia V opens fresh, without IV lots, jade or annual credit");
            };
            if(fifth){
                using K=OriginalScenarioGoal::Kind;
                need(city().activeGoals&&city().buildingContext&&ctx().populationTotal&&ctx().treasury&&city().figures.goods,
                     "Xia V needs authored goals and a complete city");
                const auto goals=[&]() -> const auto& {return *city().activeGoals;};
                need(goals().size()==2&&goals()[0].kind==K::Housing&&goals()[0].selector==14&&goals()[0].target==40&&
                     goals()[1].kind==K::YearlyProduction&&goals()[1].selector==24&&goals()[1].target==500,
                     "Xia V targets high-level housing and annual silk production");
                if(stage==XiaStage::EstatesV||stage==XiaStage::WonV){
                    need(goals()[1].current>=500,"retain the earned annual silk goal across year boundaries");
                    if(stage==XiaStage::EstatesV){
                        winXiaEstates(surface,*player);
                        saveAndReload(*player,std::string(filename)+".won.emworld","--xia-earned-v");
                    }else{
                        need(city().goalCompletionObserved&&goals()[0].current>=40&&
                             goals()[0].current==xiaEstatePopulation(city()),"verify actual residents after reloading Xia V");
                        enterEarnedXiaSix(root,surface,*player);
                        saveAndReload(*player,std::string(filename)+".vi.emworld","--xia-return-vi");
                    }
                    return 0;
                }
                if(stage>=XiaStage::MealsV&&stage<=XiaStage::MealsFinalV){
                    constexpr size_t station=63,mill=64,quay=65,farm=66,market=87,stall=88,elite=93;
                    const auto stock=[&](size_t slot,unsigned resource){
                        const auto found=city().figures.buildings->find(slot);
                        if(found==city().figures.buildings->end()||!found->second.storage)return 0;
                        int total=0;for(const auto& bay:*found->second.storage)if(bay.resource==resource)total+=bay.amount;
                        return total;
                    };
                    const auto marketFood=[&]{
                        const auto found=city().figures.buildings->find(market);
                        if(found==city().figures.buildings->end()||!found->second.marketStorage)return 0;
                        int total=0;for(const auto& bay:*found->second.marketStorage)if(bay.resource==28)total+=bay.amount;
                        return total;
                    };
                    need(city().figures.buildings&&ctx().buildingInputs&&ctx().buildings&&ctx().trade&&
                         ctx().accounting&&ctx().accounting->buckets&&goals()[0].current==0&&
                         goals()[1].current>=500&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                         "earned Xia V meals retain the annual silk goal and unfinished housing goal");
                    if(stage==XiaStage::MealsFinalV){
                        const auto occupied=[&]{const auto& b=city().figures.buildings->at(elite);
                            return b.alive==1&&b.type>=11&&b.type<=17&&b.residents>0;};
                        need(occupied(),"cold reload retains the naturally occupied elite lot");
                        for(unsigned i=0;i<100;++i)step();
                        need(occupied()&&!goals()[0].current&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                             "reloaded elite city advances 100 updates without a seeded victory");
                        std::cout<<"Xia V meals and occupied elite reload N="<<player->status().updates<<std::endl;
                        return 0;
                    }
                    if(stage==XiaStage::MealsEliteV){
                        const auto& m=city().figures.buildings->at(market);
                        need(m.marketQuality&&*m.marketQuality==60&&marketFood()>=100&&
                             city().figures.buildings->at(stall).type==66,"cold reload preserves three-food market stock");
                        for(const auto& [slot,b]:*city().figures.buildings)
                            need(!((b.alive==1||b.alive==3)&&b.type>=11&&b.type<=17&&b.residents),
                                 "elite occupants are not present before player builds the lots");
                        const int funds=*ctx().treasury;
                        need(player->placeEliteHouse(54,71)&&player->placeEliteHouse(54,76)&&*ctx().treasury==funds-300,
                             "pay for two road-adjacent elite lots");
                        const auto& empty=city().figures.buildings->at(elite);
                        need(!empty.residents&&empty.houseGoods&&!empty.houseGoods->at(0)&&empty.foodQuality==0,
                             "new elite lot starts vacant and without meals");
                        bool migrant=false,delivered=false;
                        for(unsigned n=0;n<4*816;++n){
                            const auto previousFood=marketFood();
                            step();const auto& in=ctx().buildingInputs->at(elite);
                            if(in.migrant>0)migrant=true;
                            const auto& b=city().figures.buildings->at(elite);
                            if(!delivered&&b.houseGoods&&b.houseGoods->at(0)>0){
                                const auto& figures=city().figures.figures;
                                // A peddler can serve multiple houses on one update.
                                need(!b.residents&&b.foodQuality==60&&previousFood-marketFood()>=b.houseGoods->at(0)&&
                                     std::any_of(figures.begin(),figures.end(),[&](const auto& item){
                                         const auto& f=item.second;return f.alive==1&&f.type==23&&f.owner==int(market);
                                     }),"a market peddler delivers the three-food mix before move-in");
                                delivered=true;
                                std::cout<<"Xia V vacant elite lot received food N="<<player->status().updates
                                         <<" units="<<b.houseGoods->at(0)<<" quality=60"<<std::endl;
                            }
                            if(b.alive==1&&b.type>=11&&b.type<=17&&b.residents>0){
                                need(migrant&&delivered&&!goals()[0].current&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                                     "an observed migrant occupies an elite lot without satisfying level fourteen");
                                std::cout<<"Xia V elite N="<<player->status().updates<<" type="<<b.type<<" residents="<<b.residents
                                         <<" move-in food="<<(b.houseGoods?b.houseGoods->at(0):-1)<<std::endl;
                                saveAndReload(*player,std::string(filename)+".elite.emworld","--xia-meals-final");
                                return 0;
                            }
                        }
                        throw std::runtime_error("no natural elite move-in within four months");
                    }
                    if(stage==XiaStage::MealsMarketV){
                        need(stock(mill,2)>=100&&stock(mill,5)>=100&&stock(mill,7)>=100,
                             "cold reload preserves fish, imported millet and wheat in the same mill");
                        const int funds=*ctx().treasury;
                        need(player->placeMarket(49,72)&&player->placeFoodStall(49,72)&&*ctx().treasury==funds-56&&
                             player->setMarketFoodBounds(market,3,3),"pay for a market and three-food stall");
                        const auto exit=*ctx().cropBase+49+228u*75;
                        need((ctx().terrain->at(exit)&0x40)&&ctx().roadNetworks.at(exit),"market entrance is on the live road network");
                        need(player->adjustLaborPriority(2,1)==4&&player->setBuildingWorking(59,66,false)==false&&
                             player->setBuildingWorking(61,66,false)==false,"prioritize commerce and pause the two weavers");
                        bool buyer=false;
                        for(unsigned n=0;n<4*816;++n){
                            step();
                            for(const auto& [slot,f]:city().figures.figures)
                                if(f.alive==1&&f.type==25&&f.owner==int(stall)&&f.resource==28&&f.subtype==3)buyer=true;
                            const auto& m=city().figures.buildings->at(market);
                            if(buyer&&marketFood()>=100&&m.marketQuality&&*m.marketQuality==60){
                                std::cout<<"Xia V three-food buyer and quality-60 market N="<<player->status().updates<<std::endl;
                                saveAndReload(*player,std::string(filename)+".market.emworld","--xia-meals-elite");
                                return 0;
                            }
                        }
                        throw std::runtime_error("no three-food buyer and market receipt within four months");
                    }
                    if(stage==XiaStage::MealsWheatV){
                        need(stock(mill,5)>=100&&stock(mill,2)>=100,"cold reload preserves imported millet and caught fish");
                        const int funds=*ctx().treasury;
                        need(player->placeFoodFarm(72,56)&&player->placeWheatField(75,56)&&*ctx().treasury==funds-55,
                             "pay for the permitted wheat farmhouse and first field");
                        unsigned planted=1;
                        for(unsigned y=53;y<=62&&planted<20;++y)for(unsigned x=69;x<=78&&planted<20;++x){
                            if(x==75&&y==56)continue;const auto at=*ctx().cropBase+x+228u*y;
                            if(ctx().terrain->at(at)==0x80&&!ctx().terrainOwners->at(at)){
                                need(player->placeWheatField(x,y),"pay for a legal wheat field");++planted;
                            }
                        }
                        need(planted==20,"plant the earned wheat district");
                        bool growing=false,cargo=false;
                        for(unsigned n=0;n<12*816;++n){
                            step();
                            for(const auto& [slot,in]:*ctx().buildingInputs)
                                if((in.alive==1||in.alive==3)&&ctx().buildings->at(slot).type==195&&in.industry&&
                                   detail::i16(in.industry->data())>0)growing=true;
                            for(const auto& [slot,f]:city().figures.figures)
                                if(f.alive==1&&f.type==19&&f.owner==int(farm)&&f.delivery==int(mill)&&f.subtype==7&&f.amount>0)cargo=true;
                            if(stock(mill,2)>=100&&stock(mill,5)>=100&&stock(mill,7)>=100){
                                need(growing&&cargo&&ctx().buildingInputs->at(farm).workers>0&&
                                     ctx().buildingInputs->at(quay).workers>0&&ctx().buildingInputs->at(mill).workers>0,
                                     "staffed farm grows wheat and sends a real cart to the two-food mill");
                                std::cout<<"Xia V three foods in one mill N="<<player->status().updates<<std::endl;
                                saveAndReload(*player,std::string(filename)+".three.emworld","--xia-meals-market");
                                return 0;
                            }
                        }
                        throw std::runtime_error("no wheat delivery to the two-food mill within twelve months");
                    }
                    need(stage==XiaStage::MealsV&&player->status().updates==64837&&ctx().trade->partners[0].quotaUsed[5]==1&&
                         ctx().accounting->buckets->imports==27&&stock(station,5)==100,
                         "start from the earned first paid millet receipt");
                    const int funds=*ctx().treasury;
                    need(player->placeMill(69,60)&&player->configureCityStorageIntake(69,60,5,2,400)&&
                         player->placeFishingQuay(75,61)&&*ctx().treasury==funds-135,
                         "pay for a mill and fishing quay, then order millet Get");
                    bool get=false,raft=false,fish=false;
                    for(unsigned n=0;n<4*816;++n){
                        step();for(const auto& [slot,f]:city().figures.figures){
                            if(f.alive!=1)continue;
                            if(f.type==21&&f.owner==int(mill)&&f.resource==5&&f.delivery==int(station))get=true;
                            if(f.type==49&&f.owner==int(quay))raft=true;
                            if(f.type==19&&f.owner==int(quay)&&f.delivery==int(mill)&&f.subtype==2&&f.amount>0)fish=true;
                        }
                        if(stock(mill,5)>=100&&stock(mill,2)>=100){
                            need(get&&raft&&fish&&ctx().buildingInputs->at(mill).workers>0&&ctx().buildingInputs->at(quay).workers>0,
                                 "staffed mill receives a depot Get and a real fishing-quay cart");
                            std::cout<<"Xia V imported millet and caught fish in one mill N="<<player->status().updates<<std::endl;
                            saveAndReload(*player,std::string(filename)+".fish.emworld","--xia-meals-wheat");
                            return 0;
                        }
                    }
                    throw std::runtime_error("no imported millet and fish delivery within four months");
                }
                if(stage==XiaStage::ImportV||stage==XiaStage::ImportedV){
                    checkXiaMilletImport(surface,*player,stage==XiaStage::ImportedV);
                    if(stage==XiaStage::ImportV)
                        saveAndReload(*player,std::string(filename)+".grain.emworld","--xia-imported-v");
                    return 0;
                }
                if(stage==XiaStage::SilkV||stage==XiaStage::WovenV||stage==XiaStage::AnnualV){
                    const auto cargo=[&](unsigned resource,uint16_t origin,uint16_t destination){
                        int delivered=0;
                        for(const auto& [id,f]:city().figures.figures)
                            if(f.alive==1&&f.type==19&&f.subtype==resource&&f.amount>0&&
                               ctx().buildings->count(f.owner)&&ctx().buildings->at(f.owner).type==origin&&
                               ctx().buildings->count(f.delivery)&&ctx().buildings->at(f.delivery).type==destination)
                                delivered+=f.amount;
                        return delivered;
                    };
                    const auto stored=[&]{
                        int units=0;
                        for(const auto& [slot,b]:*city().figures.buildings)
                            if(b.type==54&&b.storage)for(const auto& bay:*b.storage)if(bay.resource==24)units+=bay.amount;
                        return units;
                    };
                    need(ctx().buildings&&city().figures.buildings,"Xia V production requires live warehouse links");
                    const auto annual=[&]{
                        need(player->status().updates==58752&&stored()>=500&&ctx().previousYearProduction[24]>=500&&
                             !ctx().dispatchedProduction[24]&&goals()[1].current==ctx().previousYearProduction[24]&&
                             !goals()[0].current&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                             "year rollover credits finished silk without awarding a housing victory");
                    };
                    if(stage==XiaStage::AnnualV){
                        annual();
                        const auto produced=goals()[1].current;
                        for(unsigned tick=0;tick<100;++tick)step();
                        need(goals()[1].current==produced&&!goals()[0].current&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                             "reloaded silk production credit survives a further 100 updates");
                        std::cout<<"Xia V annual silk="<<produced<<" housing="<<goals()[0].current
                                 <<" reloaded N="<<player->status().updates<<std::endl;
                        return 0;
                    }
                    need(!goals()[0].current&&!goals()[1].current&&
                         !ctx().previousYearProduction[24]&&!stored(),"no preexisting silk stock or annual goal credit");
                    if(stage==XiaStage::WovenV){
                        need(ctx().dispatchedProduction[24]==100&&cargo(24,47,54)==100,
                             "cold reload retains the first finished silk shipment");
                        need(player->placeInspectorTower(70,66),"pay for an inspector serving the warehouse");
                        for(int n=0;n<816&&!stored();++n)step();
                        need(stored()>=100&&!goals()[1].current&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                             "warehouse receives woven silk before the annual settlement");
                        std::cout<<"Xia V silk received N="<<player->status().updates<<" stored="<<stored()<<std::endl;
                        while(player->status().updates<58751){
                            step();
                            need(!goals()[1].current&&!ctx().previousYearProduction[24],
                                 "this year's silk dispatch must not count before rollover");
                        }
                        const auto dispatched=ctx().dispatchedProduction[24];
                        need(dispatched>=500&&stored()>=500,"produce and store the annual target before settlement");
                        step();annual();
                        need(goals()[1].current==dispatched,"annual production matches the previous dispatch ledger");
                        saveAndReload(*player,std::string(filename)+".annual.emworld","--xia-annual-v");
                        return 0;
                    }
                    need(player->status().updates==49980&&*ctx().treasury==8734&&*ctx().populationTotal>=30&&
                         !ctx().dispatchedProduction[24]&&!ctx().goods->warehouse[12],"start with the earned settlement");
                    for(unsigned x=59;x<=73;++x)need(player->placeRoad(x,68),"pay to close the road gap");
                    need(player->placeSilkwormShed(61,69)&&player->placeSilkwormShed(65,69)&&
                         player->placeWeaver(59,66)&&player->placeWeaver(61,66)&&player->placeWarehouse(72,69),
                         "paid Xia V silkworm sheds, weavers and warehouse");
                    unsigned planted=0;
                    for(unsigned y=71;y<=74;++y)for(unsigned x=58;x<=69;++x){
                        const auto i=*ctx().cropBase+x+228*y;
                        if(ctx().terrain->at(i)==0x80&&!ctx().terrainOwners->at(i)){
                            need(player->placeMulberry(x,y),"plant mulberry on open fertile ground");++planted;
                        }
                    }
                    need(planted==39&&*ctx().treasury==8269&&player->adjustLaborPriority(0,1)==4&&player->adjustWages(1)==34,
                         "earn the first harvest with paid planting, farm priority and a wage raise");
                    bool tended=false,shipped=false,stocked=false;
                    while(player->status().updates<58751&&!ctx().dispatchedProduction[24]){
                        if(player->status().updates==52020)need(player->placeRoad(75,68),"extend Xia V road by one cell");
                        step();
                        for(const auto& [slot,i]:*ctx().buildingInputs){
                            const auto type=ctx().buildings->at(slot).type;
                            if(type==239&&i.workers>0&&i.cropWorkers&&i.cropWorkers->at(1))tended=true;
                            if(type==47&&shipped&&i.stock>=100)stocked=true;
                        }
                        if(tended&&cargo(12,239,47)>0)shipped=true;
                    }
                    need(tended&&shipped&&stocked&&ctx().dispatchedProduction[24]==100&&cargo(24,47,54)==100&&
                         !stored()&&!goals()[1].current,"tend trees, ship raw silk, supply a weaver and dispatch 100 finished silk");
                    std::cout<<"Xia V first silk N="<<player->status().updates<<" cargo=100 funds="<<*ctx().treasury<<std::endl;
                    saveAndReload(*player,std::string(filename)+".silk.emworld","--xia-woven-v");
                    return 0;
                }
                if(stage==XiaStage::SettledV){
                    need(player->status().updates==49980&&*ctx().populationTotal>=30&&*ctx().treasury==8734&&
                         !city().buildings.empty()&&goals()[0].current==0&&goals()[1].current==0&&
                         surface.pendingCampaignChoice()==AppCampaignChoice::None,
                         "cold Xia V preserves paid settlement, immigration and unmet goals");
                    for(unsigned i=0;i<100;++i)step();
                    need(player->status().updates==50080&&*ctx().populationTotal>=30&&*ctx().treasury==8734&&
                         goals()[0].current==0&&goals()[1].current==0&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                         "100 live updates preserve the reloaded settlement without goal credit");
                    checkXiaSilkRoads(root,*world);
                    std::cout<<"Xia V settled reload N="<<player->status().updates<<" population="<<*ctx().populationTotal
                             <<" funds="<<*ctx().treasury<<std::endl;
                    return 0;
                }
                verifyFresh();
                if(stage==XiaStage::DevelopV){
                    need(player->status().updates==48960,"start from the earned Xia IV victory handoff");
                    for(unsigned x=43;x<=55;x+=2)need(player->placeHouse(x,69),"paid south-side Xia V house");
                    for(unsigned x=41;x<=55;x+=2)need(player->placeHouse(x,66),"paid north-side Xia V house");
                    need(player->placeWell(59,70)&&player->placeInspectorTower(42,71)&&*ctx().treasury==8734,
                         "paid Xia V well and inspector with exact construction debit");
                    need(!*ctx().populationTotal&&goals()[0].current==0&&goals()[1].current==0,
                         "construction alone does not seed residents or goal credit");
                    while(player->status().updates<49980)step();
                    need(*ctx().populationTotal>=30&&*ctx().treasury==8734&&goals()[0].current==0&&goals()[1].current==0&&
                         surface.pendingCampaignChoice()==AppCampaignChoice::None,
                         "live immigration fills the paid Xia V settlement without premature victory");
                    std::cout<<"Xia V N="<<player->status().updates<<" population="<<*ctx().populationTotal
                             <<" funds="<<*ctx().treasury<<" housing="<<goals()[0].current<<" silk="<<goals()[1].current<<std::endl;
                    saveAndReload(*player,std::string(filename)+".settled.emworld","--xia-settled-v");
                    return 0;
                }
                for(unsigned i=0;i<100;++i)step();
                std::cout<<"Xia V cold advance N="<<player->status().updates<<std::endl;
                return 0;
            }
            if(stage==XiaStage::HemuduIV){
                checkFourth(*world);
                Bytes pak;need(detail::readFile(root.resolve(xiaTutorials),128u<<20,pak),"read Xia package");
                const auto next=originalCampaignMissionData(pak,4,&error,&root);
                need(next&&!next->savedCitySource&&!next->mapPayload.empty()&&originalCampaignSavedCitySourceMission(pak,5)==4,
                     "V has its own map; the saved city for VI is V, not IV");
                const int funds=*ctx().treasury;
                need(player->status().updates==36720&&partner().relationship==1&&!partner().access.sell[17]&&
                     !partner().quotaUsed[17]&&!ctx().dispatchedProduction[26]&&!ctx().previousYearProduction[26]&&
                     surface.tradeRequestPrice(13)==100&&player->requestTrade(13)&&*ctx().treasury==funds-100,
                     "the uncontacted Hemudu checkpoint pays a normal envoy fee");
                bool envoy=false;
                while(player->status().updates<39168){
                    need(partner().relationship==1&&!partner().access.sell[17]&&!city().activeGoals->at(1).current,
                         "no instant agreement or premature jade permission");
                    for(const auto& [id,f]:city().figures.figures)
                        if(f.alive==1&&f.type==44&&f.emissaryPayload[0]==13)envoy=true;
                    step();
                }
                need(envoy&&!partner().relationship&&partner().access.sell[17]&&partner().access.sell[6]&&
                     !partner().quotaUsed[17]&&city().activeGoals->at(1).current==1,"Hemudu envoy opens the actual trade route");
                saveAndReload(*player,std::string(filename)+".hemudu.emworld","--xia-jade-iv");
                return 0;
            }
            const auto victory=[&]{
                const auto& goals=*city().activeGoals;
                need(goals.size()==3&&goals[0].target==500&&goals[0].current>=500&&goals[1].target==1&&
                     goals[1].current==1&&goals[2].target==400&&goals[2].current>=400&&
                     goals[2].current==ctx().previousYearProduction[26]&&!ctx().dispatchedProduction[26]&&
                     surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,"natural housing, trade and prior-year jade win");
                std::cout<<"Xia IV N="<<player->status().updates<<" housing="<<goals[0].current<<" partners="<<goals[1].current
                         <<" annual jade="<<goals[2].current<<" population="<<*ctx().populationTotal<<" funds="<<*ctx().treasury<<std::endl;
            };
            if(stage==XiaStage::WonIV){
                victory();
                need(player->proceedCampaignVictory()&&player->startNextCampaignCity(
                    uint32_t(player->status().updates*player->status().intervalMs)),"advance the actual Xia IV win");
                verifyFresh();
                saveAndReload(*player,std::string(filename)+".v.emworld","--xia-fresh-v");
                return 0;
            }
            need(player->status().updates==39168&&!partner().relationship&&partner().access.sell[17]&&
                 !partner().quotaUsed[17]&&!partner().quotaUsed[6]&&!ctx().accounting->buckets->imports&&
                 !ctx().dispatchedProduction[26]&&!ctx().previousYearProduction[26],"cold agreement has no purchases or production");
            need(player->configureCityStorageIntake(59,70,{{17,0,3200},{26,0,3200}}),
                 "allow raw jade and finished goods at the inherited warehouse");
            for(int x=44;x>=37;--x)need(player->placeRoad(x,61),"western station road");
            need(player->placeTradingStation(37,62,13)&&
                 player->configureStationTrade(37,62,17,AppTradeDirection::Import,400)&&
                 player->configureStationTrade(37,62,6,AppTradeDirection::Import,800)&&
                 player->placePotteryStall(59,68),"order Hemudu jade and rice, not Dawenkou wheat");
            for(auto [x,y]:{std::pair{61,77},{59,80},{61,61},{49,72}})
                need(player->placeBuildingByType(46,x,y),"permitted jade carver");
            need(player->setBuildingWorking(50,68,true)==true&&player->placeRoad(49,49)&&player->placeRoad(49,48)&&
                 player->placeMusicSchool(47,47)&&player->placeRoadblock(44,61),"hunter, school and roadblock");
            for(auto [x,y]:{std::pair{58,47},{59,47},{60,47},{58,48},{60,48},{58,49},{59,49},{60,49},
                    {44,64},{44,65},{45,64},{50,48},{51,48},{59,52},{60,52},{55,64},{52,64},{54,65},
                    {55,65},{46,67},{45,66},{45,68},{46,68}})
                need(player->placeGarden(x,y),"legal neighborhood gardens");
            // Xia I only offered meat. Opening the Hemudu route makes rice
            // available, but it does not rewrite the inherited mill orders.
            need(player->configureCityStorageIntake(59,53,6,2,800),"order imported rice for the inherited mill");
            need(player->setMarketFoodBounds(8,3,3),"three-food market");
            bool merchant=false,stationCart=false,stored=false,warehouseCart=false,input=false,produced=false;
            int paid=0,previousCash=*ctx().treasury,previousQuota=0;
            while(player->status().updates<48960){
                const auto n=player->status().updates;
                if(n==44064)need(player->setBuildingWorking(50,68,false)==false,"stand down south hunter");
                const int jade=partner().quotaUsed[17],rice=partner().quotaUsed[6],imports=ctx().accounting->buckets->imports;
                need(jade<=12&&rice<=12&&jade>=previousQuota&&imports==95*jade+29*rice&&
                     (paid==imports||previousCash-*ctx().treasury==imports-paid),"purchases debit exactly once within the annual quota");
                int raw=0,finished=0;
                for(const auto& [id,b]:*city().figures.buildings)if(b.alive==1){
                    if(b.storage)for(const auto& bay:*b.storage){
                        if(bay.resource==17){raw+=bay.amount;if(stationCart&&b.type==54&&bay.amount)stored=true;}
                        if(bay.resource==26)finished+=bay.amount;
                    }
                    if(b.type==46){raw+=b.industryInput;if(warehouseCart&&b.industryInput)input=true;}
                }
                for(const auto& [id,f]:city().figures.figures)if(f.alive==1){
                    if(f.type==45&&f.faction==13&&f.delivery==109)merchant=true;
                    if((f.type!=19&&f.type!=21&&f.type!=22)||f.amount<=0)continue;
                    if(f.subtype==17){
                        raw+=f.amount;
                        if(merchant&&f.type==21&&f.owner==109&&f.delivery==41)stationCart=true;
                        if(stored&&f.type==22&&f.owner==41&&f.delivery==110)warehouseCart=true;
                    }
                    if(f.subtype==26)finished+=f.amount;
                }
                if(raw+finished!=100*jade||finished!=ctx().dispatchedProduction[26]||city().activeGoals->at(2).current)
                    std::cerr<<"Xia IV first inventory difference at "<<n<<" raw "<<raw<<" finished "<<finished
                             <<" imports "<<100*jade<<" production "<<ctx().dispatchedProduction[26]<<std::endl;
                need(raw+finished==100*jade&&finished==ctx().dispatchedProduction[26]&&
                     !city().activeGoals->at(2).current,"conserve actual bills of cargo; no goal before the year closes");
                if(input&&finished>=400)produced=true;
                previousQuota=jade;previousCash=*ctx().treasury;paid=imports;
                if(n%816==0)std::cout<<"Xia IV N="<<n<<" housing="<<city().activeGoals->at(0).current
                                     <<" rice="<<rice<<" jade="<<jade<<" finished="<<finished<<std::endl;
                step();
            }
            need(produced&&previousQuota==12&&paid==1488,"actual station, warehouse, workshop and both paid quotas");
            victory();
            saveAndReload(*player,std::string(filename)+".won.emworld","--xia-won-iv");
            return 0;
        }
        if(stage==XiaStage::FoodIV||stage==XiaStage::PausedFoodIV){
            need(view&&view->package==xiaTutorials&&view->mission==3&&world->opening&&world->opening->mission==0,
                 "market test uses the earned Xia IV settlement");
            checkFourth(*world);
            constexpr size_t market=8,food=9,hemp=10,pottery=11,second=12,mill=14;
            const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
            const auto link=[&](size_t id) -> const OriginalFigureBuildingLink& {return city().figures.buildings->at(id);};
            const auto stock=[&](unsigned resource){
                unsigned total=0;
                for(const auto& b:*link(market).marketStorage)if(b.resource==resource)total+=b.amount;
                return total;
            };
            const auto millFood=[&](){
                unsigned total=0;for(const auto& b:*link(mill).storage)total+=b.amount;
                return total;
            };
            const auto buyer=[&](size_t owner,size_t target){
                for(const auto& [id,f]:city().figures.figures)
                    if(f.alive==1&&f.type==24&&f.owner==int(owner)&&f.delivery==int(target))return true;
                return false;
            };
            need(link(market).type==59&&link(food).type==66&&link(hemp).type==67&&link(mill).type==53&&
                 stock(28)>400&&stock(19)&&millFood()&&!buyer(food,mill),"stocked Xia market before fresh procurement");
            if(stage==XiaStage::FoodIV){
                need(player->placePotteryStall(59,68)&&player->marketFoodBuying(market)==true,"open the neighboring pottery shop");
                const auto stageEnabled=surface.marketEntertainment(market);
                const auto held=stock(19);
                need(stageEnabled&&!surface.marketEntertainment(food)&&!surface.marketBuying(market,0)&&
                     !surface.marketBuying(market,29)&&surface.marketBuying(market,25)==true&&
                     surface.setMarketBuying(market,19,false)&&surface.marketBuying(market,19)==false&&
                     surface.setMarketEntertainment(market,!*stageEnabled)&&surface.marketEntertainment(market)==!*stageEnabled&&
                     surface.marketBuying(market,25)==true&&player->marketFoodBuying(market)==true&&stock(19)==held&&
                     surface.setMarketEntertainment(market,*stageEnabled)&&surface.setMarketBuying(market,19,true)&&
                     surface.marketBuying(market,19)==true&&stock(19)==held,"independent market orders and entertainment");
                const auto revision=surface.worldRevision();
                const auto& policies=city().figures.goods->policies;
                const auto policy=*link(market).storagePolicy;
                auto modes=policies.at(policy).accept;
                const auto foodStock=stock(28),hempStock=stock(19);
                const int funds=*city().buildingContext->treasury;
                need(!player->marketFoodBuying(food)&&!player->setMarketFoodBuying(mill,false)&&
                     !player->setMarketFoodBuying(0,false),"reject non-market, child and empty targets");
                surface.setCityPublicationProbe([](const char*){throw std::runtime_error("abort market toggle");});
                need(!player->setMarketFoodBuying(market,false)&&player->marketFoodBuying(market)==true&&
                     surface.worldRevision()==revision,"failed publication leaves food buying intact");
                surface.setCityPublicationProbe({});
                modes[28]=1;
                need(player->setMarketFoodBuying(market,false)&&player->setMarketFoodBuying(market,false)&&
                     player->marketFoodBuying(market)==false&&surface.worldRevision()==revision+1&&
                     city().figures.goods->policies.at(policy).accept==modes&&stock(28)==foodStock&&stock(19)==hempStock&&
                     *city().buildingContext->treasury==funds&&link(food).workers==4&&link(hemp).workers==4,
                     "pause only future food purchases, with neither a second write nor a debit");
                need(player->placeFoodStall(61,68)&&player->marketFoodBuying(market)==false,
                     "a second food shop inherits the same commodity switch");
                saveAndReload(*player,std::string(filename)+".food-paused.emworld","--xia-food-paused");
                return 0;
            }
            need(player->marketFoodBuying(market)==false&&link(second).type==66&&link(pottery).type==65,
                 "the market is still paused after a fresh process opens it");
            bool sold=false,otherBuyer=false;
            const auto initial=millFood();
            for(unsigned i=0;i<918;++i){
                const auto oldFood=stock(28);const auto oldHome=link(27).houseGoods->at(0);
                stepCampaign(*player);
                sold|=stock(28)<oldFood&&link(27).houseGoods->at(0)>oldHome;
                otherBuyer|=buyer(pottery,41);
                need(!buyer(food,mill)&&!buyer(second,mill)&&millFood()==initial&&stock(28)<=oldFood&&
                     link(food).laborDisabled==0&&link(second).laborDisabled==0,"both food shops wait while peddlers continue");
            }
            need(sold&&otherBuyer&&stock(25)&&stock(28)<400&&link(food).workers&&link(second).workers&&
                 player->setMarketFoodBuying(market,true)&&player->marketFoodBuying(market)==true,
                 "food sold to an occupied home and pottery replenished before buying resumes");
            std::cout<<"Xia IV food buying resumes N="<<player->status().updates<<" food="<<stock(28)
                     <<" pottery="<<stock(25)<<" mill="<<millFood()<<std::endl;
            bool firstBuyer=false,secondBuyer=false,pickedUp=false;
            for(unsigned i=0;i<1600;++i){
                const auto oldFood=stock(28);
                stepCampaign(*player);
                firstBuyer|=buyer(food,mill);secondBuyer|=buyer(second,mill);
                pickedUp|=firstBuyer&&secondBuyer&&millFood()<initial;
                if(pickedUp&&stock(28)>oldFood){
                    std::cout<<"Xia IV food arrival N="<<player->status().updates<<" food="<<oldFood<<"->"<<stock(28)
                             <<" mill="<<millFood()<<std::endl;
                    return 0;
                }
            }
            throw std::runtime_error("no actual food receipt after resuming the market");
        }
        if(stage==XiaStage::TradeIV){
            need(view&&view->package==xiaTutorials&&view->mission==3&&world->opening&&world->opening->mission==0,
                 "cold Xia IV retains the earned city origin");
            constexpr unsigned partner=3;
            const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
            const auto foreign=[&]() -> const OriginalBuildingUpdateContext::Trade::Partner& {
                return city().buildingContext->trade->partners[partner];
            };
            need(!foreign().relationship&&foreign().access.sell[7]&&!foreign().access.sell[17]&&
                 city().activeGoals->at(1).current==1,"cold Xia IV preserves its first trade agreement");
            for(int x=44;x>=41;--x)need(player->placeRoad(x,61),"west trade road");
            need(player->placeTradingStation(41,62,partner)&&
                 player->configureStationTrade(41,62,7,AppTradeDirection::Import,800)&&
                 !player->configureStationTrade(41,62,17,AppTradeDirection::Import,400)&&
                 player->placePotteryStall(59,68),"the short route offers wheat but cannot supply jade");
            const auto stock=[&](){
                unsigned total=0;
                for(const auto& [id,b]:*city().figures.buildings)if(b.type==58&&b.traderFaction==partner&&b.storage)
                    for(const auto& bay:*b.storage)if(bay.resource==7)total+=bay.amount;
                return total;
            };
            need(!stock()&&!foreign().quotaUsed[7],"no starting wheat or purchases at the new station");
            bool sawTrader=false;
            for(unsigned i=0;i<8*816;++i){
                for(const auto& [id,f]:city().figures.figures)
                    if(f.alive==1&&f.type==45&&f.faction==partner)sawTrader=true;
                const auto balance=*city().buildingContext->treasury;
                const auto imports=city().buildingContext->accounting->buckets->imports;
                stepCampaign(*player);
                if(!foreign().quotaUsed[7])continue;
                const auto cost=city().buildingContext->accounting->buckets->imports-imports;
                need(sawTrader&&foreign().quotaUsed[7]==1&&stock()==100&&cost>0&&
                     balance-*city().buildingContext->treasury==cost&&city().activeGoals->at(1).current==1&&
                     !city().activeGoals->at(2).current,"one caravan load charged and credited without jade production");
                std::cout<<"Xia IV wheat receipt N="<<player->status().updates<<" amount="<<stock()<<" price="<<cost<<std::endl;
                return 0;
            }
            throw std::runtime_error("no Xia IV trade receipt within eight months");
        }
        if(stage==XiaStage::DevelopIV||stage==XiaStage::HemuduIV){
            need(view&&view->package==xiaTutorials&&view->mission==3&&world->opening&&world->opening->mission==0,
                 "cold Xia IV retains the earned city origin");
            checkFourth(*world);
            constexpr unsigned partner=3;
            const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
            const auto foreign=[&]() -> const OriginalBuildingUpdateContext::Trade::Partner& {
                return city().buildingContext->trade->partners[partner];
            };
            const auto events=*city().scenarioMessages;
            const auto& event=events.records[2];
            need(events.count==4&&event[2]==22&&event[96]==20&&event[3]==10&&detail::i16(event.data()+20)==0&&
                 detail::i16(event.data()+28)==partner&&!detail::u32(event.data()+40)&&foreign().enabled==1&&
                 foreign().blocked==4&&foreign().relationship==1&&!surface.tradeRequestPrice(partner)&&
                 !player->requestTrade(partner),"Xia IV embargo prevents premature trade");
            // The first contact is due in May. Older June starts handle
            // an already due event on their first monthly rollover.
            const auto& hemudu=events.records[3];
            const int firstMonth=*city().buildingContext->month;
            need((firstMonth==1||firstMonth==6)&&hemudu[3]==5&&detail::i16(hemudu.data()+28)==13,
                 "earned Xia IV start and authored Hemudu month");
            if(firstMonth==1){
                for(auto [x,y]:{std::pair{47,53},{47,57},{50,68}})
                    need(player->setBuildingWorking(x,y,false)==false,"rest the hunting lodges in January");
            }
            const int toContact=std::max(1,int(hemudu[3])-firstMonth);
            for(int i=0;i<toContact*816-1;++i)stepCampaign(*player);
            need(foreign().blocked==4&&!surface.tradeRequestPrice(partner)&&!surface.tradeRequestPrice(13),
                 "no early diplomatic contact before rollover");
            stepCampaign(*player);
            const auto& after=*city().scenarioMessages;
            const auto& distant=city().buildingContext->trade->partners[13];
            const int before=*city().buildingContext->treasury;
            need(after.records[0]==events.records[0]&&after.records[1]==events.records[1]&&after.records[2]==events.records[2]&&
                 detail::u32(after.records[3].data()+40)==4&&distant.blocked==0&&distant.enabled==1&&
                 distant.relationship==1&&!distant.access.sell[17]&&city().process.diplomacyShortRoutes->at(13)==3&&
                 surface.emissaryFee(13)==100&&surface.tradeRequestPrice(13)==100&&
                 *city().buildingContext->treasury==before&&foreign().blocked==4&&city().activeGoals->at(1).current==0,
                 "Hemudu contact permits a paid request but does not spend or establish a treaty by itself");
            const int toOctober=int(event[3])-int(*city().buildingContext->month);
            need(toOctober==3||toOctober==5,"contact in July or May precedes October");
            for(int i=0;i<toOctober*816-1;++i)stepCampaign(*player);
            need(foreign().blocked==4&&!surface.tradeRequestPrice(partner),"the October embargo is still in force in September");
            stepCampaign(*player);
            need(detail::u32(city().scenarioMessages->records[2].data()+40)==4&&foreign().blocked==0&&foreign().enabled==1&&
                 foreign().relationship==1&&!foreign().access.sell[7]&&surface.tradeRequestPrice(partner)==100&&
                 !surface.tradeRequestPrice(1)&&!surface.tradeRequestPrice(2)&&city().activeGoals->at(1).current==0,
                 "only the due short route now admits a request");
            std::cout<<"Xia IV first diplomatic contact N="<<player->status().updates<<std::endl;
            if(stage==XiaStage::HemuduIV){
                need(player->status().updates==36720,"natural Xia IV reaches the pre-dispatch checkpoint");
                saveAndReload(*player,std::string(filename)+".contact.emworld","--xia-hemudu-iv");
                return 0;
            }
            const int funds=*city().buildingContext->treasury;
            need(surface.payHomage(partner,500)&&surface.payHomage(partner,500)&&player->requestTrade(partner)&&
                 *city().buildingContext->treasury==funds-1100&&
                 foreign().relationship==1,"tribute and dispatch fee are paid before any agreement");
            for(unsigned i=0;i<6*816&&foreign().relationship;++i)stepCampaign(*player);
            need(!foreign().relationship&&foreign().access.sell[7]&&!foreign().access.sell[17],
                 "ordinary trade reply unlocks wheat, not jade");
            std::cout<<"Xia IV trade agreement N="<<player->status().updates<<std::endl;
            saveAndReload(*player,std::string(filename)+".agreement.emworld","--xia-trade-iv");
            return 0;
        }
        if(stage==XiaStage::CarriedIV){
            need(view&&view->package==xiaTutorials&&view->mission==3&&world->opening&&world->opening->mission==0,
                 "cold Xia IV retains the earned city origin");
            const auto restored=player->appWorld(error);need(bool(restored),error.c_str());
            checkXiaCarry(*world,*restored,3);checkFourth(*restored);
            for(unsigned n=0;n<100;++n)stepCampaign(*player);
            std::cout<<"Xia IV cold restart: 100/100 updates"<<std::endl;
            return 0;
        }
        if(stage==XiaStage::WonIII){
            const auto& won=*surface.cityPlaybackState();
            need(view&&view->package==xiaTutorials&&view->mission==2&&won.goalCompletionObserved&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&won.activeGoals&&won.activeGoals->size()==2&&
                 surface.missionConstructionRefusal(56)==R::Mission&&surface.missionConstructionRefusal(58)==R::Mission,
                 "Xia III wins before trade unlocks");
            const auto& g=*won.activeGoals;
            need(g[0].kind==OriginalScenarioGoal::Kind::Housing&&g[0].selector==7&&g[0].target==400&&g[0].current>=400&&
                 g[1].kind==OriginalScenarioGoal::Homage&&g[1].target==2&&g[1].current>=2,"Xia III original victory conditions");
            const auto n=player->status().updates;
            std::cout<<"Xia III victory N="<<n<<" housing="<<g[0].current<<"/400 hero="<<g[1].current
                     <<"/2 population="<<*won.buildingContext->populationTotal<<std::endl;
            need(player->proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity&&
                 player->startNextCampaignCity(uint32_t(n*player->status().intervalMs)),"enter Xia IV");
            const auto moved=player->appWorld(error);need(bool(moved),error.c_str());
            checkXiaCarry(*world,*moved,3);checkFourth(*moved);
            saveAndReload(*player,std::string(filename)+".iv.emworld","--xia-iv-carried");
            return 0;
        }
        if(stage==XiaStage::CarriedIII||stage==XiaStage::DevelopIII){
            need(view&&view->package==xiaTutorials&&view->mission==2&&world->opening&&world->opening->mission==0,
                 "cold Xia III keeps the earned Xia I origin");
            const auto restored=player->appWorld(error);need(bool(restored),error.c_str());
            checkXiaCarry(*world,*restored,2);checkThird(*restored);
            if(stage==XiaStage::DevelopIII){
                developXiaIII(surface,*player);
                saveAndReload(*player,std::string(filename)+".iii-won.emworld","--xia-iii-won");
                return 0;
            }
            for(unsigned n=0;n<100;++n)stepCampaign(*player);
            std::cout<<"Xia III cold restart: 100/100 updates"<<std::endl;
            return 0;
        }
        if(stage==XiaStage::WonII){
            const auto& won=*surface.cityPlaybackState();
            need(view&&view->package==xiaTutorials&&view->mission==1&&won.goalCompletionObserved&&
                 surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&won.activeGoals&&won.activeGoals->size()==1&&
                 surface.missionConstructionRefusal(43)==R::Mission&&surface.missionConstructionRefusal(127)==R::Mission,
                 "Xia II victory survives restart before entering the third tutorial");
            const auto goal=won.activeGoals->front();
            need(goal.kind==OriginalScenarioGoal::Kind::Housing&&goal.selector==6&&goal.target==250&&goal.current>=goal.target,
                 "Xia II meets the original 250-resident goal at level six or above");
            const auto n=player->status().updates;
            std::cout<<"Xia II victory N="<<n<<" housing="<<goal.current<<'/'<<goal.target
                     <<" population="<<*won.buildingContext->populationTotal<<std::endl;
            need(player->proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
                 "Xia II can proceed to Xia III");
            need(player->startNextCampaignCity(uint32_t(n*player->status().intervalMs)),"enter Xia III");
            const auto moved=player->appWorld(error);need(bool(moved),error.c_str());
            checkXiaCarry(*world,*moved,2);checkThird(*moved);
            saveAndReload(*player,std::string(filename)+".iii.emworld","--xia-iii-carried");
            return 0;
        }
        if(stage==XiaStage::Carried||stage==XiaStage::Millet){
            const auto restored=player->appWorld(error);need(bool(restored),error.c_str());
            checkXiaCarry(*world,*restored,1);
            need(view&&view->mission==1&&restored->opening->mission==0&&restored->world.city.buildingContext->populationTotal.value_or(0)>=150&&
                surface.missionConstructionRefusal(115)==R::None&&surface.missionConstructionRefusal(60)==R::Mission,
                "fresh Xia II process keeps occupied housing and applies the current construction list");
            if(stage==XiaStage::Millet){
                xiaMillet(surface,*player);
                while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player->status().updates<24480)
                    stepCampaign(*player);
                need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,"earned Xia II victory after mixed meals");
                saveAndReload(*player,std::string(filename)+".ii-won.emworld","--xia-ii-won");
                return 0;
            }
            for(unsigned n=0;n<100;++n)stepCampaign(*player);
            checkXiaFarmRoads(root,*world);
            std::cout<<"Xia II earned-city checkpoint reopened; 100/100 updates\n";
            return 0;
        }
        need(view&&view->package==xiaTutorials&&view->mission==0,"fresh process resumes Xia mission zero");
        checkOpeningPolicy();
        if(stage==XiaStage::Growing){
            need(player->status().updates==xiaCheckpointUpdate&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
                 "fresh process resumes the growing Xia settlement before victory");
            // Roadside shrines improve the housing near the hunters and mill;
            // ornamental gardens are unavailable until the next tutorial.
            need(player->placeAncestralShrine(52,52)&&player->placeAncestralShrine(54,52)&&
                 player->placeAncestralShrine(47,59),"build Xia neighborhood shrines");
            while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player->status().updates<19584)
                stepCampaign(*player);
        }
        const auto& won=*surface.cityPlaybackState();
        need(won.goalCompletionObserved&&won.activeGoals&&won.activeGoals->size()==1,"Xia mission zero completes the original goal");
        const auto goal=won.activeGoals->front();
        need(goal.kind==OriginalScenarioGoal::Kind::Housing&&goal.selector==5&&goal.target==150&&goal.current>=goal.target,
            "Xia houses reach the required level and population");
        const unsigned victoryUpdate=player->status().updates;
        need(victoryUpdate>xiaCheckpointUpdate&&surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,
             "Xia settlement earned victory and has not already proceeded");
        if(stage==XiaStage::Growing){
            saveAndReload(*player,std::string(filename)+".won.emworld","--non-qin-playthrough-won");
            return 0;
        }
        need(player->proceedCampaignVictory(),"proceed from reloaded Xia victory");
        need(surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,"Xia offers entry into its next city");
        const bool entered=player->startNextCampaignCity(uint32_t(victoryUpdate*player->status().intervalMs));
        need(entered,surface.cityPlaybackError().c_str());
        const auto next=surface.campaignCityView();
        need(next&&next->package==xiaTutorials&&next->mission==1,"Xia mission one is active");
        need(surface.missionConstructionRefusal(115)==R::None&&
             surface.missionConstructionRefusal(196)==R::None&&
             surface.missionConstructionRefusal(60)==R::Mission,
             "earned Xia 2 entry unlocks gardens and millet, but not the grand market");
        const auto moved=player->appWorld(error);need(bool(moved),error.c_str());
        checkXiaCarry(*world,*moved,1);
        saveAndReload(*player,std::string(filename)+".carried.emworld","--non-qin-playthrough-carried");
        const auto transitionUpdate=player->status().updates;
        for(unsigned n=0;n<100;++n)stepCampaign(*player);
        std::cout<<"XIA PLAYTHROUGH 1/1 checkpoint N="<<xiaCheckpointUpdate<<" victory N="<<victoryUpdate
            <<" housing "<<goal.current<<'/'<<goal.target<<" mission 1 updates "<<player->status().updates-transitionUpdate<<"/100 player permissions enabled; victory reloaded\n";
        return 0;
    }
    Bytes pak;need(detail::readFile(root.resolve(xiaTutorials),128u<<20,pak),"read Xia campaign package");
    const auto mission=originalCampaignMission(pak,0,&error,&root);need(bool(mission),error.c_str());
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    const OriginalMapSource source{OriginalMapSourceKind::PakCity,xiaTutorials,xiaTutorials,mission->mapPart,0};
    auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);need(bool(player),error.c_str());
    need(player->status().updates==0&&surface.cityPlaybackState()->buildings.empty(),"cold-start the empty Xia city");
    checkOpeningPolicy();
    need(player->placeRoad(62,102)&&player->placeRoad(49,50),"extend the authored Xia roads");
    for(uint16_t y=63;y<=71;++y)need(player->placeRoad(49,y),"build the farm and residential road");
    for(uint16_t x=59;x<=62;++x)need(player->placeRoad(x,66),"connect the Xia market aisle to the main road");
    need(player->placeWell(50,49)&&player->placeWell(53,63)&&player->placeWell(47,62),"build Xia wells");
    need(player->placeInspectorTower(50,63)&&player->placeInspectorTower(47,51),"build Xia inspector towers");
    need(player->placeAncestralShrine(47,55)&&player->placeAncestralShrine(59,58),"build Xia ancestral shrines");
    need(player->placeMarket(59,63)&&player->placeFoodStall(59,63)&&player->placeMill(59,53),"build the Xia food market and mill");
    {
        const auto& city=*surface.cityPlaybackState();
        const auto& links=*city.figures.buildings;
        const auto mill=std::find_if(links.begin(),links.end(),[](const auto& e){return e.second.type==53;});
        need(mill!=links.end()&&mill->second.storagePolicy,"new Xia I mill has storage orders");
        const auto& policy=city.figures.goods->policies.at(*mill->second.storagePolicy);
        for(unsigned r=1;r<=9;++r)
            need(policy.limit[r]==3200&&policy.accept[r]==(r==4?2:1),"Xia I mill matches the original meat-only order");
        need(!player->configureCityStorageIntake(59,53,5,2,800),"cannot order millet before Xia II");
    }
    need(surface.placeBuildingByType(33,47,53)&&surface.placeBuildingByType(33,47,57)&&
        surface.placeBuildingByType(33,50,68),"build Xia hunter tents");
    const std::pair<uint16_t,uint16_t> houses[]={{47,47},{47,49},{50,52},{50,54},{50,56},{50,58},{50,60},
        {52,60},{54,60},{56,60},{56,58},{56,56},{56,54},{56,52},{47,64},{47,66},{50,65},{56,64},{56,66}};
    for(const auto& [x,y]:houses)need(player->placeHouse(x,y),"build a Xia house");
    while(player->status().updates<xiaCheckpointUpdate)stepCampaign(*player);
    const auto& city=*surface.cityPlaybackState();
    need(city.buildingContext&&city.buildingContext->populationTotal.value_or(0)>0&&!city.goalCompletionObserved,
        "the Xia checkpoint contains a growing city before victory");
    // This layout loses the disconnected plot at (47,47) before the
    // first move-in. Removing it must not suppress later tier changes
    // on the occupied plots or remove the markers on the remaining ones.
    const auto snapshot=player->appWorld(error);need(bool(snapshot),error.c_str());
    const auto& scene=snapshot->world.scene;
    unsigned vacant=0,occupied=0,removed=0;
    for(const auto& [slot,entry]:city.buildings){
        const auto& b=entry.state;
        if(!originalBuildingIsHouse(b.building.type))continue;
        const auto selected=scene.selections.find(slot);
        if(b.inputs.alive!=1&&b.inputs.alive!=3){
            need(selected==scene.selections.end(),"removed house retained a map placement");
            ++removed;continue;
        }
        need(selected!=scene.selections.end()&&selected->second.footprint.type==b.building.type,
            "live house missing or stale after another plot was removed");
        const auto id=selected->second.binding.physicalId;
        const auto cell=*city.buildingContext->cropBase+(b.building.y+1)*228+b.building.x;
        need((scene.shown.surface.image.at(cell)&0x3fffu)+201==id,"house tile disagrees with placement");
        if(b.inputs.residents>0){
            need(id==1509||id==1510,"first occupants still shown as a vacant plot");
            ++occupied;
        }else{
            need(id==1508,"unoccupied plot lost its marker");
            ++vacant;
        }
    }
    need(removed&&vacant&&occupied,"Xia I must exercise all three plot states");
    // A demolished plot leaves a single reusable slot. A market can use
    // that slot for its parent and allocate each stall independently.
    const auto next=originalBuildingNextSlot(*city.buildingContext);
    need(next&&next->second,"abandoned Xia plot available for reuse");
    AppMapSurface trial(root);trial.enforcePlayerMissionConstruction();
    AppCitySessionState trialSession;trialSession.crtRandom=1;
    auto branch=AppCityPlayback::fromAppWorld(trial,*snapshot,0,&trialSession,error);
    need(bool(branch),error.c_str());
    bool built=false;
    for(uint16_t y=74;y<=85&&!built;++y)for(uint16_t x=42;x<65&&!built;++x){
        const auto& c=*trial.cityPlaybackState()->buildingContext;
        bool empty=true;
        for(unsigned dy=0;dy<4;++dy)for(unsigned dx=0;dx<7;++dx)
            if(c.terrain->at(*c.cropBase+(y+dy)*228+x+dx)!=0x80)empty=false;
        if(!empty)continue;
        for(uint16_t n=0;n<4;++n)need(branch->placeRoad(x+3,y+n),"street for the replacement market");
        const auto cash=*trial.cityPlaybackState()->buildingContext->treasury;
        need(branch->placeMarket(x,y,1)&&branch->placeFoodStall(x,y),"market after demolition");
        const auto& result=*trial.cityPlaybackState()->buildingContext;
        const auto& market=result.buildings->at(next->first);
        const auto stall=market.imageInputs->marketStalls.at(0);
        need(market.type==59&&stall!=next->first+1&&result.buildings->at(stall).type==66&&
             result.buildingInputs->at(stall).parentSlot==next->first&&cash-*result.treasury==56,
             "nonconsecutive stall ownership and cost");
        const auto saved=branch->appWorld(error);need(bool(saved),error.c_str());
        auto reopened=AppCityPlayback::fromAppWorld(trial,*saved,0,&trialSession,error);
        need(bool(reopened),error.c_str());stepCampaign(*reopened);
        built=true;
    }
    need(built,"find a clear site for the replacement market");
    saveAndReload(*player,filename,"--non-qin-playthrough-child");
    return 0;
}

constexpr char shangDynasty[]="Campaigns/2 Shang Dynasty.pak";
constexpr unsigned shangCheckpointUpdate=2448;
constexpr unsigned shangFarmExpansionUpdate=4896;
constexpr unsigned shangUpdatesPerYear=9792;
constexpr unsigned shangVictoryDeadline=4*shangUpdatesPerYear;

void needShangPlacement(bool placed,const char* building,uint16_t x,uint16_t y){
    if(!placed)throw std::runtime_error(std::string("Shang placement ")+building+" at "+std::to_string(x)+","+std::to_string(y));
}

void buildShangCity(game_lab::AppCityPlayback& player){
    const auto place=needShangPlacement;
    const auto road=[&](uint16_t x,uint16_t y){place(player.placeRoad(x,y),"road",x,y);};
    for(uint16_t y=70;y<=75;++y){road(22,y);road(44,y);}
    for(uint16_t x=23;x<44;++x)road(x,75);
    for(uint16_t y=68;y>=65;--y)road(48,y);
    road(55,69);road(56,69);

    // Housing and services share the southern loop and the authored road.
    // The clay and pottery district sits east of the residential blocks.
    const struct {uint16_t type,x,y;const char* name;} buildings[]{
        {124,20,67,"inspector"},{214,22,67,"shrine"},{72,24,67,"well"},
        {72,20,70,"well"},{124,42,70,"inspector"},{214,42,73,"shrine"},
        {72,23,73,"well"},{124,52,67,"inspector"},
        {33,16,67,"hunter"},{33,18,67,"hunter"},{33,17,70,"hunter"},
        {53,45,70,"mill"},{54,50,70,"warehouse"},{35,53,70,"clay pit"},
        {43,55,70,"kiln"},{43,54,67,"kiln"},
        {193,23,76,"food farm"},{192,32,76,"hemp farm"},{192,40,76,"hemp farm"},
        {122,20,62,"garden"},{122,32,62,"garden"},{122,37,62,"garden"},
    };
    for(const auto& [type,x,y,name]:buildings)place(player.placeBuildingByType(type,x,y),name,x,y);
    place(player.placeMarket(45,65,1),"market",45,65);
    place(player.placeFoodStall(45,65),"food stall",45,65);
    place(player.placeLinenStall(50,65),"hemp stall",50,65);
    place(player.placePotteryStall(50,67),"pottery stall",50,67);
    for(uint16_t x=26;x<=42;x+=2)place(player.placeHouse(x,67),"house",x,67);
    for(uint16_t x=23;x<=39;x+=2)place(player.placeHouse(x,70),"house",x,70);
    for(uint16_t x=25;x<=39;x+=2)place(player.placeHouse(x,73),"house",x,73);
    for(uint16_t x=23;x<=43;++x)place(player.placeGarden(x,72),"garden",x,72);
    for(uint16_t x=26;x<=30;++x)for(uint16_t y=76;y<=78;++y)
        place(player.placeMilletField(x,y),"millet field",x,y);
    for(uint16_t x=33;x<=43;++x)for(uint16_t y=76;y<=78;++y){
        if((y<=77&&(x==33||x==40||x==41)))continue;
        place(player.placeHempField(x,y),"hemp field",x,y);
    }
}

void expandShangFarms(game_lab::AppCityPlayback& player){
    for(uint16_t y=64;y>=59;--y)needShangPlacement(player.placeRoad(48,y),"farm road",48,y);
    needShangPlacement(player.placeFoodFarm(49,59),"food farm",49,59);
    needShangPlacement(player.placeFoodFarm(45,60),"food farm",45,60);
    for(uint16_t x=44;x<=47;++x)for(uint16_t y:{59,63})
        needShangPlacement(player.placeMilletField(x,y),"millet field",x,y);
    for(uint16_t y=60;y<=62;++y)needShangPlacement(player.placeMilletField(44,y),"millet field",44,y);
    for(uint16_t x:{44,45,47,49,50,51})needShangPlacement(player.placeMilletField(x,58),"millet field",x,58);
    for(uint16_t y=59;y<=62;++y)for(uint16_t x=52;x<=55;++x)
        needShangPlacement(player.placeMilletField(x,y),"millet field",x,y);
}

void addShangHousingServices(game_lab::AppCityPlayback& player){
    // Attractive Cottages need herbalist and music service to reach
    // Spacious Dwellings. Serve both ends of the residential road.
    needShangPlacement(player.placeMusicSchool(20,73),"music school",20,73);
    needShangPlacement(player.placeHerbalist(20,75),"herbalist",20,75);
    needShangPlacement(player.placeMusicSchool(45,76),"music school",45,76);
    needShangPlacement(player.placeHerbalist(50,73),"herbalist",50,73);
}

void expandShangPottery(game_lab::AppCityPlayback& player){
    for(uint16_t x=45;x<=55;++x)needShangPlacement(player.placeRoad(x,75),"industry road",x,75);
    needShangPlacement(player.placeInspectorTower(52,73),"industry inspector",52,73);
    needShangPlacement(player.placeClayPit(54,73),"clay pit",54,73);
    for(uint16_t x:{47,49})needShangPlacement(player.placeKiln(x,76),"kiln",x,76);
}

bool shangMillCanBlendFood(const game_lab::AppMapSurface& surface){
    const auto& buildings=*surface.cityPlaybackState()->figures.buildings;
    const auto mill=std::find_if(buildings.begin(),buildings.end(),[](const auto& entry){return entry.second.type==53;});
    need(mill!=buildings.end()&&mill->second.storage.has_value(),"Shang mill remains available");
    unsigned meat=0,millet=0;
    for(const auto& bay:*mill->second.storage){
        if(bay.resource==4)meat+=bay.amount;
        if(bay.resource==5)millet+=bay.amount;
    }
    return meat>=200&&millet>=200;
}

int shangNaturalPlaythrough(const char* executable,const char* filename,bool reload){
    using namespace game_lab;
    using Kind=OriginalScenarioGoal::Kind;
    const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!directory||!*directory){std::cout<<"{\"skipped\":true}\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(directory);
    AppMapSurface surface(root,std::make_shared<SG3SpriteCache>());
    AppCitySessionState session;
    session.crtRandom=1;
    std::string error;
    const auto goals=[&](Kind first,int firstSelector,int firstTarget,Kind second,int secondSelector,int secondTarget){
        const auto* city=surface.cityPlaybackState();
        need(city&&city->activeGoals&&city->activeGoals->size()==2,"Shang authored goal count");
        const auto& a=city->activeGoals->at(0);
        const auto& b=city->activeGoals->at(1);
        need(a.kind==first&&a.selector==firstSelector&&a.target==firstTarget&&
             b.kind==second&&b.selector==secondSelector&&b.target==secondTarget,"Shang authored goal identities and targets");
        return *city->activeGoals;
    };
    const auto cityIs=[&](unsigned mission){
        const auto view=surface.campaignCityView();
        need(view&&view->package==shangDynasty&&view->mission==mission,"active Shang campaign and mission");
    };
    if(reload){
        const auto bytes=readOriginalWorldCheckpointFile(filename,directory,error);need(bool(bytes),error.c_str());
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
        auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
        cityIs(0);
        need(player->status().updates==shangCheckpointUpdate&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
            "fresh process resumes the growing Shang city before victory");
        const auto restoredGoals=goals(Kind::Housing,7,600,Kind::YearlyProduction,25,1200);
        need(restoredGoals[1].current==0,"Shang reload precedes the first annual pottery settlement");
        int yearlyPottery=0;
        bool foodStallWorking=true;
        while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player->status().updates<shangVictoryDeadline){
            stepCampaign(*player,"Shang mission 0");
            const unsigned updates=player->status().updates;
            if(updates==shangFarmExpansionUpdate)expandShangFarms(*player);
            if(updates==shangUpdatesPerYear){
                expandShangPottery(*player);
                addShangHousingServices(*player);
            }
            // At the second and later millet harvests, let the mill collect
            // two cartloads of each food before reopening the food stall.
            // Keep ordinary food service through the rest of the year.
            if(updates>=shangUpdatesPerYear&&updates%204==0&&surface.pendingCampaignChoice()==AppCampaignChoice::None){
                const unsigned season=updates%shangUpdatesPerYear;
                const bool blending=season>=6528||(updates>=2*shangUpdatesPerYear&&season<1632);
                const bool ready=!blending||shangMillCanBlendFood(surface);
                if(ready!=foodStallWorking){
                    need(player->setBuildingWorking(45,65,ready)==ready,"Shang player sets the food stall's working state");
                    foodStallWorking=ready;
                }
            }
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            yearlyPottery=std::max(yearlyPottery,c.previousYearProduction[25]);
            if(updates%2448==0){
                std::cout<<"Shang N="<<updates<<" population "<<c.populationTotal.value_or(0)
                    <<" goals ";
                for(const auto& g:*surface.cityPlaybackState()->activeGoals)std::cout<<g.current<<'/'<<g.target<<' ';
                std::cout<<std::endl;
            }
        }
        need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,"Shang mission 0 reaches natural victory");
        const auto won=goals(Kind::Housing,7,600,Kind::YearlyProduction,25,1200);
        for(const auto& goal:won)need(goal.current>=goal.target,"Shang victory meets every authored goal");
        int qualifyingResidents=0;
        for(const auto& [slot,building]:surface.cityPlaybackState()->buildings){
            const auto& state=building.state;
            if(state.building.type>=won[0].selector&&state.building.type<=10&&state.inputs.houseInUse&&
               (state.inputs.alive==1||state.inputs.alive==3))qualifyingResidents+=state.inputs.residents;
        }
        need(won[0].current==qualifyingResidents&&won[1].current==yearlyPottery,
            "Shang victory agrees with live households and settled annual pottery output");
        const unsigned victoryUpdate=player->status().updates;
        need(player->proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
            "Proceed offers entry into Shang mission 1");
        const bool entered=player->startNextCampaignCity(uint32_t(victoryUpdate*player->status().intervalMs));
        need(entered,surface.cityPlaybackError().c_str());
        cityIs(1);
        goals(Kind::TradingPartners,0,4,Kind::YearlyProfit,0,1200);
        const auto transitionUpdate=player->status().updates;
        for(unsigned n=0;n<100;++n)stepCampaign(*player,"Shang mission 1");
        std::cout<<"SHANG NATURAL PLAYTHROUGH 1/1 checkpoint N="<<shangCheckpointUpdate<<" victory N="<<victoryUpdate
            <<" spacious housing "<<won[0].current<<'/'<<won[0].target
            <<" yearly pottery "<<won[1].current<<'/'<<won[1].target
            <<" mission 1 updates "<<player->status().updates-transitionUpdate<<"/100\n";
        return 0;
    }

    Bytes pak;need(detail::readFile(root.resolve(shangDynasty),128u<<20,pak),"read Shang campaign package");
    const auto mission=originalCampaignMission(pak,0,&error,&root);need(bool(mission),error.c_str());
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    const OriginalMapSource source{OriginalMapSourceKind::PakCity,shangDynasty,shangDynasty,mission->mapPart,0};
    auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);need(bool(player),error.c_str());
    cityIs(0);
    const auto authored=goals(Kind::Housing,7,600,Kind::YearlyProduction,25,1200);
    need(player->status().updates==0&&authored[0].current==0&&authored[1].current==0,"cold-start the Shang goals at zero");
    buildShangCity(*player);
    while(player->status().updates<shangCheckpointUpdate)stepCampaign(*player,"Shang mission 0");
    const auto& city=*surface.cityPlaybackState();
    need(city.buildingContext&&city.buildingContext->populationTotal.value_or(0)>0&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None,"Shang checkpoint contains a growing city before victory");
    const auto world=player->appWorld(error);need(bool(world),error.c_str());
    const auto receipt=writeOriginalAppWorldNew(filename,directory,*world);
    need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
    std::cout<<"Shang mission 0 checkpoint N="<<shangCheckpointUpdate<<std::endl;
    const auto pid=fork();need(pid>=0,"fork the Shang checkpoint reload");
    if(!pid){execl(executable,executable,"--shang-natural-playthrough-child",filename,static_cast<char*>(nullptr));_exit(42);}
    int status=0;
    need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,
        "fresh Shang process reaches victory and advances mission 1");
    return 0;
}

constexpr char zhouDynasty[]="Campaigns/3 Zhou Dynasty.pak";
constexpr unsigned zhouCheckpointUpdate=2448;
constexpr unsigned zhouUpdatesPerYear=9792;
constexpr unsigned zhouVictoryDeadline=6*zhouUpdatesPerYear;
constexpr unsigned zhouBronzewarePartner=6,zhouFoodPartner=9,zhouExpeditionTarget=10;

void buildZhouCity(game_lab::AppCityPlayback& player){
    const auto place=[](bool placed,const char* building,uint16_t x,uint16_t y){
        if(!placed)throw std::runtime_error(std::string("Zhou placement ")+building+" at "+
            std::to_string(x)+","+std::to_string(y));
    };
    const auto road=[&](uint16_t x,uint16_t y){place(player.placeRoad(x,y),"road",x,y);};
    const auto build=[&](uint16_t type,uint16_t x,uint16_t y){
        const auto name=std::to_string(type);
        place(player.placeBuildingByType(type,x,y),name.c_str(),x,y);
    };
    for(uint16_t x=89;x<=100;++x)road(x,80);
    for(uint16_t y=88;y<=99;++y)road(115,y);
    for(uint16_t x=114;x>=95;--x)road(x,99);
    for(uint16_t x=116;x<=121;++x)road(x,99);
    for(uint16_t y=74;y>=52;--y)road(104,y);
    road(103,52);

    // The market opens onto the authored residential loop. The farms and
    // silkworm sheds use its southern extension, outside the elite court.
    place(player.placeGrandMarket(95,77),"Grand Market",95,77);
    for(const auto& [type,x,y]:std::array<std::array<uint16_t,3>,5>{{
        {66,95,77},{67,97,77},{65,99,77},{69,95,82},{64,97,82}}})build(type,x,y);
    for(const auto& [x,y]:std::array<std::pair<uint16_t,uint16_t>,4>{{
        {107,76},{111,76},{111,80},{107,88}}})place(player.placeEliteHouse(x,y),"elite house",x,y);
    const std::pair<uint16_t,uint16_t> houses[]{
        {89,76},{89,81},{89,84},{92,76},{93,84},{103,76},{105,76},{103,85},{108,85}};
    for(const auto& [x,y]:houses)place(player.placeHouse(x,y),"house",x,y);
    for(uint16_t x=115;x<=131;x+=2)place(player.placeHouse(x,73),"house",x,73);
    for(uint16_t x=131;x<=143;x+=2)place(player.placeHouse(x,76),"house",x,76);

    const struct {uint16_t type,x,y;} buildings[]{
        {124,89,73},{124,102,80},{124,116,86},{124,133,73},{124,145,76},{124,105,53},
        {72,89,78},{72,116,78},{72,102,73},{72,144,73},
        {214,116,84},{214,99,73},{207,116,82},{208,116,80},{211,116,76},{212,111,88},
        {122,106,80},{122,116,89},{122,93,88},
        {119,105,73},{119,107,73},{119,109,73},{119,111,73},{119,113,73},{119,111,84},{119,113,84},
        {119,105,88},{119,105,90},{119,107,92},{119,109,92},
        {35,94,73},{43,148,73},{47,147,76},{220,140,73},{221,142,73},
        {193,102,96},{193,108,96},{193,116,100},{192,104,100},{239,109,100},
    };
    for(const auto& [type,x,y]:buildings)build(type,x,y);
    for(uint16_t x=96;x<=101;++x)for(uint16_t y:{97,98})build(195,x,y);
    for(uint16_t x=105;x<=112;++x)for(uint16_t y:{94,95})build(196,x,y);
    for(uint16_t x=119;x<=122;++x){
        for(uint16_t y:{101,102})build(198,x,y);
        for(uint16_t y:{103,104})build(196,x,y);
    }
    for(uint16_t x=105;x<=107;++x)for(uint16_t y:{103,104,105})build(194,x,y);
    for(uint16_t x=108;x<=113;++x)for(uint16_t y:{103,104,105})build(28,x,y);
}

void expandZhouNeighborhoods(game_lab::AppCityPlayback& player){
    // More ordinary households supply labor for the two depots, workshops,
    // and resident services. The elite lots remain in the original court.
    for(uint16_t y:{76,78,80,82,84,86})need(player.placeHouse(86,y),"Zhou west-side house");
    for(uint16_t y:{59,61,63,65,67,69,71})need(player.placeHouse(102,y),"Zhou west quay-road house");
    for(uint16_t y:{55,57,61,63,65})need(player.placeHouse(105,y),"Zhou east quay-road house");
    need(player.placeWell(105,59)&&player.placeWell(102,55),"Zhou quay-road wells");
    need(player.placeFoodFarm(95,100),"Zhou second wheat farm");
    for(uint16_t x=98;x<=101;++x)for(uint16_t y:{100,101})
        need(player.placeWheatField(x,y),"Zhou second wheat field");
    for(uint16_t x=106;x<=108;++x)for(uint16_t y:{100,101})
        need(player.placeHempField(x,y),"Zhou hemp beside the farm road");
    for(uint16_t x=104;x<=107;++x)
        need(player.placeHempField(x,102),"Zhou hemp beside the farm");
    for(const auto& [x,y]:std::array<std::pair<uint16_t,uint16_t>,16>{{
        {103,78},{104,78},{106,78},{104,79},{106,79},
        {105,80},{105,81},{105,82},{105,83},{105,84},
        {104,88},{104,89},{104,90},{114,89},{114,90},{114,91}}})
        need(player.placeBuildingByType(116,x,y),"Zhou courtyard sculpture");
    need(player.placePrivateGarden(109,68)&&player.placePrivateGarden(118,76)&&
         player.placeBuildingByType(121,118,81)&&player.placeBuildingByType(121,114,69)&&
         player.placeBuildingByType(116,105,78),
         "Zhou elite court amenities");
}

bool zhouMillCanBlendFood(const game_lab::AppMapSurface& surface){
    const auto& buildings=*surface.cityPlaybackState()->figures.buildings;
    const auto mill=std::find_if(buildings.begin(),buildings.end(),[](const auto& entry){
        return entry.second.type==53&&(entry.second.alive==1||entry.second.alive==3);
    });
    need(mill!=buildings.end()&&mill->second.storage,"Zhou mill is active");
    std::array<unsigned,8> basicFoods{};
    for(const auto& bay:*mill->second.storage)if(bay.resource&&bay.resource<basicFoods.size())basicFoods[bay.resource]+=bay.amount;
    return std::count_if(basicFoods.begin(),basicFoods.end(),[](unsigned amount){return amount>=100;})>=4;
}

void openZhouCourtMarket(game_lab::AppCityPlayback& player){
    // The court market's aisle opens onto the same street as the elite lots.
    // Roadblocks keep its vendor within the residential district.
    for(uint16_t y=76;y<=79;++y)need(player.placeRoad(129,y),"Zhou court market entrance");
    for(uint16_t x=128;x>=123;--x)need(player.placeRoad(x,79),"Zhou court market aisle");
    need(player.placeGrandMarket(123,76),"Zhou court market");
    for(const auto& [type,x,y]:std::array<std::array<uint16_t,3>,10>{{
        {66,123,76},{67,125,76},{65,127,76},{69,123,81},{64,125,81},
        {207,105,71},{212,96,72},{211,99,85},{212,101,88},{214,105,85}}})
        need(player.placeBuildingByType(type,x,y),"Zhou court stalls and residential services");
    need(player.placeRoadblock(130,75)&&player.placeRoadblock(102,75),"Zhou residential roadblocks");
    need(player.setBuildingWorking(95,77,false)==false&&player.setBuildingWorking(97,77,false)==false,
         "route the mill's meals and new hemp deliveries to the court market");
}

int zhouNaturalPlaythrough(const char* executable,const char* filename,bool reload){
    using namespace game_lab;
    using Kind=OriginalScenarioGoal::Kind;
    const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!directory||!*directory){std::cout<<"{\"skipped\":true}\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(directory);
    AppMapSurface surface(root,std::make_shared<SG3SpriteCache>());
    AppCitySessionState session;
    session.crtRandom=1;
    std::string error;
    const auto cityIs=[&](unsigned mission){
        const auto view=surface.campaignCityView();
        need(view&&view->package==zhouDynasty&&view->mission==mission,"active Zhou campaign city");
    };
    const auto openingGoals=[&]{
        const auto& city=*surface.cityPlaybackState();
        need(city.activeGoals&&city.activeGoals->size()==3,"Zhou authored goal count");
        const auto& goals=*city.activeGoals;
        need(goals[0].kind==OriginalScenarioGoal::AlliedCities&&goals[0].target==1&&
             goals[1].kind==Kind::Housing&&goals[1].selector==15&&goals[1].target==40&&
             goals[2].kind==OriginalScenarioGoal::Conquer&&goals[2].target==3,
             "Zhou requires one ally, 40 residents at type 15 or better and three conquests");
        return goals;
    };
    if(reload){
        const auto bytes=readOriginalWorldCheckpointFile(filename,directory,error);need(bool(bytes),error.c_str());
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
        auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
        cityIs(0);
        const auto restored=openingGoals();
        need(player->status().updates==zhouCheckpointUpdate&&surface.pendingCampaignChoice()==AppCampaignChoice::None&&
             restored[0].current==0&&restored[1].current==0&&restored[2].current==2,
             "fresh process restores Zhou before victory with its two authored vassals");
        expandZhouNeighborhoods(*player);

        bool portsBuilt=false,allied=false,expedition=false,mobilizing=false,foodStallWorking=true;
        bool courtMarketOpen=false;
        while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player->status().updates<zhouVictoryDeadline){
            stepCampaign(*player,"Zhou mission 0");
            if(surface.pendingCampaignChoice()!=AppCampaignChoice::None)break;
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            const auto updates=player->status().updates;
            const auto& trade=*c.trade;
            if(!portsBuilt&&!trade.partners[zhouBronzewarePartner].relationship&&!trade.partners[zhouFoodPartner].relationship){
                need(player->placeTradingQuay(99,49,zhouBronzewarePartner,3)&&
                     player->configureStationTrade(99,49,23,AppTradeDirection::Import,400)&&
                     player->configureStationTrade(99,49,3,AppTradeDirection::Import,400)&&
                     player->placeTradingStation(136,71,zhouFoodPartner)&&
                     player->configureStationTrade(136,71,2,AppTradeDirection::Import,400)&&
                     player->configureStationTrade(136,71,6,AppTradeDirection::Import,400)&&
                     player->placeWarehouse(112,96)&&player->placeMill(117,94),
                     "open Zhou's import depots and storage after both trade agreements");
                portsBuilt=true;
                need(player->setBuildingWorking(95,77,false)==false,"reserve food in the Zhou mill for a varied meal");
                foodStallWorking=false;
            }
            if(portsBuilt&&!allied){
                need(surface.payHomage(zhouBronzewarePartner,500)&&surface.proposeAlliance(zhouBronzewarePartner),
                     "establish an alliance with the Zhou bronzeware partner");
                allied=true;
            }
            if(portsBuilt&&updates%204==0){
                const bool ready=zhouMillCanBlendFood(surface);
                if(ready!=foodStallWorking){
                    const uint16_t x=courtMarketOpen?123:95,y=courtMarketOpen?76:77;
                    need(player->setBuildingWorking(x,y,ready)==ready,"set Zhou food stall working state for available ingredients");
                    foodStallWorking=ready;
                }
            }
            if(updates==6528){
                need(player->adjustLaborPriority(0,1)==4&&player->adjustLaborPriority(0,1)==5,
                     "staff Zhou's farms for the autumn harvest");
                need(player->adjustLaborPriority(2,1)==4&&player->adjustLaborPriority(2,1)==5,
                     "staff Zhou's mill and market for the autumn harvest");
            }
            if(updates==zhouUpdatesPerYear){
                need(player->adjustLaborPriority(0,-1)==4&&player->adjustLaborPriority(2,-1)==4,
                     "restore the seasonal farm and market workforce priorities");
                if(!expedition){
                    need(player->adjustLaborPriority(7,1)==4&&player->adjustLaborPriority(7,1)==5,
                         "prioritize Zhou's garrisons for the second-year expedition");
                    mobilizing=true;
                }
            }
            if(!expedition&&surface.cityMilitaryStrength()>=60&&(!mobilizing||updates>=zhouUpdatesPerYear+816)){
                need(surface.dispatchMilitaryExpedition(zhouExpeditionTarget),"conquer a third city with staffed Zhou forts");
                expedition=true;
                if(mobilizing)need(player->adjustLaborPriority(7,-1)==4&&player->adjustLaborPriority(7,-1)==3,
                    "restore the ordinary workforce priorities after the Zhou expedition");
            }
            if(expedition&&updates>=zhouUpdatesPerYear&&!courtMarketOpen){
                for(unsigned category:{1u,3u,5u,6u})
                    need(player->adjustLaborPriority(category,1)==4,"staff Zhou's workshops and residential services");
                openZhouCourtMarket(*player);
                courtMarketOpen=true;
                foodStallWorking=true;
            }
            if(updates%2448==0){
                const auto& city=*surface.cityPlaybackState()->buildingContext;
                std::cout<<"Zhou N="<<updates<<" population "<<city.populationTotal.value_or(0)
                    <<" treasury "<<city.treasury.value_or(0);
                for(const auto& goal:openingGoals())std::cout<<' '<<goal.current<<'/'<<goal.target;
                std::cout<<std::endl;
            }
        }
        need(portsBuilt&&allied&&expedition&&courtMarketOpen&&surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,
             "Zhou mission 0 offers Proceed after natural victory");
        const auto won=openingGoals();
        for(const auto& goal:won)need(goal.current>=goal.target,"every Zhou goal reaches its authored target");
        int qualifyingResidents=0;
        for(const auto& [slot,building]:surface.cityPlaybackState()->buildings){
            const auto& state=building.state;
            if(state.building.type>=won[1].selector&&state.building.type<=17&&state.inputs.houseInUse&&
               (state.inputs.alive==1||state.inputs.alive==3))qualifyingResidents+=state.inputs.residents;
        }
        need(won[1].current==qualifyingResidents,"Zhou housing victory agrees with live elite households");
        const unsigned victoryUpdate=player->status().updates;
        need(player->proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
             "Proceed offers entry into Zhou mission 1");
        const bool entered=player->startNextCampaignCity(uint32_t(victoryUpdate*player->status().intervalMs));
        need(entered,surface.cityPlaybackError().c_str());
        cityIs(1);
        const auto transitionUpdate=player->status().updates;
        for(unsigned n=0;n<100;++n)stepCampaign(*player,"Zhou mission 1");
        std::cout<<"ZHOU NATURAL PLAYTHROUGH 1/1 checkpoint N="<<zhouCheckpointUpdate<<" victory N="<<victoryUpdate
            <<" allies "<<won[0].current<<'/'<<won[0].target
            <<" Humble Compound residents "<<won[1].current<<'/'<<won[1].target
            <<" conquests "<<won[2].current<<'/'<<won[2].target
            <<" mission 1 updates "<<player->status().updates-transitionUpdate<<"/100\n";
        return 0;
    }

    Bytes pak;need(detail::readFile(root.resolve(zhouDynasty),128u<<20,pak),"read Zhou campaign package");
    const auto mission=originalCampaignMission(pak,0,&error,&root);need(bool(mission),error.c_str());
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    const OriginalMapSource source{OriginalMapSourceKind::PakCity,zhouDynasty,zhouDynasty,mission->mapPart,0};
    auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);need(bool(player),error.c_str());
    cityIs(0);
    const auto authored=openingGoals();
    need(player->status().updates==0&&std::all_of(authored.begin(),authored.end(),[](const auto& g){return g.current==0;}),
         "cold-start Zhou at normal difficulty with zero scored goals");
    buildZhouCity(*player);
    need(player->adjustWages(1)==34&&player->adjustWages(1)==40,"raise wages to attract Zhou workers");
    for(unsigned n=0;n<100;++n)stepCampaign(*player,"Zhou mission 0");
    need(surface.payHomage(zhouFoodPartner,500)&&player->requestTrade(zhouFoodPartner)&&
         player->requestTrade(zhouBronzewarePartner),"dispatch both Zhou trade requests");
    while(player->status().updates<zhouCheckpointUpdate)stepCampaign(*player,"Zhou mission 0");
    const auto& city=*surface.cityPlaybackState();
    need(city.buildingContext&&city.buildingContext->populationTotal.value_or(0)>0&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None,"Zhou checkpoint has a growing city before victory");
    const auto world=player->appWorld(error);need(bool(world),error.c_str());
    const auto receipt=writeOriginalAppWorldNew(filename,directory,*world);
    need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
    std::cout<<"Zhou mission 0 checkpoint N="<<zhouCheckpointUpdate<<std::endl;
    const auto pid=fork();need(pid>=0,"fork the Zhou checkpoint reload");
    if(!pid){execl(executable,executable,"--zhou-natural-playthrough-child",filename,static_cast<char*>(nullptr));_exit(42);}
    int status=0;
    need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,
         "fresh Zhou process reaches victory and advances mission 1");
    return 0;
}

constexpr char hanDynasty[]="Campaigns/5 Han Dynasty.pak";
constexpr unsigned hanCheckpointUpdate=2448;
constexpr unsigned hanUpdatesPerMonth=816;
constexpr unsigned hanUpdatesPerYear=12*hanUpdatesPerMonth;
constexpr unsigned hanVictoryDeadline=10*hanUpdatesPerYear;
constexpr unsigned hanSilkPartner=11,hanPotteryPartner=12,hanSecondSilkPartner=6;

void buildHanCity(game_lab::AppCityPlayback& player,const game_lab::AppMapSurface& surface){
    const auto place=[](bool placed,const char* name,unsigned x,unsigned y){
        if(!placed)throw std::runtime_error(std::string("Han placement ")+name+" at "+
            std::to_string(x)+","+std::to_string(y));
    };
    const auto road=[&](unsigned x,unsigned y){place(player.placeRoad(x,y),"road",x,y);};
    const auto build=[&](uint16_t type,unsigned x,unsigned y){
        const auto name=std::to_string(type);
        place(player.placeBuildingByType(type,x,y),name.c_str(),x,y);
    };
    const auto dry=[&](unsigned x,unsigned y){
        const auto& city=*surface.cityPlaybackState()->buildingContext;
        for(unsigned dy:{0u,1u})for(unsigned dx:{0u,1u}){
            const auto cell=*city.cropBase+x+dx+228*(y+dy);
            if(city.terrain->at(cell)!=0x80||city.terrainOwners->at(cell))return false;
        }
        return true;
    };
    // Keep the authored defenses and the north-south highway. Build
    // residential lanes on its level plateaus, with wells and patrols at
    // both ends of the longer lanes.
    const struct {unsigned y,west,east;} lanes[]{
        {68,121,178},{94,117,179},{100,117,181},{106,158,184},
        {113,131,184},{119,134,158},{125,132,158},{131,131,158},
    };
    for(const auto& lane:lanes){
        for(unsigned x=157;x>=lane.west;--x)road(x,lane.y);
        for(unsigned x=159;x<=lane.east;++x)road(x,lane.y);
    }
    for(unsigned y=114;y<=122;++y)road(166,y);
    for(unsigned x=167;x<=179;++x)road(x,119);
    for(unsigned x=167;x<=177;++x)road(x,122);
    // The first southern lane supplies mulberry leaves and silk for export.
    for(unsigned x:{120,125,130,135,140,145})build(239,x,95);
    for(unsigned y:{97,98,99})for(unsigned x=118;x<=148;++x)build(28,x,y);
    build(54,117,101);
    for(unsigned x:{125,127,129,131,133,135,137})build(47,x,92);
    for(unsigned x:{117,119,121,123})build(43,x,92);
    build(35,120,101);
    build(35,122,101);
    build(124,124,101);

    unsigned houses=0;
    const struct {unsigned y,first,last;bool north,south;} neighborhoods[]{
        {68,121,157,true,true},{68,159,178,true,true},{75,117,150,true,true},
        {94,145,157,true,true},{94,159,179,true,true},
        {100,150,157,true,true},{100,159,181,true,true},{106,159,184,true,true},
        {113,131,157,true,true},{113,159,184,true,true},
        {119,134,157,true,true},{119,167,179,true,true},{122,167,177,false,true},
        {125,132,157,true,true},{131,131,157,true,true},
    };
    for(const auto& [roadY,first,last,north,south]:neighborhoods){
        for(unsigned y:{roadY-2,roadY+1}){
            if((y<roadY&&!north)||(y>roadY&&!south))continue;
            unsigned plot=0;
            for(unsigned x=first;x<last;x+=2){
                if(!dry(x,y))continue;
                if(plot%14==0)build(72,x,y);
                else if(plot%14==1)build(y<roadY?124:207,x,y);
                else if(plot%14==2&&y>roadY)build(214,x,y);
                else{build(2,x,y);++houses;}
                ++plot;
            }
        }
    }
    std::cout<<"Han housing lots "<<houses<<std::endl;
}

void buildHanFoodSupply(game_lab::AppCityPlayback& player,const game_lab::AppMapSurface& surface){
    for(unsigned y=101;y<=105;++y)need(player.placeRoad(127,y),"connect Han's farms to the city");
    for(unsigned x=128;x<=149;++x)need(player.placeRoad(x,105),"build Han's farm lane");
    for(unsigned x:{128u,133u,138u,143u})need(player.placeFoodFarm(x,106),"build a Han millet farm");
    need(player.placeMill(146,106)&&player.placeInspectorTower(148,103),"build and protect Han's millet mill");
    for(unsigned y:{108u,109u,110u})for(unsigned x=128;x<=147;++x){
        const auto& city=*surface.cityPlaybackState()->buildingContext;
        const auto cell=*city.cropBase+x+228*y;
        if(city.terrain->at(cell)==0x80&&!city.terrainOwners->at(cell))
            need(player.placeMilletField(x,y),"sow millet for Han households");
    }
    // The rotated market's service road is its center aisle at x=157.
    for(unsigned y=88;y<=91;++y)need(player.placeRoad(157,y),"connect Han's market aisle to the highway");
    need(player.placeMarket(154,88,1)&&player.placeFoodStall(154,88),"open Han's millet market");
}

void expandHanHousing(game_lab::AppCityPlayback& player,const game_lab::AppMapSurface& surface){
    const auto road=[&](unsigned x,unsigned y){
        if(!player.placeRoad(x,y))throw std::runtime_error("Han expansion road at "+std::to_string(x)+","+std::to_string(y));
    };
    for(unsigned x=159;x<=175;++x)road(x,64);
    for(unsigned y=63;y>=61;--y)road(170,y);
    for(unsigned x=169;x>=165;--x)road(x,61);
    for(unsigned x=171;x<=172;++x)road(x,61);
    for(unsigned x=159;x<=178;++x)road(x,72);
    for(unsigned x=157;x>=139;--x)road(x,135);
    for(unsigned x=160;x>=146;--x)road(x,166);
    for(unsigned x=162;x<=170;++x)road(x,166);
    const struct {unsigned y,first,last;bool patrol;} blocks[]{
        {62,159,169,false},{62,171,176,false},{59,165,173,false},{73,159,179,true},
        {136,139,158,true},{167,146,161,true},{164,162,172,false},{167,162,172,false},
    };
    unsigned houses=0;
    for(const auto& [y,first,last,patrol]:blocks){
        unsigned plots=0;
        for(unsigned x=first;x<last;x+=2){
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            const auto cell=*c.cropBase+x+228*y;
            const std::array<size_t,4> cells{cell,cell+1,cell+228,cell+229};
            if(!std::all_of(cells.begin(),cells.end(),[&](size_t at){
                return c.terrain->at(at)==0x80&&!c.terrainOwners->at(at);
            }))continue;
            if(plots==0)need(player.placeBuildingByType(72,x,y),"supply wells to Han's new homes");
            else if(plots==1&&patrol)need(player.placeBuildingByType(124,x,y),"patrol Han's new homes");
            else {need(player.placeHouse(x,y),"expand Han's housing");++houses;}
            ++plots;
        }
    }
    need(houses>=22,"Han builds room to grow past its initial housing capacity");
    std::cout<<"Han added "<<houses<<" housing lots"<<std::endl;
}

void expandHanSilkProduction(game_lab::AppCityPlayback& player,const game_lab::AppMapSurface& surface){
    for(unsigned x=159;x>=143;--x)need(player.placeRoad(x,159),"connect Han's second silk district");
    for(unsigned x:{145u,149u,153u,157u})need(player.placeSilkwormShed(x,160),"expand Han's silkworm production");
    for(unsigned x:{145u,147u,149u,151u})need(player.placeBuildingByType(47,x,157),"expand Han's weaving production");
    need(player.placeWarehouse(153,156)&&player.placeBuildingByType(124,143,160),"store and protect Han's second silk district");
    for(unsigned y:{162u,163u,164u,165u})for(unsigned x=145;x<=158;++x){
        const auto& c=*surface.cityPlaybackState()->buildingContext;
        const auto cell=*c.cropBase+x+228*y;
        if(c.terrain->at(cell)==0x80&&!c.terrainOwners->at(cell))
            need(player.placeMulberry(x,y),"plant Han's second mulberry orchard");
    }
    std::cout<<"Han opened a second silk district"<<std::endl;
}

int hanNaturalPlaythrough(const char* executable,const char* filename,bool reload){
    using namespace game_lab;
    using Kind=OriginalScenarioGoal::Kind;
    const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!directory||!*directory){std::cout<<"{\"skipped\":true}\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(directory);
    AppMapSurface surface(root,std::make_shared<SG3SpriteCache>());
    AppCitySessionState session;
    session.crtRandom=1;
    std::string error;
    const auto cityIs=[&](unsigned mission){
        const auto view=surface.campaignCityView();
        need(view&&view->package==hanDynasty&&view->mission==mission,"active Han campaign and mission");
    };
    const auto goals=[&](unsigned mission){
        const auto& city=*surface.cityPlaybackState();
        need(city.activeGoals&&city.activeGoals->size()==3,"Han authored goal count");
        const auto& g=*city.activeGoals;
        if(mission==0){
            need(g[0].kind==Kind::Population&&g[0].target==3000&&
                 g[1].kind==OriginalScenarioGoal::Homage&&g[1].target==32&&
                 g[2].kind==Kind::YearlyProfit&&g[2].target==4500,"Han mission 0 authored goals");
        }else{
            need(g[0].kind==OriginalScenarioGoal::Homage&&g[0].target==30&&
                 g[1].kind==Kind::Housing&&g[1].selector==9&&g[1].target==2500&&
                 g[2].kind==Kind::Housing&&g[2].selector==16&&g[2].target==80,"Han mission 1 authored goals");
        }
        return g;
    };
    if(reload){
        const auto bytes=readOriginalWorldCheckpointFile(filename,directory,error);need(bool(bytes),error.c_str());
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
        auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
        cityIs(0);
        const auto restored=goals(0);
        need(player->status().updates==hanCheckpointUpdate&&surface.pendingCampaignChoice()==AppCampaignChoice::None,
            "fresh process resumes Han before victory");
        for(unsigned partner:{hanSilkPartner,hanPotteryPartner})
            need(surface.payHomage(partner,500)&&player->requestTrade(partner),
                 "improve relations and send Han's export trade request");
        need(player->adjustLaborPriority(0,1)==4,"staff Han's silkworm sheds before the first harvest");
        bool silkStation=false,potteryStation=false,secondSilkStation=false;
        bool ordinaryWages=false;
        const auto stock=[](const OriginalBuildingUpdateContext& c,unsigned resource){
            return c.goods->warehouse[resource]+c.goods->trade7[resource]+c.goods->trade5[resource];
        };
        int heroMonths=restored[1].current;
        int annualProfit=restored[2].current;
        while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player->status().updates<hanVictoryDeadline){
            const bool monthEnd=(player->status().updates+1)%hanUpdatesPerMonth==0;
            const bool heroInResidence=monthEnd&&
                surface.cityPlaybackState()->buildingContext->statistics->religionBonusEnabled.value_or(false);
            stepCampaign(*player,"Han mission 0");
            if(monthEnd){
                heroMonths+=heroInResidence;
                annualProfit=std::max(annualProfit,surface.cityPlaybackState()->buildingContext->accounting->actualProfit);
            }
            if(surface.pendingCampaignChoice()!=AppCampaignChoice::None)break;
            const unsigned updates=player->status().updates;
            if(updates%51)continue;
            const auto& c=*surface.cityPlaybackState()->buildingContext;
            const bool openSilk=!silkStation&&!c.trade->partners[hanSilkPartner].relationship;
            const bool openPottery=!potteryStation&&!c.trade->partners[hanPotteryPartner].relationship;
            const bool openSecondSilk=updates>hanUpdatesPerYear&&!secondSilkStation&&
                !c.trade->partners[hanSecondSilkPartner].relationship;
            const bool expandHousing=updates==2*hanUpdatesPerYear&&c.cityHouseCapacity.value_or(0)<3200;
            const bool expandSilk=updates==2*hanUpdatesPerYear&&annualProfit<restored[2].target;
            const auto& deity=c.religion->worship[0].entries[1];
            unsigned offering=0,commodity=0;
            if(heroMonths<restored[1].target&&*c.populationTotal>=100&&c.religion->lastOfferingMonth!=c.scenarioMonths&&
               deity.value<(deity.status==2?60:105)&&originalBuildingStaffedHeroSanctuary(c,0)){
                if(stock(c,24)>=100){offering=stock(c,24)>=200&&deity.value<45?200:100;commodity=24;}
                else if(stock(c,12)>=400){offering=400;commodity=12;}
                else if(stock(c,25)>=400){offering=400;commodity=25;}
            }
            if(updates%hanUpdatesPerMonth==0){
                std::cout<<"Han N="<<updates<<" population "<<*c.populationTotal<<" treasury "<<*c.treasury
                    <<" sentiment "<<c.labor->sentiment<<" health "<<c.labor->health
                    <<" capacity "<<c.cityHouseCapacity.value_or(0)<<" employed "<<c.cityEmployment->employed
                    <<" raw/silk/pottery "<<stock(c,12)
                    <<'/'<<stock(c,24)<<'/'<<stock(c,25)<<" favor "<<deity.value<<" hero "<<deity.status
                    <<" exports "<<c.accounting->buckets->exports<<" goals";
                for(const auto& goal:goals(0))std::cout<<' '<<goal.current<<'/'<<goal.target;
                std::cout<<std::endl;
                if(!ordinaryWages&&*c.populationTotal>=restored[0].target&&heroMonths>=restored[1].target){
                    need(player->adjustWages(-1)==34&&player->adjustWages(-1)==30,
                         "restore ordinary wages after Han meets its resident and hero goals");
                    ordinaryWages=true;
                    std::cout<<"Han N="<<updates<<" restored ordinary wages"<<std::endl;
                }
            }
            if(updates==2*hanCheckpointUpdate)
                need(player->adjustLaborPriority(1,1)==4&&player->adjustLaborPriority(2,1)==4,
                     "staff Han's workshops and export depots after the first harvest");
            if(updates==hanUpdatesPerYear){
                for(unsigned category:{0u,1u,2u})
                    need(player->adjustLaborPriority(category,-1)==3,"restore Han's ordinary labor priorities");
                buildHanFoodSupply(*player,surface);
                need(surface.payHomage(hanSecondSilkPartner,2500)&&player->requestTrade(hanSecondSilkPartner),
                     "fund Han's second silk trade route from the city treasury");
                std::cout<<"Han N="<<updates<<" opened a millet market and four farms"<<std::endl;
            }
            if(expandHousing)expandHanHousing(*player,surface);
            if(expandSilk)expandHanSilkProduction(*player,surface);
            if(expandHousing||expandSilk){
                const auto& south=*surface.cityPlaybackState()->buildingContext;
                const auto highwayBreak=*south.cropBase+160+228*154;
                if(south.terrain->at(highwayBreak)&1u)
                    need(player->clearTrees(160,154),"clear the tree interrupting Han's southern highway");
                need(player->placeRoad(160,154),"join Han's southern districts to its trade road");
            }
            if(expandSilk){
                const auto& roads=*surface.cityPlaybackState()->buildingContext;
                const auto tradeRoad=roads.roadNetworks.at(*roads.cropBase+130+228*100);
                const auto warehouse=roads.terrainOwners->at(*roads.cropBase+153+228*156);
                need(tradeRoad&&roads.poolRoadAccess->at(warehouse).network==tradeRoad,
                     "Han's silk district and export stations share a road network");
            }
            if(openSilk){
                need(player->placeTradingStation(130,101,hanSilkPartner)&&
                     player->configureStationTrade(130,101,24,AppTradeDirection::Export,1600),"open Han's silk export station");
                silkStation=true;
                std::cout<<"Han N="<<updates<<" opened the silk export station"<<std::endl;
            }
            if(openPottery){
                need(player->placeTradingStation(134,101,hanPotteryPartner)&&
                     player->configureStationTrade(134,101,25,AppTradeDirection::Export,800),"open Han's pottery export station");
                potteryStation=true;
                std::cout<<"Han N="<<updates<<" opened the pottery export station"<<std::endl;
            }
            if(openSecondSilk){
                need(player->placeTradingStation(138,101,hanSecondSilkPartner)&&
                     player->configureStationTrade(138,101,24,AppTradeDirection::Export,1200),
                     "open Han's second silk export station");
                secondSilkStation=true;
                std::cout<<"Han N="<<updates<<" opened the second silk export station"<<std::endl;
            }
            if(offering){
                const auto stockBefore=stock(*surface.cityPlaybackState()->buildingContext,commodity);
                need(surface.offerHeroGoods(1,commodity,offering),"offer Han's locally produced goods to Shen Nong");
                need(stock(*surface.cityPlaybackState()->buildingContext,commodity)+offering==stockBefore,
                    "Shen Nong's offering debits the full quantity from live stock");
                std::cout<<"Han N="<<updates<<" offering to Shen Nong "<<offering<<" units of "<<commodity<<std::endl;
            }
        }
        need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed,"Han mission 0 reaches natural victory");
        const auto won=goals(0);
        for(const auto& goal:won)need(goal.current>=goal.target,"Han victory meets every authored goal");
        // Score the census at the monthly poll. A migrant can arrive in
        // the ordered figure pass after the goal has already been scored.
        const auto& census=surface.cityPlaybackState()->buildingContext->cycleTail->populationHistory;
        need(census&&census->count>0&&census->cursor>=0&&size_t(census->cursor)<census->values.size(),
             "Han has a census at the victory poll");
        const auto latest=(size_t(census->cursor)+census->values.size()-1)%census->values.size();
        need(won[0].current==census->values[latest]&&won[1].current==heroMonths&&won[2].current==annualProfit,
             "Han victory agrees with the monthly census, observed hero months and annual accounts");
        const unsigned victoryUpdate=player->status().updates;
        need(player->proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
             "Proceed offers entry into Han mission 1");
        const bool entered=player->startNextCampaignCity(uint32_t(victoryUpdate*player->status().intervalMs));
        need(entered,surface.cityPlaybackError().c_str());
        cityIs(1);
        goals(1);
        const auto transitionUpdate=player->status().updates;
        for(unsigned n=0;n<100;++n)stepCampaign(*player,"Han mission 1");
        std::cout<<"HAN NATURAL PLAYTHROUGH 1/1 checkpoint N="<<hanCheckpointUpdate<<" victory N="<<victoryUpdate
            <<" population "<<won[0].current<<'/'<<won[0].target
            <<" months with a hero "<<won[1].current<<'/'<<won[1].target
            <<" yearly profit "<<won[2].current<<'/'<<won[2].target
            <<" mission 1 updates "<<player->status().updates-transitionUpdate<<"/100\n";
        return 0;
    }

    Bytes pak;need(detail::readFile(root.resolve(hanDynasty),128u<<20,pak),"read Han campaign package");
    const auto mission=originalCampaignMission(pak,0,&error,&root);need(bool(mission),error.c_str());
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    const OriginalMapSource source{OriginalMapSourceKind::PakCity,hanDynasty,hanDynasty,mission->mapPart,0};
    auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);need(bool(player),error.c_str());
    cityIs(0);
    const auto authored=goals(0);
    need(player->status().updates==0&&surface.cityPlaybackState()->buildingContext->labor->difficulty==2&&
         std::all_of(authored.begin(),authored.end(),[](const auto& g){return g.current==0;}),
        "cold-start Han at normal difficulty with zero scored goals");
    buildHanCity(*player,surface);
    need(player->adjustWages(1)==34&&player->adjustWages(1)==40,"raise wages to attract Han workers");
    need(player->adjustTaxRate(-1)==7&&player->adjustTaxRate(-1)==3&&player->adjustTaxRate(-1)==0,
        "suspend taxes while Han grows");
    while(player->status().updates<hanCheckpointUpdate)stepCampaign(*player,"Han mission 0");
    const auto& city=*surface.cityPlaybackState();
    need(city.buildingContext&&city.buildingContext->populationTotal.value_or(0)>0&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None,"Han checkpoint has a growing city before victory");
    const auto world=player->appWorld(error);need(bool(world),error.c_str());
    const auto receipt=writeOriginalAppWorldNew(filename,directory,*world);
    need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
    std::cout<<"Han mission 0 checkpoint N="<<hanCheckpointUpdate<<std::endl;
    const auto pid=fork();need(pid>=0,"fork the Han checkpoint reload");
    if(!pid){execl(executable,executable,"--han-natural-playthrough-child",filename,static_cast<char*>(nullptr));_exit(42);}
    int status=0;
    need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,
         "fresh Han process reaches victory and advances mission 1");
    return 0;
}

struct ReturnCitySlot {
    const char* campaign;
    unsigned target,source,goals,events;
    int year,cash;
    bool required=false;
};
constexpr ReturnCitySlot returnCitySlots[]{
    {"Campaigns/X Emperor Jin Wudi.pak",2,0,5,2,274,0,true},
    {"Campaigns/4 Qin Dynasty.pak",4,1,4,15,-212,0,true},
    {"Campaigns/1 Xia Dynasty - Tutorials.pak",5,4,2,3,-1876,6000},
    {"Campaigns/2 Shang Dynasty.pak",6,4,3,14,-1250,6000},
    {"Campaigns/5 Han Dynasty.pak",7,5,5,14,145,0},
    {"Campaigns/7 Song - Jin  Dynasties.pak",6,4,4,6,1209,30000},
};
constexpr unsigned returnCityUpdates=12;

game_lab::OriginalAppWorld readReturnCity(const std::filesystem::path& path,const game_lab::ResourceRoot& root){
    using namespace game_lab;
    std::string error;
    const auto bytes=readOriginalWorldCheckpointFile(path.string(),root.configuredDirectory(),error);
    if(!bytes)throw std::runtime_error(error);
    auto world=decodeOriginalAppWorld(*bytes,error);
    if(!world)throw std::runtime_error(error);
    return std::move(*world);
}
void writeReturnCity(const std::filesystem::path& path,const game_lab::ResourceRoot& root,const game_lab::AppCityPlayback& player){
    using namespace game_lab;
    std::string error;
    const auto world=player.appWorld(error);
    if(!world)throw std::runtime_error(error);
    const auto receipt=writeOriginalAppWorldNew(path.string(),root.configuredDirectory(),*world);
    need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
}
void compareReturnCityEntry(const game_lab::OriginalAppWorld& source,const game_lab::OriginalAppWorld& target,
    const ReturnCitySlot& slot,const game_lab::OriginalCampaignMission& mission){
    using namespace game_lab;
    const auto& old=source.world;
    const auto& now=target.world;
    const auto equal=[](const auto& left,const auto& right){
        original_world_codec_detail::Writer a,b;
        a.v2=b.v2=true;a.value(left);b.value(right);
        return a.bytes==b.bytes;
    };
    need(target.campaign&&target.campaign->relativePath==slot.campaign&&target.campaign->currentMission==slot.target&&
        !target.victoryProceeded&&!now.city.goalCompletionObserved&&!now.city.bankruptcyObserved&&
        now.city.activeGoals&&now.city.activeGoals->size()==slot.goals&&now.city.scenarioMessages&&
        now.city.scenarioMessages->count==slot.events,"target goal list, events and victory state");
    need(equal(old.terrain,now.terrain)&&equal(old.scene,now.scene)&&equal(old.ledger,now.ledger)&&
        equal(old.city.figures.figures,now.city.figures.figures)&&equal(old.city.buildings,now.city.buildings)&&
        equal(old.city.figures.buildings,now.city.figures.buildings)&&equal(old.city.figures.goods,now.city.figures.goods)&&
        equal(source.construction,target.construction)&&
        equal(old.city.palaceWork,now.city.palaceWork)&&equal(old.city.canalWork,now.city.canalWork),
        "terrain, building scene, figure slots, goods and monument work carry over");
    const auto& before=*old.city.buildingContext;
    const auto& after=*now.city.buildingContext;
    const auto religion=originalCampaignReligionFlags(mission.scenario);
    need(after.month==before.month&&after.monthPart==before.monthPart&&after.cycle==before.cycle&&
        after.scenarioMonths==before.scenarioMonths&&after.elapsedYears==slot.year&&after.scenarioStartYears==slot.year&&
        after.treasury==(slot.cash?std::make_optional(slot.cash):before.treasury)&&
        after.accounting->treasuryStart==after.treasury,"calendar and conditional treasury entry");
    need(religion&&after.religion->scenarioEnabled==religion->deity&&
        after.statistics->currentFaction==mission.faction&&
        after.trade->partners[mission.faction].cashGiftDivisor==originalBuildingI32(mission.cashGiftDivisor)&&
        std::all_of(after.statistics->empireState.begin(),after.statistics->empireState.end(),[](auto state){return state==0;})&&
        std::equal(after.trade->partners[mission.faction].access.production.begin(),
            after.trade->partners[mission.faction].access.production.end(),mission.scenario.begin()+1375),
        "target religion, trade production and empire state");
    for(size_t n=0;n<religion->worship.size();++n)
        need(after.religion->worship[n].enabled==bool(religion->worship[n]),"target worship availability");
}
void winXiaSix(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player){
    using namespace game_lab;
    const auto city=[&]() -> const OriginalCombinedState& {return *surface.cityPlaybackState();};
    const auto ctx=[&]() -> const OriginalBuildingUpdateContext& {return *city().buildingContext;};
    need(surface.campaignCityView()&&surface.campaignCityView()->mission==5&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None&&!city().goalCompletionObserved&&
         city().activeGoals&&city().activeGoals->size()==2&&
         city().activeGoals->at(0).kind==OriginalScenarioGoal::Kind::Population&&city().activeGoals->at(0).target==1500&&
         city().activeGoals->at(1).kind==OriginalScenarioGoal::Kind::YearlyProduction&&
         city().activeGoals->at(1).selector==21&&city().activeGoals->at(1).target==2000,
         "Xia VI starts unfinished with population 1500 and annual weapons 2000 goals");
    const int base=int(*ctx().cropBase);
    const auto isRoad=[&](int x,int y){return (ctx().terrain->at(size_t(base+y*228+x))&0x40u)!=0;};
    const auto road=[&](int x,int y)->bool{
        if(isRoad(x,y))return true;
        if((ctx().terrain->at(size_t(base+y*228+x))&0x09u)==0x01u)player.clearTrees(uint16_t(x),uint16_t(y));
        return player.placeRoad(uint16_t(x),uint16_t(y));
    };
    const auto cp=[&](uint16_t type,int x,int y,unsigned side)->bool{
        for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx)
            if((ctx().terrain->at(size_t(base+(y+int(dy))*228+(x+int(dx))))&0x09u)==0x01u)
                player.clearTrees(uint16_t(x+int(dx)),uint16_t(y+int(dy)));
        return player.placeBuildingByType(type,uint16_t(x),uint16_t(y));
    };
    const auto isRoadAdj=[&](int x,int y,int side){
        for(int dx=0;dx<side;++dx)if(isRoad(x+dx,y-1)||isRoad(x+dx,y+side))return true;
        for(int dy=0;dy<side;++dy)if(isRoad(x-1,y+dy)||isRoad(x+side,y+dy))return true;
        return false;
    };
    const auto bfsRoadTo=[&](int tx,int ty,int side,const std::vector<std::pair<int,int>>& reserved)->bool{
        if(isRoadAdj(tx,ty,side))return true;
        constexpr int W=36,H=64;
        std::vector<int> prev(W*H,-1);
        std::vector<std::pair<int,int>> queue;
        for(int y=42;y<=58;++y)for(int x=4;x<=32;++x)
            if(isRoad(x,y)&&int8_t(ctx().resourceGrowth->surface.gBEBF3A[size_t(base+y*228+x)])==1){
                prev[size_t(y*W+x)]=y*W+x;queue.push_back({x,y});
            }
        int goal=-1;
        for(size_t head=0;head<queue.size();++head){
            const auto cell=queue[head];
            const int x=cell.first,y=cell.second;
            const bool touch=(x>=tx&&x<tx+side&&(y==ty-1||y==ty+side))||
                             (y>=ty&&y<ty+side&&(x==tx-1||x==tx+side));
            if(touch){goal=y*W+x;break;}
            const std::array<std::pair<int,int>,4> dirs{{{1,0},{-1,0},{0,1},{0,-1}}};
            for(const auto& d:dirs){
                const int nx=x+d.first,ny=y+d.second;
                if(nx<4||nx>=W-2||ny<42||ny>58||prev[size_t(ny*W+nx)]!=-1)continue;
                if(nx>=tx&&nx<tx+side&&ny>=ty&&ny<ty+side)continue;
                bool blocked=false;
                for(const auto& r:reserved)if(nx>=r.first&&nx<r.first+3&&ny>=r.second&&ny<r.second+3){blocked=true;break;}
                if(blocked)continue;
                const size_t c=size_t(base+ny*228+nx);
                if(int8_t(ctx().resourceGrowth->surface.gBEBF3A[c])!=1)continue;
                if((ctx().terrain->at(c)&~1u)!=0x80u||ctx().terrainOwners->at(c))continue;
                bool ok3=true;
                for(int ndy=-1;ndy<=1&&ok3;++ndy)for(int ndx=-1;ndx<=1&&ok3;++ndx){
                    const size_t nc=size_t(base+(ny+ndy)*228+(nx+ndx));
                    if(int8_t(ctx().resourceGrowth->surface.gBEBF3A[nc])!=1||(ctx().terrain->at(nc)&0x94800u))ok3=false;
                }
                if(!ok3)continue;
                prev[size_t(ny*W+nx)]=y*W+x;queue.push_back({nx,ny});
            }
        }
        if(goal<0)return false;
        std::vector<std::pair<int,int>> path;
        for(int cur=goal;prev[size_t(cur)]!=cur;cur=prev[size_t(cur)])path.push_back({cur%W,cur/W});
        std::reverse(path.begin(),path.end());
        for(const auto& p:path)if(!road(p.first,p.second))return false;
        return isRoadAdj(tx,ty,side);
    };
    // Pause idle Xia V luxury/raw-material buildings to free workers and wages.
    player.setBuildingWorking(63,66,false);
    player.setBuildingWorking(72,66,false);
    player.setBuildingWorking(59,66,false);
    player.setBuildingWorking(61,66,false);
    player.setBuildingWorking(62,60,false);
    cp(72,39,69,2);cp(72,38,66,2);
    // Northern plateau housing grid (h=1).
    for(int y=58;y>=36;--y)road(58,y);
    for(int ry:{36,40,44,48}){
        for(int x=57;x>=54;--x)road(x,ry);
        for(int x=59;x<=71;++x)road(x,ry);
    }
    for(int y=37;y<=47;++y){road(54,y);road(71,y);}
    for(int x=59;x<=68;++x)road(x,51);
    for(int y=49;y<=50;++y)road(68,y);
    stepCampaign(player);
    for(int ry:{34,37,41,45,49,52})for(int x=54;x<=70;x+=2){
        if(x==58||((ry==37||ry==41||ry==45||ry==49)&&(x==60||x==66)))continue;
        if(isRoadAdj(x,ry,2))cp(2,x,ry,2);
    }
    for(int y:{36,38,40,42,44,46})if(isRoadAdj(72,y,2))cp(2,72,y,2);
    for(int ry:{37,41,45,49}){cp(72,60,ry,2);cp(124,66,ry,2);}
    cp(72,60,52,2);
    stepCampaign(player);
    // Lower plain housing (leaving y=46 open for the ramp road to the bronze plateau).
    for(int x=39;x>=34;--x)road(x,57);
    for(int y=56;y>=38;--y)road(34,y);
    for(int y=38;y<=55;y+=2){
        if(y!=46)cp(2,32,y,2);
        if(y!=48&&y!=50&&y!=38&&y!=40)cp(2,35,y,2);
    }
    cp(72,35,38,2);cp(124,35,40,2);cp(72,35,48,2);cp(124,35,50,2);
    stepCampaign(player);
    // Southwest housing district.
    road(40,75);
    for(int x=40;x<=48;++x)road(x,76);
    for(int x=39;x>=35;--x)road(x,76);
    for(int y=77;y<=92;++y)road(44,y);
    for(int ry:{81,86,91}){
        for(int x=43;x>=35;--x)road(x,ry);
        for(int x=45;x<=51;++x)road(x,ry);
    }
    for(int y=77;y<=92;++y){road(35,y);road(48,y);}
    for(int x=45;x<=52;++x)road(x,76);
    for(int ry:{77,79,82,84,87,89,92})for(int x=36;x<=50;x+=2){
        if(x==44||x==48||x==43||x==47||((ry==79||ry==87)&&(x==38||x==40))||(ry==84&&x==38))continue;
        if(isRoadAdj(x,ry,2))cp(2,x,ry,2);
    }
    for(int y:{77,79,82,84,87,89,92}){
        if(isRoadAdj(49,y,2))cp(2,49,y,2);
        if(isRoadAdj(33,y,2))cp(2,33,y,2);
    }
    cp(72,38,79,2);cp(124,40,79,2);cp(72,38,84,2);
    cp(72,38,87,2);cp(124,40,87,2);
    if(isRoadAdj(49,84,2))cp(72,49,84,2);
    stepCampaign(player);
    // Western bronze plateau: connect ramp (31,46)/(30,46) and keep row 54 open into the ore field.
    for(int rx=33;rx>=20;--rx)road(rx,46);
    for(int y=47;y<=54;++y)road(20,y);
    for(int x=19;x>=10;--x)road(x,54);
    const std::vector<std::pair<int,int>> smCands={{23,43},{26,43},{15,47},{15,55},{12,55},{6,55},{12,47}};
    unsigned smelters=0;
    for(const auto& s:smCands){
        if(smelters>=5)break;
        if(bfsRoadTo(s.first,s.second,3,smCands)&&isRoadAdj(s.first,s.second,3)&&cp(39,s.first,s.second,3))++smelters;
    }
    for(int y=47;y<=56;++y){road(20,y);road(24,y);road(28,y);}
    for(int x=21;x<=27;++x){road(x,50);road(x,54);}
    for(const auto& w:std::vector<std::pair<int,int>>{{21,47},{21,51},{25,47}})if(isRoadAdj(w.first,w.second,3))cp(54,w.first,w.second,3);
    unsigned ws=0;
    for(const auto& w:std::vector<std::pair<int,int>>{{25,51},{25,55},{21,55},{25,43},{20,43},{22,43},{19,43},{28,43}})
        if(ws<8&&isRoadAdj(w.first,w.second,2)&&cp(226,w.first,w.second,2))++ws;
    for(int y=43;y<=57&&ws<8;++y)for(int x=19;x<=29&&ws<8;++x)
        if(isRoadAdj(x,y,2)&&cp(226,x,y,2))++ws;
    unsigned insp=0;
    for(int y=42;y<=58&&insp<10;++y)for(int x=10;x<=29&&insp<10;++x)
        if(isRoadAdj(x,y,2)&&cp(124,x,y,2))++insp;
    for(int y=52;y<=58&&insp<10;++y)for(int x=8;x<=29&&insp<10;++x)
        if(isRoadAdj(x,y,2)&&cp(124,x,y,2))++insp;
    unsigned extra=0;
    for(int ry:{34,35,36,37,38,40,42,44,46,48,50,52,54,56})
        for(int rx=30;rx<=76&&extra<10;++rx)
            if(isRoadAdj(rx,ry,2)&&cp(2,rx,ry,2))++extra;
    for(int ry:{74,75,76,77,78,79,80,82,84,86,87,89,90,92,93})
        for(int rx=31;rx<=56&&extra<10;++rx)
            if(isRoadAdj(rx,ry,2)&&cp(2,rx,ry,2))++extra;
    need(smelters>=5&&ws>=7&&insp>=8&&extra>=10,"Xia VI builds connected bronze, weaponsmith, safety and housing districts");
    for(const auto& entry:city().buildings){
        const auto bt=entry.second.state.building.type;
        if((bt>=2&&bt<=17)||bt==39||bt==226||bt==54||bt==124)
            need(ctx().poolRoadSelected->at(entry.first),"Xia VI buildings are road-connected");
    }
    stepCampaign(player);
    for(unsigned category:{1u,2u,3u,7u})
        need(player.adjustLaborPriority(category,1).has_value(),"staff Xia VI industry, storage, safety and military");
    const unsigned limit=player.status().updates+3*9792;
    while(surface.pendingCampaignChoice()==AppCampaignChoice::None&&player.status().updates<limit){
        stepCampaign(player);
        if(player.status().updates%816==0){
            std::cout<<"Xia VI N="<<player.status().updates<<" population="<<*ctx().populationTotal
                     <<" treasury="<<*ctx().treasury<<" p21="<<ctx().previousYearProduction[21]
                     <<" G0="<<city().activeGoals->at(0).current<<"/"<<city().activeGoals->at(0).target
                     <<" G1="<<city().activeGoals->at(1).current<<"/"<<city().activeGoals->at(1).target<<std::endl;
            if(player.status().updates==103632&&*ctx().populationTotal<1500){
                // When the city nears its housing capacity before the next
                // annual production check, fill spare lots on the served roads.
                unsigned lots=0;
                for(int y=35;y<=93&&lots<12;++y)for(int x=31;x<=76&&lots<12;++x){
                    if(!isRoadAdj(x,y,2))continue;
                    bool vacant=true;
                    for(int dx=0;dx<2;++dx)for(int dy=0;dy<2;++dy)
                        if(ctx().terrain->at(size_t(base+(y+dy)*228+x+dx))!=0x80)vacant=false;
                    if(vacant&&player.placeHouse(uint16_t(x),uint16_t(y)))++lots;
                }
                std::cout<<"Xia VI additional roadside homes "<<lots<<std::endl;
            }
        }
    }
    need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&city().goalCompletionObserved&&
         ctx().populationTotal.value_or(0)>=1500&&city().activeGoals->at(0).current>=1500&&
         city().activeGoals->at(1).current>=2000&&city().activeGoals->at(1).current>=ctx().previousYearProduction[21],
         "Xia VI naturally earns Proceed with 1500 population and 2000 annual weapons");
}
void enterEarnedXiaSix(const game_lab::ResourceRoot& root,game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player){
    using namespace game_lab;
    constexpr auto slot=returnCitySlots[2];
    static_assert(slot.source==4&&slot.target==5);
    Bytes package;std::string error;
    need(detail::readFile(root.resolve(xiaTutorials),128u<<20,package),"read Xia VI campaign");
    const auto mission=originalCampaignMissionData(package,slot.target,&error,&root);
    need(mission&&mission->savedCitySource==slot.source,"Xia VI returns to the city built in V");
    need(surface.pendingCampaignChoice()==AppCampaignChoice::Proceed&&!player.startNextCampaignCity(2)&&
         player.proceedCampaignVictory()&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
         "cold victory reload requires Proceed before entering Xia VI");
    const auto before=player.appWorld(error);need(bool(before),error.c_str());
    need(player.startNextCampaignCity(2),surface.cityPlaybackError().c_str());
    const auto after=player.appWorld(error);need(bool(after),error.c_str());
    compareReturnCityEntry(*before,*after,slot,*mission);
    need(after->opening&&after->opening->mission==5&&
         before->world.continuation.updates==after->world.continuation.updates&&
         before->world.city.buildingContext->populationTotal==after->world.city.buildingContext->populationTotal&&
         surface.pendingCampaignChoice()==AppCampaignChoice::None,"Xia VI resets the mission and keeps the living city");
}

int returnCityChild(const game_lab::ResourceRoot& root,const ReturnCitySlot& slot,
    const std::filesystem::path& sourcePath,const std::filesystem::path& targetPath,bool reload){
    using namespace game_lab;
    AppMapSurface surface(root);
    AppCitySessionState session;
    std::string error;
    if(reload){
        const auto saved=readReturnCity(targetPath,root);
        auto player=AppCityPlayback::fromAppWorld(surface,saved,0,&session,error);
        if(!player)throw std::runtime_error(error);
        const auto view=surface.campaignCityView();
        need(view&&view->mission==slot.target&&view->package==slot.campaign&&
            player->status().updates==saved.world.continuation.updates,"fresh process reloads the target mission's checkpoint");
        if(!player->step(player->status().intervalMs))throw std::runtime_error(player->status().refusal);
        return 0;
    }
    const auto source=readReturnCity(sourcePath,root);
    session=source.world.continuation.session;
    auto player=AppCityPlayback::fromSavedCityContinuation(surface,slot.campaign,slot.target,sourcePath.string(),0,session,error);
    if(!player)throw std::runtime_error(error);
    const auto entry=player->appWorld(error);
    if(!entry)throw std::runtime_error(error);
    Bytes package;
    need(detail::readFile(root.resolve(slot.campaign),128u<<20,package),"read target package in fresh process");
    const auto mission=originalCampaignMissionData(package,slot.target,&error,&root);
    need(bool(mission),error.c_str());
    compareReturnCityEntry(source,*entry,slot,*mission);
    const auto first=player->status().updates;
    for(unsigned n=1;n<=returnCityUpdates;++n)
        if(!player->step(uint64_t(n)*player->status().intervalMs))
            throw std::runtime_error("target update "+std::to_string(n)+" "+player->status().refusal);
    need(player->status().updates==first+returnCityUpdates,"admit all continuation updates");
    writeReturnCity(targetPath,root,*player);
    return 0;
}

void returnCityGuards(const game_lab::ResourceRoot& root,const std::filesystem::path& directory){
    using namespace game_lab;
    const auto jin=directory/"source-0.emworld",qin=directory/"source-1.emworld";
    const auto qinOpening=directory/"qin-opening.emworld";
    auto seed=readReturnCity(jin,root);
    AppMapSurface surface(root);
    AppCitySessionState session;
    std::string error;
    auto player=AppCityPlayback::fromAppWorld(surface,seed,0,&session,error);
    if(!player)throw std::runtime_error(error);
    const auto encoded=encodeOriginalAppWorld(seed,error);
    need(bool(encoded),error.c_str());
    const auto bad=directory/"checksum.emworld",shortFile=directory/"truncated.emworld",folder=directory/"folder.emworld";
    auto damaged=*encoded;
    damaged.back()^=1;
    std::ofstream(bad,std::ios::binary).write(damaged.data(),std::streamsize(damaged.size()));
    std::ofstream(shortFile,std::ios::binary).write(damaged.data(),2048);
    std::filesystem::create_directory(folder);
    const auto fifo=directory/"fifo.emworld";
    need(mkfifo(fifo.c_str(),0600)==0,"create a non-regular checkpoint fixture");
    const auto check=[&](const ReturnCitySlot& slot,unsigned target,const std::filesystem::path& path,const char* expected){
        const auto revision=surface.worldRevision(),digest=surface.installedSceneDigest();
        const auto* state=surface.cityPlaybackState();
        const bool opened=surface.openSavedCityContinuation(slot.campaign,target,path.string(),session,error);
        need(!opened&&error==expected,("expected "+std::string(expected)+", got "+error).c_str());
        need(surface.worldRevision()==revision&&surface.installedSceneDigest()==digest&&surface.cityPlaybackState()==state,
            "continuation refusal leaves the live city untouched");
        std::cout<<"GUARD "<<path.filename().string()<<' '<<expected<<'\n';
    };
    check(returnCitySlots[0],2,directory/"missing.emworld","world_io_read_bounds");
    check(returnCitySlots[0],2,bad,"world_checkpoint_checksum");
    check(returnCitySlots[0],2,qin,"campaign_saved_city_wrong_campaign");
    check(returnCitySlots[1],4,qinOpening,"campaign_saved_city_wrong_mission");
    check(returnCitySlots[0],2,shortFile,"world_checkpoint_framing");
    check(returnCitySlots[0],2,folder,"world_io_read_bounds");
    check(returnCitySlots[0],2,fifo,"world_io_read_bounds");
    check(returnCitySlots[0],1,jin,"campaign_saved_city_not_continuation");
    check(returnCitySlots[0],3,jin,"campaign_mission_out_of_range");
    need(surface.openSavedCityContinuation(returnCitySlots[0].campaign,2,jin.string(),session,error),error.c_str());
    need(surface.campaignCityView()&&surface.campaignCityView()->mission==2,"direct surface API opens the verified continuation");
}

void stockReturnCityWarehouse(game_lab::AppMapSurface& surface,game_lab::AppCityPlayback& player,
    const game_lab::ResourceRoot& root,const std::filesystem::path& path){
    using namespace game_lab;
    const auto& c=*surface.cityPlaybackState()->buildingContext;
    const auto side=*c.activeSide,base=*c.cropBase;
    bool placed=false;
    for(unsigned y=0;y+3<=side&&!placed;++y)for(unsigned x=0;x+3<=side&&!placed;++x){
        bool dry=true;
        for(unsigned dy=0;dy<3;++dy)for(unsigned dx=0;dx<3;++dx){
            const size_t at=base+x+dx+228*(y+dy);
            dry&=c.terrain->at(at)==0x80&&!c.terrainOwners->at(at);
        }
        if(dry)placed=player.placeWarehouse(uint16_t(x),uint16_t(y));
    }
    need(placed,"place a real warehouse in the transitioned Qin source");
    std::string error;
    auto saved=player.appWorld(error);
    if(!saved)throw std::runtime_error(error);
    auto& city=saved->world.city;
    auto& links=*city.figures.buildings;
    const auto warehouse=std::find_if(links.begin(),links.end(),[](const auto& row){return row.second.type==54;});
    need(warehouse!=links.end(),"new warehouse is in the figure-side registry");
    // Test stock delivered through the production storage contract. The
    // checkpoint represents that delivery plus a pending victory choice.
    auto& link=warehouse->second;
    const auto workers=link.workers;
    link.workers=1;
    need(originalFigureWarehouseDeliver(link,10,200,*city.figures.goods)==200,"seed Qin warehouse timber");
    link.workers=workers;
    city.buildingContext->goods=city.figures.goods;
    city.buildingContext->buildingLinks=links;
    need(originalCombinedSyncBuildings(city).empty(),"synchronize seeded warehouse stock");
    city.goalCompletionObserved=true;
    saved->victoryProceeded=true;
    const auto receipt=writeOriginalAppWorldNew(path.string(),root.configuredDirectory(),*saved);
    need(receipt.state==OriginalWorldPublication::PublishedDurable,receipt.error.c_str());
}

int returnCityTest(const char* executable,const game_lab::ResourceRoot& root,const std::filesystem::path& directory){
    using namespace game_lab;
    AppCityPlaybackPreferences prefs;
    std::string error;
    need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    unsigned mappings=0,restored=0,required=0,failed=0;
    for(unsigned n=0;n<std::size(returnCitySlots);++n){
        const auto& slot=returnCitySlots[n];
        Bytes package;
        need(detail::readFile(root.resolve(slot.campaign),128u<<20,package),"read return-city package");
        need(originalCampaignSavedCitySourceMission(package,slot.target)==slot.source,"authored target-to-source link");
        ++mappings;
        std::cout<<slot.campaign<<" "<<slot.target<<" -> "<<slot.source<<std::endl;
        const auto opening=originalCampaignMission(package,0,&error,&root);
        need(bool(opening),error.c_str());
        const OriginalMapSource source{OriginalMapSourceKind::PakCity,slot.campaign,slot.campaign,opening->mapPart,0};
        AppMapSurface surface(root);
        AppCitySessionState session;
        session.crtRandom=1;
        auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);
        if(!player)throw std::runtime_error(error);
        if(n==1)writeReturnCity(directory/"qin-opening.emworld",root,*player);
        for(unsigned current=0;current<slot.source;++current){
            if(!player->step(player->status().intervalMs)){
                error="mission "+std::to_string(current)+" update "+player->status().refusal;
                break;
            }
            // Test precondition only. Enter the next authored city through
            // the production transition without playing each victory goal.
            auto state=player->appWorld(error);
            if(!state)throw std::runtime_error(error);
            state->world.city.goalCompletionObserved=true;
            state->victoryProceeded=true;
            player=AppCityPlayback::fromAppWorld(surface,*state,0,&session,error);
            if(!player)throw std::runtime_error(error);
            if(!player->startNextCampaignCity(2)){
                error="mission "+std::to_string(current+1)+" entry "+surface.cityPlaybackError();
                break;
            }
        }
        if(!error.empty()){
            std::cout<<"  SOURCE BLOCKED "<<error<<std::endl;
            failed+=slot.required;
            continue;
        }
        const auto view=surface.campaignCityView();
        need(view&&view->mission==slot.source,"active checkpoint source matches the authored slot");
        const auto sourcePath=(directory/("source-"+std::to_string(n)+".emworld")).string();
        const auto targetPath=(directory/("target-"+std::to_string(n)+".emworld")).string();
        if(n==1)stockReturnCityWarehouse(surface,*player,root,sourcePath);
        else writeReturnCity(sourcePath,root,*player);
        const auto index=std::to_string(n);
        const auto runChild=[&](const char* mode){
            const auto pid=fork();
            need(pid>=0,"fork a return-city process");
            if(!pid){execl(executable,executable,mode,index.c_str(),sourcePath.c_str(),targetPath.c_str(),static_cast<char*>(nullptr));_exit(42);}
            int status=0;
            return waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0;
        };
        if(!runChild("--return-city-child")||!runChild("--return-city-reload")){
            std::cout<<"  CONTINUATION FAILED"<<std::endl;
            ++failed;
            continue;
        }
        if(slot.source+1==slot.target){
            // A separate, explicitly seeded transition. The manual checkpoint
            // path above must still work when the previous city is not live.
            need(slot.campaign==std::string(xiaTutorials)&&slot.source==4&&
                 player->placeHouse(43,69)&&player->placeWell(59,70),"build in Xia V before its live return");
            auto seed=player->appWorld(error);need(bool(seed),error.c_str());
            seed->world.city.goalCompletionObserved=true;
            player=AppCityPlayback::fromAppWorld(surface,*seed,0,&session,error);need(bool(player),error.c_str());
            need(!player->startNextCampaignCity(2)&&player->proceedCampaignVictory(),"return needs settled victory");
            const auto before=player->appWorld(error);need(bool(before),error.c_str());
            const auto revision=surface.worldRevision();
            surface.setCityPublicationProbe([](const char* point){
                if(std::string(point)=="campaign_before_publish")throw std::runtime_error("return rollback");
            });
            need(!player->startNextCampaignCity(2)&&surface.cityPlaybackError()=="campaign_transition_exception"&&
                 surface.worldRevision()==revision&&surface.pendingCampaignChoice()==AppCampaignChoice::EnterCity,
                 "failed live return must leave the settled city retryable");
            surface.setCityPublicationProbe({});
            need(player->startNextCampaignCity(2),surface.cityPlaybackError().c_str());
            const auto after=player->appWorld(error);need(bool(after),error.c_str());
            const auto mission=originalCampaignMissionData(package,slot.target,&error,&root);need(bool(mission),error.c_str());
            compareReturnCityEntry(*before,*after,slot,*mission);
            const auto bytes=encodeOriginalAppWorld(*after,error);need(bool(bytes),error.c_str());
            const auto loaded=decodeOriginalAppWorld(*bytes,error);need(bool(loaded),error.c_str());
            player=AppCityPlayback::fromAppWorld(surface,*loaded,0,&session,error);need(bool(player),error.c_str());
            need(surface.campaignCityView()->mission==slot.target,"Xia VI active after live return and reload");
            for(unsigned tick=0;tick<returnCityUpdates;++tick)stepCampaign(*player);
            std::cout<<"  SEEDED Xia V to VI live city, rollback, v2 reload and 12 updates"<<std::endl;
        }
        ++restored;
        required+=slot.required;
        std::cout<<"  RESTORED + "<<returnCityUpdates<<" updates + reload from "
            <<(slot.source?"authored mission transition with test-seeded victory":"a cold-start mission-zero checkpoint")
            <<(n==1?" and a test-stocked player warehouse":"")<<std::endl;
    }
    std::cout<<"RETURN CITY mappings "<<mappings<<"/6, restored and advanced "<<restored<<"/6\n";
    if(required!=2)return 1;
    returnCityGuards(root,directory);
    std::cout<<"RETURN CITY guards 4/4 required, 9/9 total\n";
    return failed?1:0;
}
struct DynastyBuildingCase {
    uint16_t type;
    uint8_t side;
    uint16_t image;
    int8_t employment;
    uint8_t input, output, secondary=0;
};
constexpr DynastyBuildingCase dynastyCases[]={
    {37,3,0x44b,1,0,8}, {39,3,0x442,1,0,11}, {41,3,0x444,1,10,16},
    {237,2,0x43b,0,13,13}, {26,1,0x432,0,0,13},
    {238,2,0x43d,0,14,14}, {27,1,0x434,0,0,14},
    {42,2,0x447,1,11,23,18}, {45,2,0x44a,1,19,27}, {46,2,0x4ae,1,17,26},
    {48,3,0x440,4,0,29}, {49,3,0x441,4,27,29},
    {213,3,0x411,5,0,0}, {75,4,0x413,5,0,0},
    {116,1,0x402,-1,0,0}, {117,2,0x403,-1,0,0}, {118,1,0x404,-1,0,0},
    {120,3,0x406,-1,0,0}, {121,4,0x407,-1,0,0}, {111,2,0x408,-1,0,0}, {113,3,0x408,-1,0,0},
    {64,2,0x41e,2,23,0}, {70,2,0x418,2,13,0},
};
constexpr unsigned dynastyUpdates=100;

void advanceDynasty(game_lab::AppCityPlayback& player){
    const auto start=player.status().updates;
    for(unsigned n=1;n<=dynastyUpdates;++n)
        if(!player.step(uint64_t(n)*player.status().intervalMs))
            throw std::runtime_error("dynasty update "+std::to_string(start+n)+" "+player.status().refusal);
    need(player.status().updates==start+dynastyUpdates&&player.status().refusal.empty(),"all Dynasty updates admitted");
}

bool dynastyDrySite(const game_lab::OriginalBuildingUpdateContext& city,unsigned x,unsigned y,
                    unsigned width,unsigned height,bool salt=false){
    if(x+width>*city.activeSide||y+height>*city.activeSide)return false;
    for(unsigned dy=0;dy<height;++dy)for(unsigned dx=0;dx<width;++dx){
        const size_t at=*city.cropBase+x+dx+228*(y+dy);
        const auto flags=city.terrain->at(at);
        if(city.terrainOwners->at(at)||(salt?(flags&0x41048u)!=0x40000u:flags!=0x80))return false;
    }
    return true;
}

void checkDynastyBuilding(const game_lab::OriginalCombinedState& city,size_t slot,
                          const DynastyBuildingCase& spec,const game_lab::SG3Archive& archive){
    using namespace game_lab;
    const auto& state=city.buildings.at(slot).state;
    const auto& f=state.building;
    const auto& c=*city.buildingContext;
    const auto& link=city.figures.buildings->at(slot);
    const std::string label=std::to_string(spec.type);
    need(f.type==spec.type&&f.size==spec.side&&link.type==spec.type,("Dynasty footprint "+label).c_str());
    need(originalBuildingEmploymentCategory(spec.type)==spec.employment,("Dynasty category "+label).c_str());
    const auto image=bindOriginalBuildingBaseImage(f,"DATA/China_General.sg3",archive);
    need(image&&image->imageCode==spec.image,("Dynasty image group "+label).c_str());
    for(unsigned dy=0;dy<spec.side;++dy)for(unsigned dx=0;dx<spec.side;++dx){
        const size_t at=*c.cropBase+f.x+dx+228*(f.y+dy);
        need(c.terrainOwners->at(at)==slot&&c.resourceGrowth->surface.image.at(at)==
            ((image->tileset<<14)|(image->physicalId-201)),("Dynasty image and owner cells "+label).c_str());
    }
    need(state.inputs.output==spec.output&&link.outputResource==spec.output,("Dynasty output "+label).c_str());
    if(originalDynastyWorkshop(spec.type)||originalDynastyOre(spec.type)||spec.type==48)
        need(state.production&&state.production->primaryResource==spec.input&&
            state.production->secondaryResource==spec.secondary,("Dynasty production inputs "+label).c_str());
    if(originalOrchardShed(spec.type))
        need(state.inputs.cropWorkers&&link.cropSearchComplete,("Dynasty orchard binding "+label).c_str());
    if(originalOrchardField(spec.type))
        need(state.inputs.industry&&link.cropDelivery,("Dynasty field state "+label).c_str());
    if(originalMarketGoodsStall(spec.type)){
        const auto descriptor=originalMarketStallDescriptor(spec.type);
        need(descriptor&&descriptor->resource==spec.input&&state.inputs.parentSlot&&state.inputs.stallResourceIndex,
             ("Dynasty stall descriptor "+label).c_str());
        const auto& parent=city.figures.buildings->at(*state.inputs.parentSlot);
        const auto& bay=parent.marketStorage->at(size_t(*state.inputs.stallResourceIndex));
        need(bay.resource==spec.input&&bay.capacity==400&&
             city.figures.goods->policies.at(*parent.storagePolicy).limit[spec.input]>=400,
             ("Dynasty stall bay "+label).c_str());
    }
}

void checkDynastyBuyer(const game_lab::OriginalCombinedState& city,size_t slot,
                      const game_lab::SG3Archive& people){
    using namespace game_lab;
    auto stall=city.buildings.at(slot).state;
    const unsigned type=stall.building.type;
    const unsigned resource=type==64?23:13,category=type==64?4:6,speech=type==64?268:259;
    const auto parent=*stall.inputs.parentSlot;
    auto figures=city.figures;
    auto context=*city.buildingContext;
    // Stock a test supplier on the buyer's road cell. The real market and
    // stall records come from placement. This exercises transfers without
    // depending on how long the opening takes to acquire workers and goods.
    const size_t supplier=3999,policy=context.goodsRecords->size()-1;
    need(!context.buildings->count(supplier)&&!context.goodsRecords->at(policy).alive,"unused supplier fixture slots");
    auto warehouse=stall.building;warehouse.type=54;warehouse.slot=supplier;
    context.buildings->emplace(supplier,warehouse);
    context.goodsRecords->at(policy)={int16_t(supplier),1,{}};
    OriginalFigureBuildingLink link;
    link.type=54;link.alive=1;link.storagePolicy=policy;link.roadAccess=1;link.roadDistance=1;
    link.roadX=warehouse.x;link.roadY=warehouse.y;
    link.storage=std::vector<OriginalStorageCompartment>{{resource,100,400}};
    figures.buildings->emplace(supplier,link);
    figures.goods->warehouse[resource]=100;
    figures.goods->unavailable[resource]=0;
    context.goods=figures.goods;context.buildingLinks=figures.buildings;
    context.stallHookRoadAccess.emplace();
    (*context.stallHookRoadAccess)[slot]={0,link.roadX,link.roadY,std::nullopt,true};
    (*context.poolHookRoadAccess)[supplier]=context.stallHookRoadAccess->at(slot);
    context.figures.emplace(2000);context.figureStationary.emplace();
    for(const auto& [id,f]:figures.figures)context.figures->at(id)=f;
    context.figureServices=figures.services;context.figureCellHeads=figures.cellHeads;context.freeFigureSlots=figures.freeSlots;
    context.figureSpeechCounters=figures.speechCounters;context.figureSpeechCounts=figures.speechCounts;
    context.stallSuppliers=true;context.freshFigureHeapZero=true;context.scenarioFigurePlacementCheck=false;
    const auto speechBefore=context.figureSpeechCounters->at(speech);
    const auto dispatch=originalBuildingStallSupplier(stall,context,resource);
    need(dispatch==OriginalBuildingUpdateBlocker::None&&stall.inputs.word30>0,
         ("Dynasty buyer "+std::to_string(type)+" dispatch "+originalBuildingUpdateBlockerName(dispatch)+
          ", stock status "+std::to_string(stall.inputs.supplierStatus.value_or(-1))).c_str());
    auto buyer=context.figures->at(size_t(stall.inputs.word30));
    need(buyer.type==24&&buyer.owner==int(slot)&&buyer.delivery==int(supplier)&&buyer.threat==category&&
        context.figureSpeechCounters->at(speech)==speechBefore+1,"buyer carries the DATA1024 category and speech");
    figures.services=context.figureServices;figures.cellHeads=*context.figureCellHeads;figures.freeSlots=context.freeFigureSlots;
    figures.figures.at(buyer.slot)=buyer;
    figures.marketClockReads=std::vector<uint32_t>{123};
    figures.marketClockCursor=0;
    need(originalFigureMarketGoodsPickup(buyer,figures)==OriginalMarketPickup::Completed&&buyer.marketPickupAmounts[0]==100&&
        figures.goods->warehouse[resource]==0,"Dynasty buyer picks up and debits 100 units");
    const auto companion=std::find_if(figures.figures.begin(),figures.figures.end(),[&](const auto& entry){
        return entry.second.type==25&&entry.second.alive==1&&entry.second.leaderLink==int(buyer.slot);
    });
    need(companion!=figures.figures.end(),"goods pickup allocates a returning companion");
    figures.figures.at(buyer.slot).alive=2;
    figures.stallFoodPickupEmptyHypothesis=true;
    const auto delivered=originalMarketCompanionFirstUpdate(companion->second,{{39,&people}},&figures,0);
    need(delivered.state&&delivered.state->alive==2&&delivered.buildings&&
        delivered.buildings->at(parent).marketStorage->at(size_t(*stall.inputs.stallResourceIndex)).amount==100,
        "Dynasty companion credits the designated market bay");
}

int dynastyBuildingsTest(const char* executable,const game_lab::ResourceRoot& root,
                        const std::filesystem::path& directory,bool reload){
    using namespace game_lab;
    const auto archive=loadSG3(root.resolve("DATA/China_General.sg3"));
    if(reload){
        const auto saved=readReturnCity(directory,root);
        AppMapSurface surface(root);
        AppCitySessionState session;
        std::string error;
        auto player=AppCityPlayback::fromAppWorld(surface,saved,0,&session,error);
        if(!player)throw std::runtime_error(error);
        const auto& city=*surface.cityPlaybackState();
        unsigned found=0;
        for(const auto& [slot,b]:city.buildings)for(const auto& spec:dynastyCases)
            if(b.state.building.type==spec.type){
                checkDynastyBuilding(city,slot,spec,archive);
                ++found;
            }
        need(found>0,"reopened city contains Dynasty buildings");
        advanceDynasty(*player);
        std::cout<<"  fresh process checked "<<found<<" buildings and advanced "<<dynastyUpdates<<" updates\n";
        return 0;
    }
    AppCityPlaybackPreferences prefs;
    std::string error;
    need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    constexpr const char* campaigns[]={
        "2 Shang Dynasty.pak","3 Zhou Dynasty.pak","6 Magnificent Tang.pak","Steel Age.pak"
    };
    std::set<unsigned> passed;
    unsigned buyers=0;
    const auto people=loadSG3(root.resolve(std::string("DATA/")+originalFigureArchiveName(39)));
    for(const auto* name:campaigns){
        if(passed.size()==std::size(dynastyCases))break;
        const auto campaign=std::string("Campaigns/")+name;
        Bytes package;
        need(detail::readFile(root.resolve(campaign),128u<<20,package),"read Dynasty campaign package");
        const auto opening=originalCampaignMission(package,0,&error,&root);
        need(bool(opening),error.c_str());
        const OriginalMapSource source{OriginalMapSourceKind::PakCity,campaign,campaign,opening->mapPart,0};
        AppMapSurface surface(root);
        AppCitySessionState session;
        session.crtRandom=1;
        auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);
        if(!player)throw std::runtime_error(campaign+" "+error);
        const unsigned side=*surface.cityPlaybackState()->buildingContext->activeSide;
        std::vector<std::pair<unsigned,size_t>> placed;
        bool market=false;
        for(const auto& spec:dynastyCases){
            if(passed.count(spec.type))continue;
            const bool stall=originalMarketGoodsStall(spec.type);
            if(stall&&!market){
                for(unsigned y=1;y+7<side&&!market;++y)for(unsigned x=1;x+4<side&&!market;++x)
                    if(dynastyDrySite(*surface.cityPlaybackState()->buildingContext,x,y,4,7)){
                        bool road=true;
                        for(unsigned n=0;n<4&&road;++n)road=player->placeRoad(x+n,y+3);
                        market=road&&player->placeMarket(uint16_t(x),uint16_t(y));
                    }
                need(market,"place a market in the real campaign opening");
            }
            const auto& city=*surface.cityPlaybackState();
            const auto& c=*city.buildingContext;
            const auto before=*c.treasury;
            const auto price=c.buildingModels->at(spec.type)[0];
            const auto base=*c.cropBase;
            if(spec.type==26||spec.type==27||spec.type==237||spec.type==238){
                if(!c.empireProduction->at(spec.type==26||spec.type==237?13:14))continue;
            }
            const bool ore=spec.type==39||spec.type==41;
            const bool salt=spec.type==37;
            const auto depot=[&](unsigned x,unsigned y){
                return originalPlayerSmelterSite(c,uint16_t(x),uint16_t(y),spec.type,spec.side);
            };
            if(ore||salt){
                for(unsigned y=0;y+spec.side<=side;++y){
                    bool rejected=false;
                    for(unsigned x=0;x+spec.side<=side;++x)
                        if(dynastyDrySite(c,x,y,spec.side,spec.side)&&(!ore||!depot(x,y))){
                            const auto revision=surface.worldRevision();
                            need(!player->placeBuildingByType(spec.type,uint16_t(x),uint16_t(y))&&
                                surface.worldRevision()==revision,"ore building rejects a dry non-deposit site atomically");
                            rejected=true;
                            break;
                        }
                    if(rejected)break;
                }
            }
            size_t slot=0;
            if(stall){
                for(const auto& [id,b]:city.buildings)if(b.state.building.type==62){
                    const auto f=b.state.building;
                    if(player->placeBuildingByType(spec.type,f.x,f.y,1)){slot=id;break;}
                }
            }else for(unsigned y=0;y+spec.side<=side&&!slot;++y)for(unsigned x=0;x+spec.side<=side&&!slot;++x){
                if(!dynastyDrySite(c,x,y,spec.side,spec.side,salt)||(ore&&!depot(x,y)))continue;
                if(originalOrchardField(spec.type)){
                    const auto shed=std::find_if(placed.begin(),placed.end(),[&](auto item){return item.first==spec.type+211u;});
                    if(shed==placed.end())continue;
                    const auto& f=city.buildings.at(shed->second).state.building;
                    if(std::abs(int(f.x)-int(x))>3||std::abs(int(f.y)-int(y))>3)continue;
                }
                if(player->placeBuildingByType(spec.type,uint16_t(x),uint16_t(y),1))
                    slot=surface.cityPlaybackState()->buildingContext->terrainOwners->at(base+x+228*y);
            }
            if(!slot)continue;
            const auto& updated=*surface.cityPlaybackState();
            need(*updated.buildingContext->treasury==before-price,"placement debits the exact installed model price");
            checkDynastyBuilding(updated,slot,spec,archive);
            if(stall){
                checkDynastyBuyer(updated,slot,people);
                ++buyers;
                const auto f=updated.buildings.at(slot).state.building;
                const auto revision=surface.worldRevision();
                need(!player->placeBuildingByType(spec.type,f.x,f.y)&&surface.worldRevision()==revision,
                    "repeat stall conversion is atomic");
            }
            placed.emplace_back(spec.type,slot);
            passed.insert(spec.type);
        }
        if(placed.empty())continue;
        std::cout<<campaign<<" placed";
        for(const auto& entry:placed)std::cout<<' '<<entry.first;
        std::cout<<std::endl;
        advanceDynasty(*player);
        const auto path=directory/(std::filesystem::path(name).stem().string()+".emworld");
        writeReturnCity(path,root,*player);
        const auto pid=fork();
        need(pid>=0,"fork fresh Dynasty checkpoint reader");
        if(!pid){execl(executable,executable,"--dynasty-buildings-reload",path.c_str(),static_cast<char*>(nullptr));_exit(42);}
        int status=0;
        need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh Dynasty reload passed");
    }
    std::cout<<"DYNASTY BUILDINGS "<<passed.size()<<'/'<<std::size(dynastyCases)<<'\n';
    for(const auto& spec:dynastyCases)if(!passed.count(spec.type))std::cerr<<"No placement for type "<<spec.type<<'\n';
    std::cout<<"DYNASTY BUYERS "<<buyers<<"/2 dispatch, pickup and credit\n";
    return passed.size()==std::size(dynastyCases)&&buyers==2?0:1;
}
constexpr std::array<unsigned,8> specialTypes{{56,110,123,130,202,203,210,232}};

std::set<unsigned> checkSpecialBuildings(const game_lab::AppMapSurface& surface){
    using namespace game_lab;
    const auto& city=*surface.cityPlaybackState();const auto& c=*city.buildingContext;
    std::set<unsigned> types;
    const auto checkRoad=[&](size_t at){return (c.terrain->at(at)&0x40)&&c.movement->cells.at(at)==4;};
    for(const auto& [slot,b]:city.buildings){
        const auto& f=b.state.building;const auto& i=b.state.inputs;
        if(!originalBuildingSpecialSite(f.type))continue;
        const size_t at=*c.cropBase+f.x+228u*f.y;
        const auto orientation=f.imageInputs->marketOrientation.value();
        need((i.alive==1||i.alive==3)&&c.terrainOwners->at(at)==slot,"special building retains its owner");
        types.insert(f.type);
        switch(f.type){
        case 56:{
            const auto& link=city.figures.buildings->at(slot);
            need(i.model>=0&&originalPlayerTradePartnerHasQuota(c,unsigned(i.model),true)&&
                link.traderFaction==i.model&&link.storage&&link.storage->size()==15&&
                c.goodsRecords->at(*link.storagePolicy).owner==int(slot),"quay binds eligible sea partner and storage");
            break;}
        case 110:
            need(c.statistics->alternateBuilding==int(slot)&&i.menagerieAnimals&&
                originalFootprintWidth(f)==(orientation&1?10:5)&&originalFootprintHeight(f)==(orientation&1?5:10),
                "Palace registry and both descriptor pieces");
            break;
        case 130:
            for(unsigned n=0;n<3;++n)
                need(checkRoad(at+(orientation&1?456+n:2+228*n)),"City Gate preserves its road");
            break;
        case 203:{
            auto irrigation=c;
            auto& pump=irrigation.buildingInputs->at(slot);
            pump.workers=0;
            need(originalBuildingIrrigationStep(irrigation)==OriginalBuildingUpdateBlocker::None,"uncrewed irrigation pass");
            auto crop=f;crop.type=196;
            constexpr int outlets[]={456,227,-228,2};
            const size_t ditch=size_t(int64_t(at)+outlets[orientation]);
            need((irrigation.terrain->at(ditch)&0x800)!=0,"pump has an adjacent channel");
            crop.x=uint16_t((ditch-*c.cropBase)%228+1);
            crop.y=uint16_t((ditch-*c.cropBase)/228);
            crop.imageInputs->gridIndex=*c.cropBase+crop.x+228u*crop.y;
            const auto dry=originalBuildingCropForecast(crop,irrigation);
            const auto dryImage=irrigation.irrigation->image.at(ditch);
            pump.workers=10;
            need(originalBuildingIrrigationStep(irrigation)==OriginalBuildingUpdateBlocker::None&&
                irrigation.irrigation->image.at(ditch)+18==dryImage,"staffed pump floods a connected channel");
            const auto wet=originalBuildingCropForecast(crop,irrigation);
            need(dry&&wet&&*wet>*dry,"irrigation increases nearby farmland forecast");
            break;}
        case 210:{
            const auto& link=city.figures.buildings->at(slot);
            need(i.nextPart&&*i.nextPart>0&&link.nextBuilding==i.nextPart&&
                city.figures.buildings->at(size_t(*i.nextPart)).nextBuilding==int(slot),
                "Ferry reciprocal landing links survive");
            if(i.alive==1){
                const auto& peer=city.figures.buildings->at(size_t(*i.nextPart));
                const auto [x,y]=originalFerryApproach(link);const auto [tx,ty]=originalFerryApproach(peer);
                OriginalFigure walker;walker.type=11;walker.x=int16_t(x);walker.y=int16_t(y);
                walker.destinationX=int16_t(tx);walker.destinationY=int16_t(ty);
                need(originalFerryRoute(walker,city.figures)==std::vector<uint8_t>{originalFerryRouteStep},
                    "Ferry provides a crossing between reciprocal approaches");
                auto figures=city.figures;
                walker.slot=figures.freeSlots.front();walker.alive=1;walker.movementMode=1;
                walker.cell=*c.cropBase+x+228*y;
                walker.subX=int16_t(20*x);walker.subY=int16_t(20*y);
                walker.next=figures.cellHeads.at(walker.cell);
                figures.cellHeads.at(walker.cell)=uint16_t(walker.slot);figures.figures.at(walker.slot)=walker;
                const auto crossed=originalFigureFollowRouteInContext(walker,6,figures.terrain.at(walker.cell),&figures);
                need(crossed.state&&crossed.state->x==tx&&crossed.state->y==ty&&
                    figures.cellHeads.at(crossed.state->cell)!=0,"Ferry route transfers a walker to the opposite cell list");
            }
            break;}
        case 232:need(checkRoad(at),"Residential Gate preserves its road");break;
        }
    }
    for(size_t at=0;at<51984;++at){
        if((c.terrain->at(at)&0x804)==0x800&&!c.terrainOwners->at(at)&&
            c.irrigation->image.at(at)>=c.irrigation->baseImage&&c.irrigation->image.at(at)<c.irrigation->baseImage+36)
            types.insert(202);
        if((c.terrain->at(at)&0x44)==0x44&&!c.terrainOwners->at(at)&&checkRoad(at)&&c.roadNetworks.at(at))
            types.insert(123);
    }
    return types;
}

void advanceSpecial(game_lab::AppCityPlayback& player){
    const auto start=player.status().updates;
    for(unsigned n=1;n<=100;++n)
        if(!player.step(uint64_t(n)*player.status().intervalMs))
            throw std::runtime_error("special building update "+std::to_string(start+n)+" "+player.status().refusal);
    need(player.status().updates==start+100&&player.status().refusal.empty(),"100 special building updates admitted");
}

int specialBuildingsTest(const char* executable,const game_lab::ResourceRoot& root,
        const std::filesystem::path& directory,const char* expected){
    using namespace game_lab;
    std::string error;
    if(expected){
        const auto saved=readReturnCity(directory,root);
        AppMapSurface surface(root);AppCitySessionState session;
        auto player=AppCityPlayback::fromAppWorld(surface,saved,0,&session,error);
        if(!player)throw std::runtime_error(error);
        const auto before=checkSpecialBuildings(surface);
        need(!before.empty()&&surface.installedSceneDigest()==std::stoull(expected),
            "fresh checkpoint preserves each special building and its image");
        advanceSpecial(*player);
        need(checkSpecialBuildings(surface)==before,"special buildings survive 100 updates after reopening");
        std::cout<<"  fresh process checked";for(auto type:before)std::cout<<' '<<type;
        std::cout<<" and advanced 100 updates\n";
        return 0;
    }
    AppCityPlaybackPreferences prefs;
    need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    std::set<unsigned> passed;
    for(const char* name:{"Naval Trade.pak","1 Xia Dynasty - Tutorials.pak","2 Shang Dynasty.pak",
                          "4 Qin Dynasty.pak","6 Magnificent Tang.pak","Steel Age.pak"}){
        if(passed.size()==specialTypes.size())break;
        const auto packageName=std::string("Campaigns/")+name;
        Bytes package;
        need(detail::readFile(root.resolve(packageName),128u<<20,package),"read special building campaign opening");
        const auto opening=originalCampaignMission(package,0,&error,&root);
        need(bool(opening),error.c_str());
        const OriginalMapSource source{OriginalMapSourceKind::PakCity,packageName,packageName,opening->mapPart,0};
        AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
        auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,2,session,error);
        if(!player)throw std::runtime_error(packageName+" "+error);
        const auto context=[&]() -> const OriginalBuildingUpdateContext& {return *surface.cityPlaybackState()->buildingContext;};
        const int side=int(*context().activeSide);
        const size_t base=*context().cropBase;
        const auto index=[&](int x,int y){return base+size_t(x)+228u*size_t(y);};
        const auto dry=[&](int x,int y,int w,int h){
            return x>=0&&y>=0&&x+w<=side&&y+h<=side&&dynastyDrySite(context(),unsigned(x),unsigned(y),unsigned(w),unsigned(h));
        };
        const auto road=[&](int x,int y){
            return x>=0&&y>=0&&x<side&&y<side&&context().terrain->at(index(x,y))==0xc0&&!context().terrainOwners->at(index(x,y));
        };
        const auto place=[&](unsigned type,int x,int y,unsigned o=0){
            return player->placeBuildingByType(uint16_t(type),uint16_t(x),uint16_t(y),o);
        };
        if(std::string_view(name)=="Naval Trade.pak"){
            // The opening has authored sea routes but starts with all sea
            // relations closed. Exercise that refusal, then open two authored
            // routes in a test-owned checkpoint to exercise partner selection.
            const auto revision=surface.worldRevision();
            bool checkedClosed=false;
            for(int y=1;y+4<side&&!checkedClosed;++y)for(int x=1;x+4<side&&!checkedClosed;++x)
                for(unsigned o=0;o<4&&!checkedClosed;++o){
                    const auto [dx,dy]=originalQuayLanding[o];
                    if(!dry(x,y,4,4)||!originalPlayerShoreSite(context(),x+dx,y+dy,o))continue;
                    need(!place(56,x,y,o)&&surface.worldRevision()==revision,"quay refuses a valid shore with no trading partner");
                    checkedClosed=true;
                }
            need(checkedClosed,"Naval Trade provides a valid quay shore");
            auto fixture=player->appWorld(error);
            need(bool(fixture),error.c_str());
            auto& c=*fixture->world.city.buildingContext;
            unsigned opened=0;
            for(auto& p:c.trade->partners){
                if(p.sea!=1||!p.alive||!p.enabled||p.blocked&4)continue;
                if(std::none_of(p.quota.begin()+1,p.quota.end(),[](unsigned quota){return quota>0;}))continue;
                p.relationship=0;
                p.relations[size_t(c.statistics->currentFaction)].previousState=0;
                if(++opened==2)break;
            }
            need(opened==2,"Naval Trade provides two sea partners with authored quotas");
            auto restored=AppCityPlayback::fromAppWorld(surface,*fixture,0,&session,error);
            if(!restored)throw std::runtime_error(error);
            player=std::move(restored);
        }
        std::set<unsigned> placed;
        for(unsigned type:specialTypes){
            if(type==202||passed.count(type))continue;
            bool done=false;
            for(int y=3;y<side-10&&!done;++y)for(int x=3;x<side-10&&!done;++x){
                if(type==110){
                    if(!dry(x,y,10,5))continue;
                    done=place(type,x,y,1);
                    if(done){
                        const auto rev=surface.worldRevision();
                        need(!place(type,x+10,y,1)&&surface.worldRevision()==rev,"duplicate Palace refused atomically");
                    }
                }else if(type==130){
                    if(!road(x+2,y)||!road(x+2,y+1)||!road(x+2,y+2)||!dry(x,y,2,3)||!dry(x+3,y,2,3))continue;
                    for(int dx:{0,1,3,4})need(place(129,x+dx,y+1),"place City Gate wall fixture");
                    done=place(type,x,y);
                    need(done,"place City Gate over city wall and road");
                }else if(type==232){
                    if(road(x,y))done=place(type,x,y);
                }else if(type==123){
                    if((context().terrain->at(index(x,y))&0x1004c)!=4)continue;
                    for(unsigned o=0;o<4&&!done;++o){
                        const auto [dx,dy]=originalShoreOutward[o];
                        if(!dry(x-dx,y-dy,1,1)&&!road(x-dx,y-dy))continue;
                        int n=0;
                        while(n<7&&x+n*dx>=1&&y+n*dy>=1&&x+n*dx<side-1&&y+n*dy<side-1&&
                              (context().terrain->at(index(x+n*dx,y+n*dy))&0x1004c)==4)++n;
                        const int xx=x+n*dx,yy=y+n*dy;
                        if(!n||(!dry(xx,yy,1,1)&&!road(xx,yy)))continue;
                        if(!road(x-dx,y-dy)&&!player->placeRoad(uint16_t(x-dx),uint16_t(y-dy)))continue;
                        if(!road(xx,yy)&&!player->placeRoad(uint16_t(xx),uint16_t(yy)))continue;
                        done=place(type,x,y,o);
                        if(done){
                            const auto label=context().roadNetworks.at(index(xx,yy));
                            need(label&&label==context().roadNetworks.at(index(x-dx,y-dy)),"bridge joins the bank networks");
                            auto route=originalFigureEngineRoute(*context().movement,x-dx,y-dy,xx,yy,4,4);
                            need(route&&route->size()==size_t(n+1),"bridge gives walkers a direct crossing");
                        }
                    }
                }else for(unsigned o=0;o<4&&!done;++o){
                    if(type==56){
                        const auto [dx,dy]=originalQuayLanding[o];
                        const bool eligible=std::any_of(context().trade->partners.begin(),context().trade->partners.end(),
                            [&](const auto& p){return originalPlayerTradePartnerHasQuota(context(),size_t(&p-context().trade->partners.data()),true);});
                        if(!eligible||!dry(x,y,4,4)||
                           !originalPlayerShoreSite(context(),x+dx,y+dy,o))continue;
                        const auto rev=surface.worldRevision();
                        need(!player->placeTradingQuay(uint16_t(x),uint16_t(y),22,o)&&surface.worldRevision()==rev,"quay refuses invalid partner");
                        done=place(type,x,y,o);
                        if(done){
                            unsigned first=0;
                            while(!originalPlayerTradePartnerHasQuota(context(),first,true))++first;
                            const size_t slot=context().terrainOwners->at(index(x,y));
                            need(context().buildingInputs->at(slot).model==int(first),"automatic quay selection uses first eligible sea partner");
                            const auto version=surface.worldRevision();
                            need(!player->placeTradingQuay(uint16_t(x),uint16_t(y),first,o)&&surface.worldRevision()==version,
                                "quay rejects partner with an existing depot");
                        }
                    }else if(type==203){
                        constexpr int ox[]={0,-1,0,2},oy[]={2,1,-1,0};
                        if(!originalPlayerShoreSite(context(),x,y,o)||!dry(x+ox[o],y+oy[o],1,1))continue;
                        done=place(type,x,y,o);
                        if(done){
                            const int xx=x+ox[o],yy=y+oy[o];
                            need(place(202,xx,yy),"place irrigation channel at pump outlet");
                            placed.insert(202);
                        }
                    }else if(originalPlayerFerryOpposite(context(),x,y,o))done=place(type,x,y,o);
                }
            }
            if(done)placed.insert(type);
        }
        if(placed.empty())continue;
        std::cout<<packageName<<" placed";for(auto type:placed)std::cout<<' '<<type;
        std::cout<<std::endl;
        for(int y=1;y+5<side;++y)for(int x=1;x+5<side;++x)if(dry(x,y,4,4)){
            const auto revision=surface.worldRevision();
            for(unsigned type:{56,123,130,203,210,232})
                need(!place(type,x,y)&&surface.worldRevision()==revision,"special tool rejects inland dry site atomically");
            x=side;y=side;
        }
        for(size_t at=base;at<51984;++at)if((context().terrain->at(at)&0x4c)==4){
            const auto revision=surface.worldRevision();
            need(!place(202,int((at-base)%228),int((at-base)/228))&&surface.worldRevision()==revision,
                "ditch refuses water atomically");break;
        }
        need(checkSpecialBuildings(surface)==placed,"placed special building state");
        advanceSpecial(*player);
        need(checkSpecialBuildings(surface)==placed,"special buildings survive first 100 updates");
        const auto path=directory/(std::filesystem::path(name).stem().string()+".emworld");
        writeReturnCity(path,root,*player);
        const auto digest=std::to_string(surface.installedSceneDigest());
        const auto pid=fork();
        need(pid>=0,"fork fresh special checkpoint reader");
        if(!pid){execl(executable,executable,"--special-buildings-reload",path.c_str(),digest.c_str(),static_cast<char*>(nullptr));_exit(42);}
        int status=0;
        need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh special checkpoint reload passed");
        passed.insert(placed.begin(),placed.end());
    }
    std::cout<<"SPECIAL BUILDINGS "<<passed.size()<<'/'<<specialTypes.size()<<'\n';
    for(auto type:specialTypes)std::cout<<"  type "<<type<<' '<<passed.count(type)<<"/1\n";
    return passed.size()==specialTypes.size()?0:1;
}

}
int main(int argc,char** argv){try{
    if(argc==2&&std::string(argv[1])=="--walker-turn-test"){
        const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!directory||!*directory){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        return walkerTurnTest(game_lab::ResourceRoot::fromAbsolute(directory));
    }
    if((argc==3&&std::string(argv[1])=="--special-buildings-test")||
       (argc==4&&std::string(argv[1])=="--special-buildings-reload")){
        const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!directory||!*directory){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        return specialBuildingsTest(argv[0],game_lab::ResourceRoot::fromAbsolute(directory),argv[2],
            argc==4?argv[3]:nullptr);
    }
    if(argc==3&&(std::string(argv[1])=="--dynasty-buildings-test"||std::string(argv[1])=="--dynasty-buildings-reload")){
        const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!directory||!*directory){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        const auto root=game_lab::ResourceRoot::fromAbsolute(directory);
        return dynastyBuildingsTest(argv[0],root,argv[2],std::string(argv[1])=="--dynasty-buildings-reload");
    }
    if(argc==2&&std::string(argv[1])=="--mission-construction-test"){
        const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!directory||!*directory){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        return missionConstructionTest(game_lab::ResourceRoot::fromAbsolute(directory));
    }
    if(argc>=2&&(std::string(argv[1])=="--return-city-test"||std::string(argv[1])=="--return-city-child"||
        std::string(argv[1])=="--return-city-reload")){
        const char* directory=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!directory||!*directory){std::cout<<"{\"skipped\":true}\n";return 0;}
        const auto root=game_lab::ResourceRoot::fromAbsolute(directory);
        if(argc==3&&std::string(argv[1])=="--return-city-test")return returnCityTest(argv[0],root,argv[2]);
        if(argc==5){
            const auto index=std::stoul(argv[2]);
            if(index<std::size(returnCitySlots))return returnCityChild(root,returnCitySlots[index],argv[3],argv[4],
                std::string(argv[1])=="--return-city-reload");
        }
        throw std::runtime_error("return-city test arguments");
    }
    if(argc==3&&std::string(argv[1])=="--non-qin-playthrough-test")return xiaPlaythrough(argv[0],argv[2],XiaStage::Opening);
    if(argc==3&&std::string(argv[1])=="--non-qin-playthrough-child")return xiaPlaythrough(argv[0],argv[2],XiaStage::Growing);
    if(argc==3&&std::string(argv[1])=="--xia-develop-iii")return xiaPlaythrough(argv[0],argv[2],XiaStage::DevelopIII);
    if(argc==3&&std::string(argv[1])=="--xia-iii-won")return xiaPlaythrough(argv[0],argv[2],XiaStage::WonIII);
    if(argc==3&&std::string(argv[1])=="--xia-food-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::FoodIV);
    if(argc==3&&std::string(argv[1])=="--xia-food-paused")return xiaPlaythrough(argv[0],argv[2],XiaStage::PausedFoodIV);
    if(argc==3&&std::string(argv[1])=="--xia-hemudu-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::HemuduIV);
    if(argc==3&&std::string(argv[1])=="--xia-jade-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::JadeIV);
    if(argc==3&&std::string(argv[1])=="--xia-silk-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::SilkV);
    if(argc==3&&std::string(argv[1])=="--xia-woven-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::WovenV);
    if(argc==3&&std::string(argv[1])=="--xia-annual-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::AnnualV);
    if(argc==3&&std::string(argv[1])=="--xia-estates-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::EstatesV);
    if(argc==3&&std::string(argv[1])=="--xia-earned-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::WonV);
    if(argc==3&&std::string(argv[1])=="--xia-return-vi")return xiaPlaythrough(argv[0],argv[2],XiaStage::ReturnVI);
    if(argc==3&&std::string(argv[1])=="--xia-won-vi")return xiaPlaythrough(argv[0],argv[2],XiaStage::WonVI);
    if(argc==3&&std::string(argv[1])=="--xia-complete-vi")return xiaPlaythrough(argv[0],argv[2],XiaStage::CompleteVI);
    if(argc==3&&std::string(argv[1])=="--xia-meals-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::MealsV);
    if(argc==3&&std::string(argv[1])=="--xia-meals-wheat")return xiaPlaythrough(argv[0],argv[2],XiaStage::MealsWheatV);
    if(argc==3&&std::string(argv[1])=="--xia-meals-market")return xiaPlaythrough(argv[0],argv[2],XiaStage::MealsMarketV);
    if(argc==3&&std::string(argv[1])=="--xia-meals-elite")return xiaPlaythrough(argv[0],argv[2],XiaStage::MealsEliteV);
    if(argc==3&&std::string(argv[1])=="--xia-meals-final")return xiaPlaythrough(argv[0],argv[2],XiaStage::MealsFinalV);
    if(argc==3&&std::string(argv[1])=="--xia-import-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::ImportV);
    if(argc==3&&std::string(argv[1])=="--xia-imported-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::ImportedV);
    if(argc==3&&std::string(argv[1])=="--xia-settled-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::SettledV);
    if(argc==3&&std::string(argv[1])=="--xia-develop-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::DevelopV);
    if(argc==3&&std::string(argv[1])=="--xia-won-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::WonIV);
    if(argc==3&&std::string(argv[1])=="--xia-fresh-v")return xiaPlaythrough(argv[0],argv[2],XiaStage::FreshV);
    if(argc==3&&std::string(argv[1])=="--xia-trade-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::TradeIV);
    if(argc==3&&std::string(argv[1])=="--xia-develop-iv")return xiaPlaythrough(argv[0],argv[2],XiaStage::DevelopIV);
    if(argc==3&&std::string(argv[1])=="--xia-iv-carried")return xiaPlaythrough(argv[0],argv[2],XiaStage::CarriedIV);
    if(argc==3&&std::string(argv[1])=="--xia-ii-won")return xiaPlaythrough(argv[0],argv[2],XiaStage::WonII);
    if(argc==3&&std::string(argv[1])=="--xia-iii-carried")return xiaPlaythrough(argv[0],argv[2],XiaStage::CarriedIII);
    if(argc==3&&std::string(argv[1])=="--xia-millet-carried")return xiaPlaythrough(argv[0],argv[2],XiaStage::Millet);
    if(argc==3&&std::string(argv[1])=="--non-qin-playthrough-carried")return xiaPlaythrough(argv[0],argv[2],XiaStage::Carried);
    if(argc==3&&std::string(argv[1])=="--non-qin-playthrough-won")return xiaPlaythrough(argv[0],argv[2],XiaStage::Won);
    if(argc==3&&(std::string(argv[1])=="--shang-natural-playthrough-test"||std::string(argv[1])=="--shang-natural-playthrough-child"))
        return shangNaturalPlaythrough(argv[0],argv[2],std::string(argv[1])=="--shang-natural-playthrough-child");
    if(argc==3&&(std::string(argv[1])=="--zhou-natural-playthrough-test"||std::string(argv[1])=="--zhou-natural-playthrough-child"))
        return zhouNaturalPlaythrough(argv[0],argv[2],std::string(argv[1])=="--zhou-natural-playthrough-child");
    if(argc==3&&(std::string(argv[1])=="--han-natural-playthrough-test"||std::string(argv[1])=="--han-natural-playthrough-child"))
        return hanNaturalPlaythrough(argv[0],argv[2],std::string(argv[1])=="--han-natural-playthrough-child");
    if(argc==3&&(std::string(argv[1])=="--stall-test"||std::string(argv[1])=="--stall-child"||std::string(argv[1])=="--silk-child")){
    using namespace game_lab;const char* configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
    if(!configured||!*configured){std::cout<<"{\"skipped\":true}\n";return 0;}
    const auto root=ResourceRoot::fromAbsolute(configured);std::string error;
    const std::string file=argv[2];AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
    if(std::string(argv[1])=="--stall-child"||std::string(argv[1])=="--silk-child"){
        const auto bytes=readOriginalWorldCheckpointFile(file,configured,error);need(bool(bytes),error.c_str());
        const auto world=decodeOriginalAppWorld(*bytes,error);need(bool(world),error.c_str());
        auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
        const auto restored=player->appWorld(error);need(bool(restored),error.c_str());
        const auto* state=surface.cityPlaybackState();need(state!=nullptr,"restored state");
        unsigned pottery=0,linen=0,silk=0;for(const auto& entry:state->buildings){pottery+=entry.second.state.building.type==65;linen+=entry.second.state.building.type==67;silk+=entry.second.state.building.type==69;}
        need(std::string(argv[1])=="--silk-child"?silk>0:pottery&&linen,"converted stalls survive process restart");
        need(player->step(0),player->status().refusal.c_str());return 0;
    }
    AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
    const auto catalog=enumerateOriginalMapSources(root);bool done=false;unsigned boundCount=0,preparedCount=0,emptyCount=0;
    for(const auto& source:catalog.sources){if(source.kind!=OriginalMapSourceKind::SaveFile)continue;
        const auto bound=bindOriginalWorldSource(root,source.relativePath,error,true);if(!bound)continue;++boundCount;
        AppMapSurface candidate(root);AppCitySessionState local;local.crtRandom=17;
        AppCityPlayback player(candidate,bound->save,bound->payload,prefs,17,0,false,&local,false,&*bound);
        if(!player.prepared())continue;++preparedCount;
        const auto* state=candidate.cityPlaybackState();if(!state)continue;
        std::vector<OriginalBuildingFootprint> empty;
        for(const auto& entry:state->buildings)if(entry.second.state.building.type==62)empty.push_back(entry.second.state.building);
        emptyCount+=unsigned(empty.size());if(empty.size()<2)continue;
        const auto a=empty[0],b=empty[1];
        {
            AppMapSurface silkSurface(root);AppCitySessionState silkSession;silkSession.crtRandom=17;
            AppCityPlayback silk(silkSurface,bound->save,bound->payload,prefs,17,0,false,&silkSession,false,&*bound);
            need(silk.prepared(),"silk stall source prepared");
            const auto& before=*silkSurface.cityPlaybackState();const auto money=*before.buildingContext->treasury;
            const auto price=before.buildingContext->buildingModels->at(69)[0];
            need(silk.placeSilkStall(a.x,a.y),"convert empty stall to silk");
            const auto& after=*silkSurface.cityPlaybackState();const auto& input=after.buildings.at(a.slot).state.inputs;
            need(input.parentSlot&&input.stallResourceIndex&&*after.buildingContext->treasury==money-price,"silk stall retains parent and charges price");
            const auto& bay=after.figures.buildings->at(*input.parentSlot).marketStorage->at(size_t(*input.stallResourceIndex));
            need(bay.resource==24&&bay.amount==0,"silk stall reserves an empty silk compartment");
            const auto revision=silkSurface.worldRevision();need(!silk.placeSilkStall(a.x,a.y)&&silkSurface.worldRevision()==revision,"repeat silk conversion is atomic");
            const auto world=silk.appWorld(error);need(bool(world),error.c_str());const auto silkFile=file+".silk.emworld";
            const auto written=writeOriginalAppWorldNew(silkFile,configured,*world);need(written.state==OriginalWorldPublication::PublishedDurable,written.error.c_str());
            const auto pid=fork();need(pid>=0,"fork silk restore");if(!pid){execl(argv[0],argv[0],"--silk-child",silkFile.c_str(),static_cast<char*>(nullptr));_exit(42);}
            int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh process silk restore");
        }
        { // A separate control leaves the two existing stall checks unchanged.
            AppMapSurface foodSurface(root);AppCitySessionState foodSession;foodSession.crtRandom=17;
            AppCityPlayback food(foodSurface,bound->save,bound->payload,prefs,17,0,false,&foodSession,false,&*bound);
            need(food.prepared(),"food stall source prepared");
            const auto& before=*foodSurface.cityPlaybackState();const auto money=*before.buildingContext->treasury;
            const auto price=before.buildingContext->buildingModels->at(66)[0];
            const auto parentSlot=*before.buildings.at(a.slot).state.inputs.parentSlot;
            const auto policy=*before.figures.buildings->at(parentSlot).storagePolicy;
            const int limit=before.figures.goods->policies.at(policy).limit[28];
            need(food.placeFoodStall(a.x,a.y),"convert empty stall to food");
            const auto& after=*foodSurface.cityPlaybackState();const auto& input=after.buildings.at(a.slot).state.inputs;
            need(input.parentSlot&&input.stallResourceIndex&&*after.buildingContext->treasury==money-price,"food stall retains parent and charges price");
            const auto& bay=after.figures.buildings->at(*input.parentSlot).marketStorage->at(size_t(*input.stallResourceIndex));
            need(bay.resource==28&&bay.amount==0&&bay.capacity==800&&after.figures.goods->policies.at(policy).limit[28]==limit+800,
                 "food stall adds an empty 800-unit compartment and raises the parent order limit");
            const auto revision=foodSurface.worldRevision();
            need(!food.placeFoodStall(a.x,a.y)&&foodSurface.worldRevision()==revision,"repeat food conversion is atomic");
        }
        need(state->buildingContext&&state->buildingContext->treasury&&state->buildingContext->buildingModels,"construction ledger inputs");
        const auto treasury=*state->buildingContext->treasury;
        const auto potteryPrice=state->buildingContext->buildingModels->at(65)[0];
        const auto linenPrice=state->buildingContext->buildingModels->at(67)[0];
        std::map<size_t,uint16_t> preserved;
        for(const auto& entry:state->buildings)if(entry.second.state.building.type==66||entry.second.state.building.type==67)
            preserved[entry.first]=entry.second.state.building.type;
        const auto potteryParent=*state->buildings.at(a.slot).state.inputs.parentSlot;
        const auto potteryPolicy=*state->figures.buildings->at(potteryParent).storagePolicy;
        const int potteryLimit=state->figures.goods->policies.at(potteryPolicy).limit[25];
        need(player.placePotteryStall(a.x,a.y),"convert empty stall to pottery");
        need(candidate.cityPlaybackState()->figures.goods->policies.at(potteryPolicy).limit[25]==potteryLimit+400, "pottery stall raises the parent order limit by 400");
        const auto revision=candidate.worldRevision();
        need(!player.placePotteryStall(a.x,a.y)&&candidate.worldRevision()==revision,"repeat click has no effect");
        need(player.placeLinenStall(b.x,b.y),"convert empty stall to linen");
        state=candidate.cityPlaybackState();need(state&&*state->buildingContext->treasury==treasury-potteryPrice-linenPrice,"each conversion charges its model price once");
        for(const auto& entry:preserved)need(state->buildings.at(entry.first).state.building.type==entry.second,"existing occupied stalls remain unchanged");
        for(const auto& entry:std::array<std::pair<size_t,unsigned>,2>{{{a.slot,25},{b.slot,19}}}){
            const auto& input=state->buildings.at(entry.first).state.inputs;
            need(input.parentSlot&&input.stallResourceIndex&&*input.stallResourceIndex>=0,"new stall retains parent and bay index");
            const auto& parent=state->figures.buildings->at(*input.parentSlot);
            need(parent.marketStorage&&size_t(*input.stallResourceIndex)<parent.marketStorage->size()&&
                 parent.marketStorage->at(size_t(*input.stallResourceIndex)).resource==entry.second,"parent bay carries selected resource");
        }
        const auto world=player.appWorld(error);need(bool(world),error.c_str());
        const auto written=writeOriginalAppWorldNew(file,configured,*world);need(written.state==OriginalWorldPublication::PublishedDurable,written.error.c_str());
        const auto pid=fork();need(pid>=0,"fork stall restore");if(!pid){execl(argv[0],argv[0],"--stall-child",file.c_str(),static_cast<char*>(nullptr));_exit(42);}
        int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh process stall restore");done=true;break;
    }
    if(!done)std::cerr<<"bound="<<boundCount<<" prepared="<<preparedCount<<" empty="<<emptyCount<<"\n";
    need(done,"real save with two empty market stalls");std::cout<<"{\"stall_conversion\":true}\n";return 0;
}else if(argc==2&&std::string(argv[1])=="--metrics"){const char* root=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!root||!*root){std::cout<<"{\"skipped\":true}\n";return 0;}metrics(root);}
    else if(argc>=2&&(std::string(argv[1])=="--playback"||std::string(argv[1])=="--observed-draw-test")){const char* root=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!root||!*root){std::cout<<"{\"skipped\":true,\"reason\":\"EMPEROR_GAMEDATA_ROOT unset or empty\"}\n";return 0;}playback(root,std::vector<std::string>(argv+2,argv+argc),std::string(argv[1])=="--observed-draw-test");}
    else if(argc>=2&&(std::string(argv[1])=="--campaign-opening-test"||std::string(argv[1])=="--campaign-all-missions-test")){
        unsigned updates=100;
        if(argc==4&&std::string(argv[2])=="--updates")updates=parseUpdateCount(argv[3]);
        else if(argc!=2)throw std::runtime_error(std::string(argv[1])+" [--updates N]");
        const char* root=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!root||!*root){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        return campaignMissions(root,updates,std::string(argv[1])=="--campaign-all-missions-test");
    }else if(argc>=2&&(std::string(argv[1])=="--primary-metric"||std::string(argv[1])=="--refusal-census"||std::string(argv[1])=="--primary-one")){const char* root=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!root||!*root){std::cout<<"SKIP EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        const bool one=std::string(argv[1])=="--primary-one";int selected=-1;
        const bool stateHash=one&&argc==7&&std::string(argv[6])=="--state-hash";
        if(one){if((argc!=6&&!stateHash)||std::string(argv[4])!="--index")throw std::runtime_error("--primary-one --updates N --index 0..5 [--state-hash]");
            char* end=nullptr;const unsigned long value=std::strtoul(argv[5],&end,10);if(!end||*end||value>5)throw std::runtime_error("--index needs 0..5");selected=int(value);}
        unsigned updates=100;if((argc==4||one)&&std::string(argv[2])=="--updates")updates=parseUpdateCount(argv[3]);
        else if(argc!=2)throw std::runtime_error("--primary-metric [--updates N]");primaryMetric(root,updates,std::string(argv[1])=="--refusal-census",selected,stateHash);}
    else if(argc==2)authored(std::filesystem::absolute(argv[1]));else throw std::runtime_error("fixture directory or --metrics required");return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
