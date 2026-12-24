// SPDX-License-Identifier: MIT
#pragma once
#include "map_surface.hpp"
#include "../original_save.hpp"
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace game_lab {
// The App drives the combined figure/building timeline of an original SAV on
// the host clock. Every non-SAV input below is either read from the user's own
// files or sampled from the host clock; the user never types a value.
enum class AppCityPlaybackState { Ready, Playing, Paused, Refused };
struct AppCityPlaybackPreferences {
    int32_t speed = 80, personalSpeed = 80; // Emperor.inf 0x14 / 0x58
    bool soundEffects = true;               // Emperor.inf 0x0B
    // Existing block origin 10DE0C8 and annual caller byte 10DE164 give
    // file offset 0x9C. Absence is unknown; unsupported values stay intact.
    std::optional<uint8_t> annualDemandResponseMode;
};
// Reads the 0x32C-byte preference block loaded into 10DE0C8. An absent, short
// or unreadable file is reported instead of inventing a value.
bool readAppCityPlaybackPreferences(const ResourceRoot&, AppCityPlaybackPreferences&, std::string& error);
struct AppCityPlaybackStatus {
    AppCityPlaybackState state = AppCityPlaybackState::Ready;
    bool continuous = false;     // no automatic update target; Pause/Step/refusal stops admission
    bool experiment = false;      // headless mechanics tests only: Unresolved inputs supplied
    bool strictPremises = false;  // tests only: withhold normal-mode load hypotheses and refuse
    unsigned target = 0;          // requested admitted updates
    unsigned updates = 0;         // N, admitted updates so far
    unsigned long long refusedUpdate = 0;   // 1-based update that refused
    unsigned intervalMs = 0;      // admission cadence at personal speed
    unsigned long long frames = 0; // admitted frames drawn
    size_t decodeFailures = 0;    // accumulated over every rendered frame
    std::string refusal;          // exact named refusal, empty when none
    std::optional<std::pair<uint32_t,uint32_t>> calendar; // month, month part of the last admitted state
    std::string error;            // preparation failure, not a timeline refusal
    std::string premise;          // on-screen provenance label
};
// One explicitly premised combined timeline driven at the documented cadence.
// The saved snapshot stays the rendered default until play/step admits a frame.
class AppCityPlayback {
public:
    AppCityPlayback(AppMapSurface&, const OriginalSaveResult&, const std::vector<uint8_t>& decodedPayload,
        const AppCityPlaybackPreferences&, uint32_t crtSeed, uint32_t farmerMs, bool experiment, AppCitySessionState* session=nullptr, bool recordReplay=false,const OriginalWorldBoundSource* boundSource=nullptr, bool strictPremises=false);
    // VA0x855214 ten scheduler intervals indexed by (100-speed)/10; admission
    // requires interval+2 ms elapsed. False when the speed has no interval.
    static std::unique_ptr<AppCityPlayback> fromCampaignOpening(AppMapSurface&,const OriginalMapSource&,
        unsigned difficulty,const AppCityPlaybackPreferences&,uint32_t missionClock,AppCitySessionState&,std::string& error);
    static std::unique_ptr<AppCityPlayback> fromSavedCityContinuation(AppMapSurface&,const std::string& campaignRelativePath,
        unsigned targetMission,const std::string& sourceCheckpointPath,uint64_t hostNow,AppCitySessionState&,std::string& error);
    static bool admissionIntervalMs(int32_t speed, unsigned& out);
    int32_t speedPercent() const { return preferences_.speed; }
    bool setSpeedPercent(int32_t speed) {
        unsigned interval=0;
        if(!prepared_||speed<10||speed>100||speed%10||!admissionIntervalMs(speed,interval))return false;
        preferences_.speed=speed;
        intervalMs_=status_.intervalMs=interval;
        return true;
    }
    bool prepared() const { return prepared_; }
    const AppCityPlaybackStatus& status() const { return status_; }
    bool placeLaborersCamp(uint16_t x,uint16_t y) { return prepared_ && surface_.placeLaborersCamp(x,y); }
    bool placeMasonsGuild(uint16_t x,uint16_t y) { return prepared_ && surface_.placeMasonsGuild(x,y); }
    bool placeCeramistsGuild(uint16_t x,uint16_t y) { return prepared_ && surface_.placeCeramistsGuild(x,y); }
    bool placeWell(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWell(x,y); }
    bool placeRoadblock(uint16_t x,uint16_t y) { return prepared_ && surface_.placeRoadblock(x,y); }
    bool placeInspectorTower(uint16_t x,uint16_t y) { return prepared_ && surface_.placeInspectorTower(x,y); }
    bool placeWatchtower(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWatchtower(x,y); }
    bool placeAncestralShrine(uint16_t x,uint16_t y) { return prepared_ && surface_.placeAncestralShrine(x,y); }
    bool placeDaoistShrine(uint16_t x,uint16_t y) { return prepared_ && surface_.placeDaoistShrine(x,y); }
    bool placeConfucianAcademy(uint16_t x,uint16_t y) { return prepared_ && surface_.placeConfucianAcademy(x,y); }
    bool placeAdministrativeCity(uint16_t x,uint16_t y,unsigned orientation=0) { return prepared_ && surface_.placeAdministrativeCity(x,y,orientation); }
    bool placeTaxOffice(uint16_t x,uint16_t y) { return prepared_ && surface_.placeTaxOffice(x,y); }
    bool placeStoneworks(uint16_t x,uint16_t y) { return prepared_ && surface_.placeStoneworks(x,y); }
    bool placeLoggingShed(uint16_t x,uint16_t y) { return prepared_ && surface_.placeLoggingShed(x,y); }
    bool placeCarpentersGuild(uint16_t x,uint16_t y) { return prepared_ && surface_.placeCarpentersGuild(x,y); }
    std::optional<AppIronworksInspection> inspectAcademy(int x,int y) { return prepared_ ? surface_.inspectAcademy(x,y) : std::nullopt; }
    std::optional<AppIronworksInspection> inspectTaxOffice(int x,int y) { return prepared_ ? surface_.inspectTaxOffice(x,y) : std::nullopt; }
    std::optional<AppIronworksInspection> inspectIronworks(int x,int y) {
        return prepared_ ? surface_.inspectIronworks(x,y) : std::nullopt;
    }
    bool placeIronworks(uint16_t x,uint16_t y) { return prepared_ && surface_.placeIronworks(x,y); }
    bool placeKiln(uint16_t x,uint16_t y) { return prepared_ && surface_.placeKiln(x,y); }
    bool placeLacquerwareMaker(uint16_t x,uint16_t y) { return prepared_ && surface_.placeLacquerwareMaker(x,y); }
    bool placeWeaver(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWeaver(x,y); }
    bool placeClayPit(uint16_t x,uint16_t y) { return prepared_ && surface_.placeClayPit(x,y); }
    bool placeFishingQuay(uint16_t x,uint16_t y) { return prepared_ && surface_.placeFishingQuay(x,y); }
    bool placePotteryStall(uint16_t x,uint16_t y) { return prepared_ && surface_.placePotteryStall(x,y); }
    bool placeFoodStall(uint16_t x,uint16_t y) { return prepared_ && surface_.placeFoodStall(x,y); }
    bool placeLinenStall(uint16_t x,uint16_t y) { return prepared_ && surface_.placeLinenStall(x,y); }
    bool placeLacquerwareStall(uint16_t x,uint16_t y) { return prepared_ && surface_.placeLacquerwareStall(x,y); }
    bool placeSilkStall(uint16_t x,uint16_t y) { return prepared_ && surface_.placeSilkStall(x,y); }
    bool placeWaysidePavilion(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWaysidePavilion(x,y); }
    bool placePrivateGarden(uint16_t x,uint16_t y) { return prepared_ && surface_.placePrivateGarden(x,y); }
    bool placeHerbalist(uint16_t x,uint16_t y) { return prepared_ && surface_.placeHerbalist(x,y); }
    bool placeAcupuncturist(uint16_t x,uint16_t y) { return prepared_ && surface_.placeAcupuncturist(x,y); }
    bool placeMusicSchool(uint16_t x,uint16_t y) { return prepared_ && surface_.placeMusicSchool(x,y); }
    bool placeAcrobatSchool(uint16_t x,uint16_t y) { return prepared_ && surface_.placeAcrobatSchool(x,y); }
    bool placeSilkwormShed(uint16_t x,uint16_t y) { return prepared_ && surface_.placeSilkwormShed(x,y); }
    bool placeMulberry(uint16_t x,uint16_t y) { return prepared_ && surface_.placeMulberry(x,y); }
    bool placeHempFarm(uint16_t x,uint16_t y) { return prepared_ && surface_.placeHempFarm(x,y); }
    bool placeFoodFarm(uint16_t x,uint16_t y) { return prepared_ && surface_.placeFoodFarm(x,y); }
    bool placeMilletField(uint16_t x,uint16_t y) { return prepared_ && surface_.placeMilletField(x,y); }
    bool placeWheatField(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWheatField(x,y); }
    bool placeSoybeanField(uint16_t x,uint16_t y) { return prepared_ && surface_.placeSoybeanField(x,y); }
    bool placeHempField(uint16_t x,uint16_t y) { return prepared_ && surface_.placeHempField(x,y); }
    bool placeTradingQuay(uint16_t x,uint16_t y,unsigned partner,unsigned orientation=0) {
        return prepared_ && surface_.placeTradingQuay(x,y,partner,orientation);
    }
    bool placeTradingStation(uint16_t x,uint16_t y,unsigned partner) { return prepared_ && surface_.placeTradingStation(x,y,partner); }
    std::optional<int> tradeRequestPrice(unsigned partner) const { return prepared_ ? surface_.tradeRequestPrice(partner) : std::nullopt; }
    AppTradeRequestAvailability tradeRequestAvailability(unsigned partner) const{
        return prepared_?surface_.tradeRequestAvailability(partner):AppTradeRequestAvailability{};
    }
    std::optional<int> emissaryFee(unsigned partner) const { return prepared_ ? surface_.emissaryFee(partner) : std::nullopt; }
    std::optional<uint64_t> giftStockAvailable(unsigned resource) const { return prepared_ ? surface_.giftStockAvailable(resource) : std::nullopt; }
    std::vector<unsigned> giftQuantities(unsigned resource) const { return prepared_ ? surface_.giftQuantities(resource) : std::vector<unsigned>{}; }
    std::vector<unsigned> cashGiftQuantities() const { return prepared_ ? surface_.cashGiftQuantities() : std::vector<unsigned>{}; }
    bool sendCashGift(unsigned partner,unsigned quantity) { return prepared_ && surface_.sendCashGift(partner,quantity); }
    bool sendGoodsGift(unsigned partner,unsigned resource,unsigned quantity) { return prepared_ && surface_.sendGoodsGift(partner,resource,quantity); }
    bool requestTrade(unsigned partner) { return prepared_ && surface_.requestTrade(partner); }
    bool configureLacquerImport(uint16_t x,uint16_t y) { return prepared_ && surface_.configureLacquerImport(x,y); }
    bool configureStationTrade(uint16_t x,uint16_t y,unsigned resource,AppTradeDirection direction,unsigned limit=400,bool enabled=true) { return prepared_ && surface_.configureStationTrade(x,y,resource,direction,limit,enabled); }
    bool configureCityStorageIntake(uint16_t x,uint16_t y,unsigned resource,uint8_t mode,unsigned limit) {
        return prepared_&&surface_.configureCityStorageIntake(x,y,resource,mode,limit);
    }
    bool configureCityStorageIntake(uint16_t x,uint16_t y,const std::vector<AppStorageIntakeChange>& changes) {
        return prepared_&&surface_.configureCityStorageIntake(x,y,changes);
    }
    bool configureWarehousePolicy(uint16_t x,uint16_t y,unsigned resource,uint8_t mode,unsigned limit) { return prepared_ && surface_.configureWarehousePolicy(x,y,resource,mode,limit); }
    bool configureTradeImport(uint16_t x,uint16_t y,unsigned resource) { return prepared_ && surface_.configureTradeImport(x,y,resource); }
    bool placeWarehouse(uint16_t x,uint16_t y) { return prepared_ && surface_.placeWarehouse(x,y); }
    bool placeMill(uint16_t x,uint16_t y) { return prepared_ && surface_.placeMill(x,y); }
    bool placeMarket(uint16_t x,uint16_t y,unsigned orientation=0) { return prepared_ && surface_.placeMarket(x,y,orientation); }
    bool placeBuildingByType(uint16_t type,uint16_t x,uint16_t y,unsigned orientation=0);
    bool placeBronzewareStall(uint16_t x,uint16_t y) { return prepared_&&surface_.placeBronzewareStall(x,y); }
    bool placeTeaStall(uint16_t x,uint16_t y) { return prepared_&&surface_.placeTeaStall(x,y); }
    std::optional<std::array<int32_t,9>> laborPriorities() const { return prepared_ ? surface_.cityLaborPriorities() : std::nullopt; }
    std::optional<int32_t> adjustLaborPriority(unsigned category,int direction) {
        return prepared_ ? surface_.adjustCityLaborPriority(category,direction) : std::nullopt;
    }
    bool setCityStockpile(unsigned resource,bool hold){
        return prepared_&&surface_.setCityStockpile(resource,hold);
    }
    std::optional<int> marketFoodMinimum(size_t marketSlot) const {
        return prepared_ ? surface_.marketFoodMinimum(marketSlot) : std::nullopt;
    }
    std::optional<int> marketFoodDesired(size_t marketSlot) const {
        return prepared_ ? surface_.marketFoodDesired(marketSlot) : std::nullopt;
    }
    bool setMarketFoodBounds(size_t marketSlot,int minimum,int desired) {
        return prepared_ && surface_.setMarketFoodBounds(marketSlot,minimum,desired);
    }
    std::optional<bool> marketFoodBuying(size_t marketSlot) const {
        return prepared_ ? surface_.marketFoodBuying(marketSlot) : std::nullopt;
    }
    bool setMarketFoodBuying(size_t marketSlot,bool buying) {
        return prepared_ && surface_.setMarketFoodBuying(marketSlot,buying);
    }
    std::optional<AppBuildingWorkingInspection> inspectBuildingWorking(int x,int y) const {
        return prepared_ ? surface_.inspectCityBuildingWorking(x,y) : std::nullopt;
    }
    std::optional<bool> setBuildingWorking(int x,int y,bool working) {
        return prepared_ ? surface_.setCityBuildingWorking(x,y,working) : std::nullopt;
    }
    bool placeGrandMarket(uint16_t x,uint16_t y,unsigned orientation=0) { return prepared_ && surface_.placeGrandMarket(x,y,orientation); }
    std::optional<int32_t> adjustTaxRate(int direction) { return prepared_ ? surface_.adjustCityTaxRate(direction) : std::nullopt; }
    std::optional<int32_t> adjustWages(int direction) {
        return prepared_ ? surface_.adjustCityWages(direction) : std::nullopt;
    }
    bool focusDrawOnCell(int x,int y) {
        return prepared_ && !status_.experiment && !status_.strictPremises && surface_.focusCityDrawOnCell(x,y);
    }
    bool placeHouse(uint16_t x,uint16_t y) { return prepared_ && surface_.placeHouse(x,y); }
    bool placePalace(uint16_t x,uint16_t y) { return prepared_ && surface_.placePalace(x,y); }
    bool placeEliteHouse(uint16_t x,uint16_t y) { return prepared_ && surface_.placeEliteHouse(x,y); }
    bool placeRoad(uint16_t x,uint16_t y) { return prepared_ && surface_.placeRoad(x,y); }
    bool placeGarden(uint16_t x,uint16_t y) { return prepared_ && surface_.placeGarden(x,y); }
    bool clearTrees(uint16_t x,uint16_t y) { return prepared_ && surface_.clearTrees(x,y); }
    std::optional<std::pair<int,int>> lastEventLocation() const {return prepared_?lastEventLocation_:std::nullopt;}
    bool hasFireNotice() const {return pendingFireNotices_!=0;}
    size_t fireNoticeCount() const {return pendingFireNotices_;}
    bool acknowledgeFireNotice(){if(!pendingFireNotices_)return false;--pendingFireNotices_;return true;}
    const AppCityNotifications* notifications() const {return prepared_?surface_.cityNotifications():nullptr;}
    std::optional<AppCityTributeFinances> tributeFinances() const {return prepared_?surface_.cityTributeFinances():std::nullopt;}
    AppCityTributeResult respondNotification(AppCityTributeId id,AppCityTributeDecision decision) {
        return prepared_?surface_.respondCityNotification(id,decision):AppCityTributeResult::Stale;
    }
    bool replayCashGift(unsigned eventSlot,bool permit){return prepared_&&surface_.replayCityCashGift(eventSlot,permit);}
    bool proceedCampaignVictory(){return prepared_&&surface_.proceedCampaignVictory(!status_.strictPremises);}
    bool startNextCampaignCity(uint32_t missionClock){
        if(!prepared_||!surface_.startNextCampaignCity(missionClock,!status_.strictPremises))return false;
        pendingFireNotices_=0;lastEventLocation_.reset();
        if(session_)if(const auto session=surface_.cityPlaybackSession())*session_=*session;
        status_.calendar=surface_.cityPlaybackCalendar();
        return true;
    }
    // Normal App playback continues until paused, stepped or refused.
    // Value restore is distinct from an original-SAV load and resumes paused.
    bool restoreCheckpoint(const AppMapSurface::CityCheckpoint&,uint64_t sourceRevision);
    static std::unique_ptr<AppCityPlayback> fromWorldSnapshot(AppMapSurface&,const OriginalWorldSnapshot&,uint64_t hostNow,AppCitySessionState*,std::string&);
    // Version 2: the played process is policy.initial plus, when recorded, the
    // same load hypotheses a SAV load applies. Without them play is strict.
    static std::unique_ptr<AppCityPlayback> fromAppWorld(AppMapSurface&,const OriginalAppWorld&,uint64_t hostNow,AppCitySessionState*,std::string&);
    std::optional<OriginalWorldSnapshot> worldSnapshot(std::string& error)const{
        if(!prepared_){error="world_controller_not_prepared";return std::nullopt;}auto value=surface_.worldSnapshot(error);
        if(value){
            value->policy.preferences.speed=preferences_.speed;
            value->continuation.controller={status_.refusedUpdate,status_.decodeFailures,status_.refusal,status_.error,status_.premise};
        }
        return value;
    }
    std::optional<OriginalAppWorld> appWorld(std::string& error)const{
        if(!prepared_){error="world_controller_not_prepared";return std::nullopt;}auto value=surface_.appWorld(error);
        if(value){
            value->world.policy.preferences.speed=preferences_.speed;
            value->world.continuation.controller={status_.refusedUpdate,status_.decodeFailures,status_.refusal,status_.error,status_.premise};
            value->pendingFireNotices=pendingFireNotices_;
        }
        return value;
    }
    // Host clock reads of the last admitted update, in read order, so the same
    // update can be replayed with identical inputs.
    const std::vector<std::pair<uint8_t,uint32_t>>& lastFarmerClockReads() const { return lastFarmerClocks_; }
    const std::vector<uint32_t>& lastMarketClockReads() const { return lastMarketClocks_; }

    // Rebind the host owner only after preparing the complete App replacement.
    void bindSession(AppCitySessionState* session) noexcept {session_=session;}
    void play();
    // Explicit bounded requests remain available for mechanics checks.
    void play(unsigned additional);
    void pause();
    bool resumePausedRun(); // Keep the pre-dialog continuous flag and target.
    // Exactly one admitted update, never earlier than the cadence allows;
    // `nowMs` is monotonic milliseconds since App start.
    bool step(uint64_t nowMs, const std::vector<std::pair<uint8_t,uint32_t>>* farmerClocks = nullptr,
              const std::vector<uint32_t>* marketClocks = nullptr);
    // At most one admitted update, only when the host cadence elapsed.
    bool tick(uint64_t nowMs);
    OriginalBuildingSceneView render(const OriginalMapCamera&, int bit = -1);
    std::vector<OriginalSceneTimelineFrame> replayFrames() const { return surface_.cityPlaybackReplayFrames(); }
private:
    explicit AppCityPlayback(AppMapSurface& surface):surface_(surface){}
    static std::unique_ptr<AppCityPlayback> restored(AppMapSurface&,const OriginalWorldSnapshot&,uint64_t hostNow,AppCitySessionState*,std::string&,bool strict,const std::function<bool(std::string&)>& restore);
    uint32_t logicalNow(uint64_t now){if(!virtualClock_)return uint32_t(now);if(reanchor_){hostAnchor_=now;logicalAnchor_=lastAdmission_;reanchor_=false;}return logicalAnchor_+uint32_t(now-hostAnchor_);}
    bool virtualClock_=false,reanchor_=true;uint64_t hostAnchor_=0;uint32_t logicalAnchor_=0;
    bool advance(uint32_t nowMs, const std::vector<std::pair<uint8_t,uint32_t>>* farmerClocks = nullptr,
                 const std::vector<uint32_t>* marketClocks = nullptr);
    AppMapSurface& surface_;
    AppCityPlaybackPreferences preferences_;
    AppCitySessionState* session_=nullptr;
    AppCityPlaybackStatus status_;
    bool prepared_ = false;
    size_t pendingFireNotices_ = 0;
    std::optional<std::pair<int,int>> lastEventLocation_;
    uint32_t intervalMs_ = 0, lastAdmission_ = 0;
    std::vector<std::pair<uint8_t,uint32_t>> lastFarmerClocks_;
    std::vector<uint32_t> lastMarketClocks_;
};
}
