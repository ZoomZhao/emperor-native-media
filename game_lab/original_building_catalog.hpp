// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace game_lab {

inline constexpr std::array<std::pair<int,int>,4> originalShoreOutward{{{0,-1},{1,0},{0,1},{-1,0}}};
// 5DD940's view-zero offsets, inverted to locate the landing from the yard.
inline constexpr std::array<std::pair<int,int>,4> originalQuayLanding{{{1,-2},{4,1},{1,4},{-2,1}}};
inline constexpr std::array<std::pair<int,int>,4> originalShoreJetty{{{0,-1},{2,0},{1,2},{-1,1}}};

enum class OriginalBuildingSiteKind : uint8_t {
    DrySquare = 0,
    ShoreWater,       // Fishing Quay (31), Trading Quay (56), Irrigation Pump (203), Ferry (210)
    ClayFertility,    // Clay Pit (35)
    RockOre,          // Stoneworks (36), Salt Mine (37), Bronze Smelter (39), Iron Smelter (40), Steel Furnace (41)
    RoadCell,         // Roadblock (126), City Gate (130), Residential Gate (104-106, 232)
    WallOrDry,        // City Wall (129), Residential Wall (89-91, 231), Tower (131)
    WaterBridge,      // Bridge (123)
    IrrigationChannel,// Irrigation Ditch (202)
    MarketSquare,     // Common Market (59), Grand Market (60)
    MarketStall,      // Stalls 64..70
    AdminComplex,     // Admin City (209), Palace (110)
    Monument          // 76..84, 92, 93, 253..268
};

enum class OriginalBuildingUICategory : uint8_t {
    Infrastructure = 0,
    Housing,
    Agriculture,
    Industry,
    Commerce,
    SafetyWater,
    Health, // legacy port category; no original ministry tab
    Government,
    Entertainment,
    Religion,
    Military,
    Aesthetics,
    Monuments
};

// Exact DATA1024 0x823598 + type*24 descriptor plus resource/site metadata.
struct OriginalBuildingCatalogRow {
    uint16_t type = 0;
    uint8_t side = 1;
    uint16_t imageGroup = 0;
    int8_t employmentCategory = -1; // DATA1024 0x823598+16: 0=Agri,1=Ind,2=Comm,3=Safety,4=Gov,5=Ent,6=Rel,7=Mil,8=Mon,9=Wall,-1=None
    uint8_t inputResource = 0;
    uint8_t outputResource = 0;
    OriginalBuildingSiteKind siteKind = OriginalBuildingSiteKind::DrySquare;
    OriginalBuildingUICategory uiCategory = OriginalBuildingUICategory::Infrastructure;
    const char* nameEn = "";
    const char* nameZh = "";
};

struct OriginalMarketStallDescriptor {
    uint8_t resource, category;
    uint16_t image, walkingGroup, speech;
    // 541030 reads descriptor +14/+24/+28 for the stocked counter.
    uint16_t displayGroup;
    int16_t displayX,displayY;
};
// 5416C0 searches seven 0x40-byte rows beginning at 8572E8 by type.
inline constexpr std::optional<OriginalMarketStallDescriptor> originalMarketStallDescriptor(unsigned type){
    constexpr OriginalMarketStallDescriptor rows[]={
        {23,4,0x41e,0x4c0d,268,0x41f,36,-30}, {25,2,0x41a,0x4c47,267,0x41b,16,-36},
        {28,0,0x414,0x4c24,258,0x415,62,-34}, {19,1,0x416,0x4c19,266,0x417,73,-42},
        {22,5,0x420,0x4c45,259,0x421,6,-27}, {24,3,0x41c,0x4c2e,259,0x41d,28,-31},
        {13,6,0x418,0x4c43,259,0x419,5,-29},
    };
    if(type<64||type>70)return std::nullopt;
    return rows[type-64];
}
inline constexpr bool originalMarketGoodsStall(unsigned type){return type>=64&&type<=70&&type!=66;}
inline constexpr bool originalMarketStallType(unsigned type){return type==62||(type>=64&&type<=70);}
inline constexpr bool originalOrchardShed(unsigned type){return type>=237&&type<=239;}
inline constexpr bool originalOrchardField(unsigned type){return type>=26&&type<=28;}
inline constexpr bool originalCropHold(unsigned type){return type==192||type==193||originalOrchardShed(type);}
inline constexpr unsigned originalOrchardResource(unsigned type){
    constexpr unsigned resources[]={13,14,12}; // 4C18C0; 4C3440 pairs field and shed.
    return resources[type-(type>=237?237:26)];
}
inline constexpr bool originalDynastyAesthetic(unsigned type){
    return type==111||type==113||(type>=116&&type<=121&&type!=119);
}
inline constexpr bool originalDynastyWorkshop(unsigned type){return type==42||type==45||type==46||type==49;}
inline constexpr bool originalDynastyOre(unsigned type){return type==37||type==39||type==41;}
inline constexpr unsigned originalOreTerrain(unsigned type){return type==39||type==48?0x100002u:0x200002u;}
inline constexpr bool originalDynastyMine(unsigned type){return type==39||type==41||type==48;}
inline constexpr bool originalDynastyExtra(unsigned type){
    return originalDynastyOre(type)||originalDynastyWorkshop(type)||originalDynastyAesthetic(type)||
        type==48||type==75||type==213||type==26||type==27||type==237||type==238||type==64||type==70;
}
inline constexpr unsigned originalDynastyWorkshopInput(unsigned type){
    return type==41?10:type==42?11:type==45?19:type==46?17:type==49?27:0;
}
inline const std::vector<OriginalBuildingCatalogRow>& originalBuildingCatalogRows() {
    static const std::vector<OriginalBuildingCatalogRow> kRows = {
        // Infrastructure
        {22,  1, 0x061e, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Infrastructure, "Road",                 "道路"},
        {126, 1, 0x0492, -1, 0,  0,  OriginalBuildingSiteKind::RoadCell,          OriginalBuildingUICategory::Infrastructure, "Roadblock",            "路障"},
        // Retain catalog order; both crossing tools belong to Government (manual p. 68).
        {123, 1, 0x0491,  4, 0,  0,  OriginalBuildingSiteKind::WaterBridge,       OriginalBuildingUICategory::Government,     "Bridge",               "桥梁"},
        {210, 2, 0x048c, -1, 0,  0,  OriginalBuildingSiteKind::ShoreWater,        OriginalBuildingUICategory::Government,     "Ferry",                "渡口"},
        {202, 1, 0x0435, -1, 0,  0,  OriginalBuildingSiteKind::IrrigationChannel, OriginalBuildingUICategory::Agriculture,     "Irrigation Ditch",     "灌溉渠"},
        {203, 2, 0x0439,  0, 0,  0,  OriginalBuildingSiteKind::ShoreWater,        OriginalBuildingUICategory::Agriculture,     "Irrigation Pump",      "水泵"},
        // Housing
        {2,   2, 0x047a, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Housing,        "Ordinary House",       "平民住宅"},
        {11,  4, 0x0479, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Housing,        "Elite House",          "贵族住宅"},
        // Agriculture & Husbandry
        {193, 3, 0x043a,  0, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Farmhouse",            "农舍"},
        {192, 2, 0x04ad,  0, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Hemp Farm",            "麻农舍"},
        {194, 1, 0x0431,  0, 0,  19, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Hemp Field",           "麻田"},
        {195, 1, 0x042e,  0, 0,  7,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Wheat Field",          "小麦田"},
        {196, 1, 0x042c,  0, 0,  5,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Millet Field",         "小米田"},
        {197, 1, 0x042d,  0, 0,  6,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Rice Paddy",           "稻田"},
        {198, 1, 0x042f,  0, 0,  3,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Cabbage Field",        "白菜田"},
        {199, 1, 0x0430,  0, 0,  1,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Soybean Field",        "大豆田"},
        {26,  1, 0x0432,  0, 0,  13, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Tea Bush",             "茶树"},
        {27,  1, 0x0434,  0, 0,  14, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Lacquer Tree",         "漆树"},
        {28,  1, 0x0433,  0, 0,  12, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Mulberry Tree",        "桑树"},
        {237, 2, 0x043b,  0, 13, 13, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Tea Curing Shed",      "制茶棚"},
        {238, 2, 0x043d,  0, 14, 14, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Lacquer Refinery",     "采漆棚"},
        {239, 2, 0x043c,  0, 12, 12, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Silkworm Shed",        "养蚕棚"},
        {31,  2, 0x0438,  0, 0,  2,  OriginalBuildingSiteKind::ShoreWater,        OriginalBuildingUICategory::Agriculture,    "Fishing Quay",         "渔码头"},
        {33,  2, 0x0437,  0, 0,  3,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Agriculture,    "Hunter's Tent",        "猎人帐篷"},
        // Industry & Guilds
        {35,  2, 0x0448,  1, 0,  18, OriginalBuildingSiteKind::ClayFertility,     OriginalBuildingUICategory::Industry,       "Clay Pit",             "采泥坑"},
        {36,  2, 0x043f,  1, 0,  20, OriginalBuildingSiteKind::RockOre,           OriginalBuildingUICategory::Industry,       "Stoneworks",           "采石场"},
        {37,  3, 0x044b,  1, 0,  8,  OriginalBuildingSiteKind::RockOre,           OriginalBuildingUICategory::Industry,       "Salt Mine",            "盐矿"},
        {38,  2, 0x043e,  1, 0,  17, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Logging Shed",         "伐木场"},
        {39,  3, 0x0442,  1, 0,  11, OriginalBuildingSiteKind::RockOre,           OriginalBuildingUICategory::Industry,       "Bronze Smelter",       "炼铜厂"},
        {40,  3, 0x0443,  1, 0,  13, OriginalBuildingSiteKind::RockOre,           OriginalBuildingUICategory::Industry,       "Iron Smelter",         "炼铁厂"},
        {41,  3, 0x0444,  1, 10, 16, OriginalBuildingSiteKind::RockOre,           OriginalBuildingUICategory::Industry,       "Steel Furnace",        "炼钢炉"},
        {42,  2, 0x0447,  1, 11, 23, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Bronzeware Maker",     "青铜器作坊"},
        {43,  2, 0x0449,  1, 18, 25, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Kiln",                 "窑炉"},
        {44,  2, 0x0445,  1, 14, 22, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Lacquerware Maker",    "漆器作坊"},
        {45,  2, 0x044a,  1, 19, 27, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Paper Maker",          "造纸坊"},
        {46,  2, 0x04ae,  1, 17, 26, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Jade Carver's Studio", "玉器作坊"},
        {47,  2, 0x0446,  1, 12, 24, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Weaver",               "织丝坊"},
        {48,  3, 0x0440,  4, 0,  29,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Mint",                 "铸币厂"},
        {49,  3, 0x0441,  4, 27, 29,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Money Printer",        "印钞厂"},
        {52,  2, 0x04b1,  8, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Carpenters' Guild",    "木匠行会"},
        {233, 4, 0x04b4,  8, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Laborers' Camp",       "劳工营"},
        {235, 2, 0x04b2,  8, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Masons' Guild",        "石匠行会"},
        {236, 2, 0x04b3,  8, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Industry,       "Ceramists' Guild",     "陶匠行会"},
        // Commerce
        {53,  5, 0x0423,  2, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Commerce,       "Mill",                 "磨坊"},
        {54,  3, 0x0424,  2, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Commerce,       "Warehouse",            "仓库"},
        {56,  4, 0x042b,  2, 0,  0,  OriginalBuildingSiteKind::ShoreWater,        OriginalBuildingUICategory::Commerce,       "Trading Quay",         "贸易码头"},
        {58,  4, 0x0425,  2, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Commerce,       "Trading Station",      "贸易站"},
        {59,  1, 0x0000, -1, 0,  0,  OriginalBuildingSiteKind::MarketSquare,      OriginalBuildingUICategory::Commerce,       "Common Market",        "普通市场"},
        {60,  1, 0x0000, -1, 0,  0,  OriginalBuildingSiteKind::MarketSquare,      OriginalBuildingUICategory::Commerce,       "Grand Market",         "大市场"},
        {64,  2, 0x041e,  2, 23, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Bronzeware Shop",      "青铜摊位"},
        {65,  2, 0x041a,  2, 25, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Ceramics Shop",        "陶瓷摊位"},
        {66,  2, 0x0414,  2, 28, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Food Shop",            "食品摊位"},
        {67,  2, 0x0416,  2, 19, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Hemp Shop",            "麻布摊位"},
        {68,  2, 0x0420,  2, 22, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Lacquerware Shop",     "漆器摊位"},
        {69,  2, 0x041c,  2, 24, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Silk Shop",            "丝绸摊位"},
        {70,  2, 0x0418,  2, 13, 0,  OriginalBuildingSiteKind::MarketStall,       OriginalBuildingUICategory::Commerce,       "Tea Shop",             "茶叶摊位"},
        // Safety & Water
        {72,  2, 0x0482,  3, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::SafetyWater,    "Well",                 "水井"},
        {124, 2, 0x0486,  3, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::SafetyWater,    "Inspector's Tower",    "巡检塔"},
        {127, 2, 0x0488,  3, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::SafetyWater,    "Watchtower",           "瞭望塔"},
        // Health
        {207, 2, 0x0484,  3, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::SafetyWater,    "Herbalist's Stall",    "草药摊"},
        {208, 2, 0x0485,  3, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::SafetyWater,    "Acupuncturist",        "针灸诊所"},
        // Government
        {125, 2, 0x048b,  4, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Government,     "Tax Office",           "税务所"},
        {209, 4, 0x0481,  4, 0,  0,  OriginalBuildingSiteKind::AdminComplex,      OriginalBuildingUICategory::Government,     "Administrative City",  "行政城"},
        {110, 5, 0x048d,  4, 0,  0,  OriginalBuildingSiteKind::AdminComplex,      OriginalBuildingUICategory::Government,     "Palace",               "宫殿"},
        // Entertainment
        {211, 2, 0x0412,  5, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Entertainment,  "Music School",         "乐师学院"},
        {212, 3, 0x0410,  5, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Entertainment,  "Acrobat School",       "杂技学院"},
        {213, 3, 0x0411,  5, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Entertainment,  "Drama School",         "戏曲学院"},
        {75,  4, 0x0413,  5, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Entertainment,  "Theatre Pavilion",     "戏台"},
        // Religion
        {214, 2, 0x0481,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Ancestral Shrine",     "宗祠"},
        {215, 2, 0x049b,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Daoist Shrine",        "道观"},
        {216, 4, 0x04b8,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Daoist Temple",        "大道观"},
        {217, 2, 0x049c,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Buddhist Shrine",      "佛龛"},
        {218, 4, 0x049e,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Buddhist Pagoda",      "佛塔"},
        {219, 3, 0x049f,  6, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Religion,       "Confucian Academy",    "儒学院"},
        // Military & Defenses
        {220, 2, 0x04bd,  7, 28, 0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Crossbow Fort",        "弩兵营"},
        {221, 2, 0x04bd,  7, 28, 0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Infantry Fort",        "步兵营"},
        {223, 2, 0x04bd,  7, 28, 0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Catapult Fort",        "投石车营"},
        {224, 2, 0x04bd,  7, 28, 0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Cavalry Fort",         "骑兵营"},
        {225, 2, 0x04bd,  7, 28, 0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Chariot Fort",         "战车营"},
        {226, 2, 0x044d,  7, 10, 28, OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Military,       "Weaponsmith",          "兵器作坊"},
        {129, 1, 0x0451, -1, 0,  0,  OriginalBuildingSiteKind::WallOrDry,         OriginalBuildingUICategory::Military,       "City Wall",            "城墙"},
        {130, 1, 0x04af,  9, 0,  0,  OriginalBuildingSiteKind::RoadCell,          OriginalBuildingUICategory::Military,       "City Gate",            "城门"},
        {131, 2, 0x044c,  9, 0,  0,  OriginalBuildingSiteKind::WallOrDry,         OriginalBuildingUICategory::Military,       "Tower",                "箭塔"},
        // Aesthetics & Residential Walls
        {115, 1, 0x0401, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Garden",               "花园"},
        {116, 1, 0x0402, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Decorative Sculpture", "石雕"},
        {117, 2, 0x0403, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Ornate Sculpture",     "华丽石雕"},
        {118, 1, 0x0404, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Flowering Tree",       "花树"},
        {119, 2, 0x0405, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Wayside Pavilion",     "凉亭"},
        {120, 3, 0x0406, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Pond",                 "池塘"},
        {121, 4, 0x0407, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "T'ai Chi Park",        "太极公园"},
        {122, 5, 0x0409, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Private Garden",       "私家园林"},
        {111, 2, 0x0408, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Grand Way",            "大道"},
        {113, 3, 0x0408, -1, 0,  0,  OriginalBuildingSiteKind::DrySquare,         OriginalBuildingUICategory::Aesthetics,     "Imperial Way",         "御道"},
        {231, 1, 0x0451, -1, 0,  0,  OriginalBuildingSiteKind::WallOrDry,         OriginalBuildingUICategory::Aesthetics,     "Residential Wall",     "围墙"},
        {232, 1, 0x04b5, -1, 0,  0,  OriginalBuildingSiteKind::RoadCell,          OriginalBuildingUICategory::Aesthetics,     "Residential Gate",     "宅门"},
        // Monuments
        {76,  1, 0x0471,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Tumulus",              "土丘陵墓"},
        {77,  1, 0x0472,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Grand Tumulus",        "大陵墓"},
        {78,  1, 0x0473,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Great Temple",         "大庙宇"},
        {79,  1, 0x0474,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Splendid Temple",      "宏伟庙宇"},
        {80,  1, 0x0475,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Temple Complex",       "庙宇建筑群"},
        {81,  1, 0x0476,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Grand Temple Complex", "大型庙宇群"},
        {82,  1, 0x0477,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Large Palace",         "大宫殿"},
        {83,  1, 0x0478,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Grand Canal",          "大运河"},
        {84,  1, 0x0471,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Underground Vault",    "地下宝库"},
        {92,  1, 0x0474,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Clock Tower",          "钟楼"},
        {93,  1, 0x0475,  8, 0,  0,  OriginalBuildingSiteKind::Monument,          OriginalBuildingUICategory::Monuments,      "Grand Pagoda",         "大佛塔"},
    };
    return kRows;
}

inline std::optional<OriginalBuildingCatalogRow> originalBuildingCatalogFind(uint16_t type) {
    for (const auto& row : originalBuildingCatalogRows()) {
        if (row.type == type) return row;
    }
    return std::nullopt;
}

} // namespace game_lab
