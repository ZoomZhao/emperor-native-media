// SPDX-License-Identifier: MIT
#pragma once
#include "original_building_update.hpp"
#include "original_military_engine.hpp"
#include "original_player_building.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>

namespace game_lab {

enum class OriginalDiplomacyActionStatus : uint8_t {
    Success = 0,
    MissingContext,
    InvalidPartner,
    InsufficientFunds,
    InsufficientRelation,
    InsufficientMilitary,
    NoPalace,
    AlreadyInState
};

struct OriginalDiplomacyActionResult {
    OriginalDiplomacyActionStatus status = OriginalDiplomacyActionStatus::Success;
    int32_t treasuryDelta = 0;
    int32_t favorDelta = 0;
    bool victoryOrRelationChanged = false;
    std::string detail;
    size_t updatedBuildingSlot = 0;
};

inline int originalDiplomacyCurrentFaction(const OriginalBuildingUpdateContext& c) {
    if (c.statistics && c.statistics->currentFaction >= 0 && c.statistics->currentFaction < 22)
        return c.statistics->currentFaction;
    return 0;
}

// HYPOTHESIS(player-diplomacy-propose-alliance): proposes an alliance with an
// active non-player partner when relation value >= 60 and emissary fee (100)
// is affordable. State 0 is the symmetric allied state used by the
// campaign replay and cAlliedCitiesGoal. Keep the existing trade agreement.
inline OriginalDiplomacyActionResult originalPlayerProposeAlliance(
        OriginalBuildingUpdateContext& c, size_t partnerIndex, int32_t emissaryFee = 100) {
    using S = OriginalDiplomacyActionStatus;
    if (!c.trade || !c.treasury || !c.accounting || !c.accounting->buckets)
        return {S::MissingContext, 0, 0, false, "missing city context"};
    if (partnerIndex >= c.trade->partners.size())
        return {S::InvalidPartner, 0, 0, false, "partner out of range"};
    const size_t me = size_t(originalDiplomacyCurrentFaction(c));
    auto& p = c.trade->partners[partnerIndex];
    if (!p.alive || !p.enabled || (p.blocked & 4) || partnerIndex == me)
        return {S::InvalidPartner, 0, 0, false, "partner unavailable"};
    auto& rel = p.relations[me];
    if (rel.state == 0)
        return {S::AlreadyInState, 0, 0, false, "already allied"};
    if (rel.state != 1 || c.trade->partners[me].relations[partnerIndex].state != 1)
        return {S::InvalidPartner, 0, 0, false, "partner is not independent"};
    if (!originalPlayerEmissaryFunds(*c.treasury, emissaryFee))
        return {S::InsufficientFunds, 0, 0, false, "insufficient funds for emissary"};
    if (rel.value < 60)
        return {S::InsufficientRelation, 0, 0, false, "partner favor below 60"};
    if (!originalPlayerBuildingCharge(c, emissaryFee))
        return {S::MissingContext, 0, 0, false, "failed to charge emissary fee"};
    rel.state = c.trade->partners[me].relations[partnerIndex].state = 0;
    rel.value = std::min<int32_t>(100, rel.value + 10);
    return {S::Success, -emissaryFee, 10, true, "alliance established"};
}

// HYPOTHESIS(player-diplomacy-pay-homage): pays homage/tribute cash (default
// 500) to a partner city, improving favor and crediting relation tribute.
inline OriginalDiplomacyActionResult originalPlayerPayHomage(
        OriginalBuildingUpdateContext& c, size_t partnerIndex, int32_t amount = 500) {
    using S = OriginalDiplomacyActionStatus;
    if (!c.trade || !c.treasury || !c.accounting || !c.accounting->buckets || amount <= 0)
        return {S::MissingContext, 0, 0, false, "missing city context or invalid amount"};
    if (partnerIndex >= c.trade->partners.size())
        return {S::InvalidPartner, 0, 0, false, "partner out of range"};
    const size_t me = size_t(originalDiplomacyCurrentFaction(c));
    auto& p = c.trade->partners[partnerIndex];
    if (!p.alive || !p.enabled || (p.blocked & 4) || partnerIndex == me)
        return {S::InvalidPartner, 0, 0, false, "partner unavailable"};
    if (*c.treasury < amount)
        return {S::InsufficientFunds, 0, 0, false, "insufficient cash for homage"};
    if (!originalPlayerBuildingCharge(c, amount))
        return {S::MissingContext, 0, 0, false, "failed to debit homage"};
    auto& rel = p.relations[me];
    const int32_t gain = std::clamp<int32_t>(amount / 100, 3, 25);
    rel.value = std::min<int32_t>(100, rel.value + gain);
    rel.tribute = originalBuildingAdd32(rel.tribute, amount);
    return {S::Success, -amount, gain, true, "homage paid"};
}

// HYPOTHESIS(player-diplomacy-demand-tribute): demands tribute cash from a
// partner city (vassal/conquered or weak rival). Credits treasury on success
// and lowers partner favor.
inline OriginalDiplomacyActionResult originalPlayerDemandTribute(
        OriginalBuildingUpdateContext& c, size_t partnerIndex, int32_t amount = 500) {
    using S = OriginalDiplomacyActionStatus;
    if (!c.trade || !c.treasury || !c.accounting || !c.accounting->buckets || amount <= 0)
        return {S::MissingContext, 0, 0, false, "missing city context or invalid amount"};
    if (partnerIndex >= c.trade->partners.size())
        return {S::InvalidPartner, 0, 0, false, "partner out of range"};
    const size_t me = size_t(originalDiplomacyCurrentFaction(c));
    auto& p = c.trade->partners[partnerIndex];
    if (!p.alive || !p.enabled || (p.blocked & 4) || partnerIndex == me)
        return {S::InvalidPartner, 0, 0, false, "partner unavailable"};
    auto& rel = p.relations[me];
    const auto mil = originalCityMilitarySummary(c);
    const bool vassal = (p.relationship == 2 || rel.state == 2);
    if (!vassal && mil.totalStrength < 40 && rel.value < 70)
        return {S::InsufficientMilitary, 0, 0, false, "partner refused demand"};
    *c.treasury = originalBuildingAdd32(*c.treasury, amount);
    c.accounting->incomeOther = originalBuildingAdd32(c.accounting->incomeOther, amount);
    originalCityRefreshActualBudget(*c.accounting);
    const int32_t penalty = vassal ? -5 : -15;
    rel.value = std::max<int32_t>(0, rel.value + penalty);
    return {S::Success, amount, penalty, true, "tribute received"};
}

// HYPOTHESIS(player-diplomacy-military-expedition): dispatches a military
// expedition from staffed forts to conquer a partner city. If city military
// strength >= target defense threshold (default 60), marks the partner a
// vassal using the same state and war values as authored campaign vassals.
inline OriginalDiplomacyActionResult originalPlayerDispatchMilitaryExpedition(
        OriginalBuildingUpdateContext& c, size_t partnerIndex, int32_t targetDefense = 60, int32_t campaignCost = 200) {
    using S = OriginalDiplomacyActionStatus;
    if (!c.trade || !c.treasury || !c.accounting || !c.accounting->buckets)
        return {S::MissingContext, 0, 0, false, "missing city context"};
    if (partnerIndex >= c.trade->partners.size())
        return {S::InvalidPartner, 0, 0, false, "partner out of range"};
    const size_t me = size_t(originalDiplomacyCurrentFaction(c));
    auto& p = c.trade->partners[partnerIndex];
    if (!p.alive || !p.enabled || (p.blocked & 4) || partnerIndex == me)
        return {S::InvalidPartner, 0, 0, false, "partner unavailable"};
    auto& rel = p.relations[me];
    if (p.relationship == 2 || rel.state == 2)
        return {S::AlreadyInState, 0, 0, false, "partner already conquered/vassal"};
    const auto mil = originalCityMilitarySummary(c);
    if (mil.forts.empty() || mil.totalStrength < targetDefense)
        return {S::InsufficientMilitary, 0, 0, false, "insufficient military strength"};
    if (!originalPlayerEmissaryFunds(*c.treasury, campaignCost))
        return {S::InsufficientFunds, 0, 0, false, "insufficient funds for expedition"};
    if (!originalPlayerBuildingCharge(c, campaignCost))
        return {S::MissingContext, 0, 0, false, "failed to charge expedition cost"};
    rel.previousState = rel.state;
    rel.state = 2;
    rel.war = 1;
    rel.annualFlag = 0;
    p.relationship = 2; // Vassal / Conquered
    rel.value = std::max<int32_t>(0, rel.value - 30);
    return {S::Success, -campaignCost, -30, true, "partner conquered"};
}

// HYPOTHESIS(player-diplomacy-request-menagerie-animal): requests an exotic
// animal from a friendly/allied/vassal partner (favor >= 50 or ally/vassal)
// when the player has a live Administrative City (209) or Palace (110).
inline OriginalDiplomacyActionResult originalPlayerRequestMenagerieAnimal(
        OriginalBuildingUpdateContext& c, size_t partnerIndex, int32_t fee = 250) {
    using S = OriginalDiplomacyActionStatus;
    if (!c.trade || !c.buildings || !c.buildingInputs || !c.treasury || !c.accounting || !c.accounting->buckets)
        return {S::MissingContext, 0, 0, false, "missing city context"};
    if (partnerIndex >= c.trade->partners.size())
        return {S::InvalidPartner, 0, 0, false, "partner out of range"};
    const size_t me = size_t(originalDiplomacyCurrentFaction(c));
    auto& p = c.trade->partners[partnerIndex];
    if (!p.alive || !p.enabled || (p.blocked & 4) || partnerIndex == me)
        return {S::InvalidPartner, 0, 0, false, "partner unavailable"};
    auto& rel = p.relations[me];
    size_t palaceSlot = 0;
    auto isLivePalace = [&](size_t slot, bool allowAdmin) -> bool {
        if (!slot || !c.buildings->count(slot) || !c.buildingInputs->count(slot)) return false;
        const auto t = c.buildings->at(slot).type;
        if (t != 110 && (!allowAdmin || t != 209)) return false;
        const auto a = c.buildingInputs->at(slot).alive;
        return a == 1 || a == 3;
    };
    if (c.statistics && c.statistics->alternateBuilding > 0 && isLivePalace(size_t(c.statistics->alternateBuilding), false)) {
        palaceSlot = size_t(c.statistics->alternateBuilding);
    }
    if (!palaceSlot) {
        for (const auto& [slot, b] : *c.buildings) {
            if (isLivePalace(slot, false)) { palaceSlot = slot; break; }
        }
        if (palaceSlot && c.statistics && c.statistics->alternateBuilding == 0) {
            c.statistics->alternateBuilding = int32_t(palaceSlot);
        }
    }
    if (!palaceSlot) {
        for (const auto& [slot, b] : *c.buildings) {
            if (isLivePalace(slot, true)) { palaceSlot = slot; break; }
        }
    }
    if (!palaceSlot)
        return {S::NoPalace, 0, 0, false, "no live administrative city or palace for menagerie"};
    auto& palaceInput = c.buildingInputs->at(palaceSlot);
    auto animals = palaceInput.menagerieAnimals.value_or(std::array<uint8_t, 9>{});
    size_t emptySlot = animals.size();
    for (size_t k = 0; k < animals.size(); ++k) {
        if (animals[k] == 0) { emptySlot = k; break; }
    }
    if (emptySlot >= animals.size())
        return {S::AlreadyInState, 0, 0, false, "palace menagerie is already full (9/9)"};
    if (p.relationship != 1 && p.relationship != 2 && rel.state != 1 && rel.state != 2 && rel.value < 50)
        return {S::InsufficientRelation, 0, 0, false, "partner favor below 50"};
    if (!originalPlayerEmissaryFunds(*c.treasury, fee))
        return {S::InsufficientFunds, 0, 0, false, "insufficient funds"};
    if (!originalPlayerBuildingCharge(c, fee))
        return {S::MissingContext, 0, 0, false, "failed to charge fee"};
    animals[emptySlot] = uint8_t(1u + (partnerIndex % 8u));
    palaceInput.menagerieAnimals = animals;
    return {S::Success, -fee, 0, true, "menagerie animal acquired", palaceSlot};
}

} // namespace game_lab
