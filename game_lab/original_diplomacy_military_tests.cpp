// SPDX-License-Identifier: MIT
#include "original_diplomacy_actions.hpp"
#include "original_campaign_trade.hpp"
#include <iostream>
#include <stdexcept>

using namespace game_lab;
static void need(bool b, const char* msg) { if (!b) throw std::runtime_error(msg); }

int main() {
    OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks, true);
    c.treasury = 2000;
    c.accounting.emplace();
    c.accounting->buckets.emplace();
    c.statistics.emplace();
    c.statistics->currentFaction = 0;
    c.buildings.emplace();
    c.buildingInputs.emplace();
    c.employmentModel.emplace();
    c.employmentModel->emplace(221, 10);
    c.employmentModel->emplace(220, 10);
    c.trade.emplace();
    auto& p1 = c.trade->partners[1];
    p1.alive = 1; p1.enabled = 1; p1.relationship = 0; p1.relations[0].value = 55;
    p1.relations[0].state = c.trade->partners[0].relations[1].state = 1;
    auto& p2 = c.trade->partners[2];
    p2.alive = 1; p2.enabled = 1; p2.relationship = 0; p2.relations[0].value = 40;

    // 1. Alliance refused below favor 60
    auto r = originalPlayerProposeAlliance(c, 1);
    need(r.status == OriginalDiplomacyActionStatus::InsufficientRelation, "alliance should require favor >= 60");
    // 2. Pay homage raises favor and deducts cash
    r = originalPlayerPayHomage(c, 1, 500);
    need(r.status == OriginalDiplomacyActionStatus::Success && *c.treasury == 1500 && p1.relations[0].value == 60,
         "homage should deduct 500 and raise favor by 5");
    // 3. Alliance succeeds at favor 60
    r = originalPlayerProposeAlliance(c, 1);
    need(r.status == OriginalDiplomacyActionStatus::Success && p1.relationship == 0 && p1.relations[0].state == 0 &&
         c.trade->partners[0].relations[1].state == 0 && *c.treasury == 1400,
         "alliance sets both relation states and retains the trade agreement");
    // 4. Military expedition fails with no forts
    r = originalPlayerDispatchMilitaryExpedition(c, 2);
    need(r.status == OriginalDiplomacyActionStatus::InsufficientMilitary, "expedition needs forts");
    // 5. Add staffed Infantry Fort (221) + Crossbow Fort (220) + Weaponsmith (226)
    OriginalBuildingFootprint f1; f1.slot = 10; f1.type = 221; f1.size = 2;
    OriginalBuildingUpdateInputs i1; i1.identity = 10; i1.alive = 3; i1.workers = 10;
    c.buildings->emplace(10, f1); c.buildingInputs->emplace(10, i1);
    OriginalBuildingFootprint f2; f2.slot = 11; f2.type = 220; f2.size = 2;
    OriginalBuildingUpdateInputs i2; i2.identity = 11; i2.alive = 3; i2.workers = 10;
    c.buildings->emplace(11, f2); c.buildingInputs->emplace(11, i2);
    OriginalBuildingFootprint ws; ws.slot = 12; ws.type = 226; ws.size = 2;
    OriginalBuildingUpdateInputs wsi; wsi.identity = 12; wsi.alive = 3; wsi.workers = 8;
    c.buildings->emplace(12, ws); c.buildingInputs->emplace(12, wsi);
    const auto mil = originalCityMilitarySummary(c);
    need(mil.forts.size() == 2 && mil.weaponsmithCount == 1 && mil.totalStrength == 134,
         "military summary strength mismatch");
    // 6. Expedition succeeds and conquers partner 2
    r = originalPlayerDispatchMilitaryExpedition(c, 2);
    need(r.status == OriginalDiplomacyActionStatus::Success && p2.relationship == 2 && p2.relations[0].state == 2 &&
         p2.relations[0].war == 1 && p2.relations[0].annualFlag == 0 && *c.treasury == 1200,
         "expedition should conquer partner 2");
    // 7. Demand tribute from conquered vassal succeeds
    r = originalPlayerDemandTribute(c, 2, 500);
    need(r.status == OriginalDiplomacyActionStatus::Success && *c.treasury == 1700,
         "demand tribute from vassal should credit 500");
    // 8. Menagerie request needs palace
    r = originalPlayerRequestMenagerieAnimal(c, 1);
    need(r.status == OriginalDiplomacyActionStatus::NoPalace, "menagerie should require palace");
    OriginalBuildingFootprint pal; pal.slot = 20; pal.type = 110; pal.size = 4;
    OriginalBuildingUpdateInputs pali; pali.identity = 20; pali.alive = 3;
    c.buildings->emplace(20, pal); c.buildingInputs->emplace(20, pali);
    r = originalPlayerRequestMenagerieAnimal(c, 1);
    need(r.status == OriginalDiplomacyActionStatus::Success && *c.treasury == 1450 && r.updatedBuildingSlot == 20,
         "menagerie animal request should succeed with live palace");
    need(c.buildingInputs->at(20).menagerieAnimals.has_value() &&
         c.buildingInputs->at(20).menagerieAnimals->at(0) != 0 &&
         c.buildingInputs->at(20).menagerieAnimals->at(1) == 0,
         "menagerie animal request must populate first empty menagerieAnimals slot");
    // Verify DATA1024 cMenagerieGoal evaluator counts the acquired animal
    OriginalScenarioGoal mGoal{OriginalScenarioGoal::Menagerie, 0, 1, 0};
    const auto mEval = originalBuildingCampaignGoalCurrent(c, mGoal);
    need(mEval && *mEval == 1, "cMenagerieGoal progress should read 1 after acquiring animal");
    // 9. Bribe cost scaling
    need(originalMilitaryBribeCost(50, 0) == 250 && originalMilitaryBribeCost(50, 2) == 500 &&
         originalMilitaryBribeCost(50, 4) == 1000, "bribe cost difficulty scaling");

    // Authored PAK-shaped record: one empirical date observation must not
    // loosen the generic length-derived rule or legacy checkpoint projection.
    OriginalCampaignMission mission;mission.faction=0;
    mission.empirePayload.resize(232*0x144+0x90+4+0x2260+4);
    mission.empirePayload[0]=0x18;mission.empirePayload[1]=0x08;
    auto* route=mission.empirePayload.data()+4+0x2260+0x144;
    route[0]=5;route[0x134]=82;route[0x13c]=13;route[0x140]=1;route[0x141]=2;route[0x142]=1;
    const OriginalCampaignIdentity xia{"Campaigns/1 Xia Dynasty - Tutorials.pak",3};
    const OriginalCampaignIdentity earlier{xia.relativePath,2};
    const OriginalCampaignIdentity unrelated{"Campaigns/Other.pak",3};
    const auto days=[&](bool legacy,const OriginalCampaignIdentity* identity){
        return originalCampaignShortDiplomacyRoutes(mission,legacy,identity).value().at(13);
    };
    need(days(false,nullptr)==0,"generic policy still withholds this longer path");
    need(days(false,&xia)==3,"observed Xia IV Hemudu land record admits a three-month window");
    need(days(true,&xia)==0,"legacy policy is unchanged");
    need(days(false,&earlier)==0&&days(false,&unrelated)==0,"other missions and packages do not inherit the observation");
    route[0x134]=83;
    need(days(false,&xia)==0,"modified long route does not inherit the observation");
    route[0x134]=82;route[0x140]=2;
    need(days(false,&xia)==0,"water route does not inherit the land observation");

    std::cout << "{\"passed\":true,\"diplomacy_military_checks\":15}\n";
    return 0;
}
