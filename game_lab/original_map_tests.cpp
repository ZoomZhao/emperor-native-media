#include "original_map.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <cmath>
#include <algorithm>
#include <limits>
#include <zlib.h>
namespace {
using Bytes=std::vector<uint8_t>;size_t checks=0;
void need(bool b,const char* text){++checks;if(!b)throw std::runtime_error(text);}
void append(Bytes& b,uint32_t n){for(int i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));}
void put(Bytes& b,size_t p,uint32_t n){for(int i=0;i<4;++i)b[p+i]=uint8_t(n>>(i*8));}
void write(const std::filesystem::path& p,const Bytes& b){std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());need(bool(f),"self fixture write");}
Bytes encode(const Bytes& body){Bytes result;append(result,0xfedcbaaa);
 for(size_t p=0;p<body.size();p+=32768){const size_t size=std::min(size_t(32768),body.size()-p);Bytes out(compressBound(size));uLongf n=out.size();
  need(compress2(out.data(),&n,body.data()+p,size,9)==Z_OK,"self zlib stream");out.resize(n);append(result,0xabcdefff);append(result,n);append(result,size);result.insert(result.end(),out.begin(),out.end());}
 return result;
}
// Independent forward basis: columns are the screen vectors of the authored
// world +X and +Y steps. Never call the production projection/inverse here.
void checkFlatCameraMotion(){
 using namespace game_lab;
 struct Basis {FlatMapTurn turn;OriginalMapPoint x,y;};
 const Basis bases[]={
    {FlatMapTurn::North,{40,20},{-40,20}},
    {FlatMapTurn::Clockwise,{-40,20},{-40,-20}},
    {FlatMapTurn::Half,{-40,-20},{40,-20}},
    {FlatMapTurn::Counterclockwise,{40,-20},{40,20}}};
 const std::pair<unsigned,unsigned> windows[]={{1024,768},{1280,800},{1440,900}};
 const auto close=[](OriginalMapPoint a,OriginalMapPoint b){
    return std::abs(a.x-b.x)<1e-9&&std::abs(a.y-b.y)<1e-9;};
 for(const auto& [w,h]:windows)for(const auto& axis:bases){
  const auto screen=[&](double x,double y,double scale){
    return OriginalMapPoint{scale*(x*axis.x.x+y*axis.y.x),scale*(x*axis.x.y+y*axis.y.y)};};
  OriginalMapCamera c;c.width=w-226;c.height=h-48;c.centerX=41.25;c.centerY=39.375;
  const double rx=c.width*.5,ry=c.height*.5;
  const OriginalMapPoint corners[]={{-rx,-ry},{rx,-ry},{rx,ry},{-rx,ry}};
  for(double z:{.5,.75,1.,1.5,2.,3.,4.}){
   c.zoom=z==std::floor(z)?0.:z;c.scale=c.zoom?1u:unsigned(z);
   const auto polygon=flatMapViewport(c,axis.turn);
   need(bool(polygon),"missing world viewport");
   for(size_t i=0;i<4;++i){
    const auto p=(*polygon)[i];
    need(close(screen(p.x-c.centerX,p.y-c.centerY,z),corners[i]),"wrong viewport corner order or aspect");
    if(axis.turn==FlatMapTurn::North){
     const double x=corners[i].x/(40*z),y=corners[i].y/(20*z);
     need(p.x==c.centerX+(x+y)/2&&p.y==c.centerY+(y-x)/2,"north minimap changed");
    }
   }
   const OriginalMapPoint steps[]={{23,0},{-23,0},{0,23},{0,-23},{46,-46},{-13.25,7.5}};
   for(auto step:steps){
    const auto d=flatMapPanDelta(axis.turn,z,step);
    need(d&&close(screen(d->x,d->y,z),step),"wrong screen pan");
    if(axis.turn==FlatMapTurn::North){
     const double s=step.y/(40*z),e=step.x/(80*z);
     need(d->x==s+e&&d->y==s-e,"north panning changed");
    }
   }
   // Choose a world point visible even at x4; measure where it lands after
   // zoom. Include a half-pixel image midpoint shift on a pending resize.
   for(int direction:{-1,1}){
    const double next=originalMapZoomStep(c,direction);
    if(next==z)continue;
    const double x=rx/320.,y=-ry/480.;
    const auto a=screen(x,y,z);
    for(double shift:{0.,.5}){
     const OriginalMapPoint b{a.x+shift,a.y-shift};
     const auto d=flatMapZoomDelta(axis.turn,z,a,next,b);
     need(d&&close(screen(x-d->x,y-d->y,next),b),"zoom lost the anchor");
     if(axis.turn==FlatMapTurn::North){
      const double dx=(a.x/z-b.x/next)/40.,dy=(a.y/z-b.y/next)/20.;
      need(d->x==(dx+dy)/2&&d->y==(dy-dx)/2,"north zoom changed");
     }
    }
   }
  }
 }
 const auto invalid=static_cast<FlatMapTurn>(255);
 const auto inf=std::numeric_limits<double>::infinity();
 OriginalMapCamera edge;edge.centerX=.5;edge.centerY=.25;
 const auto corners=flatMapViewport(edge,FlatMapTurn::North);
 need(corners&&(*corners)[0].x<0&&(*corners)[0].y<0,"viewport clipped before radar transform");
 need(!flatMapPanDelta(invalid,1,{})&&!flatMapViewport(edge,invalid)&&
      !flatMapZoomDelta(invalid,1,{},2,{}),"camera accepted invalid turn");
 edge.width=0;
 need(!flatMapViewport(edge,FlatMapTurn::North)&&!flatMapPanDelta(FlatMapTurn::North,0,{})&&
      !flatMapPanDelta(FlatMapTurn::Half,1,{inf,0})&&!flatMapZoomDelta(FlatMapTurn::North,1,{},inf,{})&&
      !flatMapZoomDelta(FlatMapTurn::North,1,{},2,{0,inf}),"camera accepted invalid extent/offset");
}
// Independently permute a square fixture by whole cells. Comparing only
// projection to its own inverse would miss a mirrored screen or a 90° swap.
void checkFlatMapTurns(){
 using namespace game_lab;
 OriginalMapTerrain grid;grid.activeSide=84;grid.flags.assign(228u*228u,0x80000u);
 const auto at=[](unsigned x,unsigned y){return size_t(y+72)*228+x+72;};
 for(unsigned y=0;y<84;++y)for(unsigned x=0;x<84;++x)
  if((x+3*y)%13!=0)grid.flags[at(x,y)]=1+x+84*y;
 const auto analysis=analyzeOriginalMap(grid);
 const auto before=grid.flags;
 OriginalMapCamera c;c.width=293;c.height=173;c.centerX=40.25;c.centerY=42.375;
 const FlatMapTurn turns[]={FlatMapTurn::North,FlatMapTurn::Clockwise,FlatMapTurn::Half,FlatMapTurn::Counterclockwise};
 // Projection of world +x in screen pixels (y down). A clockwise turn
 // must move a southeast offset to the southwest.
 const int eastX[]={40,-40,-40,40},eastY[]={20,20,-20,-20};
 auto reference=grid;auto north=c;
 for(unsigned k=0;k<4;++k){
  const auto turn=turns[k];
  auto centre=c;centre.centerX=40;centre.centerY=42;
  const auto point=projectFlatMapCell(analysis,centre,turn,41,42);
  need(point&&point->x==c.width*.5+eastX[k]&&point->y==c.height*.5+eastY[k],"wrong turn sense or diamond aspect");
  const auto tie=pickFlatMapCell(analysis,centre,turn,c.width*.5+eastX[k]*.5,c.height*.5+eastY[k]*.5);
  need(tie==std::make_pair(41u,42u),"shared edge must belong to the same world tile");
  for(double zoom:{.5,.75,1.,1.5,2.,3.,4.}){
   auto camera=c;camera.zoom=zoom;
   auto oracle=north;oracle.zoom=zoom;
   const auto image=renderFlatMapFlags(grid,camera,turn);
   const auto rotated=renderOriginalMapSpatialFlags(reference,oracle);
   need(image.valid()&&image.pixelsBGRA==rotated.pixelsBGRA,"flat view disagrees with physically permuted terrain");
   size_t visible=0;bool matches=true;
   for(unsigned y=0;y<84;++y)for(unsigned x=0;x<84;++x){
    const auto p=projectFlatMapCell(analysis,camera,turn,x,y);
    if(!p){matches=false;continue;}
    const auto pick=pickFlatMapCell(analysis,camera,turn,p->x,p->y);
    if(p->x<0||p->x>=camera.width||p->y<0||p->y>=camera.height){matches&=!pick;continue;}
    ++visible;matches&=pick==std::make_pair(x,y);
    if(grid.flags[at(x,y)]==0x80000u)continue;
    const unsigned px=unsigned(p->x),py=unsigned(p->y);
    matches&=image.pixelsBGRA[size_t(py)*camera.width+px]!=0;
   }
   need(visible&&matches,"project/sample/pick disagree after a turn");
  }
  // More than 1920 logical pixels on both axes forces four chunks.
  auto large=c,oracle=north;large.zoom=oracle.zoom=.5;
  large.width=oracle.width=981;large.height=oracle.height=965;
  const auto image=renderFlatMapFlags(grid,large,turn,6);
  need(image.valid()&&image.pixelsBGRA==renderOriginalMapSpatialFlags(reference,oracle,6).pixelsBGRA,
       "rotated chunk offset or phase mismatch");
  auto edge=c;edge.centerX=83.75;edge.centerY=.25;
  const auto p=projectFlatMapCell(analysis,edge,turn,83,0);
  need(p&&pickFlatMapCell(analysis,edge,turn,p->x,p->y)==std::make_pair(83u,0u)&&
       !pickFlatMapCell(analysis,edge,turn,edge.width*.5,edge.height*.5),"world edges must not wrap");
  need(!projectFlatMapCell(analysis,c,turn,84,1)&&!pickFlatMapCell(analysis,c,turn,c.width,1)&&
       !pickFlatMapCell(analysis,c,turn,0,c.height)&&
       !pickFlatMapCell(analysis,c,turn,0,std::numeric_limits<double>::infinity()),"invalid view coordinates");
  auto old=reference.flags;
  for(unsigned y=0;y<84;++y)for(unsigned x=0;x<84;++x)reference.flags[at(83-y,x)]=old[at(x,y)];
  const double oldX=north.centerX;north.centerX=83-north.centerY;north.centerY=oldX;
 }
 need(reference.flags==before&&grid.flags==before&&north.centerX==c.centerX&&north.centerY==c.centerY,
      "rotation mutated the source or failed to return north");
 const auto invalid=static_cast<FlatMapTurn>(255);
 need(!projectFlatMapCell(analysis,c,invalid,40,41)&&!pickFlatMapCell(analysis,c,invalid,100,70)&&
      !renderFlatMapFlags(grid,c,invalid).valid(),"unbound view should be rejected");
}
}
int main(){try{
 checkFlatMapTurns();
 checkFlatCameraMotion();
 auto root=std::filesystem::temp_directory_path()/("emperor-map-self-"+std::to_string(getpid()));need(std::filesystem::create_directory(root),"fresh own root");auto file=root/"own.map";
 Bytes body(261455+228u*228u*4+17,0);body[0]=5;body[2]=0xfe;body[3]=0xca;body[6]=2;put(body,84,140);
 for(size_t i=0;i<228u*228u;++i)put(body,261455+i*4,uint32_t(i));put(body,261455+51983u*4,0x80000001u);auto framed=encode(body);write(file,framed);
 auto loaded=game_lab::loadOriginalMapTerrain(file.string());need(loaded.status==game_lab::OriginalMapStatus::LoadedTerrain&&loaded.terrain.valid(),"complete city terrain load");
 need(loaded.terrain.activeSide==140&&loaded.terrain.flags[227]==227&&loaded.terrain.flags[228]==228&&loaded.terrain.flags.back()==0x80000001u,"active size and row-major 228 backing independent of 128 preview");
 need(loaded.decodedBytes==body.size()&&loaded.frames>1,"complete multi-chunk consumption");
 need(!loaded.cellLayers,"terrain-only authored payload never claims complete extra layers");
 Bytes layerPayload(game_lab::OriginalMapCellLayers::mapperFertileOffset+51984,0);
 layerPayload[0]=5;layerPayload[2]=0xfe;layerPayload[3]=0xca;layerPayload[6]=2;put(layerPayload,84,140);
 for(size_t i=0;i<51984;++i){put(layerPayload,game_lab::OriginalMapCellLayers::objectsOffset+4*i,uint32_t(i)|0x80000000u);
  layerPayload[game_lab::OriginalMapCellLayers::edgesOffset+i]=uint8_t(i*3);
  layerPayload[game_lab::OriginalMapCellLayers::mapperRandomOffset+i]=uint8_t(i);
  layerPayload[game_lab::OriginalMapCellLayers::mapperFertileOffset+i]=uint8_t(255-i);}
 auto layers=game_lab::parseOriginalMapCellLayers(layerPayload);
 need(layers&&layers->valid()&&layers->objects[227]==(227u|0x80000000u)&&layers->objects[228]==(228u|0x80000000u)&&layers->objects.back()==(51983u|0x80000000u),"objects retain unsigned LE high bits and row boundaries");
 need(layers->mapperRandom[0]==0&&layers->mapperRandom[255]==255&&layers->mapperRandom[256]==0&&layers->mapperRandom.back()==uint8_t(51983),"mapper random preserves every unsigned byte and backing endpoint");
 need(layers->mapperFertile[0]==255&&layers->mapperFertile[255]==0&&layers->edges[228]==uint8_t(228*3),"mapper fertile/edges keep raw values without semantics or palette");
 auto truncatedLayers=layerPayload;truncatedLayers.pop_back();need(!game_lab::parseOriginalMapCellLayers(truncatedLayers),"final byte truncation publishes no partial layer set");
 for(int bad=0;bad<4;++bad){auto invalid=layerPayload;if(bad==0)invalid[0]=2;if(bad==1)put(invalid,84,0);if(bad==2)put(invalid,84,229);if(bad==3)invalid.resize(8u*1024u*1024u+1);need(!game_lab::parseOriginalMapCellLayers(invalid),"extra layers reject role,side and payload budget independently");}
 auto completeLayerFile=encode(layerPayload);write(root/"layers.map",completeLayerFile);auto completeLayers=game_lab::loadOriginalMapTerrain((root/"layers.map").string());
 need(completeLayers.status==game_lab::OriginalMapStatus::LoadedTerrain&&completeLayers.cellLayers&&completeLayers.cellLayers->mapperRandom==layers->mapperRandom,"complete container publishes all extra layers after framing validation");
 completeLayerFile.back()^=1;write(root/"layers.map",completeLayerFile);auto corruptLayers=game_lab::loadOriginalMapTerrain((root/"layers.map").string());
 need(corruptLayers.status==game_lab::OriginalMapStatus::InvalidContainer&&!corruptLayers.cellLayers,"late compressed corruption never exposes extra layers");
 auto image=game_lab::renderOriginalMapFlags(loaded.terrain);need(image.valid()&&image.width==228&&image.height==228,"native diagnostic raster dimensions");
 auto bit=game_lab::renderOriginalMapFlags(loaded.terrain,0);need(bit.pixelsBGRA[0]!=bit.pixelsBGRA[1]&&bit.pixelsBGRA[0]==bit.pixelsBGRA[2],"bit-plane uses original values only");
 auto high=game_lab::renderOriginalMapFlags(loaded.terrain,31);need(high.pixelsBGRA.back()!=high.pixelsBGRA[0],"highest uint32 flag bit displayed without signed shift");
 need(!game_lab::renderOriginalMapFlags(loaded.terrain,32).valid(),"invalid bit plane rejected");
 framed.back()^=1;write(file,framed);auto bad=game_lab::loadOriginalMapTerrain(file.string());need(bad.status==game_lab::OriginalMapStatus::InvalidContainer&&bad.terrain.flags.empty(),"late bad checksum publishes no earlier grid");
 framed=encode(body);framed.push_back(0);write(file,framed);bad=game_lab::loadOriginalMapTerrain(file.string());need(bad.status==game_lab::OriginalMapStatus::InvalidContainer&&bad.terrain.flags.empty(),"file tail not silently ignored");
 framed=encode(body);put(framed,12,32767);write(file,framed);need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::InvalidContainer,"declared decoded length checked");
 Bytes extra=encode(Bytes(body.begin(),body.begin()+32768));extra.push_back(0);put(extra,8,uint32_t(extra.size()-16));write(file,extra);
 need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::InvalidContainer,"trailing bytes inside compressed record rejected");
 put(body,84,229);write(file,encode(body));need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::InvalidGrid,"out of capacity active size rejected");
 body[0]=2;put(body,84,140);write(file,encode(body));need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::UnsupportedRole,"empire/other header not treated as city");
 body[0]=5;body.resize(261456);write(file,encode(body));need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::InvalidGrid,"partial terrain is not loaded");
 Bytes raw;append(raw,0xfedcbaaa);append(raw,0xaaabcdef);append(raw,60);raw.resize(72);write(file,raw);need(game_lab::loadOriginalMapTerrain(file.string()).status==game_lab::OriginalMapStatus::UnsupportedContainer,"unverified raw/multipart container refused");
 for(uint32_t side:{84u,112u,140u,170u,226u}){
  game_lab::OriginalMapTerrain grid;grid.activeSide=side;grid.flags.assign(228u*228u,0x80000u);
  const uint32_t origin=(228-side)/2;
  grid.flags[size_t(origin)*228+origin]=1;
  grid.flags[size_t(origin)*228+origin+side-1]=uint32_t(1)<<22;
  auto analysis=game_lab::analyzeOriginalMap(grid);
  need(analysis.cropValid()&&analysis.cropOrigin==origin&&analysis.cropSide==side&&analysis.activeCells==2,"five published crop sizes preserve all unmarked cells");
  need(analysis.unknownFlagCells==1&&analysis.unknownBits==(uint32_t(1)<<22)&&analysis.unknownBitOccurrences[22]==1,"unpublished bits explicitly counted without guessed meanings");
  auto cropped=game_lab::renderOriginalMapFlags(grid,-1,true);
  need(cropped.valid()&&cropped.width==side&&cropped.height==side&&cropped.pixelsBGRA[0]&&cropped.pixelsBGRA[side-1]&&!cropped.pixelsBGRA[side],"crop keeps corner cells and leaves off-map cells transparent");
  grid.flags[0]=0;analysis=game_lab::analyzeOriginalMap(grid);
  need(!analysis.cropValid()&&analysis.outsideCropCells==1&&!game_lab::renderOriginalMapFlags(grid,-1,true).valid(),"contradictory crop fails rather than losing real cells");
 }
 game_lab::OriginalMapTerrain other;other.activeSide=144;other.flags.assign(228u*228u,0x80000u);other.flags[114u*228u+114]=0;
 need(!game_lab::analyzeOriginalMap(other).cropSupported&&!game_lab::renderOriginalMapFlags(other,-1,true).valid()&&game_lab::renderOriginalMapFlags(other).valid(),"unpublished size remains raw diagnostic only");
 need(game_lab::originalMapFlagLabel(22).find("unknown")!=std::string::npos&&game_lab::originalMapFlagLabel(19).find("地图外")!=std::string::npos,"unknown and public bit labels distinguish evidence");
 // Authored flat-camera fixtures. These are not original-renderer passes.
 game_lab::OriginalMapTerrain spatial;spatial.activeSide=84;spatial.flags.assign(228u*228u,0x80000u);
 auto setCell=[&](uint32_t x,uint32_t y,uint32_t value){spatial.flags[size_t(y+72)*228+x+72]=value;};
 setCell(41,41,0xc0);setCell(41,42,0x80);setCell(42,41,0xc0);setCell(42,42,0x400080);
 game_lab::OriginalMapCamera camera;camera.centerX=camera.centerY=41.5;camera.width=160;camera.height=80;camera.outlines=false;
 auto p0=game_lab::projectOriginalMapCell(spatial,camera,41,41),px=game_lab::projectOriginalMapCell(spatial,camera,42,41),py=game_lab::projectOriginalMapCell(spatial,camera,41,42);
 need(p0&&px&&py&&game_lab::originalMapCellAtPoint(spatial,camera,p0->x,p0->y)==std::make_pair(41u,41u)&&
      game_lab::originalMapCellAtPoint(spatial,camera,px->x,px->y)==std::make_pair(42u,41u)&&
      game_lab::originalMapCellAtPoint(spatial,camera,py->x,py->y)==std::make_pair(41u,42u),"native map click inverts three diamond centres");
 need(!game_lab::originalMapCellAtPoint(spatial,camera,-1,0)&&
      !game_lab::originalMapCellAtPoint(spatial,camera,std::numeric_limits<double>::quiet_NaN(),0),"native map click rejects outside and nonfinite points");
 need(p0&&px&&py&&p0->x==80&&p0->y==20&&px->x-p0->x==40&&px->y-p0->y==20&&py->x-p0->x==-40&&py->y-p0->y==20,"canonical cell centres and both axes come from configurable active-crop camera");
 auto spatialImage=game_lab::renderOriginalMapSpatialFlags(spatial,camera,6);size_t colored=0,roadPixels=0;
 for(uint32_t pixel:spatialImage.pixelsBGRA){colored+=bool(pixel>>24);roadPixels+=pixel==0xff54b9e8u;}
 need(spatialImage.valid()&&colored==6400&&roadPixels==3200&&spatialImage.pixelsBGRA[40*160+40]==0xff24272bu,"four published diamond masks preserve road/clear fields without overlap or invented artwork");
 auto unknownSpatial=game_lab::renderOriginalMapSpatialFlags(spatial,camera,22);
 need(unknownSpatial.valid()&&unknownSpatial.pixelsBGRA[60*160+80]==0xff54b9e8u&&unknownSpatial.pixelsBGRA[20*160+80]==0xff24272bu,"unknown high flag survives spatial projection as an explicitly unassigned bit plane");
 auto panned=camera;panned.centerX+=.5;auto moved=game_lab::projectOriginalMapCell(spatial,panned,41,41);
 need(moved&&moved->x==p0->x-20&&moved->y==p0->y-10,"camera movement is a planar translation, not a new orientation fit");
 auto doubled=camera;doubled.scale=2;doubled.width=320;doubled.height=160;auto scaledImage=game_lab::renderOriginalMapSpatialFlags(spatial,doubled,6);
 bool replicated=scaledImage.valid();for(size_t y=0;y<80&&replicated;++y)for(size_t x=0;x<160&&replicated;++x)for(size_t sy=0;sy<2;++sy)for(size_t sx=0;sx<2;++sx)
  replicated&=scaledImage.pixelsBGRA[(2*y+sy)*320+2*x+sx]==spatialImage.pixelsBGRA[y*160+x];
 need(replicated,"scale2 checks every replicated pixel and does not change source cell data");
 auto outlined=camera;outlined.outlines=true;auto outlines=game_lab::renderOriginalMapSpatialFlags(spatial,outlined,6);
 need(outlines.valid()&&outlines.pixelsBGRA!=spatialImage.pixelsBGRA&&spatial.flags[size_t(113)*228+113]==0xc0,"optional cell outlines change only authored diagnostic pixels, never MAP flags");
 // Fractional-camera raster translation across zero: every shared pixel must
 // move by the exact integer basis step, including half-pixel ties.
 game_lab::OriginalMapTerrain phaseGrid;phaseGrid.activeSide=84;phaseGrid.flags.assign(228u*228u,0x80000u);
 phaseGrid.flags[72u*228u+72]=0xc0;
 for(uint32_t scale=1;scale<=4;++scale)for(bool outlines:{false,true})for(int axis=0;axis<4;++axis) {
  game_lab::OriginalMapCamera before;before.width=before.height=80*scale;before.scale=scale;before.outlines=outlines;
  int cameraDX=0,cameraDY=0;
  if(axis==0){before.centerX=.0125;cameraDX=1;}
  if(axis==1){before.centerX=1.0125;cameraDY=1;}
  if(axis>=2){before.centerX=before.centerY=1.0125;if(axis==2)cameraDX=-1;else cameraDY=-1;}
  auto after=before;after.centerX+=cameraDX;after.centerY+=cameraDY;
  const auto first=game_lab::renderOriginalMapSpatialFlags(phaseGrid,before,6),second=game_lab::renderOriginalMapSpatialFlags(phaseGrid,after,6);
  const int dx=(cameraDY-cameraDX)*40*int(scale),dy=-(cameraDX+cameraDY)*20*int(scale);
  size_t common=0,colored=0,differences=0;
  for(int y=0;y<int(after.height);++y)for(int x=0;x<int(after.width);++x) {
   const int ax=x-dx,ay=y-dy;if(ax<0||ay<0||ax>=int(before.width)||ay>=int(before.height))continue;
   const auto oldPixel=first.pixelsBGRA[size_t(ay)*before.width+size_t(ax)],newPixel=second.pixelsBGRA[size_t(y)*after.width+size_t(x)];
   ++common;colored+=bool(oldPixel>>24);differences+=oldPixel!=newPixel;
  }
  need(first.valid()&&second.valid()&&common==2400*scale*scale&&colored>0&&differences==0,
       "fractional half-pixel raster crosses zero without phase jumps under integer camera translation");
 }
 auto clipped=camera;clipped.centerX=clipped.centerY=0;auto clippedImage=game_lab::renderOriginalMapSpatialFlags(spatial,clipped,6);
 need(clippedImage.valid()&&std::all_of(clippedImage.pixelsBGRA.begin(),clippedImage.pixelsBGRA.end(),[](uint32_t p){return p==0;}),"offscreen cells clip safely and are not wrapped to visible coordinates");
 for(int test=0;test<7;++test){auto invalidCamera=camera;
  if(test==0)invalidCamera.centerX=std::numeric_limits<double>::quiet_NaN();if(test==1)invalidCamera.centerY=-.1;
  if(test==2)invalidCamera.centerX=84;if(test==3)invalidCamera.scale=0;if(test==4)invalidCamera.scale=5;
  if(test==5)invalidCamera.width=0;if(test==6)invalidCamera.width=2049;
  need(!game_lab::renderOriginalMapSpatialFlags(spatial,invalidCamera,6).valid(),"invalid/nonfinite camera or image budget fails without stale scene");}
 need(!game_lab::projectOriginalMapCell(spatial,camera,84,41)&&!game_lab::renderOriginalMapSpatialFlags(spatial,camera,32).valid(),"out-of-grid cell and invalid spatial bit plane rejected");
 need(!game_lab::renderOriginalMapSpatialFlags(other,camera).valid(),"unverified activity crop cannot supply a spatial grid");
 std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"self_authored\":true,\"original_data\":false}\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;
}
