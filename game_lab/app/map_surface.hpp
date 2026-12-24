// SPDX-License-Identifier: MIT
#pragma once
#include "../original_scene_timeline.hpp"
#include "../map_reference.hpp"
#include "../original_building_scene.hpp"
#include "../resource_root.hpp"
#include "city_notifications.hpp"
#include "../original_world_snapshot.hpp"
#include <map>
#include <memory>
#include <optional>
#include <functional>

namespace game_lab {
// Convert the view-0 draw rectangle's top-left table entry to an active
// map cell for the 5A0F60 effect projection. Edge-table fallbacks are unbound.
std::optional<std::array<int32_t,2>> cityView0EffectOrigin(int64_t column,int64_t row,int64_t side);
struct SavedMarketFoodOrder {int minimum,desired;};
std::optional<SavedMarketFoodOrder> savedMarketFoodOrder(const OriginalCombinedState&,size_t);
struct OriginalMapSource;
enum class CityBuildingFilter { All, None, Agriculture, Supplies, Ancestors, Industry, Water, Medicine, Hazard };
bool cityReportShowsBuilding(CityBuildingFilter filter,unsigned type);
// HYPOTHESIS(xia-overlay-symbols): China_Overlay has two sets of a
// single square, centre and eight rim pieces in clockwise order.
inline unsigned cityReportFloor(unsigned x,unsigned y,unsigned w,unsigned h,bool housing){
    const unsigned base=housing?564:554;
    if(w<2||h<2)return base;
    if(!y)return base+(!x?2:x+1==w?4:3);
    if(y+1==h)return base+(!x?8:x+1==w?6:7);
    return base+(!x?9:x+1==w?5:1);
}
// The native transaction must reject failures in either rendered layer.
inline bool nativeSceneResourcesReady(const OriginalBuildingSceneView& view,size_t expectedObjects){
    return view.image.valid()&&view.placedRecords==expectedObjects&&!view.withheldRecords&&
        !view.bases.decodeFailures&&!view.overlayDecodeFailures&&!view.overlayInvalid&&!view.groundUnresolved;
}

inline bool nativeSceneReady(const OriginalBuildingSceneView& view,size_t expectedObjects){return !view.pixelsDeferred&&nativeSceneResourcesReady(view,expectedObjects);}

enum class AppTradeDirection { Import, Export };
enum class AppTradeRequestBlocker { None, Unbound, OwnCity, Unavailable, Embargo, MissingRoute, Relation, Credit, Departure };
struct AppTradeRequestAvailability {
    AppTradeRequestBlocker blocker=AppTradeRequestBlocker::Unbound;
    int fee=0;
    bool allowed() const{return blocker==AppTradeRequestBlocker::None;}
};
struct AppStorageIntakeChange {
    unsigned resource;
    uint8_t mode;
    unsigned limit;
};
enum class AppMissionConstructionRefusal : uint8_t;
enum class AppSurfaceIssueKind { GroupSideConflict, BlockGeometryUnsupported, ArchiveUnavailable, IndexUnresolved };
struct AppSurfaceIssue {
    uint32_t x=0,y=0,storedWord=0,recordSide=0,groupSide=0;
    AppSurfaceIssueKind kind=AppSurfaceIssueKind::BlockGeometryUnsupported;
};
struct AppSurfaceDiagnostics {
    std::vector<AppSurfaceIssue> cells;
    size_t totalUnknown=0,unlocated=0;
};
// Coordinates are zero-based active-grid positions,not an original-screen origin.
std::string describeAppSurfaceDiagnostics(const AppSurfaceDiagnostics&,size_t maxRows=2048);
struct AppSurfaceCandidateStats {
    size_t structuralCells=0,structuralGroups=0,decodedCells=0,decodedGroups=0,
        drawnCells=0,drawnGroups=0,paintedPixels=0,decodeFailureCells=0,rejectedGroupCells=0,cacheBytes=0;
};
struct AppSurfacePreviewResult {
    DecodedImage image;
    MapImageGridStats verified;
    AppSurfaceCandidateStats candidate;
};
// One step of an explicitly premised combined timeline driven from the saved
// snapshot. The App owns every non-SAV input; this adapter supplies only the
// draw lists and the resource root. A refused frame never installs a partial
// prefix: the saved or last admitted scene stays renderable.
// Documented process lifetime state (SAV.md runtime-source table). A load
// replaces saved city state but never reinitializes these values. CRT seed is
// supplied once by the App; no unresolved event/scheduler field lives here.

enum class AppCampaignChoice { None, Proceed, EnterCity, Bankruptcy, CampaignComplete };
struct AppCampaignCityView {
    const std::string& package;
    unsigned mission;
    const OriginalMapTerrain& terrain;
    const OriginalBuildingProfile& buildings;
};

enum class AppWorkMaterial { Unknown, IronOre, Timber, Paper };
struct AppIronworksInspection {
    int workers, capacity, roadAccess;
    AppWorkMaterial material=AppWorkMaterial::Unknown;
    std::optional<int> units=std::nullopt;
};
AppIronworksInspection appWorkInspection(const OriginalBuildingUpdateState& building,
    const OriginalFigureBuildingLink& link,int capacity,int roadAccess);
// Right-click info dialog for a building that hires its own workers. The
// ordinary menu's Working/Not Working button writes the common +0x6E flag;
// 0x428EB0 returns the model's worker demand only while that byte is clear.
struct AppBuildingWorkingInspection {
    size_t slot=0;
    uint16_t type=0;
    int workers=0, required=0;
    bool working=true;
};

// A transparent, partial walking layer, not a replacement for the city.
// Commands retain source slots but their anchors are in display coordinates.
struct AppWalkerPlane {
    DecodedImage image;
    std::vector<OriginalSceneOverlay> commands;
    size_t omittedCommands=0;
    OriginalSceneHit hit{};
};
// Diagnostic cut through the installed city, never a complete player view.
// Road keys and hits are WORLD storage indices (228 stride); IDs are physical.
struct AppCityTurnSlice {
    DecodedImage image;
    std::map<size_t,unsigned> roads;
    size_t omittedRoads=0,omittedBaseCells=0,omittedOverlays=0;
    size_t staticStamps=0,walkers=0;
    OriginalSceneHit object{};
    std::optional<size_t> road;
};
struct AppCityTimelineStep {
    bool complete=false;
    unsigned updates=0;
    unsigned refusedUpdate=0;
    std::string refusal;
    size_t decodeFailures=0;
};
// Explicit preview convention,not a recovered original painter/anchor rule.
// The strict renderer and its metrics remain unchanged.
AppSurfacePreviewResult renderMapSurfaceCandidateViewport(const OriginalMapTerrain&,
    const OriginalTerrainState&,const std::vector<MapImageGridTileset>&,const OriginalMapCamera&);
// App adapter for the existing image-grid renderer. SAV optionally reconstructs
// ground from its persisted inputs; no screen registration or gameplay is used.
class AppMapSurface {
public:
    explicit AppMapSurface(ResourceRoot root,std::shared_ptr<SG3SpriteCache> spriteCache={});
    ~AppMapSurface();
    AppMapSurface(const AppMapSurface&)=delete;
    AppMapSurface& operator=(const AppMapSurface&)=delete;
    void clear();
    bool select(const std::string& relativeMap, const OriginalMapTerrain& expected);
    bool select(const OriginalMapSource&,const OriginalMapTerrain& expected);
    bool selectSavedBuildings(const OriginalMapTerrain&,const OriginalBuildingProfile&,const OriginalSavedGround* ground=nullptr,uint64_t tickMs=0,const OriginalFigureProfile* figures=nullptr,OriginalFigureRenderSource figureSource=OriginalFigureRenderSource::Saved,const OriginalFigureOrderedPass* ordered=nullptr,std::optional<bool> rampRoadMode=std::nullopt);
    bool selectPostLoadK1(const OriginalSaveResult&,const std::vector<uint8_t>& decodedPayload);
    bool selectPostLoadTimeline(const OriginalSaveResult&,const std::vector<uint8_t>& decodedPayload,
        const std::vector<OriginalSceneTimelineFrame>&,uint32_t previousAdmission,OriginalAnimationClock);
    // SAV playback carries only the current scene and process state by default.
    // Complete frame history is opt-in for bounded replay checks; normal
    // continuous playback must not retain per-frame draw-cell arrays.
    bool prepareCityPlayback(const OriginalSaveResult&,const std::vector<uint8_t>& decodedPayload,
        const OriginalCombinedProcessInputs&,const AppCitySessionState* session=nullptr,bool recordReplay=false,bool loadGroundHypothesis=false);
    bool prepareCampaignOpening(const OriginalMapSource&,unsigned difficulty,uint32_t missionClock,
        const OriginalCombinedProcessInputs&,const AppCitySessionState&,const OriginalWorldPolicy&);
    bool openSavedCityContinuation(const std::string& campaignRelativePath,unsigned targetMission,
        const std::string& sourceCheckpointPath,const AppCitySessionState&,std::string& error);
    AppCityTimelineStep advanceCityPlayback(const OriginalSceneTimelineFrame&);
    // `recorded` is what a later world snapshot reports. `played`, when set,
    // is the process state the first update actually runs; it exists so a
    // normal-mode load hypothesis can run without being recorded as recovered
    // original input (a present event gate in a non-experimental snapshot is a
    // policy promotion).
    bool prepareBoundCityPlayback(const OriginalWorldBoundSource&,const OriginalWorldPolicy& recorded,const AppCitySessionState&,bool replay=false,const OriginalCombinedProcessInputs* played=nullptr,bool loadGroundHypothesis=false);
    std::optional<OriginalWorldSnapshot> worldSnapshot(std::string& error)const;
    bool restoreWorldSnapshot(const OriginalWorldSnapshot&,std::string& error);
    // Version 2 App world from any bound SAV, including a pending campaign
    // choice. Player construction and an entered next city refuse by name.
    std::optional<OriginalAppWorld> appWorld(std::string& error)const;
    bool canSaveAppWorld() const;
    // Rebuilds the SAV inputs as a load does, then installs every persisted
    // value. `played` is the process the next update runs.
    bool restoreAppWorld(const OriginalAppWorld&,const OriginalCombinedProcessInputs& played,std::string& error);
    uint64_t worldRevision()const;
    // Group all successful placements from a single stroke into one Undo.
    void beginConstructionUndo();
    void endConstructionUndo(bool placed);
    bool canUndoConstruction()const;
    std::optional<int64_t> undoConstruction();

    // Opaque complete in-memory checkpoint. It owns mutable state and resource owners;
    // never interpreted as an original SAV or an ENCity version.
    struct CityCheckpoint;
    std::shared_ptr<const CityCheckpoint> cityCheckpoint() const;
    bool restoreCityCheckpoint(const CityCheckpoint&,uint64_t expectedSourceRevision);
    std::optional<OriginalKernelHandle> cityFigureHandle(size_t slot) const;
    bool cityFigureHandleCurrent(const OriginalKernelHandle&) const;
    // Diagnostic fault seam: can reject/throw, never approve unknown gameplay.
    void setCityPublicationProbe(std::function<void(const char*)> p){publicationProbe_=std::move(p);}
    bool placeLaborersCamp(uint16_t x,uint16_t y);
    bool placeMasonsGuild(uint16_t x,uint16_t y);
    bool placeCeramistsGuild(uint16_t x,uint16_t y);
    bool placeWell(uint16_t x,uint16_t y);
    bool placeRoadblock(uint16_t x,uint16_t y);
    bool placeInspectorTower(uint16_t x,uint16_t y);
    bool placeWatchtower(uint16_t x,uint16_t y);
    bool placeAncestralShrine(uint16_t x,uint16_t y);
    bool placeDaoistShrine(uint16_t x,uint16_t y);
    bool placeConfucianAcademy(uint16_t x,uint16_t y);
    bool placeAdministrativeCity(uint16_t x,uint16_t y,unsigned orientation=0);
    bool placeTaxOffice(uint16_t x,uint16_t y);
    bool placeStoneworks(uint16_t x,uint16_t y);
    bool placeLoggingShed(uint16_t x,uint16_t y);
    bool placeCarpentersGuild(uint16_t x,uint16_t y);
    std::optional<AppIronworksInspection> inspectIronworks(int x,int y);
    std::optional<AppIronworksInspection> inspectAcademy(int x,int y);
    std::optional<AppIronworksInspection> inspectTaxOffice(int x,int y);
    bool placeIronworks(uint16_t x,uint16_t y);
    bool placeKiln(uint16_t x,uint16_t y);
    bool placeLacquerwareMaker(uint16_t x,uint16_t y);
    bool placeWeaver(uint16_t x,uint16_t y);
    bool placeClayPit(uint16_t x,uint16_t y);
    bool placeFishingQuay(uint16_t x,uint16_t y);
    bool placeBronzewareStall(uint16_t x,uint16_t y);
    bool placeTeaStall(uint16_t x,uint16_t y);
    bool placePotteryStall(uint16_t x,uint16_t y);
    bool placeFoodStall(uint16_t x,uint16_t y);
    bool placeLinenStall(uint16_t x,uint16_t y);
    bool placeLacquerwareStall(uint16_t x,uint16_t y);
    bool placeSilkStall(uint16_t x,uint16_t y);
    bool placeWaysidePavilion(uint16_t x,uint16_t y);
    bool placePrivateGarden(uint16_t x,uint16_t y);
    bool placeHerbalist(uint16_t x,uint16_t y);
    bool placeAcupuncturist(uint16_t x,uint16_t y);
    bool placeMusicSchool(uint16_t x,uint16_t y);
    bool placeAcrobatSchool(uint16_t x,uint16_t y);
    bool placeSilkwormShed(uint16_t x,uint16_t y);
    bool placeMulberry(uint16_t x,uint16_t y);
    bool placeHempFarm(uint16_t x,uint16_t y);
    bool placeFoodFarm(uint16_t x,uint16_t y);
    bool placeMilletField(uint16_t x,uint16_t y);
    bool placeWheatField(uint16_t x,uint16_t y);
    bool placeSoybeanField(uint16_t x,uint16_t y);
    bool placeHempField(uint16_t x,uint16_t y);
    bool placeWarehouse(uint16_t x,uint16_t y);
    bool placeTradingQuay(uint16_t x,uint16_t y,unsigned partner,unsigned orientation=0);
    bool placeTradingStation(uint16_t x,uint16_t y,unsigned partner);
    std::optional<int> tradeRequestPrice(unsigned partner) const;
    AppTradeRequestAvailability tradeRequestAvailability(unsigned partner) const;
    bool requestTrade(unsigned partner);
    std::optional<int> emissaryFee(unsigned partner) const;
    std::optional<uint64_t> giftStockAvailable(unsigned resource) const;
    std::vector<unsigned> giftQuantities(unsigned resource) const;
    std::vector<unsigned> cashGiftQuantities() const;
    bool sendCashGift(unsigned partner,unsigned quantity);
    bool sendGoodsGift(unsigned partner,unsigned resource,unsigned quantity);
    bool offerHeroGoods(unsigned deity,unsigned resource,unsigned quantity);
    bool configureLacquerImport(uint16_t x,uint16_t y);
    bool configureStationTrade(uint16_t x,uint16_t y,unsigned resource,AppTradeDirection direction,unsigned limit=400,bool enabled=true);
    bool configureWarehousePolicy(uint16_t x,uint16_t y,unsigned resource,uint8_t mode,unsigned limit);
    bool configureCityStorageIntake(uint16_t x,uint16_t y,unsigned resource,uint8_t mode,unsigned limit) {
        return configureCityStorageIntake(x,y,{{resource,mode,limit}});
    }
    bool configureCityStorageIntake(uint16_t x,uint16_t y,const std::vector<AppStorageIntakeChange>& changes);
    bool configureTradeImport(uint16_t x,uint16_t y,unsigned resource) { return configureStationTrade(x,y,resource,AppTradeDirection::Import); }
    bool placeMill(uint16_t x,uint16_t y);
    bool placeMarket(uint16_t x,uint16_t y,unsigned orientation=0);
    bool placeGrandMarket(uint16_t x,uint16_t y,unsigned orientation=0);
    bool placeBuildingByType(uint16_t type,uint16_t x,uint16_t y,unsigned orientation=0);
    std::optional<int32_t> adjustCityTaxRate(int direction);
    std::optional<int32_t> adjustCityWages(int direction);
    std::optional<std::array<int32_t,9>> cityLaborPriorities() const;
    std::optional<int32_t> adjustCityLaborPriority(unsigned category,int direction);
    bool setCityStockpile(unsigned resource,bool hold);
    std::optional<int> marketFoodMinimum(size_t marketSlot) const;
    std::optional<int> marketFoodDesired(size_t marketSlot) const;
    bool setMarketFoodBounds(size_t marketSlot,int minimum,int desired);
    std::optional<bool> marketBuying(size_t slot,unsigned resource) const;
    bool setMarketBuying(size_t slot,unsigned resource,bool buying);
    std::optional<bool> marketEntertainment(size_t slot) const;
    bool setMarketEntertainment(size_t slot,bool enabled);
    std::optional<bool> marketFoodBuying(size_t marketSlot) const;
    bool setMarketFoodBuying(size_t marketSlot,bool buying);
    std::optional<AppBuildingWorkingInspection> inspectCityBuildingWorking(int x,int y) const;
    std::optional<bool> setCityBuildingWorking(int x,int y,bool working);
    bool placeHouse(uint16_t x,uint16_t y);
    bool placePalace(uint16_t x,uint16_t y);
    bool placeEliteHouse(uint16_t x,uint16_t y);
    bool placeRoad(uint16_t x,uint16_t y);
    bool placeGarden(uint16_t x,uint16_t y);
    bool clearTrees(uint16_t x,uint16_t y);
    bool cityPlaybackPrepared() const { return playback_!=nullptr; }
    unsigned cityPlaybackUpdates() const;
    // Supply actual draw-cell observations before the first update. The same
    // list is used for each admitted frame until playback is reloaded.
    bool setCityObservedFigureDrawCells(const std::vector<uint32_t>& cells);
    bool setCityView0DrawRegion(int64_t column,int64_t row);
    bool focusCityDrawOnCell(int x,int y);
    bool setCityEffectViewport(const std::optional<std::array<int32_t,2>>& center);
    // In-game calendar of the last admitted state: month (1..12) and the
    // month part the cycle tail advances. Absent until a frame is admitted.
    std::optional<std::pair<uint32_t,uint32_t>> cityPlaybackCalendar() const;
    // Read-only view of the committed playback state, valid until the next update.
    const OriginalCombinedState* cityPlaybackState() const;
    const AppCityNotifications* cityNotifications() const;
    const std::vector<AppCityHistoryEntry>& citySavedHistory() const;
    std::optional<std::pair<int,int>> citySavedMenu(size_t slot) const;
    std::optional<AppCityTributeFinances> cityTributeFinances() const;
    AppCityTributeResult respondCityNotification(AppCityTributeId,AppCityTributeDecision);
    bool replayCityCashGift(unsigned eventSlot,bool permit);
    bool canSaveWorldCheckpoint() const;
    AppCampaignChoice pendingCampaignChoice() const;
    // Valid until the next playback mutation.
    const OriginalSaveResult* playbackSource()const;
    const OriginalBuildingProfile* playbackBuildings()const;
    std::optional<AppCampaignCityView> campaignCityView() const;
    // Player presentation opts into mission rules. Engine/campaign replay
    // fixtures can continue to probe unfiltered low-level construction.
    void enforcePlayerMissionConstruction(bool enforce=true) { enforceMissionConstruction_=enforce; }
    AppMissionConstructionRefusal missionConstructionRefusal(unsigned type) const;
    OriginalMapPoint campaignOpeningCameraCenter() const;
    bool proceedCampaignVictory(bool allowHypothesis);
    bool startNextCampaignCity(uint32_t missionClock,bool allowHypothesis);
    std::optional<AppCitySessionState> cityPlaybackSession() const;
    const std::string& cityPlaybackError() const;
    void clearCityPlayback();
    std::vector<OriginalSceneTimelineFrame> cityPlaybackReplayFrames() const;
    // FNV-1a over every installed placement (binding, draw position,
    // components), overlay and terrain flag word: the whole scene, not a viewport.
    uint64_t installedSceneDigest() const;
    OriginalBuildingSceneView renderSavedBuildings(const OriginalMapCamera&,int bit=-1,SceneDrawCapture* capture=nullptr,bool deferRaster=false,
        CityBuildingFilter filter=CityBuildingFilter::All,
        OriginalScenePointPick* pick=nullptr,uint64_t pausedMs=0) const;
    AppWalkerPlane renderCityWalkerPlane(const OriginalMapCamera&,FlatMapTurn,
        std::optional<std::pair<unsigned,unsigned>> sample=std::nullopt) const;
    AppCityTurnSlice renderCityTurnSlice(const OriginalMapCamera&,FlatMapTurn,
        std::optional<std::pair<unsigned,unsigned>> sample=std::nullopt) const;
    OriginalSceneHit pickSavedCityObject(const OriginalMapCamera&, double imageX,double imageY,CityBuildingFilter filter) const;
    // Read-only construction-preview inputs: the presented terrain state (city
    // scene surface when one is installed) and the General/Terrain/Elevation
    // archives. Pointers are valid until the next surface swap or clear.
    const OriginalTerrainState* previewTerrainState() const {
        if(savedBuildings_&&savedBuildings_->surface.valid())return &savedBuildings_->surface;
        return state_?&*state_:nullptr;
    }
    std::vector<MapImageGridTileset> previewTilesets() const {
        std::vector<MapImageGridTileset> tiles;
        for(uint32_t slot:{2u,3u,16u}){const auto found=archives_.find(slot);
            if(found!=archives_.end())tiles.push_back({slot,&found->second.index,found->second.companion,201});}
        return tiles;
    }
    bool available() const { return state_.has_value(); }
    const std::string& error() const { return error_; }
    MapImageGridResult render(const OriginalMapCamera&) const;
    AppSurfacePreviewResult renderPreview(const OriginalMapCamera&) const;
    AppSurfaceDiagnostics diagnostics(const MapImageGridStats&) const;
    bool proposeAlliance(unsigned partner,std::string* detail=nullptr);
    bool payHomage(unsigned partner,int32_t amount,std::string* detail=nullptr);
    bool demandTribute(unsigned partner,int32_t amount,std::string* detail=nullptr);
    bool dispatchMilitaryExpedition(unsigned partner,std::string* detail=nullptr);
    bool requestMenagerieAnimal(unsigned partner,std::string* detail=nullptr);
    int32_t cityMilitaryStrength() const;
private:
    bool collectDisplayWalkers(FlatMapTurn,std::vector<OriginalSceneOverlay>&,size_t&) const;
    bool configureStoragePolicy(uint16_t x,uint16_t y,const std::vector<AppStorageIntakeChange>& changes,bool intake);
    friend class AppCityPlayback;
    std::optional<OriginalAppWorld> savedCityContinuationWorld(const std::string& campaignRelativePath,
        unsigned targetMission,const std::string& sourceCheckpointPath,const AppCitySessionState&,std::string& error)const;
    std::optional<AppIronworksInspection> inspectIndustrial(int x,int y,uint16_t type);
    bool placePlayerBuilding(uint16_t type,uint16_t x,uint16_t y,int partner=-1,unsigned orientation=0);
    bool dispatchEmissary(unsigned partner,unsigned resource,unsigned giftQuantity);
    bool convertPlayerStall(uint16_t type,uint16_t x,uint16_t y);
    bool prepareCityPlaybackCandidate(const OriginalSaveResult&,const std::vector<uint8_t>&,const OriginalCombinedProcessInputs&,const AppCitySessionState*,bool,bool);
    AppCityTimelineStep advanceCityPlaybackCandidate(const OriginalSceneTimelineFrame&);
    void swapPrepared(AppMapSurface&) noexcept;
    bool adoptState(const OriginalMapTerrain&,std::optional<OriginalTerrainState>);
    struct Archive { SG3Archive index; std::string companion; };
    struct Playback;
    bool withdrawPlayerGiftGoods(Playback&,OriginalBuildingScene&,unsigned resource,unsigned quantity,bool offering=false);
    bool stagePlayerBuilding(Playback*,OriginalBuildingScene&,uint16_t,uint16_t,uint16_t,int,unsigned,bool,size_t*);
    bool stageSpecialTerrain(Playback&,OriginalBuildingScene&,uint16_t,uint16_t,uint16_t,unsigned);
    bool stageSpecialFootprint(Playback&,OriginalBuildingScene&,const OriginalBuildingFootprint&,
        const std::vector<OriginalBuildingComponent>&,std::vector<size_t>&);
    bool publishBuiltScene(std::unique_ptr<Playback>,OriginalBuildingScene);
    template<size_t N> static bool allocateMarketSlots(Playback&,OriginalBuildingScene&,std::array<size_t,N>&);
    static bool releaseReusedBuildingSlot(Playback&,OriginalBuildingScene&,size_t slot);
    bool bindCampaignFigureArchives(Playback&);
    std::vector<MapImageGridTileset> buildingSceneTilesets(bool includeGround) const;
    bool loadPalaceArchive();
    bool loadGroundArchives();
    bool loadGeneralArchive();
    bool finishPlaybackPreparation(std::unique_ptr<Playback>);
    std::optional<OriginalWorldSnapshot> captureWorld(std::string& error,const OriginalWorldBoundSource* verifiedSource=nullptr)const;
    bool publishRestoredWorld(AppMapSurface& candidate,std::unique_ptr<Playback>,const OriginalWorldSnapshot&,std::string& error);
    // Post-load figure inputs shared by the one-shot timeline and the
    // replayable playback. Model/scratch premises are the documented
    // fresh-process values already declared by selectPostLoadTimeline.
    bool preparePostLoadInputs(const OriginalSaveResult&,const std::vector<uint8_t>&,
        std::map<uint32_t,SG3Archive>&,std::map<uint32_t,const SG3Archive*>&,
        OriginalFigureUpdateContext&,OriginalBuildingEmployment&,std::string&,const OriginalMonumentPartDefinitions*,bool loadGroundHypothesis=false);
    ResourceRoot root_;
    bool enforceMissionConstruction_=false;
    std::shared_ptr<SG3SpriteCache> spriteCache_;
    OriginalMapTerrain terrain_;
    std::optional<OriginalTerrainState> state_;
    std::optional<OriginalBuildingScene> savedBuildings_;
    std::map<uint32_t, Archive> archives_;
    std::unique_ptr<Playback> playback_;
    struct ConstructionUndo;
    std::unique_ptr<ConstructionUndo> pendingConstructionUndo_,lastConstructionUndo_;
    void discardConstructionUndo();
    void keepConstructionUndoAfterCamera(uint64_t previousRevision)const;
    mutable std::optional<OriginalMapCamera> lastPlaybackCamera_;
    std::function<void(const char*)> publicationProbe_;
    std::string error_;
};
}
