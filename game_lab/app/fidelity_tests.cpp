// SPDX-License-Identifier: MIT
// Fidelity check for the normal App Play path. Finds two original saves of the
// same city where the later one can only be the earlier one after a forward run,
// derives the update distance from the saved scheduler, runs AppCityPlayback
// (experiment off, the same load hypotheses as play) for that many updates, and
// compares the aggregates the public playback view exposes.
//
// Automatic discovery scores only unchanged terrain/building pairs. Explicit
// pairs are compared even when edits or recorded events make attribution
// uncertain; only aggregate counts are printed. A pair blocked before its
// target calendar is never scored. Exit 0 with SKIP when the data root is unset.
#include "city_playback.hpp"
#include "../original_building_update.hpp"
#include "../original_evidence_fields.hpp"
#include "../asset_bytes.hpp"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <cstdio>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>

namespace {
// The input log contains JSON-like event objects; distinguish dialog mode 5
// from later UI modes such as 53.
bool isDialogMode(const std::string& line) {
    const auto key=line.find("\"mode\":");
    if(key==std::string::npos)return false;
    const auto value=line.find_first_not_of(" \t",key+7);
    if(value==std::string::npos||line[value]!='5')return false;
    const auto end=line.find_first_not_of(" \t",value+1);
    return end!=std::string::npos&&(line[end]==','||line[end]=='}');
}

struct UiChoice { unsigned update=0,mode=0; std::string label; };
std::optional<UiChoice> parseUiChoice(const std::string& line) {
    UiChoice out;char label[64]={};int end=0;
    if(std::sscanf(line.c_str(),"UI_CHOICE update=%u mode=%u choice=%63s%n",&out.update,&out.mode,label,&end)!=3||
       size_t(end)!=line.size()||!out.update||out.update>1000000)return std::nullopt;
    out.label=label;return out;
}

struct SaveView {
    std::string name;
    game_lab::OriginalSaveResult save;
    std::vector<uint8_t> payload;
    game_lab::EvidenceClock clock;
    bool clockOk = false;
    int32_t population = 0, treasury = 0, year = 0;
    bool cityOk = false,buildingInputsOk = false;
    std::optional<game_lab::OriginalBuildingUpdateContext::Accounting> accounting;
    std::optional<game_lab::OriginalBuildingUpdateContext::Labor> labor;
    std::optional<game_lab::OriginalBuildingCityEmployment> employment;
    std::optional<int32_t> scenarioMonths;
    std::map<size_t, uint16_t> liveSlots; // slot -> type, alive 1 or 3
    size_t terrainDiffersFrom(const SaveView& later) const {
        size_t n = 0;
        for (size_t i = 0; i < save.terrain.flags.size(); ++i)
            if (save.terrain.flags[i] != later.save.terrain.flags[i]) ++n;
        return n;
    }
    bool sameMap(const SaveView& other) const {
        const auto& a = save.layers; const auto& b = other.save.layers;
        return save.terrain.activeSide == other.save.terrain.activeSide &&
            a.mapperRandom == b.mapperRandom && a.mapperFertile == b.mapperFertile && a.mapperStone == b.mapperStone;
    }
};

// Updates separating two clocks, or empty when the clocks are not exactly one
// forward run. The ported scheduler executes one phase per update and wraps at
// 50; the phase-50 tail is the only cycle and month-part increment. The
// documented valid month part is 0..15, so a month is 16 parts. That wrap is
// the service the port refuses, so a distance that crosses it is derived, not
// observed.
std::optional<unsigned> forwardDistance(const game_lab::EvidenceClock& early, const game_lab::EvidenceClock& late) {
    if (!early.rangesValid() || !late.rangesValid()) return std::nullopt;
    const unsigned tails = late.cycle - early.cycle;
    if(tails>20000)return std::nullopt;
    const unsigned wrapped = early.monthPart + tails;
    if ((early.month + wrapped / 16) % 12 != late.month || wrapped % 16 != late.monthPart) return std::nullopt;
    if (!tails) return late.phase >= early.phase ? std::optional<unsigned>(late.phase - early.phase) : std::nullopt;
    // First tail executes phase 50: (51 - phase) updates from here. Each later
    // tail is another 51, and the tail leaves phase 0, so the target phase
    // remains.
    const uint64_t updates = uint64_t(51 - early.phase) + uint64_t(tails - 1) * 51 + late.phase;
    if (updates > std::numeric_limits<unsigned>::max()) return std::nullopt;
    return unsigned(updates);
}

std::vector<SaveView> inventory(const game_lab::ResourceRoot& root) {
    using namespace game_lab;
    std::vector<SaveView> out;
    const auto catalog = enumerateOriginalMapSources(root);
    if (!catalog.complete) throw std::runtime_error("source catalog incomplete");
    for (const auto& source : catalog.sources) {
        if (source.kind != OriginalMapSourceKind::SaveFile) continue;
        SaveView view; view.name = source.relativePath;
        view.save = loadOriginalSave(root.resolve(source.relativePath));
        if (view.save.status != OriginalSaveStatus::LoadedSnapshot) { out.push_back(std::move(view)); continue; }
        std::vector<uint8_t> raw;
        if (!detail::readFile(root.resolve(source.relativePath), 8u * 1024u * 1024u, raw)) continue;
        view.payload = decodeOriginalMapContainer(raw).payload;
        if (auto clock = evidenceSavedClock(view.payload, view.save.terrainOffset, view.save.sizeOffset)) {
            view.clock = *clock; view.clockOk = true;
        }
        OriginalBuildingUpdateContext city(OriginalBuildingUpdateScope::AdmittedTicks, true);
        if (originalBuildingSavedCityContext(view.payload, view.save.sizeOffset, city) && city.populationTotal && city.treasury && city.elapsedYears) {
            view.cityOk = true; view.population = *city.populationTotal; view.treasury = *city.treasury; view.year = *city.elapsedYears;
            view.accounting=city.accounting;view.labor=city.labor;view.employment=city.cityEmployment;view.scenarioMonths=city.scenarioMonths;
        }
        if (auto inputs = originalBuildingUpdateInputs(view.payload, view.save.buildings)){
            view.buildingInputsOk=true;
            for (const auto& [slot, input] : *inputs)
                if (input.alive == 1 || input.alive == 3) view.liveSlots.emplace(slot, view.save.buildings.slotTypes[slot]);}
        out.push_back(std::move(view));
    }
    return out;
}

// A slot that is live earlier and gone later was removed. A type change of a
// slot that survives can be the simulation evolving a house, so it is not
// treated as the player's action.
size_t removedBuildings(const SaveView& early, const SaveView& late) {
    size_t removed = 0;
    for (const auto& [slot, type] : early.liveSlots) if (!late.liveSlots.count(slot)) ++removed;
    return removed;
}

SaveView explicitSave(const game_lab::ResourceRoot& root,const std::string& name){
    using namespace game_lab;
    SaveView view;view.name=name;const auto path=root.resolve(name);
    if(path.empty())throw std::runtime_error("pair source is not under the data root");
    view.save=loadOriginalSave(path);
    if(view.save.status!=OriginalSaveStatus::LoadedSnapshot)throw std::runtime_error("pair save did not load");
    std::vector<uint8_t> raw;if(!detail::readFile(path,8u*1024u*1024u,raw))throw std::runtime_error("pair save unreadable");
    view.payload=decodeOriginalMapContainer(raw).payload;
    if(auto clock=evidenceSavedClock(view.payload,view.save.terrainOffset,view.save.sizeOffset)){view.clock=*clock;view.clockOk=true;}
    OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
    if(originalBuildingSavedCityContext(view.payload,view.save.sizeOffset,c)&&c.populationTotal&&c.treasury&&c.elapsedYears){
        view.cityOk=true;view.population=*c.populationTotal;view.treasury=*c.treasury;view.year=*c.elapsedYears;
        view.accounting=c.accounting;view.labor=c.labor;view.employment=c.cityEmployment;view.scenarioMonths=c.scenarioMonths;}
    if(auto inputs=originalBuildingUpdateInputs(view.payload,view.save.buildings)){view.buildingInputsOk=true;
        for(const auto& [slot,input]:*inputs)if(input.alive==1||input.alive==3)view.liveSlots.emplace(slot,view.save.buildings.slotTypes[slot]);}
    return view;
}

struct Agreement {size_t equal=0,total=0;};
std::optional<int> randomAdvanceDifference(uint32_t first,uint32_t second,uint32_t targetFirst,uint32_t targetSecond){
    const auto next=[](uint32_t value){for(unsigned n=0;n<31;++n)value=(value>>1)|((((value>>4)^value)&1u)<<30);return value;};
    uint32_t a=first,b=second,c=targetFirst,d=targetSecond;
    for(int n=0;n<=100000;++n){if(a==targetFirst&&b==targetSecond)return n;if(c==first&&d==second)return -n;
        a=next(a);b=next(b);c=next(c);d=next(d);}return std::nullopt;
}
template<class A,class B> void compare(std::map<std::string,Agreement>& groups,const char* group,const A& a,const B& b){
    auto& row=groups[group];++row.total;if(a==b)++row.equal;
}
template<class T> void compareOptional(std::map<std::string,Agreement>& groups,const char* group,
    const std::optional<T>& a,const std::optional<T>& b){
    if(a&&b)compare(groups,group,*a,*b);else if(bool(a)!=bool(b))compare(groups,group,bool(a),bool(b));
}
void compareCommitted(const game_lab::OriginalCombinedState& city,const SaveView& late,std::map<std::string,Agreement>& groups){
    using namespace game_lab;
    const auto& c=*city.buildingContext;
    compare(groups,"calendar",city.phase,late.clock.phase);
    if(c.cycle)compare(groups,"calendar",*c.cycle,late.clock.cycle);
    if(c.monthPart)compare(groups,"calendar",*c.monthPart,late.clock.monthPart);
    if(c.month)compare(groups,"calendar",*c.month,late.clock.month);
    if(late.cityOk){if(c.treasury)compare(groups,"treasury",*c.treasury,late.treasury);
        if(c.elapsedYears)compare(groups,"year",*c.elapsedYears,late.year);
        if(city.figures.services&&city.figures.services->population)compare(groups,"population",city.figures.services->population->total,late.population);}
    if(c.scenarioMonths&&late.scenarioMonths)compare(groups,"calendar",*c.scenarioMonths,*late.scenarioMonths);
    if(city.figures.terrain.size()==late.save.terrain.flags.size())
        for(size_t n=0;n<city.figures.terrain.size();++n)compare(groups,"terrain",city.figures.terrain[n],late.save.terrain.flags[n]);
    if(city.figures.services&&late.save.terrainOffset<=late.payload.size()&&
       original_save19::randomSecond+4<=late.payload.size()-late.save.terrainOffset){const auto* p=late.payload.data()+late.save.terrainOffset;
        compare(groups,"random",city.figures.services->randomFirst,detail::u32(p+original_save19::randomFirst));
        compare(groups,"random",city.figures.services->randomSecond,detail::u32(p+original_save19::randomSecond));}
    if(c.accounting&&late.accounting){const auto& x=*c.accounting;const auto& y=*late.accounting;
#define ACCOUNT_FIELD(field) compare(groups,"accounting",x.field,y.field)
        ACCOUNT_FIELD(taxRate);ACCOUNT_FIELD(taxReceived);ACCOUNT_FIELD(taxOther);ACCOUNT_FIELD(wages);ACCOUNT_FIELD(wagesPaid);
        ACCOUNT_FIELD(incomeOther);ACCOUNT_FIELD(expensesOther);ACCOUNT_FIELD(treasuryStart);ACCOUNT_FIELD(incomeReceived);
        ACCOUNT_FIELD(expensesPaid);ACCOUNT_FIELD(festivalCount);
#undef ACCOUNT_FIELD
        compareOptional(groups,"accounting",x.tributeIncomeComponent,y.tributeIncomeComponent);
        if(x.buckets&&y.buckets){const auto& a=*x.buckets;const auto& b=*y.buckets;
#define ANNUAL_FIELD(field) compare(groups,"annual_finance",a.field,b.field)
            ANNUAL_FIELD(priorTax);ANNUAL_FIELD(priorWages);ANNUAL_FIELD(priorExports);ANNUAL_FIELD(priorImports);
            ANNUAL_FIELD(priorExpense10514);ANNUAL_FIELD(priorExpense11400);ANNUAL_FIELD(priorExpense11161);ANNUAL_FIELD(priorExpense10534);
            ANNUAL_FIELD(priorIncome11440);ANNUAL_FIELD(priorIncome11061);ANNUAL_FIELD(priorTribute);ANNUAL_FIELD(priorMisc11121);
#undef ANNUAL_FIELD
        }}
    {OriginalBuildingUpdateContext saved(OriginalBuildingUpdateScope::AdmittedTicks,true);
        if(originalBuildingSavedCityContext(late.payload,late.save.sizeOffset,saved)){
            if(c.cycleTail&&saved.cycleTail)compare(groups,"monthly_arrivals",c.cycleTail->previousMonthArrivals,saved.cycleTail->previousMonthArrivals);
            for(size_t n=0;n<c.previousYearProduction.size();++n)compare(groups,"annual_production",c.previousYearProduction[n],saved.previousYearProduction[n]);
            if(late.save.layers.figures&&originalBuildingSavedEmpireStates(late.payload,late.save.layers.figures->end,&saved)&&c.trade&&saved.trade)
                for(size_t p=0;p<c.trade->partners.size();++p)for(size_t n=1;n<=28;++n)
                    compare(groups,"annual_quotas",c.trade->partners[p].quotaUsed[n],saved.trade->partners[p].quotaUsed[n]);}}
    if(c.labor&&late.labor){const auto& x=*c.labor;const auto& y=*late.labor;
#define LABOR_FIELD(field) do {compare(groups,"labor",x.field,y.field);compare(groups,"labor_detail." #field,x.field,y.field);} while(false)
        compare(groups,"sentiment",x.sentiment,y.sentiment);
        compareOptional(groups,"sentiment",x.previousSentiment,y.previousSentiment);
        compareOptional(groups,"sentiment",x.sentimentReached350,y.sentimentReached350);
        LABOR_FIELD(health);LABOR_FIELD(migration);LABOR_FIELD(incoming);LABOR_FIELD(outgoing);
        LABOR_FIELD(inRemainder);LABOR_FIELD(outRemainder);LABOR_FIELD(inDelay);LABOR_FIELD(outDelay);LABOR_FIELD(arrivals);
        LABOR_FIELD(departures);LABOR_FIELD(unplaced);LABOR_FIELD(yearArrivals);LABOR_FIELD(statisticsPending);LABOR_FIELD(populationSum);
        LABOR_FIELD(sampleCount);LABOR_FIELD(averagePopulation);LABOR_FIELD(growthCursor);LABOR_FIELD(deathCursor);
        LABOR_FIELD(lastPopulationDelta);LABOR_FIELD(excessDepartureTotal);
#undef LABOR_FIELD
    }
    if(c.cityEmployment&&late.employment){const auto& x=*c.cityEmployment;const auto& y=*late.employment;
        compare(groups,"employment",x.available,y.available);compare(groups,"employment",x.employed,y.employed);
        compare(groups,"employment",x.unemployed,y.unemployed);compare(groups,"employment",x.unemploymentPercent,y.unemploymentPercent);
        compare(groups,"employment",x.shortage,y.shortage);
        for(size_t n=0;n<x.rows.size();++n){const auto& a=x.rows[n];const auto& b=y.rows[n];
            compare(groups,"employment",a.demand,b.demand);compare(groups,"employment",a.allocated,b.allocated);
            compare(groups,"employment",a.preferred,b.preferred);compare(groups,"employment",a.preferredAllocated,b.preferredAllocated);
            compare(groups,"employment",a.priority,b.priority);}}
    if(c.formations){const auto saved=originalBuildingSavedFormations(late.payload,late.save.terrainOffset);
        if(saved)for(size_t n=0;n<c.formations->size();++n){const auto& x=c.formations->at(n);const auto& y=saved->at(n);
            compare(groups,"formation_identity",bool(x.alive),bool(y.alive));if(!x.alive||!y.alive)continue;
            compare(groups,"formation_state",x.count,y.count);compare(groups,"formation_detail.count",x.count,y.count);
            compare(groups,"formation_state",x.limit,y.limit);compare(groups,"formation_detail.limit",x.limit,y.limit);
            compare(groups,"formation_state",x.kind,y.kind);compare(groups,"formation_detail.kind",x.kind,y.kind);
            compare(groups,"formation_state",x.spawnTimer,y.spawnTimer);compare(groups,"formation_detail.spawnTimer",x.spawnTimer,y.spawnTimer);
            for(size_t k=0;k<x.members.size();++k){compare(groups,"formation_state",x.members[k],y.members[k]);compare(groups,"formation_detail.members",x.members[k],y.members[k]);}}}
    const auto inputs=originalBuildingUpdateInputs(late.payload,late.save.buildings);
    if(inputs){std::set<size_t> slots;for(const auto& e:*inputs)if(e.second.alive==1||e.second.alive==3)slots.insert(e.first);
        for(const auto& e:city.buildings)if(e.second.state.inputs.alive==1||e.second.state.inputs.alive==3)slots.insert(e.first);
        for(size_t slot:slots){const auto a=city.buildings.find(slot);const auto b=inputs->find(slot);
            const bool presentA=a!=city.buildings.end()&&(a->second.state.inputs.alive==1||a->second.state.inputs.alive==3);
            const bool presentB=b!=inputs->end()&&(b->second.alive==1||b->second.alive==3);
            compare(groups,"building_identity",presentA,presentB);if(!presentA||!presentB)continue;
            const auto& x=a->second.state.inputs;const auto& y=b->second;
            compare(groups,"building_identity",a->second.state.building.type,late.save.buildings.slotTypes[slot]);
            if(a->second.state.building.type!=late.save.buildings.slotTypes[slot])continue;
#define BUILDING_FIELD(field) compare(groups,"building_common",x.field,y.field)
            BUILDING_FIELD(alive);BUILDING_FIELD(output);BUILDING_FIELD(byte52);BUILDING_FIELD(upgrade);BUILDING_FIELD(identity);
            BUILDING_FIELD(model);BUILDING_FIELD(residents);BUILDING_FIELD(free);BUILDING_FIELD(distance);BUILDING_FIELD(roadX);BUILDING_FIELD(roadY);
            BUILDING_FIELD(migrant);BUILDING_FIELD(workers);BUILDING_FIELD(available);BUILDING_FIELD(random);BUILDING_FIELD(network);BUILDING_FIELD(laborCountdown);
            BUILDING_FIELD(operational);BUILDING_FIELD(parent);BUILDING_FIELD(suppression);BUILDING_FIELD(laborDisabled);BUILDING_FIELD(enabled);
            BUILDING_FIELD(employmentCategory);BUILDING_FIELD(houseWater);BUILDING_FIELD(houseService);BUILDING_FIELD(spawnCounter);BUILDING_FIELD(spawnAux);
            BUILDING_FIELD(roadFailure);BUILDING_FIELD(primaryFigure);BUILDING_FIELD(word30);BUILDING_FIELD(word34);BUILDING_FIELD(stock);BUILDING_FIELD(faction);
            BUILDING_FIELD(direction);BUILDING_FIELD(houseInUse);BUILDING_FIELD(desirability);BUILDING_FIELD(desirabilityBonus);BUILDING_FIELD(fireRisk);
            BUILDING_FIELD(damageRisk);BUILDING_FIELD(burning);BUILDING_FIELD(word92);BUILDING_FIELD(fireproof);BUILDING_FIELD(fireDirection);
            BUILDING_FIELD(fireSuppressed);BUILDING_FIELD(watchRisk);
#undef BUILDING_FIELD
            compareOptional(groups,"building_common",x.modelDesirability,y.modelDesirability);
            compareOptional(groups,"building_common",x.modelUpgrade,y.modelUpgrade);
            compareOptional(groups,"building_common",x.modelDesirabilityBonus,y.modelDesirabilityBonus);
            compareOptional(groups,"building_common",x.parentSlot,y.parentSlot);
            compareOptional(groups,"building_common",x.stallResourceIndex,y.stallResourceIndex);
            compareOptional(groups,"building_common",x.supplierStatus,y.supplierStatus);
            compareOptional(groups,"building_common",x.nextPart,y.nextPart);
            if(x.cropWorkers&&y.cropWorkers)for(size_t n=0;n<2;++n)compare(groups,"crop_industry",x.cropWorkers->at(n),y.cropWorkers->at(n));
            else if(bool(x.cropWorkers)!=bool(y.cropWorkers))compare(groups,"crop_industry",bool(x.cropWorkers),bool(y.cropWorkers));
            if(x.cropBays&&y.cropBays)for(size_t n=0;n<x.cropBays->size();++n){const auto& p=x.cropBays->at(n);const auto& q=y.cropBays->at(n);
                compare(groups,"crop_storage",p.resource,q.resource);compare(groups,"crop_storage",p.amount,q.amount);compare(groups,"crop_storage",p.capacity,q.capacity);}
            else if(bool(x.cropBays)!=bool(y.cropBays))compare(groups,"crop_storage",bool(x.cropBays),bool(y.cropBays));
            if(x.house&&y.house){const auto goodsA=originalHouseGoodsFromPayload(*x.house),goodsB=originalHouseGoodsFromPayload(*y.house);
                if(goodsA&&goodsB)for(size_t n=0;n<goodsA->size();++n)compare(groups,"house_goods",goodsA->at(n),goodsB->at(n));
                compare(groups,"house_goods",x.house->at(53-4),y.house->at(53-4));
                for(unsigned wire:{13u,14u,15u,16u,41u,42u,43u,44u,45u,49u,50u,51u,54u,55u,56u})
                    compare(groups,"house_services",x.house->at(wire-4),y.house->at(wire-4));
                compare(groups,"house_services",x.house->at(55),y.house->at(55));}
            if(a->second.state.building.type>=194&&a->second.state.building.type<=199&&x.industry&&y.industry){compare(groups,"crop_industry",originalBuildingCropFlags(x),originalBuildingCropFlags(y));
                compare(groups,"crop_industry",originalBuildingCropProgress(x),originalBuildingCropProgress(y));}
            if(a->second.state.building.type==40){
                compare(groups,"ironworks_industry",bool(x.hookIndustry),bool(y.hookIndustry));
                if(x.hookIndustry&&y.hookIndustry)for(size_t n=0;n<x.hookIndustry->size();++n)
                    compare(groups,"ironworks_industry",x.hookIndustry->at(n),y.hookIndustry->at(n));}
        }}
    if(late.save.layers.figures&&late.save.layers.figures->status==OriginalFigureStatus::Complete&&late.save.layers.figures->slots.size()==2000){
        for(size_t slot=1;slot<2000;++slot){const auto found=city.figures.figures.find(slot);if(found==city.figures.figures.end())continue;
            const auto& x=found->second;const auto& y=late.save.layers.figures->slots[slot];
            compare(groups,"figure_identity",bool(x.alive),bool(y.alive));if(!x.alive||!y.alive)continue;
            compare(groups,"figure_identity",x.type,y.type);compare(groups,"figure_identity",x.runtimeClass,y.runtimeClass);
            if(x.type!=y.type||x.runtimeClass!=y.runtimeClass)continue;
            compare(groups,"figure_images",x.image,y.image);compare(groups,"figure_images",x.secondaryImage,y.secondaryImage);
            const auto figureType="figure_type."+std::to_string(x.type);
            for(const auto& pair:std::array<std::pair<int32_t,int32_t>,5>{{{x.x,y.x},{x.y,y.y},{x.action,y.action},{x.direction,y.direction},{x.progress,y.progress}}})
                compare(groups,figureType.c_str(),pair.first,pair.second);
#define FIGURE_FIELD(field) do {compare(groups,"figure_state",x.field,y.field);compare(groups,"figure_detail." #field,x.field,y.field);} while(false)
            FIGURE_FIELD(alive);FIGURE_FIELD(cell);FIGURE_FIELD(x);FIGURE_FIELD(y);FIGURE_FIELD(subX);FIGURE_FIELD(subY);FIGURE_FIELD(next);
            FIGURE_FIELD(action);FIGURE_FIELD(progress);FIGURE_FIELD(direction);FIGURE_FIELD(previousDirection);FIGURE_FIELD(frame);
            FIGURE_FIELD(subtype);FIGURE_FIELD(resource);FIGURE_FIELD(counter);FIGURE_FIELD(owner);FIGURE_FIELD(amount);FIGURE_FIELD(target);
            FIGURE_FIELD(leaderLink);FIGURE_FIELD(follower);FIGURE_FIELD(formation);FIGURE_FIELD(damage);FIGURE_FIELD(route);
            FIGURE_FIELD(routeCursor);FIGURE_FIELD(routeLength);FIGURE_FIELD(destinationX);FIGURE_FIELD(destinationY);FIGURE_FIELD(destinationCell);
            FIGURE_FIELD(age);FIGURE_FIELD(home);FIGURE_FIELD(delivery);FIGURE_FIELD(linkedBuilding);
            FIGURE_FIELD(extraX);FIGURE_FIELD(extraY);FIGURE_FIELD(freeMovement);FIGURE_FIELD(height);FIGURE_FIELD(hidden);FIGURE_FIELD(drawClass);
            FIGURE_FIELD(state85);FIGURE_FIELD(raise);FIGURE_FIELD(attackDirection);FIGURE_FIELD(attackFrame);FIGURE_FIELD(cartStyle);FIGURE_FIELD(stationary);
            FIGURE_FIELD(variant);FIGURE_FIELD(faction);FIGURE_FIELD(employmentAmount);FIGURE_FIELD(watchCoverage);FIGURE_FIELD(effectKind);
            FIGURE_FIELD(effectVariant);FIGURE_FIELD(effectFlags);FIGURE_FIELD(effectX);FIGURE_FIELD(effectY);FIGURE_FIELD(effectVelocityX);
            FIGURE_FIELD(effectVelocityY);FIGURE_FIELD(effectHeight);FIGURE_FIELD(effectVelocityZ);FIGURE_FIELD(effectDraw);
            // effectFrame and progress both decode Figure7+41. Only flame
            // animation writes effectFrame; movement writes progress instead.
            if(x.type==2)FIGURE_FIELD(effectFrame);
            FIGURE_FIELD(updateOwner);FIGURE_FIELD(threat);FIGURE_FIELD(threatDistance);FIGURE_FIELD(herdTarget);FIGURE_FIELD(herdDistance);
            FIGURE_FIELD(idleCounter);FIGURE_FIELD(movementMode);FIGURE_FIELD(attackerCount);FIGURE_FIELD(routePhase);FIGURE_FIELD(speed);
            FIGURE_FIELD(priorProgress);FIGURE_FIELD(reciprocalTarget);FIGURE_FIELD(priorX);FIGURE_FIELD(priorY);FIGURE_FIELD(priorCell);
            FIGURE_FIELD(homeX);FIGURE_FIELD(homeY);FIGURE_FIELD(flags120);FIGURE_FIELD(water);FIGURE_FIELD(roamLimit);FIGURE_FIELD(roamSteps);
            FIGURE_FIELD(roamState);FIGURE_FIELD(roamTurns);FIGURE_FIELD(roamTurn);FIGURE_FIELD(roamCountdown);FIGURE_FIELD(searchCounter);
            FIGURE_FIELD(roamOriginX);FIGURE_FIELD(roamOriginY);FIGURE_FIELD(freeTargetX);FIGURE_FIELD(freeTargetY);FIGURE_FIELD(freeRemainingX);
            FIGURE_FIELD(freeRemainingY);FIGURE_FIELD(freeError);FIGURE_FIELD(freeAxis);FIGURE_FIELD(cellMovement);FIGURE_FIELD(previousAction);
            FIGURE_FIELD(allocationSerial);FIGURE_FIELD(allocationPhase);FIGURE_FIELD(allocationPhaseCopy);FIGURE_FIELD(projectile);
            FIGURE_FIELD(projectileDistance);FIGURE_FIELD(projectileStartHeight);FIGURE_FIELD(projectileTargetHeight);FIGURE_FIELD(projectileEndHeight);
            FIGURE_FIELD(projectileHits);FIGURE_FIELD(formationOrdinal);FIGURE_FIELD(formationStationary);
#undef FIGURE_FIELD
            for(size_t n=0;n<x.cooldowns.size();++n)compare(groups,"figure_state",x.cooldowns[n],y.cooldowns[n]);
            for(size_t n=0;n<x.attackers.size();++n)compare(groups,"figure_state",x.attackers[n],y.attackers[n]);
        }}
}

int selfTest(){
    using namespace game_lab;
    if(!isDialogMode("INPUT fire {\"mode\": 5, \"click\": 1}")||
       !isDialogMode("INPUT fire {\"mode\":5 }")||
       isDialogMode("INPUT fire {\"mode\": 53, \"click\": 1}")||
       isDialogMode("INPUT fire {\"mode\": 50, \"click\": 1}"))
        throw std::runtime_error("dialog mode boundary");
    const auto victory=parseUiChoice("UI_CHOICE update=4896 mode=66 choice=proceed-victory");
    if(!victory||victory->update!=4896||victory->mode!=66||victory->label!="proceed-victory"||
       parseUiChoice("UI_CHOICE update=0 mode=53 choice=start-next-city")||
       parseUiChoice("UI_CHOICE update=4896 mode=53 choice=start-next-city extra"))
        throw std::runtime_error("UI choice parsing");
    const EvidenceClock before{50,3,15,11},after{0,4,0,0};
    if(forwardDistance(before,after)!=1||forwardDistance(before,EvidenceClock{0,4,1,0}))
        throw std::runtime_error("calendar alignment across year");
    OriginalCombinedState city;city.phase=0;city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
    auto& c=*city.buildingContext;c.cycle=4;c.monthPart=0;c.month=0;c.treasury=99;c.elapsedYears=7;
    city.figures.services.emplace();city.figures.services->population.emplace();city.figures.services->population->total=12;
    SaveView late;late.clock=after;late.cityOk=true;late.treasury=98;late.year=7;late.population=12;
    std::map<std::string,Agreement> groups;compareCommitted(city,late,groups);
    if(groups["calendar"].equal!=4||groups["calendar"].total!=4||groups["treasury"].equal!=0||groups["treasury"].total!=1||
       groups["year"].equal!=1||groups["population"].equal!=1)
        throw std::runtime_error("field group agreement counts");
    city.scenarioMessages.emplace();auto& messages=*city.scenarioMessages;messages.count=1;auto& gift=messages.records[0];
    gift[2]=26;gift[4]=29;gift[12]=0x12;gift[13]=3;gift[40]=2;gift[46]=9;
    c.accounting.emplace();c.accounting->buckets.emplace();c.accounting->treasuryStart=90;
    if(originalCombinedReplayCashGift(city,0,false)||!originalCombinedReplayCashGift(city,0,true)||
       gift[48]!=5||gift[46]!=1||gift[50]!=1||*c.treasury!=99||
       !originalCombinedReplayCashGift(city,0,false)||*c.treasury!=885||c.accounting->buckets->otherIncome11061!=786||
       c.accounting->incomeOther!=786||c.accounting->income!=786||c.accounting->profit!=786||
       c.accounting->treasuryForecast!=876||gift[48]!=14||gift[50]!=0||gift[40]!=6||originalCombinedReplayCashGift(city,0,false))
        throw std::runtime_error("cash gift replay transaction");
    gift[40]=0x12;gift[48]=0;gift[50]=0;
    if(originalCombinedReplayCashGift(city,0,true))throw std::runtime_error("unsupported gift relation branch");
    std::cout<<"fidelity self-test passed\n";return 0;
}

int explicitPairs(const game_lab::ResourceRoot& root,const game_lab::AppCityPlaybackPreferences& preferences,int argc,char** argv){
    using namespace game_lab;
    struct Choice {unsigned message=0,record=0,event=0;std::string label,eventType;unsigned eventState=0;};
    int first=1;std::optional<std::array<int,4>> drawRegion;
    std::optional<std::map<unsigned,std::vector<std::pair<uint8_t,uint32_t>>>> farmerClocks;
    std::optional<std::map<unsigned,std::vector<uint32_t>>> marketClocks;
    std::optional<std::string> clockPath,choicePath;
    std::optional<unsigned> sourceUpdate;
    unsigned clockLogUpdates=0;
    while(first<argc){const std::string option=argv[first];
        if(option=="--draw-region"){
            if(first+4>=argc||drawRegion)throw std::runtime_error("draw region requires four bounds");
            drawRegion=std::array<int,4>{std::stoi(argv[first+1]),std::stoi(argv[first+2]),std::stoi(argv[first+3]),std::stoi(argv[first+4])};first+=5;
            if(drawRegion->at(0)>drawRegion->at(1)||drawRegion->at(2)>drawRegion->at(3))throw std::runtime_error("invalid draw region bounds");
        }else if(option=="--farmer-clock-log"){
            if(first+1>=argc||farmerClocks)throw std::runtime_error("one farmer clock log required");
            clockPath=argv[first+1];
            std::ifstream log(argv[first+1]);if(!log)throw std::runtime_error("cannot open farmer clock log");
            farmerClocks.emplace();std::map<unsigned,std::vector<uint32_t>> marketObservations;std::string line;unsigned last=0,lastMarket=0;bool marketComplete=false;
            while(std::getline(log,line)){unsigned update=0,address=0,value=0;
                if(line.rfind("FARM_CLOCK ",0)==0){
                    if(std::sscanf(line.c_str(),"FARM_CLOCK update=%u address=%x value=%u",&update,&address,&value)!=3||
                        !update||update<last||update>1000000||(address!=0x4c38c2&&address!=0x4c3b8c))
                        throw std::runtime_error("invalid farmer clock observation");
                    farmerClocks->operator[](update).emplace_back(address==0x4c38c2?2:1,value);last=update;
                }
                if(line=="MARKET_CLOCK_LOG complete=1"){if(marketComplete)throw std::runtime_error("duplicate market clock marker");marketComplete=true;}
                if(line.rfind("MARKET_CLOCK ",0)==0){
                    if(std::sscanf(line.c_str(),"MARKET_CLOCK update=%u address=%x value=%u",&update,&address,&value)!=3||
                        !update||update<lastMarket||update>1000000||address!=0x546a45)throw std::runtime_error("invalid market clock observation");
                    marketObservations[update].push_back(value);lastMarket=update;
                }
                const auto marker=line.find("stop=reached ");
                if(line.rfind("EXP ",0)==0&&marker!=std::string::npos)
                    std::sscanf(line.c_str()+marker,"stop=reached %u city updates",&clockLogUpdates);
            }
            if(!clockLogUpdates||last>clockLogUpdates||lastMarket>clockLogUpdates||(!marketComplete&&lastMarket))
                throw std::runtime_error("clock log is incomplete");
            if(marketComplete)marketClocks=std::move(marketObservations);first+=2;
        }else if(option=="--source-update"){
            if(first+1>=argc||sourceUpdate)throw std::runtime_error("one source update required");
            const auto text=std::string(argv[first+1]);size_t used=0;const auto value=std::stoul(text,&used);
            if(used!=text.size()||value>1000000)throw std::runtime_error("invalid source update");
            sourceUpdate=unsigned(value);first+=2;
        }else if(option=="--dialog-choice-log"){
            if(first+1>=argc||choicePath)throw std::runtime_error("one dialog choice log required");
            choicePath=argv[first+1];first+=2;
        }else break;
    }
    if(!choicePath&&clockPath)choicePath=clockPath;
    std::map<unsigned,std::vector<Choice>> choices;std::map<unsigned,std::vector<UiChoice>> uiChoices;
    std::map<unsigned,std::vector<uint32_t>> missionClocks;bool missionClockComplete=false;
    unsigned choiceLogUpdates=0;bool unlabeledDialog=false;
    if(choicePath){
        std::ifstream log(*choicePath);if(!log)throw std::runtime_error("cannot open dialog choice log");
        std::string line,eventType;unsigned event=0,state=0,last=0,lastUi=0,lastMission=0;bool firing=false,haveEvent=false;
        while(std::getline(log,line)){
            if(line=="MISSION_CLOCK_LOG complete=1"){if(missionClockComplete)throw std::runtime_error("duplicate mission clock marker");missionClockComplete=true;}
            if(line.rfind("MISSION_CLOCK ",0)==0){unsigned update=0,address=0,value=0;int end=0;
                if(std::sscanf(line.c_str(),"MISSION_CLOCK update=%u address=%x value=%u%n",&update,&address,&value,&end)!=3||
                   size_t(end)!=line.size()||!update||update<lastMission||update>1000000||address!=0x535547)throw std::runtime_error("invalid mission clock observation");
                missionClocks[update].push_back(value);lastMission=update;}
            if(line.rfind("INPUT fire ",0)==0){if(firing)throw std::runtime_error("dialog choice was not completed");
                firing=line.find("\"choice\"")!=std::string::npos;haveEvent=false;
                if(!firing&&isDialogMode(line)&&line.find("\"click\"")!=std::string::npos)unlabeledDialog=true;}
            const auto pos=line.find("OutputDebugString: Update : id ");
            if(firing&&pos!=std::string::npos){char type[64]={};unsigned id=0,s=0;
                if(std::sscanf(line.c_str()+pos,"OutputDebugString: Update : id %u type '%63[^']' state %u",&id,type,&s)==3){event=id;state=s;eventType=type;haveEvent=true;}}
            if(line.rfind("DIALOG_CHOICE ",0)==0){unsigned update=0,message=0,record=0;char label[64]={};int end=0;
                if(std::sscanf(line.c_str(),"DIALOG_CHOICE update=%u message=%u record=%u choice=%63s%n",&update,&message,&record,label,&end)!=4||
                   size_t(end)!=line.size()||!firing||!update||update<last||update>1000000)
                    throw std::runtime_error("invalid dialog choice observation");
                choices[update].push_back({message,record,event,label,haveEvent?eventType:std::string(),state});last=update;firing=false;haveEvent=false;
            }
            if(line.rfind("UI_CHOICE ",0)==0){const auto choice=parseUiChoice(line);
                if(!choice||choice->update<lastUi)throw std::runtime_error("invalid UI choice observation");
                uiChoices[choice->update].push_back(*choice);lastUi=choice->update;
            }
            const auto marker=line.find("stop=reached ");
            if(line.rfind("EXP ",0)==0&&marker!=std::string::npos)
                std::sscanf(line.c_str()+marker,"stop=reached %u city updates",&choiceLogUpdates);
        }
        if(firing||!choiceLogUpdates||last>choiceLogUpdates||lastUi>choiceLogUpdates||lastMission>choiceLogUpdates||(!missionClockComplete&&!missionClocks.empty()))throw std::runtime_error("dialog choice log is incomplete");
    }
    if((argc-first)%3||argc==first)throw std::runtime_error("pairs require --pair EARLY LATE or --event-pair EARLY LATE");
    unsigned reachedPairs=0,blockedPairs=0;
    for(int arg=first;arg<argc;arg+=3){const std::string kind=argv[arg];
        if(kind!="--pair"&&kind!="--event-pair")throw std::runtime_error("unknown pair option");
        const auto early=explicitSave(root,argv[arg+1]),late=explicitSave(root,argv[arg+2]);
        auto distance=early.clockOk&&late.clockOk?forwardDistance(early.clock,late.clock):std::nullopt;
        std::cout<<"pair "<<early.name<<" -> "<<late.name<<" event_class="<<(kind=="--event-pair"?"unmet_request_and_rating_notice":"unclassified")
                 <<" same_map="<<early.sameMap(late)<<" terrain_differences="<<early.terrainDiffersFrom(late)<<" removed_buildings=";
        if(early.buildingInputsOk&&late.buildingInputsOk)std::cout<<removedBuildings(early,late);else std::cout<<"unavailable";
        // Across cities, the caller supplies the starting position in the
        // recorded run; the horizon comes from the log, never the target SAV.
        if(!early.sameMap(late)){
            if(!sourceUpdate||!choicePath||*sourceUpdate>=choiceLogUpdates){++blockedPairs;std::cout<<" blocked=ui_transition_horizon_required\n";continue;}
            distance=choiceLogUpdates-*sourceUpdate;
        }
        if(!distance){++blockedPairs;std::cout<<" blocked=calendar_alignment\n";continue;}
        AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=1;
        AppCityPlayback playback(surface,early.save,early.payload,preferences,1,0,false,&session);
        if(!playback.prepared()){++blockedPairs;std::cout<<" blocked=not_prepared detail="<<playback.status().error<<'\n';continue;}
        // The caller supplies a region observed for every replayed update.
        if(drawRegion){std::vector<uint32_t> cells;const int side=int(early.save.terrain.activeSide),origin=(228-side)/2;
            for(int diagonal=0;diagonal<2*side-1;++diagonal)for(int x=0;x<side;++x){const int y=diagonal-x;
                if(y>=0&&y<side&&diagonal>=drawRegion->at(0)&&diagonal<=drawRegion->at(1)&&
                    x-y>=drawRegion->at(2)&&x-y<=drawRegion->at(3))cells.push_back(uint32_t((origin+y)*228+origin+x));}
            if(!surface.setCityObservedFigureDrawCells(cells))throw std::runtime_error("draw region not accepted by playback");
            std::cout<<" draw_cells="<<cells.size()<<" draw_region=observed";}
        const unsigned interval=std::max(1u,playback.status().intervalMs);
        const unsigned offset=sourceUpdate.value_or(0);
        if(farmerClocks&&clockLogUpdates<offset+*distance)throw std::runtime_error("farmer clock log does not cover pair");
        if(choicePath&&choiceLogUpdates<offset+*distance)throw std::runtime_error("dialog choice log does not cover pair");
        if(unlabeledDialog){++blockedPairs;std::cout<<" blocked=unlabeled_dialog_choice\n";continue;}
        std::string choiceRefusal;auto remainingMissionClocks=missionClocks;
        for(unsigned n=1;n<=*distance;++n){const unsigned observed=n+offset;const auto* clocks=farmerClocks?&farmerClocks->operator[](observed):nullptr;
            const auto* market=marketClocks?&marketClocks->operator[](observed):nullptr;
            std::vector<unsigned> expiring,cityStatus;std::vector<uint8_t> priorEventTypes;
            const auto* prior=surface.cityPlaybackState();
            if(prior&&prior->phase==50&&prior->buildingContext&&prior->buildingContext->monthPart&&
               *prior->buildingContext->monthPart==15&&prior->scenarioMessages){
                const auto& m=*prior->scenarioMessages;
                for(unsigned i=0;i<m.count;++i){const auto& r=m.records[i];
                    if(r[2]==22&&r[96]==20&&!(r[40]&4))cityStatus.push_back(i);
                    if(r[2]==1&&detail::i16(r.data()+46)==1&&detail::i16(r.data()+48)==1&&r[50]==1)expiring.push_back(i);}}
            if(prior&&prior->scenarioMessages){const auto& m=*prior->scenarioMessages;
                for(unsigned i=0;i<m.count;++i)priorEventTypes.push_back(m.records[i][2]);}
            const auto fireNoticesBefore=playback.fireNoticeCount();
            if(!playback.step(uint64_t(n)*interval,clocks,market))break;
            unsigned partnerNotices=0;
            if(const auto* after=surface.cityPlaybackState();after&&after->scenarioMessages)
                for(unsigned i=0;i<priorEventTypes.size()&&i<after->scenarioMessages->count;++i){const auto& r=after->scenarioMessages->records[i];
                    if(priorEventTypes[i]==40&&r[2]==22&&(detail::u32(r.data()+40)&0x124)==0x124)++partnerNotices;}
            unsigned cityStatusNotices=0;
            if(const auto* after=surface.cityPlaybackState();after&&after->scenarioMessages)
                for(unsigned i:cityStatus){const auto& r=after->scenarioMessages->records[i];
                    if(r[2]==22&&r[96]==20&&(r[40]&4))++cityStatusNotices;}
            unsigned expiryNotices=0;
            if(const auto* after=surface.cityPlaybackState();after&&after->scenarioMessages)
                for(unsigned i:expiring){const auto& r=after->scenarioMessages->records[i];
                    if(detail::i16(r.data()+46)==0&&detail::i16(r.data()+48)==5&&!r[50])++expiryNotices;}
            for(const auto& choice:choices[observed]){
                if(cityStatusNotices&&choice.label=="ok"&&choice.message==224&&choice.record==0){--cityStatusNotices;continue;}
                if(expiryNotices&&choice.label=="ok"&&choice.message==224&&choice.record==0){--expiryNotices;continue;}
                if(partnerNotices&&choice.label=="ok"&&choice.message==224&&choice.record==0){--partnerNotices;continue;}
                // HYPOTHESIS(dialog-ok-no-state-effect): the observed notices
                // only dismiss UI; verify their callbacks and event state.
                if(choice.label=="ok"&&choice.message==220){
                    if(choice.record==0&&playback.fireNoticeCount()>fireNoticesBefore)playback.acknowledgeFireNotice();
                    continue;}
                if(choice.label=="ok"&&choice.message==224)continue;
                if(choice.eventType=="GIFT"&&choice.record==0&&
                   ((choice.label=="permit-emissary"&&choice.message==224&&choice.eventState==4&&playback.replayCashGift(choice.event,true))||
                    (choice.label=="accept-cash-gift"&&choice.message==225&&choice.eventState==10&&playback.replayCashGift(choice.event,false))))continue;
                if(choice.label=="accept-cash-gift"&&choice.message==225&&choice.eventType=="TRIBUTE_TO_PLAYER"&&choice.eventState==10){
                    const auto* notices=playback.notifications();const auto id=notices?notices->pendingSlot(choice.event):std::nullopt;
                    const auto first=notices?notices->nextPending():std::nullopt;
                    const auto pending=notices?std::count_if(notices->generated().begin(),notices->generated().end(),
                        [](const auto& row){return row.state==AppCityTributeState::Pending;}):0;
                    // HYPOTHESIS(dialog-tribute-queue-index): observed UI record
                    // is the number of other pending annual gifts (1, then 0).
                    // Reject other queue shapes until the manager is traced.
                    if(id&&first&&first->slot==id->slot&&pending==int64_t(choice.record)+1&&
                       playback.respondNotification(*id,AppCityTributeDecision::Accept)==AppCityTributeResult::Applied)continue;
                }
                choiceRefusal="dialog_choice_"+choice.label+"_message_"+std::to_string(choice.message)+"_record_"+std::to_string(choice.record);break;
            }
            if(choiceRefusal.empty()&&choicePath&&cityStatusNotices)choiceRefusal="city_status_notice_choice_missing";
            if(choiceRefusal.empty()&&choicePath&&expiryNotices)choiceRefusal="request_expiry_notice_choice_missing";
            if(choiceRefusal.empty()&&choicePath&&partnerNotices)choiceRefusal="partner_notice_choice_missing";
            const auto ui=uiChoices.find(observed);
            if(choiceRefusal.empty()&&ui!=uiChoices.end())for(const auto& choice:ui->second){
                if(choice.mode==66&&choice.label=="proceed-victory"&&playback.proceedCampaignVictory())continue;
                if(choice.mode==53&&choice.label=="start-next-city"){
                    // HYPOTHESIS(default-mission-clock-admission): the
                    // default scorer uses the admitted frame's synthetic
                    // time, not the original process's elapsed GetTickCount.
                    uint32_t clock=uint32_t(uint64_t(n)*interval);
                    if(farmerClocks){const auto found=remainingMissionClocks.find(observed);
                        if(!missionClockComplete||found==remainingMissionClocks.end()||found->second.size()!=1){choiceRefusal="mission_clock_required";break;}
                        clock=found->second.front();remainingMissionClocks.erase(found);}
                    if(playback.startNextCampaignCity(clock))continue;
                    choiceRefusal=surface.cityPlaybackError().empty()?"campaign_transition_refused":surface.cityPlaybackError();break;
                }
                choiceRefusal="ui_choice_"+choice.label+"_unimplemented";break;}
            if(!choiceRefusal.empty())break;
        }
        if(choiceRefusal.empty()&&farmerClocks)for(const auto& item:remainingMissionClocks)
            if(item.first>offset&&item.first<=offset+*distance){choiceRefusal="unexpected_mission_clock";break;}
        std::cout<<" updates="<<playback.status().updates<<'/'<<*distance;
        if(playback.status().updates!=*distance||!playback.status().refusal.empty()||!choiceRefusal.empty()){
            ++blockedPairs;std::cout<<" blocked="<<(!choiceRefusal.empty()?choiceRefusal:playback.status().refusal.empty()?"not_admitted":playback.status().refusal);
            if(const auto* stopped=surface.cityPlaybackState();stopped&&stopped->buildingContext){const auto& c=*stopped->buildingContext;
                std::cout<<" phase="<<stopped->phase;if(c.monthPart)std::cout<<" part="<<*c.monthPart;}
            std::cout<<'\n';continue;}
        const auto* city=surface.cityPlaybackState();if(!city||!city->buildingContext){++blockedPairs;std::cout<<" blocked=city_state_unavailable\n";continue;}
        const auto& calendar=*city->buildingContext;
        if(city->activeGoals){std::cout<<" goal_completion="<<city->goalCompletionObserved;
            for(const auto& goal:*city->activeGoals)std::cout<<" goal="<<goal.selector<<':'<<goal.current<<'/'<<goal.target;}
        OriginalBuildingUpdateContext expectedTrade(OriginalBuildingUpdateScope::AdmittedTicks,true);
        if(calendar.trade&&late.save.layers.figures&&originalBuildingSavedCityContext(late.payload,late.save.sizeOffset,expectedTrade)&&
           originalBuildingSavedEmpireStates(late.payload,late.save.layers.figures->end,&expectedTrade)&&expectedTrade.trade){
            size_t permissionDifferences=0;
            for(size_t n=0;n<22;++n){
                const auto& actual=calendar.trade->partners[n].access;
                const auto& expected=expectedTrade.trade->partners[n].access;
                for(size_t r=0;r<36;++r){
                    permissionDifferences+=actual.buy[r]!=expected.buy[r];
                    permissionDifferences+=actual.sell[r]!=expected.sell[r];
                }
            }
            std::cout<<" resource_permission_differences="<<permissionDifferences;
            size_t differences=0,valueDifferences=0;
            for(size_t n=0;n<22;++n)for(size_t k=0;k<22;++k){
                const auto& actual=calendar.trade->partners[n].relations[k];
                const auto& expected=expectedTrade.trade->partners[n].relations[k];
                auto field=[&](const char* name,int32_t a,int32_t b){
                    if(a==b)return;
                    if(!differences)std::cout<<" first_relation_difference="<<n<<','<<k<<','<<name<<','<<a<<','<<b;
                    ++differences;
                };
                valueDifferences+=actual.value!=expected.value;
                field("value",actual.value,expected.value);field("gift",actual.gift,expected.gift);
                field("tribute",actual.tribute,expected.tribute);field("state",actual.state,expected.state);
                field("previousState",actual.previousState,expected.previousState);field("war",actual.war,expected.war);
            }
            std::cout<<" relation_differences="<<differences<<" relation_value_differences="<<valueDifferences;
        }
        if(city->scenarioMessages){const auto expected=originalBuildingSavedScenarioMessages(late.payload,late.save.sizeOffset);
            if(expected){size_t differences=city->scenarioMessages->count!=expected->count;
                for(size_t i=0;i<std::min(city->scenarioMessages->count,expected->count);++i)
                    for(size_t j=0;j<city->scenarioMessages->records[i].size();++j){
                        const auto a=city->scenarioMessages->records[i][j],b=expected->records[i][j];
                        if(a==b)continue;
                        if(!differences)std::cout<<" first_event_difference="<<i<<','<<j<<','<<unsigned(a)<<','<<unsigned(b);
                        ++differences;
                    }
                std::cout<<" event_byte_differences="<<differences;}}
        if(city->phase!=late.clock.phase||!calendar.cycle||*calendar.cycle!=late.clock.cycle||
           !calendar.monthPart||*calendar.monthPart!=late.clock.monthPart||!calendar.month||*calendar.month!=late.clock.month){
            ++blockedPairs;std::cout<<" blocked=calendar_diverged\n";continue;}
        ++reachedPairs;std::map<std::string,Agreement> groups;
        for(const char* name:{"calendar","treasury","year","population","sentiment","random","accounting","labor","employment","formation_identity","formation_state","building_identity","building_common","house_goods","house_services","crop_industry","crop_storage","figure_identity","figure_images","figure_state"})groups[name]={};
        compareCommitted(*city,late,groups);
        const auto liveSimulated=std::count_if(city->buildings.begin(),city->buildings.end(),[](const auto& e){return e.second.state.inputs.alive==1||e.second.state.inputs.alive==3;});
        std::cout<<" attribution=unresolved live_buildings="<<early.liveSlots.size()<<'/'<<late.liveSlots.size()
                 <<" simulated_live_buildings="<<liveSimulated<<" simulated_records="<<city->buildings.size()<<"\n";
        {size_t simulatedRuins=0,savedRuins=0;
            for(const auto& e:city->buildings)if(e.second.state.building.type==161&&(e.second.state.inputs.alive==1||e.second.state.inputs.alive==3))++simulatedRuins;
            for(const auto& e:late.liveSlots)if(e.second==161)++savedRuins;
            std::cout<<"  live_ruins simulated="<<simulatedRuins<<" original="<<savedRuins;
            if(calendar.disasters)std::cout<<" simulated_destructions="<<calendar.disasters->destructions;
            std::cout<<'\n';}
        if(late.save.layers.figures){std::map<unsigned,std::pair<size_t,size_t>> counts;
            for(const auto& e:city->figures.figures)if(e.second.alive==1)++counts[e.second.type].first;
            for(const auto& f:late.save.layers.figures->slots)if(f.alive==1)++counts[f.type].second;
            for(const auto& e:counts)if(e.second.first!=e.second.second)
                std::cout<<"  live_figure_type "<<e.first<<" simulated="<<e.second.first<<" original="<<e.second.second<<'\n';}
        if(city->figures.services&&late.save.terrainOffset<=late.payload.size()&&
           original_save19::randomSecond+4<=late.payload.size()-late.save.terrainOffset){const auto* p=late.payload.data()+late.save.terrainOffset;
            const auto delta=randomAdvanceDifference(city->figures.services->randomFirst,city->figures.services->randomSecond,
                detail::u32(p+original_save19::randomFirst),detail::u32(p+original_save19::randomSecond));
            std::cout<<"  random_draw_delta=";if(delta)std::cout<<*delta;else std::cout<<"outside_100000_or_different_state";std::cout<<'\n';}
        for(const auto& [name,row]:groups){if((name.rfind("figure_detail.",0)==0||name.rfind("labor_detail.",0)==0||name.rfind("formation_detail.",0)==0)&&row.equal==row.total)continue;
            std::cout<<"  "<<name<<' '<<row.equal<<'/'<<row.total<<" agree\n";}
    }
    std::cout<<"FIDELITY pairs_reached="<<reachedPairs<<" blocked="<<blockedPairs<<'\n';return 0;
}
}

int main(int argc,char** argv) {
    using namespace game_lab;
    if(argc==2&&std::string(argv[1])=="--self-test"){try{return selfTest();}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
    const char* rootPath = std::getenv("EMPEROR_GAMEDATA_ROOT");
    if (!rootPath || !*rootPath) { std::cout << "SKIP EMPEROR_GAMEDATA_ROOT unset\n"; return 0; }
    const auto root = ResourceRoot::fromAbsolute(rootPath);
    if (!root.configured()) { std::cerr << "data root not configured\n"; return 1; }
    AppCityPlaybackPreferences preferences; std::string error;
    if (!readAppCityPlaybackPreferences(root, preferences, error)) { std::cerr << error << '\n'; return 1; }
    if(argc>1){try{return explicitPairs(root,preferences,argc,argv);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}

    const auto saves = inventory(root);
    std::cout << "FIDELITY saves " << saves.size() << "\n";
    for (const auto& s : saves) {
        std::cout << "save " << s.name << " buildings=" << s.liveSlots.size()
                  << " figures=" << (s.save.layers.figures ? s.save.layers.figures->live.size() : 0) << "\n";
    }

    unsigned compared = 0, matched = 0, blocked = 0, rejected = 0;
    for (size_t i = 0; i < saves.size(); ++i) for (size_t j = 0; j < saves.size(); ++j) {
        if (i == j) continue;
        const auto& early = saves[i]; const auto& late = saves[j];
        if (!early.clockOk || !late.clockOk || !early.sameMap(late)) continue;
        const auto distance = forwardDistance(early.clock, late.clock);
        if (!distance || !*distance) continue; // not a forward run, or the same instant
        const size_t terrain = early.terrainDiffersFrom(late), removed = removedBuildings(early, late);
        std::cout << "pair " << early.name << " -> " << late.name
                  << " terrainDiff=" << terrain << " removedBuildings=" << removed
                  << " distance=" << *distance;
        if (terrain || removed) {
            ++rejected;
            std::cout << " rejected player-action:";
            if (terrain) std::cout << " terrain";
            if (removed) std::cout << " demolition";
            std::cout << "\n";
            continue;
        }
        AppMapSurface surface(root); AppCitySessionState session; session.crtRandom = 1;
        AppCityPlayback playback(surface, early.save, early.payload, preferences, 1, 0, false, &session);
        if (!playback.prepared()) { ++blocked; std::cout << " blocked not-prepared " << playback.status().error << "\n"; continue; }
        const unsigned interval = std::max(1u, playback.status().intervalMs);
        for (unsigned n = 1; n <= *distance; ++n) if (!playback.step(uint64_t(n) * interval)) break;
        const bool reached = playback.status().updates == *distance && playback.status().refusal.empty();
        std::cout << " reached=" << playback.status().updates << "/" << *distance
                  << " refusal=" << (playback.status().refusal.empty() ? "none" : playback.status().refusal);
        if (!reached) { ++blocked; std::cout << " blocked\n"; continue; }
        const auto finances = playback.tributeFinances();
        const auto calendar = playback.status().calendar;
        auto compare = [&](const std::string& field, auto got, auto want) {
            const bool same = got == want; ++compared; if (same) ++matched;
            std::cout << "  " << field << (same ? " match" : " MISMATCH") << "\n";
        };
        std::cout << "\n";
        if (finances && late.cityOk) compare("treasury", finances->treasury, late.treasury);
        if (calendar) { compare("month", calendar->first, late.clock.month); compare("monthPart", calendar->second, late.clock.monthPart); }
    }
    std::cout << "FIDELITY " << matched << "/" << compared
              << " blocked=" << blocked << " rejected=" << rejected << "\n";
    return 0;
}
