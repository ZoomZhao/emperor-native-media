// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace game_lab {

struct OriginalMonumentPartDef {
    int16_t x = 0;
    int16_t y = 0;
    std::string sbType;
    int16_t elevation = 0;
    std::string position;
    std::string entrance;
};

struct OriginalMonumentStageDef {
    int stage = 0;
    int subType = 0; // 0 = single sub-buildings, 1 = joined sub-buildings
    int phase = 0;
    int beg = 0;
    int end = 0;
    int dir = 0;
    int work = 0;
    // Rebuilt from each part's installed SB model, indexed by (ordinal-beg, phase-dir).
    std::vector<std::vector<int>> durations = {};
    std::vector<int16_t> elevations = {};
};

inline bool originalGenericMonumentConstructionType(unsigned type) {
    // The five authored wall layouts use the same sub-building virtuals.
    return type==76||type==92||type==93||(type>=253&&type<=257);
}

struct OriginalGenericMonumentRequirement {
    int worker=0, resource=0, amount=0;
};

// Sub-building virtuals +50/+54 select the figure, resource and quantity.
// HYPOTHESIS(generic-monument-tumulus-material): the elevation formula uses
// descriptor +14. Lower-part timber assumes the ordinary 577F40 placement.
inline std::optional<OriginalGenericMonumentRequirement> originalGenericMonumentRequirement(
    int kind,int phase,int elevation,bool earthenWall=false) {
    using Requirement=OriginalGenericMonumentRequirement;
    if(phase<0)return std::nullopt;
    switch(kind){
    case 6:case 7:{
        const bool lower=kind==7;
        if(elevation<(lower?3:1)||elevation>(lower?4:2))return std::nullopt;
        if(phase==0)return Requirement{10,102,0};
        if(phase==1)return lower?Requirement{10,102,0}:Requirement{10,100,100};
        if(lower&&phase==5)return Requirement{80,10,100};
        if(lower&&phase==6)return Requirement{10,100,100};
        const int offset=lower?8:3;
        if(phase<offset)return Requirement{};
        const int level=(phase-offset)/8,step=(phase-offset)%8;
        if(level==elevation-1){
            if(step==0||step==3)return Requirement{80,10,25};
            if(step==6)return Requirement{80,0,0};
        }
        if(level<elevation&&(step==1||step==4))return Requirement{10,100,100};
        if(level<elevation&&(step==2||step==5))return Requirement{10,101,0};
        return Requirement{};
    }
    case 8:return phase==0?Requirement{10,102,0}:Requirement{10,100,100};
    case 14:case 16:
        if(phase>10)return std::nullopt;
        if(kind==16&&phase==10)return earthenWall?Requirement{10,100,100}:Requirement{82,20,200};
        if(phase%3==0){
            if(!earthenWall)return Requirement{82,20,200};
            return phase==9?Requirement{80,0,0}:Requirement{80,10,200};
        }
        return Requirement{10,phase%3==1?100:101,200};
    case 15:return earthenWall?Requirement{10,100,100}:Requirement{82,20,200};
    case 17:case 23:return Requirement{};
    case 19:
        if(phase>=6)return std::nullopt;
        return phase==0?Requirement{82,20,400}:Requirement{80,phase==5?16:10,400};
    case 20:case 22:return Requirement{82,20,25};
    case 21:
        if(phase>=10)return std::nullopt;
        if(phase==9)return Requirement{81,18,25};
        return phase<8&&phase%2==0?Requirement{82,20,400}:Requirement{80,10,400};
    default:return std::nullopt;
    }
}

struct OriginalMonumentCatalogEntry {
    uint16_t buildingType = 0;
    std::string name;
    std::string subsFilename;
    std::vector<OriginalMonumentPartDef> parts;
    std::vector<OriginalMonumentStageDef> stages;
    int16_t minX = 0, maxX = 0, minY = 0, maxY = 0;
    int maxStage = 0;
};

inline std::optional<std::pair<std::string, std::string>> originalMonumentFilenameForType(uint16_t type) {
    switch (type) {
    case 76: return std::make_pair("Tumulus", "Mon_Tumulus_Subs.txt");
    case 77: return std::make_pair("Grand Tumulus", "Mon_Grand_Tumulus_subs.txt");
    case 78: return std::make_pair("Great Temple", "Mon_Great_Temple_subs.txt");
    case 79: return std::make_pair("Splendid Temple", "Mon_Splendid_Temple_Subs.txt");
    case 80: return std::make_pair("Temple Complex", "Mon_Temple_Complex_Subs.txt");
    case 81: return std::make_pair("Grand Temple Complex", "Mon_Grand_Temple_Complex_Subs.txt");
    case 82: return std::make_pair("Large Palace", "Mon_Palace_subs.txt");
    case 83: return std::make_pair("Grand Canal", "Mon_Grand_Canal_subs.txt");
    case 84: return std::make_pair("Underground Vault", "Mon_Underground_Vault_Subs.txt");
    case 92: return std::make_pair("Clock Tower", "Mon_Clock_Tower_subs.txt");
    case 93: return std::make_pair("Grand Pagoda", "Mon_Pagoda_subs.txt");
    case 253: return std::make_pair("Great Wall 01", "Mon_Great_Wall_01_subs.txt");
    case 254: return std::make_pair("Great Wall 02", "Mon_Great_Wall_02_subs.txt");
    case 255: return std::make_pair("Great Wall 03", "Mon_Great_Wall_03_subs.txt");
    case 256: return std::make_pair("Great Wall 04", "Mon_Great_Wall_04_subs.txt");
    case 257: return std::make_pair("Great Wall 05", "Mon_Great_Wall_05_subs.txt");
    case 258: return std::make_pair("Great Wall 06", "Mon_Great_Wall_06_subs.txt");
    case 259: return std::make_pair("Great Wall 07", "Mon_Great_Wall_07_subs.txt");
    case 260: return std::make_pair("Great Wall 08", "Mon_Great_Wall_08_subs.txt");
    case 261: return std::make_pair("Great Wall 09", "Mon_Great_Wall_09_subs.txt");
    case 262: return std::make_pair("Great Wall 10", "Mon_Great_Wall_10_subs.txt");
    case 263: return std::make_pair("Great Wall 11", "Mon_Great_Wall_11_subs.txt");
    case 264: return std::make_pair("Great Wall 12", "Mon_Great_Wall_12_subs.txt");
    case 265: return std::make_pair("Great Wall 13", "Mon_Great_Wall_13_subs.txt");
    case 266: return std::make_pair("Great Wall 14", "Mon_Great_Wall_14_subs.txt");
    case 267: return std::make_pair("Great Wall 15", "Mon_Great_Wall_15_subs.txt");
    case 268: return std::make_pair("Great Wall 16", "Mon_Great_Wall_16_subs.txt");
    default: return std::nullopt;
    }
}

inline std::vector<uint16_t> originalAllMonumentTypes() {
    return {76, 77, 78, 79, 80, 81, 82, 83, 84, 92, 93,
            253, 254, 255, 256, 257, 258, 259, 260, 261, 262, 263, 264, 265, 266, 267, 268};
}

// Default footprint side (tiles) for each SB_* sub-building descriptor.
// HYPOTHESIS(monument-sb-footprint-sizes): derived from Mon_*_subs.txt
// coordinate spacing and DATA1024 known descriptors (SB_CANAL=4, SB_PALACE=2,
// SB_PALACE_STEPS/SB_TEMPLE_STEPS=1, SB_GREAT_WALL=4, etc.).
inline uint8_t originalMonumentSubBuildingSize(const std::string& sbType) {
    if (sbType == "SB_CANAL" || sbType == "SB_GREAT_WALL" || sbType == "SB_EARTHEN_GREAT_WALL" ||
        sbType == "SB_GREAT_WALL_TOWER" || sbType == "SB_GREAT_WALL_ROAD") return 4;
    if (sbType == "SB_GREAT_WALL_GATE" || sbType == "SB_CLOCK_TOWER") return 3;
    if (sbType == "SB_PALACE" || sbType == "SB_PALACE_CAUSEWAY" || sbType == "SB_PALACE_COURTYARD" ||
        sbType == "SB_PAGODA" || sbType == "SB_TEMPLE_CENTER" || sbType == "SB_TEMPLE_CENTERA" ||
        sbType == "SB_TUMULUS_RAMP" || sbType == "SB_VAULT_RAMP") return 2;
    return 1;
}

inline std::string originalMonumentTrim(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

inline std::optional<OriginalMonumentCatalogEntry> originalMonumentParseSubsText(
        uint16_t buildingType, const std::string& name, const std::string& filename, const std::string& text) {
    OriginalMonumentCatalogEntry out;
    out.buildingType = buildingType;
    out.name = name;
    out.subsFilename = filename;
    bool haveBounds = false;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        const auto semi = line.find(';');
        if (semi != std::string::npos) line.resize(semi);
        const auto braceOpen = line.find('{');
        const auto braceClose = braceOpen == std::string::npos ? std::string::npos : line.find('}', braceOpen + 1);
        if (braceOpen != std::string::npos && braceClose != std::string::npos) {
            std::string body = line.substr(braceOpen + 1, braceClose - braceOpen - 1);
            std::vector<std::string> cols;
            std::stringstream ss(body);
            std::string item;
            while (std::getline(ss, item, ',')) cols.push_back(originalMonumentTrim(item));
            if (cols.size() >= 6) {
                try {
                    OriginalMonumentPartDef p;
                    p.x = int16_t(std::stoi(cols[0]));
                    p.y = int16_t(std::stoi(cols[1]));
                    p.sbType = cols[2];
                    p.elevation = int16_t(std::stoi(cols[3]));
                    p.position = cols[4];
                    p.entrance = cols[5];
                    const int16_t sz = int16_t(originalMonumentSubBuildingSize(p.sbType));
                    if (!haveBounds) {
                        out.minX = p.x; out.maxX = int16_t(p.x + sz);
                        out.minY = p.y; out.maxY = int16_t(p.y + sz);
                        haveBounds = true;
                    } else {
                        if (p.x < out.minX) out.minX = p.x;
                        if (p.x + sz > out.maxX) out.maxX = int16_t(p.x + sz);
                        if (p.y < out.minY) out.minY = p.y;
                        if (p.y + sz > out.maxY) out.maxY = int16_t(p.y + sz);
                    }
                    out.parts.push_back(std::move(p));
                } catch (...) {
                    return std::nullopt;
                }
            }
            continue;
        }
        const auto angOpen = line.find('<');
        const auto angClose = angOpen == std::string::npos ? std::string::npos : line.find('>', angOpen + 1);
        if (angOpen != std::string::npos && angClose != std::string::npos) {
            std::string body = line.substr(angOpen + 1, angClose - angOpen - 1);
            std::vector<std::string> cols;
            std::stringstream ss(body);
            std::string item;
            while (std::getline(ss, item, ',')) {
                auto t = originalMonumentTrim(item);
                if (!t.empty()) cols.push_back(std::move(t));
            }
            if (cols.size() >= 7) {
                try {
                    OriginalMonumentStageDef st;
                    st.stage = std::stoi(cols[0]);
                    st.subType = std::stoi(cols[1]);
                    st.phase = std::stoi(cols[2]);
                    st.beg = std::stoi(cols[3]);
                    st.end = std::stoi(cols[4]);
                    st.dir = std::stoi(cols[5]);
                    st.work = std::stoi(cols[6]);
                    if (st.stage > out.maxStage) out.maxStage = st.stage;
                    out.stages.push_back(st);
                } catch (...) {
                    return std::nullopt;
                }
            }
        }
    }
    if (out.parts.empty()) return std::nullopt;
    return out;
}

inline std::map<uint16_t, OriginalMonumentCatalogEntry> originalMonumentCatalogLoadAll(
        const std::filesystem::path& modelDir) {
    std::map<uint16_t, OriginalMonumentCatalogEntry> catalog;
    for (uint16_t type : originalAllMonumentTypes()) {
        const auto info = originalMonumentFilenameForType(type);
        if (!info) continue;
        const auto path = modelDir / info->second;
        std::ifstream in(path);
        if (!in) continue;
        std::ostringstream buf;
        buf << in.rdbuf();
        if (auto parsed = originalMonumentParseSubsText(type, info->first, info->second, buf.str())) {
            catalog.emplace(type, std::move(*parsed));
        }
    }
    return catalog;
}

} // namespace game_lab
