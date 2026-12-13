#include "app/map_surface.hpp"
#include "original_static_base_slice.hpp"
#include "original_pak.hpp"
#include "cg_image_conversion.hpp"
#include "asset_bytes.hpp"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace {
using namespace game_lab;
size_t checks=0;
void need(bool b,const char* message){++checks;if(!b)throw std::runtime_error(message);}
OriginalMapTerrain terrain(){OriginalMapTerrain t;t.activeSide=84;t.flags.assign(51984,0x80000);
    for(unsigned y=72;y<156;++y)for(unsigned x=72;x<156;++x)t.flags[y*228+x]=8;
    return t;
}
OriginalBuildingFootprint footprint(uint16_t type,uint8_t size,uint16_t x,uint16_t y,size_t slot){
    OriginalBuildingFootprint f;f.type=type;f.size=size;f.x=x;f.y=y;f.slot=slot;
    if(type==72)f.wellImageInputs=OriginalWellImageInputs{};return f;
}
OriginalBuildingProfile profile(std::vector<OriginalBuildingFootprint> f){OriginalBuildingProfile p;
    p.status=OriginalBuildingStatus::Complete;p.liveSizedRecords=f.size();p.footprints=std::move(f);return p;
}
SG3Archive archive(const std::filesystem::path& file){
    SG3Archive a;a.version=213;a.numImages=218;a.sprites.resize(a.numImages);a.bitmaps.resize(4);
    a.bitmaps[0].filename="China_Safety.bmp";a.bitmaps[1].filename="China_StorNDist.bmp";a.bitmaps[2].filename="China_Government2.bmp";
    std::vector<uint8_t> bytes;
    const auto add=[&](unsigned id,unsigned side,uint16_t color,unsigned bitmap,unsigned topRows){
        auto& s=a.sprites[id-1];s.width=int16_t(side*80-2);s.height=int16_t(side*40+topRows);
        s.type=30;s.tileSize=uint8_t(side);s.bitmapId=uint8_t(bitmap);s.uncompressedLength=side*side*3200;s.offset=uint32_t(bytes.size());
        for(unsigned i=0;i<s.uncompressedLength/2;++i){bytes.push_back(uint8_t(color));bytes.push_back(uint8_t(color>>8));}
        // Authored opaque rectangular top makes ordering visible even between
        // disjoint footprints; it is deliberately not an original asset.
        for(unsigned y=0;y<topRows;++y){unsigned left=unsigned(s.width);while(left){const unsigned count=std::min(254u,left);bytes.push_back(uint8_t(count));for(unsigned x=0;x<count;++x){bytes.push_back(uint8_t(color));bytes.push_back(uint8_t(color>>8));}left-=count;}}
        s.length=uint32_t(bytes.size())-s.offset;
    };
    add(201,2,0x03e0,0,20);add(202,5,0x7c00,1,120);add(203,1,0x001f,2,80);add(204,2,0x001f,0,120);
    for(unsigned id=205;id<=208;++id)add(id,1,0x03e0,1,0);add(209,2,0x001f,1,0);
    a.imageIndex[0x82]=201;a.imageIndex[0x83]=204;a.imageIndex[0x23]=202;a.imageIndex[0x92]=203;
    a.imageIndex[0x22]=205;a.imageIndex[0x2a]=209;
    a.bitmaps[3].filename="China_Entertainment.bmp";a.imageIndex[0xb0]=210;
    for(unsigned id=210;id<=217;++id){auto& s=a.sprites[id-1];s.type=256;s.width=100;s.height=100;s.bitmapId=3;s.offset=uint32_t(bytes.size());
        for(unsigned y=0;y<100;++y){bytes.push_back(100);for(unsigned x=0;x<100;++x){bytes.push_back(id==211?0x1f:0);bytes.push_back(id==211?0:0x7c);}}
        s.length=uint32_t(bytes.size())-s.offset;s.uncompressedLength=s.length;
    }
    auto& walker=a.sprites[217];walker.type=256;walker.width=100;walker.height=100;walker.offset=uint32_t(bytes.size());
    for(unsigned y=0;y<100;++y){
        bytes.push_back(255);bytes.push_back(20);bytes.push_back(80);
        // Only x=24 is a shadow. x=25 shares its expanded RGB but has bit 15 set.
        for(unsigned x=20;x<100;++x){bytes.push_back(x==24||x==25?0:1);bytes.push_back(x==25?0xfc:0x7c);}
    }
    walker.length=uint32_t(bytes.size())-walker.offset;
    std::ofstream out(file,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    need(bool(out),"authored companion written outside repository");return a;
}
// Independent sample: project the footprint CENTRE, not its draw cell, and
// compare every destination pixel with a direct physical SG3 decode.
void checkStaticStamp(const OriginalMapTerrain& t,const OriginalBuildingFootprint& f,const SG3Archive& a,
                      const std::string& path,const std::array<unsigned,4>& ids,unsigned scale=1){
    const FlatMapTurn turns[]={FlatMapTurn::North,FlatMapTurn::Clockwise,FlatMapTurn::Half,FlatMapTurn::Counterclockwise};
    OriginalMapCamera c;c.width=431;c.height=427;c.scale=scale;
    c.centerX=f.x+(f.size-1)*.5+.25;c.centerY=f.y+(f.size-1)*.5-.125;
    // Offset (-.25,+.125) through the four independent screen bases.
    const double dx[]={-15,5,15,-5},dy[]={-2.5,-7.5,2.5,7.5};
    for(unsigned i=0;i<4;++i){
        const auto sprite=decodeSG3Sprite(a,ids[i]-1,path);
        const auto& src=sprite.image;
        need(src.valid(),"direct static layer oracle must decode");
        const int left=int(std::floor(c.width*.5+dx[i]*scale+.5))-(40*f.size-1)*int(scale);
        const int top=int(std::floor(c.height*.5+dy[i]*scale+.5))+(20*f.size-int(src.height))*int(scale);
        std::vector<uint32_t> expected(size_t(c.width)*c.height);
        std::optional<std::pair<unsigned,unsigned>> sample;
        for(int y=0;y<int(c.height);++y)for(int x=0;x<int(c.width);++x){
            if(x<left||y<top)continue;
            const unsigned u=unsigned(x-left)/scale,v=unsigned(y-top)/scale;
            if(u>=src.width||v>=src.height)continue;
            const auto pixel=src.pixelsBGRA[size_t(v)*src.width+u];
            if(!(pixel>>24))continue;
            if(!sample)sample=std::make_pair(unsigned(x),unsigned(y));
            expected[size_t(y)*c.width+x]=pixel;
        }
        const auto result=renderOriginalStaticBaseSlice(t,{f},a,path,c,turns[i],sample);
        need(sample&&result.image.valid()&&result.decodedCells==size_t(f.size)*f.size&&
             result.image.pixelsBGRA==expected,"static layer changed sprite, direction, registration or clip");
        need(!result.hit.figure&&result.hit.slot==f.slot,"static layer failed to pick an opaque original pixel");
    }
}
void staticStampsAuthored(const OriginalMapTerrain& t,const SG3Archive& a,const std::string& path){
    auto well=footprint(72,2,39,43,23),mill=footprint(53,5,41,39,72);
    checkStaticStamp(t,well,a,path,{201,201,201,201},2);
    checkStaticStamp(t,mill,a,path,{202,202,202,202},2);
    OriginalMapCamera c;c.width=600;c.height=500;c.centerX=41;c.centerY=42;
    const auto turn=FlatMapTurn::Clockwise;
    // Opaque green and red tops overlap. A 180-degree turn reverses
    // their depth; ownership follows the topmost pixel, not input order.
    for(auto direction:{FlatMapTurn::Clockwise,FlatMapTurn::Counterclockwise}){
        const auto first=renderOriginalStaticBaseSlice(t,{well},a,path,c,direction);
        const auto second=renderOriginalStaticBaseSlice(t,{mill},a,path,c,direction);
        need(first.image.valid()&&second.image.valid(),"individual overlapping tops render");
        size_t j=0;
        while(j<first.image.pixelsBGRA.size()&&(!first.image.pixelsBGRA[j]||!second.image.pixelsBGRA[j]))++j;
        need(j<first.image.pixelsBGRA.size(),"mixed-size fixture needs a real overlap");
        const auto point=std::make_pair(unsigned(j%c.width),unsigned(j/c.width));
        const auto mixed=renderOriginalStaticBaseSlice(t,{well,mill},a,path,c,direction,point);
        const auto reverse=renderOriginalStaticBaseSlice(t,{mill,well},a,path,c,direction,point);
        const bool wellFront=direction==FlatMapTurn::Counterclockwise;
        need(mixed.image.valid()&&mixed.image.pixelsBGRA==reverse.image.pixelsBGRA&&
            mixed.image.pixelsBGRA[j]==(wellFront?0xff00ff00u:0xffff0000u)&&
            mixed.hit.slot==(wellFront?well.slot:mill.slot)&&mixed.hit.slot==reverse.hit.slot,
            "mixed-size scene draw and pick must follow turned depth");
    }
    const auto clear=renderOriginalStaticBaseSlice(t,{well},a,path,c,turn,std::make_pair(0u,0u));
    need(clear.image.valid()&&!clear.hit.slot,"empty pixel must not pick");
    auto duplicate=well;duplicate.slot++;
    need(!renderOriginalStaticBaseSlice(t,{well,duplicate},a,path,c,turn).image.valid()&&
         !renderOriginalStaticBaseSlice(t,{well,footprint(54,3,11,12,33)},a,path,c,turn).image.valid()&&
         !renderOriginalStaticBaseSlice(t,{well},a,path,c,static_cast<FlatMapTurn>(255)).image.valid()&&
         !renderOriginalStaticBaseSlice(t,{well},a,path,c,turn,std::make_pair(c.width,0u)).image.valid()&&
         !renderOriginalStaticBaseSlice(t,{well},a,path+".missing",c,turn).image.valid(),"bad layer must fail closed");
    c.zoom=.75;
    need(!renderOriginalStaticBaseSlice(t,{well},a,path,c,turn).image.valid(),"integer compositor cannot pretend fractional support");
}
void authored(const std::filesystem::path& temp){
    auto t=terrain();const auto a=archive(temp/"own.555");
    staticStampsAuthored(t,a,(temp/"own.555").string());
    for(unsigned side=1;side<=6;++side){auto f=footprint(72,uint8_t(side),3,4,0);
        const std::pair<uint32_t,uint32_t> expected[]={{3,4+side-1},{3,4},{3+side-1,4},{3+side-1,4+side-1}};
        for(unsigned v=0;v<4;++v)need(originalBuildingDrawCorner(f,2*v)==expected[v],"four exe view corners independently enumerated");
    }
    auto f=footprint(72,2,3,4,0);need(!originalBuildingDrawCorner(f,1)&&!originalBuildingDrawCorner(f,8),"unknown view codes refuse");
    auto p=profile({f,footprint(54,3,9,9,1)});p.liveSizedRecords=3;p.unplacedMarkers={{71,15,15,2}};
    const auto original=t.flags;auto scene=composeOriginalBuildingScene(t,p,a);
    need(scene.accepted&&scene.liveRecords==3&&scene.bindableRecords==1&&scene.placed.size()==1&&scene.placedCells==4,"only bound record stamped; live denominator retained");
    need(scene.withheldFootprints.size()==1&&scene.markers.size()==1&&t.flags==original,"withheld footprint and unknown-shape marker retained without source changes");
    const size_t origin=72;
    for(unsigned y=0;y<2;++y)for(unsigned x=0;x<2;++x){const size_t cell=(origin+4+y)*228+origin+3+x;
        need(scene.surface.image[cell]==(2u<<14)&&scene.surface.subTile[cell]==1&&scene.surface.draw[cell]==uint8_t(x+8*y+(x==0&&y==1?64:0)),"same image word,group side,column/row,and unique view0 corner stamped");
    }
    need(std::count_if(scene.surface.image.begin(),scene.surface.image.end(),[](auto n){return n;})==4,"no ground field renamed or unintended cells stamped");
    OriginalMapCamera c;c.width=600;c.height=500;c.centerX=3;c.centerY=4;c.outlines=false;
    auto overwritten=scene.surface;overwritten.image[(origin+5)*228+origin+3]=(2u<<14)|2u;
    auto unsafe=renderMapImageGridViewport(t,overwritten,{{2,&a,(temp/"own.555").string(),201}},c,MapImageGridOrder::View0DrawCorner);
    need(unsafe.image.valid()&&unsafe.stats.geometryUnsupported==3&&unsafe.stats.decodedCells==1,"overwritten draw corner refuses old base and preserves the newer cell accounting");
    for(unsigned scale:{1u,2u}){c.scale=scale;auto view=renderOriginalBuildingScene(t,scene,a,(temp/"own.555").string(),c);
        need(view.image.valid()&&view.bases.decodedCells==4&&view.bases.drawnBlocks==1&&view.bases.decodeFailures==0,"bound base decodes once through existing composite renderer");
        // Origin centre=(300,250); side2,height100 -> left221,top210 at1x.
        // The opaque top's first pixel is a direct anchor check, independent of
        // the compositor's formula or its own returned rectangle.
        const unsigned left=scale==1?221:142,top=scale==1?210:170;
        need(view.image.pixelsBGRA[top*c.width+left]==0xff00ff00u,"exe composite top-left differs from manual canvas-bottom-centre placement");
        need(view.placedRecords==1&&view.withheldRecords==2&&view.withheldOutlines==1&&view.unshapedMarkers==1,"view publishes explicit placed/withheld denominators");
    }
    c.scale=1;
    auto bad=renderOriginalBuildingScene(t,scene,a,(temp/"missing.555").string(),c);
    need(bad.image.valid()&&bad.bases.decodeFailures==4&&bad.bases.decodedCells==0,"failed payload never counted decoded or silently successful");
    c.centerX=83;c.centerY=83;auto culled=renderOriginalBuildingScene(t,scene,a,(temp/"own.555").string(),c);
    need(culled.bases.decodedCells==4&&culled.bases.culled==4,"offscreen payloads still validated");
    c.centerX=3;c.centerY=4;c.scale=0;need(!renderOriginalBuildingScene(t,scene,a,(temp/"own.555").string(),c).image.valid(),"invalid camera refuses whole view");c.scale=1;
    auto overlap=profile({f,footprint(72,2,4,4,1)});auto refused=composeOriginalBuildingScene(t,overlap,a);
    need(refused.accepted&&refused.placed.empty()&&refused.rejectedRecords==2&&refused.withheldFootprints.size()==2,"both overlapping records withheld without rebuild-order guess");
    auto malformed=p;malformed.status=OriginalBuildingStatus::UnsupportedTail;need(!composeOriginalBuildingScene(t,malformed,a).accepted,"partial saved table never presented as complete scene");
    for(uint32_t view:{1u,2u,4u,6u,8u,256u,UINT32_MAX}){
        auto rotated=p;rotated.savedView=view;
        const auto refusedView=composeOriginalBuildingScene(t,rotated,a);
        need(!refusedView.accepted&&refusedView.placed.empty()&&refusedView.surface.image.empty(),
             "whole saved scene refuses every nonzero view before emitting view0 buildings");
    }
    // Mixed-size disjoint footprints: size5 origin depth5,draw-corner depth9;
    // size1 origin/corner depth8. The size5 red top must be painted LAST.
    auto order=composeOriginalBuildingScene(t,profile({footprint(53,5,2,3,0),footprint(126,1,1,7,1)}),a);
    c.centerX=4;c.centerY=4;
    auto v=renderOriginalBuildingScene(t,order,a,(temp/"own.555").string(),c);
    need(v.image.valid()&&v.bases.decodedCells==26&&v.bases.drawnBlocks==1,"mixed-size scene accepts all26 cells");
    need(v.image.pixelsBGRA[160*c.width+80]==0xffff0000u,"view0 diagonal draw-corner order paints later large building over earlier small top");
    std::reverse(order.placed.begin(),order.placed.end());auto reordered=renderOriginalBuildingScene(t,order,a,(temp/"own.555").string(),c);
    need(reordered.image.pixelsBGRA==v.image.pixelsBGRA,"record enumeration does not change painter order");
    // Equal-depth disjoint base rectangles meet at a seam rather than overlap:
    // left green draw(3,5), right blue draw(5,3).
    auto right=footprint(72,2,5,2,1);right.wellImageInputs->byte6f=1;
    auto ties=composeOriginalBuildingScene(t,profile({f,right}),a);
    auto tied=renderOriginalBuildingScene(t,ties,a,(temp/"own.555").string(),c);
    need(tied.image.pixelsBGRA[200*c.width+200]==0xff00ff00u&&tied.image.pixelsBGRA[200*c.width+360]==0xff0000ffu,"equal-depth left/right bases keep their independent screen placement");
    for(uint8_t orientation:{uint8_t(0),uint8_t(1)}){
        auto market=footprint(59,1,20,20,10);market.width=orientation?7:4;market.height=orientation?4:7;market.imageInputs=OriginalBuildingImageInputs{};
        market.imageInputs->marketOrientation=orientation;market.imageInputs->savedView=0;
        market.imageInputs->marketRandom.resize(28);market.imageInputs->marketDraw.assign(28,0x15);
        for(unsigned i=0;i<28;++i)market.imageInputs->marketRandom[i]=uint8_t(i%4);
        auto marketProfile=profile({market});
        for(unsigned j=0;j<4;++j){auto stall=footprint(62,2,uint16_t(20+(orientation?(j/2)*5:(j%2)*2)),uint16_t(20+(orientation?(j%2)*2:(j/2)*5)),11+j);
            stall.imageInputs=OriginalBuildingImageInputs{};stall.imageInputs->randomByte=0;
            marketProfile.footprints[0].imageInputs->marketStalls[j]=uint32_t(stall.slot);marketProfile.footprints.push_back(stall);
        }
        marketProfile.liveSizedRecords=5;const auto composite=composeOriginalBuildingScene(t,marketProfile,a);
        need(composite.accepted&&composite.placed.size()==5&&composite.placedCells==28&&composite.rejectedRecords==0,"both market orientations share only their four exact referenced stall footprints");
        for(unsigned y=2;y<=4;++y)for(unsigned x=0;x<4;++x){const size_t cell=(origin+20+(orientation?x:y))*228+origin+20+(orientation?y:x);
            need(composite.surface.image[cell]==((2u<<14)|uint32_t(4+x))&&composite.surface.draw[cell]==0x55&&composite.surface.subTile[cell]==0,"market descriptor transpose uses per-cell random and preserves nonzero low draw bits");
        }
        auto missing=marketProfile;missing.footprints.pop_back();const auto refusedMarket=composeOriginalBuildingScene(t,missing,a);
        need(refusedMarket.placed.size()==3&&refusedMarket.withheldFootprints.size()==1,"market refuses an absent referenced stall without rejecting independent remaining records");
        OriginalBuildingObjectSource source{71,uint16_t(20+(orientation?2:0)),uint16_t(20+(orientation?0:2)),2,15,0,0,10,uint8_t(0)};
        marketProfile.objectBuildings.push_back(source);marketProfile.unplacedMarkers.push_back({71,source.x,source.y,15});++marketProfile.liveSizedRecords;
        const auto objects=composeOriginalBuildingScene(t,marketProfile,a);
        need(objects.overlayRecords==1&&objects.overlays.size()==10&&objects.overlayObjectsExpected==10&&objects.bindableRecords==6&&objects.markers.empty()&&objects.placedCells==28,
            "entertainment binds ten objects while retaining the parent market surface and removing only its marker");
        auto suppressedTerrain=t;suppressedTerrain.flags[(origin+source.y)*228+origin+source.x]|=0x100;
        const auto suppressed=composeOriginalBuildingScene(suppressedTerrain,marketProfile,a);
        need(suppressed.overlayRecords==0&&suppressed.overlays.empty()&&suppressed.markers.size()==1,"runtime suppression input outside the closed static domain retains the source marker");
        const uint8_t expectedRole[2][10]={{1,4,4,2,11,10,0,5,5,3},{1,7,7,0,8,9,2,6,6,3}};
        const unsigned expectedRow[]={0,1,2,3,4,7,8,9,10,11};
        const unsigned ids[]={210,211,212,213,215,215,214,214,217,217,216,216};
        const int offsets[12][2]={{-8,-53},{-8,-53},{31,-53},{-8,-33},{31,-53},{-8,-33},{32,-31},{-7,-53},{29,-64},{-7,-44},{31,-43},{-9,-64}};
        for(size_t i=0;i<10;++i){const auto& o=objects.overlays[i];const unsigned role=expectedRole[orientation][i],row=expectedRow[i];
            need(o.role==role&&o.physicalId==ids[role]&&o.offsetX==offsets[role][0]&&o.offsetY==offsets[role][1]&&o.mode==(role>=8?2:1),"literal role variant, signed offset and mode independently enumerated");
            need(o.anchorX==source.x+(orientation?row/4:row%4)&&o.anchorY==source.y+(orientation?row%4:row/4)&&o.depth.diagonal==unsigned(o.anchorX)+o.anchorY&&o.depth.column==o.anchorX,
                "descriptor anchors transpose independently of pixel offsets and sort by anchor cell");
        }
        for(unsigned kind=0;kind<7;++kind){auto bad=source;auto broken=a;
            if(kind==0)bad.parentSlot=3999;if(kind==1)bad.savedView.reset();if(kind==2)bad.savedView=2;if(kind==3)++bad.x;
            if(kind==4)broken.sprites[210].type=30;if(kind==5)broken.sprites[210].tileSize=1;if(kind==6)broken.bitmaps[3].filename="Unrelated.bmp";
            need(!bindOriginalEntertainmentOverlays(bad,marketProfile,broken),"object writer refuses missing parent/view, contradictory origin and non-object geometry/family");
        }
    }
    // Isolated authored command list: red object must follow its green cell,
    // but precede a blue surface top on the next diagonal. A final overlay pass
    // would overwrite that blue pixel. Cell centre(300,250), scan origin(261,230).
    auto ordered=composeOriginalBuildingScene(t,profile({footprint(126,1,10,10,1)}),a);
    const size_t cell=(origin+10)*228+origin+10;
    ordered.surface.image[cell]=(2u<<14)|4u;ordered.surface.draw[cell]=0x40;ordered.surface.subTile[cell]=0;
    ordered.overlays.push_back({"DATA/China_General.sg3",210,2,10,10,-8,-53,{20,10,1,0},1,1,2});
    c.centerX=10;c.centerY=10;c.width=600;c.height=500;
    for(unsigned scale:{1u,2u}){c.scale=scale;const auto view=renderOriginalBuildingScene(t,ordered,a,(temp/"own.555").string(),c);
        const unsigned left=scale==1?253:206,top=scale==1?177:104;
        need(view.image.valid()&&view.overlayDecoded==1&&view.overlayDrawn==1&&view.overlayDecodeFailures==0&&view.image.pixelsBGRA[top*c.width+left]==0xffff0000u,
            "object top-left adds signed offsets to scan origin at both scales");
        need(view.image.pixelsBGRA[top*c.width+left-1]!=0xffff0000u&&view.image.pixelsBGRA[(top-1)*c.width+left]!=0xffff0000u,"object rectangle is neither centred nor shifted by animation metadata");
    }
    c.scale=1;ordered.surface.image[cell+228]=(2u<<14)|2u;ordered.surface.draw[cell+228]=0x40;
    auto orderView=renderOriginalBuildingScene(t,ordered,a,(temp/"own.555").string(),c);
    need(orderView.image.pixelsBGRA[200*c.width+270]==0xff0000ffu,"later surface cell occludes earlier object; objects cannot be a final pass");
    {
        // Native overlap regression, not an original priority claim. Both the
        // body and roof paint the same pixels; only painter order changes.
        auto query=ordered;
        std::vector<uint16_t> owners(t.flags.size());
        owners[cell+228]=41;
        const auto companion=(temp/"own.555").string();
        for(unsigned scale:{1u,2u})for(bool inFront:{false,true})for(bool artPresent:{true,false}){
            c.scale=scale;
            query.overlays[0]={"DATA/SprMain.sg3",218,38,10,uint16_t(10+inFront),
                -8+40*int(inFront),-53-20*int(inFront),{unsigned(20+inFront),10,3,0},0,4,81};
            const std::vector<MapImageGridTileset> tiles{
                {2,&a,companion,201},{38,&a,artPresent?companion:(temp/"absent.555").string(),1}};
            DecodedImage raster;raster.width=c.width;raster.height=c.height;
            raster.pixelsBGRA.resize(size_t(c.width)*c.height);
            OriginalBuildingSceneView paint;
            need(renderOriginalSceneOverlays(t,query,tiles,c,paint,raster),"authored body and roof can render");
            for(bool transparent:{false,true}){
                // Scaled offsets relative to the same centered cell.
                const int x=300+(transparent?-30:-20)*int(scale),y=250-50*int(scale);
                OriginalScenePointPick hit{x,y,&owners};
                OriginalBuildingSceneView pick;
                const bool showBody=inFront&&artPresent&&!transparent;
                need(renderOriginalSceneOverlays(t,query,tiles,c,pick,raster,nullptr,nullptr,false,&hit)&&
                    hit.hit.slot==(showBody?81u:41u)&&hit.hit.figure==showBody,
                    "overlap picks top opaque pixel; transparency or missing walker art falls through");
                need(raster.pixelsBGRA[size_t(y)*raster.width+x]==(showBody?0xffff0008u:0xff0000ffu),
                    "picked owner agrees with independently colored rendered pixel");
                const int markerX=300-23*int(scale);
                for(unsigned dx=0;dx<scale;++dx){
                    const size_t sample=size_t(y)*raster.width+markerX+dx;
                    need(raster.pixelsBGRA[sample]==(inFront&&artPresent?0xff00007fu:0xff0000ffu),
                        "only a foreground walker shadow darkens the underlying blue roof");
                    need(raster.pixelsBGRA[sample+scale]==(inFront&&artPresent?0xffff0000u:0xff0000ffu),
                        "the high-bit red literal remains an opaque color");
                }
            }
        }
        c.scale=1;
    }
    ordered.surface.image[cell+228]=0;
    ordered.overlays.push_back({"DATA/China_General.sg3",211,2,10,10,-8,-53,{20,10,4,0},8,2,2});
    auto modeView=renderOriginalBuildingScene(t,ordered,a,(temp/"own.555").string(),c);
    need(modeView.image.pixelsBGRA[180*c.width+255]==0xff0000ffu,"mode2 follows mode1 for the same cell");
    std::reverse(ordered.overlays.begin(),ordered.overlays.end());
    need(renderOriginalBuildingScene(t,ordered,a,(temp/"own.555").string(),c).image.pixelsBGRA==modeView.image.pixelsBGRA,"explicit depth key survives overlay enumeration changes");
    ordered.overlays.resize(1);ordered.overlays[0].offsetX=-500;ordered.overlays[0].offsetY=-500;
    auto clipped=renderOriginalBuildingScene(t,ordered,a,(temp/"own.555").string(),c);
    need(clipped.overlayDecoded==1&&clipped.overlayCulled==1,"offscreen object payload validates before culling");
    auto missingObjects=renderOriginalBuildingScene(t,ordered,a,(temp/"missing.555").string(),c);
    need(missingObjects.overlayDecoded==0&&missingObjects.overlayDecodeFailures==1,"failed object payload never becomes a successful culled object");
    // Partial clipping against each viewport edge, with an independent scalar
    // rectangle oracle. No source pixel may wrap into another viewport row.
    for(unsigned scale:{1u,2u})for(const auto& target:std::vector<std::pair<int,int>>{{-17,10},{550,10},{20,-23},{20,450}}){
        auto clippedScene=ordered;clippedScene.surface.image.assign(51984,0);clippedScene.overlays.resize(1);
        auto& object=clippedScene.overlays[0];object.physicalId=210;object.mode=1;object.depth.phase=1;
        // Centre=(300,250), scan origin=(300-39s,250-20s).
        const int ox=(target.first-300)/int(scale)+39,oy=(target.second-250)/int(scale)+20;
        object.offsetX=ox;object.offsetY=oy;c.scale=scale;
        const int left=300+(ox-39)*int(scale),top=250+(oy-20)*int(scale);
        const auto partial=renderOriginalBuildingScene(t,clippedScene,a,(temp/"own.555").string(),c);
        const auto floor=renderOriginalBuildingFootprints(t,{},c);
        need(partial.image.valid()&&partial.overlayDecoded==1&&partial.overlayDrawn==1&&partial.overlayCulled==0,"partially clipped object still draws once");
        bool equal=true;for(int y=0;y<int(c.height);++y)for(int x=0;x<int(c.width);++x){
            const size_t i=size_t(y)*c.width+x;const bool red=x>=left&&y>=top&&x<left+100*int(scale)&&y<top+100*int(scale);
            equal&=partial.image.pixelsBGRA[i]==(red?0xffff0000u:floor.image.pixelsBGRA[i]);
        }
        need(equal,"all viewport pixels match scalar signed clipping at each scale and edge");
    }
    c.scale=1;
    // Literal serialized source fixture: +348 is surrounded by contradictory
    // fields; a stale common-version or inferred parent offset cannot pass.
    for(uint16_t commonVersion:{uint16_t(3),uint16_t(4),uint16_t(5)}){
        const size_t common=commonVersion==3?179:commonVersion==4?181:182;
        std::vector<uint8_t> raw{0x13,0,1,0,0xa0,0x0f,0,0,0xff,0xff,0,0,8,0,'B','u','i','l','d','i','n','g'};
        const auto word=[&](size_t at,uint16_t n){raw.at(at)=uint8_t(n);raw.at(at+1)=uint8_t(n>>8);};
        const auto dword=[&](size_t at,uint32_t n){for(unsigned j=0;j<4;++j)raw.at(at+j)=uint8_t(n>>(8*j));};
        size_t at=raw.size();raw.resize(at+common);word(at,commonVersion);
        raw.insert(raw.end(),{1,0x80});const size_t body=raw.size();raw.resize(body+common+352);
        word(body,commonVersion);raw[body+2]=1;raw[body+5]=2;word(body+8,22);word(body+10,20);word(body+16,71);
        dword(body+12,uint32_t((origin+20)*228+origin+22));const size_t tail=body+common;
        for(size_t pos:{size_t(0),size_t(2),size_t(130),size_t(132)})word(tail+pos,1);word(tail+134,5);
        dword(tail+344,3999);dword(tail+348,10);
        raw.insert(raw.end(),{1,0x80});at=raw.size();raw.resize(at+common);word(at,commonVersion);word(at+16,0x1234);
        const size_t terrainOffset=raw.size()+155952;raw.resize(terrainOffset+1299328);
        auto parsed=parseOriginalSavedBuildings(raw,terrainOffset,t);
        need(parsed.status==OriginalBuildingStatus::UnsupportedTail&&parsed.objectBuildings.size()==1&&parsed.unplacedMarkers.size()==1&&parsed.objectBuildings[0].parentSlot==10,
            "literal entertainment tail parent survives all common-record versions without a fabricated square");
        word(tail+134,4);parsed=parseOriginalSavedBuildings(raw,terrainOffset,t);
        need(parsed.objectBuildings.empty()&&parsed.unplacedMarkers.size()==1,"unsupported entertainment serializer version retains its unresolved marker");
    }
}
void animationAuthored(const std::filesystem::path& temp){
    SG3Sprite base;base.animationSpriteCount=3;base.animationSpeedId=5;
    const std::vector<std::pair<uint64_t,unsigned>> forward{{0,0},{99,0},{100,1},{199,1},{200,2},{300,3},{400,1},{700,1}};
    for(const auto& row:forward)need(originalBuildingAnimationState(base,0,row.first)==row.second,"literal forward tick table preserves initialization and wraps after last animation frame");
    base.animationSpeedId=4;need(originalBuildingAnimationState(base,1,79)==1&&originalBuildingAnimationState(base,1,80)==2,"speed-four clock crosses its independently enumerated eighty millisecond boundary");base.animationSpeedId=5;
    need(originalBuildingAnimationState(base,2,0)==2&&originalBuildingAnimationState(base,2,100)==3&&originalBuildingAnimationState(base,2,200)==1,"saved phase participates in selection rather than slot/random phase");
    base.animationReversible=1;
    const unsigned reverse[]={0,1,2,3,131,130,129,1,2,3,131};
    for(unsigned tick=0;tick<11;++tick)need(originalBuildingAnimationState(base,0,tick*100)==reverse[tick],"literal reversible endpoint-repeat and direction-byte table");
    need(originalBuildingAnimationState(base,130,100)==129&&originalBuildingAnimationState(base,129,100)==1,"saved reverse direction is retained at tick zero and traversed");
    base.animationSpriteCount=1;need(originalBuildingAnimationState(base,0,100)==1&&originalBuildingAnimationState(base,1,100)==129&&originalBuildingAnimationState(base,129,100)==1,"one-frame reversible chain retains endpoint state");
    base.animationSpriteCount=3;base.animationReversible=0;
    need(!originalBuildingAnimationState(base,4)&&!originalBuildingAnimationState(base,129),"invalid saved index/direction refused");
    base.animationSpeedId=0;need(originalBuildingAnimationState(base,2)==2&&!originalBuildingAnimationState(base,2,1),"speed zero retains saved phase but cannot infer draw count from elapsed time");
    base.animationSpeedId=51;need(!originalBuildingAnimationState(base,0),"speed outside original 51 clock slots refused");
    base.animationSpeedId=5;base.animationSpriteCount=128;need(!originalBuildingAnimationState(base,0),"unrepresentable seven-bit frame count refused");
    auto a=archive(temp/"animation.555");auto t=terrain();auto f=footprint(72,2,10,10,1);
    OriginalBuildingEmployment employment{{72,4}};
    f.animationInputs=OriginalBuildingAnimationInputs{2,0,0,uint8_t(1),uint8_t(0),uint16_t(1)};
    a.sprites[200].animationSpriteCount=2;a.sprites[200].animationSpeedId=5;a.sprites[200].animationOffsetX=50;a.sprites[200].animationOffsetY=69;
    // Authored nonadjacent archive groups are irrelevant: frames are base+1/2.
    for(unsigned id:{202u,203u}){a.sprites[id-1]=a.sprites[209];a.sprites[id-1].bitmapId=0;}
    a.sprites[201].animationOffsetX=-1234;a.sprites[201].animationOffsetY=2345;
    const int signedY[]={-27,-47,-67,-87,-107,-127};
    for(unsigned side=1;side<=6;++side){auto b=a.sprites[200];b.width=int16_t(side*80-2);b.height=int16_t(side*40+10);b.animationOffsetX=-13;b.animationOffsetY=-17;
        need(originalBuildingAnimationOffset(b,a.sprites[201],side)==std::optional<std::pair<int32_t,int32_t>>({-13,signedY[side-1]}),"literal six-side scan offsets preserve signed base fields and twenty-pixel side steps");
    }
    need(originalBuildingAnimationEnabled(f,&employment)==true,"partial positive worker ratio animates");
    for(unsigned kind=0;kind<6;++kind){auto bad=f;auto model=employment;
        if(kind==0)bad.animationInputs->workers=0;if(kind==1)bad.animationInputs->workers=-1;
        if(kind==2)bad.animationInputs->suppress=1;if(kind==3)bad.animationInputs->laborDisabled=1;
        if(kind==4)model[72]=0;if(kind==5){model[72]=1000;bad.animationInputs->workers=1;}
        need(originalBuildingAnimationEnabled(bad,&model)==false,"operational gates retain signed workers, suppression, disabled employment and integer percentage");
    }
    for(unsigned kind=0;kind<6;++kind){auto bad=f;auto model=employment;
        if(kind==0)bad.animationInputs.reset();if(kind==1)bad.animationInputs->phase.reset();if(kind==2)bad.animationInputs->owner=2;
        if(kind==3)bad.animationInputs->savedView=2;if(kind==4)model.clear();if(kind==5)bad.type=0x1234;
        need(!originalBuildingAnimationEnabled(bad,&model).has_value(),"unavailable owner/view/model/dispatch inputs are unknown rather than silently active");
    }
    need(!originalBuildingAnimationEnabled(f,nullptr),"library takes employment explicitly");
    auto officer=f;officer.type=124;employment[124]=5;officer.animationInputs->laborDisabled=1;officer.animationInputs->workers=0;
    need(originalBuildingAnimationEnabled(officer,&employment)==true,"nonindustrial zero-required branch does not manufacture a percentage gate");
    auto tax=f;tax.type=125;employment[125]=8;tax.animationInputs->stock=0;
    need(originalBuildingAnimationEnabled(tax,&employment)==false,"tax office animation requires stock");
    tax.animationInputs->stock=100;need(originalBuildingAnimationEnabled(tax,&employment)==true,"stocked tax office animates with positive worker percentage");
    tax.animationInputs->stock.reset();need(!originalBuildingAnimationEnabled(tax,&employment).has_value(),"missing tax office stock refuses animation rather than guessing");
    auto garden=officer;garden.type=122;garden.animationInputs->workers=0;auto gardenLabor=employment;gardenLabor[122]=0;
    need(originalBuildingAnimationEnabled(garden,&gardenLabor)==true,"zero-worker garden animation uses the generic virtual gate");
    garden.animationInputs->suppress=1;need(originalBuildingAnimationEnabled(garden,&gardenLabor)==false,"garden animation still honors suppression");
    auto camp=officer;camp.type=233;auto campLabor=employment;campLabor[233]=35;
    camp.animationInputs->workers=0;camp.animationInputs->laborDisabled=0;
    need(originalBuildingAnimationEnabled(camp,&campLabor)==false,"a camp with a positive staffing requirement waits for its first worker");
    camp.animationInputs->workers=1;
    need(originalBuildingAnimationEnabled(camp,&campLabor)==true,"a partially staffed camp may animate");
    camp.animationInputs->workers=0;camp.animationInputs->laborDisabled=1;
    need(originalBuildingAnimationEnabled(camp,&campLabor)==true,"a camp with labor disabled skips the required-worker check");
    const auto composed=composeOriginalBuildingScene(t,profile({f}),a,0,&employment);
    need(composed.animationCandidates==1&&composed.animationEnabled==1&&composed.animationSelected==1&&composed.animationInvalid==0&&composed.overlays.size()==1,"enabled animation creates one generic overlay at explicit tick zero");
    const auto& o=composed.overlays.front();
    need(o.physicalId==202&&o.anchorX==10&&o.anchorY==11&&o.offsetX==50&&o.offsetY==29&&o.depth.phase==2&&o.mode==3,"base offsets and composite draw corner produce literal animation placement, independent of frame metadata");
    need(composeOriginalBuildingScene(t,profile({f}),a,100,&employment).overlays.front().physicalId==203,"caller tick advances to adjacent second animation record");
    OriginalMapCamera camera;camera.width=600;camera.height=500;camera.centerX=10;camera.centerY=11;camera.outlines=false;
    for(unsigned scale:{1u,2u}){camera.scale=scale;const auto view=renderOriginalBuildingScene(t,composed,a,(temp/"animation.555").string(),camera);
        const unsigned left=scale==1?311:322,top=scale==1?259:268;
        need(view.image.valid()&&view.animationDecoded==1&&view.overlayDecodeFailures==0&&view.image.pixelsBGRA[top*600+left]==0xffff0000u,"animation applies signed base offset to scan origin at both scales");
    }
    {
        auto raw=a;auto& frame=raw.sprites[201];frame.type=0;frame.width=1;frame.height=1;frame.offset=0;frame.length=2;
        auto rawScene=composed;const auto view=renderOriginalBuildingScene(t,rawScene,raw,(temp/"animation.555").string(),camera);
        need(view.image.valid()&&view.animationDecoded==1&&view.overlayInvalid==0&&view.overlayDecodeFailures==0,"animation layer accepts raw type0 frames through existing decoder");
        const auto failed=renderOriginalBuildingScene(t,rawScene,raw,(temp/"missing-animation.555").string(),camera);
        need(failed.animationDecoded==0&&failed.overlayDecodeFailures==1,"failed animation payload cannot count as decoded");
    }
    auto ordered=composed;ordered.overlays.push_back({"DATA/China_General.sg3",211,2,10,11,50,29,{21,10,1,0},1,1,2});camera.scale=1;
    need(renderOriginalBuildingScene(t,ordered,a,(temp/"animation.555").string(),camera).image.pixelsBGRA[259*600+311]==0xffff0000u,"animation follows same-cell mode1 object");
    ordered.overlays.back().depth.phase=4;ordered.overlays.back().mode=2;
    need(renderOriginalBuildingScene(t,ordered,a,(temp/"animation.555").string(),camera).image.pixelsBGRA[259*600+311]==0xff0000ffu,"mode2 object follows same-cell animation");
    std::string model="BUILDING MODS\n";
    for(unsigned i=0;i<5;++i)model+=std::to_string(i)+",m,{,100,100,100,100,100,100,100,100,100,100,100,100,100,}\n";
    model+="ALL BUILDINGS\n";
    for(unsigned id=0;id<72;++id)model+=std::to_string(id)+",Authored,{,0,0,0,0,0,0,0,0,0,0,0,0,0,}\n";
    model+="72,Well,{,25,4,2,-2,4,4,0,8,0,0,40,200,3,}\nHOUSE MODS\n";
    const auto parsedModel=parseOriginalBuildingEmployment(model);
    need(parsedModel&&parsedModel->size()==73&&parsedModel->at(72)==4,"authored model parses fifth zero-based employment column with all difficulties");
    auto reordered=model;reordered.replace(reordered.find("72,Well"),2,"71");
    need(!parseOriginalBuildingEmployment(reordered),"printed model IDs must agree with original loader's ordinal row meaning");
    auto modified=model;modified.replace(modified.find("100,100,100,100,100,100"),23,"100,100,100,100,100,200");
    need(!parseOriginalBuildingEmployment(modified),"difficulty-dependent employment is explicitly unsupported");
    need(!parseOriginalBuildingEmployment("ALL BUILDINGS\n")&&!parseOriginalBuildingEmployment(model+std::string(1,'\0')),"incomplete and embedded-zero model refused");
    // Literal common-version fixtures prove runtime fields and phase follow
    // their own serialized extents; origin/random and adjacent bytes disagree.
    for(uint16_t version:{uint16_t(3),uint16_t(4),uint16_t(5)}){
        const size_t common=version==3?179:version==4?181:182;
        std::vector<uint8_t> bytes{0x13,0,1,0,0xa0,0x0f,0,0,0xff,0xff,0,0,8,0,'B','u','i','l','d','i','n','g'};
        const auto word=[&](size_t at,uint16_t n){bytes.at(at)=uint8_t(n);bytes.at(at+1)=uint8_t(n>>8);};
        const auto dword=[&](size_t at,uint32_t n){for(unsigned j=0;j<4;++j)bytes.at(at+j)=uint8_t(n>>(j*8));};
        size_t at=bytes.size();bytes.resize(at+common);word(at,version);
        bytes.insert(bytes.end(),{1,0x80});at=bytes.size();bytes.resize(at+common+130);word(at,version);bytes[at+2]=1;bytes[at+5]=2;
        word(at+8,10);word(at+10,10);word(at+16,72);dword(at+12,82*228+82);word(at+62,0xfffd);word(at+72,0x1234);
        bytes[at+(version==5?98:97)]=0x5a;bytes[at+(version==5?97:98)]=0x33;
        for(unsigned slot=2;slot<4000;++slot){bytes.insert(bytes.end(),{1,0x80});at=bytes.size();bytes.resize(at+common);word(at,version);}
        const size_t terrainAt=bytes.size()+155952;bytes.resize(terrainAt+1299328);const size_t corner=83*228+82;
        dword(terrainAt+1291324,6); // stale offset must not suppress view0 inputs
        bytes[terrainAt+363888+corner]=0x82;bytes[terrainAt+363888+corner-228]=7;bytes[terrainAt+415872+corner]=9;
        word(terrainAt-103968+2*corner,1);const auto parsed=parseOriginalSavedBuildings(bytes,terrainAt,t);
        need(parsed.footprints.size()==1&&parsed.footprints[0].animationInputs&&parsed.footprints[0].animationInputs->workers==-3&&
            parsed.footprints[0].animationInputs->suppress==0x1234&&parsed.footprints[0].animationInputs->laborDisabled==0x5a,
            "literal common v3/v4/v5 animation fields retain signedness and exact shifted byte");
        const auto& inputs=*parsed.footprints[0].animationInputs;
        need(parsed.status==OriginalBuildingStatus::Complete&&inputs.phase==0x82&&inputs.owner==1&&inputs.savedView==0,
             "literal SAV19 phase reads draw-corner animation span and owner, excluding origin/random decoys");
        dword(terrainAt+1299324,2);const auto rotated=parseOriginalSavedBuildings(bytes,terrainAt,t);
        need(rotated.savedView==2&&!composeOriginalBuildingScene(t,rotated,a).accepted,
             "literal SAV19 saved view reaches whole-scene refusal through the building parser");
    }
}
void corpus(){
    const char* env=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!env||!*env){std::cout<<"{\"skipped\":true,\"reason\":\"EMPEROR_GAMEDATA_ROOT unset or empty\"}\n";return;}
    const auto root=ResourceRoot::fromAbsolute(env);need(root.configured(),"original root configured");
    const auto a=loadSG3(root.resolve("DATA/China_General.sg3"));const auto catalog=enumerateOriginalMapSources(root);
    need(catalog.complete,"complete original catalog");
    need(a.imageIndex[0xb0]==603,"independent General header closes T(4B0) at physical603");
    std::vector<uint8_t> modelBytes;need(detail::readFile(root.resolve("Model/EmperorBuildingModels.txt"),1024u*1024u,modelBytes),"bounded original model input");
    const auto employment=parseOriginalBuildingEmployment(std::string(modelBytes.begin(),modelBytes.end()));need(employment.has_value(),"all five original difficulty modifiers agree on employment");
    const int objectWidths[]={65,99,69,99,68,71,57,57},objectHeights[]={95,76,95,76,75,75,44,44};
    for(unsigned variant=0;variant<8;++variant){const auto& sprite=a.sprites[602+variant];
        need(sprite.type==256&&!sprite.tileSize&&!sprite.mirrorOffset&&sprite.width==objectWidths[variant]&&sprite.height==objectHeights[variant]&&
            a.bitmaps[sprite.bitmapId].filename=="China_Entertainment.bmp","all eight role-selector variants have independently read SG3 object geometry");
        const auto decoded=decodeSG3Sprite(a,602+variant,root.resolve("DATA/China_General.555"));
        need(decoded.status==SG3DecodeStatus::Decoded&&decoded.image.valid(),"all eight role-selector outputs decode original payload");
    }
    size_t sources=0,scenes=0,withBases=0,live=0,bindable=0,placed=0,cells=0,decoded=0,failures=0,withheld=0,outlines=0,markers=0,native=0,visible=0,focused=0;
    size_t savedDrawMatches=0,savedSideMatches=0,savedMetadataRecords=0,randomRecords=0,changedRandomInputs=0,changedSelections=0;
    size_t newUniqueCells=0,newDrawIndependent=0,newDrawPreserved=0,newSubTileMatches=0,unboundCells=0;
    size_t overlayRecords=0,overlayObjects=0,overlayDecoded=0,overlayFocused=0,overlayFailures=0,overlayExpected=0;
    std::map<unsigned,size_t> overlayPhysical,overlayModes;std::set<uint16_t> boundTypes;
    std::map<uint16_t,size_t> newlyBound;
    size_t animationCandidates=0,animationEnabled=0,animationGated=0,animationSelected=0,animationDecoded=0,animationFrames=0,animationFramesDecoded=0;
    std::set<uint32_t> animationUnique;std::map<uint16_t,size_t> animatingTypes;
    std::map<unsigned,size_t> staticStamps;
    AppMapSurface app(root);
    for(const auto& source:catalog.sources){if(source.kind!=OriginalMapSourceKind::SaveFile)continue;++sources;
        const auto snapshot=loadOriginalSave(root.resolve(source.relativePath));need(snapshot.status==OriginalSaveStatus::LoadedSnapshot&&snapshot.readStable&&snapshot.buildings.savedView==0,"original save stable complete snapshot with explicit saved view0");
        std::vector<uint8_t> input;need(detail::readFile(root.resolve(source.relativePath),4u*1024u*1024u,input),"bounded independent SAV byte input");
        const auto reread=decodeOriginalSave(input);need(reread.status==OriginalSaveStatus::LoadedSnapshot&&reread.snapshotRevision==snapshot.snapshotRevision,"independent serializer audit reads the same saved snapshot revision");
        const auto container=decodeOriginalMapContainer(input);const auto& data=container.payload;const size_t base=snapshot.terrainOffset;
        // These literal SAV19 extents come from 0x52FDA0, not MAP offsets.
        // 0x531305 reads draw; 0x531349 reads subTile; 0x53136B reads random.
        need(container.complete&&data.size()>=base+519840&&base>=155952&&detail::u16(data.data())==19,"complete SAV19 serializer profile and both relative bounds");
        std::cout<<"{\"saved_source_ordinal\":"<<sources<<",\"save_version\":19,\"terrain_offset\":"<<base<<",\"draw_offset\":"<<base-155952<<",\"subtile_offset\":"<<base+311904<<",\"random_offset\":"<<base+415872<<",\"height_offset\":"<<base+1874984<<",\"persisted_image_grid\":false}\n";
        for(const auto& f:snapshot.buildings.footprints){
            if(f.type!=2&&f.type!=3&&f.type!=5&&f.type!=7&&f.type!=62&&f.type!=194&&f.type!=196)continue;
            const size_t origin=(228-snapshot.terrain.activeSide)/2,cell=(origin+f.y)*228+origin+f.x;
            need(f.imageInputs&&f.imageInputs->randomByte&&*f.imageInputs->randomByte==data[base+415872+cell],"random-dependent building input equals SAV runtime0xF1E780 byte");++randomRecords;
            auto wrong=f;wrong.imageInputs->randomByte=data[base+467856+cell];changedRandomInputs+=wrong.imageInputs->randomByte!=f.imageInputs->randomByte;
            const auto correct=originalBuildingBaseSelection(f),previous=originalBuildingBaseSelection(wrong);
            need(correct&&previous,"both diagnostic random inputs remain in the closed selector domain");
            changedSelections+=correct->code!=previous->code||correct->variant!=previous->variant;
        }
        // Four display bases, always using the original north-facing SAV as input.
        // Keep world-coordinate random bits even when the virtual origin changes.
        for(const auto& f:snapshot.buildings.footprints){
            if(f.type!=53&&f.type!=72&&f.type!=231)continue;
            std::array<unsigned,4> ids;
            if(f.type==231){
                constexpr uint8_t columns[16][4]={{0,2,0,2},{2,0,2,0},{0,2,0,2},{7,4,5,6},
                    {2,0,2,0},{2,0,2,0},{4,5,6,7},{9,10,11,8},{0,2,0,2},{6,7,4,5},
                    {0,2,0,2},{8,9,10,11},{5,6,7,4},{11,8,9,10},{10,11,8,9},{12,12,12,12}};
                need(f.imageInputs&&f.imageInputs->wallMask&&*f.imageInputs->wallMask<16,"wall needs original neighbour mask");
                const uint32_t seed=f.x/((f.y+8)/3),bit=((1664525ull*seed+1013904223ull)>>4)&1;
                for(unsigned k=0;k<4;++k){
                    const unsigned b=columns[*f.imageInputs->wallMask][k];
                    ids[k]=370+b+((b==0||b==2)?bit:0);
                }
            }else ids.fill(f.type==53?647:1559);
            checkStaticStamp(snapshot.terrain,f,a,root.resolve("DATA/China_General.555"),ids);
            ++staticStamps[f.type];
        }
        auto s=composeOriginalBuildingScene(snapshot.terrain,snapshot.buildings,a);
        need(s.accepted&&s.rejectedRecords==0,"original base stamps have no shape or overlap rejection");++scenes;withBases+=!s.placed.empty();
        std::cout<<"{\"building_scene_source\":"<<sources<<",\"saved_view\":"<<*snapshot.buildings.savedView
            <<",\"live_records\":"<<s.liveRecords<<",\"placed_records\":"<<s.placed.size()+s.overlayRecords
            <<",\"surface_cells\":"<<s.placedCells<<",\"entertainment_objects\":"<<s.overlays.size()<<"}\n";
        live+=s.liveRecords;bindable+=s.bindableRecords;placed+=s.placed.size()+s.overlayRecords;cells+=s.placedCells;
        const size_t crop=(228-snapshot.terrain.activeSide)/2;
        const auto animated=composeOriginalBuildingScene(snapshot.terrain,snapshot.buildings,a,0,&*employment);
        std::cout<<"{\"animation_source_ordinal\":"<<sources<<",\"candidates\":"<<animated.animationCandidates<<",\"enabled\":"<<animated.animationEnabled<<",\"gated\":"<<animated.animationGated<<",\"unknown\":"<<animated.animationUnknown<<",\"invalid\":"<<animated.animationInvalid<<",\"selected\":"<<animated.animationSelected<<"}\n";
        need(animated.accepted&&animated.animationUnknown==0&&animated.animationInvalid==0,"every animation-bearing bound base has a closed condition and frame at tick zero");
        animationCandidates+=animated.animationCandidates;animationEnabled+=animated.animationEnabled;animationGated+=animated.animationGated;animationSelected+=animated.animationSelected;
        for(const auto& p:animated.placed){
            const auto& b=a.sprites[p.binding.physicalId-1];if(!b.animationSpriteCount)continue;
            const auto& f=p.footprint;size_t body=f.recordOffset+2;
            if(detail::u16(data.data()+f.recordOffset)==0xffff)body+=4+detail::u16(data.data()+f.recordOffset+4);
            const size_t corner=(crop+p.drawY)*228+crop+p.drawX;
            need(detail::u16(data.data()+body)==5&&f.animationInputs&&f.animationInputs->workers==detail::i16(data.data()+body+62)&&
                f.animationInputs->suppress==detail::i16(data.data()+body+72)&&f.animationInputs->laborDisabled==data[body+98]&&
                f.animationInputs->phase==data[base+363888+corner]&&f.animationInputs->owner==detail::u16(data.data()+base-103968+2*corner)&&f.animationInputs->savedView==0,
                "independent SAV19 bytes close animation conditions and draw-corner phase, not origin/random bytes");
            const bool enabled=*originalBuildingAnimationEnabled(f,&*employment);
            need(enabled==(detail::i16(data.data()+body+62)>0),"original corpus operational gates equal positive workers with zero suppression and enabled labor");
            if(!enabled)continue;++animatingTypes[f.type];
            const std::map<uint16_t,std::pair<int32_t,int32_t>> expectedOffsets{{33,{4,-34}},{35,{28,-35}},{53,{160,-54}},{72,{50,-3}},{124,{26,-116}},
                {127,{21,-143}},{192,{15,-41}},{193,{56,-114}},{207,{18,-31}},{211,{38,-43}},{214,{37,-40}}};
            need(originalBuildingAnimationOffset(b,a.sprites[p.binding.physicalId],f.size)==expectedOffsets.at(f.type),"all original enabled occurrences match independently enumerated base/scan offset provenance");
            for(unsigned frame=1;frame<=b.animationSpriteCount;++frame){
                ++animationFrames;const uint32_t id=p.binding.physicalId+frame;need(id<=a.sprites.size(),"complete original animation frame interval resolves");
                const auto& sprite=a.sprites[id-1];const auto offset=originalBuildingAnimationOffset(b,sprite,f.size);
                need(offset&&(sprite.type==256||sprite.type==0)&&!sprite.tileSize&&!sprite.mirrorOffset&&sprite.bitmapId==b.bitmapId,"every frame retains original object geometry and base-derived offset provenance");
                const auto decoded=decodeSG3Sprite(a,id-1,root.resolve("DATA/China_General.555"));
                need(decoded.status==SG3DecodeStatus::Decoded&&decoded.image.valid(),"every enabled building frame decodes original payload");++animationFramesDecoded;animationUnique.insert(id);
            }
        }
        for(const auto& p:s.placed)boundTypes.insert(p.footprint.type);
        overlayRecords+=s.overlayRecords;overlayObjects+=s.overlays.size();overlayExpected+=s.overlayObjectsExpected;
        for(const auto& sourceObject:snapshot.buildings.objectBuildings){
            const auto begin=sourceObject.recordOffset;size_t body=begin+2;
            if(detail::u16(data.data()+begin)==0xffff)body+=4+detail::u16(data.data()+begin+4);
            const size_t tail=body+182;
            need(sourceObject.type==71&&sourceObject.slot==37&&sourceObject.parentSlot==32&&sourceObject.savedView==0&&sourceObject.x==33&&sourceObject.y==60&&sourceObject.size==2&&
                detail::u16(data.data()+body)==5&&detail::u32(data.data()+tail+348)==sourceObject.parentSlot&&detail::u32(data.data()+base+1299324)==0,
                "independent SAV19 bytes close parent link, common position and saved view");
        }
        for(const auto& object:s.overlays){boundTypes.insert(71);++overlayPhysical[object.physicalId];++overlayModes[object.mode];
            const auto& sprite=a.sprites[object.physicalId-1];
            const int widths[]={65,99,69,99,68,71,57,57},heights[]={95,76,95,76,75,75,44,44};
            need(object.physicalId>=603&&object.physicalId<=610&&sprite.type==256&&!sprite.tileSize&&!sprite.mirrorOffset&&sprite.width==widths[object.physicalId-603]&&sprite.height==heights[object.physicalId-603]&&
                a.bitmaps[sprite.bitmapId].filename=="China_Entertainment.bmp","all object occurrences satisfy independent original SG3 geometry and family");
            const size_t cell=(crop+object.anchorY)*228+crop+object.anchorX;
            need(detail::u16(data.data()+base-103968+2*cell)==object.sourceSlot,"descriptor anchor owner independently matches SAV19 object slot");
            need(!(snapshot.terrain.flags[cell]&0x100u),"every original entertainment anchor bypasses runtime object suppression");
        }
        std::set<size_t> newlySeen;
        for(const auto& p:s.placed)if(p.footprint.type==54||p.footprint.type==58||p.footprint.type==59||p.footprint.type==231){
            ++newlyBound[p.footprint.type];
            for(const auto& component:p.components){if(p.footprint.type==59&&component.side==2)continue;
                const size_t cell=(crop+p.footprint.y+component.y)*228+crop+p.footprint.x+component.x;
                if(!newlySeen.insert(cell).second)continue;++newUniqueCells;
                const bool draw=data[base-155952+cell]==s.surface.draw[cell],subTile=(data[base+311904+cell]&15)==s.surface.subTile[cell];
                need(draw&&subTile,"newly placed unique wall/storage/market cells agree with saved draw and subTile");
                if(component.preservedDraw){newDrawPreserved+=draw;need((s.surface.draw[cell]&0x40)!=0,"market predicts draw marker independently while retaining serialized low bits");}
                else newDrawIndependent+=draw;
                newSubTileMatches+=subTile;
            }
        }
        need(snapshot.layers.ground&&snapshot.layers.ground->valid(),"same-source ground inputs are complete before occupancy integration");
        const auto ground=composeOriginalSavedGroundScene(snapshot.terrain,snapshot.buildings,*snapshot.layers.ground,a,
            loadSG3(root.resolve("DATA/China_Terrain.sg3")),loadSG3(root.resolve("DATA/China_Elevation.sg3")));
        need(ground.accepted&&ground.groundRebuilt&&ground.unboundBuildingCells==0,"all bit8 occupancy now has a bound surface before ground; entertainment overlays share market cells");
        if(!ground.overlays.empty()){
            const auto terrainArchive=loadSG3(root.resolve("DATA/China_Terrain.sg3")),elevationArchive=loadSG3(root.resolve("DATA/China_Elevation.sg3"));
            const std::vector<MapImageGridTileset> tilesets{{3,&terrainArchive,root.resolve("DATA/China_Terrain.555"),201},{16,&elevationArchive,root.resolve("DATA/China_Elevation.555"),201}};
            auto hidden=ground;for(auto& object:hidden.overlays){object.offsetX=-4096;object.offsetY=-4096;}
            auto without=ground;without.overlays.clear();OriginalMapCamera camera;camera.width=800;camera.height=800;camera.centerX=33;camera.centerY=60;camera.outlines=false;
            const auto replay=renderOriginalBuildingScene(snapshot.terrain,hidden,a,root.resolve("DATA/China_General.555"),camera,-1,tilesets);
            const auto reference=renderOriginalBuildingScene(snapshot.terrain,without,a,root.resolve("DATA/China_General.555"),camera,-1,tilesets);
            need(replay.image.valid()&&reference.image.valid()&&replay.image.pixelsBGRA==reference.image.pixelsBGRA&&replay.overlayCulled==10,
                "object command replay preserves every ground/building surface pixel when objects are offscreen");
        }
        for(const auto& p:ground.placed)for(const auto& component:p.components){
            const size_t cell=(crop+p.footprint.y+component.y)*228+crop+p.footprint.x+component.x;
            if(component.preservedDraw)need(ground.drawWritten[cell]==0x40&&ground.subTileWritten[cell]==0x1F,"market assigns draw marker and clears subTile low5; low draw bits remain saved input");
            if(p.footprint.type==54||p.footprint.type==58)need(ground.surface.subTile[cell]==0&&ground.subTileWritten[cell]==0xFF,"storage direct overrides clear the whole subTile byte");
        }
        unboundCells+=ground.unboundBuildingCells;
        OriginalMapCamera c;c.outlines=false;c.centerX=double(snapshot.terrain.activeSide-1)/2;c.centerY=c.centerX;
        if(!s.placed.empty()){c.centerX=s.placed.front().footprint.x;c.centerY=s.placed.front().footprint.y;}
        need(app.selectSavedBuildings(snapshot.terrain,snapshot.buildings),"native App adapter accepts same current SAV source");
        auto view=app.renderSavedBuildings(c);
        need(view.image.valid()&&view.bases.decodedCells==s.placedCells&&view.bases.geometryUnsupported==0&&view.bases.unresolvedIndices==0&&view.bases.archiveUnavailable==0,"App scene decodes every stamped cell including offscreen");
        decoded+=view.bases.decodedCells;failures+=view.bases.decodeFailures;visible+=view.bases.drawnCells;
        overlayDecoded+=view.overlayDecoded-view.animationDecoded;overlayFailures+=view.overlayDecodeFailures+view.overlayInvalid;
        need(view.animationCandidates==animated.animationCandidates&&view.animationEnabled==animated.animationEnabled&&view.animationGated==animated.animationGated&&
            view.animationSelected==animated.animationSelected&&view.animationDecoded==animated.animationSelected&&view.animationInvalid==0&&view.animationUnknown==0,
            "App adopts original employment and saved phase and decodes all selected animation overlays");
        animationDecoded+=view.animationDecoded;
        withheld+=view.withheldRecords;outlines+=view.withheldOutlines;markers+=view.unshapedMarkers;
        auto cg=createCGImageFromPremultipliedBGRA(view.image.width,view.image.height,view.image.pixelsBGRA);need(cg,"App city scene creates native image");if(cg){++native;CGImageRelease(cg);}
        // All record occurrences must reach a visible native compositor blit,
        // not just bind or disappear outside the one default viewport.
        for(const auto& p:s.placed){c.width=800;c.height=800;c.centerX=p.footprint.x;c.centerY=p.footprint.y;
            const auto& f=p.footprint;const size_t origin=(228-snapshot.terrain.activeSide)/2;bool metadataMatches=true;
            for(size_t y=0;y<originalFootprintHeight(f);++y)for(size_t x=0;x<originalFootprintWidth(f);++x){const size_t cell=(origin+f.y+y)*228+origin+f.x+x;
                const bool draw=data[base-155952+cell]==s.surface.draw[cell],side=(data[base+311904+cell]&15)==s.surface.subTile[cell];
                savedDrawMatches+=draw;savedSideMatches+=side;metadataMatches&=draw&&side;
            }
            need(metadataMatches,"saved draw/subTile equal final footprint; market low draw bits are retained inputs");savedMetadataRecords+=metadataMatches;
            auto subset=profile({p.footprint});
            if(f.type==0x3b)for(const auto& child:snapshot.buildings.footprints)
                if(std::find(f.imageInputs->marketStalls.begin(),f.imageInputs->marketStalls.end(),child.slot)!=f.imageInputs->marketStalls.end())subset.footprints.push_back(child);
            const auto isolated=composeOriginalBuildingScene(snapshot.terrain,subset,a);
            const auto one=renderMapImageGridViewport(snapshot.terrain,isolated.surface,{{2,&a,root.resolve("DATA/China_General.555"),201}},c,MapImageGridOrder::View0DrawCorner);
            const size_t area=size_t(originalFootprintWidth(f))*originalFootprintHeight(f);
            need(one.image.valid()&&one.stats.drawnCells==area&&one.stats.decodedCells==area&&one.stats.decodeFailures==0&&std::any_of(one.image.pixelsBGRA.begin(),one.image.pixelsBGRA.end(),[](auto pixel){return pixel>>24;}),"every placed occurrence itself paints a successful focused compositor view");++focused;
        }
        for(const auto& object:s.overlays){c.width=800;c.height=800;c.centerX=object.anchorX;c.centerY=object.anchorY;
            const auto objectView=app.renderSavedBuildings(c);
            need(objectView.image.valid()&&objectView.overlayDecoded-objectView.animationDecoded==s.overlays.size()&&objectView.overlayDrawn>=s.overlays.size()&&objectView.overlayDecodeFailures==0&&objectView.overlayInvalid==0,
                "every positioned original object reaches a visible App compositor blit");++overlayFocused;
        }
        app.clear();need(!app.renderSavedBuildings(c).image.valid(),"source clear drops saved scene without stale image");
    }
    need(sources==6&&scenes==6&&withBases==4&&live==1065&&bindable==1065&&placed==1065&&focused==1063&&boundTypes.size()==27,"supplied six-source placed-record denominator lock");
    need(staticStamps==std::map<unsigned,size_t>{{53,4},{72,2},{231,126}},"four-view static slice corpus denominator");
    need(withheld==0&&outlines==0&&markers==0&&decoded==cells&&failures==0&&native==6,"withheld shapes/markers and complete decode/native scene counts");
    need(overlayRecords==2&&overlayObjects==20&&overlayExpected==20&&overlayDecoded==20&&overlayFocused==20&&overlayFailures==0&&overlayModes==std::map<unsigned,size_t>{{1,16},{2,4}}&&
        overlayPhysical==std::map<unsigned,size_t>{{603,2},{604,2},{605,2},{606,2},{607,8},{610,4}},"entertainment record/object, mode and physical record denominators");
    std::cout<<"{\"bound_types\":"<<boundTypes.size()<<",\"live_types\":27,\"object_building_records\":"<<overlayRecords<<",\"overlay_objects_placed\":"<<overlayObjects<<",\"overlay_objects_expected\":"<<overlayExpected<<",\"overlay_decoded\":"<<overlayDecoded<<",\"overlay_focused_blits\":"<<overlayFocused<<",\"overlay_failures\":"<<overlayFailures<<"}\n";
    need(savedDrawMatches==1751&&savedSideMatches==1751&&savedMetadataRecords==1063&&cells==1719,"persisted SAV footprint metadata agrees for every bound record and cell");
    need(randomRecords==851&&changedRandomInputs==845&&changedSelections==389,"SAV serializer correction has an explicit affected-building denominator");
    std::cout<<"{\"animation_candidate_buildings\":"<<animationCandidates<<",\"animation_enabled_buildings\":"<<animationEnabled<<",\"bound_buildings\":"<<placed<<",\"animation_gated_buildings\":"<<animationGated<<",\"animation_selected\":"<<animationSelected<<",\"animation_decoded\":"<<animationDecoded<<",\"animation_frames_resolved\":"<<animationFrames<<",\"animation_frames_decoded\":"<<animationFramesDecoded<<",\"animation_unique_frames\":"<<animationUnique.size()<<",\"animation_unknown\":0,\"animation_failures\":0,\"tick_ms\":0}\n";
    need(animationCandidates==58&&animationEnabled==53&&animationGated==5&&animationSelected==53&&animationDecoded==53&&animationFrames==954&&animationFramesDecoded==954&&animationUnique.size()==197&&
        animatingTypes==std::map<uint16_t,size_t>{{33,11},{35,8},{53,4},{72,2},{124,6},{127,2},{192,6},{193,8},{207,2},{211,2},{214,2}},"original animation occurrence, complete frame, unique frame and condition denominators");
    need(newlyBound==std::map<uint16_t,size_t>{{54,6},{58,2},{59,2},{231,126}}&&newUniqueCells==236&&newDrawIndependent==212&&newDrawPreserved==24&&newSubTileMatches==236&&unboundCells==0,"new record, unique-cell and independent metadata denominators");
    std::cout<<"{\"newly_bound_records\":136,\"new_unique_cells\":"<<newUniqueCells<<",\"new_full_draw_independent_matches\":"<<newDrawIndependent<<",\"new_draw_preserved_input_matches\":"<<newDrawPreserved<<",\"new_subtile_matches\":"<<newSubTileMatches<<",\"unbound_surface_occupancy\":"<<unboundCells<<"}\n";
    std::cout<<"{\"saved_draw_cells_matched\":"<<savedDrawMatches<<",\"saved_subtile_cells_matched\":"<<savedSideMatches<<",\"footprint_cells\":"<<cells<<",\"saved_metadata_records_matched\":"<<savedMetadataRecords<<",\"bound_records\":"<<placed<<",\"random_dependent_records\":"<<randomRecords<<",\"corrected_random_inputs\":"<<changedRandomInputs<<",\"corrected_image_selections\":"<<changedSelections<<",\"stored_image_word_checks_eligible\":0,\"chain_agreement_cells_eligible\":0}\n";
    std::cout<<"{\"saved_sources\":"<<sources<<",\"native_scenes\":"<<scenes<<",\"native_CGImages\":"<<native<<",\"nonempty_sources_with_bases\":"<<withBases<<",\"live_records\":"<<live<<",\"bindable_records\":"<<bindable<<",\"placed_records\":"<<placed<<",\"focused_record_views\":"<<focused<<",\"withheld_records\":"<<withheld<<",\"withheld_footprints\":"<<outlines<<",\"unshaped_markers\":"<<markers<<",\"stamped_cells\":"<<cells<<",\"decoded_cells\":"<<decoded<<",\"default_view_drawn_cells\":"<<visible<<",\"decode_failures\":"<<failures<<",\"anchor\":\"view0:(x,y+size-1)\",\"order\":\"draw-corner(x+y,x)\",\"ground\":\"same SAV numerical terrain\",\"original_screen_agreement_verified\":false}\n";
}
}
int main(int argc,char** argv){try{if(argc!=2)throw std::runtime_error("explicit temporary fixture directory required");
    authored(argv[1]);animationAuthored(argv[1]);const size_t authoredChecks=checks;corpus();std::cout<<"{\"passed\":true,\"authored_checks\":"<<authoredChecks<<",\"all_checks\":"<<checks<<"}\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
