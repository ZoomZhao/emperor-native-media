#pragma once
#include "emperor_assets.hpp"
#include <string>
#include <vector>
#include <array>
#include <functional>
#include <optional>

namespace game_lab {
enum class OriginalMapStatus { LoadedTerrain, ReadFailure, InvalidContainer, UnsupportedContainer, UnsupportedRole, InvalidGrid, BudgetExceeded };
struct OriginalMapTerrain {
    static constexpr uint32_t storageSide=228;
    uint32_t activeSide=0;
    std::vector<uint32_t> flags;
    bool valid() const { return activeSide>0 && activeSide<=storageSide && flags.size()==size_t(storageSide)*storageSide; }
};
// Public modern mapper variable names only; runtime consumption is unknown.
struct OriginalMapCellLayers {
    static constexpr size_t cells=228u*228u;
    static constexpr size_t edgesOffset=209471,objectsOffset=469391,
        mapperRandomOffset=729311,mapperFertileOffset=937255;
    std::vector<uint32_t> objects;
    std::vector<uint8_t> edges,mapperRandom,mapperFertile;
    bool valid() const { return objects.size()==cells&&edges.size()==cells&&
        mapperRandom.size()==cells&&mapperFertile.size()==cells; }
};
std::optional<OriginalMapCellLayers> parseOriginalMapCellLayers(const std::vector<uint8_t>& logicalPayload);
// Caller-selected diagnostic reshape; neither location nor image semantics inferred.
struct OriginalMapRawSpec { size_t offset=0; unsigned width=0; };
struct OriginalMapRawLayer {
    OriginalMapRawSpec spec;
    std::vector<uint32_t> values;
    bool valid() const { return (spec.width==1||spec.width==2||spec.width==4)&&values.size()==228u*228u; }
};
std::optional<OriginalMapRawLayer> parseOriginalMapRawLayer(const std::vector<uint8_t>& logicalPayload,OriginalMapRawSpec);
struct OriginalMapResult {
    OriginalMapStatus status=OriginalMapStatus::ReadFailure;
    OriginalMapTerrain terrain;
    std::optional<OriginalMapCellLayers> cellLayers;
    std::optional<OriginalMapRawLayer> diagnosticRawLayer;
    size_t inputBytes=0,decodedBytes=0,frames=0;
};
struct OriginalMapAnalysis {
    bool cropSupported=false;
    uint32_t cropOrigin=0,cropSide=0,unknownBits=0;
    size_t activeCells=0,outsideCropCells=0,unknownFlagCells=0;
    std::array<size_t,32> unknownBitOccurrences{};
    bool cropValid() const { return cropSupported && activeCells>0 && outsideCropCells==0; }
};
// Shared bounded compressed-data and city-payload stages. Non-city PAK parts
// may be complete containers without being city maps; no partial bytes publish.
struct OriginalMapContainerResult {
    bool complete=false;
    OriginalMapStatus failure=OriginalMapStatus::InvalidContainer;
    std::vector<uint8_t> payload;
    size_t inputBytes=0,frames=0;
};
OriginalMapContainerResult decodeOriginalMapContainer(const std::vector<uint8_t>&);
OriginalMapResult parseOriginalMapPayload(const std::vector<uint8_t>&,
    std::optional<OriginalMapRawSpec> diagnosticSpec=std::nullopt);
// Authored implementation from public format facts and byte validation.
// No city state, game rules, GPL parser/renderer or original code.
OriginalMapResult loadOriginalMapTerrain(const std::string& absolutePath,
    std::optional<OriginalMapRawSpec> diagnosticSpec=std::nullopt);
// Diagnostic colors encode values/bits only, not game terrain semantics.
OriginalMapAnalysis analyzeOriginalMap(const OriginalMapTerrain&);
std::string originalMapFlagLabel(unsigned bit);
DecodedImage renderOriginalMapFlags(const OriginalMapTerrain&,int bit=-1,bool crop=false);
// Raw diagnostic values use only the terrain off-map mask, never their own bits.
DecodedImage renderOriginalMapValues(const OriginalMapTerrain&,const std::vector<uint32_t>&,int bit=-1,bool crop=false);
// Flat diagnostic camera in validated active-crop coordinates. No screenshot
// positions, original palette, elevation rules or SG3 selector are embedded.
struct OriginalMapCamera {
    double centerX=0,centerY=0;
    uint32_t width=798,height=720,scale=1;
    bool outlines=true;
    // Optional fractional zoom. 0 keeps the integer `scale` path unchanged;
    // a positive value in [originalMapMinZoom,originalMapMaxZoom] replaces it.
    double zoom=0.0;
};
inline constexpr double originalMapMinZoom=0.5,originalMapMaxZoom=4.0;
// The single scale used for projection, picking and pixel placement.
inline double originalMapEffectiveScale(const OriginalMapCamera& camera){
    return camera.zoom>0.0?camera.zoom:double(camera.scale);
}
bool originalMapZoomValid(const OriginalMapCamera&);
// Next/previous step of {0.5,0.75,1,1.5,2,3,4} from the camera's effective scale.
double originalMapZoomStep(const OriginalMapCamera&,int direction);
struct OriginalMapPoint { double x=0,y=0; };
// Continuous, unvalidated flat-diamond projection of a cell centre and its inverse.
OriginalMapPoint originalMapProjectTile(const OriginalMapCamera&,double activeX,double activeY);
OriginalMapPoint originalMapUnprojectPoint(const OriginalMapCamera&,double imageX,double imageY);
// Fractional zoom renders an integer scale-1 frame and area-resamples it. A
// zoom equal to 1..4 (or unset) is a passthrough to the integer path.
struct OriginalMapZoomPlan {
    bool passthrough=true;
    OriginalMapCamera logical; // scale-1 frame (or the integer camera when passing through)
    double factor=1.0;          // destination pixels per logical pixel
};
std::optional<OriginalMapZoomPlan> planOriginalMapZoom(const OriginalMapCamera&);
DecodedImage resampleOriginalMapFrame(const DecodedImage& logical,const OriginalMapZoomPlan&,uint32_t width,uint32_t height);
// Renders `camera` through `renderInteger`, which receives integer-scale cameras
// no larger than 2048x2048 (zoom-outs are split into phase-exact chunks). Chunks
// the callback refuses stay transparent and are counted in `refusedChunks`.
struct OriginalMapZoomedFrame { DecodedImage image; size_t chunks=0,refusedChunks=0; };
OriginalMapZoomedFrame renderOriginalMapZoomed(const OriginalMapCamera&,
    const std::function<DecodedImage(const OriginalMapCamera&)>& renderInteger);
std::optional<OriginalMapPoint> projectOriginalMapCell(const OriginalMapAnalysis&,const OriginalMapCamera&,uint32_t activeX,uint32_t activeY);
std::optional<OriginalMapPoint> projectOriginalMapCell(const OriginalMapTerrain&,const OriginalMapCamera&,uint32_t activeX,uint32_t activeY);
// Inverse of the native flat-diamond projection, in image pixels. This does
// not assert the original executable's mouse projection or placement rules.
std::optional<std::pair<uint32_t,uint32_t>> originalMapCellAtPoint(const OriginalMapTerrain&,const OriginalMapCamera&,double imageX,double imageY);
DecodedImage renderOriginalMapSpatialFlags(const OriginalMapTerrain&,const OriginalMapCamera&,int bit=-1);
// Diagnostic flat plane only. These are rotations of the displayed world
// around the camera centre, not original save view codes, placement rotations
// or permission to rotate the live sprite renderer. Coordinates stay in the
// authored world. Deliberately not a field of the shared live camera.
enum class FlatMapTurn : uint8_t { North, Clockwise, Half, Counterclockwise };
// Associate the four display bases with the documented leftmost draw
// corners. This is not a conversion from a user action or a saved state.
inline std::optional<unsigned> flatMapDisplayView(FlatMapTurn turn){
    constexpr unsigned codes[]={0,6,4,2};
    if(turn>FlatMapTurn::Counterclockwise)return std::nullopt;
    return codes[unsigned(turn)];
}
// Bring a world cell or fractional camera centre into a temporary square
// display grid. The storage grid, saved view and terrain are not mutated.
std::optional<OriginalMapPoint> flatMapDisplayPoint(FlatMapTurn,unsigned side,OriginalMapPoint world);
// Screen offsets are in image pixels (+right, +down), not grid units.
// Results are world offsets BEFORE map-edge clamping. Zoom anchors are
// relative to each image midpoint, which may move on a viewport resize.
std::optional<OriginalMapPoint> flatMapPanDelta(FlatMapTurn,double scale,OriginalMapPoint screen);
std::optional<OriginalMapPoint> flatMapZoomDelta(FlatMapTurn,double oldScale,OriginalMapPoint oldOffset,
                                                 double newScale,OriginalMapPoint newOffset);
// Unclipped world corners in screen TL, TR, BR, BL order, not an AABB.
std::optional<std::array<OriginalMapPoint,4>> flatMapViewport(const OriginalMapCamera&,FlatMapTurn);
std::optional<OriginalMapPoint> projectFlatMapCell(const OriginalMapAnalysis&,const OriginalMapCamera&,
    FlatMapTurn,uint32_t activeX,uint32_t activeY);
std::optional<std::pair<uint32_t,uint32_t>> pickFlatMapCell(const OriginalMapAnalysis&,const OriginalMapCamera&,
    FlatMapTurn,double imageX,double imageY);
DecodedImage renderFlatMapFlags(const OriginalMapTerrain&,const OriginalMapCamera&,FlatMapTurn,int bit=-1);
std::string describeOriginalMap(const OriginalMapResult&);
} // namespace game_lab
