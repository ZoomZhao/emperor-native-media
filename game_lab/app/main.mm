#import <AppKit/AppKit.h>
#include "av_audio_backend.hpp"
#include "../app_media.hpp"
#include "../original_pak.hpp"
#include "../original_campaign_runtime.hpp"
#include "../movie_session.hpp"
#include "../emperor_assets.hpp"
#include "../sg3_sequence.hpp"
#include "../original_building_view.hpp"
#include "building_candidate_config.hpp"
#include "../original_player_building.hpp"
#include "../resource_root.hpp"
#include "../audio_policy.hpp"
#include "../image_presentation.hpp"
#include "../cg_image_conversion.hpp"
#include "../candidate_import.hpp"
#include "../app_launch.hpp"
#include "../map_geometry.hpp"
#include "../map_viewport.hpp"
#include "../city_simulation.hpp"
#include "../city_state_io.hpp"
#include "city_goal_feedback_adapter.hpp"
#include "../city_game_state.hpp"
#include "city_warehouse_transfer.hpp"
#include "city_warehouse_routes.hpp"
#include "map_surface.hpp"
#include "movie_quit_menu.hpp"
#include "city_playback.hpp"
#include "../original_world_checkpoint_io.hpp"
#include "../original_campaign_legacy_diplomacy.hpp"
#include "../original_campaign_source_binding.hpp"
#include "city_goal_diagnostics.hpp"
#include "../native_session_source.hpp"
#include "../native_house_runtime_source.hpp"
#include "../native_start_catalog.hpp"
#include "../native_session_io.hpp"
#include "../native_session_presentation.hpp"
#include "native_game_chrome.hpp"
#include "native_minimap_view.hpp"
#include "original_minimap_view.hpp"
#include "original_city_hud_values.hpp"
#include "building_preview_helper.hpp"
#include "demolition_preview.hpp"
#include "demolition_cursor.hpp"
#include "original_build_palette.hpp"
#include "original_population_ministry.hpp"
#include "original_agriculture_ministry.hpp"
#include "original_industry_ministry.hpp"
#include "original_commerce_ministry.hpp"
#include "original_city_storage_panel.hpp"
#include "original_inspection_panel.hpp"
#include "city_mission_construction.hpp"
#include <bitset>
#include "original_advisors_panel.hpp"
#include "original_government_ministry.hpp"
#include "original_mission_goals_view.hpp"
#include "original_homage_panel.hpp"
#include "original_empire_panel.hpp"
#include "original_mission_browser_panel.hpp"
#include "original_city_help.hpp"
#include "original_sound_options.hpp"
#include "native_metal_display.hpp"
#include "native_visual_transaction.hpp"
#include <deque>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <ctime>
#include <chrono>
#include <algorithm>
#include <filesystem>
#include <vector>
#include <set>
#include <string>
#include <memory>

@interface AppMovieSeekSlider : NSSlider {BOOL _mouseTracking;}
@property(nonatomic,readonly) BOOL mouseTracking;
@end
@implementation AppMovieSeekSlider
- (BOOL)mouseTracking {return _mouseTracking;}
- (void)mouseDown:(NSEvent*)event {_mouseTracking=YES;[super mouseDown:event];_mouseTracking=NO;}
@end


// A saved TradingPartners goal contains its target alone. Read the same
// live count as the monthly goal check without writing to the simulation.
static auto cityGoalsForDisplay(const game_lab::OriginalCombinedState& city){
    auto goals=city.activeGoals;
    if(goals&&city.buildingContext)for(auto& goal:*goals){
        if(goal.kind==game_lab::OriginalScenarioGoal::Kind::TradingPartners){
            if(auto count=game_lab::originalBuildingCampaignGoalCurrent(*city.buildingContext,goal))goal.current=*count;
        }
    }
    return goals;
}

static std::string cityMissionGoals(const std::vector<game_lab::OriginalScenarioGoal>& goals,bool showProgress,const game_lab::MissionGoalNames& names) {
    std::string report;
    for(const auto& goal:goals){
        report+=names.label(goal)+"  ";
        if(showProgress)report+=game_lab::missionGoalValue(goal.kind,goal.current)+" / ";
        report+=game_lab::missionGoalValue(goal.kind,goal.target)+"\n";
    }
    return report;
}

static CGColorSpaceRef cachedSRGBColorSpace() {
    static CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    return space;
}

static NSImage* loadSelfAuthoredImage(NSString* name) {
    if (!name.length) return nil;
    NSFileManager* fm = NSFileManager.defaultManager;
    NSString* bundled = [[NSBundle mainBundle].resourcePath
        stringByAppendingPathComponent:[@"SelfAuthoredData" stringByAppendingPathComponent:name]];
    if (bundled.length && [fm isReadableFileAtPath:bundled]) {
        NSImage* img = [[NSImage alloc] initWithContentsOfFile:bundled];
        if (img) return img;
    }
    const auto sourceFallback = std::filesystem::path(__FILE__).parent_path() / "assets" / name.UTF8String;
    NSString* sourcePath = [NSString stringWithUTF8String:sourceFallback.c_str()];
    if (sourcePath.length && [fm isReadableFileAtPath:sourcePath]) {
        NSImage* img = [[NSImage alloc] initWithContentsOfFile:sourcePath];
        if (img) return img;
    }
    NSString* cwdFallback = [@"game_lab/app/assets" stringByAppendingPathComponent:name];
    if ([fm isReadableFileAtPath:cwdFallback]) {
        NSImage* img = [[NSImage alloc] initWithContentsOfFile:cwdFallback];
        if (img) return img;
    }
    return nil;
}

static NSImage* imageFromPixels(uint32_t width, uint32_t height, const std::vector<uint32_t>& pixels) {
    CGImageRef image = game_lab::createCGImageFromPremultipliedBGRA(width, height, pixels);
    if (!image) return nil;
    NSImage* result = [[NSImage alloc] initWithCGImage:image size:NSMakeSize(width, height)];
    CGImageRelease(image);
    return result;
}

class ViewImagePresenter final : public game_lab::ImagePresenter {
public:
    explicit ViewImagePresenter(NSImageView* view) : view_(view) {}
    void clear() override { view_.image = nil; }
    bool present(uint32_t width, uint32_t height, const std::vector<uint32_t>& pixels) override {
        if (!view_) return false;
        view_.image = imageFromPixels(width, height, pixels);
        return view_.image != nil;
    }
private:
    NSImageView* __weak view_;
};
@interface EmperorPixelImageView : NSImageView
@end
@implementation EmperorPixelImageView
- (void)drawRect:(NSRect)dirtyRect {
    if(self.imageScaling!=NSImageScaleNone){[super drawRect:dirtyRect];return;}
    if(!self.image)return;
    const NSSize size=self.image.size;
    const NSRect target=NSMakeRect((self.bounds.size.width-size.width)/2,(self.bounds.size.height-size.height)/2,size.width,size.height);
    [self.image drawInRect:target fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1
        respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
}
@end
static bool readMapCameraNumber(NSTextField* field,double& value) {
    NSString* text=[field.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    const char* raw=text.UTF8String;char* end=nullptr;if(!raw||!*raw)return false;
    value=std::strtod(raw,&end);return end&&end!=raw&&*end=='\0'&&std::isfinite(value);
}
// Monotonic host clock for the admission cadence and the farmer 766DA0
// observation. The App subtracts its own start epoch; nothing is typed.
static uint64_t appMonotonicMs() {
    return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
static bool presentPixels(NSImageView* view, uint32_t width, uint32_t height,
                          const std::vector<uint32_t>& pixels) {
    ViewImagePresenter presenter(view);
    return game_lab::presentImage(presenter, width, height, pixels) == game_lab::PresentationResult::Presented;
}

// CPU pixels, source identity and statistics are prepared before publication.
struct OriginalCityPresentation {
    game_lab::OriginalMapCamera camera;
    NSImage* image=nil;
    NSString* accessibility=nil;
    NSString* info=nil;
    NSString* detail=nil;
};
static std::optional<OriginalCityPresentation> originalCityPresentation(
    const game_lab::OriginalBuildingSceneView& view,const game_lab::OriginalMapTerrain& terrain,
    const std::string& source,const game_lab::AppCityPlaybackStatus& status,
    const game_lab::OriginalMapCamera& camera,NSImage* image) {
    if(!view.image.valid()||!image)return std::nullopt;
    const auto analysis=game_lab::analyzeOriginalMap(terrain);
    const std::string info="当前来源："+source+"\n城市时序 · CPU · N="+std::to_string(status.updates)+
        " · 活动边长 "+std::to_string(terrain.activeSide)+" · 非地图外格 "+std::to_string(analysis.activeCells)+
        "\n已放置建筑 "+std::to_string(view.placedRecords)+"/"+std::to_string(view.liveRecords)+
        " · 人物 "+std::to_string(view.figurePlaced)+"/"+std::to_string(view.figureLive)+
        "；已安装同一检查点/获准状态画面，未知原版输入仍须拒绝。";
    const std::string detail="当前来源："+source+"\n城市时序画面：已放置建筑 "+std::to_string(view.placedRecords)+"/"+std::to_string(view.liveRecords)+
        "，对象层解码 "+std::to_string(view.overlayDecoded)+"/"+std::to_string(view.overlayObjects)+
        "，失败 "+std::to_string(view.overlayDecodeFailures+view.overlayInvalid)+
        "，人物放置 "+std::to_string(view.figurePlaced)+"/"+std::to_string(view.figureLive)+
        "；建筑动画帧 "+std::to_string(view.animationDecoded)+"/"+std::to_string(view.animationSelected)+"。\n";
    NSString* relative=[NSString stringWithUTF8String:source.c_str()];
    OriginalCityPresentation p;p.camera=camera;p.image=image;p.info=[NSString stringWithUTF8String:info.c_str()];p.detail=[NSString stringWithUTF8String:detail.c_str()];
    if(!relative||!p.info||!p.detail)return std::nullopt;
    p.accessibility=[NSString stringWithFormat:@"%@，城市时序 N=%u，绘制帧 %llu，CPU %u×%u，相机 %.17g,%.17g，%@",relative,
        status.updates,status.frames,view.image.width,view.image.height,camera.centerX,camera.centerY,
        status.refusal.empty()?@"已安装当前获准画面":@"保留最后获准状态画面"];
    return p.accessibility?std::optional<OriginalCityPresentation>(p):std::nullopt;
}

struct CityConstructionItem {
    NSInteger type;
    const char* name;
    unsigned side;
    bool (game_lab::AppCityPlayback::*place)(uint16_t,uint16_t);
    bool clearing;
    // Generic types route through placeBuildingByType(type,x,y,orientation).
    // width/height are the unrotated footprint; 0 means side×side.
    bool byType;
    unsigned width,height;
    constexpr CityConstructionItem(NSInteger t,const char* n,unsigned s,
        bool (game_lab::AppCityPlayback::*p)(uint16_t,uint16_t),bool c,
        bool generic=false,unsigned w=0,unsigned h=0)
        :type(t),name(n),side(s),place(p),clearing(c),byType(generic),width(w),height(h){}
};
static std::pair<unsigned,unsigned> cityConstructionFootprint(const CityConstructionItem& item,unsigned rotation) {
    unsigned w=item.width?item.width:item.side,h=item.height?item.height:item.side;
    if(rotation&1u)std::swap(w,h);
    return {w,h};
}
static constexpr CityConstructionItem cityConstructionItems[] = {
    {22,"道路",1,&game_lab::AppCityPlayback::placeRoad,false},
    {115,"花园",1,&game_lab::AppCityPlayback::placeGarden,false},
    {129,"城墙",1,nullptr,false,true},
    {231,"围墙",1,nullptr,false,true},
    {2,"普通住宅",2,&game_lab::AppCityPlayback::placeHouse,false},
    {11,"高级住宅",4,&game_lab::AppCityPlayback::placeEliteHouse,false},
    {82,"大宫殿",16,&game_lab::AppCityPlayback::placePalace,false},
    {33,"猎人帐篷",2,nullptr,false,true},
    {233,"劳工营",4,&game_lab::AppCityPlayback::placeLaborersCamp,false},
    {235,"石匠行会",2,&game_lab::AppCityPlayback::placeMasonsGuild,false},
    {236,"陶工行会",2,&game_lab::AppCityPlayback::placeCeramistsGuild,false},
    {72,"水井",2,&game_lab::AppCityPlayback::placeWell,false},
    {126,"路障",1,&game_lab::AppCityPlayback::placeRoadblock,false},
    {124,"巡检塔",2,&game_lab::AppCityPlayback::placeInspectorTower,false},
    {127,"瞭望塔",2,&game_lab::AppCityPlayback::placeWatchtower,false},
    {131,"箭塔",2,nullptr,false,true},
    {220,"弩兵营",2,nullptr,false,true},
    {221,"步兵营",2,nullptr,false,true},
    {223,"投石车营",2,nullptr,false,true},
    {224,"骑兵营",2,nullptr,false,true},
    {225,"战车营",2,nullptr,false,true},
    {226,"兵器作坊",2,nullptr,false,true},
    {214,"祖庙",2,&game_lab::AppCityPlayback::placeAncestralShrine,false},
    {215,"道观",2,&game_lab::AppCityPlayback::placeDaoistShrine,false},
    {216,"大道观",4,nullptr,false,true},
    {217,"佛龛",2,nullptr,false,true},
    {218,"佛塔",4,nullptr,false,true},
    {219,"书院",3,&game_lab::AppCityPlayback::placeConfucianAcademy,false},
    {209,"行政城",4,nullptr,false,false,4,8},
    {125,"税务所",2,&game_lab::AppCityPlayback::placeTaxOffice,false},
    {40,"冶铁场",3,&game_lab::AppCityPlayback::placeIronworks,false},
    {43,"瓷窑",2,&game_lab::AppCityPlayback::placeKiln,false},
    {44,"漆器作坊",2,&game_lab::AppCityPlayback::placeLacquerwareMaker,false},
    {47,"织坊",2,&game_lab::AppCityPlayback::placeWeaver,false},
    {65,"陶器铺",2,&game_lab::AppCityPlayback::placePotteryStall,false},
    {66,"食品铺",2,&game_lab::AppCityPlayback::placeFoodStall,false},
    {67,"麻布铺",2,&game_lab::AppCityPlayback::placeLinenStall,false},
    {68,"漆器铺",2,&game_lab::AppCityPlayback::placeLacquerwareStall,false},
    {69,"丝绸铺",2,&game_lab::AppCityPlayback::placeSilkStall,false},
    {35,"黏土坑",2,&game_lab::AppCityPlayback::placeClayPit,false},
    {119,"路亭",2,&game_lab::AppCityPlayback::placeWaysidePavilion,false},
    {122,"私人园林",5,&game_lab::AppCityPlayback::placePrivateGarden,false},
    {207,"草药铺",2,&game_lab::AppCityPlayback::placeHerbalist,false},
    {208,"针灸诊所",2,&game_lab::AppCityPlayback::placeAcupuncturist,false},
    {211,"音乐学校",2,&game_lab::AppCityPlayback::placeMusicSchool,false},
    {212,"杂技学校",3,&game_lab::AppCityPlayback::placeAcrobatSchool,false},
    {239,"蚕棚",2,&game_lab::AppCityPlayback::placeSilkwormShed,false},
    {28,"桑树",1,&game_lab::AppCityPlayback::placeMulberry,false},
    {192,"麻农",2,&game_lab::AppCityPlayback::placeHempFarm,false},
    {193,"粮食农舍",3,&game_lab::AppCityPlayback::placeFoodFarm,false},
    {195,"小麦田",1,&game_lab::AppCityPlayback::placeWheatField,false},
    {196,"粟子田",1,&game_lab::AppCityPlayback::placeMilletField,false},
    {197,"稻田",1,nullptr,false,true},
    {198,"白菜田",1,nullptr,false,true},
    {199,"大豆田",1,&game_lab::AppCityPlayback::placeSoybeanField,false},
    {194,"麻种植地",1,&game_lab::AppCityPlayback::placeHempField,false},
    {36,"石料场",2,&game_lab::AppCityPlayback::placeStoneworks,false},
    {38,"伐木场",2,&game_lab::AppCityPlayback::placeLoggingShed,false},
    {31,"渔码头",2,&game_lab::AppCityPlayback::placeFishingQuay,false},
    {52,"木匠行会",2,&game_lab::AppCityPlayback::placeCarpentersGuild,false},
    {54,"仓库",3,&game_lab::AppCityPlayback::placeWarehouse,false},
    {58,"贸易站",4,nullptr,false},
    {270,"设置进口商品",4,nullptr,false},
    {271,"设置出口商品",4,nullptr,false},
    {272,"设置仓库商品",3,nullptr,false},
    {53,"粮仓",5,&game_lab::AppCityPlayback::placeMill,false},
    {59,"集市",4,nullptr,false,false,4,7},
    {60,"大集市",6,nullptr,false,false,6,7},
    // Dynasty economy, entertainment and aesthetics (catalog rows 64/70, 26/27,
    // 237/238, 37/39/41, 42/45/46/48/49, 213/75, 116/117/118/120/121, 111/113).
    // Every entry routes through placeBuildingByType: stalls convert an empty
    // Common Market child, the remaining types use the shared fresh-building
    // placement transaction.
    {64,"青铜摊位",2,nullptr,false,true},
    {70,"茶叶摊位",2,nullptr,false,true},
    {26,"茶树",1,nullptr,false,true},
    {27,"漆树",1,nullptr,false,true},
    {237,"制茶棚",2,nullptr,false,true},
    {238,"采漆棚",2,nullptr,false,true},
    {37,"盐矿",3,nullptr,false,true},
    {39,"炼铜厂",3,nullptr,false,true},
    {41,"炼钢炉",3,nullptr,false,true},
    {42,"青铜器作坊",2,nullptr,false,true},
    {45,"造纸坊",2,nullptr,false,true},
    {46,"玉器作坊",2,nullptr,false,true},
    {48,"铸币厂",3,nullptr,false,true},
    {49,"印钞厂",3,nullptr,false,true},
    {213,"戏曲学院",3,nullptr,false,true},
    {75,"戏台",4,nullptr,false,true},
    {116,"石雕",1,nullptr,false,true},
    {117,"华丽石雕",2,nullptr,false,true},
    {118,"花树",1,nullptr,false,true},
    {120,"池塘",3,nullptr,false,true},
    {121,"太极公园",4,nullptr,false,true},
    {111,"大道",2,nullptr,false,true},
    {113,"御道",3,nullptr,false,true},
    // DATA1024 special sites (rows 56, 110, 123, 130, 202, 203, 210, 232).
    // Palace and City Gate carry rectangular unrotated footprints; the other
    // tools are square and every one routes through placeBuildingByType.
    {56,"贸易码头",4,nullptr,false,true,4,4},
    {110,"宫殿",5,nullptr,false,true,5,10},
    {123,"桥梁",1,nullptr,false,true},
    {130,"城门",5,nullptr,false,true,5,3},
    {202,"灌溉渠",1,nullptr,false,true},
    {203,"水泵",2,nullptr,false,true},
    {210,"渡口",2,nullptr,false,true},
    {232,"宅门",1,nullptr,false,true},
    {23,"拆除",1,&game_lab::AppCityPlayback::clearTrees,true}
};
static const CityConstructionItem* selectedConstruction(NSPopUpButton* tool) {
    for(const auto& item:cityConstructionItems)if(item.type==tool.selectedItem.tag)return &item;
    return nullptr;
}
static bool cityConstructionSupportsType(NSInteger type) {
    for(const auto& item:cityConstructionItems)if(item.type==type)return true;
    return false;
}
// Orientation 0/2 use the unrotated footprint; 1/3 swap width and height.
// Market and Administrative City have rectangular footprints; generic types
// are forwarded to the backend so it applies the same orientation rules there.
static bool placeCityConstruction(game_lab::AppCityPlayback& playback,const CityConstructionItem& item,
    uint16_t x,uint16_t y,unsigned rotation) {
    if(item.byType)return playback.placeBuildingByType(uint16_t(item.type),x,y,rotation);
    if(item.type==59)return playback.placeMarket(x,y,rotation);
    if(item.type==60)return playback.placeGrandMarket(x,y,rotation);
    if(item.type==209)return playback.placeAdministrativeCity(x,y,rotation);
    return item.place?(playback.*(item.place))(x,y):false;
}
// Tools whose footprint is a single cell. A drag across the map can place or
// clear every cell it crosses, matching the original build-mode painting.
// Wall/ditch/dry-field ids are listed now so they become draggable as soon as
// their placement handlers exist; the current catalog only exposes the tools
// whose engines are already wired.
static bool cityConstructionSupportsDrag(NSInteger type) {
    switch(type){
    case 22:  // road
    case 23:  // clear / demolish
    case 2:   // housing: snapped 2x2 plots
    case 115: // garden
    case 129: // city wall
    case 231: // residential wall
    case 202: // irrigation ditch
    case 194: case 195: case 196: case 197: case 198: case 199: // crop fields
    case 26: case 27: case 28: // tea / lacquer / mulberry
    case 116: case 118: // 1x1 dry aesthetics: sculpture / flowering tree
        return true;
    default: return false;
    }
}

@interface OriginalCityMapView : NSImageView {
    game_lab::OriginalMapCamera _overlayCamera;
    BOOL _overlayCameraValid;
    std::optional<std::pair<uint32_t,uint32_t>> _hoverTile;
    NSInteger _hoverWidth,_hoverHeight;
    std::vector<uint32_t> _overlayTiles;
    NSMutableDictionary<NSNumber*,NSImage*>* _overlayArt;
    std::vector<game_lab::CityHouseSupplies> _houseSupplies;
    uint32_t _overlaySide;
    NSInteger _overlayMode;
    NSPoint _panPoint,_rightDownOrigin,_middlePanOrigin;
    BOOL _pressed,_rightPressed,_panning,_didPan,_rightMoved,_middlePanning;
    BOOL _suppressClick;
    NSTrackingArea* _tracking;
    NSPoint _edgeScrollPoint;
    BOOL _edgeScrollActive;
    double _preciseScrollAccum,_magnifyAccum;
    // Construction ghost composited by the delegate at camera pixel resolution;
    // the rect is in image pixels with a top-left origin.
    NSImage* _previewImage;
    BOOL _previewMask;
    NSImage* _pausedArt;
    NSRect _previewImageRect;
    BOOL _dragCancelled,_swallowRightUp;
}
@property(nonatomic,readonly) NSPoint clickedPoint;
@property(nonatomic) NSInteger cityToolCursorType;
@property(nonatomic,copy) void (^onLeftDragCancel)(void);
@property(nonatomic,readonly) NSPoint edgeScrollPoint;
@property(nonatomic,readonly) BOOL edgeScrollActive;
@property(nonatomic) SEL inspectionAction;
@property(nonatomic,copy) BOOL (^leftDragPanTest)(void);
@property(nonatomic,copy) BOOL (^onLeftDrag)(NSPoint);
@property(nonatomic,copy) void (^onLeftDragEnd)(void);
@property(nonatomic,copy) void (^onPan)(double,double);
@property(nonatomic,copy) void (^onPanKey)(double,double);
@property(nonatomic,copy) void (^onZoom)(double,double,double);
@property(nonatomic,copy) void (^onZoomKey)(int);
@property(nonatomic,copy) void (^onHover)(NSPoint);
@property(nonatomic,copy) void (^onEdgeScrollChange)(void);
@property(nonatomic,copy) void (^onRightClick)(void);
@property(nonatomic,copy) void (^onToggleOverlay)(void);
@property(nonatomic,copy) void (^onTogglePause)(void);
@property(nonatomic,copy) void (^onRotate)(void);
@property(nonatomic,copy) void (^onCancel)(void);
// DATA1024 transport and ministry hotkeys: P pause, [ / ] speed, 1-9/0/- categories.
@property(nonatomic,copy) void (^onSpeedStep)(int);
@property(nonatomic,copy) void (^onSelectCategory)(NSInteger);
@property(nonatomic,copy) void (^onOverlayKey)(NSInteger);
@property(nonatomic,copy) void (^onBookmark)(NSUInteger,BOOL);
- (void)setOverlayCamera:(const game_lab::OriginalMapCamera&)camera;
- (NSRect)imageRectForCamera:(const game_lab::OriginalMapCamera&)camera;
- (void)setOverlayMode:(NSInteger)mode;
- (void)prepareReportArt:(game_lab::AppMedia*)media;
- (BOOL)hasReportImage:(unsigned)physical;
- (void)setHouseSupplies:(std::vector<game_lab::CityHouseSupplies>)houses;
- (NSUInteger)houseSupplyCount;
- (void)setOverlayTiles:(const std::vector<uint32_t>&)colors side:(uint32_t)side;
- (void)clearOverlay;
- (void)setHoverTileX:(NSInteger)x y:(NSInteger)y width:(NSInteger)w height:(NSInteger)h;
- (NSSize)hoverFootprint;
- (void)clearHoverTile;
- (void)clearEdgeScroll;
- (void)setPreviewImage:(NSImage*)image imageRect:(NSRect)rect mask:(BOOL)mask;
- (void)setPausedArt:(NSImage*)art;
- (void)clearPreviewImage;
- (BOOL)hasPreviewImage;
- (BOOL)leftPressActive;
- (void)cancelLeftDrag;
@end

@implementation OriginalCityMapView
- (void)setImage:(NSImage*)image {
    _pausedArt=nil;
    [super setImage:image];
}
- (void)setPausedArt:(NSImage*)art {
    if(_pausedArt==art)return;
    _pausedArt=art;self.needsDisplay=YES;
}
- (void)setCityToolCursorType:(NSInteger)type {
    if(_cityToolCursorType==type)return;
    _cityToolCursorType=type;
    [self.window invalidateCursorRectsForView:self];
}
- (void)resetCursorRects {
    [super resetCursorRects];
    if(NSIsEmptyRect(self.visibleRect))return;
    if(_cityToolCursorType==23){
        if(NSCursor* shovel=game_lab::cityShovelCursor())
            [self addCursorRect:self.visibleRect cursor:shovel];
    }
    else if(_cityToolCursorType==22)[self addCursorRect:self.visibleRect cursor:game_lab::cityRoadTileCursor()];
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event { (void)event;return YES; }
- (BOOL)acceptsFirstResponder {return YES;}
- (BOOL)becomeFirstResponder {return YES;}
- (void)setOverlayCamera:(const game_lab::OriginalMapCamera&)camera {
    const double scale=game_lab::originalMapEffectiveScale(camera);
    _overlayCamera=camera;_overlayCameraValid=camera.width>0&&camera.height>0&&camera.scale>=1&&camera.scale<=4&&
        game_lab::originalMapZoomValid(camera)&&scale>=game_lab::originalMapMinZoom&&scale<=game_lab::originalMapMaxZoom&&
        std::isfinite(camera.centerX)&&std::isfinite(camera.centerY);
    self.needsDisplay=YES;
}
- (BOOL)hasReportImage:(unsigned)physical {return _overlayArt[@(physical)]!=nil;}
- (void)prepareReportArt:(game_lab::AppMedia*)media {
    if(!media||_overlayArt)return;
    _overlayArt=[NSMutableDictionary dictionary];
    // Load the two nonoverlapping physical ranges once per map view.
    auto load=[&](const std::string& path,unsigned first,unsigned last){
        const auto archive=media->sg3(path+".sg3");
        for(unsigned id=first;id<=last&&id<=archive.sprites.size();++id){
            const auto art=media->sprite(archive,id-1,path+".555");
            if(!art.image.valid())continue;
            _overlayArt[@(id)]=imageFromPixels(art.image.width,art.image.height,art.image.pixelsBGRA);
        }
    };
    load("DATA/China_Terrain",542,553);
    load("DATA/China_General",1486,1497);
}
- (void)setOverlayMode:(NSInteger)mode {
    _overlayMode=mode;
    if(!game_lab::cityHouseOverlay(mode))_houseSupplies.clear();
    if(mode==0){_overlayTiles.clear();_overlaySide=0;}
    self.needsDisplay=YES;
}
- (void)setOverlayTiles:(const std::vector<uint32_t>&)colors side:(uint32_t)side {
    _overlayTiles=colors;_overlaySide=side;
    self.needsDisplay=YES;
}
- (void)clearOverlay {
    _overlayTiles.clear();_overlaySide=0;self.needsDisplay=YES;
}
- (void)setHoverTileX:(NSInteger)x y:(NSInteger)y width:(NSInteger)w height:(NSInteger)h {
    _hoverTile=std::make_pair(uint32_t(std::max(0L,(long)x)),uint32_t(std::max(0L,(long)y)));
    _hoverWidth=std::max<NSInteger>(1,w);_hoverHeight=std::max<NSInteger>(1,h);self.needsDisplay=YES;
}
- (void)clearHoverTile {_hoverTile.reset();_previewImage=nil;self.needsDisplay=YES;}
- (void)setPreviewImage:(NSImage*)image imageRect:(NSRect)rect mask:(BOOL)mask {_previewMask=mask;_previewImage=image;_previewImageRect=rect;self.needsDisplay=YES;}
- (void)clearPreviewImage {if(!_previewImage)return;_previewImage=nil;self.needsDisplay=YES;}
- (BOOL)hasPreviewImage {return _previewImage!=nil;}
- (BOOL)leftPressActive {return _pressed&&!_dragCancelled;}
// Abandons the current left press: no click and no drag commit follow.
- (void)cancelLeftDrag {
    if(!_pressed)return;
    _dragCancelled=YES;_pressed=NO;_suppressClick=NO;
    if(_onLeftDragCancel)_onLeftDragCancel();
}
- (NSSize)hoverFootprint {return NSMakeSize(_hoverWidth,_hoverHeight);}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_tracking)[self removeTrackingArea:_tracking];
    _tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (NSPoint)edgeScrollPoint {return _edgeScrollPoint;}
- (BOOL)edgeScrollActive {return _edgeScrollActive;}
- (void)clearEdgeScroll {_edgeScrollActive=NO;if(_onEdgeScrollChange)_onEdgeScrollChange();}
- (NSRect)imageRectForCamera:(const game_lab::OriginalMapCamera&)camera {
    return NSMakeRect(std::floor(NSMidX(self.bounds)-camera.width/2.0),
                      std::floor(NSMidY(self.bounds)-camera.height/2.0),camera.width,camera.height);
}
- (NSPoint)viewPointForImagePoint:(NSPoint)point {
    const NSRect image=[self imageRectForCamera:_overlayCamera];
    return NSMakePoint(NSMinX(image)+point.x,self.isFlipped?NSMinY(image)+point.y:NSMaxY(image)-point.y);
}
- (void)drawRect:(NSRect)dirty {
    if(self.imageScaling!=NSImageScaleNone||!_overlayCameraValid){[super drawRect:dirty];return;}
    [[NSColor colorWithCalibratedRed:.12 green:.09 blue:.055 alpha:1] setFill];
    NSRectFill(self.bounds);
    const NSRect image=[self imageRectForCamera:_overlayCamera];
    [(_pausedArt?:self.image) drawInRect:image fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
        fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
    [self drawCityOverlay];
    if(!_previewImage)return;
    // The ghost (SG3 art plus red/green cell diamonds) is already composited at
    // the camera's effective scale; it is placed 1:1 over the map image.
    const NSRect r=_previewImageRect;
    const NSRect target=NSMakeRect(NSMinX(image)+NSMinX(r),
        self.isFlipped?NSMinY(image)+NSMinY(r):NSMaxY(image)-NSMinY(r)-NSHeight(r),NSWidth(r),NSHeight(r));
    // Blocked cells tint the existing terrain and buildings. A source-over
    // fill would flatten the details under each colored diamond.
    if(_previewMask){
        CGImageRef pixels=[_previewImage CGImageForProposedRect:nullptr context:nil hints:nil];
        if(pixels){
            CGContextRef context=NSGraphicsContext.currentContext.CGContext;
            CGContextSaveGState(context);
            CGContextSetBlendMode(context,kCGBlendModeMultiply);
            CGContextSetInterpolationQuality(context,kCGInterpolationNone);
            if(self.isFlipped){
                CGContextTranslateCTM(context,0,NSMaxY(target)+NSMinY(target));
                CGContextScaleCTM(context,1,-1);
            }
            CGContextDrawImage(context,NSRectToCGRect(target),pixels);
            CGContextRestoreGState(context);
            return;
        }
    }
    [_previewImage drawInRect:target fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
        fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
}
// HYPOTHESIS(ui-overlay-heuristic): overlay colours are a player-facing
// reading of the active terrain and building data (water flag, catalog
// category, desirability grid). They do not claim the original executable's
// advisor-window palette or per-cell risk formula.
- (void)setHouseSupplies:(std::vector<game_lab::CityHouseSupplies>)houses {
    _houseSupplies=std::move(houses);self.needsDisplay=YES;
}
- (NSUInteger)houseSupplyCount {return _houseSupplies.size();}
- (void)drawCityOverlay {
    if(game_lab::cityHouseOverlay(_overlayMode)){
        NSArray<NSString*>* titles=@[@"粮",@"麻",@"陶",@"茶",@"丝",@"器"];
        const CGFloat step=_overlayMode==game_lab::kCitySuppliesOverlay?
            std::clamp(std::round(20.0*game_lab::originalMapEffectiveScale(_overlayCamera)),10.0,26.0):
            game_lab::originalMapEffectiveScale(_overlayCamera)<.75?10:13;
        const auto attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:step-3 weight:NSFontWeightMedium],
            NSForegroundColorAttributeName:NSColor.whiteColor};
        for(const auto& house:_houseSupplies){
            auto p=game_lab::originalMapProjectTile(_overlayCamera,house.x,house.y);
            const auto center=[self viewPointForImagePoint:NSMakePoint(p.x,p.y)];
            if(!NSPointInRect(center,self.bounds))continue;
            if(game_lab::cityColumnOverlay(_overlayMode)){
                game_lab::drawCityServiceColumn(center,step,house,_overlayMode,self.isFlipped);continue;
            }
            if(_overlayMode==game_lab::kCityHouseWaterOverlay){
                game_lab::drawCityHouseWater(center,step,house.water,self.isFlipped);continue;
            }
            // HYPOTHESIS(xia-overlay-symbols): two rows of three goods. The
            // object order in China_Stor-bays is food, hemp, ceramics, wares,
            // tea, silk. Empty cells stay empty even when demand is positive.
            constexpr unsigned icons[]={1486,1487,1488,1490,1491,1489};
            const auto border=[NSColor colorWithSRGBRed:.73 green:.52 blue:.27 alpha:1];
            [border setFill];NSRectFill(NSMakeRect(round(center.x-1.5*step)-1,round(center.y-step)-1,3*step+2,2*step+2));
            for(int k=0;k<6;++k){
                const CGFloat y=center.y+(self.isFlipped?1:-1)*(k/3-.5)*step;
                NSRect r=NSMakeRect(round(center.x+(k%3-1.5)*step),round(y-step*.5),step,step);
                [[NSColor colorWithSRGBRed:.23 green:.105 blue:.045 alpha:1] setFill];NSRectFill(NSInsetRect(r,.5,.5));
                if(house.stock[k]<=0)continue;
                NSImage* icon=_overlayArt[@(icons[k]+(house.status[k]<0?6:0))];
                if(icon){
                    [icon drawInRect:NSInsetRect(r,.5,.5) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                        fraction:1 respectFlipped:YES hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
                    continue;
                }
                NSSize size=[titles[k] sizeWithAttributes:attrs];
                [titles[k] drawAtPoint:NSMakePoint(floor(NSMidX(r)-size.width/2),
                    floor(NSMidY(r)-size.height/2)) withAttributes:attrs];
            }
        }
        return;
    }
    if(_overlayMode==0||_overlayTiles.empty()||!_overlaySide)return;
    const double scale=game_lab::originalMapEffectiveScale(_overlayCamera);
    if(!(scale>0))return;
    const double halfW=40.0*scale,halfH=20.0*scale;
    const double side=double(_overlaySide);
    const double centreX=double(_overlayCamera.width)/2.0,centreY=double(_overlayCamera.height)/2.0;
    const double rangeX=double(_overlayCamera.width)/(80.0*scale);
    const double rangeY=double(_overlayCamera.height)/(40.0*scale);
    const double range=rangeX+rangeY+4.0;
    const int minX=std::max(0,int(std::floor(_overlayCamera.centerX-range)));
    const int maxX=std::min(int(_overlaySide)-1,int(std::ceil(_overlayCamera.centerX+range)));
    const int minY=std::max(0,int(std::floor(_overlayCamera.centerY-range)));
    const int maxY=std::min(int(_overlaySide)-1,int(std::ceil(_overlayCamera.centerY+range)));
    if(minX>maxX||minY>maxY)return;
    const bool groundwater=_overlayMode==game_lab::kCityGroundwaterOverlay;
    if(groundwater){
        // Draw behind the terrain diamonds so that a transparent edge never
        // exposes the production scene or tree canopy from the regular view.
        [[NSColor colorWithSRGBRed:.08 green:.13 blue:.27 alpha:1] setFill];
        NSRectFill([self imageRectForCamera:_overlayCamera]);
    }
    NSMutableDictionary<NSNumber*,NSBezierPath*>* buckets=[NSMutableDictionary dictionary];
    for(int y=minY;y<=maxY;++y)for(int x=minX;x<=maxX;++x){
        const uint32_t packed=_overlayTiles[size_t(y)*size_t(_overlaySide)+size_t(x)];
        if(!packed)continue;
        const double cx=double(x),cy=double(y);
        const double ix=(cx-_overlayCamera.centerX-(cy-_overlayCamera.centerY))*40.0*scale+centreX;
        const double iy=(cx-_overlayCamera.centerX+(cy-_overlayCamera.centerY))*20.0*scale+centreY;
        if(ix+halfW<0||ix-halfW>double(_overlayCamera.width)||iy+halfH<0||iy-halfH>double(_overlayCamera.height))continue;
        const NSPoint top=[self viewPointForImagePoint:NSMakePoint(ix,iy-halfH)];
        const NSPoint right=[self viewPointForImagePoint:NSMakePoint(ix+halfW,iy)];
        const NSPoint bottom=[self viewPointForImagePoint:NSMakePoint(ix,iy+halfH)];
        const NSPoint left=[self viewPointForImagePoint:NSMakePoint(ix-halfW,iy)];
        if(groundwater){
            NSImage* tile=_overlayArt[@(packed)];
            if(tile){
                const CGFloat width=2*halfW,height=std::max(2*halfH,tile.size.height*scale);
                const CGFloat y0=self.isFlipped?bottom.y-height:bottom.y;
                [tile drawInRect:NSMakeRect(left.x,y0,width,height) fromRect:NSZeroRect
                    operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES
                    hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
                continue;
            }
        }
        NSNumber* key=@(packed);
        NSBezierPath* path=buckets[key];
        if(!path){path=[NSBezierPath bezierPath];buckets[key]=path;}
        [path moveToPoint:top];[path lineToPoint:right];[path lineToPoint:bottom];[path lineToPoint:left];[path closePath];
    }
    for(NSNumber* key in buckets){
        if(groundwater){
            const unsigned id=key.unsignedIntValue,level=(id-542)%6;
            [[NSColor colorWithSRGBRed:.78-.13*level green:.82-.13*level blue:.92-.08*level alpha:1] setFill];
            [buckets[key] fill];[NSColor.darkGrayColor setStroke];[buckets[key] stroke];continue;
        }
        const uint32_t packed=key.unsignedIntValue;
        [[NSColor colorWithCalibratedRed:double((packed>>24)&0xFF)/255.0
            green:double((packed>>16)&0xFF)/255.0
            blue:double((packed>>8)&0xFF)/255.0
            alpha:double(packed&0xFF)/255.0] setFill];
        [buckets[key] fill];
    }
    (void)side;
}
- (void)mouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _clickedPoint=p;
    _suppressClick=NO;_dragCancelled=NO;
    const BOOL pan=(event.modifierFlags&NSEventModifierFlagOption)||(_leftDragPanTest&&_leftDragPanTest());
    if(pan&&NSPointInRect(p,self.bounds)){_panning=YES;_panPoint=p;_didPan=NO;_pressed=NO;return;}
    _pressed=NSPointInRect(p,self.bounds);_panning=NO;
}
- (void)mouseDragged:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(_panning){
        const double dx=p.x-_panPoint.x,dy=p.y-_panPoint.y;
        if(dx||dy){_didPan=YES;if(_onPan)_onPan(dx,dy);}
        _panPoint=p;
        return;
    }
    if(_dragCancelled)return;
    if(_pressed&&_onLeftDrag){
        // A build tool consumes the drag once it leaves the press cell; the
        // click action must not repeat the stroke when the button is released.
        if(_onLeftDrag(p))_suppressClick=YES;
    }
}
- (void)mouseUp:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _clickedPoint=p;
    if(_panning){_panning=NO;(void)_didPan;return;}
    if(_dragCancelled){_dragCancelled=NO;_pressed=NO;_suppressClick=NO;return;}
    const BOOL suppress=_suppressClick;_suppressClick=NO;
    const BOOL insideBounds=NSPointInRect(p,self.bounds);
    if(_pressed&&!insideBounds){
        _pressed=NO;
        if(_onLeftDragCancel)_onLeftDragCancel();
        if(_onHover)_onHover(p);
        return;
    }
    if(_onLeftDragEnd)_onLeftDragEnd();
    BOOL inside=_pressed && insideBounds;
    _pressed=NO;
    if(inside&&!suppress)[self sendAction:self.action to:self.target];
}
- (void)otherMouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!NSPointInRect(p,self.bounds))return;
    _middlePanning=YES;_middlePanOrigin=p;
}
- (void)otherMouseDragged:(NSEvent*)event {
    if(!_middlePanning){[super otherMouseDragged:event];return;}
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    const double dx=p.x-_middlePanOrigin.x,dy=p.y-_middlePanOrigin.y;
    if(dx||dy){if(_onPan)_onPan(dx,dy);}
    _middlePanOrigin=p;
}
- (void)otherMouseUp:(NSEvent*)event {
    (void)event;
    _middlePanning=NO;
}
- (void)rightMouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    // Right button during a held left press cancels only that stroke; the tool
    // stays selected and the matching right-up is swallowed.
    if(_pressed&&!_dragCancelled){[self cancelLeftDrag];_swallowRightUp=YES;_rightPressed=NO;return;}
    _rightPressed=NSPointInRect(p,self.bounds);_rightMoved=NO;_panPoint=p;_rightDownOrigin=p;
}
- (void)rightMouseDragged:(NSEvent*)event {
    if(!_rightPressed)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!_rightMoved){
        if(std::hypot(p.x-_rightDownOrigin.x,p.y-_rightDownOrigin.y)<4.0)return;
        _rightMoved=YES;
    }
    const double dx=p.x-_panPoint.x,dy=p.y-_panPoint.y;
    if(dx||dy){if(_onPan)_onPan(dx,dy);}
    _panPoint=p;
}
- (void)rightMouseUp:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(_swallowRightUp){_swallowRightUp=NO;_rightPressed=NO;_rightMoved=NO;return;}
    _clickedPoint=p;
    const BOOL inside=_rightPressed && !_rightMoved && NSPointInRect(p,self.bounds);
    _rightPressed=NO;_rightMoved=NO;
    if(!inside)return;
    if(_onRightClick)_onRightClick();
    else [self sendAction:self.inspectionAction to:self.target];
}
- (void)mouseEntered:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _edgeScrollActive=NSPointInRect(p,self.bounds);
    if(_edgeScrollActive)_edgeScrollPoint=p;
    if(_onEdgeScrollChange)_onEdgeScrollChange();
    if(_onHover)_onHover(p);
}
- (void)mouseExited:(NSEvent*)event {
    (void)event;
    _edgeScrollActive=NO;
    if(_onEdgeScrollChange)_onEdgeScrollChange();
    if(_onHover)_onHover(NSMakePoint(NSMinX(self.bounds)-1,NSMinY(self.bounds)-1));
}
- (void)mouseMoved:(NSEvent*)event {
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _edgeScrollActive=NSPointInRect(p,self.bounds);
    if(_edgeScrollActive)_edgeScrollPoint=p;
    if(_onEdgeScrollChange)_onEdgeScrollChange();
    if(_onHover)_onHover(p);
}
- (void)scrollWheel:(NSEvent*)event {
    if(!_onZoom)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!event.hasPreciseScrollingDeltas){
        _preciseScrollAccum=0;
        const double delta=event.scrollingDeltaY?event.scrollingDeltaY:event.deltaY;
        if(!delta)return;
        _onZoom(delta>0?1.0:-1.0,p.x,p.y);
        return;
    }
    if(event.momentumPhase!=NSEventPhaseNone)return;
    if(event.phase==NSEventPhaseBegan)_preciseScrollAccum=0;
    _preciseScrollAccum+=event.scrollingDeltaY;
    constexpr double stepPx=28.0;
    while(std::fabs(_preciseScrollAccum)>=stepPx){
        const double dir=_preciseScrollAccum>0?1.0:-1.0;
        _preciseScrollAccum-=dir*stepPx;
        _onZoom(dir,p.x,p.y);
    }
    if(event.phase&(NSEventPhaseEnded|NSEventPhaseCancelled))_preciseScrollAccum=0;
}
- (void)magnifyWithEvent:(NSEvent*)event {
    if(!_onZoom)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(event.phase==NSEventPhaseBegan)_magnifyAccum=0;
    if(event.magnification!=0){
        _magnifyAccum+=event.magnification;
        constexpr double stepMag=0.16;
        while(std::fabs(_magnifyAccum)>=stepMag){
            const double dir=_magnifyAccum>0?1.0:-1.0;
            _magnifyAccum-=dir*stepMag;
            _onZoom(dir,p.x,p.y);
        }
    }
    if(event.phase&(NSEventPhaseEnded|NSEventPhaseCancelled))_magnifyAccum=0;
}
- (void)keyDown:(NSEvent*)event {
    const unsigned short code=event.keyCode;
    NSString* characters=event.charactersIgnoringModifiers.lowercaseString;
    const double step=2.0;
    // Physical key codes are checked first: under Chinese Pinyin/Shuangpin the
    // IME can turn [ ] into 【 】 and letters into fullwidth glyphs, so logical
    // characters are not a reliable shortcut identity. Synthetic events with
    // keyCode 0 and characters set fall through to the logical fallback below.
    const NSEventModifierFlags modifiers=event.modifierFlags;
    const BOOL shiftHeld=(modifiers&NSEventModifierFlagShift)!=0;
    const BOOL commandHeld=(modifiers&(NSEventModifierFlagCommand|NSEventModifierFlagControl))!=0;
    const BOOL control=(modifiers&NSEventModifierFlagControl)!=0;
    if(!(modifiers&(NSEventModifierFlagCommand|NSEventModifierFlagOption|NSEventModifierFlagShift))){
        constexpr unsigned short bookmarks[]={122,120,99,118};
        for(NSUInteger i=0;i<4;++i)if(code==bookmarks[i]){
            if(_onBookmark)_onBookmark(i,control);
            return;
        }
    }
    if(commandHeld){
        if((modifiers&NSEventModifierFlagCommand)&&!shiftHeld&&[characters isEqualToString:@"z"]){
            [NSApp sendAction:@selector(onCityUndoConstruction:) to:nil from:self];
            return;
        }
        [super keyDown:event];
        return;
    }
    // Physical ANSI keys also work under Pinyin. A code-zero text event
    // other than A is used by the accessibility and test input paths.
    const unichar ch=characters.length==1?[characters characterAtIndex:0]:0;
    const bool syntheticText=code==0&&ch&&ch<128&&ch!='a';
    if(!(modifiers&NSEventModifierFlagOption)){
        static constexpr struct {unsigned short code;unichar letter;NSInteger mode;} keys[]={
            {1,'s',game_lab::kCitySuppliesOverlay},{40,'k',game_lab::kCityWalkersOverlay},
            {5,'g',game_lab::kCityAgricultureOverlay},{17,'t',game_lab::kCityGroundwaterOverlay},
            {38,'j',game_lab::kCitySuppliesOverlay},{13,'w',game_lab::kCityHouseWaterOverlay},
            {4,'h',game_lab::kCityMedicineOverlay},{6,'z',game_lab::kCityHazardOverlay},
            {32,'u',game_lab::kCityUnrestOverlay},{0,'a',game_lab::kCityAncestorOverlay},
            {2,'d',4}
        };
        for(const auto& key:keys)if(syntheticText?ch==key.letter:code==key.code){
            if(!event.isARepeat&&_onOverlayKey)_onOverlayKey(key.mode);
            return;
        }
    }
    if(!syntheticText){
        switch(code){
        case 53:                                             // Esc: stroke first, then tool
            if(_pressed&&!_dragCancelled){[self cancelLeftDrag];return;}
            if(_onCancel)_onCancel();return;
        case 101:[NSApp sendAction:@selector(onCityHelpTopics:) to:nil from:self];return; // F9
        case 49:if(_onToggleOverlay)_onToggleOverlay();return; // Space overlay
        case 35:if(_onTogglePause)_onTogglePause();return;  // P pause
        case 15:if(_onRotate)_onRotate();return;            // R rotate
        case 33:if(_onSpeedStep)_onSpeedStep(-1);return;    // [ speed down
        case 30:if(_onSpeedStep)_onSpeedStep(1);return;     // ] speed up
        case 24:if(_onZoomKey)_onZoomKey(1);return;         // = / + zoom in
        case 123:if(_onPanKey)_onPanKey(-step,0);return;    // left
        case 124:if(_onPanKey)_onPanKey(step,0);return;     // right
        case 125:if(_onPanKey)_onPanKey(0,-step);return;    // down
        case 126:if(_onPanKey)_onPanKey(0,step);return;     // up
        case 18:case 19:case 20:case 21:case 23:case 22:case 26:case 28:case 25:case 29:case 27:{
            if(code==27&&shiftHeld){if(_onZoomKey)_onZoomKey(-1);return;}
            static const NSInteger categories[]={1,2,3,4,5,6,7,8,9,10,11};
            static const unsigned short codes[]={18,19,20,21,23,22,26,28,25,29,27};
            for(size_t i=0;i<sizeof(codes)/sizeof(codes[0]);++i)
                if(codes[i]==code){if(_onSelectCategory)_onSelectCategory(categories[i]);return;}
            break;
        }
        default:break;
        }
    }
    if([characters isEqualToString:@"+"]||[characters isEqualToString:@"="]){if(_onZoomKey)_onZoomKey(1);return;}
    // DATA1024 maps '-' to ministry category 11; keep zoom-out on shift-minus
    // and the wheel so both original bindings remain available.
    if([characters isEqualToString:@"_"]){if(_onZoomKey)_onZoomKey(-1);return;}
    if([characters isEqualToString:@" "]){if(_onToggleOverlay)_onToggleOverlay();return;}
    if([characters isEqualToString:@"r"]){if(_onRotate)_onRotate();return;}
    if([characters isEqualToString:@"p"]){if(_onTogglePause)_onTogglePause();return;}
    if([characters isEqualToString:@"["]){if(_onSpeedStep)_onSpeedStep(-1);return;}
    if([characters isEqualToString:@"]"]){if(_onSpeedStep)_onSpeedStep(1);return;}
    if([characters isEqualToString:@"-"]){if(_onSelectCategory)_onSelectCategory(11);return;}
    if([characters isEqualToString:@"0"]){if(_onSelectCategory)_onSelectCategory(10);return;}
    if(characters.length==1){
        const unichar c=[characters characterAtIndex:0];
        if(c>='1'&&c<='9'){if(_onSelectCategory)_onSelectCategory(NSInteger(c-'0'));return;}
    }
    [super keyDown:event];
}
@end

// DATA1024 closes a playing Bink clip on Esc / Space / left-click and returns
// to the screen it came from (0x4766C0 -> 0x420900 -> 0x41FD60).
@interface MovieSkipImageView : NSImageView
@property(nonatomic,copy) void (^onSkip)(void);
@end
@implementation MovieSkipImageView
- (BOOL)acceptsFirstResponder {return YES;}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {(void)event;return YES;}
- (void)keyDown:(NSEvent*)event {
    const unsigned short code=event.keyCode;
    NSString* characters=event.charactersIgnoringModifiers.lowercaseString;
    if(code==53||[characters isEqualToString:@" "]){if(_onSkip)_onSkip();return;}
    [super keyDown:event];
}
- (void)keyUp:(NSEvent*)event {
    const unsigned short code=event.keyCode;
    NSString* characters=event.charactersIgnoringModifiers.lowercaseString;
    if(code==53||[characters isEqualToString:@" "])return;
    [super keyUp:event];
}
- (void)mouseDown:(NSEvent*)event {(void)event;if(_onSkip)_onSkip();}
@end

@interface InteractiveMapView : NSImageView {
    std::vector<size_t> _routeRoads, _routeWarehouses;
    size_t _routeFarm;
    BOOL _routeValid, _panMode, _dragging;
    NSPoint _dragPoint;
    game_lab::MapViewport _viewport;
}
- (void)setWarehouseRoute:(const game_lab::CityFarmWarehouseRoute&)route;
@property (nonatomic, copy) void (^onTileClicked)(int tileX, int tileY);
@property (nonatomic, copy) void (^onViewportChanged)(void);
@property (nonatomic) BOOL panMode;
- (void)zoomBy:(double)factor anchorX:(double)x anchorY:(double)y;
- (void)panX:(double)x y:(double)y;
- (void)fullViewport;
- (void)initialViewport;
- (const game_lab::MapViewport&)viewport;
@end

@implementation InteractiveMapView
- (void)setWarehouseRoute:(const game_lab::CityFarmWarehouseRoute&)route {
    _routeValid=route.valid;_routeFarm=route.farmTile;
    _routeRoads=route.roadTiles;_routeWarehouses=route.warehouseTiles;self.needsDisplay=YES;
}
- (const game_lab::MapViewport&)viewport {return _viewport;}
- (BOOL)panMode {return _panMode;}
- (void)setPanMode:(BOOL)value {_panMode=value;_dragging=NO;[self viewportChanged];}
- (void)viewportChanged {self.needsDisplay=YES;if(_onViewportChanged)_onViewportChanged();}
- (void)zoomBy:(double)factor anchorX:(double)x anchorY:(double)y {
    if(_viewport.zoomBy(factor,x,y))[self viewportChanged];
}
- (void)panX:(double)x y:(double)y {if(_viewport.pan(x,y))[self viewportChanged];}
- (void)fullViewport {_viewport.reset();_panMode=NO;_dragging=NO;[self viewportChanged];}
- (void)initialViewport {_viewport.reset();_viewport.zoomBy(4,0,0);_panMode=NO;_dragging=NO;[self viewportChanged];}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;[NSGraphicsContext saveGraphicsState];NSRectClip(self.bounds);
    [NSGraphicsContext currentContext].imageInterpolation=NSImageInterpolationNone;
    [[NSColor colorWithCalibratedRed:.16 green:.2 blue:.16 alpha:1] setFill];NSRectFill(self.bounds);
    const auto& v=_viewport;
    if(self.image)[self.image drawInRect:self.bounds fromRect:NSMakeRect(v.left(),128-v.top()-v.span(),v.span(),v.span())
        operation:NSCompositingOperationCopy fraction:1 respectFlipped:NO hints:nil];
    if(_routeValid) {
        auto rect=[&](size_t i,NSRect& result){game_lab::MapTileRect r;if(!v.tileRect(i%128,i/128,self.bounds.size.width,self.bounds.size.height,r))return false;result=NSMakeRect(self.bounds.origin.x+r.x,self.bounds.origin.y+r.y,r.width,r.height);return true;};
        NSBezierPath* roads=[NSBezierPath bezierPath];NSRect tile;
        for(size_t i:_routeRoads)if(rect(i,tile))[roads appendBezierPathWithRect:NSInsetRect(tile,.25,.25)];
        [[NSColor colorWithCalibratedRed:1 green:.83 blue:.08 alpha:.8] setFill];[roads fill];
        NSBezierPath* warehouses=[NSBezierPath bezierPath];warehouses.lineWidth=1.7;
        for(size_t i:_routeWarehouses)if(rect(i,tile))[warehouses appendBezierPathWithRect:NSInsetRect(tile,-2,-2)];
        [[NSColor cyanColor] setStroke];[warehouses stroke];
        if(rect(_routeFarm,tile)){NSBezierPath* farm=[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(tile,-3,-3)];farm.lineWidth=1.5;[[NSColor whiteColor] setStroke];[farm stroke];}
    }
    [NSGraphicsContext restoreGraphicsState];
}
- (void)mouseDown:(NSEvent*)event {
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(!NSPointInRect(p,self.bounds))return;
    if(_panMode){_dragging=YES;_dragPoint=p;return;}
    int x=0,y=0;
    if(_viewport.pointToTile(p.x-self.bounds.origin.x,p.y-self.bounds.origin.y,self.bounds.size.width,self.bounds.size.height,x,y)&&_onTileClicked)_onTileClicked(x,y);
}
- (void)mouseDragged:(NSEvent*)event {
    if(!_dragging||!_panMode)return;NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(self.bounds.size.width>0&&self.bounds.size.height>0)
        [self panX:-double(p.x-_dragPoint.x)/self.bounds.size.width*_viewport.span() y:double(p.y-_dragPoint.y)/self.bounds.size.height*_viewport.span()];
    _dragPoint=p;
}
- (void)mouseUp:(NSEvent*)event {(void)event;_dragging=NO;}

@end

#include "native_session_canvas.hpp"

@interface TradePolicyControls : NSView {
    std::array<uint8_t,29> _modes;
    std::array<int16_t,29> _limits;
    BOOL _exporting;
}
@property(nonatomic,strong) NSPopUpButton* resourceChoice;
@property(nonatomic,strong) NSTextField* quantity;
@property(nonatomic,strong) NSButton* active;
- (void)loadPolicy:(const game_lab::OriginalFigureStoragePolicy&)policy exporting:(BOOL)exporting;
- (void)resourceChanged:(id)sender;
@end
@implementation TradePolicyControls
- (void)loadPolicy:(const game_lab::OriginalFigureStoragePolicy&)policy exporting:(BOOL)exporting {
    for(size_t i=0;i<_modes.size();++i){_modes[i]=policy.trade[i];_limits[i]=policy.limit[i];}
    _exporting=exporting;[self resourceChanged:nil];
}
- (void)resourceChanged:(id)sender {
    (void)sender;const NSInteger resource=self.resourceChoice.selectedItem.tag;
    if(resource<=0||resource>=NSInteger(_modes.size()))return;
    const uint8_t mode=_modes[size_t(resource)];
    const bool known=_exporting?(mode==7||mode==8):(mode==5||mode==6);
    self.quantity.integerValue=known?_limits[size_t(resource)]:400;
    self.active.state=known&&((_exporting&&mode==8)||(!_exporting&&mode==6))?NSControlStateValueOff:NSControlStateValueOn;
}
@end

// The title-screen buttons are lightly engraved on the existing wood, so
// neither the original logo nor the dragon gets another panel over it.
@interface ImperialMenuButton : NSButton {
    BOOL _hovered;
    BOOL _pressed;
    NSTrackingArea* _hoverTracking;
}
@end
@implementation ImperialMenuButton
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        [self setButtonType:NSButtonTypeMomentaryPushIn];
        self.bezelStyle=NSBezelStyleSmallSquare;
        self.focusRingType=NSFocusRingTypeNone;
        self.font=[NSFont systemFontOfSize:17 weight:NSFontWeightSemibold];
    }
    return self;
}
- (BOOL)acceptsFirstResponder { return self.enabled; }
- (BOOL)becomeFirstResponder { self.needsDisplay=YES; return [super becomeFirstResponder]; }
- (BOOL)resignFirstResponder { self.needsDisplay=YES; return [super resignFirstResponder]; }
- (void)keyDown:(NSEvent*)event {
    if(!self.enabled){[super keyDown:event];return;}
    if(event.keyCode==49||event.keyCode==36||event.keyCode==76){
        [self sendAction:self.action to:self.target];
        return;
    }
    [super keyDown:event];
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;_pressed=NO;self.needsDisplay=YES;}
- (void)mouseDown:(NSEvent*)event {
    if(!self.enabled)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    _pressed=NSPointInRect(p,self.bounds);self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const BOOL wasPressed=_pressed;_pressed=NO;self.needsDisplay=YES;
    if(!wasPressed||!self.enabled)return;
    const NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    if(NSPointInRect(p,self.bounds))[self sendAction:self.action to:self.target];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL pressed=_pressed||self.highlighted;
    const BOOL focused=active&&self.window&&self.window.firstResponder==self;
    const BOOL lit=active&&(_hovered||pressed||focused);
    const CGFloat height=NSHeight(self.bounds);
    const NSRect box=NSInsetRect(self.bounds,.5,.5);
    [(lit?[NSColor colorWithSRGBRed:.31 green:.16 blue:.06 alpha:pressed?.68:.44]:
           [NSColor colorWithSRGBRed:.26 green:.12 blue:.035 alpha:active?.22:.08]) setFill];
    NSRectFill(box);
    [(lit?[NSColor colorWithSRGBRed:1 green:.80 blue:.43 alpha:focused?1.0:.88]:
           [NSColor colorWithSRGBRed:.86 green:.63 blue:.30 alpha:.55]) setStroke];
    NSBezierPath* outline=[NSBezierPath bezierPathWithRect:box];
    outline.lineWidth=focused?1.8:1.0;[outline stroke];
    NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
    style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
    NSDictionary* attributes=@{
        NSFontAttributeName:[NSFont systemFontOfSize:std::clamp(height*.53,11.0,17.0) weight:NSFontWeightMedium],
        NSForegroundColorAttributeName:lit?[NSColor colorWithSRGBRed:1 green:.95 blue:.76 alpha:1]
                                          :[NSColor colorWithSRGBRed:.99 green:.93 blue:.78 alpha:active?1:.45],
        NSParagraphStyleAttributeName:style};
    const NSSize textSize=[self.title sizeWithAttributes:attributes];
    const NSRect textRect=NSMakeRect(12,std::floor((NSHeight(self.bounds)-textSize.height)/2.0),
        NSWidth(self.bounds)-24,textSize.height+1);
    [self.title drawInRect:textRect withAttributes:attributes];
}
@end

// Fit the interactive rack to the source-art coordinates. The archived
// original menu has the first face near (266,324) and its Quit face in slot 6
// on the 1024×768 artwork. Keep the port's five existing actions (not the
// original network/site entries); give Quit the original separated position.
@interface OriginalTitleMenuRack : NSView
@property(nonatomic) BOOL usesBackdropLayout;
@end
@implementation OriginalTitleMenuRack
- (void)setFrameSize:(NSSize)size {
    [super setFrameSize:size];
    [self setNeedsLayout:YES];
}
- (void)layout {
    [super layout];
    const CGFloat W=NSWidth(self.bounds),H=NSHeight(self.bounds);
    if(self.usesBackdropLayout){
        const CGFloat btnW=std::clamp<CGFloat>(std::round(W*0.24),190.0,280.0);
        const CGFloat btnH=std::clamp<CGFloat>(std::round(H*0.056),36.0,46.0);
        const CGFloat gap=std::clamp<CGFloat>(std::round(H*0.018),10.0,18.0);
        const CGFloat x=std::round(W*0.68);
        const CGFloat totalH=btnH*5+gap*4+16.0;
        const CGFloat topY=std::round((H+totalH)/2.0);
        NSUInteger index=0;
        for(NSView* b in self.subviews){
            const CGFloat extra=(index==4)?16.0:0.0;
            b.frame=NSMakeRect(x,topY-(index+1)*btnH-index*gap-extra,btnW,btnH);
            ++index;
        }
        return;
    }
    const CGFloat sx=W/1024.0,sy=H/768.0;
    for(NSView* b in self.subviews){
        const NSInteger slot=b.tag;
        const CGFloat top=324+42*slot;
        const CGFloat x=std::round(266*sx),right=std::round(458*sx);
        const CGFloat y=H-std::round((top+24)*sy);
        b.frame=NSMakeRect(x,y,right-x,std::round((top+24)*sy)-std::round(top*sy));
    }
}
- (NSView*)hitTest:(NSPoint)point {
    NSView* hit=[super hitTest:point];
    return hit==self?nil:hit;
}
@end

// Non-blocking in-window celebration / outcome banner card shown strictly below
// the 40pt top bar so _cityProceedButton / _cityEnterButton remain clickable.
@interface OriginalOutcomeBannerView : NSView
@property(nonatomic,readonly) NSButton* primaryButton;
@property(nonatomic,copy) void (^onPrimaryAction)(void);
@property(nonatomic,copy) void (^onInspectCity)(void);
- (void)configureTitle:(NSString*)title
               summary:(NSString*)summary
                header:(NSImage*)header
          primaryTitle:(NSString*)primaryTitle
         primaryIsFail:(BOOL)isFail;
@end

@implementation OriginalOutcomeBannerView {
    NSView* _card;
    NSView* _innerBorder;
    NSImageView* _bannerImage;
    NSView* _rule;
    NSTextField* _titleLabel;
    NSTextField* _summaryLabel;
    ImperialChromeButton* _primaryButton;
    ImperialChromeButton* _inspectButton;
    BOOL _isFail;
}
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.wantsLayer=YES;
    self.layer.backgroundColor=[NSColor colorWithCalibratedRed:0.02 green:0.012 blue:0.006 alpha:0.36].CGColor;
    _card=[[NSView alloc] initWithFrame:NSMakeRect(0,0,500,320)];
    _card.wantsLayer=YES;
    _card.layer.cornerRadius=10;
    _card.layer.masksToBounds=YES;
    _card.layer.backgroundColor=[NSColor colorWithSRGBRed:0.088 green:0.055 blue:0.028 alpha:0.96].CGColor;
    _card.layer.borderColor=[NSColor colorWithSRGBRed:0.88 green:0.69 blue:0.33 alpha:0.96].CGColor;
    _card.layer.borderWidth=2.0;
    NSShadow* cardShadow=[[NSShadow alloc] init];
    cardShadow.shadowColor=[NSColor colorWithWhite:0.0 alpha:0.65];
    cardShadow.shadowOffset=NSMakeSize(0,-6);
    cardShadow.shadowBlurRadius=18.0;
    _card.shadow=cardShadow;
    [self addSubview:_card];

    _bannerImage=[[NSImageView alloc] initWithFrame:NSMakeRect(0,148,500,172)];
    _bannerImage.imageScaling=NSImageScaleProportionallyUpOrDown;
    _bannerImage.imageAlignment=NSImageAlignCenter;
    _bannerImage.wantsLayer=YES;
    _bannerImage.layer.backgroundColor=[NSColor colorWithSRGBRed:0.16 green:0.06 blue:0.04 alpha:1.0].CGColor;
    [_card addSubview:_bannerImage];

    _innerBorder=[[NSView alloc] initWithFrame:NSMakeRect(5,5,490,310)];
    _innerBorder.wantsLayer=YES;
    _innerBorder.layer.cornerRadius=7;
    _innerBorder.layer.borderWidth=1.0;
    _innerBorder.layer.borderColor=[NSColor colorWithSRGBRed:0.96 green:0.80 blue:0.42 alpha:0.34].CGColor;
    [_card addSubview:_innerBorder];

    _rule=[[NSView alloc] initWithFrame:NSMakeRect(20,146,460,1)];
    _rule.wantsLayer=YES;
    _rule.layer.backgroundColor=[NSColor colorWithSRGBRed:0.90 green:0.72 blue:0.36 alpha:0.82].CGColor;
    [_card addSubview:_rule];

    _titleLabel=[NSTextField labelWithString:@""];
    _titleLabel.frame=NSMakeRect(24,104,452,34);
    _titleLabel.font=OriginalAdvisorFont(23.0,YES);
    _titleLabel.textColor=[NSColor colorWithSRGBRed:1.0 green:0.88 blue:0.52 alpha:1.0];
    _titleLabel.alignment=NSTextAlignmentCenter;
    ImperialInstallCenteredCell(_titleLabel,0.0);
    [_card addSubview:_titleLabel];

    _summaryLabel=[NSTextField labelWithString:@""];
    _summaryLabel.frame=NSMakeRect(24,72,452,24);
    _summaryLabel.font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];
    _summaryLabel.textColor=[NSColor colorWithSRGBRed:0.95 green:0.89 blue:0.76 alpha:0.95];
    _summaryLabel.alignment=NSTextAlignmentCenter;
    ImperialInstallCenteredCell(_summaryLabel,0.0);
    [_card addSubview:_summaryLabel];

    _inspectButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(76,20,156,36)];
    _inspectButton.title=@"留在城市查看";
    _inspectButton.chromeFontSize=13.5;
    _inspectButton.target=self;_inspectButton.action=@selector(handleInspect:);
    _inspectButton.accessibilityIdentifier=@"original-outcome-inspect";
    [_card addSubview:_inspectButton];

    _primaryButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(268,20,156,36)];
    _primaryButton.title=@"继续";
    _primaryButton.chromeFontSize=14.0;
    _primaryButton.prominent=YES;
    _primaryButton.target=self;_primaryButton.action=@selector(handlePrimary:);
    _primaryButton.accessibilityIdentifier=@"original-outcome-primary";
    [_card addSubview:_primaryButton];
    self.accessibilityIdentifier=@"original-outcome-banner";
    return self;
}
- (void)layout {
    [super layout];
    const CGFloat w=std::min<CGFloat>(500.0,std::max<CGFloat>(360.0,NSWidth(self.bounds)-32.0));
    const CGFloat h=std::min<CGFloat>(320.0,std::max<CGFloat>(240.0,NSHeight(self.bounds)-24.0));
    _card.frame=NSMakeRect(std::floor((NSWidth(self.bounds)-w)/2.0),
                           std::floor((NSHeight(self.bounds)-h)/2.0),w,h);
    _innerBorder.frame=NSMakeRect(5,5,w-10,h-10);
    const CGFloat imgH=std::floor(h*0.52);
    _bannerImage.frame=NSMakeRect(0,h-imgH,w,imgH);
    _rule.frame=NSMakeRect(18,h-imgH-1,w-36,1);
    _titleLabel.frame=NSMakeRect(20,h-imgH-43,w-40,34);
    _summaryLabel.frame=NSMakeRect(20,h-imgH-72,w-40,24);
    const CGFloat btnW=std::min<CGFloat>(164.0,std::floor((w-72.0)/2.0));
    _inspectButton.frame=NSMakeRect(std::floor((w-btnW*2-18)/2.0),18,btnW,36);
    _primaryButton.frame=NSMakeRect(NSMaxX(_inspectButton.frame)+18,18,btnW,36);
}
- (void)configureTitle:(NSString*)title
               summary:(NSString*)summary
                header:(NSImage*)header
          primaryTitle:(NSString*)primaryTitle
         primaryIsFail:(BOOL)isFail {
    _isFail=isFail;
    _titleLabel.stringValue=title?:@"";
    _titleLabel.textColor=isFail
        ?[NSColor colorWithSRGBRed:1.0 green:0.56 blue:0.44 alpha:1.0]
        :[NSColor colorWithSRGBRed:1.0 green:0.88 blue:0.52 alpha:1.0];
    _card.layer.borderColor=(isFail
        ?[NSColor colorWithSRGBRed:0.82 green:0.32 blue:0.24 alpha:0.95]
        :[NSColor colorWithSRGBRed:0.88 green:0.69 blue:0.33 alpha:0.95]).CGColor;
    _bannerImage.layer.backgroundColor=(isFail
        ?[NSColor colorWithSRGBRed:0.22 green:0.04 blue:0.04 alpha:1.0]
        :[NSColor colorWithSRGBRed:0.14 green:0.09 blue:0.03 alpha:1.0]).CGColor;
    _bannerImage.image=header;
    _summaryLabel.stringValue=summary?:@"";
    _primaryButton.title=primaryTitle?:@"继续";
    [self setNeedsLayout:YES];
}
- (NSButton*)primaryButton {return _primaryButton;}
- (void)handlePrimary:(id)sender {(void)sender;if(self.onPrimaryAction)self.onPrimaryAction();}
- (void)handleInspect:(id)sender {(void)sender;if(self.onInspectCity)self.onInspectCity();}
- (BOOL)acceptsFirstResponder {return !self.hidden;}
- (void)mouseDown:(NSEvent*)event {(void)event;}
- (void)mouseDragged:(NSEvent*)event {(void)event;}
- (void)mouseUp:(NSEvent*)event {(void)event;}
- (void)rightMouseDown:(NSEvent*)event {(void)event;}
- (void)rightMouseUp:(NSEvent*)event {(void)event;}
- (void)scrollWheel:(NSEvent*)event {(void)event;}
- (void)cancelOperation:(id)sender {(void)sender;[self handleInspect:nil];}
- (void)keyDown:(NSEvent*)event {
    const unsigned short code=event.keyCode;
    if(code==53){[self handleInspect:nil];return;}
    if(code==36||code==76){[self handlePrimary:nil];return;}
    [super keyDown:event];
}
@end

// Stretched original SG3 artwork with an imperial fallback when the user has no
// GameData. Used for the single-row top bar and the carved right-hand panels.
@interface ImperialArtView : NSView
@property(nonatomic,strong) NSImage* art;
@property(nonatomic,strong) NSColor* fallbackColor;
// Keep the decorated roof cap at its DATA1024 logical height on resize.
@property(nonatomic) CGFloat fixedTopHeight;
@property(nonatomic) CGFloat fixedBottomHeight;
@property(nonatomic) BOOL tileMiddleVertically;
@property(nonatomic) CGFloat horizontalTileStart;
@property(nonatomic) CGFloat horizontalTileEnd;
@property(nonatomic) CGFloat sourceSideInset;
@end
@implementation ImperialArtView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(self.art){
        const NSRect dst=self.bounds;
        const NSSize src=self.art.size;
        const CGFloat inset=std::clamp(self.sourceSideInset,0.0,std::max(0.0,src.width*.5-.5));
        const CGFloat sourceWidth=src.width-2.0*inset;
        // SG3 chrome is pixel art. Keep the tile and carving edges crisp at Retina scale.
        NSDictionary* hints=@{NSImageHintInterpolation:@(NSImageInterpolationNone)};
        auto drawPatch=[&](NSRect d,NSRect s){
            if(NSWidth(d)<=0||NSHeight(d)<=0||NSWidth(s)<=0||NSHeight(s)<=0)return;
            [self.art drawInRect:d fromRect:s operation:NSCompositingOperationSourceOver
                fraction:1 respectFlipped:YES hints:hints];
        };
        const bool hTile=self.horizontalTileEnd>self.horizontalTileStart&&
            self.horizontalTileStart>=inset&&
            self.horizontalTileEnd<=src.width-inset&&
            NSWidth(dst)>sourceWidth+0.5;
        const CGFloat leftW=hTile?(self.horizontalTileStart-inset):0.0;
        const CGFloat rightW=hTile?((src.width-inset)-self.horizontalTileEnd):0.0;
        const CGFloat spanW=hTile?(self.horizontalTileEnd-self.horizontalTileStart):0.0;
        const CGFloat midDstW=hTile?std::max(0.0,NSWidth(dst)-leftW-rightW):0.0;
        auto drawRow=[&](CGFloat dstY,CGFloat dstH,CGFloat srcY,CGFloat srcH){
            if(dstH<=0||srcH<=0)return;
            if(!hTile){
                drawPatch(NSMakeRect(NSMinX(dst),dstY,NSWidth(dst),dstH),
                          NSMakeRect(inset,srcY,sourceWidth,srcH));
                return;
            }
            if(leftW>0)
                drawPatch(NSMakeRect(NSMinX(dst),dstY,leftW,dstH),
                          NSMakeRect(inset,srcY,leftW,srcH));
            if(midDstW>0&&spanW>0){
                CGFloat drawn=0.0;
                while(drawn<midDstW){
                    const CGFloat chunk=std::min(spanW,midDstW-drawn);
                    drawPatch(NSMakeRect(NSMinX(dst)+leftW+drawn,dstY,chunk,dstH),
                              NSMakeRect(self.horizontalTileStart,srcY,chunk,srcH));
                    drawn+=chunk;
                }
            }
            if(rightW>0)
                drawPatch(NSMakeRect(NSMaxX(dst)-rightW,dstY,rightW,dstH),
                          NSMakeRect(self.horizontalTileEnd,srcY,rightW,srcH));
        };
        const bool vSlice=(self.fixedTopHeight>0||self.fixedBottomHeight>0)&&
            std::fabs(NSHeight(dst)-src.height)>0.5;
        if(!vSlice){
            drawRow(NSMinY(dst),NSHeight(dst),0.0,src.height);
        }else{
            const CGFloat topCap=std::clamp(self.fixedTopHeight,0.0,std::min(src.height,NSHeight(dst)));
            const CGFloat botCap=std::clamp(self.fixedBottomHeight,0.0,std::min(src.height-topCap,NSHeight(dst)-topCap));
            const CGFloat midDstH=std::max(0.0,NSHeight(dst)-topCap-botCap);
            const CGFloat midSrcH=std::max(0.0,src.height-topCap-botCap);
            if(topCap>0)
                drawRow(NSMaxY(dst)-topCap,topCap,src.height-topCap,topCap);
            if(botCap>0)
                drawRow(NSMinY(dst),botCap,0.0,botCap);
            if(midDstH>0&&midSrcH>0){
                if(self.tileMiddleVertically){
                    CGFloat drawn=0.0;
                    while(drawn<midDstH){
                        const CGFloat chunk=std::min(midSrcH,midDstH-drawn);
                        drawRow(NSMinY(dst)+botCap+drawn,chunk,botCap,chunk);
                        drawn+=chunk;
                    }
                }else{
                    drawRow(NSMinY(dst)+botCap,midDstH,botCap,midSrcH);
                }
            }
        }
        return;
    }
    NSColor* base=self.fallbackColor?:[NSColor colorWithCalibratedRed:.15 green:.105 blue:.058 alpha:1];
    [base setFill];NSRectFill(self.bounds);
    NSBezierPath* border=[NSBezierPath bezierPathWithRect:NSInsetRect(self.bounds,0.5,0.5)];
    [[NSColor colorWithCalibratedRed:.62 green:.47 blue:.24 alpha:.55] setStroke];
    border.lineWidth=1.0;[border stroke];
}
@end

// Read-only overlay text drawn over the map canvas. It never takes the mouse,
// so clicks, drags and edge scrolling underneath reach the map unchanged.
@interface PassthroughOverlayLabel : NSTextField
@end
@implementation PassthroughOverlayLabel
- (NSView*)hitTest:(NSPoint)point {(void)point;return nil;}
@end

// Transient top-centre event banner (the original "游戏已存储" / "城市很安宁!"
// strip): warm brown lacquer with carved gold end caps. Hidden while idle and
// never takes the mouse.
@interface ImperialToastLabel : PassthroughOverlayLabel
@property(nonatomic,strong) NSDictionary<NSNumber*,NSImage*>* pauseTiles;
@end
@implementation ImperialToastLabel
- (void)drawPauseBanner:(NSRect)b {
    [NSGraphicsContext saveGraphicsState];
    if(self.isFlipped){
        NSAffineTransform* t=[NSAffineTransform transform];
        [t translateXBy:0 yBy:NSHeight(b)];[t scaleXBy:1 yBy:-1];[t concat];
    }
    // The transform above already restores bottom-up coordinates. Flipping
    // each tile again puts the top and bottom borders inside the banner.
    drawCityPanelTiles(b,self.pauseTiles,false,NO);
    [NSGraphicsContext restoreGraphicsState];
    NSDictionary* attr=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:NSColor.whiteColor};
    NSSize size=[self.stringValue sizeWithAttributes:attr];
    [self.stringValue drawAtPoint:NSMakePoint(floor(NSMidX(b)-size.width/2),floor(NSMidY(b)-size.height/2)) withAttributes:attr];
}
- (void)drawRect:(NSRect)dirty {
    const NSRect b=self.bounds;
    if(self.pauseTiles&&NSHeight(b)>=40){
        [self drawPauseBanner:b];
        return;
    }
    const CGFloat cap=std::min<CGFloat>(28.0,NSWidth(b)*0.2);
    NSGradient* lacquer=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:.42 green:.25 blue:.12 alpha:.96]
        endingColor:[NSColor colorWithCalibratedRed:.27 green:.15 blue:.07 alpha:.96]];
    [lacquer drawInRect:b angle:90];
    NSColor* gold=[NSColor colorWithCalibratedRed:.86 green:.69 blue:.36 alpha:1];
    NSColor* darkGold=[NSColor colorWithCalibratedRed:.55 green:.40 blue:.18 alpha:1];
    [gold setStroke];
    NSBezierPath* frame=[NSBezierPath bezierPathWithRect:NSInsetRect(b,0.5,0.5)];
    frame.lineWidth=1.0;[frame stroke];
    for(int side=0;side<2;++side){
        const CGFloat x0=side==0?1.0:NSMaxX(b)-1.0-cap;
        const NSRect plate=NSMakeRect(x0,1,cap,NSHeight(b)-2);
        NSGradient* bronze=[[NSGradient alloc] initWithStartingColor:
            [NSColor colorWithCalibratedRed:.70 green:.54 blue:.27 alpha:1] endingColor:darkGold];
        [bronze drawInRect:plate angle:90];
        [[NSColor colorWithCalibratedRed:.24 green:.14 blue:.06 alpha:.9] setStroke];
        // Carved fret: two nested squares and a centre bar on each cap.
        const CGFloat h=NSHeight(plate)-6;
        for(int k=0;k<2;++k){
            const CGFloat cx=NSMinX(plate)+cap*(k==0?.28:.72);
            NSBezierPath* fret=[NSBezierPath bezierPathWithRect:NSMakeRect(cx-h/2+.5,NSMinY(plate)+3.5,h-1,h-1)];
            fret.lineWidth=1.0;[fret stroke];
        }
        NSBezierPath* bar=[NSBezierPath bezierPath];
        [bar moveToPoint:NSMakePoint(NSMinX(plate)+2,NSMidY(plate))];
        [bar lineToPoint:NSMakePoint(NSMaxX(plate)-2,NSMidY(plate))];
        bar.lineWidth=1.0;[bar stroke];
        [gold setStroke];
        NSBezierPath* edge=[NSBezierPath bezierPath];
        const CGFloat ex=side==0?NSMaxX(plate)+.5:NSMinX(plate)-.5;
        [edge moveToPoint:NSMakePoint(ex,1)];[edge lineToPoint:NSMakePoint(ex,NSMaxY(b)-1)];
        edge.lineWidth=1.0;[edge stroke];
    }
    [super drawRect:dirty];
}
@end

// HUD values share the row baseline even when their text mixes CJK and digits.
static NSFont* cityHudRowFont(){
    return [NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
}
static void drawCityHudRowText(NSString* text,NSRect bounds,
        NSTextAlignment alignment,NSColor* colour){
    if(!text.length)return;
    NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
    style.alignment=alignment;style.lineBreakMode=NSLineBreakByTruncatingTail;
    NSShadow* shadow=[[NSShadow alloc] init];
    shadow.shadowColor=[NSColor colorWithCalibratedWhite:0 alpha:.68];
    shadow.shadowOffset=NSMakeSize(0,-1);shadow.shadowBlurRadius=.75;
    NSDictionary* attrs=@{NSFontAttributeName:cityHudRowFont(),
        NSForegroundColorAttributeName:colour,NSParagraphStyleAttributeName:style,
        NSShadowAttributeName:shadow};
    // The reference line height deliberately does not depend on which
    // mix of CJK, digits and punctuation happens to be displayed.
    const CGFloat textH=std::ceil([@"国库 0123" sizeWithAttributes:attrs].height);
    const CGFloat y=std::floor(NSMidY(bounds)-textH*.5);
    [text drawInRect:NSMakeRect(NSMinX(bounds)+1.0,y,MAX(0.0,NSWidth(bounds)-2.0),textH+1.0)
        withAttributes:attrs];
}
@interface ImperialHudValue : NSTextField
@property(nonatomic,strong) NSImage* valueIcon;
@end
@implementation ImperialHudValue
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    // Compensate for the flipped text-field baseline independently of the
    // separately measured menu captions.
    const NSRect textBounds=self.isFlipped?NSOffsetRect(self.bounds,0,-1):self.bounds;
    NSString* caption=self.stringValue;
    NSRect line=textBounds;
    if(_valueIcon&&NSWidth(line)>40){
        const NSSize size=_valueIcon.size;
        NSRect icon=NSMakeRect(0,floor(NSMidY(self.bounds)-size.height*.5),size.width,size.height);
        [_valueIcon drawInRect:icon fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                      fraction:1 respectFlipped:YES hints:nil];
        line.origin.x+=size.width+1;line.size.width-=size.width+1;
        const NSRange space=[caption rangeOfString:@" "];
        if(space.location!=NSNotFound)caption=[caption substringFromIndex:NSMaxRange(space)];
    }
    drawCityHudRowText(caption,line,self.alignment,self.textColor?:NSColor.controlTextColor);
}
@end

// Qin I's DATA1024 reference puts the three plain CJK captions 40 logical
// points apart, with the ink near x=10/50/90 and y=18..29. The controls
// retain their original native hit frames and menu anchoring; only paint is
// shifted in them. The system glyph shape is deliberately not a bitmap copy.
@interface ImperialMenuTextButton : ImperialChromeButton
@property(nonatomic) CGFloat captionInset;
- (NSRect)captionRect;
@end
@implementation ImperialMenuTextButton
- (NSRect)captionRect {
    const NSRect b=self.bounds;
    // NSButton paints in flipped coordinates. Anchor the line box to the
    // visual top, not the bottom: the font's leading precedes the glyphs.
    // The button still clips to the wood band; no ink can reach the eaves.
    const CGFloat lineHeight=MAX(0.0,NSHeight(b)-4.0);
    const CGFloat top=-1.5;
    const CGFloat y=self.isFlipped?NSMinY(b)+top:NSMaxY(b)-top-lineHeight;
    return NSMakeRect(self.captionInset,y,MAX(0.0,NSWidth(b)-self.captionInset),lineHeight);
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL lit=active&&(_hovered||_pressed||self.highlighted);
    // The resting original captions have unadorned ivory-white ink over
    // the original wood. Highlight text only; there is no floating plate.
    const NSColor* color=lit?[NSColor colorWithSRGBRed:1 green:.95 blue:.77 alpha:1]
        :[NSColor colorWithSRGBRed:248.0/255 green:252.0/255 blue:248.0/255 alpha:active?1:.48];
    [NSGraphicsContext saveGraphicsState];
    NSRectClip(self.bounds);
    [self.title drawInRect:[self captionRect] withAttributes:@{
        NSFontAttributeName:[NSFont systemFontOfSize:12.5 weight:NSFontWeightLight],
        NSForegroundColorAttributeName:color}];
    [NSGraphicsContext restoreGraphicsState];
}
@end

// Compact 1x/2x/4x transport control drawn as three carved bronze segments.
// It remains an NSSegmentedControl so selectedSegment and the existing keyboard
// and menu paths keep their original semantics.
@interface ImperialSpeedControl : NSSegmentedControl
@end
@implementation ImperialSpeedControl
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.5,0.5)
        xRadius:3 yRadius:3];
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:.30 green:.19 blue:.085 alpha:1]
        endingColor:[NSColor colorWithCalibratedRed:.16 green:.105 blue:.055 alpha:1]];
    [gradient drawInBezierPath:plate angle:90];
    [[NSColor colorWithCalibratedRed:.80 green:.62 blue:.30 alpha:.95] setStroke];
    plate.lineWidth=1.0;[plate stroke];
    const NSInteger count=self.segmentCount;
    if(count<=0)return;
    const CGFloat segW=NSWidth(self.bounds)/CGFloat(count);
    for(NSInteger i=0;i<count;++i){
        NSRect seg=NSMakeRect(segW*CGFloat(i)+1,2,segW-2,NSHeight(self.bounds)-4);
        if(i==self.selectedSegment){
            NSBezierPath* fill=[NSBezierPath bezierPathWithRoundedRect:seg xRadius:2 yRadius:2];
            [[NSColor colorWithCalibratedRed:.46 green:.28 blue:.09 alpha:1] setFill];
            [fill fill];
            [[NSColor colorWithCalibratedRed:1 green:.86 blue:.47 alpha:.95] setStroke];
            fill.lineWidth=1.0;[fill stroke];
        }
        NSString* label=[self labelForSegment:i]?:@"";
        NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
        p.alignment=NSTextAlignmentCenter;
        NSDictionary* attrs=@{
            NSFontAttributeName:[NSFont systemFontOfSize:11 weight:NSFontWeightSemibold],
            NSForegroundColorAttributeName:i==self.selectedSegment
                ?[NSColor colorWithCalibratedRed:1 green:.95 blue:.76 alpha:1]
                :[NSColor colorWithCalibratedRed:.94 green:.84 blue:.60 alpha:.92],
            NSParagraphStyleAttributeName:p};
        const NSSize ts=[label sizeWithAttributes:attrs];
        [label drawInRect:NSMakeRect(NSMinX(seg),
                NSMidY(seg)-ts.height/2,NSWidth(seg),ts.height+1) withAttributes:attrs];
    }
}
@end

@interface ImperialAspectFillBannerView : NSView
@property(nonatomic,strong) NSImage* image;
@end
@implementation ImperialAspectFillBannerView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [[NSColor colorWithSRGBRed:0.12 green:0.07 blue:0.035 alpha:1.0] setFill];
    NSRectFill(self.bounds);
    if(!self.image||self.image.size.width<=0||self.image.size.height<=0)return;
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRect:self.bounds] addClip];
    const NSSize src=self.image.size,dst=self.bounds.size;
    const CGFloat scale=std::max(dst.width/src.width,dst.height/src.height);
    const CGFloat w=src.width*scale,h=src.height*scale;
    const NSRect target=NSMakeRect(NSMidX(self.bounds)-w*0.5,NSMidY(self.bounds)-h*0.5,w,h);
    [self.image drawInRect:target fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1.0];
    [NSGraphicsContext restoreGraphicsState];
}
@end

// Shared NSPanel subclass giving auxiliary panels uniform Esc and right-click
// outside-controls dismissal, matching Advisors, Empire, and Ministry reports.
@interface EmperorDismissablePanel : NSPanel
@property(nonatomic,copy) void (^onDismissPanel)(void);
@end
@implementation EmperorDismissablePanel
- (void)dismissSelf {
    if(self.onDismissPanel)self.onDismissPanel();
    else [self close];
}
- (void)cancelOperation:(id)sender {(void)sender;[self dismissSelf];}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self dismissSelf];return;}
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[NSTextView class]]){[super rightMouseDown:event];return;}
        if([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]]){
            [super rightMouseDown:event];return;
        }
        if([v isKindOfClass:[NSTextField class]]&&(((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];return;
        }
    }
    [self dismissSelf];
}
@end

// Market food quality accessory view that draws any validation warning directly
// without adding an extra subview beyond the 4 documented grade controls.
@interface InspectionBoundsControlsView : NSView
@property(nonatomic,copy) NSString* validationHint;
@end
@implementation InspectionBoundsControlsView
- (void)setValidationHint:(NSString*)validationHint {
    _validationHint=[validationHint copy];
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(!self.validationHint.length)return;
    NSDictionary* attrs=@{
        NSFontAttributeName:OriginalAdvisorFont(11.5,YES),
        NSForegroundColorAttributeName:[NSColor colorWithSRGBRed:1.0 green:0.56 blue:0.44 alpha:1.0]};
    [self.validationHint drawInRect:NSMakeRect(72,0,MAX(1.0,NSWidth(self.bounds)-76),16) withAttributes:attrs];
}
@end

static NSImage* loadSelfAuthoredImage(NSString* filename);
static inline NSAlert* makeImperialAlert(void) {
    NSAlert* alert=[[NSAlert alloc] init];
    alert.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    NSImage* icon=loadSelfAuthoredImage(@"SelfAuthoredIcon.jpg") ?: NSApp.applicationIconImage;
    if(icon)alert.icon=icon;
    return alert;
}
static inline void styleImperialAlert(NSAlert* alert) {
    if(!alert)return;
    alert.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    if(alert.accessoryView)alert.accessoryView.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    NSImage* icon=loadSelfAuthoredImage(@"SelfAuthoredIcon.jpg") ?: NSApp.applicationIconImage;
    if(icon)alert.icon=icon;
    for(NSButton* btn in alert.buttons){
        if(!btn.keyEquivalent.length&&([btn.title isEqualToString:@"取消"]||
           (alert.buttons.count==1&&([btn.title isEqualToString:@"关闭"]||[btn.title isEqualToString:@"好"])))){
            btn.keyEquivalent=@"\e";
        }
    }
}

@interface EmperorAppDelegate : NSObject <NSApplicationDelegate, NSWindowDelegate, NSTableViewDelegate, NSTableViewDataSource, NSPopoverDelegate, NSTextViewDelegate> {
    NSWindow* _window;
    NSPanel* _nativePanel;
    NSView* _browserAudioBar;
    NativeSessionCanvas* _nativeCanvas;
    NSTextField* _nativeStatus;
    NSTextField* _nativeRulesLabel;
    NSTextField* _nativeFoodInfo;
    NSTextField* _nativeTaxInfo;
    NSTextField* _nativeDemolitionInfo;
    NSButton* _nativeDemolitionConfirm;
    std::optional<game_lab::NativeSessionCommand> _nativeDemolition;
    NSTextField* _nativeWaterInfo;
    NSButton* _nativeWaterToggle;
    NSButton* _nativeHuntingToggle;
    NSTextField* _nativeHover;
    std::optional<std::pair<int,int>> _nativeHoverTile;
    game_lab::NativeRoadGesture _nativeRoadGesture;
    NSTextField* _nativeX;
    NSTextField* _nativeY;
    NSTextField* _nativeFile;
    NSPopUpButton* _nativeTool;
    NSButton* _nativePause;
    NSButton* _nativeResume;
    NSTimer* _nativeTimer;
    NSArray<NSButton*>* _nativeSpeedChoices;
    unsigned _nativeSpeedIndex;
    NSTextField* _nativeResources;
    NSTextField* _nativeCompactState;
    NSTextField* _nativeNotice;
    NSTextField* _nativeServiceSummary;
    NSTextField* _nativeDetails;
    NSButton* _nativeDetailDemolish;
    NSButton* _nativeHouseConditions;
    NSButton* _nativeEntrance;
    NSArray<NSButton*>* _nativeCategories;
    NSArray<NSButton*>* _nativeChoices;
    uint64_t _nativeInspectionId;
    std::optional<game_lab::NativeCityFeedback> _nativeFeedback;
    std::weak_ptr<const game_lab::NativeSessionSource> _nativeFeedbackSource;
    uint64_t _nativeFeedbackEpoch,_nativeFeedbackRevision;
    NSImageView* _nativeDetailIcon;
    NSPopover* _nativeHousePopover;
    NSTextView* _nativeHousePopoverText;
    uint64_t _nativeHousePopoverHouseId;
    unsigned _nativeCategoryIndex;
    NSMutableDictionary<NSNumber*,NSImage*>* _nativeUIImages;
    std::shared_ptr<const game_lab::NativeSessionSource> _nativeSource;
    std::shared_ptr<const game_lab::NativeSessionSource> _nativeOverviewSource;
    NativeMinimapView* _nativeMinimap;
    std::optional<game_lab::NativeSessionState> _nativeState;
    game_lab::NativeStartCatalog _nativeStartCatalog;
    NSPopUpButton* _nativeStartPicker;
    NSTextField* _nativeStartDetail;
    NSImageView* _nativeStartPreview;
    NSButton* _nativeStartConfirm;
    NSTextField* _nativeStartProgress;
    NSProgressIndicator* _nativeStartSpinner;
    dispatch_queue_t _nativeStartQueue;
    game_lab::NativeStartWorkPtr _nativeStartWork,_nativeStartPreviewWork;

    std::shared_ptr<game_lab::AppMapSurface> _nativeSurface;
    std::shared_ptr<game_lab::SG3SpriteCache> _nativeSpriteCache;
    game_lab::OriginalMapCamera _nativeCamera;
    game_lab::SceneFrameGateState _nativeFrameGate;
    uint64_t _nativeObservedCacheInvalidations;
    NativeMetalDisplay* _nativeMetalDisplay;
    std::unique_ptr<game_lab::metal_scene::Renderer> _nativeRenderer;
    std::shared_ptr<NativeVisualTransaction> _nativePending;
    std::shared_ptr<const game_lab::metal_scene::Frame> _nativePresentedFrame;
    std::deque<game_lab::NativeSessionCommand> _nativeCommands;
    BOOL _nativeMetalEnabled,_nativeFlushing,_nativeQueueDrainScheduled,_nativePublishing,_nativeGeometryDeferred,_nativeProcessingQueued;
    std::string _nativeRenderRoute;
    unsigned _nativeMetalFault;
    std::string _nativeMessage;
    std::string _nativeSavedContent;
    BOOL _nativeExitApproved;

    NSSegmentedControl* _navBar;
    NSView* _contentContainer;
    
    // Sub-views for each tab
    NSView* _mainMenuView;
    NSView* _mapView;
    NSView* _spriteView;
    NSView* _musicView;
    NSView* _textView;
    NSView* _originalMapView;
    NSPopUpButton* _originalMapPicker;
    NSPopUpButton* _originalMapBitPicker;
    NSButton* _originalMapCrop;
    NSButton* _originalMapSpatial;
    NSPopUpButton* _originalFigureSource;
    NSButton* _originalMapOutlines;
    NSTextField* _originalMapCameraX;
    NSTextField* _originalMapCameraY;
    NSButton* _originalMapCameraApply;
    NSButton* _originalMapCandidates;
    NSTextField* _originalMapInfo;
    NSTextView* _originalMapUnknowns;
    NSTextField* _originalSaveCellX;
    NSTextField* _originalSaveCellY;
    NSButton* _originalSaveCellApply;
    NSButton* _originalBuildingLocate;
    NSTextField* _originalBuildingSlot;
    NSButton* _originalManualAdopt;NSButton* _originalManualVisible;NSButton* _originalManualClear;NSButton* _originalManualSave;
    std::optional<size_t> _originalSelectedSlot;
    std::optional<game_lab::OriginalBuildingCandidate> _originalManualCandidate;
    std::string _originalSourceRelative,_originalManualMessage;uint64_t _originalSaveRevision;
    std::optional<size_t> _spriteStaticIndex;game_lab::DecodedImage _spriteStaticPixels;BOOL _spriteExplicitSelection;

    NSImageView* _originalMapImage;
    std::vector<game_lab::OriginalMapSource> _originalMapSources;
    std::vector<size_t> _originalMapVisibleSources;
    NSTextField* _originalMapFilter;
    std::string _originalMapSourceInfo;
    BOOL _originalMapPackageSummary;
    std::optional<game_lab::OriginalSaveCellLayers> _originalSaveLayers;
    std::optional<game_lab::OriginalBuildingProfile> _originalSaveBuildings;
    game_lab::OriginalMapResult _originalMapResult;
    std::unique_ptr<game_lab::AppMapSurface> _originalMapSurface;
    // Original-SAV combined timeline playback (host-clock driven).
    std::unique_ptr<game_lab::AppCityPlayback> _cityPlayback;
    NSTimer* _cityPlaybackTimer;
    NSTimer* _cityPausedArtTimer;
    NSTimeInterval _cityPausedArtStart;
    ImperialChromeButton* _cityPlayButton;
    ImperialChromeButton* _cityPauseButton;
    ImperialChromeButton* _cityStepButton;
    NSPopUpButton* _cityConstructionTool;
    int _cityTradePartner;
    std::optional<game_lab::OriginalMapCamera> _cityImageCamera;
    // HYPOTHESIS(xia-map-bookmarks): keep centers for this city session.
    // Original Ctrl+F1 was checked across a pan, not across reload or zoom.
    std::array<std::optional<std::pair<double,double>>,4> _cityBookmarks;
    NSTimer* _cityViewportResizeTimer;
    NSPoint _cityHoverWindowPoint;
    ImperialChromeButton* _cityProceedButton;
    ImperialChromeButton* _cityEnterButton;
    OriginalOutcomeBannerView* _cityOutcomeBanner;
    game_lab::AppCampaignChoice _cityLastOutcomeChoice;
    NSPanel* _aboutPanel;
    ImperialChromeButton* _mainMenuAudioButton;
    NSArray<NSString*>* _availableMusicTracks;
    BOOL _resumeMusicAfterMovie;
    uint64_t _cityMinimapObjectsRevision;
    BOOL _cityMinimapObjectsValid;
    std::string _cityMinimapObjectsSource;
    std::vector<game_lab::OriginalMinimapObject> _cityMinimapObjectsCache;
    std::string _cityCampaignLabel;
    ImperialChromeButton* _cityNoticesButton;
    ImperialChromeButton* _cityGoalsButton;
    ImperialChromeButton* _cityMapRotateButton; // distinct from the building-footprint action
    OriginalMissionGoalsView* _cityPlayerGoals;
    std::optional<game_lab::MissionGoalNames> _cityGoalNames;
    NSPanel* _cityGoalsPanel;
    NSTextView* _cityGoalsText;
    NSTextField* _cityGoalThreshold;
    NSButton* _cityGoalEvaluate;
    NSPanel* _cityNoticesPanel;
    NSTextView* _cityNoticesText;
    NSButton* _cityNoticeAccept;
    NSButton* _cityNoticeReject;
    NSButton* _cityNoticeNext;
    std::optional<game_lab::AppCityTributeId> _cityNoticeSelection;
    std::string _cityNoticeActionMessage;
    NSTextField* _cityPlaybackStatus;
    ImperialToastLabel* _cityPausedBadge;
    NSWindow* __weak _closingAuxiliaryPanel;
    NSString* _cityToastShownText;
    NSTimer* _cityToastHideTimer;
    BOOL _cityToastVisible;
    // Playable original-city chrome.
    NSView* _cityHudView;
    NSTextField* _cityHUDTreasury;
    NSTextField* _cityHUDPopulation;
    NSTextField* _cityHUDDate;
    NSTextField* _cityHUDYearElement;
    NSTextField* _cityHUDYearAnimal;
    ImperialArtView* _cityHUDYearSprite;
    NSTextField* _cityHUDSpeed;
    NSTextField* _cityHoverLabel;
    NSSegmentedControl* _citySpeedControl;
    ImperialChromeButton* _cityTaxesButton;
    ImperialChromeButton* _cityTradeButton;
    ImperialChromeButton* _cityLaborButton;
    ImperialChromeButton* _cityDevButton;
    ImperialChromeButton* _cityNativeButton;
    ImperialChromeButton* _cityAdvisorsButton;
    ImperialChromeButton* _cityEmpireButton;
    ImperialChromeButton* _cityMusicButton;
    ImperialChromeButton* _citySaveButton;
    ImperialChromeButton* _cityLoadButton;
    ImperialChromeButton* _cityMenuButton;
    ImperialChromeButton* _cityLastEventButton;
    ImperialChromeButton* _cityUndoButton;
    NSPopUpButton* _cityOverlayPicker;
    OriginalAdvisorsPanel* _cityAdvisorsPanel;
    OriginalEmpirePanel* _cityEmpirePanel;
    game_lab::EmpireDirectory _empireDirectory;
    std::pair<std::string,unsigned> _empireKey;
    NSImage* _empireLand;
    NSDictionary<NSNumber*,NSImage*>* _empireIcons;
    OriginalCampaignBrowserPanel* _campaignBrowserPanel;
    unsigned _cityDifficulty;
    NSInteger _cityOverlayMode;
    std::map<game_lab::OriginalBuildingUICategory,NSInteger> _cityPreferredOverlays;
    std::vector<uint32_t> _cityOverlayColors;
    uint32_t _cityOverlaySide;
    uint64_t _cityOverlayLastRefreshMs;
    ImperialChromeButton* _cityZoomInButton;
    ImperialChromeButton* _cityZoomOutButton;
    NSPanel* _cityDevPanel;
    NSScrollView* _cityDevScroll;
    NSView* _cityDevDocument;
    OriginalCityMinimapView* _cityMinimap;
    OriginalBuildPaletteView* _cityPalette;
    OriginalPopulationView* _cityPopulation;
    OriginalAgricultureView* _cityAgriculture;
    OriginalIndustryView* _cityIndustry;
    OriginalCommerceView* _cityCommerce;
    OriginalGovernmentView* _cityGovernment;
    std::bitset<273> _cityMissionDisabledTools;
    // Authentic China_Interface.sg3 chrome (top bar, carved panels, buttons).
    CityPanelArt* _inspectionArt;
    std::vector<std::string> _panelStrings;
    std::vector<std::string> _campaignStories;
    std::optional<uint32_t> _lessonStartMonth;
    NSButton* _cityNoticeLesson;
    NSString* _receivedLesson;
    BOOL _interactiveLessons;
    NSImage* _ironInspectionIcon;
    NSImage* _cityTopBarArt;
    NSImage* _cityTopBarEdgeArt;
    NSImage* _citySidebarUpperArt;
    NSImage* _citySidebarBackingArt;
    NSImage* _citySidebarLowerArt;
    NSImage* _citySidebarPillarArt;
    NSArray<NSArray*>* _cityGlobalButtonIcons;
    NSImage* _cityCompassArt;
    NSImage* _cityCompassDisabledArt;
    NSArray* _cityHUDZodiacFaces;
    NSDictionary<NSNumber*,NSImage*>* _cityMarketIcons;
    ImperialArtView* _cityHudArtView;
    ImperialArtView* _cityHudEdgeArtView;
    ImperialArtView* _citySidebarUpperArtView;
    ImperialArtView* _citySidebarLowerArtView;
    ImperialArtView* _citySidebarPillarArtView;
    ImperialMenuTextButton* _cityFileButton;
    ImperialMenuTextButton* _cityOptionsButton;
    ImperialMenuTextButton* _cityHelpButton;
    ImperialChromeButton* _cityRoadButton;
    ImperialChromeButton* _cityRoadblockButton;
    ImperialChromeButton* _cityClearButton;
    NSPopover* _cityToolHelpPopover;
    // Warm imperial city chrome: sidebar/status backdrops and gold hairlines.
    ImperialArtView* _citySidebarBackdrop;
    NSView* _cityStatusBar;
    ImperialArtView* _cityBottomTrimArtView;
    NSMutableArray<NSString*>* _cityMessageLog;
    NSMutableArray<NSString*>* _cityMessageKeys;
    uint64_t _cityMessageSerial;
    NSMutableDictionary<NSString*,NSNumber*>* _cityNoticeArrival;
    NSString* _cityLastObservedStatus;
    NSArray<NSView*>* _cityHairlines;
    NSTimer* _cityEdgeScrollTimer;
    NSArray<NSArray*>* _cityMinistryIcons;
    NSButton* _originalMapFilterApply;
    int _cityConstructionRotation;
    unsigned _cityPlaybackSpeed;
    BOOL _citySpeedEverUsed;
    BOOL _citySpeedAnchorValid;
    uint64_t _citySpeedAnchorReal,_citySpeedAnchorVirtual,_citySpeedVirtualLast;
    std::optional<std::pair<uint32_t,uint32_t>> _cityHoverTile;
    // Click-drag construction stroke: press cell, current cell, and whether the
    // pointer has left the press cell (a stationary press stays a plain click).
    std::optional<std::pair<uint32_t,uint32_t>> _cityDragStart,_cityDragEnd;
    BOOL _cityDragActive,_cityDragMoved;
    // Construction ghost resolver bound to the presented surface's archives.
    std::unique_ptr<game_lab::BuildingPreviewSpriteResolver> _cityPreviewResolver;
    NSMutableDictionary<NSNumber*,id>* _cityBuildingArt;
    std::vector<const game_lab::SG3Archive*> _cityPreviewArchives;
    std::string _cityPreviewReason;
    size_t _cityPreviewDragCount;
    int64_t _cityPreviewDragCost;
    game_lab::ResourceRoot _resourceRoot;
    uint32_t _cityPlaybackCrtSeed;
    game_lab::AppCitySessionState _citySession;
    uint64_t _cityPlaybackEpochMs;
    bool _worldLogicalClock;
    uint64_t _worldHostAnchor;
    uint32_t _worldLogicalAnchor;
    game_lab::OriginalWorldSaveReceipt _worldReceipt;
    NSURL* _worldSaveDirectory;
    uint64_t _cityCleanRevision;
    BOOL _cityExitPromptActive;
    std::string _cityPlaybackMessage;
    std::string _cityLastDiplomacyDiagnostic;
    NSView* _candidateView;
    NSTextView* _candidateReport;
    NSButton* _candidateRetry;
    game_lab::CandidateImportController _candidateImport;
    NSURL* _candidateDirectory;
    
    // Bottom playback bar
    NSTextField* _musicStatusLabel;
    NSButton* _playPauseButton;
    NSButton* _muteButton;
    NSSlider* _volumeSlider;
    
    BOOL _selfAuthoredLaunch;
    // Audio Player
    game_lab::AVAudioFactory _audioFactory;
    std::unique_ptr<game_lab::AppMedia> _media;
    
    // Main Menu Assets
    NSImage* _mainMenuImage;
    NSImageView* _mainMenuImageView;
    
    // Maps & Simulation
    game_lab::CitySimulation _citySim;
    game_lab::CityGoalConfig _cityGoalConfig;
    game_lab::CityGoalMemory _cityGoalMemory;
    NSTextField* _cityGoalLabel;
    game_lab::CityScenarioSession _cityScenario;
    game_lab::CityScenarioAwardBook _cityScenarioReceipts;
    NSPopUpButton* _cityScenarioPicker;
    NSTextField* _cityScenarioLabel;
    game_lab::BuildingType _activeBuildTool;
    int _selectedCursorX;
    int _selectedCursorY;
    NSTimer* _simTimer;
    NSTextField* _cityHUDLabel;
    NSTextField* _cityEventLabel;
    game_lab::CityWarehouseTransferSelection _warehouseTransfer;
    NSButton* _warehouseTransferBegin;
    NSButton* _warehouseTransferConfirm;
    NSButton* _warehouseTransferCancel;
    NSTextField* _warehouseTransferAmount;
    NSTextField* _warehouseTransferStatus;
    NSTextField* _warehouseRouteLabel;
    NSTextField* _mapViewportLabel;
    NSButton* _mapPanToggle;
    NSButton* _mapZoomIn;
    NSButton* _mapZoomOut;
    NSSegmentedControl* _speedControl;
    NSSegmentedControl* _buildToolControl;
    NSArray<NSString*>* _mapFiles;
    NSTableView* _mapTableView;
    NSTextField* _mapInfoLabel;
    InteractiveMapView* _mapCanvasView;
    
    // Sprites & 555
    NSPopUpButton* _spritePackagePopup;
    NSSlider* _spriteSlider;
    NSTextField* _spriteIdField;
    NSButton* _spriteIdApply;
    NSButton* _spriteBaseCanvas;
    NSTextField* _spriteInfoLabel;
    NSImageView* _spriteImageView;
    game_lab::SG3Archive _currentSG3;
    NSTextField* _spriteSequenceIds;
    NSTextField* _spriteSequenceRate;
    NSButton* _spriteSequenceApply;
    NSButton* _spriteSequencePrevious;
    NSButton* _spriteSequenceNext;
    NSButton* _spriteSequencePlay;
    NSButton* _spriteSequenceAlign;
    NSTimer* _spriteSequenceTimer;
    game_lab::SG3Sequence _spriteSequence;
    size_t _spriteSequenceFrame;
    std::vector<std::string> _sg3Packages;
    std::string _current555Path;
    
    // Music tracks
    NSArray<NSString*>* _musicTracks;
    NSTableView* _musicTableView;
    NSArray<NSString*>* _sfxFiles;
    // Set once a track is chosen in Tab 3; the in-game 音乐 button picks the
    // context-appropriate Audio/Music track when no choice has been made yet.
    BOOL _cityMusicTrackSelected;
    // Relative Audio/Music path of the currently selected soundtrack. Used to
    // avoid restarting the same track when the campaign context changes.
    NSString* _currentMusicRelativePath;
    
    // Text database
    std::vector<std::string> _chineseTexts;
    NSTableView* _textTableView;
    NSSearchField* _textSearchField;
    NSMutableArray<NSString*>* _filteredTexts;

    // Movie silent continuous preview & poster
    NSView* _movieView;
    NSTextField* _moviePathField;
    NSTextField* _movieStatusLabel;
    NSTextField* _moviePositionLabel;
    NSImageView* _movieImageView;
    NSButton* _moviePlayButton;
    NSButton* _moviePauseButton;
    NSButton* _movieStopButton;
    AppMovieSeekSlider* _movieSeekSlider;
    NSTimer* _movieTimer;
    BOOL _movieTickQueued;
    NSUInteger _moviePending;
    std::unique_ptr<game_lab::MovieSession> _movieSession;
    std::unique_ptr<ViewImagePresenter> _moviePresenter;
    BOOL _movieTerminating;
    BOOL _movieExitForced;
    BOOL _movieQuitRejected;
    // Tab to return to when a Bink intro/cutscene is skipped or closed.
    NSInteger _movieReturnTab;
    NSButton* _movieSkipButton;
    CFAbsoluteTime _movieTerminationDeadline;
}
- (instancetype)initWithResourceRoot:(const game_lab::ResourceRoot&)root selfAuthored:(BOOL)selfAuthored;
- (NSApplicationTerminateReply)forceExitAfterMovieStall:(const char*)reason;
- (NSURL*)chooseWorldCheckpointURL;
- (NSURL*)chooseNewWorldCheckpointURL;
- (BOOL)openWorldCheckpointPath:(NSString*)path error:(std::string&)error;
- (BOOL)openSavedCityContinuationCampaign:(NSString*)campaignRelativePath targetMission:(unsigned)targetMission
    sourceCheckpointPath:(NSString*)sourcePath error:(NSString**)outError;
- (void)onReturnSavedCity:(id)sender;
- (NSImage*)originalWorldCPUImage:(const game_lab::DecodedImage&)pixels;
- (void)applyCityPresentationControls;
- (void)publishCityPresentation:(const OriginalCityPresentation&)p;
- (void)updateOriginalCityHUD;
- (void)refreshCityMinimap;
- (game_lab::OriginalMapCamera)cityCameraForViewport:(game_lab::OriginalMapCamera)camera;
- (void)updateOriginalCityCameraForViewport;
- (void)updateOriginalCityCamera:(game_lab::OriginalMapCamera)camera;
- (BOOL)renderCityPlaybackFrameWithCamera:(game_lab::OriginalMapCamera)camera;
- (void)installCityDevPanelWithHeight:(CGFloat)height;
- (void)addCityDevView:(NSView*)view;
- (void)ensureCityMinistryIcons;
- (void)ensureCityInterfaceArt;
- (void)onCityFileMenu:(id)sender;
- (NSMenu*)cityFileMenu;
- (void)onCityOptionsMenu:(id)sender;
- (NSMenu*)cityOptionsMenu;
- (void)layoutCityHoverLabel;
- (void)layoutCityToast;
- (void)layoutCityPausedBadge;
- (void)centerCityPanel:(NSPanel*)panel overMapViewport:(BOOL)overMap;
- (void)dismissAuxiliaryCityPanelsExcept:(NSWindow*)keep;
- (BOOL)anyAuxiliaryCityPanelVisible;
- (void)hideCityToast;
- (void)postCityToast:(NSString*)text;
- (void)onCityHelpMenu:(id)sender;
- (void)onCityMenuSpeed:(id)sender;
- (void)onCityControlsHelp:(id)sender;
- (void)onCityHelpTopics:(id)sender;
- (void)showCityContextHelpTitle:(NSString*)titleText body:(NSString*)bodyText forView:(NSView*)anchor;
- (void)showCityToolHelpFor:(ImperialChromeButton*)button;
- (void)onCitySelectToolType:(id)sender;
- (void)updateCityEdgeScrollTimer;
- (BOOL)stepCityEdgeScroll;
- (void)restoreCityMapFocusIfActive;
- (void)cityAuxiliaryWindowDidClose:(NSNotification*)notification;
- (std::vector<game_lab::OriginalMinimapObject>)cityMinimapObjects;
- (game_lab::OriginalMapCamera)currentCityCamera;
- (void)centerCityCameraOnX:(double)x y:(double)y;
- (void)panCityCameraByViewDx:(double)dx dy:(double)dy;
- (void)panCityCameraByCellsX:(double)dx y:(double)dy;
- (void)panCityCameraScreenEast:(double)east south:(double)south;
- (NSArray<NSString*>*)cityRecentMessages;
- (void)appendCityRecentMessage:(NSString*)message;
- (NSString*)cityMessageWithDate:(NSString*)text;
- (void)refreshCityRecentMessages;
- (void)zoomCityCameraBy:(int)steps anchorX:(double)x anchorY:(double)y;
- (void)onCityMapHover:(NSPoint)point;
- (BOOL)onCityMapDrag:(NSPoint)point;
- (void)onCityMapDragEnd;
- (void)onCityMapDragCancel;
- (void)refreshCityConstructionPreview;
- (game_lab::BuildingPreviewSpriteResolver*)cityPreviewResolver;
- (std::optional<std::pair<uint32_t,uint32_t>>)cityTileForViewPoint:(NSPoint)point;
- (void)updateCityHoverLabel;
- (NSInteger)cityConstructionCostForType:(NSInteger)type;
- (void)commitCityDemolitionFrom:(std::pair<uint32_t,uint32_t>)start to:(std::pair<uint32_t,uint32_t>)end;
- (void)onCityMapRightClick;
- (CityPanelArt*)cityPanelArt;
- (NSModalResponse)presentCityMarketSummary:(OriginalInspectionPanel*)panel;
- (NSModalResponse)presentCityWorkSummary:(OriginalInspectionPanel*)panel;
- (void)onCityZoomIn:(id)sender;
- (void)onCityZoomOut:(id)sender;
- (void)onCityRotate:(id)sender;
- (void)cancelCityConstruction;
- (void)rotateCityConstruction;
- (void)toggleCityPlayback;
- (void)onCityTaxesWages:(id)sender;
- (void)onCityTradeGifts:(id)sender;
- (void)onCityLaborPriorities:(id)sender;
- (void)onCitySpeedChanged:(id)sender;
- (void)setCitySpeedPercent:(int)percent;
- (void)onCityDevTools:(id)sender;
- (void)onCityGoalDiagnostics:(id)sender;
- (void)refreshCityPlayerGoals;
- (void)onCityAdvisors:(id)sender;
- (void)showCityHomage;
- (void)onCityEmpire:(id)sender;
- (void)onCityOverlayChanged:(id)sender;
- (void)onCityOverlayMenuSelection:(NSMenuItem*)item;
- (void)onCityInfrastructureMenu:(id)sender;
- (void)toggleCityMinistryOverlay;
- (void)onCityMusic:(id)sender;
- (NSString*)recommendedMusicTrackForCurrentContext;
- (NSString*)currentMusicRelativePath;
- (NSString*)discoveredIntroBinkRelativePath;
- (BOOL)triggerStartupIntroBinkIfAvailable;
- (void)applyRecommendedSoundtrackForCurrentContextIfPlaying;
- (void)onPlayIntroBink:(id)sender;
- (void)onMovieSkipAndReturn:(id)sender;
- (void)skipMovieAndReturn;
- (void)layoutOriginalCityUI;
- (void)onCityReturnHome:(id)sender;
- (BOOL)confirmCityExit:(NSString*)operation;
- (void)onCityCancelConstruction:(id)sender;
- (void)onEmpireRequestTrade:(unsigned)partner;
- (void)onEmpireSendGift:(unsigned)partner;
- (void)onEmpireAnnualTribute:(unsigned)partner;
- (void)onEmpireDiplomaticAction:(unsigned)partner action:(NSInteger)action;
- (void)refreshCityOverlay;
- (void)refreshCityAdvisors;
- (void)refreshCityEmpire;
- (void)refreshCampaignBrowser;
- (void)startCampaignRow:(NSInteger)row difficulty:(NSInteger)difficulty;
- (game_lab::AdvisorsSnapshot)cityAdvisorsSnapshot;
- (uint64_t)cityTickNowMs;
- (game_lab::AppCampaignChoice)pendingCityChoice;
- (void)refreshAudioStatus;
- (void)updateMovieControls;
- (void)updateMovieTimer;
- (void)invalidateMovieTimer;
- (void)requestMovieAction:(media_demo::Action)action frame:(uint64_t)frame;
@end

@implementation EmperorAppDelegate

- (instancetype)initWithResourceRoot:(const game_lab::ResourceRoot&)root selfAuthored:(BOOL)selfAuthored {
    self = [super init];
    if (self) {
    _nativeMetalEnabled=std::getenv("EMPEROR_NATIVE_METAL")&&std::strcmp(std::getenv("EMPEROR_NATIVE_METAL"),"1")==0;
        _nativeRenderRoute="CPU";
        const char* metalFault=std::getenv("EMPEROR_NATIVE_METAL_FAULT");
        if(_nativeMetalEnabled&&metalFault)_nativeMetalFault=std::strcmp(metalFault,"fail-once")==0?1:std::strcmp(metalFault,"delay")==0?2:0;
        _selfAuthoredLaunch = selfAuthored;
        _candidateDirectory = [NSURL fileURLWithPath:[NSString stringWithUTF8String:root.configuredDirectory().c_str()]];
        _resourceRoot = root;
        // Unix seconds at App start; the original seeds CRT rand the same way.
        _cityPlaybackCrtSeed = uint32_t(std::time(nullptr));
        _cityDifficulty = 2;
        _citySession.crtRandom = _cityPlaybackCrtSeed;
        _cityPlaybackEpochMs = appMonotonicMs();
        _media = std::make_unique<game_lab::AppMedia>(root, _audioFactory);
        _originalMapSurface = std::make_unique<game_lab::AppMapSurface>(root,std::make_shared<game_lab::SG3SpriteCache>());
        _originalMapSurface->enforcePlayerMissionConstruction();
        __weak EmperorAppDelegate* weakSelf = self;
        _media->setStatusChangedCallback([weakSelf](const game_lab::PlaybackStatus&) {
            [weakSelf refreshAudioStatus];
        });
        [[NSNotificationCenter defaultCenter] addObserver:self
            selector:@selector(cityAuxiliaryWindowDidClose:)
            name:NSWindowWillCloseNotification object:nil];
        [[NSNotificationCenter defaultCenter] addObserver:self
            selector:@selector(cityAuxiliaryWindowDidClose:)
            name:NSWindowDidResignKeyNotification object:nil];
    }
    return self;
}

- (void)dealloc {
    if(_nativeStartWork)_nativeStartWork->cancelled=true;
    if(_nativeStartPreviewWork)_nativeStartPreviewWork->cancelled=true;
    if (_media) _media->setStatusChangedCallback({});
}

- (std::string)resourcePath:(NSString*)relativePath {
    if (!relativePath || !relativePath.UTF8String) return {};
    return _media->resourcePath(relativePath.UTF8String);
}

- (NSApplicationTerminateReply)forceExitAfterMovieStall:(const char*)reason {
    // Cmd+Q was pressed again after a failed or unreported movie close. The
    // failure has already been reported; honour the user's repeated request so
    // the app cannot stay open silently. Process exit drops any remaining
    // worker-owned media resources; the normal path below never reaches here.
    _movieExitForced = YES;
    _movieTerminating = NO;
    _moviePending = 0;
    std::fprintf(stderr, "退出：%s；按用户重复请求直接结束应用\n", reason);
    _movieStatusLabel.stringValue = [NSString stringWithFormat:@"退出：%s（直接结束）", reason];
    return NSTerminateNow;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender {
    [self flushNativeVisualForUI];
    if(!_movieTerminating&&!_nativeExitApproved){
        if(![self confirmCityExit:@"退出游戏"])return NSTerminateCancel;
        if(_nativeState&&!_nativeState->paused)[self onNativePause:nil];
        if(![self confirmNativeReplacement:@"退出应用"])return NSTerminateCancel;
        _nativeExitApproved=YES;
    }
    [self stopSpriteSequence];
    if (_movieExitForced) return NSTerminateNow;
    if (_movieTerminating) {
        // A repeat press before the negotiated deadline waits for the same
        // reply. After it, a lost/late reply must not trap the user.
        if (CFAbsoluteTimeGetCurrent() < _movieTerminationDeadline) return NSTerminateLater;
        return [self forceExitAfterMovieStall:"影片关闭未按期限回复"];
    }
    [self invalidateMovieTimer];
    if (!_movieSession) return NSTerminateNow;
    if (_movieQuitRejected) return [self forceExitAfterMovieStall:"上次影片关闭未完成"];
    _movieTerminating = YES;
    _movieTerminationDeadline = CFAbsoluteTimeGetCurrent() + 6.0; // 5 s contract + reply grace
    _moviePending = 1;
    __weak EmperorAppDelegate* weakSelf = self;
    // The shared contract owns one deadline, reuses the existing worker, and
    // confirms its idle/resource state. Retain the front until this result.
    const auto status = _movieSession->requestTermination(5000, [weakSelf, sender](const game_lab::TerminationResult& result) {
        EmperorAppDelegate* owner = weakSelf;
        if (!owner) { [sender replyToApplicationShouldTerminate:NO]; return; }
        if (owner->_movieExitForced) return;
        owner->_moviePending = 0;
        owner->_movieTerminating = NO;
        if (!result.permitsExit()) {
            const auto reason = game_lab::formatTerminationResult(result);
            owner->_movieQuitRejected = YES;
            owner->_nativeExitApproved = NO;
            owner->_movieStatusLabel.stringValue = [NSString stringWithUTF8String:reason.c_str()];
            [owner updateMovieControls];
            std::fprintf(stderr, "退出被拒绝：%s（再次按 Cmd+Q 直接退出）\n", reason.c_str());
            [sender replyToApplicationShouldTerminate:NO];
            return;
        }
        owner->_movieQuitRejected = NO;
        owner->_movieSession.reset();
        [sender replyToApplicationShouldTerminate:YES];
    });
    if (status == game_lab::TerminationStatus::Completed) {
        _moviePending = 0;
        _movieTerminating = NO;
        _movieQuitRejected = NO;
        _movieSession.reset();
        return NSTerminateNow;
    }
    return NSTerminateLater;
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    [self cancelNativeStartWork];
    _nativeFrameGate=game_lab::changeSceneFrame(_nativeFrameGate,game_lab::SceneFrameChange::Close).state;
    if(_nativePending){_nativePending->settled=true;_nativePending->completion=nil;_nativePending.reset();}_nativeCommands.clear();
    if(_nativeRenderer)_nativeRenderer->shutdown();[_nativeMetalDisplay shutdown];_nativePresentedFrame.reset();
    [self stopNativeSessionTimer];
    [self stopSpriteSequence];
    [self stopCityPlaybackTimer];
    (void)notification;
    if (_simTimer) {
        [_simTimer invalidate];
        _simTimer = nil;
    }
    [self invalidateMovieTimer];
    _movieSession.reset();
    _movieTickQueued = NO;
    _moviePending = 0;
    _media->stopAll();
}

// Menu entries mirror the on-screen buttons; both call the same actions.
- (void)setupPlaybackMenu {
    // Extend the shared application menu (Cmd+Q lives there) instead of
    // replacing it; both the buttons and these items call the same actions.
    NSMenu* mainMenu=NSApp.mainMenu;
    if(!mainMenu){game_lab::installApplicationMainMenu(@"皇帝：龙之崛起",@selector(orderFrontEmperorAboutPanel:));mainMenu=NSApp.mainMenu;}
    else {
        NSMenu* appMenu=mainMenu.itemArray.firstObject.submenu;
        if(appMenu&&appMenu.itemArray.count){
            NSMenuItem* aboutItem=appMenu.itemArray.firstObject;
            if(aboutItem.action==@selector(orderFrontStandardAboutPanel:)){
                aboutItem.target=self;
                aboutItem.action=@selector(orderFrontEmperorAboutPanel:);
            }
        }
    }
    NSMenuItem* gameItem=[[NSMenuItem alloc] initWithTitle:@"游戏" action:nil keyEquivalent:@""];[mainMenu addItem:gameItem];
    NSMenu* game=[[NSMenu alloc]initWithTitle:@"游戏"];gameItem.submenu=game;
    NSArray* gameActions=@[@[@"新建原生城市…",@"onNativeNew:",@""],@[@"继续游戏…",@"onNativeContinue:",@""],@[@"读取存档…",@"onWorldOpen:",@"o"],@[@"保存",@"onSaveShortcut:",@"s"],@[@"保存会话…",@"onNativeSaveAs:",@""],@[@"撤销建造",@"onCityUndoConstruction:",@"z"],@[@"返回当前城市",@"onNativeReturn:",@""],@[@"首页并暂停",@"onNativeClose:",@""],@[@"原生规则与兼容范围…",@"onNativeRules:",@""]];
    for(NSArray* action in gameActions){NSMenuItem* item=[[NSMenuItem alloc]initWithTitle:action[0] action:NSSelectorFromString(action[1]) keyEquivalent:action[2]];item.target=self;[game addItem:item];}
    NSMenuItem* returnSavedCity=[[NSMenuItem alloc] initWithTitle:@"返回旧城续玩…" action:@selector(onReturnSavedCity:) keyEquivalent:@""];
    returnSavedCity.target=self;[game addItem:returnSavedCity];
    NSMenuItem* introBink=[[NSMenuItem alloc] initWithTitle:@"播放片头动画 (Bink)" action:@selector(onPlayIntroBink:) keyEquivalent:@""];
    introBink.target=self;[game addItem:introBink];
    [game addItem:NSMenuItem.separatorItem];
    NSMenuItem* original=[[NSMenuItem alloc] initWithTitle:@"打开原版城市" action:@selector(onDevelopmentPanel:) keyEquivalent:@""];
    original.target=self;original.tag=7;[game addItem:original];
    for(NSInteger direction:{-1,1}){
        NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:direction<0?@"降低城市工资":@"提高城市工资"
            action:@selector(onCityAdjustWages:) keyEquivalent:@""];
        item.target=self;item.tag=direction;[game addItem:item];
    }
    for(NSInteger direction:{-1,1}){
        NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:direction<0?@"降低城市税率":@"提高城市税率"
            action:@selector(onCityAdjustTaxRate:) keyEquivalent:@""];
        item.target=self;item.tag=direction;[game addItem:item];
    }
    NSMenuItem* trade=[[NSMenuItem alloc] initWithTitle:@"派使者开通贸易…" action:@selector(onCityRequestTrade:) keyEquivalent:@""];
    trade.target=self;[game addItem:trade];
    NSMenuItem* gift=[[NSMenuItem alloc] initWithTitle:@"赠送物资…" action:@selector(onCityGoodsGift:) keyEquivalent:@""];
    gift.target=self;[game addItem:gift];
    NSMenuItem* laborItem=[[NSMenuItem alloc] initWithTitle:@"行业工人优先级" action:nil keyEquivalent:@""];
    NSMenu* labor=[[NSMenu alloc] initWithTitle:@"行业工人优先级"];laborItem.submenu=labor;[game addItem:laborItem];
    NSArray<NSString*>* laborNames=@[@"0 农业",@"1 工业",@"2 商业",@"3 安全",@"4 政府",@"5 娱乐",@"6 宗教",@"7 军事",@"8 奇观（工会与劳工营）"];
    for(NSInteger row=0;row<9;++row){NSMenuItem* group=[[NSMenuItem alloc]initWithTitle:laborNames[row] action:nil keyEquivalent:@""];
        NSMenu* options=[[NSMenu alloc]initWithTitle:laborNames[row]];group.submenu=options;[labor addItem:group];
        for(NSInteger direction:{-1,1}){NSMenuItem* item=[[NSMenuItem alloc]initWithTitle:direction<0?@"降低":@"提高" action:@selector(onCityAdjustLaborPriority:) keyEquivalent:@""];
            item.target=self;item.tag=row*2+(direction>0?1:0);[options addItem:item];}}
    NSMenuItem* developmentItem=[[NSMenuItem alloc]init];[mainMenu addItem:developmentItem];
    NSMenu* development=[[NSMenu alloc]initWithTitle:@"开发"];developmentItem.submenu=development;
    NSArray* diagnosticNames=@[@"首页",@"旧自写营建实验",@"图素与贴图",@"音乐预览",@"文本资料",@"影片音画预览",@"候选存档",@"原始数据与兼容性诊断"];
    for(NSInteger index=1;index<8;++index){NSMenuItem* item=[[NSMenuItem alloc]initWithTitle:diagnosticNames[index] action:@selector(onDevelopmentPanel:) keyEquivalent:@""];item.tag=index;item.target=self;[development addItem:item];}
    NSMenuItem* sessionDetails=[[NSMenuItem alloc]initWithTitle:@"当前原生会话诊断…" action:@selector(onNativeDiagnostics:) keyEquivalent:@""];sessionDetails.target=self;[development addItem:sessionDetails];
    // The city HUD no longer shows a developer button; keep the diagnostic
    // panel reachable from the 开发 menu for the same reference workflows.
    NSMenuItem* cityDev=[[NSMenuItem alloc]initWithTitle:@"城市开发与诊断面板…" action:@selector(onCityDevTools:) keyEquivalent:@""];cityDev.target=self;[development addItem:cityDev];
    NSMenuItem* goalDev=[[NSMenuItem alloc]initWithTitle:@"城市目标诊断…" action:@selector(onCityGoalDiagnostics:) keyEquivalent:@""];
    goalDev.target=self;[development addItem:goalDev];
    NSMenuItem* diplomacyDev=[[NSMenuItem alloc]initWithTitle:@"最近外交诊断…"
        action:@selector(onCityDiplomacyDiagnostics:) keyEquivalent:@""];
    diplomacyDev.target=self;[development addItem:diplomacyDev];
    [development addItem:NSMenuItem.separatorItem];
    NSMenuItem* playbackItem=[[NSMenuItem alloc] init];
    [development addItem:playbackItem];
    NSMenu* playback=[[NSMenu alloc] initWithTitle:@"严格原版城市时序"];
    NSMenuItem* play=[[NSMenuItem alloc] initWithTitle:@"播放" action:@selector(onCityPlay:) keyEquivalent:@"p"];
    play.target=self;[playback addItem:play];
    NSMenuItem* pause=[[NSMenuItem alloc] initWithTitle:@"暂停" action:@selector(onCityPause:) keyEquivalent:@"P"];
    pause.target=self;[playback addItem:pause];
    NSMenuItem* step=[[NSMenuItem alloc] initWithTitle:@"单步（+1 次更新）" action:@selector(onCityStep:) keyEquivalent:@"\uF703"];
    step.keyEquivalentModifierMask=NSEventModifierFlagCommand;step.target=self;[playback addItem:step];
    [playback addItem:NSMenuItem.separatorItem];
    for(NSArray* action in @[@[@"保存原版世界 checkpoint…",@"onWorldSave:"],@[@"打开原版世界 checkpoint…",@"onWorldOpen:"]]){
        NSMenuItem* item=[[NSMenuItem alloc]initWithTitle:action[0] action:NSSelectorFromString(action[1]) keyEquivalent:@""];item.target=self;[playback addItem:item];
    }
    playbackItem.submenu=playback;
    game_lab::installApplicationWindowMenu(mainMenu);
}
- (void)onSaveShortcut:(id)sender {
    if(_navBar.selectedSegment==7){[self onWorldSave:sender];return;}
    if(_nativeState){[self onNativeSaveAs:sender];return;}
}
- (void)orderFrontEmperorAboutPanel:(id)sender {
    (void)sender;
    if(!_aboutPanel){
        const NSRect frame=NSMakeRect(0,0,548,456);
        EmperorDismissablePanel* about=[[EmperorDismissablePanel alloc] initWithContentRect:frame
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable
            backing:NSBackingStoreBuffered defer:NO];
        _aboutPanel=about;
        _aboutPanel.title=@"关于 皇帝：龙之崛起";
        _aboutPanel.releasedWhenClosed=NO;
        _aboutPanel.hidesOnDeactivate=NO;
        _aboutPanel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        _aboutPanel.backgroundColor=OriginalAdvisorLacquerColor();
        __weak NSPanel* weakAbout=_aboutPanel;
        about.onDismissPanel=^{[weakAbout orderOut:nil];};

        OriginalAdvisorBackdropView* content=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
        _aboutPanel.contentView=content;

        ImperialAspectFillBannerView* banner=[[ImperialAspectFillBannerView alloc] initWithFrame:NSMakeRect(6,294,536,156)];
        banner.image=loadSelfAuthoredImage(@"VictoryBanner.jpg");
        [content addSubview:banner];

        NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(6,293,536,1.5)];
        rule.wantsLayer=YES;
        rule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.85].CGColor;
        [content addSubview:rule];

        NSImageView* icon=[[NSImageView alloc] initWithFrame:NSMakeRect(26,204,72,72)];
        icon.imageScaling=NSImageScaleProportionallyUpOrDown;
        icon.image=loadSelfAuthoredImage(@"SelfAuthoredIcon.jpg") ?: NSApp.applicationIconImage;
        icon.wantsLayer=YES;
        icon.layer.cornerRadius=14;
        icon.layer.masksToBounds=YES;
        icon.layer.borderWidth=1.5;
        icon.layer.borderColor=[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:0.85].CGColor;
        [content addSubview:icon];

        NSTextField* title=[NSTextField labelWithString:@"皇帝：龙之崛起 · macOS 原生重制版"];
        title.frame=NSMakeRect(114,242,408,28);
        title.font=OriginalAdvisorFont(18.5,YES);
        title.textColor=OriginalAdvisorBrightGoldColor();
        ImperialInstallCenteredCell(title,0.0);
        [content addSubview:title];

        NSString* shortVer=[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleShortVersionString"] ?: @"1.0";
        NSString* buildVer=[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleVersion"] ?: @"dev";
        NSString* rendererMode=_nativeMetalDisplay?@"Metal / CPU 混合渲染":@"CPU 位图渲染（sRGB）";
        NSTextField* meta=[NSTextField labelWithString:[NSString stringWithFormat:@"版本 %@ (%@)  ·  %@",shortVer,buildVer,rendererMode]];
        meta.frame=NSMakeRect(114,214,408,22);
        meta.font=OriginalAdvisorFont(12.5,NO);
        meta.textColor=OriginalAdvisorGoldTextColor();
        ImperialInstallCenteredCell(meta,0.0);
        [content addSubview:meta];

        NSView* infoCard=OriginalAdvisorMakeCardWell(NSMakeRect(24,58,500,130),0.82);
        [content addSubview:infoCard];

        const std::string dataDir=_resourceRoot.configuredDirectory();
        NSString* dataStatus=_resourceRoot.configured()
            ?[NSString stringWithFormat:@"数据目录：%@",[NSString stringWithUTF8String:dataDir.c_str()]]
            :@"数据目录：未配置（当前使用程序包内自制回退素材）";
        NSTextField* dataLabel=[NSTextField wrappingLabelWithString:dataStatus];
        dataLabel.frame=NSMakeRect(14,78,472,40);
        dataLabel.font=[NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
        dataLabel.textColor=OriginalAdvisorIvoryColor();
        [infoCard addSubview:dataLabel];

        NSView* cardSep=[[NSView alloc] initWithFrame:NSMakeRect(14,72,472,1)];
        cardSep.wantsLayer=YES;
        cardSep.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.24].CGColor;
        [infoCard addSubview:cardSep];

        NSTextField* notice=[NSTextField wrappingLabelWithString:@"本移植项目代码以 MIT 许可证发布。\n原版游戏素材、音乐、动画与战役数据均须由用户自行合法拥有并提供；程序包内默认图像为自制原创素材。"];
        notice.frame=NSMakeRect(14,10,472,56);
        notice.font=OriginalAdvisorFont(11.5,NO);
        notice.textColor=OriginalAdvisorDimGoldColor();
        [infoCard addSubview:notice];

        ImperialChromeButton* close=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(420,14,104,32)];
        close.title=@"关闭";
        close.chromeFontSize=13.5;
        close.prominent=YES;
        close.keyEquivalent=@"\e";
        close.target=_aboutPanel;
        close.action=@selector(orderOut:);
        [content addSubview:close];
        [_aboutPanel center];
    }
    [_aboutPanel center];
    [_aboutPanel makeKeyAndOrderFront:nil];
}
- (void)onDevelopmentPanel:(NSMenuItem*)item {
    if(item.tag<1||item.tag>7)return;
    if(_nativePanel.visible)[self onNativeClose:nil];
    [self showTab:item.tag];[_window makeKeyAndOrderFront:nil];
}
- (game_lab::CityRatePreview)cityRatePreview:(BOOL)tax {
    game_lab::CityRatePreview preview;preview.percent=tax;
    const auto* city=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    if(!city||!city->buildingContext||!city->buildingContext->accounting)return preview;
    const auto& c=*city->buildingContext;
    preview.current=tax?c.accounting->taxRate:c.accounting->wages;
    if(!_cityPlayback||!_cityPlayback->prepared()||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None||
       !c.month||*c.month>12||(tax?!c.houseTaxModel:(!c.labor||!c.cityEmployment)))return preview;
    auto adjacent=[&](const auto& rates){
        const size_t index=size_t(game_lab::originalCityRateBand(*preview.current,rates));
        if(index)preview.lower=rates[index-1];
        if(index+1<rates.size())preview.higher=rates[index+1];
    };
    if(tax)adjacent(game_lab::originalCityTaxRates);else adjacent(game_lab::originalCityWages);
    return preview;
}
- (BOOL)validateMenuItem:(NSMenuItem*)item {
    if(_cityPlayerGoals.superview&&item.target==self)return NO;
    if(item.action==@selector(onNativeDiagnostics:)||item.action==@selector(onNativeSaveAs:)||item.action==@selector(onNativeReturn:)||item.action==@selector(onNativeRules:)||item.action==@selector(onNativeClose:))return bool(_nativeState);
    if(item.action==@selector(onCityAdjustLaborPriority:)){
        if(_navBar.selectedSegment!=7||![self cityPlaybackSourceSelected]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return NO;
        const auto priorities=_cityPlayback?_cityPlayback->laborPriorities():std::nullopt;
        if(!priorities)return YES;const unsigned row=unsigned(item.tag/2);if(row>=9)return NO;
        const int current=priorities->at(row);const int direction=(item.tag&1)?1:-1;
        item.title=[NSString stringWithFormat:@"%@（当前 %d）",direction>0?@"提高":@"降低",current];
        return current>=0&&current<=5&&current+direction>=0&&current+direction<=5;
    }
    if(item.action==@selector(onCityAdjustWages:)||item.action==@selector(onCityAdjustTaxRate:)){
        const auto preview=[self cityRatePreview:item.action==@selector(onCityAdjustTaxRate:)];
        item.title=preview.title(item.tag);
        return _navBar.selectedSegment==7&&[self cityPlaybackSourceSelected]&&preview.next(item.tag).has_value();
    }
    if(item.action==@selector(onSaveShortcut:)){
        if(_navBar.selectedSegment==7)return [self cityPlaybackSourceSelected]&&(!_cityPlayback||_originalMapSurface->canSaveAppWorld());
        return bool(_nativeState);
    }
    if(item.action==@selector(onWorldOpen:))return (_navBar.selectedSegment==0||_navBar.selectedSegment==7)&&bool(_originalMapSurface);
    if(item.action==@selector(onWorldSave:))return _navBar.selectedSegment==7&&[self cityPlaybackSourceSelected]&&(!_cityPlayback||_originalMapSurface->canSaveAppWorld());
    if(item.action==@selector(onCityUndoConstruction:))return _navBar.selectedSegment==7&&_cityUndoButton&&_cityUndoButton.enabled;
    if(item.action==@selector(onCityPlay:)||item.action==@selector(onCityPause:)||item.action==@selector(onCityStep:)){
        if(_navBar.selectedSegment!=7||![self cityPlaybackSourceSelected]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return NO;
        if(item.action==@selector(onCityPlay:))return YES;
        if(item.action==@selector(onCityPause:))return _cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
        return YES;
    }
    return YES;
}
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    _citySim.reset(game_lab::CityRuleset::StaffedServices);
    _citySim.setSpeed(0);
    (void)notification;
    [self setupWindow];
    [self setupPlaybackMenu];
    [self setupAudio];
    [self setupMainMenuView];
    [self setupMapView];
    [self setupSpriteView];
    [self setupMusicView];
    [self setupTextView];
    [self setupMovieView];
    [self setupCandidateView];
    [self setupOriginalMapView];
    [self showTab:0];
    const char* autoIntro=std::getenv("EMPEROR_AUTO_INTRO");
    if(autoIntro&&std::strcmp(autoIntro,"1")==0)[self triggerStartupIntroBinkIfAvailable];
    
    // Start the self-authored city tick timer
    _simTimer = [NSTimer scheduledTimerWithTimeInterval:0.25 target:self selector:@selector(onSimulationStep:) userInfo:nil repeats:YES];
}

- (BOOL)windowShouldClose:(NSWindow*)window {
    if(window==_window){[NSApp terminate:nil];return NO;}return YES;
}
- (void)windowDidResignKey:(NSNotification*)notification {
    if(notification.object==_window){
        if(_originalMapImage)[((OriginalCityMapView*)_originalMapImage) clearEdgeScroll];
        [self updateCityEdgeScrollTimer];
    }
}
- (void)windowDidBecomeKey:(NSNotification*)notification {
    if(notification.object!=_window)return;
    [self updateCityEdgeScrollTimer];
    [self restoreCityMapFocusIfActive];
}

- (Class)mainWindowClass {return NSWindow.class;}
- (void)setupWindow {
    // Open generously (1280x800 content) so the city map has room, clamped to
    // the screen's visible frame and never below the 1024x768 minimum so
    // DATA1024's 226x768 right cabinet always fits 1:1.
    const NSWindowStyleMask style=NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    NSSize contentSize=NSMakeSize(1280,800);
    if(NSScreen* screen=NSScreen.mainScreen){
        const NSRect visible=screen.visibleFrame;
        const NSRect chrome=[NSWindow frameRectForContentRect:NSMakeRect(0,0,100,100) styleMask:style];
        const CGFloat extraW=NSWidth(chrome)-100,extraH=NSHeight(chrome)-100;
        contentSize.width=std::max<CGFloat>(1024,std::min<CGFloat>(contentSize.width,NSWidth(visible)-extraW));
        contentSize.height=std::max<CGFloat>(768,std::min<CGFloat>(contentSize.height,NSHeight(visible)-extraH));
    }
    NSRect frame = NSMakeRect(100, 100, contentSize.width, contentSize.height);
    _window = [[[self mainWindowClass] alloc] initWithContentRect:frame
                                          styleMask:style
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    _window.contentMinSize=NSMakeSize(1024,768);
    _window.title = @"皇帝：龙之崛起";
    _window.delegate=self;
    [_window center];
    
    NSView* root = _window.contentView;
    const CGFloat rootW=contentSize.width, rootH=contentSize.height;
    
    // Top Navigation Bar
    _navBar = [NSSegmentedControl segmentedControlWithLabels:@[@"主界面", @"城市营建（自写）", @"图素与贴图", @"国风音乐台", @"游戏文本资料库", @"影片音画预览", @"候选存档", @"原始地图"]
                                                trackingMode:NSSegmentSwitchTrackingSelectOne
                                                      target:self
                                                      action:@selector(onTabChanged:)];
    const CGFloat navW=std::max<CGFloat>(320.0,rootW-24.0);
    _navBar.frame = NSMakeRect(12, rootH-44, navW, 32);
    for (NSInteger segment = 0; segment < 8; ++segment) [_navBar setWidth:navW / 8.0 forSegment:segment];
    _navBar.selectedSegment = 0;
    _navBar.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    [root addSubview:_navBar];
    
    // Content Container
    _contentContainer = [[NSView alloc] initWithFrame:NSMakeRect(0, 48, rootW, std::max<CGFloat>(1.0, rootH-100.0))];
    _contentContainer.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [root addSubview:_contentContainer];
    
    // Bottom Playback Bar
    NSView* bottomBar = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, rootW, 48)];
    bottomBar.autoresizingMask = NSViewWidthSizable | NSViewMaxYMargin;
    bottomBar.wantsLayer = YES;
    bottomBar.layer.backgroundColor = [NSColor colorWithCalibratedWhite:0.12 alpha:1.0].CGColor;
    [root addSubview:bottomBar];_browserAudioBar=bottomBar;
    
    _playPauseButton = [NSButton buttonWithTitle:@"▶ 播放" target:self action:@selector(togglePlayPause:)];
    _playPauseButton.frame = NSMakeRect(12, 10, 80, 28);
    [bottomBar addSubview:_playPauseButton];
    
    _muteButton = [NSButton buttonWithTitle:@"🔇 取消静音" target:self action:@selector(toggleMute:)];
    _muteButton.frame = NSMakeRect(100, 10, 80, 28);
    [bottomBar addSubview:_muteButton];
    
    _volumeSlider = [[NSSlider alloc] initWithFrame:NSMakeRect(190, 14, 120, 20)];
    _volumeSlider.accessibilityIdentifier = @"application-volume";
    _muteButton.accessibilityIdentifier = @"application-mute";
    _volumeSlider.minValue = 0.0;
    _volumeSlider.maxValue = 1.0;
    _volumeSlider.doubleValue = 0.8;
    _volumeSlider.target = self;
    _volumeSlider.action = @selector(onVolumeChanged:);
    [bottomBar addSubview:_volumeSlider];
    
    _musicStatusLabel = [NSTextField labelWithString:@"默认静音；取消静音后点击播放"];
    _musicStatusLabel.frame = NSMakeRect(330, 14, 680, 20);
    _musicStatusLabel.textColor = [NSColor colorWithCalibratedWhite:0.85 alpha:1.0];
    _musicStatusLabel.font = [NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    [bottomBar addSubview:_musicStatusLabel];
    
    [_window makeKeyAndOrderFront:nil];
}

- (void)setupAudio {
    _musicTracks = @[
        @"MENU1-San_Xuan.mp3",
        @"BG01-Lonely_Er_Hu.mp3",
        @"BG02-Temple_of_Zhong.mp3",
        @"BG03-Happy_Qu_Di.mp3",
        @"BG04-Di_Zi_Feeling.mp3",
        @"BG05-Dance_of_the_Great_Wall.mp3",
        @"BG06-Bo_Luo_Vo_La.mp3",
        @"BG07-Journey_of_the_Gu_Qin.mp3",
        @"BG08-Buddha's_Dream.mp3",
        @"BG09-Guan_Zi_Festival.mp3",
        @"BG10-Pi_Pa_Village.mp3",
        @"BG11-Sunset_Ceremony.mp3",
        @"BG12-Himalayan_Echos.mp3",
        @"MISSION-The_Rising_Sun.mp3",
        @"VIC1-The_Jolly_Emperor.mp3",
        @"VIC2-Village_of_the_Victors.mp3",
        @"BAT1-Battle_of_the_Tang_Gu.MP3",
        @"BAT2-Xiao_Luo_Conflict.mp3",
        @"BAT3-War_of_the_Elephants.MP3",
        @"BAT4-Attack_of_the_Feng_Luo.mp3"
    ];
    
    _sfxFiles = @[
        @"Fire.wav",
        @"D_earthquake.wav",
        @"D_flood.wav",
        @"Halberd_attack.wav",
        @"Pheasant_hit.wav",
        @"H_ancestor_bless.wav",
        @"H_buddhist_bless.wav",
        @"H_daoist_bless.wav",
        @"H_confucian_bless.wav"
    ];
    NSMutableArray<NSString*>* available=[NSMutableArray array];
    if(_media){
        for(NSString* track in _musicTracks){
            NSString* relative=[NSString stringWithFormat:@"Audio/Music/%@",track];
            if(relative.UTF8String&&_media->hasResource(relative.UTF8String))[available addObject:track];
        }
    }
    _availableMusicTracks=[available copy];
}

- (void)refreshAudioStatus {
    _musicStatusLabel.stringValue = [NSString stringWithUTF8String:_media->status().message.c_str()];
    _playPauseButton.title = _media->musicPlaying() ? @"⏸ 暂停" : @"▶ 播放";
    if (_movieSession) _movieSession->setAudioGain(_media->audioGain());
    _muteButton.title = _media->muted() ? @"🔇 取消静音" : @"🔊 静音";
    if(_mainMenuAudioButton){
        const BOOL playing=_media&&!_media->muted()&&_media->musicPlaying();
        _mainMenuAudioButton.title=playing?@"🔊 音乐: 开":@"🔇 音乐: 关";
    }
    if(_cityMusicButton)[self updateOriginalCityHUD];
}

- (void)playMusicTrack:(NSString*)relativePath {
    _currentMusicRelativePath=[relativePath copy];
    _media->selectMusic(relativePath.UTF8String ? relativePath.UTF8String : "");
    _cityMusicTrackSelected=YES;
}

- (void)playSFX:(NSString*)filename {
    const auto relative = [NSString stringWithFormat:@"Audio/Wavs/%@", filename];
    _media->playSfx(relative.UTF8String ? relative.UTF8String : "");
}

- (void)togglePlayPause:(id)sender {
    (void)sender;
    _media->toggleMusic();
}

- (void)toggleMute:(id)sender {
    (void)sender;
    _media->setVolume(_volumeSlider.doubleValue);
    _media->setMuted(!_media->muted());
    if (_movieSession) _movieSession->setAudioGain(_media->audioGain());
}

- (void)onVolumeChanged:(id)sender {
    (void)sender;
    _media->setVolume(_volumeSlider.doubleValue);
    if (_movieSession) _movieSession->setAudioGain(_media->audioGain());
}

// ----------------------------------------------------
// Tab 0: Main Menu View
// ----------------------------------------------------
- (void)setupMainMenuView {
    _mainMenuView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _mainMenuView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _mainMenuView.wantsLayer = YES;
    _mainMenuView.layer.backgroundColor = [NSColor colorWithSRGBRed:0.06 green:0.04 blue:0.025 alpha:1.0].CGColor;

    // Load original DATA/China_FE_MainMenu.jpg; fall back to self-authored TitleBackdrop.jpg.
    const auto decoded = _media->jpeg("DATA/China_FE_MainMenu.jpg");
    const BOOL usingOriginalArt = decoded.valid();
    _mainMenuImageView = [[NSImageView alloc] initWithFrame:_mainMenuView.bounds];
    if (usingOriginalArt) {
        presentPixels(_mainMenuImageView, decoded.width, decoded.height, decoded.pixelsBGRA);
        _mainMenuImageView.imageScaling = NSImageScaleAxesIndependently;
    } else {
        _mainMenuImageView.image = loadSelfAuthoredImage(@"TitleBackdrop.jpg");
        _mainMenuImageView.imageScaling = NSImageScaleProportionallyUpOrDown;
        _mainMenuImageView.imageAlignment = NSImageAlignCenter;
    }
    _mainMenuImage = _mainMenuImageView.image;
    _mainMenuImageView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [_mainMenuView addSubview:_mainMenuImageView];

    OriginalTitleMenuRack* menuOverlay=[[OriginalTitleMenuRack alloc] initWithFrame:_mainMenuView.bounds];
    menuOverlay.usesBackdropLayout = !usingOriginalArt;
    menuOverlay.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    menuOverlay.accessibilityIdentifier=@"original-title-menu-rack";
    [_mainMenuView addSubview:menuOverlay];
    NSArray* buttons=@[
        @[@"开始历史战役",@"onChooseOriginalCampaign:",@"original-campaign-picker"],
        @[@"读取游戏存档",@"onWorldOpen:",@"main-menu-load-save"],
        @[@"返回旧城续玩",@"onReturnSavedCity:",@"main-menu-return-city"],
        @[@"播放片头动画",@"onPlayIntroBink:",@"main-menu-intro-bink"],
        @[@"退出游戏",@"terminate:",@"native-home-quit"]];
    NSInteger slot=0;
    for(NSArray* item in buttons){
        NSButton* button=[[ImperialMenuButton alloc] initWithFrame:NSZeroRect];
        button.title=item[0];
        button.tag=slot==4?5:slot;
        button.target=self;
        button.action=NSSelectorFromString(item[1]);
        button.accessibilityIdentifier=item[2];
        [menuOverlay addSubview:button];
        ++slot;
    }
    [menuOverlay setNeedsLayout:YES];
    [menuOverlay layoutSubtreeIfNeeded];

    // Sibling floating audio toggle pill (kept outside menuOverlay so the rack stays 5 buttons).
    _mainMenuAudioButton=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(22,18,124,30)];
    _mainMenuAudioButton.title=(_media&&!_media->muted()&&_media->musicPlaying())?@"🔊 音乐: 开":@"🔇 音乐: 关";
    _mainMenuAudioButton.chromeFontSize=12.0;
    _mainMenuAudioButton.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
    _mainMenuAudioButton.target=self;
    _mainMenuAudioButton.action=@selector(onCityMusic:);
    _mainMenuAudioButton.accessibilityIdentifier=@"main-menu-audio-toggle";
    [_mainMenuView addSubview:_mainMenuAudioButton];
}

- (void)onChooseOriginalCampaign:(id)sender {
    (void)sender;
    if(!_campaignBrowserPanel){
        _campaignBrowserPanel=[[OriginalCampaignBrowserPanel alloc] initWithArt:[self cityPanelArt]];
        if(_media){
            const auto intro=_media->jpeg("DATA/China_FE_MissionIntroduction.jpg");
            if(intro.valid())_campaignBrowserPanel.briefingImage=imageFromPixels(intro.width,intro.height,intro.pixelsBGRA);
            _campaignStories=_media->text("EmperorMM.txt");
        }
        const auto art=_media?_media->jpeg("DATA/China_FE_CampaignSelection.jpg"):game_lab::DecodedImage{};
        if(art.valid())
            _campaignBrowserPanel.backgroundImage=imageFromPixels(art.width,art.height,art.pixelsBGRA);
        else
            _campaignBrowserPanel.backgroundImage=loadSelfAuthoredImage(@"TitleBackdrop.jpg");
        __weak EmperorAppDelegate* weakSelf=self;
        _campaignBrowserPanel.goalsForPackage=^NSArray<NSString*>*(const std::string& package){
            EmperorAppDelegate* owner=weakSelf;
            return owner?[owner campaignBriefingGoals:package]:nil;
        };
        // Only the final "到城市去" action arms the interactive tutorial.
        _campaignBrowserPanel.onStart=^(NSInteger row,NSInteger difficulty){
            EmperorAppDelegate* owner=weakSelf;
            if(!owner)return;
            [owner startCampaignRow:row difficulty:difficulty];
            if(owner->_window)[owner->_window makeKeyAndOrderFront:nil];
            if(!owner->_cityPlayback||!owner->_cityPlayback->prepared())return;
            [owner onCityPlay:nil];
            owner->_interactiveLessons=YES;[owner armCityLesson];
            if(!owner->_media||owner->_media->muted())return;
            NSString* track=[owner recommendedMusicTrackForCurrentContext];
            if(track.length&&![track isEqualToString:[owner currentMusicRelativePath]])
                [owner playMusicTrack:track];
            if(!owner->_media->musicPlaying())owner->_media->toggleMusic();
            [owner refreshAudioStatus];
        };
    }
    [self refreshCampaignBrowser];
    [_campaignBrowserPanel showOverWindow:_window];
}
// Chinese display names for the campaign packages shipped with the original
// game. Keys are the package basename without "Campaigns/" and ".pak"; the
// lookup never touches the load path, so `row.package` stays exact.
static NSString* CampaignDisplayTitleForPackage(const std::string& relativePath) {
    std::string name=relativePath;
    const std::string prefix="Campaigns/";
    if(name.rfind(prefix,0)==0)name=name.substr(prefix.size());
    const std::string suffix=".pak";
    if(name.size()>suffix.size()&&name.compare(name.size()-suffix.size(),suffix.size(),suffix)==0)
        name.resize(name.size()-suffix.size());
    static NSDictionary<NSString*,NSString*>* titles=nil;
    static dispatch_once_t once;
    dispatch_once(&once,^{
        titles=@{
            @"1 Xia Dynasty - Tutorials":@"夏朝 · 教学战役",
            @"2 Shang Dynasty":@"商朝",
            @"3 Zhou Dynasty":@"周朝",
            @"4 Qin Dynasty":@"秦朝",
            @"5 Han Dynasty":@"汉朝",
            @"6 Sui - Tang Dynasties":@"隋唐",
            @"7 Song - Jin  Dynasties":@"宋金",
            @"1 Eight Kingdoms":@"八国争雄",
            @"2 Warring States":@"战国七雄",
            @"3 Wall of 10000 Li":@"万里长城",
            @"4 Three Kingdoms":@"三国鼎立",
            @"5 Grand Canal":@"大运河",
            @"6 Magnificent Tang":@"盛唐气象",
            @"7 Five Dynasties":@"五代十国",
            @"8 Jin Great Wall":@"金朝长城",
            @"A Tale of Two Cities":@"双城记",
            @"Bronze Age":@"青铜时代",
            @"Chenghuang":@"城隍",
            @"Eight Elite Kingdoms":@"八大强国",
            @"Eight Prosperous Kingdoms":@"八大盛世",
            @"Hexi Corridor":@"河西走廊",
            @"Iron Age":@"铁器时代",
            @"Naval Trade":@"海上贸易",
            @"Securing the Silk Road":@"守护丝绸之路",
            @"Spring and Autumn":@"春秋",
            @"Steel Age":@"钢铁时代",
            @"Strength Against Oppression":@"反抗暴政",
            @"Supporting the Great Wall":@"支援长城",
            @"The Strongest Dynasty":@"最强王朝",
            @"The Usurper":@"篡位者"
        };
    });
    NSString* key=[NSString stringWithUTF8String:name.c_str()];
    if(!key)return @"";
    NSString* mapped=titles[key];
    if(mapped)return mapped;
    // The Jing emperor campaign keeps its personal name in the file name.
    if([key hasPrefix:@"X Emperor "])return @"晋武帝";
    return key;
}

- (void)refreshCampaignBrowser {
    if(!_campaignBrowserPanel)return;
    std::vector<game_lab::CampaignBrowserRow> rows;
    std::vector<std::string> seen;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
        if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
        seen.push_back(source.relativePath);
        game_lab::CampaignBrowserRow row;
        row.package=source.relativePath;
        // row.package stays the exact byte-identical .pak path for loading;
        // only the displayed row title is mapped to its Chinese campaign name.
        NSString* displayTitle=CampaignDisplayTitleForPackage(source.relativePath);
        row.title=displayTitle?displayTitle.UTF8String:"";
        row.menuName=row.title;
        const auto story=game_lab::campaignStory(row.package);
        if(story.intro){
            if(_panelStrings.empty())_panelStrings=_media->text("EmperorText.txt");
            if(story.historical&&_panelStrings.size()>993&&_panelStrings[987]=="教学战役 (夏朝)"&&
               _panelStrings[993]=="宋之繁华 (宋朝)")row.menuName=_panelStrings[987+story.illustration-2086];
            row.title=game_lab::campaignText(_campaignStories,story.intro,displayTitle).UTF8String;
            row.introduction=game_lab::campaignText(_campaignStories,story.intro+(story.historical?1:2)).UTF8String;
            row.missionLabel=game_lab::campaignText(_campaignStories,story.briefing,@"第 1 关").UTF8String;
            row.narrative=game_lab::campaignText(_campaignStories,story.briefing+(story.historical?1:2)).UTF8String;
        }else{
            row.missionLabel=row.title;
            row.introduction=row.narrative=game_lab::campaignCategoryBadgeForPackage(row.package).UTF8String;
        }
        rows.push_back(std::move(row));
    }
    [_campaignBrowserPanel applyCampaigns:rows];
}
- (void)startCampaignRow:(NSInteger)row difficulty:(NSInteger)difficulty {
    if(!_campaignBrowserPanel)return;
    // Re-enumerate here so a stale panel cannot load a changed package list.
    std::vector<game_lab::CampaignBrowserRow> rows;
    std::vector<std::string> seen;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
        if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
        seen.push_back(source.relativePath);
        game_lab::CampaignBrowserRow entry;entry.package=source.relativePath;rows.push_back(std::move(entry));
    }
    if(row<0||size_t(row)>=rows.size())return;
    const std::string package=rows[size_t(row)].package;
    _cityDifficulty=unsigned(std::clamp<NSInteger>(difficulty,0,4));
    // Show every source so the package's mission-zero entry is selectable.
    _originalMapFilter.stringValue=@"";
    [self onOriginalMapFilterChanged:nil];
    NSInteger selected=-1;
    for(size_t i=0;i<_originalMapVisibleSources.size();++i){
        const auto& source=_originalMapSources[_originalMapVisibleSources[i]];
        if(source.kind==game_lab::OriginalMapSourceKind::PakCity&&source.mission&&*source.mission==0&&
           source.relativePath==package){selected=NSInteger(i);break;}
    }
    if(selected<0){_cityPlaybackMessage="战役包已变化，请重新选择。";return;}
    [_originalMapPicker selectItemAtIndex:selected];
    [self onOriginalMapChanged:nil];
    [self showTab:7];
    if(![self prepareCityPlayback]){[self updateCityPlaybackStatusText];return;}
    [self renderCityPlaybackFrame];
}
- (void)gotoOriginalData:(id)sender {(void)sender;[self showTab:7];}
- (void)gotoMaps:(id)sender {
    (void)sender;
    [self showTab:1];
}
- (void)gotoSprites:(id)sender { (void)sender; [self showTab:2]; }
- (void)gotoMusic:(id)sender { (void)sender; [self showTab:3]; }
- (void)gotoTexts:(id)sender { (void)sender; [self showTab:4]; }
- (void)gotoMovies:(id)sender { (void)sender; [self showTab:5]; }
- (void)playBlessSFX:(id)sender { (void)sender; [self playSFX:@"H_ancestor_bless.wav"]; }
- (void)terminate:(id)sender { (void)sender; [NSApp terminate:nil]; }

// ----------------------------------------------------
// Tab 1: Self-authored City Building
// ----------------------------------------------------
- (void)setupMapView {
    _mapView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _mapView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    
    _mapFiles = @[
        @"Chang-an Han.map", @"Chang-an Sui.map", @"Chang-an Zhou.map",
        @"Anyang.map", @"Badaling.map", @"Badaling_S.map",
        @"Banpo.map", @"Baoji.map", @"Bo.map", @"Chengdu.map",
        @"ASSR-Baoji.map", @"ASSR-Jiayuguan.map", @"ASSR-Kashgar.map",
        @"ASSR-Liangzhou.map", @"ASSR-LopNor.map", @"ASSR-Loulan.map"
    ];
    
    if (_selfAuthoredLaunch) _mapFiles = @[];
    // Left: Table of maps (width 260)
    const CGFloat cityHeight = _mapView.bounds.size.height;
    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(16, 456, 260, cityHeight - 472)];
    scroll.autoresizingMask = NSViewHeightSizable;
    _mapTableView = [[NSTableView alloc] initWithFrame:scroll.bounds];
    NSTableColumn* col = [[NSTableColumn alloc] initWithIdentifier:@"MapName"];
    col.title = _selfAuthoredLaunch ? @"自写空白平原（无需原版资源）" : @"媒体目录地图 (.map)";
    col.width = 240;
    [_mapTableView addTableColumn:col];
    _mapTableView.delegate = self;
    _mapTableView.dataSource = self;
    scroll.documentView = _mapTableView;
    [_mapView addSubview:scroll];
    if (_selfAuthoredLaunch) {
        scroll.hidden=YES;
        NSTextField* firstPlay=[NSTextField wrappingLabelWithString:@"第一次玩：\n1. 选“聚落初成”，点击开始挑战\n2. 选民居，在空地建六户\n3. 点击 +1月，观察人口与目标\n4. 也可新建仓储城，自由营建\n5. 保存城邑，之后载入继续"];
        firstPlay.frame=scroll.frame;firstPlay.autoresizingMask=NSViewHeightSizable;
        firstPlay.maximumNumberOfLines=10;firstPlay.font=[NSFont systemFontOfSize:12];
        firstPlay.accessibilityIdentifier=@"first-play-guide";[_mapView addSubview:firstPlay];
    }
    
    _cityGoalLabel = [NSTextField wrappingLabelWithString:@"自写经营目标"];
    _cityGoalLabel.frame = NSMakeRect(16, 108, 260, 238);
    _cityGoalLabel.maximumNumberOfLines = 18;
    _cityGoalLabel.font = [NSFont systemFontOfSize:11];
    _cityGoalLabel.textColor = [NSColor colorWithCalibratedWhite:0.9 alpha:1.0];
    [_mapView addSubview:_cityGoalLabel];

    _cityScenarioPicker = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(16, 366, 164, 28) pullsDown:NO];
    for (const auto& definition : game_lab::selfAuthoredCityScenarios())
        [_cityScenarioPicker addItemWithTitle:[NSString stringWithUTF8String:definition.title.c_str()]];
    [_cityScenarioPicker addItemWithTitle:[NSString stringWithUTF8String:game_lab::selfAuthoredWarehouseTraining().title.c_str()]];
    [_mapView addSubview:_cityScenarioPicker];
    NSButton* startChallenge = [NSButton buttonWithTitle:@"开始挑战" target:self action:@selector(onStartCityScenario:)];
    startChallenge.frame = NSMakeRect(186, 366, 90, 28);
    startChallenge.toolTip = @"新建空城并开始所选挑战；新建空城按钮回到自由营建。";
    [_mapView addSubview:startChallenge];
    _cityScenarioLabel = [NSTextField wrappingLabelWithString:@"自由营建：可选择限期挑战"];
    _cityScenarioLabel.frame = NSMakeRect(16, 402, 260, 42);
    _cityScenarioLabel.maximumNumberOfLines = 3;
    _cityScenarioLabel.font = [NSFont systemFontOfSize:11 weight:NSFontWeightMedium];
    [_mapView addSubview:_cityScenarioLabel];

    // Right Top: City HUD Status (Width 730)
    _cityHUDLabel = [NSTextField wrappingLabelWithString:@"📅 城市模拟已就绪"];
    _cityHUDLabel.frame = NSMakeRect(286, cityHeight - 66, 722, 50);
    _cityHUDLabel.maximumNumberOfLines = 2;
    _cityHUDLabel.autoresizingMask = NSViewMinYMargin | NSViewWidthSizable;
    _cityHUDLabel.font = [NSFont boldSystemFontOfSize:13];
    _cityHUDLabel.textColor = [NSColor colorWithCalibratedRed:0.95 green:0.85 blue:0.4 alpha:1.0];
    [_mapView addSubview:_cityHUDLabel];
    
    // Speed Control Bar (Width 240)
    _speedControl = [NSSegmentedControl segmentedControlWithLabels:@[@"⏸ 暂停", @"▶ 1x", @"⏩ 2x", @"⏭ 3x", @"⏩+1月"]
                                                      trackingMode:NSSegmentSwitchTrackingSelectOne
                                                            target:self
                                                            action:@selector(onSpeedChanged:)];
    _speedControl.frame = NSMakeRect(286, cityHeight - 102, 240, 26);
    _speedControl.autoresizingMask = NSViewMinYMargin;
    _speedControl.selectedSegment = 1;
    [_mapView addSubview:_speedControl];

    // Building Tools Palette (Width 470)
    _buildToolControl = [NSSegmentedControl segmentedControlWithLabels:@[
        @"勘查", @"道路", @"民居", @"农庄", @"水井", @"宗庙", @"市肆", @"更楼", @"仓库", @"拆除"
    ]
                                                          trackingMode:NSSegmentSwitchTrackingSelectOne
                                                                target:self
                                                                action:@selector(onBuildToolChanged:)];
    _buildToolControl.frame = NSMakeRect(536, cityHeight - 102, 472, 26);
    _buildToolControl.autoresizingMask = NSViewMinYMargin | NSViewWidthSizable;
    NSArray<NSString*>* toolTips = @[@"勘查地块", @"道路：5贯", @"民居：15贯", @"农庄：40贯", @"水井：10贯", @"宗庙：50贯", @"市肆：30贯", @"更楼：20贯", @"仓库：60贯；须启用仓储规则", @"拆除：2贯"];
    for (NSInteger i = 0; i < _buildToolControl.segmentCount; ++i) {
        [_buildToolControl setToolTip:toolTips[static_cast<NSUInteger>(i)] forSegment:i];
    }
    _buildToolControl.selectedSegment = 0;
    [_mapView addSubview:_buildToolControl];

    // Leave room for the wrapped HUD; track the content height when macOS fits the window to the screen.
    _mapCanvasView = [[InteractiveMapView alloc] initWithFrame:NSMakeRect(360, 52, 532, cityHeight - 326)];
    _mapCanvasView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _mapCanvasView.imageScaling = NSImageScaleAxesIndependently;
    _mapCanvasView.wantsLayer = YES;
    _mapCanvasView.layer.borderColor = [NSColor colorWithCalibratedRed:0.6 green:0.5 blue:0.3 alpha:1.0].CGColor;
    _mapCanvasView.layer.borderWidth = 2;
    _mapCanvasView.layer.cornerRadius = 4;

    __weak EmperorAppDelegate* weakSelf = self;
    _mapCanvasView.onTileClicked = ^(int tileX, int tileY) {
        [weakSelf handleTileClickAtX:tileX y:tileY];
    };
    [_mapView addSubview:_mapCanvasView];
    _mapCanvasView.onViewportChanged=^{[weakSelf updateMapViewportControls];};
    _mapZoomOut=[NSButton buttonWithTitle:@"−" target:self action:@selector(onMapZoom:)];_mapZoomOut.tag=-1;
    _mapZoomIn=[NSButton buttonWithTitle:@"+" target:self action:@selector(onMapZoom:)];_mapZoomIn.tag=1;
    NSButton* full=[NSButton buttonWithTitle:@"全图" target:self action:@selector(onMapFull:)];
    NSArray<NSButton*>* zoomButtons=@[_mapZoomOut,_mapZoomIn,full];
    const CGFloat zx[]={286,326,366},zw[]={34,34,52};
    for(NSUInteger i=0;i<zoomButtons.count;++i){NSButton* b=zoomButtons[i];b.frame=NSMakeRect(zx[i],cityHeight-262,zw[i],26);b.autoresizingMask=NSViewMinYMargin;[_mapView addSubview:b];}
    NSArray<NSString*>* arrows=@[@"←",@"↑",@"↓",@"→"];
    for(NSUInteger i=0;i<4;++i){NSButton* b=[NSButton buttonWithTitle:arrows[i] target:self action:@selector(onMapPan:)];b.tag=i;b.frame=NSMakeRect(424+i*36,cityHeight-262,30,26);b.autoresizingMask=NSViewMinYMargin;[_mapView addSubview:b];}
    _mapPanToggle=[NSButton buttonWithTitle:@"拖动平移" target:self action:@selector(onMapDrag:)];_mapPanToggle.buttonType=NSButtonTypePushOnPushOff;
    _mapPanToggle.frame=NSMakeRect(574,cityHeight-262,88,26);_mapPanToggle.autoresizingMask=NSViewMinYMargin;
    _mapPanToggle.toolTip=@"开启后拖动地图移动视图，不建设；再次点击退出平移";[_mapView addSubview:_mapPanToggle];
    _mapViewportLabel=[NSTextField labelWithString:@""];
    _mapViewportLabel.frame=NSMakeRect(672,cityHeight-258,336,20);_mapViewportLabel.font=[NSFont systemFontOfSize:11];
    _mapViewportLabel.autoresizingMask=NSViewMinYMargin|NSViewWidthSizable;_mapViewportLabel.accessibilityIdentifier=@"map-viewport-summary";[_mapView addSubview:_mapViewportLabel];
    [_mapCanvasView initialViewport];


    // Status info label below controls
    _mapInfoLabel = [NSTextField wrappingLabelWithString:@""];
    _mapInfoLabel.maximumNumberOfLines = 2;
    _mapInfoLabel.frame = NSMakeRect(286, cityHeight - 148, 722, 40);
    _mapInfoLabel.autoresizingMask = NSViewMinYMargin | NSViewWidthSizable;
    _mapInfoLabel.font = [NSFont systemFontOfSize:12];
    _mapInfoLabel.textColor = [NSColor colorWithCalibratedWhite:0.8 alpha:1.0];
    [_mapView addSubview:_mapInfoLabel];

    _warehouseTransferBegin = [NSButton buttonWithTitle:@"搬到另一仓" target:self action:@selector(onBeginWarehouseTransfer:)];
    _warehouseTransferBegin.frame = NSMakeRect(286, cityHeight-186, 116, 26);
    _warehouseTransferBegin.autoresizingMask = NSViewMinYMargin;
    [_mapView addSubview:_warehouseTransferBegin];
    NSTextField* amountLabel = [NSTextField labelWithString:@"数量(担)"];
    amountLabel.frame=NSMakeRect(410,cityHeight-181,62,18);amountLabel.autoresizingMask=NSViewMinYMargin;[_mapView addSubview:amountLabel];
    _warehouseTransferAmount = [[NSTextField alloc] initWithFrame:NSMakeRect(478,cityHeight-186,68,26)];
    _warehouseTransferAmount.placeholderString=@"1–600";
    _warehouseTransferAmount.accessibilityIdentifier=@"warehouse-transfer-amount";
    _warehouseTransferAmount.autoresizingMask=NSViewMinYMargin;[_mapView addSubview:_warehouseTransferAmount];
    _warehouseTransferConfirm=[NSButton buttonWithTitle:@"搬粮" target:self action:@selector(onCommitWarehouseTransfer:)];
    _warehouseTransferCancel=[NSButton buttonWithTitle:@"取消搬粮" target:self action:@selector(onCancelWarehouseTransfer:)];
    _warehouseTransferConfirm.frame=NSMakeRect(554,cityHeight-186,64,26);
    _warehouseTransferCancel.frame=NSMakeRect(624,cityHeight-186,84,26);
    _warehouseTransferConfirm.autoresizingMask=NSViewMinYMargin;_warehouseTransferCancel.autoresizingMask=NSViewMinYMargin;
    [_mapView addSubview:_warehouseTransferConfirm];[_mapView addSubview:_warehouseTransferCancel];
    _warehouseTransferStatus=[NSTextField labelWithString:@"先勘查有粮官仓"];
    _warehouseTransferStatus.frame=NSMakeRect(714,cityHeight-182,294,20);
    _warehouseTransferStatus.font=[NSFont systemFontOfSize:11];
    _warehouseTransferStatus.autoresizingMask=NSViewMinYMargin|NSViewWidthSizable;[_mapView addSubview:_warehouseTransferStatus];

    _warehouseRouteLabel=[NSTextField wrappingLabelWithString:@"仓储城勘查农庄：黄线为可达道路，青框为官仓"];
    _warehouseRouteLabel.frame=NSMakeRect(286,cityHeight-226,722,34);
    _warehouseRouteLabel.maximumNumberOfLines=2;_warehouseRouteLabel.font=[NSFont systemFontOfSize:11];
    _warehouseRouteLabel.accessibilityIdentifier=@"warehouse-route-summary";
    _warehouseRouteLabel.autoresizingMask=NSViewMinYMargin|NSViewWidthSizable;
    [_mapView addSubview:_warehouseRouteLabel];

    // Bottom: Event Log / Status
    _cityEventLabel = [NSTextField wrappingLabelWithString:@"📜 帝都政务记录"];
    _cityEventLabel.frame = NSMakeRect(286, 12, 722, 34);
    _cityEventLabel.maximumNumberOfLines = 2;
    _cityEventLabel.autoresizingMask = NSViewWidthSizable;
    _cityEventLabel.font = [NSFont systemFontOfSize:12 weight:NSFontWeightMedium];
    _cityEventLabel.textColor = [NSColor colorWithCalibratedWhite:0.85 alpha:1.0];
    [_mapView addSubview:_cityEventLabel];

    _selectedCursorX = -1;
    _selectedCursorY = -1;
    _activeBuildTool = game_lab::BuildingType::None;
    NSButton* saveButton = [NSButton buttonWithTitle:@"保存城邑" target:self action:@selector(onSaveCity:)];
    NSButton* loadButton = [NSButton buttonWithTitle:@"载入城邑" target:self action:@selector(onLoadCity:)];
    NSButton* resetButton = [NSButton buttonWithTitle:@"新建空城" target:self action:@selector(onResetCity:)];
    saveButton.frame = NSMakeRect(16, 64, 82, 28);
    loadButton.frame = NSMakeRect(102, 64, 82, 28);
    resetButton.frame = NSMakeRect(188, 64, 82, 28);
    [_mapView addSubview:saveButton]; [_mapView addSubview:loadButton]; [_mapView addSubview:resetButton];
    NSTextField* saveLabel = [NSTextField labelWithString:@"城邑与挑战进度一起保存"];
    NSButton* warehouseCity = [NSButton buttonWithTitle:@"仓储新城" target:self action:@selector(onNewWarehouseCity:)];
    warehouseCity.frame = NSMakeRect(16, 34, 124, 26);
    warehouseCity.toolTip = @"明确新建仓储自由城：预置400/600担官仓，农庄须用四邻道路通仓。";
    NSButton* convert = [NSButton buttonWithTitle:@"启用仓储" target:self action:@selector(onEnableWarehouses:)];
    convert.frame = NSMakeRect(144, 34, 126, 26);
    convert.toolTip = @"v3自由城：先勘查空陆格，再花60贯新增仓库搬入全部旧粮（最多600）。活动挑战不可转换。";
    [_mapView addSubview:warehouseCity]; [_mapView addSubview:convert];
    saveLabel.frame = NSMakeRect(16, 6, 260, 22);
    [_mapView addSubview:saveLabel];
    [self updateCityHUD];
    [self renderCityGrid];
}

- (void)updateCityHUD {
    const auto& s = _citySim.stats();
    const bool warehouses = _citySim.ruleset() == game_lab::CityRuleset::RoadWarehouses;
    const auto rule = warehouses ? game_lab::CityHarvestRule::RoadWarehousesV1 :
        _citySim.ruleset() == game_lab::CityRuleset::StaffedServices ?
        game_lab::CityHarvestRule::StaffedServicesV1 : game_lab::CityHarvestRule::LaborLimitedIntegerV1;
    [_buildToolControl setEnabled:warehouses forSegment:8];
    [self updateWarehouseTransferControls];
    const auto goal = game_lab::evaluateCityGoals(game_lab::makeCityFeedbackSnapshot(_citySim, rule), _cityGoalConfig, _cityGoalMemory);
    _cityGoalMemory = goal.nextMemory;
    const bool training = _cityScenario.active() && game_lab::isCityWarehouseTrainingSpec(_cityScenario.checkpoint().spec);
    const auto challenge = training ? game_lab::observeCityWarehouseTraining(_cityScenario,_citySim,_cityScenarioReceipts) :
        _cityScenario.observe({s.year,s.month},goal,_cityScenarioReceipts);
    std::string challengeText = "自由营建：可选择限期挑战\n开始挑战会新建空城";
    if (challenge.active) {
        std::string title = "自定义挑战";
        for (const auto& definition : game_lab::selfAuthoredCityScenarios())
            if (definition.spec.id == _cityScenario.checkpoint().spec.id) title = definition.title;
        if (training) title = game_lab::selfAuthoredWarehouseTraining().title;
        challengeText = title + " · ";
        if (!challenge.ok) challengeText += challenge.message;
        else if (challenge.status == game_lab::CityScenarioStatus::Won) challengeText += "胜利：目标已按期达成\n可继续营建，或另开新挑战";
        else if (challenge.status == game_lab::CityScenarioStatus::Lost) challengeText += "失败：到期未达成\n可继续营建，或另开新挑战";
        else challengeText += "已过" + std::to_string(challenge.elapsedMonths) + "月 / 剩余" +
            std::to_string(challenge.remainingMonths) + "月\n暂停不计时，+1月计入期限";
    }
    _cityScenarioLabel.stringValue = [NSString stringWithUTF8String:challengeText.c_str()];
    const auto selected = _cityScenarioPicker.indexOfSelectedItem;
    if (selected >= 0 && selected < 3)
        _cityScenarioPicker.toolTip = [NSString stringWithUTF8String:game_lab::selfAuthoredCityScenarios()[size_t(selected)].instructions.c_str()];
    else if (selected == 3)
        _cityScenarioPicker.toolTip = [NSString stringWithUTF8String:game_lab::selfAuthoredWarehouseTraining().instructions.c_str()];
    std::string goalText = (warehouses ? "自写经营目标（仓储运输）\n" :
        _citySim.ruleset() == game_lab::CityRuleset::StaffedServices ?
        "自写经营目标（服务需工）\n" : "自写经营目标（旧存档服务规则）\n") + goal.status;
    if (goal.valid) {
        const char* labels[] = {"人口", "存粮", "国库", "人口月度收支"};
        for (size_t i = 0; i < goal.goals.size(); ++i) {
            const auto& item = goal.goals[i];
            goalText += "\n" + std::string(labels[i]) + ": " + std::to_string(item.current) + "/" + std::to_string(item.target);
            if (!item.met) goalText += "（差 " + std::to_string(item.remaining) + "）";
        }
        if (goal.nextMonth.known) {
            const auto& p = goal.nextMonth;
            goalText += "\n下月" + std::to_string(p.month) + (warehouses ? "月：入仓" : "月：新粮") + std::to_string(p.harvest) + " / 耗粮" + std::to_string(p.consumption) +
                        "\n余粮" + std::to_string(p.foodAfter) + " / 迁入" + std::to_string(p.incoming) +
                        "\n税" + std::to_string(p.tax) + " − 维护" + std::to_string(p.upkeep) + " = " + std::to_string(p.balance);
        }
        const game_lab::CityFeedbackIssue* primary = nullptr;
        auto priority = [](game_lab::CityFeedbackSeverity level) { return level == game_lab::CityFeedbackSeverity::Critical ? 3 : level == game_lab::CityFeedbackSeverity::Warning ? 2 : level == game_lab::CityFeedbackSeverity::Info ? 1 : 0; };
        std::string details = goal.rulesNote + "\n" + goal.progressText + "\n" + goal.previewText;
        for (const auto& issue : goal.issues) {
            if (priority(issue.severity) > 0) details += "\n" + issue.message;
            if (!primary || priority(issue.severity) > priority(primary->severity)) primary = &issue;
        }
        if (primary && priority(primary->severity) > 0) goalText += "\n" + primary->message;
        _cityGoalLabel.toolTip = [NSString stringWithUTF8String:details.c_str()];
    }
    if (training) {
        const auto guide = game_lab::evaluateCityWarehouseTraining(game_lab::makeCityWarehouseTrainingSnapshot(_citySim),_cityGoalConfig);
        std::string allHints;
        for (const auto& hint : guide.hints) allHints += hint.text + "\n";
        if (!guide.hints.empty()) goalText += "\n" + guide.hints.front().text;
        _cityGoalLabel.toolTip = [_cityGoalLabel.toolTip stringByAppendingFormat:@"\n%@",[NSString stringWithUTF8String:allHints.c_str()]];
    }
    _cityGoalLabel.stringValue = [NSString stringWithUTF8String:goalText.c_str()];
    NSString* yearStr = s.year < 0 ? [NSString stringWithFormat:@"公元前 %lld 年", -static_cast<long long>(s.year)] : [NSString stringWithFormat:@"公元 %d 年", s.year];
    _cityHUDLabel.stringValue = [NSString stringWithFormat:@"📅 %@ %d月 [%@]  |  💰 国库: %d贯  |  👥 户籍: %d人 (容积: %d)  |  🛠 就业: %d%% (%d/%d工)  |  🌾 存粮: %d担  |  🕊 繁荣: %d%%",
                                 yearStr, s.month, [NSString stringWithUTF8String:s.rankTitle.c_str()], s.treasury, s.population, s.housingCapacity, s.employmentPercent, s.availableWorkers, s.neededWorkers, s.foodSupply, s.favor];
    if (warehouses) {
        const auto current = _citySim.logisticsOverview(); const auto& last = _citySim.lastLogisticsMonth();
        std::string text = "官仓" + std::to_string(current.warehouses) + "座 · 存粮" + std::to_string(current.stored) +
            "/" + std::to_string(current.capacity) + "担 · 农庄通仓" + std::to_string(current.connectedFarms) +
            "/" + std::to_string(current.connectedFarms+current.disconnectedFarms) + "；四邻道路连接，斜角不算";
        if (last.valid) text += "\n上月生产" + std::to_string(last.produced) + " / 入仓" + std::to_string(last.delivered) +
            " / 断路损耗" + std::to_string(last.noRouteDiscard) + " / 满仓损耗" + std::to_string(last.fullDiscard) +
            " / 耗粮" + std::to_string(last.consumed) + "担";
        else text += "\n先建住宅增加工人；勘查仓库位置，用连续四邻道路接到农庄";
        _mapInfoLabel.stringValue = [NSString stringWithUTF8String:text.c_str()];
    }
    if (!_citySim.events().empty()) {
        _cityEventLabel.stringValue = [NSString stringWithFormat:@"📜 帝都政务记录: %@", [NSString stringWithUTF8String:_citySim.events().back().c_str()]];
    }
}

- (void)updateWarehouseTransferControls {
    const bool warehouseCity=_citySim.ruleset()==game_lab::CityRuleset::RoadWarehouses;
    const bool source=warehouseCity && _selectedCursorX>=0 && _selectedCursorY>=0 &&
        _citySim.buildingAt(_selectedCursorX,_selectedCursorY)==game_lab::BuildingType::Warehouse &&
        _citySim.warehouseStockAt(_selectedCursorX,_selectedCursorY)>0;
    _warehouseTransferBegin.enabled=source && !_warehouseTransfer.active();
    _warehouseTransferAmount.enabled=_warehouseTransfer.ready();
    _warehouseTransferConfirm.enabled=_warehouseTransfer.ready() && _warehouseTransfer.maximum(_citySim)>0;
    _warehouseTransferCancel.enabled=_warehouseTransfer.active();
    if (_warehouseTransfer.ready())
        _warehouseTransferStatus.stringValue=[NSString stringWithFormat:@"(%u,%u)→(%u,%u)，最多%d担",_warehouseTransfer.sourceX(),_warehouseTransfer.sourceY(),_warehouseTransfer.targetX(),_warehouseTransfer.targetY(),_warehouseTransfer.maximum(_citySim)];
    else _warehouseTransferStatus.stringValue=_warehouseTransfer.active()?@"请选择另一座官仓":(warehouseCity?@"先勘查有粮官仓":@"搬粮须使用仓储城");
}
- (void)onBeginWarehouseTransfer:(id)sender {
    (void)sender;std::string message;
    if (_selectedCursorX<0 || _selectedCursorY<0) message="请先勘查一座有粮的官仓";
    else _warehouseTransfer.begin(_citySim,_selectedCursorX,_selectedCursorY,message);
    _warehouseTransferAmount.stringValue=@"";[self updateWarehouseTransferControls];
    _cityEventLabel.stringValue=[NSString stringWithUTF8String:message.c_str()];
}
- (void)onCancelWarehouseTransfer:(id)sender {
    (void)sender;_warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    [self updateWarehouseTransferControls];_cityEventLabel.stringValue=@"已取消搬粮，库存与城市保持";
}
- (void)onCommitWarehouseTransfer:(id)sender {
    (void)sender;std::string message;
    NSString* input=[_warehouseTransferAmount.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    const bool moved=_warehouseTransfer.commit(_citySim,input.UTF8String?input.UTF8String:"",message);
    if(moved) {[self updateCityHUD];[self renderCityGrid];_warehouseTransferAmount.stringValue=@"";}
    [self updateWarehouseTransferControls];_cityEventLabel.stringValue=[NSString stringWithUTF8String:message.c_str()];
}
- (void)updateMapViewportControls {
    const auto& v=[_mapCanvasView viewport];
    _mapViewportLabel.stringValue=[NSString stringWithUTF8String:v.summary().c_str()];
    _mapPanToggle.state=_mapCanvasView.panMode?NSControlStateValueOn:NSControlStateValueOff;
    _mapZoomIn.enabled=v.zoom()<8;_mapZoomOut.enabled=v.zoom()>1;
}
- (void)onMapZoom:(NSButton*)sender {
    const auto& v=[_mapCanvasView viewport];double x=v.left()+v.span()/2,y=v.top()+v.span()/2;
    if(_selectedCursorX>=v.left()&&_selectedCursorX<v.left()+v.span()&&_selectedCursorY>=v.top()&&_selectedCursorY<v.top()+v.span())
        {x=_selectedCursorX+.5;y=_selectedCursorY+.5;}
    [_mapCanvasView zoomBy:sender.tag>0?2:.5 anchorX:x anchorY:y];
}
- (void)onMapPan:(NSButton*)sender {
    const double step=[_mapCanvasView viewport].span()/4;
    [_mapCanvasView panX:sender.tag==0?-step:sender.tag==3?step:0 y:sender.tag==1?-step:sender.tag==2?step:0];
}
- (void)onMapFull:(id)sender {(void)sender;[_mapCanvasView fullViewport];}
- (void)onMapDrag:(NSButton*)sender {_mapCanvasView.panMode=sender.state==NSControlStateValueOn;}
- (void)renderCityGrid {
    game_lab::CityFarmWarehouseRoute route;
    if(_activeBuildTool==game_lab::BuildingType::None && !_warehouseTransfer.active() &&
       _selectedCursorX>=0 && _selectedCursorY>=0)
        route=_citySim.farmWarehouseRoute(_selectedCursorX,_selectedCursorY);
    [_mapCanvasView setWarehouseRoute:route];
    _warehouseRouteLabel.stringValue=[NSString stringWithUTF8String:game_lab::describeCityFarmWarehouseRoute(route).c_str()];
    const auto pixels = _citySim.renderGridPixels(_selectedCursorX, _selectedCursorY);
    if (!presentPixels(_mapCanvasView, 128, 128, pixels)) {
        _mapCanvasView.image = nil;
        _mapInfoLabel.stringValue = @"地图画面转换或呈现失败";
    }
}

- (void)onSimulationStep:(NSTimer*)timer {
    (void)timer;
    const int oldMonth = _citySim.stats().month;
    _citySim.tick();
    if (_citySim.stats().month != oldMonth) {
        [self updateCityHUD];
        [self renderCityGrid];
    }
}

- (void)onSpeedChanged:(NSSegmentedControl*)sender {
    NSInteger seg = sender.selectedSegment;
    if (seg == 4) {
        _citySim.advanceMonth();
        [self updateCityHUD];
        [self renderCityGrid];
        sender.selectedSegment = _citySim.stats().speed;
    } else {
        _citySim.setSpeed((int)seg);
        [self updateCityHUD];
    }
}

- (void)onBuildToolChanged:(NSSegmentedControl*)sender {
    _mapCanvasView.panMode=NO;
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    switch (sender.selectedSegment) {
        case 0: _activeBuildTool = game_lab::BuildingType::None; break;
        case 1: _activeBuildTool = game_lab::BuildingType::Road; break;
        case 2: _activeBuildTool = game_lab::BuildingType::House; break;
        case 3: _activeBuildTool = game_lab::BuildingType::Farm; break;
        case 4: _activeBuildTool = game_lab::BuildingType::Well; break;
        case 5: _activeBuildTool = game_lab::BuildingType::Temple; break;
        case 6: _activeBuildTool = game_lab::BuildingType::Market; break;
        case 7: _activeBuildTool = game_lab::BuildingType::Watchtower; break;
        case 8: _activeBuildTool = game_lab::BuildingType::Warehouse; break;
        case 9: _activeBuildTool = static_cast<game_lab::BuildingType>(99); break; // Demolish
        default: _activeBuildTool = game_lab::BuildingType::None; break;
    }
    [self updateWarehouseTransferControls];[self renderCityGrid];
}

- (void)handleTileClickAtX:(int)x y:(int)y {
    _selectedCursorX = x;
    _selectedCursorY = y;

    if (_warehouseTransfer.active()) {
        std::string message;
        if(_warehouseTransfer.choose(_citySim,x,y,message))
            _warehouseTransferAmount.stringValue=[NSString stringWithFormat:@"%d",_warehouseTransfer.maximum(_citySim)];
        [self updateWarehouseTransferControls];
        _cityEventLabel.stringValue=[NSString stringWithUTF8String:message.c_str()];
    } else if (_activeBuildTool == game_lab::BuildingType::None) {
        const std::string info = _citySim.inspectTile(x, y);
        _cityEventLabel.stringValue = [NSString stringWithUTF8String:info.c_str()];
        [self updateWarehouseTransferControls];
    } else {
        std::string msg;
        if (static_cast<int>(_activeBuildTool) == 99) {
            if (_citySim.demolish(x, y, msg)) {
                [self playSFX:@"Fire.wav"];
            }
        } else {
            if (_citySim.build(x, y, _activeBuildTool, msg)) {
                if (_activeBuildTool == game_lab::BuildingType::Temple) {
                    [self playSFX:@"H_ancestor_bless.wav"];
                } else if (_activeBuildTool == game_lab::BuildingType::Well) {
                    [self playSFX:@"D_flood.wav"];
                } else {
                    [self playSFX:@"Halberd_attack.wav"];
                }
            }
        }
        [self updateCityHUD];
        _cityEventLabel.stringValue = [NSString stringWithFormat:@"📜 帝都政务记录: %@", [NSString stringWithUTF8String:msg.c_str()]];
    }
    [self renderCityGrid];
}

- (void)onResetCity:(id)sender {
    (void)sender;
    _citySim.reset(game_lab::CityRuleset::StaffedServices);
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    _cityScenario.disable();
    _cityGoalConfig = {};
    _cityGoalMemory = {};
    _selectedCursorX = _selectedCursorY = -1; [_mapCanvasView initialViewport];
    _activeBuildTool = game_lab::BuildingType::None;
    _buildToolControl.selectedSegment = 0;
    _speedControl.selectedSegment = _citySim.stats().speed;
    [self updateCityHUD]; [self renderCityGrid];
    _mapInfoLabel.stringValue = @"自写空城 · 服务需工 · 自由营建";
}

- (void)onNewWarehouseCity:(id)sender {
    (void)sender;
    _citySim.reset(game_lab::CityRuleset::RoadWarehouses); _citySim.setSpeed(0);
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    _cityScenario.disable(); _cityGoalConfig = {}; _cityGoalMemory = {};
    _selectedCursorX = _selectedCursorY = -1; [_mapCanvasView initialViewport]; _activeBuildTool = game_lab::BuildingType::None;
    _buildToolControl.selectedSegment = 0; _speedControl.selectedSegment = 0;
    [self updateCityHUD]; [self renderCityGrid];
}
- (void)onEnableWarehouses:(id)sender {
    (void)sender;
    if (_cityScenario.active()) { _cityEventLabel.stringValue = @"挑战保留原规则；请另建仓储自由城。"; return; }
    const uint32_t x = _selectedCursorX >= 0 ? uint32_t(_selectedCursorX) : game_lab::CityWarehouseRules::initialX;
    const uint32_t y = _selectedCursorY >= 0 ? uint32_t(_selectedCursorY) : game_lab::CityWarehouseRules::initialY;
    std::string message;
    if (!_citySim.migrateToRoadWarehouses(x,y,message)) {
        _cityEventLabel.stringValue = [NSString stringWithUTF8String:message.c_str()]; return;
    }
    _cityGoalMemory = {}; [self updateCityHUD]; [self renderCityGrid];
    _cityEventLabel.stringValue = [NSString stringWithUTF8String:message.c_str()];
}

- (void)onStartCityScenario:(id)sender {
    (void)sender;
    const auto index = _cityScenarioPicker.indexOfSelectedItem;
    if (index < 0 || index >= 4) return;
    NSError* directoryError = nil;
    NSURL* support = [[NSFileManager defaultManager] URLForDirectory:NSApplicationSupportDirectory
        inDomain:NSUserDomainMask appropriateForURL:nil create:YES error:&directoryError];
    NSURL* profile = [support URLByAppendingPathComponent:@"EmperorNativeMedia" isDirectory:YES];
    if (!profile || ![[NSFileManager defaultManager] createDirectoryAtURL:profile withIntermediateDirectories:YES attributes:nil error:&directoryError]) {
        _cityEventLabel.stringValue = @"无法创建本 App 挑战记录目录；现有城市保持。"; return;
    }
    const char* path = [profile URLByAppendingPathComponent:@"RunCounter.ecr"].fileSystemRepresentation;
    std::string error; uint64_t runId = 0;
    if (!path || !game_lab::allocateCityRunId(path,
        game_lab::assignedCityRunFloor(_cityScenario,_cityScenarioReceipts),runId,error)) {
        _cityEventLabel.stringValue = [NSString stringWithUTF8String:error.c_str()]; return;
    }
    const bool training = index == 3;
    game_lab::CitySimulation candidate(training ? game_lab::CityRuleset::RoadWarehouses : game_lab::CityRuleset::StaffedServices);
    candidate.setSpeed(0);
    game_lab::CityScenarioSession challenge;
    const auto& definition = training ? game_lab::selfAuthoredWarehouseTraining() : game_lab::selfAuthoredCityScenarios()[size_t(index)];
    const auto begun = training ? game_lab::beginCityWarehouseTraining(challenge,candidate,runId,_cityScenarioReceipts) :
        challenge.begin(definition.spec,runId,{candidate.stats().year,candidate.stats().month},_cityScenarioReceipts);
    if (!begun.ok) { _cityEventLabel.stringValue = [NSString stringWithUTF8String:begun.message.c_str()]; return; }
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    _citySim = std::move(candidate); _cityScenario = std::move(challenge);
    _cityGoalConfig = definition.spec.goals; _cityGoalMemory = {};
    _selectedCursorX = _selectedCursorY = -1; [_mapCanvasView initialViewport]; _activeBuildTool = game_lab::BuildingType::None;
    _buildToolControl.selectedSegment = 0; _speedControl.selectedSegment = 0;
    [self updateCityHUD]; [self renderCityGrid];
    _mapInfoLabel.stringValue = [NSString stringWithUTF8String:definition.instructions.c_str()];
}

- (void)onSaveCity:(id)sender {
    (void)sender;
    NSSavePanel* panel = [NSSavePanel savePanel];
    panel.nameFieldStringValue = @"city.emp";
    panel.message = @"保存自写城邑及当前挑战进度。";
    if ([panel runModal] != NSModalResponseOK) return;
    std::string error;
    const char* path = panel.URL.fileSystemRepresentation;
    [self updateCityHUD];
    const bool saved = game_lab::saveCityGameState(_citySim,_cityScenario,_cityScenarioReceipts,path ? path : "",error);
    _cityEventLabel.stringValue = saved ? @"城邑已保存" :
        [NSString stringWithUTF8String:error.c_str()];
}

- (void)onLoadCity:(id)sender {
    (void)sender;
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES; panel.canChooseDirectories = NO; panel.allowsMultipleSelection = NO;
    panel.message = @"选择自写城邑或挑战存档。";
    if ([panel runModal] != NSModalResponseOK) return;
    std::string error;
    const char* path = panel.URL.fileSystemRepresentation;
    if (!game_lab::loadCityGameState(_citySim,_cityScenario,_cityScenarioReceipts,path ? path : "",error)) {
        _cityEventLabel.stringValue = [NSString stringWithUTF8String:error.c_str()];
        return;
    }
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    _cityGoalConfig = _cityScenario.active() ? _cityScenario.checkpoint().spec.goals : game_lab::CityGoalConfig{};
    _cityGoalMemory = {};
    _selectedCursorX = _selectedCursorY = -1; [_mapCanvasView initialViewport];
    _activeBuildTool = game_lab::BuildingType::None;
    _buildToolControl.selectedSegment = 0;
    _speedControl.selectedSegment = _citySim.stats().speed;
    [self updateCityHUD]; [self renderCityGrid];
    if (_citySim.ruleset() != game_lab::CityRuleset::RoadWarehouses)
        _mapInfoLabel.stringValue = @"已载入自写城邑存档";
}

- (void)loadAndRenderMap:(NSString*)filename {
    _mapCanvasView.image = nil;
    _selectedCursorX = -1;
    _selectedCursorY = -1;
    [_mapCanvasView initialViewport];
    if (!filename || !filename.UTF8String) {
        [self updateCityHUD];
        [self renderCityGrid];
        _mapInfoLabel.stringValue = @"未指定地图文件";
        _cityEventLabel.stringValue = @"📜 地图载入失败：未指定文件。";
        return;
    }
    const auto relative = [NSString stringWithFormat:@"Cities/%@", filename];
    const auto cityMap = _media->cityMap(relative.UTF8String);
    if (!cityMap.valid()) {
        [self updateCityHUD];
        [self renderCityGrid];
        _mapInfoLabel.stringValue = [NSString stringWithFormat:@"无法载入地图: %@", filename];
        _cityEventLabel.stringValue = [NSString stringWithFormat:@"📜 地图载入失败: %@", filename];
        return;
    }
    
    auto freshCity = game_lab::CitySimulation(game_lab::CityRuleset::StaffedServices);
    if (!freshCity.loadFromMap(cityMap)) {
        _cityEventLabel.stringValue = @"地图无效，现有城市保持。";
        return;
    }
    _citySim = std::move(freshCity);
    _warehouseTransfer.cancel();_warehouseTransferAmount.stringValue=@"";
    _cityScenario.disable();
    _cityGoalConfig = {};
    _cityGoalMemory = {};
    _mapInfoLabel.stringValue = [NSString stringWithFormat:@"地图: %@ · 128×128 地块已载入 · ⚠️ 自写城市营建", filename];
    [self updateCityHUD];
    [self renderCityGrid];
}


// ----------------------------------------------------
// Tab 2: Sprites & 555 Textures View
// ----------------------------------------------------
- (void)setupSpriteView {
    _spriteView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _spriteView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    
    NSTextField* title = [NSTextField labelWithString:@"图素与贴图浏览器 (SG3 / 555)"];
    title.frame = NSMakeRect(20, _spriteView.bounds.size.height - 38, 900, 26);
    title.font = [NSFont boldSystemFontOfSize:18];
    [_spriteView addSubview:title];
    
    _spritePackagePopup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(20, _spriteView.bounds.size.height - 80, 520, 30) pullsDown:NO];
    _sg3Packages = _media->sg3Packages();
    for (const auto& relative : _sg3Packages)
        [_spritePackagePopup addItemWithTitle:[NSString stringWithUTF8String:std::filesystem::path(relative).filename().string().c_str()]];
    if (_sg3Packages.empty()) [_spritePackagePopup addItemWithTitle:@"目录内没有 SG3；请用 --data-root 指定 GameData"];
    // Start with an existing internal companion. Missing archives remain listed
    // and show an explicit failure when selected, without keeping an old image.
    for (size_t i = 0; i < _sg3Packages.size(); ++i) {
        auto path = std::filesystem::path(_sg3Packages[i]); path.replace_extension(".555");
        if (!_media->resourcePath(path.generic_string()).empty()) {
            [_spritePackagePopup selectItemAtIndex:static_cast<NSInteger>(i)]; break;
        }
    }
    _spritePackagePopup.accessibilityIdentifier = @"sg3-package";
    title.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    _spritePackagePopup.autoresizingMask = NSViewMinYMargin | NSViewWidthSizable;
    _spritePackagePopup.target = self;
    _spritePackagePopup.action = @selector(onSpritePackageChanged:);
    [_spriteView addSubview:_spritePackagePopup];
    
    _spriteSlider = [[NSSlider alloc] initWithFrame:NSMakeRect(560, _spriteView.bounds.size.height - 74, 420, 24)];
    _spriteSlider.accessibilityIdentifier = @"sg3-image-index";
    _spriteSlider.minValue = 0;
    _spriteSlider.maxValue = 100;
    _spriteSlider.autoresizingMask = NSViewMinYMargin;
    _spriteSlider.target = self;
    _spriteSlider.action = @selector(onSpriteSliderChanged:);
    [_spriteView addSubview:_spriteSlider];
    
    NSTextField* idLabel=[NSTextField labelWithString:@"物理 ID（1起）"];
    idLabel.frame=NSMakeRect(20,_spriteView.bounds.size.height-114,130,24);idLabel.autoresizingMask=NSViewMinYMargin;[_spriteView addSubview:idLabel];
    _spriteIdField=[[NSTextField alloc] initWithFrame:NSMakeRect(156,_spriteView.bounds.size.height-114,90,24)];
    _spriteIdField.target=self;_spriteIdField.action=@selector(onSpriteIdChanged:);_spriteIdField.autoresizingMask=NSViewMinYMargin;
    _spriteIdField.accessibilityIdentifier=@"sg3-image-id";[_spriteView addSubview:_spriteIdField];
    _spriteIdApply=[NSButton buttonWithTitle:@"显示" target:self action:@selector(onSpriteIdChanged:)];
    _spriteIdApply.frame=NSMakeRect(258,_spriteView.bounds.size.height-116,80,28);_spriteIdApply.autoresizingMask=NSViewMinYMargin;
    _spriteIdApply.accessibilityIdentifier=@"sg3-id-apply";[_spriteView addSubview:_spriteIdApply];
    _spriteBaseCanvas=[NSButton checkboxWithTitle:@"单格基底居中对照（1逻辑像素=1点）" target:self action:@selector(onSpriteSliderChanged:)];
    _spriteBaseCanvas.frame=NSMakeRect(360,_spriteView.bounds.size.height-114,620,24);_spriteBaseCanvas.autoresizingMask=NSViewMinYMargin;
    _spriteBaseCanvas.accessibilityIdentifier=@"sg3-base-canvas";[_spriteView addSubview:_spriteBaseCanvas];

    NSTextField* sequenceLabel=[NSTextField labelWithString:@"明确帧ID列表"];
    sequenceLabel.frame=NSMakeRect(20,_spriteView.bounds.size.height-150,130,24);sequenceLabel.autoresizingMask=NSViewMinYMargin;[_spriteView addSubview:sequenceLabel];
    _spriteSequenceIds=[[NSTextField alloc] initWithFrame:NSMakeRect(156,_spriteView.bounds.size.height-150,640,24)];
    _spriteSequenceIds.placeholderString=@"物理ID，用逗号分隔；不自动推断帧链";_spriteSequenceIds.accessibilityIdentifier=@"sg3-sequence-ids";
    _spriteSequenceIds.autoresizingMask=NSViewMinYMargin;_spriteSequenceIds.target=self;_spriteSequenceIds.action=@selector(onSpriteSequenceApply:);[_spriteView addSubview:_spriteSequenceIds];
    _spriteSequenceApply=[NSButton buttonWithTitle:@"应用帧列表" target:self action:@selector(onSpriteSequenceApply:)];
    _spriteSequenceApply.frame=NSMakeRect(810,_spriteView.bounds.size.height-152,160,28);_spriteSequenceApply.autoresizingMask=NSViewMinYMargin;_spriteSequenceApply.accessibilityIdentifier=@"sg3-sequence-apply";[_spriteView addSubview:_spriteSequenceApply];
    _spriteSequencePrevious=[NSButton buttonWithTitle:@"上一帧" target:self action:@selector(onSpriteSequenceStep:)];
    _spriteSequenceNext=[NSButton buttonWithTitle:@"下一帧" target:self action:@selector(onSpriteSequenceStep:)];
    _spriteSequencePlay=[NSButton buttonWithTitle:@"播放" target:self action:@selector(onSpriteSequencePlay:)];
    NSArray* sequenceButtons=@[_spriteSequencePrevious,_spriteSequenceNext,_spriteSequencePlay];
    NSArray* sequenceNames=@[@"sg3-sequence-previous",@"sg3-sequence-next",@"sg3-sequence-play"];
    for(NSUInteger i=0;i<sequenceButtons.count;++i){NSButton* b=sequenceButtons[i];b.frame=NSMakeRect(20+100*i,_spriteView.bounds.size.height-188,90,28);b.autoresizingMask=NSViewMinYMargin;b.accessibilityIdentifier=sequenceNames[i];[_spriteView addSubview:b];}
    NSTextField* rateLabel=[NSTextField labelWithString:@"展示 FPS"];
    rateLabel.frame=NSMakeRect(324,_spriteView.bounds.size.height-186,80,24);rateLabel.autoresizingMask=NSViewMinYMargin;[_spriteView addSubview:rateLabel];
    _spriteSequenceRate=[[NSTextField alloc] initWithFrame:NSMakeRect(410,_spriteView.bounds.size.height-186,60,24)];
    _spriteSequenceRate.stringValue=@"8";_spriteSequenceRate.accessibilityIdentifier=@"sg3-sequence-rate";_spriteSequenceRate.autoresizingMask=NSViewMinYMargin;_spriteSequenceRate.target=self;_spriteSequenceRate.action=@selector(onSpriteSequenceRateChanged:);[_spriteView addSubview:_spriteSequenceRate];
    _spriteSequenceAlign=[NSButton checkboxWithTitle:@"减去原始X/Y偏移对齐（预览约定）" target:self action:@selector(onSpriteSequenceApply:)];
    _spriteSequenceAlign.frame=NSMakeRect(490,_spriteView.bounds.size.height-186,490,24);_spriteSequenceAlign.state=NSControlStateValueOn;_spriteSequenceAlign.autoresizingMask=NSViewMinYMargin;_spriteSequenceAlign.accessibilityIdentifier=@"sg3-sequence-align";[_spriteView addSubview:_spriteSequenceAlign];

    _spriteInfoLabel = [NSTextField labelWithString:@"图素信息: 请选择图素包"];
    _spriteInfoLabel.frame = NSMakeRect(20, _spriteView.bounds.size.height - 280, 984, 84);
    _spriteInfoLabel.autoresizingMask = NSViewMinYMargin | NSViewWidthSizable;
    _spriteInfoLabel.maximumNumberOfLines = 4;
    _spriteInfoLabel.accessibilityIdentifier = @"sg3-image-info";
    [_spriteView addSubview:_spriteInfoLabel];
    
    _spriteImageView = [[EmperorPixelImageView alloc] initWithFrame:NSMakeRect(20, 20, 984, _spriteView.bounds.size.height - 314)];
    _spriteImageView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _spriteImageView.accessibilityIdentifier = @"sg3-native-image";
    _spriteImageView.imageScaling = NSImageScaleProportionallyUpOrDown;
    _spriteImageView.wantsLayer = YES;
    _spriteImageView.layer.borderColor = [NSColor darkGrayColor].CGColor;
    _spriteImageView.layer.borderWidth = 1;
    [_spriteView addSubview:_spriteImageView];
    
    [self onSpritePackageChanged:nil];
}

- (void)onSpritePackageChanged:(id)sender {
    (void)sender;
    [self stopSpriteSequence];_spriteSequence={};_spriteSequenceIds.stringValue=@"";
    _spriteSequencePrevious.enabled=NO;_spriteSequenceNext.enabled=NO;_spriteSequencePlay.enabled=NO;
    NSInteger sel = _spritePackagePopup.indexOfSelectedItem;
    _spriteStaticIndex.reset();_spriteStaticPixels={};_spriteExplicitSelection=NO;_originalManualAdopt.enabled=NO;
    _currentSG3 = {};
    _current555Path.clear();
    _spriteImageView.image = nil;
    _spriteSlider.enabled = NO;
    _spriteIdField.enabled=NO;_spriteIdApply.enabled=NO;_spriteBaseCanvas.enabled=NO;
    _spriteImageView.accessibilityLabel=@"没有显示SG3图像";
    _spriteInfoLabel.stringValue = @"资源不可读取或图素布局不受支持";
    if (sel < 0 || static_cast<size_t>(sel) >= _sg3Packages.size()) return;
    const auto& relative = _sg3Packages[static_cast<size_t>(sel)];
    auto companion = std::filesystem::path(relative); companion.replace_extension(".555");
    _current555Path = companion.generic_string();
    _currentSG3 = _media->sg3(relative);
    _spriteSlider.hidden = NO;
    if (!_currentSG3.sprites.empty()) {
        _spriteSlider.enabled = YES;
        _spriteIdField.enabled=YES;_spriteIdApply.enabled=YES;
        _spriteSlider.maxValue = _currentSG3.sprites.size() - 1;
        _spriteSlider.doubleValue = 0;
        [self renderSpriteAtIndex:0];
    } else _spriteInfoLabel.stringValue = @"SG3 索引无效或不受支持；未显示旧图像";

}

- (void)onSpriteSliderChanged:(id)sender {
    (void)sender;_spriteExplicitSelection=YES;[self stopSpriteSequence];_spriteSequence={};
    _spriteSequencePrevious.enabled=NO;_spriteSequenceNext.enabled=NO;_spriteSequencePlay.enabled=NO;
    size_t idx = static_cast<size_t>(_spriteSlider.doubleValue);
    [self renderSpriteAtIndex:idx];
}

- (void)onSpriteIdChanged:(id)sender {
    (void)sender;_spriteExplicitSelection=YES;[self stopSpriteSequence];_spriteSequence={};
    _spriteSequencePrevious.enabled=NO;_spriteSequenceNext.enabled=NO;_spriteSequencePlay.enabled=NO;
    NSString* text=[_spriteIdField.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    const char* raw=text.UTF8String;char* end=nullptr;const auto id=raw?std::strtoull(raw,&end,10):0;
    if(!raw||!*raw||!end||end==raw||*end!='\0'||!id||id>_currentSG3.sprites.size()) {
        _spriteStaticIndex.reset();_spriteStaticPixels={};_originalManualAdopt.enabled=NO;
        _spriteImageView.image=nil;_spriteImageView.accessibilityLabel=@"没有显示SG3图像";
        _spriteInfoLabel.stringValue=@"物理ID须在当前包使用中范围内；旧图像已清空";return;
    }
    _spriteSlider.doubleValue=double(id-1);[self renderSpriteAtIndex:size_t(id-1)];
}

- (void)renderSpriteAtIndex:(size_t)idx {
    _spriteStaticIndex.reset();_spriteStaticPixels={};_originalManualAdopt.enabled=NO;
    _spriteImageView.image=nil;_spriteImageView.accessibilityLabel=@"没有显示SG3图像";
    if (idx >= _currentSG3.sprites.size()) {
        _spriteImageView.image = nil;
        _spriteInfoLabel.stringValue = @"图素序号无效";
        return;
    }
    const auto& s = _currentSG3.sprites[idx];
    const auto delivery = _media->sprite(_currentSG3, idx, _current555Path);
    const auto& extracted = delivery.image;
    _spriteIdField.stringValue=[NSString stringWithFormat:@"%zu",idx+1];
    const auto geometry=game_lab::sg3SingleCellGeometry(_currentSG3,idx);
    _spriteBaseCanvas.enabled=geometry.has_value();
    const bool baseCanvas=geometry&&_spriteBaseCanvas.state==NSControlStateValueOn;
    const auto displayed=baseCanvas?game_lab::renderSG3SingleCellCanvas(extracted,{}):extracted;
    _spriteImageView.imageScaling=baseCanvas?NSImageScaleNone:NSImageScaleProportionallyUpOrDown;
    if (!presentPixels(_spriteImageView, displayed.width, displayed.height, displayed.pixelsBGRA)) {
        _spriteImageView.image = nil;
        if (delivery.status == game_lab::SG3DecodeStatus::EmptyRecord)
            _spriteInfoLabel.stringValue = @"空图像记录：没有像素可显示；不计入解码成功，未显示旧图像";
        else if (delivery.status == game_lab::SG3DecodeStatus::MissingDependency)
            _spriteInfoLabel.stringValue = @"像素文件依赖缺失；未显示旧图像";
        else _spriteInfoLabel.stringValue = @"图像记录/载荷无效、格式不受支持或转换失败；未显示旧图像";
        return;
    }
    
    if(extracted.width<=2048&&extracted.height<=2048){_spriteStaticPixels=extracted;_spriteStaticIndex=idx;_originalManualAdopt.enabled=_spriteExplicitSelection&&_originalSelectedSlot.has_value();}
    _spriteInfoLabel.stringValue = [NSString stringWithFormat:@"图像 ID: %zu / %zu（使用中）· SG3 v%u · 类型: %u · 尺寸: %dx%d\n镜像: %@ · Alpha: %@ · 已原生显示；与原版视觉一致性未测",
        idx + 1, _currentSG3.sprites.size(), _currentSG3.version, s.type, extracted.width, extracted.height,
        delivery.mirrored ? @"是" : @"否", delivery.alphaApplied ? @"是" : @"否"];
    if(baseCanvas)_spriteInfoLabel.stringValue=[_spriteInfoLabel.stringValue stringByAppendingString:@"\n手动单格画布按底部78×40基底居中，越界裁剪；MAP选图与原版绘制锚点未知"];
    _spriteImageView.accessibilityLabel=[NSString stringWithFormat:@"%@，图像ID %zu，原始尺寸 %u×%u，%@",_spritePackagePopup.titleOfSelectedItem,idx+1,extracted.width,extracted.height,baseCanvas?@"单格基底居中对照，500×240，MAP选图未知":@"原始画布预览"];

}

- (void)stopSpriteSequence {
    [_spriteSequenceTimer invalidate];_spriteSequenceTimer=nil;_spriteSequencePlay.title=@"播放";
}
- (void)onSpriteSequenceRateChanged:(id)sender {(void)sender;[self stopSpriteSequence];[self renderSpriteSequence];}
- (void)onSpriteSequenceApply:(id)sender {
    _spriteExplicitSelection=NO;_originalManualAdopt.enabled=NO;
    (void)sender;[self stopSpriteSequence];_spriteSequence={};_spriteImageView.image=nil;
    _spriteImageView.accessibilityLabel=@"没有显示SG3图像";
    _spriteSequencePrevious.enabled=NO;_spriteSequenceNext.enabled=NO;_spriteSequencePlay.enabled=NO;
    const auto ids=game_lab::parseSG3SequenceIds(_spriteSequenceIds.stringValue.UTF8String,_currentSG3.sprites.size());
    const NSInteger selected=_spritePackagePopup.indexOfSelectedItem;
    if(!ids||selected<0||size_t(selected)>=_sg3Packages.size()){_spriteInfoLabel.stringValue=@"须提供当前包内1..256个明确物理ID；无效列表已清空预览";return;}
    const auto path=_media->resourcePath(_sg3Packages[size_t(selected)]);
    auto companion=std::filesystem::path(path);companion.replace_extension(".555");
    if(!path.empty())_spriteSequence=game_lab::prepareSG3Sequence(_currentSG3,*ids,companion.string(),_spriteSequenceAlign.state==NSControlStateValueOn);
    if(!_spriteSequence.valid()){_spriteInfoLabel.stringValue=[NSString stringWithFormat:@"序列未发布：%s；失败帧不跳过，旧图像已清空",_spriteSequence.error.c_str()];return;}
    _spriteSequenceFrame=0;_spriteSequencePrevious.enabled=YES;_spriteSequenceNext.enabled=YES;_spriteSequencePlay.enabled=YES;
    [self renderSpriteSequence];
}
- (void)renderSpriteSequence {
    if(!_spriteSequence.valid()||_spriteSequenceFrame>=_spriteSequence.frames.size())return;
    const auto& image=_spriteSequence.frames[_spriteSequenceFrame];const auto id=_spriteSequence.physicalIds[_spriteSequenceFrame];const auto& record=_currentSG3.sprites[id-1];
    _spriteImageView.imageScaling=NSImageScaleProportionallyUpOrDown;
    if(!presentPixels(_spriteImageView,image.width,image.height,image.pixelsBGRA)){[self stopSpriteSequence];_spriteImageView.image=nil;_spriteImageView.accessibilityLabel=@"没有显示SG3图像";_spriteInfoLabel.stringValue=@"序列画布转换失败，播放已停止";return;}
    _spriteSlider.doubleValue=double(id-1);_spriteIdField.stringValue=[NSString stringWithFormat:@"%u",id];
    const char* bitmap=record.bitmapId<_currentSG3.bitmaps.size()?_currentSG3.bitmaps[record.bitmapId].filename.c_str():"unknown";
    _spriteInfoLabel.stringValue=[NSString stringWithFormat:@"明确序列帧 %zu/%zu · 物理ID %u（vector %u）· %@ · 展示循环，非原版计时\nbitmap %s · 尺寸 %d×%d · count %u · offset %d,%d · mirror %d · reverse %u · speedID %u（未解释）\n%@；不推断方向/帧链，不绑定建筑底图或城市。原始解码像素，原版阴影合成未验证。",_spriteSequenceFrame+1,_spriteSequence.frames.size(),id,id-1,_spriteSequenceTimer?@"播放中":@"已暂停",bitmap,record.width,record.height,record.animationSpriteCount,record.animationOffsetX,record.animationOffsetY,record.mirrorOffset,unsigned(record.animationReversible),unsigned(record.animationSpeedId),_spriteSequence.offsetAligned?@"减去公开原始偏移，共用固定画布（预览约定，非原版锚点）":@"原始画布左上对齐，共用固定画布"];
    _spriteImageView.accessibilityLabel=[NSString stringWithFormat:@"%@，明确序列帧 %zu/%zu，物理ID %u，公共画布 %u×%u，非原版计时",_spritePackagePopup.titleOfSelectedItem,_spriteSequenceFrame+1,_spriteSequence.frames.size(),id,image.width,image.height];
}
- (void)onSpriteSequenceStep:(id)sender {
    [self stopSpriteSequence];if(!_spriteSequence.valid())return;
    _spriteSequenceFrame=game_lab::sg3SequenceStep(_spriteSequenceFrame,_spriteSequence.frames.size(),sender==_spriteSequencePrevious);[self renderSpriteSequence];
}
- (void)onSpriteSequencePlay:(id)sender {
    (void)sender;if(_spriteSequenceTimer){[self stopSpriteSequence];[self renderSpriteSequence];return;}
    if(!_spriteSequence.valid())return;
    double rate=0;NSScanner* scan=[NSScanner scannerWithString:_spriteSequenceRate.stringValue];
    if(![scan scanDouble:&rate]||!scan.isAtEnd||!game_lab::validSG3PreviewRate(rate)){_spriteInfoLabel.stringValue=@"展示FPS须为1..30的有限数值；没有解释原版speed ID";return;}
    __weak EmperorAppDelegate* weakSelf=self;
    _spriteSequenceTimer=[NSTimer timerWithTimeInterval:1.0/rate repeats:YES block:^(NSTimer* timer){
        (void)timer;EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        owner->_spriteSequenceFrame=game_lab::sg3SequenceStep(owner->_spriteSequenceFrame,owner->_spriteSequence.frames.size());[owner renderSpriteSequence];
    }];
    [NSRunLoop.mainRunLoop addTimer:_spriteSequenceTimer forMode:NSRunLoopCommonModes];_spriteSequencePlay.title=@"暂停";[self renderSpriteSequence];
}

// ----------------------------------------------------
// Tab 3: Music & SFX Jukebox View
// ----------------------------------------------------
- (void)setupMusicView {
    _musicView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _musicView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    
    // Left: Music tracks table
    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:NSMakeRect(20, 20, 480, 680)];
    _musicTableView = [[NSTableView alloc] initWithFrame:scroll.bounds];
    NSTableColumn* col = [[NSTableColumn alloc] initWithIdentifier:@"MusicName"];
    col.title = @"音乐资源列表 (20 个候选文件)";
    col.width = 460;
    [_musicTableView addTableColumn:col];
    _musicTableView.delegate = self;
    _musicTableView.dataSource = self;
    scroll.documentView = _musicTableView;
    [_musicView addSubview:scroll];
    
    // Right: Sound effects panel
    NSView* sfxPanel = [[NSView alloc] initWithFrame:NSMakeRect(520, 20, 480, 680)];
    sfxPanel.wantsLayer = YES;
    sfxPanel.layer.backgroundColor = [NSColor colorWithCalibratedWhite:0.15 alpha:1.0].CGColor;
    sfxPanel.layer.cornerRadius = 8;
    [_musicView addSubview:sfxPanel];
    
    NSTextField* sfxTitle = [NSTextField labelWithString:@"🔊 音效资源列表 (9 个候选文件)"];
    sfxTitle.frame = NSMakeRect(20, 640, 440, 25);
    sfxTitle.font = [NSFont boldSystemFontOfSize:16];
    sfxTitle.textColor = [NSColor colorWithCalibratedRed:0.95 green:0.85 blue:0.4 alpha:1.0];
    [sfxPanel addSubview:sfxTitle];
    
    CGFloat y = 580;
    for (NSString* sfx in _sfxFiles) {
        NSButton* btn = [NSButton buttonWithTitle:[NSString stringWithFormat:@"▶ 播放音效: %@", sfx]
                                           target:self
                                           action:@selector(onPlaySFXButton:)];
        btn.frame = NSMakeRect(20, y, 440, 32);
        btn.identifier = sfx;
        btn.bezelStyle = NSBezelStyleRounded;
        [sfxPanel addSubview:btn];
        y -= 44;
    }
}

- (void)onPlaySFXButton:(NSButton*)sender {
    [self playSFX:sender.identifier];
}

// ----------------------------------------------------
// Tab 4: Game Text View
// ----------------------------------------------------
- (void)setupTextView {
    _textView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _textView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    
    _filteredTexts = [NSMutableArray array];
    
    _textSearchField = [[NSSearchField alloc] initWithFrame:NSMakeRect(20, _textView.bounds.size.height - 45, 400, 30)];
    _textSearchField.autoresizingMask = NSViewMinYMargin;
    _textSearchField.placeholderString = @"搜索游戏文本（如：新建、建造、粮食、战役）";
    _textSearchField.target = self;
    _textSearchField.action = @selector(onTextSearch:);
    [_textView addSubview:_textSearchField];
    NSButton* reload = [NSButton buttonWithTitle:@"重新加载" target:self action:@selector(onReloadText:)];
    reload.frame = NSMakeRect(440, _textView.bounds.size.height - 45, 110, 30);
    reload.autoresizingMask = NSViewMinYMargin;
    [_textView addSubview:reload];
    
    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:
        NSMakeRect(20, 20, _textView.bounds.size.width - 40, _textView.bounds.size.height - 75)];
    scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _textTableView = [[NSTableView alloc] initWithFrame:scroll.bounds];
    NSTableColumn* col = [[NSTableColumn alloc] initWithIdentifier:@"TextLine"];
    col.title = @"文本资源待载入";
    col.width = 960;
    [_textTableView addTableColumn:col];
    _textTableView.delegate = self;
    _textTableView.dataSource = self;
    scroll.documentView = _textTableView;
    [_textView addSubview:scroll];
    [self onReloadText:nil];
}

- (void)onReloadText:(id)sender {
    (void)sender;
    const auto result = _media->textWithStatus("EmperorText.txt");
    _chineseTexts = result.lines; // Failed replacement clears old rows before filtering.
    NSTableColumn* column = _textTableView.tableColumns.firstObject;
    column.title = [NSString stringWithUTF8String:game_lab::formatTextLoadResult(result).c_str()];
    [self onTextSearch:_textSearchField];
}

- (void)onTextSearch:(NSSearchField*)sender {
    NSString* query = sender.stringValue;
    [_filteredTexts removeAllObjects];
    for (const auto& line : _chineseTexts) {
        NSString* nsLine = [NSString stringWithUTF8String:line.c_str()];
        if (query.length == 0 || [nsLine localizedCaseInsensitiveContainsString:query]) {
            [_filteredTexts addObject:nsLine];
        }
    }
    [_textTableView reloadData];
}

- (void)installCityDevPanelWithHeight:(CGFloat)height {
    if(_cityDevPanel)return;
    _cityDevPanel=[[EmperorDismissablePanel alloc] initWithContentRect:NSMakeRect(0,0,1000,560)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
        backing:NSBackingStoreBuffered defer:NO];
    _cityDevPanel.title=@"原始地图 · 开发与诊断";
    _cityDevPanel.releasedWhenClosed=NO;_cityDevPanel.hidesOnDeactivate=NO;
    _cityDevPanel.minSize=NSMakeSize(760,420);
    _cityDevPanel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _cityDevPanel.backgroundColor=OriginalAdvisorLacquerColor();
    _cityDevScroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,0,1000,560)];
    _cityDevScroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _cityDevScroll.hasVerticalScroller=YES;_cityDevScroll.hasHorizontalScroller=YES;
    _cityDevScroll.scrollerStyle=NSScrollerStyleOverlay;
    _cityDevScroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
    _cityDevScroll.borderType=NSNoBorder;
    _cityDevScroll.drawsBackground=YES;
    _cityDevScroll.backgroundColor=OriginalAdvisorLacquerColor();
    _cityDevDocument=[[NSView alloc] initWithFrame:NSMakeRect(0,0,1000,std::max(720.0,double(height)))];
    _cityDevScroll.documentView=_cityDevDocument;
    [_cityDevPanel.contentView addSubview:_cityDevScroll];
    [_cityDevPanel center];
}
- (void)addCityDevView:(NSView*)view {
    view.autoresizingMask=NSViewNotSizable;
    [_cityDevDocument addSubview:view];
}
- (void)setupOriginalMapView {
    _originalMapView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _originalMapView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    // Warm imperial lacquer base; the map canvas and sidebar sit on top.
    _originalMapView.wantsLayer=YES;
    _originalMapView.layer.backgroundColor=[NSColor colorWithCalibratedRed:.12 green:.09 blue:.055 alpha:1].CGColor;
    const CGFloat width = _originalMapView.bounds.size.width;
    const CGFloat height = _originalMapView.bounds.size.height;
    // DATA1024 (China_Interface.sg3 1221..1224): 798x40 top bar, 798x720 map,
    // 798x8 lower trim and a full-height 226pt right panel. layoutOriginalCityUI
    // applies the exact frames; these are only the initial placements.
    const CGFloat hudHeight=40, sideWidth=226, margin=0, statusHeight=8;
    const CGFloat contentTop=height-hudHeight;
    const CGFloat contentY=statusHeight;
    const CGFloat contentHeight=std::max(120.0,contentTop-contentY);
    const CGFloat sideX=width-sideWidth;
    [self ensureCityInterfaceArt];
    [self installCityDevPanelWithHeight:height];
    const CGFloat devH=std::max(720.0,double(height));

    // Main playable map canvas.
    _originalMapImage = [[OriginalCityMapView alloc] initWithFrame:
        NSMakeRect(margin,contentY,width-sideWidth,contentHeight)];
    _originalMapImage.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    _originalMapImage.clipsToBounds = YES;
    _originalMapImage.imageScaling = NSImageScaleProportionallyUpOrDown;
    _originalMapImage.target=self;_originalMapImage.action=@selector(onCityMapPlacement:);
    ((OriginalCityMapView*)_originalMapImage).inspectionAction=@selector(onCityMapInspection:);
    _originalMapImage.accessibilityIdentifier = @"original-map-grid";
    __weak EmperorAppDelegate* weakSelf=self;
    OriginalCityMapView* mapView=(OriginalCityMapView*)_originalMapImage;
    mapView.leftDragPanTest=^BOOL{EmperorAppDelegate* owner=weakSelf;return !owner||owner->_cityConstructionTool.selectedItem.tag==0;};
    mapView.onPan=^(double dx,double dy){[weakSelf panCityCameraByViewDx:dx dy:dy];};
    mapView.onPanKey=^(double dx,double dy){[weakSelf panCityCameraByCellsX:dx y:dy];};
    mapView.onZoom=^(double steps,double x,double y){[weakSelf zoomCityCameraBy:int(steps) anchorX:x anchorY:y];};
    mapView.onZoomKey=^(int steps){[weakSelf zoomCityCameraBy:steps anchorX:-1 anchorY:-1];};
    mapView.onHover=^(NSPoint point){[weakSelf onCityMapHover:point];};
    mapView.onLeftDrag=^BOOL(NSPoint point){EmperorAppDelegate* owner=weakSelf;return owner&&[owner onCityMapDrag:point];};
    mapView.onLeftDragEnd=^{EmperorAppDelegate* owner=weakSelf;if(owner)[owner onCityMapDragEnd];};
    mapView.onLeftDragCancel=^{EmperorAppDelegate* owner=weakSelf;if(owner)[owner onCityMapDragCancel];};
    mapView.onRightClick=^{[weakSelf onCityMapRightClick];};
    mapView.onTogglePause=^{[weakSelf toggleCityPlayback];};
    mapView.onToggleOverlay=^{[weakSelf toggleCityMinistryOverlay];};
    mapView.onRotate=^{[weakSelf rotateCityConstruction];};
    mapView.onCancel=^{[weakSelf cancelCityConstruction];};
    mapView.onBookmark=^(NSUInteger i,BOOL save){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!owner->_cityImageCamera||i>=owner->_cityBookmarks.size())return;
        auto camera=[owner currentCityCamera];
        auto& bookmark=owner->_cityBookmarks[i];
        if(save){
            bookmark=std::make_pair(camera.centerX,camera.centerY);
            owner->_cityPlaybackMessage="已设置地图书签 F"+std::to_string(i+1);
            [owner updateCityPlaybackStatusText];
        }else if(bookmark){
            camera.centerX=bookmark->first;camera.centerY=bookmark->second;
            [owner updateOriginalCityCamera:camera];
        }
    };
    mapView.onOverlayKey=^(NSInteger mode){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!owner->_cityOverlayPicker.enabled)return;
        [owner->_cityOverlayPicker selectItemAtIndex:owner->_cityOverlayMode==mode?0:mode];
        [owner onCityOverlayChanged:owner->_cityOverlayPicker];
    };
    mapView.onSpeedStep=^(int delta){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!owner->_cityPlayback)return;
        [owner setCitySpeedPercent:std::clamp(owner->_cityPlayback->speedPercent()+delta*10,10,100)];
    };
    mapView.onSelectCategory=^(NSInteger index){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!owner->_cityPalette)return;
        auto* palette=owner->_cityPalette;
        if(![palette categoryAvailable:index])return;
        if(index==palette.selectedCategoryIndex&&index!=10&&palette.onHeading){
            palette.onHeading();return;
        }
        [palette activateCategoryIndex:index];
    };
    mapView.onEdgeScrollChange=^{[weakSelf updateCityEdgeScrollTimer];};
    [_originalMapView addSubview:_originalMapImage];

    // Unified warm backdrop behind the utility strip, building palette and
    // minimap, plus the dark lacquer status bar. Both sit below their controls
    // and above the window background.
    // 1223 has open ministry wells. The underlying original 226x768
    // material is also the backing of the opaque ministry and tool faces.
    _citySidebarBackdrop=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _citySidebarBackdrop.art=_citySidebarBackingArt;
    _citySidebarBackdrop.fixedTopHeight=18.0;
    _citySidebarBackdrop.fixedBottomHeight=18.0;
    _citySidebarBackdrop.tileMiddleVertically=YES;
    _citySidebarBackdrop.fallbackColor=[NSColor colorWithCalibratedRed:.095 green:.070 blue:.042 alpha:1];
    [_originalMapView addSubview:_citySidebarBackdrop];
    // Original China_Interface carved upper/lower panels sit above the flat
    // backdrop but below every control, so the lacquer texture shows through the
    // palette gaps and around the minimap.
    _citySidebarUpperArtView=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _citySidebarUpperArtView.art=_citySidebarUpperArt;
    _citySidebarUpperArtView.fixedTopHeight=18.0;
    _citySidebarUpperArtView.fixedBottomHeight=146.0;
    _citySidebarUpperArtView.fallbackColor=[NSColor colorWithCalibratedRed:.19 green:.125 blue:.065 alpha:1];
    [_originalMapView addSubview:_citySidebarUpperArtView];
    _citySidebarLowerArtView=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _citySidebarLowerArtView.art=_citySidebarLowerArt;
    // Crop the three-point inset; do not squeeze the radar's carved surround
    // away from its live 111pt inset.
    _citySidebarLowerArtView.sourceSideInset=3.0;
    _citySidebarLowerArtView.fallbackColor=[NSColor colorWithCalibratedRed:.17 green:.115 blue:.062 alpha:1];
    [_originalMapView addSubview:_citySidebarLowerArtView];
    _citySidebarPillarArtView=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _citySidebarPillarArtView.art=_citySidebarPillarArt;
    _citySidebarPillarArtView.fallbackColor=[NSColor colorWithCalibratedRed:.24 green:.16 blue:.08 alpha:1];
    [_originalMapView addSubview:_citySidebarPillarArtView];
    _cityStatusBar=[[NSView alloc] initWithFrame:NSZeroRect];
    _cityStatusBar.wantsLayer=YES;
    _cityStatusBar.layer.backgroundColor=[NSColor colorWithCalibratedRed:.11 green:.082 blue:.05 alpha:1].CGColor;
    [_originalMapView addSubview:_cityStatusBar];
    // 798x8 lower trim under the map (China_Interface.sg3 physical 1222).
    _cityBottomTrimArtView=[[ImperialArtView alloc] initWithFrame:_cityStatusBar.bounds];
    _cityBottomTrimArtView.art=_cityTopBarEdgeArt;
    _cityBottomTrimArtView.horizontalTileStart=174.0;
    _cityBottomTrimArtView.horizontalTileEnd=647.0;
    _cityBottomTrimArtView.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _cityBottomTrimArtView.accessibilityIdentifier=@"original-city-bottom-trim";
    [_cityStatusBar addSubview:_cityBottomTrimArtView];

    // Minimal build readout (tool name + cost) shown only while a construction
    // tool is active; hidden in plain view mode like the original.
    _cityHoverLabel=[PassthroughOverlayLabel wrappingLabelWithString:@""];
    _cityHoverLabel.autoresizingMask=NSViewNotSizable;
    _cityHoverLabel.alignment=NSTextAlignmentLeft;
    _cityHoverLabel.font=[NSFont systemFontOfSize:11 weight:NSFontWeightMedium];
    _cityHoverLabel.textColor=[NSColor colorWithCalibratedRed:.98 green:.91 blue:.73 alpha:1];
    _cityHoverLabel.maximumNumberOfLines=3;
    _cityHoverLabel.lineBreakMode=NSLineBreakByWordWrapping;
    _cityHoverLabel.hidden=YES;
    _cityHoverLabel.accessibilityIdentifier=@"original-city-hover";

    // Single-row 40pt top bar textured with the original China_Interface stone/
    // bronze bar (798x40, physical sprite 1221). Imperial text menus sit on the
    // left; treasury/population/date and the compact transport sit on the right.
    _cityHudView=[[NSView alloc] initWithFrame:NSMakeRect(margin,height-hudHeight-6,width-2*margin,hudHeight)];
    _cityHudView.autoresizingMask=NSViewNotSizable;
    _cityHudView.wantsLayer=YES;
    _cityHudView.layer.backgroundColor=[NSColor colorWithCalibratedRed:.15 green:.11 blue:.065 alpha:1].CGColor;
    [_originalMapView addSubview:_cityHudView];
    _cityHudArtView=[[ImperialArtView alloc] initWithFrame:_cityHudView.bounds];
    _cityHudArtView.art=_cityTopBarArt;
    _cityHudArtView.horizontalTileStart=158.0;
    _cityHudArtView.horizontalTileEnd=503.0;
    _cityHudArtView.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [_cityHudView addSubview:_cityHudArtView];
    _cityHudEdgeArtView=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _cityHudEdgeArtView.art=_cityTopBarEdgeArt;
    _cityHudEdgeArtView.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    [_cityHudView addSubview:_cityHudEdgeArtView];
    _cityFileButton=[[ImperialMenuTextButton alloc] initWithFrame:NSZeroRect];
    _cityFileButton.title=@"文件";((ImperialMenuTextButton*)_cityFileButton).captionInset=4.0;
    _cityFileButton.target=self;_cityFileButton.action=@selector(onCityFileMenu:);
    _cityFileButton.accessibilityIdentifier=@"original-city-file-menu";
    _cityFileButton.toolTip=@"保存 / 读取 / 返回旧城 / 主菜单";
    _cityOptionsButton=[[ImperialMenuTextButton alloc] initWithFrame:NSZeroRect];
    _cityOptionsButton.title=@"选项";((ImperialMenuTextButton*)_cityOptionsButton).captionInset=1.5;
    _cityOptionsButton.target=self;_cityOptionsButton.action=@selector(onCityOptionsMenu:);
    _cityOptionsButton.accessibilityIdentifier=@"original-city-options-menu";
    _cityOptionsButton.toolTip=@"暂停 / 速度 / 音乐 / 大臣 / 税薪 / 贸易 / 劳工";
    _cityHelpButton=[[ImperialMenuTextButton alloc] initWithFrame:NSZeroRect];
    _cityHelpButton.title=@"帮助";((ImperialMenuTextButton*)_cityHelpButton).captionInset=-1.0;
    _cityHelpButton.target=self;_cityHelpButton.action=@selector(onCityHelpMenu:);
    _cityHelpButton.accessibilityIdentifier=@"original-city-help-menu";
    _cityHelpButton.toolTip=@"控制说明 / 片头动画";
    for(NSButton* b in @[_cityFileButton,_cityOptionsButton,_cityHelpButton])[_cityHudView addSubview:b];
    // Qin's original Chinese HUD uses the same near-white RGB555 ink
    // (248, 252, 248 in the logical capture) for all values.
    // Keep readable named fallbacks where the specific source icon has not
    // been identified; do not paint a replacement coin or population icon.
    const auto addHudValue=[&](NSString* initial,NSString* identifier)->NSTextField* {
        NSTextField* field=[ImperialHudValue labelWithString:initial];
        field.font=cityHudRowFont();
        field.textColor=[NSColor colorWithSRGBRed:248.0/255.0 green:252.0/255.0 blue:248.0/255.0 alpha:1];
        field.accessibilityIdentifier=identifier;
        field.maximumNumberOfLines=1;field.usesSingleLineMode=YES;
        field.lineBreakMode=NSLineBreakByTruncatingTail;
        [_cityHudView addSubview:field];
        return field;
    };
    _cityHUDTreasury=addHudValue(@"国库 —",@"original-city-hud-treasury");
    _cityHUDPopulation=addHudValue(@"人口 —",@"original-city-hud-population");
    // The source labels remain intact for accessibility and the compact fallback.
    if(_media){
        const auto general=_media->sg3("DATA/China_General.sg3");
        auto bind=[&](NSTextField* label,unsigned id,unsigned w,unsigned h){
            if(general.sprites.size()<id)return;
            const auto sprite=_media->sprite(general,id-1,"DATA/China_General.555");
            const auto& img=sprite.image;
            if(img.valid()&&img.width==w&&img.height==h)
                ((ImperialHudValue*)label).valueIcon=imageFromPixels(w,h,img.pixelsBGRA);
        };
        bind(_cityHUDTreasury,1506,19,20);
        bind(_cityHUDPopulation,1507,15,21);
        NSMutableDictionary* icons=[NSMutableDictionary dictionary];
        for(unsigned resource=1;resource<=28;++resource){
            // The prepared food bowl is a separate record after the goods.
            const unsigned id=resource==28?1348:1319+resource;
            if(id>general.sprites.size())continue;
            const auto decoded=_media->sprite(general,id-1,"DATA/China_General.555");
            const auto& img=decoded.image;
            if(img.valid()&&img.width==24&&img.height==20)
                icons[@(resource)]=imageFromPixels(24,20,img.pixelsBGRA);
        }
        _cityMarketIcons=[icons copy];
    }
    _cityHUDYearElement=addHudValue(@"",@"original-city-hud-year-element");
    _cityHUDYearAnimal=addHudValue(@"",@"original-city-hud-year-animal");
    _cityHUDYearSprite=[[ImperialArtView alloc] initWithFrame:NSZeroRect];
    _cityHUDYearSprite.hidden=YES;
    [_cityHudView addSubview:_cityHUDYearSprite];
    _cityHUDDate=addHudValue(@"日期 —",@"original-city-hud-date");

    _cityPlayButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityPlayButton.title=@"▶";_cityPlayButton.toolTip=@"播放";
    _cityPlayButton.target=self;_cityPlayButton.action=@selector(onCityPlay:);
    _cityPauseButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityPauseButton.title=@"⏸";_cityPauseButton.toolTip=@"暂停";
    _cityPauseButton.target=self;_cityPauseButton.action=@selector(onCityPause:);
    _cityStepButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityStepButton.title=@"⏭";_cityStepButton.toolTip=@"单步";
    _cityStepButton.target=self;_cityStepButton.action=@selector(onCityStep:);
    for(ImperialChromeButton* b in @[_cityPlayButton,_cityPauseButton,_cityStepButton]){
        b.chromeFontSize=13.0;b.autoresizingMask=NSViewNotSizable;[_cityHudView addSubview:b];
    }
    _cityPlayButton.accessibilityIdentifier=@"original-city-play";_cityPauseButton.accessibilityIdentifier=@"original-city-pause";_cityStepButton.accessibilityIdentifier=@"original-city-step";

    _citySpeedControl=[[ImperialSpeedControl alloc] initWithFrame:NSMakeRect(0,0,96,24)];
    _citySpeedControl.segmentCount=3;
    [_citySpeedControl setLabel:@"1×" forSegment:0];
    [_citySpeedControl setLabel:@"2×" forSegment:1];
    [_citySpeedControl setLabel:@"4×" forSegment:2];
    _citySpeedControl.segmentStyle=NSSegmentStyleTexturedSquare;
    _citySpeedControl.trackingMode=NSSegmentSwitchTrackingSelectOne;
    _citySpeedControl.target=self;_citySpeedControl.action=@selector(onCitySpeedChanged:);
    _citySpeedControl.selectedSegment=0;
    _citySpeedControl.autoresizingMask=NSViewNotSizable;
    _citySpeedControl.accessibilityIdentifier=@"original-city-speed";[_cityHudView addSubview:_citySpeedControl];
    _cityHUDSpeed=[NSTextField labelWithString:@""];
    _cityHUDSpeed.font=[NSFont monospacedDigitSystemFontOfSize:11 weight:NSFontWeightMedium];
    _cityHUDSpeed.textColor=[NSColor colorWithCalibratedRed:.96 green:.88 blue:.66 alpha:1];
    _cityHUDSpeed.accessibilityIdentifier=@"original-city-hud-speed";
    [_cityHudView addSubview:_cityHUDSpeed];

    _cityProceedButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityProceedButton.title=@"结算本关";_cityProceedButton.chromeFontSize=11.5;
    _cityProceedButton.target=self;_cityProceedButton.action=@selector(onCityProceed:);
    _cityEnterButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityEnterButton.title=@"进入下一座城市";_cityEnterButton.chromeFontSize=11.5;
    _cityEnterButton.target=self;_cityEnterButton.action=@selector(onCityEnter:);
    _cityProceedButton.accessibilityIdentifier=@"original-city-victory-proceed";
    _cityEnterButton.accessibilityIdentifier=@"original-city-enter-mission";
    for(NSButton* button in @[_cityProceedButton,_cityEnterButton]){
        button.hidden=YES;button.autoresizingMask=NSViewNotSizable;[_cityHudView addSubview:button];
    }

    // Right-hand action rail. Goals/advisors/empire/notices/music are the five
    // original bottom-row actions; taxes/trade/labor/save/load/menu sit in a
    // compact 24pt sub-bar so every existing test hook stays visible.
    _cityMapRotateButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityMapRotateButton.enabled=NO;
    _cityMapRotateButton.target=nil;_cityMapRotateButton.action=NULL;
    _cityMapRotateButton.accessibilityIdentifier=@"original-city-map-rotate";
    _cityMapRotateButton.accessibilityLabel=@"旋转地图视角";
    _cityMapRotateButton.toolTip=@"暂不支持旋转地图视角。R 键只旋转待建建筑。";
    _cityMapRotateButton.accessibilityHelp=_cityMapRotateButton.toolTip;
    _cityMapRotateButton.faceArt=_cityCompassArt;
    _cityMapRotateButton.faceArtDisabled=_cityCompassDisabledArt;
    _cityMapRotateButton.title=_cityCompassArt?@"":@"转向";
    _cityGoalsButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityGoalsButton.title=@"目标";_cityGoalsButton.target=self;_cityGoalsButton.action=@selector(onCityGoals:);
    _cityNoticesButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityNoticesButton.title=@"消息";_cityNoticesButton.target=self;_cityNoticesButton.action=@selector(onCityNotices:);
    _cityTaxesButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityTaxesButton.title=@"税/薪";_cityTaxesButton.target=self;_cityTaxesButton.action=@selector(onCityTaxesWages:);
    _cityTradeButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityTradeButton.title=@"贸易";_cityTradeButton.target=self;_cityTradeButton.action=@selector(onCityTradeGifts:);
    _cityLaborButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityLaborButton.title=@"劳工";_cityLaborButton.target=self;_cityLaborButton.action=@selector(onCityLaborPriorities:);
    _cityAdvisorsButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityAdvisorsButton.title=@"城市总结";_cityAdvisorsButton.target=self;_cityAdvisorsButton.action=@selector(onCityAdvisors:);
    _cityEmpireButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityEmpireButton.title=@"帝国";_cityEmpireButton.target=self;_cityEmpireButton.action=@selector(onCityEmpire:);
    _cityMusicButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityMusicButton.title=@"音乐";_cityMusicButton.hidden=YES;
    _cityMusicButton.target=self;_cityMusicButton.action=@selector(onCityMusic:);
    _citySaveButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _citySaveButton.title=@"存档";_citySaveButton.target=self;_citySaveButton.action=@selector(onWorldSave:);
    _cityLoadButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityLoadButton.title=@"读档";_cityLoadButton.target=self;_cityLoadButton.action=@selector(onWorldOpen:);
    _cityMenuButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityMenuButton.title=@"主页";_cityMenuButton.target=self;_cityMenuButton.action=@selector(onCityReturnHome:);
    _cityDevButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityDevButton.title=@"开发";_cityDevButton.target=self;_cityDevButton.action=@selector(onCityDevTools:);
    _cityNativeButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityNativeButton.title=@"新建原生 v6";_cityNativeButton.target=self;_cityNativeButton.action=@selector(onNativeSession:);
    _cityOverlayPicker=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,120,22) pullsDown:NO];
    [_cityOverlayPicker addItemsWithTitles:@[@"正常视图",@"水源",@"火灾风险",@"坍塌风险",@"环境美观",@"治安",@"健康",@"宗教",@"娱乐",@"住房供给",@"城市行人",@"居民用水",@"农业生产",@"祖先祭祀",@"草药针灸",@"建筑危险",@"城市动乱",@"工业生产"]];
    _cityOverlayPicker.accessibilityIdentifier=@"original-city-overlay";
    _cityOverlayPicker.accessibilityLabel=@"地图覆盖层";
    _cityOverlayPicker.font=[NSFont systemFontOfSize:11];
    _cityOverlayPicker.target=self;_cityOverlayPicker.action=@selector(onCityOverlayChanged:);
    _cityOverlayPicker.hidden=YES; // Existing overlay choices live in Options, not the original ministry title.
    NSArray<ImperialChromeButton*>* quick=@[_cityGoalsButton,_cityMapRotateButton,_cityNoticesButton,_cityTaxesButton,_cityTradeButton,
        _cityLaborButton,_cityAdvisorsButton,_cityEmpireButton,_cityMusicButton,_citySaveButton,
        _cityLoadButton,_cityMenuButton,_cityDevButton,_cityNativeButton];
    for(ImperialChromeButton* b in quick){
        b.autoresizingMask=NSViewNotSizable;
        b.chromeFontSize=10.5;
        [_originalMapView addSubview:b];
    }
    _cityGoalsButton.chromeFontSize=10.0;
    _cityNoticesButton.chromeFontSize=10.0;
    _cityAdvisorsButton.chromeFontSize=10.0;
    _cityEmpireButton.chromeFontSize=10.0;
    _cityMusicButton.chromeFontSize=10.0;
    // The manual's control illustrations identify these four SG3 faces.
    // Music is a native convenience, not an original bottom-row action.
    if(_cityGlobalButtonIcons.count==4){
        NSArray<ImperialChromeButton*>* bottom=@[_cityGoalsButton,_cityAdvisorsButton,_cityEmpireButton,
            _cityNoticesButton];
        for(NSUInteger i=0;i<bottom.count&&i<_cityGlobalButtonIcons.count;++i){
            NSArray* states=_cityGlobalButtonIcons[i];
            NSImage* normal=states.count>0&&states[0]!=[NSNull null]?(NSImage*)states[0]:nil;
            bottom[i].faceArt=normal;
            bottom[i].faceArtHover=states.count>1&&states[1]!=[NSNull null]?(NSImage*)states[1]:nil;
            bottom[i].faceArtSelected=states.count>2&&states[2]!=[NSNull null]?(NSImage*)states[2]:nil;
            bottom[i].faceArtDisabled=states.count>3&&states[3]!=[NSNull null]?(NSImage*)states[3]:normal;
        }
    }
    // Right-click context help on the bottom-row global buttons (manual p. 19).
    {
        NSArray<ImperialChromeButton*>* globalHelp=@[_cityGoalsButton,_cityMapRotateButton,
            _cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton];
        for(ImperialChromeButton* b in globalHelp){
            __weak ImperialChromeButton* weakBtn=b;
            b.onContextHelp=^{
                EmperorAppDelegate* owner=weakSelf;
                ImperialChromeButton* btn=weakBtn;
                if(owner&&btn)[owner showCityToolHelpFor:btn];
            };
        }
    }
    // With the original face art loaded the icon is drawn on its own; the
    // Chinese name moves to the tooltip and accessibility label.
    {
        NSArray<ImperialChromeButton*>* bottom=@[_cityGoalsButton,_cityAdvisorsButton,_cityEmpireButton,
            _cityNoticesButton,_cityMusicButton];
        NSArray<NSString*>* names=@[@"任务目标",@"城市概况",@"帝国地图",@"城市消息",@"音乐 ♫"];
        for(NSUInteger i=0;i<bottom.count;++i){
            bottom[i].accessibilityLabel=names[i];
            if(!bottom[i].toolTip.length)bottom[i].toolTip=names[i];
            if(bottom[i].faceArt)bottom[i].title=@"";
        }
    }
    _cityGoalsButton.accessibilityIdentifier=@"original-city-goals";
    _cityNoticesButton.accessibilityIdentifier=@"original-city-notices";
    _cityTaxesButton.accessibilityIdentifier=@"original-city-taxes";
    _cityTradeButton.accessibilityIdentifier=@"original-city-trade";
    _cityLaborButton.accessibilityIdentifier=@"original-city-labor";
    _cityAdvisorsButton.accessibilityIdentifier=@"original-city-advisors";
    _cityEmpireButton.accessibilityIdentifier=@"original-city-empire";
    _cityMusicButton.accessibilityIdentifier=@"original-city-music";
    _citySaveButton.accessibilityIdentifier=@"original-city-save";
    _cityLoadButton.accessibilityIdentifier=@"original-city-load";
    _cityMenuButton.accessibilityIdentifier=@"original-city-menu";
    _cityDevButton.accessibilityIdentifier=@"original-city-dev";
    _cityNativeButton.accessibilityIdentifier=@"native-v1-open";
    // Developer/prototype entries stay alive for the macOS menu bar and for
    // code paths, but they are parked off the player HUD.
    _cityDevButton.hidden=YES;
    _cityNativeButton.hidden=YES;

    // Backing model only: the raw .map/.pak/.sav dropdown stays alive and
    // synchronised for campaign loading, but it is fully transparent and
    // parked outside the visible sidebar so players never see raw filenames.
    _originalMapPicker=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(width+4,contentTop-24,sideWidth-16,24) pullsDown:NO];
    const auto catalog = _media->originalMapCatalog();
    _originalMapSources = catalog.sources;
    _originalMapVisibleSources=game_lab::originalMapSourceMatches(_originalMapSources,"");
    for(const auto& source : _originalMapSources) [_originalMapPicker addItemWithTitle:[NSString stringWithUTF8String:source.label.c_str()]];
    if(_originalMapSources.empty()) [_originalMapPicker addItemWithTitle:catalog.error.empty()?@"数据目录没有 MAP 或战役包":[NSString stringWithUTF8String:catalog.error.c_str()]];
    for(size_t i = 0; i < _originalMapSources.size(); ++i) if(_originalMapSources[i].kind==game_lab::OriginalMapSourceKind::MapFile&&_originalMapSources[i].relativePath.rfind("Cities/", 0) == 0) {
        [_originalMapPicker selectItemAtIndex:static_cast<NSInteger>(i)]; break;
    }
    _originalMapPicker.target = self; _originalMapPicker.action = @selector(onOriginalMapChanged:);
    _originalMapPicker.autoresizingMask = NSViewNotSizable;
    _originalMapPicker.accessibilityIdentifier = @"original-map-file";
    _originalMapPicker.accessibilityLabel = @"原始城市来源";
    _originalMapPicker.font=[NSFont systemFontOfSize:11];
    _originalMapPicker.alphaValue=0.0;
    [_originalMapView addSubview:_originalMapPicker];

    _cityZoomOutButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityZoomOutButton.title=@"−";_cityZoomOutButton.toolTip=@"缩小地图";
    _cityZoomOutButton.target=self;_cityZoomOutButton.action=@selector(onCityZoomOut:);
    _cityZoomInButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityZoomInButton.title=@"+";_cityZoomInButton.toolTip=@"放大地图";
    _cityZoomInButton.target=self;_cityZoomInButton.action=@selector(onCityZoomIn:);
    _cityRoadButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityRoadButton.title=@"道路";_cityRoadButton.tag=22;_cityRoadButton.chromeFontSize=10.0;
    _cityRoadButton.target=self;_cityRoadButton.action=@selector(onCitySelectToolType:);
    _cityRoadButton.accessibilityIdentifier=@"original-city-road";
    _cityRoadButton.toolTip=@"铺设道路 · 右键查看说明";
    _cityRoadButton.onContextHelp=^{
        EmperorAppDelegate* owner=weakSelf;if(owner)[owner showCityToolHelpFor:owner->_cityRoadButton];
    };
    _cityRoadblockButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityRoadblockButton.title=@"路障";_cityRoadblockButton.tag=126;_cityRoadblockButton.chromeFontSize=10.0;
    _cityRoadblockButton.target=self;_cityRoadblockButton.action=@selector(onCitySelectToolType:);
    _cityRoadblockButton.accessibilityIdentifier=@"original-city-roadblock";
    _cityRoadblockButton.toolTip=@"只能建在已有道路格上 · 右键查看说明";
    _cityRoadblockButton.accessibilityHelp=@"只能建在已有道路格上，限制巡游行人与商贩通过该格。";
    _cityRoadblockButton.onContextHelp=^{
        EmperorAppDelegate* owner=weakSelf;if(owner)[owner showCityToolHelpFor:owner->_cityRoadblockButton];
    };
    _cityClearButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityClearButton.title=@"拆除";_cityClearButton.tag=23;_cityClearButton.chromeFontSize=10.0;
    _cityClearButton.accessibilityLabel=@"拆除";
    _cityClearButton.target=self;_cityClearButton.action=@selector(onCitySelectToolType:);
    _cityClearButton.accessibilityIdentifier=@"original-city-clear";
    _cityClearButton.toolTip=@"拆除建筑、道路与树木 · 右键查看说明";
    _cityClearButton.onContextHelp=^{
        EmperorAppDelegate* owner=weakSelf;if(owner)[owner showCityToolHelpFor:owner->_cityClearButton];
    };
    _cityUndoButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityUndoButton.title=@"撤销";_cityUndoButton.chromeFontSize=10.0;
    _cityUndoButton.accessibilityIdentifier=@"original-city-undo";
    _cityUndoButton.toolTip=@"撤销最近一次施工并退回实际费用 · 右键查看说明";
    _cityUndoButton.target=self;_cityUndoButton.action=@selector(onCityUndoConstruction:);
    _cityUndoButton.onContextHelp=^{
        EmperorAppDelegate* owner=weakSelf;if(owner)[owner showCityToolHelpFor:owner->_cityUndoButton];
    };
    _cityLastEventButton=[[ImperialChromeButton alloc] initWithFrame:NSZeroRect];
    _cityLastEventButton.title=@"事件";_cityLastEventButton.chromeFontSize=10.0;
    _cityLastEventButton.accessibilityIdentifier=@"original-city-last-event";
    _cityLastEventButton.accessibilityLabel=@"前往最近事件";
    _cityLastEventButton.target=self;_cityLastEventButton.action=@selector(onCityLastEvent:);
    _cityLastEventButton.enabled=NO;
    _cityLastEventButton.toolTip=@"尚无可定位的事件";
    _cityLastEventButton.accessibilityHelp=_cityLastEventButton.toolTip;
    _cityLastEventButton.onContextHelp=^{
        EmperorAppDelegate* owner=weakSelf;if(owner)[owner showCityToolHelpFor:owner->_cityLastEventButton];
    };
    if(_media){
        const auto archive=_media->sg3("DATA/China_Interface.sg3");
        const auto loadFace=[&](unsigned id)->NSImage*{
            if(!id||id>archive.sprites.size())return nil;
            const auto result=_media->sprite(archive,id-1,"DATA/China_Interface.555");
            if(!result.image.valid()||result.image.width!=33||result.image.height!=33)return nil;
            return imageFromPixels(result.image.width,result.image.height,result.image.pixelsBGRA);
        };
        // Manual p. 18 proves each action family, not the runtime state
        // order. Keep the port convention normal/hover/selected/disabled.
        for(ImperialChromeButton* button in @[_cityRoadButton,_cityRoadblockButton,_cityClearButton,_cityUndoButton,_cityLastEventButton]){
            const unsigned base=button==_cityUndoButton?game_lab::kOriginalCityUndoFace:
                button==_cityLastEventButton?1291:game_lab::originalCityConstructionToolFace(button.tag);
            if(button!=_cityLastEventButton)button.accessibilityLabel=button.title;
            NSImage* normal=loadFace(base);
            if(!normal)continue; // Missing GameData: retain the useful label.
            button.faceArt=normal;button.faceArtHover=loadFace(base+1);
            button.faceArtSelected=loadFace(base+2);button.faceArtDisabled=loadFace(base+3)?:normal;
            button.title=@"";
        }
    }
    for(NSButton* b in @[_cityZoomOutButton,_cityZoomInButton,_cityRoadButton,_cityRoadblockButton,
            _cityClearButton,_cityUndoButton,_cityLastEventButton]){
        b.autoresizingMask=NSViewNotSizable;[_originalMapView addSubview:b];
    }
    _cityZoomOutButton.accessibilityIdentifier=@"original-city-zoom-out";_cityZoomInButton.accessibilityIdentifier=@"original-city-zoom-in";

    // Backing model only: the 97-item popup stays alive and synchronised for
    // placement, but it is fully transparent and placed outside the view so it
    // cannot waste sidebar space or capture clicks.
    _cityConstructionTool=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(width+4,contentY,1,1) pullsDown:NO];
    [_cityConstructionTool addItemWithTitle:@"查看地图"];
    for(const auto& item:cityConstructionItems){
        [_cityConstructionTool addItemWithTitle:[NSString stringWithFormat:item.clearing?@"%s":@"建%s",item.name]];
        _cityConstructionTool.lastItem.tag=item.type;
    }
    _cityConstructionTool.autoresizingMask=NSViewNotSizable;
    _cityConstructionTool.accessibilityIdentifier=@"original-city-construction";
    _cityConstructionTool.accessibilityLabel=@"城市建造工具";
    _cityConstructionTool.alphaValue=0.0;
    _cityConstructionTool.target=self;_cityConstructionTool.action=@selector(onCityConstructionTool:);
    [_originalMapView addSubview:_cityConstructionTool];

    _cityMinimap=[[OriginalCityMinimapView alloc] initWithFrame:NSMakeRect(sideX+8,contentY,sideWidth-16,156)];
    _cityMinimap.autoresizingMask=NSViewNotSizable;
    _cityMinimap.accessibilityIdentifier=@"original-city-minimap";
    if(_media){
        // HYPOTHESIS(minimap-message-layout): 1384 depicts a river map and
        // 1385 a blank page. Use the destination image, not the current mode.
        const auto archive=_media->sg3("DATA/China_Interface.sg3");
        auto face=[&](size_t id)->NSImage*{
            if(id>archive.sprites.size())return nil;
            const auto slot=_media->sprite(archive,id-1,"DATA/China_Interface.555");
            const auto& image=slot.image;
            return image.valid()&&image.width==18&&image.height==25?imageFromPixels(18,25,image.pixelsBGRA):nil;
        };
        [_cityMinimap installMapArt:face(1384) messageArt:face(1385)];
    }
    _cityMinimap.onLocate=^(double x,double y){
        EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        [owner centerCityCameraOnX:x y:y];
        [owner restoreCityMapFocusIfActive];
    };
    _cityMinimap.onToggleMessages=^(BOOL showingMessages){
        EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        (void)owner;(void)showingMessages;
    };
    [_originalMapView addSubview:_cityMinimap];

    _cityPalette=[[OriginalBuildPaletteView alloc] initWithFrame:NSMakeRect(sideX+8,contentY+162,sideWidth-16,std::max(120.0,contentHeight-260))];
    _cityPalette.autoresizingMask=NSViewNotSizable;
    _cityPalette.cabinetArt=_citySidebarUpperArt;
    _cityPalette.selectorBacking=_citySidebarBackingArt;
    _cityPopulation=[[OriginalPopulationView alloc] initWithFrame:NSMakeRect(0,0,160,264)];
    _cityPalette.populationPanel=_cityPopulation;
    [_cityPalette addSubview:_cityPopulation];
    _cityAgriculture=[[OriginalAgricultureView alloc] initWithFrame:NSMakeRect(0,0,160,224)];
    _cityAgriculture.hidden=YES;
    _cityPalette.agriculturePanel=_cityAgriculture;
    [_cityPalette addSubview:_cityAgriculture];
    _cityIndustry=[[OriginalIndustryView alloc] initWithFrame:NSMakeRect(0,0,160,240)];
    _cityIndustry.hidden=YES;
    _cityIndustry.onWageAdjust=^(int direction){
        EmperorAppDelegate* owner=weakSelf;if(!owner||owner->_cityIndustry.hidden)return;
        NSMenuItem* item=[[NSMenuItem alloc] init];item.tag=direction;[owner onCityAdjustWages:item];
    };
    _cityIndustry.onAdjustPriority=^(int category,int direction){
        EmperorAppDelegate* owner=weakSelf;if(!owner||category<0)return;
        NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
        item.tag=NSInteger(category)*2+(direction>0?1:0);
        [owner onCityAdjustLaborPriority:item];
        const auto* city=(owner->_cityPlayback&&owner->_originalMapSurface)?owner->_originalMapSurface->cityPlaybackState():nullptr;
        [owner->_cityIndustry updateFrom:city preview:[owner cityRatePreview:NO]];
        if(owner->_cityAdvisorsPanel)[owner refreshCityAdvisors];
    };
    _cityIndustry.onOpenAdvisors=^{
        EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        [owner onCityAdvisors:nil];
    };
    _cityPalette.industryPanel=_cityIndustry;
    [_cityPalette addSubview:_cityIndustry];
    _cityCommerce=[[OriginalCommerceView alloc] initWithFrame:NSMakeRect(0,0,160,224)];
    _cityCommerce.hidden=YES;
    _cityCommerce.rows.onStockpile=^(unsigned resource,BOOL hold){
        EmperorAppDelegate* owner=weakSelf;
        if(!owner||owner->_cityCommerce.hidden||!owner->_cityPlayback)return;
        if(owner->_cityPlayback->setCityStockpile(resource,hold))[owner updateOriginalCityHUD];
    };
    _cityPalette.commercePanel=_cityCommerce;
    [_cityPalette addSubview:_cityCommerce];
    _cityGovernment=[[OriginalGovernmentView alloc] initWithFrame:NSMakeRect(0,0,160,224)];
    _cityGovernment.hidden=YES;
    _cityPalette.governmentPanel=_cityGovernment;
    [_cityPalette addSubview:_cityGovernment];
    using Category=game_lab::OriginalBuildingUICategory;
    auto overlayButton=[&](NSInteger mode,NSString* title,NSString* identifier,NSString* hint){
        auto* b=[[OriginalPopulationButton alloc] initWithFrame:NSZeroRect];
        b.tag=mode;b.title=title;b.accessibilityLabel=title;b.accessibilityIdentifier=identifier;
        b.toolTip=hint;b.accessibilityHelp=hint;b.hidden=YES;
        b.target=self;b.action=@selector(onPopulationOverlay:);[_cityPalette addSubview:b];return b;
    };
    _cityPalette.ministryOverlays=@{
        @(game_lab::originalPaletteCategoryIndex(Category::Industry)):@[
            overlayButton(game_lab::kCityIndustryOverlay,@"查看工业生产",@"original-industry-production",@"保留工业建筑，标示其他建筑占地")],
        @(game_lab::originalPaletteCategoryIndex(Category::Commerce)):@[
            overlayButton(game_lab::kCitySuppliesOverlay,@"查看商品分配",@"original-commerce-distribution",_cityPopulation.supplies.toolTip)],
        @(game_lab::originalPaletteCategoryIndex(Category::SafetyWater)):@[
            overlayButton(game_lab::kCityHouseWaterOverlay,@"查看居民用水",@"original-safety-water",@"红线表示缺水，蓝色水位表示供水程度（W）"),
            overlayButton(game_lab::kCityMedicineOverlay,@"查看草药针灸",@"original-safety-medicine",@"绿柱表示草药，白柱表示针灸，越高越好（H）"),
            overlayButton(game_lab::kCityHazardOverlay,@"查看建筑危险",@"original-safety-hazard",@"火灾及坍塌风险越高，橙柱越高（Z）"),
            overlayButton(game_lab::kCityUnrestOverlay,@"查看城市动乱",@"original-safety-unrest",@"红柱越高，动乱风险越高（U）")],
        @(game_lab::originalPaletteCategoryIndex(Category::Religion)):@[
            overlayButton(game_lab::kCityAncestorOverlay,@"查看祖先祭祀",@"original-religion-ancestors",@"白柱表示住宅祭祀余量，越高越好（A）")],
        @(game_lab::originalPaletteCategoryIndex(Category::Agriculture)):@[
            overlayButton(game_lab::kCityAgricultureOverlay,@"查看农业生产",@"original-agriculture-production",@"保留农业建筑，标示其他建筑占地"),
            overlayButton(game_lab::kCityGroundwaterOverlay,@"查看地下水源",@"original-agriculture-water",@"蓝色越深，地下水越充足")]
    };
    for(NSButton* button in @[_cityPopulation.supplies,_cityPopulation.walkers]){
        button.target=self;button.action=@selector(onPopulationOverlay:);
    }
    if(_media){
        const auto archive=_media->sg3("DATA/China_Interface.sg3");
        const auto face=[&](unsigned id,unsigned w,unsigned h)->NSImage*{
            if(id>archive.sprites.size())return nil;
            const auto decoded=_media->sprite(archive,id-1,"DATA/China_Interface.555");
            const auto& art=decoded.image;
            return art.valid()&&art.width==w&&art.height==h?imageFromPixels(w,h,art.pixelsBGRA):nil;
        };
        NSMutableArray<NSImage*>* tiles=[NSMutableArray arrayWithCapacity:49];
        for(unsigned id=492;id<=540;++id){
            NSImage* tile=face(id,16,16);
            if(!tile)break;
            [tiles addObject:tile];
        }
        if(tiles.count==49)_cityGovernment.tiles=_cityCommerce.tiles=_cityIndustry.tiles=_cityAgriculture.tiles=_cityPopulation.tiles=tiles;
        _cityPopulation.walkers.faceArt=_cityPopulation.supplies.faceArt=face(1379,154,18);
        for(NSButton* control in @[_cityIndustry.down,_cityIndustry.up]){
            auto* arrow=(ImperialChromeButton*)control;
            const unsigned id=control==_cityIndustry.up?592:594;
            if((arrow.faceArt=face(id,24,24))){
                arrow.title=@"";arrow.faceArtHover=face(id+1,24,24);
            }
        }
        for(NSArray* group in _cityPalette.ministryOverlays.allValues)
            for(ImperialChromeButton* b in group)b.faceArt=_cityPopulation.supplies.faceArt;
    }
    _cityPalette.constructionReadout=_cityHoverLabel;
    [_cityPalette addSubview:_cityHoverLabel];
    _cityPalette.accessibilityIdentifier=@"original-city-palette";
    _cityPalette.safetyProvider=^NSArray<NSString*>*{
        EmperorAppDelegate* owner=weakSelf;
        if(!owner||!owner->_originalMapSurface)return nil;
        const auto* city=owner->_originalMapSurface->cityPlaybackState();
        if(!city||!city->buildingContext)return nil;
        return game_lab::citySafetyReport(*city->buildingContext);
    };
    _cityPalette.worshipProvider=^NSArray<NSString*>*{
        EmperorAppDelegate* owner=weakSelf;
        if(!owner||!owner->_originalMapSurface)return nil;
        const auto* city=owner->_originalMapSurface->cityPlaybackState();
        if(!city||!city->buildingContext||!city->buildingContext->religion)return nil;
        const auto& c=*city->buildingContext;
        const auto& worship=*c.religion;
        NSArray* groups=@[@"先祖",@"道教",@"佛教",@"儒学"];
        NSMutableArray* lines=[NSMutableArray array];
        NSString* hero=@"无";
        for(unsigned i=0;i<4;++i){
            const auto& group=worship.worship[i];
            NSString* state=!group.enabled?@"未开放":game_lab::originalBuildingStaffedHeroSanctuary(c,i)?@"运作中":@"无服务";
            [lines addObject:[NSString stringWithFormat:@"%@祭坛　%@",groups[i],state]];
            for(const auto& e:group.entries)if(e.status==2&&e.type>=0&&size_t(e.type)<[owner cityGoalNames].heroes.size())
                hero=@([owner cityGoalNames].heroes[size_t(e.type)].c_str());
        }
        NSString* last=@"尚未举行";
        if(worship.lastOfferingMonth&&c.scenarioMonths){
            const int age=*c.scenarioMonths-*worship.lastOfferingMonth;
            last=age>0?[NSString stringWithFormat:@"%d 个月前",age]:@"本月";
        }
        [lines addObject:[@"上次祭祀　" stringByAppendingString:last]];
        return @[@"祭坛与祭祀",[lines componentsJoinedByString:@"\n"],[@"在城中的英雄　" stringByAppendingString:hero]];
    };
    _cityPalette.supportProvider=^BOOL(NSInteger type){
        return cityConstructionSupportsType(type)?YES:NO;
    };
    _cityPalette.missionRefusalProvider=^NSString*(NSInteger type){
        EmperorAppDelegate* owner=weakSelf;
        const char* reason=(owner&&owner->_originalMapSurface)?game_lab::cityMissionConstructionRefusalText(
            owner->_originalMapSurface->missionConstructionRefusal(unsigned(type))):nullptr;
        return reason?[NSString stringWithUTF8String:reason]:nil;
    };
    _cityPalette.costProvider=^NSInteger(NSInteger type){
        EmperorAppDelegate* owner=weakSelf;if(!owner)return -1;
        const auto* city=owner->_originalMapSurface?owner->_originalMapSurface->cityPlaybackState():nullptr;
        if(!city||!city->buildingContext||!city->buildingContext->buildingModels)return -1;
        const auto model=city->buildingContext->buildingModels->find(uint16_t(type));
        return model==city->buildingContext->buildingModels->end()?-1:NSInteger(model->second[0]);
    };
    _cityPalette.onSelect=^(NSInteger type){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!owner->_cityConstructionTool)return;
        if(![owner->_cityConstructionTool selectItemWithTag:type]){
            owner->_cityPlaybackMessage="该建筑类型已在目录中显示，但放置处理器尚未接入。";
            [owner updateCityPlaybackStatusText];
            if(owner->_cityPalette)owner->_cityPalette.activeType=0;
            return;
        }
        [owner onCityConstructionTool:owner->_cityConstructionTool];
    };
    _cityPalette.onUserCategoryChange=^{
        EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        [owner cancelCityConstruction];
        if(owner->_cityOverlayMode>0){
            [owner->_cityOverlayPicker selectItemAtIndex:0];
            [owner onCityOverlayChanged:nil];
        }
    };
    _cityPalette.onHeading=^{
        EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        const auto category=owner->_cityPalette.selectedCategoryIndex;
        if(category==game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Religion)){
            [owner showCityHomage];return;
        }
        if(category==game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Government)){
            [owner dismissAuxiliaryCityPanelsExcept:owner->_cityGovernment.report];
            [owner->_cityGovernment showReport:owner->_originalMapSurface?owner->_originalMapSurface->cityPlaybackState():nullptr];
            [owner centerCityPanel:owner->_cityGovernment.report overMapViewport:YES];
            return;
        }
        if(category==game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Industry)){
            [owner->_cityIndustry openIndustryReport:nil];return;
        }
        [owner onCityAdvisors:nil];
        // The second 1 opens population history and the second 2 food
        // supply in Xia II. HYPOTHESIS(xia-ministry-reports) for tabs
        // still routed to a composite ministry report.
        static constexpr NSInteger reports[]={0,8,7,2,2,3,0,4,4,5,0,6};
        if(category>=0&&size_t(category)<std::size(reports))
            [owner->_cityAdvisorsPanel selectReportAtIndex:reports[category]];
    };
    _cityPalette.onTabContextHelp=^(NSInteger categoryIndex,NSView* anchor){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!anchor)return;
        const auto& categories=game_lab::originalBuildPaletteCategories();
        if(categoryIndex<0||size_t(categoryIndex)>=categories.size())return;
        const auto& cat=categories[size_t(categoryIndex)];
        static const char* const summaries[]={
            "铺设道路、路障与拆除设施，维持城市交通与街区秩序。",
            "建造普通住宅与豪华宅邸，并切换人口供应与行人覆盖层。",
            "规划农田、养殖、水渠与灌溉水泵，提供粮食与原料。",
            "兴建矿场、作坊、窑炉与伐木设施，管理劳工优先级与工资。",
            "建造集市、磨坊、仓库与贸易站，保障物资流通与对外贸易。",
            "配置水井、医馆、检查站与巡检署，防范火灾、坍塌与瘟疫。",
            "修建税务所、府衙与行政城，征收赋税并查看政务报告。",
            "兴建戏台、杂耍院与娱乐建筑，提升居民娱乐度与宅邸升级。",
            "建造祠堂、祖庙与道观/佛寺，点击标题可向先祖献祭。",
            "修建兵营、城墙、城门与塔楼，保卫城市免受外敌侵袭。",
            "布置花园、雕像、花树与住宅围墙，提升周边环境美观度。",
            "规划奇观与纪念建筑，需搭配劳工营与工会按阶段施工。"
        };
        const size_t idx=size_t(categoryIndex);
        NSString* hk=game_lab::cityMinistryKey(categoryIndex)?:@"无";
        const char* desc=idx<12?summaries[idx]:"营造类别说明。";
        NSString* title=[NSString stringWithFormat:@"%@部（快捷键：%@）",[NSString stringWithUTF8String:cat.name],hk];
        NSString* body=[NSString stringWithFormat:@"%@\n左键切换部门，切换后自动退出当前建造工具。",[NSString stringWithUTF8String:desc]];
        [owner showCityContextHelpTitle:title body:body forView:anchor];
    };
    _cityPalette.onToolContextHelp=^(NSInteger toolType,NSView* anchor){
        EmperorAppDelegate* owner=weakSelf;if(!owner||!anchor)return;
        if(toolType==game_lab::kFieldsGroup||toolType==game_lab::kFarmsGroup||
           toolType==game_lab::kShedsGroup||toolType==game_lab::kTreesGroup){
            const BOOL field=toolType==game_lab::kFieldsGroup;
            NSString* title=field?@"种植地":toolType==game_lab::kFarmsGroup?@"农舍":toolType==game_lab::kShedsGroup?@"加工棚":@"果树";
            NSString* body=field?@"选择本关可种植的作物。在对应农舍附近拖动划出田地，费用按格计算。":
                @"选择本关可用的项目，查看造价。让农舍和加工棚靠近相应的田地或树木，并接通道路。";
            [owner showCityContextHelpTitle:title body:body forView:anchor];
            return;
        }
        if(toolType==game_lab::kHuntingGroup){
            [owner showCityContextHelpTitle:@"渔猎" body:@"选择猎人帐篷或渔码头。在列表中查看本关可建的项目与费用。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kIrrigationGroup){
            [owner showCityContextHelpTitle:@"灌溉" body:@"点击展开水渠与水泵工具，将水源引入附近农田。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kIrrigationBack){
            [owner showCityContextHelpTitle:@"返回农林" body:@"返回农业与养殖部门工具列表。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kWorkshopGroup){
            [owner showCityContextHelpTitle:@"作坊" body:@"查看本关可建的作坊和造价。瓷窑需要粘土，织坊需要生丝。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kMarketsGroup){
            [owner showCityContextHelpTitle:@"集市" body:@"点击展开普通市场与大市场。建造集市后，可在「商业 → 店铺」中选择摊位填入空铺位。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kShopsGroup){
            [owner showCityContextHelpTitle:@"店铺" body:@"点击展开食品铺、麻布铺、陶瓷铺等摊位工具。选择后点击集市中的空铺位即可开设。" forView:anchor];
            return;
        }
        if(toolType==game_lab::kCommerceBack){
            [owner showCityContextHelpTitle:@"返回" body:@"关闭建筑列表，返回部门面板。" forView:anchor];
            return;
        }
        NSString* name=nil;
        for(const auto& item:cityConstructionItems)
            if(item.type==toolType){name=[NSString stringWithUTF8String:item.name];break;}
        if(!name){
            for(const auto& row:game_lab::originalBuildingCatalogRows())
                if(NSInteger(row.type)==toolType){name=[NSString stringWithUTF8String:row.nameZh];break;}
        }
        if(!name)name=[NSString stringWithFormat:@"建筑 %ld",(long)toolType];
        const NSInteger cost=[owner cityConstructionCostForType:toolType];
        NSMutableArray<NSString*>* lines=[NSMutableArray array];
        if(cost>=0)[lines addObject:[NSString stringWithFormat:@"建造费用：%ld 金",(long)cost]];
        if(owner->_originalMapSurface){
            if(const char* reason=game_lab::cityMissionConstructionRefusalText(
                owner->_originalMapSurface->missionConstructionRefusal(unsigned(toolType))))
                [lines addObject:[NSString stringWithFormat:@"当前不可建造：%@",[NSString stringWithUTF8String:reason]]];
        }
        if(!cityConstructionSupportsType(toolType))
            [lines addObject:@"放置处理器尚未接入。"];
        if(cityConstructionSupportsDrag(toolType))
            [lines addObject:@"左键点击或拖动连续建造，右键或 Esc 退出。"];
        else if(toolType==126)
            [lines addObject:@"左键连续放置，右键或 Esc 退出。"];
        else
            [lines addObject:@"左键放置；按 R 可旋转待建建筑朝向（如适用）；右键或 Esc 取消。"];
        [owner showCityContextHelpTitle:name body:[lines componentsJoinedByString:@"\n"] forView:anchor];
    };
    _cityPalette.categoryIconProvider=^NSImage*(NSInteger categoryIndex,NSInteger state){
        EmperorAppDelegate* owner=weakSelf;if(!owner)return nil;
        [owner ensureCityMinistryIcons];
        if(categoryIndex<0||categoryIndex>=NSInteger(owner->_cityMinistryIcons.count))return nil;
        NSArray* states=owner->_cityMinistryIcons[size_t(categoryIndex)];
        if(state<0||state>=NSInteger(states.count))return nil;
        id icon=states[size_t(state)];
        return icon==[NSNull null]?nil:(NSImage*)icon;
    };
    NSImage* (^paletteArt)(NSInteger,BOOL)=^NSImage*(NSInteger type,BOOL hover){
        const unsigned hoverID=hover?game_lab::originalPaletteHoverID(type):0;
        if(hover&&!hoverID)return nil;
        EmperorAppDelegate* owner=weakSelf;if(!owner)return nil;
        if(!owner->_cityBuildingArt)owner->_cityBuildingArt=[NSMutableDictionary dictionary];
        // Negative tags are already used by navigation; keep states separate.
        NSNumber* key=hover?@(0x10000+hoverID):@(type);
        id cached=owner->_cityBuildingArt[key];
        if(cached)return cached==[NSNull null]?nil:(NSImage*)cached;
        // Verified original interface bindings: Stage 52, and the manual's
        // elite housing selector. Otherwise use the building's own art
        // as a miniature, not a claimed match to its original menu record.
        const unsigned toolFace=game_lab::originalCityConstructionToolFace(type);
        const unsigned physicalID=hover?hoverID:toolFace?toolFace:game_lab::originalPaletteInterfaceID(type);
        NSImage* art=nil;
        if(physicalID&&owner->_media){
            const auto archive=owner->_media->sg3("DATA/China_Interface.sg3");
            if(physicalID<=archive.sprites.size()){
                const auto result=owner->_media->sprite(archive,physicalID-1,"DATA/China_Interface.555");
                if(result.image.valid()&&(!hover||(result.image.width==54&&result.image.height==53)))
                    art=imageFromPixels(result.image.width,result.image.height,result.image.pixelsBGRA);
            }
        }
        auto* resolver=!hover&&type>0?[owner cityPreviewResolver]:nil;
        if(!art&&resolver&&!toolFace){
            if(const auto sprite=resolver->resolve(uint16_t(type),0)){
                const auto pixels=sprite->composite();
                if(pixels.valid())art=imageFromPixels(pixels.width,pixels.height,pixels.pixelsBGRA);
            }
        }
        if(art||resolver)owner->_cityBuildingArt[key]=art?:[NSNull null];
        return art;
    };
    _cityPalette.buildingArtProvider=^NSImage*(NSInteger type){return paletteArt(type,NO);};
    _cityPalette.buildingHoverArtProvider=^NSImage*(NSInteger type){return paletteArt(type,YES);};
    [_originalMapView addSubview:_cityPalette];

    // Compact translucent one-line readout tucked inside the bottom-left of the
    // map canvas, so the map keeps the full 798x720 at 1024x768.
    _cityPlaybackStatus=[ImperialToastLabel labelWithString:@""];
    _cityPlaybackStatus.frame=NSMakeRect(6,height-hudHeight-24,std::max(40.0,width-sideWidth-12),18);
    _cityPlaybackStatus.drawsBackground=NO;
    _cityPlaybackStatus.bezeled=NO;_cityPlaybackStatus.bordered=NO;
    _cityPlaybackStatus.alignment=NSTextAlignmentCenter;
    _cityPlaybackStatus.hidden=YES;
    _cityPlaybackStatus.maximumNumberOfLines=1;
    _cityPlaybackStatus.usesSingleLineMode=YES;
    _cityPlaybackStatus.lineBreakMode=NSLineBreakByTruncatingTail;
    _cityPlaybackStatus.font=[NSFont systemFontOfSize:11.5 weight:NSFontWeightMedium];
    _cityPlaybackStatus.textColor=[NSColor colorWithCalibratedRed:1 green:.86 blue:.52 alpha:1];
    _cityPlaybackStatus.autoresizingMask=NSViewNotSizable;
    _cityPlaybackStatus.accessibilityIdentifier=@"original-city-status";[_originalMapView addSubview:_cityPlaybackStatus];
    _cityPausedBadge=[ImperialToastLabel labelWithString:@""];
    _cityPausedBadge.drawsBackground=NO;
    _cityPausedBadge.bezeled=NO;_cityPausedBadge.bordered=NO;
    _cityPausedBadge.alignment=NSTextAlignmentCenter;
    _cityPausedBadge.hidden=YES;
    _cityPausedBadge.maximumNumberOfLines=1;
    _cityPausedBadge.usesSingleLineMode=YES;
    _cityPausedBadge.font=[NSFont monospacedDigitSystemFontOfSize:11.5 weight:NSFontWeightSemibold];
    _cityPausedBadge.textColor=[NSColor colorWithCalibratedRed:1 green:.91 blue:.62 alpha:1];
    _cityPausedBadge.autoresizingMask=NSViewNotSizable;
    _cityPausedBadge.accessibilityIdentifier=@"original-city-paused-badge";
    [_originalMapView addSubview:_cityPausedBadge];
    // Crisp gold hairlines separate the HUD, the map canvas and the sidebar.
    NSMutableArray<NSView*>* hairlines=[NSMutableArray arrayWithCapacity:3];
    for(NSInteger index=0;index<3;++index){
        NSView* line=[[NSView alloc] initWithFrame:NSZeroRect];
        line.wantsLayer=YES;
        line.layer.backgroundColor=[NSColor colorWithCalibratedRed:.74 green:.60 blue:.32 alpha:.8].CGColor;
        [_originalMapView addSubview:line];
        [hairlines addObject:line];
    }
    _cityHairlines=[hairlines copy];

    // Developer/diagnostic controls remain available in their own panel.
    NSTextField* devTitle=[NSTextField labelWithString:@"原始地图 · 来源、地表标志与人工候选诊断"];
    devTitle.frame=NSMakeRect(20,devH-36,900,24);devTitle.font=[NSFont boldSystemFontOfSize:15];
    [self addCityDevView:devTitle];
    _originalMapFilter=[[NSTextField alloc] initWithFrame:NSMakeRect(20,devH-80,400,26)];
    _originalMapFilter.placeholderString=@"筛选来源名称或包内城市";_originalMapFilter.target=self;_originalMapFilter.action=@selector(onOriginalMapFilterChanged:);
    _originalMapFilter.accessibilityIdentifier=@"original-map-source-filter";[self addCityDevView:_originalMapFilter];
    _originalMapFilterApply=[NSButton buttonWithTitle:@"筛选来源" target:self action:@selector(onOriginalMapFilterChanged:)];
    _originalMapFilterApply.frame=NSMakeRect(430,devH-80,110,26);_originalMapFilterApply.accessibilityIdentifier=@"original-map-filter-apply";[self addCityDevView:_originalMapFilterApply];
    _originalMapBitPicker = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(550, devH - 80, 430, 28) pullsDown:NO];
    _originalMapBitPicker.menu.autoenablesItems=NO;
    [_originalMapBitPicker addItemWithTitle:@"完整标志值（诊断色，非原版调色板）"];
    for(int bit = 0; bit < 32; ++bit) {
        NSString* annotation = [NSString stringWithUTF8String:game_lab::originalMapFlagLabel(bit).c_str()];
        [_originalMapBitPicker addItemWithTitle:[NSString stringWithFormat:@"位 %d · 0x%08x · %@", bit, uint32_t(1) << bit, annotation]];
    }
    for(unsigned field=0;field<5;++field){
        [_originalMapBitPicker addItemWithTitle:[NSString stringWithUTF8String:game_lab::originalSaveFieldLabel(field).c_str()]];
        _originalMapBitPicker.lastItem.enabled=NO;
    }
    [_originalMapBitPicker addItemWithTitle:@"存储地表图素（MAP / PAK 城市）"];
    [_originalMapBitPicker selectItemAtIndex:38];
    _originalMapBitPicker.target = self; _originalMapBitPicker.action = @selector(onOriginalMapPlaneChanged:);
    _originalMapBitPicker.accessibilityIdentifier = @"original-map-plane"; [self addCityDevView:_originalMapBitPicker];
    _originalMapCrop = [NSButton checkboxWithTitle:@"已验证中心活动框裁剪（按地图外标志留空，保留边缘格）" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalMapCrop.frame = NSMakeRect(20, devH - 114, 560, 24);
    _originalMapCrop.state = NSControlStateValueOn;
    _originalMapCrop.accessibilityIdentifier = @"original-map-crop"; [self addCityDevView:_originalMapCrop];
    _originalMapSpatial=[NSButton checkboxWithTitle:@"等距空间（SAV 含已绑定建筑基座）" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalMapSpatial.frame=NSMakeRect(600,devH-114,380,24);
    _originalMapSpatial.accessibilityIdentifier=@"original-map-spatial";[self addCityDevView:_originalMapSpatial];
    _originalFigureSource=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(600,devH-80,160,28) pullsDown:NO];
    [_originalFigureSource addItemsWithTitles:@[@"Saved snapshot",@"post-load k=1"]];
    _originalFigureSource.target=self;_originalFigureSource.action=@selector(onOriginalFigureSourceChanged:);
    _originalFigureSource.enabled=NO;
    _originalFigureSource.accessibilityIdentifier=@"original-figure-render-source";[self addCityDevView:_originalFigureSource];
    NSTextField* cameraLabel=[NSTextField labelWithString:@"相机中心 · 活动格 X / Y"];
    cameraLabel.frame=NSMakeRect(20,devH-146,240,24);[self addCityDevView:cameraLabel];
    _originalMapCameraX=[[NSTextField alloc] initWithFrame:NSMakeRect(264,devH-148,104,26)];
    _originalMapCameraY=[[NSTextField alloc] initWithFrame:NSMakeRect(382,devH-148,104,26)];
    for(NSTextField* field in @[_originalMapCameraX,_originalMapCameraY]){field.target=self;field.action=@selector(onOriginalMapPlaneChanged:);[self addCityDevView:field];}
    _originalMapCameraX.accessibilityIdentifier=@"original-map-camera-x";_originalMapCameraY.accessibilityIdentifier=@"original-map-camera-y";
    _originalMapCameraApply=[NSButton buttonWithTitle:@"应用相机" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalMapCameraApply.frame=NSMakeRect(506,devH-148,100,26);
    _originalMapCameraApply.accessibilityIdentifier=@"original-map-camera-apply";[self addCityDevView:_originalMapCameraApply];
    _originalMapOutlines=[NSButton checkboxWithTitle:@"显示格轮廓" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalMapOutlines.frame=NSMakeRect(620,devH-146,150,24);
    _originalMapOutlines.state=NSControlStateValueOn;
    _originalMapOutlines.accessibilityIdentifier=@"original-map-outlines";[self addCityDevView:_originalMapOutlines];
    _originalMapCandidates=[NSButton checkboxWithTitle:@"候选补全（原版放置未验证）" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalMapCandidates.frame=NSMakeRect(620,devH-146,380,24);_originalMapCandidates.state=NSControlStateValueOn;
    _originalMapCandidates.accessibilityIdentifier=@"original-map-candidate-preview";[self addCityDevView:_originalMapCandidates];
    _originalMapInfo = [NSTextField wrappingLabelWithString:@"等待地图载入"];
    _originalMapInfo.frame = NSMakeRect(20, devH - 244, 960, 88);
    _originalMapInfo.maximumNumberOfLines = 6; _originalMapInfo.font = [NSFont systemFontOfSize:12];
    _originalMapInfo.accessibilityIdentifier = @"original-map-info"; [self addCityDevView:_originalMapInfo];
    NSTextField* cellLabel=[NSTextField labelWithString:@"SAV 查格 · 0基活动坐标 X / Y"];
    cellLabel.frame=NSMakeRect(20,devH-278,240,24);[self addCityDevView:cellLabel];
    _originalSaveCellX=[[NSTextField alloc] initWithFrame:NSMakeRect(264,devH-280,104,26)];
    _originalSaveCellY=[[NSTextField alloc] initWithFrame:NSMakeRect(382,devH-280,104,26)];
    for(NSTextField* field in @[_originalSaveCellX,_originalSaveCellY]){field.stringValue=@"0";field.target=self;field.action=@selector(onOriginalSaveCellChanged:);[self addCityDevView:field];}
    _originalSaveCellX.accessibilityIdentifier=@"original-save-cell-x";_originalSaveCellY.accessibilityIdentifier=@"original-save-cell-y";
    _originalSaveCellApply=[NSButton buttonWithTitle:@"查看六个原值" target:self action:@selector(onOriginalSaveCellChanged:)];
    _originalSaveCellApply.frame=NSMakeRect(506,devH-280,160,26);_originalSaveCellApply.accessibilityIdentifier=@"original-save-cell-apply";[self addCityDevView:_originalSaveCellApply];
    _originalBuildingLocate=[NSButton buttonWithTitle:@"定位建筑记录" target:self action:@selector(onOriginalBuildingLocate:)];
    NSTextField* slotLabel=[NSTextField labelWithString:@"建筑槽"];slotLabel.frame=NSMakeRect(680,devH-278,48,24);[self addCityDevView:slotLabel];
    _originalBuildingSlot=[[NSTextField alloc]initWithFrame:NSMakeRect(732,devH-280,58,26)];_originalBuildingSlot.accessibilityIdentifier=@"original-building-slot";_originalBuildingSlot.target=self;_originalBuildingSlot.action=@selector(onOriginalBuildingLocate:);[self addCityDevView:_originalBuildingSlot];
    _originalBuildingLocate.frame=NSMakeRect(800,devH-280,180,26);
    _originalBuildingLocate.accessibilityIdentifier=@"original-building-locate";_originalBuildingLocate.enabled=NO;[self addCityDevView:_originalBuildingLocate];
    _originalManualAdopt=[NSButton buttonWithTitle:@"使用 SG3 当前图素（人工候选）" target:self action:@selector(onOriginalManualAdopt:)];
    _originalManualVisible=[NSButton checkboxWithTitle:@"显示人工候选 · 锚点未验" target:self action:@selector(onOriginalMapPlaneChanged:)];
    _originalManualClear=[NSButton buttonWithTitle:@"清除" target:self action:@selector(onOriginalManualClear:)];
    _originalManualSave=[NSButton buttonWithTitle:@"保存本地候选" target:self action:@selector(onOriginalManualSave:)];
    NSButton* manualLoad=[NSButton buttonWithTitle:@"载入本地候选" target:self action:@selector(onOriginalManualLoad:)];
    NSArray* buttons=@[_originalManualAdopt,_originalManualVisible,_originalManualClear,_originalManualSave,manualLoad];NSArray* ids=@[@"original-manual-adopt",@"original-manual-visible",@"original-manual-clear",@"original-manual-save",@"original-manual-load"];
    const CGFloat bx[]={20,320,590,680,820},bw[]={290,260,80,130,160};for(NSUInteger i=0;i<buttons.count;++i){NSButton* b=buttons[i];b.frame=NSMakeRect(bx[i],devH-318,bw[i],26);b.accessibilityIdentifier=ids[i];[self addCityDevView:b];}
    _originalManualAdopt.enabled=NO;_originalManualSave.enabled=NO;_originalManualClear.enabled=NO;
    NSScrollView* unknownScroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(20,devH-428,960,100)];
    unknownScroll.hasVerticalScroller=YES;unknownScroll.borderType=NSBezelBorder;
    _originalMapUnknowns=[[NSTextView alloc] initWithFrame:unknownScroll.bounds];
    _originalMapUnknowns.editable=NO;_originalMapUnknowns.selectable=YES;
    _originalMapUnknowns.verticallyResizable=YES;_originalMapUnknowns.horizontallyResizable=NO;
    _originalMapUnknowns.font=[NSFont systemFontOfSize:12];
    _originalMapUnknowns.textContainer.widthTracksTextView=YES;
    _originalMapUnknowns.accessibilityIdentifier=@"original-map-unknown-cells";
    _originalMapUnknowns.accessibilityLabel=@"地表未覆盖格或SAV查格原值";
    unknownScroll.documentView=_originalMapUnknowns;[self addCityDevView:unknownScroll];
    [self layoutOriginalCityUI];
    [self onOriginalMapChanged:nil];
}
// Single source of truth for the playable original-city chrome. Called after
// setup, on every Tab 7 switch and on window resize so the FULL content height
// is reclaimed (the top navigation and audio bars are hidden in city play).
- (void)layoutOriginalCityUI {
    if(!_originalMapView||!_cityHudView||!_originalMapImage)return;
    const CGFloat width=_originalMapView.bounds.size.width;
    const CGFloat height=_originalMapView.bounds.size.height;
    if(width<2||height<2)return;
    // Exact DATA1024 geometry (docs/SG3.md Stage 51, China_Interface.sg3
    // 1221..1224), in AppKit bottom-left coordinates for a WxH content view:
    //   top bar      (0, H-40, W-226, 40)   = 798x40 at 1024x768
    //   map viewport (0, 8,    W-226, H-48) = 798x720
    //   lower trim   (0, 0,    W-226, 8)    = 798x8
    //   right panel  (W-226, 0, 226, H)     = 226x768 (458 upper + 310 lower art)
    const CGFloat hudHeight=40, sideWidth=226, trimHeight=8;
    const CGFloat sideX=std::max(0.0,width-sideWidth);
    const CGFloat hudW=sideX;
    const CGFloat hudY=height-hudHeight;
    const CGFloat contentTop=hudY;
    const CGFloat contentY=trimHeight;
    const CGFloat contentHeight=std::max(1.0,contentTop-contentY);
    const CGFloat mapWidth=std::max(1.0,sideX);
    // 3pt padding each side: 46pt ministry strip + 174pt building grid = 220.
    const CGFloat panelPad=3, innerX=sideX+panelPad, innerW=sideWidth-2*panelPad;

    _cityHudView.frame=NSMakeRect(0,hudY,hudW,hudHeight);
    _cityHudArtView.frame=_cityHudView.bounds;
    // The 798x8 edge record now textures the lower trim, not the top bar.
    _cityHudEdgeArtView.frame=NSZeroRect;_cityHudEdgeArtView.hidden=YES;
    _originalMapImage.frame=NSMakeRect(0,contentY,mapWidth,contentHeight);
    [self layoutCityHoverLabel];

    // Original single-row top bar (v1_01m / v3_02m): frameless 文件/选项/帮助 on
    // the left, then treasury, population and element/zodiac/date. There is no
    // transport cluster: pause and speed live in 选项 and on P / [ / ].
    // Full HUD controls occupy the wood band (y=18..38 from the top);
    // neither hover glows nor value glyphs cross the cornice.
    const CGFloat hudY0=2,hudH0=20,outer=6;
    CGFloat menuX=outer;
    for(NSButton* menu in @[_cityFileButton,_cityOptionsButton,_cityHelpButton]){
        menu.frame=NSMakeRect(menuX,hudY0,40,hudH0);
        menuX+=40+2;
    }
    const auto choice=[self pendingCityChoice];
    const BOOL choiceVisible=choice==game_lab::AppCampaignChoice::Proceed||
        choice==game_lab::AppCampaignChoice::EnterCity||choice==game_lab::AppCampaignChoice::Bankruptcy||
        choice==game_lab::AppCampaignChoice::CampaignComplete;
    // Parked transport: kept alive for menus, hotkeys and code paths only.
    for(NSView* parked in @[_cityPlayButton,_cityPauseButton,_cityStepButton,_citySpeedControl,_cityHUDSpeed]){
        parked.hidden=YES;parked.frame=NSMakeRect(hudW+4,hudY0,1,1);
    }
    _cityProceedButton.hidden=choice!=game_lab::AppCampaignChoice::Proceed;
    _cityEnterButton.hidden=choice!=game_lab::AppCampaignChoice::EnterCity&&
        choice!=game_lab::AppCampaignChoice::Bankruptcy&&choice!=game_lab::AppCampaignChoice::CampaignComplete;
    CGFloat statusRight=hudW-outer;
    if(choiceVisible){
        CGFloat x=hudW-outer;
        if(!_cityEnterButton.hidden){
            const CGFloat w=MIN(220.0,std::max(160.0,hudW*0.2));
            x-=w;_cityEnterButton.frame=NSMakeRect(x,hudY0,w,hudH0);
            x-=6;
        }
        if(!_cityProceedButton.hidden){
            const CGFloat w=MIN(150.0,std::max(116.0,hudW*0.15));
            x-=w;_cityProceedButton.frame=NSMakeRect(x,hudY0,w,hudH0);
            x-=6;
        }
        statusRight=x;
    }
    // The archived Qin row places cash near x=200, population near x=300,
    // and the element/head/animal near x=380/406/448. The date follows far
    // right, bounded by the map-width bar and any live campaign action.
    const CGFloat minStatusX=NSMaxX(_cityHelpButton.frame)+12;
    const CGFloat statusLeft=std::max(minStatusX,std::min<CGFloat>(200,statusRight-414));
    const CGFloat room=std::max<CGFloat>(0,statusRight-statusLeft);
    const CGFloat scale=std::clamp<CGFloat>(room/414,0,1);
    const auto valueFrame=[&](CGFloat x,CGFloat w){
        return NSMakeRect(statusLeft+x*scale,hudY0,w*scale,hudH0);
    };
    const BOOL widescreenHud=room>592.0;
    const CGFloat popExtra=widescreenHud?16.0:0.0;
    _cityHUDTreasury.frame=valueFrame(0,96);
    _cityHUDPopulation.frame=valueFrame(100,72+popExtra);
    _cityHUDYearElement.frame=valueFrame(178+popExtra,24);
    _cityHUDYearSprite.frame=NSMakeRect(statusLeft+(206+popExtra)*scale,2,32*scale,24);
    _cityHUDYearAnimal.frame=valueFrame(246+popExtra,24);
    const CGFloat dateWidth=136*scale;
    const CGFloat dateRight=widescreenHud?std::min(statusRight,statusLeft+640.0):statusRight;
    _cityHUDDate.frame=NSMakeRect(dateRight-dateWidth,hudY0,dateWidth,hudH0);
    _cityHUDDate.alignment=NSTextAlignmentRight;

    // Right-hand action rail. Keep the four proven actions in their positions;
    // original map rotation is not implemented, and music belongs in 选项. Save/load/main menu live in 文件,
    // taxes/trade/labor in 大臣 and 选项; their buttons stay parked for code paths.
    const CGFloat lowerArtH=310.0;
    const CGFloat railGap=4,globalH=40,utilityH=33;
    const CGFloat globalY=railGap;
    const CGFloat secondaryY=globalY;
    const CGFloat minimapY=globalY+globalH+railGap;
    const CGFloat minimapH=std::max(120.0,lowerArtH-minimapY-game_lab::cityMinimapUtilityClearance);
    const CGFloat utilityY=minimapY+minimapH;
    const CGFloat paletteY=utilityY+utilityH+3.0; // at 768pt: shelf ends y=425, controls start y=428
    const CGFloat paletteH=std::max(120.0,height-railGap-paletteY);

    // CH Qin I: native faces start at x=814,851,895,938,976 and y=734
    // in the 1024x768 view. Keep the full 40pt hit height around 28pt art;
    // equal-width columns would shrink the compass and shift its neighbours.
    NSArray<NSButton*>* originalActions=@[_cityGoalsButton,_cityMapRotateButton,
        _cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton];
    static constexpr CGFloat offsets[]={16,53,97,140,178}, widths[]={36,44,43,38,38};
    for(NSUInteger i=0;i<originalActions.count;++i)
        originalActions[i].frame=NSMakeRect(sideX+offsets[i],0,widths[i],globalH);
    _cityMusicButton.hidden=YES;
    _cityMusicButton.frame=NSMakeRect(width+4,globalY,1,1);
    CGFloat sx=width+8;
    for(NSButton* button in @[_cityTaxesButton,_cityTradeButton,_cityLaborButton,
            _citySaveButton,_cityLoadButton,_cityMenuButton]){
        button.frame=NSMakeRect(sx,secondaryY,1,1);button.hidden=YES;sx+=2;
    }
    _cityMinimap.frame=NSMakeRect(innerX,minimapY,innerW,minimapH);
    // No zoom buttons over the minimap: zoom stays on the wheel and =/- keys.
    _cityZoomInButton.frame=NSMakeRect(width+20,minimapY,1,1);
    _cityZoomOutButton.frame=NSMakeRect(width+22,minimapY,1,1);
    _cityZoomInButton.hidden=YES;
    _cityZoomOutButton.hidden=YES;
    // Archived Chinese Qin I window: five native 33pt faces, starting at
    // (854,428) from the top-left of the 1024×768 content, 34pt pitch.
    NSArray<NSButton*>* utilities=@[_cityRoadButton,_cityRoadblockButton,_cityClearButton,
        _cityUndoButton,_cityLastEventButton];
    for(NSUInteger i=0;i<utilities.count;++i)
        utilities[i].frame=NSMakeRect(sideX+56+34*i,utilityY,33,utilityH);
    _cityPalette.frame=NSMakeRect(innerX,paletteY,innerW,paletteH);
    // Parked developer buttons keep working from menus/code but never draw.
    _cityDevButton.frame=NSMakeRect(width+4,secondaryY,1,1);
    _cityNativeButton.frame=NSMakeRect(width+6,secondaryY,1,1);
    _cityDevButton.hidden=YES;
    _cityNativeButton.hidden=YES;

    _originalMapPicker.frame=NSMakeRect(width+4,contentTop-24,innerW,24);
    _originalMapPicker.alphaValue=0.0;
    // Keep the full-height 226pt silhouette. The inset lower wood plate,
    // radar compartment and both control rows share the same 220pt edges.
    // The upper asset keeps the 18pt roof strip at its original height.
    _citySidebarBackdrop.frame=NSMakeRect(sideX,0,sideWidth,height);
    _citySidebarLowerArtView.frame=NSMakeRect(innerX,0,innerW,std::max(1.0,lowerArtH));
    _citySidebarUpperArtView.frame=NSMakeRect(sideX,lowerArtH,sideWidth,std::max(1.0,height-lowerArtH));
    // There is no gutter between the 798pt map and the 226pt panel in the
    // original layout, so the 16x600 pillar and gold hairlines are not drawn.
    _citySidebarPillarArtView.frame=NSZeroRect;_citySidebarPillarArtView.hidden=YES;
    _cityStatusBar.frame=NSMakeRect(0,0,mapWidth,trimHeight);
    _cityBottomTrimArtView.frame=_cityStatusBar.bounds;
    // Outcome banner card stays strictly inside the map viewport below the 40pt
    // top bar so _cityProceedButton / _cityEnterButton remain clickable.
    if(_cityOutcomeBanner){
        _cityOutcomeBanner.frame=NSMakeRect(0,contentY,mapWidth,contentHeight);
        [_cityOutcomeBanner setNeedsLayout:YES];
    }
    [self layoutCityToast];
    [self layoutCityPausedBadge];
    for(NSView* line in _cityHairlines){line.frame=NSZeroRect;line.hidden=YES;}
    // Backing construction popup stays active for tests/placement but is
    // transparent and parked outside the visible sidebar.
    _cityConstructionTool.frame=NSMakeRect(width+4,contentY,1,1);
    _cityConstructionTool.alphaValue=0.0;
    [_cityPalette setNeedsLayout:YES];
    [self updateOriginalCityCameraForViewport];
}
- (void)onCityReturnHome:(id)sender {
    (void)sender;
    if(![self confirmCityExit:@"返回主菜单"])return;
    // A discarded city remains available to developer tabs. Do not ask
    // again at title-screen quit unless it is actually edited again.
    if(_cityPlayback)_cityCleanRevision=_originalMapSurface->worldRevision();
    if(_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)[self onCityPause:nil];
    [self showTab:0];
    [_window makeKeyAndOrderFront:nil];
}
- (void)onCitySelectToolType:(id)sender {
    const NSInteger type=[sender isKindOfClass:[NSMenuItem class]]?[(NSMenuItem*)sender tag]
        :[sender isKindOfClass:[NSButton class]]?[(NSButton*)sender tag]:0;
    if(type==0||!_cityConstructionTool)return;
    if([sender isKindOfClass:[NSButton class]]&&
       (sender==_cityRoadButton||sender==_cityRoadblockButton||sender==_cityClearButton)&&
       _cityConstructionTool.selectedItem.tag==type){
        [self cancelCityConstruction];
        return;
    }
    if(![_cityConstructionTool selectItemWithTag:type])return;
    [self onCityConstructionTool:_cityConstructionTool];
}
- (void)onCityMenuSpeed:(id)sender {
    (void)sender;
    const NSInteger index=[sender isKindOfClass:[NSMenuItem class]]?[(NSMenuItem*)sender tag]:0;
    if(index>=10){[self setCitySpeedPercent:int(index)];return;}
    _citySpeedControl.selectedSegment=std::max<NSInteger>(0,std::min<NSInteger>(2,index));
    [self onCitySpeedChanged:_citySpeedControl];
}
// 文件 menu: the only player surface for save / load / return / main menu.
// Item enablement mirrors the parked backing buttons' live state.
- (NSMenu*)cityFileMenu {
    NSMenu* menu=[[NSMenu alloc] initWithTitle:@"文件"];
    menu.autoenablesItems=NO;
    const struct {NSString* title;SEL action;NSButton* mirror;} items[]={
        {@"保存城市…",@selector(onWorldSave:),_citySaveButton},
        {@"读取存档…",@selector(onWorldOpen:),_cityLoadButton},
        {@"返回旧城续玩…",@selector(onReturnSavedCity:),nil},
        {@"返回主菜单",@selector(onCityReturnHome:),_cityMenuButton}};
    for(const auto& item:items){
        NSMenuItem* entry=[[NSMenuItem alloc] initWithTitle:item.title action:item.action keyEquivalent:@""];
        entry.target=self;entry.enabled=item.mirror?item.mirror.enabled:YES;[menu addItem:entry];
    }
    return menu;
}
- (void)onCityFileMenu:(id)sender {
    NSMenu* menu=[self cityFileMenu];
    NSView* view=[sender isKindOfClass:[NSView class]]?(NSView*)sender:nil;
    if(view)[menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,view.isFlipped?NSHeight(view.bounds)+2.0:-2.0) inView:view];
}
// 选项 menu: pause/resume (P), single step, 1x/2x/4x speed ([ / ]) plus the
// in-game music and the advisor sub-panels.
- (NSMenu*)cityOptionsMenu {
    NSMenu* menu=[[NSMenu alloc] initWithTitle:@"选项"];
    menu.autoenablesItems=NO;
    const BOOL playing=_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    const BOOL waiting=[self pendingCityChoice]!=game_lab::AppCampaignChoice::None;
    NSMenuItem* toggle=[[NSMenuItem alloc] initWithTitle:playing?@"暂停 (P)":@"继续 (P)"
        action:playing?@selector(onCityPause:):@selector(onCityPlay:) keyEquivalent:@""];
    toggle.target=self;toggle.enabled=!waiting;[menu addItem:toggle];
    NSMenuItem* step=[[NSMenuItem alloc] initWithTitle:@"单步" action:@selector(onCityStep:) keyEquivalent:@""];
    step.target=self;step.enabled=!waiting;[menu addItem:step];
    NSMenu* speeds=[[NSMenu alloc] initWithTitle:@"速度"];
    NSArray<NSString*>* labels=@[@"1×",@"2×",@"4×"];
    for(NSInteger i=0;i<3;++i){
        NSMenuItem* entry=[[NSMenuItem alloc] initWithTitle:labels[NSUInteger(i)]
            action:@selector(onCityMenuSpeed:) keyEquivalent:@""];
        entry.tag=i;entry.target=self;
        entry.state=_citySpeedControl.selectedSegment==i?NSControlStateValueOn:NSControlStateValueOff;
        [speeds addItem:entry];
    }
    [speeds addItem:[NSMenuItem separatorItem]];
    for(int percent=100;percent>=10;percent-=10){
        NSMenuItem* entry=[[NSMenuItem alloc] initWithTitle:[NSString stringWithFormat:@"%d%%",percent]
            action:@selector(onCityMenuSpeed:) keyEquivalent:@""];
        entry.tag=percent;entry.target=self;
        entry.state=_cityPlayback&&_cityPlayback->speedPercent()==percent?NSControlStateValueOn:NSControlStateValueOff;
        [speeds addItem:entry];
    }
    NSMenuItem* speedItem=[[NSMenuItem alloc] initWithTitle:@"速度 ([ / ])" action:nil keyEquivalent:@""];
    speedItem.submenu=speeds;[menu addItem:speedItem];
    NSMenuItem* overlays=[[NSMenuItem alloc] initWithTitle:@"地图覆盖层" action:nil keyEquivalent:@""];
    overlays.enabled=_cityOverlayPicker.enabled;
    NSMenu* overlayMenu=[[NSMenu alloc] initWithTitle:overlays.title];
    overlayMenu.autoenablesItems=NO;
    for(NSMenuItem* choice in _cityOverlayPicker.itemArray){
        NSMenuItem* entry=[[NSMenuItem alloc] initWithTitle:choice.title action:@selector(onCityOverlayMenuSelection:) keyEquivalent:@""];
        entry.target=self;entry.tag=[_cityOverlayPicker indexOfItem:choice];entry.enabled=_cityOverlayPicker.enabled;
        entry.state=entry.tag==_cityOverlayPicker.indexOfSelectedItem?NSControlStateValueOn:NSControlStateValueOff;
        [overlayMenu addItem:entry];
    }
    overlays.submenu=overlayMenu;[menu addItem:overlays];
    NSMenuItem* infrastructure=[[NSMenuItem alloc] initWithTitle:@"基础设施工具" action:@selector(onCityInfrastructureMenu:) keyEquivalent:@""];
    infrastructure.target=self;infrastructure.enabled=_cityPalette!=nil;
    [menu addItem:infrastructure];
    // Mouse-accessible equivalents of R and right-click/Esc without adding
    // text buttons to the original five-icon utility strip.
    const auto* selectedTool=selectedConstruction(_cityConstructionTool);
    NSMenuItem* rotate=[[NSMenuItem alloc] initWithTitle:@"旋转待建建筑 (R)"
        action:@selector(onCityRotate:) keyEquivalent:@""];
    rotate.target=self;
    rotate.enabled=!waiting&&_originalMapResult.terrain.valid()&&selectedTool&&
        !selectedTool->clearing;
    [menu addItem:rotate];
    NSMenuItem* cancel=[[NSMenuItem alloc] initWithTitle:@"取消建造 (Esc)"
        action:@selector(onCityCancelConstruction:) keyEquivalent:@""];
    cancel.target=self;cancel.enabled=!waiting&&selectedTool;
    [menu addItem:cancel];

    [menu addItem:[NSMenuItem separatorItem]];
    const struct {NSString* title;SEL action;NSButton* mirror;} items[]={
        {@"音乐",@selector(onCityMusic:),_cityMusicButton},
        {@"大臣",@selector(onCityAdvisors:),_cityAdvisorsButton},
        {@"税/薪",@selector(onCityTaxesWages:),_cityTaxesButton},
        {@"贸易",@selector(onCityTradeGifts:),_cityTradeButton},
        {@"劳工",@selector(onCityLaborPriorities:),_cityLaborButton}};
    for(const auto& item:items){
        NSMenuItem* entry=[[NSMenuItem alloc] initWithTitle:item.title action:item.action keyEquivalent:@""];
        entry.target=self;entry.enabled=item.mirror?item.mirror.enabled:YES;
        if(item.action==@selector(onCityMusic:))
            entry.state=_media&&_media->musicPlaying()?NSControlStateValueOn:NSControlStateValueOff;
        [menu addItem:entry];
        if(item.action==@selector(onCityMusic:)){
            NSMenuItem* channels=[[NSMenuItem alloc] initWithTitle:@"声音选项…" action:@selector(onCitySoundOptions:) keyEquivalent:@""];
            channels.target=self;channels.enabled=bool(_media);[menu addItem:channels];
            NSMenuItem* sfxItem=[[NSMenuItem alloc] initWithTitle:@"音效开关" action:@selector(onCitySfxToggle:) keyEquivalent:@""];
            sfxItem.target=self;
            sfxItem.state=(_media&&_media->sfxEnabled())?NSControlStateValueOn:NSControlStateValueOff;
            [menu addItem:sfxItem];
            NSMenuItem* volItem=[[NSMenuItem alloc] initWithTitle:@"音量调节" action:nil keyEquivalent:@""];
            NSMenu* volMenu=[[NSMenu alloc] initWithTitle:@"音量调节"];
            const double curGain=_media?_media->audioGain():0.0;
            const BOOL isMuted=!_media||_media->muted();
            const struct {NSString* title;NSInteger pct;} presets[]={
                {@"100%",100},{@"75%",75},{@"50%",50},{@"25%",25},{@"静音",0}};
            for(const auto& p:presets){
                NSMenuItem* entryVol=[[NSMenuItem alloc] initWithTitle:p.title action:@selector(onCityVolumePreset:) keyEquivalent:@""];
                entryVol.target=self;entryVol.tag=p.pct;
                if(p.pct==0)entryVol.state=isMuted?NSControlStateValueOn:NSControlStateValueOff;
                else if(!isMuted&&std::abs(curGain-double(p.pct)/100.0)<0.06)entryVol.state=NSControlStateValueOn;
                [volMenu addItem:entryVol];
            }
            volItem.submenu=volMenu;
            [menu addItem:volItem];
        }
    }
    return menu;
}
- (void)onCitySoundOptions:(id)sender {
    (void)sender;if(!_media)return;
    const bool resume=_cityPlaybackTimer&&_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    if(resume)[self stopCityPlaybackTimer];
    auto* panel=[[OriginalSoundOptionsPanel alloc] initWithMix:_media->audioMix() art:[self cityPanelArt]];
    panel.preview=^(NSInteger channel,game_lab::AudioMix mix){
        const char* paths[]={"","Audio/Voice/Walker/schl_e1.wav","Audio/Wavs/place_building.wav","Audio/Ambient/Layer1/cricket.wav"};
        if(channel>0&&channel<4&&self->_media)self->_media->previewSfx(paths[channel],mix[channel]);
    };
    if([self presentCityCommandPanel:panel]==NSModalResponseOK&&_media){
        _media->setAudioMix(panel.selection);
        [self refreshAudioStatus];
    }
    if(resume&&_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)
        [self startCityPlaybackTimer];
}
- (void)onCitySfxToggle:(id)sender {
    (void)sender;
    if(!_media)return;
    _media->setSfxEnabled(!_media->sfxEnabled());
    [self refreshAudioStatus];
}
- (void)onCityVolumePreset:(NSMenuItem*)sender {
    if(!_media||!sender)return;
    if(sender.tag<=0){
        _media->setMuted(true);
    }else{
        const double vol=std::clamp(double(sender.tag)/100.0,0.0,1.0);
        if(_volumeSlider)_volumeSlider.doubleValue=vol;
        _media->setVolume(vol);
        if(_media->muted())_media->setMuted(false);
    }
    [self refreshAudioStatus];
}
- (void)onCityOptionsMenu:(id)sender {
    NSMenu* menu=[self cityOptionsMenu];
    NSView* view=[sender isKindOfClass:[NSView class]]?(NSView*)sender:nil;
    if(view)[menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,view.isFlipped?NSHeight(view.bounds)+2.0:-2.0) inView:view];
}
- (void)onCityHelpMenu:(id)sender {
    NSMenu* menu=[[NSMenu alloc] initWithTitle:@"帮助"];
    if(_campaignStories.empty()&&_media)_campaignStories=_media->text("EmperorMM.txt");
    if(cityHasHelp(_campaignStories)){
        NSMenuItem* topics=[[NSMenuItem alloc] initWithTitle:@"帮助主题…" action:@selector(onCityHelpTopics:) keyEquivalent:@""];
        topics.target=self;[menu addItem:topics];
    }
    NSMenuItem* controls=[[NSMenuItem alloc] initWithTitle:@"控制说明…" action:@selector(onCityControlsHelp:) keyEquivalent:@""];
    controls.target=self;[menu addItem:controls];
    if([self currentLessonIndex]){
        NSMenuItem* lesson=[[NSMenuItem alloc] initWithTitle:@"本关教学…" action:@selector(onCityLesson:) keyEquivalent:@""];
        lesson.target=self;[menu addItem:lesson];
    }
    NSMenuItem* intro=[[NSMenuItem alloc] initWithTitle:@"播放片头动画" action:@selector(onPlayIntroBink:) keyEquivalent:@""];
    intro.target=self;[menu addItem:intro];
    NSView* view=[sender isKindOfClass:[NSView class]]?(NSView*)sender:nil;
    if(view)[menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(0,view.isFlipped?NSHeight(view.bounds)+2.0:-2.0) inView:view];
}
- (void)onCityHelpTopics:(id)sender {
    [self showCityHelpTopic:0 sender:sender];
}
- (void)showCityHelpTopic:(unsigned)topic sender:(id)sender {
    if(_campaignStories.empty()&&_media)_campaignStories=_media->text("EmperorMM.txt");
    auto* panel=[[OriginalCityHelpPanel alloc] initWithArt:[self cityPanelArt] lines:_campaignStories];
    if(!panel){[self onCityControlsHelp:sender];return;}
    if(topic)[panel openFromInspection:topic];
    const bool resume=_cityPlaybackTimer&&_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    if(resume)[self stopCityPlaybackTimer];
    // Hide the inspection while reading, retaining its uncommitted controls.
    NSWindow* owner=NSApp.modalWindow;
    const BOOL replace=topic&&[owner isKindOfClass:OriginalStoragePanel.class]&&owner.visible;
    if(replace)[owner orderOut:nil];
    [self presentCityCommandPanel:panel];
    if(replace)[owner makeKeyAndOrderFront:nil];
    if(resume&&_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)
        [self startCityPlaybackTimer];
}
- (void)onCityControlsHelp:(id)sender {
    (void)sender;
    NSAlert* alert=makeImperialAlert();
    alert.messageText=@"城市控制";
    alert.informativeText=@"左键建造 / 右键取消或查看 · R 旋转 · P 暂停 · 空格切换叠加层 · [/] 调速 · 方向键或边缘移图 · 1-9/0/- 切换营造类别";
    [alert addButtonWithTitle:@"确定"];
    styleImperialAlert(alert);
    [alert runModal];
}
// The original manual (p. 16) distinguishes right-click help on the control
// panel from right-click actions on the city map. Opening help is read-only.
- (void)showCityContextHelpTitle:(NSString*)titleText body:(NSString*)bodyText forView:(NSView*)anchor {
    if(!anchor||!anchor.window)return;
    [_cityToolHelpPopover close];
    NSPopover* help=[[NSPopover alloc] init];
    help.behavior=NSPopoverBehaviorTransient;
    help.animates=NO;
    help.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    NSViewController* controller=[[NSViewController alloc] init];
    const CGFloat width=304.0,innerW=268.0;
    NSFont* bodyFont=OriginalAdvisorFont(12.5,NO);
    NSMutableParagraphStyle* bodyPara=[[NSMutableParagraphStyle alloc] init];
    bodyPara.lineSpacing=3.5;
    NSDictionary* bodyAttrs=@{
        NSFontAttributeName:bodyFont,
        NSForegroundColorAttributeName:OriginalAdvisorIvoryColor(),
        NSParagraphStyleAttributeName:bodyPara};
    const NSRect measured=[(bodyText?:@"") boundingRectWithSize:NSMakeSize(innerW,400.0)
        options:NSStringDrawingUsesLineFragmentOrigin|NSStringDrawingUsesFontLeading
        attributes:bodyAttrs];
    const CGFloat bodyH=std::max<CGFloat>(48.0,std::ceil(NSHeight(measured))+8.0);
    const CGFloat panelH=bodyH+94.0;
    OriginalAdvisorBackdropView* panel=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(0,0,width,panelH)];
    panel.art=[self cityPanelArt];

    NSTextField* title=[NSTextField labelWithString:titleText?:@"说明"];
    title.accessibilityIdentifier=@"city-tool-help-title";
    title.font=OriginalAdvisorFont(14.5,YES);
    title.textColor=OriginalAdvisorBrightGoldColor();
    title.frame=NSMakeRect(18,panelH-36,innerW,22);
    ImperialInstallCenteredCell(title,0.0);
    [panel addSubview:title];

    NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(18,panelH-42,innerW,1)];
    rule.wantsLayer=YES;
    rule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.48].CGColor;
    [panel addSubview:rule];

    NSTextField* body=[NSTextField wrappingLabelWithString:@""];
    body.attributedStringValue=[[NSAttributedString alloc] initWithString:(bodyText?:@"") attributes:bodyAttrs];
    body.frame=NSMakeRect(18,46,innerW,bodyH);
    [panel addSubview:body];

    ImperialChromeButton* close=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(width-94,12,76,26)];
    close.title=@"关闭";
    close.chromeFontSize=12.5;
    close.prominent=YES;
    if(bindCityPanelButton(close,panel.art,545))close.frame=NSMakeRect(width-36,13,24,24);
    close.target=help;
    close.action=@selector(performClose:);
    close.keyEquivalent=@"\e";
    [panel addSubview:close];

    controller.view=panel;
    help.contentViewController=controller;
    help.contentSize=panel.frame.size;
    _cityToolHelpPopover=help;
    [help showRelativeToRect:anchor.bounds ofView:anchor preferredEdge:NSRectEdgeMinX];
}
- (void)showCityToolHelpFor:(ImperialChromeButton*)button {
    if(!button.window)return;
    NSString* title=nil;
    NSString* body=nil;
    if(button==_cityRoadButton){
        title=@"铺设道路";
        body=@"左键点击铺一格，拖动可连续铺路。\n在地图上点右键会退出铺路，已铺道路保留。";
    }else if(button==_cityClearButton){
        title=@"拆除";
        body=@"左键点击或拖框拆除，橙色范围内的格子将受影响。\n松开左键才执行；拖动时可按 Esc 或右键取消。";
    }else if(button==_cityRoadblockButton){
        title=@"路障";
        body=@"路障只能建在已有道路格上，不会改变道路本身。它限制巡游行人与商贩通过该格，使服务集中在指定街区；左键可连续放置，右键或 Esc 退出。";
    }else if(button==_cityUndoButton){
        title=@"撤销建造 (Cmd+Z)";
        body=@"撤回上一次尚未推进模拟的道路或建筑放置，并全额退还花费。";
    }else if(button==_cityLastEventButton){
        title=@"定位最新事件";
        body=@"将镜头移动至最近一次发生火灾等城市警报的位置。";
    }else if(button==_cityGoalsButton){
        title=@"任务目标";
        body=@"查看当前关卡的各项胜利指标、目标数值与完成进度。";
    }else if(button==_cityMapRotateButton){
        title=@"旋转地图视角";
        body=@"暂不支持旋转地图视角；按 R 键可旋转待建建筑朝向。";
    }else if(button==_cityAdvisorsButton){
        title=@"城市概况 / 大臣";
        body=@"打开大臣汇总面板，查看财政、人口、税率、工资与各行业劳工优先级。";
    }else if(button==_cityEmpireButton){
        title=@"帝国地图";
        body=@"查看帝国各城邦、贸易路线，并派遣使者开通贸易或赠送礼物。";
    }else if(button==_cityNoticesButton){
        title=@"城市消息";
        body=@"查看与处理年贡请求、使者通知和城市重要事件记录。";
    }else return;
    [self showCityContextHelpTitle:title body:body forView:button];
}
- (void)onCityCancelConstruction:(id)sender {
    (void)sender;[self cancelCityConstruction];
}
- (void)onOriginalMapFilterChanged:(id)sender {
    (void)sender;const NSInteger previous=_originalMapPicker.indexOfSelectedItem;
    const size_t old=previous>=0&&size_t(previous)<_originalMapVisibleSources.size()?_originalMapVisibleSources[size_t(previous)]:_originalMapSources.size();
    _originalMapVisibleSources=game_lab::originalMapSourceMatches(_originalMapSources,_originalMapFilter.stringValue.UTF8String);
    [_originalMapPicker removeAllItems];NSInteger selected=0;
    for(size_t i=0;i<_originalMapVisibleSources.size();++i){const auto source=_originalMapVisibleSources[i];[_originalMapPicker addItemWithTitle:[NSString stringWithUTF8String:_originalMapSources[source].label.c_str()]];if(source==old)selected=NSInteger(i);}
    if(_originalMapVisibleSources.empty())[_originalMapPicker addItemWithTitle:@"没有匹配的来源"];
    [_originalMapPicker selectItemAtIndex:selected];[self onOriginalMapChanged:nil];
}
- (void)onOriginalMapChanged:(id)sender {
    (void)sender;[self resetCityPlayback];const bool priorSurface=_originalMapSurface&&_originalMapSurface->available(); _originalMapResult = {}; _originalMapImage.image = nil;
    _originalMapUnknowns.string=@"地图来源已切换；等待新地表结果，不沿用旧坐标。";
    _originalMapImage.accessibilityLabel = @"没有显示地形网格";
    if(_cityMinimap)[_cityMinimap clearTerrain];
    [self updateOriginalCityHUD];
    const NSInteger index = _originalMapPicker.indexOfSelectedItem;
    _originalManualCandidate.reset();_originalSelectedSlot.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualAdopt.enabled=NO;_originalManualSave.enabled=NO;_originalManualClear.enabled=NO;_originalManualMessage.clear();_originalSaveRevision=0;_originalSourceRelative.clear();_originalBuildingSlot.stringValue=@"";
    if(_cityGoalThreshold)_cityGoalThreshold.stringValue=@"";
    if(_cityGoalsText)_cityGoalsText.string=@"来源已改变；请选择SAV并重新输入核实后的比较阈值。";
    _originalMapSourceInfo.clear();_originalMapPackageSummary=NO;_originalSaveLayers.reset();_originalSaveBuildings.reset();_originalBuildingLocate.enabled=NO;
    [_originalFigureSource selectItemAtIndex:0];_originalFigureSource.enabled=NO;
    _originalSaveCellX.stringValue=@"0";_originalSaveCellY.stringValue=@"0";
    _originalSaveCellX.enabled=NO;_originalSaveCellY.enabled=NO;_originalSaveCellApply.enabled=NO;
    _originalMapSurface->clear();
    [_originalMapBitPicker itemAtIndex:38].enabled=NO;
    for(NSInteger field=33;field<38;++field)[_originalMapBitPicker itemAtIndex:field].enabled=NO;
    if(index < 0 || static_cast<size_t>(index) >= _originalMapVisibleSources.size()) {
        [_originalMapBitPicker selectItemAtIndex:0];_originalMapInfo.stringValue=@"没有匹配的地图来源";_originalMapUnknowns.string=@"没有匹配来源；图像和坐标已清空。";
        _originalMapCandidates.enabled=NO;_originalMapCandidates.hidden=YES;_originalMapCameraX.enabled=NO;_originalMapCameraY.enabled=NO;_originalMapCameraApply.enabled=NO;[self updateCityPlaybackStatusText];return;
    }
    const size_t sourceIndex=_originalMapVisibleSources[static_cast<size_t>(index)];
    _originalSourceRelative=_originalMapSources[sourceIndex].relativePath;
    auto selection = _media->originalMapSource(_originalMapSources[sourceIndex]);
    _originalSaveRevision=selection.saveRevision;
    _originalMapResult = std::move(selection.map);
    _originalMapSourceInfo = std::move(selection.sourceInfo);
    _originalMapPackageSummary = selection.packageSummary;
    if(_cityMinimap)[_cityMinimap installTerrain:_originalMapResult.terrain];
    _originalSaveLayers=std::move(selection.saveLayers);_originalSaveBuildings=std::move(selection.saveBuildings);
    _originalBuildingLocate.enabled=_originalSaveBuildings&&!_originalSaveBuildings->footprints.empty();
    _originalBuildingSlot.enabled=_originalBuildingLocate.enabled;if(_originalBuildingLocate.enabled)_originalBuildingSlot.stringValue=[NSString stringWithFormat:@"%zu",_originalSaveBuildings->footprints.front().slot];
    if(_originalSaveLayers&&_originalSaveLayers->valid()){for(NSInteger field=33;field<38;++field)[_originalMapBitPicker itemAtIndex:field].enabled=YES;}
    else if(_originalMapBitPicker.indexOfSelectedItem>=33&&_originalMapBitPicker.indexOfSelectedItem<38)[_originalMapBitPicker selectItemAtIndex:0];
    const auto& source=_originalMapSources[sourceIndex];
    if(source.kind==game_lab::OriginalMapSourceKind::SaveFile&&_originalSaveBuildings){
        _originalFigureSource.enabled=_originalSaveLayers&&_originalSaveLayers->figures.has_value();
        if(!_originalMapSurface->selectSavedBuildings(_originalMapResult.terrain,*_originalSaveBuildings,
            _originalSaveLayers&&_originalSaveLayers->ground?&*_originalSaveLayers->ground:nullptr,0,
            _originalSaveLayers&&_originalSaveLayers->figures?&*_originalSaveLayers->figures:nullptr))
            _originalMapSourceInfo+="；"+_originalMapSurface->error();
        [_originalMapBitPicker selectItemAtIndex:0];_originalMapSpatial.state=NSControlStateValueOn;
    }
    const bool surface=(source.kind==game_lab::OriginalMapSourceKind::MapFile||source.kind==game_lab::OriginalMapSourceKind::PakCity)&&
        _originalMapSurface->select(source,_originalMapResult.terrain);
    [_originalMapBitPicker itemAtIndex:38].enabled=surface;
    if(surface&&!priorSurface)[_originalMapBitPicker selectItemAtIndex:38];
    if((source.kind==game_lab::OriginalMapSourceKind::MapFile||source.kind==game_lab::OriginalMapSourceKind::PakCity)&&!surface&&!_originalMapSurface->error().empty())
        _originalMapSourceInfo+="；存储地表不可用："+_originalMapSurface->error();
    if(!surface&&_originalMapBitPicker.indexOfSelectedItem==38)[_originalMapBitPicker selectItemAtIndex:0];
    if(_originalMapResult.terrain.valid()&&!game_lab::analyzeOriginalMap(_originalMapResult.terrain).cropValid()) _originalMapCrop.state=NSControlStateValueOff;
    const double center=double(_originalMapResult.terrain.activeSide)/2;
    _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%.2f",center];_originalMapCameraY.stringValue=[NSString stringWithFormat:@"%.2f",center];
    if(source.kind==game_lab::OriginalMapSourceKind::SaveFile&&_originalSaveBuildings&&!_originalSaveBuildings->footprints.empty()){
        const auto& f=_originalSaveBuildings->footprints.front();
        _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%.2f",double(f.x)+(double(game_lab::originalFootprintWidth(f))-1)/2];
        _originalMapCameraY.stringValue=[NSString stringWithFormat:@"%.2f",double(f.y)+(double(game_lab::originalFootprintHeight(f))-1)/2];
    }
    [self onOriginalMapPlaneChanged:nil];
    [self refreshCityMinimap];
    [self updateOriginalCityHUD];
    [self updateCityPlaybackStatusText];
    if(_cityGoalsPanel.visible)[self refreshCityGoalDiagnostics];
}
- (void)onOriginalFigureSourceChanged:(id)sender {
    (void)sender;
    if(!_originalSaveBuildings||!_originalSaveLayers||!_originalSaveLayers->figures)return;
    [self resetCityPlayback];
    bool selected=false;
    if(_originalFigureSource.indexOfSelectedItem==1){
        const auto save=game_lab::loadOriginalSave(_media->resourcePath(_originalSourceRelative));
        std::vector<uint8_t> raw;
        if(save.readStable&&save.snapshotRevision==_originalSaveRevision&&game_lab::detail::readFile(_media->resourcePath(_originalSourceRelative),4194304,raw)){
            const auto decoded=game_lab::decodeOriginalMapContainer(raw);
            const auto check=game_lab::decodeOriginalSave(raw);
            if(decoded.complete&&check.snapshotRevision==save.snapshotRevision)selected=_originalMapSurface->selectPostLoadK1(save,decoded.payload);
        }
    }else selected=_originalMapSurface->selectSavedBuildings(_originalMapResult.terrain,*_originalSaveBuildings,
        _originalSaveLayers->ground?&*_originalSaveLayers->ground:nullptr,0,&*_originalSaveLayers->figures);
    if(!selected){_originalMapSourceInfo+="；所选人物来源无法完成；请重新选择存档";_originalMapSurface->clear();}
    [self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalMapPlaneChanged:(id)sender {
    if(_cityPlayback&&_cityPlayback->prepared()){
        [self renderCityPlaybackFrame];
        if(sender==_originalMapCameraApply&&_cityImageCamera){
            const auto& camera=*_cityImageCamera;
            const double side=_originalMapResult.terrain.activeSide;
            if(camera.centerX>=0&&camera.centerX<side&&camera.centerY>=0&&camera.centerY<side)
                _cityPlayback->focusDrawOnCell(int(std::floor(camera.centerX)),int(std::floor(camera.centerY)));
        }
        return;
    }
    _cityImageCamera.reset();[self resetCityPreviewResolver];[self resetCityDrag];
    _originalMapImage.imageScaling=NSImageScaleProportionallyUpOrDown;
    _originalMapImage.image = nil;
    _originalMapUnknowns.string=@"当前为数值视图；不提供已验证的原版地表覆盖。";
    _originalMapImage.accessibilityLabel = @"没有显示地形网格";
    const auto& result = _originalMapResult;
    const bool surface=_originalMapBitPicker.indexOfSelectedItem==38;
    const bool candidatePreview=surface&&_originalMapCandidates.state==NSControlStateValueOn;
    const bool savedField=_originalMapBitPicker.indexOfSelectedItem>=33&&!surface;
    _originalMapSpatial.enabled=!savedField&&!surface;
    if(savedField)_originalMapSpatial.state=NSControlStateValueOff;
    const bool spatial=surface||(!savedField&&_originalMapSpatial.state==NSControlStateValueOn);
    const bool buildingOverlay=spatial&&!surface&&_originalSaveBuildings;
    if(!buildingOverlay){_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage.clear();}
    _originalManualSave.enabled=_originalManualCandidate.has_value();_originalManualClear.enabled=_originalManualCandidate.has_value();
    _originalManualAdopt.enabled=buildingOverlay&&_originalSelectedSlot.has_value()&&_spriteExplicitSelection&&_spriteStaticIndex.has_value()&&_spriteStaticPixels.valid()&&_spriteSequence.frames.empty();
    _originalMapCrop.enabled=!spatial;
    _originalMapCameraX.enabled=spatial;_originalMapCameraY.enabled=spatial;_originalMapCameraApply.enabled=spatial;_originalMapOutlines.enabled=spatial&&!surface;
    _originalMapOutlines.hidden=surface;_originalMapCandidates.hidden=!surface;_originalMapCandidates.enabled=surface;
    std::string text = (_originalManualMessage.empty()?"":_originalManualMessage+"\n")+_originalMapSourceInfo;
    if(!_originalMapPackageSummary){
        if(_originalSaveLayers)text += "SAV 地形网格：存储228×228，活动边长字段 "+std::to_string(result.terrain.activeSide)+"；只读已保存字段，无城市规则绑定";
        else text += game_lab::describeOriginalMap(result);
    }
    if(result.terrain.valid()) {
        const int bit = static_cast<int>(_originalMapBitPicker.indexOfSelectedItem) - 1;
        const bool crop = _originalMapCrop.state == NSControlStateValueOn;
        const auto analysis = game_lab::analyzeOriginalMap(result.terrain);
        game_lab::OriginalMapCamera camera;camera.outlines=_originalMapOutlines.state==NSControlStateValueOn;
        if(buildingOverlay)camera=game_lab::originalBuildingFocusCamera(_originalSaveBuildings->footprints,camera);
        if(buildingOverlay&&_originalManualCandidate&&_originalManualVisible.state==NSControlStateValueOn)camera=game_lab::originalCandidateCamera(*_originalManualCandidate,camera);
        game_lab::DecodedImage image;
        const bool cameraNumbers=readMapCameraNumber(_originalMapCameraX,camera.centerX)&&readMapCameraNumber(_originalMapCameraY,camera.centerY);
        if(surface){
            _originalMapUnknowns.string=@"相机无效或地表结果不可用；未刷新坐标，不沿用旧列表。";
            if(cameraNumbers){
                game_lab::MapImageGridResult rendered;game_lab::AppSurfaceCandidateStats candidate;
                if(candidatePreview){auto preview=_originalMapSurface->renderPreview(camera);rendered.image=std::move(preview.image);rendered.stats=std::move(preview.verified);candidate=preview.candidate;}
                else rendered=_originalMapSurface->render(camera);
                image=std::move(rendered.image);
                const auto& s=rendered.stats;
                std::string diagnostic;
                if(candidatePreview)diagnostic="候选补全 "+std::to_string(candidate.decodedCells)+"/"+std::to_string(candidate.structuralCells)+" 格，"+std::to_string(candidate.decodedGroups)+"/"+std::to_string(candidate.structuralGroups)+" 组已解码；原路径＋候选可绘制 "+std::to_string(s.decodedCells+candidate.decodedCells)+"/"+std::to_string(s.nonzeroCells)+" 格。当前视口候选绘制 "+std::to_string(candidate.drawnCells)+" 格 / "+std::to_string(candidate.drawnGroups)+" 组，写入 "+std::to_string(candidate.paintedPixels)+" 像素。原版放置和遮挡未验证。\n以下仍为原路径未知格，候选显示不移除未知诊断。\n";
                diagnostic+=game_lab::describeAppSurfaceDiagnostics(_originalMapSurface->diagnostics(s));
                if(image.valid())_originalMapUnknowns.string=[NSString stringWithUTF8String:diagnostic.c_str()];
                text+="\n存储 surface："+std::to_string(s.decodedCells)+"/"+std::to_string(s.nonzeroCells)+" 非零格已解码；视口绘制 "+std::to_string(s.drawnCells)+" 格";
                text+="；未支持几何 "+std::to_string(s.geometryUnsupported)+"，缺档案 "+std::to_string(s.archiveUnavailable)+"，未解析索引 "+std::to_string(s.unresolvedIndices)+"，解码失败 "+std::to_string(s.decodeFailures);
            }
            text+="\n按 MAP 保存的图素编号绘制；透明处未知。覆盖率不是原版画面像素一致率，不代表城市可玩。";
        }else if(savedField){
            if(_originalSaveLayers){auto values=game_lab::originalSaveFieldValues(*_originalSaveLayers,unsigned(_originalMapBitPicker.indexOfSelectedItem-33));image=game_lab::renderOriginalMapValues(result.terrain,values,-1,crop);}
            text+="；存档原始字段数值视图，字段名不证明运行时用途";
        }else if(spatial){
            if(buildingOverlay){
                _originalMapUnknowns.string=@"占地视口无效；没有保留旧占地坐标或图像。";
                if(cameraNumbers){auto preview=game_lab::renderOriginalBuildingFootprints(result.terrain,_originalSaveBuildings->footprints,camera,bit);image=std::move(preview.image);
                    std::string detail="数值建筑占地："+std::to_string(preview.valid)+" 个已验证记录，当前视口轮廓 "+std::to_string(preview.visible)+" 个。琥珀线标注原始记录占地，背景来自同一 SAV 的数值地形。\n";
                    if(_originalManualCandidate&&_originalManualVisible.state==NSControlStateValueOn){auto manual=game_lab::renderOriginalBuildingCandidate(result.terrain,_originalSaveBuildings->footprints,camera,_originalSourceRelative,_originalSaveRevision,*_originalManualCandidate,bit);
                        if(manual.accepted){image=std::move(manual.image);detail="人工候选 · 锚点未验 · confirmed 0；"+_originalManualCandidate->archive+" / 物理ID "+std::to_string(_originalManualCandidate->physicalId)+" → 表槽 "+std::to_string(_originalManualCandidate->target.slot)+"；绘制 "+std::to_string(manual.paintedPixels)+" 像素。约定：画布底边中心→占地中心，非原版锚点。\n"+detail;}
                        else{_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage="候选来源/记录/画布校验失败，旧候选已清除。";}
                    }
                    if(!_originalManualCandidate||_originalManualVisible.state!=NSControlStateValueOn){
                        auto scene=_originalMapSurface->renderSavedBuildings(camera,bit);
                        if(scene.image.valid()){
                            image=std::move(scene.image);
                            detail="SAV 建筑基座及静态对象 "+std::to_string(scene.placedRecords)+"/"+std::to_string(scene.liveRecords)+" 记录已放置；保留数值占地/标记 "+std::to_string(scene.withheldRecords)+" 记录（"+std::to_string(scene.withheldOutlines)+" 占地，"+std::to_string(scene.unshapedMarkers)+" 未知形状坐标标记）。\n";
                            detail+="地面重建 "+std::to_string(scene.groundCells)+" 格；选图未知 "+std::to_string(scene.groundUnknown)+"，未写入 "+std::to_string(scene.groundNoWrite)+"，索引未解 "+std::to_string(scene.groundUnresolved)+"；未绑定建筑占格 "+std::to_string(scene.unboundBuildingCells)+"。\n";
                            detail+="地面及建筑格解码 "+std::to_string(scene.bases.decodedCells)+"/"+std::to_string(scene.bases.nonzeroCells)+"；失败 "+std::to_string(scene.bases.decodeFailures)+"；当前视口绘制 "+std::to_string(scene.bases.drawnCells)+" 格。\n";
                            detail+="对象层解码 "+std::to_string(scene.overlayDecoded)+"/"+std::to_string(scene.overlayObjects)+"；失败 "+std::to_string(scene.overlayDecodeFailures+scene.overlayInvalid)+"；当前视口绘制 "+std::to_string(scene.overlayDrawn)+" 个。\n";
                            detail+="建筑动画条件通过 "+std::to_string(scene.animationEnabled)+"/"+std::to_string(scene.animationCandidates)+"；帧解码 "+std::to_string(scene.animationDecoded)+"/"+std::to_string(scene.animationSelected)+"；条件未知 "+std::to_string(scene.animationUnknown)+"，无效 "+std::to_string(scene.animationInvalid)+"。时间输入 tick=0，使用 SAV 保存的格子相位。\n";
                            detail+="人物放置 "+std::to_string(scene.figurePlaced)+"/"+std::to_string(scene.figureLive)+"；图像解码 "+std::to_string(scene.figureDecoded)+"；隐藏 "+std::to_string(scene.figureHidden)+"，图像为零 "+std::to_string(scene.figureZeroImage)+"，不支持 "+std::to_string(scene.figureUnsupported)+"。\n";
                            if(scene.timelineCombined)detail+="合并时序："+std::to_string(*scene.timelineUpdates)+" 次获准更新 / "+std::to_string(scene.timelineFrames)+" 次显式绘制；城市时钟、农夫墙钟与 CRT 状态由调用方显式提供，缺少必需输入时拒绝继续。\n";
                            else if(scene.timelineUpdates)detail+="post-load timeline："+std::to_string(*scene.timelineUpdates)+" 次获准更新 / "+std::to_string(scene.timelineFrames)+" 次显式绘制。k=1 预览使用 speed 80、时钟从 0 开始、37 ms 首次绘制；原版时刻未测。CRT 随机状态由原版墙钟播种、不在 SAV 中；本预览未提供，遇到 rand() 将拒绝。\n";
                            else detail+=scene.figurePostLoadK1?"post-load k=1：一次显式人物更新；未指定建筑绘制时钟。\n":"Saved snapshot：人物使用 tick=0 保存图像。\n";
                            if(scene.figureRemoved)detail+="本次更新后移除 "+std::to_string(scene.figureRemoved)+" 人物。\n";
                            detail+="地面与建筑来自同一 SAV；按 view0 角格及对角线顺序绘制。未知处保留数值地形。阴影、高程遮挡及原版画面对照未验证；不是运行中的城市。\n";
                            text+="；基座及静态对象 "+std::to_string(scene.placedRecords)+"/"+std::to_string(scene.liveRecords)+"，未绑定 "+std::to_string(scene.withheldRecords);
                        }
                    }
                    for(const auto& f:_originalSaveBuildings->footprints)detail+=std::string(game_lab::originalBuildingName(f.type))+"(type"+std::to_string(f.type)+") 活动坐标("+std::to_string(f.x)+","+std::to_string(f.y)+")，占地"+std::to_string(game_lab::originalFootprintWidth(f))+"×"+std::to_string(game_lab::originalFootprintHeight(f))+"（记录size"+std::to_string(f.size)+"），表槽"+std::to_string(f.slot)+"。\n";
                    if(image.valid())_originalMapUnknowns.string=[NSString stringWithUTF8String:detail.c_str()];
                    text+="；记录占地 "+std::to_string(preview.visible)+"/"+std::to_string(preview.valid)+" 在视口内";
                }
            }else if(cameraNumbers)image=game_lab::renderOriginalMapSpatialFlags(result.terrain,camera,bit);
        }
        else image=game_lab::renderOriginalMapFlags(result.terrain,bit,crop);
        if(!presentPixels(_originalMapImage,image.width,image.height,image.pixelsBGRA))
            text+=spatial?"；相机无效、活动框未验证或空间画面预算超限":crop?"；裁剪验证未通过，关闭裁剪可查看完整诊断":"；画面转换失败";
        else {
            text+="；已原生显示";
            if(surface){
                _originalMapImage.accessibilityLabel=[NSString stringWithFormat:@"%@，存储地表图素 %u×%u，相机 %.2f,%.2f，覆盖不等于原版画面对照%@",_originalMapPicker.titleOfSelectedItem,image.width,image.height,camera.centerX,camera.centerY,candidatePreview?@"；含候选补全，原版放置未验证":@""];
            }else if(spatial){
                char cameraText[256];std::snprintf(cameraText,sizeof(cameraText),"；平面等距诊断，相机活动格(%.2f,%.2f)，格轮廓%s。",camera.centerX,camera.centerY,camera.outlines?"开":"关");text+=cameraText;
                _originalMapImage.accessibilityLabel=[NSString stringWithFormat:@"%@，等距空间诊断 %u×%u，相机 %.2f,%.2f，%@，格轮廓%@",_originalMapPicker.titleOfSelectedItem,image.width,image.height,camera.centerX,camera.centerY,_originalMapBitPicker.titleOfSelectedItem,camera.outlines?@"开":@"关"];
                if(buildingOverlay)_originalMapImage.accessibilityLabel=[_originalMapImage.accessibilityLabel stringByAppendingString:@"；SAV 静态建筑基座与未绑定占地/标记；数值地形背景，原版画面对照未验"];
                if(buildingOverlay&&_originalManualCandidate&&_originalManualVisible.state==NSControlStateValueOn)_originalMapImage.accessibilityLabel=[_originalMapImage.accessibilityLabel stringByAppendingFormat:@"；人工候选，锚点未验，confirmed 0，表槽%zu，%@，物理ID%u",_originalManualCandidate->target.slot,[NSString stringWithUTF8String:_originalManualCandidate->archive.c_str()],_originalManualCandidate->physicalId];
            }else _originalMapImage.accessibilityLabel=[NSString stringWithFormat:@"%@，%@ %u×%u，%@，%@",_originalMapPicker.titleOfSelectedItem,savedField?@"原始字段数值网格":@"地形标志网格",image.width,image.height,_originalMapBitPicker.titleOfSelectedItem,crop?@"中心活动框裁剪":@"完整存储网格"];
        }
        char details[256];
        std::snprintf(details, sizeof(details), "\n中心活动框起点(%u,%u)，边长%u；非地图外格%zu，框外%zu；未知位格%zu，未知mask 0x%08x。", analysis.cropOrigin, analysis.cropOrigin, analysis.cropSide, analysis.activeCells, analysis.outsideCropCells, analysis.unknownFlagCells, analysis.unknownBits);
        text += details;
        text += "\n完整消费 " + std::to_string(result.frames) + " 个压缩块，逻辑数据 " + std::to_string(result.decodedBytes) + " 字节；只读原始网格，无城市状态绑定。";
    }
    text += surface?"\n仅静态存储地表；重建选图准确度与原版画面对照另计，建筑/单位/规则未恢复。":_originalSaveLayers?"\n只读存档快照，非当前内存；空间视图显示重建地面、已绑定建筑与保存相位的人物；人物移动、规则、完整高程遮挡和原版画面对照尚未恢复。":"\n数值配色不等于原版外观；等距对照使用规范平面格坐标，不含高程/遮挡规则；SG3选图未知，不载入城市/建筑/单位。";
    _originalMapInfo.stringValue = [NSString stringWithUTF8String:text.c_str()];
    const bool inspect=_originalSaveLayers&&_originalSaveLayers->valid()&&result.terrain.valid()&&!buildingOverlay;
    _originalSaveCellX.enabled=inspect;_originalSaveCellY.enabled=inspect;_originalSaveCellApply.enabled=inspect;
    if(inspect)[self onOriginalSaveCellChanged:nil];
    // A prepared timeline owns the picture: re-render the last admitted frame
    // instead of falling back to the saved snapshot.
    if(_cityPlayback&&(_cityPlayback->status().updates>0||_cityConstructionTool.selectedItem.tag!=0))[self renderCityPlaybackFrame];
    [self refreshCityMinimap];
    [self updateOriginalCityHUD];
}
// ----------------------------------------------------
// Original-SAV city timeline playback (host-clock driven)
// ----------------------------------------------------
- (uint64_t)cityPlaybackNowMs {
    const uint64_t now=appMonotonicMs();
    if(_worldLogicalClock)return uint32_t(_worldLogicalAnchor+uint32_t(now-_worldHostAnchor));
    return now>_cityPlaybackEpochMs?now-_cityPlaybackEpochMs:0;
}
- (const game_lab::OriginalMapSource*)selectedCampaignMission {
    const NSInteger index=_originalMapPicker.indexOfSelectedItem;
    if(index<0||size_t(index)>=_originalMapVisibleSources.size()||!_originalMapResult.terrain.valid())return nullptr;
    const auto& source=_originalMapSources.at(_originalMapVisibleSources[size_t(index)]);
    return source.kind==game_lab::OriginalMapSourceKind::PakCity&&source.mission?&source:nullptr;
}
- (BOOL)cityPlaybackSourceSelected {
    if(_cityPlayback&&_cityPlayback->prepared())return YES;
    const auto* mission=[self selectedCampaignMission];
    if(mission&&*mission->mission==0)return YES;
    const NSInteger index=_originalMapPicker.indexOfSelectedItem;
    if(index<0||size_t(index)>=_originalMapVisibleSources.size())return NO;
    const auto source=_originalMapVisibleSources[size_t(index)];
    return source<_originalMapSources.size()&&_originalMapSources[source].kind==game_lab::OriginalMapSourceKind::SaveFile&&
        _originalSaveBuildings&&_originalSaveLayers&&_originalSaveLayers->valid();
}
- (void)stopCityPlaybackTimer {
    if(!_cityPlaybackTimer)return;
    [_cityPlaybackTimer invalidate];_cityPlaybackTimer=nil;
}
- (void)startCityPlaybackTimer {
    [self stopCityPlaybackTimer];
    // ~60 Hz host sampling; the controller admits only at the speed cadence.
    _cityPlaybackTimer=[NSTimer timerWithTimeInterval:1.0/60.0 target:self selector:@selector(onCityPlaybackTimer:) userInfo:nil repeats:YES];
    [[NSRunLoop mainRunLoop] addTimer:_cityPlaybackTimer forMode:NSRunLoopCommonModes];
}
- (void)updatePausedCityArt {
    if(!_cityPlayback||!_cityImageCamera||!_originalMapSurface||_cityOverlayMode||
       _originalMapImage.hiddenOrHasHiddenAncestor||!(_window.occlusionState&NSWindowOcclusionStateVisible)||
       _cityPlayback->status().state!=game_lab::AppCityPlaybackState::Paused||NSApp.modalWindow)return;
    const auto elapsed=NSProcessInfo.processInfo.systemUptime-_cityPausedArtStart;
    if(elapsed<=0)return;
    const auto view=_originalMapSurface->renderSavedBuildings(*_cityImageCamera,-1,nullptr,false,
        game_lab::CityBuildingFilter::All,nullptr,uint64_t(elapsed*1000));
    if(view.image.valid()&&!view.overlayInvalid){
        if(NSImage* image=[self originalWorldCPUImage:view.image])
            [(OriginalCityMapView*)_originalMapImage setPausedArt:image];
    }
}
- (void)resetCityPlayback {
    [_cityPausedArtTimer invalidate];_cityPausedArtTimer=nil;
    [(OriginalCityMapView*)_originalMapImage setPausedArt:nil];
    _interactiveLessons=NO;_lessonStartMonth.reset();_receivedLesson=nil;
    // A four-second status message belongs to the city that posted it.
    [self hideCityToast];
    [_cityPlayerGoals removeFromSuperview];
    [self dismissAuxiliaryCityPanelsExcept:nil];
    if(_cityGoalsPanel&&_cityGoalsPanel.visible)[_cityGoalsPanel orderOut:nil];
    if(_cityDevPanel&&_cityDevPanel.visible)[_cityDevPanel orderOut:nil];
    [_cityEmpirePanel clearPartnerSelection];
    [self stopCityPlaybackTimer];
    [_cityNoticesPanel orderOut:nil];
    _cityNoticesText.string=@"";_cityNoticeSelection.reset();_cityNoticeActionMessage.clear();
    [_cityMessageLog removeAllObjects];[_cityMessageKeys removeAllObjects];
    [_cityNoticeArrival removeAllObjects];_cityLastObservedStatus=nil;
    [_cityConstructionTool selectItemAtIndex:0];if(_cityPalette)_cityPalette.activeType=0;
    _cityHoverTile.reset();if(_originalMapImage)[((OriginalCityMapView*)_originalMapImage) clearHoverTile];[self updateCityHoverLabel];
    _cityOverlayColors.clear();_cityOverlaySide=0;_cityOverlayMode=0;
    [_cityPalette dismissPriceList];
    _cityPreferredOverlays.clear();_cityBookmarks={};
    [_cityOverlayPicker selectItemAtIndex:0];
    if(_originalMapImage){
        auto* view=(OriginalCityMapView*)_originalMapImage;
        [view setOverlayMode:0];[view clearOverlay];
    }
    _cityImageCamera.reset();[self resetCityPreviewResolver];[self resetCityDrag];
    _cityPlayback.reset();_cityCampaignLabel.clear();_worldReceipt={};_cityCleanRevision=0;
    _cityPlaybackMessage.clear();
    [self updateCityPlaybackStatusText];
}
- (BOOL)prepareCityPlayback {
    if(_cityPlayback)return _cityPlayback->prepared();
    if(![self cityPlaybackSourceSelected]){_cityPlaybackMessage="请选择战役首关或城市存档。";return NO;}
    game_lab::AppCityPlaybackPreferences preferences;std::string error;
    if(!game_lab::readAppCityPlaybackPreferences(_resourceRoot,preferences,error)){
        _cityPlaybackMessage="播放未准备："+error;return NO;}
    if(const auto* source=[self selectedCampaignMission]){
        _cityPlayback=game_lab::AppCityPlayback::fromCampaignOpening(*_originalMapSurface,*source,_cityDifficulty,
            preferences,uint32_t([self cityPlaybackNowMs]),_citySession,error);
        if(!_cityPlayback){_cityPlaybackMessage="开局失败："+error;return NO;}
        [self installCampaignCityView];
        _cityCleanRevision=_originalMapSurface->worldRevision();
        if(_cityPalette)[_cityPalette refresh];
        [self updateOriginalCityHUD];
        _cityPlaybackMessage.clear();return YES;
    }
    std::string bindingError;
    const auto bound=game_lab::bindOriginalWorldSource(_resourceRoot,_originalSourceRelative,bindingError,true);
    if(!bound||bound->save.snapshotRevision!=_originalSaveRevision){
        _cityPlaybackMessage="播放未准备："+bindingError;return NO;}
    // The App never supplies Unresolved inputs; the timeline names what it lacks.
    _cityPlayback=std::make_unique<game_lab::AppCityPlayback>(*_originalMapSurface,bound->save,bound->payload,preferences,
        _cityPlaybackCrtSeed,uint32_t([self cityPlaybackNowMs]),false,&_citySession,false,&*bound);
    _cityCleanRevision=_originalMapSurface->worldRevision();
    _cityPlaybackMessage=_cityPlayback->prepared()?"":_cityPlayback->status().error;
    if(_cityPalette)[_cityPalette refresh];
    [self updateOriginalCityHUD];
    return _cityPlayback->prepared();
}
// Checkpoint dialogs are synchronous on the App thread. No worker callback can
// publish an obsolete load or acknowledge a newer revision. The pure backend
// validates source bindings and pixels before swapping the current world.
- (void)restoreAfterUncommittedWorldDialog:(BOOL)wasPlaying {
    if(wasPlaying&&_cityPlayback&&[self pendingCityChoice]==game_lab::AppCampaignChoice::None&&
       _cityPlayback->resumePausedRun())[self startCityPlaybackTimer];
    [self updateCityPlaybackStatusText];[self updateOriginalCityHUD];
    [self restoreCityMapFocusIfActive];
}
- (BOOL)confirmCityExit:(NSString*)operation {
    if(_cityExitPromptActive)return NO;
    if(!_cityPlayback||!_cityPlayback->prepared()||_cityCleanRevision==_originalMapSurface->worldRevision())return YES;
    _cityExitPromptActive=YES;
    const BOOL wasPlaying=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self onCityPause:nil];
    NSAlert* alert=makeImperialAlert();
    alert.messageText=@"城市有未保存的进度";
    alert.informativeText=[NSString stringWithFormat:@"%@前要保存吗？选择“不保存”会丢失未保存的进度。",operation];
    [alert addButtonWithTitle:@"保存后继续"].accessibilityIdentifier=@"city-exit-save";
    NSButton* cancel=[alert addButtonWithTitle:@"取消"];
    cancel.accessibilityIdentifier=@"city-exit-cancel";cancel.keyEquivalent=@"\e";
    [alert addButtonWithTitle:@"不保存"].accessibilityIdentifier=@"city-exit-discard";
    styleImperialAlert(alert);
    const auto answer=[alert runModal];
    if(answer==NSAlertFirstButtonReturn)[self onWorldSave:nil];
    // Only a current, durable publication can authorize leaving via Save.
    // Cancelling the chooser or an uncertain write must keep the city.
    const BOOL proceed=answer==NSAlertThirdButtonReturn||
        (answer==NSAlertFirstButtonReturn&&_cityCleanRevision==_originalMapSurface->worldRevision());
    if(!proceed)[self restoreAfterUncommittedWorldDialog:wasPlaying];
    _cityExitPromptActive=NO;
    return proceed;
}
- (void)onWorldSave:(id)sender {
    (void)sender;if(![self prepareCityPlayback]){[self updateCityPlaybackStatusText];return;}
    const BOOL wasPlaying=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    _cityPlayback->pause();[self stopCityPlaybackTimer];
    if(!_originalMapSurface->canSaveAppWorld()){
        _cityPlaybackMessage="此战役状态暂不支持保存世界检查点。";[self restoreAfterUncommittedWorldDialog:wasPlaying];return;
    }
    NSURL* destination=[self chooseNewWorldCheckpointURL];
    if(!destination){[self restoreAfterUncommittedWorldDialog:wasPlaying];return;}
    std::string error;const auto world=_cityPlayback->appWorld(error);
    if(!world){_cityPlaybackMessage="保存失败："+error;[self restoreAfterUncommittedWorldDialog:wasPlaying];return;}
    const auto result=game_lab::writeOriginalAppWorldNew(destination.path.UTF8String,_resourceRoot.configuredDirectory(),*world);
    if(_worldReceipt.acknowledge(result,world->world.commitRevision,_originalMapSurface->worldRevision()))
        _cityCleanRevision=world->world.commitRevision;
    if(result.state==game_lab::OriginalWorldPublication::PublishedDurable){
        _worldSaveDirectory=destination.URLByDeletingLastPathComponent;
        _cityPlaybackMessage=std::string("已保存：")+destination.lastPathComponent.UTF8String+"。读档后保持暂停。";
    }
    else if(result.state==game_lab::OriginalWorldPublication::PublishedDurabilityUnknown)_cityPlaybackMessage="文件已经发布，持久性尚未确认："+result.error+"；请核对该文件，勿盲目重试。";
    else {
        _cityPlaybackMessage=result.error=="world_io_exists"?"保存失败：同名文件已存在，未覆盖。请换个名称。":"保存失败："+result.error;
        [self restoreAfterUncommittedWorldDialog:wasPlaying];return;
    }
    [self updateCityPlaybackStatusText];
    [self restoreCityMapFocusIfActive];
}
// Choose the folder, not an existing file. NSSavePanel can offer Replace
// before URL validation; the checkpoint publisher intentionally never can.
static NSString* availableWorldName(NSURL* folder,NSString* stem) {
    for(unsigned i=1;i<=100;++i){
        NSString* candidate=i==1?[stem stringByAppendingPathExtension:@"emworld"]:
            [NSString stringWithFormat:@"%@ %u.emworld",stem,i];
        if(!folder)return candidate;
        struct stat info{};
        if(::lstat([folder URLByAppendingPathComponent:candidate].fileSystemRepresentation,&info)!=0)
            return candidate; // The exclusive publisher still checks the actual destination.
    }
    return [NSString stringWithFormat:@"%@ %@.emworld",stem,NSUUID.UUID.UUIDString];
}
- (NSURL*)runWorldFolderChooser:(NSOpenPanel*)panel {
    return [panel runModal]==NSModalResponseOK?panel.URL:nil;
}
- (NSURL*)chooseNewWorldCheckpointURL {
    NSOpenPanel* panel=[NSOpenPanel openPanel];
    panel.canChooseDirectories=YES;panel.canChooseFiles=NO;
    panel.allowsMultipleSelection=NO;panel.canCreateDirectories=YES;
    panel.prompt=@"保存到此文件夹";
    panel.message=@"选择存档文件夹。每次保存都会新建文件，不会覆盖已有存档。";
    if(_worldSaveDirectory)panel.directoryURL=_worldSaveDirectory;
    NSView* accessory=[[NSView alloc]initWithFrame:NSMakeRect(0,0,386,35)];
    NSTextField* label=[NSTextField labelWithString:@"存档名："];
    label.frame=NSMakeRect(0,9,64,20);[accessory addSubview:label];
    NSTextField* name=[[NSTextField alloc]initWithFrame:NSMakeRect(66,7,320,24)];
    name.accessibilityLabel=@"存档名";name.accessibilityIdentifier=@"world-save-name";
    name.stringValue=availableWorldName(_worldSaveDirectory,@"城市存档");
    [accessory addSubview:name];panel.accessoryView=accessory;panel.accessoryViewDisclosed=YES;
    NSURL* directory=[self runWorldFolderChooser:panel];
    [self restoreCityMapFocusIfActive];
    if(!directory)return nil;
    NSString* stem=[name.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if([stem.pathExtension.lowercaseString isEqualToString:@"emworld"])stem=stem.stringByDeletingPathExtension;
    if(!stem.length||[stem hasPrefix:@"."]||[stem containsString:@"/"]||[stem containsString:@":"]||
       [stem rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound){
        _cityPlaybackMessage="保存失败：请输入存档名称，不要包含路径或特殊字符。";return nil;
    }
    NSString* proposed=availableWorldName(directory,stem);
    if(![proposed isEqualToString:[stem stringByAppendingPathExtension:@"emworld"]]){
        NSAlert* alert=makeImperialAlert();
        alert.messageText=@"同名存档已存在";
        alert.informativeText=[NSString stringWithFormat:@"原文件不会被覆盖。要另存为“%@”吗？",proposed];
        [alert addButtonWithTitle:@"另存为新文件"].accessibilityIdentifier=@"world-save-alternate";
        NSButton* cancel=[alert addButtonWithTitle:@"取消"];
        cancel.keyEquivalent=@"\e";cancel.accessibilityIdentifier=@"world-save-cancel";
        styleImperialAlert(alert);
        if([alert runModal]!=NSAlertFirstButtonReturn)return nil;
    }
    return [directory URLByAppendingPathComponent:proposed isDirectory:NO];
}
- (NSURL*)chooseWorldCheckpointURL {
    NSOpenPanel* panel=[NSOpenPanel openPanel];panel.title=@"打开原版世界 checkpoint";
    panel.canChooseFiles=YES;panel.canChooseDirectories=NO;panel.allowsMultipleSelection=NO;
    NSURL* url=[panel runModal]==NSModalResponseOK?panel.URL:nil;
    [self restoreCityMapFocusIfActive];
    return url;
}
- (NSImage*)originalWorldCPUImage:(const game_lab::DecodedImage&)pixels {
    CGImageRef image=game_lab::createCGImageFromPremultipliedBGRA(
        pixels.width,pixels.height,pixels.pixelsBGRA,cachedSRGBColorSpace());
    if(!image)return nil;
    NSImage* result=[[NSImage alloc] initWithCGImage:image size:NSMakeSize(pixels.width,pixels.height)];
    CGImageRelease(image);
    return result;
}
- (void)applyCityPresentationControls {
    if(_originalMapBitPicker.indexOfSelectedItem<0||_originalMapBitPicker.indexOfSelectedItem>32)[_originalMapBitPicker selectItemAtIndex:0];
    for(NSInteger i=33;i<39;++i)[_originalMapBitPicker itemAtIndex:i].enabled=NO;
    _originalMapSpatial.state=NSControlStateValueOn;_originalMapSpatial.enabled=NO;
    _originalMapCrop.enabled=NO;_originalMapOutlines.hidden=NO;_originalMapOutlines.enabled=YES;
    _originalMapCameraX.enabled=YES;_originalMapCameraY.enabled=YES;_originalMapCameraApply.enabled=YES;
    _originalMapCandidates.hidden=YES;_originalMapCandidates.enabled=NO;_originalFigureSource.enabled=NO;
    _originalSaveCellX.enabled=NO;_originalSaveCellY.enabled=NO;_originalSaveCellApply.enabled=NO;
    _originalManualAdopt.enabled=NO;_originalManualSave.enabled=NO;_originalManualClear.enabled=NO;
}
- (void)publishCityPresentation:(const OriginalCityPresentation&)p {
    // No event-loop yield between publishing pixels and their matching labels.
    const bool cameraChanged=!_cityImageCamera||p.camera.centerX!=_cityImageCamera->centerX||
        p.camera.centerY!=_cityImageCamera->centerY||p.camera.scale!=_cityImageCamera->scale||
        p.camera.zoom!=_cityImageCamera->zoom||
        p.camera.width!=_cityImageCamera->width||p.camera.height!=_cityImageCamera->height;
    _cityImageCamera=p.camera;
    _originalMapImage.imageScaling=NSImageScaleNone;
    _originalMapImage.image=p.image;_originalMapImage.accessibilityLabel=p.accessibility;
    if([_originalMapImage isKindOfClass:OriginalCityMapView.class])
        [(OriginalCityMapView*)_originalMapImage setOverlayCamera:p.camera];
    if(cameraChanged&&_cityHoverTile)
        [self onCityMapHover:[_originalMapImage convertPoint:_cityHoverWindowPoint fromView:nil]];
    else if(_cityHoverTile&&_cityConstructionTool.selectedItem.tag!=0){
        // The city changed under a still cursor: blocked cells follow it.
        [self refreshCityConstructionPreview];[self updateCityHoverLabel];
    }
    _originalMapInfo.stringValue=p.info;_originalMapUnknowns.string=p.detail;
    [self refreshCityMinimap];
    [self updateOriginalCityHUD];
}
- (BOOL)openWorldCheckpointPath:(NSString*)path error:(std::string&)error {
    if(!path){error="world_open_cancelled";return NO;}
    try{
        const auto bytes=game_lab::readOriginalWorldCheckpointFile(path.UTF8String,_resourceRoot.configuredDirectory(),error);
        // Version 2 carries the App continuation; version 1 keeps its own path.
        const bool v2=bytes&&game_lab::originalWorldCheckpointVersion(*bytes)==2;std::optional<game_lab::OriginalAppWorld> app;
        if(v2)app=game_lab::decodeOriginalAppWorld(*bytes,error);
        else if(bytes)if(auto v1=game_lab::decodeOriginalWorldCheckpoint(*bytes,error)){app.emplace();app->world=std::move(*v1);}
        if(app&&v2&&app->loadHypotheses&&app->opening&&app->opening->mission==1&&
           app->world.source.source.relative=="Campaigns/4 Qin Dynasty.pak"&&
           game_lab::originalCampaignDiplomacyFieldsMissing(app->world)){
            // The optional predecessor is read-only evidence. A missing or
            // mismatched witness leaves the legacy queues unknown.
            std::string witnessError;const auto witnessPath=std::filesystem::path(path.UTF8String).parent_path()/"victory-1.emworld";
            const auto wire=game_lab::readOriginalWorldCheckpointFile(witnessPath.string(),_resourceRoot.configuredDirectory(),witnessError);
            if(wire){const auto witness=game_lab::decodeOriginalAppWorld(*wire,witnessError);std::vector<uint8_t> pak;
                if(witness&&witness->opening&&game_lab::verifyOriginalCampaignOpening(_resourceRoot,*witness->opening,witnessError)&&
                   game_lab::detail::readFile(_resourceRoot.resolve(app->world.source.source.relative),128u<<20,pak))
                    game_lab::originalCampaignRestoreLegacyDiplomacy(*app,*witness,pak,true);}
        }
        if(!app)return NO;const auto* snapshot=&app->world;
        auto surface=std::make_unique<game_lab::AppMapSurface>(_resourceRoot,std::make_shared<game_lab::SG3SpriteCache>());game_lab::AppCitySessionState session;
        surface->enforcePlayerMissionConstruction();
        auto player=v2?game_lab::AppCityPlayback::fromAppWorld(*surface,*app,[self cityPlaybackNowMs],&session,error):
            game_lab::AppCityPlayback::fromWorldSnapshot(*surface,*snapshot,[self cityPlaybackNowMs],&session,error);if(!player)return NO;
        const auto* source=surface->playbackSource();const auto* profile=surface->playbackBuildings();
        if(!source||!profile||source->snapshotRevision!=snapshot->source.legacyRevision){error="world_restore_presentation_source";return NO;}
        std::string relative=snapshot->source.source.relative;
        std::string campaignLabel;
        if(app->opening)campaignLabel=relative+" · 第 "+std::to_string(app->campaign->currentMission+1)+" 关";
        auto camera=snapshot->camera.value_or(game_lab::originalBuildingFocusCamera(profile->footprints,game_lab::OriginalMapCamera{}));
        if(!snapshot->camera){
            // A valid checkpoint can omit the UI camera (for example a
            // simulation checkpoint). Its city must not reopen at tile 0,0.
            const auto center=surface->campaignOpeningCameraCenter();
            camera.centerX=center.x;camera.centerY=center.y;
            camera.zoom=0.75;
            camera=[self cityCameraForViewport:camera];
        }
        const auto view=player->render(camera,-1);
        if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved){error="world_restore_presentation_pixels";return NO;}
        const auto picture=originalCityPresentation(view,snapshot->terrain.map,campaignLabel.empty()?relative:campaignLabel,player->status(),camera,[self originalWorldCPUImage:view.image]);
        if(!picture){error="world_restore_presentation_image";return NO;}
        auto buildings=std::optional<game_lab::OriginalBuildingProfile>(*profile);
        std::optional<game_lab::OriginalSaveCellLayers> layers;if(!app->opening)layers=source->layers;
        game_lab::OriginalMapResult map;map.status=game_lab::OriginalMapStatus::LoadedTerrain;map.terrain=snapshot->terrain.map;
        map.inputBytes=source->inputBytes;map.decodedBytes=source->decodedBytes;map.frames=source->frames;
        std::string sourceInfo="来源："+relative+" · 已恢复当前世界检查点\n";
        sourceInfo+=app->opening?campaignLabel:game_lab::describeOriginalSave(*source);
        auto sources=_originalMapSources;size_t selected=sources.size();
        const auto kind=app->opening?game_lab::OriginalMapSourceKind::PakCity:game_lab::OriginalMapSourceKind::SaveFile;
        for(size_t i=0;i<sources.size();++i)
            if(sources[i].kind==kind&&sources[i].relativePath==relative&&(!app->opening||sources[i].mission==app->campaign->currentMission)){selected=i;break;}
        if(selected==sources.size()){
            game_lab::OriginalMapSource item{kind,relative,relative,0};
            if(app->opening){
                std::vector<uint8_t> pak;if(!game_lab::detail::readFile(_resourceRoot.resolve(relative),128u<<20,pak)){error="campaign_asset_read";return NO;}
                // A saved-city scenario has no MAP of its own. Keep the
                // current label and live goals, but point the map browser
                // at the actual MAP slot, without inventing a fresh entry.
                const auto active=app->campaign->currentMission;
                const auto origin=game_lab::originalCampaignSavedCitySourceMission(pak,active).value_or(active);
                const auto mission=game_lab::originalCampaignMission(pak,origin,nullptr,&_resourceRoot);
                if(!mission){error="world_restore_campaign_mission";return NO;}
                item.mission=origin;item.partIndex=mission->mapPart;
                item.label=origin==active?campaignLabel:relative+" · 第 "+std::to_string(origin+1)+" 关";
                if(origin!=active)for(size_t i=0;i<sources.size();++i)
                    if(sources[i].kind==kind&&sources[i].relativePath==relative&&sources[i].mission==origin&&
                       sources[i].partIndex==item.partIndex){selected=i;break;}
            }
            if(selected==sources.size())sources.push_back(std::move(item));
        }
        std::vector<size_t> visible;NSMenu* menu=[[NSMenu alloc]initWithTitle:@""];menu.autoenablesItems=NO;
        for(size_t i=0;i<sources.size();++i){NSString* title=[NSString stringWithUTF8String:sources[i].label.c_str()];if(!title){error="world_restore_source_text";return NO;}[menu addItemWithTitle:title action:nil keyEquivalent:@""];visible.push_back(i);}
        NSString* x=[NSString stringWithFormat:@"%.17g",camera.centerX];NSString* y=[NSString stringWithFormat:@"%.17g",camera.centerY];
        NSString* slot=buildings->footprints.empty()?@"":[NSString stringWithFormat:@"%zu",buildings->footprints.front().slot];
        if(!menu||!x||!y||!slot){error="world_restore_presentation_text";return NO;}
        std::string message="已读取存档，游戏已暂停。";
        static_assert(std::is_nothrow_copy_assignable<game_lab::AppCitySessionState>::value,"session publication mustnot throw");
        static_assert(std::is_nothrow_move_assignable<game_lab::OriginalMapResult>::value,"map publication mustnot throw");
        [self stopCityPlaybackTimer];_citySession=session;player->bindSession(&_citySession);
        _cityPlayback.swap(player);_originalMapSurface.swap(surface);_cityCampaignLabel.swap(campaignLabel);
        [_cityEmpirePanel clearPartnerSelection];
        // A restored snapshot publishes the unfiltered scene. Never keep a
        // supply badge or a checked walker button from the previous city.
        if(game_lab::cityInspectionOverlay(_cityOverlayMode)){
            _cityOverlayMode=0;[_cityOverlayPicker selectItemAtIndex:0];
            [(OriginalCityMapView*)_originalMapImage setOverlayMode:0];
        }
        _originalSourceRelative.swap(relative);_originalMapSourceInfo.swap(sourceInfo);_cityPlaybackMessage.swap(message);
        _originalSaveRevision=app->opening?0:source->snapshotRevision;_originalSaveBuildings.swap(buildings);_originalSaveLayers.swap(layers);_originalMapResult=std::move(map);_originalMapPackageSummary=NO;
        if(_cityMinimap)[_cityMinimap installTerrain:_originalMapResult.terrain];
        _originalMapSources.swap(sources);_originalMapVisibleSources.swap(visible);_originalMapPicker.menu=menu;[_originalMapPicker selectItemAtIndex:NSInteger(selected)];_originalMapFilter.stringValue=@"";
        [_originalMapBitPicker selectItemAtIndex:0];[_originalFigureSource selectItemAtIndex:0];
        _originalMapCameraX.stringValue=x;_originalMapCameraY.stringValue=y;_originalMapOutlines.state=camera.outlines?NSControlStateValueOn:NSControlStateValueOff;
        _originalManualCandidate.reset();_originalSelectedSlot.reset();_originalManualMessage.clear();_originalManualVisible.state=NSControlStateValueOff;
        _originalBuildingSlot.stringValue=slot;_originalBuildingLocate.enabled=!_originalSaveBuildings->footprints.empty();_originalBuildingSlot.enabled=_originalBuildingLocate.enabled;
        _originalSaveCellX.stringValue=@"0";_originalSaveCellY.stringValue=@"0";
        _worldLogicalClock=true;_worldHostAnchor=appMonotonicMs();_worldLogicalAnchor=snapshot->continuation.session.admissionClock;
        _cityCleanRevision=_originalMapSurface->worldRevision();
        _worldReceipt={};_cityNoticeSelection.reset();_cityNoticeActionMessage.clear();
        _receivedLesson=nil;_lessonStartMonth.reset();
        _interactiveLessons=app->opening&&[self currentLessonIndex]!=0;
        if(_interactiveLessons&&snapshot->city.buildingContext){
            // HYPOTHESIS(xia-lesson-reload): preexisting checkpoints have
            // no UI receipt. The first Xia lesson is due in February.
            const auto& c=*snapshot->city.buildingContext;
            if(c.scenarioMonths==0&&(!snapshot->continuation.updates||[self currentLessonIndex]!=399))
                [self armCityLesson];
            else if(c.scenarioMonths&&c.scenarioStartYears&&[self currentLessonIndex]==399)
                _receivedLesson=[NSString stringWithFormat:@"%@  %@",
                    game_lab::originalCityHudCalendar(1,game_lab::originalCityHudYear(*c.scenarioStartYears)),
                    game_lab::campaignText(_campaignStories,399)];
        }
        if(_cityGoalThreshold)_cityGoalThreshold.stringValue=@"";if(_cityGoalsText)_cityGoalsText.string=@"检查点已恢复；请重新输入核实后的比较阈值。";
        [self applyCityPresentationControls];[self publishCityPresentation:*picture];
        [self refreshCityPlayerGoals];error.clear();return YES;
    }catch(const std::exception& e){error=e.what();return NO;}
}
// Keep backend refusal tokens for diagnostics. The same bounds gate rejects
// a missing name, non-regular file and short data, so never diagnose damage
// from that token alone. Metadata here is advisory only; never retry a read.
static std::string worldOpenExplanation(const std::string& error,NSString* path) {
    if(error=="world_io_target_path")return "请选择扩展名为 .emworld 的城市存档。";
    if(error=="world_io_data_root")return "请检查原版资源目录，并选择目录外的存档。";
    if(error=="world_io_package_path")return "请选择应用程序包以外的存档。";
    if(error=="world_io_parent"||error=="world_io_parent_changed")
        return "无法访问存档所在文件夹，请重新选择。";
    if(error=="world_io_read_bounds"){
        struct stat info{};
        if(path&&::lstat(path.fileSystemRepresentation,&info)==0){
            if(!S_ISREG(info.st_mode))return "请选择普通存档文件，不要选择文件夹或链接。";
            if(info.st_size<888)return "文件过短，可能不是完整的城市存档。";
            if(uint64_t(info.st_size)>game_lab::originalWorldFileLimit)return "文件过大，请选择其他城市存档。";
        }
        return "找不到或无法读取存档，请检查位置和权限。";
    }
    if(error=="world_io_read_changed")return "读取时文件发生变化，请稍后重试。";
    if(error=="world_io_read")return "无法读取存档，请检查文件权限。";
    if(error=="world_checkpoint_checksum"||error=="world_checkpoint_section_checksum")
        return "存档校验失败，请改用备份。";
    if(error=="world_checkpoint_framing"||error=="world_checkpoint_truncated"||error=="world_checkpoint_section_bounds")
        return "存档不完整或格式不符，请重新选择。";
    if(error=="campaign_source_changed"||error=="world_binding_content_changed"||error=="world_binding_resource_set")
        return "原版资源与存档不匹配，请使用保存时的游戏数据。";
    if(error=="campaign_asset_read"||error=="world_binding_missing_file"||error=="world_binding_directory"||
       error=="world_binding_root_open"||error=="world_binding_file_bounds"||error=="world_binding_read"||
       error=="world_restore_resource_stamp"||error=="world_restore_model")
        return "缺少或无法读取原版资源，请检查游戏数据目录。";
    if(error.rfind("world_checkpoint_",0)==0)return "无法识别存档格式或版本，请选择兼容的存档。";
    return "无法恢复这座城市，请尝试其他存档。";
}
- (void)reportWorldOpenFailure:(const std::string&)error path:(NSString*)path {
    if(!error.empty()&&error.find_first_not_of("abcdefghijklmnopqrstuvwxyz_0123456789")==std::string::npos)
        std::fprintf(stderr,"打开存档失败：%s\n",error.c_str());
    _cityPlaybackMessage="打开失败："+worldOpenExplanation(error,path);
    _cityToastShownText=nil; // A deliberate retry is a new event, even for the same file.
    if(_window.visible&&_mainMenuView.window==_window&&!_window.attachedSheet){
        NSAlert* alert=makeImperialAlert();
        alert.messageText=@"无法打开城市存档";
        alert.informativeText=[NSString stringWithUTF8String:_cityPlaybackMessage.c_str()];
        [alert addButtonWithTitle:@"好"].accessibilityIdentifier=@"world-open-failure-dismiss";
        styleImperialAlert(alert);
        [alert beginSheetModalForWindow:_window completionHandler:nil];
    }
}
- (void)onWorldOpen:(id)sender {
    (void)sender;
    const BOOL wasPlaying=_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    if(_cityPlayback)_cityPlayback->pause();
    [self stopCityPlaybackTimer];NSURL* url=[self chooseWorldCheckpointURL];
    if(!url){[self restoreAfterUncommittedWorldDialog:wasPlaying];return;}
    std::string error;
    if(![self openWorldCheckpointPath:url.path error:error]){
        [self reportWorldOpenFailure:error path:url.path];[self restoreAfterUncommittedWorldDialog:wasPlaying];return;
    }
    // Loading from the title screen moves the player into the restored city;
    // the headless presentation harness has no window and stays on its view.
    if(_originalMapView&&_window)[self showTab:7];
    [self updateCityPlaybackStatusText];
    [self restoreCityMapFocusIfActive];
}
static NSString* SavedCityContinuationExplanation(const std::string& raw,NSString* path) {
    NSString* token=raw.empty()?@"unknown":[NSString stringWithUTF8String:raw.c_str()];
    if(raw=="campaign_saved_city_wrong_campaign")
        return @"所选旧城存档属于其他战役，不能用于此续玩任务。（campaign_saved_city_wrong_campaign）";
    if(raw=="campaign_saved_city_wrong_mission")
        return @"该存档不是此续玩任务要求的前置城市关卡。（campaign_saved_city_wrong_mission）";
    if(raw=="campaign_saved_city_not_continuation")
        return @"所选战役任务不是旧城续玩任务。（campaign_saved_city_not_continuation）";
    if(raw=="campaign_mission_out_of_range")
        return @"续玩任务编号超出战役范围。（campaign_mission_out_of_range）";
    if(raw.find("world_checkpoint")!=std::string::npos||raw=="world_io_read_bounds")
        return [NSString stringWithFormat:@"旧城存档已损坏、被截断或格式不符：%@（%@）",path,token];
    return [NSString stringWithFormat:@"无法读取旧城存档：%@（%@）",path,token];
}
// Adopt a verified saved-city continuation. The backend is transactional: a
// missing, damaged, wrong-campaign or wrong-mission checkpoint leaves the live
// city exactly as it was, and this App never falls back to an empty city.
- (BOOL)openSavedCityContinuationCampaign:(NSString*)campaignRelativePath targetMission:(unsigned)targetMission
        sourceCheckpointPath:(NSString*)sourcePath error:(NSString**)outError {
    if(outError)*outError=nil;
    if(campaignRelativePath.length==0||sourcePath.length==0){
        NSString* message=@"旧城续玩需要战役任务和来源存档。";
        if(outError)*outError=message;
        _cityPlaybackMessage=message.UTF8String;[self updateCityPlaybackStatusText];return NO;
    }
    BOOL directory=NO;
    if(![NSFileManager.defaultManager fileExistsAtPath:sourcePath isDirectory:&directory]||directory){
        NSString* message=[NSString stringWithFormat:@"找不到旧城存档文件：%@（world_io_read_bounds）",sourcePath];
        if(outError)*outError=message;
        _cityPlaybackMessage=message.UTF8String;[self updateCityPlaybackStatusText];return NO;
    }
    std::string error;
    auto player=game_lab::AppCityPlayback::fromSavedCityContinuation(*_originalMapSurface,
        campaignRelativePath.UTF8String,targetMission,sourcePath.UTF8String,[self cityPlaybackNowMs],
        _citySession,error);
    if(!player||!player->prepared()){
        if(error.empty())error="campaign_saved_city_unprepared";
        NSString* message=SavedCityContinuationExplanation(error,sourcePath);
        if(outError)*outError=message;
        _cityPlaybackMessage=message.UTF8String;[self updateCityPlaybackStatusText];return NO;
    }
    [self stopCityPlaybackTimer];
    _cityPlayback=std::move(player);
    const auto view=_originalMapSurface->campaignCityView();
    if(!view){
        _cityPlaybackMessage="旧城续玩已载入，但战役身份不可读取。";[self updateCityPlaybackStatusText];return NO;
    }
    [self installCampaignCityView];
    _originalSourceRelative=view->package;
    _originalMapSourceInfo="来源："+view->package+" · 旧城续玩";
    _originalMapPackageSummary=NO;
    _cityPlaybackMessage="已返回旧城续玩："+view->package+" 第 "+std::to_string(view->mission+1)+" 关。";
    if(_cityPalette)[_cityPalette refresh];
    [self showTab:7];
    if(_window)[_window makeKeyAndOrderFront:nil];
    [self renderCityPlaybackFrame];
    [self refreshCityOverlay];
    [self refreshCityMinimap];
    [self refreshCityAdvisors];
    [self refreshCityEmpire];
    [self updateOriginalCityHUD];
    [self updateCityPlaybackStatusText];
    if(outError)*outError=nil;
    return YES;
}
- (void)onReturnSavedCity:(id)sender {
    (void)sender;
    NSMutableArray<NSString*>* titles=[NSMutableArray array];
    std::vector<std::string> packages;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity)continue;
        if(std::find(packages.begin(),packages.end(),source.relativePath)!=packages.end())continue;
        packages.push_back(source.relativePath);
        [titles addObject:CampaignDisplayTitleForPackage(source.relativePath)];
    }
    if(titles.count==0){
        NSAlert* alert=makeImperialAlert();alert.messageText=@"没有可续玩的战役";
        alert.informativeText=@"请先用 --data-root 指定包含 Campaigns/*.pak 的原版数据目录。";
        [alert addButtonWithTitle:@"确定"];styleImperialAlert(alert);[alert runModal];return;
    }
    NSString* current=nil;
    if(const auto* mission=[self selectedCampaignMission])
        current=[NSString stringWithUTF8String:mission->relativePath.c_str()];
    else if(const auto view=_originalMapSurface?_originalMapSurface->campaignCityView():std::nullopt)
        current=[NSString stringWithUTF8String:view->package.c_str()];
    NSPopUpButton* campaigns=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,360,30) pullsDown:NO];
    [campaigns addItemsWithTitles:titles];
    if(current)for(size_t i=0;i<packages.size();++i)
        if(packages[i]==current.UTF8String){[campaigns selectItemAtIndex:NSInteger(i)];break;}
    NSAlert* choose=makeImperialAlert();choose.messageText=@"返回旧城续玩：选择战役";
    choose.informativeText=@"续玩任务会从所选前置城市存档继续，不会创建空城。";
    choose.accessoryView=campaigns;[choose addButtonWithTitle:@"下一步"];[choose addButtonWithTitle:@"取消"];
    styleImperialAlert(choose);
    if([choose runModal]!=NSAlertFirstButtonReturn)return;
    const NSInteger selectedCampaign=campaigns.indexOfSelectedItem;
    if(selectedCampaign<0||size_t(selectedCampaign)>=packages.size())return;
    const std::string package=packages[size_t(selectedCampaign)];
    std::vector<uint8_t> bytes;std::string readError;
    if(!game_lab::detail::readFile(_resourceRoot.resolve(package),128u<<20,bytes)){
        NSAlert* alert=makeImperialAlert();alert.messageText=@"无法读取战役包";
        alert.informativeText=[NSString stringWithUTF8String:readError.c_str()];[alert addButtonWithTitle:@"确定"];
        styleImperialAlert(alert);[alert runModal];return;
    }
    std::vector<unsigned> targets;std::vector<unsigned> sources;
    for(unsigned mission=0;mission<10;++mission)
        if(const auto source=game_lab::originalCampaignSavedCitySourceMission(bytes,mission)){
            targets.push_back(mission);sources.push_back(*source);
        }
    if(targets.empty()){
        NSAlert* alert=makeImperialAlert();alert.messageText=@"该战役没有旧城续玩任务";
        alert.informativeText=@"请选择带有 saved-city 续玩目标的战役。";[alert addButtonWithTitle:@"确定"];
        styleImperialAlert(alert);[alert runModal];return;
    }
    NSPopUpButton* missions=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,360,30) pullsDown:NO];
    for(size_t i=0;i<targets.size();++i)
        [missions addItemWithTitle:[NSString stringWithFormat:@"第 %u 关（前置：第 %u 关）",targets[i]+1,sources[i]+1]];
    NSAlert* chooseMission=makeImperialAlert();chooseMission.messageText=@"返回旧城续玩：选择任务";
    chooseMission.informativeText=@"随后选择该前置城市的 .emworld 存档。";
    chooseMission.accessoryView=missions;[chooseMission addButtonWithTitle:@"选择存档…"];[chooseMission addButtonWithTitle:@"取消"];
    styleImperialAlert(chooseMission);
    if([chooseMission runModal]!=NSAlertFirstButtonReturn)return;
    const NSInteger selectedMission=missions.indexOfSelectedItem;
    if(selectedMission<0||size_t(selectedMission)>=targets.size())return;
    NSURL* url=[self chooseWorldCheckpointURL];if(!url)return;
    NSString* error=nil;
    const BOOL opened=[self openSavedCityContinuationCampaign:[NSString stringWithUTF8String:package.c_str()]
        targetMission:targets[size_t(selectedMission)] sourceCheckpointPath:url.path error:&error];
    if(!opened){
        NSAlert* alert=makeImperialAlert();alert.messageText=@"无法返回旧城续玩";
        alert.informativeText=error.length?error:@"未知错误";[alert addButtonWithTitle:@"确定"];
        styleImperialAlert(alert);[alert runModal];
    }
}
#include "native_visual_app.inc"
#include "native_session_app.inc"

- (const game_lab::MissionGoalNames&)cityGoalNames {
    if(!_cityGoalNames){
        if(_panelStrings.empty())_panelStrings=_media->text("EmperorText.txt");
        _cityGoalNames.emplace(_panelStrings);
    }
    return *_cityGoalNames;
}
- (NSArray<NSString*>*)campaignBriefingGoals:(const std::string&)package {
    std::vector<uint8_t> bytes;
    if(!_media||!game_lab::detail::readFile(_media->resourcePath(package),128u*1024u*1024u,bytes))return nil;
    const auto mission=game_lab::originalCampaignMission(bytes,0,nullptr,&_resourceRoot);
    if(!mission)return nil;
    const auto goals=game_lab::originalCampaignActiveGoals(*mission,0);
    if(!goals)return nil;
    const auto& names=[self cityGoalNames];
    NSMutableArray* lines=[NSMutableArray array];
    for(const auto& goal:*goals)[lines addObject:names.goalText(goal,false)];
    return lines;
}
- (std::optional<std::vector<game_lab::OriginalScenarioGoal>>)selectedMissionGoals {
    const auto* source=[self selectedCampaignMission];
    std::vector<uint8_t> bytes;
    if(!source||!game_lab::detail::readFile(_media->resourcePath(source->relativePath),128u*1024u*1024u,bytes))return std::nullopt;
    const auto mission=game_lab::originalCampaignMission(bytes,*source->mission);
    if(!mission||mission->mapPart!=source->partIndex)return std::nullopt;
    return game_lab::originalCampaignActiveGoals(*mission,*source->mission);
}
- (void)refreshCityPlayerGoals {
    if(!_cityPlayerGoals.superview)return;
    const auto* city=_cityPlayback&&_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    NSString* title=@"当前城市";
    std::optional<std::vector<game_lab::OriginalScenarioGoal>> snapshot;
    BOOL preview=NO;
    // The picker may still point at the previous city after a transition.
    if(!_cityCampaignLabel.empty()){
        const auto suffix=_cityCampaignLabel.rfind(" · 第 ");
        if(suffix!=std::string::npos)
            title=[CampaignDisplayTitleForPackage(_cityCampaignLabel.substr(0,suffix))
                stringByAppendingString:[NSString stringWithUTF8String:_cityCampaignLabel.c_str()+suffix]];
    }else if(!city){
        if(const auto* source=[self selectedCampaignMission]){
            title=[NSString stringWithFormat:@"%@ · 第 %u 关",CampaignDisplayTitleForPackage(source->relativePath),unsigned(*source->mission+1)];
            preview=YES;snapshot=[self selectedMissionGoals];
        }else if([self cityPlaybackSourceSelected]){
            // A SAV preview is read-only: select its saved member, not slot 0.
            std::vector<uint8_t> raw;
            if(game_lab::detail::readFile(_media->resourcePath(_originalSourceRelative),4194304,raw)){
                const auto save=game_lab::decodeOriginalSave(raw);
                if(save.status==game_lab::OriginalSaveStatus::LoadedSnapshot&&save.snapshotRevision==_originalSaveRevision){
                    const auto decoded=game_lab::decodeOriginalMapContainer(raw);
                    if(decoded.complete)if(auto index=game_lab::originalSavedMissionIndex(decoded.payload,save.sizeOffset))
                        snapshot=game_lab::originalSavedActiveGoals(decoded.payload,*index);
                }
            }
        }
    }
    if(city)snapshot=cityGoalsForDisplay(*city);
    const auto& goals=snapshot;
    NSString* briefing=nil;
    _cityPlayerGoals.campaignName=nil;_cityPlayerGoals.cityName=nil;
    if(city&&_media){
        const auto active=_originalMapSurface->campaignCityView();
        if(active&&active->package=="Campaigns/1 Xia Dynasty - Tutorials.pak"&&active->mission<6){
            if(_campaignStories.empty())_campaignStories=_media->text("EmperorMM.txt");
            // Each Xia mission has two pairs: briefing, then victory.
            const auto story=game_lab::campaignStory(active->package);
            const auto row=story.briefing+4*active->mission;
            _cityPlayerGoals.campaignName=game_lab::campaignText(_campaignStories,story.intro,@"任务目标");
            if(city->buildingContext&&city->buildingContext->statistics&&city->buildingContext->trade){
                [self loadEmpireDirectory];
                const int local=city->buildingContext->statistics->currentFaction;
                if(local>=0)if(const auto* place=_empireDirectory.visible(*city->buildingContext->trade,unsigned(local)))
                    _cityPlayerGoals.cityName=@(place->name.c_str());
            }
            briefing=game_lab::campaignText(_campaignStories,row+1);
            if(briefing.length)title=game_lab::campaignText(_campaignStories,row,title);
        }
    }
    [_cityPlayerGoals showTitle:title goals:goals?&*goals:nullptr names:[self cityGoalNames] preview:preview briefing:briefing];
}
- (void)closeCityGoals:(id)sender {
    (void)sender;[_cityPlayerGoals removeFromSuperview];[self restoreCityMapFocusIfActive];
}
- (void)onCityGoals:(id)sender {
    (void)sender;if(![self cityPlaybackSourceSelected]&&![self selectedCampaignMission])return;
    [self dismissAuxiliaryCityPanelsExcept:nil];
    NSView* parent=_window.contentView;
    if(!_cityPlayerGoals){
        _cityPlayerGoals=[[OriginalMissionGoalsView alloc] initWithFrame:parent.bounds];
        _cityPlayerGoals.art=[self cityPanelArt];
        _cityPlayerGoals.backButton.target=self;_cityPlayerGoals.backButton.action=@selector(closeCityGoals:);
    }
    _cityPlayerGoals.frame=parent.bounds;
    [parent addSubview:_cityPlayerGoals positioned:NSWindowAbove relativeTo:nil];
    [self refreshCityPlayerGoals];[_window makeFirstResponder:_cityPlayerGoals];
}
- (void)refreshCityGoalDiagnostics {
    if(!_cityGoalsText)return;
    const bool saved=[self cityPlaybackSourceSelected]&&![self selectedCampaignMission]&&_cityCampaignLabel.empty();
    _cityGoalThreshold.enabled=saved;
    _cityGoalEvaluate.enabled=saved;
    const auto* city=_cityPlayback&&_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    std::string progress;
    if(city&&city->activeGoals){
        progress="当前任务进度（N="+std::to_string(_cityPlayback->status().updates)+"）\n"+
            cityMissionGoals(*cityGoalsForDisplay(*city),true,[self cityGoalNames]);
    }
    if(!_cityCampaignLabel.empty()){
        std::string report=_cityCampaignLabel+"\n"+(progress.empty()?"当前任务目标尚不可读取。":progress);
        _cityGoalsText.string=[NSString stringWithUTF8String:report.c_str()];return;
    }
    if(!saved){
        const auto* source=[self selectedCampaignMission];
        if(!source){_cityGoalsText.string=@"请选择战役任务或城市存档。";return;}
        std::vector<uint8_t> bytes;
        std::string report=source->label+"\n";
        if(const auto goals=[self selectedMissionGoals]){
            report+=goals->empty()?"此任务没有列出目标。":"任务目标\n"+cityMissionGoals(*goals,false,[self cityGoalNames]);
            _cityGoalsText.string=[NSString stringWithUTF8String:report.c_str()];return;
        }
        report+="无法读取这项任务的目标。";
        _cityGoalsText.string=[NSString stringWithUTF8String:report.c_str()];return;
    }
    std::vector<uint8_t> raw;
    if(!game_lab::detail::readFile(_media->resourcePath(_originalSourceRelative),4194304,raw)){
        _cityGoalsText.string=@"无法读取已选择的存档；未保留旧评估。";return;
    }
    const auto save=game_lab::decodeOriginalSave(raw);
    const auto decoded=game_lab::decodeOriginalMapContainer(raw);
    if(!decoded.complete||save.status!=game_lab::OriginalSaveStatus::LoadedSnapshot||save.snapshotRevision!=_originalSaveRevision){
        _cityGoalsText.string=@"存档已变化或不完整；请重新选择来源。未保留旧评估。";return;
    }
    std::string report="来源："+_originalSourceRelative+"\n";
    report+=progress+"\n";
    report+=game_lab::describeAppCityGoalDiagnostics(decoded.payload,save.buildings,_cityGoalThreshold.stringValue.UTF8String);
    _cityGoalsText.string=[NSString stringWithUTF8String:report.c_str()];
}
- (void)onCityGoalEvaluate:(id)sender {(void)sender;[self refreshCityGoalDiagnostics];}
- (void)onCityGoalDiagnostics:(id)sender {
    (void)sender;if(![self cityPlaybackSourceSelected]&&![self selectedCampaignMission])return;
    if(!_cityGoalsPanel){
        const NSRect frame=NSMakeRect(0,0,780,520);
        EmperorDismissablePanel* gp=[[EmperorDismissablePanel alloc] initWithContentRect:frame
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable
            backing:NSBackingStoreBuffered defer:NO];
        _cityGoalsPanel=gp;
        _cityGoalsPanel.title=@"原始城市 · 目标诊断";_cityGoalsPanel.releasedWhenClosed=NO;
        _cityGoalsPanel.hidesOnDeactivate=NO;_cityGoalsPanel.minSize=NSMakeSize(650,400);
        _cityGoalsPanel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        _cityGoalsPanel.backgroundColor=OriginalAdvisorLacquerColor();
        OriginalAdvisorBackdropView* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
        body.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        _cityGoalsPanel.contentView=body;

        NSTextField* label=[NSTextField labelWithString:@"比较阈值（手动核实）"];
        label.frame=NSMakeRect(20,478,184,28);
        label.font=OriginalAdvisorFont(13.0,YES);
        label.textColor=OriginalAdvisorGoldTextColor();
        label.autoresizingMask=NSViewMinYMargin;
        ImperialInstallCenteredCell(label,0.0);
        [body addSubview:label];

        _cityGoalThreshold=[[NSTextField alloc] initWithFrame:NSMakeRect(208,478,148,28)];
        _cityGoalThreshold.placeholderString=@"正整数，非自动目标";_cityGoalThreshold.target=self;
        _cityGoalThreshold.action=@selector(onCityGoalEvaluate:);_cityGoalThreshold.accessibilityIdentifier=@"original-city-goal-threshold";
        _cityGoalThreshold.focusRingType=NSFocusRingTypeNone;
        _cityGoalThreshold.font=OriginalAdvisorDigitFont(13.0);
        _cityGoalThreshold.textColor=OriginalAdvisorIvoryColor();
        _cityGoalThreshold.backgroundColor=OriginalAdvisorLacquerWellColor();
        _cityGoalThreshold.drawsBackground=YES;
        _cityGoalThreshold.autoresizingMask=NSViewMinYMargin;
        [body addSubview:_cityGoalThreshold];

        ImperialChromeButton* evalBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(368,478,128,28)];
        evalBtn.title=@"只读评估";evalBtn.chromeFontSize=13.0;evalBtn.prominent=YES;
        evalBtn.target=self;evalBtn.action=@selector(onCityGoalEvaluate:);
        evalBtn.autoresizingMask=NSViewMinYMargin;
        evalBtn.accessibilityIdentifier=@"original-city-goal-evaluate";
        _cityGoalEvaluate=evalBtn;
        [body addSubview:_cityGoalEvaluate];

        NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(18,18,744,448)];
        scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;scroll.hasVerticalScroller=YES;
        scroll.scrollerStyle=NSScrollerStyleOverlay;scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
        scroll.borderType=NSNoBorder;scroll.drawsBackground=YES;
        scroll.backgroundColor=OriginalAdvisorLacquerWellColor();
        scroll.wantsLayer=YES;scroll.layer.cornerRadius=4.0;
        scroll.layer.borderWidth=1.0;
        scroll.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.38].CGColor;
        _cityGoalsText=[[NSTextView alloc] initWithFrame:scroll.bounds];_cityGoalsText.editable=NO;_cityGoalsText.selectable=YES;
        _cityGoalsText.drawsBackground=YES;
        _cityGoalsText.backgroundColor=OriginalAdvisorLacquerWellColor();
        _cityGoalsText.textColor=OriginalAdvisorIvoryColor();
        _cityGoalsText.font=[NSFont monospacedSystemFontOfSize:12.5 weight:NSFontWeightRegular];
        _cityGoalsText.textContainerInset=NSMakeSize(14,12);
        _cityGoalsText.autoresizingMask=NSViewWidthSizable;
        _cityGoalsText.textContainer.widthTracksTextView=YES;_cityGoalsText.verticallyResizable=YES;
        _cityGoalsText.accessibilityIdentifier=@"original-city-goal-report";
        scroll.documentView=_cityGoalsText;[body addSubview:scroll];
        [_cityGoalsPanel center];
    }
    [self refreshCityGoalDiagnostics];
    [self centerCityPanel:_cityGoalsPanel overMapViewport:YES];
    [_cityGoalsPanel makeKeyAndOrderFront:nil];
}
static NSString* cityTributeLine(const game_lab::AppCityTributeRecord& row,
        const game_lab::MissionGoalNames& names) {
    NSString* detail;
    if(row.resource==29)detail=[NSString stringWithFormat:@"%d 金",int(row.amount)];
    else if(row.resource>0&&size_t(row.resource)<names.goods.size()&&!names.goods[row.resource].empty())
        detail=[NSString stringWithFormat:@"%@ × %d",
            [NSString stringWithUTF8String:names.goods[row.resource].c_str()],int(row.amount)];
    else detail=[NSString stringWithFormat:@"物资未识别 × %d",int(row.amount)];
    return [NSString stringWithFormat:@"%@ · %@",detail,
        [NSString stringWithUTF8String:game_lab::AppCityNotifications::stateName(row.state)]];
}
static NSString* cityTributePanelText(const game_lab::AppCityNotifications* notices,
        const game_lab::AppCityTributeRecord* selected,const game_lab::MissionGoalNames& names,
        const std::string& result) {
    if(!notices)return @"暂无城市消息。";
    NSMutableString* shown=[NSMutableString string];
    if(selected)[shown appendFormat:@"当前消息：%@\n\n",cityTributeLine(*selected,names)];
    using State=game_lab::AppCityTributeState;
    if(notices->saved().empty()&&notices->generated().empty())[shown appendString:@"暂无年贡消息。"];
    const auto append=[&](NSString* heading,State state,bool matches){
        bool wrote=false;
        for(const auto& row:notices->generated())if((row.state==state)==matches){
            if(!wrote){[shown appendFormat:@"%@%@\n",shown.length?@"\n":@"",heading];wrote=true;}
            [shown appendFormat:@"  %@\n",cityTributeLine(row,names)];
        }
    };
    append(@"待处理",State::Pending,true);
    append(@"已结束",State::Pending,false);
    if(!notices->saved().empty()){
        [shown appendFormat:@"%@历史记录（仅查看）\n",shown.length?@"\n":@""];
        for(const auto& row:notices->saved())[shown appendFormat:@"  %@\n",cityTributeLine(row,names)];
    }
    if(!result.empty())[shown appendFormat:@"\n%@",[NSString stringWithUTF8String:result.c_str()]];
    return shown;
}
- (void)onCityNotices:(id)sender {
    if(sender==_cityNoticesButton&&_cityNoticesPanel&&_cityNoticesPanel.visible){
        [_cityNoticesPanel orderOut:nil];
        [self updateCityPlaybackStatusText];
        [self restoreCityMapFocusIfActive];
        return;
    }
    if(![self prepareCityPlayback]){[self updateCityPlaybackStatusText];return;}
    _cityPlayback->pause();[self stopCityPlaybackTimer];
    if(const auto* notices=_cityPlayback->notifications()){
        if(!_cityNoticeSelection||!notices->find(*_cityNoticeSelection))_cityNoticeSelection=notices->nextPending();
    }
    if(!_cityNoticesPanel){
        const NSRect frame=NSMakeRect(0,0,668,456);
        EmperorDismissablePanel* np=[[EmperorDismissablePanel alloc] initWithContentRect:frame
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskUtilityWindow
            backing:NSBackingStoreBuffered defer:NO];
        _cityNoticesPanel=np;
        _cityNoticesPanel.title=@"城市消息";_cityNoticesPanel.releasedWhenClosed=NO;
        _cityNoticesPanel.hidesOnDeactivate=NO;_cityNoticesPanel.floatingPanel=YES;
        _cityNoticesPanel.minSize=NSMakeSize(580,340);
        _cityNoticesPanel.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
        _cityNoticesPanel.backgroundColor=OriginalAdvisorLacquerColor();
        __weak EmperorAppDelegate* weakSelf=self;
        np.onDismissPanel=^{[weakSelf onCloseCityNotices:nil];};

        OriginalAdvisorBackdropView* content=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
        content.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        content.art=[self cityPanelArt];
        _cityNoticesPanel.contentView=content;

        NSTextField* header=[NSTextField labelWithString:@"◆ 城市消息与年贡记录"];
        header.frame=NSMakeRect(22,414,624,26);
        header.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
        header.font=OriginalAdvisorFont(17.0,YES);
        header.textColor=OriginalAdvisorBrightGoldColor();
        ImperialInstallCenteredCell(header,0.0);
        [content addSubview:header];

        NSView* rule=[[NSView alloc] initWithFrame:NSMakeRect(20,406,628,1)];
        rule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
        rule.wantsLayer=YES;
        rule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.62].CGColor;
        [content addSubview:rule];

        NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(20,74,628,320)];
        scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;scroll.hasVerticalScroller=YES;
        scroll.autohidesScrollers=YES;
        scroll.scrollerStyle=NSScrollerStyleOverlay;
        scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
        scroll.borderType=NSNoBorder;scroll.drawsBackground=YES;
        scroll.backgroundColor=OriginalAdvisorLacquerWellColor();
        scroll.contentView.backgroundColor=OriginalAdvisorLacquerWellColor();
        scroll.wantsLayer=YES;scroll.layer.cornerRadius=4.0;
        scroll.layer.borderWidth=1.0;
        scroll.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.40].CGColor;
        _cityNoticesText=[[NSTextView alloc] initWithFrame:scroll.bounds];_cityNoticesText.editable=NO;
        _cityNoticesText.drawsBackground=YES;
        _cityNoticesText.delegate=self;
        _cityNoticesText.linkTextAttributes=@{NSForegroundColorAttributeName:OriginalAdvisorBrightGoldColor(),
            NSUnderlineStyleAttributeName:@(NSUnderlineStyleSingle)};
        _cityNoticesText.backgroundColor=OriginalAdvisorLacquerWellColor();
        _cityNoticesText.textColor=OriginalAdvisorIvoryColor();
        _cityNoticesText.font=OriginalAdvisorFont(13.5,NO);
        _cityNoticesText.textContainerInset=NSMakeSize(16,14);
        _cityNoticesText.autoresizingMask=NSViewWidthSizable;
        _cityNoticesText.textContainer.widthTracksTextView=YES;_cityNoticesText.verticallyResizable=YES;
        _cityNoticesText.accessibilityIdentifier=@"original-city-notices-text";
        scroll.documentView=_cityNoticesText;[content addSubview:scroll];

        NSView* footRule=[[NSView alloc] initWithFrame:NSMakeRect(20,62,628,1)];
        footRule.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
        footRule.wantsLayer=YES;
        footRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.28].CGColor;
        [content addSubview:footRule];

        ImperialChromeButton* acceptBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(20,16,112,34)];
        acceptBtn.title=@"接受";acceptBtn.chromeFontSize=13.5;acceptBtn.enabled=NO;acceptBtn.prominent=YES;
        acceptBtn.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
        acceptBtn.target=self;acceptBtn.action=@selector(onAcceptCityNotice:);
        acceptBtn.accessibilityIdentifier=@"original-city-notice-accept";
        _cityNoticeAccept=acceptBtn;[content addSubview:_cityNoticeAccept];

        ImperialChromeButton* rejectBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(142,16,112,34)];
        rejectBtn.title=@"拒绝";rejectBtn.chromeFontSize=13.5;rejectBtn.enabled=NO;
        rejectBtn.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
        rejectBtn.target=self;rejectBtn.action=@selector(onRejectCityNotice:);
        rejectBtn.accessibilityIdentifier=@"original-city-notice-reject";
        _cityNoticeReject=rejectBtn;[content addSubview:_cityNoticeReject];

        ImperialChromeButton* nextBtn=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(264,16,148,34)];
        nextBtn.title=@"下一条待处理";nextBtn.chromeFontSize=13.5;nextBtn.enabled=NO;
        nextBtn.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
        nextBtn.target=self;nextBtn.action=@selector(onNextCityNotice:);
        nextBtn.accessibilityIdentifier=@"original-city-notice-next";
        _cityNoticeNext=nextBtn;[content addSubview:_cityNoticeNext];

        _cityNoticeLesson=panelButton(content,content.art,NSMakeRect(422,20,96,25),@"本关教学",self,@selector(onCityLesson:));
        _cityNoticeLesson.accessibilityIdentifier=@"original-notice-lesson";
        ImperialChromeButton* close=[[ImperialChromeButton alloc] initWithFrame:NSMakeRect(544,16,104,34)];
        close.title=@"关闭";close.chromeFontSize=13.5;close.keyEquivalent=@"\e";
        close.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
        close.target=self;close.action=@selector(onCloseCityNotices:);
        if(bindCityPanelButton(close,content.art,545))close.frame=NSMakeRect(NSWidth(frame)-36,13,24,24);
        close.accessibilityIdentifier=@"original-city-notices-close";[content addSubview:close];
        [_cityNoticesPanel center];
    }
    _cityNoticeLesson.hidden=![self currentLessonIndex];
    [self dismissAuxiliaryCityPanelsExcept:_cityNoticesPanel];
    [self centerCityPanel:_cityNoticesPanel overMapViewport:YES];
    [_cityNoticesPanel makeKeyAndOrderFront:nil];
    [self updateCityPlaybackStatusText];
}
- (void)onCloseCityNotices:(id)sender {(void)sender;[_cityNoticesPanel orderOut:nil];[self updateCityPlaybackStatusText];[self restoreCityMapFocusIfActive];}
- (void)respondToCityNotice:(game_lab::AppCityTributeDecision)decision {
    if(!_cityPlayback||!_cityNoticeSelection||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto result=_cityPlayback->respondNotification(*_cityNoticeSelection,decision);
    using R=game_lab::AppCityTributeResult;
    switch(result){
        case R::Applied:_cityNoticeActionMessage=decision==game_lab::AppCityTributeDecision::Accept?"本条已接受并入账。":"本条已拒绝，未增加资金。";break;
        case R::AlreadyCompleted:_cityNoticeActionMessage="本条已经处理，没有重复执行。";break;
        case R::Overflow:_cityNoticeActionMessage="账目将超出支持范围，尚未处理。";break;
        case R::MissingLedger:_cityNoticeActionMessage="所需账目尚不可用，尚未处理。";break;
        case R::ReplayRecording:_cityNoticeActionMessage="当前正在记录帧重放，暂不支持处理通知。";break;
        case R::Unsupported:_cityNoticeActionMessage="本条金额不在当前支持范围。";break;
        case R::Stale:_cityNoticeActionMessage="通知已不属于当前城市，未执行。";break;
    }
    // Keep the completed selection. A second click cannot select another offer.
    // The user explicitly chooses the next pending item with its own button.
    [self updateCityPlaybackStatusText];
}
- (void)onAcceptCityNotice:(id)sender {(void)sender;[self respondToCityNotice:game_lab::AppCityTributeDecision::Accept];}
- (void)onRejectCityNotice:(id)sender {(void)sender;[self respondToCityNotice:game_lab::AppCityTributeDecision::Reject];}
- (void)onNextCityNotice:(id)sender {
    (void)sender;const auto* notices=_cityPlayback?_cityPlayback->notifications():nullptr;
    _cityNoticeSelection=notices?notices->nextPending():std::nullopt;_cityNoticeActionMessage.clear();
    [self updateCityPlaybackStatusText];
}
- (game_lab::AppCampaignChoice)pendingCityChoice {
    return _cityPlayback && _cityPlayback->prepared() ? _originalMapSurface->pendingCampaignChoice() : game_lab::AppCampaignChoice::None;
}
- (void)installCampaignCityView {
    [_cityEmpirePanel clearPartnerSelection];
    _cityImageCamera.reset();[self resetCityPreviewResolver];[self resetCityDrag];
    const auto city=_originalMapSurface->campaignCityView().value();
    _cityCampaignLabel=city.package+" · 第 "+std::to_string(city.mission+1)+" 关";
    [self refreshCityPlayerGoals];
    _originalMapResult.terrain=city.terrain;_originalSaveBuildings=city.buildings;_originalSaveLayers.reset();
    if(_cityMinimap)[_cityMinimap installTerrain:_originalMapResult.terrain];
    _originalSaveRevision=0;_originalSelectedSlot.reset();_originalManualCandidate.reset();
    _originalManualVisible.state=NSControlStateValueOff;
    _originalBuildingLocate.enabled=!city.buildings.footprints.empty();_originalBuildingSlot.enabled=_originalBuildingLocate.enabled;
    _originalBuildingSlot.stringValue=_originalBuildingLocate.enabled?[NSString stringWithFormat:@"%zu",city.buildings.footprints.front().slot]:@"";
    _originalMapCameraX.doubleValue=city.terrain.activeSide/2.0;_originalMapCameraY.doubleValue=city.terrain.activeSide/2.0;
    [_originalMapBitPicker selectItemAtIndex:0];
    // Mission transitions, unlike a fresh opening, are new progress even
    // if a replacement scene happens to reuse the previous revision.
    _cityCleanRevision=0;
    _worldReceipt={};_cityNoticeSelection.reset();_cityNoticeActionMessage.clear();
}
- (void)onCityProceed:(id)sender {
    (void)sender;
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::Proceed)return;
    _cityPlaybackMessage=_cityPlayback->proceedCampaignVictory()?"":"当前战役的胜利结算尚不支持。";
    [self updateCityPlaybackStatusText];
}
- (void)onCityEnter:(id)sender {
    if([self pendingCityChoice]==game_lab::AppCampaignChoice::CampaignComplete){
        [self onCityReturnHome:sender];
        return;
    }
    if([self pendingCityChoice]==game_lab::AppCampaignChoice::Bankruptcy){
        NSURL* url=[self chooseWorldCheckpointURL];if(!url)return;
        std::string error;if(![self openWorldCheckpointPath:url.path error:error]){
            [self reportWorldOpenFailure:error path:url.path];[self updateCityPlaybackStatusText];return;}
        [self updateCityPlaybackStatusText];return;
    }
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::EnterCity)return;
    bool continued=false;
    if(const auto city=_originalMapSurface->campaignCityView()){
        std::vector<uint8_t> bytes;
        const unsigned next=city->mission+1;
        continued=game_lab::originalXiaCarryRange({city->package,next},city->mission);
        const auto source=game_lab::detail::readFile(_resourceRoot.resolve(city->package),128u<<20,bytes)?
            game_lab::originalCampaignSavedCitySourceMission(bytes,next):std::nullopt;
        if(source&&*source!=city->mission){
            NSURL* url=[self chooseWorldCheckpointURL];if(!url)return;
            NSString* error=nil;
            if(![self openSavedCityContinuationCampaign:[NSString stringWithUTF8String:city->package.c_str()]
                targetMission:next sourceCheckpointPath:url.path error:&error]){
                NSAlert* alert=makeImperialAlert();alert.messageText=@"无法进入旧城续玩";
                alert.informativeText=error.length?error:[NSString stringWithFormat:
                    @"下一关需要第 %u 关的旧城存档。",*source+1];
                [alert addButtonWithTitle:@"确定"];styleImperialAlert(alert);[alert runModal];
            }
            return;
        }
        if(source)continued=true;
    }
    const auto previousCamera=_cityImageCamera;
    if(!_cityPlayback->startNextCampaignCity(uint32_t([self cityPlaybackNowMs]))){
        _cityPlaybackMessage="进入下一城失败："+_originalMapSurface->cityPlaybackError();
        [self updateCityPlaybackStatusText];return;
    }
    [self installCampaignCityView];
    if(_interactiveLessons)[self armCityLesson];
    if(continued&&previousCamera){
        _cityImageCamera=previousCamera;
        _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%.17g",previousCamera->centerX];
        _originalMapCameraY.stringValue=[NSString stringWithFormat:@"%.17g",previousCamera->centerY];
    }
    _cityPlaybackMessage=continued?"已在原城继续下一关。":"已进入下一城。";[self refreshCityGoalDiagnostics];
    [self renderCityPlaybackFrame];
}
- (void)onCityAdjustLaborPriority:(NSMenuItem*)sender {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const unsigned row=unsigned(sender.tag/2);const int direction=(sender.tag&1)?1:-1;
    const auto value=_cityPlayback->adjustLaborPriority(row,direction);
    _cityPlaybackMessage=value?"行业 "+std::to_string(row)+" 优先级："+std::to_string(*value)+"，工人已重新分配。":"当前无法调整行业工人优先级。";
    [self updateCityPlaybackStatusText];
}
- (void)onCityAdjustTaxRate:(NSMenuItem*)sender {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto rate=_cityPlayback->adjustTaxRate(int(sender.tag));
    _cityPlaybackMessage=rate?"城市税率已调整为 "+std::to_string(*rate)+"%。":"当前无法调整税率。";
    [self updateCityPlaybackStatusText];
}
- (void)onCityAdjustWages:(NSMenuItem*)sender {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto rate=_cityPlayback->adjustWages(int(sender.tag));
    _cityPlaybackMessage=rate?"城市工资已调整为 "+std::to_string(*rate)+"。":"当前无法调整工资。";
    [self updateCityPlaybackStatusText];
}
// Both gift entry points must display the same good that their numeric
// item tag will dispatch. Use the verified EmperorText range, not the
// unrelated advisor classification or an independently maintained name list.
static void addCityGoodsGiftChoice(NSPopUpButton* goods,const game_lab::MissionGoalNames& names,
    unsigned resource,unsigned quantity,std::optional<uint64_t> available=std::nullopt){
    NSString* name=[NSString stringWithUTF8String:names.commodity(resource).c_str()];
    NSString* title=available?[NSString stringWithFormat:@"%@ · %u 单位（可赠库存 %llu）",
        name,quantity,(unsigned long long)*available]:[NSString stringWithFormat:@"%@ · %u 单位",name,quantity];
    [goods addItemWithTitle:title];
    goods.lastItem.tag=NSInteger(resource*10000+quantity);
}
- (void)populateCityGiftChoices:(NSPopUpButton*)goods {
    const auto* state=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    if(state&&state->buildingContext&&state->buildingContext->treasury)
        for(unsigned quantity:_cityPlayback->cashGiftQuantities()){
            [goods addItemWithTitle:[NSString stringWithFormat:@"现金 · %u 金（金库 %d）",
                quantity,*state->buildingContext->treasury]];
            goods.lastItem.tag=NSInteger(290000+quantity);
        }
    const auto& names=[self cityGoalNames];
    for(unsigned r=1;r<=28;++r){
        const auto choices=_cityPlayback->giftQuantities(r);
        if(choices.empty())continue;
        const auto available=_cityPlayback->giftStockAvailable(r);
        for(unsigned quantity:choices)addCityGoodsGiftChoice(goods,names,r,quantity,available);
    }
}
- (NSModalResponse)presentCityGiftPanel:(NSAlert*)panel {return [panel runModal];}
- (NSModalResponse)runPausedCityAlert:(NSAlert*)panel {
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    const auto response=[self presentCityGiftPanel:panel];
    if(playing)[self startCityPlaybackTimer];
    return response;
}
// Resolve once per active campaign mission, never by a global faction
// number or the map from which an earlier checkpoint originated.
- (void)loadEmpireDirectory {
    const auto view=_originalMapSurface?_originalMapSurface->campaignCityView():std::nullopt;
    const auto key=view?std::make_pair(view->package,view->mission):std::pair<std::string,unsigned>{};
    if(key==_empireKey)return;
    _empireKey=key;_empireDirectory={};_empireLand=nil;_empireIcons=nil;
    if(!view)return;
    std::vector<uint8_t> bytes;
    if(!game_lab::detail::readFile(_resourceRoot.resolve(key.first),128u<<20,bytes))return;
    const auto mission=game_lab::originalCampaignMissionData(bytes,key.second,nullptr,&_resourceRoot);
    if(!mission)return;
    _empireDirectory=game_lab::empireDirectory(*mission,_media->text("EmperorText.txt"));
    if(!_empireDirectory.background)return;
    const auto file=_media->resourcePath("DATA/China_MapOfChina0"+std::to_string(_empireDirectory.background)+".jpg");
    if(file.empty())return;
    auto* land=[[NSImage alloc] initWithContentsOfFile:[NSString stringWithUTF8String:file.c_str()]];
    NSImageRep* pixels=land.representations.firstObject;
    if(pixels.pixelsWide!=848||pixels.pixelsHigh!=746)return;
    land.size=NSMakeSize(848,746); // PAK coordinates are pixels, not JPEG print points.
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    NSMutableDictionary* icons=[NSMutableDictionary dictionary];
    for(const auto& place:_empireDirectory.places){
        if(!place.sprite||place.sprite>archive.sprites.size()||icons[@(place.sprite)])continue;
        const auto sprite=_media->sprite(archive,place.sprite-1,"DATA/China_Interface.555");
        const auto& img=sprite.image;
        if(img.valid()&&unsigned(img.width)==place.width&&unsigned(img.height)==place.height){
            NSImage* icon=imageFromPixels(img.width,img.height,img.pixelsBGRA);
            if(icon)icons[@(place.sprite)]=icon;
        }
    }
    _empireIcons=[icons copy];_empireLand=land;
}
- (NSString*)empireName:(unsigned)partner {
    [self loadEmpireDirectory];
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(city&&city->buildingContext&&city->buildingContext->trade)
        if(const auto* place=_empireDirectory.visible(*city->buildingContext->trade,partner))
            return [NSString stringWithUTF8String:place->name.c_str()];
    return [NSString stringWithFormat:@"待核实城市 %u",partner];
}
- (void)onCityGoodsGift:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    NSPopUpButton* cities=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,36,390,30) pullsDown:NO];
    for(unsigned n=0;n<22;++n)if(const auto fee=_cityPlayback->emissaryFee(n)){
        NSString* label=[NSString stringWithFormat:@"%@ · 使者费用 %d",[self empireName:n],*fee];
        [cities.menu addItemWithTitle:label action:nil keyEquivalent:@""].tag=n;
    }
    if(cities.numberOfItems)[cities selectItemAtIndex:0];
    NSPopUpButton* goods=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,390,30) pullsDown:NO];
    goods.accessibilityIdentifier=@"original-city-gift-choices";
    [self populateCityGiftChoices:goods];
    if(!cities.numberOfItems||!goods.numberOfItems){
        _cityPlaybackMessage="赠礼需要可派使者的城市和可用的现金或物资。";[self updateCityPlaybackStatusText];return;
    }
    NSAlert* alert=makeImperialAlert();alert.messageText=@"赠送物资";
    NSView* controls=[[NSView alloc] initWithFrame:NSMakeRect(0,0,400,70)];
    [controls addSubview:cities];[controls addSubview:goods];alert.accessoryView=controls;
    [alert addButtonWithTitle:@"派遣"];[alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    if([self runPausedCityAlert:alert]!=NSAlertFirstButtonReturn)return;
    const unsigned choice=unsigned(goods.selectedItem.tag);
    const bool sent=choice/10000==29?_cityPlayback->sendCashGift(unsigned(cities.selectedItem.tag),choice%10000):
        _cityPlayback->sendGoodsGift(unsigned(cities.selectedItem.tag),choice/10000,choice%10000);
    _cityPlaybackMessage=sent?"赠礼使者已出发。":"未能派出赠礼使者，请检查金库和库存。";
    [self renderCityPlaybackFrame];[self updateCityPlaybackStatusText];
}
static std::string cityTradeRequestText(game_lab::AppTradeRequestAvailability check){
    using B=game_lab::AppTradeRequestBlocker;
    switch(check.blocker){
        case B::None:return "可派遣贸易使节 · 费用 "+std::to_string(check.fee)+" 金";
        case B::OwnCity:return "本城不需要申请贸易。";
        case B::Unavailable:return "该城市目前不接受贸易使者。";
        case B::Embargo:return "该城市仍在贸易封锁期。";
        case B::MissingRoute:return "此路线尚未支持，暂不能派遣贸易使者。";
        case B::Relation:return "以当前外交关系不能再申请贸易。";
        case B::Credit:return "金库余额和可用信用不足以支付使者费用。";
        case B::Departure:return "城内没有可派遣贸易使者的出发建筑。";
        case B::Unbound:return "当前无法确认贸易使者的派遣条件。";
    }
    return "当前无法确认贸易使者的派遣条件。";
}
- (void)onCityRequestTrade:(id)sender {
    (void)sender;if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    NSAlert* alert=makeImperialAlert();alert.messageText=@"派使者开通贸易";
    alert.informativeText=@"选择城市并支付使者费用；答复需等待使者出城及对方处理。";
    NSPopUpButton* choices=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,340,30) pullsDown:NO];
    for(unsigned n=0;n<22;++n)if(const auto check=_cityPlayback->tradeRequestAvailability(n);check.allowed()){
        NSString* label=[NSString stringWithFormat:@"%@ · 费用 %d",[self empireName:n],check.fee];
        [choices.menu addItemWithTitle:label action:nil keyEquivalent:@""].tag=n;
    }
    if(!choices.numberOfItems){_cityPlaybackMessage="目前没有可请求贸易的城市。";[self updateCityPlaybackStatusText];return;}
    [choices selectItemAtIndex:0];
    alert.accessoryView=choices;[alert addButtonWithTitle:@"派遣"];[alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    if([alert runModal]!=NSAlertFirstButtonReturn)return;
    _cityPlaybackMessage=_cityPlayback->requestTrade(unsigned(choices.selectedItem.tag))?"使者已出发。":"无法派遣使者；请检查资金、住处和可用人物。";
    [self renderCityPlaybackFrame];[self updateCityPlaybackStatusText];
}
- (void)onCityConstructionTool:(NSPopUpButton*)tool {
    [_cityPalette dismissPriceList];
    _cityPlaybackMessage.clear();
    const auto abandon=[&]{
        const auto message=_cityPlaybackMessage;
        [self cancelCityConstruction];
        if(!message.empty()){
            _cityPlaybackMessage=message;
            [self updateCityPlaybackStatusText];
        }
    };
    if(tool.selectedItem.tag&&game_lab::cityInspectionOverlay(_cityOverlayMode)){
        [_cityOverlayPicker selectItemAtIndex:0];[self onCityOverlayChanged:nil];
    }
    if(_cityPalette)_cityPalette.activeType=tool.selectedItem.tag;
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::None){abandon();return;}
    if(const auto* item=selectedConstruction(tool)){
        if(![self prepareCityPlayback]){abandon();return;}
        if(const char* reason=game_lab::cityMissionConstructionRefusalText(_originalMapSurface->missionConstructionRefusal(unsigned(item->type)))){
            _cityPlaybackMessage=reason;abandon();return;
        }
        else {
            if(item->type==58){
                const auto* city=_originalMapSurface->cityPlaybackState();
                if(!city||!city->buildingContext||!city->buildingContext->trade){abandon();return;}
                NSAlert* alert=makeImperialAlert();alert.messageText=@"选择贸易伙伴";
                alert.informativeText=@"选择陆路贸易站所属伙伴。外交关系可能暂时阻止贸易。";
                NSPopUpButton* choices=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,300,30) pullsDown:NO];
                const auto& context=*city->buildingContext;const auto& partners=context.trade->partners;
                for(size_t n=0;n<partners.size();++n){const auto& p=partners[n];
                    if(!game_lab::originalPlayerLandTradePartnerListed(context,n))continue;
                    const bool lacquer=std::find(p.sells.begin(),p.sells.end(),14)!=p.sells.end();
                    [choices addItemWithTitle:[NSString stringWithFormat:@"伙伴 %zu%@",n,lacquer?@" · 出售原漆":@""]];
                    choices.lastItem.tag=NSInteger(n);
                    bool already=false;for(const auto& [_,b]:city->buildings)if(b.state.building.type==58&&
                        (b.state.inputs.alive==1||b.state.inputs.alive==3)&&b.state.inputs.model==int(n)){already=true;break;}
                    choices.lastItem.enabled=!already&&game_lab::originalPlayerLandTradePartnerHasQuota(context,n);
                }
                if(!choices.numberOfItems){_cityPlaybackMessage="请先与陆路城市建立贸易关系。";abandon();return;}
                alert.accessoryView=choices;[alert addButtonWithTitle:@"选择"];[alert addButtonWithTitle:@"取消"];
                styleImperialAlert(alert);
                if([alert runModal]!=NSAlertFirstButtonReturn){abandon();return;}
                _cityTradePartner=int(choices.selectedItem.tag);
            }
            [self renderCityPlaybackFrame];
        }
    }
    [self resetCityDrag];
    if(tool.selectedItem.tag==0){
        _cityHoverTile.reset();[((OriginalCityMapView*)_originalMapImage) clearHoverTile];
    }else if(_cityHoverTile){
        const NSPoint point=[_originalMapImage convertPoint:_cityHoverWindowPoint fromView:nil];
        [self onCityMapHover:point];
    }
    [self updateCityHoverLabel];
    [self updateCityPlaybackStatusText];
}
- (std::optional<std::pair<uint32_t,uint32_t>>)cityTileForViewPoint:(NSPoint)point {
    if(!_cityImageCamera||!NSPointInRect(point,_originalMapImage.bounds))return std::nullopt;
    const auto& camera=*_cityImageCamera;
    const NSRect image=[(OriginalCityMapView*)_originalMapImage imageRectForCamera:camera];
    const double x=point.x-NSMinX(image);
    const double y=_originalMapImage.isFlipped?point.y-NSMinY(image):NSMaxY(image)-point.y;
    return game_lab::originalMapCellAtPoint(_originalMapResult.terrain,camera,x,y);
}
- (std::optional<std::pair<uint32_t,uint32_t>>)cityTileForClick:(OriginalCityMapView*)view {
    return [self cityTileForViewPoint:view.clickedPoint];
}
- (NSInteger)cityConstructionCostForType:(NSInteger)type {
    if(type==23)return -1;
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(!city||!city->buildingContext||!city->buildingContext->buildingModels)return -1;
    const auto model=city->buildingContext->buildingModels->find(uint16_t(type));
    return model==city->buildingContext->buildingModels->end()?-1:NSInteger(model->second[0]);
}
- (void)updateCityHoverLabel {
    if(!_cityHoverLabel)return;
    // Construction feedback stays in the right cabinet. The map is kept
    // clear for the ghost and actual city notifications.
    const auto* item=selectedConstruction(_cityConstructionTool);
    if(!item){_cityHoverLabel.hidden=YES;_cityHoverLabel.stringValue=@"";return;}
    NSString* tool=[NSString stringWithUTF8String:item->name];
    const NSInteger cost=[self cityConstructionCostForType:item->type];
    NSString* text=nil;
    if(item->clearing){
        text=_cityHoverTile&&_cityPreviewDragCount?[NSString stringWithFormat:@"拆除 · %zu 格 · 预计 %lld 金",
            _cityPreviewDragCount,(long long)_cityPreviewDragCost]:@"拆除";
        if(!_cityHoverTile)text=[text stringByAppendingString:@"\n点击或拖框，右键退出"];
    }else if([self cityDragStrokeActive]&&cityConstructionSupportsDrag(item->type)){
        text=cost<0?[NSString stringWithFormat:@"%@ · %zu 格",tool,_cityPreviewDragCount]:
            [NSString stringWithFormat:@"%@ · %zu 格 · %lld 金",tool,_cityPreviewDragCount,(long long)_cityPreviewDragCost];
    }else{
        text=cost<0?tool:[NSString stringWithFormat:@"%@ · %ld 金",tool,(long)cost];
    }
    if(![self cityDragStrokeActive]&&(item->type==59||item->type==60||item->type==209||item->type==82||
        (item->byType&&item->width&&item->height&&item->width!=item->height))){
        auto [w,h]=cityConstructionFootprint(*item,unsigned(_cityConstructionRotation));
        if(item->type==82){w=16;h=8;}
        if((item->type==59||item->type==60)&&_cityHoverTile){
            const auto size=((OriginalCityMapView*)_originalMapImage).hoverFootprint;
            w=unsigned(size.width);h=unsigned(size.height);
        }
        text=[text stringByAppendingFormat:@"\n占地 %u×%u",unsigned(w),unsigned(h)];
    }
    if(_cityHoverTile&&!_cityPreviewReason.empty()){
        if(NSString* reason=[NSString stringWithUTF8String:_cityPreviewReason.c_str()])
            text=[text stringByAppendingFormat:@"\n%@",reason];
    }else if(item->type==59||item->type==60){
        text=[text stringByAppendingString:@"\n选择一段直路"];
    }else if(game_lab::originalMarketStallDescriptor(item->type)){
        text=[text stringByAppendingString:@"\n选择集市的空铺位"];
    }else if(item->type==270||item->type==271||item->type==272){
        text=[text stringByAppendingString:item->type==272?@"\n选择仓库":@"\n选择贸易站"];
    }
    if(_cityHoverTile&&_cityDevPanel&&_cityDevPanel.visible)
        text=[text stringByAppendingFormat:@"\n格 (%u, %u)",_cityHoverTile->first,_cityHoverTile->second];
    _cityHoverLabel.stringValue=text;
    _cityHoverLabel.hidden=NO;
    [self layoutCityHoverLabel];
}
- (void)layoutCityHoverLabel {
    if(_cityPalette)[_cityPalette layoutConstructionReadout];
}
// Only actual event messages use the centred map banner.
- (void)layoutCityToast {
    if(!_cityPlaybackStatus||!_originalMapImage)return;
    const NSRect map=_originalMapImage.frame;
    NSString* text=_cityPlaybackStatus.stringValue?:@"";
    const CGFloat needed=std::ceil([text sizeWithAttributes:
        @{NSFontAttributeName:_cityPlaybackStatus.font?:[NSFont systemFontOfSize:11]}].width)+84;
    const CGFloat maxW=std::max(40.0,NSWidth(map)*0.6);
    const CGFloat w=std::min(maxW,std::max(200.0,needed));
    _cityPlaybackStatus.frame=NSMakeRect(std::round(NSMidX(map)-w/2),NSMaxY(map)-6-18,w,18);
    _cityPlaybackStatus.hidden=!_cityToastVisible||text.length==0;
}
- (void)layoutCityPausedBadge {
    if(!_cityPausedBadge||!_originalMapImage)return;
    const NSRect map=_originalMapImage.frame;
    NSString* text=_cityPausedBadge.stringValue?:@"";
    if([text containsString:@"已暂停"]&&NSWidth(map)>=240){
        const CGFloat width=16*std::min<CGFloat>(28,floor((NSWidth(map)-16)/16));
        _cityPausedBadge.pauseTiles=[self cityPanelArt];
        // Include the 2px divider in the 800px visual map width.
        _cityPausedBadge.frame=NSMakeRect(round(NSMidX(map)+1-width/2),NSMaxY(map)-48,width,48);
        return;
    }
    const CGFloat textW=std::ceil([text sizeWithAttributes:
        @{NSFontAttributeName:_cityPausedBadge.font?:[NSFont systemFontOfSize:11]}].width);
    const CGFloat badgeW=std::min<CGFloat>(std::max<CGFloat>(120.0,textW+64.0),std::max<CGFloat>(120.0,NSWidth(map)-24.0));
    _cityPausedBadge.frame=NSMakeRect(std::max<CGFloat>(NSMinX(map)+8.0,NSMaxX(map)-badgeW-12.0),
                                      NSMaxY(map)-32.0,badgeW,22.0);
}
- (void)centerCityPanel:(NSPanel*)panel overMapViewport:(BOOL)overMap {
    if(!panel)return;
    NSRect anchor=_window?_window.frame:NSZeroRect;
    if(overMap&&_window&&_navBar&&_navBar.selectedSegment==7&&_originalMapImage&&_originalMapImage.window==_window){
        const NSRect mapInWindow=[_originalMapImage convertRect:_originalMapImage.bounds toView:nil];
        anchor=[_window convertRectToScreen:mapInWindow];
    }
    const NSSize panelSize=panel.frame.size;
    NSPoint origin=NSIsEmptyRect(anchor)?panel.frame.origin
        :NSMakePoint(std::floor(NSMidX(anchor)-panelSize.width/2.0),
                     std::floor(NSMidY(anchor)-panelSize.height/2.0));
    // Two measured DATA1024 inspections share x=188. The ironworks
    // clicked below the midpoint opens at y=42, the common market at
    // y=264 (bottom at 760). HYPOTHESIS(inspection-layout): retain the
    // 21pt horizontal offset and choose the opposite edge on larger maps.
    if(overMap&&[panel isKindOfClass:OriginalInspectionPanel.class]&&
       _originalMapImage.window==_window&&NSWidth(anchor)>=panelSize.width+42&&
       NSHeight(anchor)>=panelSize.height+2){
        OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
        const NSPoint click=[map convertPoint:map.clickedPoint toView:nil];
        const NSPoint screenPoint=[_window convertPointToScreen:click];
        origin.x+=21;
        origin.y=screenPoint.y<NSMidY(anchor)?NSMaxY(anchor)-panelSize.height-2:NSMinY(anchor);
    }
    if(overMap&&[panel isKindOfClass:OriginalStoragePanel.class]&&
       ((OriginalStoragePanel*)panel).warehouseLayout&&NSWidth(anchor)>=panelSize.width&&NSHeight(anchor)>=panelSize.height){
        origin=NSMakePoint(NSMinX(anchor),NSMaxY(anchor)-panelSize.height-2);
    }
    // HYPOTHESIS(xia-dialog-position): retain the measured offsets relative
    // to the city viewport on larger screens, independently of the sidebar.
    if(overMap&&[panel isKindOfClass:OriginalCityHelpPanel.class]){
        origin.x=NSMinX(anchor)+10;origin.y+=8;
    }
    if(overMap&&[panel isKindOfClass:OriginalHomagePanel.class]){
        origin.x-=7;origin.y-=4;
    }
    if(overMap&&[panel isKindOfClass:OriginalLessonPanel.class]){
        origin.x=NSMinX(anchor)+10;
    }
    if(NSScreen* screen=_window.screen?:panel.screen?:NSScreen.mainScreen){
        const NSRect vis=screen.visibleFrame;
        origin.x=std::clamp(origin.x,NSMinX(vis),std::max(NSMinX(vis),NSMaxX(vis)-panelSize.width));
        origin.y=std::clamp(origin.y,NSMinY(vis),std::max(NSMinY(vis),NSMaxY(vis)-panelSize.height));
    }
    [panel setFrameOrigin:origin];
}
- (BOOL)anyAuxiliaryCityPanelVisible {
    return (_cityAdvisorsPanel&&_cityAdvisorsPanel.visible)||
        (_cityEmpirePanel&&_cityEmpirePanel.visible)||
        (_cityIndustry&&_cityIndustry.reportPanel&&_cityIndustry.reportPanel.visible)||
        (_cityGovernment&&_cityGovernment.report&&_cityGovernment.report.visible)||
        (_cityNoticesPanel&&_cityNoticesPanel.visible)||
        (_cityGoalsPanel&&_cityGoalsPanel.visible);
}
- (void)dismissAuxiliaryCityPanelsExcept:(NSWindow*)keep {
    NSArray* panels=@[
        _cityAdvisorsPanel?:(id)NSNull.null,
        _cityEmpirePanel?:(id)NSNull.null,
        (_cityIndustry?_cityIndustry.reportPanel:nil)?:(id)NSNull.null,
        (_cityGovernment?_cityGovernment.report:nil)?:(id)NSNull.null,
        _cityNoticesPanel?:(id)NSNull.null];
    for(id entry in panels){
        if(entry==NSNull.null)continue;
        NSPanel* panel=(NSPanel*)entry;
        if(panel!=keep&&panel.visible)[panel orderOut:nil];
    }
}
- (void)hideCityToast {
    [_cityToastHideTimer invalidate];_cityToastHideTimer=nil;
    _cityToastVisible=NO;
    if(_cityPlaybackStatus)_cityPlaybackStatus.hidden=YES;
}
// Shows `text` for four seconds when it is a new event. Re-posting the same
// text does not extend the timer. An empty text (playback clears its message
// every frame) lets the running banner finish its four seconds and re-arms
// the next post, even if it repeats the previous wording.
- (void)postCityToast:(NSString*)text {
    if(!_cityPlaybackStatus)return;
    if(text.length==0){
        _cityToastShownText=nil;
        if(!_cityToastVisible){_cityPlaybackStatus.stringValue=@"";_cityPlaybackStatus.hidden=YES;}
        return;
    }
    if([text isEqualToString:_cityToastShownText?:@""])return;
    _cityToastShownText=[text copy];
    _cityPlaybackStatus.stringValue=text;
    _cityToastVisible=YES;
    [self layoutCityToast];
    [_cityToastHideTimer invalidate];
    __weak EmperorAppDelegate* weakSelf=self;
    _cityToastHideTimer=[NSTimer timerWithTimeInterval:4.0 repeats:NO block:^(NSTimer* timer){
        (void)timer;EmperorAppDelegate* owner=weakSelf;if(!owner)return;
        owner->_cityToastHideTimer=nil;[owner hideCityToast];
    }];
    [[NSRunLoop currentRunLoop] addTimer:_cityToastHideTimer forMode:NSRunLoopCommonModes];
}
// Construction preview: the resolver follows the presented surface's archives
// and is rebuilt whenever their identity changes (city reload, campaign switch).
- (game_lab::BuildingPreviewSpriteResolver*)cityPreviewResolver {
    if(!_originalMapSurface){_cityPreviewResolver.reset();_cityPreviewArchives.clear();return nullptr;}
    auto tilesets=_originalMapSurface->previewTilesets();
    std::vector<const game_lab::SG3Archive*> identity;
    for(const auto& t:tilesets)identity.push_back(t.archive);
    if(!_cityPreviewResolver||identity!=_cityPreviewArchives){
        _cityPreviewResolver=std::make_unique<game_lab::BuildingPreviewSpriteResolver>(std::move(tilesets));
        _cityPreviewArchives=std::move(identity);
    }
    return _cityPreviewResolver.get();
}
- (void)resetCityPreviewResolver {_cityPreviewResolver.reset();_cityPreviewArchives.clear();_cityBuildingArt=nil;}
- (void)resetCityDrag {
    _cityDragActive=NO;_cityDragMoved=NO;_cityDragStart.reset();_cityDragEnd.reset();
}
- (BOOL)cityDragStrokeActive {return _cityDragActive&&_cityDragMoved&&_cityDragStart&&_cityDragEnd;}
// Policy tools act on an existing building and have no construction ghost.
static bool cityConstructionHasGhost(NSInteger type){return type!=270&&type!=271&&type!=272;}
// Shop tools convert a real empty market child; their target is not a patch
// of bare ground. Keep the hover anchored to the same owner as the click.
static NSString* cityCropDetails(const game_lab::OriginalBuildingUpdateState& field,
                                 const game_lab::OriginalBuildingUpdateContext& c){
    const auto& tile=field.building;
    NSString* growth=@"—",*fertility=@"—",*harvest=@"—";
    if(field.inputs.industry){
        const auto progress=game_lab::detail::i16(field.inputs.industry->data());
        if(progress>=0)growth=[NSString stringWithFormat:@"%d%%",std::min(100,progress/100)];
    }
    if(c.cycleTail&&tile.imageInputs&&tile.imageInputs->gridIndex<c.cycleTail->cropQuality.size()){
        // HYPOTHESIS(xia-crop-inspection): show the stored soil quality
        // before temporary festival or irrigation yield modifiers.
        const int quality=c.cycleTail->cropQuality[tile.imageInputs->gridIndex];
        fertility=[NSString stringWithFormat:@"%d%%",std::min(100,quality)];
    }
    if(c.month&&*c.month<12){
        for(unsigned n=0;n<12;++n){
            const unsigned m=(*c.month+n)%12;
            if(!game_lab::originalBuildingCropHarvestMonth(tile.type,m).value_or(false))continue;
            harvest=[NSString stringWithFormat:@"%u 月",m+1];break;
        }
    }
    return [NSString stringWithFormat:@"生长进度　%@\n土地肥沃度　%@\n下次收成　%@",growth,fertility,harvest];
}
// Use the live perimeter for a newly placed school. Road assignment and
// staffing can lag a paused edit by a simulation phase.
static bool cityTouchesRoad(const game_lab::OriginalCombinedState& city,const game_lab::OriginalBuildingFootprint& f){
    if(!city.buildingContext||!city.buildingContext->cropBase||!city.buildingContext->activeSide)return false;
    const auto& c=*city.buildingContext;
    const auto road=[&](int x,int y){
        if(x<0||y<0||unsigned(x)>=*c.activeSide||unsigned(y)>=*c.activeSide)return false;
        const size_t cell=*c.cropBase+228*y+x;
        return cell<city.figures.terrain.size()&&(city.figures.terrain[cell]&0x40);
    };
    const int w=int(game_lab::originalFootprintWidth(f)),h=int(game_lab::originalFootprintHeight(f));
    for(int x=f.x;x<f.x+w;++x)if(road(x,f.y-1)||road(x,f.y+h))return true;
    for(int y=f.y;y<f.y+h;++y)if(road(f.x-1,y)||road(f.x+w,y))return true;
    return false;
}
static const game_lab::OriginalBuildingUpdateState* cityBuildingOwner(
    const game_lab::OriginalCombinedState* city,int x,int y) {
    if(!city||!city->buildingContext||x<0||y<0)return nullptr;
    const auto& context=*city->buildingContext;
    if(!context.cropBase||!context.activeSide||unsigned(x)>=*context.activeSide||unsigned(y)>=*context.activeSide||
       !context.terrainOwners)return nullptr;
    const size_t index=size_t(*context.cropBase)+size_t(y)*228+size_t(x);
    if(index>=context.terrainOwners->size())return nullptr;
    const auto found=city->buildings.find(context.terrainOwners->at(index));
    return found==city->buildings.end()?nullptr:&found->second.state;
}
// Manual p. 62; EmperorText 3853–3854. The parent market holds the
// current 0..100 value used for deliveries. Buyer targets and the mix of
// goods still in the mill are not measurements of the food on sale.
static NSString* cityMarketFoodQuality(const game_lab::OriginalFigureBuildingLink* market,
    std::optional<int32_t> bay) {
    if(!market||(market->type!=59&&market->type!=60)||!market->marketStorage||
       market->marketStorage->size()!=6||!bay||*bay<0||size_t(*bay)>=market->marketStorage->size()||
       market->marketStorage->at(size_t(*bay)).resource!=28||!market->marketQuality||
       *market->marketQuality<0||*market->marketQuality>100)return @"目前品质：未知";
    return [NSString stringWithFormat:@"目前品质：%d / 100",*market->marketQuality];
}
// originalBuildingStallHook / originalStallSupplierFirstUpdate. The
// buyer's owner is the stall, not the parent market or a delivery helper.
static NSString* cityStallProcurement(const game_lab::OriginalCombinedState& city,
    const game_lab::OriginalBuildingUpdateState& shop,unsigned resource,uint32_t stock,bool foodBuyingPaused) {
    NSString* unknown=@"采购：未知";
    if(!city.figures.buildings)return unknown;
    const auto& links=*city.figures.buildings;
    const auto slot=shop.building.slot;
    const auto stall=links.find(slot);
    if(stall==links.end()||stall->second.type!=shop.building.type||stall->second.alive!=1||
       stall->second.stallSupplier!=shop.inputs.word30)return unknown;
    const auto id=stall->second.stallSupplier;
    if(id){
        if(id<0)return unknown;
        const auto it=city.figures.figures.find(size_t(id));
        if(it==city.figures.figures.end())return unknown;
        const auto& buyer=it->second;
        if(buyer.slot!=size_t(id)||buyer.type!=24||buyer.alive!=1||buyer.owner<=0||size_t(buyer.owner)!=slot)
            return unknown;
        if(buyer.action==7)return @"采购员正在返回";
        if(buyer.action!=6||buyer.delivery<=0)return unknown;
        const auto dest=links.find(size_t(buyer.delivery));
        if(dest==links.end()||dest->second.alive!=1)return unknown;
        const auto type=dest->second.type;
        if(resource==28)return type==53?@"采购员正前往磨坊":unknown;
        if(type==54)return @"采购员正前往仓库";
        return (type==56||type==58)?@"采购员正前往贸易站":unknown;
    }
    const bool food=resource==28;
    if(game_lab::cityStockpiled(city.figures,resource))return @"采购：全城囤积";
    if(food&&foodBuyingPaused)return @"采购：已暂停新订单";
    if(stock>=(food?400u:200u))return @"库存充足，暂不采购";
    // supplierStatus==1 is NOT proof of an empty source. Check the
    // actual storage of all relevant sites. The source road gate comes
    // before range, policy and route selection in originalBuildingStallSupplier;
    // passing it does not establish that a route or purchase is possible.
    bool present=false,stocked=false;
    for(const auto& [source,entry]:city.buildings){
        const auto& state=entry.state;
        const auto type=state.building.type;
        if(food?type!=53:(type!=54&&type!=56&&type!=58))continue;
        if(state.inputs.alive!=1&&state.inputs.alive!=3)continue;
        const auto found=links.find(source);
        if(found==links.end()||found->second.type!=type)return unknown;
        const auto& b=found->second;
        if(b.alive!=1||!b.storage||b.storage->size()!=8)return unknown;
        present=true;
        for(const auto& bay:*b.storage){
            if(!bay.amount)continue;
            if(!bay.resource||bay.resource>28||bay.amount>bay.capacity)return unknown;
            if(food?bay.resource>9:bay.resource!=resource)continue;
            if(b.roadAccess&&b.roadDistance>0)return @"采购员未出发";
            stocked=true;
        }
    }
    if(!present)return food?@"采购：没有磨坊":@"采购：没有仓库或贸易站";
    if(!stocked)return food?@"采购：磨坊无存粮":@"采购：仓库及贸易站无此商品";
    return food?@"采购：有粮的磨坊均未通过道路检查":@"采购：有货的供货点均未通过道路检查";
}
// Manual pp.61–62. Slot order comes from the market layout, not the
// six inventory bays. Only an actual type-62 child is a vacant stall.
// A saved order uses its own framed fields, not the current 0..100 score.
static NSString* citySavedFoodBounds(const game_lab::OriginalCombinedState& city,size_t slot) {
    const auto order=game_lab::savedMarketFoodOrder(city,slot);
    if(!order)return nil;
    NSArray<NSString*>* names=@[@"乏味的饭菜",@"家常的饭菜",@"鲜美的饭菜"];
    return [NSString stringWithFormat:@"最低品质：%@\n要求品质：%@",
        names[order->minimum-1],names[order->desired-1]];
}
static NSString* cityHunterStock(const game_lab::OriginalCombinedState& city,size_t slot){
    const auto it=city.buildings.find(slot);
    if(it==city.buildings.end()||it->second.state.building.type!=33)return nil;
    const auto& state=it->second.state;
    // The hunter dispatch debits secondaryStock when it allocates a cart.
    // inputs.stock is the building's input stock, not the meat waiting here.
    NSString* stock=state.production&&state.production->secondaryStock>=0
        ?@(state.production->secondaryStock).stringValue:@"未知";
    unsigned active=0;
    for(const auto& [_,f]:city.figures.figures)
        if(f.alive==1&&f.type==40&&f.owner==int(slot))++active;
    return [NSString stringWithFormat:@"野味肉存货 %@　外出猎人 %u",stock,active];
}
static NSString* cityMarketMenu(const game_lab::OriginalCombinedState&,
    const game_lab::OriginalFigureBuildingLink& market,const std::vector<std::string>& text,
    std::optional<std::pair<int,int>> recipe=std::nullopt){
    if(recipe&&recipe->first>=0&&recipe->first<135&&recipe->second>=-1&&recipe->second<135&&
       text.size()>=5299+135&&text[5311]=="炒肉末"){
        NSString* dish=@(text[5299+recipe->first].c_str());
        NSString* seasoning=recipe->second<0?@"":@(text[5299+recipe->second].c_str());
        return [NSString stringWithFormat:@"今日菜单：%@%@",seasoning,dish];
    }
    // HYPOTHESIS(xia-menu-selection): after a fresh delivery, use
    // ingredients actually delivered. The variant RNG is unbound.
    const unsigned foods=market.marketServedFoods;
    auto* dishes=[NSMutableArray array];
    const bool valid=text.size()>5314&&text[5311]=="炒肉末";
    for(unsigned r=1;r<=7;++r)if(foods&(1u<<r)){
        if(valid)[dishes addObject:@(text[5307+r].c_str())];
    }
    if(!dishes.count)return @"今日菜单：等待新的进货记录";
    return [@"今日菜单：" stringByAppendingString:[dishes componentsJoinedByString:@"、"]];
}
static NSString* cityMarketShops(const game_lab::OriginalCombinedState& city,
    const game_lab::OriginalBuildingFootprint& market,bool foodBuyingPaused,
    const std::vector<std::string>& text={},std::optional<std::pair<int,int>> recipe=std::nullopt){
    if(!market.imageInputs||!market.imageInputs->marketOrientation)return @"铺位信息未知";
    const auto& children=market.imageInputs->marketStalls;
    const auto orientation=*market.imageInputs->marketOrientation;
    const game_lab::OriginalFigureBuildingLink* link=nullptr;
    if(city.figures.buildings){
        const auto parent=city.figures.buildings->find(market.slot);
        if(parent!=city.figures.buildings->end()&&parent->second.type==market.type)
            link=&parent->second;
    }
    const auto* stock=link&&link->marketStorage&&link->marketStorage->size()==6?&*link->marketStorage:nullptr;
    auto row=[&](size_t n,std::pair<uint8_t,uint8_t> offset)->NSString*{
        const auto id=children[n];
        const auto found=city.buildings.find(id);
        if(!id||found==city.buildings.end()||std::count(children.begin(),children.end(),id)!=1)return nil;
        const auto& shop=found->second.state;
        const auto& b=shop.building;
        if(b.slot!=id||shop.inputs.parentSlot!=market.slot||(shop.inputs.alive!=1&&shop.inputs.alive!=3)||
           b.size!=2||b.x!=market.x+offset.first||b.y!=market.y+offset.second)return nil;
        if(b.type==62)return @"空铺位";
        const auto descriptor=game_lab::originalMarketStallDescriptor(b.type);
        if(!descriptor)return nil;
        NSString* name=nil;
        for(const auto& item:cityConstructionItems)if(item.type==b.type){name=[NSString stringWithUTF8String:item.name];break;}
        if(!name)return nil;
        const auto bay=shop.inputs.stallResourceIndex;
        const bool known=stock&&bay&&*bay>=0&&size_t(*bay)<stock->size()&&
            stock->at(size_t(*bay)).resource==descriptor->resource&&stock->at(size_t(*bay)).amount<=INT32_MAX;
        NSString* line=[name stringByAppendingString:@"：库存未知"];
        if(known){
            // The bound bay's capacity is distinct from the parent policy
            // limit and the lower threshold that triggers a buyer request.
            const auto& bin=stock->at(size_t(*bay));
            NSString* capacity=bin.capacity<=INT32_MAX?@(bin.capacity).stringValue:@"未知";
            line=[NSString stringWithFormat:@"%@：库存 %u，容量%@",name,unsigned(bin.amount),capacity];
        }
        if(descriptor->resource==28)line=[line stringByAppendingFormat:@"\n%@",
            cityMarketFoodQuality(known?link:nullptr,bay)];
        if(known&&descriptor->resource==28){
            if(stock->at(size_t(*bay)).amount&&!text.empty())
                line=[line stringByAppendingFormat:@"\n%@",cityMarketMenu(city,*link,text,recipe)];
            NSString* saved=citySavedFoodBounds(city,market.slot);
            if(saved)line=[line stringByAppendingFormat:@"\n%@",saved];
        }
        NSString* status=known?cityStallProcurement(city,shop,descriptor->resource,
            stock->at(size_t(*bay)).amount,foodBuyingPaused):@"采购：未知";
        const auto* c=city.buildingContext?&*city.buildingContext:nullptr;
        const auto& i=shop.inputs;
        NSString* required=c&&c->employmentModel&&c->employmentModel->count(b.type)
            ?@(c->employmentModel->at(b.type)).stringValue:@"—";
        NSString* staffing=i.laborDisabled?@"已停工":i.workers>0?@"":@"没有工人";
        // Employment uses the market's entrance, not a nearby exterior road.
        const auto parent=city.buildings.find(market.slot);
        if(c&&c->terrain&&c->cropBase&&parent!=city.buildings.end()){
            const auto& m=parent->second.state.inputs;
            const size_t entrance=*c->cropBase+size_t(m.roadY)*228+m.roadX;
            if(m.operational<=0&&entrance<c->terrain->size()&&!(c->terrain->at(entrance)&0x40))
                staffing=[staffing stringByAppendingString:@"　请用道路工具补铺市场中间的直路"];
        }
        if(!i.workers&&[status isEqualToString:@"采购员未出发"])status=@"采购员未出发（缺工）";
        return [line stringByAppendingFormat:@"\n工人 %d / %@　%@\n%@",i.workers,required,staffing,status];
    };
    NSMutableArray<NSString*>* shops=[NSMutableArray array];
    auto list=[&](const auto& layout){
        if(!layout)return;
        for(size_t n=0;n<layout->stalls.size();++n){
            NSString* line=row(n,layout->stalls[n]);
            [shops addObject:[NSString stringWithFormat:@"%zu · %@",n+1,line?:@"铺位信息未知"]];
        }
    };
    if(market.type==59)list(game_lab::originalPlayerMarketLayout(orientation));
    if(market.type==60)list(game_lab::originalPlayerGrandMarketLayout(orientation));
    return shops.count?[shops componentsJoinedByString:@"\n"]:@"铺位信息未知";
}
static const game_lab::OriginalBuildingUpdateState* cityMarketParent(
    const game_lab::OriginalCombinedState* city,const game_lab::OriginalBuildingUpdateState* owner) {
    if(!city||!owner)return nullptr;
    if(owner->building.type==59||owner->building.type==60)return owner;
    if(!game_lab::originalMarketStallType(owner->building.type)||!owner->inputs.parentSlot)return nullptr;
    const auto found=city->buildings.find(*owner->inputs.parentSlot);
    if(found==city->buildings.end())return nullptr;
    const auto& parent=found->second.state;
    if((parent.building.type!=59&&parent.building.type!=60)||!parent.building.imageInputs)return nullptr;
    const auto& children=parent.building.imageInputs->marketStalls;
    return std::count(children.begin(),children.end(),owner->building.slot)==1?&parent:nullptr;
}
static game_lab::BuildingPreviewPlacement cityShopPreview(const game_lab::OriginalCombinedState* city,
    uint16_t type,int x,int y) {
    const auto* owner=cityBuildingOwner(city,x,y);
    const auto* parent=cityMarketParent(city,owner);
    game_lab::BuildingPreviewPlacement out;
    out.type=type;out.width=out.height=2;
    out.originX=parent&&owner!=parent?owner->building.x:x;
    out.originY=parent&&owner!=parent?owner->building.y:y;
    out.allValid=parent&&owner!=parent&&owner->building.type==62;
    if(!out.allValid)out.reason=parent&&owner!=parent?"铺位已占用":"需放在集市的空铺位";
    for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
        game_lab::BuildingPreviewTile tile;
        tile.x=out.originX+dx;tile.y=out.originY+dy;
        tile.state=out.allValid?game_lab::TilePreviewState::Valid:game_lab::TilePreviewState::Blocked;
        tile.reason=out.allValid?"":(parent&&owner!=parent?"铺位已占用":"需放在集市的空铺位");
        out.tiles.push_back(tile);
    }
    return out;
}

// Evaluates the hovered placement (or the live drag stroke) and composites the
// SG3 ghost plus per-cell diamonds into a camera-sized layer for the map view.
- (void)refreshCityConstructionPreview {
    auto* view=(OriginalCityMapView*)_originalMapImage;
    _cityPreviewReason.clear();_cityPreviewDragCount=0;_cityPreviewDragCost=0;
    const auto* item=selectedConstruction(_cityConstructionTool);
    const auto* state=_originalMapSurface?_originalMapSurface->previewTerrainState():nullptr;
    const auto& terrain=_originalMapResult.terrain;
    if(!view||!item||!_cityHoverTile||!_cityImageCamera||!state||!state->valid()||!terrain.valid()||
       !cityConstructionHasGhost(item->type)||
       _originalMapSurface->missionConstructionRefusal(unsigned(item->type))!=game_lab::AppMissionConstructionRefusal::None){
        [view clearPreviewImage];return;
    }
    const auto& camera=*_cityImageCamera;
    game_lab::DecodedImage layer;size_t count=0;
    if(!game_lab::imagePixelCount(camera.width,camera.height,count)){[view clearPreviewImage];return;}
    layer.width=camera.width;layer.height=camera.height;layer.pixelsBGRA.assign(count,0);
    game_lab::BuildingPreviewOptions options;
    const auto* city=_cityPlayback?_originalMapSurface->cityPlaybackState():nullptr;
    if(city&&city->buildingContext&&city->buildingContext->terrainOwners&&
       city->buildingContext->terrainOwners->size()==size_t(228)*228)options.owners=&*city->buildingContext->terrainOwners;
    if(city&&city->buildingContext&&city->buildingContext->buildings)options.buildings=&*city->buildingContext->buildings;
    if(city&&city->buildingContext&&city->buildingContext->buildingModels)
        options.models=&*city->buildingContext->buildingModels;
    const uint16_t type=uint16_t(item->type);
    const unsigned rotation=unsigned(_cityConstructionRotation)&3u;
    auto* resolver=[self cityPreviewResolver];
    const bool path=type==game_lab::buildingPreviewRoadType||type==game_lab::buildingPreviewDitchType||
        game_lab::buildingPreviewWallType(type);
    // Track painted screen bounds analytically so hover never scans millions of empty pixels.
    uint32_t x0=layer.width,y0=layer.height,x1=0,y1=0;
    const double previewScale=std::max(0.0,game_lab::originalMapEffectiveScale(camera));
    const auto expandBounds=[&](int bx0,int by0,int bx1,int by1){
        const int cx0=std::clamp(bx0,0,int(layer.width));
        const int cy0=std::clamp(by0,0,int(layer.height));
        const int cx1=std::clamp(bx1,0,int(layer.width));
        const int cy1=std::clamp(by1,0,int(layer.height));
        if(cx1>cx0&&cy1>cy0){
            x0=std::min(x0,uint32_t(cx0));y0=std::min(y0,uint32_t(cy0));
            x1=std::max(x1,uint32_t(cx1));y1=std::max(y1,uint32_t(cy1));
        }
    };
    const auto expandDiamond=[&](int tx,int ty){
        if(!(previewScale>0))return;
        const auto [cx,cy]=game_lab::building_preview_detail::anchor(camera,tx,ty);
        const double hw=39.0*previewScale,hh=20.0*previewScale;
        expandBounds(int(std::floor(cx-hw)),int(std::floor(cy-hh)),
                     int(std::ceil(cx+hw)),int(std::ceil(cy+hh)));
    };
    const auto expandSprite=[&](const game_lab::BuildingPreviewSprite& sprite,int ox,int oy){
        if(!(previewScale>0))return;
        const auto [ax,ay]=game_lab::building_preview_detail::anchor(camera,ox,oy);
        for(const auto& spLayer:sprite.layers){
            if(!spLayer.image)continue;
            const double L=ax+spLayer.left*previewScale,T=ay+spLayer.top*previewScale;
            expandBounds(int(std::floor(L)),int(std::floor(T)),
                         int(std::ceil(L+spLayer.image->width*previewScale)),
                         int(std::ceil(T+spLayer.image->height*previewScale)));
        }
    };
    // High-contrast translucent red blocked cell, matching buildingPreviewBlockedColor.
    constexpr uint32_t blocked=game_lab::buildingPreviewBlockedColor;
    bool mask=false;
    const auto paint=[&](const game_lab::BuildingPreviewPlacement& plot,const game_lab::BuildingPreviewSprite* sprite){
        for(const auto& t:plot.tiles)expandDiamond(t.x,t.y);
        if(sprite)expandSprite(*sprite,plot.originX,plot.originY);
        game_lab::paintBuildingPreview(layer,camera,plot,sprite);
    };
    if(item->clearing){
        if(!city||!city->buildingContext){[view clearPreviewImage];return;}
        const bool stroke=[self cityDragStrokeActive];
        const auto start=stroke?*_cityDragStart:*_cityHoverTile;
        const auto end=stroke?*_cityDragEnd:*_cityHoverTile;
        const auto plan=game_lab::planCityDemolition(*city->buildingContext,start.first,start.second,end.first,end.second);
        // Manual pp.25–26: the user marks road sections red with Clear.
        // Use a muted contrasting colour for protected tiles, which are not
        // in the set that will actually be removed.
        constexpr uint32_t protectedSlate=0x901E2E45u;
        for(const auto& p:plan.affected){
            expandDiamond(p.first,p.second);
            game_lab::paintBuildingPreviewDiamond(layer,camera,p.first,p.second,blocked);
        }
        for(const auto& p:plan.protectedCells){
            expandDiamond(p.first,p.second);
            game_lab::paintBuildingPreviewDiamond(layer,camera,p.first,p.second,protectedSlate);
        }
        _cityPreviewDragCount=plan.affected.size();
        _cityPreviewDragCost=plan.estimate;
        _cityPreviewReason=plan.includesMarket?"包含整座集市，不只拆单个铺位":plan.reason;
    }else if([self cityDragStrokeActive]&&cityConstructionSupportsDrag(item->type)){
        const NSInteger price=[self cityConstructionCostForType:item->type];
        const auto drag=game_lab::evaluateBuildingDrag(terrain,*state,type,int(_cityDragStart->first),int(_cityDragStart->second),
            int(_cityDragEnd->first),int(_cityDragEnd->second),rotation,int32_t(std::max<NSInteger>(0,price)),true,options);
        std::set<std::pair<int,int>> planned;
        for(const auto& plot:drag.plots)if(plot.allValid)planned.insert({plot.originX,plot.originY});
        for(const auto& plot:drag.plots){
            std::optional<game_lab::BuildingPreviewSprite> sprite;
            if(resolver&&type!=game_lab::buildingPreviewDemolishType)
                sprite=path?resolver->resolvePathTile(type,plot.originX,plot.originY,terrain,*state,planned):resolver->resolve(type,rotation,plot.originX,plot.originY);
            paint(plot,sprite?&*sprite:nullptr);
        }
        _cityPreviewDragCount=drag.chargedPlots;
        _cityPreviewDragCost=drag.totalCost;
        if(!drag.allValid)_cityPreviewReason=drag.reason;
        else if(std::any_of(drag.plots.begin(),drag.plots.end(),[](const auto& p){return p.fengShuiWarning;}))
            _cityPreviewReason="部分地块风水不佳，仍可建造";
    }else{
        const auto fp=game_lab::buildingPreviewFootprint(type,rotation);
        const auto [appW,appH]=cityConstructionFootprint(*item,rotation);
        const uint8_t w=uint8_t(fp?fp->width:appW),h=uint8_t(fp?fp->height:appH);
        const int x=int(_cityHoverTile->first),y=int(_cityHoverTile->second);
        const bool shop=game_lab::originalMarketStallDescriptor(type).has_value();
        // The Great Palace takes a center click; its foundation predicate
        // checks [x-7,x+8] by [y-3,y+4], not a 16×16 top-left footprint.
        const bool greatPalace=type==82;
        const bool market=type==59||type==60;
        auto plot=market?game_lab::marketPlacementAt(terrain,*state,type,x,y,rotation,options):
            shop?cityShopPreview(city,type,x,y):
            game_lab::evaluateBuildingPlacement(terrain,*state,type,greatPalace?x-7:x,greatPalace?y-3:y,
                greatPalace?16:w,greatPalace?8:h,fp?fp->rotation:rotation,options);
        if(market)[view setHoverTileX:plot.originX y:plot.originY width:plot.width height:plot.height];
        if(greatPalace&&plot.allValid&&(x<8||y<4||x+9>=int(terrain.activeSide)||y+5>=int(terrain.activeSide))){
            plot.allValid=false;plot.reason="超出地图边界";
        }
        // Some placement rules reject the site as a whole (e.g. missing
        // groundwater). Show red even if no individual cell is occupied.
        if(!plot.allValid&&std::none_of(plot.tiles.begin(),plot.tiles.end(),
                [](const auto& t){return t.state==game_lab::TilePreviewState::Blocked;}))
            for(auto& t:plot.tiles)t.state=game_lab::TilePreviewState::Blocked;
        std::optional<game_lab::BuildingPreviewSprite> sprite;
        if(resolver&&fp&&type!=game_lab::buildingPreviewDemolishType)
            sprite=path?resolver->resolvePathTile(type,x,y,terrain,*state,{}):resolver->resolve(type,shop?0:plot.rotation,plot.originX,plot.originY);
        mask=!plot.allValid&&plot.tiles.size()>1;
        paint(plot,sprite?&*sprite:nullptr);
        if(!plot.allValid)_cityPreviewReason=plot.reason;
        else if(plot.fengShuiWarning)_cityPreviewReason="风水不佳，仍可建造";
    }
    // Publish only the computed dirty bounds so AppKit composites a small image.
    if(x1<=x0||y1<=y0){[view clearPreviewImage];return;}
    std::vector<uint32_t> crop(size_t(x1-x0)*(y1-y0));
    for(uint32_t y=y0;y<y1;++y)std::copy_n(layer.pixelsBGRA.begin()+size_t(y)*layer.width+x0,x1-x0,crop.begin()+size_t(y-y0)*(x1-x0));
    if(mask)for(auto& pixel:crop){
        if(pixel&0xff000000u)pixel=(pixel&0xff0000u)?0xffff0000u:0xff00ff00u;
    }
    NSImage* image=imageFromPixels(x1-x0,y1-y0,crop);
    if(!image){[view clearPreviewImage];return;}
    [view setPreviewImage:image imageRect:NSMakeRect(x0,y0,x1-x0,y1-y0) mask:mask];
}
// Left-drag with a stroke-capable tool previews the whole stroke; nothing is
// built until the button is released. Returns YES once the stroke has left the
// press cell, so a stationary press stays an ordinary click.
- (BOOL)onCityMapDrag:(NSPoint)point {
    if(!_cityPlayback||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None){[self onCityMapHover:point];return NO;}
    const auto* item=selectedConstruction(_cityConstructionTool);
    if(!item||!cityConstructionSupportsDrag(item->type)){[self onCityMapHover:point];return NO;}
    auto* view=(OriginalCityMapView*)_originalMapImage;
    if(!_cityDragActive){
        const auto begin=[self cityTileForViewPoint:view.clickedPoint];
        if(!begin){[self onCityMapHover:point];return NO;}
        _cityDragActive=YES;_cityDragMoved=NO;_cityDragStart=begin;_cityDragEnd=begin;
    }
    if(const auto target=[self cityTileForViewPoint:point])_cityDragEnd=target;
    if(_cityDragEnd!=_cityDragStart)_cityDragMoved=YES;
    [self onCityMapHover:point];
    return _cityDragMoved;
}
- (void)onCityMapDragEnd {
    const BOOL commit=[self cityDragStrokeActive];
    const auto start=_cityDragStart;
    auto end=_cityDragEnd;
    const auto* item=selectedConstruction(_cityConstructionTool);
    auto* view=(OriginalCityMapView*)_originalMapImage;
    if(commit&&item&&item->clearing)end=[self cityTileForClick:view];
    [self resetCityDrag];
    if(commit&&!end){[self onCityMapHover:view.clickedPoint];return;}
    if(!commit){[self refreshCityConstructionPreview];[self updateCityHoverLabel];return;}
    [self commitCityDragFrom:*start to:*end];
}
- (void)onCityMapDragCancel {
    const BOOL stroke=_cityDragActive;
    [self resetCityDrag];
    if(stroke)_cityPlaybackMessage.clear();
    [self refreshCityConstructionPreview];
    [self updateCityHoverLabel];
    [self updateCityPlaybackStatusText];
}
- (void)commitCityDemolitionFrom:(std::pair<uint32_t,uint32_t>)start to:(std::pair<uint32_t,uint32_t>)end {
    const auto* city=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    if(!_cityPlayback||!city||!city->buildingContext||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto plan=game_lab::planCityDemolition(*city->buildingContext,start.first,start.second,end.first,end.second);
    const auto before=city->buildingContext->treasury;
    size_t cleared=0,skipped=plan.protectedCells.size();
    for(const auto& p:plan.targets){
        if(_cityPlayback->clearTrees(uint16_t(p.first),uint16_t(p.second)))++cleared;
        else ++skipped;
    }
    _cityPlaybackMessage.clear(); // routine clear feedback belongs in the cabinet, not across the map
    if(cleared){
        if(_media)[self playSFX:@"collapse.wav"];
        [self renderCityPlaybackFrame];
    }else [self updateCityPlaybackStatusText];
    [self refreshCityConstructionPreview];
    [self updateCityHoverLabel];
    if(cleared){
        const auto* live=_originalMapSurface->cityPlaybackState();
        const int64_t charged=before&&live&&live->buildingContext&&live->buildingContext->treasury
            ?int64_t(*before)-int64_t(*live->buildingContext->treasury):0;
        _cityHoverLabel.stringValue=[NSString stringWithFormat:@"已拆除 %zu 处 · 扣费 %lld 金",cleared,(long long)charged];
        if(skipped)_cityHoverLabel.stringValue=[_cityHoverLabel.stringValue stringByAppendingFormat:@"\n跳过 %zu 处",skipped];
    }else if(!plan.reason.empty()){
        _cityHoverLabel.stringValue=[NSString stringWithFormat:@"未拆除 · 未扣费\n%@",[NSString stringWithUTF8String:plan.reason.c_str()]];
    }else _cityHoverLabel.stringValue=@"此处暂不能拆除 · 未扣费";
}
// Commits every valid plot of the stroke in drag order through the same
// per-cell placement transaction as a click. Existing road/wall/ditch cells
// are skipped, so they are never charged.
- (void)commitCityDragFrom:(std::pair<uint32_t,uint32_t>)start to:(std::pair<uint32_t,uint32_t>)end {
    const auto* item=selectedConstruction(_cityConstructionTool);
    const auto* state=_originalMapSurface?_originalMapSurface->previewTerrainState():nullptr;
    if(!item||!_cityPlayback||!state||!state->valid()||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    if(const char* reason=game_lab::cityMissionConstructionRefusalText(_originalMapSurface->missionConstructionRefusal(unsigned(item->type)))){
        [self cancelCityConstruction];_cityPlaybackMessage=reason;[self updateCityPlaybackStatusText];return;
    }
    if(item->clearing){[self commitCityDemolitionFrom:start to:end];return;}
    game_lab::BuildingPreviewOptions options;
    const auto* city=_originalMapSurface->cityPlaybackState();
    if(city&&city->buildingContext&&city->buildingContext->terrainOwners&&
       city->buildingContext->terrainOwners->size()==size_t(228)*228)options.owners=&*city->buildingContext->terrainOwners;
    if(city&&city->buildingContext&&city->buildingContext->buildings)options.buildings=&*city->buildingContext->buildings;
    const unsigned rotation=unsigned(_cityConstructionRotation)&3u;
    // The plan is copied first: each placement republishes the surface state.
    const auto drag=game_lab::evaluateBuildingDrag(_originalMapResult.terrain,*state,uint16_t(item->type),
        int(start.first),int(start.second),int(end.first),int(end.second),rotation,0,true,options);
    size_t placed=0,refused=0;
    _originalMapSurface->beginConstructionUndo();
    for(const auto& plot:drag.plots){
        if(!plot.allValid){++refused;continue;}
        if(std::all_of(plot.tiles.begin(),plot.tiles.end(),[](const auto& t){return t.existing;}))continue;
        if(plot.originX<0||plot.originY<0){++refused;continue;}
        const auto x=uint16_t(plot.originX),y=uint16_t(plot.originY);
        const bool ok=placeCityConstruction(*_cityPlayback,*item,x,y,rotation);
        if(ok)++placed;else ++refused;
    }
    _originalMapSurface->endConstructionUndo(placed!=0);
    const std::string name=item->name;
    if(placed){
        if(_media)[self playSFX:@"place_building.wav"];
        _cityPlaybackMessage=refused?std::to_string(refused)+" 处无法建造。":"";
        [self renderCityPlaybackFrame];
    }else{
        _cityPlaybackMessage="无法沿拖动路径建造"+name+"。";
        [self updateCityPlaybackStatusText];
    }
    [self refreshCityConstructionPreview];
    [self updateCityHoverLabel];
}
- (CityPanelArt*)cityPanelArt {
    if(_inspectionArt||!_media)return _inspectionArt;
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    NSMutableDictionary* art=[NSMutableDictionary dictionary];
    auto load=[&](unsigned id,unsigned w,unsigned h){
        if(id>archive.sprites.size())return false;
        const auto sprite=_media->sprite(archive,id-1,"DATA/China_Interface.555");
        const auto& img=sprite.image;
        if(!img.valid()||img.width!=w||img.height!=h)return false;
        NSImage* tile=imageFromPixels(w,h,img.pixelsBGRA);
        if(!tile)return false;
        art[@(id)]=tile;
        return true;
    };
    for(unsigned id=348;id<=540;++id)if(!load(id,16,16))return nil;
    // Optional faces must not take down the frame on another edition.
    load(230,26,26);
    for(unsigned id=340;id<=347;++id)load(id,24,24);
    for(unsigned id=541;id<=548;++id)load(id,24,24);
    load(550,19,33);
    for(unsigned id=556;id<=571;++id)load(id,16,16);
    for(unsigned id=600;id<=611;++id)load(id,24,24);
    for(unsigned id=616;id<=618;++id)load(id,16,3);
    load(620,16,16);
    for(unsigned id=2086;id<=2093;++id)load(id,416,208);
    _inspectionArt=[art copy];
    return _inspectionArt;
}
- (OriginalInspectionPanel*)makeInspection {
    return [[OriginalInspectionPanel alloc] initWithArt:[self cityPanelArt]];
}
- (NSModalResponse)showInspection:(OriginalInspectionPanel*)panel {
    [panel preparePresentation];
    return [self presentCityCommandPanel:panel];
}
- (NSModalResponse)presentCityMarketSummary:(OriginalInspectionPanel*)panel {return [self showInspection:panel];}
static NSString* cityWorkMaterial(const game_lab::AppIronworksInspection& info){
    using Material=game_lab::AppWorkMaterial;
    NSString* name=nil;
    switch(info.material){
        case Material::IronOre:name=@"铁矿石";break;
        case Material::Timber:name=@"木材";break;
        case Material::Paper:name=@"纸张";break;
        case Material::Unknown:return @"原料库存：未知";
    }
    NSString* quantity=info.units?[NSString stringWithFormat:@"%d",*info.units]:@"未知";
    return [NSString stringWithFormat:@"存储%@：%@",name,quantity];
}
- (NSModalResponse)presentCityWorkSummary:(OriginalInspectionPanel*)panel {return [self showInspection:panel];}
- (void)toggleCityWorkAtX:(int)x y:(int)y inspection:(const game_lab::AppBuildingWorkingInspection&)working
                revision:(uint64_t)revision {
    const auto current=_cityPlayback->inspectBuildingWorking(x,y);
    if(_originalMapSurface->worldRevision()!=revision||!current||current->slot!=working.slot||
       current->type!=working.type||current->working!=working.working){
        _cityPlaybackMessage="建筑状态已改变，请重新查看。";[self updateCityPlaybackStatusText];return;
    }
    const auto result=_cityPlayback->setBuildingWorking(x,y,!working.working);
    _cityPlaybackMessage=result?(*result?"建筑已恢复工作。":"建筑已停止工作，下一轮用工将释放其工人。"):"当前无法改变该建筑的工作状态。";
    [self updateCityPlaybackStatusText];
}
- (void)presentCityObjectInspection:(OriginalInspectionPanel*)panel {[self showInspection:panel];}
// House1 wire fields, shared with the market delivery and service decay
// passes. Service counters are not percentages, days or citywide coverage.
static NSString* cityHouseSupplyDetails(const game_lab::OriginalBuildingUpdateInputs& i){
    if(!i.house)return @"食物与用品：未知\n供水与其他服务：未知";
    const auto& h=*i.house;
    const auto goods=game_lab::originalHouseGoodsFromPayload(h);
    const auto quantity=[&](unsigned index)->NSString*{
        return goods&&goods->at(index)>=0?@(goods->at(index)).stringValue:@"未知";
    };
    const auto service=[&](unsigned wire){return unsigned(h.at(wire-game_lab::originalHousePayloadWireOffset));};
    const auto quality=service(53);
    NSString* score=quality<=100?[NSString stringWithFormat:@"%u / 100",quality]:@"未知";
    // MarketHouse goods 0–6 and the same service slots used by
    // originalBuildingHouseFirstShortfall and originalBuildingWaterStep.
    return [NSString stringWithFormat:
        @"食物库存 %@　品质 %@\n"
         "麻布 %@　瓷器 %@　茶叶 %@\n"
         "丝绸 %@　青铜器 %@　漆器 %@\n\n"
         "服务余量（随时间减少）\n"
         "普通供水 %u　改善供水 %u\n"
         "草药 %u　针灸 %u\n"
         "音乐 %u　杂技 %u　戏剧 %u\n"
         "祖先祭祀 %u　儒学 %u\n"
         "道教 %u　佛教 %u",
        quantity(0),score,quantity(1),quantity(2),quantity(6),quantity(3),quantity(4),quantity(5),
        service(49),service(51),service(44),service(41),service(43),service(42),service(45),
        service(13),service(16),service(14),service(15)];
}
// EmperorText 4298–4300 and originalBuildingMonthlyTaxes. A service
// visit is independent of actual receipts. AnnualFinance clears this
// House1 accumulator for occupied homes, not when a visit expires.
static NSString* cityHouseTaxStatus(const game_lab::OriginalBuildingUpdateInputs& i){
    NSString* coverage=@"未知",*paid=@"未知";
    if(i.house&&i.houseInUse&&i.residents>0&&(i.alive==1||i.alive==3)){
        coverage=i.byte52?@"有":@"无";
        const auto raw=game_lab::detail::u32(i.house->data()+57);
        if(raw<=uint32_t(INT32_MAX-5000))paid=[NSString stringWithFormat:@"%u 金",(raw+5000u)/10000u];
    }
    return [NSString stringWithFormat:@"税吏覆盖：%@　今年已缴税：%@",coverage,paid];
}
static NSString* cityHouseMood(const game_lab::OriginalBuildingUpdateInputs& i){
    if(!i.house||i.residents<=0||(i.alive!=1&&i.alive!=3))return @"本户民情暂无记录";
    // HYPOTHESIS(house-mood-bands): 53BB30 groups the household +8C
    // values at 50, 70 and 80. The exact split between the eight inspection
    // texts (EmperorText 4301..4308) is untraced. Label the reading as an estimate.
    const int risk=i.watchRisk;
    NSString* mood=risk>80?@"居民强烈不满":risk>70?@"许多居民不满意":risk>50?@"有些居民不满意":
        risk>0?@"少数居民不满意":@"居民情绪安定";
    return [NSString stringWithFormat:@"本户民情（估计）　%@　动乱风险 %d",mood,risk];
}
- (NSModalResponse)presentCityHousePage:(OriginalInspectionPanel*)panel {return [self showInspection:panel];}
- (void)presentCityHouseInspection:(const game_lab::OriginalBuildingUpdateState&)house
    context:(const game_lab::OriginalBuildingUpdateContext&)context {
    const auto& i=house.inputs;
    const auto type=house.building.type;
    const bool vacant=i.residents<=0&&(type==2||type==3||type==11);
    if(vacant&&_panelStrings.empty()&&_media)_panelStrings=_media->text("EmperorText.txt");
    auto plotText=[&](size_t index,NSString* fallback){
        return _panelStrings.size()>4358&&_panelStrings[4356]=="没有居民"
            ?[NSString stringWithUTF8String:_panelStrings[index].c_str()]:fallback;
    };
    NSString* title=vacant?plotText(4356,@"没有居民"):(type>=11?@"高级住宅":@"民宅");
    const auto& names=[self cityGoalNames];
    if(!vacant&&type<names.buildings.size()&&!names.buildings[type].empty())title=@(names.buildings[type].c_str());
    // Same thresholds and first unmet service as the simulated phase, without
    // calling it or changing the house. UI wording isn't an original dialog capture.
    NSString* const labels[]={@"",@"",@"草药医生",@"供水",@"针灸",@"音乐",@"杂技",@"戏剧",
        @"食物品质",@"苎麻",@"瓷器",@"茶叶",@"丝绸",@"青铜器或漆器",
        @"",@"",@"",@"",@"",@"",@"",@"祖先祭祀",@"儒学",@"道教或佛教"};
    NSString* advice=@"暂无足够资料判断升级条件。";
    const auto current=game_lab::originalBuildingHouseFirstShortfall(house,context,false);
    const bool top=type==10||type==17;
    const auto next=top?std::nullopt:game_lab::originalBuildingHouseFirstShortfall(house,context,true);
    auto liveRoadStatus=[&]()->int{
        // 2 = connected & reachable, 1 = adjacent road but unreachable from entry, 0 = no adjacent road
        if(i.distance>0)return 2;
        if(context.poolRoadAccess){
            const auto found=context.poolRoadAccess->find(house.building.slot);
            if(found!=context.poolRoadAccess->end()&&found->second.selected){
                if(found->second.distance>0)return 2;
                return 1;
            }
        }
        if(context.cropBase&&context.activeSide&&context.terrain&&context.terrain->size()==51984){
            const unsigned side=std::max(1u,unsigned(house.building.size));
            const int mapSide=int(*context.activeSide);
            for(int dy=-1;dy<=int(side);++dy)for(int dx=-1;dx<=int(side);++dx){
                if(dx>=0&&dx<int(side)&&dy>=0&&dy<int(side))continue;
                if((dx==-1||dx==int(side))&&(dy==-1||dy==int(side)))continue;
                const int nx=int(house.building.x)+dx,ny=int(house.building.y)+dy;
                if(nx<0||ny<0||nx>=mapSide||ny>=mapSide)continue;
                const size_t cell=size_t(*context.cropBase)+size_t(ny)*228u+size_t(nx);
                if(cell<51984&&(context.terrain->at(cell)&0x40u))return 1;
            }
        }
        return 0;
    };
    if(!i.house)advice=@"住宅供给信息未知。";
    else if(vacant){
        const int roadStatus=liveRoadStatus();
        if(roadStatus==2)advice=@"已接道路，等待移民迁入。";
        else if(roadStatus==1)advice=@"道路未连通城市入口，移民暂无法迁入。";
        else advice=@"住宅需要接通道路，移民才能沿路迁入。";
    }
    else if(context.evolutionDisabled.value_or(false))advice=@"当前城市的住宅升级已停用。";
    else if(top){
        // Manual pp.29–32: both final tiers still depend on their
        // current supply. Do not infer a next model or a countdown.
        if(i.model!=(type==10?7:14)||!current)advice=@"已达最高等级。维持所需的供给未知。";
        else if(*current)advice=[NSString stringWithFormat:@"已达最高等级。\n维持当前等级还缺：%@。",labels[*current]];
        else advice=@"已达最高等级。当前等级所需的供给已满足。";
    }
    else if(current&&*current&&type!=11)advice=[NSString stringWithFormat:@"维持当前等级还缺：%@。",labels[*current]];
    else if(next){
        // 519120 chooses an evolution direction from the current
        // model before asking for the higher tier's services.
        const bool known=context.houseModels&&context.houseModels->count(i.model)&&i.modelDesirability;
        if(known&&type!=12&&!context.forceHouseEvolution.value_or(false)&&
           *i.modelDesirability<context.houseModels->at(i.model)[1])
            advice=@"周围建筑降低了地段吸引力，住宅暂时不能升级。";
        else if(*next)advice=[NSString stringWithFormat:@"升级还缺：%@。",labels[*next]];
        else if(known)advice=@"当前记录的供给与地段已满足要求。";
    }
    if(i.residents>0&&i.distance<=0)advice=[advice stringByAppendingString:@"\n当前没有道路连接。"];
    NSString* occupancy=[NSString stringWithFormat:@"%d 人",i.residents];
    if(context.houseModelCapacity){
        const auto cap=context.houseModelCapacity->find(int(i.model)+(type==11));
        if(cap!=context.houseModelCapacity->end()&&cap->second>=0)
            occupancy=[NSString stringWithFormat:@"%d / %d 人",i.residents,cap->second];
    }
    NSString* summary=vacant
        ?[NSString stringWithFormat:@"状态：没有居民（%@）\n%@",occupancy,advice]
        :[NSString stringWithFormat:@"居民：%@　%@\n%@",occupancy,
            !i.house||i.houseWater>2?@"供水未知":i.houseWater?@"已有供水":@"尚未供水",advice];
    if(!vacant){
        NSString* quality=!current?@"暂无评估":*current?@"当前供给不足":@"满足当前住宅需求";
        summary=[summary stringByAppendingFormat:@"\n生活品质　%@\n%@\n%@",quality,cityHouseMood(i),cityHouseTaxStatus(i)];
    }
    NSString* supplies=cityHouseSupplyDetails(i);
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    bool expanded=false;
    for(;;){
        OriginalInspectionPanel* panel=[self makeInspection];
        panel.messageText=expanded?[title stringByAppendingString:@" · 供给详情"]:title;
        panel.informativeText=expanded?supplies:summary;
        if(vacant&&!expanded){
            panel.vacantMessage=plotText(3375,@"这里还没有居民。");
            const int road=liveRoadStatus();
            panel.vacantAdvice=road==2?plotText(4357,advice):road==0?plotText(4358,advice):advice;
            panel.continuePrompt=plotText(284,@"右击继续");
        }else if(vacant)panel.informativeText=[summary stringByAppendingFormat:@"\n\n%@",supplies];
        [panel addButtonWithTitle:@"关闭"];
        [panel addButtonWithTitle:expanded?@"返回概况":@"供给详情"];
        if([self presentCityHousePage:panel]!=NSAlertSecondButtonReturn)break;
        expanded=!expanded;
    }
    if(playing)[self startCityPlaybackTimer];
}
- (BOOL)presentCityWalkerInspection:(const game_lab::OriginalFigure&)figure
    city:(const game_lab::OriginalCombinedState&)city {
    // Model names are from EmperorFigureModels. Only ordinary documented
    // walkers are handled here; hero commands and effects use other paths.
    static NSString* const names[]={@"劳工",@"迁入者",@"迁出者",@"无家可归者",@"乞丐",@"劫匪",
        @"小偷",@"强盗",@"带病行人",@"推车工",@"货运车",@"仓库工人",@"送货员",@"商贩",
        @"市集采购员",@"采购员随从",@"农夫",@"税吏",@"水夫",@"瞭望塔守卫",@"草药医生",
        @"针灸师",@"杂技演员",@"戏剧演员",@"乐师",@"宗教或教育行人",@"传令员",
        @"节庆表演者",@"贵族夫妇",@"巡视员",@"猎人",@"伐木工",@"采矿工",@"间谍",@"使者",@"贸易商"};
    if(!game_lab::originalFigureHasLiveRecord(figure)||figure.type<10||
        size_t(figure.type-10)>=sizeof(names)/sizeof(names[0]))return NO;
    OriginalInspectionPanel* panel=[self makeInspection];panel.messageText=names[figure.type-10];
    NSMutableArray<NSString*>* lines=[NSMutableArray array];
    if(figure.type==28)[lines addObject:@"给附近的民宅送水。"];
    if(figure.alive==1&&figure.slot&&figure.owner>0&&city.figures.buildings){
        const auto& links=*city.figures.buildings;
        const auto owner=links.find(size_t(figure.owner));
        const auto live=city.figures.figures.find(figure.slot);
        if(live!=city.figures.figures.end()&& &live->second==&figure&&owner!=links.end()&&
           (owner->second.alive==1||owner->second.alive==3)){
            const auto& link=owner->second;
            if(figure.type==21||figure.type==22){
                // Describe this slot only. A second registered buyer can be
                // empty while its sibling already carries goods home.
                NSString* state=game_lab::storageCartState(city.figures,size_t(figure.owner),&link,
                    [self cityGoalNames],int(figure.slot),figure.type);
                if(state){
                    [lines addObject:link.type==53?@"所属建筑：磨坊":@"所属建筑：仓库"];
                    [lines addObject:(figure.amount||figure.action==9)?state:[@"空车　" stringByAppendingString:state]];
                }
            }else if(link.primaryFigure==int(figure.slot)||
                std::find(link.secondaryFigures.begin(),link.secondaryFigures.end(),int(figure.slot))!=link.secondaryFigures.end()){
                for(const auto& item:cityConstructionItems)if(item.type==link.type){
                    [lines addObject:[NSString stringWithFormat:@"所属建筑：%@",[NSString stringWithUTF8String:item.name]]];break;
                }
                // Only an ordinary registered production cart uses subtype
                // for the shipment here. Never treat market walkers, traders
                // or their unrelated amount fields as loads.
                if(figure.type==19&&link.alive==1&&link.primaryFigure==int(figure.slot)&&
                   figure.action>=6&&figure.action<=9&&
                   figure.amount>0&&figure.subtype>0&&figure.subtype<=27){
                    const auto building=city.buildings.find(size_t(figure.owner));
                    if(building!=city.buildings.end()&&building->second.state.building.type==link.type&&
                       building->second.state.inputs.output==figure.subtype)
                        [lines addObject:[NSString stringWithFormat:@"载货：%@ %d 件",
                            [NSString stringWithUTF8String:[self cityGoalNames].commodity(figure.subtype).c_str()],figure.amount]];
                }
            }
        }
    }
    panel.informativeText=[lines componentsJoinedByString:@"\n"];
    [panel addButtonWithTitle:@"确定"];
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];[self presentCityObjectInspection:panel];
    if(playing)[self startCityPlaybackTimer];
    return YES;
}
- (NSModalResponse)presentCityCommandPanel:(NSPanel*)panel {
    [self centerCityPanel:panel overMapViewport:YES];
    [_window addChildWindow:panel ordered:NSWindowAbove];
    const NSModalResponse result=[NSApp runModalForWindow:panel];
    [_window removeChildWindow:panel];[panel orderOut:nil];[_window makeKeyWindow];
    [self restoreCityMapFocusIfActive];
    return result;
}
- (NSModalResponse)presentCityStoragePanel:(OriginalStoragePanel*)panel {
    return [self presentCityCommandPanel:panel];
}
- (void)showCityHomage {
    if(!_cityPlayback||!_cityPlayback->prepared()||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto& status=_cityPlayback->status();
    const bool playing=status.state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    const auto revision=_originalMapSurface->worldRevision();
    const auto* city=status.strictPremises||status.experiment?nullptr:_originalMapSurface->cityPlaybackState();
    auto* panel=[[OriginalHomagePanel alloc] initWithCity:city names:[self cityGoalNames]];
    NSMutableDictionary* portraits=[NSMutableDictionary dictionary];
    if(_media){
        // China_Unloaded record 347 is Nu Wa in the Xia III hero picker.
        // HYPOTHESIS(xia-hero-portraits): following entries use the text order.
        const auto atlas=_media->sg3("DATA/China_Unloaded.sg3");
        for(unsigned hero=0;hero<12&&346+hero<atlas.sprites.size();++hero){
            const auto face=_media->sprite(atlas,346+hero,"DATA/China_Unloaded.555");
            const auto& image=face.image;
            if(image.valid()&&image.width==65&&image.height==110)
                portraits[@(hero)]=imageFromPixels(65,110,image.pixelsBGRA);
        }
    }
    [panel applyArt:[self cityPanelArt] portraits:portraits goods:_cityMarketIcons];
    panel.onTopicHelp=^{[self showCityHelpTopic:107 sender:nil];};
    if([self presentCityCommandPanel:panel]==NSModalResponseOK&&panel.confirm.enabled){
        if(_originalMapSurface->worldRevision()==revision&&
           _originalMapSurface->offerHeroGoods(panel.hero,panel.resource,panel.quantity)){
            _cityPlaybackMessage=std::string("已举行祭祀：")+panel.preview.stringValue.UTF8String;
            [self renderCityPlaybackFrame];
        }else{
            _cityPlaybackMessage="未能举行祭祀，未扣除祭品。";[self updateCityPlaybackStatusText];
        }
    }
    if(playing)[self startCityPlaybackTimer];
}
- (void)inspectCityStorage:(const game_lab::OriginalBuildingUpdateState&)target
    city:(const game_lab::OriginalCombinedState&)city {
    const unsigned type=target.building.type;
    const auto x=target.building.x,y=target.building.y;
    NSString* title=type==53?@"磨坊":@"仓库";
    const auto* context=city.buildingContext?&*city.buildingContext:nullptr;
    const auto* links=city.figures.buildings?&*city.figures.buildings:nullptr;
    const game_lab::OriginalFigureBuildingLink* link=nullptr;
    if(links)if(auto found=links->find(target.building.slot);found!=links->end()&&found->second.type==type)
        link=&found->second;
    const auto index=link?link->storagePolicy:std::nullopt;
    const auto* policy=index&&city.figures.goods&&*index<city.figures.goods->policies.size()
        ?&city.figures.goods->policies[*index]:nullptr;
    const bool editable=context&&index&&context->goodsRecords&&
        *index<context->goodsRecords->size()&&context->goodsRecords->at(*index).alive&&
        context->goodsRecords->at(*index).owner==int(target.building.slot);
    std::vector<game_lab::StoragePanelItem> items;
    NSString* summary=@"这个存档没有提供可读取的库存和指令。";
    uint64_t total=0,capacity=0;
    int staffing=-1;
    if(context&&policy&&link&&link->storage){
        unsigned filledBays=0;
        std::array<uint64_t,36> quant{};
        for(const auto& bay:*link->storage){
            filledBays+=bay.amount!=0;total+=bay.amount;capacity+=bay.capacity;
            if(bay.resource<quant.size())quant[bay.resource]+=bay.amount;
        }
        if(context->employmentModel){
            const auto row=context->employmentModel->find(type);
            if(row!=context->employmentModel->end())staffing=row->second;
        }
        NSString* workers=staffing>=0?[NSString stringWithFormat:@"%d / %d",target.inputs.workers,staffing]:
            [NSString stringWithFormat:@"%d",target.inputs.workers];
        summary=[NSString stringWithFormat:@"存量 %llu / %llu 件　货格 %u / %zu　工人 %@",
            (unsigned long long)total,(unsigned long long)capacity,filledBays,link->storage->size(),workers];
        const auto& names=[self cityGoalNames];
        for(unsigned r=1;r<quant.size();++r){
            const bool listed=game_lab::originalPlayerStorageLists(*context,*link,r);
            if(!listed&&!quant[r])continue;
            const auto label=r<names.goods.size()&&!names.goods[r].empty()?names.goods[r]:"物资 "+std::to_string(r);
            const bool canGet=game_lab::originalPlayerStorageCanGet(*context,*city.figures.goods,
                !_cityPlayback->status().strictPremises&&!_cityPlayback->status().experiment&&
                city.process.stationPartialReturnHypothesis==true&&city.process.schedulerGate16==0,*link,r);
            items.push_back({r,label,quant[r],policy->accept[r],policy->limit[r],listed,editable,canGet,
                editable?game_lab::storageAdmissionSpace(*link,r):std::nullopt});
        }
    }
    NSString* dispatch=game_lab::storageDispatchStatus(target,context);
    NSArray* carts=game_lab::storageCartLines(city.figures,target.building.slot,link,[self cityGoalNames],!dispatch.length);
    auto* panel=[[OriginalStoragePanel alloc] initWithTitle:title summary:summary carts:carts dispatch:dispatch items:items];
    [panel applyPanelArt:[self cityPanelArt]];
    if(type==54&&capacity&&!items.empty()){
        panel.onTopicHelp=^{[self showCityHelpTopic:10 sender:nil];};
        [panel showWarehouseWithUnits:total capacity:capacity workers:target.inputs.workers
            needed:staffing stopped:target.inputs.laborDisabled art:[self cityPanelArt] icons:_cityMarketIcons];
    }
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    if([self presentCityStoragePanel:panel]==NSModalResponseOK){
        const auto changes=[panel changes];
        if(!changes.empty()){
            if(_cityPlayback->configureCityStorageIntake(x,y,changes)){
                _cityPlaybackMessage="入库指令已更新。";[self renderCityPlaybackFrame];
            }else {_cityPlaybackMessage="未能更改这座建筑的入库指令。";[self updateCityPlaybackStatusText];}
        }
    }
    if(playing)[self startCityPlaybackTimer];
}
- (void)onCityMapInspection:(OriginalCityMapView*)view {
    if(!_cityPlayback||!_cityImageCamera||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto* city=_originalMapSurface->cityPlaybackState();
    if(!city)return;
    const auto filter=game_lab::cityBuildingFilter(_cityOverlayMode);
    const auto& camera=*_cityImageCamera;
    const NSRect image=[view imageRectForCamera:camera];
    const NSPoint point=view.clickedPoint;
    const auto hit=_originalMapSurface->pickSavedCityObject(camera,point.x-NSMinX(image),
        view.isFlipped?point.y-NSMinY(image):NSMaxY(image)-point.y,filter);
    if(hit.slot&&hit.figure){
        const auto figure=city->figures.figures.find(hit.slot);
        if(figure!=city->figures.figures.end()&&[self presentCityWalkerInspection:figure->second city:*city])return;
    }
    if(filter==game_lab::CityBuildingFilter::None)return;
    auto tile=[self cityTileForClick:view];
    const game_lab::OriginalBuildingUpdateState* owner=nullptr;
    if(hit.slot&&!hit.figure){
        const auto found=city->buildings.find(hit.slot);
        if(found!=city->buildings.end()&&(found->second.state.inputs.alive==1||found->second.state.inputs.alive==3)){
            owner=&found->second.state;
            // Keep the real clicked footprint cell when possible; use the
            // visible object's origin when its roof projects outside it.
            if(!tile||cityBuildingOwner(city,int(tile->first),int(tile->second))!=owner)
                tile=std::make_pair(uint32_t(owner->building.x),uint32_t(owner->building.y));
        }
    }
    if(!tile)return;
    if(!owner)owner=cityBuildingOwner(city,int(tile->first),int(tile->second));
    if(owner&&!game_lab::cityReportShowsBuilding(filter,owner->building.type))return;
    if(!owner&&city->buildingContext&&city->buildingContext->cropBase){
        const size_t cell=*city->buildingContext->cropBase+tile->second*game_lab::OriginalMapTerrain::storageSide+tile->first;
        if(cell<city->figures.terrain.size()&&(city->figures.terrain[cell]&0x40)){
            // A sprite hit takes priority. Clicking the road around it still
            // reports the people on this cell, excluding effects and animals.
            unsigned people=0;
            for(const auto& [slot,f]:city->figures.figures)
                if(slot&&f.alive==1&&!f.hidden&&f.cell==cell&&f.type>=10&&f.type<=45)++people;
            const bool resume=_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
            [self stopCityPlaybackTimer];
            auto* panel=[self makeInspection];panel.messageText=@"道路";
            panel.informativeText=people?[NSString stringWithFormat:@"这里有 %u 名行人。",people]:@"这里没有人。";
            [panel addButtonWithTitle:@"关闭"];
            auto* help=[panel addButtonWithTitle:@"帮助"];help.target=self;help.action=@selector(onCityHelpTopics:);
            [self presentCityObjectInspection:panel];
            if(resume)[self startCityPlaybackTimer];
            return;
        }
    }
    if(owner&&owner->building.type==161&&(owner->inputs.alive==1||owner->inputs.alive==3)){
        const bool resume=_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
        [self stopCityPlaybackTimer];
        auto* panel=[self makeInspection];
        panel.messageText=@"碎石";panel.informativeText=@"这个建筑物已经化为尘土了。";
        [panel addButtonWithTitle:@"关闭"];
        [self presentCityObjectInspection:panel];
        if(resume)[self startCityPlaybackTimer];
        return;
    }
    if(owner&&city->buildingContext&&game_lab::originalBuildingIsCropField(owner->building.type)){
        const auto descriptor=game_lab::originalBuildingCatalogFind(owner->building.type);
        const bool resume=_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
        [self stopCityPlaybackTimer];
        auto* panel=[self makeInspection];
        panel.messageText=descriptor&&descriptor->outputResource?
            [NSString stringWithUTF8String:[self cityGoalNames].commodity(descriptor->outputResource).c_str()]:@"农作物";
        panel.informativeText=cityCropDetails(*owner,*city->buildingContext);
        [panel addButtonWithTitle:@"关闭"];
        // EmperorMM topic 33 covers the five food crops and hemp.
        panel.onTopicHelp=^{[self showCityHelpTopic:33 sender:nil];};
        [self presentCityObjectInspection:panel];
        if(resume)[self startCityPlaybackTimer];
        return;
    }
    if(owner&&city->buildingContext&&game_lab::originalBuildingIsHouse(owner->building.type)){
        [self presentCityHouseInspection:*owner context:*city->buildingContext];
        return;
    }
    if(owner&&(owner->building.type==53||owner->building.type==54)){
        [self inspectCityStorage:*owner city:*city];return;
    }
    const auto* market=cityMarketParent(city,owner);
    if(market&&market->building.imageInputs){
        // Manual pp.61–62: the market's right-click view lists shops and
        // inventory. Purchase settings apply only to this market.
        const size_t marketSlot=market->building.slot;
        const auto buying=_cityPlayback->marketFoodBuying(marketSlot);
        const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
        [self stopCityPlaybackTimer];
        OriginalInspectionPanel* panel=[self makeInspection];
        panel.messageText=market->building.type==60?@"大市场":@"小市场";
        if(_panelStrings.empty()&&_media)_panelStrings=_media->text("EmperorText.txt");
        panel.informativeText=cityMarketShops(*city,market->building,buying==false,_panelStrings,_originalMapSurface->citySavedMenu(marketSlot));
        if([panel.informativeText containsString:@"空铺位"]){
            panel.informativeText=[panel.informativeText stringByAppendingString:
                @"\n提示：在右侧「商业 → 店铺」中选择食品铺等摊位，再点击集市中的空铺位即可开设。"];
        }
        [panel addButtonWithTitle:@"关闭"];
        const auto revision=_originalMapSurface->worldRevision();
        if(buying){
            NSString* state=*buying?@"食品采购设置：允许新订单。":@"本集市暂停采购食品，已有存货仍可出售。";
            panel.informativeText=[panel.informativeText stringByAppendingFormat:@"\n\n%@",state];
            [panel addButtonWithTitle:*buying?@"停止采购食品":@"恢复采购食品"].accessibilityIdentifier=@"market-food-buying";
        }
        const auto minimum=_cityPlayback->marketFoodMinimum(marketSlot);
        const auto desired=_cityPlayback->marketFoodDesired(marketSlot);
        InspectionGrades *grades=nil,*upper=nil;
        if(minimum&&desired){
            upper=[[InspectionGrades alloc] initWithLabel:@"要求品质" value:*desired art:panel.art];
            InspectionBoundsControlsView* controls=[[InspectionBoundsControlsView alloc] initWithFrame:NSMakeRect(0,0,416,92)];
            auto addRow=[&](InspectionGrades* row,CGFloat y){
                storageLabel(controls,row.accessibilityLabel,NSMakeRect(0,y+5,72,22),NSTextAlignmentLeft,14,YES);
                row.frameOrigin=NSMakePoint(72,y);[controls addSubview:row];
            };
            grades=[[InspectionGrades alloc] initWithLabel:@"最低品质" value:*minimum art:panel.art];
            addRow(grades,52);
            addRow(upper,18);
            __weak InspectionGrades* weakGrades=grades;
            __weak InspectionGrades* weakUpper=upper;
            __weak InspectionBoundsControlsView* weakControls=controls;
            void (^refreshHint)(NSInteger)=^(NSInteger seg){
                (void)seg;
                if(!weakGrades||!weakUpper||!weakControls)return;
                weakControls.validationHint=weakGrades.selectedSegment>weakUpper.selectedSegment
                    ?@"最低品质高于要求品质，无法应用":@"";
            };
            grades.onSelect=refreshHint;
            upper.onSelect=refreshHint;
            refreshHint(0);
            panel.accessoryView=controls;
            [panel addButtonWithTitle:@"应用进货品质"].accessibilityIdentifier=@"market-food-bounds";
        }
        // One line and one order per commodity, with totals across duplicate shops.
        struct Row {unsigned resource,stock,workers;};
        std::vector<Row> rows;int staffed=0,demand=0;
        const auto& f=market->building;
        const auto& links=city->figures.buildings;
        if(links&&links->count(marketSlot)&&links->at(marketSlot).marketStorage&&city->buildingContext){
            const auto& bays=*links->at(marketSlot).marketStorage;
            const auto& model=city->buildingContext->employmentModel;
            for(auto id:f.imageInputs->marketStalls){
                if(!id||!city->buildings.count(id))continue;
                const auto& child=city->buildings.at(id).state;
                const auto d=game_lab::originalMarketStallDescriptor(child.building.type);
                const auto& i=child.inputs;const auto bay=i.stallResourceIndex;
                if(!d||i.parentSlot!=marketSlot||(i.alive!=1&&i.alive!=3)||!bay||*bay<0||
                   size_t(*bay)>=bays.size()||bays[*bay].resource!=d->resource)continue;
                auto it=std::find_if(rows.begin(),rows.end(),[&](const Row& r){return r.resource==d->resource;});
                if(it==rows.end()){rows.push_back({d->resource,0,0});it=rows.end()-1;}
                it->stock+=bays[*bay].amount;it->workers+=i.workers;staffed+=i.workers;
                if(model&&model->count(child.building.type))demand+=model->at(child.building.type);
            }
        }
        std::map<NSInteger,std::pair<unsigned,bool>> switches;
        const auto entertainment=_originalMapSurface->marketEntertainment(marketSlot);
        if(!rows.empty()&&![panel.informativeText containsString:@"库存未知"]){
            auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(0,0,464,496)];
            body.art=panel.art;panel.marketBody=body;
            auto rect=[&](CGFloat x,CGFloat y,CGFloat w,CGFloat h){return panelRect(body,x,y,w,h);};
            auto label=[&](NSString* text,CGFloat x,CGFloat top,CGFloat width,NSColor* ink){
                return panelLabel(body,text,rect(x,top,width,20),ink,13);
            };
            panelLabel(body,panel.messageText,rect(20,11,424,24),panelGold(),17);
            label(@"存量",40,38,80,panelGold());label(@"店铺",122,38,122,panelGold());label(@"状态",282,38,144,panelGold());
            unsigned top=60;
            for(const auto& row:rows){
                const unsigned r=row.resource;
                const auto order=_originalMapSurface->marketBuying(marketSlot,r);
                NSString* name=r==28?@"食物":r==19?@"苎麻":@([self cityGoalNames].commodity(r).c_str());
                if(_cityMarketIcons[@(r)])panelImage(body,rect(44,top+5,24,20),_cityMarketIcons[@(r)]);
                label(@(row.stock).stringValue,64,top+6,52,NSColor.whiteColor);
                label(name,122,top+6,122,NSColor.whiteColor);
                if(order){
                    NSString* title=[NSString stringWithFormat:@"%@采购%@",*order?@"停止":@"恢复",name];
                    InspectionAction* b=r==28?panel.buttons[1]:[panel addButtonWithTitle:title];
                    if(r!=28){
                        b.accessibilityIdentifier=[NSString stringWithFormat:@"market-buying-%u",r];
                        switches[b.tag]={r,!*order};
                    }
                    b.statusCaption=!*order?@"不买":!row.workers?@"没有工人":row.stock?@"正在销售":@"等待进货";
                    b.inactiveOrder=!*order||!row.workers;
                    b.accessibilityLabel=[NSString stringWithFormat:@"%@，%@，%@",name,b.statusCaption,b.title];
                    b.frame=rect(282,top,144,32);[body addSubview:b];
                }else label(@"未知",282,top+6,144,NSColor.whiteColor);
                top+=32;
            }
            if(upper){
                panelField(body,panel.art,rect(16,254,432,144));
                const auto& m=links->at(marketSlot);
                NSString* quality=m.marketQuality?@(int(*m.marketQuality)).stringValue:@"—";
                label([NSString stringWithFormat:@"食物信息    目前品质  %@ / 100",quality],26,260,412,panelGold());
                panel.accessoryView.frameOrigin=rect(24,280,416,92).origin;[body addSubview:panel.accessoryView];
                NSString* menu=@"";
                for(NSString* line in [panel.informativeText componentsSeparatedByString:@"\n"])
                    if([line hasPrefix:@"今日菜单"])menu=line;
                label(menu,28,369,408,NSColor.whiteColor);
                panel.buttons[2].frame=rect(238,447,150,32);[body addSubview:panel.buttons[2]];
            }
            if(entertainment){
                InspectionAction* b=[panel addButtonWithTitle:*entertainment?@"娱乐区    开":@"娱乐区    关"];
                b.accessibilityIdentifier=@"market-entertainment";switches[b.tag]={0,!*entertainment};
                b.frame=rect(110,402,244,32);[body addSubview:b];
            }
            if(panel.art[@550])panelImage(body,rect(21,447,19,33),panel.art[@550]);
            label([NSString stringWithFormat:@"%d 名工人（需要 %d）",staffed,demand],42,453,189,NSColor.whiteColor);
            panel.buttons[0].frame=rect(424,453,24,24);[body addSubview:panel.buttons[0]];
            InspectionAction* detail=[panel addButtonWithTitle:@"?"];
            detail.accessibilityIdentifier=@"market-detail";
            detail.accessibilityLabel=detail.toolTip=@"查看各铺位详情";
            bindCityPanelButton(detail,panel.art,541);
            detail.frame=rect(394,453,24,24);[body addSubview:detail];
        }
        const auto answer=[self presentCityMarketSummary:panel];
        if(panel.marketBody&&answer==NSAlertFirstButtonReturn+panel.buttons.lastObject.tag){
            OriginalInspectionPanel* detail=[self makeInspection];
            detail.messageText=@"各铺位详情";detail.informativeText=panel.informativeText;
            [detail addButtonWithTitle:@"关闭"];[self presentCityMarketSummary:detail];
        }else if(upper&&answer==NSAlertThirdButtonReturn&&grades){
            const int value=int(grades.selectedSegment)+1,cap=int(upper.selectedSegment)+1;
            if(_originalMapSurface->worldRevision()==revision&&_cityPlayback->setMarketFoodBounds(marketSlot,value,cap)){
                _cityPlaybackMessage="已设置本集市的进货品质。";
                [self renderCityPlaybackFrame];
            }else{
                _cityPlaybackMessage=value>cap?"最低品质不能高于要求品质，未修改。":"未修改。请检查磨坊调味料和订单状态。";
                [self updateCityPlaybackStatusText];
            }
        }else if(switches.count(answer-NSAlertFirstButtonReturn)){
            const auto [resource,enabled]=switches.at(answer-NSAlertFirstButtonReturn);
            const bool ok=_originalMapSurface->worldRevision()==revision&&
                (resource?_originalMapSurface->setMarketBuying(marketSlot,resource,enabled):
                          _originalMapSurface->setMarketEntertainment(marketSlot,enabled));
            _cityPlaybackMessage=ok?(resource?(enabled?"已恢复采购。":"已停止采购，库存仍可出售。"):
                (enabled?"娱乐区已开启。":"娱乐区已关闭。")):"无法修改本市场设置。";
            if(ok)[self renderCityPlaybackFrame];else [self updateCityPlaybackStatusText];
        }else if(answer==NSAlertSecondButtonReturn&&buying){
            if(_originalMapSurface->worldRevision()==revision&&_cityPlayback->setMarketFoodBuying(marketSlot,!*buying)){
                _cityPlaybackMessage=*buying?"本集市已停止采购食品，已有存货仍可出售。":"本集市已恢复采购食品。";
                [self renderCityPlaybackFrame];
            }else{
                _cityPlaybackMessage="当前无法修改本集市采购设置。";[self updateCityPlaybackStatusText];
            }
        }
        if(playing)[self startCityPlaybackTimer];
        return;
    }
    auto info=_cityPlayback->inspectIronworks(tile->first,tile->second);
    const bool academy=!info;
    if(academy)info=_cityPlayback->inspectAcademy(tile->first,tile->second);
    const bool taxOffice=!info;
    if(taxOffice)info=_cityPlayback->inspectTaxOffice(tile->first,tile->second);
    if(!info){
        // Original manual p.54: a building's right-click dialog carries the
        // Working/Not Working toggle. It is distinct from the industry-wide
        // switch and costs nothing.
        const auto working=_cityPlayback->inspectBuildingWorking(tile->first,tile->second);
        if(!working)return;
        const char* name=nullptr;
        for(const auto& item:cityConstructionItems)if(item.type==NSInteger(working->type)){name=item.name;break;}
        NSString* title=name?[NSString stringWithUTF8String:name]:[NSString stringWithFormat:@"建筑 %u",unsigned(working->type)];
        const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
        [self stopCityPlaybackTimer];
        OriginalInspectionPanel* panel=[self makeInspection];
        panel.messageText=title;
        const unsigned topic=working->type==72?55:working->type==214?60:working->type==124?136:0;
        if(topic)panel.onTopicHelp=^{[self showCityHelpTopic:topic sender:nil];};
        panel.informativeText=[NSString stringWithFormat:@"工人 %d / %d\n工作设置：%@%@",working->workers,working->required,
            working->working?@"已启用":@"已停工",
            working->workers||!working->working?@"":@"　没有工人"];
        if(owner&&(working->type==211||working->type==212||working->type==213)&&!cityTouchesRoad(*city,owner->building))
            panel.informativeText=[@"该建筑需要道路连接。\n" stringByAppendingString:panel.informativeText];
        if(NSString* stock=cityHunterStock(*city,working->slot))
            panel.informativeText=[panel.informativeText stringByAppendingFormat:@"\n%@",stock];
        NSString* dispatch=game_lab::serviceDispatchStatus(working->slot,working->type,*city);
        if(dispatch.length)panel.informativeText=[panel.informativeText stringByAppendingFormat:@"\n%@",dispatch];
        [panel addButtonWithTitle:@"确定"];
        [panel addButtonWithTitle:working->working?@"停止工作":@"恢复工作"].accessibilityIdentifier=@"building-working";
        const auto revision=_originalMapSurface->worldRevision();
        const bool service=working->type==72||working->type==124||working->type==207;
        if(owner&&(working->type==35||working->type==43||working->type==211||service)){
            const bool kiln=working->type==43,school=working->type==211;
            const bool noRoad=(school||service)&&!cityTouchesRoad(*city,owner->building);
            const auto& inputs=owner->inputs;
            panel.workStaff=[NSString stringWithFormat:@"%d 雇工  （%d 需要）",working->workers,working->required];
            panel.workRoad=!working->working?@"已停止工作":!working->workers?@"这个建筑物正在寻找工人。":
                working->workers<working->required?@"工人不足。":@"工人已到齐。";
            panel.workStatus=!working->working?@"工作设置：已停工":noRoad?@"该建筑需要道路连接。":
                !working->workers&&inputs.distance<=0?@"此建筑物与工人住处相距太远。":
                !working->workers?@"没有工人。":dispatch;
            panel.workDescription=school?@"学生在这里学习演奏，音乐家会到附近的市场演出。":
                kiln?@"工匠把粘土制成器皿，烧成瓷器后运往仓库。":@"工人从坑底挖出粘土，供瓷窑烧制瓷器。";
            panel.workProgress=@"";
            if(school||service){
                if(service){
                    if(working->type==207){
                        panel.messageText=@"草药诊所";
                        panel.workDescription=@"草药医生沿街出诊，帮助附近的居民预防疾病。";
                    }else if(working->type==72){
                        panel.workDescription=@"水夫沿道路为附近民宅送水。供水范围受水井位置和道路影响。";
                    }else{
                        panel.messageText=@"巡视塔";
                        panel.workDescription=@"巡视员沿街检查建筑，降低起火和坍塌的危险。";
                    }
                }
                panel.workMaterial=@"";
                if(working->working){
                    if(noRoad)panel.workMaterial=@"警告　这座建筑物需要连接到道路。";
                    else if(!working->workers)panel.workMaterial=inputs.distance<=0?@"此建筑物与工人住处相距太远。":@"正在招募工人。";
                    else if(school)panel.workMaterial=[dispatch containsString:@"已派出"]?@"音乐家已出发前往演出地点。":@"音乐家正在准备下一次演出。";
                    else panel.workMaterial=dispatch;
                    panel.workStatus=@"";
                    if(working->workers&&working->workers<working->required){
                        const int shortage=int(working->required)-int(working->workers);
                        panel.workStatus=[NSString stringWithFormat:school?@"音乐学校还缺 %d 名教师，演出次数会减少。":@"还缺 %d 名工人，服务能力有限。",shortage];
                        panel.workRoad=@"需要补充工人。";
                    }
                }
            }else{
                panel.workIcon=_cityMarketIcons[kiln?@25:@18];
                const int cap=kiln?320:160;
                const int progress=owner->production?game_lab::detail::i16(owner->production->industry.data()):-1;
                panel.workMaterial=progress>=0&&progress<=cap?
                    [NSString stringWithFormat:@"%@生产已完成  %d%%",kiln?@"瓷器":@"粘土",100*progress/cap]:@"生产进度未知";
                if(kiln){
                    panel.workProgress=inputs.stock>=0?[NSString stringWithFormat:@"存储粘土   %d 担",inputs.stock]:@"存储粘土未知";
                    if(working->working&&working->workers&&inputs.stock<100)panel.workStatus=@"粘土不足，等待原料送达。";
                }
            }
            panel.informativeText=[panel.informativeText stringByAppendingFormat:@"\n%@\n%@\n%@\n%@",panel.workMaterial,
                panel.workProgress,panel.workStatus?:@"",panel.workDescription];
        }
        if([self presentCityWorkSummary:panel]==NSAlertSecondButtonReturn)
            [self toggleCityWorkAtX:tile->first y:tile->second inspection:*working revision:revision];
        if(playing)[self startCityPlaybackTimer];
        return;
    }
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    OriginalInspectionPanel* panel=[self makeInspection];
    panel.messageText=taxOffice?@"税务所":academy?@"书院":@"冶铁场";
    NSString* road=info->roadAccess==1?@"道路已连接":info->roadAccess==2?@"出口未连接道路":@"附近没有道路";
    panel.informativeText=[NSString stringWithFormat:@"工人 %d / %d　%@\n%@",info->workers,info->capacity,road,
        cityWorkMaterial(*info)];
    [panel addButtonWithTitle:@"确定"];
    // Manual p.54: the per-building switch is separate from staffing and
    // industry policy. Take the revision after the panel refreshes road access.
    const auto working=_cityPlayback->inspectBuildingWorking(tile->first,tile->second);
    const auto revision=_originalMapSurface->worldRevision();
    const bool canToggle=working&&working->type==(taxOffice?125:academy?219:40);
    if(canToggle){
        panel.informativeText=[panel.informativeText stringByAppendingFormat:@"\n工作设置：%@",
            working->working?@"已启用":@"已停工"];
        [panel addButtonWithTitle:working->working?@"停止工作":@"恢复工作"].accessibilityIdentifier=@"building-working";
    }
    if(!academy&&owner&&owner->building.type==40){
        if(!_ironInspectionIcon){
            const auto archive=_media->sg3("DATA/China_General.sg3");
            if(archive.sprites.size()>=1334){
                const auto icon=_media->sprite(archive,1333,"DATA/China_General.555");
                const auto& img=icon.image;
                if(img.valid())_ironInspectionIcon=imageFromPixels(img.width,img.height,img.pixelsBGRA);
            }
        }
        panel.workIcon=_ironInspectionIcon;
        panel.workMaterial=cityWorkMaterial(*info);
        panel.workStaff=[NSString stringWithFormat:@"工人 %d  （需要 %d 人）",info->workers,info->capacity];
        panel.workRoad=road;
        panel.workProgress=@"熔炼进度未知";
        // The smelter's 5587E0 production word counts to 100 per load.
        if(owner->production){
            const int progress=game_lab::detail::i16(owner->production->industry.data());
            if(progress>=0&&progress<=100)panel.workProgress=[NSString stringWithFormat:@"熔炼铁矿石已完成 %d%%",progress];
        }
        if(_panelStrings.empty())_panelStrings=_media->text("EmperorText.txt");
        const bool chinese=_panelStrings.size()>7521&&_panelStrings[7508]=="铁炉";
        panel.workDescription=chinese?@(_panelStrings[7509].c_str()):@"将铁矿石熔炼成铁块。";
        if(canToggle&&!working->working)panel.workStatus=@"工作设置：已停工";
        else if(info->roadAccess!=1)panel.workStatus=road;
        else if(!info->workers)panel.workStatus=chinese?@(_panelStrings[7513].c_str()):@"没有工人。";
        else if(info->units&&!*info->units)panel.workStatus=chinese?@(_panelStrings[7519].c_str()):@"没有铁矿石。";
        else panel.workStatus=info->workers<info->capacity?@"工人不足。":@"工人已到齐。";
    }
    if([self presentCityWorkSummary:panel]==NSAlertSecondButtonReturn&&canToggle)
        [self toggleCityWorkAtX:tile->first y:tile->second inspection:*working revision:revision];
    if(playing)[self startCityPlaybackTimer];
}
- (void)onCityMapPlacement:(OriginalCityMapView*)view {
    if([_cityPalette dismissPriceList])return;
    const auto* item=selectedConstruction(_cityConstructionTool);
    if(!item||!_cityImageCamera||!_cityPlayback||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    if(const char* reason=game_lab::cityMissionConstructionRefusalText(_originalMapSurface->missionConstructionRefusal(unsigned(item->type)))){
        [self cancelCityConstruction];_cityPlaybackMessage=reason;[self updateCityPlaybackStatusText];return;
    }
    const auto tile=[self cityTileForClick:view];
    if(!tile)return;
    auto [tx,ty]=*tile;
    unsigned placementRotation=unsigned(_cityConstructionRotation);
    if(item->type==59||item->type==60){
        const auto* state=_originalMapSurface->previewTerrainState();
        if(!state)return;
        game_lab::BuildingPreviewOptions options;
        const auto* city=_originalMapSurface->cityPlaybackState();
        if(city&&city->buildingContext&&city->buildingContext->terrainOwners)
            options.owners=&*city->buildingContext->terrainOwners;
        const auto plot=game_lab::marketPlacementAt(_originalMapResult.terrain,*state,item->type,tx,ty,placementRotation,options);
        if(!plot.allValid){_cityPlaybackMessage=plot.reason;[self updateCityPlaybackStatusText];return;}
        tx=plot.originX;ty=plot.originY;placementRotation=plot.rotation;
    }
    if(item->clearing){[self commitCityDemolitionFrom:*tile to:*tile];return;}
    const std::string buildingName=item->name;
    const bool exportGoods=item->type==271;
    const bool stationPolicy=exportGoods||item->type==270;
    const bool warehousePolicy=item->type==272;
    const auto direction=exportGoods?game_lab::AppTradeDirection::Export:game_lab::AppTradeDirection::Import;
    int tradeResource=-1;unsigned tradeLimit=400;bool tradeEnabled=true;
    uint8_t warehouseMode=0;
    if(warehousePolicy){
        const auto* city=_originalMapSurface->cityPlaybackState();
        if(!city||!city->buildingContext||!city->buildingContext->cropBase||!city->buildingContext->terrainOwners||!city->figures.buildings||!city->figures.goods)return;
        const auto cell=size_t(*city->buildingContext->cropBase)+size_t(ty)*228+tx;
        if(cell>=city->buildingContext->terrainOwners->size())return;
        const auto warehouse=city->figures.buildings->find(city->buildingContext->terrainOwners->at(cell));
        if(warehouse==city->figures.buildings->end()||warehouse->second.type!=54||!warehouse->second.storagePolicy||*warehouse->second.storagePolicy>=city->figures.goods->policies.size()){
            _cityPlaybackMessage="请选择仓库。";[self updateCityPlaybackStatusText];return;}
        NSAlert* alert=makeImperialAlert();alert.messageText=@"设置仓库商品";
        alert.informativeText=@"获取会派车从其他仓库取货。上限 0–1200 按 100 调整，之后按 400 调整，最多 3200。";
        NSView* controls=[[NSView alloc] initWithFrame:NSMakeRect(0,0,300,98)];
        NSPopUpButton* goods=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,66,140,30) pullsDown:NO];
        [goods addItemWithTitle:@"陶器"];goods.lastItem.tag=25;[goods addItemWithTitle:@"麻布"];goods.lastItem.tag=19;[controls addSubview:goods];
        NSPopUpButton* modes=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(152,66,140,30) pullsDown:NO];
        for(NSString* title in @[@"接收",@"不接收",@"获取"])[modes addItemWithTitle:title];
        [modes selectItemAtIndex:2];[controls addSubview:modes];
        NSTextField* label=[NSTextField labelWithString:@"库存上限"];label.frame=NSMakeRect(0,24,80,24);[controls addSubview:label];
        NSTextField* quantity=[[NSTextField alloc] initWithFrame:NSMakeRect(85,24,96,26)];quantity.stringValue=@"400";quantity.accessibilityLabel=@"库存上限";[controls addSubview:quantity];
        alert.accessoryView=controls;[alert addButtonWithTitle:@"确定"];[alert addButtonWithTitle:@"取消"];
        styleImperialAlert(alert);
        if([alert runModal]!=NSAlertFirstButtonReturn)return;
        NSInteger requested=0;NSScanner* scanner=[NSScanner scannerWithString:quantity.stringValue];
        if(![scanner scanInteger:&requested]||!scanner.isAtEnd||requested<0||requested>3200||!game_lab::originalPlayerStationLimitValid(unsigned(requested))){
            _cityPlaybackMessage="库存上限不在允许的档位。";[self updateCityPlaybackStatusText];return;}
        tradeResource=int(goods.selectedItem.tag);warehouseMode=uint8_t(modes.indexOfSelectedItem);tradeLimit=unsigned(requested);
    }
    if(stationPolicy){
        const auto* city=_originalMapSurface->cityPlaybackState();
        if(!city||!city->buildingContext||!city->buildingContext->trade||!city->buildingContext->cropBase||
           !city->buildingContext->terrainOwners||!city->figures.buildings)return;
        const auto cell=size_t(*city->buildingContext->cropBase)+size_t(ty)*228+tx;
        if(cell>=city->buildingContext->terrainOwners->size())return;
        const auto station=city->figures.buildings->find(city->buildingContext->terrainOwners->at(cell));
        if(station==city->figures.buildings->end()||station->second.type!=58||station->second.traderFaction<0||station->second.traderFaction>=22){
            _cityPlaybackMessage="请选择贸易站。";[self updateCityPlaybackStatusText];return;}
        const auto& partner=city->buildingContext->trade->partners[size_t(station->second.traderFaction)];
        NSAlert* alert=makeImperialAlert();alert.messageText=exportGoods?@"选择出口商品":@"选择进口商品";
        alert.informativeText=@"上限 0–1200 按 100 调整，之后按 400 调整，最多 6000。";
        NSPopUpButton* choices=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,290,30) pullsDown:NO];
        for(unsigned resource:(exportGoods?partner.buys:partner.sells)){if(!resource||resource>=29)continue;
            NSString* name=resource==14?@"原漆":resource==20?@"石材":resource==25?@"陶器":resource==24?@"丝绸":resource==19?@"麻布":@"商品";
            [choices addItemWithTitle:[NSString stringWithFormat:@"%@ (%u)",name,resource]];choices.lastItem.tag=NSInteger(resource);}
        if(!choices.numberOfItems){_cityPlaybackMessage=exportGoods?"此伙伴没有可出口商品。":"此伙伴没有可进口商品。";[self updateCityPlaybackStatusText];return;}
        TradePolicyControls* controls=[[TradePolicyControls alloc] initWithFrame:NSMakeRect(0,0,300,98)];
        choices.frame=NSMakeRect(0,66,290,30);[controls addSubview:choices];
        NSTextField* label=[NSTextField labelWithString:@"库存上限"];
        label.frame=NSMakeRect(0,34,80,24);[controls addSubview:label];
        NSTextField* quantity=[[NSTextField alloc] initWithFrame:NSMakeRect(85,34,96,26)];
        quantity.stringValue=@"400";quantity.accessibilityLabel=@"库存上限";[controls addSubview:quantity];
        NSButton* active=[NSButton checkboxWithTitle:@"进行交易" target:nil action:nil];
        active.frame=NSMakeRect(0,4,120,24);active.state=NSControlStateValueOn;[controls addSubview:active];
        if(!station->second.storagePolicy||!city->figures.goods||*station->second.storagePolicy>=city->figures.goods->policies.size())return;
        controls.resourceChoice=choices;controls.quantity=quantity;controls.active=active;
        choices.target=controls;choices.action=@selector(resourceChanged:);
        [controls loadPolicy:city->figures.goods->policies.at(*station->second.storagePolicy) exporting:exportGoods];
        alert.accessoryView=controls;[alert addButtonWithTitle:@"选择"];[alert addButtonWithTitle:@"取消"];
        styleImperialAlert(alert);
        if([alert runModal]!=NSAlertFirstButtonReturn)return;
        tradeResource=int(choices.selectedItem.tag);
        NSScanner* scanner=[NSScanner scannerWithString:quantity.stringValue];NSInteger requested=0;
        if(![scanner scanInteger:&requested]||!scanner.isAtEnd||requested<0||requested>6000||
           !game_lab::originalPlayerStationLimitValid(unsigned(requested))){
            _cityPlaybackMessage="库存上限不在允许的档位。";[self updateCityPlaybackStatusText];return;}
        tradeLimit=unsigned(requested);tradeEnabled=active.state==NSControlStateValueOn;
    }
    if(!warehousePolicy&&!stationPolicy)_originalMapSurface->beginConstructionUndo();
    const bool placed=warehousePolicy?(tradeResource>0&&_cityPlayback->configureWarehousePolicy(uint16_t(tx),uint16_t(ty),unsigned(tradeResource),warehouseMode,tradeLimit)):
        stationPolicy?(tradeResource>0&&_cityPlayback->configureStationTrade(uint16_t(tx),uint16_t(ty),unsigned(tradeResource),direction,tradeLimit,tradeEnabled)):
        item->type==58?(_cityTradePartner>=0&&_cityPlayback->placeTradingStation(uint16_t(tx),uint16_t(ty),unsigned(_cityTradePartner))):
        placeCityConstruction(*_cityPlayback,*item,uint16_t(tx),uint16_t(ty),placementRotation);
    if(!warehousePolicy&&!stationPolicy)_originalMapSurface->endConstructionUndo(placed);
    const auto siteRefusal="此处无法建造"+buildingName+"。";
    if(!placed){
        _cityPlaybackMessage=warehousePolicy?"该仓库当前无法调整此商品。":stationPolicy?"该贸易站当前无法调整此商品。":siteRefusal;
        [self updateCityPlaybackStatusText];
        return;
    }
    // A successful retry supersedes only this tool's own invalid-site
    // notice. Ordinary frame updates must still let other notices expire.
    if(!warehousePolicy&&!stationPolicy&&_cityToastVisible&&
       [_cityPlaybackStatus.stringValue isEqualToString:[NSString stringWithUTF8String:siteRefusal.c_str()]])
        [self hideCityToast];
    // Original manual p.25: repeatable placement tools stay armed until
    // right-click, Esc, or switching tools/ministries; unique buildings and
    // policy-edit modes return to browse after committing.
    const bool oneShot=warehousePolicy||stationPolicy||
        item->type==209||item->type==110||item->type==82;
    const bool keepArmed=!oneShot;
    if(!keepArmed){
        [_cityConstructionTool selectItemAtIndex:0];
        if(_cityPalette)_cityPalette.activeType=0;
        _cityHoverTile.reset();[((OriginalCityMapView*)_originalMapImage) clearHoverTile];[self updateCityHoverLabel];
    }
    if(_media&&!warehousePolicy&&!stationPolicy)[self playSFX:@"place_building.wav"];
    _cityPlaybackMessage=warehousePolicy?"已设置仓库商品，上限 "+std::to_string(tradeLimit)+"。":stationPolicy?(tradeEnabled?"已启用交易，上限 ":"已暂停交易，上限 ")+std::to_string(tradeLimit)+"。":"";
    [self renderCityPlaybackFrame];
    if(keepArmed){[self refreshCityConstructionPreview];[self updateCityHoverLabel];}
}
- (void)onCityPlay:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]){[self updateCityPlaybackStatusText];return;}
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    _cityPlayback->play();
    [self startCityPlaybackTimer];
    [self updateCityPlaybackStatusText];
    [self updateOriginalCityHUD];
}
- (void)onCityPause:(id)sender {
    (void)sender;
    if(_cityPlayback)_cityPlayback->pause();
    [self stopCityPlaybackTimer];
    [self updateCityPlaybackStatusText];
    [self updateOriginalCityHUD];
}
- (void)onCityStep:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]){[self updateCityPlaybackStatusText];return;}
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    [self stopCityPlaybackTimer];
    if(_cityPlayback->step([self cityTickNowMs])){[self renderCityPlaybackFrame];[self showCityFireNotices];}
    else [self updateCityPlaybackStatusText];
}
- (unsigned)currentLessonIndex {
    if(!_cityPlayback||!_cityPlayback->prepared()||!_originalMapSurface||!_media)return 0;
    const auto view=_originalMapSurface->campaignCityView();
    if(!view||view->package!="Campaigns/1 Xia Dynasty - Tutorials.pak"||view->mission>=6)return 0;
    if(_campaignStories.empty())_campaignStories=_media->text("EmperorMM.txt");
    const unsigned index=399+view->mission*2;
    return game_lab::campaignText(_campaignStories,index+1).length?index:0;
}
- (void)armCityLesson {
    _lessonStartMonth.reset();_receivedLesson=nil;
    if(![self currentLessonIndex])return;
    const auto date=_cityPlayback->status().calendar;
    if(date)_lessonStartMonth=date->first;
}
- (void)onCityLesson:(id)sender {
    (void)sender;
    const unsigned index=[self currentLessonIndex];
    if(!index||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None||NSApp.modalWindow)return;
    _lessonStartMonth.reset();
    const bool resume=_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    if(_cityNoticesPanel.visible)[self onCloseCityNotices:nil];
    const auto archive=_media->sg3("DATA/China_Unloaded.sg3");
    auto* panel=[[OriginalLessonPanel alloc] initWithArt:[self cityPanelArt]
        title:game_lab::campaignText(_campaignStories,index) text:game_lab::campaignText(_campaignStories,index+1)
        picture:^NSImage*(unsigned number){
            // Inline @G1..107 are the one-based Tutorial1/2 records 370..476.
            const size_t slot=368+number;
            if(slot>=archive.sprites.size())return nil;
            const auto decoded=self->_media->sprite(archive,slot,"DATA/China_Unloaded.555");
            const auto& img=decoded.image;
            return img.valid()?imageFromPixels(img.width,img.height,img.pixelsBGRA):nil;
        }];
    panel.onHelp=^{[self onCityHelpTopics:nil];};
    [self presentCityCommandPanel:panel];
    if(resume&&_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)
        [self startCityPlaybackTimer];
}
- (void)showDueCityLesson {
    // HYPOTHESIS(xia-lesson-timing): the supplied first lesson is visible
    // in February, the opening month. Wait for an admitted update and
    // a clear map. Later lessons retain the month-change gate.
    if(!_lessonStartMonth||!_cityPlayback||_navBar.selectedSegment!=7||_window.attachedSheet||
       _cityPlayerGoals.superview||[self anyAuxiliaryCityPanelVisible]||NSApp.modalWindow)return;
    const auto date=_cityPlayback->status().calendar;
    if(!date||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto index=[self currentLessonIndex];if(!index)return;
    if(date->first==*_lessonStartMonth&&
       (index!=399||date->first!=1||!_cityPlayback->status().updates))return;
    const auto* city=_originalMapSurface->cityPlaybackState();
    std::optional<game_lab::OriginalCityHudYear> year;
    if(city&&city->buildingContext&&city->buildingContext->elapsedYears)
        year=game_lab::originalCityHudYear(*city->buildingContext->elapsedYears);
    _receivedLesson=[NSString stringWithFormat:@"%@  %@",game_lab::originalCityHudCalendar(date->first,year),
        game_lab::campaignText(_campaignStories,index)];
    [self onCityLesson:nil];
}
- (BOOL)textView:(NSTextView*)view clickedOnLink:(id)link atIndex:(NSUInteger)index {
    (void)index;
    if(view!=_cityNoticesText||![link isEqual:@"city-lesson"]||!_receivedLesson.length)return NO;
    [self onCityLesson:view];return YES;
}
- (void)onCityPlaybackTimer:(NSTimer*)timer {
    (void)timer;
    if(!_cityPlayback||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None){[self stopCityPlaybackTimer];return;}
    if(_cityPlayback->tick([self cityTickNowMs])){[self renderCityPlaybackFrame];[self showCityFireNotices];}
    else [self updateCityPlaybackStatusText];
    if(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Playing)[self stopCityPlaybackTimer];
    else [self showDueCityLesson];
}
- (NSModalResponse)presentCityFireNotice:(NSAlert*)alert {return [alert runModal];}
- (void)showCityFireNotices {
    if(!_cityPlayback || !_cityPlayback->hasFireNotice())return;
    [self stopCityPlaybackTimer];
    if(_media&&!_media->muted()&&_media->sfxEnabled()&&_media->hasResource("Audio/Wavs/Fire.wav")){
        _media->playSfx("Audio/Wavs/Fire.wav");
    }
    // HYPOTHESIS(fire-notice-presentation): the observed message-220 OK
    // dismisses the notice; the native alert presents the same interruption.
    while(_cityPlayback && _cityPlayback->hasFireNotice()){
        NSAlert* alert=makeImperialAlert();alert.messageText=@"发生火灾";
        alert.informativeText=@"城市中有建筑起火。";[alert addButtonWithTitle:@"确定"];
        styleImperialAlert(alert);
        if([self presentCityFireNotice:alert]!=NSAlertFirstButtonReturn)break;
        _cityPlayback->acknowledgeFireNotice();
        [self appendCityRecentMessage:@"发生火灾：城市中有建筑起火。"];
    }
    [self refreshCityRecentMessages];
    if(_cityPlayback && !_cityPlayback->hasFireNotice() &&
       _cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)[self startCityPlaybackTimer];
}
// HYPOTHESIS(minimap-message-toggle): the right-click message view of the radar
// box lists the city's recent notices. The port feeds it, oldest first, with
// the native tribute notices (saved history + this run's live notices and their
// disposition), acknowledged fire alerts and distinct player-facing status
// messages. The original's exact message set, ordering and wording are not
// yet verified against a live DATA1024 screenshot.
- (NSString*)cityMessageWithDate:(NSString*)text {
    NSString* date=_cityHUDDate.stringValue;
    if(!date.length||[date hasPrefix:@"日期 —"]||[date hasPrefix:@"来源 "])return text;
    return [NSString stringWithFormat:@"%@ · %@",date,text];
}
static NSString* cityTributeMessageKey(const game_lab::AppCityNotifications& notices,unsigned slot){
    return [NSString stringWithFormat:@"tribute:%llu:%u",(unsigned long long)notices.loadIdentity(),slot];
}
- (void)observeCityTributeArrivals {
    if(!_cityNoticeArrival)_cityNoticeArrival=[NSMutableDictionary dictionary];
    if(const auto* notices=_cityPlayback?_cityPlayback->notifications():nullptr){
        for(const auto& row:notices->generated()){
            NSString* key=cityTributeMessageKey(*notices,row.slot);
            if(!_cityNoticeArrival[key])_cityNoticeArrival[key]=@(++_cityMessageSerial);
        }
    }
}
- (void)appendCityRecentMessage:(NSString*)message {
    if(!message.length)return;
    [self observeCityTributeArrivals];
    if(!_cityMessageLog)_cityMessageLog=[NSMutableArray array];
    if(!_cityMessageKeys)_cityMessageKeys=[NSMutableArray array];
    [_cityMessageLog addObject:[self cityMessageWithDate:message]];
    NSString* key=[NSString stringWithFormat:@"ordinary:%llu",(unsigned long long)++_cityMessageSerial];
    [_cityMessageKeys addObject:key];_cityNoticeArrival[key]=@(_cityMessageSerial);
    if(_cityMessageLog.count>40){
        const NSRange expired=NSMakeRange(0,_cityMessageLog.count-40);
        for(NSString* old in [_cityMessageKeys subarrayWithRange:expired])[_cityNoticeArrival removeObjectForKey:old];
        [_cityMessageLog removeObjectsInRange:expired];[_cityMessageKeys removeObjectsInRange:expired];
    }
}
- (NSArray<NSString*>*)cityRecentMessagesWithKeys:(NSMutableArray<NSString*>*)keys {
    [self observeCityTributeArrivals];
    NSMutableArray<NSString*>* out=[NSMutableArray array];
    NSMutableDictionary<NSString*,NSString*>* received=[NSMutableDictionary dictionary];
    if(const auto* notices=_cityPlayback?_cityPlayback->notifications():nullptr){
        const auto& names=[self cityGoalNames];
        // Saved records predate the live session. Do not infer the historical
        // day or ordering of ordinary events no longer in the loaded history.
        for(const auto& row:notices->saved()){
            [out addObject:[@"年贡 · " stringByAppendingString:cityTributeLine(row,names)]];
            [keys addObject:cityTributeMessageKey(*notices,row.slot)];
        }
        for(const auto& row:notices->generated())
            received[cityTributeMessageKey(*notices,row.slot)]=[@"年贡 · " stringByAppendingString:cityTributeLine(row,names)];
    }
    if(_originalMapSurface)for(const auto& row:_originalMapSurface->citySavedHistory()){
        NSString* title=nil;
        if(row.message==220)title=@"城中发生大火！";
        else if(row.message>=270&&row.message<276){
            if(_campaignStories.empty()&&_media)_campaignStories=_media->text("EmperorMM.txt");
            title=game_lab::campaignText(_campaignStories,399+2*(row.message-270));
        }
        if(!title.length)title=[NSString stringWithFormat:@"城市消息 #%u",unsigned(row.message)];
        NSString* date=game_lab::originalCityHudCalendar(row.month,game_lab::originalCityHudYear(row.year));
        [out addObject:[NSString stringWithFormat:@"%@　%@",date,title]];
        [keys addObject:[NSString stringWithFormat:@"sav-%u-%u",unsigned(row.sequence),unsigned(row.message)]];
    }
    for(NSUInteger n=0;n<_cityMessageLog.count;++n)received[_cityMessageKeys[n]]=_cityMessageLog[n];
    NSArray<NSString*>* ordered=[received.allKeys sortedArrayUsingComparator:^NSComparisonResult(NSString* first,NSString* second){
        return [_cityNoticeArrival[first] compare:_cityNoticeArrival[second]];
    }];
    for(NSString* key in ordered){[out addObject:received[key]];[keys addObject:key];}
    return out;
}
- (NSArray<NSString*>*)cityRecentMessages {return [self cityRecentMessagesWithKeys:nil];}
- (void)refreshCityRecentMessages {
    if(!_cityMinimap)return;
    NSString* status=_cityPlaybackMessage.empty()?nil:[NSString stringWithUTF8String:_cityPlaybackMessage.c_str()];
    if(status.length&&![_cityLastObservedStatus isEqualToString:status])[self appendCityRecentMessage:status];
    _cityLastObservedStatus=[status copy];
    NSMutableArray<NSString*>* keys=[NSMutableArray array];
    NSArray<NSString*>* messages=[self cityRecentMessagesWithKeys:keys];
    [_cityMinimap updateRecentMessages:messages keys:keys];
    if(_cityNoticesText){
        const auto* notices=_cityPlayback?_cityPlayback->notifications():nullptr;
        const auto* selected=notices&&_cityNoticeSelection?notices->find(*_cityNoticeSelection):nullptr;
        const bool waiting=[self pendingCityChoice]!=game_lab::AppCampaignChoice::None;
        const bool pending=!waiting&&selected&&selected->state==game_lab::AppCityTributeState::Pending;
        _cityNoticeAccept.enabled=pending;_cityNoticeReject.enabled=pending;
        _cityNoticeNext.enabled=!waiting&&notices&&notices->nextPending().has_value()&&!pending;
        NSMutableString* shown=[cityTributePanelText(notices,selected,[self cityGoalNames],_cityNoticeActionMessage) mutableCopy];
        const NSUInteger history=notices?notices->saved().size():0;
        if(messages.count>history){
            [shown appendString:@"\n\n其他城市消息与本次年贡（按收到顺序）\n"];
            for(NSUInteger n=history;n<messages.count;++n)[shown appendFormat:@"%@\n",messages[n]];
        }
        // Keep the receipt date fixed when reopening the notice later.
        if(_receivedLesson.length)[shown insertString:[_receivedLesson stringByAppendingString:@"\n\n"] atIndex:0];
        if(![_cityNoticesText.string isEqualToString:shown]){
            _cityNoticesText.string=shown;
            if(_receivedLesson.length)
                [_cityNoticesText.textStorage addAttribute:NSLinkAttributeName value:@"city-lesson"
                    range:NSMakeRange(0,_receivedLesson.length)];
        }
    }
}
- (void)renderCityPlaybackFrame {
    if(!_cityPlayback||!_originalSaveBuildings){[self updateCityPlaybackStatusText];return;}
    auto camera=[self currentCityCamera];
    const bool opening=!_cityImageCamera&&!_cityCampaignLabel.empty();
    if(opening){
        const auto center=_originalMapSurface->campaignOpeningCameraCenter();
        camera.centerX=center.x;camera.centerY=center.y;
    }else if(!readMapCameraNumber(_originalMapCameraX,camera.centerX)||
             !readMapCameraNumber(_originalMapCameraY,camera.centerY)){
        [self updateCityPlaybackStatusText];return;
    }
    camera.outlines=_originalMapOutlines.state==NSControlStateValueOn;
    if([self renderCityPlaybackFrameWithCamera:camera]&&opening){
        _originalMapCameraX.doubleValue=camera.centerX;
        _originalMapCameraY.doubleValue=camera.centerY;
    }
}
- (BOOL)renderCityPlaybackFrameWithCamera:(game_lab::OriginalMapCamera)camera {
    if([self pendingCityChoice]!=game_lab::AppCampaignChoice::None){
        if(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)_cityPlaybackMessage.clear();
        _cityPlayback->pause();[self stopCityPlaybackTimer];
    }
    camera=[self cityCameraForViewport:camera];
    const NSInteger index=_originalMapBitPicker.indexOfSelectedItem;
    const int bit=index>=0&&index<=32?int(index)-1:-1;
    // Rendering can bump the checkpoint revision solely to remember the
    // viewport. Carry clean status across that synchronous call, never
    // across an actual edit or simulation step preceding it.
    const bool cleanBeforeDraw=_cityCleanRevision==_originalMapSurface->worldRevision();
    const auto filter=game_lab::cityBuildingFilter(_cityOverlayMode);
    auto view=filter!=game_lab::CityBuildingFilter::All
        ?_originalMapSurface->renderSavedBuildings(camera,bit,nullptr,false,filter)
        :_cityPlayback->render(camera,bit);
    if(cleanBeforeDraw)_cityCleanRevision=_originalMapSurface->worldRevision();
    const auto picture=originalCityPresentation(view,_originalMapResult.terrain,_cityCampaignLabel.empty()?_originalSourceRelative:_cityCampaignLabel,_cityPlayback->status(),camera,[self originalWorldCPUImage:view.image]);
    if(picture){[self applyCityPresentationControls];[self publishCityPresentation:*picture];}
    else _cityPlaybackMessage="当前画面未能更新；保留此前已安装的画面。";
    if(_cityOverlayMode>0)[self refreshCityOverlay];
    [self refreshCityPlayerGoals];
    if(_cityGoalsPanel.visible&&!_cityCampaignLabel.empty())[self refreshCityGoalDiagnostics];
    [self updateCityPlaybackStatusText];
    return picture.has_value();
}
- (std::vector<game_lab::OriginalMinimapObject>)cityMinimapObjects {
    std::vector<game_lab::OriginalMinimapObject> objects;
    const auto* city=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
    if(city){
        for(const auto& [slot,building]:city->buildings){
            (void)slot;
            const auto alive=building.state.inputs.alive;
            if(alive!=1&&alive!=3)continue;
            const auto& f=building.state.building;
            objects.push_back({f.x,f.y,std::max(1u,unsigned(game_lab::originalFootprintWidth(f))),
                std::max(1u,unsigned(game_lab::originalFootprintHeight(f))),f.type==22,game_lab::originalBuildingIsHouse(f.type)});
        }
        return objects;
    }
    if(_originalSaveBuildings)for(const auto& f:_originalSaveBuildings->footprints)
        objects.push_back({f.x,f.y,std::max(1u,unsigned(game_lab::originalFootprintWidth(f))),
            std::max(1u,unsigned(game_lab::originalFootprintHeight(f))),f.type==22,game_lab::originalBuildingIsHouse(f.type)});
    return objects;
}
- (void)refreshCityMinimap {
    if(!_cityMinimap)return;
    if(!_originalMapResult.terrain.valid()||!_cityImageCamera){if(!_originalMapResult.terrain.valid())[_cityMinimap clearTerrain];return;}
    const uint64_t revision=_originalMapSurface?_originalMapSurface->worldRevision():0;
    if(!_cityMinimapObjectsValid||_cityMinimapObjectsRevision!=revision||
       _cityMinimapObjectsSource!=_originalSourceRelative){
        if(const auto* city=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr){
            [_cityMinimap updateTerrainFlags:city->figures.terrain];
        }else if(const auto* preview=_originalMapSurface?_originalMapSurface->previewTerrainState():nullptr){
            if(preview->valid())[_cityMinimap updateTerrainFlags:preview->terrain];
        }
        _cityMinimapObjectsCache=[self cityMinimapObjects];
        _cityMinimapObjectsRevision=revision;
        _cityMinimapObjectsSource=_originalSourceRelative;
        _cityMinimapObjectsValid=YES;
    }
    [_cityMinimap updateCamera:*_cityImageCamera objects:_cityMinimapObjectsCache];
}
- (game_lab::OriginalMapCamera)currentCityCamera {
    if(_cityImageCamera&&_cityImageCamera->width&&_cityImageCamera->height)return *_cityImageCamera;
    game_lab::OriginalMapCamera camera;
    // Opening zoom 0.75: about 14-18 tiles across a 1024x768 or 1280x800 window.
    camera.scale=1;camera.zoom=0.75;
    const uint32_t side=_originalMapResult.terrain.activeSide;
    camera.centerX=side?double(side)/2.0:0;
    camera.centerY=camera.centerX;
    camera.outlines=_originalMapOutlines.state==NSControlStateValueOn;
    readMapCameraNumber(_originalMapCameraX,camera.centerX);
    readMapCameraNumber(_originalMapCameraY,camera.centerY);
    return [self cityCameraForViewport:camera];
}
- (game_lab::OriginalMapCamera)cityCameraForViewport:(game_lab::OriginalMapCamera)camera {
    const NSSize size=_originalMapImage.bounds.size;
    if(size.width>0&&size.height>0){
        camera.width=uint32_t(std::round(std::clamp(size.width,320.0,2048.0)));
        camera.height=uint32_t(std::round(std::clamp(size.height,240.0,2048.0)));
    }
    return camera;
}
- (void)updateOriginalCityCameraForViewport {
    if(_cityViewportResizeTimer||!_cityImageCamera||!_cityPlayback||!_originalMapImage.window)return;
    const auto viewport=[self cityCameraForViewport:*_cityImageCamera];
    if(viewport.width==_cityImageCamera->width&&viewport.height==_cityImageCamera->height)return;

    // Coalesce resize notifications, including events in AppKit's tracking loop.
    __weak EmperorAppDelegate* weakSelf=self;
    _cityViewportResizeTimer=[NSTimer timerWithTimeInterval:1.0/60.0 repeats:NO block:^(NSTimer* timer){
        (void)timer;
        EmperorAppDelegate* owner=weakSelf;
        if(!owner)return;
        if(owner->_cityPlayback&&owner->_cityImageCamera&&owner->_originalMapImage.window){
            const auto& current=*owner->_cityImageCamera;
            const auto next=[owner cityCameraForViewport:current];
            if(next.width!=current.width||next.height!=current.height)
                [owner renderCityPlaybackFrameWithCamera:next];
        }
        owner->_cityViewportResizeTimer=nil;
    }];
    [[NSRunLoop mainRunLoop] addTimer:_cityViewportResizeTimer forMode:NSRunLoopCommonModes];
}
- (void)updateOriginalCityCamera:(game_lab::OriginalMapCamera)camera {
    const double side=_originalMapResult.terrain.activeSide;
    if(side<=0||!std::isfinite(camera.centerX)||!std::isfinite(camera.centerY))return;
    camera.centerX=std::clamp(camera.centerX,0.0,side-1.0);
    camera.centerY=std::clamp(camera.centerY,0.0,side-1.0);
    camera=[self cityCameraForViewport:camera];
    if(_cityImageCamera){
        const auto& current=*_cityImageCamera;
        if(camera.centerX==current.centerX&&camera.centerY==current.centerY&&camera.scale==current.scale&&
           camera.zoom==current.zoom&&camera.width==current.width&&camera.height==current.height)return;
        if(![self renderCityPlaybackFrameWithCamera:camera])return;
    }
    _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%.17g",camera.centerX];
    _originalMapCameraY.stringValue=[NSString stringWithFormat:@"%.17g",camera.centerY];
    if(!_cityImageCamera)[self onOriginalMapPlaneChanged:nil];
}
- (void)panCityCameraByViewDx:(double)dx dy:(double)dy {
    if(!_originalMapResult.terrain.valid())return;
    auto camera=[self currentCityCamera];
    const double scale=game_lab::originalMapEffectiveScale(camera);
    if(!(scale>0))return;
    // A drag moves the image opposite the camera; convert view Y once.
    const auto delta=game_lab::flatMapPanDelta(game_lab::FlatMapTurn::North,scale,
        {-dx,_originalMapImage.isFlipped?-dy:dy});
    if(!delta)return;
    camera.centerX+=delta->x;
    camera.centerY+=delta->y;
    [self updateOriginalCityCamera:camera];
}
- (void)panCityCameraByCellsX:(double)dx y:(double)dy {
    // Keyboard panning uses a fixed screen-space step so arrows match mouse drags.
    [self panCityCameraByViewDx:dx*46.0 dy:dy*46.0];
}
- (void)ensureCityInterfaceArt {
    if(_cityTopBarArt)return;
    const auto archive=_media?_media->sg3("DATA/China_Interface.sg3"):game_lab::SG3Archive{};
    auto load=^NSImage*(unsigned physicalID){
        if(!_media||!physicalID||physicalID>archive.sprites.size())return nil;
        const auto result=_media->sprite(archive,size_t(physicalID)-1,"DATA/China_Interface.555");
        return result.image.valid()?imageFromPixels(result.image.width,result.image.height,result.image.pixelsBGRA):nil;
    };
    // Physical record IDs verified read-only against China_Interface.sg3:
    // 1221 = 798x40 top bar, 1222 = 798x8 lower edge, 1223 = 226x458 carved
    // upper-right panel, 1224 = 226x310 lower-right panel, 1226 = 16x600 pillar.
    _cityTopBarArt=load(1221);
    _cityTopBarEdgeArt=load(1222);
    _citySidebarUpperArt=load(1223);
    NSImage* backing=load(2045);
    if(backing&&NSEqualSizes(backing.size,NSMakeSize(226,768)))_citySidebarBackingArt=backing;
    _citySidebarLowerArt=load(1224);
    _citySidebarPillarArt=load(1226);
    // Original manual p. 19: 成, the city pavilion, globe and scroll
    // identify these faces. Load all 4 SG3 states (normal/hover/selected/disabled).
    static const unsigned physicalIDs[4][4]={
        {1259,1260,1261,1262},
        {1267,1268,1269,1270},
        {1263,1264,1265,1266},
        {1271,1272,1273,1274}
    };
    NSMutableArray* groups=[NSMutableArray arrayWithCapacity:4];
    for(const auto& group:physicalIDs){
        NSMutableArray* states=[NSMutableArray arrayWithCapacity:4];
        for(unsigned physicalID:group){
            NSImage* image=load(physicalID);
            [states addObject:image?image:(id)[NSNull null]];
        }
        [groups addObject:[states copy]];
    }
    _cityGlobalButtonIcons=[groups copy];
    // Manual p.19: the compass rotates the map, not a construction preview.
    // The default CH view matches 1227; each of the four eight-frame groups
    // ends with a dark bronze face. Use the first group's native muted face
    // while the camera has no orientation. Do not bind the direction states.
    NSImage* compass=load(1227);
    NSImage* muted=load(1234);
    if(compass&&muted&&NSEqualSizes(compass.size,NSMakeSize(44,28))&&NSEqualSizes(compass.size,muted.size)){
        _cityCompassArt=compass;
        _cityCompassDisabledArt=muted;
    }
    NSMutableArray* zodiac=[NSMutableArray arrayWithCapacity:12];
    for(unsigned record:game_lab::originalCityZodiacFaces){
        NSImage* face=load(record);
        [zodiac addObject:face&&NSEqualSizes(face.size,NSMakeSize(32,24))?face:(id)[NSNull null]];
    }
    _cityHUDZodiacFaces=[zodiac copy];
}
- (void)ensureCityMinistryIcons {
    if(_cityMinistryIcons)return;
    // HYPOTHESIS(ui-ministry-icon-bindings): China_Interface.sg3 stores the
    // eleven ministry families as four consecutive records at IDs 1319..1362
    // (46x37/38). Manual pp. 16, 18 identify 1319's curved wall as Monuments,
    // not a road. The app's extra Infrastructure tab uses its text label.
    // Water, medicine and building safety share the one original Safety ministry.
    // Runtime variant order is unverified; keep the port's normal/hover/
    // selected/disabled convention. Missing state/asset keeps its fallback.
    static const unsigned physicalIDs[][4]={
        {0,0,0,0},             // 基础设施 (port-only group)
        {1323,1324,1325,1326}, // 住宅 housing
        {1327,1328,1329,1330}, // 农业与养殖 agriculture
        {1331,1332,1333,1334}, // 工业 industry
        {1335,1336,1337,1338}, // 商业 commerce
        {1339,1340,1341,1342}, // 安全 water, medicine and building safety
        {1343,1344,1345,1346}, // 政府 office gate
        {1347,1348,1349,1350}, // 娱乐 fan
        {1351,1352,1353,1354}, // 宗教 yin-yang
        {1355,1356,1357,1358}, // 军事与防御 swords
        {1359,1360,1361,1362}, // 景观 garden plant
        {1319,1320,1321,1322}  // 纪念物 curved wall
    };
    static const size_t categoryCount=sizeof(physicalIDs)/sizeof(physicalIDs[0]);
    NSMutableArray* categories=[NSMutableArray arrayWithCapacity:categoryCount];
    const auto archive=_media?_media->sg3("DATA/China_Interface.sg3"):game_lab::SG3Archive{};
    for(size_t category=0;category<categoryCount;++category){
        NSMutableArray* states=[NSMutableArray arrayWithCapacity:4];
        for(size_t state=0;state<4;++state){
            NSImage* image=nil;
            const unsigned physicalID=physicalIDs[category][state];
            if(_media&&physicalID&&physicalID<=archive.sprites.size()){
                const auto result=_media->sprite(archive,size_t(physicalID)-1,"DATA/China_Interface.555");
                if(result.image.valid())
                    image=imageFromPixels(result.image.width,result.image.height,result.image.pixelsBGRA);
            }
            [states addObject:image?image:(id)[NSNull null]];
        }
        [categories addObject:[states copy]];
    }
    _cityMinistryIcons=[categories copy];
}
- (BOOL)cityEdgeScrollEligible {
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    return !_cityPlayerGoals.superview&&!(_cityOutcomeBanner&&!_cityOutcomeBanner.hidden)&&
        ![self anyAuxiliaryCityPanelVisible]&&map!=nil&&_navBar!=nil&&_navBar.selectedSegment==7&&
        _originalMapResult.terrain.valid()&&map.edgeScrollActive&&
        _window!=nil&&!_window.attachedSheet&&NSApp.modalWindow==nil;
}
- (BOOL)cityEdgeScrollShouldRun {
    // The repeating timer is key-window only; the step itself is a pure camera
    // movement so tests and direct callers can drive the same code path.
    return [self cityEdgeScrollEligible]&&_window.isKeyWindow;
}
- (void)updateCityEdgeScrollTimer {
    if(![self cityEdgeScrollShouldRun]){
        if(_cityEdgeScrollTimer){[_cityEdgeScrollTimer invalidate];_cityEdgeScrollTimer=nil;}
        return;
    }
    if(_cityEdgeScrollTimer)return;
    __weak EmperorAppDelegate* weakSelf=self;
    _cityEdgeScrollTimer=[NSTimer scheduledTimerWithTimeInterval:0.03 repeats:YES
        block:^(NSTimer* timer){
            EmperorAppDelegate* owner=weakSelf;
            if(!owner){[timer invalidate];return;}
            if(![owner stepCityEdgeScroll])[owner updateCityEdgeScrollTimer];
        }];
}
// One 30ms edge-scroll step. Cursor within 18pt of any side pans that way;
// corners pan diagonally. Returning NO stops the timer.
- (BOOL)stepCityEdgeScroll {
    if(![self cityEdgeScrollEligible])return NO;
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    const NSRect bounds=map.bounds;
    if(NSIsEmptyRect(bounds))return NO;
    const NSPoint p=map.edgeScrollPoint;
    if(!NSPointInRect(p,bounds))return NO;
    const CGFloat edge=18.0;
    // Screen-space intent, independent of the view's flippedness: east = +1 at
    // the right edge, south = +1 at the visual bottom edge.
    double east=0,south=0;
    if(p.x<NSMinX(bounds)+edge)east=-1;
    else if(p.x>NSMaxX(bounds)-edge)east=1;
    const BOOL nearLowY=p.y<NSMinY(bounds)+edge,nearHighY=p.y>NSMaxY(bounds)-edge;
    if(nearLowY||nearHighY){
        const BOOL visualTop=map.isFlipped?nearLowY:nearHighY;
        south=visualTop?-1:1;
    }
    if(east==0&&south==0)return NO;
    [self panCityCameraScreenEast:east*23.0 south:south*23.0];
    return YES;
}
// Moves the camera by screen pixels: +east reveals tiles to the right, +south
// reveals tiles below. The projection is ix=(dx-dy)*40s, iy=(dx+dy)*20s with
// image y growing downward, so east is +(x-y) and south is +(x+y).
- (void)panCityCameraScreenEast:(double)east south:(double)south {
    if(!_originalMapResult.terrain.valid())return;
    auto camera=[self currentCityCamera];
    const double scale=std::max(game_lab::originalMapMinZoom,game_lab::originalMapEffectiveScale(camera));
    const auto delta=game_lab::flatMapPanDelta(game_lab::FlatMapTurn::North,scale,{east,south});
    if(!delta)return;
    camera.centerX+=delta->x;
    camera.centerY+=delta->y;
    [self updateOriginalCityCamera:camera];
}
- (void)restoreCityMapFocusIfActive {
    if(!_window||!_originalMapImage||!_navBar)return;
    if(_navBar.selectedSegment!=7)return;
    if(_window.attachedSheet)return;
    if(_cityPlayerGoals.superview){[_window makeFirstResponder:_cityPlayerGoals];return;}
    if(_window.firstResponder==_originalMapImage)return;
    [_window makeFirstResponder:_originalMapImage];
}
- (void)cityAuxiliaryWindowDidClose:(NSNotification*)notification {
    id object=notification.object;
    if(object==_cityGoalsPanel||object==_cityNoticesPanel||object==_cityDevPanel||
       object==_cityAdvisorsPanel||object==_cityGovernment.report||object==_cityEmpirePanel||
       object==_cityIndustry.reportPanel||object==_campaignBrowserPanel||object==_window){
        if(object!=_window&&[notification.name isEqualToString:NSWindowWillCloseNotification]){
            _closingAuxiliaryPanel=(NSWindow*)object;
            [self updateCityPlaybackStatusText];
            _closingAuxiliaryPanel=nil;
        }else if(object!=_window&&![((NSWindow*)object) isVisible]){
            [self updateCityPlaybackStatusText];
        }
        [self restoreCityMapFocusIfActive];
    }
}
- (void)centerCityCameraOnX:(double)x y:(double)y {
    if(!_originalMapResult.terrain.valid())return;
    auto camera=[self currentCityCamera];
    camera.centerX=x;
    camera.centerY=y;
    [self updateOriginalCityCamera:camera];
}
- (void)zoomCityCameraBy:(int)steps anchorX:(double)x anchorY:(double)y {
    if(!steps||!_cityImageCamera||!_originalMapResult.terrain.valid())return;
    auto camera=[self currentCityCamera];
    // Steps walk 0.5, 0.75, 1, 1.5, 2, 3, 4. Integer steps stay on the integer
    // scale path; fractional steps use the area-resampled zoom.
    const double oldScale=game_lab::originalMapEffectiveScale(camera);
    double newScale=oldScale;
    for(int n=0;n<std::abs(steps);++n){
        auto probe=camera;probe.scale=1;probe.zoom=newScale;
        newScale=game_lab::originalMapZoomStep(probe,steps>0?1:-1);
    }
    if(!(oldScale>0)||std::fabs(newScale-oldScale)<1e-9)return;
    auto* view=(OriginalCityMapView*)_originalMapImage;
    const NSRect previous=[view imageRectForCamera:camera];
    const NSPoint anchor=(x<0||y<0)?NSMakePoint(NSMidX(previous),NSMidY(previous)):NSMakePoint(x,y);
    const double direction=_originalMapImage.isFlipped?1.0:-1.0;
    camera=[self cityCameraForViewport:camera];
    const NSRect next=[view imageRectForCamera:camera];
    // Keep the world point under the anchor fixed across the scale change.
    const auto delta=game_lab::flatMapZoomDelta(game_lab::FlatMapTurn::North,
        oldScale,{anchor.x-NSMidX(previous),direction*(anchor.y-NSMidY(previous))},
        newScale,{anchor.x-NSMidX(next),direction*(anchor.y-NSMidY(next))});
    if(!delta)return;
    if(newScale==std::floor(newScale)){camera.scale=uint32_t(newScale);camera.zoom=0.0;}
    else{camera.scale=1;camera.zoom=newScale;}
    camera.centerX+=delta->x;
    camera.centerY+=delta->y;
    char label[32];std::snprintf(label,sizeof label,"%g",newScale);
    _cityPlaybackMessage=std::string("缩放 ×")+label+"。";
    [self updateOriginalCityCamera:camera];
}
- (void)onCityZoomIn:(id)sender {(void)sender;[self zoomCityCameraBy:1 anchorX:-1 anchorY:-1];}
- (void)onCityZoomOut:(id)sender {(void)sender;[self zoomCityCameraBy:-1 anchorX:-1 anchorY:-1];}
- (void)onCityUndoConstruction:(id)sender {
    (void)sender;
    if(!_cityPlayback||!_originalMapSurface)return;
    auto refund=_originalMapSurface->undoConstruction();
    if(!refund){[self updateCityPlaybackStatusText];return;}
    [self cancelCityConstruction];
    [self renderCityPlaybackFrame];
    [self postCityToast:[NSString stringWithFormat:@"已撤销施工 · 退回 %lld 金",(long long)*refund]];
}
- (void)onCityRotate:(id)sender {(void)sender;[self rotateCityConstruction];}
- (void)rotateCityConstruction {
    _cityConstructionRotation=(_cityConstructionRotation+1)&3;
    const auto* item=selectedConstruction(_cityConstructionTool);
    if(item)_cityPlaybackMessage.clear();
    if(_cityHoverTile){
        const auto [w,h]=cityConstructionFootprint(item?*item:CityConstructionItem(0,"",1,nullptr,false),unsigned(_cityConstructionRotation));
        [((OriginalCityMapView*)_originalMapImage) setHoverTileX:_cityHoverTile->first y:_cityHoverTile->second width:w height:h];
        [self refreshCityConstructionPreview];
        [self updateCityHoverLabel];
    }
    [self updateCityHoverLabel];
    [self updateCityPlaybackStatusText];
}
- (void)cancelCityConstruction {
    [_cityPalette dismissPriceList];
    [_cityConstructionTool selectItemAtIndex:0];
    _cityPalette.activeType=0;
    [self resetCityDrag];_cityPreviewReason.clear();
    _cityHoverTile.reset();
    [((OriginalCityMapView*)_originalMapImage) clearHoverTile];
    [self updateCityHoverLabel];
    _cityPlaybackMessage.clear();
    [self updateCityPlaybackStatusText];
}
- (void)toggleCityPlayback {
    if(_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)[self onCityPause:nil];
    else if(_cityPlayback&&_cityPlayback->prepared())[self onCityPlay:nil];
    else [self onCityPlay:nil];
}
- (void)setCitySpeedPercent:(int)percent {
    if(!_cityPlayback||!_cityPlayback->setSpeedPercent(percent))return;
    // Leave optional fast-forward before applying the DATA1024 speed table.
    if(_citySpeedControl.selectedSegment!=0){
        _citySpeedControl.selectedSegment=0;[self onCitySpeedChanged:_citySpeedControl];
    }
    _cityPlaybackMessage="游戏速度 "+std::to_string(percent)+"%";
    [self updateCityPlaybackStatusText];
}
- (void)onCitySpeedChanged:(NSSegmentedControl*)sender {
    // HYPOTHESIS(ui-playback-rate): 2x/4x scale the monotonic clock passed to
    // AppCityPlayback::tick. This is a player-facing fast-forward convenience;
    // it does not assert the original executable's scheduler-speed mapping.
    const NSInteger segment=sender.selectedSegment;
    _cityPlaybackSpeed=segment==1?2u:segment==2?4u:1u;
    _citySpeedEverUsed=_cityPlaybackSpeed>1||_citySpeedEverUsed;
    const uint64_t real=[self cityPlaybackNowMs];
    _citySpeedAnchorReal=real;
    _citySpeedAnchorVirtual=std::max(_citySpeedVirtualLast,real);
    _citySpeedAnchorValid=_citySpeedEverUsed;
    _cityPlaybackMessage="播放速度 ×"+std::to_string(_cityPlaybackSpeed)+"。";
    [self updateCityPlaybackStatusText];
}
- (uint64_t)cityTickNowMs {
    const uint64_t real=[self cityPlaybackNowMs];
    if(!_citySpeedEverUsed)return real;
    if(!_citySpeedAnchorValid){
        _citySpeedAnchorReal=real;
        _citySpeedAnchorVirtual=std::max(_citySpeedVirtualLast,real);
        _citySpeedAnchorValid=YES;
    }
    const uint64_t elapsed=real>_citySpeedAnchorReal?real-_citySpeedAnchorReal:0;
    const uint64_t now=_citySpeedAnchorVirtual+elapsed*uint64_t(std::max(1u,_cityPlaybackSpeed));
    _citySpeedVirtualLast=now;
    return now;
}
- (void)onCityMapHover:(NSPoint)point {
    auto* view=(OriginalCityMapView*)_originalMapImage;
    _cityHoverWindowPoint=[view convertPoint:point toView:nil];
    const auto tile=[self cityTileForViewPoint:point];
    const auto* item=selectedConstruction(_cityConstructionTool);
    if(!tile){_cityHoverTile.reset();[view clearHoverTile];_cityPreviewReason.clear();[self updateCityHoverLabel];return;}
    _cityHoverTile=tile;
    if(!item){[view clearHoverTile];_cityPreviewReason.clear();[self updateCityHoverLabel];return;}
    const auto [w,h]=cityConstructionFootprint(*item,unsigned(_cityConstructionRotation));
    [view setHoverTileX:tile->first y:tile->second width:w height:h];
    [self refreshCityConstructionPreview];
    [self updateCityHoverLabel];
}
- (void)onCityMapRightClick {
    if([_cityPalette dismissPriceList])return;
    if(_cityConstructionTool.selectedItem.tag!=0){[self cancelCityConstruction];return;}
    [self onCityMapInspection:(OriginalCityMapView*)_originalMapImage];
}
- (void)onCityDevTools:(id)sender {
    (void)sender;if(!_cityDevPanel)[self installCityDevPanelWithHeight:_originalMapView.bounds.size.height];
    [_cityDevPanel makeKeyAndOrderFront:nil];
}
- (NSModalResponse)presentCityRates:(NSAlert*)alert {return [alert runModal];}
- (void)onCityTaxesWages:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto tax=[self cityRatePreview:YES],wage=[self cityRatePreview:NO];
    NSAlert* alert=makeImperialAlert();alert.messageText=@"税率与工资";
    alert.informativeText=[NSString stringWithFormat:@"当前税率 %@，工资 %@。选择一项调整一档。",
        tax.value(tax.current),wage.value(wage.current)];
    for(const auto& rate:{tax,wage})for(int direction:{1,-1}){
        NSButton* button=[alert addButtonWithTitle:rate.title(direction)];
        button.enabled=rate.next(direction).has_value();
    }
    [alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    alert.buttons.firstObject.keyEquivalent=@"";
    alert.buttons.lastObject.keyEquivalent=@"\033";
    const bool playing=_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing;
    [self stopCityPlaybackTimer];
    const auto response=[self presentCityRates:alert];
    if(playing)[self startCityPlaybackTimer];
    if(response<NSAlertFirstButtonReturn||response>=NSAlertFirstButtonReturn+4)return;
    const NSInteger index=response-NSAlertFirstButtonReturn;
    const int direction=index%2?-1:1;
    const auto& before=index<2?tax:wage;
    const auto now=[self cityRatePreview:index<2];
    if(!before.next(direction)||before.current!=now.current||before.next(direction)!=now.next(direction))return;
    NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
    item.tag=direction;
    if(index<2)[self onCityAdjustTaxRate:item];else [self onCityAdjustWages:item];
}
- (void)onCityTradeGifts:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    NSAlert* alert=makeImperialAlert();alert.messageText=@"贸易与赠礼";
    alert.informativeText=@"派遣使者需要金币和可用人物；赠礼会从仓库或金库发出。";
    [alert addButtonWithTitle:@"开通贸易…"];[alert addButtonWithTitle:@"赠送物资…"];[alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    const NSModalResponse response=[alert runModal];
    if(response==NSAlertFirstButtonReturn)[self onCityRequestTrade:nil];
    else if(response==NSAlertSecondButtonReturn)[self onCityGoodsGift:nil];
}
- (void)onCityLaborPriorities:(id)sender {
    (void)sender;
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    NSArray<NSString*>* names=@[@"农业",@"工业",@"商业",@"安全",@"政府",@"娱乐",@"宗教",@"军事",@"奇观"];
    NSAlert* alert=makeImperialAlert();alert.messageText=@"行业工人优先级";
    alert.informativeText=@"选择行业并提高或降低其用工优先级。";
    NSPopUpButton* choices=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,256,30) pullsDown:NO];
    [choices addItemsWithTitles:names];alert.accessoryView=choices;
    [alert addButtonWithTitle:@"提高"];[alert addButtonWithTitle:@"降低"];[alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    const NSModalResponse response=[alert runModal];
    NSInteger direction=0;
    if(response==NSAlertFirstButtonReturn)direction=1;
    else if(response==NSAlertSecondButtonReturn)direction=-1;
    else return;
    NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
    item.tag=choices.indexOfSelectedItem*2+(direction>0?1:0);
    [self onCityAdjustLaborPriority:item];
}
- (void)onCityAdvisors:(id)sender {
    if(sender==_cityAdvisorsButton&&_cityAdvisorsPanel&&_cityAdvisorsPanel.visible){
        [_cityAdvisorsPanel orderOut:nil];
        [self updateCityPlaybackStatusText];
        [self restoreCityMapFocusIfActive];
        return;
    }
    if(!_cityAdvisorsPanel){
        _cityAdvisorsPanel=[[OriginalAdvisorsPanel alloc] init];
        __weak EmperorAppDelegate* weakSelf=self;
        _cityAdvisorsPanel.onTaxAdjust=^(int direction){
            EmperorAppDelegate* owner=weakSelf;if(!owner)return;
            NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
            item.tag=direction;[owner onCityAdjustTaxRate:item];
        };
        _cityAdvisorsPanel.onWageAdjust=^(int direction){
            EmperorAppDelegate* owner=weakSelf;if(!owner)return;
            NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
            item.tag=direction;[owner onCityAdjustWages:item];
        };
        _cityAdvisorsPanel.onLaborAdjust=^(unsigned category,int direction){
            EmperorAppDelegate* owner=weakSelf;if(!owner)return;
            NSMenuItem* item=[[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
            item.tag=NSInteger(category)*2+(direction>0?1:0);
            [owner onCityAdjustLaborPriority:item];[owner refreshCityAdvisors];
        };
    }
    [self dismissAuxiliaryCityPanelsExcept:_cityAdvisorsPanel];
    [self refreshCityAdvisors];
    if(sender==_cityAdvisorsButton)[_cityAdvisorsPanel selectReportAtIndex:9];
    else if([sender isKindOfClass:NSMenuItem.class])[_cityAdvisorsPanel selectReportAtIndex:0];
    [_cityAdvisorsPanel showCentered];
    [self centerCityPanel:_cityAdvisorsPanel overMapViewport:YES];
    [self updateCityPlaybackStatusText];
}
- (game_lab::AdvisorsSnapshot)cityAdvisorsSnapshot {
    game_lab::AdvisorsSnapshot snapshot;
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    const game_lab::OriginalBuildingProfile* profile=_originalMapSurface?_originalMapSurface->playbackBuildings():nullptr;
    if(!profile&&_originalSaveBuildings)profile=&*_originalSaveBuildings;
    snapshot.hasCity=profile!=nullptr||city!=nullptr;
    snapshot.overview=game_lab::cityOverview(city);
    if(city&&city->buildingContext){
        const auto& context=*city->buildingContext;
        snapshot.history=game_lab::cityAdvisorHistory(context);
        snapshot.food=game_lab::cityAdvisorFood(*city);
        if(context.treasury)snapshot.treasury=*context.treasury;
        if(context.populationTotal)snapshot.population=*context.populationTotal;
        snapshot.taxRate=[self cityRatePreview:YES];snapshot.wages=[self cityRatePreview:NO];
        const auto& labor=_cityPlayback?_cityPlayback->laborPriorities():_originalMapSurface->cityLaborPriorities();
        if(labor)snapshot.laborPriorities=*labor;
        std::string finance;
        int ordinary=0,elite=0;
        if(profile)for(const auto& entry:profile->liveTypeCounts){
            if(entry.first>=2&&entry.first<=10)ordinary+=int(entry.second);
            else if(entry.first>=11&&entry.first<=16)elite+=int(entry.second);
        }
        finance+="住房：平民 "+std::to_string(ordinary)+" · 高级 "+std::to_string(elite);
        if(context.cityHouseCapacity)finance+=" · 容量 "+std::to_string(*context.cityHouseCapacity);
        if(context.cityHouseFree)finance+=" · 空置 "+std::to_string(*context.cityHouseFree);
        snapshot.financeSummary=finance;
        if(context.accounting){
            auto a=*context.accounting;game_lab::originalCityRefreshActualBudget(a);
            snapshot.financeSummary+="\n收入 "+std::to_string(a.income)+" · 支出 "+std::to_string(a.expenses)+
                " · 利润 "+std::to_string(a.profit)+"\n税收入 "+std::to_string(game_lab::originalBuildingAdd32(a.taxReceived,a.taxOther))+" · 工资 "+std::to_string(a.wagesPaid);
        }
        if(context.serviceCombinedRating)snapshot.financeSummary+="\n城市服务评分 "+std::to_string(*context.serviceCombinedRating)+"/100";
    }
    auto count=[&](std::initializer_list<uint16_t> types){int total=0;for(uint16_t type:types)total+=game_lab::originalAdvisorBuildingCount(profile,type);return total;};
    if(profile){
        const int farms=count({193,192,237,238,239,33,31});
        const int fields=count({194,195,196,197,198,199,26,27,28});
        const int industries=count({35,36,37,38,39,40,41,42,43,44,45,46,47,48,49});
        const int warehouses=count({54,56,58});
        const int mills=count({53});
        const int workshops=count({42,43,44,45,46,47,226});
        const int guilds=count({52,233,235,236});
        snapshot.agricultureSummary="生产建筑概览\n农舍/渔猎 "+std::to_string(farms)+" · 田地 "+std::to_string(fields)+
            "\n工业作坊 "+std::to_string(industries)+" · 仓库/贸易 "+std::to_string(warehouses)+
            "\n磨坊 "+std::to_string(mills)+" · 工坊 "+std::to_string(workshops)+" · 行会/劳工营 "+std::to_string(guilds);
        if(city){
            NSString* food=[game_lab::cityAgricultureLines(game_lab::cityAgricultureReading(city)) componentsJoinedByString:@" "];
            snapshot.agricultureSummary="食物供给\n"+std::string(food.UTF8String)+"\n\n"+snapshot.agricultureSummary;
        }
        const int wells=count({72}),inspectors=count({124}),watchtowers=count({127});
        const int herbalists=count({207}),acupuncturists=count({208});
        snapshot.safetySummary="安全设施\n水井 "+std::to_string(wells)+" · 巡检塔 "+std::to_string(inspectors)+
            " · 瞭望塔 "+std::to_string(watchtowers)+
            "\n医疗：草药摊 "+std::to_string(herbalists)+" · 针灸诊所 "+std::to_string(acupuncturists);
        if(city&&city->buildingContext&&city->buildingContext->labor)
            snapshot.safetySummary+="\n市民健康 "+std::to_string(city->buildingContext->labor->health);
        if(city&&city->buildingContext&&city->buildingContext->serviceRating)
            snapshot.safetySummary+="\n基础服务评分 "+std::to_string(city->buildingContext->serviceRating);
        const int shrines=count({214,215,217}),temples=count({216,218}),academies=count({219});
        const int schools=count({211,212,213}),theatres=count({75});
        snapshot.religionSummary="宗教场所\n祠庙 "+std::to_string(shrines)+" · 寺院/塔 "+std::to_string(temples)+
            " · 儒学院 "+std::to_string(academies)+
            "\n娱乐：乐师/杂技/戏曲学院 "+std::to_string(schools)+" · 戏台 "+std::to_string(theatres);
        const int forts=count({220,221,223,224,225}),weaponsmiths=count({226});
        const int walls=count({129,231}),gates=count({130,232}),towers=count({131});
        snapshot.militarySummary="军事与防御\n兵营 "+std::to_string(forts)+" · 兵器作坊 "+std::to_string(weaponsmiths)+
            "\n城墙/围墙 "+std::to_string(walls)+" · 城门/宅门 "+std::to_string(gates)+" · 箭塔 "+std::to_string(towers);
    }else{
        snapshot.agricultureSummary="尚无城市建筑数据。";
        snapshot.safetySummary="尚无城市建筑数据。";
        snapshot.religionSummary="尚无城市建筑数据。";
        snapshot.militarySummary="尚无城市建筑数据。";
    }
    std::string goals;
    if(city&&city->activeGoals){
        goals=city->activeGoals->empty()?"本关没有指定目标。":"任务目标进度\n"+
            cityMissionGoals(*cityGoalsForDisplay(*city),true,[self cityGoalNames]);
    }else if(!_cityCampaignLabel.empty()){
        goals="暂时无法读取本城的任务目标。";
    }else if([self selectedCampaignMission]){
        goals="战役任务预览；点“播放”开始后显示目标进度。";
    }else if(profile){
        goals="当前城市没有可读任务目标。";
    }else{
        goals="尚未开始城市或载入存档。";
    }
    int monuments=0;
    if(profile)for(const auto& row:game_lab::originalBuildingCatalogRows())
        if(row.uiCategory==game_lab::OriginalBuildingUICategory::Monuments)
            monuments+=game_lab::originalAdvisorBuildingCount(profile,row.type);
    goals+="\n\n纪念物登记 "+std::to_string(monuments)+" 座";
    if(city&&city->goalCompletionObserved)goals+=" · 胜利目标已达成";
    snapshot.goalsSummary=goals;
    if(_originalMapSurface)snapshot.militaryStrength=_originalMapSurface->cityMilitaryStrength();
    return snapshot;
}
- (void)refreshCityAdvisors {
    if(!_cityAdvisorsPanel)return;
    [_cityAdvisorsPanel applySnapshot:[self cityAdvisorsSnapshot]];
}
// Rebuild from the committed city, not the last click. At the exit the
// departing type-44 figure retires and its monthly event takes over atomically.
// Do not infer an ETA, an agreement or a limit on simultaneous requests.
struct EmpireEnvoyProgress {
    unsigned tradeLeaving=0,tradeWaiting=0,giftLeaving=0,giftWaiting=0;
    std::string description()const {
        std::string result;
        auto add=[&](unsigned count,const char* text){
            if(!count)return;
            if(!result.empty())result+=" · ";
            result+=text;
            if(count>1)result+=" ×"+std::to_string(count);
        };
        add(tradeLeaving,"贸易使节在途");add(tradeWaiting,"贸易申请待答复");
        add(giftLeaving,"赠礼使节在途");add(giftWaiting,"赠礼待答复");
        return result;
    }
};
static std::array<EmpireEnvoyProgress,22> cityOutgoingEnvoys(const game_lab::OriginalCombinedState& city,int faction){
    std::array<EmpireEnvoyProgress,22> result{};
    if(faction<0||faction>=22||!city.buildingContext||!city.buildingContext->trade)return result;
    auto matches=[&](unsigned id){
        const auto& partners=city.buildingContext->trade->partners;
        return id<result.size()&&id!=unsigned(faction)&&partners[id].alive&&partners[id].faction==id;
    };
    for(const auto& entry:city.figures.figures){
        const auto& f=entry.second;
        const auto target=f.emissaryPayload[0];
        if(f.alive!=1||f.type!=44||f.faction!=faction||f.action<6||f.action>8||!matches(target))continue;
        if(f.linkedBuilding==4)++result[target].tradeLeaving;
        else if(f.linkedBuilding==1)++result[target].giftLeaving;
    }
    if(!city.scenarioMessages)return result;
    const auto& messages=*city.scenarioMessages;
    if(messages.count>messages.records.size())return result;
    for(unsigned i=0;i<messages.count;++i){
        const auto& r=messages.records[i];
        auto word=[&](unsigned offset){return game_lab::detail::i16(r.data()+offset);};
        const auto target=word(60);
        if((r[40]&5)||!(r[41]&1)||word(58)!=faction||word(46)<=0||!matches(target))continue;
        if(r[2]==40&&r[96]==1)++result[target].tradeWaiting;
        else if(r[2]==1&&r[96]==10&&word(48)==3)++result[target].giftWaiting;
    }
    return result;
}
// The annual cycle reads offers by grid slot, not by place ordinal. Only
// its cash-to-player path has a live, non-truncating notice 225 binding.
// An offer alone (even 100 cash) does not establish a vassal or payment.
static std::optional<int32_t> cityAnnualCash(const game_lab::OriginalCombinedState& city,unsigned id){
    if(!city.buildingContext||!city.annualOffers||id>=city.annualOffers->size())return {};
    const auto& c=*city.buildingContext;
    if(!c.trade||!c.statistics)return {};
    const auto& partners=c.trade->partners;
    const int me=c.statistics->currentFaction;
    if(me<0||size_t(me)>=partners.size()||id==unsigned(me))return {};
    const auto& own=partners[size_t(me)];
    const auto& p=partners[id];
    if(own.alive!=1||own.faction!=me||p.alive!=1||p.faction!=id||!p.enabled||p.blocked||p.kind==6)return {};
    const auto& direct=p.relations[size_t(me)];
    const auto& reverse=own.relations[id];
    if(direct.state!=2||reverse.state!=2||direct.war!=1||reverse.war!=2||direct.annualFlag)return {};
    const auto& offer=city.annualOffers->at(id);
    if(offer.requestedResource!=29||offer.requestedAmount<1||offer.requestedAmount>INT16_MAX)return {};
    return offer.requestedAmount;
}
- (void)refreshCityEmpire {
    if(!_cityEmpirePanel)return;
    [self loadEmpireDirectory];
    std::vector<game_lab::EmpirePartnerRow> rows;
    NSString* status=nil;
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(city&&city->buildingContext&&city->buildingContext->trade){
        const auto& trade=*city->buildingContext->trade;
        const int faction=(city->buildingContext->statistics)?city->buildingContext->statistics->currentFaction:-1;
        const auto envoys=cityOutgoingEnvoys(*city,faction);
        const auto& goodsNames=[self cityGoalNames];
        for(size_t i=0;i<trade.partners.size();++i){
            const auto& partner=trade.partners[i];
            if(!partner.alive&&!partner.faction&&!partner.kind)continue;
            // Mission entry changes even an empty non-player grid to kind 2.
            // Require the original all-zero identity, no place (even hidden)
            // and a still inactive slot, not just the live kind or enabled flag.
            if(_empireDirectory.unused[i]&&!partner.alive&&partner.kind==2&&!partner.faction&&
               partner.access.visibleCityCount==0&&partner.access.placeVisible==0)continue;
            game_lab::EmpirePartnerRow row;row.index=unsigned(i);row.alive=partner.alive!=0;
            if(const auto* place=_empireDirectory.visible(trade,unsigned(i)))row.place=*place;
            row.local=faction==int(i);
            row.canViewAnnualTribute=!row.place.name.empty()&&cityAnnualCash(*city,row.index).has_value();
            row.envoys=envoys.at(i).description();
            row.seaRoute=partner.sea!=0;row.blocked=partner.blocked!=0;row.relation=partner.relationship;
            if(faction>=0&&faction<22)row.relation=partner.relations[size_t(faction)].value;
            row.status=row.alive?"已接触":"未发现";
            if(row.blocked)row.status+=" · 阻断";
            if(partner.enabled)row.status+=" · 通商";
            row.relationName=row.relation>=50?"友好":row.relation>=0?"中立":"敌对";
            row.routeName=row.seaRoute?"海路":"陆路";
            auto names=[&](const std::array<uint8_t,4>& goods){
                std::string out;
                for(uint8_t resource:goods){
                    if(!resource||resource>=37)continue;
                    if(!out.empty())out+="、";
                    out+=goodsNames.commodity(resource);
                }
                if(out.empty())out="—";
                return out;
            };
            row.buys=names(partner.buys);row.sells=names(partner.sells);
            // “买入/卖出”表头是伙伴方向；两条额度文案改用玩家方向。
            const bool validQuota=faction>=0&&faction<22&&int(i)!=faction&&partner.alive&&
                                  partner.kind!=5&&partner.kind!=6;
            auto quotas=[&](const auto& goods,const char* direction){
                std::string out=std::string(direction)+"本年剩余 / 上限：";
                if(!validQuota)return out+"未知";
                bool found=false;
                for(unsigned resource:goods){
                    if(!resource||resource>=37)continue;
                    if(found)out+="　";
                    found=true;out+=goodsNames.commodity(resource)+" ";
                    // The actual buyer and seller both count full 100-unit loads.
                    if(resource>=29){out+="未知";continue;}
                    const unsigned base=partner.quota[resource];
                    const unsigned cap=partner.quotaBonus[resource]&&base?(base==12?24:36):base;
                    const unsigned used=partner.quotaUsed[resource];
                    out+=std::to_string(cap>used?cap-used:0)+"/"+std::to_string(cap)+" 担";
                }
                return found?out:out+"无";
            };
            row.buyingQuota=quotas(partner.sells,"进口");
            row.sellingQuota=quotas(partner.buys,"出口");
            const auto readiness=_cityPlayback->tradeRequestAvailability(unsigned(i));
            row.canRequestTrade=readiness.allowed();
            row.tradeRequestStatus=cityTradeRequestText(readiness);
            rows.push_back(std::move(row));
        }
        status=rows.empty()?@"当前城市尚未接触任何帝国伙伴。":@"选择伙伴后执行贸易或外交行动。";
    }else{
        status=@"开始城市或载入存档后显示帝国伙伴。";
    }
    [_cityEmpirePanel applyRows:rows status:status];
    [_cityEmpirePanel setEmpireLand:_empireLand icons:_empireIcons];
}
- (void)onCityEmpire:(id)sender {
    if(sender==_cityEmpireButton&&_cityEmpirePanel&&_cityEmpirePanel.visible){
        [_cityEmpirePanel orderOut:nil];
        [self updateCityPlaybackStatusText];
        [self restoreCityMapFocusIfActive];
        return;
    }
    if(!_cityEmpirePanel){
        _cityEmpirePanel=[[OriginalEmpirePanel alloc] init];
        __weak EmperorAppDelegate* weakSelf=self;
        _cityEmpirePanel.onRequestTrade=^(unsigned partner){[weakSelf onEmpireRequestTrade:partner];};
        _cityEmpirePanel.onSendGift=^(unsigned partner){[weakSelf onEmpireSendGift:partner];};
        _cityEmpirePanel.onAnnualTribute=^(unsigned partner){[weakSelf onEmpireAnnualTribute:partner];};
        _cityEmpirePanel.onDemandGoods=^(unsigned partner){[weakSelf onEmpireDiplomaticAction:partner action:1];};
        _cityEmpirePanel.onAlliance=^(unsigned partner){[weakSelf onEmpireDiplomaticAction:partner action:2];};
        _cityEmpirePanel.onMilitary=^(unsigned partner){[weakSelf onEmpireDiplomaticAction:partner action:3];};
        _cityEmpirePanel.onPayHomage=^(unsigned partner){[weakSelf onEmpireDiplomaticAction:partner action:4];};
        _cityEmpirePanel.onMenagerie=^(unsigned partner){[weakSelf onEmpireDiplomaticAction:partner action:5];};
    }
    [self dismissAuxiliaryCityPanelsExcept:_cityEmpirePanel];
    [self refreshCityEmpire];
    [_cityEmpirePanel showCentered];
    [self centerCityPanel:_cityEmpirePanel overMapViewport:YES];
    [self updateCityPlaybackStatusText];
}
- (void)onEmpireRequestTrade:(unsigned)partner {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    const auto readiness=_cityPlayback->tradeRequestAvailability(partner);
    if(!readiness.allowed())_cityPlaybackMessage=cityTradeRequestText(readiness);
    else _cityPlaybackMessage=_cityPlayback->requestTrade(partner)?"使者已出发前往"+std::string([self empireName:partner].UTF8String)+"。":
        "贸易使者未能出发，未扣除费用。";
    [self renderCityPlaybackFrame];[self updateCityPlaybackStatusText];[self refreshCityEmpire];
}
- (NSModalResponse)presentAnnualTribute:(NSAlert*)alert {return [self runPausedCityAlert:alert];}
- (void)onEmpireAnnualTribute:(unsigned)partner {
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(!city||!_cityEmpirePanel.hasSelection||_cityEmpirePanel.selectedPartner!=partner)return;
    const auto cash=cityAnnualCash(*city,partner);
    if(!cash)return;
    [self loadEmpireDirectory];
    const auto* place=_empireDirectory.visible(*city->buildingContext->trade,partner);
    if(!place)return;
    NSAlert* alert=makeImperialAlert();
    NSString* name=[NSString stringWithUTF8String:place->name.c_str()];
    alert.messageText=[NSString stringWithFormat:@"%@城的贡品信息",name];
    NSMutableString* text=[NSMutableString stringWithFormat:@"年贡要求：%@每年向本城进贡 %d 金。",name,*cash];
    if(const auto* notices=_cityPlayback->notifications()){
        const auto& rows=notices->generated();
        const auto latest=std::find_if(rows.rbegin(),rows.rend(),[&](const auto& r){return r.faction==int(partner);});
        if(latest!=rows.rend()&&latest->resource==29&&latest->amount==*cash)
            [text appendFormat:@"\n最近一条年贡消息：%@",[NSString stringWithUTF8String:game_lab::AppCityNotifications::stateName(latest->state)]];
    }
    alert.informativeText=text;
    [alert addButtonWithTitle:@"关闭"];
    styleImperialAlert(alert);
    [self presentAnnualTribute:alert];
}
- (NSModalResponse)presentEmpireGift:(NSAlert*)alert {return [self runPausedCityAlert:alert];}
- (void)onEmpireSendGift:(unsigned)partner {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    NSAlert* alert=makeImperialAlert();alert.messageText=@"赠送礼物";
    alert.informativeText=[NSString stringWithFormat:@"选择送给%@的现金或物资。",[self empireName:partner]];
    NSPopUpButton* goods=[[ImperialPopUpButton alloc] initWithFrame:NSMakeRect(0,0,390,30) pullsDown:NO];
    goods.accessibilityIdentifier=@"original-city-gift-choices";
    [self populateCityGiftChoices:goods];
    if(!goods.numberOfItems){_cityPlaybackMessage="赠礼需要可用的现金或物资。";[self updateCityPlaybackStatusText];return;}
    alert.accessoryView=goods;[alert addButtonWithTitle:@"派遣"];[alert addButtonWithTitle:@"取消"];
    styleImperialAlert(alert);
    if([self presentEmpireGift:alert]!=NSAlertFirstButtonReturn)return;
    const unsigned choice=unsigned(goods.selectedItem.tag);
    const bool sent=choice/10000==29?_cityPlayback->sendCashGift(partner,choice%10000):
        _cityPlayback->sendGoodsGift(partner,choice/10000,choice%10000);
    _cityPlaybackMessage=sent?"赠礼使者已出发。":"未能派出赠礼使者，请检查金库和库存。";
    [self renderCityPlaybackFrame];[self updateCityPlaybackStatusText];[self refreshCityEmpire];
}
static const char* cityDiplomaticPlayerText(const std::string& detail,bool ok){
    if(ok)return "";
    static const std::pair<const char*,const char*> failures[]={
        {"partner out of range","目标城市不可用。"},
        {"partner unavailable","目标城市当前不可用。"},
        {"already allied","已与该城结盟。"},
        {"partner is not independent","该城不是独立城邦。"},
        {"insufficient funds for emissary","可用资金不足以支付使者费用。"},
        {"partner favor below 60","对方好感未达到结盟要求。"},
        {"insufficient cash for homage","金库现金不足以进贡。"},
        {"partner refused demand","对方拒绝缴纳贡金。"},
        {"partner already conquered/vassal","该城市已被征服或已是属国。"},
        {"insufficient military strength","城中兵力不足。"},
        {"insufficient funds for expedition","可用资金不足以支付远征费用。"},
        {"no live administrative city or palace for menagerie","请求珍兽需要已建成的行政城或宫殿。"},
        {"palace menagerie is already full (9/9)","宫殿兽苑已满（9/9）。"},
        {"partner favor below 50","对方好感未达到请求珍兽的要求。"},
        {"insufficient funds","可用资金不足。"},
    };
    for(const auto& [key,message]:failures)if(detail==key)return message;
    return "当前无法完成此操作。";
}
- (NSString*)cityDiplomacyDiagnosticText {
    return _cityLastDiplomacyDiagnostic.empty()?@"还没有外交诊断。":
        [NSString stringWithUTF8String:_cityLastDiplomacyDiagnostic.c_str()];
}
- (void)onCityDiplomacyDiagnostics:(id)sender {
    (void)sender;
    NSAlert* alert=makeImperialAlert();alert.messageText=@"最近外交诊断";
    alert.informativeText=[self cityDiplomacyDiagnosticText];
    [alert addButtonWithTitle:@"关闭"];styleImperialAlert(alert);[alert runModal];
}
- (void)onEmpireDiplomaticAction:(unsigned)partner action:(NSInteger)action {
    if(![self prepareCityPlayback]||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None||!_originalMapSurface)return;
    std::string detail;
    bool ok=false;
    NSString* title=@"外交行动";
    if(action==1){title=game_lab::empireTributeTitle(true);ok=_originalMapSurface->demandTribute(partner,game_lab::kEmpireTributeCash,&detail);}
    else if(action==2){title=@"提议结盟";ok=_originalMapSurface->proposeAlliance(partner,&detail);}
    else if(action==3){title=@"军事远征";ok=_originalMapSurface->dispatchMilitaryExpedition(partner,&detail);}
    else if(action==4){title=game_lab::empireTributeTitle(false);ok=_originalMapSurface->payHomage(partner,game_lab::kEmpireTributeCash,&detail);}
    else if(action==5){title=@"请求珍兽";ok=_originalMapSurface->requestMenagerieAnimal(partner,&detail);}
    _cityLastDiplomacyDiagnostic=std::string(title.UTF8String)+" · partner "+std::to_string(partner)+" · "+
        (detail.empty()?"no action result":detail);
    NSString* reason=[NSString stringWithUTF8String:cityDiplomaticPlayerText(detail,ok)];
    _cityPlaybackMessage=[NSString stringWithFormat:@"%@ · 伙伴 %@：%@%@",title,[self empireName:partner],
        ok?@"成功":@"未通过 · ",reason].UTF8String;
    [self renderCityPlaybackFrame];[self updateCityPlaybackStatusText];[self refreshCityAdvisors];[self refreshCityEmpire];
}
static std::optional<game_lab::OriginalBuildingUICategory> selectedCityOverlayMinistry(OriginalBuildPaletteView* palette) {
    const auto& categories=game_lab::originalBuildPaletteCategories();
    const NSInteger i=palette.selectedCategoryIndex;
    if(!palette||i<0||size_t(i)>=categories.size())return std::nullopt;
    return categories[size_t(i)].uiCategory;
}
- (void)onCityInfrastructureMenu:(id)sender {
    (void)sender;[_cityPalette activateCategoryIndex:0];[self restoreCityMapFocusIfActive];
}
- (void)onCityOverlayMenuSelection:(NSMenuItem*)item {
    if(!_cityOverlayPicker.enabled||item.tag<0||item.tag>=_cityOverlayPicker.numberOfItems)return;
    [_cityOverlayPicker selectItemAtIndex:item.tag];[self onCityOverlayChanged:item];
}
- (void)onPopulationOverlay:(NSButton*)button {
    if(!_cityOverlayPicker.enabled||!button.enabled)return;
    [_cityOverlayPicker selectItemAtIndex:_cityOverlayMode==button.tag?0:button.tag];
    [self onCityOverlayChanged:button];
}
- (void)onCityOverlayChanged:(id)sender {
    [_cityPalette dismissPriceList];
    const auto previousFilter=game_lab::cityBuildingFilter(_cityOverlayMode);
    const NSInteger requested=_cityOverlayPicker.indexOfSelectedItem;
    if(game_lab::cityInspectionOverlay(requested)&&
       _cityConstructionTool.selectedItem.tag)[self cancelCityConstruction];
    _cityOverlayMode=_cityOverlayPicker.indexOfSelectedItem;
    const auto category=selectedCityOverlayMinistry(_cityPalette);
    if(sender&&_cityOverlayMode>0&&category)_cityPreferredOverlays[*category]=_cityOverlayMode;
    _cityOverlayLastRefreshMs=0;
    if(previousFilter!=game_lab::cityBuildingFilter(_cityOverlayMode)&&_cityPlayback&&_cityImageCamera)
        [self renderCityPlaybackFrameWithCamera:*_cityImageCamera];
    [self refreshCityOverlay];
    [self updateOriginalCityHUD];
    if(sender)[self restoreCityMapFocusIfActive];
}
- (void)toggleCityMinistryOverlay {
    if(!_cityOverlayPicker.enabled)return;
    NSInteger next=0;
    if(_cityOverlayMode==0){
        const auto category=selectedCityOverlayMinistry(_cityPalette);
        if(!category)return;
        if(const auto it=_cityPreferredOverlays.find(*category);it!=_cityPreferredOverlays.end())next=it->second;
        // Manual p.142 toggles the current ministry's overlay, not pause.
        // HYPOTHESIS(city-overlay-default): choose among the available native
        // overlays; ministries without a matching overlay do not borrow one.
        else switch(*category){
            using Category=game_lab::OriginalBuildingUICategory;
            case Category::Housing:case Category::Commerce:next=game_lab::kCitySuppliesOverlay;break;
            case Category::Agriculture:next=game_lab::kCityGroundwaterOverlay;break;
            case Category::SafetyWater:next=game_lab::kCityHouseWaterOverlay;break;
            case Category::Health:next=6;break;
            case Category::Entertainment:next=8;break;
            case Category::Religion:next=game_lab::kCityAncestorOverlay;break;
            case Category::Military:next=5;break;
            case Category::Aesthetics:next=4;break;
            default:return;
        }
    }
    [_cityOverlayPicker selectItemAtIndex:next];
    [self onCityOverlayChanged:nil];
}
- (void)refreshCityOverlay {
    if(!_originalMapImage)return;
    auto* view=(OriginalCityMapView*)_originalMapImage;
    if(_cityOverlayMode<=0){[view setOverlayMode:0];return;}
    if(_cityOverlayMode==game_lab::kCityGroundwaterOverlay||_cityOverlayMode==game_lab::kCitySuppliesOverlay)
        [view prepareReportArt:_media.get()];
    if(game_lab::cityHouseOverlay(_cityOverlayMode)||_cityOverlayMode==game_lab::kCityWalkersOverlay){
        [view setOverlayMode:_cityOverlayMode];[view clearOverlay];
        if(game_lab::cityHouseOverlay(_cityOverlayMode)){
            const auto* city=_originalMapSurface?_originalMapSurface->cityPlaybackState():nullptr;
            [view setHouseSupplies:city&&city->buildingContext?game_lab::cityHouseSupplies(*city->buildingContext,_cityOverlayMode):
                std::vector<game_lab::CityHouseSupplies>{}];
        }
        return;
    }
    const uint64_t now=appMonotonicMs();
    if(now-_cityOverlayLastRefreshMs<200&&_cityOverlaySide==_originalMapResult.terrain.activeSide)return;
    _cityOverlayLastRefreshMs=now;
    const auto& terrain=_originalMapResult.terrain;
    if(!terrain.valid()){[view setOverlayMode:_cityOverlayMode];[view clearOverlay];return;}
    const uint32_t side=terrain.activeSide;
    _cityOverlaySide=side;
    _cityOverlayColors.assign(size_t(side)*side,0);
    const game_lab::OriginalBuildingProfile* profile=_originalMapSurface?_originalMapSurface->playbackBuildings():nullptr;
    if(!profile&&_originalSaveBuildings)profile=&*_originalSaveBuildings;
    auto pack=[](uint32_t r,uint32_t g,uint32_t b,uint32_t a){return (r<<24)|(g<<16)|(b<<8)|a;};
    auto put=[&](int x,int y,uint32_t color){
        if(x<0||y<0||uint32_t(x)>=side||uint32_t(y)>=side)return;
        _cityOverlayColors[size_t(y)*side+size_t(x)]=color;
    };
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(_cityOverlayMode==game_lab::kCityGroundwaterOverlay){
        // Same underground-water grid as the placement gate at 5074D0.
        const auto* ground=_originalMapSurface?_originalMapSurface->previewTerrainState():nullptr;
        constexpr auto stride=game_lab::OriginalMapTerrain::storageSide;
        const size_t base=(stride-side)/2*(stride+1);
        if(ground)for(uint32_t y=0;y<side;++y)for(uint32_t x=0;x<side;++x){
            const auto water=ground->fertility.at(base+y*stride+x);
            // HYPOTHESIS(xia-overlay-symbols): China_Overlay 542..547
            // ranges from dry to deep blue. 548..553 adds a gold residence
            // to the corresponding band. The simulation keeps its own byte.
            put(x,y,542+game_lab::cityWaterBand(water));
        }
        if(ground&&city)for(const auto& [slot,item]:city->buildings){
            const auto& b=item.state.building;
            if(!game_lab::originalBuildingIsHouse(b.type)||(item.state.inputs.alive!=1&&item.state.inputs.alive!=3))continue;
            if(b.x<side&&b.y<side)_cityOverlayColors[size_t(b.y)*side+b.x]+=6;
        }
    }else if(_cityOverlayMode==game_lab::kCityIndustryOverlay){
        // The building filter restores the grey lots. No heat map above them.
    }else if(_cityOverlayMode==game_lab::kCityAgricultureOverlay){
        // HYPOTHESIS(xia-overlay-symbols): show other live lots in ochre.
        if(city)for(const auto& [slot,entry]:city->buildings){
            (void)slot;
            if(entry.state.inputs.alive!=1&&entry.state.inputs.alive!=3)continue;
            const auto& f=entry.state.building;
            const auto row=game_lab::originalBuildingCatalogFind(f.type);
            if(row&&row->uiCategory==game_lab::OriginalBuildingUICategory::Agriculture)continue;
            for(unsigned y=0;y<game_lab::originalFootprintHeight(f);++y)
                for(unsigned x=0;x<game_lab::originalFootprintWidth(f);++x)
                    put(f.x+x,f.y+y,pack(160,119,67,175));
        }
    }else if(_cityOverlayMode==4){ // Desirability from the active building context grid.
        bool used=false;
        if(city&&city->buildingContext&&city->buildingContext->desirability&&
           city->buildingContext->desirability->size()==size_t(game_lab::OriginalMapTerrain::storageSide)*game_lab::OriginalMapTerrain::storageSide){
            for(uint32_t y=0;y<side;++y)for(uint32_t x=0;x<side;++x){
                const int value=city->buildingContext->desirability->at(
                    size_t(y)*game_lab::OriginalMapTerrain::storageSide+x);
                if(value>0)put(int(x),int(y),pack(40,190,70,uint32_t(std::min(180,90+value*2))));
                else if(value<0)put(int(x),int(y),pack(220,70,50,uint32_t(std::min(180,90-value*2))));
            }
            used=true;
        }
        if(!used&&profile){
            for(const auto& footprint:profile->footprints){
                const auto row=game_lab::originalBuildingCatalogFind(footprint.type);
                const bool pleasant=row&&(row->uiCategory==game_lab::OriginalBuildingUICategory::Aesthetics||
                    row->uiCategory==game_lab::OriginalBuildingUICategory::Religion||
                    row->uiCategory==game_lab::OriginalBuildingUICategory::Entertainment);
                const uint32_t color=pleasant?pack(40,190,70,110):pack(220,150,50,90);
                for(uint8_t dy=0;dy<game_lab::originalFootprintHeight(footprint);++dy)
                    for(uint8_t dx=0;dx<game_lab::originalFootprintWidth(footprint);++dx)
                        put(int(footprint.x)+dx,int(footprint.y)+dy,color);
            }
        }
    }else{
        // Fire, collapse, crime, health, religion and entertainment share the
        // same reading: tint the footprint by catalog family, then add a
        // service halo around the buildings that serve that need.
        auto halo=[&](std::initializer_list<uint16_t> types,uint32_t color,int radius){
            if(!profile)return;
            for(const auto& footprint:profile->footprints){
                bool service=false;for(uint16_t type:types)service=service||footprint.type==type;
                if(!service)continue;
                const int cx=int(footprint.x)+int(game_lab::originalFootprintWidth(footprint))/2;
                const int cy=int(footprint.y)+int(game_lab::originalFootprintHeight(footprint))/2;
                for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx)
                    put(cx+dx,cy+dy,color);
            }
        };
        if(profile)for(const auto& footprint:profile->footprints){
            const auto row=game_lab::originalBuildingCatalogFind(footprint.type);
            const auto category=row?row->uiCategory:game_lab::OriginalBuildingUICategory::Infrastructure;
            uint32_t color=pack(200,200,200,70);
            switch(_cityOverlayMode){
            case 2: // Fire risk: timber-heavy families red, stone/industry amber.
                color=category==game_lab::OriginalBuildingUICategory::Housing||
                      category==game_lab::OriginalBuildingUICategory::Agriculture||
                      category==game_lab::OriginalBuildingUICategory::Commerce||
                      category==game_lab::OriginalBuildingUICategory::Aesthetics
                    ?pack(225,80,45,115):pack(230,175,40,100);
                break;
            case 3: // Collapse risk: heavy structures amber, light ones blue.
                color=category==game_lab::OriginalBuildingUICategory::Industry||
                      category==game_lab::OriginalBuildingUICategory::Military||
                      category==game_lab::OriginalBuildingUICategory::Government||
                      category==game_lab::OriginalBuildingUICategory::Monuments
                    ?pack(230,120,30,115):pack(60,150,220,85);
                break;
            case 5: // Crime: houses red, safety buildings and their patrols green.
                color=category==game_lab::OriginalBuildingUICategory::Housing||
                      category==game_lab::OriginalBuildingUICategory::Commerce
                    ?pack(225,80,60,105):pack(190,190,190,55);
                break;
            case 6: // Health: housing amber, water/medicine green.
                color=category==game_lab::OriginalBuildingUICategory::Housing||
                      category==game_lab::OriginalBuildingUICategory::Agriculture
                    ?pack(220,170,50,90):pack(190,190,190,50);
                break;
            case 7: // Religion: houses neutral, worship buildings green.
                color=category==game_lab::OriginalBuildingUICategory::Religion
                    ?pack(60,180,120,125):pack(200,200,200,45);
                break;
            case 8: // Entertainment: schools/theatres green, houses neutral.
                color=category==game_lab::OriginalBuildingUICategory::Entertainment
                    ?pack(160,100,220,125):pack(200,200,200,45);
                break;
            default:break;
            }
            for(uint8_t dy=0;dy<game_lab::originalFootprintHeight(footprint);++dy)
                for(uint8_t dx=0;dx<game_lab::originalFootprintWidth(footprint);++dx)
                    put(int(footprint.x)+dx,int(footprint.y)+dy,color);
        }
        if(_cityOverlayMode==5)halo({124,127},pack(50,200,90,80),6);
        else if(_cityOverlayMode==6)halo({72,207,208},pack(50,200,120,80),5);
        else if(_cityOverlayMode==7)halo({214,215,216,217,218,219},pack(50,200,150,80),6);
        else if(_cityOverlayMode==8)halo({211,212,213,75},pack(150,110,230,80),6);
        else if(_cityOverlayMode==3)halo({52,235,236},pack(80,190,230,60),5);
    }
    [view setOverlayMode:_cityOverlayMode];
    [view setOverlayTiles:_cityOverlayColors side:side];
}
- (NSString*)recommendedMusicTrackForCurrentContext {
    if(!_media)return nil;
    NSArray<NSString*>* tracks=_availableMusicTracks;
    if(!tracks){
        NSMutableArray<NSString*>* available=[NSMutableArray array];
        for(NSString* track in _musicTracks){
            NSString* relative=[NSString stringWithFormat:@"Audio/Music/%@",track];
            if(relative.UTF8String&&_media->hasResource(relative.UTF8String))[available addObject:track];
        }
        _availableMusicTracks=[available copy];
        tracks=_availableMusicTracks;
    }
    // HYPOTHESIS(campaign-soundtrack-routing): DATA1024's exact menu/era/track
    // bindings have not been traced yet. Use only peaceful families here and
    // keep BAT* reserved for explicit Tab 3/jukebox playback. Verification:
    // compare a logged original session's selected track with this mapping.
    const auto choice=[self pendingCityChoice];
    if(_navBar.selectedSegment==7){
        if(choice==game_lab::AppCampaignChoice::Proceed||
           choice==game_lab::AppCampaignChoice::CampaignComplete){
            for(NSString* track in tracks)
                if([track hasPrefix:@"VIC1"])
                    return [NSString stringWithFormat:@"Audio/Music/%@",track];
            for(NSString* track in tracks)
                if([track hasPrefix:@"VIC2"])
                    return [NSString stringWithFormat:@"Audio/Music/%@",track];
        }
        // Peaceful campaign city: map campaign identity + mission index onto a
        // stable BG01..BG12 choice so every dynasty gets calm background music.
        NSMutableArray<NSString*>* backgrounds=[NSMutableArray array];
        for(NSString* track in tracks)
            if([track hasPrefix:@"BG"])[backgrounds addObject:track];
        if(backgrounds.count){
            const auto* mission=[self selectedCampaignMission];
            std::string key="campaign-city";
            if(mission){
                key=mission->relativePath+"|"+std::to_string(*mission->mission);
            }else if(!_cityCampaignLabel.empty()){
                key=_cityCampaignLabel;
            }else if(!_originalSourceRelative.empty()){
                key=_originalSourceRelative;
            }
            uint64_t hash=1469598103934665603ull;
            for(unsigned char byte:key){hash^=byte;hash*=1099511628211ull;}
            NSString* track=backgrounds[size_t(hash%backgrounds.count)];
            return [NSString stringWithFormat:@"Audio/Music/%@",track];
        }
    }else if(_navBar.selectedSegment==0){
        for(NSString* track in tracks)
            if([track hasPrefix:@"MENU1"])
                return [NSString stringWithFormat:@"Audio/Music/%@",track];
        for(NSString* track in tracks)
            if([track hasPrefix:@"BG"])
                return [NSString stringWithFormat:@"Audio/Music/%@",track];
    }
    return nil;
}
- (NSString*)currentMusicRelativePath {
    return _currentMusicRelativePath;
}
- (void)applyRecommendedSoundtrackForCurrentContextIfPlaying {
    if(!_media||!_media->musicPlaying())return;
    NSString* recommended=[self recommendedMusicTrackForCurrentContext];
    if(!recommended.length)return;
    if([recommended isEqualToString:_currentMusicRelativePath])return;
    [self playMusicTrack:recommended];
}
- (void)onCityMusic:(id)sender {
    (void)sender;
    if(!_media)return;
    // HYPOTHESIS(campaign-soundtrack-routing): starting music from the peaceful
    // city selects the context track (BG*/VIC*), never the alphabetically first
    // BAT1 battle track that the old default picked.
    if(_media->musicPlaying()){
        _media->toggleMusic();
    }else{
        if(_media->muted())_media->setMuted(false);
        NSString* chosen=[self recommendedMusicTrackForCurrentContext];
        if(chosen.length&&![chosen isEqualToString:_currentMusicRelativePath]){
            [self playMusicTrack:chosen];
        }else{
            _media->toggleMusic();
        }
    }
    [self refreshAudioStatus];
    [self updateOriginalCityHUD];
}
- (void)updateOriginalCityHUD {
    if(!_cityHUDTreasury)return;
    NSString* treasury=@"国库 —";NSString* population=@"人口 —";NSString* date=@"日期 —";
    std::optional<game_lab::OriginalCityHudYear> year;
    const auto* city=(_cityPlayback&&_originalMapSurface)?_originalMapSurface->cityPlaybackState():nullptr;
    if(city&&city->buildingContext){
        const auto& context=*city->buildingContext;
        if(context.treasury)treasury=[NSString stringWithFormat:@"国库 %d",*context.treasury];
        if(context.populationTotal)population=[NSString stringWithFormat:@"人口 %d",*context.populationTotal];
        std::optional<uint32_t> month;
        if(_cityPlayback&&_cityPlayback->status().calendar)month=_cityPlayback->status().calendar->first;
        else if(context.month)month=*context.month;
        if(context.elapsedYears)year=game_lab::originalCityHudYear(*context.elapsedYears);
        date=game_lab::originalCityHudCalendar(month,year);
    }else if(!_originalSourceRelative.empty()){
        date=[NSString stringWithFormat:@"来源 %@",[NSString stringWithUTF8String:_originalSourceRelative.c_str()]];
    }
    if(!_cityAgriculture.hidden)[_cityAgriculture updateFrom:city];
    if(!_cityIndustry.hidden||_cityIndustry.reportPanel.visible)[_cityIndustry updateFrom:city preview:[self cityRatePreview:NO]];
    if(!_cityGovernment.hidden||_cityGovernment.report.visible)[_cityGovernment updateFrom:city];
    if(!_cityCommerce.hidden)[_cityCommerce updateFrom:city names:[self cityGoalNames]];
    for(NSArray* group in _cityPalette.ministryOverlays.allValues)
        for(NSButton* b in group){
            b.enabled=city&&city->buildingContext;
            b.state=b.tag==_cityOverlayMode?NSControlStateValueOn:NSControlStateValueOff;
        }
    if(!_cityPopulation.hidden)[_cityPopulation updateFrom:city&&city->buildingContext?&*city->buildingContext:nullptr mode:_cityOverlayMode];
    _cityHUDTreasury.stringValue=treasury;_cityHUDPopulation.stringValue=population;_cityHUDDate.stringValue=date;
    _cityHUDYearElement.stringValue=year?game_lab::originalCityElementName(year->element):@"";
    _cityHUDYearAnimal.stringValue=year?game_lab::originalCityAnimalName(year->animal):@"";
    id face=year&&year->animal<_cityHUDZodiacFaces.count?_cityHUDZodiacFaces[year->animal]:nil;
    NSImage* art=[face isKindOfClass:[NSImage class]]?(NSImage*)face:nil;
    if(_cityHUDYearSprite.art!=art){_cityHUDYearSprite.art=art;_cityHUDYearSprite.needsDisplay=YES;}
    _cityHUDYearSprite.hidden=!art;
    if(_cityHUDSpeed)_cityHUDSpeed.stringValue=_cityPlayback&&_cityPlaybackSpeed<=1
        ?[NSString stringWithFormat:@"%d%%",_cityPlayback->speedPercent()]:[NSString stringWithFormat:@"×%u",std::max(1u,_cityPlaybackSpeed)];
    const BOOL source=[self cityPlaybackSourceSelected]||[self selectedCampaignMission];
    const BOOL waiting=[self pendingCityChoice]!=game_lab::AppCampaignChoice::None;
    _cityGoalsButton.enabled=source;_cityNoticesButton.enabled=source&&!waiting;
    _cityTaxesButton.enabled=source&&!waiting;_cityTradeButton.enabled=source&&!waiting;_cityLaborButton.enabled=source&&!waiting;
    _cityAdvisorsButton.enabled=source;_cityEmpireButton.enabled=source&&!waiting;
    _citySaveButton.enabled=source&&_originalMapSurface&&_originalMapSurface->canSaveAppWorld();
    _cityLoadButton.enabled=_originalMapSurface!=nullptr;
    _cityOverlayPicker.enabled=_originalMapResult.terrain.valid();
    {
        NSString* musicName=(_media&&_media->musicPlaying())?@"音乐 ⏸":@"音乐 ♫";
        _cityMusicButton.accessibilityLabel=musicName;_cityMusicButton.toolTip=musicName;
        _cityMusicButton.title=(_media&&_media->musicPlaying())?@"⏸":@"♫";
    }
    _citySpeedControl.enabled=source;_cityZoomInButton.enabled=_originalMapResult.terrain.valid();
    _cityZoomOutButton.enabled=_originalMapResult.terrain.valid();
    _cityDevButton.enabled=YES;
    if(_cityAdvisorsPanel&&_cityAdvisorsPanel.visible)[self refreshCityAdvisors];
    if(_cityEmpirePanel&&_cityEmpirePanel.visible)[self refreshCityEmpire];
    [self applyRecommendedSoundtrackForCurrentContextIfPlaying];
}
// HYPOTHESIS(last-event-fire-location): the original star's exact event set is
// unverified. The fire event's issuing building is known; retain its location
// only for the current live city and never infer it from the visible flames.
- (std::optional<std::pair<int,int>>)cityLastEventLocation {
    return _cityPlayback?_cityPlayback->lastEventLocation():std::nullopt;
}
- (std::optional<std::pair<int,int>>)validCityLastEventLocation {
    const auto location=[self cityLastEventLocation];
    const auto side=_originalMapResult.terrain.activeSide;
    if(!location||!_originalMapResult.terrain.valid()||location->first<0||location->second<0||
       uint32_t(location->first)>=side||uint32_t(location->second)>=side)return std::nullopt;
    return location;
}
- (void)onCityLastEvent:(id)sender {
    (void)sender;
    const auto location=[self validCityLastEventLocation];
    if(!location||[self pendingCityChoice]!=game_lab::AppCampaignChoice::None)return;
    [self centerCityCameraOnX:location->first y:location->second];
}
static NSString* friendlyCityPlaybackRefusal(const std::string& raw) {
    if(raw=="kernel_candidate_pixels_refused")
        return @"画面渲染校验未通过，已保留上一帧状态（详情可在开发面板查看）";
    if(raw=="timeline_install_refused")
        return @"城市状态更新未通过校验，已保留上一帧状态";
    if(raw=="city_playback_not_prepared")
        return @"城市尚未完成加载，请稍候重试";
    if(raw=="kernel_resource_binding_changed")
        return @"游戏数据绑定已变化，请重新载入城市";
    if(raw=="kernel_publication_exception")
        return @"模拟推进时发生异常，已保留上一帧状态";
    if(raw=="world_commit_revision_exhausted")
        return @"当前会话更新次数已达上限，请存档后重开";
    if(raw=="app_generated_notifications_invalid")
        return @"城市通知数据异常，已保留上一帧状态";
    if(raw=="app_session_state_required")
        return @"会话状态缺失，无法继续推进";
    if(raw=="city_playback_update_counter_exhausted")
        return @"模拟计时已达上限，请存档后重开";
    if(raw.empty())return @"";
    // Avoid exposing raw internal snake_case error identifiers on the player toast.
    if(raw.find('_')!=std::string::npos)
        return @"模拟遇到未处理的内部异常，已保留上一帧状态（详情见开发面板）";
    return [NSString stringWithUTF8String:raw.c_str()]?:@"未知错误";
}
- (void)updateCityPlaybackStatusText {
    if(!_cityPlaybackStatus)return;
    if(_cityPlayback&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused){
        if(!_cityPausedArtTimer){
            _cityPausedArtStart=NSProcessInfo.processInfo.systemUptime;
            __weak EmperorAppDelegate* owner=self;
            _cityPausedArtTimer=[NSTimer scheduledTimerWithTimeInterval:1.0/15 repeats:YES block:^(NSTimer* timer){
                if(!owner){[timer invalidate];return;}
                [owner updatePausedCityArt];
            }];
        }
    }else if(_cityPausedArtTimer){
        [_cityPausedArtTimer invalidate];_cityPausedArtTimer=nil;
        [(OriginalCityMapView*)_originalMapImage setPausedArt:nil];
    }
    // Event-only toast: nothing while idle. Controls help lives in 帮助, and
    // fidelity counters stay in the Development surface.
    NSString* message=_cityPlaybackMessage.empty()?@"":[NSString stringWithUTF8String:_cityPlaybackMessage.c_str()];
    NSString* text=message;
    if(_cityPlayback){
        const auto& s=_cityPlayback->status();
        NSString* problem=nil;
        if(!s.refusal.empty())problem=[@"无法继续：" stringByAppendingString:friendlyCityPlaybackRefusal(s.refusal)];
        else if(!s.error.empty())problem=[@"尚未准备：" stringByAppendingString:friendlyCityPlaybackRefusal(s.error)];
        if(problem&&![problem containsString:message])
            text=message.length?[NSString stringWithFormat:@"%@ · %@",message,problem]:problem;
    }
    const auto choice=[self pendingCityChoice];
    const bool waiting=choice!=game_lab::AppCampaignChoice::None;
    _cityLastEventButton.enabled=!waiting&&[self validCityLastEventLocation].has_value();
    _cityLastEventButton.toolTip=waiting?@"请先完成当前选择":
        _cityLastEventButton.enabled?@"前往最近一次起火地点":@"尚无可定位的事件";
    _cityLastEventButton.accessibilityHelp=_cityLastEventButton.toolTip;
    _cityConstructionTool.hidden=waiting;
    _cityConstructionTool.enabled=!waiting&&[self cityPlaybackSourceSelected];
    std::bitset<273> denied;
    if(_originalMapSurface)for(const auto& tool:cityConstructionItems){
        const auto type=unsigned(tool.type);
        if(type<denied.size()&&_originalMapSurface->missionConstructionRefusal(type)!=game_lab::AppMissionConstructionRefusal::None)denied.set(type);
    }
    const BOOL roadblockLocked=denied.test(126);
    _cityRoadblockButton.enabled=!roadblockLocked&&_cityConstructionTool.enabled;
    _cityRoadblockButton.toolTip=roadblockLocked?@"路障 · 本关不可建造":@"只能建在已有道路格上 · 左键连续放置";
    _cityRoadblockButton.accessibilityHelp=roadblockLocked?@"本关不可建造路障":@"只能建在已有道路格上，限制巡游行人与商贩通过该格。";
    const auto selected=unsigned(_cityConstructionTool.selectedItem.tag);
    if(!_cityConstructionTool.enabled||(selected<denied.size()&&denied.test(selected))){
        [_cityConstructionTool selectItemAtIndex:0];_cityHoverTile.reset();[self resetCityDrag];
        [((OriginalCityMapView*)_originalMapImage) clearHoverTile];[self updateCityHoverLabel];
    }
    if(denied!=_cityMissionDisabledTools){
        _cityMissionDisabledTools=denied;
        [_cityPalette refreshKeepingScroll];
    }
    if(_cityPalette)_cityPalette.activeType=_cityConstructionTool.enabled?_cityConstructionTool.selectedItem.tag:0;
    const NSInteger activeCursor=_cityConstructionTool.enabled?_cityConstructionTool.selectedItem.tag:0;
    ((OriginalCityMapView*)_originalMapImage).cityToolCursorType=activeCursor==22||activeCursor==23?activeCursor:0;
    _cityRoadButton.state=(activeCursor==22&&!waiting)?NSControlStateValueOn:NSControlStateValueOff;
    _cityRoadblockButton.state=(activeCursor==126&&!waiting)?NSControlStateValueOn:NSControlStateValueOff;
    _cityClearButton.state=(activeCursor==23&&!waiting)?NSControlStateValueOn:NSControlStateValueOff;
    _cityGoalsButton.state=(_cityPlayerGoals&&_cityPlayerGoals.superview!=nil)?NSControlStateValueOn:NSControlStateValueOff;
    _cityAdvisorsButton.state=(_cityAdvisorsPanel&&_cityAdvisorsPanel.visible&&_cityAdvisorsPanel!=_closingAuxiliaryPanel)?NSControlStateValueOn:NSControlStateValueOff;
    _cityEmpireButton.state=(_cityEmpirePanel&&_cityEmpirePanel.visible&&_cityEmpirePanel!=_closingAuxiliaryPanel)?NSControlStateValueOn:NSControlStateValueOff;
    _cityNoticesButton.state=(_cityNoticesPanel&&_cityNoticesPanel.visible&&_cityNoticesPanel!=_closingAuxiliaryPanel)?NSControlStateValueOn:NSControlStateValueOff;
    _cityUndoButton.enabled=_cityPlayback&&!waiting&&_originalMapSurface&&_originalMapSurface->canUndoConstruction();
    for(NSButton* b in @[_cityRoadButton,_cityRoadblockButton,_cityClearButton,
                         _cityGoalsButton,_cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton])
        b.needsDisplay=YES;
    if(_cityPausedBadge){
        NSString* badgeText=nil;
        if(_cityPlayback&&_cityPlayback->prepared()&&!waiting){
            const auto st=_cityPlayback->status().state;
            if(st!=game_lab::AppCityPlaybackState::Playing)
                badgeText=@"游戏已暂停 （按 P 键继续）";
            else if(_citySpeedControl&&_citySpeedControl.selectedSegment==1)
                badgeText=@"⏩ 2× (P 暂停)";
            else if(_citySpeedControl&&_citySpeedControl.selectedSegment>=2)
                badgeText=@"⏩ 4× (P 暂停)";
        }
        if(badgeText.length){
            _cityPausedBadge.stringValue=badgeText;
            _cityPausedBadge.hidden=NO;
            [self layoutCityPausedBadge];
        }else{
            _cityPausedBadge.hidden=YES;
        }
    }
    _cityPlayButton.hidden=YES;_cityPauseButton.hidden=YES;_cityStepButton.hidden=YES;
    _cityProceedButton.hidden=choice!=game_lab::AppCampaignChoice::Proceed;
    const bool complete=choice==game_lab::AppCampaignChoice::CampaignComplete;
    _cityEnterButton.hidden=choice!=game_lab::AppCampaignChoice::EnterCity&&choice!=game_lab::AppCampaignChoice::Bankruptcy&&!complete;
    _cityEnterButton.title=complete?@"返回主菜单":choice==game_lab::AppCampaignChoice::Bankruptcy?@"打开先前存档":@"进入下一座城市";
    if(waiting)text=[NSString stringWithFormat:@"%@%@",
        complete?@"战役完成":choice==game_lab::AppCampaignChoice::Proceed?@"已达成胜利目标":choice==game_lab::AppCampaignChoice::Bankruptcy?@"任务失败：城市连续负债 36 个月；可打开先前存档重试":@"关卡已结算，请进入下一城",
        message.length?[NSString stringWithFormat:@" · %@",message]:@""];
    if(choice!=_cityLastOutcomeChoice){
        _cityLastOutcomeChoice=choice;
        if(!waiting){
            _cityOutcomeBanner.hidden=YES;
        }else if(_originalMapView){
            if(!_cityOutcomeBanner){
                _cityOutcomeBanner=[[OriginalOutcomeBannerView alloc] initWithFrame:NSMakeRect(0,8,798,720)];
                __weak EmperorAppDelegate* weakOutcomeSelf=self;
                _cityOutcomeBanner.onPrimaryAction=^{
                    EmperorAppDelegate* owner=weakOutcomeSelf;
                    if(!owner)return;
                    const auto c=[owner pendingCityChoice];
                    if(c==game_lab::AppCampaignChoice::Proceed)[owner onCityProceed:nil];
                    else [owner onCityEnter:nil];
                };
                _cityOutcomeBanner.onInspectCity=^{
                    EmperorAppDelegate* owner=weakOutcomeSelf;
                    if(owner&&owner->_cityOutcomeBanner)owner->_cityOutcomeBanner.hidden=YES;
                };
                [_originalMapView addSubview:_cityOutcomeBanner];
            }
            const BOOL isFail=choice==game_lab::AppCampaignChoice::Bankruptcy;
            NSString* outcomeTitle=complete?@"战役完成"
                :isFail?@"城市破产"
                :choice==game_lab::AppCampaignChoice::Proceed?@"使命达成"
                :@"关卡已结算";
            NSString* primaryTitle=complete?@"返回主菜单"
                :isFail?@"读取存档"
                :choice==game_lab::AppCampaignChoice::Proceed?_cityProceedButton.title
                :@"进入下一座城市";
            NSString* summary=[NSString stringWithFormat:@"%@  ·  %@  ·  %@",
                _cityHUDDate.stringValue?:@"日期 —",
                _cityHUDPopulation.stringValue?:@"人口 —",
                _cityHUDTreasury.stringValue?:@"国库 —"];
            NSImage* header=nil;
            if(_media){
                const auto art=_media->jpeg(isFail?"DATA/China_Defeat.jpg":"DATA/China_Victory.jpg");
                if(art.valid())header=imageFromPixels(art.width,art.height,art.pixelsBGRA);
            }
            if(!header&&!isFail)header=loadSelfAuthoredImage(@"VictoryBanner.jpg");
            [_cityOutcomeBanner configureTitle:outcomeTitle summary:summary header:header primaryTitle:primaryTitle primaryIsFail:isFail];
            _cityOutcomeBanner.hidden=NO;
            if(_cityOutcomeBanner.window)[_cityOutcomeBanner.window makeFirstResponder:_cityOutcomeBanner];
        }
    }
    [self postCityToast:text];
    _cityNoticesButton.enabled=!waiting&&[self cityPlaybackSourceSelected];
    _cityGoalsButton.enabled=[self cityPlaybackSourceSelected]||[self selectedCampaignMission];
    _cityNoticesButton.title=_cityNoticesButton.faceArt?@"":@"消息";
    _cityNoticesButton.toolTip=@"城市消息与年贡";
    if(_cityOverlayMode>0)[self refreshCityOverlay];
    [self updateOriginalCityHUD];
    [self refreshCityRecentMessages];
    [self layoutOriginalCityUI];
}
- (void)onOriginalBuildingLocate:(id)sender {
    (void)sender;
    if(!_originalSaveBuildings||_originalSaveBuildings->footprints.empty()){_originalSelectedSlot.reset();_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage="没有已验证建筑记录；旧人工候选已清除。";[self onOriginalMapPlaneChanged:nil];return;}
    const auto slot=game_lab::parseOriginalCandidateSlot(_originalBuildingSlot.stringValue.UTF8String);
    auto found=std::find_if(_originalSaveBuildings->footprints.begin(),_originalSaveBuildings->footprints.end(),[&](const auto& f){return slot&&f.slot==*slot;});
    if(!slot||found==_originalSaveBuildings->footprints.end()){_originalSelectedSlot.reset();_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage="建筑槽不在当前已验证占地记录中；旧人工候选已清除。";[self onOriginalMapPlaneChanged:nil];return;}
    if(!_originalSelectedSlot||*_originalSelectedSlot!=*slot){_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage.clear();}_originalSelectedSlot=*slot;
    const auto& f=*found;
    [_originalMapBitPicker selectItemAtIndex:0];_originalMapSpatial.state=NSControlStateValueOn;
    _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%.2f",double(f.x)+(double(game_lab::originalFootprintWidth(f))-1)/2];
    _originalMapCameraY.stringValue=[NSString stringWithFormat:@"%.2f",double(f.y)+(double(game_lab::originalFootprintHeight(f))-1)/2];
    [self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalManualClear:(id)sender {
    (void)sender;_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage="人工候选已清除；confirmed 0。";[self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalManualAdopt:(id)sender {
    (void)sender;_originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;
    [self onOriginalBuildingLocate:nil];
    if(!_originalSaveBuildings||!_originalSelectedSlot||!_spriteExplicitSelection||!_spriteStaticIndex||!_spriteStaticPixels.valid()||!_spriteSequence.frames.empty()){
        _originalManualMessage="先定位已验证的建筑表槽，并在 SG3 页显式选择有效静态图像；旧候选已清除。";[self onOriginalMapPlaneChanged:nil];return;
    }
    auto target=std::find_if(_originalSaveBuildings->footprints.begin(),_originalSaveBuildings->footprints.end(),[&](const auto& f){return f.slot==*_originalSelectedSlot;});
    const NSInteger package=_spritePackagePopup.indexOfSelectedItem;if(target==_originalSaveBuildings->footprints.end()||package<0||size_t(package)>=_sg3Packages.size())return;
    game_lab::OriginalBuildingCandidate c;c.source=_originalSourceRelative;c.sourceRevision=_originalSaveRevision;c.target=*target;c.archive=_sg3Packages[size_t(package)];c.physicalId=uint32_t(*_spriteStaticIndex+1);c.pixels=_spriteStaticPixels;c.imageRevision=game_lab::originalCandidateImageRevision(c.pixels);
    if(!game_lab::validOriginalCandidate(c)){_originalManualMessage="图素候选超出画布预算或像素校验失败，未显示旧候选。";[self onOriginalMapPlaneChanged:nil];return;}
    _originalManualCandidate=std::move(c);_originalManualVisible.state=NSControlStateValueOn;_originalManualMessage="人工候选 · 锚点未验 · confirmed 0。图像底边中心对齐占地中心仅为预览约定。";[self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalManualSave:(id)sender {
    (void)sender;if(!_originalManualCandidate)return;NSDictionary* object=game_lab::encodeOriginalCandidate(*_originalManualCandidate);if(!object)return;
    NSSavePanel* panel=[NSSavePanel savePanel];panel.nameFieldStringValue=@"building-candidate.json";panel.message=@"仅保存人工候选引用与校验信息，不保存像素；须在 GameData 和 Git 目录之外。";
    if([panel runModal]!=NSModalResponseOK)return;const char* path=panel.URL.fileSystemRepresentation;
    if(!path||!game_lab::originalCandidateConfigPath(path,_candidateDirectory.fileSystemRepresentation)){_originalManualMessage="候选配置路径被拒绝：须为本地 JSON，位于 GameData 和 Git 目录之外。";[self onOriginalMapPlaneChanged:nil];return;}
    NSData* data=[NSJSONSerialization dataWithJSONObject:object options:NSJSONWritingPrettyPrinted error:nil];
    const bool saved=data&&data.length<=16384&&[data writeToURL:panel.URL options:NSDataWritingAtomic error:nil];_originalManualMessage=saved?"已本地保存人工候选配置；无像素、无 confirmed 绑定。":"候选配置保存失败。";[self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalManualLoad:(id)sender {
    (void)sender;if(!_originalSaveBuildings||_originalSaveBuildings->footprints.empty()){_originalMapInfo.stringValue=@"先选择含已验证建筑记录的 SAV，再载入本地人工候选。";return;}
    NSOpenPanel* panel=[NSOpenPanel openPanel];panel.canChooseFiles=YES;panel.canChooseDirectories=NO;panel.allowsMultipleSelection=NO;panel.message=@"选择本地人工候选 JSON；重新校验当前 SAV 和原图像，不载入像素文件。";
    if([panel runModal]!=NSModalResponseOK)return;
    _originalManualCandidate.reset();_originalManualVisible.state=NSControlStateValueOff;_originalManualMessage="配置不兼容、来源/记录/像素已变化或资源缺失；旧人工候选已清除。";
    const char* path=panel.URL.fileSystemRepresentation;
    if(!path||!game_lab::originalCandidateConfigPath(path,_candidateDirectory.fileSystemRepresentation)){[self onOriginalMapPlaneChanged:nil];return;}
    auto input=game_lab::readOriginalCandidateFile(path);if(!input){[self onOriginalMapPlaneChanged:nil];return;}
    NSData* data=[NSData dataWithBytes:input->data() length:input->size()];
    auto c=game_lab::decodeOriginalCandidate([NSJSONSerialization JSONObjectWithData:data options:0 error:nil]);
    if(!c||c->source!=_originalSourceRelative||c->sourceRevision!=_originalSaveRevision){[self onOriginalMapPlaneChanged:nil];return;}
    auto target=std::find_if(_originalSaveBuildings->footprints.begin(),_originalSaveBuildings->footprints.end(),[&](const auto& f){return game_lab::sameOriginalCandidateTarget(f,c->target);});
    if(target==_originalSaveBuildings->footprints.end()){[self onOriginalMapPlaneChanged:nil];return;}
    auto archive=_media->sg3(c->archive);if(!c->physicalId||c->physicalId>archive.sprites.size()){[self onOriginalMapPlaneChanged:nil];return;}
    auto companion=std::filesystem::path(c->archive);companion.replace_extension(".555");auto decoded=_media->sprite(archive,c->physicalId-1,companion.generic_string());c->pixels=std::move(decoded.image);
    if(!game_lab::validOriginalCandidate(*c)){[self onOriginalMapPlaneChanged:nil];return;}
    _originalBuildingSlot.stringValue=[NSString stringWithFormat:@"%zu",c->target.slot];[self onOriginalBuildingLocate:nil];
    _originalManualCandidate=std::move(*c);_originalManualVisible.state=NSControlStateValueOn;_originalManualMessage="已本地载入并复核人工候选；锚点未验，confirmed 0。";[self onOriginalMapPlaneChanged:nil];
}
- (void)onOriginalSaveCellChanged:(id)sender {
    (void)sender;
    _originalMapUnknowns.string=@"SAV 查格不可用；没有沿用旧来源的原值。";
    if(!_originalSaveLayers||!_originalMapResult.terrain.valid())return;
    long long x=0,y=0;
    NSScanner* sx=[NSScanner scannerWithString:_originalSaveCellX.stringValue];
    NSScanner* sy=[NSScanner scannerWithString:_originalSaveCellY.stringValue];
    if(![sx scanLongLong:&x]||!sx.isAtEnd||![sy scanLongLong:&y]||!sy.isAtEnd){_originalMapUnknowns.string=@"SAV 坐标须为范围内的整数；未显示旧原值。";return;}
    const auto cell=game_lab::originalSaveCell(_originalMapResult.terrain,*_originalSaveLayers,x,y);
    if(!cell){_originalMapUnknowns.string=@"SAV 坐标越界或活动框未验证；未显示旧原值。";return;}
    const std::string text=std::string(_originalMapPicker.titleOfSelectedItem.UTF8String)+"；活动坐标("+std::to_string(x)+","+std::to_string(y)+")\n"+game_lab::describeOriginalSaveCell(*cell);
    _originalMapUnknowns.string=[NSString stringWithUTF8String:text.c_str()];
}

- (void)setupCandidateView {
    _candidateView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _candidateView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    NSTextField* title = [NSTextField labelWithString:@"候选存档只读检查"];
    title.frame = NSMakeRect(20, _candidateView.bounds.size.height - 38, 900, 24);
    title.autoresizingMask = NSViewWidthSizable | NSViewMinYMargin;
    [_candidateView addSubview:title];
    NSButton* choose = [NSButton buttonWithTitle:@"选择候选文件" target:self action:@selector(onChooseCandidate:)];
    choose.frame = NSMakeRect(20, _candidateView.bounds.size.height - 80, 140, 30);
    choose.autoresizingMask = NSViewMinYMargin;
    [_candidateView addSubview:choose];
    _candidateRetry = [NSButton buttonWithTitle:@"重新检查候选" target:self action:@selector(onRetryCandidate:)];
    _candidateRetry.frame = NSMakeRect(170, _candidateView.bounds.size.height - 80, 140, 30);
    _candidateRetry.autoresizingMask = NSViewMinYMargin;
    [_candidateView addSubview:_candidateRetry];
    NSScrollView* scroll = [[NSScrollView alloc] initWithFrame:
        NSMakeRect(20, 20, _candidateView.bounds.size.width - 40, _candidateView.bounds.size.height - 120)];
    scroll.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    scroll.hasVerticalScroller = YES;
    _candidateReport = [[NSTextView alloc] initWithFrame:scroll.contentView.bounds];
    _candidateReport.editable = NO;
    _candidateReport.richText = NO;
    _candidateReport.font = [NSFont systemFontOfSize:14];
    _candidateReport.autoresizingMask = NSViewWidthSizable;
    _candidateReport.textContainer.widthTracksTextView = YES;
    scroll.documentView = _candidateReport;
    [_candidateView addSubview:scroll];
    [self refreshCandidateReport];
}
- (void)refreshCandidateReport {
    _candidateReport.string = [NSString stringWithUTF8String:game_lab::formatCandidateImport(_candidateImport).c_str()];
    _candidateRetry.enabled = !_candidateImport.selectedPath().empty() &&
        _candidateImport.result().state != game_lab::CandidateState::Selecting;
}
- (void)onChooseCandidate:(id)sender {
    (void)sender;
    _candidateImport.beginSelection();
    [self refreshCandidateReport];
    NSOpenPanel* panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    panel.allowsMultipleSelection = NO;
    panel.canCreateDirectories = NO;
    panel.resolvesAliases = NO;
    panel.directoryURL = _candidateDirectory;
    panel.message = @"只读检查候选文件；不会载入城市或写回存档。";
    panel.prompt = @"只读检查";
    if ([panel runModal] != NSModalResponseOK) _candidateImport.cancelSelection();
    else {
        const char* path = panel.URL.path.UTF8String;
        _candidateImport.inspectFile(path ? path : "");
    }
    [self refreshCandidateReport];
}
- (void)onRetryCandidate:(id)sender {
    (void)sender;
    _candidateImport.retry();
    [self refreshCandidateReport];
}

// ----------------------------------------------------
// Tab 5: Native Bink audio/video (external FFmpeg) and legacy MOV preview
// ----------------------------------------------------
- (void)setupMovieView {
    _movieView = [[NSView alloc] initWithFrame:_contentContainer.bounds];
    _movieView.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;

    NSTextField* title = [NSTextField labelWithString:@"影片音画预览"];
    title.frame = NSMakeRect(20, 670, 600, 30);
    title.font = [NSFont boldSystemFontOfSize:18];
    [_movieView addSubview:title];

    NSTextField* desc = [NSTextField labelWithString:@"Bink 视频使用本机已安装的 FFmpeg；支持播放、暂停和跳转，原生音频跟随底部静音与音量设置。"];
    desc.frame = NSMakeRect(20, 642, 600, 20);
    desc.font = [NSFont systemFontOfSize:12];
    desc.textColor = [NSColor colorWithCalibratedWhite:0.75 alpha:1.0];
    [_movieView addSubview:desc];

    NSTextField* pathLabel = [NSTextField labelWithString:@"相对影片路径:"];
    pathLabel.frame = NSMakeRect(20, 602, 110, 22);
    pathLabel.font = [NSFont systemFontOfSize:13 weight:NSFontWeightMedium];
    [_movieView addSubview:pathLabel];

    _moviePathField = [[NSTextField alloc] initWithFrame:NSMakeRect(135, 600, 360, 26)];
    _moviePathField.placeholderString = @"Binks/…/*.bik";
    _moviePathField.font = [NSFont systemFontOfSize:13];
    _moviePathField.autoresizingMask = NSViewWidthSizable;
    _moviePathField.accessibilityIdentifier = @"movie-path";
    [_movieView addSubview:_moviePathField];

    NSButton* loadBtn = [NSButton buttonWithTitle:@"加载首帧" target:self action:@selector(onLoadMoviePoster:)];
    loadBtn.frame = NSMakeRect(505, 598, 90, 30);
    loadBtn.bezelStyle = NSBezelStyleRounded;
    loadBtn.autoresizingMask = NSViewMinXMargin;
    [_movieView addSubview:loadBtn];

    NSButton* clearBtn = [NSButton buttonWithTitle:@"清空" target:self action:@selector(onClearMoviePoster:)];
    clearBtn.frame = NSMakeRect(600, 598, 70, 30);
    clearBtn.bezelStyle = NSBezelStyleRounded;
    clearBtn.autoresizingMask = NSViewMinXMargin;
    [_movieView addSubview:clearBtn];

    // DATA1024 closes a playing Bink clip on Esc / Space / left-click and returns
    // to the previous screen; this button is the discoverable equivalent.
    _movieSkipButton = [NSButton buttonWithTitle:@"跳过并返回 (Esc)" target:self action:@selector(onMovieSkipAndReturn:)];
    _movieSkipButton.frame = NSMakeRect(780, 662, 200, 30);
    _movieSkipButton.bezelStyle = NSBezelStyleRounded;
    _movieSkipButton.autoresizingMask = NSViewMinXMargin;
    _movieSkipButton.accessibilityIdentifier = @"movie-skip-return";
    [_movieView addSubview:_movieSkipButton];

    _moviePlayButton = [NSButton buttonWithTitle:@"播放" target:self action:@selector(onMoviePlay:)];
    _moviePlayButton.frame = NSMakeRect(20, 558, 75, 30);
    _moviePlayButton.bezelStyle = NSBezelStyleRounded;
    _moviePlayButton.accessibilityIdentifier = @"movie-play";
    [_movieView addSubview:_moviePlayButton];

    _moviePauseButton = [NSButton buttonWithTitle:@"暂停" target:self action:@selector(onMoviePause:)];
    _moviePauseButton.frame = NSMakeRect(100, 558, 75, 30);
    _moviePauseButton.bezelStyle = NSBezelStyleRounded;
    _moviePauseButton.accessibilityIdentifier = @"movie-pause";
    [_movieView addSubview:_moviePauseButton];

    _movieStopButton = [NSButton buttonWithTitle:@"停止" target:self action:@selector(onMovieStop:)];
    _movieStopButton.frame = NSMakeRect(180, 558, 75, 30);
    _movieStopButton.bezelStyle = NSBezelStyleRounded;
    _movieStopButton.accessibilityIdentifier = @"movie-stop";
    [_movieView addSubview:_movieStopButton];

    _moviePositionLabel = [NSTextField labelWithString:@"尚未加载影片"];
    _moviePositionLabel.frame = NSMakeRect(265, 563, 140, 22);
    _moviePositionLabel.font = [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightRegular];
    _moviePositionLabel.accessibilityIdentifier = @"movie-position";
    [_movieView addSubview:_moviePositionLabel];

    _movieSeekSlider = [[AppMovieSeekSlider alloc] initWithFrame:NSMakeRect(410, 560, 260, 26)];
    _movieSeekSlider.minValue = 0;
    _movieSeekSlider.maxValue = 0;
    _movieSeekSlider.doubleValue = 0;
    _movieSeekSlider.continuous = NO;
    _movieSeekSlider.autoresizingMask = NSViewWidthSizable;
    _movieSeekSlider.target = self;
    _movieSeekSlider.action = @selector(onMovieSeek:);
    [_movieView addSubview:_movieSeekSlider];

    _movieStatusLabel = [NSTextField labelWithString:@"待机 · 点击加载首帧或播放开始音画预览"];
    _movieStatusLabel.frame = NSMakeRect(20, 526, 700, 22);
    _movieStatusLabel.font = [NSFont systemFontOfSize:12];
    _movieStatusLabel.textColor = [NSColor colorWithCalibratedWhite:0.8 alpha:1.0];
    _movieStatusLabel.autoresizingMask = NSViewWidthSizable;
    _movieStatusLabel.accessibilityIdentifier = @"movie-status";
    [_movieView addSubview:_movieStatusLabel];

    _movieImageView = [[MovieSkipImageView alloc] initWithFrame:NSMakeRect(20, 20, _movieView.bounds.size.width - 40, std::max<CGFloat>(288, _movieView.bounds.size.height - 232))];
    _movieImageView.imageScaling = NSImageScaleProportionallyUpOrDown;
    _movieImageView.imageAlignment = NSImageAlignCenter;
    _movieImageView.wantsLayer = YES;
    _movieImageView.layer.borderColor = [NSColor grayColor].CGColor;
    _movieImageView.layer.borderWidth = 1;
    __weak EmperorAppDelegate* weakMovieSelf=self;
    ((MovieSkipImageView*)_movieImageView).onSkip=^{
        EmperorAppDelegate* owner=weakMovieSelf;if(owner)[owner skipMovieAndReturn];
    };
    [_movieView addSubview:_movieImageView];

    // Keep the fixed movie controls below navigation when the window is fitted to a shorter screen;
    // let the video canvas expand/shrink proportionally with the window.
    for (NSView* control in _movieView.subviews) {
        if (control == _movieImageView) {
            control.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
            continue;
        }
        NSRect rect = control.frame;
        rect.origin.y += _movieView.bounds.size.height - 720;
        control.frame = rect;
        control.autoresizingMask |= NSViewMinYMargin;
    }

    _moviePresenter = std::make_unique<ViewImagePresenter>(_movieImageView);
    [self updateMovieControls];
}

- (void)updateMovieControls {
    // ResourceRoot resolution is cached on this owner context; never wait on a
    // decoding worker before a stop/seek request can cancel its metadata load.
    const BOOL hasSession = (_movieSession && !_movieSession->resolvedPath().empty());
    media_demo::State state = _movieSession ? _movieSession->lastSnapshot().state : media_demo::State::Ready;
    const BOOL canPlay = hasSession && state != media_demo::State::Playing && !_moviePending;
    const BOOL canPause = hasSession && state == media_demo::State::Playing && !_moviePending;
    const BOOL canStop = hasSession && (state != media_demo::State::Ready || _moviePending);
    const BOOL canSeek = hasSession && !_moviePending;

    _moviePlayButton.enabled = !_movieTerminating && (canPlay || !hasSession); // Allow Play to open & play
    _moviePauseButton.enabled = !_movieTerminating && canPause;
    _movieStopButton.enabled = !_movieTerminating && canStop;
    _movieSeekSlider.enabled = !_movieTerminating && canSeek;
}

- (void)invalidateMovieTimer {
    if (_movieTimer) {
        [_movieTimer invalidate];
        _movieTimer = nil;
    }
}

- (void)updateMovieTimer {
    if (!_movieSession || _moviePending || _movieSession->lastSnapshot().state != media_demo::State::Playing) {
        [self invalidateMovieTimer];
        return;
    }
    if (_movieTimer) return;
    __weak EmperorAppDelegate* weakSelf = self;
    const auto& meta=_movieSession->lastSnapshot();
    const double frameRate=double(meta.fpsNumerator)/std::max(1u,meta.fpsDenominator);
    const double timerRate=std::max(30.0,std::min(120.0,frameRate*2));
    _movieTimer = [NSTimer timerWithTimeInterval:1.0 / timerRate repeats:YES block:^(NSTimer* timer) {
        (void)timer;
        EmperorAppDelegate* owner = weakSelf;
        if (owner && !owner->_movieTickQueued && !owner->_moviePending) {
            owner->_movieTickQueued = YES;
            [owner requestMovieAction:media_demo::Action::Tick frame:0];
        }
    }];
    [NSRunLoop.mainRunLoop addTimer:_movieTimer forMode:NSRunLoopCommonModes];
}

- (void)handleMovieDelivery:(const game_lab::MovieDelivery&)delivery tick:(BOOL)tick {
    if (tick) {
        _movieTickQueued = NO;
    } else if (_moviePending) {
        --_moviePending;
    }

    if (!delivery.accepted) {
        [self updateMovieControls];
        return;
    }

    const auto& snap = delivery.snapshot;
    if (!_movieSeekSlider.mouseTracking) {
        _movieSeekSlider.doubleValue = double(snap.frame);
    }
    _movieSeekSlider.maxValue=double(snap.videoFrames?snap.videoFrames-1:0);
    _moviePositionLabel.stringValue = [NSString stringWithFormat:@"%.2f / %.2f 秒",snap.positionSeconds,snap.durationSeconds];
    _movieStatusLabel.stringValue = [NSString stringWithUTF8String:game_lab::formatMovieStatus(delivery).c_str()];
    [self updateMovieControls];
    [self updateMovieTimer];
}

- (void)requestMovieAction:(media_demo::Action)action frame:(uint64_t)frame {
    if (_movieTerminating) return;
    const BOOL tick = (action == media_demo::Action::Tick);
    if (!tick) {
        // A completed user command means media is responsive again: a later
        // quit must negotiate instead of inheriting an old refusal.
        _movieQuitRejected = NO;
        _moviePending = 1;
        _movieTickQueued = NO;
        [self invalidateMovieTimer];
        [self updateMovieControls];
    }
    __weak EmperorAppDelegate* weakSelf = self;
    _movieSession->request(action, frame, [weakSelf, tick](const game_lab::MovieDelivery& delivery) {
        EmperorAppDelegate* owner = weakSelf;
        if (owner) {
            [owner handleMovieDelivery:delivery tick:tick];
        }
    }, _moviePresenter.get());
}

- (NSString*)discoveredIntroBinkRelativePath {
    if(!_media||!_resourceRoot.configured())return nil;
    namespace fs=std::filesystem;
    const fs::path root(_resourceRoot.configuredDirectory());
    std::error_code scanError;
    fs::path binks;
    {
        // Some installs use a differently-cased directory name; match Binks
        // case-insensitively but never search outside the configured root.
        fs::directory_iterator it(root,scanError),end;
        for(;!scanError&&it!=end;it.increment(scanError)){
            std::error_code typeError;
            if(!it->is_directory(typeError)||typeError)continue;
            std::string lower=it->path().filename().string();
            std::transform(lower.begin(),lower.end(),lower.begin(),
                [](unsigned char c){return char(std::tolower(c));});
            if(lower=="binks"){binks=it->path();break;}
        }
    }
    if(scanError||binks.empty())return nil;
    struct IntroCandidate {int priority;std::string relative;};
    std::vector<IntroCandidate> candidates;
    const auto addDirectory=[&](const fs::path& directory,int depth){
        std::error_code listError;
        fs::directory_iterator it(directory,listError),end;
        for(;!listError&&it!=end;it.increment(listError)){
            std::error_code typeError;
            if(!it->is_regular_file(typeError)||typeError)continue;
            std::string lower=it->path().filename().string();
            std::transform(lower.begin(),lower.end(),lower.begin(),
                [](unsigned char c){return char(std::tolower(c));});
            const std::string suffix=".bik";
            if(lower.size()<suffix.size()||
               lower.compare(lower.size()-suffix.size(),suffix.size(),suffix)!=0)continue;
            std::error_code relativeError;
            const std::string relative=fs::relative(it->path(),root,relativeError).generic_string();
            if(relativeError||relative.empty()||_media->resourcePath(relative).empty())continue;
            const bool intro=lower=="emperor_intro_hiq.bik";
            candidates.push_back({intro?0:depth+1,relative});
        }
    };
    addDirectory(binks,0);
    // Include exactly one subdirectory level, as some installs place the intro
    // under e.g. Binks/新建文件夹/emperor_intro_hiq.bik.
    std::vector<fs::path> subdirectories;
    {
        std::error_code listError;
        fs::directory_iterator it(binks,listError),end;
        for(;!listError&&it!=end;it.increment(listError)){
            std::error_code typeError;
            if(!it->is_directory(typeError)||typeError)continue;
            std::error_code symlinkError;
            if(it->is_symlink(symlinkError)&&!symlinkError)continue;
            subdirectories.push_back(it->path());
        }
    }
    std::sort(subdirectories.begin(),subdirectories.end(),[](const fs::path& a,const fs::path& b){
        return a.generic_string()<b.generic_string();
    });
    for(const fs::path& directory:subdirectories)addDirectory(directory,1);
    if(candidates.empty())return nil;
    std::sort(candidates.begin(),candidates.end(),[](const IntroCandidate& a,const IntroCandidate& b){
        if(a.priority!=b.priority)return a.priority<b.priority;
        return a.relative<b.relative;
    });
    return [NSString stringWithUTF8String:candidates.front().relative.c_str()];
}
- (BOOL)triggerStartupIntroBinkIfAvailable {
    NSString* bink=[self discoveredIntroBinkRelativePath];
    if(!bink.length)return NO;
    // Startup intro always returns to Main Menu. The .bik is opened on Tab 5
    // and starts playing; Esc / Space / left-click / the skip button stop it and
    // restore Tab 0 through skipMovieAndReturn.
    _movieReturnTab=0;
    [self showTab:5];
    [_window makeKeyAndOrderFront:nil];
    _moviePathField.stringValue=bink;
    _movieStatusLabel.stringValue=[NSString stringWithFormat:@"已发现片头动画：%@",bink];
    [self onMoviePlay:nil];
    return YES;
}
- (void)onPlayIntroBink:(id)sender {
    (void)sender;
    NSString* bink=[self discoveredIntroBinkRelativePath];
    // DATA1024 returns to the screen the clip was launched from.
    const NSInteger current=_navBar.selectedSegment;
    _movieReturnTab=(current>=0&&current<=7&&current!=5)?current:0;
    [self showTab:5];
    [_window makeKeyAndOrderFront:nil];
    if(!bink.length){
        _movieStatusLabel.stringValue=@"未找到片头动画：Binks/ 下没有 .bik 文件（可在上方输入相对路径后加载）";
        return;
    }
    _moviePathField.stringValue=bink;
    _movieStatusLabel.stringValue=[NSString stringWithFormat:@"已发现片头动画：%@",bink];
    [self onMoviePlay:nil];
}
- (void)skipMovieAndReturn {
    [self invalidateMovieTimer];
    _movieTickQueued=NO;
    if(_movieSession)[self requestMovieAction:media_demo::Action::Stop frame:0];
    const NSInteger target=(_movieReturnTab>=0&&_movieReturnTab<=7&&_movieReturnTab!=5)?_movieReturnTab:0;
    [self showTab:target];
    [_window makeKeyAndOrderFront:nil];
}
- (void)onMovieSkipAndReturn:(id)sender {
    (void)sender;
    [self skipMovieAndReturn];
}
- (void)onMoviePlay:(id)sender {
    if (_movieTerminating) return;
    _movieQuitRejected = NO;
    (void)sender;
    NSString* pathStr = [_moviePathField stringValue];
    const std::string rel = pathStr.UTF8String ? pathStr.UTF8String : "";
    if (!_movieSession) _movieSession = _media->createMovieSession();
    if (_media && _media->musicPlaying()) {
        _resumeMusicAfterMovie = YES;
        _media->toggleMusic();
        [self refreshAudioStatus];
    }
    if (_movieSession->currentRelativePath() != rel || _movieSession->resolvedPath().empty() || !_movieSession->hasActiveController()) {
        [self invalidateMovieTimer];
        _movieTickQueued = NO;
        _moviePending = 1;
        _movieStatusLabel.stringValue = @"正在读取影片…";
        __weak EmperorAppDelegate* weakSelf = self;
        _movieSession->openAndPlay(rel, [weakSelf](const game_lab::MovieDelivery& delivery) {
            EmperorAppDelegate* owner = weakSelf;
            if (owner) [owner handleMovieDelivery:delivery tick:NO];
        }, _moviePresenter.get());
        [self updateMovieControls];
        return;
    }
    [self requestMovieAction:media_demo::Action::Play frame:0];
}

- (void)onMoviePause:(id)sender {
    if (_movieTerminating) return;
    (void)sender;
    if (!_movieSession) return;
    [self requestMovieAction:media_demo::Action::Pause frame:0];
}

- (void)onMovieStop:(id)sender {
    if (_movieTerminating) return;
    (void)sender;
    [self invalidateMovieTimer];
    if (!_movieSession) return;
    [self requestMovieAction:media_demo::Action::Stop frame:0];
}

- (void)onMovieSeek:(AppMovieSeekSlider*)sender {
    if (_movieTerminating) return;
    if (!_movieSession) return;
    const uint64_t targetFrame = static_cast<uint64_t>(std::max(0.0, sender.doubleValue));
    [self requestMovieAction:media_demo::Action::Seek frame:targetFrame];
}

- (void)onLoadMoviePoster:(id)sender {
    if (_movieTerminating) return;
    _movieQuitRejected = NO;
    (void)sender;
    [self invalidateMovieTimer];
    if (!_movieSession) _movieSession = _media->createMovieSession();
    _movieTickQueued = NO;
    _moviePending = 1;
    NSString* pathStr = [_moviePathField stringValue];
    _movieStatusLabel.stringValue = @"正在读取首帧…";
    __weak EmperorAppDelegate* weakSelf = self;
    _movieSession->requestPoster(pathStr.UTF8String ? pathStr.UTF8String : "", [weakSelf](const game_lab::MovieDelivery& delivery) {
        EmperorAppDelegate* owner = weakSelf;
        if (owner) [owner handleMovieDelivery:delivery tick:NO];
    }, _moviePresenter.get());
    [self updateMovieControls];
}

- (void)onClearMoviePoster:(id)sender {
    if (_movieTerminating) return;
    _movieQuitRejected = NO;
    (void)sender;
    [self invalidateMovieTimer];
    _movieTickQueued = NO;
    _moviePending = _movieSession ? 1 : 0;
    if (_moviePresenter) _moviePresenter->clear();
    _moviePositionLabel.stringValue = @"尚未加载影片";
    _movieSeekSlider.doubleValue = 0;
    _movieStatusLabel.stringValue = @"正在清空…";
    if (_movieSession) {
        __weak EmperorAppDelegate* weakSelf = self;
        _movieSession->closeAsync([weakSelf](bool zero, const std::string& error) {
            EmperorAppDelegate* owner = weakSelf;
            if (!owner) return;
            owner->_moviePending = 0;
            owner->_movieStatusLabel.stringValue = zero && error.empty() ? @"画面已清空" :
                [NSString stringWithUTF8String:("关闭失败：" + error).c_str()];
            [owner updateMovieControls];
        });
    } else _movieStatusLabel.stringValue = @"画面已清空";
    [self updateMovieControls];
}

// ----------------------------------------------------
// Tab Switching
// ----------------------------------------------------
- (void)onTabChanged:(NSSegmentedControl*)sender {
    [self showTab:sender.selectedSegment];
}

- (void)showTab:(NSInteger)idx {
    if(idx!=7){
        [_cityPlayerGoals removeFromSuperview];
        [self dismissAuxiliaryCityPanelsExcept:nil];
        if(_cityGoalsPanel&&_cityGoalsPanel.visible)[_cityGoalsPanel orderOut:nil];
        if(_cityDevPanel&&_cityDevPanel.visible)[_cityDevPanel orderOut:nil];
    }
    if(idx!=2){[self stopSpriteSequence];[self renderSpriteSequence];}
    if(idx!=5){
        [self invalidateMovieTimer];
        _movieTickQueued=NO;
        if(_movieSession&&_movieSession->lastSnapshot().state==media_demo::State::Playing){
            [self requestMovieAction:media_demo::Action::Pause frame:0];
        }
        if(_resumeMusicAfterMovie&&_media&&!_media->muted()&&!_media->musicPlaying()){
            _resumeMusicAfterMovie=NO;
            _media->toggleMusic();
            [self refreshAudioStatus];
        }
    }
    [_navBar setSelectedSegment:idx];
    // Data-browser controls stay in the explicit Development surface. The home
    // and native city keep their normal save/continue/quit lifecycle unchanged.
    // Tab 7 (original city) reclaims the full window height like Tab 0.
    _navBar.hidden=idx==0||idx==7;_browserAudioBar.hidden=idx==0||idx==7;
    // Detach first: resizing the container while a tab is still attached would
    // autoresize that hidden tab, so returning to it would overlap the nav bar.
    for (NSView* sub in [_contentContainer.subviews copy]) {
        [sub removeFromSuperview];
    }
    const NSRect bounds=_window.contentView.bounds;
    _contentContainer.frame=(idx==0||idx==7)?bounds:NSMakeRect(0,48,bounds.size.width,MAX(1.,bounds.size.height-100.));
    NSView* target=nil;
    switch (idx) {
        case 0: target=_mainMenuView; break;
        case 1: target=_mapView; break;
        case 2: target=_spriteView; break;
        case 3: target=_musicView; break;
        case 4: target=_textView; break;
        case 5: target=_movieView; break;
        case 6: target=_candidateView; break;
        case 7: target=_originalMapView; break;
    }
    if(target){
        target.frame=_contentContainer.bounds;
        [_contentContainer addSubview:target];
    }
    if(idx==7)[self layoutOriginalCityUI];
    if(idx==5&&_movieImageView)[_window makeFirstResponder:_movieImageView];
    if(idx==7)[self restoreCityMapFocusIfActive];
    [self updateCityEdgeScrollTimer];
    [self applyRecommendedSoundtrackForCurrentContextIfPlaying];
}
- (void)windowDidResize:(NSNotification*)notification {
    if(notification.object!=_window)return;
    if(_campaignBrowserPanel.visible)[_campaignBrowserPanel fitParent];
    if(_navBar.selectedSegment!=7||!_originalMapView)return;
    [self layoutOriginalCityUI];
    NSPanel* panels[]={_cityAdvisorsPanel,_cityEmpirePanel,
        _cityIndustry?_cityIndustry.reportPanel:nil,
        _cityGovernment?_cityGovernment.report:nil,
        _cityNoticesPanel,_cityGoalsPanel};
    for(NSPanel* panel:panels)
        if(panel&&panel.visible)[self centerCityPanel:panel overMapViewport:YES];
    if(!_window.inLiveResize)[_cityViewportResizeTimer fire];
}
- (void)windowDidEndLiveResize:(NSNotification*)notification {
    if(notification.object==_window&&_navBar.selectedSegment==7)[_cityViewportResizeTimer fire];
}

// ----------------------------------------------------
// NSTableView DataSource & Delegate
// ----------------------------------------------------
- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView {
    if (tableView == _mapTableView) return _mapFiles.count;
    if (tableView == _musicTableView) return _musicTracks.count;
    if (tableView == _textTableView) return _filteredTexts.count;
    return 0;
}

- (NSView *)tableView:(NSTableView *)tableView viewForTableColumn:(NSTableColumn *)tableColumn row:(NSInteger)row {
    (void)tableColumn;
    NSTextField* cell = [tableView makeViewWithIdentifier:@"Cell" owner:self];
    if (!cell) {
        cell = [NSTextField labelWithString:@""];
        cell.identifier = @"Cell";
    }
    if (tableView == _mapTableView) {
        cell.stringValue = [NSString stringWithFormat:@"🏯 %@", _mapFiles[row]];
    } else if (tableView == _musicTableView) {
        cell.stringValue = [NSString stringWithFormat:@"🎵 %@", _musicTracks[row]];
    } else if (tableView == _textTableView) {
        cell.stringValue = [NSString stringWithFormat:@"%4ld: %@", (long)row + 1, _filteredTexts[row]];
    }
    return cell;
}

- (void)tableViewSelectionDidChange:(NSNotification *)notification {
    NSTableView* tv = notification.object;
    NSInteger row = tv.selectedRow;
    if (row < 0) return;
    
    if (tv == _mapTableView) {
        [self loadAndRenderMap:_mapFiles[row]];
    } else if (tv == _musicTableView) {
        NSString* track = _musicTracks[row];
        [self playMusicTrack:[NSString stringWithFormat:@"Audio/Music/%@", track]];
    }
}

@end

int main(int argc, const char* argv[]) {
    @autoreleasepool {
        const char* environment = std::getenv("EMPEROR_GAMEDATA_ROOT");
        std::string defaultRoot = environment ? environment : "";
        if (defaultRoot.empty()) {
            NSString* resourceDir = NSBundle.mainBundle.resourcePath;
            if (resourceDir.length) {
                NSString* bundled = [resourceDir stringByAppendingPathComponent:@"GameData"];
                BOOL isDir = NO;
                if ([NSFileManager.defaultManager fileExistsAtPath:bundled isDirectory:&isDir] && isDir)
                    defaultRoot = bundled.UTF8String ? bundled.UTF8String : "";
            }
        }
        std::vector<std::string> arguments;
        for (int i = 1; i < argc; ++i) arguments.emplace_back(argv[i]);
        const auto plan = game_lab::prepareLaunch(arguments, defaultRoot, [] {
            NSApplication* app = [NSApplication sharedApplication];
            [app setActivationPolicy:NSApplicationActivationPolicyRegular];
            NSOpenPanel* chooser = [NSOpenPanel openPanel];
            chooser.canChooseFiles = NO;
            chooser.canChooseDirectories = YES;
            chooser.allowsMultipleSelection = NO;
            chooser.canCreateDirectories = NO;
            chooser.message = @"请选择包含 DATA、Audio 等子目录的媒体资源目录";
            chooser.prompt = @"选择";
            if ([chooser runModal] != NSModalResponseOK) return std::string{};
            const char* selected = chooser.URL.path.UTF8String;
            return selected ? std::string(selected) : std::string{};
        });
        if (plan.action == game_lab::LaunchAction::Help) {
            std::fprintf(stdout, "Usage: EmperorApp [--data-root /absolute/path/to/GameData]\n"
                                 "Supply original files via --data-root or EMPEROR_GAMEDATA_ROOT; otherwise choose a directory.\n"
                                 "Optional EMPEROR_ORIGINAL_EXE=/absolute/path/to/Emperor.exe enables the original Clear cursor.\n");
            return 0;
        }
        if (plan.action == game_lab::LaunchAction::ArgumentError) {
            std::fprintf(stderr, "Expected --data-root with an absolute resource directory.\n");
            return 2;
        }
        if (plan.action == game_lab::LaunchAction::RootError) {
            std::fprintf(stderr, "Set --data-root or EMPEROR_GAMEDATA_ROOT to a readable absolute directory.\n");
            return 2;
        }
        if (plan.action == game_lab::LaunchAction::Cancelled) return 0;
        NSApplication* app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        // Cmd+Q is delivered through this main-menu key equivalent. Neither the
        // window nor the movie view can supply it, and without it the delegate
        // is never asked to terminate.
        game_lab::installApplicationMainMenu(@"皇帝：龙之崛起", @selector(orderFrontEmperorAboutPanel:));
        EmperorAppDelegate* delegate = [[EmperorAppDelegate alloc] initWithResourceRoot:plan.root selfAuthored:plan.bundledSelfAuthored];
        app.delegate = delegate;
        [app run];
    }
    return 0;
}
