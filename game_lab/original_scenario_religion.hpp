// SPDX-License-Identifier: MIT
#pragma once
#include "asset_bytes.hpp"
#include <algorithm>
#include <array>
#include <optional>

namespace game_lab {
struct OriginalCampaignReligionFlags {std::array<uint8_t,4> worship{};std::array<uint8_t,12> deity{};};
// Scenario6 ends in the nested version1 record read by 52D1B5 -> 52C480.
inline std::optional<OriginalCampaignReligionFlags> originalScenarioReligionFlags(const uint8_t* scenario,size_t size){
    if(size!=1479||detail::u16(scenario)!=6||detail::u16(scenario+1461)!=1)return std::nullopt;
    OriginalCampaignReligionFlags flags;std::copy_n(scenario+1463,4,flags.worship.begin());
    std::copy_n(scenario+1467,12,flags.deity.begin());
    if(std::any_of(flags.worship.begin(),flags.worship.end(),[](uint8_t v){return v>1;})||
       std::any_of(flags.deity.begin(),flags.deity.end(),[](uint8_t v){return v>1;}))return std::nullopt;
    return flags;
}
inline std::optional<OriginalCampaignReligionFlags> originalCampaignReligionFlags(const std::vector<uint8_t>& scenario){
    return originalScenarioReligionFlags(scenario.data(),scenario.size());
}
} // namespace game_lab
