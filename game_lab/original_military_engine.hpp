// SPDX-License-Identifier: MIT
#pragma once
#include "original_building_update.hpp"
#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace game_lab {

// Constants from GameData/Model/Military.txt.
struct OriginalMilitaryConfig {
    int32_t rangeDragon = 30;
    int32_t rangeTiger = 15;
    int32_t rangeTurtle = 5;
    int32_t moraleLow = 20;
    int32_t moraleVeryLow = 10;
    int32_t moraleNotAtFort = -1;
    int32_t moraleAtFort = 3;
    int32_t prodInfantry = 20;
    int32_t prodCrossbow = 16;
    int32_t prodCavalry = 9;
    int32_t prodChariots = 4;
    int32_t prodCatapults = 4;
    std::array<int32_t, 5> bribeFactor{{5, 7, 10, 14, 20}}; // Very Easy .. Very Hard
};

struct OriginalFortSummary {
    size_t slot = 0;
    uint16_t type = 0; // 220=Crossbow, 221=Infantry, 223=Catapult, 224=Cavalry, 225=Chariot
    int32_t workers = 0;
    int32_t troopStrength = 0;
};

struct OriginalCityMilitarySummary {
    std::vector<OriginalFortSummary> forts;
    uint32_t weaponsmithCount = 0;
    uint32_t towerCount = 0;
    uint32_t wallTileCount = 0;
    int32_t totalStrength = 0;
};

inline bool originalMilitaryIsFortType(uint16_t type) {
    return type == 220 || type == 221 || type == 223 || type == 224 || type == 225;
}

// HYPOTHESIS(military-fort-strength-model): derives company strength from
// Military.txt troop production sizes, live fort staffing, weaponsmiths and
// towers. Full DATA1024 per-soldier formation combat (58..68) remains open.
inline int32_t originalMilitaryFortBasePower(uint16_t type, const OriginalMilitaryConfig& cfg = {}) {
    switch (type) {
    case 220: return cfg.prodCrossbow * 4;  // Crossbow Fort
    case 221: return cfg.prodInfantry * 3;  // Infantry Fort
    case 223: return cfg.prodCatapults * 20;// Catapult Fort
    case 224: return cfg.prodCavalry * 9;   // Cavalry Fort
    case 225: return cfg.prodChariots * 18; // Chariot Fort
    default: return 0;
    }
}

inline OriginalCityMilitarySummary originalCityMilitarySummary(
        const OriginalBuildingUpdateContext& c, const OriginalMilitaryConfig& cfg = {}) {
    OriginalCityMilitarySummary out;
    if (!c.buildings || !c.buildingInputs) return out;
    for (const auto& [slot, b] : *c.buildings) {
        const auto it = c.buildingInputs->find(slot);
        if (it == c.buildingInputs->end()) continue;
        const auto& inp = it->second;
        if (inp.alive != 1 && inp.alive != 3) continue;
        if (b.type == 226 && inp.workers > 0) {
            ++out.weaponsmithCount;
            continue;
        }
        if (b.type == 131 && inp.workers > 0) {
            ++out.towerCount;
            out.totalStrength += 15;
            continue;
        }
        if (b.type == 129) {
            ++out.wallTileCount;
            continue;
        }
        if (originalMilitaryIsFortType(b.type)) {
            const int32_t maxWorkers = (c.employmentModel && c.employmentModel->count(b.type))
                ? std::max<int32_t>(1, c.employmentModel->at(b.type))
                : 10;
            const int32_t base = originalMilitaryFortBasePower(b.type, cfg);
            const int32_t scaled = (base * std::clamp<int32_t>(inp.workers, 0, maxWorkers)) / maxWorkers;
            out.forts.push_back({slot, b.type, inp.workers, scaled});
            out.totalStrength += scaled;
        }
    }
    if (out.weaponsmithCount > 0 && !out.forts.empty()) {
        out.totalStrength += int32_t(std::min<uint32_t>(out.weaponsmithCount, 4u)) * 10;
    }
    return out;
}

inline int32_t originalMilitaryBribeCost(int32_t enemyStrength, int difficulty, const OriginalMilitaryConfig& cfg = {}) {
    const int d = std::clamp(difficulty, 0, 4);
    return std::max<int32_t>(100, enemyStrength * cfg.bribeFactor[size_t(d)]);
}

} // namespace game_lab
