#include "original_map.hpp"
#include "asset_bytes.hpp"
#include <array>
#include <algorithm>
#include <new>
#include <cmath>
#include <zlib.h>

namespace game_lab {
namespace {
constexpr size_t maxInput=4u*1024u*1024u,maxDecoded=8u*1024u*1024u,maxChunk=32768,maxFrames=256;
// Published city-map layout facts, independently checked on the local corpus.
constexpr size_t sideOffset=84,terrainOffset=261455,terrainCells=228u*228u;
constexpr std::array<uint8_t,8> citySignature{{5,0,0xfe,0xca,0,0,2,0}};
constexpr uint32_t outsideFlag=0x00080000u;
// Field annotations from public Emperor map data, not rendering priorities.
// Composite states, original colours, object grids and SG3 IDs remain separate.
constexpr std::array<const char*,32> flagLabels{{
    "树/竹相关", "岩石/矿石相关", "水相关", "建筑相关", nullptr,
    "花园相关", "道路相关", "肥沃相关", "洪水相关（组合）", "高程相关",
    nullptr, "灌溉渠相关", "废墟相关（组合）", nullptr, "城墙相关", nullptr,
    "沙滩相关", "采石相关", "盐沼相关", "地图外",
    "矿产/废墟相关（组合）", "矿产相关（组合）", nullptr, nullptr,
    nullptr, "尖峰相关", "深水相关（组合）", nullptr, "运河/纪念物相关",
    nullptr, nullptr, "沙地相关"
}};
uint32_t annotatedMask() {
    uint32_t mask=0;for(unsigned bit=0;bit<32;++bit)if(flagLabels[bit])mask|=uint32_t(1)<<bit;return mask;
}
uint32_t diagnosticColor(uint32_t value,int bit) {
    if(bit>=0)return (value&(uint32_t(1)<<bit))?0xff54b9e8u:0xff24272bu;
    if(!value)return 0xffc9c5b7u;
    const uint32_t mixed=value*2654435761u;
    const uint32_t r=48+((mixed>>16)&127),g=48+((mixed>>8)&127),b=48+(mixed&127);
    return 0xff000000u|(r<<16)|(g<<8)|b;
}
bool validCamera(const OriginalMapCamera& camera,const OriginalMapAnalysis& analysis,size_t& pixels) {
    return analysis.cropValid() && std::isfinite(camera.centerX)&&std::isfinite(camera.centerY)&&
        camera.centerX>=0&&camera.centerY>=0&&camera.centerX<analysis.cropSide&&camera.centerY<analysis.cropSide&&
        camera.scale>=1&&camera.scale<=4&&originalMapZoomValid(camera)&&camera.width<=2048&&camera.height<=2048&&
        imagePixelCount(camera.width,camera.height,pixels)&&pixels<=2048u*2048u;
}
// Rotate in the square cell basis BEFORE applying the 2:1 diamond aspect.
// The inverse is the transpose. Only camera-relative offsets are transformed.
bool validTurn(FlatMapTurn turn){return turn<=FlatMapTurn::Counterclockwise;}
OriginalMapPoint turnDelta(FlatMapTurn turn,double x,double y,bool inverse=false){
    switch(turn){
        case FlatMapTurn::North:return {x,y};
        case FlatMapTurn::Clockwise:return inverse?OriginalMapPoint{y,-x}:OriginalMapPoint{-y,x};
        case FlatMapTurn::Half:return {-x,-y};
        case FlatMapTurn::Counterclockwise:return inverse?OriginalMapPoint{-y,x}:OriginalMapPoint{y,-x};
    }
    return {}; // validated by each public entry
}
OriginalMapPoint projected(const OriginalMapCamera& camera,double x,double y,FlatMapTurn turn=FlatMapTurn::North) {
    const auto [dx,dy]=turnDelta(turn,x-camera.centerX,y-camera.centerY);
    const auto scale=originalMapEffectiveScale(camera);
    // Canonical flat cell-centre basis, matching the public78x40 diamond.
    return {(dx-dy)*40*scale+double(camera.width)/2,
            (dx+dy)*20*scale+double(camera.height)/2};
}
// Chunks are multiples of 160x80 logical pixels so every chunk centre is an
// integer cell translation of the frame centre and keeps the rounding phase.
constexpr uint32_t chunkLimit=1920,maxLogicalSide=4480;
uint32_t chunkedSide(double need,uint32_t quantum,uint32_t& count,uint32_t& chunk){
    const auto required=uint32_t(std::ceil(need));
    count=(required+chunkLimit-1)/chunkLimit;if(!count)count=1;
    chunk=quantum*((required+quantum*count-1)/(quantum*count));
    return count*chunk;
}
DecodedImage spatialFlags(const OriginalMapTerrain& grid,const OriginalMapAnalysis& analysis,const OriginalMapCamera& camera,int bit,FlatMapTurn turn) {
    size_t count=0;
    if(!std::isfinite(camera.centerX)||!std::isfinite(camera.centerY)||camera.scale<1||camera.scale>4||
       camera.width>2048||camera.height>2048||!imagePixelCount(camera.width,camera.height,count))return {};
    DecodedImage image;image.width=camera.width;image.height=camera.height;image.pixelsBGRA.assign(count,0);
    const int scale=int(camera.scale);
    for(uint32_t y=0;y<analysis.cropSide;++y)for(uint32_t x=0;x<analysis.cropSide;++x) {
        const uint32_t value=grid.flags[size_t(y+analysis.cropOrigin)*OriginalMapTerrain::storageSide+x+analysis.cropOrigin];
        if(value&outsideFlag)continue;
        const auto center=projected(camera,x,y,turn);
        // Half-pixel ties go toward +infinity on both sides of zero;
        // unlike lround, this preserves the phase under integer translations.
        const int left=int(std::floor(center.x+.5))-39*scale,top=int(std::floor(center.y+.5))-20*scale;
        if(left>=int(camera.width)||top>=int(camera.height)||left+78*scale<=0||top+40*scale<=0)continue;
        const uint32_t color=diagnosticColor(value,bit);
        for(int row=0;row<40;++row) {
            const int inset=row<20?38-2*row:2*row-40;
            for(int column=inset;column<78-inset;++column) {
                const bool edge=column==inset||column+1==78-inset||row==0||row==39;
                const uint32_t pixel=camera.outlines&&edge?0xff959ea3u:color;
                for(int sy=0;sy<scale;++sy)for(int sx=0;sx<scale;++sx) {
                    const int px=left+column*scale+sx,py=top+row*scale+sy;
                    if(px>=0&&py>=0&&px<int(camera.width)&&py<int(camera.height))
                        image.pixelsBGRA[size_t(py)*camera.width+size_t(px)]=pixel;
                }
            }
        }
    }
    return image;
}
}
bool originalMapZoomValid(const OriginalMapCamera& camera) {
    return camera.zoom==0.0||(std::isfinite(camera.zoom)&&camera.zoom>=originalMapMinZoom&&camera.zoom<=originalMapMaxZoom);
}
double originalMapZoomStep(const OriginalMapCamera& camera,int direction) {
    static constexpr double steps[]={0.5,0.75,1.0,1.5,2.0,3.0,4.0};
    const double current=std::clamp(originalMapEffectiveScale(camera),originalMapMinZoom,originalMapMaxZoom);
    if(direction>0){for(double s:steps)if(s>current+1e-9)return s;return steps[6];}
    if(direction<0){for(size_t n=7;n-->0;)if(steps[n]<current-1e-9)return steps[n];return steps[0];}
    return current;
}
OriginalMapPoint originalMapProjectTile(const OriginalMapCamera& camera,double x,double y){return projected(camera,x,y);}
static OriginalMapPoint unprojected(const OriginalMapCamera& camera,double imageX,double imageY,FlatMapTurn turn){
    const double scale=originalMapEffectiveScale(camera);
    const double dx=(imageX-double(camera.width)/2)/(40*scale),dy=(imageY-double(camera.height)/2)/(20*scale);
    const auto offset=turnDelta(turn,(dx+dy)/2,(dy-dx)/2,true);
    return {camera.centerX+offset.x,camera.centerY+offset.y};
}
OriginalMapPoint originalMapUnprojectPoint(const OriginalMapCamera& camera,double imageX,double imageY){
    return unprojected(camera,imageX,imageY,FlatMapTurn::North);
}
static bool validFlatOffset(FlatMapTurn turn,double scale,OriginalMapPoint offset){
    return validTurn(turn)&&scale>=originalMapMinZoom&&scale<=originalMapMaxZoom&&
           std::isfinite(offset.x)&&std::isfinite(offset.y);
}
std::optional<OriginalMapPoint> flatMapDisplayPoint(FlatMapTurn turn,unsigned side,OriginalMapPoint world){
    if(!side||side>OriginalMapTerrain::storageSide||!validTurn(turn)||
       !(world.x>=0&&world.y>=0&&world.x<=side-1&&world.y<=side-1))return std::nullopt;
    const double mid=(side-1)*.5;
    auto p=turnDelta(turn,world.x-mid,world.y-mid);
    return OriginalMapPoint{mid+p.x,mid+p.y};
}
std::optional<OriginalMapPoint> flatMapPanDelta(FlatMapTurn turn,double scale,OriginalMapPoint screen){
    if(!validFlatOffset(turn,scale,screen))return std::nullopt;
    const double east=screen.x/(80.0*scale),south=screen.y/(40.0*scale);
    return turnDelta(turn,south+east,south-east,true);
}
std::optional<OriginalMapPoint> flatMapZoomDelta(FlatMapTurn turn,double oldScale,OriginalMapPoint a,
                                                double newScale,OriginalMapPoint b){
    if(!validFlatOffset(turn,oldScale,a)||!validFlatOffset(turn,newScale,b))return std::nullopt;
    // Preserve the live north-facing arithmetic order, including fractional zoom.
    const double dx=(a.x/oldScale-b.x/newScale)/40.0;
    const double dy=(a.y/oldScale-b.y/newScale)/20.0;
    if(!std::isfinite(dx)||!std::isfinite(dy))return std::nullopt;
    return turnDelta(turn,(dx+dy)/2.0,(dy-dx)/2.0,true);
}
std::optional<std::array<OriginalMapPoint,4>> flatMapViewport(const OriginalMapCamera& c,FlatMapTurn turn){
    if(!c.width||!c.height||!originalMapZoomValid(c)||
       !validFlatOffset(turn,originalMapEffectiveScale(c),{c.centerX,c.centerY}))return std::nullopt;
    return std::array<OriginalMapPoint,4>{unprojected(c,0,0,turn),unprojected(c,c.width,0,turn),
        unprojected(c,c.width,c.height,turn),unprojected(c,0,c.height,turn)};
}
std::optional<OriginalMapZoomPlan> planOriginalMapZoom(const OriginalMapCamera& camera) {
    if(!originalMapZoomValid(camera)||camera.scale<1||camera.scale>4||!camera.width||!camera.height)return std::nullopt;
    OriginalMapZoomPlan plan;plan.logical=camera;
    if(camera.zoom==0.0)return plan;
    if(camera.zoom==std::floor(camera.zoom)){plan.logical.scale=uint32_t(camera.zoom);plan.logical.zoom=0.0;return plan;}
    plan.passthrough=false;plan.factor=camera.zoom;plan.logical.scale=1;plan.logical.zoom=0.0;
    uint32_t count=0,chunk=0;
    plan.logical.width=chunkedSide(double(camera.width)/camera.zoom+2,160,count,chunk);
    plan.logical.height=chunkedSide(double(camera.height)/camera.zoom+2,80,count,chunk);
    if(plan.logical.width>maxLogicalSide||plan.logical.height>maxLogicalSide)return std::nullopt;
    return plan;
}
namespace {
// Raw buffer: a zoom-out frame may exceed DecodedImage's 4096 side limit.
// Flat contiguous tap tables + row-cached two-pass separable horizontal-then-vertical resampler.
DecodedImage resampleRaw(const std::vector<uint32_t>& pixels,uint32_t inWidth,uint32_t inHeight,double factor,uint32_t width,uint32_t height) {
    size_t count=0;
    if(!imagePixelCount(width,height,count)||!(factor>0)||pixels.size()!=size_t(inWidth)*inHeight)return {};
    // Area weights per axis: destination pixel d covers logical [(d-W/2)/z+WL/2, +1/z).
    struct Tap{uint32_t index;float weight;};
    struct AxisTaps{std::vector<uint32_t> offsets;std::vector<Tap> taps;uint32_t maxTaps=0;};
    const auto buildAxis=[&](uint32_t out,uint32_t in){
        AxisTaps axis;axis.offsets.reserve(size_t(out)+1);axis.offsets.push_back(0);
        axis.taps.reserve(size_t(out)*3);
        for(uint32_t d=0;d<out;++d){
            const double s0=(double(d)-double(out)/2)/factor+double(in)/2,s1=s0+1/factor;
            const uint32_t start=uint32_t(axis.taps.size());
            for(int64_t k=int64_t(std::floor(s0));double(k)<s1;++k){
                const double overlap=std::min(s1,double(k+1))-std::max(s0,double(k));
                if(overlap<=0||k<0||k>=int64_t(in))continue;
                axis.taps.push_back({uint32_t(k),float(overlap*factor)});
            }
            const uint32_t span=uint32_t(axis.taps.size())-start;
            if(span>axis.maxTaps)axis.maxTaps=span;
            axis.offsets.push_back(uint32_t(axis.taps.size()));
        }
        return axis;
    };
    const auto xs=buildAxis(width,inWidth),ys=buildAxis(height,inHeight);
    struct RowSlot{uint32_t srcRow=UINT32_MAX;uint64_t age=0;std::vector<float> rgba;};
    const size_t cacheSize=std::max<size_t>(4,size_t(ys.maxTaps));
    std::vector<RowSlot> rowCache(cacheSize);
    for(auto& slot:rowCache)slot.rgba.resize(size_t(width)*4);
    uint64_t clock=0;
    const auto getHorRow=[&](uint32_t srcRow)->const float*{
        for(auto& slot:rowCache)if(slot.srcRow==srcRow){slot.age=++clock;return slot.rgba.data();}
        size_t victim=0;
        for(size_t i=1;i<cacheSize;++i)if(rowCache[i].age<rowCache[victim].age)victim=i;
        auto& slot=rowCache[victim];slot.srcRow=srcRow;slot.age=++clock;
        float* dst=slot.rgba.data();
        const uint32_t* srow=pixels.data()+size_t(srcRow)*inWidth;
        for(uint32_t x=0;x<width;++x){
            float b=0,g=0,r=0,a=0;
            const uint32_t beg=xs.offsets[x],end=xs.offsets[x+1];
            for(uint32_t i=beg;i<end;++i){
                const uint32_t p=srow[xs.taps[i].index];if(!p)continue;
                const float w=xs.taps[i].weight;
                b+=w*float(p&255u);
                g+=w*float((p>>8)&255u);
                r+=w*float((p>>16)&255u);
                a+=w*float(p>>24);
            }
            const size_t o=size_t(x)*4;
            dst[o]=b;dst[o+1]=g;dst[o+2]=r;dst[o+3]=a;
        }
        return dst;
    };
    std::vector<const float*> rowPtrs(ys.maxTaps);
    std::vector<float> rowWeights(ys.maxTaps);
    DecodedImage out;out.width=width;out.height=height;out.pixelsBGRA.assign(count,0);
    for(uint32_t y=0;y<height;++y){
        const uint32_t beg=ys.offsets[y],end=ys.offsets[y+1],taps=end-beg;
        if(!taps)continue;
        for(uint32_t i=0;i<taps;++i){
            rowPtrs[i]=getHorRow(ys.taps[beg+i].index);
            rowWeights[i]=ys.taps[beg+i].weight;
        }
        uint32_t* outRow=out.pixelsBGRA.data()+size_t(y)*width;
        for(uint32_t x=0;x<width;++x){
            const size_t o=size_t(x)*4;
            float b=0,g=0,r=0,a=0;
            for(uint32_t i=0;i<taps;++i){
                const float wy=rowWeights[i];
                const float* hr=rowPtrs[i]+o;
                b+=wy*hr[0];g+=wy*hr[1];r+=wy*hr[2];a+=wy*hr[3];
            }
            const uint32_t pb=uint32_t(std::min(255.f,std::floor(b+.5f)));
            const uint32_t pg=uint32_t(std::min(255.f,std::floor(g+.5f)));
            const uint32_t pr=uint32_t(std::min(255.f,std::floor(r+.5f)));
            const uint32_t pa=uint32_t(std::min(255.f,std::floor(a+.5f)));
            outRow[x]=pb|(pg<<8)|(pr<<16)|(pa<<24);
        }
    }
    return out;
}
}
DecodedImage resampleOriginalMapFrame(const DecodedImage& logical,const OriginalMapZoomPlan& plan,uint32_t width,uint32_t height) {
    if(!logical.valid())return {};
    if(plan.passthrough)return logical.width==width&&logical.height==height?logical:DecodedImage{};
    try{return resampleRaw(logical.pixelsBGRA,logical.width,logical.height,plan.factor,width,height);}
    catch(const std::bad_alloc&){return {};}
}
OriginalMapZoomedFrame renderOriginalMapZoomed(const OriginalMapCamera& camera,
        const std::function<DecodedImage(const OriginalMapCamera&)>& renderInteger) {
    OriginalMapZoomedFrame frame;const auto plan=planOriginalMapZoom(camera);
    if(!plan||!renderInteger)return frame;
    try {
        if(plan->passthrough){
            frame.chunks=1;frame.image=renderInteger(plan->logical);
            if(!frame.image.valid()||frame.image.width!=camera.width||frame.image.height!=camera.height){frame.image={};frame.refusedChunks=1;}
            return frame;
        }
        uint32_t nx=0,cw=0,ny=0,ch=0;
        chunkedSide(double(camera.width)/camera.zoom+2,160,nx,cw);
        chunkedSide(double(camera.height)/camera.zoom+2,80,ny,ch);
        const auto& L=plan->logical;
        std::vector<uint32_t> logical(size_t(L.width)*L.height,0);
        for(uint32_t j=0;j<ny;++j)for(uint32_t i=0;i<nx;++i){
            ++frame.chunks;
            auto chunk=L;chunk.width=cw;chunk.height=ch;
            const int64_t a=int64_t(i*cw)+cw/2-int64_t(L.width/2),b=int64_t(j*ch)+ch/2-int64_t(L.height/2);
            const int64_t u=a/40,v=b/20; // both even by construction
            chunk.centerX=L.centerX+double((u+v)/2);chunk.centerY=L.centerY+double((v-u)/2);
            const auto part=renderInteger(chunk);
            if(!part.valid()||part.width!=cw||part.height!=ch){++frame.refusedChunks;continue;}
            for(uint32_t y=0;y<ch;++y)std::copy_n(part.pixelsBGRA.begin()+size_t(y)*cw,cw,
                logical.begin()+size_t(j*ch+y)*L.width+i*cw);
        }
        frame.image=resampleRaw(logical,L.width,L.height,plan->factor,camera.width,camera.height);
    }catch(const std::bad_alloc&){frame.image={};}
    return frame;
}
std::optional<OriginalMapCellLayers> parseOriginalMapCellLayers(const std::vector<uint8_t>& payload) {
    const size_t end=OriginalMapCellLayers::mapperFertileOffset+OriginalMapCellLayers::cells;
    if(payload.size()<end||payload.size()>maxDecoded||
       !std::equal(citySignature.begin(),citySignature.end(),payload.begin()))return std::nullopt;
    const uint32_t side=detail::u32(payload.data()+sideOffset);
    if(!side||side>OriginalMapTerrain::storageSide)return std::nullopt;
    try {
        OriginalMapCellLayers layers;layers.objects.resize(terrainCells);
        for(size_t i=0;i<terrainCells;++i)layers.objects[i]=detail::u32(payload.data()+OriginalMapCellLayers::objectsOffset+4*i);
        auto copy=[&](size_t offset,std::vector<uint8_t>& target){target.assign(payload.begin()+offset,payload.begin()+offset+terrainCells);};
        copy(OriginalMapCellLayers::edgesOffset,layers.edges);
        copy(OriginalMapCellLayers::mapperRandomOffset,layers.mapperRandom);
        copy(OriginalMapCellLayers::mapperFertileOffset,layers.mapperFertile);
        return layers;
    }catch(const std::bad_alloc&){return std::nullopt;}
}
std::optional<OriginalMapRawLayer> parseOriginalMapRawLayer(const std::vector<uint8_t>& payload,OriginalMapRawSpec spec) {
    if((spec.width!=1&&spec.width!=2&&spec.width!=4)||payload.size()<88||payload.size()>maxDecoded||
       !std::equal(citySignature.begin(),citySignature.end(),payload.begin()))return std::nullopt;
    const auto side=detail::u32(payload.data()+sideOffset);
    const size_t bytes=terrainCells*spec.width;
    if(!side||side>228||spec.offset>payload.size()||bytes>payload.size()-spec.offset)return std::nullopt;
    try {
        OriginalMapRawLayer layer;layer.spec=spec;layer.values.resize(terrainCells);
        for(size_t i=0;i<terrainCells;++i){const auto* p=payload.data()+spec.offset+i*spec.width;
            layer.values[i]=spec.width==1?p[0]:spec.width==2?detail::u16(p):detail::u32(p);}
        return layer;
    }catch(const std::bad_alloc&){return std::nullopt;}
}
OriginalMapContainerResult decodeOriginalMapContainer(const std::vector<uint8_t>& input) {
    OriginalMapContainerResult result;result.inputBytes=input.size();
    if(input.size()>maxInput){result.failure=OriginalMapStatus::BudgetExceeded;return result;}
    if(input.size()<4||detail::u32(input.data())!=0xfedcbaaa)return result;
    try {
        std::vector<uint8_t> decoded;
        size_t cursor=4;
        while(cursor<input.size()) {
            if(result.frames==maxFrames){result.failure=OriginalMapStatus::BudgetExceeded;return result;}
            if(input.size()-cursor<12){result.failure=OriginalMapStatus::InvalidContainer;return result;}
            const auto* record=input.data()+cursor;
            if(detail::u32(record)!=0xabcdefff){result.failure=OriginalMapStatus::UnsupportedContainer;return result;}
            const size_t encoded=detail::u32(record+4),declared=detail::u32(record+8);
            if(!encoded || encoded>2*maxChunk || !declared || declared>maxChunk || declared>maxDecoded-decoded.size()) {
                result.failure=OriginalMapStatus::BudgetExceeded;return result;
            }
            if(encoded>input.size()-cursor-12){result.failure=OriginalMapStatus::InvalidContainer;return result;}
            std::array<uint8_t,maxChunk+1> output{};
            z_stream stream{};
            stream.next_in=const_cast<Bytef*>(record+12);stream.avail_in=uInt(encoded);
            stream.next_out=output.data();stream.avail_out=output.size();
            if(inflateInit(&stream)!=Z_OK){result.failure=OriginalMapStatus::InvalidContainer;return result;}
            const int status=inflate(&stream,Z_FINISH);
            const bool good=status==Z_STREAM_END && stream.total_out==declared && stream.total_in==encoded;
            inflateEnd(&stream);
            if(!good){result.failure=OriginalMapStatus::InvalidContainer;return result;}
            decoded.insert(decoded.end(),output.begin(),output.begin()+declared);
            cursor+=12+encoded;++result.frames;
        }
        if(!result.frames){result.failure=OriginalMapStatus::InvalidContainer;return result;}
        result.payload=std::move(decoded);result.complete=true;
    }catch(const std::bad_alloc&){result.failure=OriginalMapStatus::BudgetExceeded;}
    return result;
}
OriginalMapResult parseOriginalMapPayload(const std::vector<uint8_t>& decoded,std::optional<OriginalMapRawSpec> diagnosticSpec) {
    OriginalMapResult result;
    if(decoded.size()>maxDecoded){result.status=OriginalMapStatus::BudgetExceeded;return result;}
    result.decodedBytes=decoded.size();
    try {
        if(decoded.size()<citySignature.size() || !std::equal(citySignature.begin(),citySignature.end(),decoded.begin())) {
            result.status=OriginalMapStatus::UnsupportedRole;return result;
        }
        if(decoded.size()<terrainOffset+terrainCells*4) {result.status=OriginalMapStatus::InvalidGrid;return result;}
        const uint32_t side=detail::u32(decoded.data()+sideOffset);
        if(!side || side>OriginalMapTerrain::storageSide) {result.status=OriginalMapStatus::InvalidGrid;return result;}
        OriginalMapTerrain grid;grid.activeSide=side;grid.flags.resize(terrainCells);
        for(size_t index=0;index<terrainCells;++index)grid.flags[index]=detail::u32(decoded.data()+terrainOffset+index*4);
        result.cellLayers=parseOriginalMapCellLayers(decoded);
        if(diagnosticSpec)result.diagnosticRawLayer=parseOriginalMapRawLayer(decoded,*diagnosticSpec);
        result.terrain=std::move(grid);result.status=OriginalMapStatus::LoadedTerrain;
    } catch(const std::bad_alloc&) {result.status=OriginalMapStatus::BudgetExceeded;}
    return result;
}
OriginalMapResult loadOriginalMapTerrain(const std::string& path,std::optional<OriginalMapRawSpec> diagnosticSpec) {
    OriginalMapResult result;std::vector<uint8_t> input;
    if(!detail::readFile(path,maxInput,input))return result;
    auto container=decodeOriginalMapContainer(input);
    if(!container.complete){result.status=container.failure;result.inputBytes=container.inputBytes;result.frames=container.frames;return result;}
    result=parseOriginalMapPayload(container.payload,diagnosticSpec);
    result.inputBytes=container.inputBytes;result.frames=container.frames;return result;
}
OriginalMapAnalysis analyzeOriginalMap(const OriginalMapTerrain& grid) {
    OriginalMapAnalysis result;if(!grid.valid())return result;
    switch(grid.activeSide){case 84:case 112:case 140:case 170:case 226:result.cropSupported=true;break;default:break;}
    if(result.cropSupported){result.cropSide=grid.activeSide;result.cropOrigin=(OriginalMapTerrain::storageSide-grid.activeSide)/2;}
    const uint32_t known=annotatedMask();
    for(size_t index=0;index<grid.flags.size();++index){
        const uint32_t value=grid.flags[index];if(value&outsideFlag)continue;
        ++result.activeCells;
        const size_t x=index%OriginalMapTerrain::storageSide,y=index/OriginalMapTerrain::storageSide;
        if(!result.cropSupported || x<result.cropOrigin || y<result.cropOrigin || x>=result.cropOrigin+result.cropSide || y>=result.cropOrigin+result.cropSide)++result.outsideCropCells;
        const uint32_t unknown=value&~known;result.unknownBits|=unknown;
        if(unknown)++result.unknownFlagCells;
        for(unsigned bit=0;bit<32;++bit)if(unknown&(uint32_t(1)<<bit))++result.unknownBitOccurrences[bit];
    }
    return result;
}
std::string originalMapFlagLabel(unsigned bit) {
    if(bit>=32)return "无效位";
    return flagLabels[bit]?std::string("公开标注：")+flagLabels[bit]:"unknown：无公开标注";
}
DecodedImage renderOriginalMapFlags(const OriginalMapTerrain& grid,int bit,bool crop) {return renderOriginalMapValues(grid,grid.flags,bit,crop);}
DecodedImage renderOriginalMapValues(const OriginalMapTerrain& grid,const std::vector<uint32_t>& values,int bit,bool crop) {
    if(!grid.valid() || values.size()!=grid.flags.size() || bit<-1 || bit>31)return {};
    const auto analysis=analyzeOriginalMap(grid);if(crop && !analysis.cropValid())return {};
    try {
        const uint32_t side=crop?analysis.cropSide:OriginalMapTerrain::storageSide;
        const uint32_t origin=crop?analysis.cropOrigin:0;
        DecodedImage image;image.width=image.height=side;image.pixelsBGRA.reserve(size_t(side)*side);
        for(uint32_t y=0;y<side;++y)for(uint32_t x=0;x<side;++x) {
            const uint32_t value=grid.flags[size_t(y+origin)*OriginalMapTerrain::storageSide+x+origin];
            if(crop && (value&outsideFlag)){image.pixelsBGRA.push_back(0);continue;}
            // Reuse the same independent numerical palette in both views.
            image.pixelsBGRA.push_back(diagnosticColor(values[size_t(y+origin)*OriginalMapTerrain::storageSide+x+origin],bit));
        }
        return image;
    }catch(const std::bad_alloc&){return {};}
}
std::optional<OriginalMapPoint> projectOriginalMapCell(const OriginalMapTerrain& grid,const OriginalMapCamera& camera,
                                                     uint32_t activeX,uint32_t activeY) {
    return projectOriginalMapCell(analyzeOriginalMap(grid),camera,activeX,activeY);
}
std::optional<OriginalMapPoint> projectOriginalMapCell(const OriginalMapAnalysis& analysis,const OriginalMapCamera& camera,
                                                     uint32_t activeX,uint32_t activeY) {
    return projectFlatMapCell(analysis,camera,FlatMapTurn::North,activeX,activeY);
}
std::optional<OriginalMapPoint> projectFlatMapCell(const OriginalMapAnalysis& analysis,const OriginalMapCamera& camera,
                                                  FlatMapTurn turn,uint32_t activeX,uint32_t activeY){
    size_t count=0;
    if(!validTurn(turn)||!validCamera(camera,analysis,count)||activeX>=analysis.cropSide||activeY>=analysis.cropSide)return std::nullopt;
    return projected(camera,activeX,activeY,turn);
}
std::optional<std::pair<uint32_t,uint32_t>> originalMapCellAtPoint(const OriginalMapTerrain& grid,const OriginalMapCamera& camera,double imageX,double imageY){
    return pickFlatMapCell(analyzeOriginalMap(grid),camera,FlatMapTurn::North,imageX,imageY);
}
std::optional<std::pair<uint32_t,uint32_t>> pickFlatMapCell(const OriginalMapAnalysis& analysis,const OriginalMapCamera& camera,
                                                          FlatMapTurn turn,double imageX,double imageY){
    size_t count=0;
    if(!validTurn(turn)||!validCamera(camera,analysis,count)||!std::isfinite(imageX)||!std::isfinite(imageY)||
       imageX<0||imageY<0||imageX>=camera.width||imageY>=camera.height)return std::nullopt;
    // Round in WORLD coordinates to retain the original half-open ownership of shared edges.
    const auto point=unprojected(camera,imageX,imageY,turn);
    const double x=std::floor(point.x+0.5);
    const double y=std::floor(point.y+0.5);
    if(x<0||y<0||x>=analysis.cropSide||y>=analysis.cropSide)return std::nullopt;
    return std::make_pair(uint32_t(x),uint32_t(y));
}
DecodedImage renderOriginalMapSpatialFlags(const OriginalMapTerrain& grid,const OriginalMapCamera& camera,int bit) {
    return renderFlatMapFlags(grid,camera,FlatMapTurn::North,bit);
}
DecodedImage renderFlatMapFlags(const OriginalMapTerrain& grid,const OriginalMapCamera& camera,FlatMapTurn turn,int bit){
    if(!validTurn(turn)||bit<-1||bit>31)return {};
    const auto analysis=analyzeOriginalMap(grid);size_t count=0;if(!validCamera(camera,analysis,count))return {};
    try {
        if(camera.zoom==0.0)return spatialFlags(grid,analysis,camera,bit,turn);
        // The zoom splitter expresses its chunk centres in the screen-aligned
        // cell basis. Convert the DELTA back to the authored world; an outer
        // chunk can legitimately have its centre beyond the crop.
        return renderOriginalMapZoomed(camera,[&](OriginalMapCamera c){
            if(turn!=FlatMapTurn::North){
                const auto offset=turnDelta(turn,c.centerX-camera.centerX,c.centerY-camera.centerY,true);
                c.centerX=camera.centerX+offset.x;c.centerY=camera.centerY+offset.y;
            }
            return spatialFlags(grid,analysis,c,bit,turn);
        }).image;
    }catch(const std::bad_alloc&){return {};}
}
std::string describeOriginalMap(const OriginalMapResult& result) {
    switch(result.status) {
    case OriginalMapStatus::LoadedTerrain:return "原始城市地图地形网格：存储228×228，活动边长字段 "+std::to_string(result.terrain.activeSide)+"；只读，无城市状态绑定；额外原始逐格字段"+(result.cellLayers?std::string("已完整保留，选图关系未知"):std::string("未完整保留"));
    case OriginalMapStatus::ReadFailure:return "地图文件不可读取或超出输入限制";
    case OriginalMapStatus::InvalidContainer:return "地图压缩容器不完整、校验失败或长度不符";
    case OriginalMapStatus::UnsupportedContainer:return "未支持的压缩容器或记录结构";
    case OriginalMapStatus::UnsupportedRole:return "非已验证城市地图头；帝国地图等内部布局尚未支持";
    case OriginalMapStatus::InvalidGrid:return "城市地图尺寸或地形网格范围无效";
    case OriginalMapStatus::BudgetExceeded:return "地图读取/解码预算超限或分配失败";
    }
    return "地图载入失败";
}
} // namespace game_lab
