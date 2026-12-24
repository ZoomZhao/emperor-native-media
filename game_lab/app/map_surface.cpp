// SPDX-License-Identifier: MIT
#include "map_surface.hpp"
#include "../original_building_catalog.hpp"
#include "../original_static_base_slice.hpp"
#include "city_mission_construction.hpp"
#include "../original_pak.hpp"
#include "../original_campaign_cold_start.hpp"
#include "../original_campaign_source_binding.hpp"
#include "../original_player_building.hpp"
#include "../original_diplomacy_actions.hpp"
#include "../original_campaign_trade.hpp"
#include "../original_kernel_checkpoint.hpp"
#include "../original_world_checkpoint_codec.hpp"
#include "../original_world_checkpoint_io.hpp"
#include "../../file_io/include/city19_goal_archive.hpp"
#include <cctype>
#include <cmath>
#include <filesystem>
#include <limits>
#include <set>
#include <sstream>
#include <algorithm>

namespace game_lab {
bool cityReportShowsBuilding(CityBuildingFilter filter,unsigned type){
    switch(filter){
    case CityBuildingFilter::All:return true;
    case CityBuildingFilter::None:return false;
    case CityBuildingFilter::Water:return type==72||originalBuildingIsHouse(type);
    case CityBuildingFilter::Medicine:return type==207||type==208||originalBuildingIsHouse(type);
    case CityBuildingFilter::Hazard:return type==124||type==214;
    case CityBuildingFilter::Ancestors:return type==originalBuildingHeroSanctuary(0);
    case CityBuildingFilter::Supplies:return originalBuildingIsHouse(type)||type==59||type==60||originalMarketStallType(type);
    case CityBuildingFilter::Agriculture:case CityBuildingFilter::Industry:{
        const auto row=originalBuildingCatalogFind(type);
        return row&&row->uiCategory==(filter==CityBuildingFilter::Industry?
            OriginalBuildingUICategory::Industry:OriginalBuildingUICategory::Agriculture);
    }
    }
    return false;
}
namespace {
// Commit-time validation renders use the integer scene renderer; a fractional
// display zoom only changes presentation, so it validates at scale 1.
OriginalMapCamera integerSceneCamera(OriginalMapCamera camera){
    if(camera.zoom>0.0){camera.scale=camera.zoom==std::floor(camera.zoom)?uint32_t(camera.zoom):1u;camera.zoom=0.0;}
    return camera;
}
// 540F80 writes the descriptor resource and capacity to the bay, then adds
// that capacity to the parent policy. The food descriptor has +18 == 0.
int stallCapacity(unsigned resource){return resource==28?800:400;}

// 591560 reads runtime House+12h. The wire omits one alignment
// byte, so use the same goods word as the monthly consumption service.
// Recount once on loading older campaign saves. Do not run the storage
// service, spend a turn or change the food in a house to refresh the HUD.
void bindCampaignFoodStatistics(OriginalCombinedState& city){
    if(!city.buildingContext)return;
    auto& c=*city.buildingContext;
    if(c.normalizedHouseGoods)return;
    c.normalizedHouseGoods=true;
    if(!c.cityDerived||!c.foodCalls)return;
    auto& d=*c.cityDerived;
    int32_t total=0;
    for(const auto& [slot,record]:city.buildings){
        const auto& i=record.state.inputs;
        if(!i.house||!i.residents||(i.alive!=1&&i.alive!=3))continue;
        const auto food=originalHouseGoodsWord(i.house->data(),i.house->size(),0);
        if(!food)return;
        total=originalBuildingAdd32(total,*food);
    }
    for(size_t r=1;r<d.millFood.size();++r)total=originalBuildingAdd32(total,d.millFood[r]);
    d.food=total;
    d.foodMonths=d.foodConsumption>0?total/d.foodConsumption:int32_t(total>0);
}

// Both Xia tutorial SAVs list only local goods, despite visible offers
// elsewhere. Xia II keeps its old mill orders and gives each new mill
// two 16-load allowances. A stocked bay is always listed independently.
bool xiaLocalStorage(const OriginalCampaignIdentity& campaign){
    return campaign.currentMission<=1&&campaign.relativePath=="Campaigns/1 Xia Dynasty - Tutorials.pak";
}
void bindXiaOpeningGoods(OriginalCombinedState& city,const OriginalCampaignIdentity& campaign){
    if(!xiaLocalStorage(campaign)||!city.buildingContext)return;
    auto& c=*city.buildingContext;
    if(!c.empireProduction||!c.warehouseFoodFlags||!c.warehouseResourceFlags)return;
    for(size_t r=1;r<=27;++r){
        const auto local=c.empireProduction->at(r);
        c.warehouseResourceFlags->at(r)=local;
        if(r<c.warehouseFoodFlags->size())c.warehouseFoodFlags->at(r)=local;
    }
}
void restorePlayerMarketLimits(OriginalCombinedState& city,const OriginalBuildingProfile& original){
    if(!city.figures.buildings||!city.figures.goods||!city.buildingContext)return;
    for(auto& [slot,market]:*city.figures.buildings){
        if(market.type!=59||slot>=original.slotTypes.size()||original.slotTypes[slot]!=0||
           !market.marketStorage||!market.storagePolicy||*market.storagePolicy>=city.figures.goods->policies.size())continue;
        auto& policy=city.figures.goods->policies[*market.storagePolicy];
        std::array<int,36> limits{};
        for(auto& bay:*market.marketStorage){
            if(bay.resource!=19&&bay.resource!=24&&bay.resource!=25&&bay.resource!=28)continue;
            // The original native placement left the policy limit zero and the
            // empty bay at 400. Keep any policy already set by the player.
            if(policy.accept[bay.resource]!=4||policy.limit[bay.resource]!=0||bay.capacity!=400)continue;
            bay.capacity=stallCapacity(bay.resource);limits[bay.resource]+=int(bay.capacity);
        }
        for(size_t r=0;r<limits.size();++r)if(limits[r])policy.limit[r]=int16_t(limits[r]);
    }
    city.buildingContext->goods=city.figures.goods;
    city.buildingContext->buildingLinks=city.figures.buildings;
}
// Shrines and academies dispatch from a direct edge, independently of the
// wider search used to hire workers. A corner road cannot host a priest.
bool playerWorshipService(unsigned type){return type==214||type==215||type==219;}

void restorePlayerWorshipExits(OriginalCombinedState& city){
    if(!city.buildingContext||!city.rebuiltMovementTerrain)return;
    auto& c=*city.buildingContext;
    if(!c.buildings||!c.buildingInputs||!c.poolRoadSelected||!c.poolHookRoadAccess||!c.poolRoadAccess||
       !c.poolRoadReachable||!c.cropBase||!c.roadEndpoints||!c.terrainOwners||!c.irrigation||!c.movement)return;
    std::optional<OriginalBuildingRoadInputs> inputs;
    for(const auto& [slot,f]:*c.buildings){
        if(!playerWorshipService(f.type)||!c.poolRoadSelected->count(slot)||c.poolRoadSelected->at(slot)||
           !c.poolRoadAccess->count(slot)||!c.poolHookRoadAccess->count(slot)||!c.buildingInputs->count(slot))continue;
        const auto alive=c.buildingInputs->at(slot).alive;
        if(alive!=1&&alive!=3)continue;
        // Older .emworld files may have been saved after a road was added
        // but before a dispatch exit was ever selected. Do not replace a
        // valid saved selection or run a simulation step during restoration.
        if(!inputs){
            const int64_t entry=int64_t(*c.cropBase)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
            if(entry<0||entry>=51984)return;
            auto d=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
            if(!d)return;
            auto& roads=inputs.emplace();roads.cropBase=*c.cropBase;roads.terrain=*city.rebuiltMovementTerrain;
            roads.owners=*c.terrainOwners;roads.distance=std::move(*d);roads.networks=c.roadNetworks;
            roads.rankedNetworks=c.rankedNetworks;roads.ownerTypes=c.irrigation->ownerTypes;
        }
        const auto hook=originalBuildingHouseRoadAccess(f,*inputs,false);
        if(!hook||!hook->selected)continue;
        const auto road=originalBuildingRoadAccess(f,*inputs);if(!road)continue;
        c.poolRoadAccess->at(slot)=*road;c.poolHookRoadAccess->at(slot)=*hook;
        c.poolRoadSelected->at(slot)=true;(*c.poolRoadReachable)[slot]=road->distance!=0;
    }
}

// Earlier player placements kept dry ground mask 0x10 on paved cells.
// Replace that exact old mask only at cells still owned by the built market.
void restorePlayerMarketMovement(OriginalCombinedState& city,OriginalFigureUpdateContext& initial,
        const OriginalBuildingProfile& original,const std::vector<OriginalBuildingFootprint>& footprints){
    if(!city.buildingContext||!city.buildingContext->movement)return;
    auto& figures=city.figures;
    if(figures.buildingOwners.size()!=51984||figures.terrain.size()!=51984)return;
    for(const auto& market:footprints){
        if(market.type!=59||market.slot>=original.slotTypes.size()||original.slotTypes[market.slot]||
           !market.imageInputs||!market.imageInputs->marketOrientation||*market.imageInputs->marketOrientation>1)continue;
        const bool rotated=*market.imageInputs->marketOrientation!=0;
        for(unsigned y=0;y<(rotated?4u:7u);++y)for(unsigned x=0;x<(rotated?7u:4u);++x){
            const size_t at=size_t(market.imageInputs->gridIndex)+228*y+x;
            if(at>=51984||figures.buildingOwners[at]!=market.slot||figures.terrain[at]!=0x88)continue;
            const uint16_t mask=originalCommonMarketAisle(rotated,int(x),int(y))?4:2;
            auto repair=[&](auto& cells){if(cells.size()==51984&&cells[at]==0x10)cells[at]=mask;};
            repair(city.buildingContext->movement->cells);
            for(auto* f:{&figures,&initial}){
                if(f->buildingOwners.size()!=51984||f->terrain.size()!=51984||f->buildingOwners[at]!=market.slot||f->terrain[at]!=0x88)continue;
                if(f->passability)repair(f->passability->cells);
                repair(f->movementMasks);
            }
        }
    }
}
void bindSentimentTaxTable(const ResourceRoot& root,OriginalCombinedState& city){
    std::vector<uint8_t> bytes;
    if(city.buildingContext&&detail::readFile(root.resolve("Model/EmperorTaxSentimentModel.txt"),100000,bytes))
        city.buildingContext->sentimentTaxTable=originalBuildingSentimentTaxTable(std::string(bytes.begin(),bytes.end()));
}
// 564880 opens Model\Mon_*_subs.txt through the case-insensitive Windows file
// system, so a differently cased installed name is the same file.
std::optional<std::string> readMonumentSubs(const ResourceRoot& root,const std::string& name){
    const auto path=root.resolve(originalCampaignModelRelative(root,name));
    std::vector<uint8_t> bytes;if(!detail::readFile(path,1048576,bytes))return std::nullopt;
    return std::string(bytes.begin(),bytes.end());
}
bool bindPalaceFoundationDurations(const ResourceRoot& root,OriginalCombinedState& city){
    if(!city.palaceWork)return true;auto& work=*city.palaceWork;
    if(!work.bodyPhaseZeroDurations){const auto text=readMonumentSubs(root,"SB_PALACE.txt");
        if(!text)return false;work.bodyPhaseZeroDurations=originalCanalPhaseZeroDurations(*text);
        if(!work.bodyPhaseZeroDurations)return false;}
    if(!work.bodyPhaseOneDurations||!work.bodyPhaseTwoDurations||!work.bodyPhaseThreeDurations){const auto text=readMonumentSubs(root,"SB_PALACE.txt");
        if(!text)return false;if(!work.bodyPhaseOneDurations)work.bodyPhaseOneDurations=originalCanalPhaseDurations(*text,1);
        if(!work.bodyPhaseTwoDurations)work.bodyPhaseTwoDurations=originalCanalPhaseDurations(*text,2);
        if(!work.bodyPhaseThreeDurations)work.bodyPhaseThreeDurations=originalCanalPhaseDurations(*text,3);
        if(!work.bodyPhaseOneDurations||!work.bodyPhaseTwoDurations||!work.bodyPhaseThreeDurations)return false;}
    if(!work.causewayDurations){const auto text=readMonumentSubs(root,"SB_PALACE_CAUSEWAY.txt");if(!text)return false;
        std::array<std::array<int,2>,3> durations{};for(int phase=0;phase<3;++phase){const auto value=originalCanalPhaseDurations(*text,phase);
            if(!value)return false;durations[size_t(phase)]=*value;}work.causewayDurations=durations;}
    if(!work.finalStepDurations){const auto text=readMonumentSubs(root,"SB_PALACE_STEPS.txt");if(!text)return false;
        work.finalStepDurations=originalCanalPhaseZeroDurations(*text);if(!work.finalStepDurations)return false;}
    if(!work.bodyPhaseOneImage){const auto archive=loadSG3(root.resolve("DATA/China_Mon_Grand_Canal.sg3"));
        if((archive.version!=213&&archive.version!=214)||!archive.numImages||archive.numImages!=archive.sprites.size())return false;
        const auto first=archive.imageIndex.at(4);if(first<201||first+50>archive.sprites.size()||first-201>0x3fff)return false;
        work.bodyPhaseOneImage=(6u<<14)|uint32_t(first-201);}
    if(!work.foundationDurations||!work.stageOneDurations||!work.stageTwoDurations||!work.stageThreeDurations||!work.stageFourDurations||!work.stageFiveDurations||!work.stageSixDurations){const auto text=readMonumentSubs(root,"SB_TEMPLE_STEPS.txt");if(!text)return false;
        if(!work.foundationDurations)work.foundationDurations=originalCanalPhaseZeroDurations(*text);
        if(!work.stageOneDurations)work.stageOneDurations=originalCanalPhaseDurations(*text,1);
        if(!work.stageTwoDurations)work.stageTwoDurations=originalCanalPhaseDurations(*text,2);
        if(!work.stageThreeDurations)work.stageThreeDurations=originalCanalPhaseDurations(*text,3);
        if(!work.stageFourDurations)work.stageFourDurations=originalCanalPhaseDurations(*text,4);
        if(!work.stageFiveDurations)work.stageFiveDurations=originalCanalPhaseDurations(*text,5);
        if(!work.stageSixDurations)work.stageSixDurations=originalCanalPhaseDurations(*text,6);
        if(!work.foundationDurations||!work.stageOneDurations||!work.stageTwoDurations||!work.stageThreeDurations||!work.stageFourDurations||!work.stageFiveDurations||!work.stageSixDurations)return false;}
    if(!work.foundationPositions){const auto text=readMonumentSubs(root,"Mon_Palace_Subs.txt");
        const auto parts=text?originalPlayerPalaceParts(*text):std::nullopt;if(!parts)return false;
        auto& positions=work.foundationPositions.emplace();for(const auto& part:*parts)positions.push_back(part.position);}
    if(!work.foundationPhaseOneImages||!work.foundationCenterImage||!work.stageOnePhaseTwoImages||!work.stageOnePhaseThreeImages||!work.stageTwoPhaseFourImages||!work.stageThreePhaseFiveImages||!work.stageThreePhaseSixImages||!work.stageFourPhaseSevenImages||!work.finalStepImage){const auto archive=loadSG3(root.resolve("DATA/China_Mon_Temple.sg3"));
        if((archive.version!=213&&archive.version!=214)||!archive.numImages||archive.numImages!=archive.sprites.size())return false;
        std::array<uint32_t,2> bases{};for(unsigned i=0;i<2;++i){const auto first=archive.imageIndex.at(1+i);
            if(first<201||first+3>archive.sprites.size()||first-201>0x3fff)return false;
            bases[i]=(4u<<14)|uint32_t(first-201);}
        if(!work.foundationPhaseOneImages)work.foundationPhaseOneImages=bases;
        const auto center=archive.imageIndex.at(3);if(center<201||center+2>archive.sprites.size()||center-201>0x3fff)return false;
        if(!work.foundationCenterImage)work.foundationCenterImage=(4u<<14)|uint32_t(center-201);
        if(!work.stageOnePhaseTwoImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(4+i);
                if(first<201||first+(i==2?2:3)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageOnePhaseTwoImages=bases;}
        if(!work.stageOnePhaseThreeImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(7+i);
                if(first<201||first+(i==2?2:3)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageOnePhaseThreeImages=bases;}
        if(!work.stageTwoPhaseFourImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(10+i);
                if(first<201||first+(i==2?2:3)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageTwoPhaseFourImages=bases;}
        if(!work.stageThreePhaseFiveImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(13+i);
                if(first<201||first+(i==2?2:3)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageThreePhaseFiveImages=bases;}
        if(!work.stageThreePhaseSixImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(16+i);
                if(first<201||first+(i==2?2:3)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageThreePhaseSixImages=bases;}
        if(!work.stageFourPhaseSevenImages){std::array<uint32_t,3> bases{};
            for(unsigned i=0;i<3;++i){const auto first=archive.imageIndex.at(19+i);
                if(first<201||first+(i==2?13:14)>archive.sprites.size()||first-201>0x3fff)return false;
                bases[i]=(4u<<14)|uint32_t(first-201);}
            work.stageFourPhaseSevenImages=bases;}
        if(!work.finalStepImage){const auto first=archive.imageIndex.at(0x25);
            if(first<201||first+5>archive.sprites.size()||first-201>0x3fff)return false;
            work.finalStepImage=(4u<<14)|uint32_t(first-201);}}
    return true;
}

std::optional<OriginalMonumentPartDefinitions> loadMonumentDefinitions(const ResourceRoot& root,std::optional<size_t>& canalParts){
    return originalMonumentDefinitions([&](const std::string& name)->std::optional<std::string>{
        auto text=readMonumentSubs(root,name);if(text && name=="Mon_Grand_Canal_subs.txt")canalParts=originalCanalInitialPlan(*text);
        return text;});
}
void bindGenericMonumentStages(const ResourceRoot& root,OriginalCombinedState& city,const OriginalBuildingProfile& profile){
    if(!city.buildingContext)return;
    city.buildingContext->genericMonumentStages.clear();
    std::set<uint16_t> needed;
    for(const auto& [type,count]:profile.liveTypeCounts)if(count&&type!=82&&type!=83)needed.insert(type);
    if(city.buildingContext->buildings){
        for(const auto& [slot,b]:*city.buildingContext->buildings)if(b.type!=82&&b.type!=83)needed.insert(b.type);
    }
    if(city.buildingContext->monumentRegistry){
        for(const auto& rec:*city.buildingContext->monumentRegistry)if(rec.type!=82&&rec.type!=83)needed.insert(rec.type);
    }
    std::map<std::pair<std::string,int>,int> durations;
    for(const auto& [type,name]:originalMonumentSubsFiles()){
        if(type==82||type==83||!needed.count(type))continue;
        const auto text=readMonumentSubs(root,name);
        if(text)if(auto plan=originalMonumentParseSubsText(type,{},name,*text)){
            if(originalGenericMonumentConstructionType(type))for(auto& stage:plan->stages){
                if(stage.beg<0||stage.end<stage.beg||size_t(stage.end)>=plan->parts.size()||
                    stage.dir<0||stage.work>56||stage.work<=stage.dir)continue;
                for(int i=stage.beg;i<=stage.end;++i){
                    const auto& part=plan->parts.at(size_t(i));
                    stage.elevations.push_back(part.elevation);
                    auto& ticks=stage.durations.emplace_back();
                    for(int phase=stage.dir;phase<stage.work;++phase){
                        const auto key=std::make_pair(part.sbType,phase);
                        const auto row=durations.try_emplace(key,-1);
                        if(row.second)if(const auto model=readMonumentSubs(root,part.sbType+".txt"))
                            if(const auto parsed=originalCanalPhaseDurations(*model,phase))row.first->second=parsed->at(0);
                        ticks.push_back(row.first->second);
                    }
                }
            }
            city.buildingContext->genericMonumentStages.emplace(type,std::move(plan->stages));
        }
    }
}
void bindSavedMonuments(const ResourceRoot& root,OriginalCombinedState& city,const OriginalBuildingProfile& profile,
    std::optional<OriginalMonumentPartDefinitions> definitions,std::optional<size_t> canalParts){
    city.buildingContext->monumentDefinitions=std::move(definitions);
    bindGenericMonumentStages(root,city,profile);
    if(!canalParts || !profile.liveTypeCounts.count(83))return;
    for(const auto& entry:profile.liveTypeCounts)
        if(!originalCanalWaitingBuildingType(entry.first))return;
    city.canalWork.emplace().plannedParts=*canalParts;
    // HYPOTHESIS(canal-container-reload): these process-only containers are
    // reconstructed from live worker actions when an ordinary SAV is opened.
    // The normal pass validates route ownership and reciprocal part claims.
    city.canalWork->containersBound=true;
    for(const auto& [slot,worker]:city.figures.figures){
        if(worker.alive!=1||worker.type!=10||worker.subtype!=102||worker.delivery<=0)continue;
        if(worker.action==12)city.canalWork->travelJobs.emplace(slot,size_t(worker.delivery));
        else if(worker.action==13||worker.action==14)city.canalWork->activeJobs.emplace(slot,size_t(worker.delivery));
    }
    if(const auto plan=readMonumentSubs(root,"Mon_Grand_Canal_subs.txt")){
        city.canalWork->phaseOnePlan=originalCanalPhaseOnePlan(*plan,*canalParts);
        city.canalWork->phaseTwoPlan=originalCanalPhasePlan(*plan,*canalParts,2);
        city.canalWork->phaseThreePlan=originalCanalPhasePlan(*plan,*canalParts,3);
        city.canalWork->phaseFourPlan=originalCanalPhasePlan(*plan,*canalParts,4);
        city.canalWork->roadParts=originalCanalRoadParts(*plan);
    }
    // 578C90 selects the Grand Canal phase-one group. Resolve its physical
    // record from the installed archive rather than a saved image word.
    const auto canal=loadSG3(root.resolve("DATA/China_Mon_Grand_Canal.sg3"));
    if((canal.version==213 || canal.version==214) && canal.numImages==canal.sprites.size()){
        const size_t base=canal.imageIndex[1];
        if(base>=201 && base+10<=canal.sprites.size())
            city.canalWork->isolatedPhaseOneImage=(6u<<14)|uint32_t(base+10-201);
        const size_t phaseTwo=canal.imageIndex[9];
        if(phaseTwo>=201 && phaseTwo+11<=canal.sprites.size())
            city.canalWork->phaseTwoImageBase=(6u<<14)|uint32_t(phaseTwo-201);
        const size_t complete=canal.imageIndex[2];
        if(complete>=201 && complete+1<=canal.sprites.size() && complete+1-201<=0x3fff)
            city.canalWork->completedImageBase=(6u<<14)|uint32_t(complete-201);
    }
    std::vector<uint8_t> script;
    if(detail::readFile(root.resolve("Model/SB_CANAL.txt"),1048576,script)){
        city.canalWork->phaseZeroDurations=originalCanalPhaseZeroDurations(std::string(script.begin(),script.end()));
        city.canalWork->phaseOneDurations=originalCanalPhaseDurations(std::string(script.begin(),script.end()),1);
        city.canalWork->phaseTwoDurations=originalCanalPhaseDurations(std::string(script.begin(),script.end()),2);
    }
}
bool normalizeVacantHouses(OriginalCombinedState& combined,OriginalFigureUpdateContext& initial,
    OriginalBuildingScene& scene,std::vector<size_t>& slots){
    for(auto& entry:combined.buildings){
        if(!originalBuildingLoadVacantHouse(entry.second.state))continue;
        const auto slot=entry.first;
        if(!initial.buildings||!initial.buildings->count(slot)||
           !combined.figures.buildings||!combined.figures.buildings->count(slot))return false;
        for(auto* links:{&*initial.buildings,&*combined.figures.buildings}){
            links->at(slot).type=3;links->at(slot).houseModel=0;
        }
        for(auto& placement:scene.placed)if(placement.footprint.slot==slot)placement.footprint.type=3;
        slots.push_back(slot);
    }
    return true;
}
void normalizeVacantHouseServices(OriginalCombinedState& combined,const std::vector<size_t>& slots){
    for(const auto slot:slots){
        if(slot<combined.postFigureRegistry.size())combined.postFigureRegistry[slot].type0x14=3;
        if(combined.buildingContext&&combined.buildingContext->irrigation)
            combined.buildingContext->irrigation->ownerTypes.at(slot)=3;
    }
}

}
void AppMapSurface::clear() {
    discardConstructionUndo();playback_.reset();
    state_.reset(); savedBuildings_.reset(); terrain_ = {}; error_.clear();
}
bool AppMapSurface::loadGeneralArchive(){
    if(!archives_.count(2)){
        auto index=loadSG3(root_.resolve("DATA/China_General.sg3"));
        if((index.version!=213&&index.version!=214)||!index.numImages||index.numImages!=index.sprites.size()){
            error_="SAV 建筑图包不可用；保留数值占地";return false;
        }
        archives_.emplace(2,Archive{std::move(index),root_.resolve("DATA/China_General.555")});
    }
    return true;
}
std::vector<MapImageGridTileset> AppMapSurface::buildingSceneTilesets(bool includeGround) const {
    std::vector<MapImageGridTileset> tiles;
    auto append=[&](uint32_t slot){
        const auto found=archives_.find(slot);
        if(found!=archives_.end())tiles.push_back({slot,&found->second.index,found->second.companion,201});
    };
    if(includeGround)for(uint32_t slot:{3u,4u,5u,6u,8u,16u})append(slot);
    for(uint32_t slot:{14u,17u,26u,38u,39u,40u})append(slot);
    return tiles;
}
bool AppMapSurface::loadPalaceArchive(){
    for(const auto& item:std::array<std::pair<uint32_t,const char*>,2>{{{4,"China_Mon_Temple"},{6,"China_Mon_Grand_Canal"}}}){
        if(archives_.count(item.first))continue;
        const std::string path=std::string("DATA/")+item.second;
        auto index=loadSG3(root_.resolve(path+".sg3"));
        if((index.version!=213&&index.version!=214)||!index.numImages||index.numImages!=index.sprites.size())return false;
        archives_.emplace(item.first,Archive{std::move(index),root_.resolve(path+".555")});}
    return true;
}
bool AppMapSurface::loadGroundArchives(){
    for(uint32_t slot:{3u,16u})if(!archives_.count(slot)) {
        const std::string relative=std::string("DATA/")+mapImageGridArchiveName(slot);
        auto index=loadSG3(root_.resolve(relative));
        if(index.version!=213||!index.numImages||index.numImages!=index.sprites.size()) {
            error_="SAV 地面图包不可用";return false;
        }
        auto companion=std::filesystem::path(relative);companion.replace_extension(".555");
        archives_.emplace(slot,Archive{std::move(index),root_.resolve(companion.generic_string())});
    }
    return true;
}
bool AppMapSurface::selectSavedBuildings(const OriginalMapTerrain& terrain,const OriginalBuildingProfile& profile,const OriginalSavedGround* ground,uint64_t tickMs,const OriginalFigureProfile* figures,OriginalFigureRenderSource figureSource,const OriginalFigureOrderedPass* ordered,std::optional<bool> rampRoadMode){
    clear();
    if(figureSource==OriginalFigureRenderSource::PostLoadK1&&(tickMs||!figures||!ordered||!ordered->complete||!ordered->context)){
        error_="post-load k=1 需要完整的一次有序人物更新";return false;}
    if(!loadGeneralArchive())return false;
    if(profile.liveTypeCounts.count(82)&&!loadPalaceArchive())return false;
    std::vector<uint8_t> modelBytes;std::optional<OriginalBuildingEmployment> employment;
    if(detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1024u*1024u,modelBytes))
        employment=parseOriginalBuildingEmployment(std::string(modelBytes.begin(),modelBytes.end()));
    if(profile.campaignStarterArt&&!archives_.count(8)&&
       std::any_of(profile.liveTypeCounts.begin(),profile.liveTypeCounts.end(),
           [](const auto& row){return originalBuildingGreatWall(row.first);})){
        const std::string path=std::string("DATA/")+mapImageGridArchiveName(8);
        auto archive=loadSG3(root_.resolve(path));
        if((archive.version==213||archive.version==214)&&archive.numImages&&archive.numImages==archive.sprites.size()){
            auto companion=std::filesystem::path(path);companion.replace_extension(".555");
            archives_.emplace(8,Archive{std::move(archive),root_.resolve(companion.generic_string())});
        }
    }
    auto scene=composeOriginalBuildingScene(terrain,profile,archives_.at(2).index,tickMs,employment?&*employment:nullptr);
    if(ground) {
        if(!loadGroundArchives())return false;
        std::optional<std::vector<uint8_t>> canalRoadParts;
        if(profile.liveTypeCounts.count(83))if(const auto plan=readMonumentSubs(root_,"Mon_Grand_Canal_subs.txt"))
            canalRoadParts=originalCanalRoadParts(*plan);
        if(profile.liveTypeCounts.count(94) && !archives_.count(5)){
            const std::string relative=std::string("DATA/")+mapImageGridArchiveName(5);
            auto index=loadSG3(root_.resolve(relative));
            if((index.version==213 || index.version==214) && index.numImages && index.numImages==index.sprites.size()){
                auto companion=std::filesystem::path(relative);companion.replace_extension(".555");
                archives_.emplace(5,Archive{std::move(index),root_.resolve(companion.generic_string())});}
        }
        scene=composeOriginalSavedGroundScene(terrain,profile,*ground,archives_.at(2).index,archives_.at(3).index,archives_.at(16).index,tickMs,employment?&*employment:nullptr,canalRoadParts?&*canalRoadParts:nullptr,archives_.count(5)?&archives_.at(5).index:nullptr,rampRoadMode,archives_.count(8)?&archives_.at(8).index:nullptr);
    }
    if(profile.liveTypeCounts.count(83) && !archives_.count(6)){
        auto index=loadSG3(root_.resolve("DATA/China_Mon_Grand_Canal.sg3"));
        if((index.version==213 || index.version==214) && index.numImages && index.numImages==index.sprites.size())
            archives_.emplace(6,Archive{std::move(index),root_.resolve("DATA/China_Mon_Grand_Canal.555")});
    }
    if(!scene.accepted){error_="SAV 建筑表或活动框不完整；保留数值占地";return false;}
    if(figures){
        std::map<uint32_t,const SG3Archive*> figureArchives;
        // Startup slots, independent of saved image words. Forward selection
        // must have the same supplied archive domain when the oracle changes.
        for(const uint32_t slot:{14u,17u,26u,38u,39u,40u}){
            if(slot==26&&!originalHasSavedNuWa(*figures))continue;
            const char* name=originalFigureArchiveName(slot);
            if(!archives_.count(slot)){
                const std::string relative=std::string("DATA/")+name;auto index=loadSG3(root_.resolve(relative));
                if(index.version!=214||!index.numImages)continue;
                auto companion=std::filesystem::path(relative);companion.replace_extension(".555");
                archives_.emplace(slot,Archive{std::move(index),root_.resolve(companion.generic_string())});
            }
            figureArchives[slot]=&archives_.at(slot).index;
        }
        installOriginalFigureOverlays(scene,terrain,*figures,figureArchives,tickMs,figureSource,&profile,ordered);
        if(figureSource==OriginalFigureRenderSource::PostLoadK1&&!scene.figurePostLoadK1){error_="post-load k=1 人物池不完整";return false;}
    }
    terrain_=terrain;savedBuildings_=std::move(scene);return true;
}
bool AppMapSurface::selectPostLoadK1(const OriginalSaveResult& save,const std::vector<uint8_t>& payload){
    clear();
    // Explicit preview premise: speed80, previous admission0, fresh animation
    // clocks, one full-scene draw at the first admitted millisecond. This is
    // not inferred from SAV. Callers with observations use selectPostLoadTimeline.
    OriginalSceneTimelineFrame frame;frame.admission.speed=80;frame.continueAfterPass={false};
    do {++frame.admission.now;}while(!originalFigureAdmission(frame.admission).admitted);
    frame.animationClock=frame.admission.now;
    std::vector<uint8_t> bytes;if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,bytes))return false;
    const auto employment=parseOriginalBuildingEmployment(std::string(bytes.begin(),bytes.end()));if(!employment)return false;
    const auto general=loadSG3(root_.resolve("DATA/China_General.sg3"));
    const auto scene=composeOriginalBuildingScene(save.terrain,save.buildings,general,0,&*employment);if(!scene.accepted)return false;
    for(const auto& p:scene.placed)if(p.components.size()==1&&general.sprites[p.binding.physicalId-1].animationSpriteCount&&
        originalBuildingAnimationEnabled(p.footprint,&*employment)==true)frame.buildingDraws.push_back(p.footprint.slot);
    const unsigned origin=(228-save.terrain.activeSide)/2;
    for(unsigned diagonal=0;diagonal<2*save.terrain.activeSide-1;++diagonal)
        for(unsigned x=0;x<save.terrain.activeSide;++x)if(diagonal>=x&&diagonal-x<save.terrain.activeSide)
            frame.figureDrawCells.push_back((origin+diagonal-x)*228+origin+x);
    return selectPostLoadTimeline(save,payload,{frame},0,{});
}
bool AppMapSurface::preparePostLoadInputs(const OriginalSaveResult& save,const std::vector<uint8_t>& payload,
    std::map<uint32_t,SG3Archive>& owned,std::map<uint32_t,const SG3Archive*>& refs,
    OriginalFigureUpdateContext& initial,OriginalBuildingEmployment& employment,std::string& buildingText,
    const OriginalMonumentPartDefinitions* definitions,bool loadGroundHypothesis){
    if(save.status!=OriginalSaveStatus::LoadedSnapshot||!save.layers.figures||!save.layers.ground||!save.layers.ground->valid())return false;
    const auto& figures=*save.layers.figures;const auto& ground=*save.layers.ground;
    std::vector<uint8_t> bytes;
    if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,bytes))return false;
    const auto difficulty=originalFigureSavedDifficulty(payload,save.sizeOffset);if(!difficulty)return false;
    const auto modelText=std::string(bytes.begin(),bytes.end());const auto models=originalFigureModels(modelText,difficulty);
    const auto modelSpeeds=originalFigureModelSpeeds(modelText);
    if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,bytes))return false;
    buildingText=std::string(bytes.begin(),bytes.end());
    const auto capacities=originalFigureHouseCapacities(buildingText),watchFloors=originalFigureHouseModelColumn(buildingText,15);
    const auto watchReduction=originalFigureWatchtowerReduction(buildingText);
    auto services=originalFigureSavedServices(payload,save.terrainOffset);const auto population=originalFigureSavedPopulation(payload,save.sizeOffset);
    const auto spawn=originalFigureSpawnServices(payload,save.sizeOffset);const auto contextSeed=originalFigureUpdateContext(figures);
    const auto buildings=originalFigureBuildingLinks(payload,save.buildings);const auto hunters=originalFigureHunterLinks(payload,save.buildings);
    const auto masks=originalFigureRoadMovementMasks(save.terrain,save.buildings);
    std::optional<bool> waterOverride;const auto festival=originalFigureSavedFestivalVenue(payload,save.terrainOffset,save.sizeOffset,&waterOverride);
    if(!models||!modelSpeeds||!capacities||!watchFloors||!watchReduction||!services||!population||!spawn||!contextSeed||!buildings||!hunters||!festival)return false;
    services->population=population;services->arsonCounters=originalFigureSavedArsonCounters(payload,save.sizeOffset);
    if(!services->arsonCounters)return false;auto context=*contextSeed;context.houseCapacities=*capacities;context.buildingOwners=ground.owner;
    // 4B38C0 -> 490700 visits a stall's serialized Market parent.
    if(const auto inputs=originalBuildingUpdateInputs(payload,save.buildings))for(const auto& entry:*inputs){
        const auto& link=buildings->at(entry.first);
        if(entry.second.parentSlot&&originalFigureUsesStallParent(link.type))context.stallParents[entry.first]=*entry.second.parentSlot;}
    context.houseWatchFloors=*watchFloors;context.watchtowerReduction=watchReduction;context.elevation=ground.state.gBEBF3A;
    context.quarryRoadDistance=ground.state.roadDistance;
    context.stoneArrivalDestinationHypothesis=true;
    context.randomByte=ground.state.randomByte;
    //CRT holdrand is wall-clock seeded and absent from SAV;the caller supplies it.
    context.waterOverride=waterOverride;
    context.watchMaximum=0; //explicit fresh-process scratchD95080.
    context.inspectorReduction=originalFigureWatchtowerReduction(buildingText,124);
    context.inspectorMaximum=std::array<int32_t,2>{0,0}; //explicit fresh-processD95084/88.
    context.crops=originalFigureSavedCropServices(payload,save.terrainOffset,save.sizeOffset);
    context.goods=originalFigureSavedGoodsServices(payload,figures.end,save.sizeOffset,save.terrainOffset);
    if(!context.goods)return false;
    context.goods->storageSearch=std::array<uint8_t,36>{}; //explicit fresh-process1E4EE08 premise.
    context.goods->industrySearch=std::array<uint8_t,36>{}; //explicit fresh-process10BC928 premise.
    const auto buildingEmployment=parseOriginalBuildingEmployment(buildingText);if(!buildingEmployment)return false;
    context.buildingEmployment=*buildingEmployment;
    for(unsigned col=9;col<=13;++col){const auto values=originalFigureHouseModelColumn(buildingText,col);if(!values)return false;context.houseMarketModels[col]=*values;}
    context.feature=ground.state.feature.empty()?std::vector<uint8_t>{}:std::vector<uint8_t>(ground.state.feature.size());
    for(size_t n=0;n<context.feature.size();++n)context.feature[n]=uint8_t(ground.state.feature[n]);
    context.activeSide=save.terrain.activeSide;context.festivalVenue=festival;context.entertainmentAvailable=spawn->entertainmentAvailable;
    const auto passability=originalFigurePheasantPassability(save.terrain,save.layers.mapperStone,save.buildings,*spawn);
    for(unsigned slot:{14u,17u,26u,38u,39u,40u}){
        if(slot==26&&(!loadGroundHypothesis||!originalHasSavedNuWa(figures)))continue;
        owned.emplace(slot,loadSG3(root_.resolve(std::string("DATA/")+originalFigureArchiveName(slot))));
        refs[slot]=&owned.at(slot);
    }
    // HYPOTHESIS(fresh-ramp-road-mode): D6240C is zero in fresh process
    // storage; normal playback retains that state across the saved load.
    // Strict playback withholds it until the caller supplies the process input.
    const std::optional<bool> rampRoadMode=loadGroundHypothesis?std::optional<bool>(false):std::nullopt;
    if(!selectSavedBuildings(save.terrain,save.buildings,&ground,0,&figures,OriginalFigureRenderSource::Saved,nullptr,rampRoadMode))return false;
    auto terrain=save.terrain.flags;
    if(loadGroundHypothesis){
        terrain=originalLoadGroundTerrainHypothesis(ground.state,save.terrain.activeSide,ground.material);
        if(terrain.empty())return false;
        savedBuildings_->surface.terrain=terrain;
    }
    const auto fullPassability=originalSceneMovementPassability(*savedBuildings_,save.buildings,ground,*spawn,definitions);
    const auto* timelinePassability=fullPassability?&*fullPassability:passability?&*passability:nullptr;
    const auto loaded=originalFigurePostLoadContext(figures,refs,terrain,*modelSpeeds,&*services,timelinePassability,
        &*hunters,&*buildings,*models,spawn->cropBase,fullPassability?fullPassability->cells:masks?*masks:std::vector<uint16_t>{},&context,loadGroundHypothesis);
    if(!loaded.context)return false;
    employment=*buildingEmployment;initial=*loaded.context;
    if(loadGroundHypothesis){
        // HYPOTHESIS(saved-debris-count): each live ambient effect owns
        // one 417370 decrement. Bind only on a save with known debris.
        unsigned effects=0;
        bool debris=false;
        for(const auto& f:figures.slots){
            if(f.type!=1||f.alive!=1)continue;
            ++effects;
            if(const auto animation=originalSavedDebrisAnimation(f,refs)){
                initial.figures.at(f.slot).effectAnimation=*animation;
                debris=true;
            }
        }
        if(debris)initial.visualEffectCount=effects;
    }
    return true;
}
bool AppMapSurface::selectPostLoadTimeline(const OriginalSaveResult& save,const std::vector<uint8_t>& payload,
    const std::vector<OriginalSceneTimelineFrame>& suppliedFrames,uint32_t previousAdmission,OriginalAnimationClock clocks){
    clear();
    std::map<uint32_t,SG3Archive> owned;std::map<uint32_t,const SG3Archive*> refs;
    OriginalFigureUpdateContext initial;OriginalBuildingEmployment employment;std::string buildingText;
    std::optional<size_t> canalParts;
    auto definitions=loadMonumentDefinitions(root_,canalParts);
    if(!preparePostLoadInputs(save,payload,owned,refs,initial,employment,buildingText,definitions?&*definitions:nullptr))return false;
    const auto& figures=*save.layers.figures;const auto& ground=*save.layers.ground;
    std::optional<OriginalCombinedState> combined;
    for(size_t n=0;n<suppliedFrames.size();++n)if(suppliedFrames[n].combinedProcess){
        if(n){clear();error_="combined process inputs belong to the first frame";return false;}
        combined=originalCombinedSavedState(initial,save.buildings,payload,save.terrainOffset,save.sizeOffset,*suppliedFrames[n].combinedProcess);
        if(!combined){clear();error_="combined saved building inputs";return false;}
        std::vector<size_t> vacantHouses;
        if(!normalizeVacantHouses(*combined,initial,*savedBuildings_,vacantHouses)){clear();error_="vacant house links";return false;}
        std::vector<uint8_t> speechBytes;
        if(!detail::readFile(root_.resolve("EmperorText.eng"),8u*1024u*1024u,speechBytes)){clear();error_="combined speech groups";return false;}
        if(!originalCombinedBindBuildingServices(*combined,save.buildings,figures,payload,save.terrainOffset,save.sizeOffset,
            ground,*savedBuildings_,archives_.at(2).index,archives_.at(3).index,buildingText,originalBuildingSpeechCounts(speechBytes))){
            clear();error_="combined saved city services";return false;}
        initial.buildings=combined->figures.buildings;
        normalizeVacantHouseServices(*combined,vacantHouses);
        bindSentimentTaxTable(root_,*combined);
        bindSavedMonuments(root_,*combined,save.buildings,std::move(definitions),canalParts);
    }
    const auto timeline=originalSceneTimeline(initial,refs,*savedBuildings_,archives_.at(2).index,&employment,previousAdmission,clocks,suppliedFrames,combined?&*combined:nullptr);
    if(!timeline.complete||!installOriginalSceneTimeline(*savedBuildings_,save.terrain,figures,refs,save.buildings,archives_.at(2).index,timeline,&archives_.at(3).index)){
        clear();error_="post-load timeline: "+timeline.refusal+" (update "+std::to_string(timeline.refusedUpdate)+")";return false;}
    terrain_.flags=timeline.context->terrain;
    return true;
}
// One explicitly premised combined timeline replayed from the saved snapshot.
// The snapshot scene is never mutated: each step installs into a copy, so a
// refused frame keeps the saved or last admitted picture on screen.
struct AppMapSurface::Playback {
    OriginalSaveResult save;
    OriginalFigureProfile figures;
    OriginalBuildingProfile buildings;
    OriginalBuildingScene seed;
    OriginalFigureUpdateContext initial;
    OriginalCombinedState combined;
    std::optional<OriginalCampaignIdentity> campaign;
    std::optional<AppMissionStructureFlags> missionStructures;
    std::optional<OriginalCampaignOpeningBinding> openingBinding;
    bool victoryProceeded=false;
    mutable std::optional<bool> campaignTerminal;
    AppCityNotifications notifications;
    std::vector<AppCityHistoryEntry> history;
    struct SavedMenu {int dish,seasoning,quality;uint32_t amount;uint16_t x,y;};
    std::map<size_t,SavedMenu> savedMenus;
    std::map<uint32_t,SG3Archive> archives;
    std::map<uint32_t,const SG3Archive*> refs;
    OriginalBuildingEmployment employment;
    SG3Archive general,terrainArchive;
    std::vector<size_t> buildingDraws;
    std::vector<uint32_t> figureDrawCells;
    std::vector<OriginalSceneTimelineFrame> frames;
    bool recordReplay=false;
    bool playerConstruction=false; // existing frozen world codec cannot rebuild the changed source profile
    OriginalCombinedProcessInputs process;
    AppCitySessionState session;
    OriginalKernelIdentities identities;
    std::optional<OriginalWorldSourceBinding> worldSource;
    std::optional<OriginalWorldPolicy> worldPolicy;
    bool v1Eligible=false,loadHypotheses=false; // v1 needs the frozen goal walker; v2 restore replays the load hypotheses
    uint64_t worldRevision=1;
    OriginalWorldControllerStatus worldController;
    std::string resourceRoot,buildingModelText,figureModelText;
    using ResourceStamp=std::pair<uintmax_t,std::filesystem::file_time_type>;
    std::map<std::string,ResourceStamp> resourceStamps;
    bool resourcesCurrent()const{for(const auto& [path,stamp]:resourceStamps){std::error_code error;
        const auto size=std::filesystem::file_size(path,error);if(error||size!=stamp.first)return false;
        const auto time=std::filesystem::last_write_time(path,error);if(error||time!=stamp.second)return false;}return true;}
    std::map<size_t,OriginalMarketKnownBase> marketBases;
    static std::unique_ptr<Playback> clone(const Playback& value){
        auto out=std::make_unique<Playback>(value);out->refs.clear();
        for(const auto& entry:out->archives)out->refs.emplace(entry.first,&entry.second);return out;
    }
    // Chained continuation: each admitted frame resumes the complete state of
    // the previous admitted prefix (figures, buildings, process scratch). The
    // snapshot replay above is the fallback for the first frame.
    bool chained=false;
    OriginalFigureUpdateContext chainInitial;
    OriginalCombinedState chainCombined;
    // Previous admitted building image selection per seed slot. The library's
    // reselection compares against its own previous selection, so a chained
    // step needs the same footprint/binding/components the installed scene had.
    std::map<size_t,OriginalBuildingPlacement> chainSelections;
    // Animation phases advanced by the draws of the previous admitted prefix.
    // installOriginalSceneTimeline captures buildingSelections before the draw
    // loop, so the installed placement phase lags the timeline by one draw and
    // cannot be used to resume a chained step.
    std::map<size_t,uint8_t> chainPhases;
    uint32_t chainAdmission=0;
    OriginalAnimationClock chainClocks;
    unsigned updates=0;
    size_t frames_=0,draws_=0,advances_=0,reselections_=0,preyDeaths_=0,preyCollections_=0;
};
// HYPOTHESIS(construction-undo-lifetime): the manual confirms the last
// construction and exact road refund, not the lifetime after city changes.
// Do not rewind any simulation tick or intervening city operation.
struct AppMapSurface::ConstructionUndo {
    std::unique_ptr<Playback> before;
    OriginalMapTerrain terrain;
    OriginalBuildingScene scene;
    uint64_t endRevision=0;
    int64_t treasury=0;
};
void AppMapSurface::discardConstructionUndo(){
    pendingConstructionUndo_.reset();lastConstructionUndo_.reset();
}
void AppMapSurface::keepConstructionUndoAfterCamera(uint64_t previousRevision)const{
    // Camera-only revisions are not gameplay mutations. Other revisions must
    // never be skipped, even if the view moved immediately afterward.
    if(lastConstructionUndo_&&lastConstructionUndo_->endRevision==previousRevision)
        lastConstructionUndo_->endRevision=worldRevision();
}
void AppMapSurface::beginConstructionUndo(){
    pendingConstructionUndo_.reset();
    if(!playback_||!savedBuildings_||playback_->recordReplay||
       pendingCampaignChoice()!=AppCampaignChoice::None)return;
    const auto* city=cityPlaybackState();
    if(!city||!city->buildingContext||!city->buildingContext->treasury)return;
    try{
        auto u=std::make_unique<ConstructionUndo>();
        u->before=Playback::clone(*playback_);u->terrain=terrain_;u->scene=*savedBuildings_;
        u->treasury=*city->buildingContext->treasury;
        pendingConstructionUndo_=std::move(u);
    }catch(const std::exception&){}
}
void AppMapSurface::endConstructionUndo(bool placed){
    auto u=std::move(pendingConstructionUndo_);
    if(!placed)return; // no-op or refusal does not consume the last build
    lastConstructionUndo_.reset();
    if(!playback_||!u||u->before->worldRevision>=worldRevision())return;
    u->endRevision=worldRevision();lastConstructionUndo_=std::move(u);
}
bool AppMapSurface::canUndoConstruction()const{
    return playback_&&lastConstructionUndo_&&worldRevision()!=UINT64_MAX&&
        lastConstructionUndo_->endRevision==worldRevision()&&pendingCampaignChoice()==AppCampaignChoice::None;
}
std::optional<int64_t> AppMapSurface::undoConstruction(){
    if(!canUndoConstruction())return std::nullopt;
    const auto* city=cityPlaybackState();
    if(!city||!city->buildingContext||!city->buildingContext->treasury||
       !playback_->resourcesCurrent())return std::nullopt;
    auto u=std::move(lastConstructionUndo_);
    const int64_t refund=u->treasury-*city->buildingContext->treasury;
    u->before->worldRevision=worldRevision()+1;
    // Keep any post-build native pan/zoom, including the simulation's viewport
    // and figure draw window. Admitted simulation itself cannot be undone.
    u->before->figureDrawCells.swap(playback_->figureDrawCells);
    u->before->initial.effectViewportCenter=playback_->initial.effectViewportCenter;
    u->before->combined.figures.effectViewportCenter=playback_->combined.figures.effectViewportCenter;
    u->before->chainInitial.effectViewportCenter=playback_->chainInitial.effectViewportCenter;
    u->before->chainCombined.figures.effectViewportCenter=playback_->chainCombined.figures.effectViewportCenter;
    playback_.swap(u->before);
    std::swap(terrain_,u->terrain);std::swap(*savedBuildings_,u->scene);
    return refund;
}
// Opaque owner of every mutable continuation plus its archive lifetimes.
struct AppMapSurface::CityCheckpoint {
    std::shared_ptr<const Playback> playback;
    OriginalMapTerrain terrain;
    std::optional<OriginalTerrainState> state;
    std::optional<OriginalBuildingScene> scene;
    std::map<uint32_t,Archive> archives;
    std::optional<OriginalMapCamera> camera;
};
std::shared_ptr<const AppMapSurface::CityCheckpoint> AppMapSurface::cityCheckpoint()const{
    if(!playback_||!savedBuildings_)return {};
    const auto& world=playback_->chained?playback_->chainCombined:playback_->combined;
    const auto& figures=playback_->chained?playback_->chainInitial:playback_->initial;
    OriginalKernelCheckpoint represented;represented.sourceRevision=playback_->save.snapshotRevision;represented.modelRevision=1;
    represented.city=world;represented.marketBases=playback_->marketBases;
    for(auto& row:represented.marketBases)row.second=originalMarketKnownBaseAt(row.second,figures.figures.at(row.first));
    if(!originalKernelCheckpointIssue(represented,bool(playback_->openingBinding),playback_->updates>0).empty()||!playback_->identities.consistent(figures.figures))return {};
    auto checkpoint=std::make_shared<CityCheckpoint>();auto owned=Playback::clone(*playback_);owned->marketBases=std::move(represented.marketBases);checkpoint->playback=std::move(owned);
    checkpoint->terrain=terrain_;checkpoint->state=state_;checkpoint->scene=savedBuildings_;checkpoint->archives=archives_;checkpoint->camera=lastPlaybackCamera_;return checkpoint;
}
bool AppMapSurface::restoreCityCheckpoint(const CityCheckpoint& checkpoint,uint64_t expectedSourceRevision){
    try{
        if(!checkpoint.playback||!checkpoint.scene||!checkpoint.playback->save.snapshotRevision||
           checkpoint.playback->save.snapshotRevision!=expectedSourceRevision||checkpoint.playback->resourceRoot!=root_.resolve(""))return false;
        const auto& cp=*checkpoint.playback;if(!cp.resourcesCurrent())return false;std::vector<uint8_t> model;
        if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,model)||std::string(model.begin(),model.end())!=cp.buildingModelText)return false;
        if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,model)||std::string(model.begin(),model.end())!=cp.figureModelText)return false;
        const auto& world=cp.chained?cp.chainCombined:cp.combined;const auto& figures=cp.chained?cp.chainInitial:cp.initial;
        OriginalKernelCheckpoint represented;represented.sourceRevision=cp.save.snapshotRevision;represented.modelRevision=1;represented.city=world;represented.marketBases=cp.marketBases;
        if(!originalKernelCheckpointIssue(represented,bool(cp.openingBinding),cp.updates>0).empty()||!cp.identities.consistent(figures.figures))return false;
        AppMapSurface candidate(root_,spriteCache_);candidate.playback_=Playback::clone(cp);
        std::string issue;const auto identities=cp.identities.reloaded(issue);const auto notices=cp.notifications.reloaded();if(!identities||!notices)return false;
        candidate.playback_->identities=*identities;candidate.playback_->notifications=*notices;
        candidate.terrain_=checkpoint.terrain;candidate.state_=checkpoint.state;candidate.savedBuildings_=checkpoint.scene;candidate.archives_=checkpoint.archives;candidate.lastPlaybackCamera_=checkpoint.camera;
        auto camera=checkpoint.camera.value_or(OriginalMapCamera{});if(!checkpoint.camera){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(cp.save.terrain.activeSide)/2;}
        const auto view=candidate.renderSavedBuildings(camera);
        if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved||!cp.resourcesCurrent())return false;
        if(publicationProbe_)publicationProbe_("checkpoint_prepared");swapPrepared(candidate);error_.clear();return true;
    }catch(const std::exception&){return false;}
}

bool AppMapSurface::prepareBoundCityPlayback(const OriginalWorldBoundSource& source,const OriginalWorldPolicy& policy,const AppCitySessionState& session,bool replay,const OriginalCombinedProcessInputs* played,bool loadGroundHypothesis){
    try{
        std::string error;if(source.binding.legacyRevision!=source.save.snapshotRevision||source.binding.payloadDigest!=originalWorldDigest(source.payload.data(),source.payload.size())||!verifyOriginalWorldBinding(root_,source.binding,error)){error_=error.empty()?"world_source_context_mismatch":error;return false;}
        AppMapSurface candidate(root_,spriteCache_);candidate.publicationProbe_=publicationProbe_;
        if(!candidate.prepareCityPlaybackCandidate(source.save,source.payload,played?*played:policy.initial,&session,replay,loadGroundHypothesis)){error_=candidate.error_;return false;}
        if(!verifyOriginalWorldBinding(root_,source.binding,error)){error_=error;return false;}
        candidate.playback_->worldSource=source.binding;candidate.playback_->worldPolicy=policy;
        candidate.playback_->v1Eligible=source.checkpointEligible;candidate.playback_->loadHypotheses=loadGroundHypothesis;
        if(publicationProbe_)publicationProbe_("bound_source_prepared");swapPrepared(candidate);error_.clear();return true;
    }catch(const std::exception& e){error_=e.what();return false;}
}
static std::optional<std::array<int32_t,22>> savedCashGiftDivisors(const OriginalWorldBoundSource& source){
    if(!source.save.layers.figures)return std::nullopt;
    auto baseline=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    if(!originalBuildingSavedCityContext(source.payload,source.save.sizeOffset,*baseline)||
       !originalBuildingSavedEmpireStates(source.payload,source.save.layers.figures->end,baseline.get(),true)||!baseline->trade)return std::nullopt;
    std::array<int32_t,22> values{};
    for(size_t n=0;n<values.size();++n){const auto value=baseline->trade->partners[n].cashGiftDivisor;
        if(!value)return std::nullopt;values[n]=*value;}
    return values;
}
static bool sameTraderLedgers(const OriginalFigureSavedServices& a,const OriginalFigureSavedServices& b){
    if(bool(a.traderLedgers)!=bool(b.traderLedgers))return false;
    if(!a.traderLedgers)return true;
    for(size_t n=0;n<a.traderLedgers->size();++n){const auto& x=a.traderLedgers->at(n);const auto& y=b.traderLedgers->at(n);
        if(x.sold!=y.sold||x.purchased!=y.purchased||x.soldGoods!=y.soldGoods||
           x.purchasedGoods!=y.purchasedGoods||x.income!=y.income||x.expense!=y.expense)return false;}
    return true;
}
// V1 predates these SAV-backed counters. Omit them only when they still
// equal the bound source; the live state is never changed by export.
static bool v1FigureCounters(OriginalFigureSavedServices& services,const OriginalFigureSavedServices& baseline,bool restore){
    if(restore){
        services.arsonCounters=baseline.arsonCounters;services.muggings=baseline.muggings;
        services.traderLedgerCursor=baseline.traderLedgerCursor;services.traderLedgers=baseline.traderLedgers;
        if(services.population&&baseline.population){services.population->theftsMonth=baseline.population->theftsMonth;services.population->theftsYear=baseline.population->theftsYear;}
        return true;
    }
    if(!sameTraderLedgers(services,baseline))return false;
    if(services.traderLedgerCursor!=baseline.traderLedgerCursor||
       (services.arsonCounters&&services.arsonCounters!=baseline.arsonCounters)||services.muggings!=baseline.muggings||
       (services.population&&(!baseline.population||services.population->theftsMonth!=baseline.population->theftsMonth||services.population->theftsYear!=baseline.population->theftsYear)))return false;
    services.traderLedgerCursor.reset();services.traderLedgers.reset();services.arsonCounters.reset();services.muggings={};
    if(services.population){services.population->theftsMonth=0;services.population->theftsYear=0;}
    return true;
}
static std::optional<OriginalFigureSavedServices> savedFigureCounters(const OriginalWorldBoundSource& source){
    auto services=originalFigureSavedServices(source.payload,source.save.terrainOffset);
    if(!services)return std::nullopt;
    services->population=originalFigureSavedPopulation(source.payload,source.save.sizeOffset);
    services->arsonCounters=originalFigureSavedArsonCounters(source.payload,source.save.sizeOffset);
    if(!services->population||!services->arsonCounters)return std::nullopt;
    return services;
}
static bool v1WorldFigureCounters(OriginalCombinedState& city,OriginalFigureUpdateContext* initial,const OriginalFigureSavedServices& baseline,bool restore){
    if(city.figures.services&&!v1FigureCounters(*city.figures.services,baseline,restore))return false;
    if(city.buildingContext&&city.buildingContext->figureServices&&!v1FigureCounters(*city.buildingContext->figureServices,baseline,restore))return false;
    if(initial&&initial->services&&!v1FigureCounters(*initial->services,baseline,restore))return false;
    return true;
}
// V1 has no trader transaction fields. Only omit them when the bound SAV has
// the same figure identity and values; restore those source values on load.
static bool v1TraderFields(OriginalCombinedState& city,OriginalFigureUpdateContext* initial,const OriginalFigureProfile& source,bool restore){
    if(source.slots.size()!=2000)return false;
    const auto visit=[&](OriginalFigure& f){
        const bool trader=f.type==45||f.type==46;
        const bool represented=f.traderLedgerIndex||f.traderSold||f.traderTransactionMode||f.traderTransactionTimer;
        if(!trader)return true;
        // V1 does not mark that a dead slot's source fields were omitted.
        // Do not clear nonzero state which a subsequent load cannot identify.
        if(!f.alive)return !represented;
        if(f.slot>=source.slots.size())return false;const auto& b=source.slots[f.slot];
        if(b.slot!=f.slot||b.type!=f.type||(f.alive&&!b.alive)||b.faction!=f.faction||
           b.allocationSerial!=f.allocationSerial||b.recordOffset!=f.recordOffset)return false;
        if(restore){f.traderLedgerIndex=b.traderLedgerIndex;f.traderSold=b.traderSold;
            f.traderTransactionMode=b.traderTransactionMode;f.traderTransactionTimer=b.traderTransactionTimer;}
        else {if(f.traderLedgerIndex!=b.traderLedgerIndex||f.traderSold!=b.traderSold||
                    f.traderTransactionMode!=b.traderTransactionMode||f.traderTransactionTimer!=b.traderTransactionTimer)return false;
            f.traderLedgerIndex=0;f.traderSold=0;f.traderTransactionMode=0;f.traderTransactionTimer=0;}
        return true;};
    for(auto& [slot,f]:city.figures.figures){(void)slot;if(!visit(f))return false;}
    if(city.buildingContext&&city.buildingContext->figures)for(auto& f:*city.buildingContext->figures)if(!visit(f))return false;
    if(initial)for(auto& [slot,f]:initial->figures){(void)slot;if(!visit(f))return false;}
    return true;
}
// HYPOTHESIS(legacy-trader-ledger-cursor): old App checkpoints never retained
// C0591C and constructed every trader with index zero. In ordinary mode, only
// when every live trader uses zero and rows 1..99 are empty, use the first
// empty, unheld row. Strict loads leave the cursor unknown.
static std::optional<uint32_t> legacyTraderLedgerCursor(const OriginalCombinedState& city){
    if(!city.figures.services||!city.figures.services->traderLedgers)return std::nullopt;
    bool zeroInUse=false;
    for(const auto& [slot,f]:city.figures.figures){(void)slot;if(f.alive&&(f.type==45||f.type==46)){
        if(f.traderLedgerIndex!=0)return std::nullopt;zeroInUse=true;}}
    const auto empty=[](const OriginalFigureSavedServices::TraderLedger& l){
        return !l.sold&&!l.purchased&&!l.income&&!l.expense&&
            std::all_of(l.soldGoods.begin(),l.soldGoods.end(),[](auto v){return v==0;})&&
            std::all_of(l.purchasedGoods.begin(),l.purchasedGoods.end(),[](auto v){return v==0;});};
    for(size_t n=1;n<100;++n)if(!empty(city.figures.services->traderLedgers->at(n)))return std::nullopt;
    return !zeroInUse&&empty(city.figures.services->traderLedgers->at(0))?0u:1u;
}
// A source-kind1 N0 checkpoint can recover the SAV cursor exactly if the
// represented ledgers and all live trader identities still match its source.
static std::optional<uint32_t> sourceTraderLedgerCursor(const OriginalCombinedState& saved,const OriginalCombinedState& source){
    if(!saved.figures.services||!source.figures.services||!saved.figures.services->traderLedgers||
       !source.figures.services->traderLedgers||!source.figures.services->traderLedgerCursor||
       *source.figures.services->traderLedgerCursor>=100||!sameTraderLedgers(*saved.figures.services,*source.figures.services))return std::nullopt;
    const auto matches=[](const auto& left,const auto& right){
        for(const auto& [slot,f]:left)if(f.alive&&(f.type==45||f.type==46)){
            const auto it=right.find(slot);if(it==right.end())return false;const auto& other=it->second;
            if(!other.alive||other.type!=f.type||other.allocationSerial!=f.allocationSerial||other.recordOffset!=f.recordOffset||
               other.traderLedgerIndex!=f.traderLedgerIndex||other.traderSold!=f.traderSold||
               other.traderTransactionMode!=f.traderTransactionMode||other.traderTransactionTimer!=f.traderTransactionTimer)return false;
        }return true;};
    if(!matches(saved.figures.figures,source.figures.figures)||!matches(source.figures.figures,saved.figures.figures))return std::nullopt;
    return source.figures.services->traderLedgerCursor;
}
std::optional<OriginalWorldSnapshot> AppMapSurface::worldSnapshot(std::string& error)const{
    if(playback_&&!playback_->v1Eligible){error="world_source_context_required";return std::nullopt;}
    if(playback_&&playback_->playerConstruction){error="world_player_construction_unsupported";return std::nullopt;}
    if(!playback_||!playback_->worldSource){error="world_source_context_required";return std::nullopt;}
    // Read and verify the source once for capture and all V1 omissions.
    const auto source=bindOriginalWorldSource(root_,playback_->worldSource->source.relative,error,true);
    if(!source)return std::nullopt;
    auto out=captureWorld(error,&*source);if(!out)return std::nullopt;
    // Omit a known divisor only when this SAV reconstructs the same value.
    if(out->city.buildingContext&&out->city.buildingContext->trade){
        const auto baseline=savedCashGiftDivisors(*source);
        if(!baseline){if(error.empty())error="world_v1_cash_gift_source";return std::nullopt;}
        auto& partners=out->city.buildingContext->trade->partners;
        for(size_t n=0;n<22;++n){auto& value=partners[n].cashGiftDivisor;
            if(value&&*value!=baseline->at(n)){error="world_v1_cash_gift_divisor_changed";return std::nullopt;}
            value.reset();}}
    const auto counters=savedFigureCounters(*source);
    if(!counters){if(error.empty())error="world_v1_figure_counter_source";return std::nullopt;}
    if(!v1WorldFigureCounters(out->city,out->continuation.initialFigures?&*out->continuation.initialFigures:nullptr,*counters,false)){
        error="world_v1_figure_counters_changed";return std::nullopt;}
    if(!source->save.layers.figures||!v1TraderFields(out->city,out->continuation.initialFigures?&*out->continuation.initialFigures:nullptr,*source->save.layers.figures,false)){
        error="world_v1_trader_state_changed";return std::nullopt;}
    error=originalWorldCheckpointValueIssue(*out);if(!error.empty())return std::nullopt;return out;
}
std::optional<OriginalAppWorld> AppMapSurface::appWorld(std::string& error)const{
    if(!canSaveAppWorld()){error="world_source_context_required";return std::nullopt;}
    auto world=captureWorld(error);if(!world)return std::nullopt;
    OriginalAppWorld out;out.world=std::move(*world);
    const auto& p=*playback_;out.loadHypotheses=p.loadHypotheses;out.campaign=p.campaign;out.victoryProceeded=p.victoryProceeded;
    out.opening=p.openingBinding;out.sourceKind=out.opening?2:1;
    if(p.playerConstruction)out.construction=OriginalPlayerBuiltScene{
        p.seed,p.buildings.footprints,p.buildings.liveTypeCounts,p.buildings.slotTypes,p.buildings.liveSizedRecords};
    error=originalAppWorldIssue(out);if(!error.empty())return std::nullopt;return out;
}
bool AppMapSurface::canSaveAppWorld()const{
    return playback_&&savedBuildings_&&!playback_->recordReplay&&(playback_->worldSource||playback_->openingBinding)&&playback_->worldPolicy;
}
std::optional<OriginalWorldSnapshot> AppMapSurface::captureWorld(std::string& error,const OriginalWorldBoundSource* verifiedSource)const{
    try{
        if(!playback_||!savedBuildings_||(!playback_->worldSource&&!playback_->openingBinding)||!playback_->worldPolicy){error="world_source_context_required";return std::nullopt;}
        const auto& p=*playback_;
        if(p.openingBinding){if(!verifyOriginalCampaignOpening(root_,*p.openingBinding,error))return std::nullopt;}
        else if(verifiedSource){
            const auto& expected=*p.worldSource;const auto& actual=verifiedSource->binding;
            const auto same=[](const OriginalWorldFileBinding& a,const OriginalWorldFileBinding& b){return a.relative==b.relative&&a.bytes==b.bytes&&a.digest==b.digest;};
            if(expected.schema!=actual.schema||expected.contract!=actual.contract||expected.legacyRevision!=actual.legacyRevision||
               expected.payloadDigest!=actual.payloadDigest||!same(expected.source,actual.source)||expected.resources.size()!=actual.resources.size()||
               !std::equal(expected.resources.begin(),expected.resources.end(),actual.resources.begin(),same)){
                error="world_binding_content_changed";return std::nullopt;}
        }else if(!verifyOriginalWorldBinding(root_,*p.worldSource,error))return std::nullopt;
        OriginalWorldSnapshot out;out.commitRevision=p.worldRevision;
        out.source=p.openingBinding?p.openingBinding->assets:*p.worldSource;out.policy=*p.worldPolicy;
        out.city=p.chained?p.chainCombined:p.combined;
        if(out.city.buildingContext)out.city.buildingContext->genericMonumentStages.clear();
        const auto& actual=p.chained?p.chainInitial:p.initial;
        // The complete value copies must have the same authoritative pool.
        original_world_codec_detail::Writer a,b;a.v2=b.v2=true;a.value(actual.figures);b.value(out.city.figures.figures);if(a.bytes!=b.bytes){error="world_active_figure_alias";return std::nullopt;}
        out.marketBases=p.marketBases;for(auto& row:out.marketBases)row.second=originalMarketKnownBaseAt(row.second,out.city.figures.figures.at(row.first));
        out.terrain={terrain_,state_};out.scene.shown=*savedBuildings_;out.scene.selections=p.chainSelections;out.scene.phases=p.chainPhases;
        auto& c=out.continuation;c.controller=p.worldController;if(!p.chained)c.initialFigures=p.initial;c.chained=p.chained;c.admission=p.chained?p.chainAdmission:p.session.admissionClock;c.clocks=p.chained?p.chainClocks:p.session.animationClock;c.session=p.session;
        c.buildingDraws=p.buildingDraws;c.figureDrawCells=p.figureDrawCells;c.updates=p.updates;c.frames=p.frames_;c.draws=p.draws_;c.advances=p.advances_;c.reselections=p.reselections_;c.preyDeaths=p.preyDeaths_;c.preyCollections=p.preyCollections_;
        out.ledger=p.identities.persistent();out.notifications=p.notifications.persistent();out.camera=lastPlaybackCamera_;error.clear();return out;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
uint64_t AppMapSurface::worldRevision()const{return playback_?playback_->worldRevision:0;}
bool AppMapSurface::restoreWorldSnapshot(const OriginalWorldSnapshot& s,std::string& error){
    try{
        error=originalWorldCheckpointValueIssue(s);if(!error.empty())return false;
        if(!verifyOriginalWorldBinding(root_,s.source,error))return false;
        const auto source=bindOriginalWorldSource(root_,s.source.source.relative,error);if(!source)return false;
        if(source->binding.source.digest!=s.source.source.digest||source->binding.payloadDigest!=s.source.payloadDigest||
           source->binding.resources.size()!=s.source.resources.size()){error="world_restore_source_changed";return false;}
        AppMapSurface candidate(root_,spriteCache_);const auto& save=source->save;
        // Pure saved-scene composition: no originalFigurePostLoadContext,
        // population recount, RNG, constructors, callbacks or date update.
        if(!candidate.selectSavedBuildings(save.terrain,save.buildings,save.layers.ground?&*save.layers.ground:nullptr,0,save.layers.figures?&*save.layers.figures:nullptr)){error="world_restore_seed_scene";return false;}
        auto p=std::make_unique<Playback>();p->save=save;p->figures=*save.layers.figures;p->buildings=save.buildings;p->seed=*candidate.savedBuildings_;
        p->general=candidate.archives_.at(2).index;p->terrainArchive=candidate.archives_.at(3).index;
        for(uint32_t slot:{14u,17u,26u,38u,39u,40u}){
            if(slot==26&&!originalHasSavedNuWa(p->figures))continue;
            const auto found=candidate.archives_.find(slot);
            if(found==candidate.archives_.end()){error="world_restore_archive";return false;}
            p->archives.emplace(slot,found->second.index);p->refs.emplace(slot,&p->archives.at(slot));
        }
        std::vector<uint8_t> text;if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,text)){error="world_restore_model";return false;}p->buildingModelText=std::string(text.begin(),text.end());const auto employment=parseOriginalBuildingEmployment(p->buildingModelText);if(!employment){error="world_restore_model";return false;}p->employment=*employment;
        if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,text)){error="world_restore_model";return false;}p->figureModelText=std::string(text.begin(),text.end());p->resourceRoot=root_.resolve("");
        for(const auto& row:candidate.archives_){const auto& name=row.second.companion;auto index=std::filesystem::path(name);index.replace_extension(".sg3");for(const auto& path:{name,index.string()}){std::error_code ec;const auto size=std::filesystem::file_size(path,ec);if(ec){error="world_restore_resource_stamp";return false;}const auto time=std::filesystem::last_write_time(path,ec);if(ec){error="world_restore_resource_stamp";return false;}p->resourceStamps.emplace(path,Playback::ResourceStamp{size,time});}}
        p->initial=s.continuation.initialFigures?*s.continuation.initialFigures:s.city.figures;p->combined=s.city;p->chained=s.continuation.chained;
        if(p->combined.buildingContext&&p->combined.buildingContext->resourceGrowth&&
           !originalBindResourceImageBases(*p->combined.buildingContext->resourceGrowth,p->terrainArchive,true)){
            error="world_restore_resource_image_bases";return false;}
        // V1 snapshots predate Grid15 resource permissions. Their bound city
        // SAV supplies the post-load baseline. In this city the modeled
        // events can remove a block or change the current-faction relation.
        if(p->combined.buildingContext&&p->combined.buildingContext->trade){
            auto& context=*p->combined.buildingContext;
            auto baseline=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
            if(!originalBuildingSavedCityContext(source->payload,save.sizeOffset,*baseline)||
               !originalBuildingSavedEmpireStates(source->payload,p->figures.end,baseline.get(),true)){
                error="world_restore_empire_permissions";return false;
            }
            auto& trade=*context.trade;
            for(size_t n=0;n<trade.partners.size();++n){trade.partners[n].access=baseline->trade->partners[n].access;
                trade.partners[n].cashGiftDivisor=baseline->trade->partners[n].cashGiftDivisor;}
            for(size_t n=0;n<trade.partners.size();++n){
                const auto& before=baseline->trade->partners[n];const auto& after=trade.partners[n];
                const auto faction=baseline->statistics->currentFaction;
                if(((before.blocked^after.blocked)&4)||before.enabled!=after.enabled||
                   before.relations[faction].previousState!=after.relations[faction].previousState)
                    originalBuildingRefreshCityAccess(trade,n,faction);
            }
        }
        const auto counters=savedFigureCounters(*source);
        if(!counters){error="world_restore_figure_counter_source";return false;}
        v1WorldFigureCounters(p->combined,&p->initial,*counters,true);
        if(!save.layers.figures||!v1TraderFields(p->combined,&p->initial,*save.layers.figures,true)){
            error="world_restore_v1_trader_identity";return false;}
        bindGenericMonumentStages(root_,p->combined,p->buildings);
        if(p->chained){p->chainInitial=p->combined.figures;p->chainCombined=p->combined;}
        p->process=s.policy.initial;p->v1Eligible=true;return publishRestoredWorld(candidate,std::move(p),s,error);
    }catch(const std::exception& e){error=e.what();return false;}
}
std::optional<OriginalAppWorld> AppMapSurface::savedCityContinuationWorld(const std::string& campaignRelativePath,
    unsigned targetMission,const std::string& sourceCheckpointPath,const AppCitySessionState& session,std::string& error)const{
    try{
        const auto fail=[&](const char* reason)->std::optional<OriginalAppWorld>{error=reason;return std::nullopt;};
        if(targetMission>=10)return fail("campaign_mission_out_of_range");
        if(!originalWorldRelative(campaignRelativePath)||std::filesystem::path(campaignRelativePath).parent_path()!="Campaigns"||
           std::filesystem::path(campaignRelativePath).extension()!=".pak")return fail("campaign_source_identity");
        std::vector<uint8_t> package;
        const auto asset=original_world_binding_detail::file(root_,campaignRelativePath,error,&package,128u<<20);
        if(!asset)return std::nullopt;
        const auto mission=originalCampaignMissionData(package,targetMission,&error,&root_);
        if(!mission)return std::nullopt;
        if(!mission->savedCitySource)return fail("campaign_saved_city_not_continuation");

        const auto bytes=readOriginalWorldCheckpointFile(sourceCheckpointPath,root_.configuredDirectory(),error);
        if(!bytes)return std::nullopt;
        auto source=decodeOriginalAppWorld(*bytes,error);
        if(!source)return std::nullopt;
        if(!source->campaign||source->campaign->relativePath!=campaignRelativePath)
            return fail("campaign_saved_city_wrong_campaign");
        if(source->campaign->currentMission!=*mission->savedCitySource)
            return fail("campaign_saved_city_wrong_mission");
        if(source->opening&&source->opening->assets.source.digest!=asset->digest)
            return fail("campaign_source_changed");

        auto& world=source->world;
        auto& continuation=world.continuation;
        auto& city=world.city;
        const auto revision=std::max(world.commitRevision,worldRevision());
        if(revision==UINT64_MAX)return fail("world_commit_revision_exhausted");
        if(session.randomHistory.cursor>=100||!city.figures.services||!city.figures.goods)
            return fail("campaign_saved_city_session");
        // The checkpoint supplies the city pools and RNG words. The App
        // session owns the process clocks, search cursors and CRT state.
        continuation.session=session;
        continuation.admission=session.admissionClock;
        continuation.clocks=session.animationClock;
        city.process.cityClocks=session.cityClocks;
        city.process.crtRandom=session.crtRandom;
        city.process.wildlifeCounter=session.wildlifeCounter;
        city.process.wildlifePeriod=session.wildlifePeriod;
        city.figures.crtRandom=session.crtRandom;
        city.figures.crtRandomCalls=session.crtRandomCalls;
        city.figures.watchMaximum=session.watchMaximum;
        city.figures.inspectorMaximum=session.inspectorMaximum;
        city.figures.goods->storageSearch=session.storageSearch;
        city.figures.goods->industrySearch=session.industrySearch;
        city.figures.services->randomHistory=session.randomHistory;
        if(!originalCampaignRebindSavedCity(city,*mission,targetMission,error))return std::nullopt;
        city.buildingContext->goods=city.figures.goods;
        continuation.session.randomHistory=*city.process.randomHistory;
        if(!source->loadHypotheses)city.process.diplomacyShortRoutes.reset();
        if(continuation.initialFigures)continuation.initialFigures=city.figures;
        continuation.controller={};
        const auto notices=AppCityNotifications::fromSaved(*city.scenarioMessages);
        if(!notices)return fail("campaign_notifications");
        world.notifications=notices->persistent();
        world.commitRevision=revision+1;
        source->campaign->currentMission=targetMission;
        source->victoryProceeded=false;
        source->pendingFireNotices=0;
        if(source->opening){
            // A v2 campaign binding records the active mission. Its MAP
            // baseline follows the PAK link on restore. Mission-zero entry
            // has no outgoing services, so the required transition value
            // for a nonzero binding records its zeroed entry grid.
            source->opening->mission=targetMission;
            if(!source->opening->transition)
                source->opening->transition=OriginalCampaignEntryServices{0,0,std::vector<uint32_t>(OriginalTerrainState::cells)};
        }
        error=originalAppWorldIssue(*source);
        if(!error.empty())return std::nullopt;
        return source;
    }catch(const std::exception& e){error=e.what();return std::nullopt;}
}
bool AppMapSurface::openSavedCityContinuation(const std::string& campaignRelativePath,unsigned targetMission,
    const std::string& sourceCheckpointPath,const AppCitySessionState& session,std::string& error){
    const auto world=savedCityContinuationWorld(campaignRelativePath,targetMission,sourceCheckpointPath,session,error);
    return world&&restoreAppWorld(*world,world->world.city.process,error);
}
// Restore only a continuous, authored chain. A stale slot or a mislabeled
// checkpoint must not rebind its saved progress to an unrelated goal list.
static bool validXiaCarry(const std::vector<uint8_t>& package,const OriginalCampaignIdentity& active,
    unsigned origin,const OriginalCampaignMission& selected,const OriginalCombinedState& city,std::string& error){
    error="world_restore_xia_carry";
    if(!originalXiaCarryRange(active,origin)||!originalXiaCarryMission(selected))return false;
    for(unsigned n=origin+1;n<active.currentMission;++n){
        const auto link=originalCampaignMissionData(package,n);
        if(!link||!originalXiaCarryMission(*link))return false;
    }
    const auto goals=originalCampaignActiveGoals(selected,active.currentMission);
    if(!goals||!city.activeGoals||!std::equal(goals->begin(),goals->end(),city.activeGoals->begin(),city.activeGoals->end(),
        [](const auto& a,const auto& b){return a.kind==b.kind&&a.selector==b.selector&&a.target==b.target;}))return false;
    error.clear();return true;
}
// A demolition changes the building inputs first. The combined simulation
// copies its own slots back over those inputs at the start of every update.
// Keep the inactive slot until the normal allocator reuses its identity.
static void retirePlayerSlot(OriginalCombinedState& city,size_t slot){
    auto& c=*city.buildingContext;
    auto& b=city.buildings.at(slot).state;
    auto& link=city.figures.buildings->at(slot);
    // A paused game can be saved before the next figure pass. Retire
    // both copies of each shared field now, including occupied houses.
    // Preserve fields updated by figures since the last building pass.
    b.inputs.alive=link.alive=0;
    b.inputs.houseInUse=link.accepting=0;
    b.inputs.enabled=link.destinationEnabled=0;
    if(originalBuildingIsHouse(b.building.type))
        b.inputs.residents=link.residents=c.buildingInputs->at(slot).residents;
    c.buildingInputs->at(slot)=b.inputs;
    if(c.buildingLinks)(*c.buildingLinks)[slot]=link;
    city.postFigureRegistry.at(slot).live0x04=0;
    if(originalBuildingIsHouse(b.building.type)&&city.figures.services&&city.figures.services->population&&c.populationTotal){
        city.figures.services->population->total=*c.populationTotal;
        if(c.populationPeak)city.figures.services->population->peak=*c.populationPeak;
    }
}

// Older App saves could still contain a live one-cell ruin after a player
// cleared it. Require the demolition record and a different terrain owner.
// An actual ruin still on the map, or a slot reused for a new building,
// must retain its current identity.
static void retireClearedRuins(OriginalCombinedState& city){
    if(!city.buildingContext||!city.figures.buildings)return;
    auto& c=*city.buildingContext;
    if(!c.disasters||!c.terrainOwners||!c.buildingInputs||!c.cropBase)return;
    for(auto slot:c.disasters->destroyedBuildings){
        auto found=city.buildings.find(slot);
        if(found==city.buildings.end())continue;
        const auto& b=found->second.state;
        if(b.building.type!=161||b.building.size!=1||!b.inputs.alive)continue;
        const size_t cell=*c.cropBase+228u*b.building.y+b.building.x;
        if(cell>=c.terrainOwners->size()||c.terrainOwners->at(cell)==slot)continue;
        c.buildingInputs->at(slot).alive=0;
        retirePlayerSlot(city,slot);
    }
}

bool AppMapSurface::restoreAppWorld(const OriginalAppWorld& a,const OriginalCombinedProcessInputs& played,std::string& error){
    try{
        error=originalAppWorldIssue(a);if(!error.empty())return false;const auto& s=a.world;
        AppMapSurface candidate(root_,spriteCache_);
        bool v1Eligible=false;
        std::optional<unsigned> savedCitySource;
        std::optional<OriginalCampaignReligionFlags> campaignReligion;
        std::optional<std::array<uint8_t,22>> diplomacyRoutes,previousDiplomacyRoutes,legacyDiplomacyRoutes;
        const auto bindDiplomacyRoutes=[&](const OriginalCampaignMission& mission){
            if(!a.loadHypotheses)return;
            previousDiplomacyRoutes=originalCampaignShortDiplomacyRoutes(mission);
            diplomacyRoutes=originalCampaignShortDiplomacyRoutes(mission,false,a.campaign?&*a.campaign:nullptr);
            legacyDiplomacyRoutes=originalCampaignShortDiplomacyRoutes(mission,true);
        };
        std::optional<std::array<int32_t,22>> legacyCashGiftDivisors;
        std::optional<std::vector<uint8_t>> legacyReligionSource;
        if(a.opening){
            if(!verifyOriginalCampaignOpening(root_,*a.opening,error))return false;
            const auto& binding=*a.opening;
            std::vector<uint8_t> bytes;
            if(!detail::readFile(root_.resolve(binding.assets.source.relative),128u<<20,bytes)){error="campaign_asset_read";return false;}
            const auto selected=originalCampaignMissionData(bytes,a.campaign->currentMission,nullptr,&root_);
            if(!selected){error="world_restore_campaign_mission";return false;}
            if(binding.mission!=a.campaign->currentMission){
                if(!validXiaCarry(bytes,*a.campaign,binding.mission,*selected,s.city,error))return false;
            }
            savedCitySource=selected->savedCitySource;
            const auto mapMission=savedCitySource.value_or(binding.mission);
            const bool hasOrigin=mapMission!=a.campaign->currentMission;
            const auto sourceMission=hasOrigin?originalCampaignMission(bytes,mapMission,nullptr,&root_):std::nullopt;
            if(hasOrigin&&!sourceMission){error="world_restore_campaign_mission";return false;}
            const auto* mission=sourceMission?&*sourceMission:&*selected;
            if(a.loadHypotheses){
                const auto stream=originalCampaignColdEmpireStream(*mission);
                auto baseline=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
                baseline->statistics.emplace();baseline->statistics->currentFaction=mission->faction;
                if(stream&&originalBuildingSavedEmpireStates(*stream,0,baseline.get())&&baseline->trade){
                    std::array<int32_t,22> values{};bool complete=true;
                    for(size_t n=0;n<values.size();++n){const auto v=baseline->trade->partners[n].cashGiftDivisor;
                        if(!v){complete=false;break;}values[n]=*v;}
                    if(complete)legacyCashGiftDivisors=values;}}
            bindDiplomacyRoutes(*selected);
            const auto empire=originalCampaignEmpireStartupData(mission->empirePayload);
            campaignReligion=empire?originalCampaignReligionFlags(empire->scenario):std::nullopt;
            const auto first=originalCampaignMission(bytes,0,nullptr,&root_);
            if(!campaignReligion||!first||first->mapPayload.size()<56+1479){error="world_restore_campaign_religion";return false;}
            legacyReligionSource=std::vector<uint8_t>(first->mapPayload.begin()+56,first->mapPayload.begin()+56+1479);
            if(!mapMission){
                OriginalMapSource source{OriginalMapSourceKind::PakCity,binding.assets.source.relative,"",mission->mapPart,mapMission};
                if(!candidate.prepareCampaignOpening(source,binding.difficulty,binding.missionClock,played,binding.initialSession,s.policy)){
                    error=candidate.error_;return false;
                }
                if(hasOrigin){
                    candidate.playback_->campaign=a.campaign;
                    candidate.playback_->openingBinding=binding;
                }
            }else{
                const auto fresh=originalCampaignBoundTransitionCity(*mission,binding);
                auto profile=fresh?originalCampaignFreshFigureProfile(*fresh):std::nullopt;
                if(!profile){error="world_restore_transition_inputs";return false;}
                profile->factionModels=s.city.figures.factionModels;profile->empireTraders.emplace();
                if(!candidate.selectSavedBuildings(fresh->terrain,fresh->buildings,&fresh->ground,0,&*profile)){error=candidate.error_;return false;}
                auto entry=std::make_unique<Playback>();
                entry->save.snapshotRevision=binding.assets.legacyRevision;entry->save.terrain=fresh->terrain;entry->save.layers.ground=fresh->ground;
                entry->figures=std::move(*profile);entry->buildings=fresh->buildings;entry->seed=*candidate.savedBuildings_;
                entry->campaign=a.campaign;entry->openingBinding=binding;entry->initial=s.city.figures;entry->process=played;
                entry->employment=s.city.figures.buildingEmployment;entry->resourceRoot=root_.resolve("");
                if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,bytes)){error="world_restore_building_model";return false;}
                entry->buildingModelText.assign(bytes.begin(),bytes.end());
                if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,bytes)){error="world_restore_figure_model";return false;}
                entry->figureModelText.assign(bytes.begin(),bytes.end());
                if(!candidate.bindCampaignFigureArchives(*entry)||!candidate.finishPlaybackPreparation(std::move(entry))){error=candidate.error_;return false;}
            }
            candidate.playback_->missionStructures=cityMissionStructureFlags(selected->scenario);
        }else{
            if(!verifyOriginalWorldBinding(root_,s.source,error))return false;
            const auto source=bindOriginalWorldSource(root_,s.source.source.relative,error,true);if(!source)return false;
            if(source->binding.payloadDigest!=s.source.payloadDigest||source->binding.legacyRevision!=s.source.legacyRevision){error="world_restore_source_changed";return false;}
            // HYPOTHESIS(legacy-cash-gift-divisor): old source-kind1 v2 worlds
            // omitted this field; the bound SAV supplies its baseline in normal mode.
            if(a.loadHypotheses)legacyCashGiftDivisors=savedCashGiftDivisors(*source);
            if(!candidate.prepareCityPlaybackCandidate(source->save,source->payload,played,&s.continuation.session,false,a.loadHypotheses)){
                error=candidate.error_;return false;
            }
            v1Eligible=source->checkpointEligible;
            // A pre-fix SAV import may contain the old Scenario6 prefix
            // instead of its nested flags. As for PAK, only repair a
            // non-boolean signature that matches the bound file exactly.
            if(source->save.sizeOffset>=28&&source->save.sizeOffset<=source->payload.size()&&
               source->payload.size()-(source->save.sizeOffset-28)>=1479){
                const auto begin=source->payload.begin()+source->save.sizeOffset-28;
                legacyReligionSource.emplace(begin,begin+1479);
                campaignReligion=originalCampaignReligionFlags(*legacyReligionSource);
            }
            const auto& sourceCampaign=candidate.playback_->campaign;
            if(a.campaign&&sourceCampaign&&a.campaign->relativePath==sourceCampaign->relativePath&&
               a.campaign->currentMission!=sourceCampaign->currentMission){
                std::vector<uint8_t> package;
                if(!detail::readFile(root_.resolve(a.campaign->relativePath),128u<<20,package)){
                    error="campaign_asset_read";return false;
                }
                const auto selected=originalCampaignMissionData(package,a.campaign->currentMission,nullptr,&root_);
                const bool carried=originalXiaCarryRange(*a.campaign,sourceCampaign->currentMission);
                if(carried&&!selected){error="world_restore_campaign_mission";return false;}
                if(carried&&!validXiaCarry(package,*a.campaign,sourceCampaign->currentMission,*selected,s.city,error))return false;
                if(selected&&(carried||selected->savedCitySource==sourceCampaign->currentMission)){
                    legacyReligionSource.reset();
                    candidate.playback_->history.clear();candidate.playback_->savedMenus.clear();
                    savedCitySource=selected->savedCitySource;
                    bindDiplomacyRoutes(*selected);
                    candidate.playback_->campaign=a.campaign;
                    candidate.playback_->missionStructures=cityMissionStructureFlags(selected->scenario);
                    v1Eligible=false;
                }
            }
        }
        auto p=std::move(candidate.playback_);const auto& id=p->campaign;
        if(id.has_value()!=a.campaign.has_value()||(id&&(id->relativePath!=a.campaign->relativePath||id->currentMission!=a.campaign->currentMission))){error="world_restore_campaign_identity";return false;}
        const auto sourceCursor=!a.opening&&!s.continuation.updates?sourceTraderLedgerCursor(s.city,p->combined):std::nullopt;
        p->initial=s.continuation.initialFigures?*s.continuation.initialFigures:s.city.figures;p->combined=s.city;p->chained=s.continuation.chained;
        if(p->combined.figures.services&&!p->combined.figures.services->traderLedgerCursor){
            const auto cursor=sourceCursor?sourceCursor:a.loadHypotheses?legacyTraderLedgerCursor(p->combined):std::nullopt;
            if(cursor){
                p->combined.figures.services->traderLedgerCursor=*cursor;
                if(p->combined.buildingContext&&p->combined.buildingContext->figureServices){
                    auto& other=p->combined.buildingContext->figureServices->traderLedgerCursor;
                    if(other&&*other!=*cursor){error="world_restore_trader_ledger_alias";return false;}
                    if(!other)other=*cursor;
                }
                if(p->initial.services&&!p->initial.services->traderLedgerCursor)p->initial.services->traderLedgerCursor=*cursor;
            }
        }
        // HYPOTHESIS(legacy-cash-gift-divisor): old campaign checkpoints omitted
        // Grid15+3AB4; restore the bound mission's authored value in normal mode.
        if(legacyCashGiftDivisors&&p->combined.buildingContext&&p->combined.buildingContext->trade)
            for(size_t n=0;n<22;++n){auto& value=p->combined.buildingContext->trade->partners[n].cashGiftDivisor;
                if(!value)value=legacyCashGiftDivisors->at(n);}
        const auto& savedDiplomacyRoutes=p->combined.process.diplomacyShortRoutes;
        if(savedDiplomacyRoutes&&diplomacyRoutes&&savedDiplomacyRoutes!=diplomacyRoutes&&
           savedDiplomacyRoutes!=previousDiplomacyRoutes&&savedDiplomacyRoutes!=legacyDiplomacyRoutes){
            error="campaign_diplomacy_routes_changed";return false;
        }
        p->combined.process.diplomacyShortRoutes=diplomacyRoutes;
        if(campaignReligion&&legacyReligionSource&&p->combined.buildingContext&&p->combined.buildingContext->religion)
            originalCampaignRepairLegacyReligion(*p->combined.buildingContext->religion,*legacyReligionSource,*campaignReligion);
        if(p->combined.buildingContext&&p->combined.buildingContext->resourceGrowth&&
           !originalBindResourceImageBases(*p->combined.buildingContext->resourceGrowth,p->terrainArchive,true)){
            error="world_restore_resource_image_bases";return false;}
        if(!bindPalaceFoundationDurations(root_,p->combined)||
           (p->combined.palaceWork&&!candidate.loadPalaceArchive())){error="palace_foundation_asset_inputs";return false;}
        if(a.construction)retireClearedRuins(p->combined);
        if(a.opening&&p->campaign)bindXiaOpeningGoods(p->combined,*p->campaign);
        if(p->campaign)bindCampaignFoodStatistics(p->combined);
        if(a.construction){
            if(p->combined.buildingContext){for(const auto& b:a.construction->footprints){
                if(b.type==53)originalBuildingRepairDuplicateMillGoods(*p->combined.buildingContext,b.slot);
                else if(b.type==58)originalBuildingRepairPlayerStationRoad(*p->combined.buildingContext,b.slot);
            }}
            if(a.opening)restorePlayerMarketLimits(p->combined,p->buildings);
            restorePlayerMarketMovement(p->combined,p->initial,p->buildings,a.construction->footprints);
            restorePlayerWorshipExits(p->combined);
            const auto& built=*a.construction;p->playerConstruction=true;p->seed=built.seed;
            p->buildings.footprints=built.footprints;p->buildings.slotTypes=built.slotTypes;
            p->buildings.liveTypeCounts=built.liveTypeCounts;p->buildings.liveSizedRecords=built.liveSizedRecords;
            // Older player-built farms were saved before the field lookup was bound.
            if(p->combined.figures.buildings){
                originalFigureBindCropRegistry(built.slotTypes,*p->combined.figures.buildings);
                // HYPOTHESIS(legacy-player-station-trader): earlier App builds omitted
                // this constructor field and never wrote it; restore their null value.
                for(const auto& b:built.footprints)if(b.type==58){
                    auto it=p->combined.figures.buildings->find(b.slot);
                    if(it!=p->combined.figures.buildings->end()&&!it->second.currentTrader)it->second.currentTrader=0;
                    if(p->combined.buildingContext&&p->combined.buildingContext->buildingLinks){
                        auto& links=*p->combined.buildingContext->buildingLinks;auto found=links.find(b.slot);
                        if(found!=links.end()&&!found->second.currentTrader)found->second.currentTrader=0;}}
                if(p->combined.buildingContext&&p->combined.buildingContext->buildingLinks)
                    originalFigureBindCropRegistry(built.slotTypes,*p->combined.buildingContext->buildingLinks);
                p->initial.buildings=p->combined.figures.buildings;
            }
        }
        bindGenericMonumentStages(root_,p->combined,p->buildings);
        if(p->chained){p->chainInitial=p->combined.figures;p->chainCombined=p->combined;}
        p->v1Eligible=v1Eligible;p->loadHypotheses=a.loadHypotheses;p->victoryProceeded=a.victoryProceeded;
        return publishRestoredWorld(candidate,std::move(p),s,error);
    }catch(const std::exception& e){error=e.what();return false;}
}
bool AppMapSurface::publishRestoredWorld(AppMapSurface& candidate,std::unique_ptr<Playback> p,const OriginalWorldSnapshot& s,std::string& error){
    const auto ids=OriginalKernelIdentities::restore(s.ledger,s.city.figures.figures,error);if(!ids)return false;const auto notices=AppCityNotifications::restore(s.notifications,*s.city.scenarioMessages);if(!notices){error="world_restore_notifications";return false;}
    p->identities=*ids;p->notifications=*notices;if(!p->openingBinding)p->worldSource=s.source;p->worldPolicy=s.policy;p->worldRevision=s.commitRevision;p->marketBases=s.marketBases;
    const auto& c=s.continuation;p->worldController=c.controller;p->session=c.session;p->buildingDraws=c.buildingDraws;p->figureDrawCells=c.figureDrawCells;p->chainAdmission=c.admission;p->chainClocks=c.clocks;p->chainSelections=s.scene.selections;p->chainPhases=s.scene.phases;
    p->updates=c.updates;p->frames_=c.frames;p->draws_=c.draws;p->advances_=c.advances;p->reselections_=c.reselections;p->preyDeaths_=c.preyDeaths;p->preyCollections_=c.preyCollections;
    const auto side=p->save.terrain.activeSide;
    // Check pixels before installing the playback: this render must not touch
    // the camera, the revision or the saved-camera effect viewport.
    candidate.terrain_=s.terrain.map;candidate.state_=s.terrain.state;candidate.savedBuildings_=s.scene.shown;
    // Older player checkpoints can lack the placement for an occupied
    // house after an unrelated demolition. Recover only that lost drawing
    // from the still-owned seed plot, without advancing the paused city.
    if(p->playerConstruction&&p->combined.buildingContext&&p->combined.buildingContext->disasters&&
       !p->combined.buildingContext->disasters->destroyedBuildings.empty()&&p->combined.figures.cropBase){
        auto& shown=*candidate.savedBuildings_;
        for(const auto& plot:p->seed.placed){
            const auto& old=plot.footprint;
            if(!originalBuildingIsHouse(old.type)||p->chainSelections.count(old.slot))continue;
            const auto found=p->combined.buildings.find(old.slot);
            if(found==p->combined.buildings.end())continue;
            const auto& b=found->second.state;
            const auto& f=b.building;
            if((b.inputs.alive!=1&&b.inputs.alive!=3)||!b.inputs.residents||!originalBuildingIsHouse(f.type)||
               f.x!=old.x||f.y!=old.y||old.size!=f.size||(old.type<11)!=(f.type<11)||
               std::any_of(shown.placed.begin(),shown.placed.end(),[&](const auto& item){
                   return item.footprint.slot==old.slot;
               }))continue;
            const auto parts=bindOriginalBuildingComponents(f,"DATA/China_General.sg3",p->general);
            if(!parts||parts->size()!=1||parts->front().binding.physicalId<201)continue;
            auto repaired=plot;repaired.footprint=f;repaired.components=*parts;repaired.binding=parts->front().binding;
            const auto& owners=p->combined.figures.buildingOwners;
            std::vector<size_t> cells;
            for(unsigned y=0;y<originalFootprintHeight(f);++y)for(unsigned x=0;x<originalFootprintWidth(f);++x){
                const size_t cell=*p->combined.figures.cropBase+(f.y+y)*228+f.x+x;
                if(cell<owners.size()&&owners[cell]==f.slot)cells.push_back(cell);
            }
            if(cells.size()!=size_t(originalFootprintWidth(f))*originalFootprintHeight(f))continue;
            for(auto cell:cells)shown.surface.image.at(cell)=(repaired.binding.tileset<<14)|(repaired.binding.physicalId-201);
            p->chainSelections.emplace(f.slot,repaired);shown.placed.push_back(std::move(repaired));
        }
    }
    auto camera=s.camera.value_or(OriginalMapCamera{});if(!s.camera){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(side)/2;}
    const auto view=candidate.renderSavedBuildings(camera);if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved){error="world_restore_pixels";return false;}
    if(p->openingBinding){if(!verifyOriginalCampaignOpening(root_,*p->openingBinding,error))return false;}
    else if(!verifyOriginalWorldBinding(root_,s.source,error))return false;
    candidate.playback_=std::move(p);candidate.lastPlaybackCamera_=s.camera;
    if(publicationProbe_)publicationProbe_("world_before_publish");swapPrepared(candidate);error_.clear();error.clear();return true;
}
std::optional<OriginalKernelHandle> AppMapSurface::cityFigureHandle(size_t slot)const{return playback_?playback_->identities.handle(slot):std::nullopt;}
bool AppMapSurface::cityFigureHandleCurrent(const OriginalKernelHandle& handle)const{return playback_&&playback_->identities.matches(handle);}
AppMapSurface::AppMapSurface(ResourceRoot root,std::shared_ptr<SG3SpriteCache> cache):root_(std::move(root)),spriteCache_(std::move(cache)){}
AppMapSurface::~AppMapSurface()=default;
void AppMapSurface::swapPrepared(AppMapSurface& other) noexcept {
    static_assert(std::is_nothrow_swappable<OriginalMapTerrain>::value,"terrain commit must not throw");
    static_assert(std::is_nothrow_swappable<decltype(savedBuildings_)>::value,"scene commit must not throw");
    discardConstructionUndo();other.discardConstructionUndo();
    using std::swap;swap(terrain_,other.terrain_);state_.swap(other.state_);savedBuildings_.swap(other.savedBuildings_);archives_.swap(other.archives_);playback_.swap(other.playback_);lastPlaybackCamera_.swap(other.lastPlaybackCamera_);
}
bool AppMapSurface::prepareCityPlayback(const OriginalSaveResult& save,const std::vector<uint8_t>& payload,
    const OriginalCombinedProcessInputs& process,const AppCitySessionState* session,bool replay,bool loadGroundHypothesis){
    try {AppMapSurface candidate(root_,spriteCache_);candidate.publicationProbe_=publicationProbe_;
        if(!candidate.prepareCityPlaybackCandidate(save,payload,process,session,replay,loadGroundHypothesis)){error_=candidate.error_;return false;}
        if(publicationProbe_)publicationProbe_("load_prepared");swapPrepared(candidate);error_.clear();return true;
    }catch(const std::exception&){return false;}
}
// Only the private SAV preparation candidate holds original Figure7 place
// ordinals. Runtime dispatch, queued replies and restored .emworld figures
// already use faction IDs. Never convert those or rewrite the source profile.
static bool bindImportedTradeEnvoys(const OriginalFigureProfile& raw,const OriginalSavedTradePlaces& places,
                                    OriginalFigureUpdateContext& initial,OriginalCombinedState& city){
    if(!city.buildingContext||!city.buildingContext->statistics)return false;
    const int me=city.buildingContext->statistics->currentFaction;
    for(const auto& f:raw.slots){
        if(!originalSavedWaitingEnvoy(f))continue;
        if(f.faction!=me)return false;
        const auto target=places.find(f.emissaryPayload[0]);
        if(target==places.end()||target->second==me)return false;
        for(auto* context:{&initial,&city.figures}){
            auto it=context->figures.find(f.slot);
            if(it==context->figures.end()||it->second.type!=44||it->second.emissaryPayload!=f.emissaryPayload)return false;
            it->second.emissaryPayload[0]=target->second;
        }
    }
    return true;
}
bool AppMapSurface::prepareCityPlaybackCandidate(const OriginalSaveResult& save,const std::vector<uint8_t>& payload,
    const OriginalCombinedProcessInputs& process,const AppCitySessionState* session,bool recordReplay,bool loadGroundHypothesis){
    clear();
    auto playback=std::make_unique<Playback>();
    playback->recordReplay=recordReplay;
    std::string buildingText;
    std::optional<size_t> canalParts;
    auto definitions=loadMonumentDefinitions(root_,canalParts);
    if(!preparePostLoadInputs(save,payload,playback->archives,playback->refs,playback->initial,playback->employment,buildingText,definitions?&*definitions:nullptr,loadGroundHypothesis)){
        error_="SAV 城市时序输入不完整；播放未准备";return false;}
    if(!savedBuildings_||save.status!=OriginalSaveStatus::LoadedSnapshot){error_="SAV 快照场景不可用";return false;}
    const auto& figures=*save.layers.figures;const auto& ground=*save.layers.ground;
    if(session){
        playback->session=*session;
        auto& initial=playback->initial;
        initial.watchMaximum=session->watchMaximum;initial.inspectorMaximum=session->inspectorMaximum;
        initial.crtRandomCalls=session->crtRandomCalls;
        initial.goods->storageSearch=session->storageSearch;initial.goods->industrySearch=session->industrySearch;
    }
    auto combined=originalCombinedSavedState(playback->initial,save.buildings,payload,save.terrainOffset,save.sizeOffset,process);
    if(!combined){error_="combined saved building inputs";return false;}
    std::vector<size_t> vacantHouses;
    if(!normalizeVacantHouses(*combined,playback->initial,*savedBuildings_,vacantHouses)){error_="vacant house links";return false;}
    std::vector<uint8_t> speechBytes;
    if(!detail::readFile(root_.resolve("EmperorText.eng"),8u*1024u*1024u,speechBytes)){error_="combined speech groups";return false;}
    OriginalSavedTradePlaces tradePlaces;
    if(!originalCombinedBindBuildingServices(*combined,save.buildings,figures,payload,save.terrainOffset,save.sizeOffset,
        ground,*savedBuildings_,archives_.at(2).index,archives_.at(3).index,buildingText,originalBuildingSpeechCounts(speechBytes),&tradePlaces)){
        error_="combined saved city services";return false;}
    if(loadGroundHypothesis&&combined->buildingContext){
        auto& c=*combined->buildingContext;
        // HYPOTHESIS(saved-phase38-desirability): a SAV can resume
        // between calculating influence and applying it. The first
        // update still uses the pre-load ruin penalties. Recompute the
        // transient grid without modifying imported terrain or counters.
        if(combined->phase==38&&!c.desirability){
            auto scratch=std::make_unique<OriginalBuildingUpdateContext>(c);
            if(originalBuildingDesirabilityStep(*scratch)==OriginalBuildingUpdateBlocker::None)
                c.desirability=std::move(scratch->desirability);
        }
        // HYPOTHESIS(saved-ruin-flags): DATA1024 reload clears 0x1000
        // on the four new Xia III ruins. Subsequent influence calculations
        // no longer include their extra penalty. Keep movement sampling
        // separate and leave live disaster creation unchanged.
        for(const auto& [slot,b]:combined->buildings){
            const auto& f=b.state.building;
            // Preserve the original state until the normal lifecycle pass.
            // Replaying demolition here would charge or displace people twice.
            if(c.disasters&&originalSavedCollapsedHouse(c,f,b.state.inputs))
                c.disasters->destroyedBuildings.push_back(slot);
            if(f.type!=161||f.size!=1||!f.imageInputs||
               (b.state.inputs.alive!=1&&b.state.inputs.alive!=3))continue;
            const size_t at=f.imageInputs->gridIndex;
            if(at>=ground.owner.size()||ground.owner[at]!=slot||
               combined->figures.terrain.at(at)!=0x1088u)continue;
            combined->figures.terrain[at]=playback->initial.terrain.at(at)=0x88u;
            c.terrain->at(at)=c.resourceGrowth->surface.terrain.at(at)=0x88u;
            savedBuildings_->surface.terrain.at(at)=terrain_.flags.at(at)=0x88u;
        }
    }
    if(!bindImportedTradeEnvoys(figures,tradePlaces,playback->initial,*combined)){
        error_="SAV 的贸易使节目的地无法核实";return false;}
    playback->initial.buildings=combined->figures.buildings;
    normalizeVacantHouseServices(*combined,vacantHouses);
    bindSentimentTaxTable(root_,*combined);
    bindSavedMonuments(root_,*combined,save.buildings,std::move(definitions),canalParts);
    if(!combined->scenarioMessages){error_="app_scenario_messages_required";return false;}
    const auto notifications=AppCityNotifications::fromSaved(*combined->scenarioMessages);
    if(!notifications){error_="app_saved_notifications_invalid";return false;}
    playback->notifications=*notifications;
    playback->history=appCitySavedHistory(payload);
    // Market6: 544FF2 and 545002 load +178 and +17C. 5460DC
    // reads group 188 at the saved indices, skipping the -1 seasoning.
    for(const auto& f:save.buildings.footprints)if((f.type==59||f.type==60)&&f.imageInputs){
        size_t at=f.recordOffset;
        if(at>payload.size()||payload.size()-at<6)continue;
        const auto tag=detail::u16(payload.data()+at);at+=2;
        if(tag==0xffff)at+=4+detail::u16(payload.data()+at+2);
        else if(tag<0x8000)continue;
        if(at>payload.size()||payload.size()-at<182+266||detail::u16(payload.data()+at)!=5)continue;
        const auto* tail=payload.data()+at+182;
        if(detail::u16(tail+216)!=6)continue;
        const int dish=originalBuildingI32(detail::u32(tail+254)),seasoning=originalBuildingI32(detail::u32(tail+258));
        if(dish<0||dish>=135||seasoning< -1||seasoning>=135)continue;
        for(unsigned i=0;i<6;++i)if(detail::u32(tail+134+14*i)==28)
            playback->savedMenus[f.slot]={dish,seasoning,originalBuildingI32(detail::u32(tail+242)),
                detail::u32(tail+138+14*i),f.x,f.y};
    }
    playback->resourceRoot=root_.resolve("");playback->buildingModelText=buildingText;
    std::vector<uint8_t> figureModel;if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,figureModel))return false;
    playback->figureModelText=std::string(figureModel.begin(),figureModel.end());
    if(std::any_of(playback->initial.figures.begin(),playback->initial.figures.end(),[](const auto& row){return row.second.alive&&(row.second.type==24||row.second.type==25);})){
        emperor::file_io::research::GoalLimits limits;limits.enable_homage=limits.enable_trading=limits.enable_yearly=limits.enable_population=true;
        const auto goals=emperor::file_io::research::walk_city19_housing_goals({payload.data(),std::min(payload.size(),size_t(16384))},limits);
        if(goals.completed_members!=10||goals.pending.present){error_="kernel_market_base_goal_prefix";return false;}
        const auto prefix=evidenceFigurePrefix(payload,save.buildings.tableEnd,save.terrainOffset,goals.cache.size()+4000+save.buildings.declaredClasses);
        if(!prefix.complete||prefix.completed!=2000){error_="kernel_market_base_pool_prefix";return false;}
        for(const auto& row:prefix.records)if(row.field(22).value_or(0)&&(row.field(18)==24||row.field(18)==25)){
            OriginalMarketKnownBase base{save.snapshotRevision,row};error_=originalMarketKnownBaseIssue(base);if(!error_.empty())return false;
            playback->marketBases.emplace(row.slot,std::move(base));}
    }
    playback->process=process;playback->save=save;playback->figures=figures;playback->buildings=save.buildings;
    playback->campaign=originalSavedCampaignIdentity(payload,save.sizeOffset);
    constexpr size_t scenarioBack=28,scenarioBytes=1479;
    if(playback->campaign&&save.sizeOffset>=scenarioBack&&save.sizeOffset<=payload.size()&&
       payload.size()-(save.sizeOffset-scenarioBack)>=scenarioBytes)
        playback->missionStructures=cityMissionStructureFlags(payload.data()+save.sizeOffset-scenarioBack,scenarioBytes);
    playback->seed=*savedBuildings_;playback->combined=std::move(*combined);
    return finishPlaybackPreparation(std::move(playback));
}
bool AppMapSurface::prepareCampaignOpening(const OriginalMapSource& source,unsigned difficulty,uint32_t missionClock,
    const OriginalCombinedProcessInputs& process,const AppCitySessionState& session,const OriginalWorldPolicy& policy){
    try{
        if(source.kind!=OriginalMapSourceKind::PakCity||source.mission!=0){error_="campaign_first_mission_required";return false;}
        std::vector<uint8_t> bytes;
        auto binding=bindOriginalCampaignOpening(root_,source.relativePath,0,difficulty,missionClock,session,bytes,error_);
        if(!binding)return false;
        const auto mission=originalCampaignMission(bytes,0,&error_,&root_);
        if(!mission)return false;
        if(mission->mapPart!=source.partIndex){error_="campaign_mission_binding";return false;}
        AppMapSurface candidate(root_,spriteCache_);
        if(!candidate.loadGeneralArchive()||!candidate.loadGroundArchives()){error_=candidate.error_;return false;}
        auto p=std::make_unique<Playback>();
        if(!detail::readFile(root_.resolve("Model/EmperorFigureModels.txt"),100000,bytes)){error_="campaign_figure_model";return false;}
        p->figureModelText.assign(bytes.begin(),bytes.end());
        if(!detail::readFile(root_.resolve("Model/EmperorBuildingModels.txt"),1048576,bytes)){error_="campaign_building_model";return false;}
        p->buildingModelText.assign(bytes.begin(),bytes.end());
        if(!detail::readFile(root_.resolve("EmperorText.eng"),8u*1024u*1024u,bytes)){error_="campaign_speech_groups";return false;}
        auto start=originalCampaignColdStart(*mission,0,difficulty,missionClock,process,session,p->figureModelText,p->buildingModelText,
            candidate.archives_.at(2).index,candidate.archives_.at(3).index,originalBuildingSpeechCounts(bytes),error_);
        if(!start)return false;
        if(!start->services.buildingContext){error_="campaign_city_services";return false;}
        std::optional<size_t> canalParts;
        auto definitions=loadMonumentDefinitions(root_,canalParts);
        start->services.buildingContext->monumentDefinitions=definitions;
        const auto& fresh=start->fresh;
        if(!candidate.selectSavedBuildings(fresh.terrain,fresh.buildings,&fresh.ground,0,&start->profile)){
            error_=candidate.error_;return false;
        }
        auto city=originalCampaignColdCombined(*start,*mission,difficulty,*candidate.savedBuildings_,error_);
        if(!city)return false;
        city->process.diplomacyShortRoutes=originalCampaignShortDiplomacyRoutes(*mission);
        if(!city->buildingContext||city->figures.buildingEmployment.empty()||!city->scenarioMessages){error_="campaign_city_services";return false;}
        const auto notifications=AppCityNotifications::fromSaved(*city->scenarioMessages);
        if(!notifications){error_="campaign_notifications";return false;}
        bindSavedMonuments(root_,*city,fresh.buildings,std::move(definitions),canalParts);
        bindSentimentTaxTable(root_,*city);
        p->resourceRoot=root_.resolve("");p->notifications=*notifications;
        p->employment=city->figures.buildingEmployment;
        if(!candidate.bindCampaignFigureArchives(*p)){error_=candidate.error_;return false;}
        p->loadHypotheses=true;
        p->campaign=OriginalCampaignIdentity{source.relativePath,0};
        bindXiaOpeningGoods(*city,*p->campaign);
        bindCampaignFoodStatistics(*city);
        p->missionStructures=cityMissionStructureFlags(mission->scenario);
        p->save.snapshotRevision=binding->assets.legacyRevision;
        p->openingBinding=std::move(binding);p->worldPolicy=policy;
        p->process=city->process;p->session=session;
        if(city->process.randomHistory)p->session.randomHistory=*city->process.randomHistory;
        p->save.terrain=fresh.terrain;p->save.layers.ground=fresh.ground;
        p->figures=std::move(start->profile);p->buildings=fresh.buildings;
        p->seed=*candidate.savedBuildings_;p->initial=city->figures;p->combined=std::move(*city);
        if(!candidate.finishPlaybackPreparation(std::move(p))){error_=candidate.error_;return false;}
        const int middle=int(fresh.terrain.activeSide)/2;
        if(!candidate.focusCityDrawOnCell(middle,middle)){error_="campaign_opening_view";return false;}
        if(!verifyOriginalCampaignOpening(root_,*candidate.playback_->openingBinding,error_))return false;
        if(publicationProbe_)publicationProbe_("load_prepared");
        swapPrepared(candidate);error_.clear();return true;
    }catch(const std::exception&){error_="campaign_opening_exception";return false;}
}
bool AppMapSurface::bindCampaignFigureArchives(Playback& p){
    for(uint32_t slot:{14u,17u,38u,39u,40u}){
        const auto archive=archives_.find(slot);
        if(archive==archives_.end()){error_="campaign_figure_archive";return false;}
        p.archives.emplace(slot,archive->second.index);p.refs.emplace(slot,&p.archives.at(slot));
    }
    return true;
}
bool AppMapSurface::finishPlaybackPreparation(std::unique_ptr<Playback> playback){
    playback->general=archives_.at(2).index;playback->terrainArchive=archives_.at(3).index;
    for(const auto& row:archives_){const auto& path=row.second.companion;auto indexPath=std::filesystem::path(path);indexPath.replace_extension(".sg3");
        for(const auto& name:{path,indexPath.string()}){std::error_code error;const auto bytes=std::filesystem::file_size(name,error);if(error){error_="kernel_resource_stamp_required";return false;}
            const auto time=std::filesystem::last_write_time(name,error);if(error){error_="kernel_resource_stamp_required";return false;}playback->resourceStamps.emplace(name,Playback::ResourceStamp{bytes,time});}}
    for(const auto& p:playback->seed.placed)if(p.components.size()==1&&p.binding.physicalId<=playback->general.sprites.size()&&
        playback->general.sprites[p.binding.physicalId-1].animationSpriteCount&&
        originalBuildingAnimationEnabled(p.footprint,&playback->employment)==true)playback->buildingDraws.push_back(p.footprint.slot);
    const unsigned side=playback->save.terrain.activeSide,origin=(228-side)/2;
    for(unsigned diagonal=0;diagonal<2*side-1;++diagonal)
        for(unsigned x=0;x<side;++x)if(diagonal>=x&&diagonal-x<side)
            playback->figureDrawCells.push_back((origin+diagonal-x)*228+origin+x);
    const auto identities=OriginalKernelIdentities::loaded(playback->initial.figures,error_);if(!identities)return false;playback->identities=*identities;
    playback_=std::move(playback);
    return true;
}
AppCityTimelineStep AppMapSurface::advanceCityPlayback(const OriginalSceneTimelineFrame& frame){
    try{return advanceCityPlaybackCandidate(frame);}catch(const std::exception&){AppCityTimelineStep out;out.updates=cityPlaybackUpdates();out.refusedUpdate=out.updates+1;out.refusal="kernel_publication_exception";return out;}
}
AppCityTimelineStep AppMapSurface::advanceCityPlaybackCandidate(const OriginalSceneTimelineFrame& supplied){
    AppCityTimelineStep out;
    if(!playback_){out.refusal="city_playback_not_prepared";return out;}
    auto& p=*playback_;
    if(p.worldRevision==UINT64_MAX){out.refusal="world_commit_revision_exhausted";out.updates=p.updates;return out;}
    auto frame=supplied;frame.buildingDraws=p.buildingDraws;frame.figureDrawCells=p.figureDrawCells;
    frame.captureFigureSharedState=false;
    frame.combinedProcess.reset(); //the snapshot seed already carries the initial process state
    const bool chain=p.chained;
    // The batch path always replays from the saved snapshot scene, so a chained
    // step must present the same snapshot placement set (disaster ruins are
    // rebuilt by install from the carried combined state, never re-seeded here)
    // with the previous selection and carried draw phases applied to it.
    auto input=p.seed;
    if(chain){
        input.surface.terrain=p.chainInitial.terrain;
        for(auto& q:input.placed){
            const auto selected=p.chainSelections.find(q.footprint.slot);
            if(selected!=p.chainSelections.end()){q.footprint=selected->second.footprint;
                q.binding=selected->second.binding;q.drawX=selected->second.drawX;q.drawY=selected->second.drawY;
                q.components=selected->second.components;}
            const auto phase=p.chainPhases.find(q.footprint.slot);
            if(phase!=p.chainPhases.end()&&q.footprint.animationInputs)q.footprint.animationInputs->phase=phase->second;
        }
    }
    OriginalSceneTimeline result;
    if(chain)result=originalSceneTimeline(p.chainInitial,p.refs,input,p.general,&p.employment,
        p.chainAdmission,p.chainClocks,{frame},&p.chainCombined);
    else result=originalSceneTimeline(p.initial,p.refs,input,p.general,&p.employment,
        p.session.admissionClock,p.session.animationClock,{frame},&p.combined);
    if(!result.complete||!result.context||!result.combinedState){
        out.updates=p.updates;out.refusedUpdate=p.updates+1;
        out.refusal=result.refusal.empty()?"timeline_unknown_refusal":result.refusal;return out;
    }
    auto merged=std::move(result);
    if(chain){merged.updates+=p.updates;merged.frames+=p.frames_;merged.buildingDraws+=p.draws_;
        merged.buildingAdvances+=p.advances_;merged.buildingImageReselections+=p.reselections_;
        merged.preyDeaths+=p.preyDeaths_;merged.preyCollections+=p.preyCollections_;}
    // Capture only a complete candidate. Failed timeline/install leaves both
    // the rendered scene and the App process session at their committed state.
    auto session=p.session;
    const auto& f=*merged.context;const auto& process=merged.combinedState->process;
    if(!process.cityClocks||!process.randomHistory||!process.wildlifeCounter||!process.wildlifePeriod||
        !f.watchMaximum||!f.inspectorMaximum||!f.goods||!f.goods->storageSearch||!f.goods->industrySearch){
        out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="app_session_state_required";return out;
    }
    session.cityClocks=*process.cityClocks;session.randomHistory=*process.randomHistory;
    if(f.crtRandom)session.crtRandom=*f.crtRandom;
    session.crtRandomCalls=f.crtRandomCalls;session.wildlifeCounter=*process.wildlifeCounter;session.wildlifePeriod=*process.wildlifePeriod;
    session.watchMaximum=*f.watchMaximum;session.inspectorMaximum=*f.inspectorMaximum;
    session.storageSearch=*f.goods->storageSearch;session.industrySearch=*f.goods->industrySearch;
    session.admissionClock=merged.admissionClock;session.animationClock=merged.animationClock;
    auto notifications=p.notifications;
    if(!merged.combinedState->scenarioMessages||!notifications.observeCommitted(*merged.combinedState->scenarioMessages)){
        out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="app_generated_notifications_invalid";return out;
    }
    auto shown=input;
    if(!installOriginalSceneTimeline(shown,p.save.terrain,p.figures,p.refs,p.buildings,p.general,merged,&p.terrainArchive)){
        out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="timeline_install_refused";return out;
    }
    // Every allocation/copy/decode is completed before the first live write.
    auto nextInitial=*merged.context;auto nextCombined=*merged.combinedState;
    std::map<size_t,OriginalBuildingPlacement> nextSelections;
    for(const auto& q:shown.placed)nextSelections.emplace(q.footprint.slot,q);
    auto nextPhases=merged.buildingPhases;auto nextTerrain=merged.context->terrain;
    auto nextFrames=p.frames;if(p.recordReplay){
        if(frame.farmerClockCaptured)frame.farmerClockReads=*frame.farmerClockCaptured;
        if(frame.marketClockCaptured)frame.marketClockReads=*frame.marketClockCaptured;
        frame.farmerClockSample={};frame.farmerClockCaptured.reset();frame.marketClockSample={};frame.marketClockCaptured.reset();nextFrames.push_back(std::move(frame));}
    std::string identityError;const auto nextIdentities=p.identities.advanced(nextInitial.figures,nextInitial.allocationEvents,identityError);
    if(!nextIdentities){out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal=identityError;return out;}
    auto identities=*nextIdentities;
    if(!p.resourcesCurrent()){out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="kernel_resource_binding_changed";return out;}
    if(publicationProbe_)publicationProbe_("before_pixels");
    OriginalMapCamera camera=integerSceneCamera(lastPlaybackCamera_.value_or(OriginalMapCamera{}));if(!lastPlaybackCamera_||camera.width<1||camera.height<1){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(p.save.terrain.activeSide)/2;}
    auto nextMap=terrain_;nextMap.flags=nextTerrain;
    const auto tiles=buildingSceneTilesets(true);
    const auto& a=archives_.at(2);if(spriteCache_)spriteCache_->beginFrame();
    const auto view=renderOriginalBuildingScene(nextMap,shown,a.index,a.companion,camera,-1,tiles,spriteCache_.get());
    if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved){out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="kernel_candidate_pixels_refused";return out;}
    if(!p.resourcesCurrent()){out.updates=p.updates;out.refusedUpdate=p.updates+1;out.refusal="kernel_resource_binding_changed";return out;}
    if(publicationProbe_)publicationProbe_("before_publish");
    static_assert(std::is_nothrow_copy_assignable<AppCitySessionState>::value,"session commit");
    static_assert(std::is_nothrow_move_assignable<OriginalFigureUpdateContext>::value,"figure commit");
    static_assert(std::is_nothrow_move_assignable<OriginalCombinedState>::value,"world commit");
    static_assert(std::is_nothrow_move_assignable<AppCityNotifications>::value,"notification commit");
    static_assert(std::is_nothrow_move_assignable<OriginalKernelIdentities>::value,"identity commit");
    static_assert(std::is_nothrow_move_assignable<OriginalBuildingScene>::value,"scene commit");
    p.chainInitial=std::move(nextInitial);p.chainCombined=std::move(nextCombined);p.chainSelections.swap(nextSelections);p.chainPhases.swap(nextPhases);p.frames.swap(nextFrames);
    p.chainAdmission=merged.admissionClock;p.chainClocks=merged.animationClock;p.chained=true;
    p.updates=merged.updates;p.frames_=merged.frames;p.draws_=merged.buildingDraws;p.advances_=merged.buildingAdvances;
    p.reselections_=merged.buildingImageReselections;p.preyDeaths_=merged.preyDeaths;p.preyCollections_=merged.preyCollections;
    // A raw Figure7 base belongs to a generation, never to a reused slot.
    for(auto it=p.marketBases.begin();it!=p.marketBases.end();){
        const auto prior=p.identities.handle(it->first);
        if(!prior||!identities.matches(*prior))it=p.marketBases.erase(it);
        else ++it;
    }
    p.session=session;p.notifications=std::move(notifications);p.identities=std::move(identities);
    terrain_.flags.swap(nextTerrain);*savedBuildings_=std::move(shown);
    ++p.worldRevision;discardConstructionUndo();out.complete=true;out.updates=p.updates;return out;
}
std::optional<std::array<int32_t,9>> AppMapSurface::cityLaborPriorities() const {
    if(!playback_)return std::nullopt;const auto& p=*playback_;const auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext||!city.buildingContext->cityEmployment)return std::nullopt;
    std::array<int32_t,9> result{};for(unsigned n=0;n<9;++n)result[n]=city.buildingContext->cityEmployment->rows[n].priority;
    return result;
}
std::optional<int32_t> AppMapSurface::adjustCityLaborPriority(unsigned category,int direction){
    try {
        if(category>=9||(direction!=1&&direction!=-1)||!playback_||!savedBuildings_||playback_->recordReplay||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent()||pendingCampaignChoice()!=AppCampaignChoice::None)return std::nullopt;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings||!city.figures.goods)return std::nullopt;
        auto& c=*city.buildingContext;if(!c.cityEmployment||!c.buildingInputs||!c.buildings||!c.buildingLinks||!c.goods)return std::nullopt;
        // Figure updates can leave the building pass cache one frame behind.
        // Start from the authoritative installed records before reallocating.
        for(const auto& [slot,b]:city.buildings){if(!c.buildingInputs->count(slot)||!c.buildings->count(slot))return std::nullopt;
            c.buildingInputs->at(slot)=b.state.inputs;c.buildings->at(slot)=b.state.building;}
        c.buildingLinks=city.figures.buildings;c.goods=city.figures.goods;
        auto& value=c.cityEmployment->rows[category].priority;
        if(value<0||value>5||(direction>0&&value==5)||(direction<0&&value==0))return std::nullopt;
        value+=direction;const int32_t result=value;
        // 40D250 calls 4F1590 and 4F19A0 on saved demands; the clone keeps
        // failed allocation atomic and leaves recorded clocks/inputs intact.
        if(originalBuildingEmploymentStep(c,true)!=OriginalBuildingUpdateBlocker::None)return std::nullopt;
        for(const auto& [slot,input]:*c.buildingInputs){
            if(!city.buildings.count(slot)||!city.figures.buildings->count(slot)||!c.buildingLinks->count(slot))return std::nullopt;
            auto& b=city.buildings.at(slot).state;b.inputs=input;
            auto& link=city.figures.buildings->at(slot);link.workers=input.workers;c.buildingLinks->at(slot).workers=input.workers;
            if(c.productionInputs&&c.productionInputs->count(slot)){c.productionInputs->at(slot).workers=input.workers;if(b.production)b.production->workers=input.workers;}
            if(b.building.animationInputs)b.building.animationInputs->workers=input.workers;
            if(c.buildings->at(slot).animationInputs)c.buildings->at(slot).animationInputs->workers=input.workers;
            if(city.figures.hunterLinks&&city.figures.hunterLinks->count(slot))city.figures.hunterLinks->at(slot).workers=input.workers;
        }
        const auto syncPlacement=[&](auto& placements){for(auto& placed:placements){const auto found=city.buildings.find(placed.footprint.slot);
            if(found!=city.buildings.end()&&placed.footprint.animationInputs)placed.footprint.animationInputs->workers=found->second.state.inputs.workers;}};
        syncPlacement(candidate->seed.placed);syncPlacement(scene.placed);
        for(auto& [slot,placed]:candidate->chainSelections)if(city.buildings.count(slot)&&placed.footprint.animationInputs)
            placed.footprint.animationInputs->workers=city.buildings.at(slot).state.inputs.workers;
        for(auto& footprint:candidate->buildings.footprints)if(city.buildings.count(footprint.slot)&&footprint.animationInputs)
            footprint.animationInputs->workers=city.buildings.at(footprint.slot).state.inputs.workers;
        for(unsigned n=0;n<9;++n){const auto priority=c.cityEmployment->rows[n].priority;
            c.goods->industryPriority[n]=priority;city.figures.goods->industryPriority[n]=priority;}
        city.process.shortageNotice=c.cityEmployment->shortageNotice;city.process.unemploymentNotice=c.cityEmployment->unemploymentNotice;
        candidate->chainInitial=city.figures;if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);*savedBuildings_=std::move(scene);return result;
    }catch(...){return std::nullopt;}
}
// Manual p.57 and EmperorMM: a city order on the commodity name, not a station policy.
bool AppMapSurface::setCityStockpile(unsigned resource,bool hold){
    try{
        const auto index=cityStockpileIndex(resource);
        const auto food=cityFoodStockpileIndex(resource);
        const auto bit=cityFinishedHoldBit(resource);
        if((!index&&!food&&resource!=24&&!bit)||!playback_||playback_->recordReplay||!playback_->loadHypotheses||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent()||
           pendingCampaignChoice()!=AppCampaignChoice::None)return false;
        const auto* city=cityPlaybackState();
        if(!city||!city->figures.goods||!city->figures.buildings||!city->buildingContext)return false;
        if(cityStockpiled(city->figures,resource)==hold)return true;
        if(food&&hold&&!cityPlainMillHoldAvailable(city->figures))return false;
        auto candidate=Playback::clone(*playback_);
        if(!candidate->chained){candidate->chainCombined=candidate->combined;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& figures=candidate->chainCombined.figures;
        if(bit)figures.finishedHolds=hold?figures.finishedHolds|bit:figures.finishedHolds&~bit;
        else if(resource==24)figures.silkStockpiled=hold;
        else if(food)figures.foodStockpiles[*food]=hold;
        else figures.stockpiles[*index]=hold;
        candidate->chainInitial=candidate->chainCombined.figures;
        if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);return true;
    }catch(...){return false;}
}
// Each switch belongs to the parent commodity, including duplicate stalls.
// SAV markets use 0 for an active order. Existing native markets may use 4.
// The supplier check (540970) suppresses new trips only for mode 1.
static std::optional<bool> marketOrder(const OriginalCombinedState& city,size_t slot,unsigned resource){
    if(!slot||!resource||resource>28||!city.buildingContext||!city.figures.goods||
       !city.figures.buildings||!city.figures.buildings->count(slot)||!city.buildings.count(slot))return std::nullopt;
    const auto& c=*city.buildingContext;
    const auto& parent=city.buildings.at(slot).state;
    const auto& base=parent.building;
    const auto& m=city.figures.buildings->at(slot);
    if((m.type!=59&&m.type!=60)||base.type!=m.type||base.slot!=slot||!base.imageInputs||
       (m.alive!=1&&m.alive!=3)||!m.marketStorage||m.marketStorage->size()!=6||
       !m.storagePolicy||!*m.storagePolicy||!c.goodsRecords||!base.imageInputs->marketOrientation)return std::nullopt;
    const auto policy=*m.storagePolicy;
    if(policy>=c.goodsRecords->size()||policy>=city.figures.goods->policies.size())return std::nullopt;
    const auto& record=c.goodsRecords->at(policy);
    const auto mode=record.mode[resource];
    if(!record.alive||record.owner!=int(slot)||(mode!=0&&mode!=1&&mode!=4)||
       city.figures.goods->policies[policy].accept[resource]!=mode)return std::nullopt;
    // The initial SAV frame has no building-pass copies. Check them as
    // soon as they exist, without requiring a tick just to edit an order.
    if(c.goods&&(policy>=c.goods->policies.size()||c.goods->policies[policy].accept[resource]!=mode))return std::nullopt;
    if(c.buildingLinks){
        if(!c.buildingLinks->count(slot))return std::nullopt;
        const auto& copy=c.buildingLinks->at(slot);
        if(copy.type!=m.type||copy.alive!=m.alive||copy.storagePolicy!=m.storagePolicy||
           copy.marketFoodPolicy!=m.marketFoodPolicy||copy.marketFoodGrade!=m.marketFoodGrade)return std::nullopt;
    }
    for(const auto& [id,b]:*city.figures.buildings)
        if(id!=slot&&(b.alive==1||b.alive==3)&&b.storagePolicy==policy)return std::nullopt;
    const auto& ids=base.imageInputs->marketStalls;
    const auto supports=[&](const auto& layout){
        if(!layout)return false;
        bool found=false;
        for(size_t n=0;n<layout->stalls.size();++n){
            const auto id=ids[n];
            const auto it=city.buildings.find(id);
            if(!id||it==city.buildings.end())continue;
            const auto& shop=it->second.state;
            const auto desc=originalMarketStallDescriptor(shop.building.type);
            if(!desc||desc->resource!=resource)continue;
            const auto [dx,dy]=layout->stalls[n];
            const auto bay=shop.inputs.stallResourceIndex;
            if(std::count(ids.begin(),ids.end(),id)!=1||shop.building.slot!=id||shop.building.size!=2||
               shop.building.x!=base.x+dx||shop.building.y!=base.y+dy||shop.inputs.parentSlot!=slot||
               (shop.inputs.alive!=1&&shop.inputs.alive!=3)||!bay||*bay<0||size_t(*bay)>=m.marketStorage->size()||
               m.marketStorage->at(size_t(*bay)).resource!=resource)return false;
            found=true;
        }
        return found;
    };
    const auto o=*base.imageInputs->marketOrientation;
    if(!(m.type==59?supports(originalPlayerMarketLayout(o)):supports(originalPlayerGrandMarketLayout(o))))return std::nullopt;
    return mode!=1;
}
std::optional<bool> AppMapSurface::marketBuying(size_t slot,unsigned resource) const {
    if(!playback_||playback_->recordReplay||!playback_->loadHypotheses||!cityPlaybackState())return std::nullopt;
    return marketOrder(*cityPlaybackState(),slot,resource);
}
std::optional<bool> AppMapSurface::marketFoodBuying(size_t slot) const {return marketBuying(slot,28);}
std::optional<SavedMarketFoodOrder> savedMarketFoodOrder(const OriginalCombinedState& city,size_t slot){
    if(!marketOrder(city,slot,28))return std::nullopt;
    const auto& m=city.figures.buildings->at(slot);
    if(m.type!=59||!m.marketFoodGrade||!m.marketFoodPolicy||*m.marketFoodGrade<1||
       *m.marketFoodGrade>*m.marketFoodPolicy||*m.marketFoodPolicy>3)return std::nullopt;
    return SavedMarketFoodOrder{*m.marketFoodGrade,*m.marketFoodPolicy};
}
std::optional<int> AppMapSurface::marketFoodMinimum(size_t slot) const {
    if(!playback_||playback_->recordReplay||!playback_->loadHypotheses||!cityPlaybackState())return std::nullopt;
    const auto order=savedMarketFoodOrder(*cityPlaybackState(),slot);
    return order?std::optional<int>(order->minimum):std::nullopt;
}
std::optional<int> AppMapSurface::marketFoodDesired(size_t slot) const {
    if(!marketFoodMinimum(slot))return std::nullopt;
    return cityPlaybackState()->figures.buildings->at(slot).marketFoodPolicy;
}
bool AppMapSurface::setMarketFoodBounds(size_t slot,int minimum,int desired){
    try{
        const auto old=marketFoodMinimum(slot);
        if(!old||minimum<1||minimum>desired||desired>3||playback_->worldRevision==UINT64_MAX||
           !playback_->resourcesCurrent()||pendingCampaignChoice()!=AppCampaignChoice::None)return false;
        if(*old==minimum&&marketFoodDesired(slot)==desired)return true;
        if(minimum!=1||desired!=3){
            for(const auto& entry:*cityPlaybackState()->figures.buildings){
                const auto& mill=entry.second;
                if(mill.type!=53||(mill.alive!=1&&mill.alive!=3))continue;
                if(!mill.storage)return false;
                for(const auto& bay:*mill.storage)
                    if(bay.amount&&(bay.resource==8||bay.resource==9))return false;
            }
        }
        auto candidate=Playback::clone(*playback_);
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;
        auto apply=[&](auto& m){m.marketFoodGrade=minimum;m.marketFoodPolicy=desired;};
        apply(city.figures.buildings->at(slot));
        if(city.buildingContext->buildingLinks)apply(city.buildingContext->buildingLinks->at(slot));
        candidate->chainInitial=city.figures;
        if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);return true;
    }catch(...){return false;}
}
bool AppMapSurface::setMarketFoodBuying(size_t slot,bool buying){return setMarketBuying(slot,28,buying);}
bool AppMapSurface::setMarketBuying(size_t slot,unsigned resource,bool buying){
    try{
        const auto current=marketBuying(slot,resource);
        if(!current||playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent()||
           pendingCampaignChoice()!=AppCampaignChoice::None)return false;
        if(*current==buying)return true;
        auto candidate=Playback::clone(*playback_);
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;
        const auto policy=*city.figures.buildings->at(slot).storagePolicy;
        const uint8_t mode=buying?0:1;
        city.figures.goods->policies.at(policy).accept[resource]=mode;
        auto& c=*city.buildingContext;
        if(c.goods)c.goods->policies.at(policy).accept[resource]=mode;
        c.goodsRecords->at(policy).mode[resource]=mode;
        candidate->chainInitial=city.figures;
        if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);return true;
    }catch(...){return false;}
}
// The entertainment square has its own +69 switch (48B950 / 48B960).
// Do not stop the adjacent shops or change the parent's employment.
static std::optional<size_t> marketStage(const OriginalCombinedState& city,size_t slot){
    if(!slot||!city.figures.buildings||!city.buildingContext||!city.buildings.count(slot))return std::nullopt;
    const auto& market=city.buildings.at(slot).state;
    if((market.building.type!=59&&market.building.type!=60)||
       (market.inputs.alive!=1&&market.inputs.alive!=3))return std::nullopt;
    std::optional<size_t> result;
    for(const auto& [id,b]:city.buildings){
        const auto& i=b.state.inputs;
        if(b.state.building.type!=71||i.parentSlot!=slot||(i.alive!=1&&i.alive!=3))continue;
        if(result||!i.hookIndustry||!city.figures.buildings->count(id))return std::nullopt;
        const auto& link=city.figures.buildings->at(id);
        const auto enabled=i.hookIndustry->at(0x69-4);
        if(link.type!=71||link.inspectorParent!=slot||enabled>1||link.entertainmentRoad!=enabled)return std::nullopt;
        result=id;
    }
    return result;
}
std::optional<bool> AppMapSurface::marketEntertainment(size_t slot) const {
    if(!playback_||playback_->recordReplay||!playback_->loadHypotheses||!cityPlaybackState())return std::nullopt;
    const auto& city=*cityPlaybackState();const auto stage=marketStage(city,slot);
    if(!stage)return std::nullopt;
    return *city.figures.buildings->at(*stage).entertainmentRoad!=0;
}
bool AppMapSurface::setMarketEntertainment(size_t slot,bool enabled){
    try{
        const auto current=marketEntertainment(slot);
        if(!current||playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent()||
           pendingCampaignChoice()!=AppCampaignChoice::None)return false;
        if(*current==enabled)return true;
        const auto stage=*marketStage(*cityPlaybackState(),slot);
        auto candidate=Playback::clone(*playback_);
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;
        auto& c=*city.buildingContext;
        auto& inputs=city.buildings.at(stage).state.inputs;
        inputs.hookIndustry->at(0x69-4)=enabled;
        if(c.buildingInputs)c.buildingInputs->at(stage)=inputs;
        city.figures.buildings->at(stage).entertainmentRoad=enabled;
        if(c.buildingLinks)c.buildingLinks->at(stage).entertainmentRoad=enabled;
        candidate->chainInitial=city.figures;
        if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);return true;
    }catch(...){return false;}
}
// DATA1024 428EB0 reads common +0x6E and returns the model's worker demand
// (0x44CC50 field 5) as 0 while set; 4B02A0 clears the same byte when a whole
// industry is resumed. Only buildings that hire independently expose it.
std::optional<AppBuildingWorkingInspection> AppMapSurface::inspectCityBuildingWorking(int x,int y) const {
    if(!playback_)return std::nullopt;const auto& p=*playback_;const auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext||!city.figures.buildings)return std::nullopt;
    const auto& c=*city.buildingContext;
    if(!c.cropBase||!c.activeSide||!c.employmentModel||x<0||y<0||
       x>=int(*c.activeSide)||y>=int(*c.activeSide))return std::nullopt;
    const size_t cell=*c.cropBase+size_t(x)+228*size_t(y);
    if(cell>=city.figures.buildingOwners.size())return std::nullopt;
    const auto slot=city.figures.buildingOwners[cell];
    const auto found=city.buildings.find(slot);
    if(!slot||found==city.buildings.end())return std::nullopt;
    const auto& b=found->second.state;const auto type=b.building.type;
    if((b.inputs.alive!=1&&b.inputs.alive!=3)||b.inputs.parent)return std::nullopt;
    // Palace/canal parts and markers keep a category demand row but both
    // staffing entries are 66C960, so they have no independent workers.
    if(type==82||type==83||type==94)return std::nullopt;
    const auto model=c.employmentModel->find(type);
    if(model==c.employmentModel->end()||model->second<=0)return std::nullopt;
    if(!city.figures.buildings->count(slot))return std::nullopt;
    return AppBuildingWorkingInspection{slot,type,b.inputs.workers,model->second,b.inputs.laborDisabled==0};
}
std::optional<bool> AppMapSurface::setCityBuildingWorking(int x,int y,bool working){
    try {
        if(!playback_||playback_->recordReplay||playback_->worldRevision==UINT64_MAX||
           !playback_->resourcesCurrent()||pendingCampaignChoice()!=AppCampaignChoice::None)return std::nullopt;
        const auto inspection=inspectCityBuildingWorking(x,y);
        if(!inspection)return std::nullopt;
        const size_t slot=inspection->slot;
        auto candidate=Playback::clone(*playback_);
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.figures.buildings||!city.figures.goods)return std::nullopt;
        auto& c=*city.buildingContext;
        if(!c.buildingInputs||!c.buildings||!c.buildingLinks)return std::nullopt;
        for(const auto& [id,b]:city.buildings){if(!c.buildingInputs->count(id)||!c.buildings->count(id))return std::nullopt;
            c.buildingInputs->at(id)=b.state.inputs;c.buildings->at(id)=b.state.building;}
        c.buildingLinks=city.figures.buildings;
        if(!c.buildingInputs->count(slot)||!c.buildings->count(slot)||
           !city.figures.buildings->count(slot)||!c.buildingLinks->count(slot))return std::nullopt;
        const uint8_t disabled=working?0:1;
        c.buildingInputs->at(slot).laborDisabled=disabled;
        auto& b=city.buildings.at(slot).state;b.inputs.laborDisabled=disabled;
        if(b.production)b.production->laborDisabled=disabled;
        if(c.productionInputs&&c.productionInputs->count(slot))c.productionInputs->at(slot).laborDisabled=disabled;
        city.figures.buildings->at(slot).laborDisabled=disabled;
        c.buildingLinks->at(slot).laborDisabled=disabled;
        // The next regular employment pass (4AE220) drops this building's
        // demand and releases its workers. The toggle itself must not touch
        // figures or carts already dispatched.
        candidate->chainInitial=city.figures;
        if(publicationProbe_)publicationProbe_("before_publish");
        ++candidate->worldRevision;playback_.swap(candidate);
        return working;
    }catch(...){return std::nullopt;}
}
std::optional<int32_t> AppMapSurface::adjustCityWages(int direction){
    if((direction!=1&&direction!=-1)||!playback_||playback_->recordReplay||
       playback_->worldRevision==UINT64_MAX||pendingCampaignChoice()!=AppCampaignChoice::None)return std::nullopt;
    auto& p=*playback_;auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext)return std::nullopt;
    auto& c=*city.buildingContext;
    if(!c.accounting||!c.labor||!c.cityEmployment||!c.month||*c.month>12)return std::nullopt;
    auto& a=*c.accounting;
    const int band=originalCityWageBand(a.wages)+direction;
    if(band<0||band>=int(originalCityWages.size()))return std::nullopt;
    // 406DBF / 406DDF: update the rate and recompute the forecast at the
    // current workforce before the next regular employment pass.
    a.wages=originalCityWages[size_t(band)];c.labor->wageBand=band;
    originalCityRefreshWages(a,c.cityEmployment->employed,*c.month?13-int(*c.month):1);
    ++p.worldRevision;
    return a.wages;
}
std::optional<int32_t> AppMapSurface::adjustCityTaxRate(int direction){
    if((direction!=1&&direction!=-1)||!playback_||playback_->recordReplay||
       playback_->worldRevision==UINT64_MAX||pendingCampaignChoice()!=AppCampaignChoice::None)return std::nullopt;
    auto& p=*playback_;auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext)return std::nullopt;
    auto& c=*city.buildingContext;
    if(!c.accounting||!c.houseTaxModel||!c.month||*c.month>12)return std::nullopt;
    auto next=*c.accounting;
    const int band=originalCityRateBand(next.taxRate,originalCityTaxRates)+direction;
    if(band<0||band>=int(originalCityTaxRates.size()))return std::nullopt;
    // 406E00 changes the bracket, recounts covered residents (517BC0),
    // then refreshes the budget (591BC0). Collection occurs at month rollover.
    next.taxRate=originalCityTaxRates[size_t(band)];
    next.taxableOrdinary=next.taxableElite=0;
    for(const auto& entry:city.buildings){
        const auto& b=entry.second.state;
        if(!originalCityCountTaxableHouse(next,b.building.type,b.inputs,*c.houseTaxModel))return std::nullopt;
    }
    originalCityRefreshTaxForecast(next,*c.month?13-int(*c.month):1);
    originalCityRefreshBudget(next);
    c.accounting=next;++p.worldRevision;
    return next.taxRate;
}
AppIronworksInspection appWorkInspection(const OriginalBuildingUpdateState& b,
        const OriginalFigureBuildingLink& link,int capacity,int access){
    const auto& i=b.inputs;
    AppIronworksInspection out{i.workers,capacity,access};
    if(link.type!=b.building.type)return out;
    if(link.type==40){
        // Miners return ore into secondaryStock. The finished load goes
        // straight onto a cart; the common stock word is not finished iron.
        out.material=AppWorkMaterial::IronOre;
        if(b.production&&b.production->secondaryStock>=0&&b.production->secondaryStock==link.hunterReturnGoods)
            out.units=b.production->secondaryStock;
    }else if(link.type==125||link.type==219){
        // Use the selected model on this building, not the city's current
        // paper availability. A staffed office can switch at a later update.
        if(i.model!=link.traderFaction)return out;
        if(i.model==10)out.material=AppWorkMaterial::Timber;
        else if(i.model==27)out.material=AppWorkMaterial::Paper;
        else return out;
        if(i.stock>=0&&i.stock==link.industryInput)out.units=i.stock;
    }
    return out;
}
std::optional<AppIronworksInspection> AppMapSurface::inspectIronworks(int x,int y){return inspectIndustrial(x,y,40);}
std::optional<AppIronworksInspection> AppMapSurface::inspectAcademy(int x,int y){return inspectIndustrial(x,y,219);}
std::optional<AppIronworksInspection> AppMapSurface::inspectTaxOffice(int x,int y){return inspectIndustrial(x,y,125);}
std::optional<AppIronworksInspection> AppMapSurface::inspectIndustrial(int x,int y,uint16_t type){
    if(!playback_ || playback_->recordReplay || playback_->worldRevision==UINT64_MAX ||
       pendingCampaignChoice()!=AppCampaignChoice::None)return std::nullopt;
    auto& p=*playback_;
    auto& city=p.chained?p.chainCombined:p.combined;
    auto& initial=p.chained?p.chainInitial:p.initial;
    if(!city.buildingContext || !city.figures.buildings || !initial.buildings)return std::nullopt;
    auto& c=*city.buildingContext;
    if(!c.cropBase || !c.activeSide || x<0 || y<0 || x>=int(*c.activeSide) || y>=int(*c.activeSide) ||
       !c.poolRoadSelected || !c.buildingInputs || !c.employmentModel || !c.employmentModel->count(type))return std::nullopt;
    const size_t cell=*c.cropBase+size_t(x)+228*size_t(y);
    if(cell>=city.figures.buildingOwners.size())return std::nullopt;
    const auto slot=city.figures.buildingOwners[cell];
    const auto found=city.buildings.find(slot);
    if(!slot || found==city.buildings.end())return std::nullopt;
    auto& b=found->second.state;
    if(b.building.type!=type || (b.inputs.alive!=1 && b.inputs.alive!=3) ||
       !c.poolRoadSelected->count(slot) || !c.buildingInputs->count(slot) ||
       !city.figures.buildings->count(slot) || !initial.buildings->count(slot) ||
       (c.buildingLinks && !c.buildingLinks->count(slot)))return std::nullopt;

    // The industrial information panel calls +174 (51DBD0). +58 tests for
    // an adjacent road. If found, the saved exit must also have terrain bit
    // 0x40. 51DCFC stores 0, 1 or 2 in the selected building's byte +48.
    uint8_t access=0;
    if(c.poolRoadSelected->at(slot)){
        const int64_t exit=int64_t(*c.cropBase)+b.inputs.roadX+228LL*b.inputs.roadY;
        if(exit<0 || size_t(exit)>=city.figures.terrain.size())return std::nullopt;
        access=(city.figures.terrain[size_t(exit)]&0x40)?1:2;
    }
    b.inputs.available=c.buildingInputs->at(slot).available=access;
    city.figures.buildings->at(slot).roadAccess=initial.buildings->at(slot).roadAccess=access;
    if(c.buildingLinks)c.buildingLinks->at(slot).roadAccess=access;
    ++p.worldRevision;
    return appWorkInspection(b,city.figures.buildings->at(slot),c.employmentModel->at(type),access);
}
bool AppMapSurface::placeLaborersCamp(uint16_t x,uint16_t y){return placePlayerBuilding(233,x,y);}
bool AppMapSurface::placeMasonsGuild(uint16_t x,uint16_t y){return placePlayerBuilding(235,x,y);}
bool AppMapSurface::placeCeramistsGuild(uint16_t x,uint16_t y){return placePlayerBuilding(236,x,y);}
bool AppMapSurface::placeWell(uint16_t x,uint16_t y){return placePlayerBuilding(72,x,y);}
bool AppMapSurface::placeRoadblock(uint16_t x,uint16_t y){return placePlayerBuilding(126,x,y);}
bool AppMapSurface::placeInspectorTower(uint16_t x,uint16_t y){return placePlayerBuilding(124,x,y);}
bool AppMapSurface::placeWatchtower(uint16_t x,uint16_t y){return placePlayerBuilding(127,x,y);}
bool AppMapSurface::placeAncestralShrine(uint16_t x,uint16_t y){return placePlayerBuilding(214,x,y);}
bool AppMapSurface::placeDaoistShrine(uint16_t x,uint16_t y){return placePlayerBuilding(215,x,y);}
bool AppMapSurface::placeConfucianAcademy(uint16_t x,uint16_t y){return placePlayerBuilding(219,x,y);}
bool AppMapSurface::placeAdministrativeCity(uint16_t x,uint16_t y,unsigned orientation){return placePlayerBuilding(209,x,y,-1,orientation);}
bool AppMapSurface::placeBuildingByType(uint16_t type,uint16_t x,uint16_t y,unsigned orientation){
    if(originalMarketStallDescriptor(type))return convertPlayerStall(type,x,y);
    return placePlayerBuilding(type,x,y,-1,orientation);
}
bool AppMapSurface::placeTaxOffice(uint16_t x,uint16_t y){return placePlayerBuilding(125,x,y);}
bool AppMapSurface::placeStoneworks(uint16_t x,uint16_t y){return placePlayerBuilding(36,x,y);}
bool AppMapSurface::placeLoggingShed(uint16_t x,uint16_t y){return placePlayerBuilding(38,x,y);}
bool AppMapSurface::placeCarpentersGuild(uint16_t x,uint16_t y){return placePlayerBuilding(52,x,y);}
bool AppMapSurface::placeIronworks(uint16_t x,uint16_t y){return placePlayerBuilding(40,x,y);}
bool AppMapSurface::placeKiln(uint16_t x,uint16_t y){return placePlayerBuilding(43,x,y);}
bool AppMapSurface::placeLacquerwareMaker(uint16_t x,uint16_t y){return placePlayerBuilding(44,x,y);}
bool AppMapSurface::placeWeaver(uint16_t x,uint16_t y){return placePlayerBuilding(47,x,y);}
bool AppMapSurface::placeClayPit(uint16_t x,uint16_t y){return placePlayerBuilding(35,x,y);}
bool AppMapSurface::placeFishingQuay(uint16_t x,uint16_t y){return placePlayerBuilding(31,x,y);}
bool AppMapSurface::placePotteryStall(uint16_t x,uint16_t y){return convertPlayerStall(65,x,y);}
bool AppMapSurface::placeFoodStall(uint16_t x,uint16_t y){return convertPlayerStall(66,x,y);}
bool AppMapSurface::placeLinenStall(uint16_t x,uint16_t y){return convertPlayerStall(67,x,y);}
bool AppMapSurface::placeLacquerwareStall(uint16_t x,uint16_t y){return convertPlayerStall(68,x,y);}
bool AppMapSurface::placeSilkStall(uint16_t x,uint16_t y){return convertPlayerStall(69,x,y);}
bool AppMapSurface::placeBronzewareStall(uint16_t x,uint16_t y){return convertPlayerStall(64,x,y);}
bool AppMapSurface::placeTeaStall(uint16_t x,uint16_t y){return convertPlayerStall(70,x,y);}
bool AppMapSurface::convertPlayerStall(uint16_t type,uint16_t x,uint16_t y){
    try {
        const auto descriptor=originalMarketStallDescriptor(type);
        if(!descriptor||missionConstructionRefusal(type)!=AppMissionConstructionRefusal::None||
           !playback_||!savedBuildings_||playback_->recordReplay||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent())return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings)return false;
        auto& c=*city.buildingContext;
        if(!c.cropBase||!c.activeSide||x>=*c.activeSide||y>=*c.activeSide||!c.terrainOwners||
           !c.buildings||!c.buildingInputs||!c.buildingModels||!c.buildingModels->count(type)||
           !c.employmentModel||!c.employmentModel->count(type)||!c.treasury||
           !originalPlayerConstructionFunds(*c.treasury)||!c.resourceGrowth||!c.irrigation)return false;
        const size_t cell=size_t(*c.cropBase)+x+228u*y;if(cell>=c.terrainOwners->size())return false;
        const size_t slot=c.terrainOwners->at(cell);
        if(!slot||!city.buildings.count(slot)||!c.buildings->count(slot)||!c.buildingInputs->count(slot)||
           !city.figures.buildings->count(slot)||slot>=candidate->buildings.slotTypes.size()||
           slot>=c.irrigation->ownerTypes.size())return false;
        auto& state=city.buildings.at(slot).state;auto& input=state.inputs;
        if(state.building.type!=62||!input.parentSlot||!city.buildings.count(*input.parentSlot)||
           !city.figures.buildings->count(*input.parentSlot))return false;
        const auto& market=city.buildings.at(*input.parentSlot).state.building;
        if((market.type!=59&&market.type!=60)||!market.imageInputs||std::count(market.imageInputs->marketStalls.begin(),
           market.imageInputs->marketStalls.end(),slot)!=1)return false;
        auto& marketLink=city.figures.buildings->at(*input.parentSlot);
        if(!marketLink.marketStorage)return false;
        auto& bays=*marketLink.marketStorage;
        // HYPOTHESIS(player-stall-conversion): reuse the empty child's identity,
        // retain its common fields, and reserve the first unassigned empty
        // compartment. Compare the stall types and repeat clicks with a fresh
        // original placement before treating these fields as established.
        size_t bay=bays.size();
        for(size_t n=0;n<bays.size();++n){bool used=false;
            for(const auto child:market.imageInputs->marketStalls)if(child&&child!=slot&&city.buildings.count(child)){
                const auto& other=city.buildings.at(child).state.inputs;
                used|=other.stallResourceIndex&&*other.stallResourceIndex==int32_t(n);}
            if(!used&&bays[n].resource==0&&bays[n].amount==0){bay=n;break;}}
        if(bay==bays.size())return false;
        auto footprint=state.building;footprint.type=type;
        const auto components=bindOriginalBuildingComponents(footprint,"DATA/China_General.sg3",candidate->general);
        if(!components||components->size()!=1||components->front().binding.physicalId<201)return false;
        const auto binding=components->front().binding;
        const uint32_t image=(binding.tileset<<14)|(binding.physicalId-201);
        if(!originalPlayerBuildingCharge(c,c.buildingModels->at(type)[0]))return false;
        input.stallResourceIndex=int32_t(bay);input.spawnCounter=0;input.word30=0;input.supplierStatus=0;
        const unsigned resource=descriptor->resource;
        if(!city.figures.goods||!marketLink.storagePolicy||*marketLink.storagePolicy>=city.figures.goods->policies.size())return false;
        auto& limit=city.figures.goods->policies[*marketLink.storagePolicy].limit[resource];
        const auto capacity=stallCapacity(resource);
        if(limit>INT16_MAX-capacity)return false;
        bays[bay].resource=resource;bays[bay].capacity=uint32_t(capacity);
        limit=int16_t(limit+capacity);c.goods=city.figures.goods;
        state.building=footprint;city.buildings.at(slot).context.requiredWorkers=c.employmentModel->at(type);
        c.buildings->at(slot)=footprint;c.buildingInputs->at(slot)=input;
        auto& link=city.figures.buildings->at(slot);link.type=type;
        c.buildingLinks=city.figures.buildings;city.figures.stallParents[slot]=*input.parentSlot;
        city.postFigureRegistry.at(slot).type0x14=int16_t(type);c.irrigation->ownerTypes[slot]=type;
        candidate->buildings.slotTypes[slot]=type;
        auto count=candidate->buildings.liveTypeCounts.find(62);
        if(count==candidate->buildings.liveTypeCounts.end()||!count->second)return false;
        if(--count->second==0)candidate->buildings.liveTypeCounts.erase(count);
        ++candidate->buildings.liveTypeCounts[type];
        bool found=false;for(auto& f:candidate->buildings.footprints)if(f.slot==slot){f=footprint;found=true;break;}
        if(!found)return false;
        OriginalBuildingPlacement placed{footprint,binding,footprint.x,footprint.y,*components};
        for(auto* layer:{&candidate->seed,&scene}){
            bool replaced=false;for(auto& old:layer->placed)if(old.footprint.slot==slot){old=placed;replaced=true;break;}
            if(!replaced)return false;
            for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
                const size_t at=size_t(*c.cropBase)+footprint.x+dx+228u*(footprint.y+dy);
                if(at>=layer->surface.image.size()||at>=c.resourceGrowth->surface.image.size()||at>=c.irrigation->image.size())return false;
                layer->surface.image[at]=c.resourceGrowth->surface.image[at]=c.irrigation->image[at]=image;
            }
        }
        candidate->chainInitial=city.figures;candidate->chainSelections[slot]=placed;
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placeWaysidePavilion(uint16_t x,uint16_t y){return placePlayerBuilding(119,x,y);}
bool AppMapSurface::configureLacquerImport(uint16_t x,uint16_t y){return configureTradeImport(x,y,14);}
bool AppMapSurface::configureWarehousePolicy(uint16_t x,uint16_t y,unsigned resource,uint8_t mode,unsigned limit){
    return configureStoragePolicy(x,y,{{resource,mode,limit}},false);
}
bool AppMapSurface::configureCityStorageIntake(uint16_t x,uint16_t y,const std::vector<AppStorageIntakeChange>& changes){
    return configureStoragePolicy(x,y,changes,true);
}
bool AppMapSurface::configureStoragePolicy(uint16_t x,uint16_t y,const std::vector<AppStorageIntakeChange>& changes,bool intake){
    try {
        if(changes.empty()||changes.size()>27||(!intake&&changes.size()!=1))return false;
        if(!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX)return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings||!city.figures.goods)return false;
        auto& c=*city.buildingContext;
        if(!c.cropBase||!c.activeSide||!c.terrainOwners||!c.goodsRecords||x>=*c.activeSide||y>=*c.activeSide)return false;
        const size_t cell=size_t(*c.cropBase)+x+228u*y;if(cell>=c.terrainOwners->size())return false;
        const auto slot=c.terrainOwners->at(cell);auto found=city.figures.buildings->find(slot);
        if(found==city.figures.buildings->end()||(found->second.type!=54&&(!intake||found->second.type!=53))||
            (found->second.alive!=1&&found->second.alive!=3)||!found->second.storagePolicy)return false;
        const size_t policy=*found->second.storagePolicy;
        if(policy>=c.goodsRecords->size()||c.goodsRecords->at(policy).owner!=int(slot))return false;
        auto& goods=*city.figures.goods;
        // Stage every row on the same private clone. In particular, a failed
        // all-refuse must never publish an earlier, partially changed policy.
        std::array<bool,28> seen{};
        for(const auto& [resource,mode,limit]:changes){
            if(!resource||resource>=seen.size()||seen[resource])return false;
            seen[resource]=true;
            if(intake){
                if(!originalPlayerStorageIntakeSet(goods,*c.goodsRecords,policy,slot,c,found->second,resource,mode,limit,
                    candidate->loadHypotheses&&city.process.stationPartialReturnHypothesis==true&&city.process.schedulerGate16==0))return false;
            }else if(!c.warehouseResourceFlags||resource>=c.warehouseResourceFlags->size()||
                !c.warehouseResourceFlags->at(resource)||
                !originalPlayerWarehouseSetPolicy(goods,*c.goodsRecords,policy,resource,mode,limit))return false;
        }
        c.goods=city.figures.goods;c.buildingLinks=city.figures.buildings;
        candidate->chainInitial=city.figures;return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::configureStationTrade(uint16_t x,uint16_t y,unsigned resource,AppTradeDirection direction,unsigned limit,bool enabled){
    try {
        if(!resource||resource>=29||!originalPlayerStationLimitValid(limit))return false;
        if(!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX)return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings||!city.figures.goods)return false;
        auto& c=*city.buildingContext;if(!c.cropBase||!c.activeSide||!c.terrainOwners||!c.trade||x>=*c.activeSide||y>=*c.activeSide)return false;
        const size_t cell=size_t(*c.cropBase)+x+228u*y;if(cell>=c.terrainOwners->size())return false;
        const auto slot=c.terrainOwners->at(cell);auto found=city.figures.buildings->find(slot);
        if(found==city.figures.buildings->end()||!originalBuildingTradingDepot(found->second.type)||
           (found->second.alive!=1&&found->second.alive!=3)||!found->second.storagePolicy||
           *found->second.storagePolicy>=city.figures.goods->policies.size()||found->second.traderFaction<0||found->second.traderFaction>=22)return false;
        const auto& partner=c.trade->partners[size_t(found->second.traderFaction)];
        const auto& offered=direction==AppTradeDirection::Import?partner.sells:partner.buys;
        if(std::find(offered.begin(),offered.end(),resource)==offered.end())return false;
        const uint8_t mode=direction==AppTradeDirection::Import?(enabled?5:6):(enabled?7:8);
        if(!found->second.storage)return false;
        if(!originalPlayerStationSetTrade(*city.figures.goods,*found->second.storagePolicy,*found->second.storage,resource,mode,limit))return false;
        c.goods=city.figures.goods;c.buildingLinks=city.figures.buildings;
        candidate->chainInitial=city.figures;return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placePrivateGarden(uint16_t x,uint16_t y){return placePlayerBuilding(122,x,y);}
bool AppMapSurface::placeHerbalist(uint16_t x,uint16_t y){return placePlayerBuilding(207,x,y);}
bool AppMapSurface::placeAcupuncturist(uint16_t x,uint16_t y){return placePlayerBuilding(208,x,y);}
bool AppMapSurface::placeMusicSchool(uint16_t x,uint16_t y){return placePlayerBuilding(211,x,y);}
bool AppMapSurface::placeAcrobatSchool(uint16_t x,uint16_t y){return placePlayerBuilding(212,x,y);}
bool AppMapSurface::placeSilkwormShed(uint16_t x,uint16_t y){return placePlayerBuilding(239,x,y);}
bool AppMapSurface::placeMulberry(uint16_t x,uint16_t y){return placePlayerBuilding(28,x,y);}
bool AppMapSurface::placeHempFarm(uint16_t x,uint16_t y){return placePlayerBuilding(192,x,y);}
bool AppMapSurface::placeFoodFarm(uint16_t x,uint16_t y){return placePlayerBuilding(193,x,y);}
bool AppMapSurface::placeMilletField(uint16_t x,uint16_t y){return placePlayerBuilding(196,x,y);}
bool AppMapSurface::placeWheatField(uint16_t x,uint16_t y){return placePlayerBuilding(195,x,y);}
bool AppMapSurface::placeSoybeanField(uint16_t x,uint16_t y){return placePlayerBuilding(199,x,y);}
bool AppMapSurface::placeHempField(uint16_t x,uint16_t y){return placePlayerBuilding(194,x,y);}
bool AppMapSurface::placeWarehouse(uint16_t x,uint16_t y){return placePlayerBuilding(54,x,y);}
bool AppMapSurface::placeTradingQuay(uint16_t x,uint16_t y,unsigned partner,unsigned orientation){
    return partner<22&&placePlayerBuilding(56,x,y,int(partner),orientation);
}
bool AppMapSurface::placeTradingStation(uint16_t x,uint16_t y,unsigned partner){return partner<22&&placePlayerBuilding(58,x,y,int(partner));}
std::optional<int> AppMapSurface::emissaryFee(unsigned partner) const{
    if(partner>=22||!playback_)return std::nullopt;
    const auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    if(!city.buildingContext)return std::nullopt;const auto& c=*city.buildingContext;
    if(!c.trade||!c.statistics||!c.accounting||!c.accounting->diplomaticFeeRaised||!c.statistics->religionBonusEnabled)return std::nullopt;
    const int current=c.statistics->currentFaction;if(current<0||current>=22||int(partner)==current)return std::nullopt;
    const auto& p=c.trade->partners[partner];
    if(!p.alive||!p.enabled||(p.blocked&4)||p.kind==6)return std::nullopt;
    // An explicit zero in a bound campaign route table means unknown
    // travel time. The departure callback would refuse after the fee and
    // goods were debited. Do not offer that dispatch in either player menu.
    const auto& routes=city.process.diplomacyShortRoutes;
    if(routes&&routes->at(partner)==0)return std::nullopt;
    if(*c.statistics->religionBonusEnabled){if(!c.statistics->religionBonus)return std::nullopt;
        if(*c.statistics->religionBonus==8)return 0;}
    return *c.accounting->diplomaticFeeRaised?300:100;
}
std::optional<int> AppMapSurface::tradeRequestPrice(unsigned partner) const{
    const auto fee=emissaryFee(partner);if(!fee)return std::nullopt;
    const auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    const auto& c=*city.buildingContext;const auto current=c.statistics->currentFaction;
    return c.trade->partners[partner].relations[size_t(current)].previousState?fee:std::nullopt;
}
static size_t appEmissaryDepartureBuilding(const OriginalCombinedState& city,bool permitHouse){
    // HYPOTHESIS(trade-emissary-house-order): for a city without type209
    // or 110, the house registry follows slot order within equal levels.
    // The original 592F20 prefers elite houses then the highest level.
    size_t source=0;int rank=-1;
    for(const auto& [id,b]:city.buildings){const auto type=b.state.building.type;const auto& i=b.state.inputs;
        if((i.alive != 1 && i.alive != 3)||(type!=209&&!i.roadX))continue;
        int score=type==209?1000:type==110?900:(type>=11&&type<=17)?500+i.model:(type>=2&&type<=10)?i.model:-1;
        if(score>rank){rank=score;source=id;}}
    return source&&(rank>=900||permitHouse)?source:0;
}
AppTradeRequestAvailability AppMapSurface::tradeRequestAvailability(unsigned partner) const{
    using B=AppTradeRequestBlocker;
    const auto* city=cityPlaybackState();
    if(partner>=22||!city||!city->buildingContext||!savedBuildings_||playback_->recordReplay||
       playback_->worldRevision==UINT64_MAX)return {B::Unbound};
    const auto& c=*city->buildingContext;
    if(!c.trade||!c.statistics)return {B::Unbound};
    const int current=c.statistics->currentFaction;
    if(current<0||current>=22)return {B::Unbound};
    if(int(partner)==current)return {B::OwnCity};
    const auto& p=c.trade->partners[partner];
    if(!p.alive||!p.enabled||p.kind==6)return {B::Unavailable};
    if(p.blocked&4)return {B::Embargo};
    if(city->process.diplomacyShortRoutes&&city->process.diplomacyShortRoutes->at(partner)==0)return {B::MissingRoute};
    if(!p.relations[size_t(current)].previousState)return {B::Relation};
    const auto price=tradeRequestPrice(partner);
    if(!price||!c.treasury||!c.accounting||!c.accounting->buckets||!city->figures.services||
       !city->figures.services->randomHistory||city->figures.services->randomHistory->cursor>=100)return {B::Unbound};
    if(!originalPlayerEmissaryFunds(*c.treasury,*price))return {B::Credit,*price};
    if(!appEmissaryDepartureBuilding(*city,playback_->loadHypotheses))return {B::Departure,*price};
    return {B::None,*price};
}
std::optional<uint64_t> AppMapSurface::giftStockAvailable(unsigned resource) const{
    // 482DA0 includes ordinary resources 1..26 and 28. Only gifts fully
    // available in the 4AECB0 storage scan can be dispatched here.
    if(resource<1||resource>28||resource==27||!playback_)return std::nullopt;
    const auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    if(!city.figures.buildings||!city.figures.goods)return std::nullopt;
    uint64_t stock=0;
    for(const auto& [slot,b]:*city.figures.buildings){
        if(!slot||(b.alive!=1&&b.alive!=3)||(b.type!=54&&b.type!=58)||!b.storage)continue;
        for(const auto& bay:*b.storage)if(bay.resource==resource)stock+=bay.amount;
    }
    const auto& goods=*city.figures.goods;
    return std::min(stock,uint64_t(goods.warehouse[resource])+goods.trade5[resource]+goods.trade7[resource]);
}
std::vector<unsigned> AppMapSurface::giftQuantities(unsigned resource) const{
    const auto stock=giftStockAvailable(resource);
    std::vector<unsigned> choices;
    if(stock)for(unsigned quantity:{400u,800u,1600u})if(*stock>=quantity)choices.push_back(quantity);
    return choices;
}
bool AppMapSurface::sendGoodsGift(unsigned partner,unsigned resource,unsigned quantity){
    const auto choices=giftQuantities(resource);
    if(std::find(choices.begin(),choices.end(),quantity)==choices.end())return false;
    return dispatchEmissary(partner,resource,quantity);
}
std::vector<unsigned> AppMapSurface::cashGiftQuantities() const{
    if(!playback_)return {};const auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    if(!city.buildingContext||!city.buildingContext->treasury)return {};
    std::vector<unsigned> choices;for(unsigned amount:{500u,1000u,2500u})
        if(*city.buildingContext->treasury>=int32_t(amount))choices.push_back(amount);
    return choices;
}
bool AppMapSurface::sendCashGift(unsigned partner,unsigned quantity){
    const auto choices=cashGiftQuantities();
    if(std::find(choices.begin(),choices.end(),quantity)==choices.end())return false;
    return dispatchEmissary(partner,29,quantity);
}
bool AppMapSurface::requestTrade(unsigned partner){return dispatchEmissary(partner,4,0);}
bool AppMapSurface::withdrawPlayerGiftGoods(Playback& candidate,OriginalBuildingScene& scene,unsigned resource,unsigned quantity,bool offering){
    auto& city=candidate.chainCombined;
    auto& c=*city.buildingContext;
    auto& figures=city.figures;
    if(!figures.buildings||!figures.goods||!c.accounting||!c.buildings||!c.cropBase||!c.resourceGrowth||!c.irrigation)return false;
    if(offering){
        auto totals=originalPlayerOfferingStock(c,figures);
        if(!totals)return false;
        // Refresh only the selected commodity. Other stock pools, including
        // in-flight deliveries and unselected legacy values, are untouched.
        auto& ledger=*figures.goods;
        ledger.warehouse[resource]=totals->warehouse[resource];
        ledger.trade5[resource]=totals->trade5[resource];
        ledger.trade7[resource]=totals->trade7[resource];
    }
    auto& cursor=c.accounting->goodsWithdrawalSlot;
    // HYPOTHESIS(legacy-pak-gift-cursor): older PAK playback had no
    // 4AECB0 writer. Its first player gift starts at the 590A80 reset.
    if(!cursor){if(!candidate.openingBinding||!candidate.loadHypotheses)return false;cursor=0;}
    if(*cursor<0)return false;
    auto& links=*figures.buildings;auto it=links.upper_bound(size_t(*cursor));
    unsigned remaining=quantity;
    for(size_t visited=0;remaining&&visited<links.size();++visited){
        if(it==links.end())it=links.begin();
        const auto source=it++;const auto slot=source->first;auto& b=source->second;
        if(offering){
            if(!originalPlayerOfferingSource(slot,b,c))continue;
            if(!b.storagePolicy||*b.storagePolicy>=figures.goods->policies.size())return false;
            if(b.type==58){
                const auto mode=figures.goods->policies.at(*b.storagePolicy).trade[resource];
                if(mode!=5&&mode!=7)continue;
            }
        }else if(!slot||(b.alive!=1&&b.alive!=3)||(b.type!=54&&b.type!=58))continue;
        *cursor=int16_t(slot); // 4AED92 writes even when the selected store is empty.
        const auto rest=originalFigureStorageWithdraw(b,resource,remaining,true,*figures.goods);
        if(!rest)return false;
        if(*rest==remaining)continue;
        remaining=*rest;
        originalCombinedCanalPublishWarehouseDebit(city,slot);
        auto& footprint=city.buildings.at(slot).state.building;
        c.buildings->at(slot)=footprint;
        if(!footprint.imageInputs||!footprint.imageInputs->compartments)return false;
        const auto components=bindOriginalBuildingComponents(footprint,"DATA/China_General.sg3",candidate.general);
        if(!components||components->empty())return false;
        const OriginalBuildingPlacement placed{footprint,components->front().binding,footprint.x,footprint.y,*components};
        for(auto* layer:{&candidate.seed,&scene}){
            auto old=std::find_if(layer->placed.begin(),layer->placed.end(),[&](const auto& row){return row.footprint.slot==slot;});
            if(old==layer->placed.end())return false;
            *old=placed;
            for(const auto& part:*components){
                if(part.binding.physicalId<201)return false;
                const size_t at=*c.cropBase+228u*(footprint.y+part.y)+footprint.x+part.x;
                const uint32_t image=(part.binding.tileset<<14)|(part.binding.physicalId-201);
                layer->surface.image.at(at)=c.resourceGrowth->surface.image.at(at)=c.irrigation->image.at(at)=image;
            }
        }
        for(auto& item:candidate.buildings.footprints)if(item.slot==slot){item=footprint;break;}
        candidate.chainSelections[slot]=placed;
    }
    if(remaining)return false;
    c.goods=figures.goods;c.buildingLinks=figures.buildings;
    return true;
}
bool AppMapSurface::offerHeroGoods(unsigned deity,unsigned resource,unsigned quantity){
    try {
        if(deity>=12||resource<1||resource>26||(quantity!=100&&quantity!=200&&quantity!=400&&quantity!=800)||
           !playback_||!savedBuildings_||playback_->recordReplay||!playback_->loadHypotheses||
           !playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX||
           pendingCampaignChoice()!=AppCampaignChoice::None)return false;
        auto candidate=Playback::clone(*playback_);
        auto scene=*savedBuildings_;
        if(!candidate->chained){
            candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;
            candidate->chained=true;
        }
        auto& city=candidate->chainCombined;
        if(!city.buildingContext)return false;
        auto& c=*city.buildingContext;
        if(!c.religion||!c.scenarioMonths||!c.populationTotal||*c.populationTotal<100||
           !c.statistics||!c.trade||c.statistics->currentFaction<0||c.statistics->currentFaction>=22||!c.labor)return false;
        auto& religion=*c.religion;
        const unsigned group=deity/3;
        auto& worship=religion.worship[group];
        if(!worship.enabled||!religion.scenarioEnabled[deity]||religion.lastOfferingMonth==c.scenarioMonths||
           !originalBuildingStaffedHeroSanctuary(c,group))return false;
        const auto entry=std::find_if(worship.entries.begin(),worship.entries.end(),[deity](const auto& e){return e.type==int(deity);});
        if(entry==worship.entries.end()||entry->minimum>entry->maximum)return false;
        const int price=c.trade->partners[size_t(c.statistics->currentFaction)].basePrice[resource];
        if(price<=0||!withdrawPlayerGiftGoods(*candidate,scene,resource,quantity,true))return false;
        // HYPOTHESIS(player-hero-offering): manual pp. 84-86 specifies one
        // commodity gift per month, scaled by size, standard price, worship
        // coverage and harmony. Verify these quantities and coefficients
        // against an original offering at low and high coverage.
        const int coverage=std::clamp(int64_t(worship.served)*100/ *c.populationTotal,int64_t(0),int64_t(100));
        const int harmony=std::clamp(c.labor->sentimentBuildingPercent.value_or(0),0,100);
        const int32_t favor=int32_t(int64_t(quantity)*price*(100+coverage)*(75+harmony/2)/4000000);
        entry->value=int32_t(std::clamp(int64_t(entry->value)+favor,int64_t(entry->minimum),int64_t(entry->maximum)));
        religion.lastOfferingMonth=*c.scenarioMonths;
        candidate->chainInitial=city.figures;
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::dispatchEmissary(unsigned partner,unsigned resource,unsigned giftQuantity){
    try{
        const auto price=giftQuantity?emissaryFee(partner):tradeRequestPrice(partner);
        if(!price||!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX)return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext)return false;auto& c=*city.buildingContext;auto& figures=city.figures;
        if(!c.treasury||!originalPlayerEmissaryFunds(*c.treasury,*price)||!c.accounting||!c.accounting->buckets||!c.statistics||!figures.services||!figures.services->randomHistory||figures.services->randomHistory->cursor>=100)return false;
        if(giftQuantity&&resource!=29&&!withdrawPlayerGiftGoods(*candidate,scene,resource,giftQuantity))return false;
        const size_t source=appEmissaryDepartureBuilding(city,candidate->loadHypotheses);
        if(!source)return false;
        const auto& in=city.buildings.at(source).state.inputs;
        c.figures.emplace();c.figureStationary.emplace();for(const auto& e:figures.figures){if(e.first!=c.figures->size())return false;
            c.figures->push_back(e.second);c.figureStationary->operator[](e.first)=e.second.formationStationary;}
        c.figureServices=figures.services;c.figureCellHeads=figures.cellHeads;c.freeFigureSlots=figures.freeSlots;
        c.highestFigureSlot=figures.highestLiveSlot;c.figureSpeechCounters=figures.speechCounters;c.figureSpeechCounts=figures.speechCounts;
        c.allocationEvents.clear();const size_t before=c.allocatedFigures.size();
        const auto allocated=originalBuildingAllocateService(c,44,uint8_t(c.statistics->currentFaction),in.roadX,in.roadY,4);
        if(!allocated||!*allocated)return false;
        figures.services=c.figureServices;figures.cellHeads=*c.figureCellHeads;figures.freeSlots=c.freeFigureSlots;
        figures.highestLiveSlot=c.highestFigureSlot;figures.speechCounters=c.figureSpeechCounters;
        for(const auto& f:*c.figures)figures.figures.at(f.slot)=f;
        auto& envoy=figures.figures.at(*allocated);envoy.owner=int16_t(source);envoy.action=6;envoy.formationOrdinal=0;
        originalFigureRandomNext(*figures.services);envoy.counter=int16_t(figures.services->randomFirst%300+30);
        envoy.faction=uint8_t(c.statistics->currentFaction);envoy.emissaryPayload={partner,giftQuantity};envoy.variant=int16_t(resource);envoy.linkedBuilding=giftQuantity?1:4;
        figures.allocationEvents.insert(figures.allocationEvents.end(),c.allocationEvents.begin(),c.allocationEvents.end());
        for(size_t n=before;n<c.allocatedFigures.size();++n)figures.allocatedSlots.insert(c.allocatedFigures[n]);
        ++figures.allocationCount;++figures.buildingAllocationCount;figures.primaryImageInputs.erase(*allocated);c.figureServices=figures.services;
        std::string identityError;const auto identities=candidate->identities.advanced(figures.figures,c.allocationEvents,identityError);
        if(!identities)return false;candidate->identities=*identities;
        auto& a=*c.accounting;a.buckets->expense11400=originalBuildingAdd32(a.buckets->expense11400,*price);
        a.expensesOther=originalBuildingAdd32(a.expensesOther,*price);originalCityRefreshActualBudget(a);
        *c.treasury=originalBuildingSub32(*c.treasury,*price);candidate->chainInitial=figures;
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placeMill(uint16_t x,uint16_t y){return placePlayerBuilding(53,x,y);}
bool AppMapSurface::placeHouse(uint16_t x,uint16_t y){return placePlayerBuilding(2,x,y);}
bool AppMapSurface::placeEliteHouse(uint16_t x,uint16_t y){return placePlayerBuilding(11,x,y);}
// 42D70E replaces the dead object. Drop its cached services and original
// placement before installing the new identity at this slot.
bool AppMapSurface::releaseReusedBuildingSlot(Playback& candidate,OriginalBuildingScene& scene,size_t slot){
    auto& city=candidate.chainCombined;auto& c=*city.buildingContext;
    const auto old=city.buildings.find(slot);
    if(old==city.buildings.end()||old->second.state.inputs.alive!=0||
       !c.buildings->count(slot)||!city.figures.buildings->count(slot))return false;
    if(std::find(c.terrainOwners->begin(),c.terrainOwners->end(),slot)!=c.terrainOwners->end())return false;
    city.buildings.erase(old);c.buildings->erase(slot);c.buildingInputs->erase(slot);
    city.figures.buildings->erase(slot);city.figures.workerRoadExits.erase(slot);
    if(city.figures.hunterLinks)city.figures.hunterLinks->erase(slot);
    if(c.productionInputs)c.productionInputs->erase(slot);
    if(c.houses)c.houses->erase(slot);
    if(c.storageRoadStatus)c.storageRoadStatus->erase(slot);
    if(c.buildingUnavailable)c.buildingUnavailable->erase(slot);
    if(c.stallHookRoadAccess)c.stallHookRoadAccess->erase(slot);
    c.storageSupplierMismatch.erase(slot);
    c.poolRoadAccess->erase(slot);c.poolRoadReachable->erase(slot);
    c.poolRoadSelected->erase(slot);c.poolHookRoadAccess->erase(slot);
    city.postFigureRegistry[slot]={};
    candidate.chainPhases.erase(slot);
    auto& draws=candidate.buildingDraws;
    draws.erase(std::remove(draws.begin(),draws.end(),slot),draws.end());
    auto& profile=candidate.buildings;
    auto& footprints=profile.footprints;
    for(auto it=footprints.begin();it!=footprints.end();){
        if(it->slot!=slot){++it;continue;}
        auto count=profile.liveTypeCounts.find(it->type);
        if(count==profile.liveTypeCounts.end()||!count->second||!profile.liveSizedRecords)return false;
        if(--count->second==0)profile.liveTypeCounts.erase(count);
        --profile.liveSizedRecords;it=footprints.erase(it);
    }
    for(auto* layer:{&candidate.seed,&scene}){
        auto& placed=layer->placed;
        placed.erase(std::remove_if(placed.begin(),placed.end(),[&](const auto& q){
            return q.footprint.slot==slot;}),placed.end());
        auto& overlays=layer->overlays;
        overlays.erase(std::remove_if(overlays.begin(),overlays.end(),[&](const auto& q){
            return q.mode!=4&&q.sourceSlot==slot;}),overlays.end());
    }
    return true;
}
bool AppMapSurface::placePlayerBuilding(uint16_t type,uint16_t x,uint16_t y,int partner,unsigned orientation){
    if(missionConstructionRefusal(type)!=AppMissionConstructionRefusal::None)return false;
    try {
        if(!playback_||!savedBuildings_||playback_->recordReplay||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent())return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){
            candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;
            candidate->chained=true;
        }
        if(type==210){
            const auto& city=candidate->chainCombined;
            if(!city.buildingContext)return false;
            const auto opposite=originalPlayerFerryOpposite(*city.buildingContext,x,y,orientation);
            if(!opposite)return false;
            size_t first=0,second=0;
            if(!stagePlayerBuilding(candidate.get(),scene,type,x,y,-1,orientation,true,&first)||
               !stagePlayerBuilding(candidate.get(),scene,type,opposite->first,opposite->second,-1,(orientation+2)%4,false,&second))return false;
            auto& next=candidate->chainCombined;auto& c=*next.buildingContext;
            // cFerryBldg +150 is a reciprocal landing slot. Store it in the
            // existing checkpoint's building-link field for this class.
            for(const auto& [from,to]:{std::make_pair(first,second),std::make_pair(second,first)}){
                next.buildings.at(from).state.inputs.nextPart=int16_t(to);
                c.buildingInputs->at(from).nextPart=int16_t(to);
                next.figures.buildings->at(from).nextBuilding=int16_t(to);
            }
            c.buildingLinks=next.figures.buildings;candidate->chainInitial=next.figures;
        }else if(!stagePlayerBuilding(candidate.get(),scene,type,x,y,partner,orientation,true,nullptr))return false;
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::stageSpecialTerrain(Playback& candidate,OriginalBuildingScene& scene,
        uint16_t type,uint16_t x,uint16_t y,unsigned orientation){
    auto& city=candidate.chainCombined;
    auto& c=*city.buildingContext;
    if(!c.cropBase||!c.activeSide||!c.terrain||!c.terrainOwners||!c.resourceGrowth||!c.irrigation||
       !c.movement||!c.treasury||!c.buildingModels||!c.buildingModels->count(type)||
       !originalPlayerConstructionFunds(*c.treasury)||!city.rebuiltMovementTerrain||
       x>=*c.activeSide||y>=*c.activeSide)return false;
    auto& ground=c.resourceGrowth->surface;
    const auto cell=[&](int xx,int yy){return *c.cropBase+size_t(xx)+228u*size_t(yy);};
    const auto inside=[&](int xx,int yy){return xx>=0&&yy>=0&&xx<int(*c.activeSide)&&yy<int(*c.activeSide);};
    const auto sync=[&](size_t at){
        ground.terrain[at]=city.rebuiltMovementTerrain->at(at)=city.figures.terrain[at]=c.terrain->at(at);
        c.irrigation->image[at]=ground.image[at];c.irrigation->subTile[at]=ground.subTile[at];
        for(auto* layer:{&candidate.seed.surface,&scene.surface}){
            layer->terrain[at]=ground.terrain[at];layer->image[at]=ground.image[at];
            layer->subTile[at]=ground.subTile[at];layer->draw[at]=ground.draw[at];
        }
        city.figures.movementMasks[at]=c.movement->cells[at];
    };
    auto price=c.buildingModels->at(type)[0];
    constexpr int offsets[]={-228,1,228,-1};
    if(type==202){
        const size_t at=cell(x,y);
        // 525750 -> 524E90: the channel occupies the terrain plane only.
        // HYPOTHESIS(player-ditch-site): admit the clear dry path through
        // the original predicate. Road intersections require a drag preview.
        if(c.terrain->at(at)!=0x80||c.terrainOwners->at(at)||(c.movement->cells[at]&0x1eb))return false;
        c.terrain->at(at)|=0x800;c.movement->cells[at]=0x4000;
        ground.image[at]=c.irrigation->baseImage+18;
        for(int offset:{0,-228,1,228,-1}){
            const auto n=size_t(int64_t(at)+offset);
            if(n>=51984||!(c.terrain->at(n)&0x800)||c.terrainOwners->at(n))continue;
            unsigned mask=0;
            for(unsigned d=0;d<4;++d){
                const auto adjacent=size_t(int64_t(n)+offsets[d]);
                if(adjacent<51984&&(c.terrain->at(adjacent)&0x800))mask|=1u<<d;
            }
            constexpr unsigned variants[]={0,1,2,7,3,5,8,11,4,10,6,14,9,13,12,15}; // 84B408, view zero
            const bool dry=ground.image[n]>=c.irrigation->baseImage+18;
            ground.image[n]=c.irrigation->baseImage+variants[mask]+(dry?18:0);
            ground.subTile[n]&=0xf0;ground.draw[n]|=0x40;sync(n);
        }
    }else{
        if(orientation>=4)return false;
        const auto [dx,dy]=originalShoreOutward[orientation];
        const auto bank=[&](int xx,int yy){
            if(!inside(xx,yy)||c.terrainOwners->at(cell(xx,yy)))return false;
            const auto flags=c.terrain->at(cell(xx,yy));
            return flags==0x80||flags==0xc0;
        };
        // HYPOTHESIS(player-bridge-bank): admit flat unowned abutments.
        // 4243E0 also probes river-object neighbors and map-edge geometry.
        if(!bank(x-dx,y-dy))return false;
        std::vector<size_t> span;
        for(int xx=x,yy=y;inside(xx,yy)&&span.size()<7;xx+=dx,yy+=dy){
            const size_t at=cell(xx,yy);
            if((c.terrain->at(at)&0x9004c)!=4||c.terrainOwners->at(at))break;
            for(int offset:offsets){
                const auto near=size_t(int64_t(at)+offset);
                if(near<51984&&(c.terrain->at(near)&0x44)==0x44)return false;
            }
            span.push_back(at);
        }
        if(span.empty()||!bank(int(x)+dx*int(span.size()),int(y)+dy*int(span.size())))return false;
        // 424640 stamps road over water. 424690 selects the overlay from
        // T(491) by span length, direction and position, leaving water art intact.
        const size_t length=span.size(),first=candidate.general.imageIndex[0x91];
        for(size_t n=0;n<length;++n){
            const size_t variant=length*(length-1)+(orientation==0?n:orientation==1?2*length-1-n:orientation==2?length-1-n:length+n);
            const size_t id=first+variant,at=span[n];
            if(!first||id>candidate.general.sprites.size())return false;
            const auto& sprite=candidate.general.sprites[id-1];
            const auto xx=uint16_t(x+dx*int(n)),yy=uint16_t(y+dy*int(n));
            OriginalSceneOverlay overlay{"DATA/China_General.sg3",uint32_t(id),2,xx,yy,0,40-sprite.height,
                {uint32_t(xx)+yy,xx,4,at},0,2,0};
            candidate.seed.overlays.push_back(overlay);scene.overlays.push_back(overlay);
            c.terrain->at(at)|=0x40;c.movement->cells[at]=4;sync(at);
        }
        price*=int32_t(length);
    }
    if(!originalPlayerBuildingCharge(c,price))return false;
    city.figures.passability=c.movement;
    const auto networks=originalFigureRoadNetworks(city.figures);
    const auto ranks=networks?originalBuildingRankedRoadNetworks(*networks):std::nullopt;
    if(!networks||!ranks)return false;
    city.figures.roadNetworks=c.roadNetworks=*networks;c.rankedNetworks=*ranks;
    candidate.chainInitial=city.figures;
    return true;
}
bool AppMapSurface::stageSpecialFootprint(Playback& candidate,OriginalBuildingScene& scene,
    const OriginalBuildingFootprint& f,const std::vector<OriginalBuildingComponent>& parts,std::vector<size_t>& extra){
    auto& c=*candidate.chainCombined.buildingContext;
    if(!c.resourceGrowth||!c.terrain||!c.terrainOwners)return false;
    auto& growth=*c.resourceGrowth;
    auto& ground=growth.surface;
    const unsigned orientation=*f.imageInputs->marketOrientation;
    const int x=f.x,y=f.y,width=originalFootprintWidth(f),height=originalFootprintHeight(f);
    const auto cell=[&](int xx,int yy){return *c.cropBase+size_t(xx)+228u*size_t(yy);};
    const auto inside=[&](int xx,int yy){return xx>=0&&yy>=0&&xx<int(*c.activeSide)&&yy<int(*c.activeSide);};
    if(!inside(x,y)||!inside(x+width-1,y+height-1))return false;
    const auto word=[](const OriginalBuildingComponent& part){
        return (part.binding.tileset<<14)|(part.binding.physicalId-201);
    };
    if(f.type==110){
        // 5074D0 tests the underground water byte >=5 somewhere in 852E70.
        bool water=false;
        for(int yy=y;yy<y+height;++yy)for(int xx=x;xx<x+width;++xx)
            water|=ground.fertility.at(cell(xx,yy))>=5;
        if(!water)return false;
        for(const auto& part:parts)
            if(!originalPlayerBuildingDryFootprint(c,x+part.x,y+part.y,uint16_t(f.slot),word(part),part.side))return false;
        return true;
    }
    const auto stamp=[&](int xx,int yy,unsigned side,uint32_t image,uint32_t flags){
        for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx){
            const auto at=cell(xx+dx,yy+dy);
            c.terrain->at(at)=ground.terrain[at]|=flags;
            c.terrainOwners->at(at)=growth.owners[at]=uint16_t(f.slot);
            ground.image[at]=image;ground.subTile[at]=uint8_t((ground.subTile[at]&0xe0)|(side-1));
            ground.draw[at]=uint8_t(dx+8*dy+(dx==0&&dy+1==side?0x40:0));
        }
    };
    if(f.type==130||f.type==232){
        // 850FC0 has three road descriptors and four replacement wall
        // descriptors. 414830 places a residential gate over a single road.
        std::vector<size_t> walls;
        for(const auto& part:parts){
            const auto at=cell(x+part.x,y+part.y);
            const auto flags=c.terrain->at(at);
            const auto owner=c.terrainOwners->at(at);
            const bool road=f.type==232||(orientation&1?part.y==2:part.x==2);
            const bool wall=f.type==130&&(orientation&1?part.x==1:part.y==1)&&!road;
            if(wall){
                const auto old=candidate.chainCombined.buildings.find(owner);
                if(!owner||old==candidate.chainCombined.buildings.end()||
                   old->second.state.building.type!=129||old->second.state.building.size!=1)return false;
                walls.push_back(owner);
            }else if(owner||(road?flags!=0xc0:flags!=0x80))return false;
        }
        for(const auto& part:parts){
            const bool road=f.type==232||(orientation&1?part.y==2:part.x==2);
            stamp(x+part.x,y+part.y,1,word(part),road?8u:0x8008u);
        }
        if(f.type==232){
            // 415635 chooses the base orientation and 415694 adds its arch.
            const auto& part=parts.front();
            const OriginalSceneOverlay arch{"DATA/China_General.sg3",part.binding.physicalId+2,2,f.x,f.y,
                (orientation&1)?0:10,-39,{uint32_t(f.x)+f.y,f.x,4,cell(x,y)},0,2,f.slot};
            candidate.seed.overlays.push_back(arch);scene.overlays.push_back(arch);
        }
        for(size_t slot:walls){
            candidate.chainCombined.buildings.at(slot).state.inputs.alive=0;
            if(!releaseReusedBuildingSlot(candidate,scene,slot))return false;
            candidate.chainSelections.erase(slot);
            candidate.buildings.slotTypes[slot]=c.irrigation->ownerTypes[slot]=0;
            c.disasters->freeBuildingSlots->push_back(slot);
            --candidate.seed.liveRecords;--scene.liveRecords;
        }
        return true;
    }
    const bool quay=f.type==56;
    const auto [dx,dy]=originalQuayLanding[orientation];
    const auto [jx,jy]=originalShoreJetty[orientation];
    const int shoreX=quay?x+dx:x,shoreY=quay?y+dy:y;
    if(!originalPlayerShoreSite(c,shoreX,shoreY,orientation))return false;
    if(quay&&!originalPlayerBuildingDryFootprint(c,x,y,uint16_t(f.slot),word(parts.front()),4))return false;
    const auto& archive=candidate.general;
    const size_t first=quay?archive.imageIndex[0x26]:parts.front().binding.physicalId-orientation;
    if(!first||first<201||first+orientation+4>archive.sprites.size())return false;
    const uint32_t image=quay?(2u<<14)|uint32_t(first+orientation-201):word(parts.front());
    stamp(shoreX,shoreY,2,image,8);
    if(quay)for(int yy=0;yy<2;++yy)for(int xx=0;xx<2;++xx)extra.push_back(cell(shoreX+xx,shoreY+yy));
    if(f.type!=203){
        stamp(shoreX+jx,shoreY+jy,1,(2u<<14)|uint32_t(first+orientation+4-201),0x400000c);
        extra.push_back(cell(shoreX+jx,shoreY+jy));
    }
    return true;
}
bool AppMapSurface::stagePlayerBuilding(Playback* candidate,OriginalBuildingScene& scene,
        uint16_t type,uint16_t x,uint16_t y,int partner,unsigned orientation,bool charge,size_t* placedSlot) try {
        const bool house=type==2||type==11;
        const bool hempFarm=type==192,hempField=type==194;
        const bool foodFarm=type==193,wheatField=type==195,foodField=type==196,riceField=type==197,cabbageField=type==198,soybeanField=type==199;
        const bool orchard=originalOrchardShed(type)||(type>=26&&type<=28);
        const bool cropFarm=originalCropHold(type),cropField=originalBuildingIsCropField(type);
        const bool dynasty=originalDynastyOre(type)||originalDynastyWorkshop(type)||originalDynastyAesthetic(type)||
            type==48||type==75||type==213||orchard;
        const bool special=originalBuildingSpecialSite(type);
        const auto descriptor=(dynasty||special)?originalBuildingCatalogFind(type):std::nullopt;
        if(dynasty&&!descriptor)return false;
        const bool paving=type==111||type==113;
        const bool wallType=type==129||type==231;
        const bool fortOrDefense=type==131||type==220||type==221||type==223||type==224||type==225;
        const bool extraReligion=type==216||type==217||type==218;
        const int16_t initialHouseModel=type==11?8:0;
        if(!special&&!dynasty&&!house&&!wallType&&!fortOrDefense&&!extraReligion&&type!=31&&type!=33&&type!=35&&type!=36&&type!=38&&type!=40&&type!=43&&type!=44&&type!=47&&type!=52&&type!=53&&type!=54&&type!=58&&type!=72&&type!=119&&type!=122&&type!=124&&type!=125&&type!=126&&type!=127&&type!=28&&type!=192&&type!=193&&type!=194&&type!=195&&type!=196&&type!=197&&type!=198&&type!=199&&type!=239&&type!=207&&type!=208&&type!=209&&type!=211&&type!=212&&type!=214&&type!=215&&type!=219&&type!=226&&type!=233&&type!=235&&type!=236)return false;
        const unsigned side=descriptor?descriptor->side:(cropField||type==126||wallType)?1:(type==53||type==122)?5:(type==233||type==11||type==58||type==216||type==218)?4:(type==40||type==54||type==212||type==219||foodFarm)?3:2;
        auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.figures.buildings)return false;
        auto& c=*city.buildingContext;
        if(type==123||type==202)return stageSpecialTerrain(*candidate,scene,type,x,y,orientation);
        if(special&&orientation>=4)return false;
        const auto live=[](const auto& building){
            const auto alive=building.state.inputs.alive;
            return alive==1||alive==3;
        };
        if(type==56){
            const auto eligible=[&](unsigned index){
                return originalPlayerTradePartnerHasQuota(c,index,true)&&
                    std::none_of(city.buildings.begin(),city.buildings.end(),[&](const auto& entry){
                        const auto& b=entry.second;
                        return live(b)&&originalBuildingTradingDepot(b.state.building.type)&&b.state.inputs.model==int(index);
                    });
            };
            if(partner<0)for(unsigned index=0;index<22;++index)if(eligible(index)){partner=int(index);break;}
            if(partner<0||!eligible(unsigned(partner)))return false;
        }
        if(type==110&&(!c.statistics||c.statistics->alternateBuilding||
            std::any_of(city.buildings.begin(),city.buildings.end(),[&](const auto& entry){
                return live(entry.second)&&entry.second.state.building.type==110;
            })))return false;
        // 5DB960/5DB9C0: listed partner and at least one positive trade quota.
        // HYPOTHESIS(player-trading-station-access): the scenario's station
        // availability and route topology still require live-original comparison.
        if(type==58){
            if(partner<0||!originalPlayerLandTradePartnerHasQuota(c,size_t(partner)))return false;
            for(const auto& [_,existing]:city.buildings)if(existing.state.building.type==58&&
                (existing.state.inputs.alive==1||existing.state.inputs.alive==3)&&existing.state.inputs.model==partner)return false;
        }
        if(type==209)for(const auto& [_,existing]:city.buildings)
            if(existing.state.building.type==209&&(existing.state.inputs.alive==1||existing.state.inputs.alive==3))return false;
        if(type==125){ // 507FE0: a live, staffed administrative city is required.
            const auto admin=std::find_if(city.buildings.begin(),city.buildings.end(),[](const auto& entry){
                const auto& s=entry.second.state;return s.building.type==209&&(s.inputs.alive==1||s.inputs.alive==3)&&s.inputs.workers>0;});
            if(admin==city.buildings.end())return false;
        }
        if((type==215||type==216||type==217||type==218||type==219)&&(!c.religion||!c.religion->worship[(type==215||type==216)?1:(type==217||type==218)?2:3].enabled))return false;
        std::optional<int16_t> academyInput;
        if(type==219||type==125){academyInput=originalPlayerAcademyInput(c);if(!academyInput)return false;}
        // HYPOTHESIS(player-weaponsmith-production): choose available metal input
        // (local bronze 11 / iron 15 / steel 16, else trade seller) matching
        // city_mission_construction.hpp:106. Constructor preference order and
        // exact progress cap still require live DATA1024 comparison.
        std::optional<int16_t> weaponsmithInput;
        if(type==226){
            if(c.empireProduction){
                for(unsigned r:{11u,15u,16u})if(c.empireProduction->at(r)){weaponsmithInput=int16_t(r);break;}
                if(!weaponsmithInput&&c.trade&&c.statistics&&
                   c.statistics->currentFaction>=0&&c.statistics->currentFaction<22){
                    const auto own=size_t(c.statistics->currentFaction);
                    for(unsigned r:{11u,15u,16u}){
                        for(size_t n=0;n<c.trade->partners.size();++n){
                            const auto& p=c.trade->partners[n];
                            if(n==own||!p.alive||!p.enabled||(p.blocked&4)||p.kind==6||
                               (p.kind==0&&p.faction==own)||p.access.placeVisible==0)continue;
                            if(std::find(p.sells.begin(),p.sells.end(),r)!=p.sells.end()){weaponsmithInput=int16_t(r);break;}
                        }
                        if(weaponsmithInput)break;
                    }
                }
            }else weaponsmithInput=int16_t(11);
            if(!weaponsmithInput)return false;
        }
        if(!c.disasters||!c.disasters->freeBuildingSlots||
           !c.disasters->buildingSerial||!c.buildings||!c.buildingInputs||
           !c.terrainRandom||!c.terrainOwners||!c.cropBase||!c.activeSide||!c.buildingModels||!c.buildingModels->count(type)||
           !c.employmentModel||!c.employmentModel->count(type)||!c.movement||!c.irrigation||!c.roadEndpoints||
           !city.rebuiltMovementTerrain||city.rebuiltMovementTerrain->size()!=51984||c.roadNetworks.size()!=51984||
           !c.highestBuildingSlot||!c.poolRoadAccess||!c.poolRoadReachable||!c.poolRoadSelected||!c.poolHookRoadAccess||
           !c.treasury||!originalPlayerConstructionFunds(*c.treasury)||
           c.movement->cells.size()!=51984||c.irrigation->image.size()!=51984||
           c.irrigation->subTile.size()!=51984||c.irrigation->owners.size()!=51984||
           city.figures.terrain.size()!=51984||city.figures.buildingOwners.size()!=51984||
           !scene.surface.valid()||!candidate->seed.surface.valid())return false;
        if(type==35&&!originalPlayerClaySite(c,x,y))return false;
        if((type==39||type==41)&&!originalPlayerSmelterSite(c,x,y,type,side))return false;
        // HYPOTHESIS(player-hunter-site): use the ordinary dry 2x2 tool at
        // locally available meat sites. 7C09B4+260 -> 416CA0 returns 4.
        if(type==33&&(!c.empireProduction||!c.unavailableResources||
            !c.empireProduction->at(4)||c.unavailableResources->at(4)))return false;
        // HYPOTHESIS(player-fishing-quay-site): the quay tool needs dry 2x2
        // cells beside actual water. Its original orientation anchor is
        // recorded in STATUS.md as unverified.
        if(type==31&&!originalPlayerFishingQuaySite(c,x,y))return false;
        // HYPOTHESIS(player-well-dry-site): reuse the common 2x2 dry placement
        // transaction. An additional underground-water gate is not yet traced.
        // HYPOTHESIS(player-hemp-availability): expose both tools only while
        // local hemp production is permitted and the resource is available.
        if((hempFarm||hempField)&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(19)||c.unavailableResources->at(19)))return false;
        // HYPOTHESIS(player-food-farm-availability): use the same local
        // crop gate as the live farmhouse. Xia V grows wheat without millet.
        if(foodFarm&&(!c.empireProduction||!c.unavailableResources||
           !originalBuildingHasFoodCrop(*c.empireProduction,&*c.unavailableResources)))return false;
        // HYPOTHESIS(player-millet-availability): local millet for its field.
        if(foodField&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(5)||c.unavailableResources->at(5)))return false;
        // HYPOTHESIS(player-wheat-availability): mirror the millet gate for
        // local wheat resource 7 (DATA1024 4C18C0 maps type195 to 7).
        if(wheatField&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(7)||c.unavailableResources->at(7)))return false;
        // HYPOTHESIS(player-soybean-availability): mirror the millet and wheat
        // gates for local soybean resource 1 (DATA1024 4C18C0 maps 199 to 1).
        if(soybeanField&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(1)||c.unavailableResources->at(1)))return false;
        if(riceField&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(6)||c.unavailableResources->at(6)))return false;
        if(cabbageField&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(3)||c.unavailableResources->at(3)))return false;
        // HYPOTHESIS(player-dynasty-constructor): orchard tools use the
        // shared crop-hold availability gate and the common fresh payload.
        if(orchard){
            const unsigned resource=originalOrchardResource(type);
            if(!c.empireProduction||!c.unavailableResources||
               !c.empireProduction->at(resource)||c.unavailableResources->at(resource))return false;
        }
        // HYPOTHESIS(player-fishing-quay-availability): expose the tool only
        // while local fish resource2 production is permitted.
        if(type==31&&(!c.empireProduction||!c.unavailableResources||
           !c.empireProduction->at(2)||c.unavailableResources->at(2)))return false;
        const auto allocation=originalBuildingNextSlot(c);
        if(!allocation)return false;
        const size_t slot=allocation->first;
        const bool reused=allocation->second;
        if(slot>=city.postFigureRegistry.size()||slot>=candidate->buildings.slotTypes.size()||
           slot>=c.irrigation->ownerTypes.size())return false;
        if(reused){if(!releaseReusedBuildingSlot(*candidate,scene,slot))return false;}
        else if(city.buildings.count(slot)||c.buildings->count(slot)||
                 c.buildingInputs->count(slot)||city.figures.buildings->count(slot))return false;
        const uint32_t serial=*c.disasters->buildingSerial;
        if(serial==UINT32_MAX)return false;
        const uint64_t at=uint64_t(*c.cropBase)+x+228u*y;if(at>=51984||c.terrainRandom->size()!=51984)return false;
        const unsigned orient=orientation&1u;
        OriginalBuildingFootprint f;f.type=type;f.slot=slot;f.x=x;f.y=y;f.size=uint8_t(side);
        if(type==209){f.width=orient?8:4;f.height=orient?4:8;}
        if(type==110){f.width=orient?10:5;f.height=orient?5:10;}
        if(type==130){f.width=orient?3:5;f.height=orient?5:3;}
        f.imageInputs.emplace();f.imageInputs->gridIndex=uint32_t(at);f.imageInputs->randomByte=c.terrainRandom->at(at);
        if(special||type==116||type==117)f.imageInputs->marketOrientation=uint8_t(orientation&3u);
        if(type==232&&y>0&&unsigned(y)+1<*c.activeSide&&c.terrain){
            const auto road=[&](size_t cell){return (c.terrain->at(cell)&0x40)!=0;};
            if(road(at-228)||road(at+228))f.imageInputs->marketOrientation=0;
            else if((x>0&&road(at-1))||(unsigned(x)+1<*c.activeSide&&road(at+1)))f.imageInputs->marketOrientation=1;
        }
        if(wallType||type==232){f.imageInputs->wallMask=0;f.imageInputs->savedView=0;}
        // 426DF0/4BA6F0 feed the later ordered road and dispatch passes.
        // HYPOTHESIS(player-building-road-cache-refresh): placeRoad rebuilds
        // the movement masks and network labels before a following building
        // placement, so this selection sees the same pause's new road.
        const int64_t entry=int64_t(*c.cropBase)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
        if(entry<0||entry>=51984||!c.terrainOwners)return false;
        const auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
        const auto ranks=originalBuildingRankedRoadNetworks(c.roadNetworks);
        if(!distance||!ranks)return false;
        OriginalBuildingRoadInputs roads;roads.cropBase=*c.cropBase;roads.terrain=*city.rebuiltMovementTerrain;
        roads.owners=*c.terrainOwners;roads.distance=*distance;roads.networks=c.roadNetworks;roads.rankedNetworks=*ranks;
        roads.ownerTypes=c.irrigation->ownerTypes;
        auto road=house?originalBuildingHouseRoadAccess(f,roads,false):originalBuildingRoadAccess(f,roads);
        auto adjacent=(type==209||type==110||type==130)?road:originalBuildingHouseRoadAccess(f,roads,false);
        if(!road||!adjacent)return false;
        if(house||type==209)f.imageInputs->savedView=0;
        // HYPOTHESIS(player-special-constructor): reuse the common payload
        // defaults for fresh special sites and the trading-depot Goods record.
        // HYPOTHESIS(player-dynasty-constructor): initialize the newly
        // admitted classes through their shared fresh-building payloads.
        // HYPOTHESIS(player-garden-initial-state): generic Industrial defaults
        // are used for freshly placed pavilions and private gardens; compare an original placement.
        // HYPOTHESIS(player-herbalist-initial-state): 51C0B0 uses the common
        // service constructor. Compare a player-built type 207 before its first update.
        // HYPOTHESIS(player-acupuncture-initial-state): 51C0D0 uses the same
        // base constructor; compare the fresh type 208 payload to an original placement.
        // HYPOTHESIS(player-music-school-initial-state): 48A8E0 uses the
        // entertainment-school constructor; compare its fresh saved payload.
        // HYPOTHESIS(player-acrobat-school-initial-state): 48A900 uses the
        // same base constructor; compare its fresh saved payload.
        // Type127 cWatchtower (ctor 0x5B4000, factory 0x5B3B10) shares the
        // well data block; row 0x824180 selects 0x488/0x489, China_Safety.bmp.
        if(type==72||type==124||type==127)f.wellImageInputs=OriginalWellImageInputs{0,0};
        if(type==214||type==215||type==219)f.imageInputs->religiousCode=type==214?0x481:type==215?0x49b:0x49f; // 5AAEA0 -> 5AB0D0
        if(type==54||originalBuildingTradingDepot(type))f.imageInputs->compartments=std::vector<OriginalStorageCompartment>(type==54?8:15,{0,0,400});
        // HYPOTHESIS(player-building-animation-zero): the created footprint's
        // fresh draw-corner animation byte starts at zero.
        f.animationInputs=OriginalBuildingAnimationInputs{0,0,0,uint8_t(0),uint8_t(0),uint16_t(slot)};
        if(type==125)f.animationInputs->stock=0;
        const auto components=bindOriginalBuildingComponents(f,"DATA/China_General.sg3",candidate->general);
        if(!components||components->size()!=(originalBuildingTradingDepot(type)?16u:type==54?9u:(type==209||type==110)?2u:type==130?15u:paving?side*side:1u)||components->front().binding.physicalId<201)return false;
        const auto& binding=components->front().binding;
        const uint32_t image=(binding.tileset<<14)|(binding.physicalId-201);
        if(!c.terrain)return false;
        // HYPOTHESIS(player-crop-field-placement): hemp and millet fields use
        // the dry 0x80 placement transaction for their one-cell footprint.
        // HYPOTHESIS(admin-city-placement-weight): the first descriptor piece
        // supplies the initial desirability weight; compare an original placement.
        const auto weight=originalPlayerPlacementWeight(*c.terrain,size_t(at),type==209?4:side,c.buildingModels->at(type)[12]);
        const auto perimeterBonus=house?originalPlayerPerimeterBonus(*c.terrain,size_t(at),side):std::optional<bool>{false};
        if(!perimeterBonus)return false;
        bool stamped=false;
        std::vector<size_t> extraCells;
        if(type==203||type==210||type==56||type==110||type==130||type==232){
            if(!stageSpecialFootprint(*candidate,scene,f,*components,extraCells))return false;
            stamped=true;
        }else if(type==209){const auto& second=components->at(1).binding;if(second.physicalId<201)return false;
            stamped=originalPlayerAdminCityStamp(c,x,y,uint16_t(slot),orient,{image,(second.tileset<<14)|(second.physicalId-201)});
        }else if(type==126)stamped=originalPlayerRoadblockFootprint(c,x,y,uint16_t(slot),image);
        else stamped=originalPlayerBuildingDryFootprint(c,x,y,uint16_t(slot),image,side,type==37);
        if(!weight||!stamped||(charge&&!originalPlayerBuildingCharge(c,c.buildingModels->at(type)[0])))return false;
        if(type==54||originalBuildingTradingDepot(type)||paving)for(const auto& component:*components){
            if(component.side!=1||component.binding.physicalId<201)return false;
            const size_t cell=size_t(at)+component.x+228*component.y;
            auto& ground=c.resourceGrowth->surface;
            ground.image[cell]=(component.binding.tileset<<14)|(component.binding.physicalId-201);
            ground.draw[cell]|=0x40;ground.subTile[cell]=0; // 5D6B14/5D6095
        }
        OriginalBuildingUpdateInputs i;originalPlayerBuildingIdentity(i,slot,serial);i.alive=3;i.faction=1;i.enabled=1;
        i.random=i.fireDirection=c.terrainRandom->at(at)&127;i.direction=c.terrainRandom->at(at)&6;
        i.desirabilityBonus=uint8_t(*perimeterBonus);
        i.modelDesirability=0;i.modelDesirabilityBonus=i.desirabilityBonus;i.modelUpgrade=0;i.supplierStatus=0;i.nextPart=0;
        i.sentimentFoodDelay=0;i.sentimentBuildingWeight=*weight;
        if(originalBuildingTradingDepot(type))i.model=int16_t(partner);
        if(type==110){i.menagerieAnimals.emplace();c.statistics->alternateBuilding=int32_t(slot);}
        if(type==210)i.direction=uint8_t(orientation);
        if(house){
            // The new House object already holds 10 at +8C on return from 42D540.
            i.house.emplace();i.houseInUse=1;i.watchRisk=10;
            // HYPOTHESIS(player-elite-house-initial-state): 518E0F..518E1E
            // selects max(0,type-3). Compare the remaining default
            // initial inputs against an originally placed unoccupied lot.
            i.model=initialHouseModel;
        }else if(!cropField&&type!=233&&type!=235){
            i.hookIndustry.emplace();
            // HYPOTHESIS(inspector-fresh-hook-enabled): the new inspector data's
            // +69 byte is initialized to one by the factory.
            i.hookIndustry->at(0x69-4)=1;
            if(special||type==116||type==117)i.hookIndustry->at(0x60-4)=uint8_t(orientation&3u);
        }
        // At N140, common initialization sets the ironworks output at +47 to 15.
        if(type==40)i.output=15;
        // HYPOTHESIS(player-kiln-initial-state): a fresh kiln consumes clay
        // (18) and produces ceramics (25); compare its constructor in DATA1024.
        if(type==43)i.output=25;
        // HYPOTHESIS(player-weaver-initial-state): fresh Weaver has no stock; 7BF410 consumes raw silk12 and outputs silk24.
        if(type==47)i.output=24;
        // HYPOTHESIS(player-lacquerware-maker): type 44 starts empty, consumes lacquer 14 and produces ware 22.
        if(type==44)i.output=22;
        // HYPOTHESIS(player-clay-initial-state): fresh Clay produces resource
        // 18 without input stock, as in the saved Clay records.
        if(type==35)i.output=18;
        // 0x5F4C60 stores vtable+0x260's constant2 into data+0x47; the hook's
        // cart carries that byte as resource2.  No stock or progress is invented.
        if(type==31)i.output=2;
        if(type==33)i.output=4; // 5F3855 supplies the Hunter's meat cargo from +47.
        // HYPOTHESIS(stoneworks-initial-output): the pending quarry in the
        // original Qin save one update after placement has output 20.
        if(type==36)i.output=20;
        if(type==219||type==125)i.model=*academyInput; // 5AB8C0/508090: selected paper or wood input.
        if(type==226){i.output=21;i.model=*weaponsmithInput;} // HYPOTHESIS(player-weaponsmith-production): output weapons 21 from selected metal.
        if(type==38)i.output=10; // 7C06FC+260 = 4F14E0
        // HYPOTHESIS(player-hemp-initial-state): new crop payload and the
        // two farm worker counts start empty; only the field produces resource 19.
        if(cropFarm)i.cropWorkers=std::array<int32_t,2>{};
        // HYPOTHESIS(player-food-farm-initial-state): fresh MultipleCropHold
        // starts with five empty 400-unit bays and no workers.
        if(foodFarm)i.cropBays=std::array<OriginalStorageCompartment,5>{{{0,0,400},{0,0,400},{0,0,400},{0,0,400},{0,0,400}}};
        if(descriptor&&type!=239)i.output=descriptor->outputResource;
        if(cropField){
            const auto crop=originalBuildingCatalogFind(type);
            if(!crop)return false;
            i.output=crop->outputResource;
            i.industry.emplace();
        }
        std::optional<size_t> storagePolicy;
        if(type==53){
            if(!c.goodsRecords||!city.figures.goods||!c.warehouseFoodFlags||
               c.goodsRecords->size()!=city.figures.goods->policies.size())return false;
            for(size_t n=1;n<c.goodsRecords->size();++n)if(!c.goodsRecords->at(n).alive){storagePolicy=n;break;}
            if(!storagePolicy)return false;
            // 5566CB -> 4AFE60 -> 555190 initializes eight 400-unit bays.
            // The food-list count chooses the per-resource limit. The existing
            // saved classification supplies that list for this city.
            // The two opening Xia missions match fresh original placements.
            // HYPOTHESIS(player-mill-food-list): in later missions, the saved
            // flags continue to match the refreshed 5DC860 list.
            OriginalFigureStoragePolicy policy;
            unsigned foods=0;for(unsigned r=1;r<=9;++r)foods+=c.warehouseFoodFlags->at(r)!=0;
            const int limit=foods==0?0:foods==1?3200:foods==2?1600:foods==3?1200:800;
            for(unsigned r=0;r<=28;++r){policy.accept[r]=1;policy.limit[r]=int16_t(limit);}
            for(unsigned r=1;r<=9;++r)if(c.warehouseFoodFlags->at(r))policy.accept[r]=2;
            c.goodsRecords->at(*storagePolicy)={int16_t(slot),1,policy.accept};
            city.figures.goods->policies[*storagePolicy]=policy;c.goods=city.figures.goods;
        }
        if(type==54){
            if(!c.goodsRecords||!city.figures.goods||!c.empireProduction||!c.trade||!c.unavailableResources||
               !c.warehouseFoodFlags||!c.warehouseResourceFlags||
               !city.scenarioMessages||city.scenarioMessages->count>city.scenarioMessages->records.size()||
               c.goodsRecords->size()!=city.figures.goods->policies.size())return false;
            const auto eventResources=originalPlayerEventResources(*city.scenarioMessages);
            auto& records=*c.goodsRecords;auto& policies=city.figures.goods->policies;
            for(size_t n=1;n<records.size();++n)if(!records[n].alive){storagePolicy=n;break;}
            if(!storagePolicy)return false; // 506610 can append; that path is unbound.
            OriginalFigureStoragePolicy policy;
            // HYPOTHESIS(warehouse-policy-resource-availability): the bound
            // production and partner access fields stand in for the empire
            // queries. 5DCA16/5DCA39 set available flags without clearing
            // an earlier city's or an earlier year's retained values.
            const bool localOnly=candidate->campaign&&xiaLocalStorage(*candidate->campaign);
            const auto traded=[&](unsigned resource){
                return std::any_of(c.trade->partners.begin(),c.trade->partners.end(),[&](const auto& partner){
                    return partner.access.buy[resource]||partner.access.sell[resource];
                });
            };
            for(unsigned r=0;r<=28;++r){
                const bool known=c.warehouseResourceFlags->at(r)||c.empireProduction->at(r)||
                    c.unavailableResources->at(r)!=0;
                bool accessible=localOnly?bool(c.empireProduction->at(r)):(known||traded(r)||eventResources[r]);
                if((r==15&&traded(16))||(r==23&&traded(22)))accessible=false;
                if(r>=1&&r<=27&&accessible)c.warehouseResourceFlags->at(r)=1;
                if(r>=1&&r<=9&&known&&accessible)c.warehouseFoodFlags->at(r)=1;
                policy.accept[r]=uint8_t(r<=9||r==28||!accessible);
                policy.trade[r]=9;policy.limit[r]=int16_t(8*400);
            }
            records[*storagePolicy]={int16_t(slot),1,policy.accept};policies[*storagePolicy]=policy;
            c.goods=city.figures.goods;
        }
        if(originalBuildingTradingDepot(type)){
            if(!c.goodsRecords||!city.figures.goods||!c.trade||c.goodsRecords->size()!=city.figures.goods->policies.size())return false;
            auto& records=*c.goodsRecords;auto& policies=city.figures.goods->policies;
            for(size_t n=1;n<records.size();++n)if(!records[n].alive){storagePolicy=n;break;}
            if(!storagePolicy)return false;
            // HYPOTHESIS(player-trading-station-policy): 5DEF80 initializes
            // trade modes to 9 and limits from the selected partner's quotas.
            OriginalFigureStoragePolicy policy;const auto& p=c.trade->partners[size_t(partner)];
            for(unsigned r=0;r<29;++r){policy.accept[r]=uint8_t(!p.access.buy[r]&&!p.access.sell[r]);policy.trade[r]=9;
                policy.limit[r]=int16_t(p.quota[r]?std::min(32767,int(p.quota[r])*100):3200);}
            records[*storagePolicy]={int16_t(slot),1,policy.accept};policies[*storagePolicy]=policy;c.goods=city.figures.goods;
        }
        std::optional<OriginalBuildingProductionInputs> production;
        // HYPOTHESIS(player-hunter-initial-state): the newly built tent
        // starts with empty production, a zero dispatch count and no prey link.
        if(originalDynastyOre(type)||originalDynastyWorkshop(type)||type==48||
           type==31||type==33||type==35||type==36||type==38||type==40||type==43||type==44||type==47||type==226){
            production.emplace();
            production->enabled=1;
            production->industry=*i.hookIndustry;
            if(descriptor)production->primaryResource=descriptor->inputResource;
            if(type==42)production->secondaryResource=18; // 7BFEE0+268 -> 5F5130
            if(type==43||type==44||type==47)production->primaryResource=type==47?12:type==44?14:18;
            if(type==226)production->primaryResource=*weaponsmithInput;
        }
        OriginalBuildingUpdateContext local(OriginalBuildingUpdateScope::AdmittedTicks,true);
        local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
        local.requiredWorkers=c.employmentModel->at(type);
        if(cropFarm||cropField){
            if(!c.cropServices||!c.terrain)return false;
            local.typeDisabled=c.cropServices->disabled[type]!=0;
            local.terrainFlags=c.terrain->at(size_t(at));
        }
        // 5F1440 uses the active Festival4 mode and deity also decoded
        // for the city's harvest service. 48E680 selects deity 0 for
        // logging sheds and deity 2 for clay pits, stoneworks and pottery kilns.
        if(type==35||type==36||type==38||type==43||type==44||type==47){
            if(!c.harvestFestivalDeity)return false;
            // HYPOTHESIS(player-weaver-festival): no festival boost until 48E680 is traced.
            local.festivalProductionBoost=(type==44||type==47)?false:*c.harvestFestivalDeity==(type==38?0:2);
        }
        if(production&&descriptor)local.festivalProductionBoost=c.harvestFestivalDeity&&
            originalBuildingCropFestivalBoost(type,*c.harvestFestivalDeity);
        if(type==33)local.festivalProductionBoost=false; // 48E680 has no Hunter row.
        if(type==226)local.festivalProductionBoost=c.harvestFestivalDeity&&originalBuildingCropFestivalBoost(type,*c.harvestFestivalDeity);
        if(c.unavailableResources)local.unavailable=c.unavailableResources->at(i.output);
        if(production&&!c.productionInputs)return false;
        if(house&&(!c.houses||!c.houseModelCapacity||!c.houseModelCapacity->count(initialHouseModel)))return false;
        OriginalBuildingUpdateState created{f,i,production};
        if(house){
            originalBindVacantHouseGround(*c.resourceGrowth,candidate->terrainArchive);
            created.roadFailureCount=0;created.houseCapacity=OriginalBuildingHouseCapacityInputs{type,initialHouseModel,0,0,0,0,0};
            c.houses->emplace(slot,*created.houseCapacity);}
        city.buildings.emplace(slot,OriginalCombinedBuilding{created,local});
        c.buildings->emplace(slot,f);c.buildingInputs->emplace(slot,i);
        if(production)c.productionInputs->emplace(slot,*production);
        OriginalFigureBuildingLink link;link.type=type;link.alive=3;link.x=x;link.y=y;link.cell=uint32_t(at);link.size=uint8_t(side);
        if(type==233||type==236)link.canalCampWorkers=0;
        if(cropFarm){link.harvestFarmers=0;link.suppliers=0;link.cropSearchComplete=true;
            city.figures.workerRoadExits[slot]=adjacent->selected?
                std::make_optional(std::make_pair(adjacent->x,adjacent->y)):std::nullopt;}
        if(foodFarm)link.storage=std::vector<OriginalStorageCompartment>(i.cropBays->begin(),i.cropBays->end());
        if(cropField){link.cropDelivery.emplace();link.cropDelivery->progress=0;
            link.cropDelivery->monthly.emplace();}
        if(type==39||type==41||type==48||type==75||type==213||type==33||type==40||type==36||type==38||type==211||type==212||type==214||type==215||type==219||type==226)link.delegatedCount=0;
        if(type==214||type==215||type==219){
            link.shrineReligion=type==214?0:type==215?1:3; // 5AB080 maps 214/215/219 to 0/1/3.
            // HYPOTHESIS(player-shrine-elite): 5AB0D0 copies the religion
            // manager's elite flag. Reuse a saved peer when available; an
            // absent peer defaults to ordinary-house service.
            link.shrineElite=0;
            for(const auto& entry:*city.figures.buildings)if(entry.second.type==type&&
                (entry.second.alive==1||entry.second.alive==3)&&entry.second.shrineElite){
                link.shrineElite=*entry.second.shrineElite;break;
            }
        }
        // HYPOTHESIS(dynasty-theatre-entertainment): keep the three service
        // timers in the existing entertainment payload for live playback.
        if(type==75){link.entertainment=std::array<uint8_t,3>{};link.entertainmentRoad=1;}
        if(type==36)link.quarryCartCount=0;
        link.outputResource=i.output;
        if(type==219||type==125||type==226)link.traderFaction=i.model; // Combined mirrors common+16 from the figure link.
        if(house){
            link.accepting=1;link.watchRisk=i.watchRisk;link.houseModel=initialHouseModel;
            link.houseGoods=std::array<int16_t,12>{};link.foodQuality=0;
            link.religion=std::array<uint8_t,4>{};link.entertainment=std::array<uint8_t,3>{};
            link.taxService=std::array<uint8_t,2>{};link.herbalist=0;link.acupuncture=0;link.waterService=std::array<uint8_t,2>{};
            city.figures.workerRoadExits[slot]=adjacent->selected?
                std::make_optional(std::make_pair(adjacent->x,adjacent->y)):std::nullopt;
        }
        if(type==54||originalBuildingTradingDepot(type)){link.storage=f.imageInputs->compartments;link.storagePolicy=storagePolicy;}
        if(originalBuildingTradingDepot(type)){link.traderFaction=partner;link.currentTrader=0;} // 5DDBDC constructs the station pointer null.
        if(type==53){link.storage=std::vector<OriginalStorageCompartment>(8,{0,0,400});link.storagePolicy=storagePolicy;}
        link.destinationEnabled=1;link.laborDisabled=0;link.roamDirection=i.direction;
        city.figures.buildings->emplace(slot,link);city.figures.buildingBurning[slot]=0;
        if(type==33){
            if(!city.figures.hunterLinks)return false;
            city.figures.hunterLinks->emplace(slot,OriginalFigureHunterLink{3,0,0});
        }
        c.buildingLinks=city.figures.buildings;city.postFigureRegistry[slot].type0x14=int16_t(type);
        city.postFigureRegistry[slot].live0x04=3;
        if(!reused)c.disasters->freeBuildingSlots->erase(c.disasters->freeBuildingSlots->begin());
        *c.disasters->buildingSerial=serial+1;*c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(slot));
        c.poolRoadAccess->emplace(slot,*road);c.poolRoadReachable->emplace(slot,road->distance!=0);
        c.poolRoadSelected->emplace(slot,adjacent->selected);c.poolHookRoadAccess->emplace(slot,*adjacent);
        if(type==53||type==54||originalBuildingTradingDepot(type)){if(!c.storageRoadStatus)return false;c.storageRoadStatus->emplace(slot,adjacent->selected?1:0);}
        candidate->buildings.slotTypes[slot]=type;candidate->buildings.footprints.push_back(f);
        if(cropFarm||cropField){
            originalFigureBindCropRegistry(candidate->buildings.slotTypes,*city.figures.buildings);
            c.buildingLinks=city.figures.buildings;
        }
        ++candidate->buildings.liveTypeCounts[type];++candidate->buildings.liveSizedRecords;
        OriginalBuildingPlacement placed{f,binding,x,y,*components};
        candidate->seed.placed.push_back(placed);scene.placed.push_back(placed);
        ++candidate->seed.liveRecords;++scene.liveRecords;
        for(unsigned dy=0;dy<(type==209?8:originalFootprintHeight(f));++dy)
            for(unsigned dx=0;dx<(type==209?4:originalFootprintWidth(f));++dx)extraCells.push_back(at+dx+228*dy);
        for(const size_t cell:extraCells){
            const uint32_t cellImage=c.resourceGrowth->surface.image[cell];
            c.irrigation->image[cell]=cellImage;c.irrigation->subTile[cell]=c.resourceGrowth->surface.subTile[cell];
            c.irrigation->owners[cell]=uint16_t(slot);
            // 5AD440 gives the type-194 crop predicate word 0x10;
            // ordinary dry occupied cells with a false +CC receive 2.
            c.movement->cells[cell]=(type==126||(special&&(c.terrain->at(cell)&0x40)))?4:cropField?0x10:2;
            city.rebuiltMovementTerrain->at(cell)=city.figures.terrain[cell]=c.terrain->at(cell);
            city.figures.buildingOwners[cell]=uint16_t(slot);
            candidate->seed.surface.terrain[cell]=scene.surface.terrain[cell]=c.terrain->at(cell);
            candidate->seed.surface.image[cell]=scene.surface.image[cell]=cellImage;
            candidate->seed.surface.subTile[cell]=scene.surface.subTile[cell]=c.resourceGrowth->surface.subTile[cell];
            candidate->seed.surface.draw[cell]=scene.surface.draw[cell]=c.resourceGrowth->surface.draw[cell];
            if(cell<candidate->seed.buildingOccupancy.size())candidate->seed.buildingOccupancy[cell]=1;
            if(cell<scene.buildingOccupancy.size())scene.buildingOccupancy[cell]=1;
        }
        c.irrigation->ownerTypes[slot]=type;city.figures.passability=c.movement;city.figures.movementMasks=c.movement->cells;
        candidate->chainInitial=city.figures;candidate->chainSelections[slot]=placed;
        if(placedSlot)*placedSlot=slot;
        return true;
    }catch(const std::exception&){return false;}
template<size_t N>
bool AppMapSurface::allocateMarketSlots(Playback& candidate,OriginalBuildingScene& scene,std::array<size_t,N>& slots){
    auto& city=candidate.chainCombined;auto& c=*city.buildingContext;
    // 4B24C9 allocates the parent through 42D540 with zero count and slot;
    // 5428B0 then allocates each stall in 857828 order (542AF4) and the
    // entertainment record (542CAD) the same way. Each record takes the
    // first inactive slot at its turn, reclaimed or not, without adjacency.
    if(*c.disasters->buildingSerial>UINT32_MAX-N)return false;
    auto& free=*c.disasters->freeBuildingSlots;
    for(auto& slot:slots){const auto next=originalBuildingNextSlot(c);if(!next)return false;slot=next->first;
        if(slot>=4000||slot>=city.postFigureRegistry.size()||slot>=candidate.buildings.slotTypes.size()||slot>=c.irrigation->ownerTypes.size())return false;
        if(next->second){if(!releaseReusedBuildingSlot(candidate,scene,slot))return false;continue;}
        if(free.empty()||free.front()!=slot||city.buildings.count(slot)||c.buildings->count(slot)||c.buildingInputs->count(slot)||city.figures.buildings->count(slot))return false;
        free.erase(free.begin());}
    return true;
}
bool AppMapSurface::placeMarket(uint16_t x,uint16_t y,unsigned orientation){
    if(missionConstructionRefusal(59)!=AppMissionConstructionRefusal::None)return false;
    try{
        const unsigned orient=orientation&1u;
        if(!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX)return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings||!city.figures.goods||!city.rebuiltMovementTerrain)return false;
        auto& c=*city.buildingContext;
        if(!c.disasters||!c.disasters->freeBuildingSlots||!c.disasters->buildingSerial||!c.highestBuildingSlot||
           !c.buildings||!c.buildingInputs||!c.terrain||!c.terrainOwners||!c.terrainRandom||!c.resourceGrowth||!c.movement||!c.irrigation||
           !c.cropBase||!c.activeSide||!c.roadEndpoints||!c.poolRoadAccess||!c.poolRoadReachable||!c.poolRoadSelected||!c.poolHookRoadAccess||
           !c.buildingModels||!c.buildingModels->count(59)||!c.employmentModel||!c.goodsRecords||!c.treasury||
           !originalPlayerConstructionFunds(*c.treasury)||!scene.surface.valid()||!candidate->seed.surface.valid())return false;
        const auto layout=originalPlayerMarketLayout(orient);if(!layout||unsigned(x)+layout->width>*c.activeSide||unsigned(y)+layout->height>*c.activeSide)return false;
        std::array<size_t,6> slots{};
        if(!allocateMarketSlots(*candidate,scene,slots))return false;
        const size_t parent=slots[0];
        const size_t origin=*c.cropBase+size_t(y)*228+x;if(origin>=51984||c.terrainRandom->size()!=51984||c.roadNetworks.size()!=51984)return false;
        const int64_t entry=int64_t(*c.cropBase)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
        if(entry<0||entry>=51984)return false;const auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
        if(!distance)return false;
        OriginalBuildingFootprint market;market.slot=parent;market.type=59;market.x=x;market.y=y;market.size=1;market.width=layout->width;market.height=layout->height;
        market.imageInputs.emplace();auto& mi=*market.imageInputs;mi.gridIndex=uint32_t(origin);mi.randomByte=c.terrainRandom->at(origin);
        mi.marketOrientation=uint8_t(orient);mi.savedView=0;mi.marketRandom.resize(28);mi.marketDraw.resize(28);
        for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){const size_t at=origin+dy*228+dx;
            mi.marketRandom[dy*layout->width+dx]=c.terrainRandom->at(at);mi.marketDraw[dy*layout->width+dx]=c.resourceGrowth->surface.draw.at(at);}
        std::array<OriginalBuildingFootprint,4> children;std::array<uint16_t,4> ids{};
        auto profile=candidate->buildings;
        for(unsigned n=0;n<4;++n){auto& f=children[n];ids[n]=uint16_t(slots[n+1]);mi.marketStalls[n]=ids[n];
            f.slot=ids[n];f.type=62;f.x=uint16_t(x+layout->stalls[n].first);f.y=uint16_t(y+layout->stalls[n].second);f.size=2;
            f.imageInputs.emplace();f.imageInputs->gridIndex=*c.cropBase+f.x+228u*f.y;f.imageInputs->randomByte=c.terrainRandom->at(f.imageInputs->gridIndex);
            profile.slotTypes[f.slot]=62;profile.footprints.push_back(f);}
        profile.slotTypes[parent]=59;profile.footprints.push_back(market);
        const auto components=bindOriginalBuildingComponents(market,"DATA/China_General.sg3",candidate->general,&profile);
        if(!components||components->size()!=16)return false;
        std::array<uint32_t,28> images{};
        for(const auto& part:*components){if(part.binding.physicalId<201||part.binding.physicalId-201>0x3fff)return false;
            const uint32_t image=(part.binding.tileset<<14)|(part.binding.physicalId-201);
            for(unsigned dy=0;dy<part.side;++dy)for(unsigned dx=0;dx<part.side;++dx)images[(part.y+dy)*layout->width+part.x+dx]=image;}
        OriginalBuildingRoadInputs roads;roads.cropBase=*c.cropBase;roads.terrain=*city.rebuiltMovementTerrain;roads.owners=*c.terrainOwners;
        roads.distance=*distance;roads.networks=c.roadNetworks;
        const auto road=originalBuildingMarketRoadAccess(market,roads);if(!road)return false;
        size_t policy=0;auto& goods=*city.figures.goods;
        if(c.goodsRecords->size()!=goods.policies.size())return false;
        for(size_t n=1;n<c.goodsRecords->size();++n)if(!c.goodsRecords->at(n).alive){policy=n;break;}
        if(!policy)return false;
        OriginalFigureStoragePolicy storage; // 506920 clears the record; 543780 sets the market mode.
        std::fill_n(storage.accept.begin(),29,uint8_t(4));
        c.goodsRecords->at(policy)={int16_t(parent),1,storage.accept};goods.policies[policy]=storage;c.goods=goods;
        if(!originalPlayerMarketStamp(c,x,y,uint16_t(parent),ids,orient,images)||!originalPlayerBuildingCharge(c,c.buildingModels->at(59)[0]))return false;
        for(unsigned n=0;n<6;++n){const size_t slot=slots[n];const unsigned type=n==0?59:n<5?62:71;
            OriginalBuildingFootprint f;if(n==0)f=market;else if(n<5)f=children[n-1];else {f.slot=slot;f.type=71;f.size=2;
                f.x=uint16_t(x+layout->entertainment.first);f.y=uint16_t(y+layout->entertainment.second);
                f.imageInputs.emplace();f.imageInputs->gridIndex=*c.cropBase+f.x+228u*f.y;}
            const size_t cell=*c.cropBase+f.x+228u*f.y;
            // HYPOTHESIS(player-market-fresh-common): fields not written by
            // 5428B0 use the common fresh-building initialization; compare
            // all six records to an original player placement.
            OriginalBuildingUpdateInputs i;originalPlayerBuildingIdentity(i,slot,(*c.disasters->buildingSerial)++);
            i.alive=3;i.faction=1;i.enabled=1;i.random=i.fireDirection=c.terrainRandom->at(cell)&127;i.direction=i.random&6;
            i.modelDesirability=0;i.modelDesirabilityBonus=0;i.modelUpgrade=0;i.supplierStatus=0;i.nextPart=0;i.sentimentFoodDelay=0;
            i.sentimentBuildingWeight=0;i.hookIndustry.emplace();i.hookIndustry->at(0x69-4)=1;
            if(n){i.parentSlot=uint32_t(parent);if(n<5)i.stallResourceIndex=int32_t(n-1);}
            OriginalFigureBuildingLink link;link.type=type;link.alive=3;link.x=f.x;link.y=f.y;link.cell=uint32_t(cell);link.size=f.size;
            link.destinationEnabled=1;link.laborDisabled=0;link.roamDirection=i.direction;
            if(n==0){link.storagePolicy=policy;link.marketStorage=std::vector<OriginalStorageCompartment>(6,{0,0,400});link.marketGoods=0;
                link.marketDemand=std::array<int16_t,7>{};link.marketQuality=0;link.marketFoodPolicy=3;link.marketFoodGrade=1;}
            if(type==71){link.inspectorParent=parent;link.entertainment=std::array<uint8_t,3>{};link.entertainmentRoad=i.hookIndustry->at(0x69-4);}
            OriginalBuildingUpdateContext local(OriginalBuildingUpdateScope::AdmittedTicks,true);local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
            if(!c.employmentModel->count(type))return false;local.requiredWorkers=c.employmentModel->at(type);
            city.buildings.emplace(slot,OriginalCombinedBuilding{{f,i,std::nullopt},local});c.buildings->emplace(slot,f);c.buildingInputs->emplace(slot,i);
            city.figures.buildings->emplace(slot,link);city.figures.buildingBurning[slot]=0;city.postFigureRegistry.at(slot)={int16_t(type),0,3};
            c.poolRoadAccess->emplace(slot,*road);c.poolRoadReachable->emplace(slot,road->distance!=0);
            c.poolRoadSelected->emplace(slot,road->selected);c.poolHookRoadAccess->emplace(slot,*road);
            c.irrigation->ownerTypes.at(slot)=uint16_t(type);candidate->buildings.slotTypes.at(slot)=uint16_t(type);
            if(n<5){candidate->buildings.footprints.push_back(f);++candidate->buildings.liveTypeCounts[type];++candidate->buildings.liveSizedRecords;}
        }
        OriginalBuildingPlacement placed{market,components->front().binding,x,y,*components};
        candidate->seed.placed.push_back(placed);scene.placed.push_back(placed);candidate->chainSelections[parent]=placed;
        for(unsigned n=0;n<4;++n){const auto binding=bindOriginalBuildingBaseImage(children[n],"DATA/China_General.sg3",candidate->general);if(!binding)return false;
            OriginalBuildingPlacement child{children[n],*binding,children[n].x,uint32_t(children[n].y+1),{{*binding,0,0,2}}};
            candidate->seed.placed.push_back(child);scene.placed.push_back(child);candidate->chainSelections[ids[n]]=child;}
        OriginalBuildingObjectSource object{71,uint16_t(x+layout->entertainment.first),uint16_t(y+layout->entertainment.second),2,slots[5],0,
            uint32_t(*c.cropBase+x+layout->entertainment.first+228u*(y+layout->entertainment.second)),uint32_t(parent),uint8_t(0)};
        const auto overlays=bindOriginalEntertainmentOverlays(object,candidate->buildings,candidate->general);if(!overlays)return false;
        candidate->seed.overlays.insert(candidate->seed.overlays.end(),overlays->begin(),overlays->end());scene.overlays.insert(scene.overlays.end(),overlays->begin(),overlays->end());
        candidate->seed.liveRecords+=5;scene.liveRecords+=5;
        for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){const size_t at=origin+dy*228+dx;const auto owner=c.terrainOwners->at(at);
            c.irrigation->owners[at]=owner;c.irrigation->image[at]=c.resourceGrowth->surface.image[at];c.irrigation->subTile[at]=c.resourceGrowth->surface.subTile[at];
            // 5AD6F6 uses the market pass-through virtual for non-road
            // pavement. An existing road keeps mask 4 on any paved row.
            c.movement->cells[at]=(c.terrain->at(at)&0x40)||originalCommonMarketAisle(orient!=0,dx,dy)?4:2;
            city.rebuiltMovementTerrain->at(at)=city.figures.terrain[at]=c.terrain->at(at);city.figures.buildingOwners[at]=owner;
            for(auto* surface:{&candidate->seed.surface,&scene.surface}){surface->terrain[at]=c.terrain->at(at);surface->image[at]=c.resourceGrowth->surface.image[at];
                surface->draw[at]=c.resourceGrowth->surface.draw[at];surface->subTile[at]=c.resourceGrowth->surface.subTile[at];}
            candidate->seed.buildingOccupancy[at]=scene.buildingOccupancy[at]=1;}
        *c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(*std::max_element(slots.begin(),slots.end())));
        c.buildingLinks=city.figures.buildings;city.figures.passability=c.movement;city.figures.movementMasks=c.movement->cells;
        candidate->chainInitial=city.figures;return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placeGrandMarket(uint16_t x,uint16_t y,unsigned orientation){
    const unsigned orient=orientation&1u;
    if(missionConstructionRefusal(60)!=AppMissionConstructionRefusal::None)return false;
    try{
        if(!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||playback_->worldRevision==UINT64_MAX)return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;candidate->chained=true;}
        auto& city=candidate->chainCombined;if(!city.buildingContext||!city.figures.buildings||!city.figures.goods||!city.rebuiltMovementTerrain)return false;
        auto& c=*city.buildingContext;
        if(!c.disasters||!c.disasters->freeBuildingSlots||!c.disasters->buildingSerial||!c.highestBuildingSlot||
           !c.buildings||!c.buildingInputs||!c.terrain||!c.terrainOwners||!c.terrainRandom||!c.resourceGrowth||!c.movement||!c.irrigation||
           !c.cropBase||!c.activeSide||!c.roadEndpoints||!c.poolRoadAccess||!c.poolRoadReachable||!c.poolRoadSelected||!c.poolHookRoadAccess||
           !c.buildingModels||!c.buildingModels->count(60)||!c.employmentModel||!c.goodsRecords||!c.treasury||
           !originalPlayerConstructionFunds(*c.treasury)||!scene.surface.valid()||!candidate->seed.surface.valid())return false;
        const auto layout=originalPlayerGrandMarketLayout(orient);if(!layout||unsigned(x)+layout->width>*c.activeSide||unsigned(y)+layout->height>*c.activeSide)return false;
        std::array<size_t,8> slots{};
        if(!allocateMarketSlots(*candidate,scene,slots))return false;
        const size_t parent=slots[0];
        const size_t origin=*c.cropBase+size_t(y)*228+x;if(origin>=51984||c.terrainRandom->size()!=51984||c.roadNetworks.size()!=51984)return false;
        const int64_t entry=int64_t(*c.cropBase)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
        if(entry<0||entry>=51984)return false;const auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
        if(!distance)return false;
        OriginalBuildingFootprint market;market.slot=parent;market.type=60;market.x=x;market.y=y;market.size=1;market.width=layout->width;market.height=layout->height;
        market.imageInputs.emplace();auto& mi=*market.imageInputs;mi.gridIndex=uint32_t(origin);mi.randomByte=c.terrainRandom->at(origin);
        mi.marketOrientation=uint8_t(orient);mi.savedView=0;mi.marketRandom.resize(42);mi.marketDraw.resize(42);
        for(unsigned dy=0;dy<7;++dy)for(unsigned dx=0;dx<6;++dx){const size_t at=origin+(orient?dx:dy)*228+(orient?dy:dx);
            mi.marketRandom[dy*6+dx]=c.terrainRandom->at(at);mi.marketDraw[dy*6+dx]=c.resourceGrowth->surface.draw.at(at);}
        std::array<OriginalBuildingFootprint,6> children;std::array<uint16_t,6> ids{};
        auto profile=candidate->buildings;
        for(unsigned n=0;n<6;++n){auto& f=children[n];ids[n]=uint16_t(slots[n+1]);mi.marketStalls[n]=ids[n];
            f.slot=ids[n];f.type=62;f.x=uint16_t(x+layout->stalls[n].first);f.y=uint16_t(y+layout->stalls[n].second);f.size=2;
            f.imageInputs.emplace();f.imageInputs->gridIndex=*c.cropBase+f.x+228u*f.y;f.imageInputs->randomByte=c.terrainRandom->at(f.imageInputs->gridIndex);
            profile.slotTypes[f.slot]=62;profile.footprints.push_back(f);}
        profile.slotTypes[parent]=60;profile.footprints.push_back(market);
        const auto components=bindOriginalBuildingComponents(market,"DATA/China_General.sg3",candidate->general,&profile);
        if(!components||components->size()!=24)return false;
        std::array<uint32_t,42> images{};
        for(const auto& part:*components){if(part.binding.physicalId<201||part.binding.physicalId-201>0x3fff)return false;
            const uint32_t image=(part.binding.tileset<<14)|(part.binding.physicalId-201);
            for(unsigned dy=0;dy<part.side;++dy)for(unsigned dx=0;dx<part.side;++dx)images[(part.y+dy)*layout->width+part.x+dx]=image;}
        OriginalBuildingRoadInputs roads;roads.cropBase=*c.cropBase;roads.terrain=*city.rebuiltMovementTerrain;roads.owners=*c.terrainOwners;
        roads.distance=*distance;roads.networks=c.roadNetworks;
        const auto road=originalBuildingMarketRoadAccess(market,roads);if(!road)return false;
        size_t policy=0;auto& goods=*city.figures.goods;
        if(c.goodsRecords->size()!=goods.policies.size())return false;
        for(size_t n=1;n<c.goodsRecords->size();++n)if(!c.goodsRecords->at(n).alive){policy=n;break;}
        if(!policy)return false;
        OriginalFigureStoragePolicy storage; // 506920 clears the record; 543780 sets the market mode.
        std::fill_n(storage.accept.begin(),29,uint8_t(4));
        c.goodsRecords->at(policy)={int16_t(parent),1,storage.accept};goods.policies[policy]=storage;c.goods=goods;
        if(!originalPlayerGrandMarketStamp(c,x,y,uint16_t(parent),ids,orient,images)||!originalPlayerBuildingCharge(c,c.buildingModels->at(60)[0]))return false;
        for(unsigned n=0;n<8;++n){const size_t slot=slots[n];const unsigned type=n==0?60:n<7?62:71;
            OriginalBuildingFootprint f;if(n==0)f=market;else if(n<7)f=children[n-1];else {f.slot=slot;f.type=71;f.size=2;
                f.x=uint16_t(x+layout->entertainment.first);f.y=uint16_t(y+layout->entertainment.second);
                f.imageInputs.emplace();f.imageInputs->gridIndex=*c.cropBase+f.x+228u*f.y;}
            const size_t cell=*c.cropBase+f.x+228u*f.y;
            // HYPOTHESIS(player-market-fresh-common): fields not written by
            // 5428B0 use the common fresh-building initialization; compare
            // all eight records to an original player placement.
            OriginalBuildingUpdateInputs i;originalPlayerBuildingIdentity(i,slot,(*c.disasters->buildingSerial)++);
            i.alive=3;i.faction=1;i.enabled=1;i.random=i.fireDirection=c.terrainRandom->at(cell)&127;i.direction=i.random&6;
            i.modelDesirability=0;i.modelDesirabilityBonus=0;i.modelUpgrade=0;i.supplierStatus=0;i.nextPart=0;i.sentimentFoodDelay=0;
            i.sentimentBuildingWeight=0;i.hookIndustry.emplace();i.hookIndustry->at(0x69-4)=1;
            if(n){i.parentSlot=uint32_t(parent);if(n<7)i.stallResourceIndex=int32_t(n-1);}
            OriginalFigureBuildingLink link;link.type=type;link.alive=3;link.x=f.x;link.y=f.y;link.cell=uint32_t(cell);link.size=f.size;
            link.destinationEnabled=1;link.laborDisabled=0;link.roamDirection=i.direction;
            if(n==0){link.storagePolicy=policy;link.marketStorage=std::vector<OriginalStorageCompartment>(6,{0,0,400});link.marketGoods=0;
                link.marketDemand=std::array<int16_t,7>{};link.marketQuality=0;link.marketFoodPolicy=5;link.marketFoodGrade=1;}
            if(type==71){link.inspectorParent=parent;link.entertainment=std::array<uint8_t,3>{};link.entertainmentRoad=i.hookIndustry->at(0x69-4);}
            OriginalBuildingUpdateContext local(OriginalBuildingUpdateScope::AdmittedTicks,true);local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
            if(!c.employmentModel->count(type))return false;local.requiredWorkers=c.employmentModel->at(type);
            city.buildings.emplace(slot,OriginalCombinedBuilding{{f,i,std::nullopt},local});c.buildings->emplace(slot,f);c.buildingInputs->emplace(slot,i);
            city.figures.buildings->emplace(slot,link);city.figures.buildingBurning[slot]=0;city.postFigureRegistry.at(slot)={int16_t(type),0,3};
            c.poolRoadAccess->emplace(slot,*road);c.poolRoadReachable->emplace(slot,road->distance!=0);
            c.poolRoadSelected->emplace(slot,road->selected);c.poolHookRoadAccess->emplace(slot,*road);
            c.irrigation->ownerTypes.at(slot)=uint16_t(type);candidate->buildings.slotTypes.at(slot)=uint16_t(type);
            if(n<7){if(n)city.figures.stallParents[slot]=uint32_t(parent);
                candidate->buildings.footprints.push_back(f);++candidate->buildings.liveTypeCounts[type];++candidate->buildings.liveSizedRecords;}
        }
        OriginalBuildingPlacement placed{market,components->front().binding,x,y,*components};
        candidate->seed.placed.push_back(placed);scene.placed.push_back(placed);candidate->chainSelections[parent]=placed;
        for(unsigned n=0;n<6;++n){const auto binding=bindOriginalBuildingBaseImage(children[n],"DATA/China_General.sg3",candidate->general);if(!binding)return false;
            OriginalBuildingPlacement child{children[n],*binding,children[n].x,uint32_t(children[n].y+1),{{*binding,0,0,2}}};
            candidate->seed.placed.push_back(child);scene.placed.push_back(child);candidate->chainSelections[ids[n]]=child;}
        OriginalBuildingObjectSource object{71,uint16_t(x+layout->entertainment.first),uint16_t(y+layout->entertainment.second),2,slots[7],0,
            uint32_t(*c.cropBase+x+layout->entertainment.first+228u*(y+layout->entertainment.second)),uint32_t(parent),uint8_t(0)};
        const auto overlays=bindOriginalEntertainmentOverlays(object,candidate->buildings,candidate->general);if(!overlays)return false;
        candidate->seed.overlays.insert(candidate->seed.overlays.end(),overlays->begin(),overlays->end());scene.overlays.insert(scene.overlays.end(),overlays->begin(),overlays->end());
        candidate->seed.liveRecords+=7;scene.liveRecords+=7;
        for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){const size_t at=origin+dy*228+dx;const auto owner=c.terrainOwners->at(at);
            c.irrigation->owners[at]=owner;c.irrigation->image[at]=c.resourceGrowth->surface.image[at];c.irrigation->subTile[at]=c.resourceGrowth->surface.subTile[at];
            // 5AD6F6 uses the market pass-through virtual for non-road
            // pavement. An existing road keeps mask 4 on any paved row.
            c.movement->cells[at]=(c.terrain->at(at)&0x40)||originalMarketAisle(60,orient!=0,dx,dy)?4:2;
            city.rebuiltMovementTerrain->at(at)=city.figures.terrain[at]=c.terrain->at(at);city.figures.buildingOwners[at]=owner;
            for(auto* surface:{&candidate->seed.surface,&scene.surface}){surface->terrain[at]=c.terrain->at(at);surface->image[at]=c.resourceGrowth->surface.image[at];
                surface->draw[at]=c.resourceGrowth->surface.draw[at];surface->subTile[at]=c.resourceGrowth->surface.subTile[at];}
            candidate->seed.buildingOccupancy[at]=scene.buildingOccupancy[at]=1;}
        *c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(*std::max_element(slots.begin(),slots.end())));
        c.buildingLinks=city.figures.buildings;city.figures.passability=c.movement;city.figures.movementMasks=c.movement->cells;
        candidate->chainInitial=city.figures;return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placePalace(uint16_t x,uint16_t y){
    try{
        if(!playback_||!savedBuildings_||playback_->recordReplay||!playback_->resourcesCurrent()||
           playback_->worldRevision==UINT64_MAX||!playback_->chained)return false;
        const auto plan=readMonumentSubs(root_,"Mon_Palace_Subs.txt");
        if(!plan)return false;
        const auto parts=originalPlayerPalaceParts(*plan);
        if(!parts||!originalPlayerPalaceFoundationPlan(*plan)||!loadPalaceArchive())return false;
        auto candidate=Playback::clone(*playback_);
        auto scene=*savedBuildings_;auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.figures.buildings||!city.rebuiltMovementTerrain||!city.activeGoals||
           std::none_of(city.activeGoals->begin(),city.activeGoals->end(),[](const auto& goal){
               return goal.kind==OriginalScenarioGoal::Kind::Monument&&goal.selector==82;}))return false;
        auto& c=*city.buildingContext;
        if(!c.monumentRegistry||!c.monumentRegistry->empty()||!c.disasters||!c.disasters->buildingSerial||
           !c.disasters->freeBuildingSlots||!c.buildings||!c.buildingInputs||!c.highestBuildingSlot||
           !c.cropBase||!c.activeSide||!c.terrain||!c.terrainRandom||!c.terrainOwners||!c.movement||
           !c.irrigation||!c.resourceGrowth||!c.roadEndpoints||!c.poolRoadAccess||!c.poolHookRoadAccess||
           !c.poolRoadSelected||!c.poolRoadReachable||!c.buildingModels||!c.buildingModels->count(82))return false;
        if(x<8||y<4||int(x)+9>=int(*c.activeSide)||int(y)+5>=int(*c.activeSide))return false;
        const size_t base=*c.cropBase;
        for(int dy=-3;dy<=4;++dy)for(int dx=-7;dx<=8;++dx){
            const size_t cell=base+(int(x)+dx)+228*(int(y)+dy);
            if(c.terrain->at(cell)!=0x80||c.terrainOwners->at(cell))return false;
        }
        // 4B2448 reserves the entire model count. 5639D2 requests each
        // following slot in order. A fragmented or reclaimed run needs its
        // reservation records before those earlier slots can be used.
        auto& free=*c.disasters->freeBuildingSlots;
        const auto allocation=originalBuildingNextSlot(c);
        if(!allocation||allocation->second||free.size()<parts->size()||
           *c.disasters->buildingSerial>UINT32_MAX-parts->size())return false;
        const auto first=allocation->first;
        for(size_t n=0;n<parts->size();++n)
            if(free[n]!=first+n||free[n]>=4000||city.buildings.count(free[n]))return false;
        const auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(base+c.roadEndpoints->at(0)+228*c.roadEndpoints->at(1)));
        const auto ranks=originalBuildingRankedRoadNetworks(c.roadNetworks);
        if(!distance||!ranks)return false;
        OriginalBuildingRoadInputs roads;roads.cropBase=uint32_t(base);roads.terrain=*c.terrain;roads.owners=*c.terrainOwners;
        roads.distance=*distance;roads.networks=c.roadNetworks;roads.rankedNetworks=*ranks;roads.ownerTypes=c.irrigation->ownerTypes;
        auto& palace=city.palaceWork.emplace();
        if(!bindPalaceFoundationDurations(root_,city))return false;
        auto& ground=c.resourceGrowth->surface;
        // 563BF0..563C3B copies the root tile's signed elevation to every part.
        const auto& rootPart=parts->front();
        const size_t rootCell=base+size_t(int(x)+rootPart.x)+228u*size_t(int(y)+rootPart.y);
        if(ground.gBEBF3A.size()!=51984||rootCell>=ground.gBEBF3A.size())return false;
        const int32_t palaceElevation=int8_t(ground.gBEBF3A[rootCell]);
        for(size_t n=0;n<parts->size();++n){
            const auto& part=parts->at(n);const size_t slot=first+n;
            OriginalBuildingFootprint f;f.slot=slot;f.type=82;f.x=x+part.x;f.y=y+part.y;f.size=part.size;
            const size_t cell=base+f.x+228*f.y;
            f.imageInputs.emplace();f.imageInputs->gridIndex=uint32_t(cell);f.imageInputs->randomByte=c.terrainRandom->at(cell);
            const auto road=originalBuildingRoadAccess(f,roads),adjacent=originalBuildingHouseRoadAccess(f,roads,false);
            if(!road||!adjacent)return false;
            c.poolRoadAccess->emplace(slot,*road);c.poolRoadReachable->emplace(slot,road->distance!=0);
            c.poolHookRoadAccess->emplace(slot,*adjacent);c.poolRoadSelected->emplace(slot,adjacent->selected);
            // HYPOTHESIS(palace-fresh-common): the original 563850 chain and
            // zeroed phase fields share the common monument constructor.
            OriginalBuildingUpdateInputs i;originalPlayerBuildingIdentity(i,slot,(*c.disasters->buildingSerial)++);
            i.alive=3;i.faction=1;i.enabled=i.fireproof=i.laborDisabled=1;
            i.model=int16_t(n);i.parent=n?int16_t(slot-1):0;i.nextPart=n+1<parts->size()?int16_t(slot+1):0;
            i.roadX=i.roadY=-1;i.random=i.fireDirection=c.terrainRandom->at(cell)&127;i.direction=i.random&6;
            i.modelDesirability=0;i.modelDesirabilityBonus=0;i.modelUpgrade=0;i.supplierStatus=0;
            i.sentimentFoodDelay=0;i.sentimentBuildingWeight=0;
            OriginalFigureBuildingLink link;link.type=82;link.size=f.size;link.cell=uint32_t(cell);link.alive=i.alive;
            link.x=f.x;link.y=f.y;link.parent=i.parent;link.nextBuilding=i.nextPart;link.storageLaborDisabled=i.laborDisabled;
            link.houseModel=link.traderFaction=i.model;link.inspectorSecondary=n!=0;link.roadX=link.roadY=-1;
            link.roamDirection=i.direction;link.destinationEnabled=1;link.storagePolicy=0;
            city.figures.buildings->emplace(slot,link);city.figures.buildingBurning.emplace(slot,0);
            OriginalBuildingUpdateContext local(OriginalBuildingUpdateScope::AdmittedTicks,true);
            local.phase=city.phase;local.month=c.month;local.monthPart=c.monthPart;local.cycle=c.cycle;
            local.requiredWorkers=0;local.typeDisabled=false;local.terrainFlags=roads.terrain[cell];
            if(c.unavailableResources)local.unavailable=c.unavailableResources->at(0);
            city.buildings.emplace(slot,OriginalCombinedBuilding{{f,i,std::nullopt},std::move(local)});
            c.buildings->emplace(slot,f);c.buildingInputs->emplace(slot,i);
            c.monumentRegistry->push_back({slot,82,3,int16_t(n),uint32_t(slot),0,0,0,false,palaceElevation});
            city.postFigureRegistry.at(slot)={82,int16_t(n),3};
            c.irrigation->ownerTypes.at(slot)=82;candidate->buildings.slotTypes.at(slot)=82;
            if(!part.foundation)continue;
            if(part.requiresTimber)palace.timberParts.push_back(slot);
            else palace.automaticParts.push_back(slot);
            // 5738C5 returns flag one. 570AD3 selects the four entrances on the east and
            // west edges. 564198..56425C stamps its image and building owner.
            const bool entry=(part.x==8||part.x== -7)&&(part.y==0||part.y==1);
            const unsigned code=entry?0x4d8:0x603;
            const auto& archive=entry?candidate->general:candidate->terrainArchive;
            const auto firstImage=archive.imageIndex.at(code&511);
            const size_t id=firstImage+(entry?(i.random&1):c.terrainRandom->at(cell)%9);
            if(!firstImage||id<201||id>archive.sprites.size()||id-201>0x3fff)return false;
            const uint32_t image=((code>>9)<<14)|uint32_t(id-201);
            const uint32_t flags=c.terrain->at(cell)|0x10000008;
            city.figures.terrain.at(cell)=city.rebuiltMovementTerrain->at(cell)=c.terrain->at(cell)=flags;
            c.terrainOwners->at(cell)=c.irrigation->owners.at(cell)=c.resourceGrowth->owners.at(cell)=city.figures.buildingOwners.at(cell)=uint16_t(slot);
            c.movement->cells.at(cell)=0x20;
            for(auto* surface:{&ground,&candidate->seed.surface,&scene.surface}){
                surface->terrain.at(cell)=flags;surface->image.at(cell)=image;
                surface->draw.at(cell)=0x40;surface->subTile.at(cell)&=0xe0;
            }
            c.irrigation->image.at(cell)=image;c.irrigation->subTile.at(cell)=ground.subTile.at(cell);
            candidate->seed.buildingOccupancy.at(cell)=scene.buildingOccupancy.at(cell)=1;
        }
        const int price=c.buildingModels->at(82)[0];
        if(!c.treasury||!originalPlayerConstructionFunds(*c.treasury)||!originalPlayerBuildingCharge(c,price))return false;
        free.erase(free.begin(),free.begin()+parts->size());*c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(first+parts->size()-1));
        c.buildingLinks=city.figures.buildings;city.figures.passability=c.movement;city.figures.movementMasks=c.movement->cells;
        candidate->buildings.liveTypeCounts[82]+=parts->size();candidate->buildings.liveSizedRecords+=parts->size();
        candidate->chainInitial=city.figures;
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::publishBuiltScene(std::unique_ptr<Playback> candidate,OriginalBuildingScene scene){
    auto terrain=terrain_;terrain.flags=candidate->chainCombined.figures.terrain;
    if(!candidate->resourcesCurrent())return false;
    OriginalMapCamera camera=integerSceneCamera(lastPlaybackCamera_.value_or(OriginalMapCamera{}));
    if(!lastPlaybackCamera_||camera.width<1||camera.height<1){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(candidate->save.terrain.activeSide)/2;}
    const auto tiles=buildingSceneTilesets(true);
    if(!archives_.count(2))return false;
    const auto& archive=archives_.at(2);if(spriteCache_)spriteCache_->beginFrame();
    const auto view=renderOriginalBuildingScene(terrain,scene,archive.index,archive.companion,camera,-1,tiles,spriteCache_.get());
    if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved||
       !candidate->resourcesCurrent())return false;
    if(publicationProbe_)publicationProbe_("before_publish");
    candidate->playerConstruction=true;
    ++candidate->worldRevision;playback_.swap(candidate);terrain_=std::move(terrain);*savedBuildings_=std::move(scene);
    return true;
}
static std::optional<uint32_t> gardenImageWord(const SG3Archive& archive,uint8_t variant){
    const size_t first=archive.imageIndex.at(0x401u&511u),id=first+variant;
    if(!first||id<201||id>archive.sprites.size()||id-201>0x3fff)return std::nullopt;
    return (2u<<14)|uint32_t(id-201);
}
bool AppMapSurface::placeGarden(uint16_t x,uint16_t y){
    if(missionConstructionRefusal(115)!=AppMissionConstructionRefusal::None)return false;
    try {
        if(!playback_||!savedBuildings_||playback_->recordReplay||playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent())return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){
            candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;
            candidate->chained=true;
        }
        auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.rebuiltMovementTerrain||city.rebuiltMovementTerrain->size()!=51984||
           city.figures.terrain.size()!=51984||!scene.surface.valid()||!candidate->seed.surface.valid())return false;
        auto& c=*city.buildingContext;
        std::vector<size_t> changed;
        if(!originalPlayerPlaceGarden(c,x,y,[&](uint8_t variant){
            return gardenImageWord(candidate->general,variant);
        },&changed))return false;
        const size_t cell=size_t(*c.cropBase)+x+228u*y;const auto& ground=c.resourceGrowth->surface;
        city.figures.terrain[cell]=c.terrain->at(cell);city.rebuiltMovementTerrain->at(cell)=city.figures.terrain[cell];
        city.figures.passability=c.movement;candidate->chainInitial=city.figures;
        for(auto* shown:{&candidate->seed.surface,&scene.surface}){
            for(auto at:changed){
                shown->terrain[at]=ground.terrain[at];shown->image[at]=ground.image[at];
                shown->subTile[at]=ground.subTile[at];shown->draw[at]=ground.draw[at];
            }
        }
        return publishBuiltScene(std::move(candidate),std::move(scene));
    }catch(const std::exception&){return false;}
}
bool AppMapSurface::placeRoad(uint16_t x,uint16_t y){
    try {
        if(!playback_||!savedBuildings_||playback_->recordReplay||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent())return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){
            candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;
            candidate->chained=true;
        }
        auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.rebuiltMovementTerrain||city.rebuiltMovementTerrain->size()!=51984||
           city.figures.terrain.size()!=51984||city.figures.movementMasks.size()!=51984||
           !scene.surface.valid()||!candidate->seed.surface.valid())return false;
        auto& c=*city.buildingContext;
        const auto& archive=candidate->terrainArchive;
        // 53EC90 selects the 4B6F90 road word for the new cell and every
        // adjacent road whose corner pattern changes. The scene image word is
        // the archive index in the same minus-200 domain as the cleared tree.
        // A neighbour's own 0x8C008 gate or 4B6F90 subTile-0x80 decline writes
        // nothing and keeps its art; that is not a placement refusal.
        const auto selectRoadArt=[&](const OriginalTerrainState& planned,size_t cell)->OriginalPlayerRoadArt{
            if((planned.terrain[cell]&0x800600u)==0x800600u)return {std::nullopt,true};
            auto request=groundCodeRequest(planned,cell);request.subTile&=0xe0;
            const auto tile=selectGroundTileCode(request);size_t index=0;
            if(tile.chainNoWrite)return {std::nullopt,true};
            if(!tile.known||tile.block||(tile.code>>9)!=3u||
               !resolveGroundTileCode(archive,tile.code,tile.variant,index)||index<200||index-200>0x3fff)return {};
            return {(3u<<14)|uint32_t(index-200),false};
        };
        const auto refusal=originalPlayerPlaceRoad(c,x,y,selectRoadArt);
        const size_t cell=size_t(*c.cropBase)+x+228u*y;
        auto& ground=c.resourceGrowth->surface;
        if(refusal!=OriginalPlayerRoadRefusal::None){
            // HYPOTHESIS(player-ramp-road-placement): authored ramp pairs
            // (0x800600 / 0x800640) bridge height changes between flat plateaus
            // (e.g. Xia VI bronze plateau at h=1). Permit adding the road bit
            // to the unroaded ramp half (keeping its authored sprite) and
            // placing ordinary 0x80 road cells beside an authored ramp/cliff.
            // Verify exact ramp-lip flag/art rules against live DATA1024.
            const bool isRamp=(c.terrain->at(cell)==0x800600u&&ground.terrain[cell]==0x800600u);
            const bool isFlatNearRamp=(c.terrain->at(cell)==0x80u&&ground.terrain[cell]==0x80u&&
                                       (refusal==OriginalPlayerRoadRefusal::Elevation||refusal==OriginalPlayerRoadRefusal::WaterOrWall));
            if((!isRamp&&!isFlatNearRamp)||!c.activeSide||*c.activeSide>228||
               x==0||y==0||unsigned(x)+1>=*c.activeSide||unsigned(y)+1>=*c.activeSide||
               c.terrainOwners->at(cell)||c.resourceGrowth->owners[cell]||c.irrigation->owners[cell]||
               c.movement->cells[cell]!=0x10||!c.buildingModels||!c.buildingModels->count(22)||
               !c.treasury||!c.accounting||!c.accounting->buckets)return false;
            if(isFlatNearRamp){
                bool sawRamp=false;
                const int height=int8_t(ground.gBEBF3A[cell]);
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    if(!dx&&!dy)continue;
                    const size_t n=size_t(int64_t(cell)+228*dy+dx);
                    const uint32_t nf=c.terrain->at(n);
                    const bool ramp=(nf&0x800600u)==0x800600u;
                    const bool cliff=(nf&0x200u)!=0;
                    if(ramp)sawRamp=true;
                    if((nf&0x94800u)&&!ramp&&!cliff)return false;
                    if(ground.gBEBF3A[n]!=uint8_t(height)&&!ramp&&!cliff)return false;
                }
                if(!sawRamp)return false;
                auto planned=ground;planned.terrain[cell]=0xc0u;planned.subTile[cell]&=0xe0;
                const auto selfArt=selectRoadArt(planned,cell);
                if(!selfArt.image)return false;
                const int32_t price=c.buildingModels->at(22)[0];
                if(price<0||!originalPlayerConstructionFunds(*c.treasury)||!originalPlayerBuildingCharge(c,price))return false;
                c.terrain->at(cell)=ground.terrain[cell]=0xc0u;
                ground.subTile[cell]=c.irrigation->subTile[cell]=uint8_t(planned.subTile[cell]);
                ground.draw[cell]|=0x40;
                ground.image[cell]=c.irrigation->image[cell]=*selfArt.image;
                for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                    if(!dx&&!dy)continue;
                    const size_t n=size_t(int64_t(cell)+228*dy+dx);
                    if((planned.terrain[n]&0x40)&&!(planned.terrain[n]&0x800600u)){
                        const auto adjArt=selectRoadArt(planned,n);
                        if(adjArt.image)ground.image[n]=c.irrigation->image[n]=*adjArt.image;
                    }
                }
            }else{
                const int32_t price=c.buildingModels->at(22)[0];
                if(price<0||!originalPlayerConstructionFunds(*c.treasury)||!originalPlayerBuildingCharge(c,price))return false;
                c.terrain->at(cell)=ground.terrain[cell]=c.terrain->at(cell)|0x40u;
            }
            c.movement->cells[cell]=4;
        }
        city.figures.terrain[cell]=c.terrain->at(cell);
        city.figures.passability=c.movement;
        city.figures.movementMasks[cell]=4;
        city.rebuiltMovementTerrain->at(cell)=city.figures.terrain[cell];
        const auto networks=originalFigureRoadNetworks(city.figures);
        const auto ranks=networks?originalBuildingRankedRoadNetworks(*networks):std::nullopt;
        if(!networks||!ranks||networks->at(cell)==0)return false;
        c.roadNetworks=*networks;c.rankedNetworks=*ranks;city.figures.roadNetworks=*networks;
        if(c.roadEndpoints&&c.poolRoadAccess){
            const auto& endpoints=*c.roadEndpoints;
            const int64_t entry=int64_t(*c.cropBase)+endpoints[0]+228LL*endpoints[1];
            if(entry<0||entry>=51984)return false;
            const auto distances=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));
            if(!distances)return false;
            // A road placed beside a building must refresh both cached exits.
            // The old rescan covered crop holds and silk sheds only, which
            // left mills and service towers staffed but permanently unable to
            // dispatch after the player added their first road.
            if(c.buildings&&c.poolRoadSelected&&c.poolHookRoadAccess)for(const auto& [slot,f]:*c.buildings){
                const bool refreshDispatch = originalCropHold(f.type)||playerWorshipService(f.type)||f.type==47||
                    f.type==53||f.type==54||f.type==58||f.type==72||f.type==124||f.type==127;
                if(!refreshDispatch||!c.poolRoadSelected->count(slot)||c.poolRoadSelected->at(slot))continue;
                const int dx=int(x)-f.x,dy=int(y)-f.y;
                if(!(((dx==-1||dx==f.size)&&dy>=0&&dy<f.size)||
                     ((dy==-1||dy==f.size)&&dx>=0&&dx<f.size)))continue;
                if(!c.terrainOwners||!c.irrigation||!c.poolRoadAccess->count(slot)||!c.poolHookRoadAccess->count(slot))return false;
                OriginalBuildingRoadInputs roads;roads.cropBase=*c.cropBase;roads.terrain=*city.rebuiltMovementTerrain;
                roads.owners=*c.terrainOwners;roads.distance=*distances;roads.networks=*networks;roads.rankedNetworks=*ranks;
                roads.ownerTypes=c.irrigation->ownerTypes;
                const auto road=originalBuildingRoadAccess(f,roads),adjacent=originalBuildingHouseRoadAccess(f,roads,false);
                if(!road||!adjacent)return false;
                c.poolRoadAccess->at(slot)=*road;c.poolHookRoadAccess->at(slot)=*adjacent;
                c.poolRoadSelected->at(slot)=adjacent->selected;
                if(c.storageRoadStatus&&(f.type==53||f.type==54||f.type==58)){
                    uint8_t status=adjacent->selected?1:0;
                    if(!status&&f.type==53){
                        auto wider=f;wider.size=5;
                        const auto fallback=originalBuildingHouseRoadAccess(wider,roads,false);
                        if(!fallback)return false;
                        if(fallback->selected)status=2;
                    }
                    if(!status&&f.type==54&&f.size!=3){
                        auto model=f;model.size=3;
                        const auto fallback=originalBuildingHouseRoadAccess(model,roads,false);
                        if(!fallback)return false;
                        if(fallback->selected)status=2;
                    }
                    (*c.storageRoadStatus)[slot]=status;
                }
            }
            // Phase 21 reads these cached exits. Joining roads can change
            // the network of an existing entrance at the same coordinates.
            const auto refresh=[&](OriginalBuildingRoadAccess& road){
                const int64_t at=int64_t(*c.cropBase)+road.x+228LL*road.y;
                if(at<0||at>=51984)return false;
                road.distance=uint16_t(distances->at(size_t(at)));
                if(road.network)road.network=networks->at(size_t(at));
                return true;
            };
            for(auto& [slot,road]:*c.poolRoadAccess){
                if(road.selected&&!refresh(road))return false;
                if(c.poolRoadReachable)(*c.poolRoadReachable)[slot]=road.distance!=0;
            }
            for(auto* exits:{&c.poolHookRoadAccess,&c.stallHookRoadAccess})if(*exits)
                for(auto& item:**exits){
                    auto& road=item.second;
                    if(road.selected&&!refresh(road))return false;
                }
        }
        candidate->chainInitial=city.figures;
        std::vector<size_t> changedCells{cell};
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            if(!dx&&!dy)continue;
            const size_t n=size_t(int64_t(cell)+228*dy+dx);
            if(c.terrain->at(n)&0x40)changedCells.push_back(n);
        }
        for(auto* shown:{&candidate->seed.surface,&scene.surface}){
            shown->terrain[cell]=c.terrain->at(cell);
            shown->subTile[cell]=ground.subTile[cell];shown->draw[cell]=ground.draw[cell];
            for(size_t n:changedCells)shown->image[n]=ground.image[n];
        }
        auto terrain=terrain_;terrain.flags=city.figures.terrain;
        if(!candidate->resourcesCurrent())return false;
        OriginalMapCamera camera=integerSceneCamera(lastPlaybackCamera_.value_or(OriginalMapCamera{}));
        if(!lastPlaybackCamera_||camera.width<1||camera.height<1){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(candidate->save.terrain.activeSide)/2;}
        const auto tiles=buildingSceneTilesets(true);
        if(!archives_.count(2))return false;
        const auto& general=archives_.at(2);if(spriteCache_)spriteCache_->beginFrame();
        const auto view=renderOriginalBuildingScene(terrain,scene,general.index,general.companion,camera,-1,tiles,spriteCache_.get());
        if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved||
           !candidate->resourcesCurrent())return false;
        if(publicationProbe_)publicationProbe_("before_publish");
        candidate->playerConstruction=true;
        ++candidate->worldRevision;playback_.swap(candidate);terrain_=std::move(terrain);*savedBuildings_=std::move(scene);
        return true;
    } catch(const std::exception&){return false;}
}
bool AppMapSurface::clearTrees(uint16_t x,uint16_t y){
    try {
        if(!playback_||!savedBuildings_||playback_->recordReplay||
           playback_->worldRevision==UINT64_MAX||!playback_->resourcesCurrent())return false;
        auto candidate=Playback::clone(*playback_);auto scene=*savedBuildings_;
        if(!candidate->chained){
            candidate->chainCombined=candidate->combined;candidate->chainInitial=candidate->initial;
            candidate->chainAdmission=candidate->session.admissionClock;candidate->chainClocks=candidate->session.animationClock;
            candidate->chained=true;
        }
        auto& city=candidate->chainCombined;
        if(!city.buildingContext||!city.rebuiltMovementTerrain||city.rebuiltMovementTerrain->size()!=51984||
           city.figures.terrain.size()!=51984||!scene.surface.valid()||!candidate->seed.surface.valid())return false;
        auto& c=*city.buildingContext;
        const auto& archive=candidate->terrainArchive;
        // 53EC90 on the cleared cell: single meadow or plain art in the
        // scene's terrain image-word domain (archive index minus 200).
        const auto selectGround=[&](const OriginalTerrainState& cleared,size_t cell)->std::optional<uint32_t>{
            const auto tile=selectGroundTileCode(groundCodeRequest(cleared,cell));size_t index=0;
            if(!tile.known||tile.block||(tile.code!=0x602&&tile.code!=0x603)||
               !resolveGroundTileCode(archive,tile.code,tile.variant,index)||index<200||index-200>0x3fff)return std::nullopt;
            return (3u<<14)|uint32_t(index-200);
        };
        const auto refusal=originalPlayerClearTree(c,x,y,selectGround);
        bool demolished=false;
        if(refusal!=OriginalPlayerTreeClearRefusal::None){
            if(refusal!=OriginalPlayerTreeClearRefusal::NotTree)return false;
            const auto selectRoad=[&](const OriginalTerrainState& planned,size_t cell)->OriginalPlayerRoadArt{
                const auto tile=selectGroundTileCode(groundCodeRequest(planned,cell));size_t index=0;
                if(!tile.known||tile.block||!resolveGroundTileCode(archive,tile.code,tile.variant,index)||
                   index<200||index-200>0x3fff)return {std::nullopt,true};
                return {(3u<<14)|uint32_t(index-200),false};
            };
            const auto dem=originalPlayerDemolishCell(c,x,y,selectGround,selectRoad,
                [&](uint8_t variant){return gardenImageWord(candidate->general,variant);});
            if(dem.refusal!=OriginalPlayerDemolishRefusal::None)return false;
            for(auto slot:dem.retiredSlots){
                retirePlayerSlot(city,slot);
                candidate->chainPhases.erase(slot);
                candidate->chainSelections.erase(slot);
            }
            demolished=true;
        }
        const auto& ground=c.resourceGrowth->surface;
        if(demolished){
            *city.rebuiltMovementTerrain=*c.terrain;
            city.figures.terrain=*c.terrain;
            if(c.terrainOwners)city.figures.buildingOwners=*c.terrainOwners;
            for(auto* shown:{&candidate->seed.surface,&scene.surface}){
                shown->terrain=*c.terrain;shown->image=ground.image;
                shown->subTile=ground.subTile;shown->draw=ground.draw;
            }
            if(c.buildingInputs){
                for(auto* layer:{&candidate->seed,&scene}){
                    auto& pending=layer->withheldFootprints;
                    pending.erase(std::remove_if(pending.begin(),pending.end(),[&](const auto& f){
                        return f.type==161&&c.buildingInputs->count(f.slot)&&!c.buildingInputs->at(f.slot).alive;
                    }),pending.end());
                }
                scene.placed.erase(std::remove_if(scene.placed.begin(),scene.placed.end(),[&](const OriginalBuildingPlacement& p){
                    return c.buildingInputs->count(p.footprint.slot)&&c.buildingInputs->at(p.footprint.slot).alive==0;
                }),scene.placed.end());
            }
        } else {
            const size_t cell=size_t(*c.cropBase)+x+228u*y;
            city.rebuiltMovementTerrain->at(cell)=city.figures.terrain[cell]=c.terrain->at(cell);
            for(auto* shown:{&candidate->seed.surface,&scene.surface}){
                shown->terrain[cell]=c.terrain->at(cell);shown->image[cell]=ground.image[cell];
                shown->subTile[cell]=ground.subTile[cell];shown->draw[cell]=ground.draw[cell];
            }
        }
        candidate->chainInitial=city.figures;
        auto terrain=terrain_;terrain.flags=city.figures.terrain;
        if(!candidate->resourcesCurrent())return false;
        OriginalMapCamera camera=integerSceneCamera(lastPlaybackCamera_.value_or(OriginalMapCamera{}));
        if(!lastPlaybackCamera_||camera.width<1||camera.height<1){camera.width=256;camera.height=192;camera.centerX=camera.centerY=double(candidate->save.terrain.activeSide)/2;}
        const auto tiles=buildingSceneTilesets(true);
        if(!archives_.count(2))return false;
        const auto& general=archives_.at(2);if(spriteCache_)spriteCache_->beginFrame();
        const auto view=renderOriginalBuildingScene(terrain,scene,general.index,general.companion,camera,-1,tiles,spriteCache_.get());
        if(!view.image.valid()||view.bases.decodeFailures||view.overlayDecodeFailures||view.overlayInvalid||view.groundUnresolved||
           !candidate->resourcesCurrent())return false;
        if(publicationProbe_)publicationProbe_("before_publish");
        candidate->playerConstruction=true;
        ++candidate->worldRevision;playback_.swap(candidate);terrain_=std::move(terrain);*savedBuildings_=std::move(scene);
        return true;
    } catch(const std::exception&){return false;}
}
uint64_t AppMapSurface::installedSceneDigest()const{
    uint64_t h=1469598103934665603ull;
    const auto mix=[&](uint64_t v){for(int i=0;i<8;++i){h^=uint8_t(v>>(8*i));h*=1099511628211ull;}};
    // Placement animationInputs->phase is left out: in an installed timeline
    // scene it is a lagging copy that nothing draws; the drawn frame is the
    // mode-3 overlay built from the timeline's own phases, hashed below.
    for(const uint32_t f:terrain_.flags)mix(f);
    if(!savedBuildings_)return h;
    for(const auto& q:savedBuildings_->placed){
        mix(q.footprint.slot);mix(q.footprint.type);mix(q.binding.physicalId);mix(q.binding.variant);mix(q.drawX);mix(q.drawY);
        mix(q.components.size());for(const auto& c:q.components){mix(c.binding.physicalId);mix(c.x);mix(c.y);mix(c.side);}
    }
    mix(savedBuildings_->overlays.size());
    for(const auto& o:savedBuildings_->overlays){mix(o.physicalId);mix(o.anchorX);mix(o.anchorY);mix(uint32_t(o.offsetX));mix(uint32_t(o.offsetY));
        mix(o.role);mix(o.mode);mix(o.sourceSlot);}
    return h;
}
std::optional<std::pair<int,int>> AppMapSurface::citySavedMenu(size_t slot)const{
    const auto* city=cityPlaybackState();
    if(!city||!city->figures.buildings||!playback_->savedMenus.count(slot))return std::nullopt;
    const auto& saved=playback_->savedMenus.at(slot);
    const auto found=city->figures.buildings->find(slot);
    if(found==city->figures.buildings->end())return std::nullopt;
    const auto& link=found->second;
    if((link.type!=59&&link.type!=60)||!link.marketStorage||link.marketServedFoods||
       link.x!=saved.x||link.y!=saved.y||link.marketQuality!=saved.quality)return std::nullopt;
    for(const auto& bay:*link.marketStorage)
        if(bay.resource==28&&bay.amount&&bay.amount<=saved.amount)return std::make_pair(saved.dish,saved.seasoning);
    return std::nullopt;
}
const std::vector<AppCityHistoryEntry>& AppMapSurface::citySavedHistory()const{
    static const std::vector<AppCityHistoryEntry> empty;
    return playback_?playback_->history:empty;
}
const AppCityNotifications* AppMapSurface::cityNotifications()const{return playback_?&playback_->notifications:nullptr;}
std::optional<AppCityTributeFinances> AppMapSurface::cityTributeFinances()const{
    if(!playback_)return std::nullopt;const auto& p=*playback_;
    const auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext)return std::nullopt;const auto& c=*city.buildingContext;
    if(!c.treasury||!c.accounting||!c.accounting->tributeIncomeComponent)return std::nullopt;
    return AppCityTributeFinances{*c.treasury,c.accounting->incomeOther,*c.accounting->tributeIncomeComponent};
}
AppCityTributeResult AppMapSurface::respondCityNotification(AppCityTributeId id,AppCityTributeDecision decision){
    if(!playback_||!playback_->chained||!playback_->chainCombined.buildingContext)return AppCityTributeResult::Stale;
    auto& p=*playback_;
    // The legacy frame-only replay journal cannot represent UI transactions.
    // Normal playback never enables it; refuse instead of silently losing an action.
    if(p.recordReplay)return AppCityTributeResult::ReplayRecording;
    if(p.worldRevision==UINT64_MAX)return AppCityTributeResult::Overflow;
    auto* messages=p.chainCombined.scenarioMessages?&*p.chainCombined.scenarioMessages:nullptr;
    const auto* selected=p.notifications.find(id);
    if(decision==AppCityTributeDecision::Accept&&selected&&selected->state==AppCityTributeState::Pending&&
       (!messages||id.slot>=messages->count||messages->records[id.slot][2]!=29))
        return AppCityTributeResult::Unsupported;
    const auto result=p.notifications.respond(id,decision,*p.chainCombined.buildingContext);
    if(result==AppCityTributeResult::Applied){
        if(decision==AppCityTributeDecision::Accept){auto& record=messages->records[id.slot];
            // 4A3BCC/4A3BD2->49799D/4A3BD7 complete the accepted event.
            record[48]=14;record[49]=0;record[40]|=4;record[50]=0;
        }
        ++p.worldRevision;
    }
    return result;
}
bool AppMapSurface::replayCityCashGift(unsigned eventSlot,bool permit){
    if(!playback_||!playback_->chained||playback_->recordReplay||playback_->worldRevision==UINT64_MAX)return false;
    if(!originalCombinedReplayCashGift(playback_->chainCombined,eventSlot,permit))return false;
    ++playback_->worldRevision;return true;
}
bool AppMapSurface::canSaveWorldCheckpoint() const {
    return playback_ && playback_->v1Eligible && !playback_->playerConstruction && playback_->worldSource && playback_->worldPolicy && pendingCampaignChoice()==AppCampaignChoice::None;
}
AppCampaignChoice AppMapSurface::pendingCampaignChoice() const {
    if (!playback_ || !playback_->campaign || !playback_->chained) return AppCampaignChoice::None;
    if (playback_->chainCombined.bankruptcyObserved) return AppCampaignChoice::Bankruptcy;
    if (!playback_->chainCombined.goalCompletionObserved) return AppCampaignChoice::None;
    if (!playback_->victoryProceeded) return AppCampaignChoice::Proceed;
    // HYPOTHESIS(campaign-terminal-presentation): an authored end has
    // no next city. Keep the completed city open until the player leaves.
    // Do not treat a missing/corrupt package or a saved-city slot as an end.
    if (!playback_->campaignTerminal) {
        const auto& campaign=*playback_->campaign;
        std::vector<uint8_t> package;
        std::string error;
        if(detail::readFile(root_.resolve(campaign.relativePath),128u<<20,package)&&
           originalCampaignMissionData(package,campaign.currentMission,&error,&root_)) {
            const auto next=originalCampaignMissionData(package,campaign.currentMission+1,&error,&root_);
            playback_->campaignTerminal=!next&&error=="campaign_mission_out_of_range";
        }
    }
    return playback_->campaignTerminal.value_or(false) ? AppCampaignChoice::CampaignComplete : AppCampaignChoice::EnterCity;
}
const OriginalSaveResult* AppMapSurface::playbackSource()const{return playback_?&playback_->save:nullptr;}
const OriginalBuildingProfile* AppMapSurface::playbackBuildings()const{return playback_?&playback_->buildings:nullptr;}
AppMissionConstructionRefusal AppMapSurface::missionConstructionRefusal(unsigned type) const {
    if(!enforceMissionConstruction_||!playback_||
       (!playback_->campaign&&!originalMarketStallDescriptor(type)))return AppMissionConstructionRefusal::None;
    const auto* city=cityPlaybackState();
    if(!city||!city->buildingContext)return AppMissionConstructionRefusal::None;
    const auto& flags=playback_->missionStructures;
    return cityMissionConstructionRefusal(*city->buildingContext,type,flags?&*flags:nullptr);
}
std::optional<AppCampaignCityView> AppMapSurface::campaignCityView() const {
    if (!playback_ || !playback_->campaign) return std::nullopt;
    const auto& campaign = *playback_->campaign;
    return AppCampaignCityView{campaign.relativePath, campaign.currentMission, terrain_, playback_->buildings};
}
OriginalMapPoint AppMapSurface::campaignOpeningCameraCenter() const {
    const auto crop=analyzeOriginalMap(terrain_);
    const double middle=crop.cropSide/2.0;
    if(!playback_||!crop.cropValid())return {middle,middle};

    OriginalMapPoint settlement;
    size_t buildings=0;
    for(const auto& footprint:playback_->buildings.footprints){
        if(footprint.type==22)continue;
        settlement.x+=footprint.x+(originalFootprintWidth(footprint)-1)/2.0;
        settlement.y+=footprint.y+(originalFootprintHeight(footprint)-1)/2.0;
        ++buildings;
    }
    const OriginalMapPoint target=buildings
        ?OriginalMapPoint{settlement.x/buildings,settlement.y/buildings}
        :OriginalMapPoint{middle,middle};

    // The native opening shows a road serving the settlement. For an empty
    // city, prefer the part of the entry network nearest the map interior.
    constexpr uint32_t stride=OriginalMapTerrain::storageSide;
    std::optional<std::vector<uint32_t>> reachable;
    const auto* city=cityPlaybackState();
    if(city&&city->buildingContext){
        const auto& context=*city->buildingContext;
        if(context.cropBase&&context.roadEndpoints&&context.movement){
            const auto& entry=*context.roadEndpoints;
            const int64_t cell=int64_t(*context.cropBase)+entry[0]+int64_t(entry[1])*stride;
            if(cell>=0&&cell<int64_t(terrain_.flags.size()))
                reachable=originalBuildingRoadDistances(context.movement->cells,uint32_t(cell));
        }
    }
    OriginalMapPoint center=target;
    double best=std::numeric_limits<double>::infinity();
    for(uint32_t y=0;y<crop.cropSide;++y)for(uint32_t x=0;x<crop.cropSide;++x){
        const size_t cell=size_t(y+crop.cropOrigin)*stride+x+crop.cropOrigin;
        const auto flags=terrain_.flags[cell];
        if((flags&0x80040u)!=0x40u||(reachable&&!(*reachable)[cell]))continue;
        const double dx=x-target.x,dy=y-target.y;
        const double distance=dx*dx+dy*dy;
        if(distance>=best)continue;
        best=distance;
        center={double(x),double(y)};
    }
    // A short road can end at the map edge. Leave some room for the land
    // inside the city while keeping that road within the opening viewport.
    const double last=crop.cropSide-1.0;
    const double inset=std::min(4.0,last/2.0);
    return {std::clamp(center.x,inset,last-inset),std::clamp(center.y,inset,last-inset)};
}
bool AppMapSurface::proceedCampaignVictory(bool allowHypothesis){
    if(!allowHypothesis||!playback_||!playback_->chained||!playback_->campaign||playback_->victoryProceeded||
       playback_->recordReplay||playback_->worldRevision==UINT64_MAX)return false;
    auto candidate=playback_->chainCombined;if(!originalCampaignProceedCityStatus(candidate))return false;
    playback_->chainCombined=std::move(candidate);playback_->victoryProceeded=true;++playback_->worldRevision;return true;
}
bool AppMapSurface::startNextCampaignCity(uint32_t missionClock,bool allowHypothesis){
    const auto fail=[&](const char* reason){error_=reason;return false;};
    if(!allowHypothesis||!playback_||!playback_->chained||!playback_->victoryProceeded||!playback_->campaign||
       !playback_->chainCombined.goalCompletionObserved||playback_->chainCombined.bankruptcyObserved||
       playback_->recordReplay||playback_->worldRevision==UINT64_MAX)return fail("campaign_transition_precondition");
    if(pendingCampaignChoice()==AppCampaignChoice::CampaignComplete)return fail("campaign_complete");
    try{
        // HYPOTHESIS(campaign-linear-advance): the traced Proceed/To-city
        // path advances to the next campaign mission; other routing is unverified.
        const auto& old=*playback_;const auto& city=old.chainCombined;const auto next=old.campaign->currentMission+1;
        std::vector<uint8_t> bytes;
        const auto continueHere=[&](const OriginalCampaignMission& mission){
            // HYPOTHESIS(adjacent-saved-city): Xia VI names the just-won V
            // city. Its post-Proceed pools are the source for 42E827, as
            // in savedCityContinuationWorld. Never substitute another city.
            const bool linked=mission.savedCitySource.has_value();
            if(linked&&*mission.savedCitySource!=old.campaign->currentMission)return fail("campaign_saved_city_required");
            if(old.openingBinding){
                if(originalWorldDigest(bytes.data(),bytes.size())!=old.openingBinding->assets.source.digest)
                    return fail("campaign_source_changed");
                if(!verifyOriginalCampaignOpening(root_,*old.openingBinding,error_))return false;
            }
            auto p=Playback::clone(old);
            auto& carried=p->chainCombined;
            if(!originalCampaignRebindSavedCity(carried,mission,next,error_,linked?nullptr:&*old.campaign))return false;
            // In a saved-city slot restore derives the MAP baseline from
            // the package link. Embedded tutorials retain their old origin.
            if(linked&&p->openingBinding){
                auto& entry=*p->openingBinding;
                entry.mission=next;
                if(!entry.transition)
                    entry.transition=OriginalCampaignEntryServices{0,0,std::vector<uint32_t>(OriginalTerrainState::cells)};
                if(!verifyOriginalCampaignOpening(root_,entry,error_))return false;
            }
            if(!p->loadHypotheses)carried.process.diplomacyShortRoutes.reset();
            if(carried.process.randomHistory)p->session.randomHistory=*carried.process.randomHistory;
            p->chainInitial=carried.figures;
            const auto notices=AppCityNotifications::fromSaved(*carried.scenarioMessages);
            if(!notices)return fail("campaign_notifications");
            p->history.clear();p->savedMenus.clear();p->notifications=*notices;p->missionStructures=cityMissionStructureFlags(mission.scenario);
            if(!p->missionStructures)return fail("campaign_xia_structure_flags");
            p->campaign->currentMission=next;p->campaignTerminal.reset();p->victoryProceeded=false;
            bindXiaOpeningGoods(carried,*p->campaign);
            bindCampaignFoodStatistics(carried);
            p->v1Eligible=false;++p->worldRevision;
            if(publicationProbe_)publicationProbe_("campaign_before_publish");
            discardConstructionUndo();playback_.swap(p);error_.clear();return true;
        };
        if(originalXiaCarryRange({old.campaign->relativePath,next},old.campaign->currentMission)){
            if(!detail::readFile(root_.resolve(old.campaign->relativePath),128u<<20,bytes))return fail("campaign_asset_read");
            const auto mission=originalCampaignMissionData(bytes,next,&error_,&root_);if(!mission)return false;
            if(!originalXiaCarryMission(*mission))return fail("campaign_xia_carry_mismatch");
            return continueHere(*mission);
        }
        if(next>=10||!city.buildingContext||!city.buildingContext->trade||!city.buildingContext->cycleTail||
           !city.buildingContext->cycleTail->waterMode||!city.figures.services||!city.buildingContext->labor)return fail("campaign_outgoing_state");
        const int difficulty=city.buildingContext->labor->difficulty;
        if(difficulty<0||difficulty>4)return fail("campaign_difficulty");
        const auto waterMode=*city.buildingContext->cycleTail->waterMode;
        const auto& services=*city.figures.services;
        std::optional<OriginalCampaignOpeningBinding> binding;
        if(old.worldPolicy){
            if(!services.allocationSerial||!services.randomHistory)return fail("campaign_entry_services");
            auto session=old.session;session.randomHistory=*services.randomHistory;
            binding=bindOriginalCampaignOpening(root_,old.campaign->relativePath,next,unsigned(difficulty),missionClock,
                session,bytes,error_,OriginalCampaignEntryServices{waterMode,*services.allocationSerial,services.serviceGrid});
            if(!binding)return false;
        }else if(!detail::readFile(root_.resolve(old.campaign->relativePath),128u*1024u*1024u,bytes))return fail("campaign_asset_read");
        const auto mission=originalCampaignMissionData(bytes,next,&error_,&root_);if(!mission)return false;
        if(mission->savedCitySource)return continueHere(*mission);
        const auto fresh=binding?originalCampaignBoundTransitionCity(*mission,*binding,&error_):
            originalCampaignFreshCity(*mission,unsigned(difficulty),missionClock,waterMode,services,&error_);
        if(!fresh)return false;
        const auto trade=originalCampaignTradeStart(*mission,*city.buildingContext->trade,unsigned(difficulty));
        const auto goals=originalCampaignActiveGoals(*mission,next);if(!trade)return fail("campaign_trade_carry");if(!goals)return fail("campaign_active_goals");
        auto profile=originalCampaignFreshFigureProfile(*fresh);if(!profile)return fail("campaign_figure_profile");
        profile->factionModels=old.figures.factionModels;profile->empireTraders.emplace();
        AppMapSurface candidate(root_,spriteCache_);
        if(!candidate.selectSavedBuildings(fresh->terrain,fresh->buildings,&fresh->ground,0,&*profile)||!candidate.savedBuildings_)return fail("campaign_scene");
        auto combined=originalCampaignFreshCombined(*fresh,*mission,unsigned(difficulty),*candidate.savedBuildings_,city,trade->trade,trade->states,*goals,&error_);
        if(!combined)return false;
        if(!combined->buildingContext)return fail("campaign_combined_state");combined->buildingContext->empireProduction=trade->production;
        // The new MAP owns the active sub-building plans. The outgoing city
        // can be empty or have an entirely different authored monument.
        std::optional<size_t> canalParts;
        if(fresh->buildings.liveTypeCounts.count(83)){
            auto definitions=loadMonumentDefinitions(root_,canalParts);
            bindSavedMonuments(root_,*combined,fresh->buildings,std::move(definitions),canalParts);
        }else bindGenericMonumentStages(root_,*combined,fresh->buildings);
        bindCampaignFoodStatistics(*combined);
        if(old.loadHypotheses)combined->process.diplomacyShortRoutes=originalCampaignShortDiplomacyRoutes(*mission);
        combined->figures.factionModels=profile->factionModels;combined->figures.empireTraders=profile->empireTraders;
        const auto notices=AppCityNotifications::fromSaved(*combined->scenarioMessages);if(!notices)return fail("campaign_notifications");
        std::string identityError;const auto identities=OriginalKernelIdentities::loaded(combined->figures.figures,identityError);if(!identities)return fail("campaign_identities");
        auto p=Playback::clone(old);
        p->save={};p->save.terrain=fresh->terrain;p->save.layers.ground=fresh->ground;
        p->figures=*profile;p->buildings=fresh->buildings;
        p->seed=*candidate.savedBuildings_;p->initial=combined->figures;p->combined=*combined;p->chainInitial=combined->figures;p->chainCombined=std::move(*combined);
        if(p->chainCombined.process.randomHistory)p->session.randomHistory=*p->chainCombined.process.randomHistory;
        p->chainSelections.clear();p->chainPhases.clear();p->buildingDraws.clear();p->figureDrawCells.clear();
        const unsigned side=fresh->terrain.activeSide,origin=(228-side)/2;
        for(unsigned diagonal=0;diagonal<2*side-1;++diagonal)for(unsigned x=0;x<side;++x)
            if(diagonal>=x&&diagonal-x<side)p->figureDrawCells.push_back((origin+diagonal-x)*228+origin+x);
        p->history.clear();p->savedMenus.clear();p->notifications=*notices;p->identities=*identities;p->marketBases.clear();p->worldSource.reset();
        p->openingBinding=std::move(binding);
        if(p->openingBinding)p->save.snapshotRevision=p->openingBinding->assets.legacyRevision;
        p->missionStructures=cityMissionStructureFlags(mission->scenario);
        p->campaign->currentMission=next;p->campaignTerminal.reset();p->victoryProceeded=false;p->playerConstruction=false;p->v1Eligible=false;p->chained=true;++p->worldRevision;
        if(p->openingBinding&&!verifyOriginalCampaignOpening(root_,*p->openingBinding,error_))return false;
        candidate.playback_=std::move(p);if(publicationProbe_)publicationProbe_("campaign_before_publish");swapPrepared(candidate);error_.clear();return true;
    }catch(const std::exception&){return fail("campaign_transition_exception");}
}
unsigned AppMapSurface::cityPlaybackUpdates()const{return playback_?playback_->updates:0;}
bool AppMapSurface::setCityObservedFigureDrawCells(const std::vector<uint32_t>& cells){
    if(!playback_||playback_->updates||playback_->chained||playback_->worldRevision==UINT64_MAX||cells.size()>4*51984||
        std::any_of(cells.begin(),cells.end(),[](uint32_t cell){return cell>=51984;}))return false;
    playback_->figureDrawCells=cells;++playback_->worldRevision;return true;
}
bool AppMapSurface::setCityView0DrawRegion(int64_t column,int64_t row){
    if(!playback_||playback_->worldRevision==UINT64_MAX||!playback_->save.layers.ground||
       playback_->save.layers.ground->savedView!=0||column<INT32_MIN||column>UINT32_MAX||
       row<INT32_MIN||row>UINT32_MAX)return false;
    const int side=int(playback_->save.terrain.activeSide),origin=(228-side)/2;
    std::vector<uint32_t> cells;
    for(int diagonal=0;diagonal<2*side-1;++diagonal){
        const int gridRow=diagonal+2*origin+1;
        if(gridRow<row-10||gridRow>row+56)continue;
        for(int x=std::max(0,diagonal-side+1);x<=std::min(diagonal,side-1);++x){
            const int y=diagonal-x,gridColumn=(230+x-y)/2;
            if(gridColumn>=column-4&&gridColumn<=column+12)
                cells.push_back(uint32_t((origin+y)*228+origin+x));
        }
    }
    if(cells!=playback_->figureDrawCells){
        playback_->figureDrawCells.swap(cells);
        const auto previous=playback_->worldRevision++;
        keepConstructionUndoAfterCamera(previous);
    }
    return true;
}
std::optional<std::array<int32_t,2>> cityView0EffectOrigin(int64_t column,int64_t row,int64_t side){
    if(side<1||side>228||column<0||column>=231||row<0||row>=457)return std::nullopt;
    const int64_t numerator=2*column+row-230;
    if(numerator<0||numerator%2)return std::nullopt;
    const int64_t origin=(228-side)/2,x=numerator/2-origin,y=row-2*origin-x-1;
    // 5A0F60 projects relative to the draw-table origin. Its 5A0E70
    // fallback in view 0 also yields storage coordinates outside the city crop.
    if(x+origin<0||x+origin>=228||y+origin<0||y+origin>=228)return std::nullopt;
    return std::array<int32_t,2>{int32_t(x),int32_t(y)};
}
bool AppMapSurface::focusCityDrawOnCell(int x,int y){
    if(!playback_)return false;
    const int side=int(playback_->save.terrain.activeSide),origin=(228-side)/2;
    if(x<0||y<0||x>=side||y>=side)return false;
    // 46A1C0 centres the 10-column, 37-row layout on the chosen table cell
    // and rounds the starting row down to even. The camera rectangle is the
    // same view0 hypothesis used at load. Native panning can reach map edges.
    const int column=(230+x-y)/2-5,row=(2*origin+x+y+1-18)&~1;
    const auto revision=playback_->worldRevision;
    if(!setCityView0DrawRegion(column,row))return false;
    // HYPOTHESIS(panned-camera-effect-viewport): 46A1C0 updates the draw
    // origin from the clicked tile. 417460 projects through the entry for
    // that origin. Confirm the effective bounds at the edges in the original.
    const auto anchor=cityView0EffectOrigin(column,row,side);
    auto& p=*playback_;
    const auto& previous=p.chained?p.chainCombined.figures:p.combined.figures;
    if(revision==p.worldRevision&&previous.effectViewportCenter!=anchor){
        ++p.worldRevision;
        keepConstructionUndoAfterCamera(revision);
    }
    p.initial.effectViewportCenter=p.combined.figures.effectViewportCenter=anchor;
    p.chainInitial.effectViewportCenter=p.chainCombined.figures.effectViewportCenter=anchor;
    return true;
}
bool AppMapSurface::setCityEffectViewport(const std::optional<std::array<int32_t,2>>& center){
    if(!playback_||playback_->updates||playback_->chained||playback_->worldRevision==UINT64_MAX)return false;
    playback_->initial.effectViewportRequired=playback_->combined.figures.effectViewportRequired=true;
    playback_->initial.effectViewportCenter=playback_->combined.figures.effectViewportCenter=center;
    ++playback_->worldRevision;return true;
}
const OriginalCombinedState* AppMapSurface::cityPlaybackState()const{
    if(!playback_)return nullptr;const auto& p=*playback_;return p.chained?&p.chainCombined:&p.combined;
}
std::optional<std::pair<uint32_t,uint32_t>> AppMapSurface::cityPlaybackCalendar()const{
    if(!playback_)return std::nullopt;const auto& p=*playback_;
    const auto& city=p.chained?p.chainCombined:p.combined;
    if(!city.buildingContext||!city.buildingContext->month||!city.buildingContext->monthPart)return std::nullopt;
    return std::make_pair(*city.buildingContext->month,*city.buildingContext->monthPart);
}
std::optional<AppCitySessionState> AppMapSurface::cityPlaybackSession()const{
    return playback_?std::make_optional(playback_->session):std::nullopt;
}
// Preparation failures leave playback_ empty, so the reason must still be
// reported from error_ rather than hidden behind the prepared check.
const std::string& AppMapSurface::cityPlaybackError()const{return error_;}
void AppMapSurface::clearCityPlayback(){discardConstructionUndo();playback_.reset();}
// The admitted frames so far, with the initial process inputs on the first
// frame, so a caller can replay the same prefix through selectPostLoadTimeline.
std::vector<OriginalSceneTimelineFrame> AppMapSurface::cityPlaybackReplayFrames()const{
    if(!playback_)return {};
    auto frames=playback_->frames;
    if(!frames.empty())frames.front().combinedProcess=playback_->process;
    return frames;
}
// Transform an already placed, ordinary walking sprite. Keep the original
// update context (world heading, path and frame) completely independent of
// the requested display. Unsupported selectors do not inherit a north image.
static std::optional<OriginalSceneOverlay> turnedWalker(const OriginalSceneOverlay& north,
    const OriginalFigure& f,const std::map<uint32_t,const SG3Archive*>& archives,
    std::optional<uint16_t> owner,unsigned side,FlatMapTurn turn,unsigned view){
    switch(f.type){
        case 11:case 13:case 23:case 26:case 28:case 30:case 31:case 32:
        case 33:case 34:case 35:case 36:case 39:break;
        default:return std::nullopt;
    }
    if(f.runtimeClass!=OriginalFigureClass::Figure||f.alive!=1||f.action==4||f.action==5||
       f.direction>=8||f.freeMovement||f.hidden||f.drawClass||f.secondaryImage||f.state85==101||
       north.sourceSlot!=f.slot||!f.slot||f.slot>=8192||north.role!=f.type||north.anchorX!=f.x||north.anchorY!=f.y||
       !north.physicalId||north.tileset!=(f.image>>14)||north.physicalId!=(f.image&0x3fffu)+1)return std::nullopt;
    const auto input=originalFigureImageInputs(f);
    const auto current=figureImage(input,archives,0,0,owner);
    if(current.status!=OriginalFigureImageStatus::Selected||current.directions!=8||current.direction!=f.direction||
       current.frame>=current.frames||current.image!=f.image)return std::nullopt;
    const auto next=figureImage(input,archives,0,view,owner);
    if(next.status!=OriginalFigureImageStatus::Selected||next.base!=current.base||next.frame!=current.frame||
       next.direction!=(unsigned(f.direction)+8-view)%8)return std::nullopt;
    auto relative=f;relative.direction=uint8_t(next.direction);
    const auto before=originalFigureSubcell(f),after=originalFigureSubcell(relative);
    const auto score=originalFigureDepthScore(relative);
    const auto anchor=flatMapDisplayPoint(turn,side,{double(f.x),double(f.y)});
    if(!before||!after||!score||!anchor)return std::nullopt;
    const auto& sprites=archives.at(north.tileset)->sprites;
    const auto& old=sprites.at(north.physicalId-1);
    const auto& selected=sprites.at(next.image&0x3fffu);
    // The scan baseline (including any supported road adjustment) is
    // unchanged. Use the newly SELECTED record offsets, not the possibly
    // mirrored payload's offsets. Visual height is not the depth key.
    auto out=north;
    out.physicalId=(next.image&0x3fffu)+1;
    out.anchorX=uint16_t(anchor->x);out.anchorY=uint16_t(anchor->y);
    out.offsetX+=after->first-before->first+old.animationOffsetX-selected.animationOffsetX;
    out.offsetY+=after->second-before->second+old.animationOffsetY-selected.animationOffsetY;
    out.depth={uint32_t(out.anchorX)+out.anchorY,out.anchorX,3,size_t(*score+128)*8192*2+f.slot*2};
    return out;
}
bool AppMapSurface::collectDisplayWalkers(FlatMapTurn turn,std::vector<OriginalSceneOverlay>& commands,size_t& omitted)const{
    const auto* city=cityPlaybackState();
    const auto view=flatMapDisplayView(turn);
    if(!view||!city||city->figures.view||!savedBuildings_||!savedBuildings_->accepted||
       !terrain_.valid()||!playback_->resourcesCurrent())return false;
    for(const auto& item:savedBuildings_->overlays){
        if(item.mode!=4)continue;
        const auto found=city->figures.figures.find(item.sourceSlot);
        if(found==city->figures.figures.end())return false;
        const auto& f=found->second;
        std::optional<uint16_t> type;
        if(f.owner>0){
            const auto b=city->buildings.find(size_t(f.owner));
            if(b!=city->buildings.end())type=b->second.state.building.type;
        }
        const auto pose=turnedWalker(item,f,playback_->refs,type,terrain_.activeSide,turn,*view);
        if(pose)commands.push_back(*pose);
        else ++omitted;
    }
    return true;
}
AppCityTurnSlice AppMapSurface::renderCityTurnSlice(const OriginalMapCamera& camera,FlatMapTurn turn,
    std::optional<std::pair<unsigned,unsigned>> sample)const{
    AppCityTurnSlice out;
    const auto* city=cityPlaybackState();
    const auto centre=flatMapDisplayPoint(turn,terrain_.activeSide,{camera.centerX,camera.centerY});
    const auto view=flatMapDisplayView(turn);
    size_t count=0;
    if(!view||!centre||!city||!city->buildingContext||!city->buildingContext->terrainOwners||
       !playback_->save.layers.ground||!playback_->save.layers.ground->valid()||
       !savedBuildings_||!savedBuildings_->groundRebuilt||!savedBuildings_->surface.valid()||
       !archives_.count(2)||!archives_.count(3)||camera.zoom!=0||camera.scale<1||camera.scale>4||
       camera.width>2048||camera.height>2048||!imagePixelCount(camera.width,camera.height,count)||
       (sample&&(sample->first>=camera.width||sample->second>=camera.height)))return {};
    const auto& owners=*city->buildingContext->terrainOwners;
    const auto& world=savedBuildings_->surface;
    if(owners.size()!=world.cells||world.terrain!=terrain_.flags)return {};
    const auto& general=archives_.at(2);
    const auto& ground=archives_.at(3).index;
    const auto side=terrain_.activeSide;
    const size_t origin=(228-side)/2;
    const auto index=[&](unsigned x,unsigned y){return (origin+y)*228+origin+x;};
    std::vector<OriginalBuildingFootprint> stamps;
    for(const auto& p:savedBuildings_->placed){
        const auto& f=p.footprint;
        if(f.type!=53&&f.type!=72&&f.type!=231)continue;
        const auto north=bindOriginalBuildingBaseImage(f,"DATA/China_General.sg3",general.index,0);
        if(!north||north->physicalId<201||north->physicalId!=p.binding.physicalId||
           !validOriginalBuildingFootprint(terrain_,f))continue;
        bool installed=true;
        for(unsigned y=0;y<f.size;++y)for(unsigned x=0;x<f.size;++x){
            const auto i=index(f.x+x,f.y+y);
            if(owners[i]!=f.slot||world.image[i]!=((2u<<14)|(north->physicalId-201)))installed=false;
        }
        if(installed)stamps.push_back(f);
    }
    auto prepared=prepareOriginalDisplayBases(terrain_,stamps,general.index,turn);
    if(!prepared)return {};
    auto& [grid,layer,tags,cells]=*prepared;
    out.staticStamps=stamps.size();
    // Private owner tags are disjoint from the 0..3999 building table.
    // Preserve the source cell even when its painted fringe crosses a diamond.
    constexpr unsigned roadTag=4000;
    static_assert(roadTag+OriginalTerrainState::cells<=65536);
    const auto& material=playback_->save.layers.ground->material;
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){
        const auto cell=index(x,y);
        if(world.image[cell])++out.omittedBaseCells;
        if(!(world.terrain[cell]&0x40u))continue;
        ++out.omittedRoads;
        if(owners[cell]||(world.terrain[cell]&0x90008u)||(world.subTile[cell]&0x8f)||
           !(world.draw[cell]&64)||(world.image[cell]>>14)!=3)continue;
        auto request=groundCodeRequest(world,cell);
        const auto select=[&]()->std::optional<size_t>{
            const auto tile=selectOrdinaryRoadTile(request,material[cell]);
            size_t id=0;
            if(!tile||!tile->known||tile->block||tile->chainNoWrite||tile->code>>9!=3||
               !resolveGroundTileCode(ground,tile->code,tile->variant,id)||id<200||id-200>0x3fff)return {};
            return id;
        };
        const auto north=select();
        if(!north||*north-200!=(world.image[cell]&0x3fff))continue;
        // N,NE,E,... in the displayed grid read world W,NW,N,... on a CW turn.
        const auto rotate=[&](auto& ring){std::rotate(ring.begin(),ring.begin()+*view,ring.end());};
        rotate(request.neighbourFlags);rotate(request.neighbourRoadDistance);rotate(request.neighbourPresent);
        const auto id=select();
        const auto point=flatMapDisplayPoint(turn,side,{double(x),double(y)});
        if(!point||!id)return {};
        const auto at=index(unsigned(point->x),unsigned(point->y));
        if(tags[at])return {};
        layer.surface.image[at]=(3u<<14)|uint32_t(*id-200);
        layer.surface.draw[at]=64;layer.surface.subTile[at]=0;
        tags[at]=uint16_t(roadTag+cell);
        out.roads.emplace(cell,unsigned(*id+1));++cells;--out.omittedRoads;
    }
    if(!cells||cells>out.omittedBaseCells)return {};
    out.omittedBaseCells-=cells;
    size_t skipped=0;
    if(!collectDisplayWalkers(turn,layer.overlays,skipped))return {};
    out.walkers=layer.overlays.size();
    out.omittedOverlays=savedBuildings_->overlays.size()-out.walkers;
    auto display=camera;display.centerX=centre->x;display.centerY=centre->y;
    auto sets=buildingSceneTilesets(true);
    sets.push_back({2,&general.index,general.companion,201});
    auto base=renderMapImageGridViewport(grid,layer.surface,sets,display,MapImageGridOrder::View0DrawCorner);
    if(!base.image.valid()||base.stats.decodedCells!=cells)return {};
    OriginalBuildingSceneView stats;
    if(!renderOriginalSceneOverlays(grid,layer,sets,display,stats,base.image)||
       stats.overlayInvalid||stats.overlayDecodeFailures||stats.figureDecoded!=out.walkers)return {};
    if(sample){
        OriginalScenePointPick pick{int(sample->first),int(sample->second),&tags};
        if(!renderOriginalSceneOverlays(grid,layer,sets,display,stats,base.image,nullptr,nullptr,false,&pick))return {};
        if(!pick.hit.figure&&pick.hit.slot>=roadTag)out.road=pick.hit.slot-roadTag;
        else out.object=pick.hit;
    }
    out.image=std::move(base.image);
    return out;
}
AppWalkerPlane AppMapSurface::renderCityWalkerPlane(const OriginalMapCamera& camera,FlatMapTurn turn,
    std::optional<std::pair<unsigned,unsigned>> sample)const{
    const auto centre=flatMapDisplayPoint(turn,terrain_.activeSide,{camera.centerX,camera.centerY});
    size_t count=0;
    if(!centre||camera.zoom!=0||camera.scale<1||camera.scale>4||
       camera.width>2048||camera.height>2048||!imagePixelCount(camera.width,camera.height,count)||
       (sample&&(sample->first>=camera.width||sample->second>=camera.height)))return {};
    AppWalkerPlane result;
    OriginalBuildingScene plane;
    // No base words: the city compositor visits only the walking phase.
    // Neither unrelated sprites nor a north-facing road floor are mixed in.
    plane.surface.image.assign(terrain_.flags.size(),0);
    if(!collectDisplayWalkers(turn,plane.overlays,result.omittedCommands))return {};
    auto display=camera;display.centerX=centre->x;display.centerY=centre->y;
    const auto sets=buildingSceneTilesets(false);
    result.image.width=camera.width;result.image.height=camera.height;result.image.pixelsBGRA.resize(count);
    OriginalBuildingSceneView stats;
    if(!renderOriginalSceneOverlays(terrain_,plane,sets,display,stats,result.image)||
       stats.overlayInvalid||stats.overlayDecodeFailures||stats.figureDecoded!=plane.overlays.size())return {};
    if(sample){
        OriginalScenePointPick pick{int(sample->first),int(sample->second)};
        if(!renderOriginalSceneOverlays(terrain_,plane,sets,display,stats,result.image,nullptr,nullptr,false,&pick))return {};
        result.hit=pick.hit;
    }
    result.commands=std::move(plane.overlays);
    return result;
}
OriginalSceneHit AppMapSurface::pickSavedCityObject(const OriginalMapCamera& camera,double imageX,double imageY,CityBuildingFilter filter)const{
    if(!std::isfinite(imageX)||!std::isfinite(imageY)||imageX<0||imageY<0||imageX>=camera.width||imageY>=camera.height)return {};
    const auto plan=planOriginalMapZoom(camera);
    if(!plan)return {};
    // Match the center sample of the displayed fractional-zoom pixel. The
    // renderer's chunk offsets are integer multiples of the isometric grid.
    const auto axis=[&](double pixel,uint32_t screen,uint32_t logical){
        return int(std::floor((std::floor(pixel)+.5-double(screen)/2)/plan->factor+double(logical)/2));
    };
    OriginalScenePointPick pick{axis(imageX,camera.width,plan->logical.width),axis(imageY,camera.height,plan->logical.height)};
    const auto* city=cityPlaybackState();
    if(filter==CityBuildingFilter::All&&city&&city->buildingContext&&city->buildingContext->terrainOwners)pick.owners=&*city->buildingContext->terrainOwners;
    try{renderSavedBuildings(plan->logical,-1,nullptr,false,filter,&pick);}
    catch(const std::bad_alloc&){return {};}
    return pick.hit;
}
OriginalBuildingSceneView AppMapSurface::renderSavedBuildings(const OriginalMapCamera& camera,int bit,SceneDrawCapture* capture,bool deferRaster,CityBuildingFilter filter,
    OriginalScenePointPick* pick,uint64_t pausedMs)const{
    bool movedCamera=false;
    if(playback_&&!pick&&!pausedMs){
        const auto& old=lastPlaybackCamera_;
        const bool changed=!old||old->centerX!=camera.centerX||old->centerY!=camera.centerY||old->width!=camera.width||old->height!=camera.height||old->scale!=camera.scale||old->zoom!=camera.zoom||old->outlines!=camera.outlines;
        if(changed){if(playback_->worldRevision==UINT64_MAX)return {};
            movedCamera=old&&(old->centerX!=camera.centerX||old->centerY!=camera.centerY||old->width!=camera.width||
                              old->height!=camera.height||old->scale!=camera.scale||old->zoom!=camera.zoom);
            if(!old){const auto& figures=playback_->chained?playback_->chainCombined.figures:playback_->combined.figures;
                if(figures.effectViewportCenter){const auto& center=*figures.effectViewportCenter;
                    movedCamera=camera.centerX!=center[0]||camera.centerY!=center[1]||originalMapEffectiveScale(camera)!=1.0||
                                camera.width!=798||camera.height!=720;}}
            lastPlaybackCamera_=camera;
            const auto previous=playback_->worldRevision++;
            keepConstructionUndoAfterCamera(previous);
        }
    }
    if(capture)*capture={};
    if(!savedBuildings_||!archives_.count(2))return {};
    const auto& archive=archives_.at(2);
    const auto groundTilesets=buildingSceneTilesets(savedBuildings_->groundRebuilt);
    // Manual p.27: the Walkers overlay hides buildings but retains roads
    // and moving figures. Never edit the installed scene or the save.
    const OriginalBuildingScene* visible=&*savedBuildings_;
    std::optional<OriginalBuildingScene> filtered;
    if(filter==CityBuildingFilter::All&&archives_.count(3)){
        // 540360: 0x612 + (random & 7) is terrain, not General art.
        // SAV imports withhold this footprint; existing campaign saves
        // have an unadjusted archive index. Resolve both at display time
        // without changing stored image words or simulation inputs.
        const auto& ground=archives_.at(3).index;
        const auto showRuin=[&](const OriginalBuildingFootprint& f){
            if(f.type!=161||f.size!=1||f.x>=terrain_.activeSide||f.y>=terrain_.activeSide)return false;
            const size_t cell=(228u-terrain_.activeSide)/2*229u+228u*f.y+f.x;
            if(cell>=visible->surface.randomByte.size()||!(visible->surface.terrain[cell]&0x80))return false;
            if(const auto* city=cityPlaybackState();city&&cell<city->figures.buildingOwners.size()&&
                city->figures.buildingOwners[cell]!=f.slot)return false;
            size_t index=0;
            if(!resolveGroundTileCode(ground,0x612,visible->surface.randomByte[cell]&7,index)||index<200||index-200>0x3fff)return false;
            if(!filtered)filtered.emplace(*visible);
            auto& surface=filtered->surface;
            surface.image[cell]=(3u<<14)|uint32_t(index-200);
            surface.draw[cell]=0x40;surface.subTile[cell]=0;
            return true;
        };
        for(const auto& p:visible->placed)showRuin(p.footprint);
        for(const auto& f:visible->withheldFootprints)if(showRuin(f))break;
        const auto* city=cityPlaybackState();
        const auto& general=archive.index;
        const auto display=[&]() -> OriginalBuildingScene& {
            if(!filtered)filtered.emplace(*visible);
            return *filtered;
        };
        for(const auto& p:visible->placed){
            const auto& f=p.footprint;
            // Player-built scenes can store the top-left origin as drawY.
            // The base stamp is drawn at the lower corner. Anchor stock to
            // that same corner so the building never paints over its goods.
            const uint32_t sx=f.x,sy=uint32_t(f.y)+f.size-1;
            // 541030 -> 541870 -> 541950 checks the parent's indexed
            // bay. A closed procurement order still leaves goods for sale.
            if(city&&city->figures.buildings&&f.size==2){
                const auto shop=originalMarketStallDescriptor(f.type);
                if(shop){
                    const auto child=city->buildings.find(f.slot);
                    if(child==city->buildings.end()||child->second.state.building.type!=f.type)continue;
                    const auto& in=child->second.state.inputs;
                    if((in.alive!=1&&in.alive!=3)||!in.parentSlot||!in.stallResourceIndex||*in.stallResourceIndex<0)continue;
                    const auto parent=city->figures.buildings->find(*in.parentSlot);
                    if(parent==city->figures.buildings->end())continue;
                    const auto& m=parent->second;
                    const size_t index=size_t(*in.stallResourceIndex);
                    if((m.type!=59&&m.type!=60)||!m.marketStorage||index>=m.marketStorage->size())continue;
                    const auto& bay=m.marketStorage->at(index);
                    if(bay.resource!=shop->resource||!bay.amount||bay.amount>bay.capacity)continue;
                    const unsigned id=general.imageIndex[shop->displayGroup&511];
                    if(!id||id>general.sprites.size())continue;
                    const auto& asset=general.sprites[id-1];
                    if((asset.type!=0&&asset.type!=256)||asset.bitmapId>=general.bitmaps.size()||
                       general.bitmaps[asset.bitmapId].filename!="China_StorNDist.bmp")continue;
                    display().overlays.push_back({"DATA/China_General.sg3",id,2,uint16_t(sx),uint16_t(sy),
                        shop->displayX,shop->displayY,{sx+sy,sx,1,0},uint8_t(f.type),1,f.slot});
                    continue;
                }
            }
            if(f.type!=53||f.size!=5||!city||!city->figures.buildings)continue;
            const auto found=city->figures.buildings->find(f.slot);
            if(found==city->figures.buildings->end()||found->second.type!=53||
               !found->second.storage||found->second.storage->size()!=8)continue;
            // Mill +104 (556730, 556920): eight bays drawn on the
            // 5x5 base. 4AEC70 selects a stack height per compartment.
            constexpr int xs[]={40,80,0,40,160,200,120,160};
            constexpr int ys[]={-20,0,0,20,40,60,60,80};
            for(unsigned i=0;i<8;++i){
                const auto& bay=found->second.storage->at(i);
                if(bay.capacity!=400||bay.amount>400||bay.resource>9||(!bay.resource&&bay.amount))continue;
                const unsigned level=bay.amount==400?3:bay.amount>=300?2:bay.amount>=200?1:0;
                const size_t id=bay.amount?general.imageIndex[0x5d]+(bay.resource-1)*4+level:general.imageIndex[0x57];
                if(!id||id>general.sprites.size())continue;
                const auto& s=general.sprites[id-1];
                if(s.type!=30||s.width!=78||s.height<40)continue;
                display().overlays.push_back({"DATA/China_General.sg3",uint32_t(id),2,uint16_t(sx),uint16_t(sy),
                    xs[i],ys[i]+40-s.height,{sx+sy,sx,1,i},53,1,f.slot});
            }
        }
        if(pausedMs&&city&&playback_){
            // Paused presentation uses a separate time base. No admission,
            // animation-clock, figure, checkpoint or camera writes.
            for(const auto& p:visible->placed){
                const auto id=p.binding.physicalId;
                if(p.binding.tileset!=2||p.components.size()!=1||!id||id>general.sprites.size())continue;
                const auto& base=general.sprites[id-1];
                if(!base.animationSpriteCount||!p.footprint.animationInputs)continue;
                auto f=p.footprint;
                const auto found=city->buildings.find(f.slot);
                if(found==city->buildings.end()||found->second.state.building.type!=f.type)continue;
                const auto& live=found->second.state.inputs;
                if(live.alive!=1||live.laborDisabled)continue;
                f.animationInputs->workers=live.workers;
                if(originalBuildingAnimationEnabled(f,&playback_->employment)!=true)continue;
                const auto phase=playback_->chainPhases.find(f.slot);
                const auto initial=phase==playback_->chainPhases.end()?*f.animationInputs->phase:phase->second;
                const auto now=originalBuildingAnimationState(base,initial,pausedMs);
                if(!now||!(*now&127)||id+(*now&127)>general.sprites.size())continue;
                const auto frame=id+(*now&127);
                const auto offset=originalBuildingAnimationOffset(base,general.sprites[frame-1],f.size);
                if(!offset)continue;
                auto& objects=display().overlays;
                const auto match=std::find_if(objects.begin(),objects.end(),[&](const auto& o){
                    return o.mode==3&&o.sourceSlot==f.slot;
                });
                OriginalSceneOverlay overlay{"DATA/China_General.sg3",frame,2,uint16_t(p.drawX),uint16_t(p.drawY),
                    offset->first,offset->second,{p.drawX+p.drawY,p.drawX,2,f.slot},0,3,f.slot};
                if(match!=objects.end())*match=overlay;else objects.push_back(overlay);
            }
        }
        if(filtered){
            auto& pending=filtered->withheldFootprints;
            pending.erase(std::remove_if(pending.begin(),pending.end(),showRuin),pending.end());
            visible=&*filtered;
        }
    }
    if(filter!=CityBuildingFilter::All){
        if(!visible->groundRebuilt||!archives_.count(3)||
           visible->buildingOccupancy.size()!=OriginalTerrainState::cells)return {};
        const auto& ground=archives_.at(3).index;
        const size_t bare=ground.imageIndex[3],road=ground.imageIndex[30];
        if(bare<201||bare+8>ground.sprites.size()||road<201||road>ground.sprites.size()||
            bare+8-201>0x3fff||road-201>0x3fff)return {};
        auto& scene=filtered.emplace();
        scene.accepted=visible->accepted;scene.groundRebuilt=true;scene.surface=visible->surface;
        std::set<size_t> retained;
        auto covered=visible->buildingOccupancy;
        const bool lots=filter!=CityBuildingFilter::None&&filter!=CityBuildingFilter::Agriculture&&ground.sprites.size()>=573;
        if(filter!=CityBuildingFilter::None){
            const size_t base=(OriginalMapTerrain::storageSide-terrain_.activeSide)/2*229;
            for(const auto& placement:visible->placed){
                const auto& f=placement.footprint;
                const bool keep=cityReportShowsBuilding(filter,f.type);
                if(keep){scene.placed.push_back(placement);retained.insert(f.slot);}
                if(!keep&&!lots)continue;
                const unsigned w=originalFootprintWidth(f),h=originalFootprintHeight(f);
                for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x){
                    const auto cell=base+(f.y+y)*OriginalMapTerrain::storageSide+f.x+x;
                    if(cell>=covered.size())return {};
                    if(!keep&&covered[cell]){
                        const unsigned id=cityReportFloor(x,y,w,h,originalBuildingIsHouse(f.type));
                        scene.surface.image[cell]=(3u<<14)|(id-201);
                        scene.surface.draw[cell]=0x40;scene.surface.subTile[cell]=0;
                    }
                    covered[cell]=0;
                }
            }
        }
        for(const auto& object:visible->overlays)
            if(object.mode==4||retained.count(object.sourceSlot))scene.overlays.push_back(object);
        // HYPOTHESIS(population-walker-floor): use the installed ordinary
        // ground and road families for covered tiles (as in canal staging).
        // All nonoccupied cells, including ordinary roads, stay untouched.
        for(size_t cell=0;cell<covered.size();++cell)if(covered[cell]){
            // China_Overlay grey floor. Keep the underlying simulation and
            // original frame untouched when entering the goods report.
            const size_t id=lots?554:
                (terrain_.flags[cell]&0x40)?road:bare+scene.surface.randomByte[cell]%9;
            scene.surface.image[cell]=(3u<<14)|uint32_t(id-201);
            scene.surface.draw[cell]=0x40;scene.surface.subTile[cell]=0;
        }
        visible=&scene;
    }
    if(spriteCache_)spriteCache_->beginFrame();
    OriginalBuildingSceneView view;
    if(pick){
        auto tilesets=groundTilesets;tilesets.push_back({2,&archive.index,archive.companion,201});
        renderOriginalSceneOverlays(terrain_,*visible,tilesets,camera,view,view.image,spriteCache_.get(),nullptr,false,pick);
        return {};
    }
    const auto plan=camera.zoom>0.0?planOriginalMapZoom(camera):std::nullopt;
    if(camera.zoom>0.0&&!plan)return {};
    if(plan&&!plan->passthrough){
        // Fractional zoom: integer scale-1 chunks, area-resampled. The deferred
        // Metal path draws at integer scales only, so this frame stays on CPU.
        try{
            bool first=true;
            auto frame=renderOriginalMapZoomed(camera,[&](const OriginalMapCamera& chunk){
                auto part=renderOriginalBuildingScene(terrain_,*visible,archive.index,archive.companion,chunk,bit,groundTilesets,spriteCache_.get());
                auto image=std::move(part.image);
                if(first&&image.valid()){view=std::move(part);first=false;}
                return image;
            });
            if(!frame.image.valid()||frame.refusedChunks)return {};
            view.image=std::move(frame.image);view.pixelsDeferred=false;
        }catch(const std::bad_alloc&){return {};}
    }else{
        view=renderOriginalBuildingScene(terrain_,*visible,archive.index,archive.companion,plan?plan->logical:camera,bit,groundTilesets,spriteCache_.get(),capture,deferRaster);
    }
    if(movedCamera&&view.image.valid()){
        // The saved-camera hypothesis cannot follow a changed native camera.
        playback_->initial.effectViewportCenter.reset();
        playback_->combined.figures.effectViewportCenter.reset();
        playback_->chainInitial.effectViewportCenter.reset();
        playback_->chainCombined.figures.effectViewportCenter.reset();
    }
    return view;
}
bool AppMapSurface::select(const std::string& relativeMap, const OriginalMapTerrain& expected) {
    clear();
    const auto path = root_.resolve(relativeMap);
    if (path.empty() || !expected.valid()) { error_ = "MAP 来源不可用"; return false; }
    const auto map = loadOriginalMapTerrain(path);
    if (map.status != OriginalMapStatus::LoadedTerrain || map.terrain.activeSide != expected.activeSide || map.terrain.flags != expected.flags) {
        error_ = "MAP 来源已变化或活动框不一致"; return false;
    }
    return adoptState(expected,loadOriginalTerrainState(path));
}
bool AppMapSurface::select(const OriginalMapSource& source,const OriginalMapTerrain& expected){
    if(source.kind==OriginalMapSourceKind::MapFile)return select(source.relativePath,expected);
    clear();
    if(source.kind!=OriginalMapSourceKind::PakCity){error_="该来源没有已确认的存储地表工作集";return false;}
    auto selected=loadOriginalMapSource(root_,source);
    if(selected.map.status!=OriginalMapStatus::LoadedTerrain||selected.map.terrain.activeSide!=expected.activeSide||selected.map.terrain.flags!=expected.flags||!selected.surfaceState){
        error_="包内城市地表缺失、来源已变化或活动框不一致";return false;
    }
    return adoptState(expected,std::move(selected.surfaceState));
}
bool AppMapSurface::adoptState(const OriginalMapTerrain& expected,std::optional<OriginalTerrainState> state){
    if (!expected.valid() || !state || !state->valid() || state->terrain != expected.flags) {
        error_ = "MAP 存储地表与当前地形来源不一致或数据不完整"; return false;
    }
    std::set<uint32_t> required;
    for (const auto word : state->image) if (word) required.insert(word >> 14);
    for (const auto slot : required) {
        if (archives_.count(slot)) continue;
        const auto leaf = mapImageGridArchiveName(slot);
        if (!leaf) continue; // Renderer counts unavailable namespaces explicitly.
        const std::filesystem::path relative = std::filesystem::path("DATA") / leaf;
        const auto archivePath = root_.resolve(relative.generic_string());
        if (archivePath.empty()) continue;
        auto index = loadSG3(archivePath);
        if (index.version != 213 || !index.numImages || index.numImages != index.sprites.size()) continue;
        auto companion = relative; companion.replace_extension(".555");
        archives_.emplace(slot, Archive{std::move(index), root_.resolve(companion.generic_string())});
    }
    terrain_ = expected; state_ = std::move(state); return true;
}
MapImageGridResult AppMapSurface::render(const OriginalMapCamera& camera) const {
    if (!state_) return {};
    std::vector<MapImageGridTileset> tilesets;
    for (const auto& entry : archives_) tilesets.push_back({entry.first, &entry.second.index, entry.second.companion, 201});
    auto pixels = camera; pixels.outlines = false;
    if (camera.zoom <= 0.0) return renderMapImageGridViewport(terrain_, *state_, tilesets, pixels);
    // Fractional zoom: map-wide decode statistics come from the first chunk.
    MapImageGridResult out; bool first = true;
    try {
        auto frame = renderOriginalMapZoomed(pixels, [&](const OriginalMapCamera& chunk) {
            auto part = renderMapImageGridViewport(terrain_, *state_, tilesets, chunk);
            auto image = std::move(part.image);
            if (first && image.valid()) { out.stats = std::move(part.stats); first = false; }
            return image;
        });
        if (!frame.image.valid() || frame.refusedChunks) return {};
        out.image = std::move(frame.image);
    } catch (const std::bad_alloc&) { return {}; }
    return out;
}
AppSurfaceDiagnostics AppMapSurface::diagnostics(const MapImageGridStats& stats) const {
    AppSurfaceDiagnostics out;
    out.totalUnknown=stats.geometryUnsupported+stats.archiveUnavailable+stats.unresolvedIndices+stats.decodeFailures;
    out.unlocated=out.totalUnknown;
    if(!state_||!out.totalUnknown)return out;
    const auto activity=analyzeOriginalMap(terrain_);
    if(!activity.cropValid())return out;
    std::map<uint32_t,uint32_t> geometry;
    for(const auto& mismatch:stats.compositeMismatches){
        if(mismatch.recordId<201)continue;
        const std::string reason=mismatch.reason;
        if(reason=="subTile group side != record cols"||reason=="record does not declare an s*s block")
            geometry.emplace((mismatch.tileset<<14)|(mismatch.recordId-201),mismatch.cols);
    }
    size_t locatedGeometry=0,locatedArchive=0,locatedIndex=0;
    for(uint32_t y=0;y<activity.cropSide;++y)for(uint32_t x=0;x<activity.cropSide;++x){
        const size_t cell=size_t(y+activity.cropOrigin)*228+x+activity.cropOrigin;
        if(terrain_.flags[cell]&0x80000u)continue;
        const auto word=state_->image[cell];if(!word)continue;
        const auto slot=word>>14;const auto archive=archives_.find(slot);
        AppSurfaceIssue issue{x,y,word,0,uint32_t(state_->subTile[cell]&15)+1,AppSurfaceIssueKind::BlockGeometryUnsupported};
        if(archive==archives_.end()){issue.kind=AppSurfaceIssueKind::ArchiveUnavailable;++locatedArchive;}
        else if(size_t((word&0x3fffu)+201)>archive->second.index.numImages){issue.kind=AppSurfaceIssueKind::IndexUnresolved;++locatedIndex;}
        else{
            const auto found=geometry.find(word);if(found==geometry.end())continue;
            issue.recordSide=found->second;
            if(issue.recordSide){
                if(issue.groupSide==issue.recordSide)continue; // same-record accepted cells stay absent
                issue.kind=AppSurfaceIssueKind::GroupSideConflict;
            }
            ++locatedGeometry;
        }
        out.cells.push_back(issue);
    }
    // A newer/unrecognised renderer reason must not acquire guessed coordinates.
    // Decode failures and other geometry remain explicitly unlocated.
    if(locatedGeometry>stats.geometryUnsupported||locatedArchive>stats.archiveUnavailable||locatedIndex>stats.unresolvedIndices){
        out.cells.clear();return out;
    }
    out.unlocated=out.totalUnknown-out.cells.size();return out;
}
std::string describeAppSurfaceDiagnostics(const AppSurfaceDiagnostics& diagnostics,size_t maxRows){
    std::ostringstream text;
    text<<"未覆盖 "<<diagnostics.totalUnknown<<" 格；已定位 "<<diagnostics.cells.size()<<" 格；未定位 "<<diagnostics.unlocated<<" 格。";
    if(!diagnostics.totalUnknown){text<<"\n本源非零存储格无遗漏；这不是完整原版画面对照。";return text.str();}
    text<<"\n下列为0基活动格坐标；将 X/Y 输入相机可定位。分类不证明原版对象语义或屏幕锚点。";
    const size_t shown=std::min(maxRows,diagnostics.cells.size());
    for(size_t i=0;i<shown;++i){const auto& issue=diagnostics.cells[i];
        const char* label=issue.kind==AppSurfaceIssueKind::GroupSideConflict?"组边长冲突":
            issue.kind==AppSurfaceIssueKind::BlockGeometryUnsupported?"不符合当前块几何":
            issue.kind==AppSurfaceIssueKind::ArchiveUnavailable?"缺少图包":"索引未解析";
        text<<"\n活动("<<issue.x<<','<<issue.y<<") · "<<label<<" · 图包 "<<(issue.storedWord>>14)<<" / 图像 "<<((issue.storedWord&0x3fffu)+201);
        if(issue.kind==AppSurfaceIssueKind::GroupSideConflict)text<<" · 存储组边长 "<<issue.groupSide<<" / 图像块边长 "<<issue.recordSide;
    }
    if(shown<diagnostics.cells.size())text<<"\n显示前 "<<shown<<'/'<<diagnostics.cells.size()<<" 格（列表预算上限）；其余仍未覆盖。";
    if(diagnostics.unlocated)text<<"\n另有 "<<diagnostics.unlocated<<" 格未定位（含解码失败或尚不支持的几何原因）；不能把它们当作已覆盖。";
    return text.str();
}
namespace {
template<class Ptr,class Fn>
bool runAppDiplomacyAction(Ptr& playback,std::string* detail,Fn&& fn){
    if(!playback||playback->recordReplay||playback->worldRevision==UINT64_MAX)return false;
    auto& city=playback->chained?playback->chainCombined:playback->combined;
    if(!city.buildingContext)return false;
    const auto res=fn(*city.buildingContext);
    if(detail)*detail=res.detail;
    if(res.status!=OriginalDiplomacyActionStatus::Success)return false;
    playback->playerConstruction=true;
    ++playback->worldRevision;
    return true;
}
}
bool AppMapSurface::proposeAlliance(unsigned partner,std::string* detail){
    return runAppDiplomacyAction(playback_,detail,[&](OriginalBuildingUpdateContext& c){
        return originalPlayerProposeAlliance(c,partner);
    });
}
bool AppMapSurface::payHomage(unsigned partner,int32_t amount,std::string* detail){
    return runAppDiplomacyAction(playback_,detail,[&](OriginalBuildingUpdateContext& c){
        return originalPlayerPayHomage(c,partner,amount);
    });
}
bool AppMapSurface::demandTribute(unsigned partner,int32_t amount,std::string* detail){
    return runAppDiplomacyAction(playback_,detail,[&](OriginalBuildingUpdateContext& c){
        return originalPlayerDemandTribute(c,partner,amount);
    });
}
bool AppMapSurface::dispatchMilitaryExpedition(unsigned partner,std::string* detail){
    return runAppDiplomacyAction(playback_,detail,[&](OriginalBuildingUpdateContext& c){
        return originalPlayerDispatchMilitaryExpedition(c,partner);
    });
}
bool AppMapSurface::requestMenagerieAnimal(unsigned partner,std::string* detail){
    if(!playback_||playback_->recordReplay||playback_->worldRevision==UINT64_MAX)return false;
    auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    if(!city.buildingContext)return false;
    const auto res=originalPlayerRequestMenagerieAnimal(*city.buildingContext,partner);
    if(detail)*detail=res.detail;
    if(res.status!=OriginalDiplomacyActionStatus::Success)return false;
    if(res.updatedBuildingSlot&&city.buildingContext->buildingInputs&&
       city.buildingContext->buildingInputs->count(res.updatedBuildingSlot)&&
       city.buildings.count(res.updatedBuildingSlot)){
        city.buildings.at(res.updatedBuildingSlot).state.inputs.menagerieAnimals=
            city.buildingContext->buildingInputs->at(res.updatedBuildingSlot).menagerieAnimals;
    }
    playback_->playerConstruction=true;
    ++playback_->worldRevision;
    return true;
}
int32_t AppMapSurface::cityMilitaryStrength() const{
    if(!playback_)return 0;
    const auto& city=playback_->chained?playback_->chainCombined:playback_->combined;
    if(!city.buildingContext)return 0;
    return originalCityMilitarySummary(*city.buildingContext).totalStrength;
}
}
