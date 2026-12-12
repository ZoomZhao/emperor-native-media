// SPDX-License-Identifier: MIT
#pragma once
#import <Foundation/Foundation.h>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace game_lab {

// China_Interface, China_Interface_New_parts.BMP, group 210: all twelve
// 32×24 heads are original SG3 resources; order here follows animal identity,
// not storage order. Qin's archived 260 BCE ox matches #1372 at x406/y14
// on all 369 opaque RGB5 pixels.
inline constexpr unsigned originalCityZodiacFaces[]={
    1364,1372,1370,1363,1365,1373,1374,1368,1367,1369,1371,1366
};
inline NSString* originalCityAnimalName(size_t index){
    static NSString* const names[]={@"鼠",@"牛",@"虎",@"兔",@"龙",@"蛇",@"马",@"羊",@"猴",@"鸡",@"狗",@"猪"};
    return index<12?names[index]:@"";
}
inline NSString* originalCityElementName(size_t index){
    static NSString* const names[]={@"木",@"火",@"土",@"金",@"水"};
    return index<5?names[index]:@"";
}
struct OriginalCityHudYear {
    int64_t displayYear=0;
    size_t animal=0,element=0;
    bool bce=false;
};
inline OriginalCityHudYear originalCityHudYear(int32_t elapsedYears){
    // This is the existing simulation-to-display conversion, not a new
    // dating rule. The reference confirms 260 BCE→金牛 only.
    const int64_t elapsed=elapsedYears, astronomical=elapsed+1;
    const auto cycle=((astronomical-4)%60+60)%60;
    return {elapsed<0?-elapsed:astronomical,size_t(cycle%12),size_t((cycle/2)%5),elapsed<0};
}
inline NSString* originalCityHudCalendar(std::optional<uint32_t> month,
        std::optional<OriginalCityHudYear> year){
    // The archived Chinese BCE screen shows month, year, era, not "公元前…
    // 年" plus inline zodiac. Keep the known CE year notation rather than
    // inferring an unobserved AD suffix. Month zero is the stored December.
    NSString* monthText=month?[NSString stringWithFormat:@"%u月",*month?*month:12u]:@"—";
    if(!year)return [NSString stringWithFormat:@"日期 %@",monthText];
    if(year->bce)return [NSString stringWithFormat:@"%@  %lld  公元前",monthText,(long long)year->displayYear];
    return [NSString stringWithFormat:@"%@  %lld年",monthText,(long long)year->displayYear];
}

} // namespace game_lab
