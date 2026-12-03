// SPDX-License-Identifier: MIT
#include "original_monument_catalog.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace game_lab;
static void need(bool b, const char* msg) { if (!b) throw std::runtime_error(msg); }

int main() {
    // Synthetic parse check
    const std::string sample =
        "; test monument\n"
        "{ -2, -2, SB_CLOCK_TOWER, 0, NORTH, 0, }\n"
        "{ -3, -3, SB_CLOCK_TOWER_WALL, 0, NW, 0, }\n"
        "< 0, 0, 0, 0, 1, 0, 1, >\n"
        "< 1, 0, 1, 0, 1, 0, 1, >\n";
    auto parsed = originalMonumentParseSubsText(92, "Clock Tower", "Mon_Clock_Tower_subs.txt", sample);
    need(parsed && parsed->parts.size() == 2 && parsed->stages.size() == 2 && parsed->maxStage == 1,
         "synthetic monument parse failed");
    need(parsed->minX == -3 && parsed->maxX == 1 && parsed->minY == -3 && parsed->maxY == 1,
         "synthetic monument bounds failed");

    size_t loadedReal = 0;
    const char* root = std::getenv("EMPEROR_GAMEDATA_ROOT");
    if (root && *root) {
        const auto modelDir = std::filesystem::path(root) / "Model";
        auto catalog = originalMonumentCatalogLoadAll(modelDir);
        loadedReal = catalog.size();
        need(loadedReal == 27, "expected all 27 monument types to load from GameData/Model");
        need(catalog.at(82).parts.size() == 153, "Large Palace should have 153 parts");
        need(catalog.at(83).parts.size() == 33, "Grand Canal should have 33 parts");
        need(catalog.at(92).parts.size() == 25, "Clock Tower should have 25 parts");
        need(catalog.at(93).parts.size() == 49, "Grand Pagoda should have 49 parts");
        need(catalog.at(84).parts.size() == 340, "Underground Vault should have 340 parts");
        for (const auto& [type, entry] : catalog) {
            need(!entry.parts.empty() && !entry.stages.empty(), "every monument must have parts and stages");
        }
    }
    std::cout << "{\"passed\":true,\"synthetic_checks\":2,\"real_monuments_loaded\":" << loadedReal << "}\n";
    return 0;
}
