#pragma once
#include "original_building.hpp"
#include "original_scenario_religion.hpp"
#include "original_building_animation.hpp"
#include "original_monument_catalog.hpp"
#include "original_terrain.hpp"
#include "original_figure_update.hpp"
#include "original_house_goods_contract.hpp"
#include "original_goal_walk.hpp"
#include "../file_io/include/city19_later7_layout.hpp"
#include "../file_io/include/city19_religion_archive.hpp"
#include "../file_io/include/city19_goal_archive.hpp"
#include <set>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <type_traits>
#include <functional>

namespace game_lab {
inline int16_t originalBuildingSignedWord(uint16_t v);
inline bool originalBuildingIsHouse(uint16_t type);
// HYPOTHESIS(extended-building-virtuals): the common passes cover these
// buildings. Their specialized worker dispatch and combat virtuals are deferred.
inline bool originalBuildingCommonServices(uint16_t type){
    return originalBuildingMonument(type)||originalBuildingDefenses(type)||originalBuildingFort(type)||
        originalBuildingExtendedTemple(type)||type==56;
}
inline bool originalBuildingIsCropField(uint16_t type);
inline uint16_t originalBuildingCropFlags(const OriginalBuildingUpdateInputs& i);
inline int16_t originalBuildingCropProgress(const OriginalBuildingUpdateInputs& i);
inline void originalBuildingSetCropFlags(OriginalBuildingUpdateInputs& i,uint16_t flags);
inline void originalBuildingDecayCropFlags(OriginalBuildingUpdateInputs& i);
inline std::optional<bool> originalBuildingCropHarvestMonth(uint16_t type,uint32_t month);
// All executable facts: SHA256 0ca8fc07199ea319bc7e83b9f603a2f7b1225fcfd9b609e4e73c1a86cdc3c658.
// docs/SAV.md#building-update-pass records call order, read-order and limits.
enum class OriginalBuildingUpdateScope {AdmittedTicks,ProductionPasses,HouseServiceDecayPasses};
//0x4F1590 reads the first NINE20-byte rows of the ten-row saved block;
//the tenth category is deliberately preserved. Population7 request594575.
struct OriginalBuildingCityEmployment {
    struct Row {int32_t demand=0,allocated=0,preferred=0,preferredAllocated=0,priority=0;};
    std::array<Row,10> rows{};
    int32_t available=0,employed=0,unemployed=0,unemploymentPercent=0,shortage=0;
    //8501FC/FD have no SAV read. They gate notification548210/548270.
    std::optional<bool> shortageNotice,unemploymentNotice;
};
inline int32_t originalBuildingI32(uint32_t bits){return bits>INT32_MAX?int32_t(int64_t(bits)-4294967296LL):int32_t(bits);}
inline int32_t originalBuildingAdd32(int32_t a,int32_t b){return originalBuildingI32(uint32_t(a)+uint32_t(b));}
inline int32_t originalBuildingSub32(int32_t a,int32_t b){return originalBuildingI32(uint32_t(a)-uint32_t(b));}
struct OriginalScenarioGoal {
    enum class Kind { Housing, YearlyProduction, TradingPartners, YearlyProfit, Population, Treasury, Monument } kind;
    // The original App's goal-label switch covers its established seven
    // labels. Keep the additional campaign kinds outside that label enum.
    static constexpr Kind Homage=static_cast<Kind>(7);
    static constexpr Kind AlliedCities=static_cast<Kind>(8);
    static constexpr Kind Conquer=static_cast<Kind>(9);
    static constexpr Kind Menagerie=static_cast<Kind>(10);
    int32_t selector=0,target=0,current=0;
};
// 564880 loads these Model files once at startup (4757B0, before the game
// loop): the 12A5DD0 definitions 563630/567610 return per building type.
inline const std::vector<std::pair<uint16_t,std::string>>& originalMonumentSubsFiles(){
    static const std::vector<std::pair<uint16_t,std::string>> files=[]{
        std::vector<std::pair<uint16_t,std::string>> out{{0x4e,"Mon_Great_Temple_subs.txt"},{0x4c,"Mon_Tumulus_subs.txt"},
            {0x4d,"Mon_Grand_Tumulus_subs.txt"},{0x4f,"Mon_Splendid_Temple_subs.txt"},{0x50,"Mon_Temple_Complex_subs.txt"},
            {0x51,"Mon_Grand_Temple_Complex_subs.txt"},{0x53,"Mon_Grand_Canal_subs.txt"},{0x54,"Mon_Underground_Vault_subs.txt"},
            {0x5c,"Mon_Clock_Tower_subs.txt"},{0x52,"Mon_Palace_Subs.txt"},{0x5d,"Mon_Pagoda_Subs.txt"}};
        for(uint16_t n=0;n<16;++n)out.push_back({uint16_t(0xfd+n),std::string("Mon_Great_Wall_")+char('0'+(n+1)/10)+char('0'+(n+1)%10)+"_subs.txt"});
        return out;}();
    return files;
}
// 56B270 makes one part per '{' before the NUL; after each, sscanf
// "%d,%d,%[^,]" fills a reused name buffer (a failed match keeps the previous
// name). 56AE80 skips leading " \t", cuts at ", \t" and returns the first
// exact 85B2D0 descriptor name, else -1. Kinds are part +C.
inline std::optional<std::vector<int8_t>> originalMonumentPartKinds(const std::string& text){
    static constexpr std::array<const char*,28> names{"SB_TEMPLE_CENTER","SB_TEMPLE_STEPS","SB_TEMPLE_CENTERA","SB_TEMPLE_WALL",
        "SB_TEMPLE_COURTYARD","SB_TEMPLE_COURTYARDA","SB_TUMULUS_UPPER","SB_TUMULUS_LOWER","SB_TUMULUS_RAMP","SB_CANAL",
        "SB_VAULT_SOLDIERS","SB_VAULT_POLES","SB_VAULT_KILN","SB_VAULT_RAMP","SB_GREAT_WALL","SB_GREAT_WALL_GATE","SB_GREAT_WALL_TOWER",
        "SB_GREAT_WALL_ROAD","SB_SPLENDID_WALL","SB_CLOCK_TOWER","SB_CLOCK_TOWER_WALL","SB_PAGODA","SB_PAGODA_WALL","SB_PAGODA_COURTYARD",
        "SB_PALACE","SB_PALACE_CAUSEWAY","SB_PALACE_STEPS","SB_PALACE_COURTYARD"};
    const size_t end=std::min(text.find('\0'),text.size());std::vector<int8_t> kinds;std::optional<std::string> field;
    for(size_t brace=0;brace<end;++brace){
        if(text[brace]!='{')continue;size_t p=brace+1;
        const auto integer=[&]{while(p<end&&std::strchr(" \t\n\v\f\r",text[p]))++p;if(p<end&&(text[p]=='+'||text[p]=='-'))++p;
            const size_t digits=p;while(p<end&&text[p]>='0'&&text[p]<='9')++p;return p>digits;};
        if(integer()&&p<end&&text[p]==','&&(++p,integer())&&p<end&&text[p]==','){
            const size_t first=++p;while(p<end&&text[p]!=',')++p;
            if(p-first>=256)return std::nullopt; //beyond the 56AE80 copy buffer
            if(p>first)field=text.substr(first,p-first);}
        if(!field||kinds.size()>=4000)return std::nullopt; //no name yet reads an uninitialized buffer
        std::string name=field->substr(std::min(field->find_first_not_of(" \t"),field->size()));
        if(const auto cut=name.find_first_of(", \t");cut!=std::string::npos&&cut)name.resize(cut);
        int8_t kind=-1;for(size_t n=0;n<names.size()&&kind<0;++n)if(name==names[n])kind=int8_t(n);
        kinds.push_back(kind);
    }
    return kinds;
}
// DATA1024 descriptor virtual +1C for SB_TEMPLE_STEPS and the four palace kinds.
inline int originalPalacePartSize(int kind){
    switch(kind){case 1:case 26:return 1;case 24:case 25:case 27:return 2;default:return 0;}
}
// All 27 files or nothing: a missing file leaves a zero-part definition,
// which 565410 would score 100, so it is not modeled.
inline std::optional<std::map<uint16_t,std::vector<int8_t>>> originalMonumentDefinitions(
    const std::function<std::optional<std::string>(const std::string&)>& read){
    std::map<uint16_t,std::vector<int8_t>> out;
    for(const auto& [type,name]:originalMonumentSubsFiles()){const auto text=read(name);if(!text)return std::nullopt;
        auto kinds=originalMonumentPartKinds(*text);if(!kinds||kinds->empty())return std::nullopt;out[type]=std::move(*kinds);}
    return out;
}
inline std::optional<std::vector<OriginalScenarioGoal>> originalDecodeGoalMember(
    const std::vector<uint8_t>& data,const OriginalGoalWalk& walk,unsigned member){
    std::vector<OriginalScenarioGoal> goals;
    for(const auto& item:walk.items){if(item.member!=member)continue;if(item.reference)return std::nullopt;
        const auto* p=data.data()+item.payload;OriginalScenarioGoal goal;
        if(item.name=="cHousingGoal"||item.name=="cYearlyProductionGoal"){
            goal.kind=item.name=="cHousingGoal"?OriginalScenarioGoal::Kind::Housing:OriginalScenarioGoal::Kind::YearlyProduction;
            goal.selector=originalBuildingI32(detail::u32(p));goal.target=originalBuildingI32(detail::u32(p+4));goal.current=originalBuildingI32(detail::u32(p+8));
        }else if(item.name=="cTradingPartnersGoal"){
            goal.kind=OriginalScenarioGoal::Kind::TradingPartners;goal.target=originalBuildingI32(detail::u32(p));
        }else if(item.name=="cYearlyProfitGoal"){
            goal.kind=OriginalScenarioGoal::Kind::YearlyProfit;goal.target=originalBuildingI32(detail::u32(p));goal.current=originalBuildingI32(detail::u32(p+4));
        }else if(item.name=="cPopulationGoal"||item.name=="cTreasuryGoal"){
            // 560280/560380 read the signed +8 target after 55FEB0's +4 id.
            // 55B6A0 dispatches on that saved id; ids 0 and 1 are the class
            // defaults (5601A0/5602E0) and take its required-goal arm.
            const bool population=item.name=="cPopulationGoal";if(detail::u32(p-6)!=(population?0u:1u))return std::nullopt;
            goal.kind=population?OriginalScenarioGoal::Kind::Population:OriginalScenarioGoal::Kind::Treasury;goal.target=originalBuildingI32(detail::u32(p));
        }else if(item.name=="cMonumentGoal"){
            // 560580 version 2 reads runtime +C (building type), then +8
            // (completion flag). 5603E0's default id 2 is the only one
            // 55AE30 refreshes and takes 55B6A0's required arm (55B974[2]=0):
            // slot 6 (5604C0) must succeed and slot 8 (4F8200) displays +8.
            if(detail::u32(p-6)!=2u)return std::nullopt;
            goal.kind=OriginalScenarioGoal::Kind::Monument;goal.selector=originalBuildingI32(detail::u32(p));
            goal.current=originalBuildingI32(detail::u32(p+4));goal.target=1;
            if(!originalBuildingMonument(goal.selector)||goal.current<0||goal.current>1)return std::nullopt;
        }else{
            // Homage 560A60 saves +C, +8. Menagerie 5608E0, Conquer
            // 560CA0 and Allied Cities 560DC0 save +8, +C. In every
            // case the wire order is signed progress, then signed target.
            const auto id=detail::u32(p-6);
            if(item.name=="cHomageGoal"&&id==5)goal.kind=OriginalScenarioGoal::Homage;
            else if(item.name=="cAlliedCitiesGoal"&&id==11)goal.kind=OriginalScenarioGoal::AlliedCities;
            else if(item.name=="cConquerGoal"&&id==7)goal.kind=OriginalScenarioGoal::Conquer;
            else if(item.name=="cMenagerieGoal"&&id==4)goal.kind=OriginalScenarioGoal::Menagerie;
            else return std::nullopt;
            goal.current=originalBuildingI32(detail::u32(p));
            goal.target=originalBuildingI32(detail::u32(p+4));
        }
        if(goal.target<0||(goal.kind==OriginalScenarioGoal::Kind::Housing&&goal.selector<0)||
           (goal.kind==OriginalScenarioGoal::Kind::YearlyProduction&&(goal.selector<0||goal.selector>=36)))return std::nullopt;
        goals.push_back(goal);
    }
    return goals;
}
// 55A430 -> 55A7A0 serializes the ten campaign lists, after 55F0A0 copies
// the active list back into slot 10DE118. 534BF0 -> 55F120 rebuilds the
// active list from slot [C5CEF0]-1 when a SAV is opened, so callers pass
// that saved mission index. Only publish this bounded model when every
// goal of the selected member has a supported payload.
inline std::optional<std::vector<OriginalScenarioGoal>> originalSavedActiveGoals(const std::vector<uint8_t>& data,unsigned member=0){
    if(member>=10)return std::nullopt;
    const auto walk=originalWalkGoalLists(data,3355,member+1);
    if(!walk)return std::nullopt;
    auto goals=originalDecodeGoalMember(data,*walk,member);
    if(!goals||goals->empty())return std::nullopt;
    return goals;
}
inline int32_t originalBuildingPercent(int32_t a,int32_t b){return originalBuildingI32(uint32_t(a)*uint32_t(b))/100;}//408B80
inline std::optional<int32_t> originalBuildingRatio(int32_t a,int32_t b){ //408BA0; numerator wraps32 BEFORE idiv
    if(!b)return 0;const int32_t numerator=originalBuildingI32(uint32_t(a)*100u);
    if(numerator==INT32_MIN&&b==-1)return std::nullopt;return numerator/b;
}
inline std::optional<OriginalBuildingCityEmployment> originalBuildingSavedCityEmployment(const std::vector<uint8_t>& data,size_t side){
    size_t bytes=2;for(const auto& f:emperor::file_io::research::later7_requests)bytes+=f.bytes;
    if(data.size()>8u*1024u*1024u||side>data.size()||side<28+152+bytes)return std::nullopt;
    const size_t population=side-28-152-bytes;if(detail::u16(data.data()+population)!=7)return std::nullopt;
    OriginalBuildingCityEmployment out;out.available=originalBuildingI32(detail::u32(data.data()+population+10190)); //594562
    for(unsigned n=0;n<10;++n){auto& r=out.rows[n];const auto* p=data.data()+population+10194+20*n;
        r={originalBuildingI32(detail::u32(p)),originalBuildingI32(detail::u32(p+4)),originalBuildingI32(detail::u32(p+8)),originalBuildingI32(detail::u32(p+12)),originalBuildingI32(detail::u32(p+16))};}
    out.employed=originalBuildingI32(detail::u32(data.data()+population+10394));
    out.unemployed=originalBuildingI32(detail::u32(data.data()+population+10398));
    out.unemploymentPercent=originalBuildingI32(detail::u32(data.data()+population+10402));
    out.shortage=originalBuildingI32(detail::u32(data.data()+population+10410));return out;
}
// 592BB0 binds the six wage amounts. 592BE0 resolves saved values to
// their nearest band, preferring the lower band at a midpoint.
inline constexpr std::array<int32_t,6> originalCityWages{0,20,26,30,34,40};
// 592CD0 binds the tax control to 85CC8C; this table is independent of sentiment.
inline constexpr std::array<int32_t,7> originalCityTaxRates{0,3,7,9,11,15,20};
template<size_t N> inline int originalCityRateBand(int32_t value,const std::array<int32_t,N>& rates){
    const auto distance=[value](int32_t rate){return std::abs(int64_t(value)-rate);};
    return int(std::min_element(rates.begin(),rates.end(),
        [&](int32_t a,int32_t b){return distance(a)<distance(b);})-rates.begin());
}
inline int originalCityWageBand(int32_t wage){return originalCityRateBand(wage,originalCityWages);}
//4AD850 workforce share of ordinary-house residents: difficulty847410 +
//wage band847424 + health band84743C. Shared by the strict update and native v6.
inline std::optional<int> originalBuildingLaborPercent(int32_t difficultyIndex,int32_t wageBand,int32_t health){
    constexpr int difficulty[]={50,45,40,37,35},wage[]={-10,-6,-3,0,3,5},healthBonus[]={-2,-1,0,1,2};
    if(difficultyIndex<0||difficultyIndex>4||wageBand<0||wageBand>5)return std::nullopt;
    const unsigned band=health>=80?4:health>=65?3:health>=35?2:health>=20?1:0;
    return difficulty[difficultyIndex]+wage[wageBand]+healthBonus[band];
}
struct OriginalBuildingCityEmploymentResult {OriginalBuildingCityEmployment state;bool shortageNotification=false,unemploymentNotification=false;};
//Faithful priority/remainder allocation4F1590..4F1994, bounded to the
//nonnegative saved domain. Notifications are explicit effects for the caller.
inline std::optional<OriginalBuildingCityEmploymentResult> originalBuildingCityEmploymentStep(OriginalBuildingCityEmployment city){
    if(!city.shortageNotice||!city.unemploymentNotice||city.available<0||city.available>INT32_MAX/100)return std::nullopt;
    int64_t demand=0;for(unsigned n=0;n<9;++n){auto& r=city.rows[n];
        if(r.demand<0||r.preferred<0||r.preferred>r.demand||r.priority<0)return std::nullopt;
        // Exhausting labor can leave lower priorities unvisited. Both
        // allocation fields must describe this pass in those rows too.
        r.allocated=r.preferredAllocated=0;if(r.priority>5)r.priority=3;demand+=r.demand;}
    //Bound this entry point to nonoverflowing nonnegative allocations. The
    //standalone percentage/ratio helpers retain the original wrap contract.
    if(demand>INT32_MAX/100)return std::nullopt;
    OriginalBuildingCityEmploymentResult out;int32_t left=city.available;
    const auto allocate=[&](int priority,bool zeroPass)->bool{
        int32_t preferred=0,ordinary=0;
        for(unsigned n=0;n<9;++n){const auto& r=city.rows[n];if(r.priority==priority){preferred=originalBuildingAdd32(preferred,r.preferred);ordinary=originalBuildingAdd32(ordinary,r.demand-r.preferred);}}
        int32_t preferredPercent=0,ordinaryPercent=0;
        if(!zeroPass&&priority==0){} //original4F1660 skips priority0 in the first traversal
        else if(preferred<left){preferredPercent=100;const auto ratio=originalBuildingRatio(left-preferred,ordinary);if(!ratio)return false;ordinaryPercent=std::min(100,*ratio);}
        else {const auto ratio=originalBuildingRatio(left,zeroPass?0:preferred);if(!ratio)return false;preferredPercent=*ratio;}
        for(unsigned n=0;n<9;++n){auto& r=city.rows[n];if(r.priority!=priority)continue;
            const int32_t p=originalBuildingPercent(r.preferred,preferredPercent),o=originalBuildingPercent(r.demand-r.preferred,ordinaryPercent);
            r.preferredAllocated=p;r.allocated=originalBuildingAdd32(p,o);left=originalBuildingSub32(left,r.allocated);
            preferred=originalBuildingSub32(preferred,p);ordinary=originalBuildingSub32(ordinary,o);if(left<=0)break;}
        if(!zeroPass&&priority==0)return true;
        //Original round-robin remainders in ascending category order.
        for(bool p:{true,false}){auto& remainder=p?preferred:ordinary;size_t budget=0;
            while(remainder>0&&left>0){bool changed=false;
                for(unsigned n=0;n<9&&remainder>0&&left>0;++n){auto& r=city.rows[n];if(r.priority!=priority)continue;
                    if(p?r.preferredAllocated<r.preferred:r.allocated<r.demand){if(p)++r.preferredAllocated;++r.allocated;--left;--remainder;changed=true;}}
                if(!changed||++budget>1000000)return false;}}
        return true;
    };
    if(demand<=city.available){for(unsigned n=0;n<9;++n){auto& r=city.rows[n];r.allocated=r.demand;r.preferredAllocated=r.preferred;}
        city.employed=int32_t(demand);city.shortage=0;
    }else {
        for(int priority=5;priority>=0;--priority){if(!allocate(priority,false))return std::nullopt;if(left<=0)break;}
        if(!allocate(0,true))return std::nullopt;
        city.employed=city.available;city.shortage=0;for(unsigned n=0;n<9;++n)city.shortage=originalBuildingAdd32(city.shortage,city.rows[n].demand-city.rows[n].allocated);
        if(city.shortage<10)city.shortageNotice=true;
        else if(*city.shortageNotice){city.shortageNotice=false;out.shortageNotification=true;}}
    city.unemployed=originalBuildingSub32(city.available,city.employed);const auto ratio=originalBuildingRatio(city.unemployed,city.available);if(!ratio)return std::nullopt;city.unemploymentPercent=*ratio;
    if(city.unemploymentPercent<10)city.unemploymentNotice=true;
    else if(*city.unemploymentNotice){city.unemploymentNotice=false;out.unemploymentNotification=true;}
    out.state=city;return out;
}
//5501C0 source6 reader: runtime0..89 are wire+2; padding8A..8B
//and96..97 is omitted.550E3F reads+98 at wire150,not148.
struct OriginalBuildingFormation {
    uint8_t alive=0,allStationary=0,count=0,limit=0,special=0,skipLifecycle=0;
    int16_t kind=0,owner=0,damage=0,strength=0;
    std::array<int16_t,16> members{};
    uint8_t spawnTimer=0;
    uint32_t lifecycleOwner=0; //runtime+98,wire150;positive branch is not an animal no-op.
    std::optional<std::array<int16_t,2>> animalCenter; // wire56/58; absent for non-SAV contexts
};
inline std::optional<std::array<OriginalBuildingFormation,100>> originalBuildingSavedFormations(
    const std::vector<uint8_t>& data,size_t terrain){
    if(data.size()>8u*1024u*1024u||terrain>data.size()||original_save19::recordsEnd>data.size()-terrain)return std::nullopt;
    std::array<OriginalBuildingFormation,100> out{};
    for(size_t n=0;n<100;++n){const auto* r=data.data()+terrain+original_save19::records+175*n;
        if(detail::u16(r)!=6)return std::nullopt;auto& f=out[n];f.alive=r[2];f.allStationary=r[5];
        f.kind=detail::i16(r+6);f.owner=detail::i16(r+8);f.count=r[42];f.limit=r[43];f.special=r[68];f.skipLifecycle=r[107];
        f.damage=detail::i16(r+76);f.strength=detail::i16(r+78);
        f.spawnTimer=r[119];f.lifecycleOwner=detail::u32(r+150);f.animalCenter=std::array<int16_t,2>{detail::i16(r+56),detail::i16(r+58)};
        for(unsigned k=0;k<16;++k)f.members[k]=detail::i16(r+10+2*k);}
    return out;
}
struct OriginalBuildingFormationResult {
    std::array<OriginalBuildingFormation,100> formations{};
    std::map<size_t,uint8_t> figureOrdinals;
    uint16_t friendlyStrength=0,hostileStrength=0;
    //10AEEC0/C4/C8/CC and1312568/6B/6C/6D/6F are reset in54CC60.
    std::array<uint32_t,4> groupTotals{};
    std::array<uint8_t,5> groupFlags{};
};
//506710->506A90 Goods1: runtime+8/+C/+E are wire6/10/12.
//The entire32-entry supplied registry is restored,including inactive entries.
struct OriginalBuildingGoodsRecord {int16_t owner=0;uint8_t alive=0;std::array<uint8_t,36> mode{};};
inline std::optional<std::vector<OriginalBuildingGoodsRecord>> originalBuildingSavedGoodsRecords(
    const std::vector<uint8_t>& data,size_t figuresEnd){
    if(figuresEnd>data.size()||data.size()-figuresEnd<6||detail::u16(data.data()+figuresEnd)!=1)return std::nullopt;
    const size_t count=detail::u32(data.data()+figuresEnd+2);if(count>8192||count>(data.size()-figuresEnd-6)/270)return std::nullopt;
    std::vector<OriginalBuildingGoodsRecord> out;for(size_t n=0;n<count;++n){const auto* p=data.data()+figuresEnd+6+270*n;
        if(detail::u16(p)!=1)return std::nullopt;OriginalBuildingGoodsRecord r;r.owner=detail::i16(p+6);r.alive=p[10];
        std::copy_n(p+12,36,r.mode.begin());out.push_back(r);}return out;
}
inline std::optional<std::map<size_t,uint8_t>> originalBuildingSavedFigureStationary(
    const std::vector<uint8_t>& data,const OriginalFigureProfile& profile){
    if(data.size()>8u*1024u*1024u||profile.status!=OriginalFigureStatus::Complete||profile.slots.size()!=2000)return std::nullopt;
    std::map<size_t,uint8_t> out;
    for(const auto& f:profile.slots){size_t at=f.recordOffset;if(at>data.size()||data.size()-at<2)return std::nullopt;
        const auto tag=detail::u16(data.data()+at);at+=2;
        if(tag==0xffff){if(data.size()-at<4)return std::nullopt;const size_t len=detail::u16(data.data()+at+2);if(len>data.size()-at-4)return std::nullopt;at+=4+len;}
        else if(tag<0x8000)return std::nullopt;
        if(f.runtimeClass!=OriginalFigureClass::Figure)at+=2;
        if(at>data.size()||data.size()-at<2||detail::u16(data.data()+at)!=7)return std::nullopt;at+=2;
        bool found=false;for(const auto& field:emperor::file_io::research::figure7_fields){if(field.bytes>data.size()-at)return std::nullopt;
            if(field.receiver_offset==109){out.emplace(f.slot,data[at]);found=true;break;}at+=field.bytes;}
        if(!found)return std::nullopt;}
    return out;
}
//54CC60 reset -> ascending live-figure gather -> lifecycle -> flag totals.
//The saved animal domain skips lifecycle via serialized+69. A positive
//unported lifecycle refuses,never an inferred empty-formation premise.
inline std::optional<OriginalBuildingFormationResult> originalBuildingFormationStep(
    std::array<OriginalBuildingFormation,100> groups,const std::vector<OriginalFigure>& figures,
    const std::map<unsigned,std::array<int32_t,18>>& models,const std::map<size_t,uint8_t>& stationary,
    bool admitGarrisons=false){
    if(figures.size()!=2000)return std::nullopt;OriginalBuildingFormationResult out;
    for(size_t n=1;n<100;++n)if(groups[n].alive==1){auto& g=groups[n];g.members.fill(0);g.count=0;g.allStationary=1;g.damage=g.strength=0;}
    for(size_t n=1;n<2000;++n){const auto& f=figures[n];if(f.slot!=n)return std::nullopt;if(f.alive!=1)continue;
        const unsigned t=f.type;const bool friendly=t==56||t==57||(t>=64&&t<=68)||t==79;
        const bool hostile=(t>=58&&t<=62)||t==78;
        if(!friendly&&!hostile&&(t<69||t>77))continue;
        if(t==56||t==57)continue;
        const uint16_t strength=t==63||t==64?10:t==65?12:t==66?25:t==67?40:t==68?100:t==79?500:0;
        const uint16_t enemy=t==58?10:t==59?12:t==60?25:t==61?40:t==62?100:t==78?500:0;
        out.friendlyStrength=uint16_t(out.friendlyStrength+strength);out.hostileStrength=uint16_t(out.hostileStrength+enemy);
        if(f.formation<=0)continue;if(f.formation>=100)return std::nullopt;auto& g=groups[size_t(f.formation)];
        ++g.count;g.damage=int16_t(uint16_t(uint32_t(uint16_t(g.damage))+uint16_t(f.damage)));
        //+114=4C9310 reads model column1 via4EB9C0(id,1).
        const auto model=models.find(t);const auto flag=stationary.find(n);
        if(model==models.end()||flag==stationary.end())return std::nullopt;
        g.strength=int16_t(uint16_t(uint32_t(uint16_t(g.strength))+uint32_t(model->second[1])));
        if(flag->second!=1)g.allStationary=0;
        const unsigned cap=g.kind==58||g.kind==59||g.kind==64||g.kind==65?16:g.kind==61||g.kind==62||g.kind==67||g.kind==68?4:g.kind==78||g.kind==79?1:8;
        for(unsigned k=0;k<cap;++k)if(!g.members[k]){g.members[k]=int16_t(n);out.figureOrdinals.emplace(n,uint8_t(k));break;}}
    for(size_t n=1;n<100;++n){const auto& g=groups[n];if(g.alive!=1)continue;
        // HYPOTHESIS(military-formation-lifecycle): gather existing troops
        // while strategic orders and special formation totals are unbound.
        if(admitGarrisons&&!originalFigureWildlifeType(g.kind))continue;
        if(!g.skipLifecycle||g.special)return std::nullopt; //positive special totals also read runtime+67,not retained yet.
    }
    out.formations=std::move(groups);return out;
}
enum class OriginalBuildingUpdateBlocker {None,InvalidState,MissingContext,ExternalWrites,
    ProductionVirtuals,RoadRefresh,Employment,HousingEvolution,BuildingVirtual20,
    RiskAndFire,MonthlyCity,Availability,CityPhase,UnclosedPhase,HousingCapacity,CityLabor,Trade,
    FarmerWallClock,FireWind,EmploymentCategoryPolicy,MonumentConstruction};
inline const char* originalBuildingUpdateBlockerName(OriginalBuildingUpdateBlocker b){
    switch(b){case OriginalBuildingUpdateBlocker::None:return "computed";
    case OriginalBuildingUpdateBlocker::InvalidState:return "invalid_saved_building_update_inputs";
    case OriginalBuildingUpdateBlocker::MissingContext:return "explicit_phase_terrain_disabled_context_required";
    case OriginalBuildingUpdateBlocker::FarmerWallClock:return "farmer_wall_clock_766da0_required";
    case OriginalBuildingUpdateBlocker::FireWind:return "fire_wind_c82f2c_required";
    case OriginalBuildingUpdateBlocker::EmploymentCategoryPolicy:return "employment_category_override_out_of_range";
    case OriginalBuildingUpdateBlocker::MonumentConstruction:return "monument_goal_construction_565410_required";
    case OriginalBuildingUpdateBlocker::ExternalWrites:return "intervening_figure_city_writes_not_supplied";
    case OriginalBuildingUpdateBlocker::ProductionVirtuals:return "production_virtuals_51e4a0_74_208";
    case OriginalBuildingUpdateBlocker::RoadRefresh:return "road_refresh_4acfc0_426df0_1391fe0";
    case OriginalBuildingUpdateBlocker::Employment:return "employment_4f19a0_51e310";
    case OriginalBuildingUpdateBlocker::HousingEvolution:return "house_evolution_519120_518ef0";
    case OriginalBuildingUpdateBlocker::BuildingVirtual20:return "building_virtual20_416d20";
    case OriginalBuildingUpdateBlocker::RiskAndFire:return "risk_fire_4af5d0_42a220";
    case OriginalBuildingUpdateBlocker::MonthlyCity:return "monthly_city_4ac650";
    case OriginalBuildingUpdateBlocker::Availability:return "availability_4ace60_virtual1a0";
    case OriginalBuildingUpdateBlocker::CityPhase:return "city_accounting_4f1560_4ac2fa";
    case OriginalBuildingUpdateBlocker::HousingCapacity:return "housing_capacity_4ad3d0_44cc80";
    case OriginalBuildingUpdateBlocker::CityLabor:return "city_labor_4ad4a0_4ada10_4adc90";
    case OriginalBuildingUpdateBlocker::Trade:return "empire_trade_5dbcc0_4b02a0";
    case OriginalBuildingUpdateBlocker::UnclosedPhase:return "scheduled_phase_callee_not_closed";}
    return "invalid_saved_building_update_inputs";
}
struct OriginalBuildingUpdateState {
    OriginalBuildingFootprint building;
    OriginalBuildingUpdateInputs inputs;
    std::optional<OriginalBuildingProductionInputs> production=std::nullopt;
    std::optional<uint16_t> roadDistance=std::nullopt;
    std::optional<int16_t> roadX=std::nullopt,roadY=std::nullopt;
    std::optional<uint8_t> roadNetwork=std::nullopt;
    std::optional<int16_t> roadFailureCount=std::nullopt;
    std::optional<OriginalBuildingHouseCapacityInputs> houseCapacity=std::nullopt;
};
//0x5AE140 ->521140 clears51984 dwords, then5AE240 visits N,E,S,W.
//13789C0 is a rebuilt movement-word grid, NOT serialized road distance.
//The caller must provide that entire grid and the scenario entry coordinate.
inline std::optional<std::vector<uint32_t>> originalBuildingRoadDistances(
    const std::vector<uint16_t>& movement,uint32_t entry){
    if(movement.size()!=51984||entry>=51984)return std::nullopt;
    std::vector<uint32_t> distance(51984);std::array<uint32_t,51984> queue{};
    size_t head=0,tail=1;queue[0]=entry;distance[entry]=1;constexpr int delta[]={-228,1,228,-1};
    while(head!=tail){const uint32_t cell=queue[head];head=(head+1)%queue.size();
        //Original has no edge guard; accept only inputs for which every
        //original memory access remains in the declared grid.
        if(cell<228||cell>=51984-228)return std::nullopt;
        for(int d:delta){const size_t next=size_t(int(cell)+d);
            if(!distance[next]&&(movement[next]&0xb7c)){
                distance[next]=distance[cell]+1;queue[tail]=uint32_t(next);tail=(tail+1)%queue.size();}}
    }
    return distance;
}
struct OriginalBuildingRoadInputs {
    uint32_t cropBase=0;
    std::vector<uint32_t> terrain,distance;
    std::vector<uint16_t> owners;
    std::vector<uint8_t> networks;
    std::array<uint32_t,10> rankedNetworks{};
    std::optional<std::array<uint16_t,4000>> ownerTypes;
    // 48D910 delegates a market stall's road substitution to its parent.
    std::map<size_t,std::array<uint32_t,2>> stallMarketEntrances;
    bool savedRuinRoadIdentity=false;
    //4BAF40 calls owner+D0 with(incoming origin,&relative candidate).
    //Unresolved owner handling refuses; explicit complete outcomes are a
    //caller service, never a blanket claim that every owner is traversable.
    struct OwnerProbe {uint16_t owner=0;uint32_t origin=0;int32_t relative=0,resolvedRelative=0;bool rejected=false;};
    std::vector<OwnerProbe> ownerProbes;
};
struct OriginalBuildingRoadAccess {uint16_t distance=0;int16_t x=0,y=0;std::optional<uint8_t> network;bool selected=false;};
//543DC0 ->544EA0 ->542350; common-market descriptor7AB800 has
//two entrances,42CD30/857D88: orientation0(0,3),(3,3),1(3,0),(3,3).
//Strict Manhattan comparison chooses the first entrance from the origin.
inline std::optional<OriginalBuildingRoadAccess> originalBuildingMarketRoadAccess(
    const OriginalBuildingFootprint& f,const OriginalBuildingRoadInputs& c){
    if((f.type!=59&&f.type!=60)||!f.imageInputs||!f.imageInputs->marketOrientation||*f.imageInputs->marketOrientation>1||
        c.distance.size()!=51984||c.networks.size()!=51984)return std::nullopt;
    const unsigned rotation=*f.imageInputs->marketOrientation;
    const uint64_t origin=uint64_t(c.cropBase)+f.x+228u*f.y,cell=origin+(rotation?3u:684u);
    if(origin!=f.imageInputs->gridIndex||cell>=51984)return std::nullopt;
    return OriginalBuildingRoadAccess{uint16_t(c.distance[size_t(cell)]),int16_t(f.x+(rotation?3:0)),
        int16_t(f.y+(rotation?0:3)),c.networks[size_t(cell)],true};
}
//5312CB ->52CD90 Scenario6; C5CAF0+31C..322 are the four shorts
//C5CDFC/FE/CE00/CE02.52D411/421/431/441 restore wire794/796/798/800.
inline std::optional<std::array<int16_t,4>> originalBuildingSavedRoadEndpoints(const std::vector<uint8_t>& data,size_t side){
    if(side<28||side>data.size()||data.size()-side<774||detail::u16(data.data()+side-28)!=6)return std::nullopt;
    std::array<int16_t,4> out{};for(unsigned n=0;n<4;++n)out[n]=detail::i16(data.data()+side-28+794+2*n);return out;
}
//4BAF40 perimeter table820038 (24 signed dwords per footprint side).
//Checked geometric order is clockwise top,right,bottom,left; corners excluded.
inline std::optional<OriginalBuildingRoadAccess> originalBuildingRoadAccess(
    const OriginalBuildingFootprint& f,const OriginalBuildingRoadInputs& c){
    if(f.type==110||f.type==209){ // 508D50/507950 probe each piece in order.
        const unsigned side=f.type==110?5:4;
        const auto w=originalFootprintWidth(f),h=originalFootprintHeight(f);
        if(!f.imageInputs||!((w==side&&h==2*side)||(w==2*side&&h==side)))return std::nullopt;
        auto part=f;part.type=0;part.size=part.width=part.height=uint8_t(side);
        const auto first=originalBuildingRoadAccess(part,c);if(!first)return std::nullopt;
        const auto road=[&](const OriginalBuildingRoadAccess& v){
            if(!v.selected)return false;const int64_t cell=int64_t(c.cropBase)+v.x+228LL*v.y;
            return cell>=0&&cell<51984&&(c.terrain[size_t(cell)]&0x40)!=0;
        };
        if(road(*first))return first;
        part.x=uint16_t(part.x+(w==2*side?side:0));part.y=uint16_t(part.y+(h==2*side?side:0));
        part.imageInputs->gridIndex=uint32_t(c.cropBase)+part.x+228u*part.y;
        const auto second=originalBuildingRoadAccess(part,c);if(!second)return std::nullopt;
        if(road(*second))return second;
        OriginalBuildingRoadAccess out;out.selected=second->selected;return out;
    }
    if(!f.imageInputs||!f.size||f.size>6||c.terrain.size()!=51984||c.distance.size()!=51984||
        c.owners.size()!=51984||c.networks.size()!=51984)return std::nullopt;
    const uint64_t wide=uint64_t(c.cropBase)+f.y*228u+f.x;if(wide>=51984||wide!=f.imageInputs->gridIndex)return std::nullopt;
    const int origin=int(wide);std::vector<int> offsets;
    for(unsigned n=0;n<f.size;++n)offsets.push_back(-228+int(n));
    for(unsigned n=0;n<f.size;++n)offsets.push_back(int(n)*228+f.size);
    for(unsigned n=f.size;n>0;--n)offsets.push_back(int(f.size)*228+int(n)-1);
    for(unsigned n=f.size;n>0;--n)offsets.push_back((int(n)-1)*228-1);
    int bestRank=12,chosen=-1;
    for(int relative:offsets){int cell=origin+relative;if(cell<0||cell>=51984)return std::nullopt;
        const uint16_t owner=c.owners[size_t(cell)];
        if(owner){
            bool resolved=false;
            if(c.ownerTypes&&owner<4000){const auto type=c.ownerTypes->at(owner);
                // 5188B0 admits houses 2..17. Their 7ABA38+D0 points to
                // 426D80, which returns zero with the relative offset intact.
                // CropField 7AEA40 and 7AECC8 use 426D80 at +D0.
                //Individually cited+D0=426D80;415700 walls and7E reject.
                if(type==126||type==231||type==89||type==90||type==91||type==104||type==105||type==106||type==232)continue;
                resolved=type==6||originalRoadOwnerKeepsOffset(type)||originalBuildingCommonServices(type)||type==226;}
            // HYPOTHESIS(saved-ruin-road-identity): use the same unchanged
            // neighbor probe already used for newly created ruins.
            if(c.savedRuinRoadIdentity&&c.ownerTypes&&owner<4000&&c.ownerTypes->at(owner)==161)resolved=true;
            if(!resolved){const auto p=std::find_if(c.ownerProbes.begin(),c.ownerProbes.end(),[&](const auto& p){return p.owner==owner&&p.origin==unsigned(origin)&&p.relative==relative;});
                if(p==c.ownerProbes.end())return std::nullopt;if(p->rejected)continue;
                relative=p->resolvedRelative;cell=origin+relative;if(cell<0||cell>=51984)return std::nullopt;}}
        if((c.terrain[size_t(cell)]&0x44)!=0x40||!c.distance[size_t(cell)]||c.distance[size_t(cell)]>INT32_MAX)continue;
        const auto rank=std::find(c.rankedNetworks.begin(),c.rankedNetworks.end(),c.networks[size_t(cell)]);
        const int r=rank==c.rankedNetworks.end()?11:int(rank-c.rankedNetworks.begin());
        if(r<bestRank){bestRank=r;chosen=cell;}
    }
    if(chosen<0){uint32_t nearest=100000;
        for(int d:offsets){const int cell=origin+d;if(cell<0||cell>=51984)return std::nullopt;const auto distance=c.distance[size_t(cell)];
            if(distance&&distance<=INT32_MAX&&distance<nearest){nearest=distance;chosen=cell;}}}
    OriginalBuildingRoadAccess out;if(chosen<0)return out;
    out.distance=uint16_t(c.distance[size_t(chosen)]);const int coordinate=chosen-int(c.cropBase);
    out.x=int16_t(coordinate%228);out.y=int16_t(coordinate/228);
    //426DF0 always dispatches+1AC, including its nearest-distance fallback.
    out.network=c.networks[size_t(chosen)];out.selected=true;return out;
}
//House+84=518A50 uses4BA6F0: rank roads WITHOUT distance qualification,
//then tests distance at the selected exit. The reachable branch resets+28;
//unreachable paths can spawn departures or remove houses and remain refused.
inline std::optional<OriginalBuildingRoadAccess> originalBuildingHouseRoadAccess(
    const OriginalBuildingFootprint& f,const OriginalBuildingRoadInputs& c,bool requireDistance=true){
    if(!f.imageInputs||!f.size||f.size>6||c.terrain.size()!=51984||
        c.distance.size()!=51984||c.networks.size()!=51984)return std::nullopt;
    const uint64_t origin=uint64_t(c.cropBase)+f.y*228u+f.x;if(origin>=51984||origin!=f.imageInputs->gridIndex)return std::nullopt;
    std::vector<int> offsets;for(unsigned n=0;n<f.size;++n)offsets.push_back(-228+int(n));
    for(unsigned n=0;n<f.size;++n)offsets.push_back(int(n)*228+f.size);
    for(unsigned n=f.size;n>0;--n)offsets.push_back(int(f.size)*228+int(n)-1);
    for(unsigned n=f.size;n>0;--n)offsets.push_back((int(n)-1)*228-1);
    int best=12,chosen=-1;
    for(int delta:offsets){int64_t cell=int64_t(origin)+delta;if(cell<0||cell>=51984)return std::nullopt;
        if(c.terrain[size_t(cell)]&8){
            if(!c.ownerTypes||c.owners.size()!=51984||c.owners[size_t(cell)]>=4000)return std::nullopt;
            const auto type=c.ownerTypes->at(c.owners[size_t(cell)]);
            if(originalBuildingMonument(type))continue; // 4BA787 skips every 562F70 part.
            // Other ordinary neighbours below have E4=416A60 and 190=426D30.
            if(type==71){ // 48D910 -> parent 544EA0 -> 542350, nearest entrance.
                if(!(c.terrain[size_t(cell)]&0x40)){const auto it=c.stallMarketEntrances.find(c.owners[size_t(cell)]);
                    if(it==c.stallMarketEntrances.end())return std::nullopt;const auto& entrances=it->second;
                    const auto distance=[&](uint32_t at){const int a=int(cell)-int(c.cropBase),b=int(at)-int(c.cropBase);
                        return std::abs(a%228-b%228)+std::abs(a/228-b/228);};
                    cell=distance(entrances[0])<=distance(entrances[1])?entrances[0]:entrances[1];if(cell>=51984)return std::nullopt;}
            }else if(!originalBuildingCommonServices(type)&&!originalDynastyExtra(type))switch(type){case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:case 11:case 12:case 13:case 14:case 15:case 16:case 17:
                case 33:case 35:case 36:case 38:case 40:case 43:case 44:case 47:case 52:case 53:case 54:case 58:case 226:
            case 62:case 65:case 66:case 67:case 68:case 69:case 72:case 124:case 126:case 127:case 28:case 192:case 193:case 194:case 195:case 196:case 197:case 198:case 199:case 239:
            // Private garden 7AA5C0 uses the ordinary E4 and 190 callbacks.
            case 94:case 119:case 122:case 125:case 207:case 208:case 209:case 211:case 212:case 214:case 215:case 219:case 231:case 233:break;case 161:if(c.savedRuinRoadIdentity)break;return std::nullopt;default:return std::nullopt;}}
        if((c.terrain[size_t(cell)]&0x44)!=0x40)continue;
        const auto found=std::find(c.rankedNetworks.begin(),c.rankedNetworks.end(),c.networks[size_t(cell)]);
        const int rank=found==c.rankedNetworks.end()?11:int(found-c.rankedNetworks.begin());
        if(rank<best){best=rank;chosen=int(cell);}}
    if(chosen<0)return requireDistance?std::nullopt:std::optional<OriginalBuildingRoadAccess>(OriginalBuildingRoadAccess{});
    if(requireDistance&&!c.distance[size_t(chosen)])return std::nullopt;
    OriginalBuildingRoadAccess out;out.distance=uint16_t(c.distance[size_t(chosen)]);
    out.x=int16_t((chosen-int(c.cropBase))%228);out.y=int16_t((chosen-int(c.cropBase))/228);out.selected=true;return out;
}
//540880 copies parent+24/+2A/+2C in registered slot order,without
//dispatching+1AC. The framed market child table544FB7 validates parentage.
inline std::optional<OriginalBuildingRoadAccess> originalBuildingMultipartRoadAccess(
    const OriginalBuildingFootprint& f,const OriginalBuildingProfile& profile,const OriginalBuildingRoadInputs& c,
    std::optional<uint32_t> savedParent=std::nullopt){
    if(f.type==59||f.type==60)return originalBuildingMarketRoadAccess(f,c);
    if(!originalMarketStallType(f.type)||!savedParent)return std::nullopt;
    const OriginalBuildingFootprint* parent=nullptr;
    for(const auto& p:profile.footprints)if((p.type==59||p.type==60)&&p.imageInputs&&
        std::find(p.imageInputs->marketStalls.begin(),p.imageInputs->marketStalls.end(),f.slot)!=p.imageInputs->marketStalls.end()){
        if(parent||p.slot>=f.slot)return std::nullopt;parent=&p;}
    if(!parent||parent->slot!=*savedParent)return std::nullopt;auto out=originalBuildingMarketRoadAccess(*parent,c);if(out)out->network.reset();return out;
}
//4AF350 keeps the largest ten networks, strict-greater insertion (ties retain
//the earlier label). Counts include every labelled cell, not just road seeds.
inline std::optional<std::array<uint32_t,10>> originalBuildingRankedRoadNetworks(const std::vector<uint8_t>& networks){
    if(networks.size()!=51984)return std::nullopt;std::array<uint32_t,256> counts{};
    for(auto n:networks)if(n)++counts[n];std::array<uint32_t,10> ranked{},sizes{};
    for(unsigned label=1;label<256;++label)if(counts[label]){
        unsigned rank=0;while(rank<10&&counts[label]<=sizes[rank])++rank;if(rank==10)continue;
        for(unsigned n=9;n>rank;--n){ranked[n]=ranked[n-1];sizes[n]=sizes[n-1];}
        ranked[rank]=label;sizes[rank]=counts[label];}
    return ranked;
}
struct OriginalBuildingSentimentTaxTable {
    std::array<int32_t,7> rates{};
    std::array<std::array<int32_t,5>,7> values{};
};
// 5D1C20 reads seven brace-delimited rows, each with a rate and five
// difficulty columns. Inputs are supplied by the data root, never embedded.
inline std::optional<OriginalBuildingSentimentTaxTable> originalBuildingSentimentTaxTable(const std::string& text){
    if(text.size()>100000||text.find('\0')!=std::string::npos)return std::nullopt;
    OriginalBuildingSentimentTaxTable out;size_t at=0;
    for(unsigned row=0;row<7;++row){const auto start=text.find('{',at);if(start==std::string::npos)return std::nullopt;
        const auto end=text.find('}',start+1);if(end==std::string::npos)return std::nullopt;
        auto line=text.substr(start+1,end-start-1);std::replace(line.begin(),line.end(),',',' ');std::istringstream input(line);
        int64_t value=0;for(unsigned column=0;column<6;++column){if(!(input>>value)||value<INT32_MIN||value>INT32_MAX)return std::nullopt;
            if(!column)out.rates[row]=int32_t(value);else out.values[row][column-1]=int32_t(value);}
        input>>std::ws;if(!input.eof())return std::nullopt;at=end+1;}
    if(text.find('{',at)!=std::string::npos)return std::nullopt;return out;
}
struct OriginalBuildingUpdateContext {
    // Explicit operation count: admitted ticks are distinct from phase20 calls.
    OriginalBuildingUpdateScope scope;
    // Required isolation premise: normal live-mode city scheduler is entered;
    // scenario/event early return is false; no intervening figure/service/city writes.
    // Retained fields and existing selectors only; this is not a full opaque
    // runtime object snapshot (unserialized scratch+92 is outside this API).
    // This is a building-only experiment, never a complete future city state.
    bool isolateBuildingWrites;
    std::optional<uint32_t> phase,monthPart,cycle,month;
    // C1 explicit format normalization; false preserves legacy food bytes/behavior.
    bool normalizedHouseGoods=false;
    std::optional<uint32_t> terrainFlags;
    std::optional<bool> typeDisabled;
    // Population7 unavailable[output], model5, and Festival4+50/+54/+58.
    // These are explicit immutable services in the isolated production scope.
    std::optional<int16_t> unavailable;
    std::optional<int32_t> requiredWorkers;
    std::optional<bool> festivalProductionBoost;
    std::optional<OriginalBuildingRoadAccess> roadAccess;
    //True only after5AE140 reaches the scenario exit and every live+84
    //leaves the shared output location0. Otherwise4ACFC0 can repair city data.
    std::optional<bool> roadRefreshOrdinaryExit;
    //Whole ordered house pool for4AD3D0; caller-owned, copied before writes.
    std::optional<std::map<size_t,OriginalBuildingHouseCapacityInputs>> houses;
    std::optional<bool> inactiveHouseRegistryHypothesis;
    std::optional<std::map<int,int>> houseModelCapacity;
    std::optional<uint32_t> cityHouseCapacity,cityHouseFree;
    //54CC60 requires the entire ordered figure pool and source6 groups.
    std::optional<std::array<OriginalBuildingFormation,100>> formations;
    std::optional<std::vector<OriginalFigure>> figures;
    std::optional<bool> freshFigureHeapZero=false; //explicit heap policy; unset refuses allocation
    // Per-call 766DA0 observations for one replay frame; cleared before commit.
    std::optional<std::vector<std::pair<uint8_t,uint32_t>>> farmerClockReads;
    size_t farmerClockCursor=0;
    std::function<uint32_t(uint8_t)> farmerClockSample; // transient caller-provided per-allocation clock
    std::vector<OriginalKernelAllocation> allocationEvents; // host identity events, not original gameplay inputs
    std::optional<std::map<unsigned,std::array<int32_t,18>>> figureModels;
    std::optional<std::map<size_t,uint8_t>> figureStationary;
    //Figure+6C writes from54CC60; retained separately until Figure exposes it.
    std::map<size_t,uint8_t> figureOrdinals;
    std::optional<OriginalBuildingFormationResult> formationResult;
    std::optional<OriginalBuildingCityEmployment> cityEmployment;
    // Explicit already-computed city services used by the accounting pass.
    // Values cannot be inferred from the record under test.
    struct Accounting {
        // Individual Population7 annual ledger buckets; aggregate fields below
        // remain available to existing forecast consumers.
        struct Buckets {
            int32_t tribute=0,otherIncome11440=0,otherIncome11061=0,exports=0;
            int32_t expense11400=0,expense11161=0,expense10534=0,expense10514=0,imports=0;
            int32_t priorTax=0,priorWages=0,priorExports=0,priorImports=0,priorExpense10514=0;
            int32_t priorExpense11400=0,priorExpense11161=0,priorExpense10534=0;
            int32_t priorIncome11440=0,priorIncome11061=0,priorTribute=0;
            int32_t taxScratchA=0,taxScratchB=0,misc11125=0,priorMisc11121=0;
            int32_t reset11109=0,reset11113=0,reset11133=0,reset11137=0,reset10526=0;
        };
        std::optional<Buckets> buckets;
        std::optional<uint8_t> diplomaticFeeRaised; // Population+2C24, 592D30; absent in legacy checkpoints.
        std::optional<int16_t> goodsWithdrawalSlot; // Population+2682, 4AECFB/4AED92.
        int32_t taxRate=0,taxableOrdinary=0,taxableElite=0,taxReceived=0,taxOther=0;
        int32_t wages=0,wagesPaid=0,incomeOther=0,expensesOther=0,treasuryStart=0;
        int32_t incomeReceived=0,expensesPaid=0,actualProfit=0;
        // Population7 wire12027: the observed positive cash-tribute component.
        // Kept separately as well as in incomeOther; absence is not zero.
        std::optional<int32_t> tributeIncomeComponent;
        int32_t ordinaryTax=0,eliteTax=0,taxTotal=0,taxForecast=0,wageTotal=0,wageForecast=0;
        int32_t income=0,expenses=0,profit=0,treasuryForecast=0,festivalCount=0,festivalCapacity=0;
    };
    std::optional<Accounting> accounting;
    unsigned accountingCalls=0,formationCalls=0;
    int32_t citySignal=0,cityCountA=0,cityCountB=0;
    //Derived from the complete framed pool,not per-record assumptions.
    std::optional<std::map<size_t,OriginalBuildingUpdateInputs>> buildingInputs;
    std::optional<std::map<size_t,OriginalBuildingFootprint>> buildings;
    std::optional<std::map<int,int>> houseTaxModel;
    std::optional<int32_t> scenarioFoodOverride;
    struct CityDerived {std::array<int32_t,11> serviceCoverage{};int32_t population=0,food=0,foodMonths=0,foodConsumption=0;
        std::array<int32_t,10> millFood{};std::array<uint32_t,36> warehouse{},trade5{},trade7{};};
    std::optional<CityDerived> cityDerived;
    int32_t serviceRating=100,serviceWeakest=0,servicePenalty=0;
    std::optional<int32_t> serviceCombinedRating; //1312460, Population7 wire11010
    std::optional<std::array<int32_t,11>> serviceCoverage;
    std::optional<OriginalFigureGoodsServices> goods;
    std::optional<std::map<size_t,uint8_t>> storageRoadStatus;
    std::optional<std::vector<OriginalBuildingGoodsRecord>> goodsRecords;
    std::optional<int32_t> stationNetworkMode; //408AC0->4FAE50; zero admits 443BA0/443C00.
    std::array<int32_t,36> millAvailable{};std::array<int16_t,100> millCandidates{};size_t millCandidateCount=0;
    std::optional<OriginalFigurePassability> movement;
    std::optional<uint32_t> activeSide;
    std::vector<uint8_t> roadNetworks;std::array<uint32_t,10> rankedNetworks{};
    unsigned networkCalls=0,goodsPoolCalls=0;
    std::optional<uint32_t> highestBuildingSlot,buildingRegistrySize,highestEverBuildingSlot,goodsRegistryLast;
    std::optional<bool> applyLoadRoadRefresh;
    bool loadRoadRefreshApplied=false;
    std::optional<std::map<size_t,OriginalFigureBuildingLink>> buildingLinks;
    std::optional<std::map<size_t,OriginalBuildingRoadAccess>> poolRoadAccess;
    std::optional<std::map<size_t,bool>> poolRoadReachable;
    std::optional<std::map<size_t,bool>> poolRoadSelected;
    std::optional<std::map<size_t,OriginalBuildingProductionInputs>> productionInputs;
    std::optional<std::array<int16_t,36>> unavailableResources;
    // 5DC860 saved classification flags; not part of the frozen checkpoint wire.
    std::optional<std::array<uint8_t,10>> warehouseFoodFlags;
    std::optional<std::array<uint8_t,36>> warehouseResourceFlags;
    std::optional<OriginalBuildingEmployment> employmentModel;
    // Explicit native adaptation only; absent preserves strict type mapping.
    std::optional<std::map<uint16_t,int>> employmentCategoryOverrides;
    std::optional<std::map<size_t,bool>> buildingUnavailable;
    std::optional<int32_t> unemploymentTrend,shortageNoticeCountdown,elapsedYears,scenarioStartYears;
    unsigned employmentCalls=0;
    std::optional<int32_t> populationTotal,populationPeak,treasury;
    // 10BFEF0+28/+14: 517DE0's accepting-house population and the 4F8990
    // date (C82EF8 phase, C82EF0 part, C82EEC month, D623FC year) of that
    // recount. Absent is 5178A0's reset date, so the next 517CC0 recounts.
    struct HouseRegistry {int32_t population=0;std::array<int32_t,4> date{};};
    std::optional<HouseRegistry> houseRegistry;
    // Monument rows of the 8C7630 building registry. Monuments are not
    // footprints, so a complete building table binds them here; absent
    // means the registry is unknown and monument goals refuse.
    std::optional<std::vector<OriginalBuildingMonumentRecord>> monumentRegistry;
    // Startup 564880 part kinds per monument type (originalMonumentDefinitions).
    std::optional<std::map<uint16_t,std::vector<int8_t>>> monumentDefinitions;
    // Static Model assets rebound with the original monument definitions.
    std::map<uint16_t,std::vector<OriginalMonumentStageDef>> genericMonumentStages;
    std::optional<uint32_t> cropBase;
    struct Labor {int32_t sentiment=0,health=0,migration=0,incoming=0,outgoing=0,inRemainder=0,outRemainder=0;
        // Saved Population7 fields 594C48 / 594B18; absent in old checkpoints.
        std::optional<uint8_t> sentimentReached350;
        std::optional<int32_t> previousSentiment;
        int32_t monthlyFoodConsumed=0; //Population7+2BCC, wire11193; 5187ED
        int32_t debtMonths=0,monthlyTimerActive=0,monthlyTimerRemaining=0; //Population7 wire11444/11149/11153
        int32_t sentimentTaxable=0,sentimentShortages=0,sentimentReason=0,sentimentEventAdjustment=0;
        std::optional<int32_t> sentimentHouseRating;
        std::optional<int32_t> sentimentBuildingPercent;
        bool sentimentNoticeDirty=false;
        int32_t inDelay=0,outDelay=0,arrivals=0,departures=0,unplaced=0,yearArrivals=0,spacing=0,statisticsPending=0;
        int32_t populationSum=0,sampleCount=0,averagePopulation=0,growthCursor=0;
        int16_t deathCursor=0;int32_t lastPopulationDelta=0,excessDepartureTotal=0; //591900/591950,1311F90/8C.
        int32_t difficulty=-1,wageBand=-1;std::optional<std::array<bool,10>> populationNotices;
        int32_t hostileCount=0;std::array<int32_t,4> formationLabor{};};
    std::optional<Labor> labor;
    std::optional<bool> loadAccountingTransition;
    bool loadAccountingApplied=false;
    std::optional<uint32_t> crtRandom,wallClock;
    uint64_t crtRandomCalls=0;
    size_t highestFigureSlot=0,highestEverFigureSlot=0;
    std::vector<size_t> freeFigureSlots;
    //4C92D0->4C92A0 chooses speech+7E from saved10AEEF8 and
    //EmperorText.eng group lengths10DB89C;neither is a CRT random draw.
    std::optional<std::array<int32_t,359>> figureSpeechCounters;
    std::optional<std::array<uint32_t,359>> figureSpeechCounts;
    std::map<size_t,int16_t> figureSpeechChoices;
    std::optional<OriginalFigureSavedServices> figureServices;
    std::optional<std::array<int16_t,4>> roadEndpoints;
    std::optional<std::vector<uint32_t>> terrain;
    std::optional<bool> soundEnabled;
    std::optional<bool> scenarioFigurePlacementCheck; //A98370+3F770,4EBCB0;not a SAV field.
    std::optional<std::vector<uint16_t>> figureCellHeads;
    std::vector<size_t> allocatedFigures;
    std::vector<unsigned> notificationEffects;
    // Transient host instrumentation, deliberately excluded from checkpoints.
    // The paired serial changes only when the fire event below is emitted.
    std::optional<std::pair<int,int>> lastFireLocation;
    uint64_t fireLocationSerial=0;
    std::optional<int32_t> engineRegion;
    int32_t laborCountdownHouses=0;
    struct Irrigation {
        std::vector<uint32_t> image;
        std::vector<uint8_t> subTile;
        std::vector<uint16_t> owners;
        std::array<uint16_t,4000> ownerTypes{};
        uint32_t baseImage=0; //408170(435), supplied from the archive table.
        struct Source {uint32_t cell=0;int16_t workers=0;uint8_t orientation=0;};
        std::vector<Source> sources; //complete524310 registry,not all buildings.
    };
    std::optional<Irrigation> irrigation;
    unsigned irrigationCalls=0;
    int32_t waterScratch=0;
    struct Statistics {
        int32_t primaryBuilding=0,alternateBuilding=0,emptyCycles=0,currentFaction=-1,capacity=0;
        int16_t primaryPresent=0;
        std::array<int32_t,4> demand{},groups{};
        std::array<uint8_t,22> empireState{};
        //5A8470/5A8450 read process-only10BFB50/40.
        std::optional<bool> religionBonusEnabled;
        std::optional<int32_t> religionBonus;
    };
    std::optional<Statistics> statistics;
    std::optional<std::array<bool,36>> empireProduction;
    int32_t statisticsScratch=0,hostileCount=0;
    uint8_t hostileFlag=0;
    unsigned statisticsCalls=0;
    unsigned storageCalls=0,foodCalls=0;
    struct Religion {
        struct Entry {int32_t minimum=0,maximum=0,status=0,type=0,value=0;};
        struct Worship {std::array<Entry,3> entries{};bool enabled=false;int32_t minimum=0,maximum=0,average=0,served=0;bool temple=false;};
        std::array<Worship,4> worship{};
        std::array<uint8_t,12> scenarioEnabled{};
        std::optional<int32_t> previousRating,selected;
        unsigned calls=0;
        std::optional<int32_t> lastOfferingMonth;
    };
    std::optional<Religion> religion;
    //4AC3C4->4BC440 is an opt-in additive city service. Older isolated
    //per-record callers retain their scope unless they explicitly request it.
    struct ResourceGrowth {
        OriginalTerrainState surface;
        std::vector<uint16_t> owners;
        std::map<uint16_t,uint32_t> imageBases; //408170(code), explicit archive lookup
        std::array<uint8_t,6> flags{}; //D62438..3D, reset on every call
        std::vector<uint32_t> matureTrees,matureReeds;
        unsigned calls=0;uint64_t randomCalls=0;size_t changed=0,imageWrites=0;
    };
    std::optional<ResourceGrowth> resourceGrowth;
    std::optional<bool> walkersDisabled; //saved10BC7E0[172],53192B
    std::optional<int32_t> buildingHookCountdown; //saved1032658,53166F
    unsigned hookPreambleCalls=0;
    struct Trade {
        struct Partner {
            uint8_t alive=0,kind=0,faction=0,sea=0,blocked=0;
            int32_t enabled=0,relationship=0;
            int16_t timer=0,suspended=0;
            std::array<int16_t,3> traders{};
            std::array<uint8_t,36> quota{},quotaBonus{},quotaUsed{};
            std::array<int16_t,36> basePrice{}; //Grid15 +466, 440B70.
            std::array<uint8_t,4> buys{},sells{};
            struct ResourceAccess {
                std::array<uint8_t,36> buy{},sell{}; // Grid15 +80/+116
                std::array<uint8_t,29> production{};
                int sourceGrid=-1; // place referenced by Grid15 +42
                std::optional<uint8_t> placeVisible; // 4812E0: a live, visible Empire place for this faction.
                std::optional<unsigned> visibleCityCount; // 55B310 visits every visible city place.
            } access;
            uint8_t reserveCountdown=0,reserveAmount=0;
            std::array<int32_t,5> reserves{}; //3ADC/E0/E4/E8,3AB8
            std::optional<int32_t> cashGiftDivisor; // Grid15 +3AB4, 4928C0.
            std::vector<std::array<std::array<int32_t,34>,2>> relationTimers; //22 saved children+10C/+194;entry33 survives
            struct Relation {uint8_t annualFlag=0;int32_t value=0,gift=0,tribute=0,state=0,previousState=0,war=0;
                std::array<int16_t,36> price{},previousPrice{}; //child5 +7C/+C4,440670/4406A0.
                std::optional<std::array<uint8_t,84>> pendingRequests{};}; // child5 +4: three 28-byte diplomatic requests,4443D0.
            std::array<Relation,22> relations{}; //child5+5D/+64/+68/+6C/+70/+74/+78
            uint8_t state=0,fortified=0;
        };
        // Grid15 always contains 22 partners. Keep the 22 by 22 relationship
        // table off the stack when building contexts are copied for an update.
        class Partners : private std::vector<Partner> {
            using Storage = std::vector<Partner>;
        public:
            Partners() : Storage(22) {}
            using Storage::operator[];
            using Storage::at;
            using Storage::begin;
            using Storage::end;
            using Storage::data;
            using Storage::size;
        };
        Partners partners;
        std::array<int16_t,4> counters{}; //Population7 59498E..5949BE.
        //5DC500 returns process service1E4FBD8; its timer words+8/+C
        //have no SAV reader. Required only when a saved timer expires.
        std::optional<std::array<int32_t,2>> dispatchDelay;
        std::optional<std::array<int16_t,2>> seaEntry;
        unsigned calls=0,eligible=0,timersChanged=0;
    };
    std::optional<Trade> trade;
    std::optional<bool> monthlyServices; //additive annual/quarterly services;legacy tail unchanged
    std::optional<bool> monthlyRolloverHypotheses;
    std::optional<bool> partnerEventHypotheses;
    std::optional<bool> landTraderDispatch;
    std::optional<uint8_t> scenarioPartnerConflict; //Scenario6+5BF,52D5E4, wire1460
    std::optional<bool> additionalWalkers; //explicit51CF90 remaining ordinary service types
    std::optional<bool> industryCarts; //explicit5F1280 positive Clay/Kiln dispatch
    std::array<int32_t,36> dispatchedProduction{},previousYearProduction{}; //1312340/13122B0
    struct BuildingTotals {
        std::array<int32_t,269> total{},staffed{};
        std::array<int32_t,36> producers{},staffedProducers{};
        unsigned calls=0;
    };
    std::optional<BuildingTotals> buildingTotals;
    //51CF90 positive service creation uses4EA050 then4E6A70. The
    //existing cited figure roam service supplies terrain owners/random bytes.
    std::optional<std::vector<uint16_t>> terrainOwners;
    std::optional<std::vector<uint8_t>> terrainRandom;
    std::optional<std::map<uint16_t,std::array<int32_t,13>>> buildingModels;
    std::optional<std::vector<int8_t>> desirability;
    unsigned desirabilityCalls=0;
    //4BA6F0 hook query ranks adjacent roads before checking distance;
    //its shared10C72A8/AC differs from4BAF40's refresh selection.
    std::optional<std::map<size_t,OriginalBuildingRoadAccess>> poolHookRoadAccess;
    //51A2D0/51A3F0 read all24 difficulty-adjusted HOUSE columns.
    std::optional<std::map<int,std::array<int32_t,24>>> houseModels;
    std::optional<bool> evolutionDisabled,forceHouseEvolution; //D62408,10BFF78
    unsigned houseEvolutionCalls=0,houseConversions=0,houseRedraws=0,lifecycleCalls=0,modelChanges=0;
    int32_t houseEvolutionResult=0;
    std::array<int32_t,4> ownershipRepairs{}; //1312468/6C,C82D28/2C
    std::set<size_t> buildingRedraws;
    std::array<int32_t,4> fireTotals{};
    std::array<int32_t,4> phase47Counters{};
    unsigned fireCalls=0,riskCalls=0,monumentCalls=0,counterCalls=0;
    std::optional<uint32_t> effectDecayCounter; //101D12C;phase45
    std::optional<std::vector<uint32_t>> effectGrid; //D62440,53149D
    std::optional<OriginalFigureCropServices> cropServices;
    //4C3550 process service1031418 is initialized4BFC20; retained
    //explicitly because no serializer restores later process edits.
    std::optional<std::array<int32_t,14>> cropDispatchModel;
    std::optional<std::map<size_t,OriginalBuildingRoadAccess>> stallHookRoadAccess;
    int32_t stallHookOrdinal=0;
    std::map<size_t,int32_t> storageSupplierMismatch; //common+A4 written5D5DB0
    struct CycleTail {
        struct PopulationHistory {std::array<int32_t,2400> values{};int32_t cursor=0,count=0;};
        std::optional<PopulationHistory> populationHistory; //Population7 wire58/9658/9662
        int32_t smoothedHealth=0,healthTarget=0,currentHealthRating=0;
        int32_t healthHighPopulation=0,healthHerbalistPopulation=0; //130F98C/90, Population7 wire42/46
        int32_t healthScratch11392=0,healthScratch12067=0; //13125F8/13128A0
        std::array<int32_t,4> productionHistory{}; //1312608/0C/14/18
        std::array<int32_t,2> monthlyProduction{}; //1312610/1C
        int32_t previousMonthArrivals=0; //1312604, Population7 wire11404
        std::array<int32_t,9> monthlyStatistics{}; //1312880..94,A4..AC
        std::array<int32_t,2> foodForecast{}; //Population7+2928/2C
        std::optional<bool> alternateMode; //10DE044,process UI mode
        std::optional<int32_t> previousHealthRating; //D6241C,part3 notification
        std::optional<uint8_t> annualUiFlag,annualManagerFlag; //10DE3F4,1E53549
        std::optional<int32_t> annualHouseRegistryFlag,annualHousePopulation,annualElitePopulation; //1311FA4,517DE0
        std::optional<uint8_t> waterMode; //4EDDA0 saved singleton+8
        std::vector<uint8_t> cropQuality; //EAC3F0,531383
        unsigned calls=0;
    };
    std::optional<CycleTail> cycleTail;
    std::optional<bool> sentimentHypotheses;
    std::optional<OriginalBuildingSentimentTaxTable> sentimentTaxTable;
    std::optional<int32_t> scenarioMonths; //Scenario6+5B4,52D5B4
    std::optional<int16_t> scenarioMonthCounter; //Scenario6+0A,52D242
    std::optional<bool> cropFestival; //48E110 reads saved Festival4+50/+54/+58.
    std::optional<int32_t> harvestFestivalDeity; // -1 inactive; rebuilt from Festival4.
    std::optional<bool> harvestYieldHostRounding;
    std::optional<std::array<int32_t,2>> cropDispatchRadius; //84C558/84C554,process table defaults3/3.
    std::map<size_t,uint8_t> farmerTasks; //figure+89,1=grow,2=harvest
    unsigned cropDispatchCalls=0;
    //Opt-in positive services preserve the pre-existing refusal boundary.
    //42A220 +134=42A700 ignites;+138=42AAA0 has separate burning/
    //debris arguments.42A3D9 uses(0,1);4AFA7F uses(1,1).
    struct DisasterServices {
        unsigned ignitions=0,destructions=0,spreadCalls=0,fireNotices=0,fireNoticeCooldown=0;
        struct FigureEffect {size_t slot=0;int32_t animation=0;uint8_t sourceType=0;};
        std::vector<FigureEffect> figureEffects; //42A980 runtime+16C,not Figure7's ambient block.
        std::optional<std::vector<size_t>> freeBuildingSlots; //ascending saved alive0;42D540
        std::optional<bool> destroyedSlotUnreservedHypothesis;
        std::optional<uint32_t> buildingSerial; //C82EE4,53167D saved
        std::optional<bool> effectPlacementCulled; //417460 viewport test;false=visible
        std::vector<OriginalBuildingFootprint> createdBuildings;
        std::vector<size_t> destroyedBuildings;
        uint32_t ruinImageBase=0; //existing terrain selector612 archive lookup
        std::optional<unsigned> windDirection; //C82F2C,process directional service
        std::optional<unsigned> visualEffectCount; //8900E8;417390 limit3000,explicit process premise
    };
    std::optional<DisasterServices> disasters;
    std::optional<bool> stallSuppliers; //explicit opt-in541220;false preserves old boundary.
    std::map<size_t,std::array<int32_t,7>> supplierRequests; //figure+AC..C4
    unsigned stallSupplierCalls=0;
    //Per-call deltas are finalized after caller-specific constructor writes.
    //The old allocatedFigures FIFO bookkeeping remains cumulative.
    std::vector<OriginalFigure> createdFigureRecords,removedFigureRecords;
    std::optional<int16_t> academyPaperEnabled; // Scenario6 runtime+390, wire905 (C5CE70).
    OriginalBuildingUpdateContext(OriginalBuildingUpdateScope operation,bool isolated)
        :scope(operation),isolateBuildingWrites(isolated){}
};
//The already framed table contains inactive records too.42D540 reads alive,
//not semantic type0;inactive retained class/type slots are valid allocations.
// 5AB8C0/508090/508250 -> 4812E0(27). In ordinary local mode, visible live
// places map to faction grids; active external sellers win immediately.
// HYPOTHESIS(academy-place-visibility-static): loaded place visibility is
// retained until the currently unbound place-reveal events are represented.
inline std::optional<int16_t> originalBuildingPaperInput(const OriginalBuildingUpdateContext& c){
    if(!c.empireProduction||!c.trade||!c.stationNetworkMode||*c.stationNetworkMode!=0)return std::nullopt;
    const auto hasPaper=[](const auto& list){return std::find(list.begin(),list.end(),27)!=list.end();};
    bool possible=c.empireProduction->at(27);
    for(const auto& p:c.trade->partners)possible=possible||hasPaper(p.sells);
    if(!possible)return int16_t(10);
    if(!c.statistics||c.statistics->currentFaction<0||c.statistics->currentFaction>=22)return std::nullopt;
    const int own=c.statistics->currentFaction;bool ownPaper=false,ownFound=false,unknown=false;
    for(const auto& p:c.trade->partners){
        const bool current=p.kind==0&&p.faction==own;
        if(current){ownFound=true;if(!hasPaper(p.access.production))continue;}
        else if(!p.enabled||(p.blocked&4)||p.kind==6||!hasPaper(p.sells))continue;
        if(!p.access.placeVisible){unknown=true;continue;}
        if(!*p.access.placeVisible)continue;
        if(!current)return int16_t(27);
        ownPaper=true;
    }
    if(ownPaper){if(!c.academyPaperEnabled)return std::nullopt;
        if(*c.academyPaperEnabled)return int16_t(27);}
    if(unknown||(c.empireProduction->at(27)&&!ownFound))return std::nullopt;
    return int16_t(10);
}
inline std::optional<std::vector<size_t>> originalBuildingSavedInactiveSlots(const std::vector<uint8_t>& data,const OriginalBuildingProfile& profile){
    if(profile.status!=OriginalBuildingStatus::Complete||profile.parsedRecords!=4000||profile.tableEnd>data.size())return std::nullopt;
    constexpr std::array<uint8_t,20> preamble{{1,0,0xa0,0x0f,0,0,0xff,0xff,0,0,8,0,'B','u','i','l','d','i','n','g'}};
    const auto begin=std::search(data.begin(),data.end(),preamble.begin(),preamble.end());if(begin==data.end())return std::nullopt;
    size_t at=size_t(begin-data.begin())+6;std::vector<size_t> out;
    for(size_t slot=0;slot<4000;++slot){if(at>profile.tableEnd||profile.tableEnd-at<2)return std::nullopt;
        const auto tag=detail::u16(data.data()+at);at+=2;if(tag==0xffff){if(profile.tableEnd-at<4)return std::nullopt;
            const size_t n=detail::u16(data.data()+at+2);if(n>profile.tableEnd-at-4)return std::nullopt;at+=4+n;}
        else if(tag<0x8000)return std::nullopt;
        if(profile.tableEnd-at<182||detail::u16(data.data()+at)!=5||detail::u16(data.data()+at+16)!=profile.slotTypes[slot])return std::nullopt;
        auto tail=originalBuildingTailBytes(profile.slotTypes[slot]);
        if(originalBuildingMonument(profile.slotTypes[slot])){
            if(profile.tableEnd-at-182<4)return std::nullopt;
            tail=originalBuildingMonumentTailBytes(detail::u16(data.data()+at+182+2));
        }
        if(!tail||*tail>profile.tableEnd-at-182)return std::nullopt;
        if(slot&&!data[at+2])out.push_back(slot);at+=182+*tail;}
    if(at!=profile.tableEnd)return std::nullopt;return out;
}
inline bool originalBuildingSavedDisasterContext(const std::vector<uint8_t>& data,size_t terrain,OriginalBuildingUpdateContext& c){
    // HYPOTHESIS(building-serial-archive-cursor): serial lies 8000 bytes
    // before the prior projected cursor. Qin source and an independently
    // reloaded save contain 72 and 86 here, matching the observed runtime
    // 42D540 and reload writes respectively; the prior offset contains zero.
    constexpr size_t serial=original_save19::criminalCount+24-8000;
    if(terrain>data.size()||serial+4>data.size()-terrain)return false;
    if(!c.disasters)c.disasters.emplace();c.disasters->buildingSerial=detail::u32(data.data()+terrain+serial);return true;
}
//4B05F0 rebuilds the active diamond's row spans from the saved side. The
//two middle rows both have full width for an even side (4B0694..4B06DC).
inline std::optional<std::vector<std::pair<uint32_t,uint32_t>>> originalBuildingResourceRows(uint32_t side,uint32_t crop){
    if(!side||side>228||crop!=((228-side)/2)*229)return std::nullopt;
    const uint32_t middle=(side-1)/2;std::vector<std::pair<uint32_t,uint32_t>> out;
    for(uint32_t y=0;y<side;++y){const uint32_t inset=y<=middle?middle-y:y-middle-1;
        const int64_t width=int64_t(2*middle)+2-2*inset;
        if(width<0||width>228||uint64_t(crop)+228*y+inset+uint64_t(width)>51984)return std::nullopt;
        out.emplace_back(crop+228*y+inset,uint32_t(width));}return out;
}
// 5AE970: search the movement flood from the caller's cell for any candidate.
inline std::optional<bool> originalBuildingResourceReachable(const OriginalBuildingUpdateContext& c,int x,int y,const std::vector<uint32_t>& candidates){
    if(!c.movement||!c.movement->fullMovementMasks||c.movement->cells.size()!=51984||!c.cropBase||!c.activeSide||x<0||y<0||x>=int(*c.activeSide)||y>=int(*c.activeSide))return std::nullopt;
    if(candidates.empty())return false;
    std::vector<uint8_t> target(51984),seen(51984);for(auto cell:candidates){if(cell>=51984)return std::nullopt;target[cell]=1;}
    const size_t start=*c.cropBase+size_t(y)*228+size_t(x);if(start>=51984)return std::nullopt;
    std::vector<size_t> queue{start};seen[start]=1;
    for(size_t n=0;n<queue.size();++n){const auto cell=queue[n];if(target[cell])return true;
        for(int d:{-228,1,228,-1}){const int64_t next=int64_t(cell)+d;if(next<0||next>=51984)continue;
            if(!seen[size_t(next)]&&(c.movement->cells[size_t(next)]&0xb1d)){seen[size_t(next)]=1;queue.push_back(size_t(next));}}}
    return false;
}
//4BC440 consumes one ENGINE random draw for every immature resource,
//including masked/owned cells whose image helper subsequently returns early.
//No CRT seed or wall clock is involved.
inline OriginalBuildingUpdateBlocker originalBuildingResourceGrowthStep(OriginalBuildingUpdateContext& c){
    if(!c.resourceGrowth||!c.terrain||!c.activeSide||!c.cropBase||!c.figureServices||!c.buildings||!c.buildingInputs)
        return OriginalBuildingUpdateBlocker::MissingContext;
    auto& g=*c.resourceGrowth;auto& s=g.surface;
    if(c.irrigation)s.image=c.irrigation->image;
    if(c.terrain->size()!=51984||s.feature.size()!=51984||s.randomByte.size()!=51984||s.roadDistance.size()!=51984||s.image.size()!=51984||g.owners.size()!=51984)
        return OriginalBuildingUpdateBlocker::InvalidState;
    if(c.figureServices->randomHistory&&c.figureServices->randomHistory->cursor>=100)return OriginalBuildingUpdateBlocker::InvalidState;
    const auto rows=originalBuildingResourceRows(*c.activeSide,*c.cropBase);if(!rows)return OriginalBuildingUpdateBlocker::InvalidState;
    s.terrain=*c.terrain;g.flags.fill(0);g.matureTrees.clear();g.matureReeds.clear();g.changed=g.imageWrites=0;
    for(const auto& row:*rows)for(uint32_t n=0;n<row.second;++n){const size_t cell=row.first+n;const uint32_t flags=s.terrain[cell];
        const unsigned kind=(flags&1)?0:(flags&0x40000)?1:(flags&0x80)?2:3;if(kind==3)continue;
        g.flags[2*kind+1]=1;auto& value=s.roadDistance[cell];
        if(value==255){if(kind==0)g.matureTrees.push_back(uint32_t(cell));else if(kind==1)g.matureReeds.push_back(uint32_t(cell));continue;}
        const uint32_t random=originalFigureRandomNext(*c.figureServices);++g.randomCalls;
        //4BDA70/80/90/A0 use first&1 plus2/4/35/15. Their this
        //pointer D62420 is unused: saved words at that address are NOT rates.
        const unsigned delta=(random&1)+(kind==0?((s.feature[cell]&1)?2u:4u):kind==1?35u:15u);
        const uint8_t old=value,next=uint8_t(unsigned(value)+delta);value=next<old?255:next;++g.changed;
        if(kind==1){if((flags&0xc064)||(flags&0x80000))continue;
            const auto base=g.imageBases.find(0x620);if(base==g.imageBases.end())return OriginalBuildingUpdateBlocker::MissingContext;
            s.image[cell]=base->second+s.randomByte[cell]%9;++g.imageWrites;continue;}
        //4BC6A0 gates precede the owner/bit1 tests,including for farms.
        if(flags&0xc064)continue;
        if(flags&0x100){size_t count=0;for(int d:{-228,-227,1,229,228,227,-1,-229}){
                const int64_t at=int64_t(cell)+d;if(at<0||at>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                count+=(s.terrain[size_t(at)]&0x100)!=0;}if(count==8)continue;}
        if(g.owners[cell]||!(flags&1)||(flags&0x80000))continue;
        uint16_t code=0x627;unsigned variant=s.randomByte[cell]&7;
        if(value==255){code=(s.feature[cell]&2)?0x625:0x624;bool ring=true;
            const int x=int(cell%228)-int(*c.cropBase%228),y=int(cell/228)-int(*c.cropBase/228);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){if(!dx&&!dy)continue;
                //4BB390 accepts the rectangular margin -1..side inclusive.
                const int yy=y+dy,xx=x+dx;if(yy< -1||yy>int(*c.activeSide)||xx< -1||xx>int(*c.activeSide))continue;
                const int64_t at=int64_t(cell)+228*dy+dx;if(at<0||at>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                if(!(s.terrain[size_t(at)]&3))ring=false;}
            variant=unsigned(ring)*9+s.randomByte[cell]%9;}
        const auto base=g.imageBases.find(code);if(base==g.imageBases.end())return OriginalBuildingUpdateBlocker::MissingContext;
        s.image[cell]=base->second+variant;++g.imageWrites;
    }
    if(!g.matureTrees.empty())for(const auto& b:*c.buildings)if(b.second.type==38){
        const auto i=c.buildingInputs->find(b.first);if(i==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::InvalidState;
        if((i->second.alive!=1&&i->second.alive!=3)||!i->second.workers)continue;
        const auto reachable=originalBuildingResourceReachable(c,i->second.roadX,i->second.roadY,g.matureTrees);
        if(!reachable)return OriginalBuildingUpdateBlocker::MissingContext;if(*reachable){g.flags[0]=1;break;}
    }
    if(c.irrigation)c.irrigation->image=s.image;
    ++g.calls;return OriginalBuildingUpdateBlocker::None;
}
//429700/429780/429800 clear stale reciprocal links before later gates.
inline std::optional<bool> originalBuildingHookFigure(int16_t& id,unsigned type,size_t owner,const OriginalBuildingUpdateContext& c){
    if(id<=0)return false;if(!c.figures||id>=int(c.figures->size()))return std::nullopt;
    const auto& f=c.figures->at(size_t(id));if(!f.alive||(f.type!=type&&f.type!=0)||f.owner!=int(owner)){id=0;return false;}return true;
}
inline OriginalBuildingUpdateBlocker originalBuildingHookPreamble(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings||!c.figures||c.figures->size()!=2000||!c.buildingHookCountdown||!c.highestBuildingSlot)return OriginalBuildingUpdateBlocker::MissingContext;
    if(*c.buildingHookCountdown>0)--*c.buildingHookCountdown;
    // 416D64 resets every carpenters' guild before recounting figure 57.
    for(const auto& [slot,building]:*c.buildings)if(building.type==52){
        auto input=c.buildingInputs->find(slot);
        if(input==c.buildingInputs->end()||!input->second.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
        input->second.hookIndustry->at(0x5c-4)=0;
    }
    for(size_t slot=1;slot<c.figures->size();++slot){auto& f=c.figures->at(slot);if(!f.alive||f.type!=57||f.owner<=0||f.owner>int(*c.highestBuildingSlot))continue;
        const auto i=c.buildingInputs->find(size_t(f.owner));if(i==c.buildingInputs->end()||!i->second.hookIndustry)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        const auto building=c.buildings->find(size_t(f.owner));
        if(building==c.buildings->end())return OriginalBuildingUpdateBlocker::MissingContext;
        const uint8_t count=++i->second.hookIndustry->at(0x5c-4);
        // 416E32 compares the recounted byte with the installed limit at 847398.
        if(building->second.type==52&&count>1){f.action=4;f.hidden=1;}
    }
    c.stallHookOrdinal=0;++c.hookPreambleCalls;return OriginalBuildingUpdateBlocker::None;
}
// 4EA050 appends new figures to the existing tile list. Debris starts
// on its logical cell and can later be linked on its offset drawing cell.
inline bool originalBuildingAppendFigureToCell(OriginalBuildingUpdateContext& c,uint32_t cell,uint16_t slot){
    auto* link=&c.figureCellHeads->at(cell);
    std::set<size_t> seen;
    while(*link){
        if(*link>=c.figures->size()||!seen.insert(*link).second)return false;
        auto& prior=c.figures->at(*link);
        if(prior.cell!=cell&&originalFigureDrawCell(prior)!=cell)return false;
        link=&prior.next;
    }
    *link=slot;
    return true;
}
inline std::optional<size_t> originalBuildingAllocateService(OriginalBuildingUpdateContext& c,uint8_t type,uint8_t faction,int16_t x,int16_t y,uint8_t direction){
    if(!c.figures||c.figures->size()!=2000||!c.figureServices||!c.figureServices->allocationSerial||!c.cropBase||
        !c.figureCellHeads||c.figureCellHeads->size()!=51984||!c.figureStationary||!c.scenarioFigurePlacementCheck||*c.scenarioFigurePlacementCheck)return std::nullopt;
    if((type==45||type==46)&&(!c.figureServices->traderLedgers||!c.figureServices->traderLedgerCursor||
       *c.figureServices->traderLedgerCursor>=100))return std::nullopt;
    size_t slot=0;for(unsigned attempt=0;attempt<6&&!c.freeFigureSlots.empty();++attempt){const auto candidate=c.freeFigureSlots.front();c.freeFigureSlots.erase(c.freeFigureSlots.begin());
        if(attempt==5)break;if(candidate&&candidate<2000&&!c.figures->at(candidate).alive){slot=candidate;break;}}
    if(!slot)return size_t(0);
    //4C9250 reads84E798+40*type. These group IDs are executable metadata.
    const bool fireEffect=(type==1||type==2)&&c.disasters.has_value(); //4C92D0 skips speech for1/2.
    const bool animal=originalFigureWildlifeType(type); //84E798 metadata selects speech group -1.
    // 84E798+40*49 is -1 as well: the raft's 4C92F6..FE skips speech.
    const bool silent=type==49;
    const bool additional=c.additionalWalkers&&*c.additionalWalkers;
    const int speech=type==46?261:(type>=14&&type<=17)?256:type==44?272:(type==45||type==47)?262:type==28?271:type==39?275:additional&&type==23?259:additional&&type==29?273:additional&&type==27?277:additional&&type==30?263:additional&&type==31?264:
        additional&&type==33?270:additional&&(type==32||type==34)?276:
        (type==10||type==80||type==81||type==82||type==26||type==40||type==41||type==42||(type==24&&c.stallSuppliers&&*c.stallSuppliers)||(type==19&&c.industryCarts&&*c.industryCarts)||
         (type==21&&c.stationNetworkMode&&!*c.stationNetworkMode)||(additional&&(type==35||type==36)))?254:-1;
    if(!fireEffect&&!animal&&!silent&&(speech<0||!c.figureSpeechCounters||!c.figureSpeechCounts))return std::nullopt;
    const uint32_t divisor=(fireEffect||animal||silent)?1:c.figureSpeechCounts->at(unsigned(speech));if(!divisor||divisor>INT32_MAX)return std::nullopt;
    const int64_t cell=int64_t(*c.cropBase)+x+228LL*y;if(cell<0||cell>=51984)return std::nullopt;
    //4C9160+17 receives caller faction;represented faction+7A remains
    //the constructor0. The +15 constructor byte is not freeMovement+14.
    OriginalFigure f;const auto& prior=c.figures->at(slot);
    // 4E149E destroys the previous object and 4E18AF constructs a new one.
    // HYPOTHESIS(fresh-figure-heap-zero): the uninitialized effect payload in
    // that new allocation is zero. DATA1024 under the reference allocator
    // exhibited zero for all three zoom2 N32 allocations; real heap reuse is
    // unproved. An unset policy refuses, and false retains the older explicit
    // slot-payload fallback for callers testing that alternative.
    if(!fireEffect&&!silent){if(!c.freshFigureHeapZero)return std::nullopt;
        if(!*c.freshFigureHeapZero){f.effectKind=prior.effectKind;f.effectVariant=prior.effectVariant;f.effectFlags=prior.effectFlags;
            f.effectX=prior.effectX;f.effectY=prior.effectY;f.effectHeight=prior.effectHeight;
            f.effectVelocityX=prior.effectVelocityX;f.effectVelocityY=prior.effectVelocityY;f.effectVelocityZ=prior.effectVelocityZ;}}
    f.slot=slot;f.type=type;f.alive=1;f.direction=direction;f.progress=20;
    if(type==2)f.effectFrame=f.progress; //Figure+41 is both movement progress and flame animation.
    if(type==76)f.runtimeClass=OriginalFigureClass::Pheasant;
    if(type==44)f.runtimeClass=OriginalFigureClass::Emissary;
    (void)faction;
    f.x=f.priorX=f.homeX=f.destinationX=x;f.y=f.priorY=f.homeY=f.destinationY=y;f.cell=uint32_t(cell);
    f.subX=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(x))*20));f.subY=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(y))*20));
    f.allocationSerial=uint16_t((*c.figureServices->allocationSerial)++);c.allocationEvents.push_back({slot,f.allocationSerial});f.allocationPhase=f.allocationPhaseCopy=uint8_t(originalFigureRandomNext(*c.figureServices)&3);
    if(!fireEffect&&!animal&&!silent){auto& counter=c.figureSpeechCounters->at(unsigned(speech));c.figureSpeechChoices[slot]=originalBuildingSignedWord(uint16_t(counter%int32_t(divisor)));
        counter=originalBuildingAdd32(counter,1);}
    if(!originalBuildingAppendFigureToCell(c,uint32_t(cell),uint16_t(slot)))return std::nullopt;
    if(type==45||type==46){ //4E1968 ->5DBB90: allocate and clear the 88-byte trader ledger.
        auto& cursor=*c.figureServices->traderLedgerCursor;f.traderLedgerIndex=uint8_t(cursor);
        c.figureServices->traderLedgers->at(cursor)={};cursor=(cursor+1)%100;
    }
    c.figures->at(slot)=f;c.figureStationary->operator[](slot)=0;c.allocatedFigures.push_back(slot);
    c.highestFigureSlot=std::max(c.highestFigureSlot,slot);c.highestEverFigureSlot=std::max(c.highestEverFigureSlot,slot);return slot;
}
inline bool originalBuildingBeginServiceRoam(OriginalFigure& f,OriginalBuildingUpdateInputs& i,OriginalBuildingUpdateContext& c){
    if(!c.terrain||!c.terrainOwners||!c.terrainRandom||!c.buildingLinks||!c.activeSide||!c.figureServices)return false;
    OriginalFigureUpdateContext roam;roam.terrain=*c.terrain;roam.buildingOwners=*c.terrainOwners;roam.randomByte=*c.terrainRandom;
    roam.buildings=c.buildingLinks;roam.activeSide=c.activeSide;roam.services=c.figureServices;
    if(!originalFigureBeginRoam(f,roam))return false;c.figureServices=roam.services;i.direction=roam.buildings->at(size_t(f.owner)).roamDirection;return true;
}
// 5F03F0: callers select the house and offender; this does not perform 5F02C0's scan.
inline OriginalBuildingUpdateBlocker originalBuildingSpawnHouseOffender(size_t slot,unsigned type,OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs)return OriginalBuildingUpdateBlocker::MissingContext;
    const auto found=c.buildingInputs->find(slot);
    if(found==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::MissingContext;
    if(found->second.primaryFigure)return OriginalBuildingUpdateBlocker::None;
    if(type<14||type>17)return OriginalBuildingUpdateBlocker::InvalidState;
    if(!c.statistics||!c.statistics->religionBonusEnabled||
       (*c.statistics->religionBonusEnabled&&!c.statistics->religionBonus))return OriginalBuildingUpdateBlocker::MissingContext;
    if(*c.statistics->religionBonusEnabled&&*c.statistics->religionBonus==5)type=14;
    // Keep all allocator, tile-chain and roam writes transactional on a refusal.
    auto next=std::make_unique<OriginalBuildingUpdateContext>(c);
    auto& input=next->buildingInputs->at(slot);
    const auto id=originalBuildingAllocateService(*next,uint8_t(type),input.faction,input.roadX,input.roadY,4);
    if(!id)return OriginalBuildingUpdateBlocker::MissingContext;
    if(!*id){c.freeFigureSlots=std::move(next->freeFigureSlots);return OriginalBuildingUpdateBlocker::None;}
    if(!next->buildingLinks||!next->buildingLinks->count(slot))return OriginalBuildingUpdateBlocker::MissingContext;
    if(type==14&&(!next->figureModels||!next->figureModels->count(14)||next->figureModels->at(14)[15]==INT32_MIN))
        return OriginalBuildingUpdateBlocker::MissingContext;
    auto& f=next->figures->at(*id);f.action=6;f.owner=int16_t(input.identity);
    input.primaryFigure=int16_t(*id);next->buildingLinks->at(slot).primaryFigure=int16_t(*id);
    f.counter=int16_t((input.random&15)+10);
    if(!originalBuildingBeginServiceRoam(f,input,*next))return OriginalBuildingUpdateBlocker::MissingContext;
    f.roamSteps=0;
    if(type==14)f.roamLimit=originalFigureWord(int((int64_t(next->figureModels->at(14)[15])*96)%65536));
    // Preserve the building-map iterators held by the calling city scan.
    c.buildingInputs->at(slot)=input;c.buildingLinks->at(slot)=next->buildingLinks->at(slot);
    c.figures=std::move(next->figures);c.figureServices=std::move(next->figureServices);
    c.figureCellHeads=std::move(next->figureCellHeads);c.figureStationary=std::move(next->figureStationary);
    c.freeFigureSlots=std::move(next->freeFigureSlots);c.allocatedFigures=std::move(next->allocatedFigures);
    c.allocationEvents=std::move(next->allocationEvents);c.figureSpeechCounters=std::move(next->figureSpeechCounters);
    c.figureSpeechChoices=std::move(next->figureSpeechChoices);c.highestFigureSlot=next->highestFigureSlot;
    c.highestEverFigureSlot=next->highestEverFigureSlot;return OriginalBuildingUpdateBlocker::None;
}
//53166F reads1032658 after the four saved10AEE* dwords following
//criminalCount;both gates are serialized,not additional process premises.
inline bool originalBuildingSavedHookContext(const std::vector<uint8_t>& data,size_t terrain,OriginalBuildingUpdateContext& c){
    constexpr size_t countdown=original_save19::criminalCount+20;
    if(terrain>data.size()||original_save19::buildingDisabled+269>data.size()-terrain||countdown+4>data.size()-terrain)return false;
    c.walkersDisabled=data[terrain+original_save19::buildingDisabled+172]!=0;
    c.buildingHookCountdown=originalBuildingI32(detail::u32(data.data()+terrain+countdown));return true;
}
//5D5CE0 withdrawal selection: earliest stocked mode3 compartment,or0
//when a mode2 resource has not exceeded its limit. Never fit to stock totals.
inline std::optional<int> originalBuildingStorageExport(const OriginalFigureBuildingLink& b,const OriginalFigureGoodsServices& goods,int percent,bool needs){
    if(percent<50)return -1;if(!b.storage||!b.storagePolicy||*b.storagePolicy>=goods.policies.size())return std::nullopt;
    const auto& p=goods.policies[*b.storagePolicy];if(needs)for(unsigned r=1;r<29;++r)if(p.accept[r]==2){uint64_t amount=0;for(const auto& bay:*b.storage)if(bay.resource==r)amount+=bay.amount;if(int64_t(amount)<=p.limit[r])return 0;}
    for(const auto& bay:*b.storage)if((bay.resource||bay.amount)&&bay.resource<36&&p.accept[bay.resource]==3)return int(bay.resource);return -1;
}
//Storage+20=5D5350 ->+29C=556130/5D63C0/5DDD30. Closed
//negative candidate domain;positive supplier reservations retain refusal.
inline OriginalBuildingUpdateBlocker originalBuildingStorageHook(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,bool stationCargoDeniedHypothesis=false,bool playableStorage=false){
    auto& i=s.inputs;const auto type=s.building.type;
    if(!c.figures||!i.hookIndustry||!c.employmentModel||!c.employmentModel->count(type)||!c.buildingLinks||!c.goods||!c.buildingInputs)return OriginalBuildingUpdateBlocker::MissingContext;
    const auto slot=s.building.slot;auto link=c.buildingLinks->find(slot);if(link==c.buildingLinks->end())return OriginalBuildingUpdateBlocker::MissingContext;
    auto& b=link->second;
    std::array<bool,8> cargoPresent{};
    if(type==58)for(unsigned n=0;n<8;++n){const unsigned at=0x70+2*n-4;int16_t id=detail::i16(i.hookIndustry->data()+at);
        const auto live=originalBuildingHookFigure(id,21,slot,c);if(!live)return OriginalBuildingUpdateBlocker::MissingContext;cargoPresent[n]=*live;
        i.hookIndustry->at(at)=uint8_t(id);i.hookIndustry->at(at+1)=uint8_t(uint16_t(id)>>8);}
    if(type==53||type==54){auto present=originalBuildingHookFigure(i.primaryFigure,21,slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        for(unsigned off:{0x6au,0x6cu}){int16_t id=detail::i16(i.hookIndustry->data()+off-4);present=originalBuildingHookFigure(id,off==0x6a?22:21,slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
            i.hookIndustry->at(off-4)=uint8_t(id);i.hookIndustry->at(off-3)=uint8_t(uint16_t(id)>>8);}}
    if(i.operational<=0)i.roadFailure=2;
    const int required=i.laborDisabled?0:c.employmentModel->at(type),percent=required>0?int(i.workers)*100/required:0;
    if(type==58){if(percent<=32)return OriginalBuildingUpdateBlocker::None;}
    else if(type==53&&percent<50)return OriginalBuildingUpdateBlocker::None;
    if(!c.poolRoadSelected||!c.poolRoadSelected->count(slot))return OriginalBuildingUpdateBlocker::MissingContext;
    if(!c.poolRoadSelected->at(slot))return OriginalBuildingUpdateBlocker::None;
    // Manual pp. 59–60: Empty leaves the store on its own loaded cart,
    // even without an accepting target. HYPOTHESIS(storage-empty): one
    // available primary slot, one load, first stocked bay before Get.
    if(playableStorage&&(type==53||type==54)&&percent>=50&&b.storage&&b.storagePolicy&&
       *b.storagePolicy<c.goods->policies.size()){
        const auto& policy=c.goods->policies[*b.storagePolicy];
        for(const auto& bay:*b.storage){
            const auto r=bay.resource;
            if(!bay.amount||!originalStorageGetResource(type,r)||policy.accept[r]!=3)continue;
            if(i.primaryFigure||b.primaryFigure||i.operational<=0||b.alive!=1)return OriginalBuildingUpdateBlocker::None;
            const auto id=originalBuildingAllocateService(c,21,i.faction,i.roadX,i.roadY,4);
            if(!id)return OriginalBuildingUpdateBlocker::MissingContext;
            if(!*id)return OriginalBuildingUpdateBlocker::None;
            const auto amount=std::min(100u,bay.amount);
            const auto left=originalFigureStorageWithdraw(b,r,amount,true,*c.goods);
            if(!left||*left)return OriginalBuildingUpdateBlocker::MissingContext;
            auto& cart=c.figures->at(*id);
            cart.owner=int16_t(slot);cart.subtype=uint8_t(r);cart.amount=int16_t(amount);
            cart.action=storageEmptyWaiting;cart.stationary=1;
            i.primaryFigure=b.primaryFigure=int16_t(*id);
            if(s.building.imageInputs)s.building.imageInputs->compartments=b.storage;
            return OriginalBuildingUpdateBlocker::None;
        }
    }
    if(type==58)i.available=1; //5DDD30 writes byte+48,427EC3 wire66.
    if(type==54){
        if(!b.storage)return OriginalBuildingUpdateBlocker::MissingContext;
        const int16_t exporter=detail::i16(i.hookIndustry->data()+0x6a-4);
        if(!exporter&&percent){c.storageSupplierMismatch[slot]=0;
            //5D5DB0 scans source stock against accepting industry's policy.
            //Every positive158/service/network branch remains explicitly refused.
            for(const auto& bay:*b.storage)if(bay.resource&&bay.amount&&!c.goods->unavailable[bay.resource]){
                for(const auto& e:*c.buildingInputs){const auto& target=e.second;const auto targetType=c.buildings->at(e.first).type;
                    if((target.alive==1||target.alive==3)&&target.workers&&target.enabled&&
                       ((targetType==43&&bay.resource==18)||(targetType==44&&bay.resource==14)||
                        // HYPOTHESIS(jade-warehouse-supplier): admit only the
                        // playable studio's catalog input to the existing type22 route.
                        (playableStorage&&targetType==46&&bay.resource==originalDynastyWorkshopInput(46))||
                        (targetType==47&&bay.resource==12)||((targetType==125||targetType==219||targetType==226)&&target.model==int(bay.resource)))&&target.stock<400)
                        return OriginalBuildingUpdateBlocker::BuildingVirtual20;}}}
        const auto output=originalBuildingStorageExport(b,*c.goods,percent,true);if(!output)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*output>0||*output==0)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==53){
        if(!b.storage||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& policy=c.goods->policies[*b.storagePolicy];
        //5D4B10 queries suppliers only for listed mode2 resources below limit.
        for(unsigned r=1;r<10;++r)if(policy.accept[r]==2){uint64_t stock=0;for(const auto& bay:*b.storage)if(bay.resource==r)stock+=bay.amount;
            if(stock>=unsigned(std::max(0,int(policy.limit[r]))))continue;
            for(const auto& entry:*c.buildingLinks)if(entry.first!=slot&&entry.second.type!=193&&entry.second.storage&&(entry.second.alive==1||entry.second.alive==3))for(const auto& bay:*entry.second.storage)if(bay.resource==r&&bay.amount)return OriginalBuildingUpdateBlocker::BuildingVirtual20;}
        const auto output=originalBuildingStorageExport(b,*c.goods,percent,true);if(!output)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*output>0)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==58){ //5DDD30 iterates partner's eight buy/sell resources.
        if(!c.trade||i.model<0||i.model>=22||!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& partner=c.trade->partners[size_t(i.model)];const auto& policy=c.goods->policies[*b.storagePolicy];
        unsigned ordinal=0;for(unsigned r=0;r<29;++r)if(std::find(partner.buys.begin(),partner.buys.end(),r)!=partner.buys.end()||std::find(partner.sells.begin(),partner.sells.end(),r)!=partner.sells.end()){
            if(!r)continue;if(ordinal>=8)return OriginalBuildingUpdateBlocker::InvalidState;const bool present=cargoPresent[ordinal++];if(present)continue;
            int32_t stock=0;if(!b.storage)return OriginalBuildingUpdateBlocker::MissingContext;for(const auto& bay:*b.storage)if(bay.resource==r)stock=originalBuildingAdd32(stock,originalBuildingI32(bay.amount));
            // 5DE0D0 -> 5D5300 checks for a consumer or storage before dispatch.
            // HYPOTHESIS(station-outbound-warehouse): bind the staffed same-network
            // warehouse with room for a full load. Its actual recipient is chosen
            // later by 4E3840, which may prefer a workshop.
            // HYPOTHESIS(station-jade): only active land imports of whole
            // jade loads; never bind a direct workshop delivery for this cart.
            const bool jade=playableStorage&&r==17&&stock%100==0&&
                std::find(partner.sells.begin(),partner.sells.end(),r)!=partner.sells.end();
            if(stationCargoDeniedHypothesis&&policy.trade[r]==5&&(r==14||r==20||jade)&&stock>0&&
               !c.goods->unavailable[r]&&c.stationNetworkMode&&!*c.stationNetworkMode){
                const bool hasWarehouse=std::any_of(c.buildingLinks->begin(),c.buildingLinks->end(),[&](const auto& entry){
                    const auto& target=entry.second;
                    return originalStationWarehouseReady(target,*c.goods,b.category,r,400);
                });
                if(hasWarehouse){
                    const auto id=originalBuildingAllocateService(c,21,i.faction,b.roadX,b.roadY,4);
                    if(!id)return OriginalBuildingUpdateBlocker::MissingContext;
                    if(!*id)continue;
                    auto& cart=c.figures->at(*id);cart.owner=int16_t(slot);cart.subtype=uint8_t(r);
                    cart.action=r==20?15:14;cart.amount=int16_t(std::min(400,stock));cart.effectAnimation=int32_t(ordinal-1);
                    const auto remaining=originalFigureStorageWithdraw(b,r,unsigned(cart.amount),true,*c.goods);
                    if(!remaining||*remaining)return OriginalBuildingUpdateBlocker::MissingContext;
                    const unsigned offset=0x70+2*(ordinal-1)-4;
                    i.hookIndustry->at(offset)=uint8_t(*id);i.hookIndustry->at(offset+1)=uint8_t(*id>>8);
                    b.cargoFigures[ordinal-1]=int16_t(*id);
                    if(s.building.imageInputs)s.building.imageInputs->compartments=b.storage;
                    continue;
                }
            }
            // HYPOTHESIS(station-cargo-permission-denied): unbound partner
            // permission 443BA0/443C00 rejects otherwise eligible dispatches.
            if(policy.trade[r]==5||policy.trade[r]==6){if(stock>0&&!c.goods->unavailable[r]&&!stationCargoDeniedHypothesis)return OriginalBuildingUpdateBlocker::BuildingVirtual20;}
            if(policy.trade[r]==7&&stock<policy.limit[r]){
                // HYPOTHESIS(station-import-resource-19): the observed resource-19
                // importer uses the same source search and dispatch as resource 25.
                if((r==19||r==24||r==25)&&c.stationNetworkMode&&!*c.stationNetworkMode&&c.movement&&c.cropBase){
                    const auto source=originalFigureStationImportSource(*c.buildingLinks,*c.goods,*c.movement,c.roadNetworks,*c.cropBase,slot,r);
                    if(source&&*source){const auto allocated=originalBuildingAllocateService(c,21,i.faction,b.roadX,b.roadY,4);
                        if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)continue;
                        auto& f=c.figures->at(*allocated);f.owner=int16_t(slot);f.resource=uint8_t(r);f.action=r==25?14:6;f.effectAnimation=int32_t(ordinal-1);
                        const unsigned offset=0x70+2*(ordinal-1)-4;i.hookIndustry->at(offset)=uint8_t(*allocated);
                        i.hookIndustry->at(offset+1)=uint8_t(*allocated>>8);b.cargoFigures[ordinal-1]=int16_t(*allocated);continue;}}
                for(const auto& e:*c.buildingLinks)if(e.first!=slot&&e.second.type!=193&&e.second.storage)for(const auto& bay:*e.second.storage)if(bay.resource==r&&bay.amount&&!stationCargoDeniedHypothesis)return OriginalBuildingUpdateBlocker::BuildingVirtual20;}}
        return OriginalBuildingUpdateBlocker::None;
    }
    return OriginalBuildingUpdateBlocker::BuildingVirtual20;
}
//541220 storage-resource arm (descriptor+18=1). Goods registry order,
//Chebyshev<40,positive availability/distance,policy9/7 andunavailable
//precede a fresh5B1080 mask10C flood. Strict minimum wins;no RNG.
inline OriginalBuildingUpdateBlocker originalBuildingStallSupplier(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,unsigned resource,bool singleMillFoodHypothesis=false,const CityStockpiles& stockpiles={},const CityStockpiles& foodStockpiles={},bool silkStockpiled=false,uint32_t finishedHolds=0){
    if(!c.stallSuppliers||!*c.stallSuppliers)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    if(!c.goodsRecords||!c.goods||!c.buildingLinks||!c.buildings||!c.buildingInputs||!c.movement||!c.cropBase||!c.stallHookRoadAccess||!c.stallHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
    const auto descriptor=originalMarketStallDescriptor(s.building.type);
    if(!descriptor||descriptor->resource!=resource||!s.inputs.parentSlot)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    if(!c.buildingLinks->count(*s.inputs.parentSlot))return OriginalBuildingUpdateBlocker::MissingContext;
    auto& parent=c.buildingLinks->at(*s.inputs.parentSlot);const auto& road=c.stallHookRoadAccess->at(s.building.slot);
    if(cityStockpiled(stockpiles,resource,silkStockpiled,finishedHolds)){
        s.inputs.spawnCounter=0;++c.stallSupplierCalls;
        return OriginalBuildingUpdateBlocker::None;
    }
    // 544030 and 5440E0 enumerate food stock at live mills after a miss.
    // If every such compartment is empty, both sums are zero and 540E33
    // writes status 1 without choosing a supplier or evaluating food grades.
    if(resource==28&&std::all_of(c.buildingLinks->begin(),c.buildingLinks->end(),[](const auto& row){
        const auto& mill=row.second;
        if(mill.type!=53||(mill.alive!=1&&mill.alive!=3))return true;
        return mill.storage&&std::none_of(mill.storage->begin(),mill.storage->end(),[](const auto& bay){
            return bay.resource>=1&&bay.resource<=9&&bay.amount!=0;
        });
    })){
        s.inputs.spawnCounter=0;s.inputs.supplierStatus=1;++c.stallSupplierCalls;
        return OriginalBuildingUpdateBlocker::None;
    }
    std::vector<size_t> candidates;bool selectedFoodGrade=false,belowFoodFloor=false;
    for(size_t n=1;n<c.goodsRecords->size();++n){const auto& g=c.goodsRecords->at(n);if(!g.alive||!g.owner)continue;
        if(g.owner<0||!c.buildingLinks->count(size_t(g.owner))||!c.buildings->count(size_t(g.owner)))return OriginalBuildingUpdateBlocker::InvalidState;
        const auto& b=c.buildingLinks->at(size_t(g.owner));
        if(b.alive!=1||!b.roadAccess||b.roadDistance<=0)continue;
        if(resource==28){
            if(b.type!=53)continue;
            if(!singleMillFoodHypothesis||!c.scenarioFoodOverride)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            if(*c.scenarioFoodOverride||b.category!=s.inputs.network)continue;
            const auto& f=c.buildings->at(size_t(g.owner));if(std::max(std::abs(int(s.building.x)-int(f.x)),std::abs(int(s.building.y)-int(f.y)))>=40)continue;
            if(!b.storage||!parent.storagePolicy||*parent.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MissingContext;
            bool anyFood=false,heldFood=false;unsigned varieties=0;
            for(unsigned r=1;r<=7;++r){int32_t stock=0;for(const auto& bay:*b.storage)if(bay.resource==r)stock=originalBuildingAdd32(stock,originalBuildingI32(bay.amount));
                anyFood|=stock!=0;
                if(cityFoodStockpiled(foodStockpiles,r)){heldFood|=stock>0;continue;}
                if(!c.goods->unavailable[r]&&stock>=100)++varieties;}
            if(!anyFood)continue;
            candidates.push_back(size_t(g.owner));selectedFoodGrade=varieties>0;
            // Preserve the candidate set (and multi-mill refusal) but
            // never dispatch just because held ingredients fill a mill.
            if(heldFood&&!varieties)belowFoodFloor=true;
            // HYPOTHESIS(common-market-food-floor): check distinct full
            // loads before dispatch AND re-evaluate at pickup. Keep the
            // existing multi-candidate refusal below, even if one is poor.
            if(parent.type==59&&parent.marketFoodPolicy&&parent.marketFoodGrade&&
               *parent.marketFoodGrade>=1&&*parent.marketFoodGrade<=*parent.marketFoodPolicy&&
               *parent.marketFoodPolicy<=3&&(*parent.marketFoodGrade>1||*parent.marketFoodPolicy<3)){
                belowFoodFloor=std::any_of(c.buildingLinks->begin(),c.buildingLinks->end(),[&](const auto& row){
                    return row.first!=size_t(g.owner)&&row.second.type==53&&(row.second.alive==1||row.second.alive==3);
                })||std::any_of(b.storage->begin(),b.storage->end(),[&](const auto& bay){
                    return bay.amount&&bay.resource>=1&&bay.resource<=9&&(bay.resource>=8||c.goods->unavailable[bay.resource]);
                })||varieties<unsigned(*parent.marketFoodGrade);
            }
            continue;
        }
        if(b.type!=54&&b.type!=56&&b.type!=58)continue;
        const auto& f=c.buildings->at(size_t(g.owner));if(std::max(std::abs(int(s.building.x)-int(f.x)),std::abs(int(s.building.y)-int(f.y)))>=40)continue;
        if(c.goods->unavailable[resource])continue;if(!b.storage||n>=c.goods->policies.size()||!parent.marketStorage)return OriginalBuildingUpdateBlocker::MissingContext;
        int64_t stock=0,parentStock=0;for(const auto& bay:*b.storage)if(bay.resource==resource)stock+=bay.amount;
        for(const auto& bay:*parent.marketStorage)if(bay.resource==resource)parentStock+=bay.amount;
        const auto& policy=c.goods->policies[n];if(stock<=0||policy.accept[resource]==9||(b.type!=54&&policy.trade[resource]==7)||parentStock>=20000)continue;
        candidates.push_back(size_t(g.owner));}
    size_t selected=0;
    // 541375 skips mills at distance 40 and beyond before adding a grade candidate.
    if(resource==28&&!candidates.empty()){
        // HYPOTHESIS(single-mill-food-qualifies): 544480 accepts grade 1
        // when one Mill meets the cited 541220 gates and has >=100 available
        // food. Higher common-market floors are checked above.
        if(candidates.size()==1&&belowFoodFloor){
            s.inputs.spawnCounter=0;s.inputs.supplierStatus=1;++c.stallSupplierCalls;
            return OriginalBuildingUpdateBlocker::None;
        }
        if(candidates.size()!=1||!selectedFoodGrade||!parent.storagePolicy||
           c.goods->policies[*parent.storagePolicy].limit[28]<=0)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    }
    s.inputs.spawnCounter=0;++c.stallSupplierCalls;
    if(!candidates.empty()){
        if(c.movement->cells.size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        const int64_t start=int64_t(*c.cropBase)+road.x+228LL*road.y;if(start<0||start>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        std::vector<uint32_t> distance(51984);std::vector<size_t> queue{size_t(start)};distance[size_t(start)]=1;
        for(size_t head=0;head<queue.size();++head){const size_t cell=queue[head];for(int delta:{-228,1,228,-1}){const int64_t at=int64_t(cell)+delta;if(at<0||at>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
            if(!distance[size_t(at)]&&(c.movement->cells[size_t(at)]&0x10c)){distance[size_t(at)]=distance[cell]+1;queue.push_back(size_t(at));}}}
        uint32_t best=9999;for(const auto slot:candidates){const auto& b=c.buildingLinks->at(slot);const int64_t cell=int64_t(*c.cropBase)+b.roadX+228LL*b.roadY;if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
            const uint32_t d=distance[size_t(cell)];if(d&&d<best){best=d;selected=slot;}}}
    if(!selected){
        // HYPOTHESIS(stall-supplier-trade-stock-status): 544190 reports
        // available goods in trading stations even when no warehouse qualifies.
        // Verify the other descriptor kinds and the unavailable-resource path.
        const uint32_t tradeStock=c.goods->trade7[resource]+c.goods->trade5[resource];
        s.inputs.supplierStatus=!c.goods->unavailable[resource]&&tradeStock?2:c.goods->unavailable[resource]?3:1;
        return OriginalBuildingUpdateBlocker::None;}

    s.inputs.supplierStatus=0;const auto allocated=originalBuildingAllocateService(c,24,s.inputs.faction,road.x,road.y,0);
    if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)return OriginalBuildingUpdateBlocker::None;
    auto& f=c.figures->at(*allocated);f.action=6;f.owner=int16_t(s.building.slot);f.delivery=int16_t(selected);s.inputs.word30=int16_t(*allocated);
    // 540D00 reads the selected stall descriptor's +30 speech group.
    const unsigned group=resource==28?266:descriptor->speech; // Preserve the existing food-grade speech path.
    if(!c.figureSpeechCounters||!c.figureSpeechCounts||!c.figureSpeechCounts->at(group)||c.figureSpeechCounts->at(group)>INT32_MAX)return OriginalBuildingUpdateBlocker::MissingContext;
    auto& speech=c.figureSpeechCounters->at(group);
    c.figureSpeechChoices[*allocated]=originalBuildingSignedWord(uint16_t(speech%int32_t(c.figureSpeechCounts->at(group))));speech=originalBuildingAdd32(speech,1);
    c.supplierRequests[*allocated]={descriptor->category,-1,-1,-1,-1,-1,-1}; //544390 first eligible category,not array[category].
    // 540D24..3D copies these dwords to Figure+AC..C4. The same bytes
    // are exposed by Figure7 as threat/herd fields and projectile words.
    f.threat=uint32_t(c.supplierRequests[*allocated][0]);f.projectileDistance=int16_t(f.threat);f.projectileStartHeight=0;
    f.threatDistance=UINT32_MAX;f.projectileTargetHeight=f.projectileEndHeight=-1;
    f.herdTarget=f.herdDistance=UINT32_MAX;
    if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(selected))return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& destination=c.poolHookRoadAccess->at(selected);if(destination.selected){f.destinationX=destination.x;f.destinationY=destination.y;}
    else{f.action=7;f.destinationX=f.x;f.destinationY=f.y;}
    return OriginalBuildingUpdateBlocker::None;
}
//541B80->540B40;the parent-specific road query5409D0 preserves the
//candidate's network write even when another ranked exit wins.
inline OriginalBuildingUpdateBlocker originalBuildingStallHook(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,bool singleMillFoodHypothesis=false,const CityStockpiles& stockpiles={},const CityStockpiles& foodStockpiles={},bool silkStockpiled=false,uint32_t finishedHolds=0){
    auto& i=s.inputs;
    if(!i.parentSlot||!c.buildingInputs||!c.buildings||!c.buildingInputs->count(*i.parentSlot)||!c.buildings->count(*i.parentSlot)||
        !c.terrain||!c.terrainOwners||!c.cropBase||c.roadNetworks.size()!=51984||c.terrain->size()!=51984||c.terrainOwners->size()!=51984)return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& parent=c.buildingInputs->at(*i.parentSlot);if(parent.operational<=0)i.roadFailure=2;
    c.stallHookOrdinal=originalBuildingAdd32(c.stallHookOrdinal,1);
    if(!s.building.imageInputs)return OriginalBuildingUpdateBlocker::InvalidState;
    const uint32_t origin=s.building.imageInputs->gridIndex;int rank=12;size_t chosen=0;
    for(int delta:{-228,-227,-226,3,231,459,686,685,684,455,227,-1}){const int64_t cell=int64_t(origin)+delta;if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        unsigned owner=c.terrainOwners->at(size_t(cell));if(!owner)continue;
        auto candidate=c.buildings->find(owner);if(candidate==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
        if(candidate->second.type==71){const auto child=c.buildingInputs->find(owner);if(child==c.buildingInputs->end()||!child->second.parentSlot)return OriginalBuildingUpdateBlocker::MissingContext;owner=*child->second.parentSlot;candidate=c.buildings->find(owner);if(candidate==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;}
        if(owner!=*i.parentSlot)continue;
        if(candidate->second.type!=59&&candidate->second.type!=60)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        if(c.terrain->at(size_t(cell))&0x40)continue; //503700 true,540A70 excludes road-owned cells.
        const auto& market=candidate->second;if(!market.imageInputs||!market.imageInputs->marketOrientation)return OriginalBuildingUpdateBlocker::MissingContext;
        const bool rotation=*market.imageInputs->marketOrientation==1;if(*market.imageInputs->marketOrientation>1)return OriginalBuildingUpdateBlocker::InvalidState;
        const int x=int(cell%228)-int(*c.cropBase%228),y=int(cell/228)-int(*c.cropBase/228);
        int ex=int(market.x)+(rotation?3:0),ey=int(market.y)+(rotation?0:3);
        const int far=market.type==60?5:3;
        const int fx=int(market.x)+(rotation?3:far),fy=int(market.y)+(rotation?far:3);
        if(std::abs(x-fx)+std::abs(y-fy)<std::abs(x-ex)+std::abs(y-ey)){ex=fx;ey=fy;}
        const uint64_t exit=uint64_t(*c.cropBase)+ex+228u*ey;if(exit>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        i.network=c.roadNetworks[size_t(exit)];const auto found=std::find(c.rankedNetworks.begin(),c.rankedNetworks.end(),i.network);
        const int r=found==c.rankedNetworks.end()?11:int(found-c.rankedNetworks.begin());if(r<rank){rank=r;chosen=size_t(exit);}}
    if(rank==12)return OriginalBuildingUpdateBlocker::None;
    if(!c.stallHookRoadAccess)c.stallHookRoadAccess.emplace();c.stallHookRoadAccess->operator[](s.building.slot)={0,int16_t((chosen-*c.cropBase)%228),int16_t((chosen-*c.cropBase)/228),std::nullopt,true};
    if(!c.employmentModel||!c.employmentModel->count(s.building.type))return OriginalBuildingUpdateBlocker::MissingContext;
    const int required=i.laborDisabled?0:c.employmentModel->at(s.building.type),percent=required>0?int(i.workers)*100/required:0;
    if(percent<1)return OriginalBuildingUpdateBlocker::None;const unsigned limit=percent>=100?2:percent>=75?3:percent>=50?4:percent>=25?5:10;
    if(++i.spawnCounter<=limit)return OriginalBuildingUpdateBlocker::None;
    if(!c.goods||!c.buildingLinks||!c.buildingLinks->count(*i.parentSlot))return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& parentLink=c.buildingLinks->at(*i.parentSlot);if(!parentLink.storagePolicy||*parentLink.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MissingContext;
    const auto descriptor=originalMarketStallDescriptor(s.building.type);
    if(!descriptor)return OriginalBuildingUpdateBlocker::InvalidState;
    const unsigned resource=descriptor->resource;if(c.goods->policies[*parentLink.storagePolicy].accept[resource]==1)return OriginalBuildingUpdateBlocker::None;
    if(i.word30){if(!c.figures||i.word30<0||size_t(i.word30)>=c.figures->size())return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& f=c.figures->at(size_t(i.word30));if(f.alive!=1||f.type!=24)i.word30=0;return OriginalBuildingUpdateBlocker::None;}
    if(!c.monthPart)return OriginalBuildingUpdateBlocker::MissingContext;
    if(c.stallHookOrdinal%4!=int(*c.monthPart%4))return OriginalBuildingUpdateBlocker::None;
    //540970 ->Market+2D8=546C40 returns the indexed saved bay.
    //540710 resource28 uses400;all other descriptor resources use200.
    if(!parentLink.marketStorage||!i.stallResourceIndex||*i.stallResourceIndex<0||size_t(*i.stallResourceIndex)>=parentLink.marketStorage->size())return OriginalBuildingUpdateBlocker::MissingContext;
    if(parentLink.marketStorage->at(size_t(*i.stallResourceIndex)).amount>=(resource==28?400u:200u))return OriginalBuildingUpdateBlocker::None;
    //Remaining nonzero-road branch needs the parent's descriptor policy and
    //supplier reservation service;do not infer its result from total market stock.
    return originalBuildingStallSupplier(s,c,resource,singleMillFoodHypothesis,stockpiles,foodStockpiles,silkStockpiled,finishedHolds);
}
//5AEA60/5AEB60/5AEBB0 FIFO flood,mask13D. Unlike the road-refresh
//flood this admits crop-owned10000000 cells and excludes other such owners.
inline std::optional<std::vector<uint32_t>> originalBuildingCropDistances(const OriginalBuildingUpdateInputs& i,const OriginalBuildingUpdateContext& c){
    if(!c.movement||c.movement->cells.size()!=51984||!c.terrain||c.terrain->size()!=51984||!c.terrainOwners||c.terrainOwners->size()!=51984||!c.buildings||!c.cropBase)return std::nullopt;
    const int64_t start=int64_t(*c.cropBase)+i.roadX+228LL*i.roadY;if(start<0||start>=51984)return std::nullopt;
    std::vector<uint32_t> distance(51984);std::vector<uint32_t> queue{uint32_t(start)};distance[size_t(start)]=1;
    for(size_t head=0;head<queue.size();++head){const size_t cell=queue[head];for(int delta:{-228,1,228,-1}){const int64_t next=int64_t(cell)+delta;
        if(next<0||next>=51984)return std::nullopt;const size_t at=size_t(next);if(distance[at]||!(c.movement->cells[at]&0x13d))continue;
        if(c.terrain->at(at)&0x10000000){const auto owner=c.buildings->find(c.terrainOwners->at(at));if(owner==c.buildings->end())continue;const auto type=owner->second.type;if(!(type>=194&&type<=199)&&!(type>=26&&type<=28))continue;}
        distance[at]=distance[cell]+1;queue.push_back(uint32_t(at));}}
    return distance;
}
// 4C5780 keeps a cursor at the last insertion. Walking backward stops at
// an equal score and inserts after it; walking forward stops at an equal
// score and inserts before it. Thus ties do not have a stable global order.
inline std::vector<std::pair<int32_t,size_t>> originalBuildingRankCropCandidates(
    const std::vector<std::pair<int32_t,size_t>>& input){
    std::vector<std::pair<int32_t,size_t>> ranked;size_t cursor=0;
    for(const auto& item:input){size_t at=0;
        if(!ranked.empty()){
            if(item.first<=ranked[cursor].first){at=cursor+1;while(at&&item.first<ranked[at-1].first)--at;}
            else{at=cursor;while(at<ranked.size()&&item.first>ranked[at].first)++at;}}
        ranked.insert(ranked.begin()+at,item);cursor=at;}
    return ranked;
}
//4C3550->4C36A0/4C3980. Exact saved counter limits and ordered
//field ranking;positive constructor766DA0 explicitly requires wallClock.
inline OriginalBuildingUpdateBlocker originalBuildingCropDispatch(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,int percent){
    auto& i=s.inputs;const auto type=s.building.type;
    if(!i.cropWorkers||!c.cropDispatchModel||!c.buildingInputs||!c.buildings||!c.unavailableResources||!c.month||!c.cropBase)return OriginalBuildingUpdateBlocker::MissingContext;
    // HYPOTHESIS(dynasty-orchard-runtime): reuse the Silkworm Shed's
    // dispatch quotas and harvest-to-cart flow with 4C3440's orchard pair.
    const auto& model=*c.cropDispatchModel;int harvest=model[originalOrchardShed(type)?1:type==192?2:0],grow=model[originalOrchardShed(type)?4:type==192?5:3];
    if(percent<100){if(percent>=75){harvest=originalBuildingI32(uint32_t(harvest)*3)/4;grow=std::max(1,originalBuildingI32(uint32_t(grow)*3)/4);}
        else if(percent>=50){harvest/=2;grow=std::max(1,grow/2);}else if(percent>=25){harvest/=4;grow=std::max(1,originalBuildingI32(uint32_t(grow)*3)/4);}else harvest=grow=0;}
    const auto distance=originalBuildingCropDistances(i,c);if(!distance)return OriginalBuildingUpdateBlocker::MissingContext;
    if(!c.cropDispatchRadius)return OriginalBuildingUpdateBlocker::MissingContext;
    const int radius=originalOrchardShed(type)?3:c.cropDispatchRadius->at(type==192?0:1); // 84C550
    if(radius<0||radius>228||s.building.size>6)return OriginalBuildingUpdateBlocker::InvalidState;
    const auto compatible=[&](uint16_t t){return originalOrchardShed(type)?t==type-211:type==192?t==194:t>=195&&t<=199;};
    constexpr unsigned resources[]={7,5,6,3,1};
    for(unsigned pass=0;pass<2;++pass){const int wanted=pass?grow:harvest,current=i.cropWorkers->at(pass);if(wanted==current)continue;
        if(wanted<0||current<0||wanted>1000||current>1000)return OriginalBuildingUpdateBlocker::InvalidState;
        std::vector<std::pair<int32_t,size_t>> candidates;
        for(auto& e:*c.buildingInputs){auto& field=e.second;const auto& b=c.buildings->at(e.first);if(field.alive!=1||!compatible(b.type)||!field.industry||!field.enabled||!b.imageInputs)continue;
            const unsigned resource=originalOrchardField(b.type)?originalOrchardResource(b.type):b.type==194?19:resources[b.type-195];if(c.unavailableResources->at(resource))continue;
            const auto cell=b.imageInputs->gridIndex;if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
            if(!distance->at(cell))continue;
            const bool ready=(originalBuildingCropFlags(field)&0x8000)!=0;
            // 4C022F clears empty reachable harvest fields before 4C0243
            // checks the farm radius for nonempty candidates.
            if(!pass){if(!ready)continue;const int progress=detail::i16(field.industry->data());if(!progress){originalBuildingSetCropFlags(field,uint16_t(originalBuildingCropFlags(field)&0x7fff));continue;}}
            const int dx=int(b.x)-int(s.building.x),dy=int(b.y)-int(s.building.y);
            if((std::abs(dx)>radius&&std::abs(dx-int(s.building.size)+1)>radius)||(std::abs(dy)>radius&&std::abs(dy-int(s.building.size)+1)>radius))continue;
            if(!pass){const int progress=detail::i16(field.industry->data());if(field.primaryFigure)continue;const auto ratio=originalBuildingRatio(progress,10000);if(!ratio)return OriginalBuildingUpdateBlocker::InvalidState;
                candidates.emplace_back(originalBuildingAdd32((100-*ratio)>>1,int32_t(distance->at(cell))),e.first);}
            else{const auto season=originalFigureCropInSeason(b.type,int32_t(*c.month));if(!season)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
                if(ready||!*season||field.primaryFigure)continue;if(!c.cropFestival||!c.cycleTail||c.cycleTail->cropQuality.size()!=51984)return OriginalBuildingUpdateBlocker::MissingContext;
                const int quality=*c.cropFestival?100:std::min(100,int(c.cycleTail->cropQuality[cell]));
                candidates.emplace_back(originalBuildingAdd32((originalBuildingCropFlags(field)&255)/2+100-quality,int32_t(distance->at(cell))),e.first);}}
        candidates=originalBuildingRankCropCandidates(candidates);
        // HYPOTHESIS(silkworm-grow-multiplier): index 7 follows the crop model layout; verify 4C3980.
        const int multiplier=model[originalOrchardShed(type)?(pass?7:10):type==192?(pass?8:11):(pass?6:9)];if(multiplier<0||multiplier>100)return OriginalBuildingUpdateBlocker::InvalidState;
        const int candidateLimit=pass?std::min(wanted*multiplier,model[12]):wanted*multiplier;
        if(candidateLimit<0)return OriginalBuildingUpdateBlocker::InvalidState;
        if(candidates.size()>size_t(candidateLimit))candidates.resize(size_t(candidateLimit));
        int remaining=wanted-current;if(remaining<=0||candidates.empty())continue;
        const int stride=std::max(pass? -1:0,int(candidates.size())/remaining-1);int skip=0,group=0;size_t previousFarmer=0;
        for(const auto& candidate:candidates){auto& target=c.buildingInputs->at(candidate.second);
            if(!c.cropServices)return OriginalBuildingUpdateBlocker::MissingContext;const auto targetType=c.buildings->at(candidate.second).type;
            if(c.cropServices->disabled[targetType]||(!pass&&i.stock>=400))continue;
            if(skip){--skip;target.primaryFigure=int16_t(previousFarmer);continue;} //4C3834/4C3AFE reuse the latest allocated figure.
            if(i.cropWorkers->at(pass)>=wanted)break;
            const auto allocated=originalBuildingAllocateService(c,26,i.faction,i.roadX,i.roadY,0);if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)continue;
            //766DA0 follows successful allocation;an exhausted FIFO consumes
            //no wall time. The public copied-context API keeps refusal atomic.
            std::optional<uint32_t> farmerClock=c.wallClock;
            if(c.farmerClockReads){if(c.farmerClockCursor>=c.farmerClockReads->size()||
                    c.farmerClockReads->at(c.farmerClockCursor).first!=uint8_t(pass?1:2))return OriginalBuildingUpdateBlocker::FarmerWallClock;
                farmerClock=c.farmerClockReads->at(c.farmerClockCursor++).second;}
            else if(c.farmerClockSample)farmerClock=c.farmerClockSample(uint8_t(pass?1:2));
            if(!farmerClock)return OriginalBuildingUpdateBlocker::FarmerWallClock;
            const size_t farmer=*allocated;previousFarmer=farmer;auto& f=c.figures->at(farmer);f.action=pass?6:10;f.owner=int16_t(s.building.slot);f.counter=originalBuildingSignedWord(uint16_t(group*10));
            f.stationary=uint8_t(pass?1:2); //4C38A9/4C3B73 write Figure+89.
            c.farmerTasks[farmer]=uint8_t(pass?1:2);
            const uint32_t seed=*farmerClock+(uint32_t(i.fireDirection)+uint32_t(farmer))*16u;
            f.variant=int16_t(((seed*1664525u+1013904223u)>>4)%4);++group;++i.cropWorkers->at(pass);
            skip=std::min(multiplier-1,remaining==1?multiplier-1:stride);--remaining;target.primaryFigure=int16_t(farmer);}
    }
    //4C4B90 iterates saved bays after both farmer passes. A live cart
    //returns at the first bay below400;stocked bays require cart creation.
    if(type==193){if(!i.cropBays)return OriginalBuildingUpdateBlocker::MissingContext;
        for(auto& bay:*i.cropBays){const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*present&&bay.amount<400)break;
            if(!bay.resource||bay.amount<100)continue;
            if(!c.industryCarts||!*c.industryCarts)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot)||bay.resource>=36)return OriginalBuildingUpdateBlocker::MissingContext;
            const uint32_t debit=bay.amount>=400?400:100;const uint32_t amount=i.upgrade?std::max(400u,debit*4):debit;
            i.upgrade=0; //4C4CA9..CC clears before attempting allocation.
            const auto& road=c.poolHookRoadAccess->at(s.building.slot);
            const auto allocated=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
            if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)continue;
            auto& f=c.figures->at(*allocated);f.action=6;f.subtype=uint8_t(bay.resource);bay.amount-=debit;
            if(!bay.amount)bay.resource=0;f.owner=int16_t(s.building.slot);i.primaryFigure=int16_t(*allocated);
            f.counter=30;f.amount=int16_t(amount);
            if(f.subtype==10||f.subtype==18||f.subtype==20)f.action=17;
            else if(f.subtype==11||(f.subtype>=14&&f.subtype<=17)||f.subtype==21||f.subtype==23||(f.subtype>=25&&f.subtype<=27))f.action=21;
        }
        ++c.cropDispatchCalls;return OriginalBuildingUpdateBlocker::None;}
    {const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        if((!*present&&i.stock>99)||i.stock>399){ // 4C5175..52B8, single crop hold.
            if(!c.industryCarts||!*c.industryCarts)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
            const int debit=i.stock>=400?400:100;const int amount=i.upgrade?std::max(400,debit*4):debit;
            i.upgrade=0;
            const auto& road=c.poolHookRoadAccess->at(s.building.slot);
            const auto allocated=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
            if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*allocated){auto& f=c.figures->at(*allocated);f.action=6;f.subtype=originalOrchardShed(type)?originalOrchardResource(type):19;
                i.stock=originalBuildingSignedWord(uint16_t(i.stock-debit));f.owner=int16_t(s.building.slot);
                i.primaryFigure=int16_t(*allocated);f.counter=30;f.amount=int16_t(amount);}
        }}
    ++c.cropDispatchCalls;return OriginalBuildingUpdateBlocker::None;
}
// 4AF0D0 restores the caller's global coordinates after its source query.
inline std::optional<bool> originalBuildingIronSourceReachable(const OriginalBuildingUpdateContext& c,int16_t x,int16_t y,unsigned type=40){
    if(!c.terrain||!c.movement||!c.resourceGrowth||!c.cropBase||!c.activeSide||!c.figures||!c.figureCellHeads)return std::nullopt;
    const auto get=[&](size_t slot)->const OriginalFigure*{return slot<c.figures->size()?&c.figures->at(slot):nullptr;};
    const auto found=originalFigureIronSource(*c.terrain,*c.movement,c.resourceGrowth->surface.gBEBF3A,
        *c.activeSide,*c.cropBase,*c.figureCellHeads,get,x,y,originalOreTerrain(type));
    if(!found)return type==40?std::nullopt:std::optional<bool>{false};return true;
}
// 4AF0D0 restores the caller's coordinates after its stone-source query.
inline std::optional<bool> originalBuildingStoneSourceReachable(const OriginalBuildingUpdateContext& c,int16_t x,int16_t y){
    if(!c.terrain||!c.movement||!c.resourceGrowth||!c.cropBase||!c.activeSide||!c.figures||!c.figureCellHeads)return std::nullopt;
    const auto get=[&](size_t slot)->const OriginalFigure*{return slot<c.figures->size()?&c.figures->at(slot):nullptr;};
    const auto found=originalFigureStoneSource(*c.terrain,*c.movement,c.resourceGrowth->surface.roadDistance,
        *c.activeSide,*c.cropBase,*c.figureCellHeads,get,x,y);
    if(!found)return std::nullopt;return found->target.has_value();
}
//Per-type+20 targets are individually cited in SAV.md. Guarded service/Hunter
//allocation executes;unported positive dispatch retains the named refusal.
inline OriginalBuildingUpdateBlocker originalBuildingHookStep(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c,bool singleMillFoodHypothesis=false,bool stationCargoDeniedHypothesis=false,bool playableStorage=false,const CityStockpiles& stockpiles={},const CityStockpiles& foodStockpiles={},bool silkStockpiled=false,uint32_t finishedHolds=0){
    auto& i=s.inputs;const auto type=s.building.type;
    if(i.alive!=1&&i.alive!=3)return OriginalBuildingUpdateBlocker::None;
    //4C1A90/4C1A20: every field type with a matching 0x7AE19C row gets the
    //0x8000 harvest flag in the month-part zero prepass. Row8 has two months.
    if(originalBuildingIsCropField(type)){if(!i.industry)return OriginalBuildingUpdateBlocker::InvalidState;
        if(*c.monthPart==0&&c.month){const auto harvest=originalBuildingCropHarvestMonth(type,uint32_t(*c.month));
            if(!harvest)return OriginalBuildingUpdateBlocker::InvalidState;
            if(*harvest)originalBuildingSetCropFlags(i,uint16_t(originalBuildingCropFlags(i)|0x8000));}
        return OriginalBuildingUpdateBlocker::None;}
    // Guild constructors 50A610 and 50A6B0 both bind +20 to 428F00.
    if(originalDynastyAesthetic(type)||originalBuildingCommonServices(type)||type==110||type==203||type==210||type==52||type==94||type==119||type==122||type==126||type==209||type==231||type==233||type==235||type==236||(type==161&&c.disasters))return OriginalBuildingUpdateBlocker::None; // +20 = 428F00
    if(type>=2&&type<=10)return OriginalBuildingUpdateBlocker::None; //519D60->518D90 false BEFORE road query
    if(type>=11&&type<=17){ // 519D9D..519E47, elite house walker (figure 38).
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot)||++i.spawnCounter<=40)return OriginalBuildingUpdateBlocker::None;
        if(!c.walkersDisabled)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*c.walkersDisabled)return OriginalBuildingUpdateBlocker::None;
        if(!i.house)return OriginalBuildingUpdateBlocker::MissingContext;
        if(i.house->at(0x2e - 1 - 4)==0)return OriginalBuildingUpdateBlocker::None;
        return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    }
    unsigned figureType=0;
    switch(type){case 72:figureType=28;break;case 124:figureType=39;break;case 125:figureType=27;break;case 127:figureType=29;break;
    // HYPOTHESIS(dynasty-theatre-entertainment): share the modeled school
    // and venue dispatch with 48B350's actor and 48CDE0's venue walker.
    case 207:figureType=30;break;case 208:figureType=31;break;case 211:figureType=34;break;case 212:figureType=32;break;case 213:figureType=33;break;case 75:figureType=36;break;case 214:case 215:case 219:figureType=35;break;case 71:figureType=36;break;
    default:break;}
    bool grandEntertainment=false;
    if(type==71){ //48D950 with param36 bypasses its festival-only37 arm.
        if(!i.parentSlot||!c.buildings||!c.buildings->count(*i.parentSlot))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        const auto parentType=c.buildings->at(*i.parentSlot).type;
        if(parentType!=59&&parentType!=60)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        grandEntertainment=parentType==60; //48D9B0 allows a third figure link.
    }
    if(figureType){ //51CF90 shared+234,exact lazy gate order
        if(i.operational<=0)i.roadFailure=2;
        auto present=originalBuildingHookFigure(i.primaryFigure,figureType,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        bool full=*present,secondPresent=false;
        const bool extra=type==124?(i.model>0||i.modelUpgrade.value_or(0)!=0):type==125?i.model==27:type==127&&(i.model>0||i.upgrade!=0);
        // Inspector cleanup/serialized secondary ownership uses +6C, not the
        // Warehouse exporter +6A. Keep other type contracts unchanged.
        const size_t secondaryOffset=type==124?0x6c-4:0x6a-4;
        if((extra||type==71)&&full){if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
            int16_t second=detail::i16(i.hookIndustry->data()+secondaryOffset);auto next=originalBuildingHookFigure(second,figureType,s.building.slot,c);if(!next)return OriginalBuildingUpdateBlocker::MissingContext;
            i.hookIndustry->at(secondaryOffset)=uint8_t(second);i.hookIndustry->at(secondaryOffset+1)=uint8_t(uint16_t(second)>>8);secondPresent=*next;full=*next;}
        if(grandEntertainment&&full){int16_t third=detail::i16(i.hookIndustry->data()+0x6c-4);
            const auto next=originalBuildingHookFigure(third,figureType,s.building.slot,c);if(!next)return OriginalBuildingUpdateBlocker::MissingContext;
            i.hookIndustry->at(0x6c-4)=uint8_t(third);i.hookIndustry->at(0x6d-4)=uint8_t(uint16_t(third)>>8);full=*next;}
        if(full)return OriginalBuildingUpdateBlocker::None;
        if(!c.walkersDisabled)return OriginalBuildingUpdateBlocker::MissingContext;if(*c.walkersDisabled)return OriginalBuildingUpdateBlocker::None;
        // +58=42AA80 queries 4BA6F0, including for entertainment stalls.
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
        int percent=0;
        if(type==71||type==75){if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
            // 48B780 checks the three 48A950 descriptor bytes; with any
            // active, +1B4=4F1540 returns 100 (not 48B950's road byte).
            for(unsigned off:{0x5du,0x5eu,0x5fu})if(i.hookIndustry->at(off-4))percent=100;
        }else {if(!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
            const int required=i.laborDisabled?0:c.employmentModel->at(type);percent=required>0?int(i.workers)*100/required:0;}
        if(percent<1||((type==219||type==125)&&i.stock<=0))return OriginalBuildingUpdateBlocker::None;
        if(type==72&&(i.model>0||i.upgrade))percent*=2;
        if(extra&&type!=125)percent=percent*120/100;
        const int limit=type==125?(percent>=100?1:percent>=75?3:percent>=50?5:percent>=25?10:16):type==219?(percent>=100?6:percent>=75?12:percent>=50?24:percent>=25?32:48):type==71||type==75||type==211||type==212||type==213||type==214||type==215?(percent>=100?3:percent>=75?6:percent>=50?12:percent>=25?24:32):
            percent>=100?1:percent>=75?3:percent>=50?5:percent>=25?10:15;
        ++i.spawnCounter;if(i.spawnCounter>limit){
            if(type!=72&&type!=124&&(!c.additionalWalkers||!*c.additionalWalkers))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            const auto& road=c.poolHookRoadAccess->at(s.building.slot);i.spawnCounter=0;
            const auto slot=originalBuildingAllocateService(c,uint8_t(figureType),i.faction,road.x,road.y,i.direction);
            if(!slot)return OriginalBuildingUpdateBlocker::BuildingVirtual20;if(!*slot)return OriginalBuildingUpdateBlocker::None;
            if(i.primaryFigure>0){if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
                const size_t off=grandEntertainment&&secondPresent?0x6c-4:secondaryOffset;
                i.hookIndustry->at(off)=uint8_t(*slot);i.hookIndustry->at(off+1)=uint8_t(*slot>>8);}else i.primaryFigure=int16_t(*slot);
            auto& f=c.figures->at(*slot);f.owner=int16_t(s.building.slot);f.action=6;f.counter=30;
            if(type==71||type==75)f.counter=int16_t(200+originalFigureRandomNext(*c.figureServices)%50); //48B980..A4 after 51D0A0.
            i.direction=uint8_t((i.direction+4)&7);f.previousDirection=i.direction;
            if(!originalBuildingBeginServiceRoam(f,i,c))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        }
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==31){ // 5F3DD0: Fishing Quay raft allocation and fish cart.
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot)||!i.enabled)return OriginalBuildingUpdateBlocker::None;
        if(!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
        const int required=i.laborDisabled?0:c.employmentModel->at(type),percent=required>0?int(i.workers)*100/required:0;
        if(percent<1)return OriginalBuildingUpdateBlocker::None;
        if(!s.production||!i.hookIndustry||!c.figures||!c.poolHookRoadAccess||
           !c.poolHookRoadAccess->count(s.building.slot)||!c.terrain||!c.cropBase)
            return OriginalBuildingUpdateBlocker::MissingContext;
        // 0x5F3DEC: +6A is the raft slot. It survives only while it names a
        // live type49 figure; any other value is cleared before allocation.
        int16_t linked=detail::i16(i.hookIndustry->data()+0x6a-4);
        bool linkedLive=false;
        if(linked>0&&linked<int(c.figures->size())){const auto& raft=c.figures->at(size_t(linked));
            if(raft.alive==1&&raft.type==49)linkedLive=true;}
        if(!linkedLive){linked=0;i.hookIndustry->at(0x6a-4)=0;i.hookIndustry->at(0x6a-3)=0;}
        // 0x4BA9E0 scans the 0x18 footprint offsets for the berth cell: a
        // terrain cell carrying 0x4000004 with the building bit3 clear.
        // HYPOTHESIS(player-fishing-quay-footprint): 0x5F3DD0 places the raft
        // at the 0x875E00/04 pair selected by the +0x60 orientation byte. That
        // byte is not recovered here, so prefer the table cell and fall back
        // to the scan order above.
        constexpr int berthDx[4]={0,2,1,-1},berthDy[4]={-1,0,2,1};
        std::optional<std::pair<int16_t,int16_t>> berth;
        auto waterAt=[&](int dx,int dy)->bool{
            if(dx>=0&&dx<2&&dy>=0&&dy<2)return false;
            const int x=int(s.building.x)+dx,y=int(s.building.y)+dy;
            if(x<0||y<0)return false;
            const int64_t cell=int64_t(*c.cropBase)+x+228LL*y;
            if(cell<0||cell>=51984)return false;
            const auto flags=c.terrain->at(size_t(cell));
            return (flags&0x4000004u)&&!(flags&8u);};
        const unsigned orientation=unsigned(i.desirabilityBonus)&3u;
        if(waterAt(berthDx[orientation],berthDy[orientation]))
            berth=std::make_pair(int16_t(int(s.building.x)+berthDx[orientation]),
                                 int16_t(int(s.building.y)+berthDy[orientation]));
        for(int dy=-1;dy<=2&&!berth;++dy)for(int dx=-1;dx<=2&&!berth;++dx)
            if(waterAt(dx,dy))berth=std::make_pair(int16_t(int(s.building.x)+dx),int16_t(int(s.building.y)+dy));
        // 0x5F3DD0 allocates figure49 through 0x4EA050 at (+A,+C) once
        // staffing is positive and the berth exists; the raft's own updater
        // (0x4CFBC0) then sails, harvests and writes owner+0x40=100.
        if(berth&&!linkedLive){
                const auto slot=originalBuildingAllocateService(c,49,i.faction,berth->first,berth->second,4);
                if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
                if(*slot){auto& raft=c.figures->at(*slot);
                    raft.action=6;raft.counter=10;raft.owner=int16_t(s.building.slot);
                    raft.homeX=raft.destinationX=berth->first;raft.homeY=raft.destinationY=berth->second;
                    i.hookIndustry->at(0x6a-4)=uint8_t(*slot);
                    i.hookIndustry->at(0x6a-3)=uint8_t(uint16_t(*slot)>>8);}
        }
        int progress=detail::i16(s.production->industry.data());
        if(progress<0||progress>100)return OriginalBuildingUpdateBlocker::InvalidState;
        if(progress<100)return OriginalBuildingUpdateBlocker::None;
        for(const auto& f:*c.figures)if(f.alive==1&&f.type==19&&f.owner==int(s.building.slot))
            return OriginalBuildingUpdateBlocker::None;
        const auto& road=c.poolHookRoadAccess->at(s.building.slot);
        const int amount=i.upgrade?400:100;i.upgrade=0;
        const auto slot=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
        if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*slot){auto& cart=c.figures->at(*slot);
            cart.action=6;cart.counter=30;cart.subtype=2;cart.owner=int16_t(s.building.slot);cart.amount=int16_t(amount);
            c.dispatchedProduction[2]=originalBuildingAdd32(c.dispatchedProduction[2],amount);
            s.production->industry[0]=s.production->industry[1]=i.hookIndustry->at(0)=i.hookIndustry->at(1)=0;
            if(c.buildingLinks&&c.buildingLinks->count(s.building.slot))c.buildingLinks->at(s.building.slot).raftLoad.reset();
        }
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==38){ // 5F3260: lumber mill dispatch and outbound stock.
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot)||!i.enabled)return OriginalBuildingUpdateBlocker::None;
        if(!c.unavailableResources||i.output>=36||!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
        if(c.unavailableResources->at(i.output))return OriginalBuildingUpdateBlocker::None;
        const int required=i.laborDisabled?0:c.employmentModel->at(type),percent=required>0?int(i.workers)*100/required:0;
        if(percent<1)return OriginalBuildingUpdateBlocker::None;
        int wanted=percent>=100?3:percent>=50?2:1;
        if(++i.spawnCounter<=2)return OriginalBuildingUpdateBlocker::None;
        if(!s.production||!i.hookIndustry||!c.figures||!c.resourceGrowth)return OriginalBuildingUpdateBlocker::MissingContext;
        auto& stock=s.production->secondaryStock;auto& active=i.hookIndustry->at(0x5c-4);
        const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        if(!*present&&stock>=100){
            if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
            const auto& road=c.poolHookRoadAccess->at(s.building.slot);const auto slot=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
            if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*slot){auto& f=c.figures->at(*slot);f.action=6;f.subtype=i.output;f.owner=int16_t(s.building.slot);f.counter=30;f.amount=100;i.primaryFigure=int16_t(*slot);
                stock=originalBuildingSignedWord(uint16_t(int(stock)-100));i.output=10;
                if(f.subtype==10||f.subtype==18||f.subtype==20)f.action=17;
                else if(f.subtype==11||(f.subtype>=14&&f.subtype<=17)||f.subtype==21||f.subtype==23||(f.subtype>=25&&f.subtype<=27))f.action=21;
                c.dispatchedProduction[10]=originalBuildingAdd32(c.dispatchedProduction[10],100);}
        }
        // 7C06FC+E0 -> 4F1520 returns the 400-unit hold capacity.
        wanted=std::min(wanted,(400-int(stock))/25);
        if(active>5){active=0;for(const auto& f:*c.figures)if(f.alive==1&&f.type==41&&f.owner==int(s.building.slot))++active;}
        if(int(active)>=wanted||!c.resourceGrowth->flags[0])return OriginalBuildingUpdateBlocker::None;
        i.spawnCounter=0;
        if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot)||!c.terrain||!c.figureCellHeads||!c.activeSide||!c.cropBase)return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& road=c.poolHookRoadAccess->at(s.building.slot);const auto rows=originalBuildingResourceRows(*c.activeSide,*c.cropBase);if(!rows)return OriginalBuildingUpdateBlocker::InvalidState;
        std::vector<uint32_t> candidates;
        for(const auto& row:*rows)for(uint32_t n=0;n<row.second;++n){const size_t cell=row.first+n;if((c.terrain->at(cell)&0x80001)!=1)continue;
            size_t slot=c.figureCellHeads->at(cell);std::set<size_t> seen;bool occupied=false;
            while(slot){if(slot>=c.figures->size()||!seen.insert(slot).second)return OriginalBuildingUpdateBlocker::InvalidState;const auto& f=c.figures->at(slot);if(f.type==41){occupied=true;break;}slot=f.next;}
            if(!occupied)candidates.push_back(uint32_t(cell));}
        const auto reachable=originalBuildingResourceReachable(c,road.x,road.y,candidates);if(!reachable)return OriginalBuildingUpdateBlocker::MissingContext;
        if(!*reachable){c.resourceGrowth->flags[0]=0;return OriginalBuildingUpdateBlocker::None;}
        while(int(active)<wanted){const auto slot=originalBuildingAllocateService(c,41,i.faction,road.x,road.y,0);if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;if(!*slot)break;
            auto& f=c.figures->at(*slot);f.action=6;f.owner=int16_t(s.building.slot);f.counter=int16_t(originalFigureRandomNext(*c.figureServices)&31);++active;}
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==36||type==40||originalDynastyMine(type)){ // 5574E0: shared road and employment gates precede virtual +2B4.
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
        if(!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
        const int required=i.laborDisabled?0:c.employmentModel->at(type);
        const int percent=required>0?int(i.workers)*100/required:0;
        if(percent<1)return OriginalBuildingUpdateBlocker::None;
        if(type==36){ // 557C20 processes stock before 557DE0 caps quarry workers at one.
            if(!s.production||!i.hookIndustry)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            auto& stock=s.production->secondaryStock; // building +72
            auto& active=i.hookIndustry->at(0x5c-4);
            auto& carts=i.hookIndustry->at(0x5d-4);
            if(active>5)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            const int delay=1600/percent;
            if(stock==0)i.spawnCounter=0;
            ++i.spawnCounter;
            bool dispatchWorker=false;
            if(i.spawnCounter>delay&&carts==0&&stock>=100){
                if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
                const auto& road=c.poolHookRoadAccess->at(s.building.slot);
                const int16_t amount = i.upgrade ? 400 : 100;
                i.spawnCounter=0;i.upgrade=0;
                const auto slot=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
                if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
                if(*slot){
                    auto& cart=c.figures->at(*slot);
                    cart.action=17;cart.subtype=20;cart.owner=int16_t(s.building.slot);cart.counter=30;cart.amount=amount;
                    ++carts;
                    stock=originalBuildingSignedWord(uint16_t(int(stock)-amount));
                    c.dispatchedProduction[20]=originalBuildingAdd32(c.dispatchedProduction[20],amount);
                    dispatchWorker=stock==300;
                }
            }
            if(stock==0){
                const unsigned previous=i.spawnAux++;
                dispatchWorker=previous>unsigned(delay/8);
            }
            if(active!=0||percent<25)return OriginalBuildingUpdateBlocker::None;
            if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
            const auto& road=c.poolHookRoadAccess->at(s.building.slot);
            const auto source=originalBuildingStoneSourceReachable(c,road.x,road.y);
            if(!source)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            if(!*source)return OriginalBuildingUpdateBlocker::None; // 55761B exits without a new quarryman.
            if(!dispatchWorker)return OriginalBuildingUpdateBlocker::None;
            const auto slot=originalBuildingAllocateService(c,42,i.faction,road.x,road.y,0);
            if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*slot){auto& f=c.figures->at(*slot);f.action=6;f.owner=int16_t(s.building.slot);
                f.counter=int16_t(originalFigureRandomNext(*c.figureServices)&31);++active;}
            return OriginalBuildingUpdateBlocker::None;
        }
        // 5587E0 converts 100 ore into an output cart after the work
        // progress reaches 100; 5589A0 limits miners by remaining capacity.
        if(!s.production||s.production->secondaryStock<0||!i.hookIndustry||
           !c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        auto& production=*s.production;
        if(production.industry[0]!=i.hookIndustry->at(0) || production.industry[1]!=i.hookIndustry->at(1))return OriginalBuildingUpdateBlocker::MissingContext;
        if(production.secondaryStock>=100&&(type!=41||i.stock>=100)){
            const int progress=detail::i16(production.industry.data());
            if(progress<100){
                const int rate=percent>=100?6:percent>=75?4:percent>=50?3:percent>=25?1:0;
                const int16_t next=int16_t(std::min(100,int(originalBuildingSignedWord(uint16_t(uint16_t(progress)+unsigned(rate))))));
                production.industry[0]=i.hookIndustry->at(0)=uint8_t(next);
                production.industry[1]=i.hookIndustry->at(1)=uint8_t(uint16_t(next)>>8);
            }else{
                if(type==48){ // 5581F0 credits 100 cash instead of dispatching a cart.
                    if(!c.treasury||!c.accounting||!c.accounting->buckets)return OriginalBuildingUpdateBlocker::MissingContext;
                    *c.treasury=originalBuildingAdd32(*c.treasury,100);
                    auto& income=c.accounting->buckets->otherIncome11061;
                    income=originalBuildingAdd32(income,100);
                    c.accounting->incomeOther=originalBuildingAdd32(c.accounting->incomeOther,100);
                    production.secondaryStock-=100;
                    production.industry[0]=production.industry[1]=i.hookIndustry->at(0)=i.hookIndustry->at(1)=0;
                    return OriginalBuildingUpdateBlocker::None;
                }
                const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);
                if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
                if(!*present){
                    if(!c.industryCarts||!*c.industryCarts||i.output>=36)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
                    const auto& road=c.poolHookRoadAccess->at(s.building.slot);
                    const auto slot=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
                    if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
                    if(*slot){auto& cart=c.figures->at(*slot);cart.action=6;cart.counter=30;cart.subtype=i.output;
                        cart.owner=int16_t(s.building.slot);cart.amount=100;i.primaryFigure=int16_t(*slot);
                        if(type==41)i.stock-=100;
                        production.secondaryStock=originalBuildingSignedWord(uint16_t(uint16_t(production.secondaryStock)-100u));
                        production.industry[0]=production.industry[1]=i.hookIndustry->at(0)=i.hookIndustry->at(1)=0;
                        c.dispatchedProduction[i.output]=originalBuildingAdd32(c.dispatchedProduction[i.output],100);
                        if(i.output==10||i.output==18||i.output==20)cart.action=17;
                        else if(i.output==11||(i.output>=14&&i.output<=17)||i.output==21||i.output==23||(i.output>=25&&i.output<=27))cart.action=21;
                    }
                }
            }
        }
        const int capacity=percent>=100?3:percent>=75?2:percent>=25?1:0;
        const int wanted=std::min(capacity,std::max(0,(400-int(production.secondaryStock))/25));
        auto& active=i.hookIndustry->at(0x5c-4);if(active>5)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        if(int(active)>=wanted)return OriginalBuildingUpdateBlocker::None;
        const auto& road=c.poolHookRoadAccess->at(s.building.slot);
        // HYPOTHESIS(dynasty-mine-cycle): share the iron worker state machine
        // with the 558B50 deposit selector and wait if the deposit is busy.
        const auto source=originalBuildingIronSourceReachable(c,road.x,road.y,type);
        if(!source)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        if(!*source)return OriginalBuildingUpdateBlocker::None;
        while(int(active)<wanted){
            const auto slot=originalBuildingAllocateService(c,42,i.faction,road.x,road.y,0);
            if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
            if(!*slot)break;
            auto& f=c.figures->at(*slot);f.action=6;f.owner=int16_t(s.building.slot);
            f.counter=int16_t(originalFigureRandomNext(*c.figureServices)&31);++active;
        }
        return OriginalBuildingUpdateBlocker::None;
    }
    // HYPOTHESIS(player-weaponsmith-production): type 226 shares the workshop cart
    // dispatch (5F1280) with output 21 (Weapons) and cap 320.
    if(type==37||(originalDynastyWorkshop(type)&&type!=49)||type==35||type==43||type==44||type==47||type==226){ //5F1280,+29C=5F14A0
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
        const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*present)return OriginalBuildingUpdateBlocker::None;
        if(!s.production)return OriginalBuildingUpdateBlocker::MissingContext;
        if(detail::i16(s.production->industry.data())<(type==43||type==226||originalDynastyWorkshop(type)?320:160))return OriginalBuildingUpdateBlocker::None;
        if(!c.industryCarts||!*c.industryCarts)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        if(!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot)||i.output>=36)return OriginalBuildingUpdateBlocker::MissingContext;
        auto& p=*s.production;const int amount=i.upgrade?400:100;i.upgrade=0; //5F12D3 runtime70,legacy wire99
        p.industry[0]=p.industry[1]=0; //5F13E0 consumes production BEFORE allocator exhaustion
        if(i.hookIndustry)i.hookIndustry->at(0)=i.hookIndustry->at(1)=0;
        if(p.primaryResource&&p.primaryStock)p.primaryStock=originalBuildingSignedWord(uint16_t(uint16_t(p.primaryStock)-100u));
        if(p.secondaryResource&&p.secondaryStock)p.secondaryStock=originalBuildingSignedWord(uint16_t(uint16_t(p.secondaryStock)-100u));
        i.stock=p.primaryStock;
        const auto& road=c.poolHookRoadAccess->at(s.building.slot);
        const auto allocated=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);
        if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*allocated){auto& f=c.figures->at(*allocated);f.action=6;f.counter=30;f.amount=int16_t(amount);f.subtype=i.output;f.owner=int16_t(s.building.slot);i.primaryFigure=int16_t(*allocated);
            c.dispatchedProduction[i.output]=originalBuildingAdd32(c.dispatchedProduction[i.output],amount);
            //4D6AC0 uses10/18/20;4D6A80 uses11/14..17/21/23/25..27.
            if(i.output==10||i.output==18||i.output==20)f.action=17;
            else if(i.output==11||(i.output>=14&&i.output<=17)||i.output==21||i.output==23||(i.output>=25&&i.output<=27))f.action=21;}
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==49){ // 5F2FE0: paper stock and 320 progress buy 200 cash.
        if(!s.production||!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
        if(i.stock<100||detail::i16(s.production->industry.data())<320)return OriginalBuildingUpdateBlocker::None;
        if(!c.treasury||!c.accounting||!c.accounting->buckets)return OriginalBuildingUpdateBlocker::MissingContext;
        *c.treasury=originalBuildingAdd32(*c.treasury,200);
        auto& income=c.accounting->buckets->otherIncome11061;
        income=originalBuildingAdd32(income,200);
        c.accounting->incomeOther=originalBuildingAdd32(c.accounting->incomeOther,200);
        i.stock-=100;s.production->primaryStock=i.stock;
        s.production->industry[0]=s.production->industry[1]=i.hookIndustry->at(0)=i.hookIndustry->at(1)=0;
        return OriginalBuildingUpdateBlocker::None;
    }
    if(type==33){ //5F3730:counter gate precedes every cart/hunter allocation.
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
        if(!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
        const int required=i.laborDisabled?0:c.employmentModel->at(type),percent=required>0?int(i.workers)*100/required:0;
        if(percent<1)return OriginalBuildingUpdateBlocker::None;
        const unsigned threshold=percent>=100?1:percent>=75?4:percent>=50?16:percent>=25?32:64;
        ++i.spawnCounter;if(i.spawnCounter<=threshold)return OriginalBuildingUpdateBlocker::None;
        i.spawnCounter=0;
        const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
        if(!*present&&s.production&&s.production->secondaryStock>99)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        if(!s.production||!i.hookIndustry||!c.figures||!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        int hunters=percent>=100?3:percent>=75?2:percent>=25?1:0; //4F1520 cap400.
        hunters=std::min(hunters,(400-int(s.production->secondaryStock))/100);
        auto& active=i.hookIndustry->at(0x5c-4);
        if(active>5){active=0;for(const auto& f:*c.figures)if(f.alive==1&&f.type==40&&f.owner==int(s.building.slot))++active;}
        const auto& road=c.poolHookRoadAccess->at(s.building.slot);
        while(int(active)<hunters){const auto slot=originalBuildingAllocateService(c,40,i.faction,road.x,road.y,0);if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;if(!*slot)break;
            auto& f=c.figures->at(*slot);f.owner=int16_t(s.building.slot);f.action=12;f.counter=int16_t((originalFigureRandomNext(*c.figureServices)&31)+20);++active;}
        return OriginalBuildingUpdateBlocker::None;
    }
    if(originalCropHold(type)){ //4C50E0/4C4B90 ->4C3550 old-byte threshold.
        if(i.operational<=0)i.roadFailure=2;
        if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot)||!c.employmentModel)return OriginalBuildingUpdateBlocker::MissingContext;
        if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
        if(!c.typeDisabled||!c.unavailableResources)return OriginalBuildingUpdateBlocker::MissingContext;if(*c.typeDisabled)return OriginalBuildingUpdateBlocker::None;
        if(type==192||originalOrchardShed(type)){if(c.unavailableResources->at(originalOrchardShed(type)?originalOrchardResource(type):19)||!i.enabled)return OriginalBuildingUpdateBlocker::None;}
        else{bool all=true;for(unsigned r:{1u,3u,5u,6u,7u})all=all&&c.unavailableResources->at(r)!=0;if(all||!i.enabled)return OriginalBuildingUpdateBlocker::None;}
        const auto required=c.employmentModel->find(type);if(required==c.employmentModel->end())return OriginalBuildingUpdateBlocker::MissingContext;
        const int workers=i.laborDisabled?0:required->second,percent=workers>0?int(i.workers)*100/workers:0;
        if(!percent)return OriginalBuildingUpdateBlocker::None;
        const unsigned limit=percent>=100?1:percent>=75?4:percent>=50?8:percent>=25?16:32;
        const unsigned old=i.spawnCounter;++i.spawnCounter;if(old<limit)return OriginalBuildingUpdateBlocker::None;
        //The legacy hook-only context has no additive farmer service. Keep
        //its existing virtual20 boundary until a caller explicitly supplies it.
        if(!c.cropDispatchModel)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
        i.spawnCounter=0;return originalBuildingCropDispatch(s,c,percent);
    }
    if(type==53||type==54||type==58||type==59||type==60||originalMarketStallType(type)){
        if(!c.walkersDisabled)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*c.walkersDisabled)return OriginalBuildingUpdateBlocker::None;
        if(type==59||type==60){if(i.operational<=0)i.roadFailure=2;
            const auto present=originalBuildingHookFigure(i.primaryFigure,23,s.building.slot,c);
            if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
            //543EE6 ->429670 checks both category-2 walker slots, primary first.
            if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
            constexpr size_t secondary=0x6a-4;
            if(*present){int16_t id=detail::i16(i.hookIndustry->data()+secondary);
                const auto second=originalBuildingHookFigure(id,23,s.building.slot,c);if(!second)return OriginalBuildingUpdateBlocker::MissingContext;
                i.hookIndustry->at(secondary)=uint8_t(id);i.hookIndustry->at(secondary+1)=uint8_t(uint16_t(id)>>8);
                if(*second)return OriginalBuildingUpdateBlocker::None;}
            //543ED5/543F4B: an empty Market cannot advance its dispatch timer.
            if(!c.buildingLinks||!c.buildingLinks->count(s.building.slot)||!c.buildingLinks->at(s.building.slot).marketStorage)return OriginalBuildingUpdateBlocker::MissingContext;
            const auto& bays=*c.buildingLinks->at(s.building.slot).marketStorage;
            if(std::all_of(bays.begin(),bays.end(),[](const auto& bay){return bay.amount==0;}))return OriginalBuildingUpdateBlocker::None;
            if(!s.building.imageInputs||!c.buildingInputs||!c.buildings||!c.employmentModel)return OriginalBuildingUpdateBlocker::MissingContext;
            int required=0,workers=0;for(const auto id:s.building.imageInputs->marketStalls){
                if(!id||id>INT32_MAX)continue;const auto child=c.buildings->find(id);const auto input=c.buildingInputs->find(id);
                if(child==c.buildings->end()||input==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::MissingContext;
                const auto childType=child->second.type;if(childType==62)continue;
                const auto model=c.employmentModel->find(childType);if(model==c.employmentModel->end())return OriginalBuildingUpdateBlocker::MissingContext;
                required+=model->second;workers+=input->second.workers;} //544AA7 uses Stall+ C8(-1), a type predicate, not alive.
            const int percent=required?workers*100/required:0;if(percent<1)return OriginalBuildingUpdateBlocker::None;
            const unsigned limit=percent>=100?2:percent>=75?3:percent>=50?4:percent>=25?5:10;
            i.spawnCounter=uint8_t(i.spawnCounter+1);if(i.spawnCounter<=limit)return OriginalBuildingUpdateBlocker::None;
            if(!c.additionalWalkers||!*c.additionalWalkers||!c.activeSide||!s.building.imageInputs||!s.building.imageInputs->marketOrientation||
               *s.building.imageInputs->marketOrientation>1)return OriginalBuildingUpdateBlocker::BuildingVirtual20;
            i.spawnCounter=0;const int x=int(s.building.x)+3,y=int(s.building.y)+3;
            if(x>=int(*c.activeSide)||y>=int(*c.activeSide))return OriginalBuildingUpdateBlocker::InvalidState;
            const auto allocated=originalBuildingAllocateService(c,23,i.faction,int16_t(x),int16_t(y),i.direction);
            if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)return OriginalBuildingUpdateBlocker::None;
            auto& f=c.figures->at(*allocated);f.action=1;f.owner=int16_t(s.building.slot);
            if(!*present)i.primaryFigure=int16_t(*allocated);
            else {i.hookIndustry->at(secondary)=uint8_t(*allocated);i.hookIndustry->at(secondary+1)=uint8_t(*allocated>>8);}
            i.direction=uint8_t((unsigned(i.direction)+4)&7);f.previousDirection=i.direction;
            if(!originalBuildingBeginServiceRoam(f,i,c))return OriginalBuildingUpdateBlocker::MissingContext;
            return OriginalBuildingUpdateBlocker::None;}
        if(type==62)return OriginalBuildingUpdateBlocker::None; //541B80 C8(-1)=5408D0 false for empty62.
        if(type==53){ //556130 validates all3 links before its50-percent gate.
            if(!i.hookIndustry||!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
            auto first=originalBuildingHookFigure(i.primaryFigure,21,s.building.slot,c);if(!first)return OriginalBuildingUpdateBlocker::MissingContext;
            for(unsigned offset:{0x6au,0x6cu}){int16_t id=detail::i16(i.hookIndustry->data()+offset-4);
                const auto live=originalBuildingHookFigure(id,offset==0x6a?22:21,s.building.slot,c);if(!live)return OriginalBuildingUpdateBlocker::MissingContext;
                i.hookIndustry->at(offset-4)=uint8_t(id);i.hookIndustry->at(offset-3)=uint8_t(uint16_t(id)>>8);}
            if(i.operational<=0)i.roadFailure=2;
            const int required=i.laborDisabled?0:c.employmentModel->at(type),percent=required>0?int(i.workers)*100/required:0;
            if(percent<50)return OriginalBuildingUpdateBlocker::None;
        }
        if(type==53||type==54||type==58)return originalBuildingStorageHook(s,c,stationCargoDeniedHypothesis,playableStorage);
        if(originalMarketStallDescriptor(type))return originalBuildingStallHook(s,c,singleMillFoodHypothesis,stockpiles,foodStockpiles,silkStockpiled,finishedHolds);
        //Storage/market/stall dispatches have positive supplier/reservation
        //effects;retain the named refusal until those complete services exist.
        return OriginalBuildingUpdateBlocker::BuildingVirtual20;
    }
    return OriginalBuildingUpdateBlocker::BuildingVirtual20;
}
//5F3730 additive Hunter Lodge dispatch. The existing hook keeps its old
//positive-cart refusal;this entry closes5F37F0..38FA before that same hunter
//allocation continuation. Successful cart allocation alone debits stock100.
inline OriginalBuildingUpdateBlocker originalBuildingHunterDispatchStep(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c){
    if(s.building.type!=33)return OriginalBuildingUpdateBlocker::InvalidState;
    auto& i=s.inputs;if(i.alive!=1&&i.alive!=3)return OriginalBuildingUpdateBlocker::None;
    if(i.operational<=0)i.roadFailure=2;
    if(!c.poolRoadSelected||!c.poolRoadSelected->count(s.building.slot)||!c.employmentModel||!c.employmentModel->count(33))return OriginalBuildingUpdateBlocker::MissingContext;
    if(!c.poolRoadSelected->at(s.building.slot))return OriginalBuildingUpdateBlocker::None;
    const int required=i.laborDisabled?0:c.employmentModel->at(33),percent=required>0?int(i.workers)*100/required:0;
    if(percent<1)return OriginalBuildingUpdateBlocker::None;
    const unsigned threshold=percent>=100?1:percent>=75?4:percent>=50?16:percent>=25?32:64;
    ++i.spawnCounter;if(threshold>=i.spawnCounter)return OriginalBuildingUpdateBlocker::None;i.spawnCounter=0;
    const auto present=originalBuildingHookFigure(i.primaryFigure,19,s.building.slot,c);if(!present)return OriginalBuildingUpdateBlocker::MissingContext;
    if(!s.production||!i.hookIndustry||!c.figures||!c.poolHookRoadAccess||!c.poolHookRoadAccess->count(s.building.slot))return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& road=c.poolHookRoadAccess->at(s.building.slot);
    if(!*present&&s.production->secondaryStock>=100){const int amount=i.upgrade!=0?400:100;i.upgrade=0;
        const auto slot=originalBuildingAllocateService(c,19,i.faction,road.x,road.y,4);if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*slot){auto& f=c.figures->at(*slot);f.action=6;f.counter=30;f.subtype=i.output;f.owner=int16_t(s.building.slot);f.amount=int16_t(amount);i.primaryFigure=int16_t(*slot);
            s.production->secondaryStock=originalBuildingSignedWord(uint16_t(uint16_t(s.production->secondaryStock)-100u));
            c.dispatchedProduction[i.output]=originalBuildingAdd32(c.dispatchedProduction[i.output],100);
            if(i.output==10||i.output==18||i.output==20)f.action=17;
            else if(i.output==11||(i.output>=14&&i.output<=17)||i.output==21||i.output==23||(i.output>=25&&i.output<=27))f.action=21;}}
    int hunters=percent>=100?3:percent>=75?2:percent>=25?1:0;hunters=std::min(hunters,(400-int(s.production->secondaryStock))/100);
    auto& active=i.hookIndustry->at(0x5c-4);if(active>5){active=0;for(const auto& f:*c.figures)if(f.alive==1&&f.type==40&&f.owner==int(s.building.slot))++active;}
    while(int(active)<hunters){const auto slot=originalBuildingAllocateService(c,40,i.faction,road.x,road.y,0);if(!slot)return OriginalBuildingUpdateBlocker::MissingContext;if(!*slot)break;
        auto& f=c.figures->at(*slot);f.owner=int16_t(s.building.slot);f.action=12;f.counter=int16_t((originalFigureRandomNext(*c.figureServices)&31)+20);++active;}
    return OriginalBuildingUpdateBlocker::None;
}
//52A983/52A995 read28-byte header then1000(offset,count) pairs.
//Only the359 groups addressed by the saved counter array are retained.
inline std::optional<std::array<uint32_t,359>> originalBuildingSpeechCounts(const std::vector<uint8_t>& data){
    if(data.size()<8028||data.size()>8u*1024u*1024u||std::string(data.begin(),data.begin()+16)!="Emperor textfile")return std::nullopt;
    std::array<uint32_t,359> out{};for(unsigned n=0;n<359;++n){const size_t at=28+8*n;const uint32_t offset=detail::u32(data.data()+at),count=detail::u32(data.data()+at+4);
        if(offset>data.size()-8028||count>data.size()-8028-offset)return std::nullopt;out[n]=count;}return out;
}
//531895 restores1436 bytes10AEEF8 after three byte grids and terrain services.
inline std::optional<std::array<int32_t,359>> originalBuildingSavedSpeechCounters(const std::vector<uint8_t>& data,size_t terrain){
    constexpr size_t offset=original_save19::serviceGrid+207936+26+13+4*51984+4;
    if(terrain>data.size()||offset+1436>data.size()-terrain)return std::nullopt;std::array<int32_t,359> out{};
    for(unsigned n=0;n<359;++n)out[n]=originalBuildingI32(detail::u32(data.data()+terrain+offset+4*n));return out;
}
// Older player-built Trading Stations omitted the 5D3CB0 road-cache entry.
// Reconstruct only a missing entry from the same adjacent-road selection used
// at placement and original-city load; existing checkpoint values win.
inline void originalBuildingRepairPlayerStationRoad(OriginalBuildingUpdateContext& c,size_t slot){
    if(!c.buildings||!c.buildings->count(slot)||c.buildings->at(slot).type!=58||
       !c.storageRoadStatus||c.storageRoadStatus->count(slot)||!c.poolRoadSelected||!c.poolRoadSelected->count(slot))return;
    c.storageRoadStatus->emplace(slot,c.poolRoadSelected->at(slot)?1:0);
}
//5D3CB0 resets29 entries,then visits active Goods records from1.
inline OriginalBuildingUpdateBlocker originalBuildingStorageStep(OriginalBuildingUpdateContext& c){
    if(!c.goodsRecords||!c.buildingLinks||!c.buildingInputs||!c.storageRoadStatus||!c.goods)return OriginalBuildingUpdateBlocker::CityPhase;
    for(unsigned n=0;n<29;++n)c.goods->warehouse[n]=c.goods->trade5[n]=c.goods->trade7[n]=0;
    for(size_t n=1;n<c.goodsRecords->size();++n){const auto& g=c.goodsRecords->at(n);if(!g.alive)continue;
        const auto found=c.buildingLinks->find(size_t(g.owner));if(found==c.buildingLinks->end())return OriginalBuildingUpdateBlocker::CityPhase;
        auto& b=found->second;if((b.type!=53&&b.type!=54&&!originalBuildingTradingDepot(b.type))||(b.alive!=1&&b.alive!=3))continue;
        const auto road=c.storageRoadStatus->find(found->first);auto input=c.buildingInputs->find(found->first);
        if(road==c.storageRoadStatus->end()||input==c.buildingInputs->end()||!b.storage)return OriginalBuildingUpdateBlocker::CityPhase;
        b.roadAccess=input->second.available=road->second;if(!road->second)continue;
        if(!b.storagePolicy||*b.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::CityPhase;
        const auto& policy=c.goods->policies[*b.storagePolicy];for(const auto& compartment:*b.storage){if(compartment.resource>=36)return OriginalBuildingUpdateBlocker::CityPhase;
            if(b.type==53||b.type==54)c.goods->warehouse[compartment.resource]+=compartment.amount;
            else if(policy.trade[compartment.resource]==7)c.goods->trade7[compartment.resource]+=compartment.amount;
            else if(policy.trade[compartment.resource]==5)c.goods->trade5[compartment.resource]+=compartment.amount;}}
    ++c.storageCalls;return OriginalBuildingUpdateBlocker::None;
}
//4AEDF0 ->591490 includes storage reset,then Mill+58 and house+12.
inline OriginalBuildingUpdateBlocker originalBuildingFoodStepWrites(OriginalBuildingUpdateContext& c){
    if(!c.scenarioFoodOverride||*c.scenarioFoodOverride||!c.buildingInputs||!c.buildingLinks||!c.poolRoadSelected||!c.populationTotal)return OriginalBuildingUpdateBlocker::CityPhase;
    const auto storage=originalBuildingStorageStep(c);if(storage!=OriginalBuildingUpdateBlocker::None)return storage;
    if(!c.cityDerived)c.cityDerived.emplace();auto& d=*c.cityDerived;d.food=0;d.millFood.fill(0);
    for(const auto& e:*c.buildingInputs){const auto& i=e.second;if(i.house&&(i.alive==1||i.alive==3)&&i.residents){
        const auto food=c.normalizedHouseGoods?originalHouseGoodsWord(i.house->data(),i.house->size(),0):
            std::optional<int16_t>(detail::i16(i.house->data()+14));
        if(!food)return OriginalBuildingUpdateBlocker::CityPhase;
        d.food=originalBuildingAdd32(d.food,*food);}}
    for(auto& e:*c.buildingLinks){auto& b=e.second;if(b.type!=53||(b.alive!=1&&b.alive!=3))continue;
        const auto road=c.poolRoadSelected->find(e.first);const auto input=c.buildingInputs->find(e.first);
        if(road==c.poolRoadSelected->end()||input==c.buildingInputs->end()||!b.storage)return OriginalBuildingUpdateBlocker::CityPhase;
        b.roadAccess=input->second.available=uint8_t(road->second);if(!road->second)continue;
        for(const auto& stock:*b.storage)if(stock.resource>=1&&stock.resource<=9)d.millFood[stock.resource]=originalBuildingAdd32(d.millFood[stock.resource],originalBuildingI32(stock.amount));}
    for(unsigned n=1;n<10;++n)d.food=originalBuildingAdd32(d.food,d.millFood[n]);d.foodConsumption=originalBuildingPercent(*c.populationTotal,25);
    d.foodMonths=d.foodConsumption>0?d.food/d.foodConsumption:int32_t(d.food>0);
    d.warehouse=c.goods->warehouse;d.trade5=c.goods->trade5;d.trade7=c.goods->trade7;++c.foodCalls;return OriginalBuildingUpdateBlocker::None;
}
// The opt-in C1 path publishes storage, road and food-statistic writes only
// after the entire food service succeeds. Legacy callers retain their exact
// existing low-level prefix behavior; their outer transaction still owns it.
inline OriginalBuildingUpdateBlocker originalBuildingFoodStep(OriginalBuildingUpdateContext& c){
    if(!c.normalizedHouseGoods)return originalBuildingFoodStepWrites(c);
    auto candidate=c;const auto result=originalBuildingFoodStepWrites(candidate);
    if(result==OriginalBuildingUpdateBlocker::None)c=std::move(candidate);
    return result;
}
//44B970->44B9B0/44BA30 uses the process coverage columns and writes 1312460.
inline OriginalBuildingUpdateBlocker originalBuildingServiceRatingStep(OriginalBuildingUpdateContext& c){
    if(!c.serviceCoverage)return OriginalBuildingUpdateBlocker::MissingContext;
    constexpr int index[]={0,1,2,3,7,9,10};
    constexpr int ratings[7][7]={{5,15,25,40,55,75,100},{10,20,30,45,60,80,100},{15,25,35,50,65,85,100},
        {50,55,65,75,85,95,100},{15,20,25,35,50,65,100},{20,25,30,40,55,70,100},{35,45,55,70,85,100,100}};
    c.serviceRating=100;c.servicePenalty=0;
    for(unsigned n=0;n<7;++n){const int input=c.serviceCoverage->at(unsigned(index[n]));
        const unsigned band=input<=0?0:input<20?1:input<40?2:input<60?3:input<80?4:input<(n==4||n==5?90:100)?5:6;
        if(ratings[n][band]<c.serviceRating){c.serviceRating=ratings[n][band];c.serviceWeakest=int32_t(n);}}
    for(unsigned n=0;n<7;++n){const int input=c.serviceCoverage->at(unsigned(index[n]));
        const unsigned band=input<1?0:input<20?1:input<40?2:input<60?3:input<80?4:input<100?5:6;
        if(ratings[n][band]+30<c.serviceRating)c.servicePenalty+=5;}
    c.serviceCombinedRating=std::clamp(c.serviceRating+c.servicePenalty,0,100);return OriginalBuildingUpdateBlocker::None;
}
// 591BC0 uses the actual tax and wage buckets after 591AC0 writes.
inline void originalCityRefreshActualBudget(OriginalBuildingUpdateContext::Accounting& a){
    a.income=originalBuildingAdd32(a.incomeOther,originalBuildingAdd32(a.taxReceived,a.taxOther));
    a.expenses=originalBuildingAdd32(a.expensesOther,a.wagesPaid);
    a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.profit=originalBuildingSub32(a.income,a.expenses);
    a.treasuryForecast=originalBuildingAdd32(a.treasuryStart,a.profit);
}
inline void originalCityRefreshBudget(OriginalBuildingUpdateContext::Accounting& a){
    a.income=originalBuildingAdd32(a.incomeOther,a.taxTotal);a.expenses=originalBuildingAdd32(a.expensesOther,a.wageTotal);
    a.profit=originalBuildingSub32(a.income,a.expenses);a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.treasuryForecast=originalBuildingAdd32(a.treasuryStart,a.profit);
}
// 591B50 and 591BC0 are also called directly by the wage buttons.
inline void originalCityRefreshWages(OriginalBuildingUpdateContext::Accounting& a,int32_t employed,int32_t months){
    a.wageTotal=a.wagesPaid;
    const int32_t monthly=originalBuildingI32(uint32_t(a.wages)*uint32_t(employed))/120;
    a.wageForecast=originalBuildingAdd32(originalBuildingI32(uint32_t(months)*uint32_t(monthly)),a.wagesPaid);
    originalCityRefreshBudget(a);
}
inline void originalCityRefreshTaxForecast(OriginalBuildingUpdateContext::Accounting& a,int32_t months){
    a.ordinaryTax=originalBuildingPercent(a.taxableOrdinary,a.taxRate);a.eliteTax=originalBuildingPercent(a.taxableElite,a.taxRate);
    a.taxTotal=originalBuildingAdd32(a.taxReceived,a.taxOther);
    a.taxForecast=originalBuildingAdd32(originalBuildingI32(uint32_t(months)*uint32_t(originalBuildingAdd32(a.ordinaryTax,a.eliteTax))),a.taxTotal);
}
inline bool originalCityCountTaxableHouse(OriginalBuildingUpdateContext::Accounting& a,
    unsigned type,const OriginalBuildingUpdateInputs& i,const std::map<int,int>& model){
    if(type<2||type>17||i.alive!=1||!i.byte52)return true;
    const auto row=model.find(i.model);if(row==model.end())return false;
    auto& total=type>10?a.taxableElite:a.taxableOrdinary;
    total=originalBuildingAdd32(total,originalBuildingI32(uint32_t(i.residents)*uint32_t(row->second)));
    return true;
}
inline OriginalBuildingUpdateBlocker originalBuildingAccountingStep(OriginalBuildingUpdateContext& c){
    if(!c.cityEmployment||!c.accounting||!c.formations||!c.figures||!c.figureModels||!c.figureStationary)
        return OriginalBuildingUpdateBlocker::CityPhase;
    auto employment=originalBuildingCityEmploymentStep(*c.cityEmployment);if(!employment)return OriginalBuildingUpdateBlocker::CityPhase;
    auto formation=originalBuildingFormationStep(*c.formations,*c.figures,*c.figureModels,*c.figureStationary,c.monthlyRolloverHypotheses==true);
    if(!formation)return OriginalBuildingUpdateBlocker::CityPhase;
    if(!c.buildingInputs||!c.buildings||!c.houseTaxModel||!c.scenarioFoodOverride||!c.month||!c.populationTotal||!c.serviceCoverage)
        return OriginalBuildingUpdateBlocker::CityPhase;
    auto& a=*c.accounting;a.taxableOrdinary=a.taxableElite=0;OriginalBuildingUpdateContext::CityDerived derived;
    derived.serviceCoverage=*c.serviceCoverage;std::array<int32_t,11> served{};
    for(const auto& entry:*c.buildingInputs){const auto& i=entry.second;const auto f=c.buildings->find(entry.first);
        if(f==c.buildings->end())return OriginalBuildingUpdateBlocker::CityPhase;
        if(f->second.type>=2&&f->second.type<=17){if(!i.house)return OriginalBuildingUpdateBlocker::CityPhase;
            if(!originalCityCountTaxableHouse(a,f->second.type,i,*c.houseTaxModel))return OriginalBuildingUpdateBlocker::CityPhase;
            if((i.alive==1||i.alive==3)&&i.residents){derived.population=originalBuildingAdd32(derived.population,i.residents);
                //590C00(+2B/+2C/+2E/+2A),590B30(+33). wire offsets -1.
                 constexpr unsigned wire[]={42,43,45,41,50},columns[]={1,2,3,0,10};for(unsigned k=0;k<5;++k)if(i.house->at(wire[k]-4))served[columns[k]]=originalBuildingAdd32(served[columns[k]],i.residents);
                   }}}
    //4AF2D0 writes only0..3 and7..10;4..6 survive the call.
    for(unsigned k:{0u,1u,2u,3u,7u,8u,9u,10u}){auto ratio=originalBuildingRatio(served[k],derived.population);if(!ratio)return OriginalBuildingUpdateBlocker::CityPhase;derived.serviceCoverage[k]=*ratio;}
    c.cityDerived=derived;c.serviceCoverage=derived.serviceCoverage;
    const auto food=originalBuildingFoodStep(c);if(food!=OriginalBuildingUpdateBlocker::None)return food;
    const auto rating=originalBuildingServiceRatingStep(c);if(rating!=OriginalBuildingUpdateBlocker::None)return rating;
    const int32_t months=*c.month==0?1:13-int32_t(*c.month);
    originalCityRefreshTaxForecast(a,months);
    originalCityRefreshWages(a,employment->state.employed,months);
    a.festivalCapacity=std::min(a.festivalCount,9);c.cityEmployment=employment->state;c.formations=formation->formations;c.formationResult=*formation;c.figureOrdinals=formation->figureOrdinals;
    if(employment->shortageNotification)c.notificationEffects.push_back(0x548210);
    if(employment->unemploymentNotification)c.notificationEffects.push_back(0x548270);
    ++c.accountingCalls;++c.formationCalls;return OriginalBuildingUpdateBlocker::None;
}
//4AEEB0:scan the complete Goods registry from1,mode2 suppresses
//stock contribution;the nine calls with resource0 count all matching food.
inline OriginalBuildingUpdateBlocker originalBuildingGoodsPoolStep(OriginalBuildingUpdateContext& c){
    if(!c.goodsRecords||!c.buildingLinks)return OriginalBuildingUpdateBlocker::CityPhase;
    c.millAvailable.fill(0);c.millCandidates.fill(0);c.millCandidateCount=0;
    for(size_t n=1;n<c.goodsRecords->size();++n){const auto& g=c.goodsRecords->at(n);if(!g.alive||!g.owner)continue;
        const auto found=c.buildingLinks->find(size_t(g.owner));if(found==c.buildingLinks->end())return OriginalBuildingUpdateBlocker::CityPhase;
        const auto& b=found->second;if((b.alive!=1&&b.alive!=3)||b.type!=53||!b.roadAccess||b.roadDistance<=0)continue;
        if(!b.storage)return OriginalBuildingUpdateBlocker::CityPhase;int32_t total=0,all=0;
        for(const auto& stock:*b.storage)if(stock.resource>=1&&stock.resource<=9)all=originalBuildingAdd32(all,originalBuildingI32(stock.amount));
        for(unsigned r=1;r<10;++r)if(g.mode[r]!=2){total=originalBuildingAdd32(total,all);
            for(const auto& stock:*b.storage)if(stock.resource==r)c.millAvailable[r]=originalBuildingAdd32(c.millAvailable[r],originalBuildingI32(stock.amount));}
        if(total>100){c.millCandidates[c.millCandidateCount]=g.owner;if(c.millCandidateCount<98)++c.millCandidateCount;}}
    ++c.goodsPoolCalls;return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingNetworkStep(OriginalBuildingUpdateContext& c){
    if(!c.movement||!c.terrain||!c.cropBase||!c.activeSide)return OriginalBuildingUpdateBlocker::RoadRefresh;
    OriginalFigureUpdateContext input;input.passability=c.movement;input.terrain=*c.terrain;input.cropBase=c.cropBase;input.activeSide=c.activeSide;
    const auto networks=originalFigureRoadNetworks(input);if(!networks)return OriginalBuildingUpdateBlocker::RoadRefresh;
    const auto ranks=originalBuildingRankedRoadNetworks(*networks);if(!ranks)return OriginalBuildingUpdateBlocker::RoadRefresh;
    c.roadNetworks=*networks;c.rankedNetworks=*ranks;++c.networkCalls;return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingPoolRoadStep(OriginalBuildingUpdateContext& c){
    if(!c.poolRoadAccess||!c.buildingInputs)return OriginalBuildingUpdateBlocker::RoadRefresh;
    if(c.disasters&&!c.disasters->createdBuildings.empty()){
        if(!c.buildings||!c.movement||!c.terrain||!c.terrainOwners||!c.cropBase||!c.roadEndpoints)return OriginalBuildingUpdateBlocker::RoadRefresh;
        const int64_t entry=int64_t(*c.cropBase)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
        if(entry<0||entry>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        const auto distance=originalBuildingRoadDistances(c.movement->cells,uint32_t(entry));if(!distance)return OriginalBuildingUpdateBlocker::RoadRefresh;
        OriginalBuildingRoadInputs roads;roads.cropBase=*c.cropBase;roads.terrain=*c.terrain;roads.owners=*c.terrainOwners;roads.distance=*distance;roads.networks=c.roadNetworks;roads.rankedNetworks=c.rankedNetworks;roads.ownerTypes.emplace();
        for(const auto& b:*c.buildings)roads.ownerTypes->at(b.first)=b.second.type;
        const auto currentRuin=[&](const OriginalBuildingFootprint& ruin){
            const auto found=c.buildings->find(ruin.slot);
            if(found==c.buildings->end()||!c.buildingInputs->count(ruin.slot))return false;
            const auto& current=found->second;
            const auto alive=c.buildingInputs->at(ruin.slot).alive;
            return (alive==1||alive==3)&&current.type==161&&current.x==ruin.x&&current.y==ruin.y;
        };
        for(const auto& b:c.disasters->createdBuildings){
            if(!currentRuin(b))continue;
            //Ruin51C9A0+84=51CE50->426DF0. +D0=426D80 accepts
            //ordinary neighbours;explicit probes retain the old helper domain.
            for(const auto& other:c.disasters->createdBuildings){if(other.slot==b.slot||!currentRuin(other))continue;
                const int relative=int(other.imageInputs->gridIndex)-int(b.imageInputs->gridIndex);
                roads.ownerProbes.push_back({uint16_t(other.slot),b.imageInputs->gridIndex,relative,relative,false});}
            const auto access=originalBuildingRoadAccess(b,roads);if(!access)return OriginalBuildingUpdateBlocker::RoadRefresh;
            //426DF0 returns whether 4BAF40 chose a road cell, and the spawn
            //steps read that selection. Record it with the access, as the load
            //does, so a building that gains a road after load is not refused.
            c.poolRoadAccess->operator[](b.slot)=*access;if(c.poolRoadSelected)c.poolRoadSelected->operator[](b.slot)=access->selected;}}
    for(auto& entry:*c.buildingInputs){auto& i=entry.second;if(i.alive!=1&&i.alive!=3)continue;
        const auto access=c.poolRoadAccess->find(entry.first);if(access==c.poolRoadAccess->end())return OriginalBuildingUpdateBlocker::RoadRefresh;
        i.distance=originalBuildingSignedWord(access->second.distance);i.roadX=access->second.x;i.roadY=access->second.y;
        if(access->second.network)i.network=*access->second.network;}
    return OriginalBuildingUpdateBlocker::None;
}
//5253A0 ->525540 then525470. The reset scans active rows; each
//staffed irrigation source clears its own visited grid and walks N,E,S,W.
//Use an explicit DFS stack to retain recursive order without host stack limits.
inline OriginalBuildingUpdateBlocker originalBuildingIrrigationStep(OriginalBuildingUpdateContext& c){
    if(!c.irrigation||!c.terrain||c.terrain->size()!=51984||!c.cropBase||!c.activeSide||*c.activeSide>228)
        return OriginalBuildingUpdateBlocker::MissingContext;
    auto& s=*c.irrigation;if(s.image.size()!=51984||s.subTile.size()!=51984||s.owners.size()!=51984||s.baseImage>INT32_MAX-18)
        return OriginalBuildingUpdateBlocker::InvalidState;
    const auto base=int32_t(s.baseImage);
    // 524310 holds the live pumps. Rebuild their entries from the pool after
    // labor allocation so placement, working toggles and reload use one path.
    if(c.buildings&&c.buildingInputs){
        s.sources.clear();
        for(const auto& [slot,b]:*c.buildings)if(b.type==203){
            const auto& i=c.buildingInputs->at(slot);
            if(i.alive!=1&&i.alive!=3)continue;
            if(!b.imageInputs||!b.imageInputs->marketOrientation)return OriginalBuildingUpdateBlocker::InvalidState;
            s.sources.push_back({b.imageInputs->gridIndex,i.workers,*b.imageInputs->marketOrientation});
        }
    }
    for(unsigned y=0;y<*c.activeSide;++y)for(unsigned x=0;x<*c.activeSide;++x){const uint64_t cell=uint64_t(*c.cropBase)+228u*y+x;
        if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;const size_t p=size_t(cell);const auto flags=c.terrain->at(p);
        //525540's final owner==0 gate excludes the earlier Roadblock allowance.
        if((flags&0x800)&&!(flags&4)&&!s.owners[p]&&!(s.subTile[p]&0x80)&&originalBuildingI32(s.image[p])<base+18)s.image[p]+=18;}
    constexpr int offsets[4][4]={{456,-1,-228,2},{457,227,-227,230},{227,-228,2,-227},{230,456,-1,457}}; //820CE0..820D1F
    for(const auto& source:s.sources){if(source.workers<=0)continue;if(source.orientation>=4||source.cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        std::vector<uint8_t> visited(51984);for(unsigned entrance=0;entrance<4;++entrance){
            std::vector<int64_t> stack{int64_t(source.cell)+offsets[entrance][source.orientation]};
            while(!stack.empty()){const auto cell=stack.back();stack.pop_back();if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                const size_t p=size_t(cell);if(visited[p])continue;const auto flags=c.terrain->at(p);if(!(flags&0x800)||(flags&0x80004))continue;
                const auto owner=s.owners[p];if(owner){if(owner>=4000)return OriginalBuildingUpdateBlocker::InvalidState;if(s.ownerTypes[owner]!=126)continue;}
                else if(originalBuildingI32(s.image[p])>=base+18)s.image[p]-=18;
                visited[p]=1;for(int d:{-1,228,1,-228})stack.push_back(cell+d);}}}
    if(c.resourceGrowth)c.resourceGrowth->surface.image=s.image;
    ++c.irrigationCalls;return OriginalBuildingUpdateBlocker::None;
}
//4ACE30 resets C82F14, then5179B0 derives runtime+39/+43.
inline OriginalBuildingUpdateBlocker originalBuildingWaterStep(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs)return OriginalBuildingUpdateBlocker::MissingContext;c.waterScratch=0;
    for(auto& e:*c.buildingInputs){auto& i=e.second;if((i.alive!=1&&i.alive!=3)||!i.house)continue;
        //Common wire52/61 are runtime+39/+43 (427E41/427E8F).
        i.houseWater=i.house->at(51-4)?2:i.house->at(49-4)?1:0;i.houseService=0;}
    return OriginalBuildingUpdateBlocker::None;
}
// 481830 refreshes visible places on both SAV load (534D5A, false) and
// mission entry (48181D, true). Access to an inactive trading partner is
// initialized from its advertised lists here. Diplomacy is tested later
// when an event changes its status.
inline void originalBuildingInitializePlaceAccess(OriginalBuildingUpdateContext::Trade::Partner& partner,int currentFaction){
    const bool own=partner.faction==currentFaction;
    for(unsigned r=1;r<=28;++r){
        const auto contains=[r](const auto& entries){return std::find(entries.begin(),entries.end(),r)!=entries.end();};
        partner.access.buy[r]=!own&&contains(partner.buys);
        partner.access.sell[r]=own?contains(partner.access.production):contains(partner.sells);
    }
}
//480800 Empire3 framing after Goods1;43E7A3 restores Grid15+5.
// SAV Figure7 trade requests address an Empire2 place, not a Grid15 faction.
// Keep this transient reverse lookup off the runtime and checkpoint wire.
using OriginalSavedTradePlaces=std::map<uint32_t,uint8_t>;
inline std::optional<std::array<uint8_t,22>> originalBuildingSavedEmpireStates(const std::vector<uint8_t>& data,size_t at,
    OriginalBuildingUpdateContext* city=nullptr,bool afterLoad=false,OriginalSavedTradePlaces* tradePlaces=nullptr){
    using namespace emperor::file_io::research;if(data.size()>8u*1024u*1024u||at>data.size())return std::nullopt;
    const auto take=[&](size_t n){if(n>data.size()-at)return false;at+=n;return true;};
    const auto version=[&](uint16_t v){return take(2)&&detail::u16(data.data()+at-2)==v;};
    if(!version(1)||!take(4))return std::nullopt;const auto goods=detail::u32(data.data()+at-4);if(goods>8192)return std::nullopt;
    for(size_t n=0;n<goods;++n){if(!version(1))return std::nullopt;for(const auto& f:goods1_fields)if(!take(f.bytes))return std::nullopt;}
    if(!version(3)||!take(4))return std::nullopt;const auto count=detail::u32(data.data()+at-4);if(count>8192)return std::nullopt;
    struct Place {uint8_t alive=0,faction=0,visible=0;};std::vector<Place> places(count);
    for(size_t n=0;n<count;++n){if(!version(2))return std::nullopt;for(const auto& f:empire2_fields){if(!take(f.bytes))return std::nullopt;
        if(f.receiver_offset==4)places[n].alive=data[at-f.bytes];if(f.receiver_offset==5)places[n].visible=data[at-f.bytes];if(f.receiver_offset==28)places[n].faction=data[at-f.bytes];}}
    std::array<uint8_t,22> out{};
    std::array<int16_t,22> placeIDs{};
    auto trade=std::make_unique<OriginalBuildingUpdateContext::Trade>();
    for(unsigned n=0;n<22;++n){if(!version(15))return std::nullopt;
        auto& partner=trade->partners[n];
        partner.relationTimers.resize(22);
        for(const auto& f:empire_grid15_pre){if(!take(f.bytes))return std::nullopt;const auto* p=data.data()+at-f.bytes;if(f.receiver_offset==5)out[n]=p[0];
            if(f.receiver_offset==5)partner.state=p[0];
            if(f.receiver_offset==4)partner.alive=p[0];if(f.receiver_offset==6)partner.kind=p[0];
            if(f.receiver_offset==40)partner.faction=p[0];if(f.receiver_offset==51)partner.sea=p[0];
            if(f.receiver_offset==44)for(unsigned k=0;k<3;++k)partner.traders[k]=detail::i16(p+2*k);
            if(f.receiver_offset==74)partner.timer=detail::i16(p);if(f.receiver_offset==76)partner.suspended=detail::i16(p);
            if(f.receiver_offset==80)std::copy_n(p,36,partner.access.buy.begin());
            if(f.receiver_offset==116)std::copy_n(p,36,partner.access.sell.begin());
            if(f.receiver_offset==152)for(unsigned k=0;k<36;++k)partner.quotaBonus[k]=p[24*k];
            if(f.receiver_offset==1016)std::copy_n(p,36,partner.quota.begin());
            if(f.receiver_offset==1052)std::copy_n(p,36,partner.quotaUsed.begin());
            if(f.receiver_offset==1126)for(unsigned k=0;k<36;++k)partner.basePrice[k]=detail::i16(p+2*k);
            if(f.receiver_offset==1118)std::copy_n(p,4,partner.buys.begin());
            if(f.receiver_offset==1122)std::copy_n(p,4,partner.sells.begin());
            if(f.receiver_offset==42)placeIDs[n]=detail::i16(data.data()+at-f.bytes);
            if(f.receiver_offset==1088)std::copy_n(p,29,partner.access.production.begin());}
        for(unsigned k=0;k<22;++k){if(!version(5))return std::nullopt;for(const auto& f:empire_grid_child5_fields){if(!take(f.bytes))return std::nullopt;
             const auto* p=data.data()+at-f.bytes;
             auto& relation=partner.relations[k];if(f.receiver_offset==93)relation.annualFlag=p[0];
            if(f.receiver_offset==4){relation.pendingRequests.emplace();std::copy_n(p,84,relation.pendingRequests->begin());}
            if(f.receiver_offset==124||f.receiver_offset==196)for(unsigned j=0;j<36;++j)
                (f.receiver_offset==124?relation.price:relation.previousPrice)[j]=detail::i16(p+2*j);
            if(f.receiver_offset==100)relation.value=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==104)relation.gift=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==108)relation.tribute=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==112)relation.state=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==116)relation.previousState=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==120)relation.war=originalBuildingI32(detail::u32(p));
            if(city&&city->statistics&&int(k)==city->statistics->currentFaction&&f.receiver_offset==116)partner.relationship=originalBuildingI32(detail::u32(p));
            if(f.receiver_offset==268||f.receiver_offset==404)for(unsigned j=0;j<34;++j)partner.relationTimers[k][f.receiver_offset==268?0:1][j]=originalBuildingI32(detail::u32(p+4*j));}}
        for(const auto& f:empire_grid15_post){if(!take(f.bytes))return std::nullopt;
            if(f.receiver_offset==15028)partner.cashGiftDivisor=originalBuildingI32(detail::u32(data.data()+at-f.bytes));
            if(f.receiver_offset==15052)partner.enabled=originalBuildingI32(detail::u32(data.data()+at-f.bytes));
            if(f.receiver_offset==15016)partner.reserveCountdown=data[at-f.bytes];if(f.receiver_offset==15017)partner.reserveAmount=data[at-f.bytes];
            if(f.receiver_offset==15032)partner.reserves[4]=originalBuildingI32(detail::u32(data.data()+at-f.bytes));
            if(f.receiver_offset>=15068&&f.receiver_offset<=15080)partner.reserves[(f.receiver_offset-15068)/4]=originalBuildingI32(detail::u32(data.data()+at-f.bytes));
            if(f.receiver_offset==15056)partner.blocked=data[at-f.bytes];
            if(f.receiver_offset==15090)partner.fortified=data[at-f.bytes];}}
    if(!take(4))return std::nullopt;
    if(city){if(!city->statistics||city->statistics->currentFaction<0||city->statistics->currentFaction>=22)return std::nullopt;
        const auto id=placeIDs[size_t(city->statistics->currentFaction)];if(id<0||size_t(id)>=places.size())return std::nullopt;
        for(size_t n=0;n<placeIDs.size();++n){
            const int placeID=placeIDs[n];
            if(placeID<0||size_t(placeID)>=places.size())continue;
            const auto& place=places[size_t(placeID)];
            if(place.alive==1&&place.faction<22)trade->partners[n].access.sourceGrid=place.faction;
        }
        for(auto& partner:trade->partners){partner.access.placeVisible=0;partner.access.visibleCityCount=0;}
        for(const auto& place:places)if(place.alive==1&&place.visible&&place.faction<22){
            trade->partners[place.faction].access.placeVisible=1;
            ++*trade->partners[place.faction].access.visibleCityCount;
        }
        if(tradePlaces){
            tradePlaces->clear();
            for(size_t n=0;n<placeIDs.size();++n){
                const auto& p=trade->partners[n];
                const auto index=placeIDs[n];
                if(index<0||size_t(index)>=places.size()||p.alive!=1||p.faction!=n||
                   p.access.visibleCityCount!=1||!places[size_t(index)].visible||p.access.sourceGrid!=int(n))continue;
                tradePlaces->emplace(uint32_t(index),uint8_t(n));
            }
        }
        if(afterLoad)for(const auto& place:places){
            if(place.alive==1&&place.visible&&place.faction<22)
                originalBuildingInitializePlaceAccess(trade->partners[place.faction],city->statistics->currentFaction);
        }
        const auto place=places[size_t(id)];city->empireProduction=std::array<bool,36>{};
        if(place.alive==1&&place.faction<22)for(auto resource:trade->partners[place.faction].access.production)if(resource<36)city->empireProduction->at(resource)=true;
        city->trade=std::move(*trade);}
    return out;
}
// Type 193 dispatches farmers to all five field types (195..199).
// The mission menu only checks production. Construction and employment
// also exclude resources that are currently unavailable.
inline bool originalBuildingHasFoodCrop(const std::array<bool,36>& production,
                                        const std::array<int16_t,36>* unavailable=nullptr){
    for(unsigned r:{1u,3u,5u,6u,7u})if(production[r]&&(!unavailable||!(*unavailable)[r]))return true;
    return false;
}
inline OriginalBuildingUpdateBlocker originalBuildingUnavailableStep(OriginalBuildingUpdateContext& c){
    if(!c.buildings||!c.buildingInputs||!c.unavailableResources||!c.empireProduction)return OriginalBuildingUpdateBlocker::Employment;
    c.buildingUnavailable.emplace();for(const auto& e:*c.buildingInputs){const auto type=c.buildings->at(e.first).type;const auto& i=e.second;bool unavailable=!i.enabled;
        if(!unavailable){if(originalBuildingIsCropField(type))unavailable=false;
            else if(type==192||originalOrchardShed(type)){const unsigned resource=originalOrchardShed(type)?originalOrchardResource(type):19;unavailable=c.unavailableResources->at(resource)!=0||!c.empireProduction->at(resource);}
            else if(type==193)unavailable=!originalBuildingHasFoodCrop(*c.empireProduction,&*c.unavailableResources);
            else {if(i.output>=36)return OriginalBuildingUpdateBlocker::Employment;unavailable=c.unavailableResources->at(i.output)!=0;}}
        c.buildingUnavailable->emplace(e.first,unavailable);}
    return OriginalBuildingUpdateBlocker::None;
}
//The four adjacent Population7 shorts are serialized by59498E..5949BE;
//the outer5311DC reader alone cannot establish whether a global is saved.
inline bool originalBuildingSavedTradeContext(const std::vector<uint8_t>& data,size_t side,OriginalBuildingUpdateContext& c){
    if(!c.trade||side<12287||side>data.size())return false;const size_t p=side-12287;
    if(detail::u16(data.data()+p)!=7)return false;
    for(unsigned n=0;n<4;++n)c.trade->counters[n]=detail::i16(data.data()+p+11091+2*n);
    return true;
}
inline std::optional<int32_t> originalMonumentConstructionPercent(
    const std::vector<OriginalBuildingMonumentRecord>&,const OriginalMonumentPartDefinitions*,int64_t);

inline std::optional<std::vector<OriginalBuildingMonumentRecord>> originalBuildingLiveMonuments(
    const OriginalBuildingUpdateContext& c){
    if(!c.monumentRegistry || !c.buildings || !c.buildingInputs)return std::nullopt;
    auto parts=*c.monumentRegistry;
    for(auto& part:parts){
        const auto row=c.buildingInputs->find(part.slot);
        if(row==c.buildingInputs->end())continue;
        const auto building=c.buildings->find(part.slot);
        if(building==c.buildings->end())return std::nullopt;
        const auto& input=row->second;
        const bool same=building->second.type==part.type&&input.identity==part.identity&&input.model==part.part;
        part.state=same?input.alive:0;
    }
    return parts;
}
// 5A8A40 selects a deity triple for each monument type.
// 5A8730 stops at the first disabled worship group and clamps 50FFC0's write.
inline bool originalBuildingMonumentCompletionReward(OriginalBuildingUpdateContext::Religion& religion,
    bool first,const std::array<unsigned,3>& deities){
    for(unsigned deity:deities){
        if(!religion.scenarioEnabled[deity])continue;
        int value=150;
        if(!first){
            // 5A87A0 reads the first matching entry across the four groups.
            const auto group=std::find_if(religion.worship.begin(),religion.worship.end(),[&](const auto& w){
                return std::any_of(w.entries.begin(),w.entries.end(),[&](const auto& e){return e.type==int(deity);});});
            if(group==religion.worship.end())continue;
            const auto entry=std::find_if(group->entries.begin(),group->entries.end(),[&](const auto& e){return e.type==int(deity);});
            if(entry->value>=0)continue;
            value=0;
        }
        for(auto& worship:religion.worship){
            if(!worship.enabled)break;
            for(auto& e:worship.entries)if(e.type==int(deity)){
                if(e.minimum>e.maximum)return false;
                e.value=std::clamp(value,e.minimum,e.maximum);break;
            }
        }
    }
    return true;
}
//5DBCC0:eligibility441690->441640/440470,resource classification
//443E20/443E50->441590,then the first vacant reciprocal trader slot.
//Positive creation remains an explicit refusal until its complete constructor
//and three-figure caravan registration are supplied;nonempty quotas/timers run.
inline OriginalBuildingUpdateBlocker originalBuildingTradeStep(OriginalBuildingUpdateContext& c,bool* notificationPending=nullptr){
    if(!c.trade||!c.statistics||!c.figures||c.figures->size()!=2000||!c.buildings||!c.buildingInputs)
        return OriginalBuildingUpdateBlocker::Trade;
    const int faction=c.statistics->currentFaction;if(faction<0||faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
    auto& t=*c.trade;t.counters[0]=t.counters[1]=0;
    for(unsigned n=2;n<4;++n)t.counters[n]=int16_t(std::max(0,int(t.counters[n])-1));
    t.eligible=0;
    size_t seaBuildings=0;for(const auto& b:*c.buildings)if(b.second.type==56)++seaBuildings;
    for(auto& p:t.partners){
        if(!p.alive||p.kind==5||p.kind==6||(p.kind==0&&p.faction==faction)||!p.enabled||(p.blocked&4)||p.relationship)continue;
        if(p.sea==1){if(!seaBuildings)continue;if(!t.seaEntry)continue;
            if(t.seaEntry->at(0)==-1&&t.seaEntry->at(1)==-1)continue;}
        ++t.eligible;auto& total=t.counters[p.sea==1?0:1];total=originalBuildingSignedWord(uint16_t(uint16_t(total)+1));
        unsigned resources=0,weight=0;
        for(unsigned r=1;r<29;++r){if(std::find(p.buys.begin(),p.buys.end(),r)==p.buys.end()&&std::find(p.sells.begin(),p.sells.end(),r)==p.sells.end())continue;
            unsigned quota=p.quota[r];if(p.quotaBonus[r]&&quota)quota=quota==12?24:36;
            if(!quota)continue;++resources;weight+=quota>=25?3:quota>=13?2:1;}
        const unsigned wanted=resources>1?(weight+resources-1)/resources:weight;
        if(!wanted||p.suspended)continue;
        int vacancy=-1;for(unsigned k=0;k<std::min(3u,wanted);++k){const int id=p.traders[k];
            if(id<0||id>=2000)return OriginalBuildingUpdateBlocker::InvalidState;
            if(!id||!c.figures->at(size_t(id)).alive||c.figures->at(size_t(id)).action==4){vacancy=int(k);break;}}
        if(vacancy<0)continue;
        if(p.timer>0){--p.timer;++t.timersChanged;continue;}
        //5DBF53 passes (sea!=1) to 5DBC60: true selects +C (4) for
        //land, false selects +8 (0x22) for sea, initialized by 5DC4A0.
        if(!t.dispatchDelay)t.dispatchDelay=std::array<int32_t,2>{0x22,4};
        if(!c.statistics->religionBonusEnabled)return OriginalBuildingUpdateBlocker::MissingContext;
        int32_t delay=t.dispatchDelay->at(p.sea==1?0:1);
        if(p.faction!=faction&&*c.statistics->religionBonusEnabled){if(!c.statistics->religionBonus)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*c.statistics->religionBonus==11)delay=delay>=0?delay/2:-int32_t((-(int64_t(delay))+1)/2);}
        p.timer=originalBuildingSignedWord(uint16_t(delay));
        if(t.counters[p.sea==1?2:3])continue;
        const int partnerIndex=int(&p-t.partners.data()); //5DBB00 receives the Grid ordinal.
        for(const auto& b:*c.buildings)if(b.second.type==(p.sea==1?56:58)&&c.buildingInputs->at(b.first).model==partnerIndex&&
            (c.buildingInputs->at(b.first).alive==1||c.buildingInputs->at(b.first).alive==3)){
            if(p.sea==1){
                if(t.seaEntry->at(0)<0||t.seaEntry->at(1)<0)continue;
                // 5DBFED creates type 46 from the Scenario6 sea entry,
                // owns one ledger, and records the selected quay identity.
                const auto ship=originalBuildingAllocateService(c,46,0,t.seaEntry->at(0),t.seaEntry->at(1),0);
                if(!ship)return OriginalBuildingUpdateBlocker::MissingContext;
                if(*ship){auto& f=c.figures->at(*ship);
                    p.traders[size_t(vacancy)]=int16_t(*ship);f.faction=uint8_t(partnerIndex);
                    f.delivery=originalBuildingSignedWord(uint16_t(c.buildingInputs->at(b.first).identity));
                    f.action=6;f.counter=10;}
                goto tradersDone;
            }
            if(c.landTraderDispatch!=true||!c.roadEndpoints)return OriginalBuildingUpdateBlocker::Trade;
            //5DC0AC: land entrance creates45, then up to two47 followers.
            //An exhausted pool returns0 and ends the entire trader pass.
            const auto leader=originalBuildingAllocateService(c,45,1,c.roadEndpoints->at(0),c.roadEndpoints->at(1),0);
            if(!leader)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*leader){auto& f=c.figures->at(*leader);p.traders[size_t(vacancy)]=int16_t(*leader);
                f.faction=uint8_t(partnerIndex);f.delivery=originalBuildingSignedWord(uint16_t(c.buildingInputs->at(b.first).identity));f.action=6;f.counter=10;
                const auto first=originalBuildingAllocateService(c,47,1,c.roadEndpoints->at(0),c.roadEndpoints->at(1),0);
                if(!first)return OriginalBuildingUpdateBlocker::MissingContext;
                if(*first){auto& follower=c.figures->at(*first);follower.action=6;follower.leaderLink=int16_t(*leader);f.follower=int16_t(*first);
                    const auto second=originalBuildingAllocateService(c,47,1,c.roadEndpoints->at(0),c.roadEndpoints->at(1),0);
                    if(!second)return OriginalBuildingUpdateBlocker::MissingContext;
                    if(*second){auto& last=c.figures->at(*second);last.action=6;last.leaderLink=int16_t(*first);follower.follower=int16_t(*second);}}}
            goto tradersDone;
        }
    }
tradersDone:
    // 4B02A0 scans state-one monument heads and only publishes the
    // completion notice and reward when 565410 reaches 100 percent.
    for(const auto& entry:*c.buildings){
        if(!originalBuildingMonument(entry.second.type))continue;
        const auto input=c.buildingInputs->find(entry.first);
        if(input==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::Trade;
        if(input->second.alive!=1 || input->second.model!=0)continue;
        const auto parts=originalBuildingLiveMonuments(c);
        if(!parts || !c.monumentDefinitions || input->second.identity!=entry.first ||
           std::none_of(parts->begin(),parts->end(),[&](const auto& row){
               return row.slot==entry.first && row.state==1 && row.part==0;
           }))return OriginalBuildingUpdateBlocker::Trade;
        const auto percent=originalMonumentConstructionPercent(*parts,&*c.monumentDefinitions,entry.first);
        if(!percent)return OriginalBuildingUpdateBlocker::Trade;
        if(*percent<100)continue;
        const bool dedicated=entry.second.type==82||entry.second.type==83;
        if(!dedicated&&!c.genericMonumentStages.count(entry.second.type))return OriginalBuildingUpdateBlocker::Trade;
        if(!c.religion||!notificationPending)return OriginalBuildingUpdateBlocker::Trade;
        auto head=std::find_if(c.monumentRegistry->begin(),c.monumentRegistry->end(),
            [&](const auto& m){return m.slot==entry.first;});
        if(head==c.monumentRegistry->end()||!head->completionAnnounced)return OriginalBuildingUpdateBlocker::Trade;
        const bool first=!*head->completionAnnounced;
        // 5A8AC4 and 5A8AE7 select the palace and canal rewards respectively.
        constexpr std::array<unsigned,3> palaceDeities{2,4,8},canalDeities{0,11,6};
        // HYPOTHESIS(generic-monument-completion): publish completion while
        // its model-specific 5A8A40 deity reward is unbound.
        if(dedicated&&!originalBuildingMonumentCompletionReward(*c.religion,first,entry.second.type==82?palaceDeities:canalDeities))
            return OriginalBuildingUpdateBlocker::Trade;
        if(first){
            head->completionAnnounced=true;input->second.laborDisabled=0;
            // HYPOTHESIS(canal-completion-notice): 546EA0 posts message E0.
            // 403920 refreshes construction menu availability after the scan.
            *notificationPending=true;c.notificationEffects.push_back(0xe0);
        }
    }
    ++t.calls;return OriginalBuildingUpdateBlocker::None;
}
//4AF230 resets all269 type rows and30 resource rows,then ordered+9C.
//The resource arrays retain entries30..35;ordinary type arrays reset entirely.
inline OriginalBuildingUpdateBlocker originalBuildingTotalsStep(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings||!c.figures||!c.employmentModel)return OriginalBuildingUpdateBlocker::MissingContext;
    if(!c.buildingTotals)return OriginalBuildingUpdateBlocker::MissingContext;auto& totals=*c.buildingTotals;totals.total.fill(0);totals.staffed.fill(0);
    std::fill_n(totals.producers.begin(),30,0);std::fill_n(totals.staffedProducers.begin(),30,0);
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;
        const auto found=c.buildings->find(e.first);if(found==c.buildings->end()||found->second.type>=269)return OriginalBuildingUpdateBlocker::InvalidState;
        const auto type=found->second.type;
        if(originalBuildingIsHouse(type)){if(!i.house)return OriginalBuildingUpdateBlocker::InvalidState;
            if(i.houseInUse){++totals.total[type];if(i.residents)++totals.staffed[type];}
            continue;}
        ++totals.total[type];
        if(type==71){++totals.staffed[type];} //+1B4=4F1540 returns100.
        else {const auto model=c.employmentModel->find(type);if(model==c.employmentModel->end())return OriginalBuildingUpdateBlocker::MissingContext;
            if(!i.laborDisabled&&model->second>0&&int(i.workers)*100/model->second>0)++totals.staffed[type];}
        if((originalDynastyExtra(type)&&i.output&&i.output<29)||type==33||type==35||type==43||type==44||type==47||originalBuildingIsCropField(type)){
            const unsigned resource=type==28?12:type==194?19:type==196?1:i.output;if(resource>=36)return OriginalBuildingUpdateBlocker::InvalidState;
            ++totals.producers[resource];if(i.workers>0)++totals.staffedProducers[resource];}
        if(type==71||type==75||type==211||type==212||type==213){if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;unsigned active=0;
            for(unsigned off:{0x5du,0x5eu,0x5fu}){auto& v=i.hookIndustry->at(off-4);if(v){--v;++active;}}i.hookIndustry->at(0x5c-4)=uint8_t(active);}
        if(i.migrant){if(i.migrant<0||size_t(i.migrant)>=c.figures->size())return OriginalBuildingUpdateBlocker::InvalidState;
            const auto& f=c.figures->at(size_t(i.migrant));if(f.alive!=1||f.delivery!=int(e.first))i.migrant=0;}
    }
    ++totals.calls;return OriginalBuildingUpdateBlocker::None;
}
//5D1830 multiplies each ALL BUILDINGS column by its selected BUILDING
//MODS percentage,then44CC50 indexes13*dword. No executable/table IO here.
inline std::optional<std::map<uint16_t,std::array<int32_t,13>>> originalBuildingModels(const std::string& text,unsigned difficulty){
    if(difficulty>=5||text.size()>1048576||text.find('\0')!=std::string::npos)return std::nullopt;
    std::istringstream input(text);std::string line;unsigned section=0,mods=0;std::array<int32_t,13> modifier{};
    std::map<uint16_t,std::array<int32_t,13>> out;
    while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line=="BUILDING MODS"){section=1;continue;}if(line=="ALL BUILDINGS"){if(mods!=5)return std::nullopt;section=2;continue;}
        if(line=="HOUSE MODS"){if(section!=2||out.size()!=269)return std::nullopt;return out;}
        const auto open=line.find("{,");if(!section||open==std::string::npos)continue;
        std::string fields=line.substr(open+2);std::replace(fields.begin(),fields.end(),',',' ');std::istringstream values(fields);std::array<int32_t,13> row{};
        for(auto& v:row)if(!(values>>v))return std::nullopt;
        if(section==1){if(mods==difficulty)modifier=row;if(++mods>5)return std::nullopt;}
        else{if(out.size()>=269)return std::nullopt;for(unsigned k=0;k<13;++k)row[k]=originalBuildingPercent(row[k],modifier[k]);out.emplace(uint16_t(out.size()),row);}}
    return std::nullopt;
}
//Size1 uses4B0710's y/x perimeter. Size2..6 use44CDE0's generated
//top from x0,then right,bottom,left,remainder top. Order affects shadows.
inline std::vector<std::pair<int,int>> originalBuildingInfluenceRing(unsigned size,unsigned radius){
    std::vector<std::pair<int,int>> out;if(!size||size>6||!radius||radius>10)return out;
    const int left=-int(radius),right=int(size)+int(radius)-1;int x=0,y=left;
    if(size==1){for(int yy=left;yy<=right;++yy)for(int xx=left;xx<=right;++xx)if(xx==left||xx==right||yy==left||yy==right)out.emplace_back(xx,yy);return out;}
    for(;x<right;++x)out.emplace_back(x,y);for(;y<right;++y)out.emplace_back(x,y);
    for(;x>left;--x)out.emplace_back(x,y);for(;y>left;--y)out.emplace_back(x,y);
    for(;x<0;++x)out.emplace_back(x,y);return out;
}
inline OriginalBuildingUpdateBlocker originalBuildingDesirabilityStep(OriginalBuildingUpdateContext& c){
    if(!c.buildingModels||!c.terrain||!c.terrainOwners||!c.resourceGrowth||!c.activeSide||!c.cropBase||!c.buildings||!c.buildingInputs)
        return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& feature=c.resourceGrowth->surface.feature;auto& sub=c.resourceGrowth->surface.subTile;
    if(feature.size()!=51984||sub.size()!=51984||c.terrain->size()!=51984||c.terrainOwners->size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;
    std::vector<int8_t> grid(51984);
    const auto influence=[&](int x,int y,unsigned size,int value,int step,int change,int range)->bool{
        if(!size||size>6||range>10)return false;if(!value)return true;const bool negative=value<0;std::array<int,16> shadows{};
        for(int radius=1;radius<=range;++radius){const auto ring=originalBuildingInfluenceRing(size,unsigned(radius));for(const auto& offset:ring){
            const int xx=x+offset.first,yy=y+offset.second;if(xx< -1||yy< -1||xx>int(*c.activeSide)||yy>int(*c.activeSide))continue;
            const bool clipped=x-radius< -1||y-radius< -1||x+int(size)+radius-1>int(*c.activeSide)||y+int(size)+radius-1>int(*c.activeSide);
            //44F0DE's clipped branch tests each perimeter coordinate,but
            //repeatedly writes101C560 (the source origin),without shadows.
            const int64_t cell=int64_t(*c.cropBase)+228LL*(clipped?y:yy)+(clipped?x:xx);if(cell<0||cell>=51984)return false;const size_t at=size_t(cell);
            //44ED90 uses x*4/y*4 (+size*2 for size>1) in its sector call.
            const int sector=originalFigureServiceSector(xx-4*x-(size>1?int(2*size):0),yy-4*y-(size>1?int(2*size):0));
            if(!clipped&&value<0){if(feature[at]&4){if(sector>=0){if(!shadows[size_t(sector)]||radius<shadows[size_t(sector)])shadows[size_t(sector)]=radius;
                        if(ring.size()<16&&!(sector&1)){if(shadows[size_t((sector+2)&15)]==1)shadows[size_t((sector+1)&15)]=radius;if(shadows[size_t((sector+14)&15)]==1)shadows[size_t((sector+15)&15)]=radius;}}continue;}
                if(sector>=0&&shadows[size_t(sector)]&&radius>shadows[size_t(sector)])continue;}
            grid[at]=int8_t(std::clamp(originalBuildingAdd32(int(grid[at]),value),-100,100));}
            if(step<=0||radius%step==0){const int next=originalBuildingAdd32(value,change);value=negative?std::min(0,next):std::max(0,next);}}
        return true;};
    for(const auto& b:*c.buildings){const auto& i=c.buildingInputs->at(b.first);if((i.alive!=1&&i.alive!=3)||i.parent)continue;
        const auto model=c.buildingModels->find(b.second.type);if(model==c.buildingModels->end())return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& m=model->second;
        if(!m[1]||m[4]<=0)continue;
        //Market+16C delegates542D10 to the28-row orientation descriptor.
        //Its last row is(3,6)/(6,3),so these are inclusive bounds.
        if(b.second.type==59||b.second.type==60){
            if(!b.second.imageInputs||!b.second.imageInputs->marketOrientation||*b.second.imageInputs->marketOrientation>1)return OriginalBuildingUpdateBlocker::InvalidState;
            //44E7F0 consults process8254E4 for nonnegative influence. Until
            //that input is supplied,positive rectangular influence refuses.
            if(m[1]>=0)return OriginalBuildingUpdateBlocker::MissingContext;
            const bool rotated=*b.second.imageInputs->marketOrientation==1;
            const int side=b.second.type==60?5:3;
            int left=b.second.x,top=b.second.y,right=left+(rotated?6:side),bottom=top+(rotated?side:6),value=m[1],counter=1;
            std::array<int,16> shadows{};
            for(int radius=1;radius<=std::min(10,m[4]);++radius){
                if(value>=0)return OriginalBuildingUpdateBlocker::MissingContext; //8254E4,including sign changes.
                const int centerX=((left+right)/2)*4,centerY=((top+bottom)/2)*4;
                for(int y=top-1;y<=bottom+1;++y)for(int x=left-1;x<=right+1;++x){
                    if(y!=top-1&&y!=bottom+1&&x!=left-1&&x!=right+1)continue;
                    const int64_t cell=int64_t(*c.cropBase)+228LL*y+x;if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                    const size_t at=size_t(cell);const int sector=originalFigureServiceSector(x-centerX,y-centerY);
                    if(value<0&&sector>=0){if(feature[at]&4){
                            if(!shadows[size_t(sector)]||radius<shadows[size_t(sector)])shadows[size_t(sector)]=radius;
                            if(radius==1&&!(sector&1)){if(shadows[size_t((sector+2)&15)]==1)shadows[size_t((sector+1)&15)]=1;if(shadows[size_t((sector+14)&15)]==1)shadows[size_t((sector+15)&15)]=1;}continue;}
                        if(shadows[size_t(sector)]&&radius>shadows[size_t(sector)])continue;}
                    grid[at]=int8_t(std::clamp(originalBuildingAdd32(int(grid[at]),value),-100,100));}
                //44EAED increments its initial1 counter BEFORE comparison;
                //unlike44ECD0,the rectangle delta is not clamped atzero.
                if(++counter>=m[2]){value=originalBuildingAdd32(value,m[3]);counter=0;}
                --left;--top;++right;++bottom;
            }
            continue;
        }
        if(!influence(b.second.x,b.second.y,b.second.size,m[1],m[2],m[3],std::min(10,m[4])))return OriginalBuildingUpdateBlocker::InvalidState;}
    const auto rows=originalBuildingResourceRows(*c.activeSide,*c.cropBase);if(!rows)return OriginalBuildingUpdateBlocker::InvalidState;
    for(unsigned y=0;y<rows->size();++y)for(unsigned n=0;n<rows->at(y).second;++n){const size_t cell=rows->at(y).first+n;const unsigned owner=c.terrainOwners->at(cell);unsigned model=0;
        if(owner){const auto b=c.buildings->find(owner);if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
            if(b->second.type==111||b->second.type==113)model=b->second.type;}
        if(!model){if(sub[cell]&0x80){if(c.terrain->at(cell)&2)model=2;else{sub[cell]&=0x7f;continue;}}else if(c.terrain->at(cell)&0x20)model=115;
            else if(c.terrain->at(cell)&0x1000){const int xx=int(cell-*c.cropBase)%228;
                if(!influence(xx,int(y),1,-2,1,1,2))return OriginalBuildingUpdateBlocker::InvalidState;continue;}else continue;}
        const auto m=c.buildingModels->find(uint16_t(model));if(m==c.buildingModels->end())return OriginalBuildingUpdateBlocker::MissingContext;
        if(!influence(int(cell-*c.cropBase)%228,int(y),1,m->second[1],m->second[2],m->second[3],std::min(10,m->second[4])))return OriginalBuildingUpdateBlocker::InvalidState;}
    c.desirability=std::move(grid);++c.desirabilityCalls;return OriginalBuildingUpdateBlocker::None;
}
//4ACD10:single-cell+1F8=4273D0 reads origin;larger footprints
//take the signed maximum over the size-square,then byte+60 adds10.
inline OriginalBuildingUpdateBlocker originalBuildingApplyDesirability(OriginalBuildingUpdateContext& c){
    if(!c.buildings||!c.buildingInputs)return OriginalBuildingUpdateBlocker::MissingContext;
    if(std::none_of(c.buildingInputs->begin(),c.buildingInputs->end(),[](const auto& e){return e.second.alive==1||e.second.alive==3;}))
        return OriginalBuildingUpdateBlocker::None;
    if(!c.desirability||c.desirability->size()!=51984)return OriginalBuildingUpdateBlocker::MissingContext;
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;auto b=c.buildings->find(e.first);
        if(b==c.buildings->end()||!b->second.imageInputs||!b->second.size||b->second.size>6)return OriginalBuildingUpdateBlocker::InvalidState;
        const uint32_t origin=b->second.imageInputs->gridIndex;int value=-9999;
        for(unsigned y=0;y<b->second.size;++y)for(unsigned x=0;x<b->second.size;++x){const uint64_t cell=uint64_t(origin)+228*y+x;if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
            value=std::max(value,int(c.desirability->at(size_t(cell))));}
        i.desirability=int8_t(uint8_t(value+(i.desirabilityBonus?10:0)));
        if(i.modelDesirabilityBonus)i.modelDesirability=int8_t(uint8_t(value+(*i.modelDesirabilityBonus?10:0)));}
    return OriginalBuildingUpdateBlocker::None;
}
//5D1830 house rows add HOUSE MODS then445480 clamps each column[-99,100].
inline std::optional<std::map<int,std::array<int32_t,24>>> originalBuildingHouseModels(const std::string& text,unsigned difficulty){
    if(difficulty>=5||text.size()>1048576||text.find('\0')!=std::string::npos)return std::nullopt;
    std::istringstream input(text);std::string line;unsigned section=0,mods=0;std::array<int32_t,24> modifier{};std::map<int,std::array<int32_t,24>> out;
    while(std::getline(input,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line=="HOUSE MODS"){section=1;continue;}if(line=="ALL HOUSES"){if(section!=1||mods!=5)return std::nullopt;section=2;continue;}
        const auto open=line.find("{,");if(!section||open==std::string::npos)continue;std::string fields=line.substr(open+2);std::replace(fields.begin(),fields.end(),',',' ');std::istringstream values(fields);std::array<int32_t,24> row{};
        for(auto& v:row)if(!(values>>v))return std::nullopt;
        if(section==1){if(mods==difficulty)modifier=row;if(++mods>5)return std::nullopt;}
        else{if(out.size()>=15)return std::nullopt;for(unsigned k=0;k<24;++k)row[k]=std::clamp(originalBuildingAdd32(row[k],modifier[k]),-99,100);out.emplace(int(out.size()),row);}}
    if(section!=2||out.size()!=15)return std::nullopt;return out;
}
//51A3F0: current/next model services. House1 runtime12..39 has wire
//offset-1; religion runtimeD..10 has no displacement. No missing input is0.
// Requirement index comes from the supplied EmperorBuildingModels header.
// A value of zero means all listed services and goods are sufficient;
// nullopt means the input/model was unavailable.
inline std::optional<unsigned> originalBuildingHouseFirstShortfall(const OriginalBuildingUpdateState& s,const OriginalBuildingUpdateContext& c,bool next){
    if(!s.inputs.house||!c.houseModels)return std::nullopt;int model=s.inputs.model;
    if(next)model=s.building.type==11?model+2:model==7||model==14||model==8?model:model+1; //51A370
    const auto found=c.houseModels->find(model);if(found==c.houseModels->end())return std::nullopt;const auto& m=found->second;const auto& h=*s.inputs.house;
    const auto byte=[&](unsigned runtime){return h.at(runtime-(runtime>=0x12?1:0)-4);};
    const auto word=[&](unsigned runtime){return detail::i16(h.data()+runtime-1-4);};
    if(m[3]&&!s.inputs.houseWater)return 3;
    if(byte(0x36)<m[8])return 8;
    for(const auto& requirement:std::array<std::pair<unsigned,unsigned>,8>{{{5,0x2c},{6,0x2b},{7,0x2e},{4,0x2a},{2,0x2d},{21,0xd},{22,0x10},{23,0xf}}}){
        if(!m[requirement.first])continue;
        if(requirement.first==23){if(!byte(0xf)&&!byte(0xe))return 23;}
        else if(!byte(requirement.second))return requirement.first;
    }
    for(const auto& requirement:std::array<std::pair<unsigned,unsigned>,4>{{{10,0x16},{9,0x14},{11,0x1e},{12,0x18}}}){
        if(word(requirement.second)<m[requirement.first])return requirement.first;
    }
    if(word(0x1a)<m[13]&&word(0x1c)<m[13])return 13;
    return 0;
}
inline std::optional<bool> originalBuildingHouseRequirements(const OriginalBuildingUpdateState& s,const OriginalBuildingUpdateContext& c,bool next){
    const auto shortfall=originalBuildingHouseFirstShortfall(s,c,next);
    return shortfall?std::make_optional(*shortfall==0):std::nullopt;
}
// 0x4BC220 invokes the house redraw at load; 0x519F30 sends a vacant
// small house to 0x519060, which writes type 3 and model 0 at 0x519084.
inline bool originalBuildingLoadVacantHouse(OriginalBuildingUpdateState& state){
    auto& b=state.building;auto& i=state.inputs;
    if((i.alive!=1&&i.alive!=3)||b.type<2||b.type>10||!i.house||i.house->at(55)||i.residents!=0)return false;
    b.type=3;i.model=0;return true;
}
// 519120/518EF0, typed 8541BC dispatch.
// HYPOTHESIS(common-apartment-evolution): installed apartment graphics have
// the same footprint as cottages, so use the ordinary in-place conversion.
inline OriginalBuildingUpdateBlocker originalBuildingHouseEvolutionStep(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c){
    auto& i=s.inputs;auto& b=s.building;if(!originalBuildingIsHouse(b.type)||(i.alive!=1&&i.alive!=3))return OriginalBuildingUpdateBlocker::None;
    if((b.type==9||b.type==10)&&c.monthlyRolloverHypotheses!=true)return OriginalBuildingUpdateBlocker::HousingEvolution;
    if(!c.cropBase||!c.activeSide||!c.terrainOwners||c.terrainOwners->size()!=51984||!b.imageInputs||!i.house)return OriginalBuildingUpdateBlocker::HousingEvolution;
    auto& image=*b.imageInputs;const uint64_t expected=uint64_t(*c.cropBase)+b.x+228u*b.y;
    if(image.gridIndex>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
    if(image.gridIndex!=expected||c.terrainOwners->at(image.gridIndex)!=b.slot){++c.ownershipRepairs[3];bool found=false;
        for(unsigned y=0;y<*c.activeSide&&!found;++y)for(unsigned x=0;x<*c.activeSide;++x){const uint64_t cell=uint64_t(*c.cropBase)+228u*y+x;if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
            if(c.terrainOwners->at(size_t(cell))==b.slot){image.gridIndex=uint32_t(cell);b.x=uint16_t(x);b.y=uint16_t(y);found=true;break;}}
        if(!found){++c.ownershipRepairs[2];i.alive=4;return OriginalBuildingUpdateBlocker::None;}}
    c.houseEvolutionResult=0;
    if(b.type==11){
        // 8541BC[11] -> 519870 calls 51A3F0 with 2 and discards its result.
        // The unoccupied elite lot keeps its model and footprint here.
        if(i.model!=8||!originalBuildingHouseRequirements(s,c,true).has_value())return OriginalBuildingUpdateBlocker::HousingEvolution;
    }else if((b.type==2||b.type==3)&&i.residents<=0){} //519180/519200 early return
    else{
        if(!c.evolutionDisabled)return OriginalBuildingUpdateBlocker::HousingEvolution;
        if(!*c.evolutionDisabled){if(!c.forceHouseEvolution||!c.houseModels||!i.modelDesirability)return OriginalBuildingUpdateBlocker::HousingEvolution;
            const auto model=c.houseModels->find(i.model);if(model==c.houseModels->end())return OriginalBuildingUpdateBlocker::MissingContext;
            int direction=b.type==12||*c.forceHouseEvolution?1:int(*i.modelDesirability)<=model->second[0]?-1:int(*i.modelDesirability)>=(i.model>=19?1000:model->second[1])?1:0;
            auto requirements=originalBuildingHouseRequirements(s,c,false);if(!requirements)return OriginalBuildingUpdateBlocker::MissingContext;
            if(!*requirements)direction=-1;else if(direction==1){requirements=originalBuildingHouseRequirements(s,c,true);if(!requirements)return OriginalBuildingUpdateBlocker::MissingContext;direction=int(*requirements);}
            c.houseEvolutionResult=direction;
            // 519880..519D37 uses distinct grace periods for elite housing.
            const unsigned grace=b.type==12?11:b.type==13?49:b.type>=14?17:9;
            auto& delay=i.house->at(56-4);bool deferred=false;
            if(b.type!=2){if(direction==-1&&delay<grace){++delay;deferred=true;}else delay=0;}
            if(!deferred&&direction){
                const int lower=b.type>=12?12:b.type==2?2:3;
                const int upper=b.type>=12?17:10;
                const int target=std::clamp(int(b.type)+direction,lower,upper);
                //518DE0 updates the semantic type/model,then existing selector.
                if(target!=b.type){auto converted=b;converted.type=uint16_t(target);
                    if((target==9||target==10)&&c.monthlyRolloverHypotheses!=true)return OriginalBuildingUpdateBlocker::HousingEvolution;
                    if(!originalBuildingBaseSelection(converted))return OriginalBuildingUpdateBlocker::HousingEvolution;
                    b=std::move(converted);i.model=int16_t(std::max(0,target-3));
                    // 518E0B/518E1E write the same object observed by 4AD415.
                    if(c.houses){const auto house=c.houses->find(b.slot);if(house!=c.houses->end()){
                        house->second.type=b.type;house->second.model=i.model;}}
                    ++c.houseConversions;c.buildingRedraws.insert(b.slot);}}}}
    //519F90 (+A8) consumes model goods at part0/7; it is not a redraw.
    if(*c.monthPart==0||*c.monthPart==7){if(i.residents){if(!c.houseModels||!c.houseModels->count(i.model))return OriginalBuildingUpdateBlocker::HousingEvolution;
            const auto& m=c.houseModels->at(i.model);auto& h=*i.house;
            for(const auto& use:std::array<std::pair<unsigned,unsigned>,6>{{{10,0x16},{9,0x14},{11,0x1e},{12,0x18},{13,0x1a},{13,0x1c}}})if(m[use.first]>0){
                const unsigned at=use.second-1-4;const int16_t left=int16_t(std::max(0,int(detail::i16(h.data()+at))-m[use.first]));h[at]=uint8_t(left);h[at+1]=uint8_t(uint16_t(left)>>8);}}
        ++c.houseRedraws;}
    image.word20=i.residents;image.houseByte3c=i.house->at(55);++c.houseEvolutionCalls;return OriginalBuildingUpdateBlocker::None;
}
//4ACC40 ->428C40. Active ordinary+ A0=4E1C20 is RET; houses
//with accepting+9 return before+A0. Service+A0=51BBC0->51CEC0.
// Repair checkpoints made before the mill lifecycle released its Goods record.
// The currently bound policy identifies the replacement; only duplicate records
// for that same player-built mill are retired.
inline void originalBuildingRepairDuplicateMillGoods(OriginalBuildingUpdateContext& c,size_t slot){
    if(!c.goodsRecords||!c.buildingLinks||!c.buildingLinks->count(slot))return;
    const auto& b=c.buildingLinks->at(slot);
    if(b.type!=53||!b.storagePolicy||!*b.storagePolicy||*b.storagePolicy>=c.goodsRecords->size())return;
    const auto& current=c.goodsRecords->at(*b.storagePolicy);
    if(!current.alive||current.owner!=int(slot))return;
    for(size_t n=1;n<c.goodsRecords->size();++n)if(n!=*b.storagePolicy){auto& r=c.goodsRecords->at(n);if(r.alive&&r.owner==int(slot))r.alive=0;}
}
inline OriginalBuildingUpdateBlocker originalBuildingLifecycleStep(OriginalBuildingUpdateState& s,OriginalBuildingUpdateContext& c){
    auto& i=s.inputs;const auto type=s.building.type;
    if(i.alive==3)i.alive=1;
    if(i.alive!=1){if(i.alive==0)return OriginalBuildingUpdateBlocker::None;
        //428C40 removes alive4/5. This retained-record service publishes
        //the tombstone;fresh allocation still uses its explicit saved FIFO.
        if(c.disasters&&(i.alive==4||i.alive==5)){
            if(originalBuildingIsHouse(type)&&c.houses&&c.houses->count(s.building.slot)){
                // HYPOTHESIS(house-registry-lifecycle-removal): the 428C40
                // lifecycle removes the house from 5177B0 as it becomes inactive.
                if(c.inactiveHouseRegistryHypothesis!=true)return OriginalBuildingUpdateBlocker::UnclosedPhase;
                c.houses->erase(s.building.slot);}
            if(type==53){
                // 428C8A -> +C4 -> +AC -> 554EF0 -> 5D47A0:
                // release the mill's Goods record and clear its +62 index.
                if(!c.buildingLinks||!c.buildingLinks->count(s.building.slot)||!c.goodsRecords)return OriginalBuildingUpdateBlocker::MissingContext;
                auto& link=c.buildingLinks->at(s.building.slot);
                if(!link.storagePolicy)return OriginalBuildingUpdateBlocker::MissingContext;
                const size_t policy=*link.storagePolicy;
                if(policy>=c.goodsRecords->size())return OriginalBuildingUpdateBlocker::InvalidState;
                if(policy){c.goodsRecords->at(policy).alive=0;link.storagePolicy=0;}
            }
            i.alive=0;return OriginalBuildingUpdateBlocker::None;}
        return OriginalBuildingUpdateBlocker::UnclosedPhase;}
    // 428C40: live canal and marker +B8 returns false; +A0 is 4E1C20 (ret).
    if(originalDynastyExtra(type)||originalBuildingCommonServices(type)||type==110||type==203||type==210||type==38||type==52||type==94||type==209||type==233||(type==161&&c.disasters)){++c.lifecycleCalls;return OriginalBuildingUpdateBlocker::None;}
    if(originalBuildingIsHouse(type)&&i.houseInUse){++c.lifecycleCalls;return OriginalBuildingUpdateBlocker::None;}
    if(type==125){ // 508250 updates its chosen input while staffed.
        if(i.workers>0){const auto input=originalBuildingPaperInput(c);if(!input)return OriginalBuildingUpdateBlocker::MissingContext;
            if(i.model!=*input){i.model=*input;i.stock=0;if(c.buildingLinks&&c.buildingLinks->count(s.building.slot))c.buildingLinks->at(s.building.slot).traderFaction=*input;}}
        if(i.workers>0&&i.stock>0){if(!i.hookIndustry)return OriginalBuildingUpdateBlocker::MissingContext;
            int16_t progress=originalBuildingSignedWord(uint16_t(int(detail::i16(i.hookIndustry->data()))+1));
            if(progress>=100){progress=0;i.stock=std::max<int16_t>(0,int16_t(i.stock-100));}
            i.hookIndustry->at(0)=uint8_t(progress);i.hookIndustry->at(1)=uint8_t(uint16_t(progress)>>8);}
        ++c.lifecycleCalls;return OriginalBuildingUpdateBlocker::None;
    }
    if(type==219){ // 5ABAA0 uses the first Industrial data word as consumption progress.
        if(!i.hookIndustry||!c.employmentModel||!c.employmentModel->count(type))return OriginalBuildingUpdateBlocker::MissingContext;
        const int required=i.laborDisabled?0:c.employmentModel->at(type);
        const int percent=required>0?int(i.workers)*100/required:0;
        if(percent>0&&i.stock>0){
            int16_t progress=detail::i16(i.hookIndustry->data());
            progress=originalBuildingSignedWord(uint16_t(int(progress)+int(std::nearbyint(double(percent)*0.01))));
            if(progress>=100){progress=0;i.stock=std::max<int16_t>(0,int16_t(i.stock-100));}
            i.hookIndustry->at(0)=uint8_t(progress);i.hookIndustry->at(1)=uint8_t(uint16_t(progress)>>8);
        }
    }else if(type==72||type==124||type==127){
        if(!c.buildingModels||!c.buildingModels->count(type)||!i.modelDesirability||!i.modelUpgrade)return OriginalBuildingUpdateBlocker::MissingContext;
        const int threshold=c.buildingModels->at(type)[10];
        if(threshold>0){const bool upgraded=i.model>0||*i.modelUpgrade!=0;
            if((int(*i.modelDesirability)<threshold&&upgraded)||(int(*i.modelDesirability)>=threshold&&!upgraded)){
                i.model=int16_t(int(*i.modelDesirability)>=threshold);if(s.building.wellImageInputs)s.building.wellImageInputs->word16=i.model;
                ++c.modelChanges;c.buildingRedraws.insert(s.building.slot);}}}
    // Both guild tables use +B8=413A00 and +A0=4E1C20 in the live lifecycle.
    // 235 reaches 428C40 through the same generic 0x7AB59C table as the types
    // below: +0xB8 is 0x413A00 (false), so the 428DE6 removal arm is skipped
    // and +0xA0 is 0x4E1C20 (ret). Lifecycle is a verified no-op.
    // HYPOTHESIS(player-fishing-quay-lifecycle): type31 shares the 51CE00
    // industry base, so 428C40 reaches the same 413A00/4E1C20 no-op pair as
    // 35/36/38/40/43/44/47. Compare vtable 0x7C0C68 +B8/+A0 with a saved
    // industry class before treating it as proven.
    else if(type!=2&&type!=3&&type!=4&&type!=5&&type!=6&&type!=7&&type!=8&&type!=31&&type!=33&&type!=35&&type!=36&&type!=38&&type!=40&&type!=43&&type!=44&&type!=47&&type!=53&&type!=54&&type!=58&&type!=59&&type!=60&&type!=62&&type!=65&&type!=66&&type!=67&&type!=68&&type!=69&&type!=71&&type!=119&&type!=122&&type!=126&&type!=28&&type!=192&&type!=193&&type!=194&&type!=195&&type!=196&&type!=197&&type!=198&&type!=199&&type!=239&&type!=207&&type!=208&&type!=211&&type!=212&&type!=214&&type!=215&&type!=219&&type!=226&&type!=231&&type!=235&&type!=236)
        return OriginalBuildingUpdateBlocker::UnclosedPhase;
    ++c.lifecycleCalls;return OriginalBuildingUpdateBlocker::None;
}
//42A700(+134),42A980(+130). The square walk is the prefix of the
//spiral table820368:origin,then successive right/bottom/left/top rings.
//No speech or CRT draw is consumed by the type2 constructor4C92D0.
inline OriginalBuildingUpdateBlocker originalBuildingIgnite(OriginalBuildingUpdateContext& c,size_t slot){
    if(!c.disasters)return OriginalBuildingUpdateBlocker::RiskAndFire;
    if(!c.buildings||!c.buildingInputs||!c.terrain||!c.terrainRandom||!c.buildings->count(slot)||!c.buildingInputs->count(slot))return OriginalBuildingUpdateBlocker::MissingContext;
    const auto& b=c.buildings->at(slot);auto& i=c.buildingInputs->at(slot);
    if(b.type==111||b.type==113)return OriginalBuildingUpdateBlocker::None;
    if(!b.imageInputs||!b.size||b.size>6||c.terrain->size()!=51984||c.terrainRandom->size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;
    i.fireRisk=i.damageRisk=i.distance=0;
    std::vector<std::pair<int,int>> offsets{{0,0}};
    for(int radius=1;radius<int(b.size);++radius){for(int y=0;y<=radius;++y)offsets.emplace_back(radius,y);
        for(int x=radius-1;x>=0;--x)offsets.emplace_back(x,radius);}
    for(const auto& d:offsets){const int64_t cell=int64_t(b.imageInputs->gridIndex)+d.first+228LL*d.second;
        if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        if(c.terrain->at(size_t(cell))&4)continue;
        i.word34=i.workers=0;i.suppression=i.burning=int16_t((i.fireDirection&7)+1);i.fireSuppressed=0;i.fireproof=1;
        const auto allocated=originalBuildingAllocateService(c,2,1,int16_t(int(b.x)+d.first),int16_t(int(b.y)+d.second),0);
        if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*allocated){auto& f=c.figures->at(*allocated);originalFigureFreeTarget(f);f.speed=1;f.subtype=uint8_t(b.type);f.delivery=int16_t(slot);
            c.disasters->figureEffects.push_back({*allocated,int32_t(c.terrainRandom->at(size_t(cell))%5),uint8_t(b.type)});}}
    // Both represented callers use the zero second argument of 42A700,
    // which increments Population+2B88 (13124E8), including ordinary fires.
    if(c.figureServices&&c.figureServices->arsonCounters)++c.figureServices->arsonCounters->at(2);
    ++c.disasters->ignitions;return OriginalBuildingUpdateBlocker::None;
}
//42AAA0 ->42A5A0 replaces each dry footprint cell with independent
//type161,then optionally4E2BA0 emits visual debris.417460's viewport
//decision is explicit because it is not a saved clock or terrain property.
inline OriginalBuildingUpdateBlocker originalBuildingDebris(OriginalBuildingUpdateContext& c,int16_t x,int16_t y,unsigned size){
    if(!c.disasters||!c.disasters->effectPlacementCulled||!c.figureServices)return OriginalBuildingUpdateBlocker::MissingContext;
    if(size>1){unsigned made=0;for(unsigned yy=0;yy<size;++yy)for(unsigned xx=0;xx<size;++xx)if((originalFigureRandomNext(*c.figureServices)&3)==0){
            const auto result=originalBuildingDebris(c,int16_t(x+int(xx)),int16_t(y+int(yy)),1);if(result!=OriginalBuildingUpdateBlocker::None)return result;++made;}
        if(made)return OriginalBuildingUpdateBlocker::None;
        const auto xx=originalFigureRandomNext(*c.figureServices)%size,yy=originalFigureRandomNext(*c.figureServices)%size;
        return originalBuildingDebris(c,int16_t(x+int(xx)),int16_t(y+int(yy)),1);}
    if(*c.disasters->effectPlacementCulled)return OriginalBuildingUpdateBlocker::None;
    if(!c.disasters->visualEffectCount)return OriginalBuildingUpdateBlocker::MissingContext;
    for(const auto& corner:std::array<std::pair<int,int>,4>{{{0,0},{1,0},{1,1},{0,1}}})for(const auto& delta:std::array<std::pair<int,int>,3>{{{0,1},{1,0},{1,1}}}){
        if(*c.disasters->visualEffectCount>=3000)return OriginalBuildingUpdateBlocker::None;
        const auto allocated=originalBuildingAllocateService(c,1,1,x,y,0);if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(!*allocated)return OriginalBuildingUpdateBlocker::None;
        ++*c.disasters->visualEffectCount;
        auto& f=c.figures->at(*allocated);f.freeMovement=1;f.effectKind=0;f.effectFlags=2;f.hidden=0; //4174E0 +5=0,+14=1
        const unsigned offset=originalFigureRandomNext(*c.figureServices)&3;
        f.destinationX=originalBuildingSignedWord(uint16_t(int(x)+(corner.first?1:-1)*delta.first*int(offset)));
        f.destinationY=originalBuildingSignedWord(uint16_t(int(y)+(corner.second?1:-1)*delta.second*int(offset)));
        originalFigureFreeTarget(f);f.speed=uint8_t((originalFigureRandomNext(*c.figureServices)&3)+1);
        c.disasters->figureEffects.push_back({*allocated,int32_t(originalFigureRandomNext(*c.figureServices)%5),0});}
    return OriginalBuildingUpdateBlocker::None;
}
// 42D606 scans the pool in ascending order. The saved free list predates
// buildings removed in play. HYPOTHESIS(destroyed-building-slot-unreserved):
// 5EF4F0 does not reserve those retired slots in normal city play.
inline std::optional<std::pair<size_t,bool>> originalBuildingNextSlot(const OriginalBuildingUpdateContext& c){
    if(!c.disasters||!c.disasters->freeBuildingSlots||!c.buildingInputs)return std::nullopt;
    const auto& d=*c.disasters;
    const auto& free=*d.freeBuildingSlots;
    const size_t next=free.empty()?4000:free.front();
    for(const auto& [slot,input]:*c.buildingInputs){
        if(slot>=next)break;
        if(slot&&input.alive==0&&std::find(d.destroyedBuildings.begin(),d.destroyedBuildings.end(),slot)!=d.destroyedBuildings.end()){
            if(d.destroyedSlotUnreservedHypothesis!=true)return std::nullopt;
            return std::make_pair(slot,true);
        }
    }
    if(next==0||next>=4000)return std::nullopt;
    return std::make_pair(next,false);
}
inline OriginalBuildingUpdateBlocker originalBuildingDestroy(OriginalBuildingUpdateContext& c,size_t slot,bool fire,bool debris=true){
    if(!c.disasters)return OriginalBuildingUpdateBlocker::RiskAndFire;auto& d=*c.disasters;
    if(!d.freeBuildingSlots||!d.buildingSerial||!d.effectPlacementCulled||!c.buildings||!c.buildingInputs||!c.terrain||!c.terrainOwners||!c.terrainRandom||!c.resourceGrowth||!c.irrigation||!c.cropBase)return OriginalBuildingUpdateBlocker::MissingContext;
    if(!c.buildings->count(slot)||!c.buildingInputs->count(slot)||c.terrain->size()!=51984||c.terrainOwners->size()!=51984||c.terrainRandom->size()!=51984||!d.ruinImageBase)return OriginalBuildingUpdateBlocker::InvalidState;
    const auto b=c.buildings->at(slot);auto& i=c.buildingInputs->at(slot);if(!b.imageInputs||!b.size||b.size>6)return OriginalBuildingUpdateBlocker::InvalidState;
    unsigned width=b.size,height=b.size;
    if(b.type==209){ // 507AB0 -> 42CE60/42BA40: 852660 has 32 ordered cells.
        width=originalFootprintWidth(b);height=originalFootprintHeight(b);
        if(!((width==4&&height==8)||(width==8&&height==4)))return OriginalBuildingUpdateBlocker::InvalidState;
    }
    i.alive=4;if(originalBuildingIsHouse(b.type)&&i.residents){if(!c.populationTotal||!c.populationPeak)return OriginalBuildingUpdateBlocker::MissingContext;
        *c.populationTotal=std::max(0,originalBuildingSub32(*c.populationTotal,i.residents));*c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);i.residents=0;i.houseInUse=0;}
    auto& surface=c.resourceGrowth->surface;
    if(surface.image.size()!=51984||surface.subTile.size()!=51984||surface.draw.size()!=51984||surface.feature.size()!=51984||c.irrigation->image.size()!=51984||c.irrigation->owners.size()!=51984)return OriginalBuildingUpdateBlocker::MissingContext;
    for(unsigned n=0;n<width*height;++n){const unsigned x=b.type==209&&width==8?n/4:n%width;
        const unsigned y=b.type==209&&width==8?n%4:n/width;
        const uint64_t cell=uint64_t(b.imageInputs->gridIndex)+228*y+x;if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        auto& flags=c.terrain->at(size_t(cell));if(flags&4)continue;
        //4B7870 has special water/river/tree restoration branches. Keep
        //this allocation service within its independently traced dry domain.
        if(flags&(0x100u|0x4000000u|0x10000u))return OriginalBuildingUpdateBlocker::RiskAndFire;
        if(b.type==209&&debris){ // 42BAB1..D0 emits a size-four burst before each ruin allocation.
            const auto effect=originalBuildingDebris(c,int16_t(b.x+x),int16_t(b.y+y),4);
            if(effect!=OriginalBuildingUpdateBlocker::None)return effect;
        }
        const auto allocation=originalBuildingNextSlot(c);
        if(!allocation)return OriginalBuildingUpdateBlocker::RiskAndFire;
        const auto [next,reuse]=*allocation;
        if(reuse){c.buildingInputs->erase(next);c.buildings->erase(next);if(c.buildingLinks)c.buildingLinks->erase(next);
            if(c.productionInputs)c.productionInputs->erase(next);
            // HYPOTHESIS(reused-house-registry-removal): 42D70E destroys the
            // old object before replacing its slot, removing any house entry.
            if(c.houses)c.houses->erase(next);}
        else {d.freeBuildingSlots->erase(d.freeBuildingSlots->begin());if(!next||c.buildingInputs->count(next))return OriginalBuildingUpdateBlocker::InvalidState;}
        OriginalBuildingFootprint ruin;ruin.slot=next;ruin.type=161;ruin.x=uint16_t(b.x+x);ruin.y=uint16_t(b.y+y);ruin.size=1;
        ruin.imageInputs.emplace();ruin.imageInputs->gridIndex=uint32_t(cell);ruin.imageInputs->randomByte=c.terrainRandom->at(size_t(cell));
        OriginalBuildingUpdateInputs ri;ri.identity=uint32_t(next);ri.serialLowWord=uint16_t(*d.buildingSerial);ri.alive=3;ri.faction=1;ri.enabled=1;ri.fireDirection=c.terrainRandom->at(size_t(cell))&127;
        ri.random=ri.fireDirection;ri.direction=c.terrainRandom->at(size_t(cell))&6;ri.modelDesirability=0;ri.modelDesirabilityBonus=0;ri.modelUpgrade=0;ri.fireproof=1;
        // 426E60/426E6E clears common +4..+B7, including category +46
        // and supplier status +78. 4271EA writes the model category only
        // when a later labor pass visits the object.
        ri.employmentCategory=0;ri.supplierStatus=0;
        // 426E6E also clears +A0. At Qin N2684 all four active ruins
        // serialize zero here; 591670 reads this field above 350 residents.
        ri.sentimentBuildingWeight=0;
        ri.suppression=ri.burning=fire?int16_t((ri.fireDirection&7)+1):0;ri.hookIndustry.emplace();ri.nextPart=0;++*d.buildingSerial;
        c.buildings->emplace(next,ruin);c.buildingInputs->emplace(next,ri);d.createdBuildings.push_back(ruin);
        if(c.buildingLinks){OriginalFigureBuildingLink link;link.type=161;link.alive=3;link.x=int16_t(ruin.x);link.y=int16_t(ruin.y);link.cell=uint32_t(cell);link.size=1;c.buildingLinks->emplace(next,link);}
        c.terrainOwners->at(size_t(cell))=uint16_t(next);flags=(flags&0x93872794u)|0x1008u;
        surface.image[size_t(cell)]=d.ruinImageBase+(c.terrainRandom->at(size_t(cell))&7);surface.subTile[size_t(cell)]&=0xe0;surface.draw[size_t(cell)]=0x40;surface.feature[size_t(cell)]=0;
        c.irrigation->image[size_t(cell)]=surface.image[size_t(cell)];c.irrigation->owners[size_t(cell)]=uint16_t(next);c.irrigation->ownerTypes[next]=161;
        surface.terrain=*c.terrain;if(c.resourceGrowth->owners.size()==51984)c.resourceGrowth->owners[size_t(cell)]=uint16_t(next);
        //5AD440: dry161+CC=416A50(false),terrain1000 selects4000.
        if(c.movement){if(c.movement->cells.size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;c.movement->cells[size_t(cell)]=0x4000;}
        if(c.employmentModel)c.employmentModel->emplace(161,0);
        if(fire){const auto allocated=originalBuildingAllocateService(c,2,1,int16_t(ruin.x),int16_t(ruin.y),0);
            if(!allocated)return OriginalBuildingUpdateBlocker::MissingContext;if(*allocated){auto& f=c.figures->at(*allocated);originalFigureFreeTarget(f);f.speed=1;f.subtype=161;f.delivery=int16_t(next);
                d.figureEffects.push_back({*allocated,int32_t(c.terrainRandom->at(size_t(cell))%5),161});}}
        if(c.highestBuildingSlot)*c.highestBuildingSlot=std::max(*c.highestBuildingSlot,uint32_t(next));}
    d.destroyedBuildings.push_back(slot);++d.destructions;c.buildingRedraws.insert(slot);
    if(debris&&b.type!=209){const auto result=originalBuildingDebris(c,int16_t(b.x),int16_t(b.y),b.size);if(result!=OriginalBuildingUpdateBlocker::None)return result;}
    return OriginalBuildingUpdateBlocker::None;
}
//4AF9B0 resets counters before ascending unparented live-building scan.
//4AF970 rejects walls/roads and112/156..159;spread visits wind,wind-1,
//wind+1 and then4AF880 follows the saved parent/next multipart chain.
inline bool originalBuildingCanSpread(uint16_t type){
    switch(type){case 89:case 90:case 91:case 104:case 105:case 106:case 112:case 116:case 117:case 118:case 119:case 120:case 121:case 122:case 156:case 157:case 158:case 159:case 231:case 232:case 243:case 244:case 245:case 246:case 247:case 248:case 249:case 250:case 251:case 252:return false;default:return true;}
}
inline OriginalBuildingUpdateBlocker originalBuildingFireStep(OriginalBuildingUpdateContext& c,std::vector<size_t>* fireSlots=nullptr){
    if(!c.buildingInputs||!c.buildings)return OriginalBuildingUpdateBlocker::MissingContext;
    c.fireTotals[0]=c.fireTotals[1]=c.fireTotals[2]=0;
    if(fireSlots)fireSlots->clear();
    for(auto& e:*c.buildingInputs){auto& i=e.second;if((i.alive!=1&&i.alive!=3)||i.parent)continue;
        if(i.burning<0)i.suppression=i.burning=0;if(i.burning){
            if(!c.disasters)return OriginalBuildingUpdateBlocker::RiskAndFire;
            i.suppression=i.burning=originalBuildingSignedWord(uint16_t(uint16_t(i.burning)+1));
            if(i.burning>=33){i.suppression=i.burning=0;continue;} //+140=42AB20
            const auto type=c.buildings->at(e.first).type;
            if(i.burning>10&&type!=161&&type!=62&&type!=65&&type!=66&&type!=67&&type!=68&&type!=69&&type!=71){const auto destroyed=originalBuildingDestroy(c,e.first,true);if(destroyed!=OriginalBuildingUpdateBlocker::None)return destroyed;}
            if(!i.fireSuppressed){
                // 4AFAB0 appends the current slot before this scan can ignite later buildings.
                if(fireSlots&&c.fireTotals[0]<499)fireSlots->push_back(e.first);
                c.fireTotals[0]=std::min(499,c.fireTotals[0]+1);++c.fireTotals[2];
                if(!c.engineRegion)return OriginalBuildingUpdateBlocker::MissingContext;
                if((i.burning&(*c.engineRegion==0?3:7))==0){if(!c.figureServices)return OriginalBuildingUpdateBlocker::MissingContext;
                    if((originalFigureRandomNext(*c.figureServices)&3)==(i.fireDirection&3)){
                        if(!c.disasters->windDirection)return OriginalBuildingUpdateBlocker::FireWind;
                        if(*c.disasters->windDirection>7||!c.terrainOwners||c.terrainOwners->size()!=51984||!c.buildings->at(e.first).imageInputs)return OriginalBuildingUpdateBlocker::MissingContext;
                        constexpr int delta[]={-228,-227,1,229,228,227,-1,-229};const auto wind=*c.disasters->windDirection;size_t target=0;
                        for(unsigned direction:{wind,(wind+7)&7,(wind+1)&7}){const int64_t cell=int64_t(c.buildings->at(e.first).imageInputs->gridIndex)+delta[direction];if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                            const size_t owner=c.terrainOwners->at(size_t(cell));if(!owner)continue;if(!c.buildingInputs->count(owner)||!c.buildings->count(owner))return OriginalBuildingUpdateBlocker::InvalidState;
                            if(c.buildingInputs->at(owner).fireproof||!originalBuildingCanSpread(c.buildings->at(owner).type))continue;target=owner;break;}
                        if(target){const auto ignite=originalBuildingIgnite(c,target);if(ignite!=OriginalBuildingUpdateBlocker::None)return ignite;
                            size_t root=target;for(unsigned n=0;n<500&&c.buildingInputs->at(root).parent>0;++n){root=size_t(c.buildingInputs->at(root).parent);if(!c.buildingInputs->count(root))return OriginalBuildingUpdateBlocker::MissingContext;}
                            for(unsigned n=0;n<500&&root;++n){const auto next=originalBuildingIgnite(c,root);if(next!=OriginalBuildingUpdateBlocker::None)return next;
                                const auto part=c.buildingInputs->at(root).nextPart;if(!part)return OriginalBuildingUpdateBlocker::MissingContext;if(*part<0||(*part&&!c.buildingInputs->count(size_t(*part))))return OriginalBuildingUpdateBlocker::InvalidState;root=size_t(*part);}
                            ++c.disasters->spreadCalls;}}}}}}
    ++c.fireCalls;return OriginalBuildingUpdateBlocker::None;
}
inline void originalBuildingQueueFireNotice(OriginalBuildingUpdateContext& c){
    // 42A519 gates the popup with 1192A68; 547670 decrements its
    // twelve-month countdown. 546EA0 still records every notice.
    // HYPOTHESIS(fire-notice-session): the load starts at zero and the
    // normal message preferences admit the popup when its cooldown expires.
    c.notificationEffects.push_back(220);
    if(!c.disasters->fireNoticeCooldown){++c.disasters->fireNotices;c.disasters->fireNoticeCooldown=12;}
}
//4AF5D0/42A220;executable817744=5,817748=4,81774C/75C=1000.
//Per-record damage draw occurs BEFORE the slot/random phase comparison.
inline OriginalBuildingUpdateBlocker originalBuildingRiskStep(OriginalBuildingUpdateContext& c){
    if(!c.evolutionDisabled)return OriginalBuildingUpdateBlocker::MissingContext;if(*c.evolutionDisabled)return OriginalBuildingUpdateBlocker::None;
    if(!c.buildingInputs||!c.buildings||!c.buildingModels||!c.figureServices||!c.terrain||!c.terrainRandom||!c.engineRegion)return OriginalBuildingUpdateBlocker::MissingContext;
    if(c.terrain->size()!=51984||c.terrainRandom->size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;
    const unsigned phase=originalFigureRandomNext(*c.figureServices)%4;
    for(auto& e:*c.buildingInputs){auto& i=e.second;const auto& b=c.buildings->at(e.first);
        if((i.alive!=1&&i.alive!=3)||b.type==161||i.burning||originalMarketStallType(b.type)||b.type==71)continue;
        if(!b.imageInputs||b.imageInputs->gridIndex>=51984||!c.buildingModels->count(b.type))return OriginalBuildingUpdateBlocker::MissingContext;
        const auto& m=c.buildingModels->at(b.type);i.fireRisk=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(i.fireRisk))+uint32_t(m[7])));
        if((originalBuildingIsHouse(b.type)&&i.model<2)||b.type==11||(c.terrain->at(b.imageInputs->gridIndex)&0x10000))i.fireRisk=0;
        if(i.fireRisk>=1000){if(!c.disasters)return OriginalBuildingUpdateBlocker::RiskAndFire;
            i.fireRisk=1035;const auto blocker=originalBuildingDestroy(c,e.first,false);if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;continue;} //42A3D9 pushes1 then0:nonburning ruins,debris enabled
        const int damage=int(originalFigureRandomNext(*c.figureServices)%5)+1;
        if((e.first+c.terrainRandom->at(b.imageInputs->gridIndex))%4!=phase)continue;
        if(!originalBuildingIsHouse(b.type)){if(*c.engineRegion==0&&m[6])i.damageRisk=originalBuildingSignedWord(uint16_t(uint16_t(i.damageRisk)+3));
            i.damageRisk=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(i.damageRisk))+uint32_t(m[6])*unsigned(damage)));if(!m[6])i.damageRisk=0;}
        else if(i.residents>0)i.damageRisk=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(i.damageRisk))+uint32_t(m[6])*unsigned(damage)));
        else i.damageRisk=0;
        if(i.damageRisk>=1000){if(!c.disasters)return OriginalBuildingUpdateBlocker::RiskAndFire;
            // 42A54F queues message 220 before the 42A584 ignition call.
            originalBuildingQueueFireNotice(c);
            if(c.activeSide&&int(b.x)>=0&&int(b.y)>=0&&uint32_t(b.x)<*c.activeSide&&uint32_t(b.y)<*c.activeSide){
                c.lastFireLocation=std::pair<int,int>{int(b.x),int(b.y)};++c.fireLocationSerial;
            }
            i.suppression=i.burning=1;const auto blocker=originalBuildingIgnite(c,e.first);if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;}}
    ++c.riskCalls;return OriginalBuildingUpdateBlocker::None;
}
// 517DE0 sums int16 +20 residents of registered houses whose +4 state is not
// 0, 2, 5 or 6 and whose +B8 (42DD40, accepting +9) test passes.
inline int32_t originalBuildingAcceptingHousePopulation(const OriginalBuildingUpdateContext& c){
    int32_t residents=0;if(!c.buildingInputs)return residents;
    for(const auto& e:*c.buildingInputs){const auto& i=e.second;
        if(i.house&&i.alive&&i.alive!=2&&i.alive!=5&&i.alive!=6&&i.houseInUse)residents=originalBuildingAdd32(residents,i.residents);}
    return residents;
}
// 517CC0 calls 517DE0 only when 4F8A30 reports at least one elapsed month
// part since the stored date. 4F8BC0 borrows one part for an earlier phase,
// counts month 0 as 12, a month as 16 parts and a year as 192.
inline int32_t originalBuildingHouseRegistryPopulation(OriginalBuildingUpdateContext& c,uint32_t phase,int32_t recount){
    const std::array<int32_t,4> now{originalBuildingI32(phase),originalBuildingI32(*c.monthPart),originalBuildingI32(*c.month),*c.elapsedYears};
    if(c.houseRegistry){const auto& then=c.houseRegistry->date;const auto month=[](int32_t m){return uint32_t(m?m:12);};
        uint32_t parts=uint32_t(now[1])-uint32_t(then[1]);if(now[0]<then[0])--parts;
        parts+=(month(now[2])-month(then[2]))*16u+(uint32_t(now[3])-uint32_t(then[3]))*192u;
        if(originalBuildingI32(parts)<1)return c.houseRegistry->population;}
    c.houseRegistry=OriginalBuildingUpdateContext::HouseRegistry{recount,now};return recount;
}
// 5F0378 walks 875C88 from the most severe eligible row down. The
// active fifth deity limits the search to the first row (5A8420).
inline unsigned originalBuildingHouseOffenderType(int32_t risk,bool deityFive,OriginalFigureSavedServices& services){
    constexpr std::array<int,4> thresholds{70,80,85,90};
    for(int row=deityFive?0:3;row>=0;--row){
        if(risk>=thresholds[size_t(row)]&&originalFigureRandomNext(services)%1000<5)
            return unsigned(14+row);
    }
    return 0;
}
// 5F02C0 precedes 4B94A0's decay of the nine packed 3-bit effects.
inline OriginalBuildingUpdateBlocker originalBuildingMonumentStep(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings||!c.effectDecayCounter||!c.effectGrid||c.effectGrid->size()!=51984||!c.activeSide||!c.cropBase)return OriginalBuildingUpdateBlocker::MissingContext;
    // 5F02C4..D9 compares 517CC0's signed total with 350.
    // HYPOTHESIS(population-goal-registry-cache): this entry call and the
    // 533E71 load call are the modeled 517CC0 recounts. In local play 5925A0
    // skips the own city before 4401B0; unbound UI, event and religion
    // callers are assumed not to recount. Without a date the count is fresh.
    int residents=originalBuildingAcceptingHousePopulation(c);
    if(c.monthPart&&c.month&&c.elapsedYears)residents=originalBuildingHouseRegistryPopulation(c,45,residents);
    if(residents>=350){
        // HYPOTHESIS(house-watch-registry-order): use live house slots in
        // ascending order for the pointer register enumerated by 5177B0.
        for(const auto& [slot,i]:*c.buildingInputs){
            if(!i.house||(i.alive!=1&&i.alive!=3)||!i.houseInUse||!i.residents||i.watchRisk<70)continue;
            const auto building=c.buildings->find(slot);
            if(building==c.buildings->end())return OriginalBuildingUpdateBlocker::UnclosedPhase;
            const auto type=building->second.type;
            if(type<2||type>10)continue; // +204 excludes elite residences.
            if(c.inactiveHouseRegistryHypothesis!=true)return OriginalBuildingUpdateBlocker::UnclosedPhase;
            if(!c.figureServices||!c.figureServices->randomHistory||c.figureServices->randomHistory->cursor>=100||
               !c.statistics||!c.statistics->religionBonusEnabled||
               (*c.statistics->religionBonusEnabled&&!c.statistics->religionBonus))return OriginalBuildingUpdateBlocker::MissingContext;
            const bool deityFive=*c.statistics->religionBonusEnabled&&c.statistics->religionBonus==5;
            const unsigned offender=originalBuildingHouseOffenderType(i.watchRisk,deityFive,*c.figureServices);
            if(offender){
                const auto spawned=originalBuildingSpawnHouseOffender(slot,offender,c);
                if(spawned!=OriginalBuildingUpdateBlocker::None)return spawned;
            }
        }
    }
    ++*c.effectDecayCounter;if(*c.effectDecayCounter>7){*c.effectDecayCounter=0;const auto rows=originalBuildingResourceRows(*c.activeSide,*c.cropBase);if(!rows)return OriginalBuildingUpdateBlocker::InvalidState;
        for(const auto& row:*rows)for(unsigned n=0;n<row.second;++n){auto& word=c.effectGrid->at(row.first+n);for(unsigned bit=0;bit<27;bit+=3){const auto value=(word>>bit)&7;if(value)word=(word&~(7u<<bit))|((value-1)<<bit);}}}
    ++c.monumentCalls;return OriginalBuildingUpdateBlocker::None;
}
//0x84C564 rows0..8;4C1060 maps 195..199 to0..4,194 to5 and28 to8.
//4C1DD0 and 4C1F70 both index this table after that row mapping.
inline unsigned originalBuildingCropRateRow(uint16_t type){
    if(type>=195&&type<=199)return unsigned(type-195);
    if(type==194)return 5;if(originalOrchardField(type))return type-20;return 9;
}
inline float originalBuildingCropRate(uint16_t type,unsigned region){
    constexpr float rate[9][3]={{.7f,.8f,.65f},{.7f,.8f,.65f},{.45f,.65f,1.f},{.6f,.8f,.65f},{.7f,.8f,.65f},
        {.35f,.55f,.4f},{.6f,.8f,1.f},{.6f,.8f,1.f},{.85f,1.f,.8f}};
    const auto row=originalBuildingCropRateRow(type);return row<9?rate[row][region]:0.f;
}
//48E680 switches on Festival4 deity+58 and reads the type tables at
//48E730/48E7E4/48E890 plus the inline comparisons: deity0 accepts
//27,28,38,195;1 accepts199,226;2 accepts35,36,43,196;3 accepts
//39,40,41,42,48,194;4 accepts37,196. Rice197/cabbage198 never boost.
inline bool originalBuildingCropFestivalBoost(uint16_t type,int32_t deity){
    switch(deity){
    case 0:return type==27||type==28||type==38||type==195;
    case 1:return type==199||type==226;
    case 2:return type==35||type==36||type==43||type==196;
    case 3:return type==39||type==40||type==41||type==42||type==48||type==194;
    case 4:return type==37||type==196;
    default:return false;}
}
//4C1F70: one harvest is100, byte quality*float(.01) rounds to
//single precision before the x87 product with table84C564[category][region].
//Irrigation525610 is evaluated only after an eligible nearby canal is found.
inline std::optional<int32_t> originalBuildingCropForecast(const OriginalBuildingFootprint& b,const OriginalBuildingUpdateContext& c){
    if(b.type<195||b.type>199||!b.imageInputs||!c.cycleTail||!c.terrain||!c.activeSide||!c.cropBase||!c.engineRegion||
        c.terrain->size()!=51984||c.cycleTail->cropQuality.size()!=51984||*c.engineRegion<0||*c.engineRegion>2)return std::nullopt;
    if(b.imageInputs->gridIndex>=51984)return std::nullopt;
    float quality=float(c.cycleTail->cropQuality[b.imageInputs->gridIndex])*.01f;bool irrigated=false;
    for(int radius=1;radius<=5&&!irrigated;++radius){int x=-radius,y=-radius;
        for(int n=0;n<8*radius;++n){switch(n/(2*radius)){case 0:++x;break;case 1:++y;break;case 2:--x;break;case 3:--y;break;}
            const int xx=int(b.x)+x,yy=int(b.y)+y;if(xx<0||yy<0||xx>int(*c.activeSide)||yy>int(*c.activeSide))continue;
            const uint64_t cell=uint64_t(*c.cropBase)+xx+228u*yy;if(cell>=51984)return std::nullopt;const auto flags=c.terrain->at(size_t(cell));
            if(!(flags&0x800)||(flags&0x80000))continue;
            if(!c.cycleTail->waterMode)return std::nullopt;if(*c.cycleTail->waterMode)continue;
            if(!c.irrigation||!c.terrainOwners||c.terrainOwners->size()!=51984||c.irrigation->image.size()!=51984)return std::nullopt;
            const unsigned owner=c.terrainOwners->at(size_t(cell));
            if(owner){if(!c.buildings||!c.buildings->count(owner))return std::nullopt;if(c.buildings->at(owner).type!=126)continue;
                for(int delta:{-228,1,228,-1}){const int64_t at=int64_t(cell)+delta;if(at<0||at>=51984)return std::nullopt;
                    if(originalBuildingSub32(originalBuildingI32(c.irrigation->image[size_t(at)]),originalBuildingI32(c.irrigation->baseImage))<18)irrigated=true;}}
            else{const auto image=c.irrigation->image[size_t(cell)];irrigated=!image||originalBuildingSub32(originalBuildingI32(image),originalBuildingI32(c.irrigation->baseImage))<18;}
            if(irrigated)break;}}
    if(irrigated)quality=float(quality+.4f);
    return int32_t(static_cast<long double>(100)*originalBuildingCropRate(b.type,unsigned(*c.engineRegion))*quality);
}
// 4C1DD0..4C1F29: saved crop progress, Festival4, quality, irrigation,
// region and year determine the harvested quantity before the field is reset.
inline std::optional<int16_t> originalBuildingHarvestYield(const OriginalBuildingFootprint& b,const OriginalBuildingUpdateInputs& i,const OriginalBuildingUpdateContext& c){
    if(!originalBuildingIsCropField(b.type)||!i.industry||!b.imageInputs||!c.cycleTail||!c.terrain||!c.activeSide||!c.cropBase||!c.engineRegion||
       !c.elapsedYears||!c.harvestFestivalDeity||c.harvestYieldHostRounding!=true||c.terrain->size()!=51984||c.cycleTail->cropQuality.size()!=51984||
       *c.engineRegion<0||*c.engineRegion>2||b.imageInputs->gridIndex>=51984)return std::nullopt;
    //4C1DD0 row8 is(.85,1.0,.8) for mulberry,row5(.35,.55,.4) for hemp.
    const int progress=detail::i16(i.industry->data());
    const bool boost=originalBuildingCropFestivalBoost(b.type,*c.harvestFestivalDeity);
    const int base=int((int64_t(progress)*(boost?200:100))/10000);
    float quality=float(c.cycleTail->cropQuality[b.imageInputs->gridIndex])*.01f;bool irrigated=false;
    for(int radius=1;radius<=5&&!irrigated;++radius){int x=-radius,y=-radius;
        for(int n=0;n<8*radius;++n){switch(n/(2*radius)){case 0:++x;break;case 1:++y;break;case 2:--x;break;case 3:--y;break;}
            const int xx=int(b.x)+x,yy=int(b.y)+y;if(xx<0||yy<0||xx>int(*c.activeSide)||yy>int(*c.activeSide))continue;
            const uint64_t cell=uint64_t(*c.cropBase)+xx+228u*yy;if(cell>=51984)return std::nullopt;const auto flags=c.terrain->at(size_t(cell));
            if(!(flags&0x800)||(flags&0x80000))continue;
            if(!c.cycleTail->waterMode)return std::nullopt;if(*c.cycleTail->waterMode)continue;
            if(!c.irrigation||!c.terrainOwners||c.terrainOwners->size()!=51984||c.irrigation->image.size()!=51984)return std::nullopt;
            const unsigned owner=c.terrainOwners->at(size_t(cell));
            if(owner){if(!c.buildings||!c.buildings->count(owner))return std::nullopt;if(c.buildings->at(owner).type!=126)continue;
                for(int delta:{-228,1,228,-1}){const int64_t at=int64_t(cell)+delta;if(at<0||at>=51984)return std::nullopt;
                    if(originalBuildingSub32(originalBuildingI32(c.irrigation->image[size_t(at)]),originalBuildingI32(c.irrigation->baseImage))<18)irrigated=true;}}
            else{const auto image=c.irrigation->image[size_t(cell)];irrigated=!image||originalBuildingSub32(originalBuildingI32(image),originalBuildingI32(c.irrigation->baseImage))<18;}
            if(irrigated)break;}}
    //4C1DD0 ->4C0750->4C0640: the orchard rows26..28 add0.2, other fields0.35.
    if(irrigated)quality=float(quality+(b.type>=26&&b.type<=28?.2f:.35f));
    // HYPOTHESIS(harvest-yield-host-rounding): host long double reproduces
    // x87 truncation for these products; strict callers can withhold it.
    int32_t yield=int32_t(static_cast<long double>(base)*originalBuildingCropRate(b.type,unsigned(*c.engineRegion))*quality);
    if(*c.elapsedYears> -300)yield=int32_t(static_cast<long double>(yield)*1.15f);
    const uint16_t wire=uint16_t(yield);return int16_t(wire>32767?int(wire)-65536:int(wire));
}
// 593090 combines producer and crop estimates with monthly food imports
// from staffed trading stations (40E4A0).
// 40E579 computes a city total. Retain each ingredient for the food
// report without changing the fixed-width sum or the order of rounding.
struct OriginalBuildingFoodForecast {
    std::array<int32_t,10> monthlyProduction{},monthlyImports{};
    std::array<int32_t,2> totals{};
};
inline OriginalBuildingUpdateBlocker originalBuildingCalculateFoodForecast(
        const OriginalBuildingUpdateContext& c,OriginalBuildingFoodForecast& result){
    result={};
    if(!c.cycleTail||!c.buildingTotals||!c.buildings||!c.buildingInputs||!c.goodsRecords||!c.goods||!c.populationTotal)return OriginalBuildingUpdateBlocker::MonthlyCity;
    int32_t imports=0;
    for(size_t n=1;n<c.goodsRecords->size();++n){const auto& record=c.goodsRecords->at(n);if(!record.alive)continue;const auto b=c.buildings->find(size_t(record.owner));if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
        const auto& i=c.buildingInputs->at(b->first);if((i.alive!=1&&i.alive!=3)||(b->second.type!=56&&b->second.type!=58)||i.workers<=0)continue;
        const auto link=c.buildingLinks?c.buildingLinks->find(b->first):std::map<size_t,OriginalFigureBuildingLink>::const_iterator{};
        if(!c.buildingLinks||link==c.buildingLinks->end()||!link->second.storagePolicy||*link->second.storagePolicy>=c.goods->policies.size())return OriginalBuildingUpdateBlocker::MonthlyCity;
        const auto& policy=c.goods->policies[*link->second.storagePolicy];
        for(unsigned resource=1;resource<=9;++resource)if(policy.trade[resource]==5){
            // 40E579 -> 441590(resource,0) includes the partner's quota
            // bonus, then 408BA0 converts yearly 100-unit lots to months.
            if(!c.trade||link->second.traderFaction<0||link->second.traderFaction>=22)return OriginalBuildingUpdateBlocker::MonthlyCity;
            const auto& partner=c.trade->partners[size_t(link->second.traderFaction)];
            unsigned quota=partner.quota[resource];
            if(partner.quotaBonus[resource]&&quota)quota=quota==12?24:36;
            const auto monthly=originalBuildingRatio(int32_t(quota),12);if(!monthly)return OriginalBuildingUpdateBlocker::InvalidState;
            const int32_t units=std::min<int32_t>(policy.limit[resource],*monthly);
            imports=originalBuildingAdd32(imports,units);
            result.monthlyImports[resource]=originalBuildingAdd32(result.monthlyImports[resource],units);
        }}
    int32_t forecast=imports;
    for(unsigned k=0;k<2;++k){
        const auto& history=c.cycleTail->productionHistory;
        const int count=history[2*k],amount=history[2*k+1];
        if(count==-1&&amount==INT32_MIN)return OriginalBuildingUpdateBlocker::InvalidState;
        const int average=count?amount/count:250;
        const unsigned resource=k?2:4;
        const auto units=originalBuildingI32(uint32_t(average)*uint32_t(c.buildingTotals->staffedProducers[resource]));
        result.monthlyProduction[resource]=units;
        forecast=originalBuildingAdd32(forecast,units);
    }
    constexpr unsigned foods[]={7,5,6,3,1}; // fields 195..199
    int32_t crops=0;
    for(const auto& e:*c.buildings){
        const auto type=e.second.type;
        if(type<195||type>199||c.buildingInputs->at(e.first).alive!=1)continue;
        const auto value=originalBuildingCropForecast(e.second,c);
        if(!value)return OriginalBuildingUpdateBlocker::MonthlyCity;
        crops=originalBuildingAdd32(crops,*value);
        auto& annual=result.monthlyProduction[foods[type-195]];
        annual=originalBuildingAdd32(annual,*value);
    }
    for(unsigned resource:foods)result.monthlyProduction[resource]/=12;
    forecast=originalBuildingAdd32(forecast,crops/12);
    const auto a=originalBuildingRatio(forecast,25),b=originalBuildingRatio(forecast,originalBuildingPercent(*c.populationTotal,25));
    if(!a||!b)return OriginalBuildingUpdateBlocker::InvalidState;
    result.totals={*a,*b};
    return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingFoodForecastStep(OriginalBuildingUpdateContext& c){
    OriginalBuildingFoodForecast forecast;
    const auto result=originalBuildingCalculateFoodForecast(c,forecast);
    if(result==OriginalBuildingUpdateBlocker::None)c.cycleTail->foodForecast=forecast.totals;
    return result;
}
//4AC6C4: the incremented month part is compared with 15. Above it the
//wrap runs, pins the part at 15, then stores 0 and advances the month.
//4C1060 maps a crop type to its harvest row; rows 0..5 are types
//195..199 and 194 (4C108B..4C10C6). 4C16C0 accepts the month when it
//equals the first entry of that row in 7AE19C.
inline std::optional<bool> originalBuildingCropHarvestMonth(uint16_t type,uint32_t month){
    if(month>11)return std::nullopt;
    int row=-1;
    if(type>=195&&type<=199)row=int(type-195);
    else if(type==194)row=5;
    if(type==26)return month==4||month==7||month==10;
    if(type==27)return month==6||month==7;
    if(type==28)return month==5||month==8;
    if(row<0)return false;
    constexpr int harvest[]={6,10,9,11,8,8};
    return month==uint32_t(harvest[row]);
}
//4C1720, reached from 4BFF20 only for a live record whose harvest row
//matches the month being closed. +1E8 is the industrial data block.
//4C1730/3C clear its flags and progress; 4C1740..175D also clears the
//linked figure's counter and the field's reciprocal figure slot.
inline OriginalBuildingUpdateBlocker originalBuildingResetHarvestedCrops(OriginalBuildingUpdateContext& c,uint32_t closedMonth){
    if(!c.buildingInputs||!c.buildings)return OriginalBuildingUpdateBlocker::MonthlyCity;
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1)continue;
        const auto type=c.buildings->at(e.first).type;
        const auto harvest=originalBuildingCropHarvestMonth(type,closedMonth);if(!harvest)return OriginalBuildingUpdateBlocker::InvalidState;
        if(!*harvest)continue;
        if(!i.industry)return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(i.primaryFigure&&(i.primaryFigure<0||!c.figures||size_t(i.primaryFigure)>=c.figures->size()))return OriginalBuildingUpdateBlocker::MonthlyCity;
        i.industry->at(0x6a-4)=i.industry->at(0x6b-4)=0;
        i.industry->at(0)=i.industry->at(1)=0;
        if(i.primaryFigure){c.figures->at(size_t(i.primaryFigure)).counter=0;i.primaryFigure=0;}}
    return OriginalBuildingUpdateBlocker::None;
}
//591130: unemployment sentiment contribution. 4F194B..4F1967 stores the
//unemployment percentage at 1312208. Negative contributions are
//suppressed until the population reaches 350 or the historical latch is set.
inline int32_t originalBuildingUnemploymentSentiment(int32_t percent,int32_t population,bool reached350){
    const int32_t value=percent>25?-3:percent>17?-2:percent>10?-1:percent<5?1:0;
    return value<0&&population<350&&!reached350?0:value;
}
//5911D0 -> 592BD0: the index is the nearest wage setting, and 85CC5C
//contains these six signed contributions. Keep the index explicit here so
//the caller must use the same wage inputs as the original selector.
inline std::optional<int32_t> originalBuildingWageSentiment(int32_t index,int32_t population,bool reached350){
    constexpr int32_t values[]={-10,-5,-2,0,2,4};
    if(index<0||index>=6)return std::nullopt;
    const int32_t value=values[index];return value<0&&population<350&&!reached350?0:value;
}
// 591200. The unbound pieces are deliberately scoped to their own calls;
// normal play opts into them while strict premises retain the old refusal.
inline OriginalBuildingUpdateBlocker originalBuildingSentimentStep(OriginalBuildingUpdateContext& c){
    if(c.sentimentHypotheses!=true||!c.labor||!c.populationTotal||!c.populationPeak||!c.treasury||
       !c.cityEmployment||!c.buildingInputs||!c.buildings||!c.houseModels)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& l=*c.labor;if(!l.sentimentReached350||!l.previousSentiment)return OriginalBuildingUpdateBlocker::MonthlyCity;
    int32_t residents=0;for(const auto& e:*c.buildingInputs){const auto& i=e.second;const auto b=c.buildings->find(e.first);
        if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(b->second.type>=2&&b->second.type<=17&&i.alive&&i.alive!=2&&i.alive!=5&&i.alive!=6&&i.houseInUse)
            residents=originalBuildingAdd32(residents,i.residents);}
    // 517CC0/517DE0 recount registered accepting houses;591970 clamps a
    // reduction and updates the population peak via590A50.
    *c.populationTotal=std::max(0,residents);*c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);
    if(*c.populationTotal>=350)*l.sentimentReached350=1;
    const bool reached=*l.sentimentReached350!=0;const int old=l.sentiment;
    const auto wage=originalBuildingWageSentiment(l.wageBand,*c.populationTotal,reached);
    if(!wage)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const int unemployment=originalBuildingUnemploymentSentiment(c.cityEmployment->unemploymentPercent,*c.populationTotal,reached);
    // HYPOTHESIS(sentiment-tax-table): when the data-root model is missing or
    // unparseable, assume its 591180 tax contribution is zero. Normal App
    // playback uses the seven saved model rows whenever they are available.
    int tax=0;
    if(c.sentimentTaxTable&&c.accounting&&l.difficulty>=0&&l.difficulty<5){size_t selected=0;int64_t nearest=INT64_MAX;
        if(l.sentimentTaxable>10)for(size_t n=0;n<7;++n){const int64_t distance=std::abs(int64_t(c.accounting->taxRate)-c.sentimentTaxTable->rates[n]);
            if(distance<nearest){nearest=distance;selected=n;}}
        tax=c.sentimentTaxTable->values[selected][size_t(l.difficulty)];if(tax<0&&*c.populationTotal<350&&!reached)tax=0;}
    // 590F30 updates each ordinary house's common+8C and food delay+5C.
    int32_t houseSum=0,houseCount=0;const int adjustment=(40-old)/2;
    for(auto& e:*c.buildingInputs){auto& i=e.second;const auto type=c.buildings->at(e.first).type;
        if((i.alive!=1&&i.alive!=3)||type<2||type>17)continue;
        if(!i.residents){i.watchRisk=0;continue;}
        const auto model=c.houseModels->find(i.model);
        if(!i.house||!i.sentimentFoodDelay||model==c.houseModels->end())return OriginalBuildingUpdateBlocker::MonthlyCity;
        const auto& m=model->second;
        if(type<11){i.watchRisk=originalBuildingAdd32(i.watchRisk,originalBuildingAdd32(m[14],adjustment));
            i.watchRisk=std::min(100,std::max(m[15],i.watchRisk));}
        if(m[8]){int contribution=0;auto& delay=*i.sentimentFoodDelay;
            if(int(i.house->at(53-4))>=m[8]){contribution=2;delay=0;}
            else {delay=uint8_t(delay+1);if(delay>3)delay=3;contribution=delay>=3?-3:delay>=2?-2:-1;}
            houseSum=originalBuildingAdd32(houseSum,contribution);++houseCount;}
        else *i.sentimentFoodDelay=0;
    }
    int house=0;if(houseCount){house=houseSum/houseCount;const int remainder=houseSum%houseCount;
        if(std::abs(remainder)>houseCount/2)house+=houseSum<0?-1:1;}
    if(house<0&&*c.populationTotal<350&&!reached)house=0;
    // 5915C0 counts type127 wells; its contribution is at most -4.
    int32_t wells=0;for(const auto& e:*c.buildingInputs)if((e.second.alive==1||e.second.alive==3)&&c.buildings->at(e.first).type==127)++wells;
    int well=0;if(*c.populationTotal>350&&int64_t(*c.populationTotal)<=int64_t(wells)*500)
        well=-std::min(4,int(int64_t(wells)*500 / *c.populationTotal));
    // 591670 weights common+A0, excluding completed monument models.
    int32_t weighted=0,total=0;
    if(*c.populationTotal<=350)l.sentimentBuildingPercent=70;
    else for(const auto& e:*c.buildingInputs){const auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;
        if(!i.sentimentBuildingWeight)return OriginalBuildingUpdateBlocker::MonthlyCity;const int32_t w=*i.sentimentBuildingWeight;
        if(!w)continue;const unsigned t=c.buildings->at(e.first).type;
        const bool monument=(t>=76&&t<=86)||t==92||t==93||(t>=253&&t<=268);
        if(w>1&&monument&&i.model!=0)continue;total=originalBuildingAdd32(total,w>1?w:1);
        if(w>=1)weighted=originalBuildingAdd32(weighted,w>1?w:1);}
    int building=0;if(*c.populationTotal>350&&total){const int64_t percent=int64_t(weighted)*100/total;
        l.sentimentBuildingPercent=int32_t(percent);building=percent==100?2:percent>=90?1:percent>=80?0:percent>=70?-1:percent>=60?-2:percent>=50?-3:percent>=40?-4:-5;}
    int shortage=-(l.sentimentShortages>=3?4:0)-(l.sentimentShortages>=2?3:0)-(l.sentimentShortages>=1?2:0)-(*c.treasury<0?2:0);
    // HYPOTHESIS(sentiment-monuments): 55AE30's process monument registry
    // has no completed qualifying monument. It contributes zero and changes
    // no registry flags; reconstruct the registry to verify this branch.
    const int monuments=0;
    int score=originalBuildingAdd32(originalBuildingAdd32(originalBuildingAdd32(originalBuildingAdd32(tax,*wage),unemployment),house),
        originalBuildingAdd32(originalBuildingAdd32(shortage,well),originalBuildingAdd32(building,2*monuments+1)));
    const int drift=old<11?4:old<21?3:old<31?2:old<41?1:old<61?0:old<71?-1:old<81?-2:old<91?-3:-4;
    if(old<41&&score<0)score=std::min(0,originalBuildingAdd32(score,drift));
    else if(old>=61&&score>=0)score=std::max(0,originalBuildingAdd32(score,drift));
    l.sentiment=std::clamp(originalBuildingAdd32(old,score),0,100);
    // 5913E0 rounds the saved event adjustment divided by12 upward, then
    // compares it before building/well; ties retain the earlier reason.
    const int eventReason=int(std::ceil(double(l.sentimentEventAdjustment)*(1.0/12.0)));
    int worst=0;for(const auto& row:std::array<std::pair<int,int>,8>{{{house,1},{unemployment,2},{tax,3},{*wage,4},{shortage,5},{eventReason,6},{building,7},{well,8}}})
        if(row.first<worst){worst=row.first;l.sentimentReason=row.second;}
    // Both names refer to Population7+2BB4 (wire11177).
    if(c.accounting)c.accounting->festivalCount=l.sentimentReason;
    // HYPOTHESIS(sentiment-notice-state): the notice UI is available and its
    // process-only achievement flags are clear. 548920 sets UI dirty whenever
    // it crosses a displayed band, even if no message is emitted.
    const int before=*l.previousSentiment,after=l.sentiment;
    if(before/10!=after/10){int notice=0;if(before/10<after/10)notice=after/10+136;
        else if(*c.populationTotal>350){if(after>=50)notice=after/10+126;
            else {const int reason=l.sentimentReason-1;notice=after<=0?reason+51:16*(after/10)+reason+67;}}
        if(notice>0)c.notificationEffects.push_back(unsigned(notice));l.sentimentNoticeDirty=true;}
    l.previousSentiment=l.sentiment;
    if(c.figureServices&&c.figureServices->population){c.figureServices->population->total=*c.populationTotal;c.figureServices->population->peak=*c.populationPeak;}
    return OriginalBuildingUpdateBlocker::None;
}
//4AC650 ordinary parts: health, date construction468210 (returns false),
//42DA70 expiry,593090 forecast,part-specific work,then4C0570 crop decay.
// 518690 consumes one quarter of each occupied house's residents in food.
// The 4AEDF0 prelude and 5482E0 notice are separate rollover services.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyHouseFood(OriginalBuildingUpdateContext& c){
    if(!c.labor||!c.buildings||!c.buildingInputs||!c.houseModels||!c.scenarioFoodOverride)return OriginalBuildingUpdateBlocker::MonthlyCity;
    int32_t consumed=0;
    for(auto& e:*c.buildingInputs){auto& i=e.second;const auto b=c.buildings->find(e.first);
        if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(i.alive!=1||b->second.type<2||b->second.type>17)continue;
        const auto m=c.houseModels->find(i.model);if(m==c.houseModels->end()||!i.house)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int amount=int(i.residents)*25/100;
        if(*c.scenarioFoodOverride){if(!originalHouseSetGoodsWord(i.house->data(),i.house->size(),0,amount))return OriginalBuildingUpdateBlocker::InvalidState;
            i.house->at(53-4)=20;continue;}
        if(m->second[8]<=0)continue;
        const auto food=originalHouseGoodsWord(i.house->data(),i.house->size(),0);if(!food)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int taken=*food>=amount?amount:*food;
        consumed=originalBuildingAdd32(consumed,taken);
        const int left=*food>=amount?int(*food)-amount:0;
        if(!originalHouseSetGoodsWord(i.house->data(),i.house->size(),0,left))return OriginalBuildingUpdateBlocker::InvalidState;
        if(left<=0){originalHouseSetGoodsWord(i.house->data(),i.house->size(),0,0);i.house->at(53-4)=0;}
    }
    c.labor->monthlyFoodConsumed=consumed;return OriginalBuildingUpdateBlocker::None;
}
// 4AE900 -> 5180E0: accumulate each visited home's fractional tax in
// data+40, then credit the rounded difference via 5919F0(0x400).
// HYPOTHESIS(tax-no-confucius-bonus): the unbound hero query 5A8420 is
// false. Verify a city while Confucius is present and bind that query.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyTaxes(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const bool covered=std::any_of(c.buildingInputs->begin(),c.buildingInputs->end(),[&](const auto& e){
        const auto b=c.buildings->find(e.first);return b!=c.buildings->end()&&originalBuildingIsHouse(b->second.type)&&e.second.byte52;});
    if(!covered)return OriginalBuildingUpdateBlocker::None; // Existing no-tax recount hypothesis remains unchanged.
    if(!c.accounting||!c.accounting->buckets||!c.treasury||!c.houseModels||!c.desirability||c.desirability->size()!=51984)
        return OriginalBuildingUpdateBlocker::MonthlyCity;
    int percent=0;for(const auto& entry:*c.buildings)if(entry.second.type==209){
        const auto it=c.buildingInputs->find(entry.first);if(it==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(it->second.alive!=1&&it->second.alive!=3)continue;
        if(!c.employmentModel||!c.employmentModel->count(209))return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int required=it->second.laborDisabled?0:c.employmentModel->at(209);
        if(required>0)percent=std::max(0,int(it->second.workers)*100/required);break;
    }
    auto& a=*c.accounting;auto& buckets=*a.buckets;int32_t creditTotal=0;
    const long double factor=std::sqrt((long double)percent)*0.1L;
    const float storedFactor=float(factor);
    const auto rounded=[](int32_t n){return originalBuildingAdd32(n,5000)/10000;};
    for(auto& entry:*c.buildingInputs){auto b=c.buildings->find(entry.first);if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::MonthlyCity;
        auto& h=entry.second;if(!originalBuildingIsHouse(b->second.type)||(h.alive!=1&&h.alive!=3))continue;
        const auto model=c.houseModels->find(h.model);if(model==c.houseModels->end()||!h.house||!b->second.imageInputs||b->second.imageInputs->gridIndex>=51984)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int delta=int(c.desirability->at(b->second.imageInputs->gridIndex))-model->second[0];const int rate=a.taxRate;
        int multiplier=rate==0?0:rate*10+(delta>50?25:delta>40?20:delta>30?15:delta>20?10:delta>10?5:0);
        const int32_t gross=originalBuildingI32(uint32_t(multiplier)*uint32_t(h.residents)*uint32_t(model->second[18])*10u);
        int32_t missed=gross,credit=0;
        if(h.byte52){missed=int32_t(std::trunc((1.0L-factor)*gross));
            auto& bytes=*h.house;const int32_t before=originalBuildingI32(detail::u32(bytes.data()+57));
            const int32_t addition=int32_t(std::trunc((long double)storedFactor*gross));const int32_t after=originalBuildingAdd32(before,addition);
            for(unsigned n=0;n<4;++n)bytes[57+n]=uint8_t(uint32_t(after)>>(8*n));
            credit=originalBuildingSub32(rounded(after),rounded(before));creditTotal=originalBuildingAdd32(creditTotal,credit);
            auto& collected=b->second.type>10?a.taxOther:a.taxReceived;collected=originalBuildingAdd32(collected,credit);
        }
        if(missed>0){auto& uncollected=b->second.type>10?buckets.taxScratchB:buckets.taxScratchA;
            uncollected=originalBuildingAdd32(uncollected,rounded(missed));}
    }
    if(creditTotal>=0)*c.treasury=originalBuildingAdd32(*c.treasury,creditTotal);
    return OriginalBuildingUpdateBlocker::None;
}
// 4AE950 -> 591AC0(8): charge one twelfth of annual wages for the
// current employed count, then refresh the saved accounting summaries.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyWages(OriginalBuildingUpdateContext& c,bool editorMode){
    if(!c.accounting||!c.cityEmployment||!c.treasury)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& a=*c.accounting;const int32_t product=originalBuildingI32(uint32_t(a.wages)*uint32_t(c.cityEmployment->employed));
    const int32_t charge=(product/10)/12;if(editorMode||charge<0)return OriginalBuildingUpdateBlocker::None;
    *c.treasury=originalBuildingSub32(*c.treasury,charge);a.wagesPaid=originalBuildingAdd32(a.wagesPaid,charge);
    a.income=originalBuildingAdd32(a.incomeOther,originalBuildingAdd32(a.taxReceived,a.taxOther));
    a.expenses=originalBuildingAdd32(a.expensesOther,a.wagesPaid);a.profit=originalBuildingSub32(a.income,a.expenses);
    a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.treasuryForecast=originalBuildingAdd32(a.treasuryStart,a.profit);return OriginalBuildingUpdateBlocker::None;
}
// 591C50 appends the current population to the serialized 2400-month ring.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyPopulationHistory(OriginalBuildingUpdateContext& c){
    if(!c.cycleTail||!c.cycleTail->populationHistory||!c.populationTotal)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& h=*c.cycleTail->populationHistory;if(h.cursor<0||h.cursor>=2400)return OriginalBuildingUpdateBlocker::InvalidState;
    h.values[size_t(h.cursor)]=*c.populationTotal;h.cursor=(h.cursor+1)%2400;h.count=originalBuildingAdd32(h.count,1);
    return OriginalBuildingUpdateBlocker::None;
}
// 5930B0 rolls the current production and statistics into their previous slots.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyProduction(OriginalBuildingUpdateContext& c){
    if(!c.cycleTail||!c.buildingTotals)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& t=*c.cycleTail;auto& h=t.productionHistory;auto& s=t.monthlyStatistics;
    h[0]=c.buildingTotals->producers[4];h[1]=t.monthlyProduction[0];
    h[2]=c.buildingTotals->producers[2];h[3]=t.monthlyProduction[1];t.monthlyProduction.fill(0);
    s[0]=c.buildingTotals->producers[8];s[1]=s[2];s[4]=s[5];s[7]=s[8];
    s[2]=s[3]=s[5]=s[6]=s[8]=0;return OriginalBuildingUpdateBlocker::None;
}
// 4AC5B0 tracks consecutive deficit months and emits a yearly debt notice.
//4819F0 clears these same saved Population7 counters only when cash is nonnegative.
inline OriginalBuildingUpdateBlocker originalBuildingTreasuryCounters(OriginalBuildingUpdateContext& c){
    if(!c.treasury)return OriginalBuildingUpdateBlocker::CityPhase;
    if(*c.treasury>=0){c.cityCountA=c.cityCountB=0;if(c.labor)c.labor->debtMonths=c.labor->sentimentShortages=0;}
    else {if(!c.labor)return OriginalBuildingUpdateBlocker::CityPhase;
        c.cityCountA=c.labor->debtMonths;c.cityCountB=c.labor->sentimentShortages;}
    return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyDebt(OriginalBuildingUpdateContext& c){
    if(!c.labor||!c.treasury)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& l=*c.labor;if(*c.treasury>=0){l.debtMonths=0;l.sentimentShortages=0;c.cityCountA=c.cityCountB=0;return OriginalBuildingUpdateBlocker::None;}
    l.debtMonths=originalBuildingAdd32(l.debtMonths,1);
    if(l.debtMonths&&l.debtMonths%12==0){l.sentimentShortages=originalBuildingAdd32(l.sentimentShortages,1);c.notificationEffects.push_back(224);}
    c.cityCountA=l.debtMonths;c.cityCountB=l.sentimentShortages;
    return OriginalBuildingUpdateBlocker::None;
}
//590DB0 -> 518490(1) recounts the live house registry after the month closes.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyHealth(OriginalBuildingUpdateContext& c){
    if(!c.cycleTail||!c.buildingInputs||!c.buildings||!c.statistics||!c.statistics->religionBonusEnabled)
        return OriginalBuildingUpdateBlocker::MonthlyCity;
    if(*c.statistics->religionBonusEnabled&&!c.statistics->religionBonus)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& tail=*c.cycleTail;tail.healthScratch11392=tail.healthScratch12067=0;
    tail.healthHighPopulation=tail.healthHerbalistPopulation=0;int32_t population=0,weighted=0;
    for(const auto& entry:*c.buildingInputs){const auto& h=entry.second;const auto found=c.buildings->find(entry.first);
        if(found==c.buildings->end())return OriginalBuildingUpdateBlocker::MissingContext;
        if(!originalBuildingIsHouse(found->second.type)||(h.alive!=1&&h.alive!=3))continue;
        if(!h.house)return OriginalBuildingUpdateBlocker::MissingContext;
        const int residents=h.residents,score=int8_t(h.house->at(51));
        if(h.house->at(40)>0)tail.healthHerbalistPopulation=originalBuildingAdd32(tail.healthHerbalistPopulation,residents);
        if(h.house->at(49)>=20)tail.healthHighPopulation=originalBuildingAdd32(tail.healthHighPopulation,residents);
        population=originalBuildingAdd32(population,residents);
        int32_t part=int32_t((int64_t(score)*residents)/100);if(!part&&score>0&&residents>0)part=1;
        weighted=originalBuildingAdd32(weighted,part);
    }
    if(population<=0){tail.healthTarget=100;return OriginalBuildingUpdateBlocker::None;}
    const int bonus=*c.statistics->religionBonusEnabled&&*c.statistics->religionBonus==6?10:0;
    const int32_t scaled=originalBuildingI32(uint32_t(weighted)*100u)/population;
    tail.healthTarget=std::min(100,originalBuildingAdd32(scaled,(population<1000?(1000-population)/10:0)+bonus));
    return OriginalBuildingUpdateBlocker::None;
}
//4AC7FD..4AC810 resets two process flags and invalidates the house registry;
//590DE0 sets 1311FA4 (Population7 wire9794), also consumed by
//590E00/590EDC as the pending annual population-statistics flag.
//517CC0->517DE0 rebuilds accepting-house totals.
inline OriginalBuildingUpdateBlocker originalBuildingAnnualPrelude(OriginalBuildingUpdateContext& c){
    if(!c.cycleTail||!c.buildingLinks)return OriginalBuildingUpdateBlocker::MissingContext;
    int32_t population=0,elite=0;
    for(const auto& entry:*c.buildingLinks){const auto& house=entry.second;
        if(house.type<2||house.type>=18||!house.alive||house.alive==2||house.alive==5||house.alive==6||!house.accepting)continue;
        population=originalBuildingAdd32(population,house.residents);
        if(house.type>=11)elite=originalBuildingAdd32(elite,house.residents);}
    auto& tail=*c.cycleTail;tail.annualUiFlag=0;tail.annualManagerFlag=0;tail.annualHouseRegistryFlag=1;
    if(c.labor)c.labor->statisticsPending=1;
    tail.annualHousePopulation=population;tail.annualElitePopulation=elite;return OriginalBuildingUpdateBlocker::None;
}
//4AC815..4AC858: retain each saved yearly bucket before clearing it.
// The caller stages these writes together with the rest of the cycle tail.
inline OriginalBuildingUpdateBlocker originalBuildingAnnualFinance(OriginalBuildingUpdateContext& c){
    if(!c.accounting||!c.accounting->buckets||!c.treasury||!c.buildingInputs||!c.buildingLinks)return OriginalBuildingUpdateBlocker::MissingContext;
    for(const auto& entry:*c.buildingLinks){const auto& h=entry.second;
        if(h.type<2||h.type>=18||!h.alive||h.alive==2||h.alive==5||h.alive==6||!h.accepting)continue;
        const auto found=c.buildingInputs->find(entry.first);if(found==c.buildingInputs->end()||!found->second.house)return OriginalBuildingUpdateBlocker::MissingContext;}
    auto& a=*c.accounting;auto& b=*a.buckets;
    b.priorTax=originalBuildingAdd32(a.taxReceived,a.taxOther);a.taxReceived=a.taxOther=b.taxScratchA=b.taxScratchB=0;
    for(const auto& entry:*c.buildingLinks){const auto& h=entry.second;
        if(h.type<2||h.type>=18||!h.alive||h.alive==2||h.alive==5||h.alive==6||!h.accepting)continue;
        auto& data=*c.buildingInputs->at(entry.first).house;std::fill(data.begin()+57,data.end(),0); //517950, runtime+40
    }
    b.priorExpense10514=b.expense10514;b.expense10514=0;
    b.priorWages=a.wagesPaid;a.wagesPaid=0;
    b.priorExports=b.exports;b.exports=0;b.priorImports=b.imports;b.imports=0;
    b.priorExpense10534=b.expense10534;b.expense10534=0;
    b.priorExpense11400=b.expense11400;b.expense11400=0;
    b.priorIncome11061=b.otherIncome11061;b.otherIncome11061=0;
    b.priorTribute=b.tribute;b.tribute=0;if(a.tributeIncomeComponent)*a.tributeIncomeComponent=0;
    b.priorIncome11440=b.otherIncome11440;b.otherIncome11440=0;
    b.priorExpense11161=b.expense11161;b.expense11161=0;
    a.incomeReceived=originalBuildingAdd32(originalBuildingAdd32(b.priorTax,b.priorExports),originalBuildingAdd32(b.priorIncome11440,b.priorIncome11061));
    a.expensesPaid=originalBuildingAdd32(originalBuildingAdd32(b.priorExpense10534,b.priorWages),originalBuildingAdd32(b.priorImports,b.priorExpense11161));
    a.treasuryStart=*c.treasury;b.priorMisc11121=b.misc11125;b.misc11125=0;
    b.reset11109=b.reset11113=b.reset11133=b.reset11137=b.reset10526=0;
    c.previousYearProduction=c.dispatchedProduction;c.dispatchedProduction.fill(0);
    a.incomeOther=a.expensesOther=a.income=a.expenses=a.profit=0;a.actualProfit=originalBuildingSub32(a.incomeReceived,a.expensesPaid);
    a.treasuryForecast=*c.treasury;return OriginalBuildingUpdateBlocker::None;
}
//481960 resets the 28 resource slots at Grid15+1053 for each live partner;
//4ACE50 then draws from the shared saved RNG and writes the process wind.
inline OriginalBuildingUpdateBlocker originalBuildingAnnualQuotaAndWind(OriginalBuildingUpdateContext& c){
    if(!c.trade||!c.figureServices||!c.figureServices->randomHistory||!c.disasters||c.figureServices->randomHistory->cursor>=100)
        return OriginalBuildingUpdateBlocker::MissingContext;
    for(auto& partner:c.trade->partners)if(partner.alive)std::fill(partner.quotaUsed.begin()+1,partner.quotaUsed.begin()+29,0);
    c.disasters->windDirection=originalFigureRandomNext(*c.figureServices)&7u;
    return OriginalBuildingUpdateBlocker::None;
}
// 4AC686->468210 constructs the updated date; at part 1 in month 2 or 8,
// 468312 consumes the saved RNG before the optional outbreak branch.
inline OriginalBuildingUpdateBlocker originalBuildingSeasonalHealthCheck(OriginalBuildingUpdateContext& c){
    if(!c.month||!c.monthPart)return OriginalBuildingUpdateBlocker::MonthlyCity;
    if(*c.monthPart!=1||(*c.month!=2&&*c.month!=8))return OriginalBuildingUpdateBlocker::None;
    if(c.monthlyRolloverHypotheses!=true||!c.figureServices||!c.figureServices->randomHistory||
       c.figureServices->randomHistory->cursor>=100)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const auto roll=originalFigureRandomNext(*c.figureServices)%100;
    if(!c.labor||!c.cycleTail||!c.buildingInputs||!c.buildings)return OriginalBuildingUpdateBlocker::None;
    const int health=std::clamp(c.labor->health,0,100);
    // HYPOTHESIS(seasonal-health-outbreak): use the represented health for
    // both inputs to 4682F1 until cached 13128C4 is bound. The affected
    // households follow registry order; 468560's disease walkers are deferred.
    if(health>=40||roll>=40000/(400+health*health))return OriginalBuildingUpdateBlocker::None;
    int occupied=0;
    for(const auto& [slot,h]:*c.buildingInputs)
        if(h.house&&h.houseInUse&&(h.alive==1||h.alive==3)&&h.residents>0)++occupied;
    int affected=(4+(100-health)/5)*occupied/100;
    if(!affected||!c.populationTotal)return OriginalBuildingUpdateBlocker::None;
    // 4681A0 applies the 8255F0 difficulty multiplier and sets House+3C.
    constexpr double lossRate[]={.25,.33333334,.5,.66666667,1.0};
    const auto rate=lossRate[std::clamp(c.labor->difficulty,0,4)];
    for(auto& [slot,h]:*c.buildingInputs){
        if(!h.house||!h.houseInUse||(h.alive!=1&&h.alive!=3)||h.residents<=0)continue;
        const auto loss=int16_t(std::nearbyint(h.residents*rate));
        h.residents-=loss;h.free=originalBuildingSignedWord(uint16_t(int(h.free)+loss));
        h.house->at(55)=2;
        // HYPOTHESIS(seasonal-health-recovery): manual p. 96 says infected
        // homes recover over time. Use one month of phase-6 countdowns
        // until an original outbreak establishes the initial timer.
        h.laborCountdown=std::max(h.laborCountdown,16);
        *c.populationTotal=std::max(0,originalBuildingSub32(*c.populationTotal,loss));
        if(!--affected)break;
    }
    if(c.figureServices->population)c.figureServices->population->total=*c.populationTotal;
    c.notificationEffects.push_back(0xdc);
    return OriginalBuildingUpdateBlocker::None;
}
struct OriginalBuildingScenarioMessages {
    struct Notice {unsigned id=225;int16_t slot=0;uint8_t faction=0;int16_t resource=0,amount=0,title=558;uint32_t dialogFlags=5;};
    std::array<std::array<uint8_t,268>,150> records{};
    std::vector<Notice> notices;
    uint32_t count=0;
    bool notificationPending=false; //1192A2C,4A3A6D
};
// HYPOTHESIS(campaign-event-initialization): 4941E0 / 499150 initialize
// campaign event templates after the caller has
// advanced the mission RNG through the earlier loader and clock-dependent work.
// Publish neither records nor RNG if a bounded range or framing is invalid.
inline std::optional<OriginalBuildingScenarioMessages> originalInitializeCampaignEvents(
    const std::vector<uint8_t>& wire,OriginalFigureSavedServices& services,
    std::optional<std::array<int16_t,2>> entry=std::nullopt){
    constexpr size_t bytes=2+150*263+4;
    if(wire.size()!=bytes||detail::u16(wire.data())!=2||
       (services.randomHistory&&services.randomHistory->cursor>=100))return std::nullopt;
    OriginalBuildingScenarioMessages out;out.count=detail::u32(wire.data()+bytes-4);if(out.count>150)return std::nullopt;
    size_t at=2;
    for(auto& record:out.records){if(detail::u16(wire.data()+at)!=9)return std::nullopt;at+=2;
        for(const auto& span:std::array<std::pair<size_t,size_t>,8>{{{0,113},{114,8},{124,10},{136,56},{214,44},{192,22},{260,4},{264,4}}}){
            std::copy_n(wire.begin()+at,span.second,record.begin()+span.first);at+=span.second;}}
    auto next=services;
    const auto word=[](auto& r,size_t pos,int value){const auto v=uint16_t(value);r[pos]=uint8_t(v);r[pos+1]=uint8_t(v>>8);};
    for(unsigned n=0;n<out.count;++n){auto& r=out.records[n];
        const uint32_t flags=detail::u32(r.data()+40)&0xfffff13bu;for(unsigned k=0;k<4;++k)r[40+k]=uint8_t(flags>>(8*k));
        const auto range=[&](size_t pos){const int fixed=detail::i16(r.data()+pos+2),lo=detail::i16(r.data()+pos+4),hi=detail::i16(r.data()+pos+6);
            const int count=fixed>=0?(lo<0?1:hi<0?2:3):(lo>=0&&hi>=lo?hi-lo+1:0);
            if(!count)return false;if(count==1){if(fixed>=0)word(r,pos,fixed);else word(r,pos+2,detail::i16(r.data()+pos));return true;}
            const int choice=originalFigureRandomNext(next)%count;word(r,pos,fixed<0?lo+choice:choice==0?fixed:choice==1?lo:hi);return true;};
        if(!range(4)||!range(12)||!range(20))return std::nullopt;
        if(r[2]==3){
            if(!entry)return std::nullopt;
            // 49918B calls 497860(1,6), then chooses a value and copies
            // the current scenario's entry coordinates to four pairs.
            word(r,30,-1);word(r,32,1);word(r,34,6);
            if(!range(28))return std::nullopt;
            for(size_t pos=64;pos<80;pos+=4){word(r,pos,entry->at(0));word(r,pos+2,entry->at(1));}
        }
        word(r,46,int(detail::i16(r.data()+20))+r[3]);word(r,48,0);r[50]=r[51]=0;word(r,52,-1);word(r,100,-1);
        r[99]=r[116]=r[87]=0;r[97]=uint8_t(4+originalFigureRandomNext(next)%5);r[98]=uint8_t(originalFigureRandomNext(next)&1);
        if(r[2]==2)r[120]=255; //499150's type-2 initialization.
    }
    for(unsigned n=0;n<150;++n)word(out.records[n],0,n);
    auto& special=out.records[140];for(size_t pos:{58u,60u,62u,64u,66u,68u,70u,74u})word(special,pos,0);special[2]=2;
    services=std::move(next);return out;
}
// Local campaign path through 4A2709..4A27A4. Only resources 1..28
// are refreshed. The place can select a different Grid15 from the target.
inline void originalBuildingRefreshCityAccess(OriginalBuildingUpdateContext::Trade& trade,size_t target,int faction){
    auto& p=trade.partners[target];
    const int grid=p.access.sourceGrid;
    const bool own=p.faction==faction;
    const bool eligible=p.kind!=5&&p.kind!=6&&p.enabled&&!(p.blocked&4)&&
        faction>=0&&faction<22&&p.relations[size_t(faction)].previousState==0;
    for(unsigned r=1;r<=28;++r){
        p.access.buy[r]=p.access.sell[r]=0;
        if(grid<0||size_t(grid)>=trade.partners.size())continue;
        const auto& source=trade.partners[size_t(grid)];
        const auto lists=[r](const auto& entries){return std::find(entries.begin(),entries.end(),r)!=entries.end();};
        if(own)p.access.buy[r]=p.access.sell[r]=lists(source.access.production);
        else if(eligible){p.access.buy[r]=lists(source.buys);p.access.sell[r]=lists(source.sells);}
    }
}
// 49D5C0 dispatches ordinary city status changes to 4A1930. For the
// observed unblock operation the scheduled date is checked by 4A0CE0,
// 497990 marks completion, and 408AD0 clears the target's blocked bit.
inline void originalBuildingMonthlyUnblockCity(OriginalBuildingUpdateContext& c,
    OriginalBuildingScenarioMessages& messages,std::array<uint8_t,268>& record){
    if(c.monthlyRolloverHypotheses!=true||!c.trade||!c.elapsedYears||!c.scenarioStartYears||!c.month)return;
    if(record[96]!=20||detail::u32(record.data()+40)!=0||record[132]||
       detail::i16(record.data()+48)!=0||detail::i16(record.data()+36)!=-1)return;
    const int year=originalBuildingSub32(*c.elapsedYears,*c.scenarioStartYears);
    const int month=*c.month?int(*c.month):12,eventMonth=record[3]?record[3]:12;
    if(12*(int64_t(year)-detail::i16(record.data()+20))+month-eventMonth<0)return;
    const int target=detail::i16(record.data()+28);
    if(target<0||target>=int(c.trade->partners.size()))return;
    auto& partner=c.trade->partners[size_t(target)];
    if(!partner.alive||partner.kind!=2||!(partner.blocked&4))return;
    // HYPOTHESIS(monthly-visible-city-unblock): Xia IV also schedules
    // subtype 20 for a visible, enabled foreign city. As on Proceed, clear
    // only the embargo; do not enable a city or award a trade agreement.
    if(partner.enabled&&(partner.enabled!=1||partner.faction!=target||
       partner.access.placeVisible!=1||!c.statistics||c.statistics->currentFaction<0||
       c.statistics->currentFaction>=22||c.statistics->currentFaction==target))return;
    // HYPOTHESIS(monthly-city-unblock): notice history has no further modeled effects.
    record[40]|=4;
    partner.blocked&=uint8_t(~4u);
    originalBuildingRefreshCityAccess(*c.trade,size_t(target),c.statistics?c.statistics->currentFaction:-1);
    messages.notificationPending=true;
    c.notificationEffects.push_back(224);
}
// 4AC7F4 -> 491CF0 visits non-disabled records in order before 4923A0.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyEventCounters(
    OriginalBuildingUpdateContext& c,OriginalBuildingScenarioMessages* messages){
    if(!messages)return c.monthlyRolloverHypotheses==true?OriginalBuildingUpdateBlocker::None:OriginalBuildingUpdateBlocker::MonthlyCity;
    if(messages->count>messages->records.size())return OriginalBuildingUpdateBlocker::InvalidState;
    for(unsigned n=0;n<messages->count;++n){auto& r=messages->records[n];
        if(r[40]&1)continue; //447570: disabled records are not dispatched.
        if(r[2]==40&&(r[40]&4))continue; // 497980: completed diplomacy event.
        const auto counter=detail::i16(r.data()+46);
        if(r[2]==22){
            originalBuildingMonthlyUnblockCity(c,*messages,r);
        }else if(r[2]==40&&counter!=1){ //4A9E65; zero-result branch is not yet bound.
            const auto value=uint16_t(detail::u16(r.data()+46)-1u);
            r[46]=uint8_t(value);r[47]=uint8_t(value>>8);
        }else if(r[2]==40&&counter==1&&r[96]==1){
            // 4A9E60 -> 441940 -> 441A20: bounded ordinary AI-city
            // trade reply. Keep the random rebellion branch and other city
            // kinds strict until their effects are represented.
            if(c.monthlyRolloverHypotheses!=true||!c.trade||!c.statistics||!c.labor)return OriginalBuildingUpdateBlocker::MonthlyCity;
            const int current=c.statistics->currentFaction,target=detail::i16(r.data()+60);
            if(current<0||current>=22||detail::i16(r.data()+58)!=current||target<0||target>=22||target==current||
               c.labor->difficulty<0||c.labor->difficulty>4)return OriginalBuildingUpdateBlocker::MonthlyCity;
            auto& partner=c.trade->partners[size_t(target)];auto& own=c.trade->partners[size_t(current)];
            auto& relation=partner.relations[size_t(current)];auto& reverse=own.relations[size_t(target)];
            constexpr int low[]={0,5,10,20,30},tribute[]={100,40,40,40,40};const int d=c.labor->difficulty;
            if(!partner.alive||!partner.enabled||(partner.blocked&4)||partner.kind!=2||partner.faction!=target||
               relation.state!=1||(relation.value<low[d]&&relation.tribute>tribute[d]))return OriginalBuildingUpdateBlocker::MonthlyCity;
            r[46]=r[47]=0;r[40]|=4;
            if(relation.value>50){ // 496344 -> 441250, symmetric trade opening.
                relation.previousState=reverse.previousState=0;partner.relationship=0;
                // HYPOTHESIS(trade-reply-access-refresh): refresh the cached
                // city resource projection after 441250 changes both grids.
                originalBuildingRefreshCityAccess(*c.trade,size_t(target),current);
            }
            // HYPOTHESIS(trade-reply-notice): the synchronous reply/history
            // and 441940's unrepresented child+1 flags have no additional
            // represented city-state effect in this branch.
            messages->notificationPending=true;c.notificationEffects.push_back(224);
        }else if(r[2]==1&&r[96]==10&&detail::i16(r.data()+48)==3){
            // 49FFB1 -> 4925F0: bounded outgoing ordinary-goods gift response.
            const int left=detail::i16(r.data()+46);if(left>1){const auto next=uint16_t(left-1);r[46]=uint8_t(next);r[47]=uint8_t(next>>8);continue;}
            if(left!=1||c.monthlyRolloverHypotheses!=true||!c.trade||!c.statistics||!c.labor)return OriginalBuildingUpdateBlocker::MonthlyCity;
            const int current=c.statistics->currentFaction,target=detail::i16(r.data()+60),units=detail::i16(r.data()+12),resource=detail::i16(r.data()+4);
            if(current<0||current>=22||target<0||target>=22||target==current||detail::i16(r.data()+58)!=current||
               (resource==29?(units!=500&&units!=1000&&units!=2500):
                ((resource<1||resource>28||resource==27)||(units!=4&&units!=8&&units!=16)))||c.labor->difficulty<0||c.labor->difficulty>4)return OriginalBuildingUpdateBlocker::MonthlyCity;
            auto& partner=c.trade->partners[size_t(target)];auto& relation=partner.relations[size_t(current)];
            constexpr int low[]={0,5,10,20,30},tribute[]={100,40,40,40,40};const int d=c.labor->difficulty;
            if(!partner.alive||!partner.enabled||(partner.blocked&4)||partner.kind!=2||partner.faction!=target||relation.state!=1||
               partner.relationTimers.size()!=22||(relation.value<low[d]&&relation.tribute>tribute[d]))return OriginalBuildingUpdateBlocker::MonthlyCity;
            auto& timer=partner.relationTimers[size_t(current)][1][size_t(resource)];if(timer<0||timer>48)return OriginalBuildingUpdateBlocker::MonthlyCity;
            const int divisor=timer<16?1:timer<24?2:timer<32?4:timer<40?8:10;
            const bool sells=std::find(partner.sells.begin(),partner.sells.end(),resource)!=partner.sells.end();
            const bool buys=std::find(partner.buys.begin(),partner.buys.end(),resource)!=partner.buys.end();
            // HYPOTHESIS(goods-gift-base-price): the unbound 872134 table
            // retains DATA1024 initial prices; scenario price events can change it.
            // Strict callers withhold monthly hypotheses. 492983 clamps to 1.
            constexpr int initialPrices[]={0,32,33,31,34,27,29,28,40,70,45,80,65,55,60,85,90,95,25,36,50,120,210,180,225,75,230,125,0};
            double value=0;
            if(resource==29){
                if(!c.treasury)return OriginalBuildingUpdateBlocker::MonthlyCity;
                if(!partner.cashGiftDivisor||*partner.cashGiftDivisor<0)return OriginalBuildingUpdateBlocker::MonthlyCity;
                const int cityDivisor=*partner.cashGiftDivisor;
                const int tier=*c.treasury<5000?0:*c.treasury<=10000?1:*c.treasury<=20000?2:3;
                const int size=units<=500?0:units<=1000?1:2;
                constexpr double factors[4][3]={{0.5,0.66,1.0},{0.33,0.5,0.8},{0.2,0.33,0.6},{0.15,0.25,0.4}};
                value=std::sqrt(double(units))*factors[tier][size]/(cityDivisor?cityDivisor:1)/divisor;
            }else value=units*std::sqrt(double(std::max(1,initialPrices[resource])))*0.3*(sells?0.075:buys?0.4:0.15)/divisor;
            const int gain=std::min(100,int(value));timer=std::min(48,timer+12);
            relation.value=std::clamp(originalBuildingAdd32(relation.value,gain),0,100);
            r[46]=r[47]=0;r[48]=10;r[49]=0;r[40]|=4;
            // HYPOTHESIS(goods-gift-reply-notice): the 546EA0 synchronous
            // notice/history and 441940's unrepresented child+1 flags have
            // no additional represented effects in this branch.
            messages->notificationPending=true;c.notificationEffects.push_back(224);
        }else if(r[2]==1&&detail::i16(r.data()+4)==25&&detail::i16(r.data()+48)==5&&
                 !r[50]&&r[96]==0&&c.monthlyRolloverHypotheses==true){
            // HYPOTHESIS(completed-request-flag): 49F8DE -> 4A015E ->
            // 497990 sets bit 4 on the next dispatch. The canonical log
            // shows state 5 dispatched after N2000; trace the write itself.
            r[40]|=4;
        }else if(r[2]==1&&detail::i16(r.data()+4)!=30&&detail::i16(r.data()+48)==1&&
                 r[50]==1&&r[96]==0&&counter>=1&&c.trade){
            // 499740 resolves the request's +1C city; 441800 admits an
            // enabled city that is neither blocked nor kind 6. The traced
            // N816 request takes 49FA5B with 2 -> 1.
            const int target=detail::i16(r.data()+28);
            if(target<0||target>=int(c.trade->partners.size()))continue;
            auto& city=c.trade->partners[size_t(target)];
            if(!city.enabled||(city.blocked&4)||city.kind==6)continue;
            if(counter==1){
                if(c.monthlyRolloverHypotheses!=true||!c.statistics||detail::i16(r.data()+4)!=25||
                   detail::i16(r.data()+38)!=-1||!city.alive||city.kind!=2)continue;
                const int faction=c.statistics->currentFaction;
                if(faction<0||faction>=int(city.relations.size()))continue;
                auto& relation=city.relations[size_t(faction)];
                if(relation.state!=1||relation.war!=0)continue;
                bool other=false;
                for(size_t i=0;i<c.trade->partners.size();++i){const auto& p=c.trade->partners[i];
                    if(int(i)!=target&&p.alive&&p.enabled&&!(p.blocked&4)&&p.kind!=6&&
                       !(p.kind==0&&p.faction==faction)){other=true;break;}}
                if(other)continue;
                // 49FA5B, 492C30 -> 49321B and 49FD86/8C: the observed
                // request's table entry lowers the player's relation by 25.
                // HYPOTHESIS(request-expiry-notice): the synchronous OK and
                // notification-history entry have no other represented state.
                r[46]=r[47]=0;
                relation.value=std::clamp(originalBuildingSub32(relation.value,25),0,100);
                c.notificationEffects.push_back(224);
                r[48]=5;r[49]=0;r[50]=0;
                continue;
            }
            // HYPOTHESIS(monthly-request-counter-only): the remaining request
            // path has no other effect for this admitted, non-expiring shape.
            const auto value=uint16_t(detail::u16(r.data()+46)-1u);
            r[46]=uint8_t(value);r[47]=uint8_t(value>>8);
        }
    }
    return OriginalBuildingUpdateBlocker::None;
}
// 4923A0 re-arms completed repeatable records after the monthly event pass.
// HYPOTHESIS(monthly-gift-rearm): the other monthly event updates leave the
// type-26 record eligible exactly as in the N=1632 probe. Other event types
// retain the existing monthly fallback; strict callers can withhold it.
inline OriginalBuildingUpdateBlocker originalBuildingMonthlyGiftRearm(OriginalBuildingUpdateContext& c,OriginalBuildingScenarioMessages* messages){
    // HYPOTHESIS(monthly-unbound-event-manager): callers that opt into the
    // monthly fallback without scenario records have no re-arm work.
    if(!messages)return c.monthlyRolloverHypotheses==true?OriginalBuildingUpdateBlocker::None:OriginalBuildingUpdateBlocker::MonthlyCity;
    if(messages->count>messages->records.size()||!c.elapsedYears||!c.scenarioStartYears)return OriginalBuildingUpdateBlocker::MonthlyCity;
    for(unsigned n=0;n<messages->count;++n){auto& r=messages->records[n];const uint32_t flags=detail::u32(r.data()+40);
        if(r[2]!=26||(flags&6)!=6||r[50])continue;
        if(!c.figureServices||!c.figureServices->randomHistory||c.figureServices->randomHistory->cursor>=100)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const auto word=[&](size_t at,int value){const uint16_t bits=uint16_t(value);r[at]=uint8_t(bits);r[at+1]=uint8_t(bits>>8);};
        const auto initRange=[&](size_t at)->bool{const int fixed=detail::i16(r.data()+at+2),low=detail::i16(r.data()+at+4),high=detail::i16(r.data()+at+6);
            const int count=fixed>=0?(low<0?1:high<0?2:3):(low>=0&&high>=low?high-low+1:0);
            if(!count)return false;
            if(count==1){if(fixed>=0)word(at,fixed);else word(at+2,detail::i16(r.data()+at));return true;}
            const int draw=originalFigureRandomNext(*c.figureServices);
            const int choice=draw%count;word(at,fixed<0?low+choice:choice==0?fixed:choice==1?low:high);return true;};
        const uint32_t reset=flags&0xfffff13bu;for(unsigned k=0;k<4;++k)r[40+k]=uint8_t(reset>>(8*k));
        if(!initRange(4)||!initRange(12)||!initRange(20))return OriginalBuildingUpdateBlocker::MonthlyCity;
        r[116]=r[87]=0;word(46,int(detail::i16(r.data()+20))+r[3]);word(48,0);r[50]=r[51]=0;
        word(52,-1);word(100,-1);r[99]=0;
        r[97]=uint8_t(originalFigureRandomNext(*c.figureServices)%5+4);r[98]=uint8_t(originalFigureRandomNext(*c.figureServices)&1);
        const int interval=std::max(1,int(detail::i16(r.data()+20)));
        const int start=originalBuildingAdd32(originalBuildingSub32(interval,*c.scenarioStartYears),*c.elapsedYears);
        word(20,start);word(22,start);word(24,-1);word(26,-1); // 4923DC..0C ->497920.
    }
    return OriginalBuildingUpdateBlocker::None;
}
// 4AC922 -> 4A5910 -> 442650 runs after an unsuccessful goal check in
// calendar months 1 and 7. It includes every occupied empire slot.
inline OriginalBuildingUpdateBlocker originalBuildingHalfYearRelations(OriginalBuildingUpdateContext& c){
    if(!c.trade)return OriginalBuildingUpdateBlocker::MissingContext;
    // HYPOTHESIS(local-relation-target): ordinary local campaign play uses
    // the initial target 50. The alternate 5866F0 mode reads the 586710 table.
    constexpr int target=50;
    for(auto& partner:c.trade->partners){
        if(!partner.alive)continue;
        if(!c.statistics)return OriginalBuildingUpdateBlocker::MissingContext;
        const int faction=c.statistics->currentFaction;
        if(faction<0||faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
        auto& value=partner.relations[size_t(faction)].value;
        if(value!=target)value=std::clamp(value+(value<target?1:-1),0,100);
    }
    return OriginalBuildingUpdateBlocker::None;
}
// 4ACC12 -> 4A58E0 -> 442310 visits each live partner every four parts.
inline void originalBuildingQuarterlyLowRelation(OriginalBuildingUpdateContext& c){
    if(c.monthlyRolloverHypotheses!=true||!c.monthPart||(*c.monthPart&3)||!c.trade||!c.statistics||
       !c.labor||c.labor->difficulty!=2)return;
    const int current=c.statistics->currentFaction;if(current<0||current>=22)return;
    OriginalBuildingUpdateContext::Trade::Partner* selected=nullptr;
    for(auto& p:c.trade->partners){
        if(!p.alive||!p.enabled||(p.blocked&4)||p.kind==6||p.faction==current)continue;
        if(selected)return;selected=&p;
    }
    if(!selected||selected->kind!=2)return;
    auto& relation=selected->relations[size_t(current)];
    if(relation.state!=1||relation.war!=0||relation.value<0||relation.value>20||
       relation.gift!=0||relation.tribute<0||relation.tribute>38)return;
    // HYPOTHESIS(quarterly-low-relation): other 442310 effects are neutral
    // for this limited shape. The N1632 trace shows 4424C9 sets gift to 0,
    // then 4424E2 adds 2 to +6C after expiry. The matched N4896 trace adds
    // 1 at N4488 and N4692 after the relation rises to 18. Verify the rest
    // of the 11..20 row and the unobserved effects on other cities.
    relation.tribute+=relation.value<=10?2:1;
}
// 4A8ED0 -> 4936D0 -> 493A60: the observed low-relation,
// accumulated-tribute branch creates a completed type-22 notice. 491E70
// searches in record order; do not substitute a particular slot or city.
inline bool originalBuildingPartnerType22(OriginalBuildingUpdateContext& c,OriginalBuildingScenarioMessages* messages,size_t partnerIndex){
    if(!messages||messages->count>messages->records.size()||!c.trade||!c.statistics||!c.month||!c.elapsedYears||!c.scenarioStartYears)return false;
    const int current=c.statistics->currentFaction;if(current<0||current>=22||partnerIndex>=22)return false;
    auto& partner=c.trade->partners[partnerIndex];if(partner.faction>=22||partner.kind!=2)return false;
    auto& relation=partner.relations[size_t(current)];auto& reverse=c.trade->partners[size_t(current)].relations[partner.faction];
    if(relation.state!=1||relation.war!=0||relation.gift!=0||relation.tribute<=20||relation.tribute>=50||relation.value<0||relation.value>88)return false;
    const int year=originalBuildingSub32(*c.elapsedYears,*c.scenarioStartYears);
    unsigned slot=messages->count;
    for(unsigned n=0;n<messages->count;++n){const auto& r=messages->records[n];const auto flags=detail::u32(r.data()+40);
        if((flags&0x104)!=0x104||r[50])continue;
        // HYPOTHESIS(partner-type22-reuse): for this type-40 record the
        // process-only allocator gates and 4A0B70 have no additional effect.
        // Refuse the positive branch for any other first candidate shape.
        if((flags&0x20000)||r[2]!=40||r[132])return false;
        const int eventYear=detail::i16(r.data()+20),eventMonth=r[3]?r[3]:12,month=*c.month?int(*c.month):12;
        if(12*(int64_t(year)-eventYear)+month-eventMonth<12)continue;
        slot=n;break;
    }
    if(slot==messages->count)return false;
    auto& r=messages->records[slot];
    const auto word=[&](size_t at,int value){const auto bits=uint16_t(value);r[at]=uint8_t(bits);r[at+1]=uint8_t(bits>>8);};
    const auto dword=[&](size_t at,uint32_t value){for(unsigned k=0;k<4;++k)r[at+k]=uint8_t(value>>(8*k));};
    const auto fixed=[&](size_t at,int value){word(at+2,value);word(at+4,-1);word(at+6,-1);};
    // 499040 leaves each range's current value untouched until initialized.
    word(0,int(slot));r[2]=22;r[3]=uint8_t(*c.month);fixed(4,1);
    word(14,-1);word(16,5);word(18,10);word(20,year);fixed(20,year);
    word(28,partner.faction);fixed(28,partner.faction);word(36,-1);word(38,-1);dword(40,0x124);
    word(44,2);word(46,0);word(48,0);r[50]=r[51]=0;word(52,-1);r[54]=0;word(56,-1);
    for(unsigned at:{58u,60u,62u,64u,66u,68u,70u,74u,76u})word(at,0);
    word(78,5);word(80,-1);word(82,-1);word(84,-1);fixed(88,0);r[96]=0;word(114,-1);r[116]=0;r[120]=255;r[121]=0;
    dword(124,0);dword(128,UINT32_MAX);r[132]=r[133]=0;dword(136,UINT32_MAX);dword(140,UINT32_MAX);dword(144,0);
    std::fill(r.begin()+148,r.begin()+258,0);
    // HYPOTHESIS(partner-type22-notice): the logged synchronous OK and
    // unobserved manager/callback effects have no other represented state.
    const bool changed=relation.previousState!=1;
    relation.previousState=1;reverse.previousState=1;relation.value=originalBuildingAdd32(relation.value,12);relation.gift=relation.tribute=0;
    if(changed)originalBuildingRefreshCityAccess(*c.trade,partnerIndex,current);
    c.notificationEffects.push_back(224);return true;
}
// 444060 tests every live grid's 444200 relation to the player.
inline bool originalBuildingCampaignIsVassal(const OriginalBuildingUpdateContext::Trade& trade,unsigned faction){
    const auto& own=trade.partners[faction];
    for(unsigned n=0;n<trade.partners.size();++n){
        const auto& partner=trade.partners[n];const auto& direct=partner.relations[faction];
        if(n!=faction&&partner.alive&&direct.war==2&&(direct.state==2||own.relations[n].state==2))return true;
    }
    return false;
}
inline std::optional<int32_t> originalBuildingCampaignGoalCurrent(const OriginalBuildingUpdateContext& c,const OriginalScenarioGoal& goal){
    if(goal.kind==OriginalScenarioGoal::Homage)return goal.current;
    if(goal.kind==OriginalScenarioGoal::Menagerie){
        // 55B1F1 uses the registered Palace slot (1312010). 509640
        // counts the nine nonzero animal flags through 4454A0.
        if(!c.statistics||!c.buildings||!c.buildingInputs||c.statistics->alternateBuilding<0)return std::nullopt;
        const auto slot=size_t(c.statistics->alternateBuilding);
        if(!slot)return 0;
        const auto building=c.buildings->find(slot);
        if(building==c.buildings->end())return std::nullopt;
        if(building->second.type!=110)return 0;
        const auto input=c.buildingInputs->find(slot);
        if(input==c.buildingInputs->end())return std::nullopt;
        if(input->second.alive!=1&&input->second.alive!=3)return 0;
        const auto& animals=input->second.menagerieAnimals;
        if(!animals)return std::nullopt;
        return int32_t(std::count_if(animals->begin(),animals->end(),[](uint8_t flag){return flag!=0;}));
    }
    if(goal.kind==OriginalScenarioGoal::Kind::YearlyProfit){if(!c.accounting)return std::nullopt;return std::max(goal.current,c.accounting->actualProfit);}
    // 5593F0 and the 5602F0 result both read 591AA0(false): signed 130F970.
    if(goal.kind==OriginalScenarioGoal::Kind::Treasury){if(!c.treasury)return std::nullopt;return *c.treasury;}
    // 5592B0 displays 130F988; the result uses originalBuildingPopulationGoalResult.
    if(goal.kind==OriginalScenarioGoal::Kind::Population){if(!c.populationTotal)return std::nullopt;return *c.populationTotal;}
    if(!c.trade||!c.statistics||c.statistics->currentFaction<0||c.statistics->currentFaction>=22)return std::nullopt;
    const int faction=c.statistics->currentFaction;int32_t count=0;
    if(goal.kind==OriginalScenarioGoal::AlliedCities||goal.kind==OriginalScenarioGoal::Conquer){
        if(originalBuildingCampaignIsVassal(*c.trade,unsigned(faction)))return 0;
        const auto& own=c.trade->partners[size_t(faction)];
        for(size_t n=0;n<c.trade->partners.size();++n){
            const auto& p=c.trade->partners[n];const auto& direct=p.relations[size_t(faction)];
            if(!p.alive||p.faction==faction||p.kind==6||(p.blocked&4)||direct.annualFlag)continue;
            const bool eligible=goal.kind==OriginalScenarioGoal::AlliedCities?direct.state==0:
                !(p.blocked&1)&&direct.war!=2&&(direct.state==2||own.relations[n].state==2);
            if(!eligible)continue;
            // HYPOTHESIS(legacy-campaign-goal-places): an older checkpoint
            // with just the visibility bit had one city place per faction.
            if(!p.access.visibleCityCount&&!p.access.placeVisible)return std::nullopt;
            count+=p.access.visibleCityCount.value_or(p.access.placeVisible.value_or(0));
        }
        return count;
    }
    if(goal.kind!=OriginalScenarioGoal::Kind::TradingPartners)return std::nullopt;
    for(const auto& p:c.trade->partners)if(p.alive&&p.kind!=5&&p.kind!=6&&
        !(p.kind==0&&p.faction==faction)&&p.enabled&&!(p.blocked&4)&&!p.relationship)++count;
    return count;
}
// 55B6A0 stores slot 8 (5592B0) as the displayed value and requires slot 6
// (5601B0): signed 517CC0 registry total >= target. 4AC4D8 zeroes C82EF8
// before 4AC650 reaches this check, and month, part and year are advanced.
inline std::optional<bool> originalBuildingPopulationGoalResult(OriginalBuildingUpdateContext& c,OriginalScenarioGoal& goal){
    if(goal.kind!=OriginalScenarioGoal::Kind::Population||!c.buildingInputs||!c.monthPart||!c.month||!c.elapsedYears)return std::nullopt;
    const auto shown=originalBuildingCampaignGoalCurrent(c,goal);if(!shown)return std::nullopt;
    const int32_t registry=originalBuildingHouseRegistryPopulation(c,0,originalBuildingAcceptingHousePopulation(c));
    goal.current=*shown;return registry>=goal.target;
}
// 565410(idx,0,0): 0 unless idx>=1, 562F70 accepts the type and 426D10 the
// state; main=idx-part(+16). Over the 567610 part count of main's type,
// 5665D6..66E3 add, for each slot 563550 resolves (live, defined type, part
// in range, kind 0..27), T=X*(vf0C(k)-1) with X=vf2C+vf1C to the total and
// T or X*phase to the done sum, as 570C50 (phase>=vf0C(k)-1) decides; the
// result is total<=0 ? 100 : done*100/total (cdq/idiv). A complete table
// registry holds every 562F70 row, so absent slots are types 563630 skips.
// Rows {stages,vf1C,vf2C}; kinds 6/7 (575F50/576C10) use 35/40 stages for type 4C.
inline std::optional<int32_t> originalMonumentConstructionPercent(const std::vector<OriginalBuildingMonumentRecord>& registry,
    const std::map<uint16_t,std::vector<int8_t>>* definitions,int64_t idx){
    static constexpr std::array<std::array<int32_t,3>,28> rules{{{9,4,8},{8,1,1},{9,6,10},{2,1,1},{2,2,1},{2,1,2},{51,1,2},{56,1,3},
        {3,2,2},{5,4,2},{7,1,2},{7,1,1},{3,2,2},{4,2,2},{11,4,2},{2,2,4},{12,4,3},{3,1,1},{2,1,1},{7,5,4},{2,1,1},{11,4,6},{2,1,1},
        {11,2,1},{5,2,8},{4,2,4},{2,1,1},{2,2,1}}};
    const auto row=[&](int64_t slot)->const OriginalBuildingMonumentRecord*{
        for(const auto& m:registry)if(int64_t(m.slot)==slot)return &m;return nullptr;};
    if(idx<1)return 0;if(idx>=4000)return std::nullopt; //413B40 bounds
    const auto* self=row(idx);if(!self||!originalBuildingMonument(self->type)||(self->state!=1&&self->state!=3))return 0;
    const int64_t main=idx-self->part;const auto* head=row(main);
    if(!definitions||!head)return std::nullopt;const auto kinds=definitions->find(head->type);
    if(kinds==definitions->end()||kinds->second.empty())return std::nullopt;
    uint32_t total=0,done=0;
    for(int64_t k=main;k<main+int64_t(kinds->second.size());++k){
        if(k<0||k>=4000)return std::nullopt;if(k<1)continue;
        const auto* part=row(k);if(!part||(part->state!=1&&part->state!=3))continue;
        const auto own=definitions->find(part->type);
        if(own==definitions->end()||part->part<0||size_t(part->part)>=own->second.size())continue;
        const int kind=own->second[size_t(part->part)];if(kind<0||kind>=28)continue;
        const int32_t stages=(kind==6||kind==7)&&part->type==0x4c?(kind==6?35:40):rules[size_t(kind)][0];
        const uint32_t x=uint32_t(rules[size_t(kind)][1]+rules[size_t(kind)][2]),t=x*uint32_t(stages-1);
        total+=t;done+=part->phase>=stages-1?t:x*uint32_t(part->phase);
    }
    const int32_t sum=originalBuildingI32(total);return sum<=0?100:originalBuildingI32(done*100u)/sum;
}
// HYPOTHESIS(generic-monument-stage-rollover): 56C880/56D170 advance
// past the installed row when every live part has finished its phase range.
inline std::optional<bool> originalBuildingAdvanceGenericMonument(OriginalBuildingUpdateContext& c,size_t slot){
    if(!c.monumentRegistry)return std::nullopt;
    auto& rows=*c.monumentRegistry;
    const auto head=std::lower_bound(rows.begin(),rows.end(),slot,
        [](const auto& row,size_t at){return row.slot<at;});
    if(head==rows.end()||head->slot!=slot||head->part)return std::nullopt;
    const auto plan=c.genericMonumentStages.find(head->type);
    if(plan==c.genericMonumentStages.end())return std::nullopt;
    bool active=false;
    for(const auto& stage:plan->second){
        if(stage.stage!=head->stage)continue;
        active=true;
        if(stage.beg<0||stage.end<stage.beg||size_t(stage.end)>=size_t(rows.end()-head))
            return std::nullopt;
        for(int n=stage.beg;n<=stage.end;++n){
            const auto& row=head[n];
            if(row.slot!=slot+size_t(n)||row.type!=head->type||row.part!=n||
               (row.state!=1&&row.state!=3)||row.phase<stage.work)return false;
        }
    }
    if(active)++head->stage;
    return active;
}
// 5604C0 clears +8, then scans registry slots from 1 for a main part (+16 0)
// whose type equals +C (targets 55/56 also accept FD..10C) and returns true,
// setting +8, at the first 565410(+B4) of at least 100; otherwise the goal
// fails. HYPOTHESIS(monument-complete-static): no producer the port lacks
// lowers a complete monument before the check, so it publishes. A partial
// candidate requires construction updates: 571115 writes the part phase at +8.
inline OriginalBuildingUpdateBlocker originalBuildingMonumentGoalResult(const OriginalBuildingUpdateContext& c,OriginalScenarioGoal& goal,bool& satisfied,
    std::optional<uint32_t> trackedMonument=std::nullopt){
    if(goal.kind!=OriginalScenarioGoal::Kind::Monument||!c.monumentRegistry||!c.buildings||!c.buildingInputs)return OriginalBuildingUpdateBlocker::MissingContext;
    const auto matches=[&](int32_t type){return originalBuildingMonument(type)&&
        (type==goal.selector||((goal.selector==0x55||goal.selector==0x56)&&type>=0xfd&&type<=0x10c));};
    const auto liveParts=originalBuildingLiveMonuments(c);
    if(!liveParts)return OriginalBuildingUpdateBlocker::InvalidState;
    const auto& parts=*liveParts;
    for(const auto& e:*c.buildingInputs){
        const auto found=c.buildings->find(e.first);
        if(found==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
        if(!e.first||(e.second.alive!=1&&e.second.alive!=3)||!matches(found->second.type))continue;
        if(std::none_of(parts.begin(),parts.end(),[&](const auto& part){
            return part.slot==e.first&&part.state==e.second.alive;
        }))return OriginalBuildingUpdateBlocker::MonumentConstruction;
    }
    bool partial=false;const auto live=[&](uint32_t slot){if(slot<1)return false;
        for(const auto& r:parts)if(r.slot==slot)return originalBuildingMonument(r.type)&&(r.state==1||r.state==3);return false;};
    for(const auto& m:parts){
        if(!m.slot||m.part||!matches(m.type))continue;
        const auto percent=originalMonumentConstructionPercent(parts,c.monumentDefinitions?&*c.monumentDefinitions:nullptr,int32_t(m.identity));
        if(!percent)return c.monumentDefinitions?OriginalBuildingUpdateBlocker::InvalidState:OriginalBuildingUpdateBlocker::MissingContext;
        if(*percent>=100){goal.current=1;satisfied=true;return OriginalBuildingUpdateBlocker::None;}
        // HYPOTHESIS(canal-goal-tracked-progress): the admitted canal service
        // has kept all part phases current through this check. 5604C0
        // continues searching whenever 565410 returns less than 100.
        if(m.slot==m.identity&&(((m.type==83||m.type==82)&&trackedMonument==m.slot)||
           c.genericMonumentStages.count(m.type)))continue;
        if(live(m.identity))partial=true;
    }
    if(partial)return OriginalBuildingUpdateBlocker::MonumentConstruction;
    goal.current=0;satisfied=false;return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingCycleTailStepWrites(OriginalBuildingUpdateContext& c,OriginalBuildingScenarioMessages* messages=nullptr,
    std::vector<OriginalScenarioGoal>* goals=nullptr,bool* completed=nullptr,std::optional<uint32_t> trackedMonument=std::nullopt,bool* bankrupt=nullptr){
    if(!c.cycleTail||!c.cycleTail->alternateMode||!c.labor||!c.populationTotal||!c.buildingInputs||!c.buildings||!c.monthPart||!c.month||!c.cycle)return OriginalBuildingUpdateBlocker::MonthlyCity;
    // 4AC9D3 checks this mode after the rollover prelude; its positive
    // scenario-completion path is not modeled, so refuse it on entry.
    if(*c.monthPart>15||*c.cycleTail->alternateMode)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& tail=*c.cycleTail;const int old=tail.smoothedHealth;
    if(old<tail.healthTarget)tail.smoothedHealth=originalBuildingAdd32(old,1);else if(old>tail.healthTarget)tail.smoothedHealth=originalBuildingSub32(old,1);
    const int value=tail.smoothedHealth;
    if(old!=value){if(old<value){if(old/10!=value/10&&*c.populationTotal>=301&&value>=10)c.notificationEffects.push_back(0xca+(value-1)/10);}
        else if(!((old/10==value/10||*c.populationTotal<301)&&value>19))c.notificationEffects.push_back(value?0xc0+(value-1)/10:0xc0);}
    tail.smoothedHealth=std::clamp(value,0,100);c.labor->health=tail.smoothedHealth;++*c.cycle;++*c.monthPart;
    const auto seasonal=originalBuildingSeasonalHealthCheck(c);if(seasonal!=OriginalBuildingUpdateBlocker::None)return seasonal;
    //4AC6C4..4AC799. Crossing 15 closes the month: the part is pinned at
    //15, harvested crops of that month are reset, then the part becomes 0
    //and the month advances, wrapping 11 to 0.
    const bool monthRollover=*c.monthPart>15;
    if(monthRollover){if(*c.month>11)return OriginalBuildingUpdateBlocker::InvalidState;
        if(c.monthlyRolloverHypotheses!=true||!c.scenarioMonths||!c.scenarioMonthCounter||!c.shortageNoticeCountdown)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const unsigned nextMonth=*c.month==11?0:*c.month+1;
        *c.monthPart=15;const auto reset=originalBuildingResetHarvestedCrops(c,*c.month);if(reset!=OriginalBuildingUpdateBlocker::None)return reset;
        if(c.figureServices){c.figureServices->muggings[0]=0; // 4AC72E
            if(c.figureServices->population)c.figureServices->population->theftsMonth=0; // 4AC727
            if(c.figureServices->arsonCounters)c.figureServices->arsonCounters->at(0)=0;} // 4AC734
        tail.previousMonthArrivals=c.labor->yearArrivals;c.labor->yearArrivals=0; //4AC70C..4AC721
        *c.monthPart=0;
        // HYPOTHESIS(rollover-manager-empty): 4BFF20/4BFE10's process registry has no monthly action.
        // HYPOTHESIS(rollover-primary-building-inactive): 592060's special type110 monthly hook is inactive.
        auto health=originalBuildingMonthlyHealth(c);if(health!=OriginalBuildingUpdateBlocker::None)return health;
        // HYPOTHESIS(rollover-normal-finance-mode): 591AC0's process editor-mode gate is clear in normal play.
        auto result=originalBuildingMonthlyTaxes(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        result=originalBuildingMonthlyWages(c,false);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        result=originalBuildingMonthlyDebt(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        result=originalBuildingMonthlyProduction(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        // HYPOTHESIS(rollover-food-prelude-neutral): 4AEDF0's other food-registry effects and 5482E0's notice are absent.
        result=originalBuildingMonthlyHouseFood(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        // HYPOTHESIS(rollover-monument-timer-inactive): 55AF70 has no qualifying monument timer.
        // 4AC765 -> 55AF70 increments Homage once per month while 5A8470
        // reports a hero in residence, before monthly religion advances.
        if(goals)for(auto& goal:*goals)if(goal.kind==OriginalScenarioGoal::Homage){
            if(!c.statistics||!c.statistics->religionBonusEnabled)return OriginalBuildingUpdateBlocker::MissingContext;
            if(*c.statistics->religionBonusEnabled)goal.current=originalBuildingAdd32(goal.current,1);
        }
        if(c.labor->monthlyTimerActive)c.labor->monthlyTimerRemaining=originalBuildingSub32(c.labor->monthlyTimerRemaining,1); //591DB0
        // HYPOTHESIS(rollover-religion-monthly-neutral): 5A8620 has no additional monthly religion effects.
        if(*c.shortageNoticeCountdown>0)--*c.shortageNoticeCountdown; //547670, the bound shortage entry.
        if(c.disasters&&c.disasters->fireNoticeCooldown)--c.disasters->fireNoticeCooldown;
        // HYPOTHESIS(rollover-other-notice-counters-zero): the other 19 counters in 547670 are zero.
        // HYPOTHESIS(rollover-road-refresh-stable): 4B6D00 and 5AD8F0 leave terrain and road state unchanged.
        // HYPOTHESIS(rollover-notice-sort-neutral): 547440 changes only unbound notice presentation state.
        // HYPOTHESIS(rollover-incoming-cargo-stable): 4EB850 leaves building incoming-cargo counts unchanged.
        *c.month=nextMonth;
        if(nextMonth==1){
            if(!c.elapsedYears)return OriginalBuildingUpdateBlocker::MissingContext;
            *c.elapsedYears=originalBuildingAdd32(*c.elapsedYears,1); //4AC7DD..E5
        }
        result=originalBuildingMonthlyEventCounters(c,messages);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        result=originalBuildingMonthlyGiftRearm(c,messages);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        if(nextMonth==1){
            if(c.figureServices){c.figureServices->muggings[1]=0; // 4AC853 -> 4AEA50
                if(c.figureServices->population)c.figureServices->population->theftsYear=0;
                if(c.figureServices->arsonCounters){c.figureServices->arsonCounters->at(1)=0;c.figureServices->arsonCounters->at(2)=0;}} // 4AEA40/50
            result=originalBuildingAnnualPrelude(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
            result=originalBuildingAnnualFinance(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
            result=originalBuildingAnnualQuotaAndWind(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        }
        result=originalBuildingServiceRatingStep(c);if(result!=OriginalBuildingUpdateBlocker::None)return result; //4AFF80->44B970
        result=originalBuildingMonthlyPopulationHistory(c);if(result!=OriginalBuildingUpdateBlocker::None)return result;
        // HYPOTHESIS(victory-goal-gates): in ordinary local play, the
        // supported active goals imply that the unbound city-status gate
        // admits 55B6A0's positive result. Other 55CEE0 loss/override and network branches
        // are not represented here.
        bool goalResult=false;
        if(goals&&completed&&!*completed){
            goalResult=!goals->empty();
            if(c.trade&&c.statistics&&c.statistics->currentFaction>=0&&c.statistics->currentFaction<22)
                goalResult=goalResult&&!originalBuildingCampaignIsVassal(*c.trade,unsigned(c.statistics->currentFaction));
            for(auto& goal:*goals){
                if(goal.kind==OriginalScenarioGoal::Kind::Population){const auto satisfied=originalBuildingPopulationGoalResult(c,goal);
                    if(!satisfied)return OriginalBuildingUpdateBlocker::MissingContext;goalResult=goalResult&&*satisfied;continue;}
                if(goal.kind==OriginalScenarioGoal::Kind::Monument){bool satisfied=false;
                    const auto blocker=originalBuildingMonumentGoalResult(c,goal,satisfied,trackedMonument);
                    if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;goalResult=goalResult&&satisfied;continue;}
                if(goal.kind==OriginalScenarioGoal::Kind::Housing){goal.current=0;
                    for(const auto& e:*c.buildingInputs){const auto& i=e.second;const auto found=c.buildings->find(e.first);
                        if(found==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
                        if(i.house&&(i.alive==1||i.alive==3)&&i.houseInUse&&found->second.type>=goal.selector)
                            goal.current=originalBuildingAdd32(goal.current,i.residents);}}
                else if(goal.kind==OriginalScenarioGoal::Kind::YearlyProduction)
                    goal.current=std::max(goal.current,c.previousYearProduction[size_t(goal.selector)]);
                else {const auto current=originalBuildingCampaignGoalCurrent(c,goal);if(!current)return OriginalBuildingUpdateBlocker::MissingContext;goal.current=*current;}
                goalResult=goalResult&&goal.current>=goal.target;
            }
        }
        // HYPOTHESIS(rollover-scenario-events-empty): outside the supported
        // positive goal result, the unbound 48EB90/4FEC80 services are neutral.
        // HYPOTHESIS(bankruptcy-goal-gates): ordinary local active goals admit 55B915's loss; other outcome overrides remain unbound.
        const bool debtLoss=bankrupt&&goals&&!goals->empty()&&completed&&!*completed&&!goalResult&&c.labor->debtMonths>=36;
        if(!goalResult&&!debtLoss&&(nextMonth==1||nextMonth==7)){
            result=originalBuildingHalfYearRelations(c);
            if(result!=OriginalBuildingUpdateBlocker::None)return result;
        }
        *c.scenarioMonths=originalBuildingAdd32(*c.scenarioMonths,1);
        *c.scenarioMonthCounter=originalBuildingSignedWord(uint16_t(uint16_t(*c.scenarioMonthCounter)+1));
        if(goalResult||debtLoss){
            if(debtLoss)*bankrupt=true;
            // HYPOTHESIS(victory-resume-old-city): headless runs without
            // a choice can continue the outgoing city on subsequent updates.
            // The first boundary still follows 4AC9D3's return ordering.
            if(goalResult)*completed=true;
            auto forecast=originalBuildingFoodForecastStep(c);if(forecast!=OriginalBuildingUpdateBlocker::None)return forecast;
            c.phase=0;++tail.calls;return OriginalBuildingUpdateBlocker::None;
        }
    }
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;i.word92=0;
        if(!i.modelUpgrade)return OriginalBuildingUpdateBlocker::MonthlyCity;if(*i.modelUpgrade){if(!--*i.modelUpgrade)c.buildingRedraws.insert(e.first);
            if(c.buildings->at(e.first).wellImageInputs)c.buildings->at(e.first).wellImageInputs->byte6f=*i.modelUpgrade;}}
    auto blocker=originalBuildingFoodForecastStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;
    //Named remaining services;never interpret a nonempty Empire/calendar as empty.
    const unsigned part=*c.monthPart;
    //The wrap also invokes month-end services at 4AC700..4AC98C before
    //the part-0 scan and the 591200 rating at 4ACAFE. Those services and
    //the rating are not yet closed, so refuse without publishing the
    //staged calendar and crop changes.
    //4ACAFE calls 591200 for part 8 on every cycle. The modulo-16 gate
    //at 4AC882 belongs to the preceding rollover block and calls 4FF020,
    //not 591200. Part 6 does not call the rating.
    if(part==8||monthRollover){const auto sentiment=originalBuildingSentimentStep(c);if(sentiment!=OriginalBuildingUpdateBlocker::None)return sentiment;
        // 4ACB03..14 saves the previous 13128C0 value then 53BB30
        // recomputes both displayed house-sentiment bands from common+8C.
        tail.previousHealthRating=tail.currentHealthRating;int count=0,above70=0,above80=0;bool above50=false;
        for(const auto& e:*c.buildingInputs){const auto& i=e.second;const auto type=c.buildings->at(e.first).type;
            if((i.alive!=1&&i.alive!=3)||type<2||type>17)continue;++count;
            if(i.watchRisk>80){++above80;above50=true;}else if(i.watchRisk>70){++above70;above50=true;}
            else if(i.watchRisk>50)above50=true;}
        const int medium=count?100*above70/count:0,high=count?100*above80/count:0;
        c.labor->sentimentHouseRating=!above50?23:medium>50?18:high>25?19:high>10?21:22;
        tail.currentHealthRating=!above50?152:medium>50?147:high>25?148:high>10?149:151;
    }
    //4A8ED0 selects a partner only when one is alive, enabled at +3ACC,
    //is not blocked, is not kind 4 or 6 and is not the current faction. With no
    //such partner the call returns before its request, so nothing is missing.
    else if(part==7){if(!c.trade||!c.statistics)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int current=c.statistics->currentFaction;if(current<0||current>=22)return OriginalBuildingUpdateBlocker::InvalidState;
        std::vector<size_t> eligible;for(size_t n=0;n<c.trade->partners.size();++n){const auto& p=c.trade->partners[n];
            if(p.alive&&p.enabled&&!(p.blocked&4)&&p.kind!=4&&p.kind!=6&&int(p.faction)!=current)eligible.push_back(n);}
        if(!eligible.empty()){
            if(c.partnerEventHypotheses!=true||!c.scenarioPartnerConflict||!c.figureServices||
               !c.figureServices->randomHistory||c.figureServices->randomHistory->cursor>=100)return OriginalBuildingUpdateBlocker::MonthlyCity;
            originalFigureRandomNext(*c.figureServices); //4A8F5C chooses a partner from the full 31-bit register.
            if(eligible.size()==1)originalBuildingPartnerType22(c,messages,eligible.front());
            // HYPOTHESIS(monthly-partner-4936d0-empty): outside the bounded
            // type-22 branch above, the selected interaction changes no
            // represented records and makes no additional random draws.
            // Verify the remaining 4936D0 branches.
            if(*c.scenarioPartnerConflict){std::vector<size_t> conflict;
                for(size_t n:eligible)if(c.trade->partners[n].relations[size_t(current)].state==1)conflict.push_back(n);
                if(!conflict.empty()){originalFigureRandomNext(*c.figureServices);
                    const auto& partner=c.trade->partners[conflict[c.figureServices->randomFirst%conflict.size()]];
                    const auto& relation=partner.relations[size_t(current)];
                    if(relation.value<=30&&relation.tribute>=40){originalFigureRandomNext(*c.figureServices);
                        // HYPOTHESIS(monthly-partner-495a50-empty): the
                        // selected conflict produces no pending event or extra
                        // random draws. The
                        // third draw at4A9054 is preserved; bind495A50's
                        // event construction to verify this assumption.
                    }}
            }
        }}
    //4A90A0 checks enabled partners' 441F70 status. The 483730 lookup's
    //return value is unused; it is not an eligibility gate. Status0/4 requires
    //negative treasury and relation value>=50 before the unbound request flag.
    else if(part==12){if(!c.trade||!c.statistics)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int current=c.statistics->currentFaction;if(current<0||current>=22)return OriginalBuildingUpdateBlocker::InvalidState;
        for(const auto& p:c.trade->partners){if(!p.alive||int(p.faction)==current||!p.enabled||(p.blocked&4)||p.kind==6)continue;
            if(p.faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
            if(p.kind!=0&&p.kind!=2)continue;
            const auto& relation=p.relations[size_t(current)];int status=relation.state==0?0:relation.state==1?2:-1;
            if(relation.state==2){bool ally=false;for(const auto& other:c.trade->partners)if(other.alive&&other.faction<22&&other.faction!=p.faction&&
                    (other.relations[p.faction].state==2||p.relations[other.faction].state==2)){ally=true;break;}
                status=ally?4:1;}
            if(status<0){
                // HYPOTHESIS(monthly-part12-relation-default): 440C10's
                // default-state normalization changes no saved relation.
                if(c.partnerEventHypotheses!=true)return OriginalBuildingUpdateBlocker::MonthlyCity;
            }
            if(status==0||status==4){if(!c.treasury)return OriginalBuildingUpdateBlocker::MonthlyCity;
                if(*c.treasury>=0||relation.value<50)continue;}
            // HYPOTHESIS(monthly-part12-candidates-empty): the unbound
            // request-flag, strength, rating and existing-request predicates
            // select no candidate; 4A929F therefore consumes no RNG. Strict
            // callers refuse. Port 4A90A0's remaining gates to verify.
            if(c.partnerEventHypotheses!=true)return OriginalBuildingUpdateBlocker::MonthlyCity;
        }}
    if(part==4){ //4ACB59->442890(1),current Grid only;441310/20 flag
        if(!c.monthlyServices||!*c.monthlyServices||!c.trade||!c.statistics||!c.terrain||!c.terrainOwners||!c.buildings||!c.activeSide||!c.cropBase)return OriginalBuildingUpdateBlocker::MonthlyCity;
        const int current=c.statistics->currentFaction;if(current<0||current>=22||c.terrain->size()!=51984||c.terrainOwners->size()!=51984)return OriginalBuildingUpdateBlocker::InvalidState;
        auto& p=c.trade->partners[size_t(current)];if(p.kind==0&&p.faction==current){unsigned count=0;p.fortified=0;
            for(unsigned y=0;y<*c.activeSide&&count<100;++y)for(unsigned x=0;x<228&&count<100;++x){const uint64_t cell=uint64_t(*c.cropBase)+228u*y+x;if(cell>=51984)return OriginalBuildingUpdateBlocker::InvalidState;
                bool wall=(c.terrain->at(size_t(cell))&0xc000)!=0;const unsigned owner=c.terrainOwners->at(size_t(cell));
                if(!wall&&owner){const auto b=c.buildings->find(owner);if(b==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;const auto type=b->second.type;wall=(type>=129&&type<=131)||(type>=253&&type<=268);}
                if(wall)++count;}
            p.fortified=uint8_t(count>=100);}}
    if(part==2){if(!c.trade||!c.scenarioMonths||!c.labor||c.labor->difficulty<0||c.labor->difficulty>4||!c.month||!c.statistics)return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(*c.month==1){ //4A5840 ->441DF0: ordinary no-war/no-alliance branch.
            if(!c.monthlyServices||!*c.monthlyServices)return OriginalBuildingUpdateBlocker::MonthlyCity;
            const int current=c.statistics->currentFaction;if(current<0||current>=22)return OriginalBuildingUpdateBlocker::InvalidState;
            //4A587B also invokes441EE0 when the current Grid has an ally
            //and is not fortified. That positive notification service is open.
            const auto& currentGrid=c.trade->partners[size_t(current)];
            if(!(currentGrid.blocked&1))for(const auto& other:c.trade->partners)if(other.alive&&other.faction!=current&&currentGrid.relations[other.faction<22?other.faction:0].state==2)return OriginalBuildingUpdateBlocker::MonthlyCity;
            for(auto& p:c.trade->partners){if(!p.alive)continue;auto& r=p.relations[size_t(current)];
                if(p.faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
                const bool own=p.faction==current,player=p.kind==0&&own,eligible=p.enabled&&!(p.blocked&4)&&p.kind!=6;
                //444160 also checks the reverse relation's state. Only its
                //proved false branch is closed here;war/offer work refuses.
                const auto& reverse=c.trade->partners[size_t(current)].relations[p.faction];
                if(own||player||!eligible||((r.state!=2&&reverse.state!=2)||r.war==2))r.annualFlag=0;
                else return OriginalBuildingUpdateBlocker::MonthlyCity;}}
        const int faction=c.statistics->currentFaction;if(faction<0||faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
        constexpr double factors[]={3.,4.,4.5,5.,6.};
        for(auto& partner:c.trade->partners){if(!partner.alive)continue;
            if(partner.enabled&&!(partner.blocked&4)&&partner.kind!=6){if(partner.relationTimers.size()!=22)return OriginalBuildingUpdateBlocker::MonthlyCity;
                //442280->592360;442040/4420B0 select child+4B0+274*faction.
                auto& child=partner.relationTimers[size_t(faction)];for(unsigned n=0;n<33;++n){
                    child[0][n]=std::max(0,originalBuildingSub32(child[0][n],1));child[1][n]=std::clamp(originalBuildingSub32(child[1][n],1),0,48);}
                if(partner.reserveCountdown&&!--partner.reserveCountdown){partner.reserves[2]=originalBuildingSub32(partner.reserves[2],partner.reserveAmount);
                    partner.reserves[0]=originalBuildingAdd32(partner.reserves[0],partner.reserveAmount);partner.reserveAmount=0;}}
            if(*c.scenarioMonths<0)return OriginalBuildingUpdateBlocker::InvalidState;
            const long double scale=std::sqrt(std::min(30.L,static_cast<long double>(*c.scenarioMonths)*static_cast<long double>(1./12.)+.5L));
            const long double target=scale*factors[c.labor->difficulty]*partner.reserves[4];if(target<INT32_MIN||target>INT32_MAX)return OriginalBuildingUpdateBlocker::InvalidState;
            const int32_t used=originalBuildingAdd32(originalBuildingAdd32(partner.reserves[1],partner.reserves[2]),partner.reserves[3]);
            if(partner.reserves[0]<originalBuildingSub32(int32_t(target),used))partner.reserves[0]=originalBuildingAdd32(partner.reserves[0],1);}}
    if(part==3){
        const int current=tail.currentHealthRating;
        if(current>=147&&current<=150)c.notificationEffects.push_back(unsigned(current-147+0xd6));
        else if(current==151||current==152){if(!tail.previousHealthRating)return OriginalBuildingUpdateBlocker::MonthlyCity;
            if(current!=*tail.previousHealthRating)c.notificationEffects.push_back(unsigned(current-151+0xda));}}
    originalBuildingQuarterlyLowRelation(c);
    for(auto& e:*c.buildingInputs)if(e.second.alive==1&&e.second.industry)originalBuildingDecayCropFlags(e.second);
    c.phase=0;++tail.calls;return OriginalBuildingUpdateBlocker::None;
}
// A public tail either commits all existing effects or none. In particular,
// later missing monthly services cannot leak health, expiry or clock prefixes.
// This adds no month/year producer and preserves every existing refusal.
inline OriginalBuildingUpdateBlocker originalBuildingCycleTailStep(OriginalBuildingUpdateContext& c){
    auto candidate=c;const auto result=originalBuildingCycleTailStepWrites(candidate);
    if(result!=OriginalBuildingUpdateBlocker::None)return result;
    static_assert(std::is_nothrow_move_assignable<OriginalBuildingUpdateContext>::value,"Cycle tail publication must not throw");
    c=std::move(candidate);return result;
}
//4A5840->441DF0/441EE0. Additive ordinary annual service: the old
//cycle-tail API retains its conservative alliance refusal. 444130 tests
//child+70,444160 additionally rejects child+78==2;441D80 writes+5D.
//Positive war/notification construction is deliberately a separate boundary.
struct OriginalBuildingAnnualOffer {int32_t requestedAmount=0;int16_t requestedResource=0;}; //Grid15+3ABC/+3AC0,493476/484
//5312F4->493F00->491960,record9 requests4AA043..3ED. Padding is
//not wire data;the two faction arrays are serialized in a different order.
inline std::optional<OriginalBuildingScenarioMessages> originalBuildingSavedScenarioMessages(const std::vector<uint8_t>& data,size_t side){
    if(!originalFigureSavedDifficulty(data,side)||side>data.size()||data.size()-side<1460)return std::nullopt;
    size_t at=side+1456;if(detail::u16(data.data()+at)!=3||detail::u16(data.data()+at+2)!=2)return std::nullopt;at+=4;
    OriginalBuildingScenarioMessages out;
    for(auto& record:out.records){if(at>data.size()||data.size()-at<2||detail::u16(data.data()+at)!=9)return std::nullopt;at+=2;
        for(const auto& span:std::array<std::pair<size_t,size_t>,8>{{{0,113},{114,8},{124,10},{136,56},{214,44},{192,22},{260,4},{264,4}}}){
            if(span.second>data.size()-at)return std::nullopt;std::copy_n(data.begin()+at,span.second,record.begin()+span.first);at+=span.second;}}
    if(at>data.size()||data.size()-at<4)return std::nullopt;out.count=detail::u32(data.data()+at);if(out.count>150)return std::nullopt;
    return out;
}
inline std::optional<std::array<OriginalBuildingAnnualOffer,22>> originalBuildingSavedAnnualOffers(const std::vector<uint8_t>& data,size_t at){
    using namespace emperor::file_io::research;if(at>data.size())return std::nullopt;
    const auto take=[&](size_t bytes){if(bytes>data.size()-at)return false;at+=bytes;return true;};
    const auto version=[&](uint16_t v){return take(2)&&detail::u16(data.data()+at-2)==v;};
    if(!version(1)||!take(4))return std::nullopt;const auto goods=detail::u32(data.data()+at-4);if(goods>8192)return std::nullopt;
    for(unsigned n=0;n<goods;++n){if(!version(1))return std::nullopt;for(const auto& field:goods1_fields)if(!take(field.bytes))return std::nullopt;}
    if(!version(3)||!take(4))return std::nullopt;const auto places=detail::u32(data.data()+at-4);if(places>8192)return std::nullopt;
    for(unsigned n=0;n<places;++n){if(!version(2))return std::nullopt;for(const auto& field:empire2_fields)if(!take(field.bytes))return std::nullopt;}
    std::array<OriginalBuildingAnnualOffer,22> out{};
    for(auto& offer:out){if(!version(15))return std::nullopt;for(const auto& field:empire_grid15_pre)if(!take(field.bytes))return std::nullopt;
        for(unsigned k=0;k<22;++k){if(!version(5))return std::nullopt;for(const auto& field:empire_grid_child5_fields)if(!take(field.bytes))return std::nullopt;}
        for(const auto& field:empire_grid15_post){if(!take(field.bytes))return std::nullopt;
            if(field.receiver_offset==15036)offer.requestedAmount=originalBuildingI32(detail::u32(data.data()+at-field.bytes));
            if(field.receiver_offset==15040)offer.requestedResource=detail::i16(data.data()+at-field.bytes);}}
    return out;
}
inline OriginalBuildingUpdateBlocker originalBuildingAnnualDiplomacyStep(OriginalBuildingUpdateContext& c,
    const std::optional<std::array<OriginalBuildingAnnualOffer,22>>& offers=std::nullopt){
    if(!c.trade||!c.statistics||!c.monthlyServices||!*c.monthlyServices)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const int current=c.statistics->currentFaction;if(current<0||current>=22)return OriginalBuildingUpdateBlocker::InvalidState;
    auto& own=c.trade->partners[size_t(current)];bool ally=false;
    for(const auto& p:c.trade->partners)if(p.alive&&p.faction<22&&p.faction!=current&&
        (p.relations[size_t(current)].state==2||own.relations[p.faction].state==2))ally=true; //444060->444200
    //Preflight all effectful branches before publishing any annual flag.
    for(const auto& p:c.trade->partners){if(!p.alive)continue;if(p.faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
        const auto& r = p.relations[size_t(current)];const auto& reverse=own.relations[p.faction];
        const bool eligible=p.faction!=current&&!(p.kind==0&&p.faction==current)&&p.enabled&&!(p.blocked&4)&&p.kind!=6;
        const bool alliance=(r.state==2||reverse.state==2)&&r.war!=2;
        if(eligible&&alliance&&r.war==1){
            if(p.blocked&1)for(const auto& other:c.trade->partners)if(other.alive&&other.faction<22&&other.faction!=p.faction&&
                (other.relations[p.faction].state==2||p.relations[other.faction].state==2))return OriginalBuildingUpdateBlocker::MonthlyCity;
            if(!offers)return OriginalBuildingUpdateBlocker::MonthlyCity;const auto& offer=offers->at(size_t(&p-c.trade->partners.data()));
            if(offer.requestedResource>0&&offer.requestedAmount>0)return OriginalBuildingUpdateBlocker::MonthlyCity;}
        if(eligible&&alliance&&r.war==0&&r.annualFlag)return OriginalBuildingUpdateBlocker::MonthlyCity;
        if(eligible&&ally&&!(own.blocked&1)&&r.war==2)return OriginalBuildingUpdateBlocker::MonthlyCity; //441EE0->493530
    }
    for(auto& p:c.trade->partners){if(!p.alive)continue;auto& r = p.relations[size_t(current)];
        const bool eligible=p.faction!=current&&p.enabled&&!(p.blocked&4)&&p.kind!=6;
        const bool alliance=(r.state==2||own.relations[p.faction].state==2)&&r.war!=2;
        if(!eligible||!alliance)r.annualFlag=0;
        else if(r.war==0)r.annualFlag=1; //441E50..66 and441ECC..D9
        else if(r.war==1)r.annualFlag=0; //441EB8,including493470 no-demand early return
    }
    return OriginalBuildingUpdateBlocker::None;
}
//491E70/493470 positive type29 demand. Only resource29's proved dialog
//branch is admitted;response mode2 is an explicit caller observation of the
//unserialized C7EDD0/10DE164 preference,not an implicit auto-reply choice.
inline OriginalBuildingUpdateBlocker originalBuildingAnnualMessage(OriginalBuildingUpdateContext& c,
    OriginalBuildingScenarioMessages& messages,const OriginalBuildingAnnualOffer& offer,uint8_t faction,
    std::optional<uint8_t> responseMode){
    if(offer.requestedResource<=0||offer.requestedAmount<=0)return OriginalBuildingUpdateBlocker::None;
    if(!c.month||!c.elapsedYears||!c.scenarioStartYears||messages.count>150)return OriginalBuildingUpdateBlocker::MonthlyCity;
    for(unsigned n=0;n<messages.count;++n){const auto& r=messages.records[n];
        if((detail::u32(r.data()+40)&0x110)==0x110&&!r[50])return OriginalBuildingUpdateBlocker::MonthlyCity;}
    if(messages.count>139)return OriginalBuildingUpdateBlocker::None;
    if(offer.requestedResource!=29||!responseMode||*responseMode!=2)return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& r=messages.records[messages.count];const unsigned slot=messages.count++;
    const auto word=[&](size_t at,int value){const auto bits=uint16_t(value);r[at]=uint8_t(bits);r[at+1]=uint8_t(bits>>8);};
    const auto dword=[&](size_t at,uint32_t value){for(unsigned k=0;k<4;++k)r[at+k]=uint8_t(value>>(8*k));};
    const auto range=[&](size_t at,int value){word(at,value);word(at+2,value);word(at+4,-1);word(at+6,-1);};
    //499040 resets named fields while retaining padding and untouched fields.
    word(0,int(slot));r[2]=29;r[3]=uint8_t(*c.month);range(4,offer.requestedResource);range(12,offer.requestedAmount);
    range(20,originalBuildingSub32(*c.elapsedYears,*c.scenarioStartYears));range(28,faction);word(36,-1);word(38,-1);dword(40,0x100);
    word(44,2);word(46,0);word(48,0);r[50]=r[51]=0;word(52,-1);r[54]=0;word(56,-1);
    for(unsigned at:{58u,60u,62u,64u,66u,68u,70u,74u,76u})word(at,0);
    word(78,5);word(80,-1);word(82,-1);word(84,-1);range(88,0);r[96]=0;word(114,-1);r[116]=0;r[120]=255;r[121]=0;
    dword(124,0);dword(128,UINT32_MAX);r[132]=r[133]=0;dword(136,UINT32_MAX);dword(140,UINT32_MAX);dword(144,0);
    std::fill(r.begin()+148,r.begin()+258,0);
    //4A9C50/4A0BE0: freshly constructed demand is due in its current month.
    //4A2D50(resource29,type29) supplies dialog flags5;mode2 skips the
    //automatic callback,then4A3AD1..DB marks the fresh message response14.
    r[50]=1;messages.notificationPending=true;c.notificationEffects.push_back(225);
    word(48,14);
    const auto amount=originalBuildingSignedWord(uint16_t(offer.requestedAmount));
    messages.notices.push_back({225,int16_t(slot),faction,offer.requestedResource,amount,int16_t(amount>=1?558:560),amount>=1?5u:3u});
    return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingAnnualDiplomacyWithMessagesStep(OriginalBuildingUpdateContext& c,
    const std::array<OriginalBuildingAnnualOffer,22>& offers,OriginalBuildingScenarioMessages& messages,
    std::optional<uint8_t> responseMode){
    if(!c.trade||!c.statistics||!c.monthlyServices||!*c.monthlyServices)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const int current=c.statistics->currentFaction;if(current<0||current>=22)return OriginalBuildingUpdateBlocker::InvalidState;
    auto& own=c.trade->partners[size_t(current)];
    const auto hasAlly=[&](const auto& grid){for(const auto& other:c.trade->partners)if(other.alive&&other.faction<22&&other.faction!=grid.faction&&
        (other.relations[grid.faction].state==2||grid.relations[other.faction].state==2))return true;return false;};
    for(unsigned n=0;n<22;++n){auto& p=c.trade->partners[n];if(!p.alive)continue;
        if(p.faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;auto& r = p.relations[size_t(current)];
        const bool eligible=p.faction!=current&&p.enabled&&!(p.blocked&4)&&p.kind!=6;
        const bool alliance=(r.state==2||own.relations[p.faction].state==2)&&r.war!=2;
        if(!eligible||!alliance)r.annualFlag=0;
        else if(r.war==0){if(r.annualFlag)return OriginalBuildingUpdateBlocker::MonthlyCity;r.annualFlag=1;}
        else if(r.war==1){if((p.blocked&1)&&hasAlly(p))return OriginalBuildingUpdateBlocker::MonthlyCity;
            r.annualFlag=0;const auto b=originalBuildingAnnualMessage(c,messages,offers[n],p.faction,responseMode);if(b!=OriginalBuildingUpdateBlocker::None)return b;}
        if(eligible&&hasAlly(own)&&!(own.blocked&1)&&r.war==2)return OriginalBuildingUpdateBlocker::MonthlyCity;
    }
    return OriginalBuildingUpdateBlocker::None;
}
//Additive tail retains the existing successful operations. The prefix below is
//4AC650..4ACAB0:health,expiry,forecast before the annual part2 service.
inline OriginalBuildingUpdateBlocker originalBuildingCycleTailWithAnnualStepWrites(OriginalBuildingUpdateContext& c,
    const std::optional<std::array<OriginalBuildingAnnualOffer,22>>& offers=std::nullopt,
    OriginalBuildingScenarioMessages* messages=nullptr,std::optional<uint8_t> responseMode=std::nullopt,
    std::vector<OriginalScenarioGoal>* goals=nullptr,bool* completed=nullptr,std::optional<uint32_t> trackedMonument=std::nullopt,bool* bankrupt=nullptr){
    if(!c.monthPart||*c.monthPart!=1||!c.month||*c.month!=1)return originalBuildingCycleTailStepWrites(c,messages,goals,completed,trackedMonument,bankrupt);
    if(!c.cycleTail||!c.cycleTail->alternateMode||*c.cycleTail->alternateMode||!c.labor||!c.populationTotal||!c.buildingInputs||!c.buildings||!c.cycle)
        return OriginalBuildingUpdateBlocker::MonthlyCity;
    auto& tail=*c.cycleTail;const int old=tail.smoothedHealth;
    if(old<tail.healthTarget)tail.smoothedHealth=originalBuildingAdd32(old,1);else if(old>tail.healthTarget)tail.smoothedHealth=originalBuildingSub32(old,1);
    const int value=tail.smoothedHealth;
    if(old!=value){if(old<value){if(old/10!=value/10&&*c.populationTotal>=301&&value>=10)c.notificationEffects.push_back(0xca+(value-1)/10);}
        else if(!((old/10==value/10||*c.populationTotal<301)&&value>19))c.notificationEffects.push_back(value?0xc0+(value-1)/10:0xc0);}
    tail.smoothedHealth=std::clamp(value,0,100);c.labor->health=tail.smoothedHealth;++(*c.cycle);++(*c.monthPart);
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;i.word92=0;
        if(!i.modelUpgrade)return OriginalBuildingUpdateBlocker::MonthlyCity;if(*i.modelUpgrade){if(!--*i.modelUpgrade)c.buildingRedraws.insert(e.first);
            if(c.buildings->at(e.first).wellImageInputs)c.buildings->at(e.first).wellImageInputs->byte6f=*i.modelUpgrade;}}
    auto blocker=originalBuildingFoodForecastStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;
    blocker=offers&&messages?originalBuildingAnnualDiplomacyWithMessagesStep(c,*offers,*messages,responseMode):originalBuildingAnnualDiplomacyStep(c,offers);
    if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;
    if(!c.trade||!c.scenarioMonths||c.labor->difficulty<0||c.labor->difficulty>4||!c.statistics)return OriginalBuildingUpdateBlocker::MonthlyCity;
    const int faction=c.statistics->currentFaction;if(faction<0||faction>=22)return OriginalBuildingUpdateBlocker::InvalidState;
    constexpr double factors[]={3.,4.,4.5,5.,6.};
    for(auto& p:c.trade->partners){if(!p.alive)continue;
        if(p.enabled&&!(p.blocked&4)&&p.kind!=6){if(p.relationTimers.size()!=22)return OriginalBuildingUpdateBlocker::MonthlyCity;
            auto& child=p.relationTimers[size_t(faction)];for(unsigned n=0;n<33;++n){child[0][n]=std::max(0,originalBuildingSub32(child[0][n],1));child[1][n]=std::clamp(originalBuildingSub32(child[1][n], 1),0,48);}
            if(p.reserveCountdown&&!--p.reserveCountdown){p.reserves[2]=originalBuildingSub32(p.reserves[2],p.reserveAmount);p.reserves[0]=originalBuildingAdd32(p.reserves[0],p.reserveAmount);p.reserveAmount=0;}}
        if(*c.scenarioMonths<0)return OriginalBuildingUpdateBlocker::InvalidState;
        const long double scale=std::sqrt(std::min(30.L,static_cast<long double>(*c.scenarioMonths)*static_cast<long double>(1./12.)+.5L));
        const long double target=scale*factors[c.labor->difficulty]*p.reserves[4];if(target<INT32_MIN||target>INT32_MAX)return OriginalBuildingUpdateBlocker::InvalidState;
        const int32_t used=originalBuildingAdd32(originalBuildingAdd32(p.reserves[1],p.reserves[2]),p.reserves[3]);
        if(p.reserves[0]<originalBuildingSub32(int32_t(target),used))p.reserves[0]=originalBuildingAdd32(p.reserves[0],1);}
    for(auto& e:*c.buildingInputs)if(e.second.alive==1&&e.second.industry)originalBuildingDecayCropFlags(e.second);
    c.phase=0;++tail.calls;return OriginalBuildingUpdateBlocker::None;
}
// Annual notices are caller-owned, outside the context and its save codec.
// Stage them with the entire tail, so a later trade/timer refusal cannot publish
// either a notice or its health/date/diplomacy prefix. Copies may throw before
// publication; both final moves are nonthrowing.
inline OriginalBuildingUpdateBlocker originalBuildingCycleTailWithAnnualStep(OriginalBuildingUpdateContext& c,
    const std::optional<std::array<OriginalBuildingAnnualOffer,22>>& offers=std::nullopt,
    OriginalBuildingScenarioMessages* messages=nullptr,std::optional<uint8_t> responseMode=std::nullopt,
    std::vector<OriginalScenarioGoal>* goals=nullptr,bool* completed=nullptr,std::optional<uint32_t> trackedMonument=std::nullopt,bool* bankrupt=nullptr){
    auto candidate=c;std::optional<OriginalBuildingScenarioMessages> pending;
    if(messages)pending=*messages;
    std::optional<std::vector<OriginalScenarioGoal>> stagedGoals;if(goals)stagedGoals=*goals;
    bool stagedCompleted=completed&&*completed;bool stagedBankrupt=bankrupt&&*bankrupt;
    const auto result=originalBuildingCycleTailWithAnnualStepWrites(candidate,offers,pending?&*pending:nullptr,responseMode,
        stagedGoals?&*stagedGoals:nullptr,completed?&stagedCompleted:nullptr,trackedMonument,bankrupt?&stagedBankrupt:nullptr);
    if(result!=OriginalBuildingUpdateBlocker::None)return result;
    static_assert(std::is_nothrow_move_assignable<OriginalBuildingUpdateContext>::value,"Annual context publication must not throw");
    static_assert(std::is_nothrow_move_assignable<OriginalBuildingScenarioMessages>::value,"Annual message publication must not throw");
    c=std::move(candidate);if(messages)*messages=std::move(*pending);if(goals)*goals=std::move(*stagedGoals);if(completed)*completed=stagedCompleted;if(bankrupt)*bankrupt=stagedBankrupt;return result;
}
//4AC36A..394 ->591EC0/5925A0. Positive empire transitions remain
//refused;zero strength is derived from the complete nonmilitary formations.
inline OriginalBuildingUpdateBlocker originalBuildingStatisticsStep(OriginalBuildingUpdateContext& c){
    if(!c.statistics||!c.formations||!c.figures)return OriginalBuildingUpdateBlocker::CityPhase;auto& s=*c.statistics;
    c.hostileCount=0;for(const auto& f:*c.figures)if(f.alive==1&&((f.type>=58&&f.type<=62)||f.type==78))++c.hostileCount;
    c.hostileFlag=uint8_t(c.hostileCount!=0);
    if(!c.hostileCount){c.statisticsScratch=0;s.demand.fill(0);s.groups.fill(0);
        if(!s.primaryPresent&&!s.primaryBuilding)s.emptyCycles=originalBuildingAdd32(s.emptyCycles,1);
        // HYPOTHESIS(player-palace-statistics): the palace occupies the
        // independently registered alternate slot, with no tax-office role.
        else if(s.primaryBuilding||(s.alternateBuilding&&
            (!c.buildings||!c.buildings->count(size_t(s.alternateBuilding))||
             c.buildings->at(size_t(s.alternateBuilding)).type!=110)))return OriginalBuildingUpdateBlocker::CityPhase;}
    if(s.currentFaction<0||s.currentFaction>=22||!s.religionBonusEnabled)return OriginalBuildingUpdateBlocker::CityPhase;
    for(const auto& g:*c.formations)if(g.alive==1&&!g.skipLifecycle&&
        (originalFigureWildlifeType(g.kind)||c.monthlyRolloverHypotheses!=true))return OriginalBuildingUpdateBlocker::CityPhase;
    int32_t own=0;if(*s.religionBonusEnabled){if(!s.religionBonus)return OriginalBuildingUpdateBlocker::CityPhase;
        if(*s.religionBonus==2||*s.religionBonus==5||*s.religionBonus==7||*s.religionBonus==8)own=200;}
    for(unsigned n=0;n<22;++n)if(int(n)!=s.currentFaction&&s.empireState[n]&&own>0)return OriginalBuildingUpdateBlocker::CityPhase;
    ++c.statisticsCalls;return OriginalBuildingUpdateBlocker::None;
}
inline uint16_t originalBuildingHeroSanctuary(unsigned group){
    return std::array<uint16_t,4>{214,216,218,219}.at(group);
}
inline bool originalBuildingStaffedHeroSanctuary(const OriginalBuildingUpdateContext& c,unsigned group){
    const auto type=originalBuildingHeroSanctuary(group);
    return c.buildings&&c.buildingInputs&&std::any_of(c.buildings->begin(),c.buildings->end(),[&](const auto& e){
        if(e.second.type!=type)return false;
        const auto i=c.buildingInputs->find(e.first);
        return i!=c.buildingInputs->end()&&i->second.alive==1&&i->second.distance>0&&i->second.workers>0;
    });
}

// 5A81D1 passes monthPart == 0 (4F89CE, C82EF0) to 5A7580.
// At 5A75AC only the first part calls 50FFE0 before min/max/status.
//Status2 uses853C18's difficulty row;515720 wraps then50FFC0 clamps.
inline OriginalBuildingUpdateBlocker originalBuildingReligionStep(OriginalBuildingUpdateContext& c){
    if(!c.religion||!c.populationTotal||!c.buildingInputs||!c.buildings||!c.labor||!c.month||!c.monthPart||!c.statistics||!c.statistics->religionBonusEnabled)return OriginalBuildingUpdateBlocker::CityPhase;
    const bool monthly=*c.monthPart==0;
    auto& r=*c.religion;if(!r.previousRating||!r.selected)return OriginalBuildingUpdateBlocker::CityPhase;
    int highest=-800,best=-1;constexpr int lower[]={-50,0,0,0};
    for(unsigned n=0;n<4;++n){auto& w=r.worship[n];if(!w.enabled)continue;w.minimum=150;w.maximum=lower[n];w.served=0;w.temple=false;int total=0,count=0;
        for(auto& e:w.entries){if(e.minimum>e.maximum)return OriginalBuildingUpdateBlocker::InvalidState;
            if(monthly){
                if(e.status==2&&(c.labor->difficulty<0||c.labor->difficulty>4))return OriginalBuildingUpdateBlocker::MissingContext;
                constexpr int activeDelta[]={-4,-5,-6,-7,-8};
                e.value=std::clamp(originalBuildingAdd32(e.value,e.status==2?activeDelta[c.labor->difficulty]:-1),e.minimum,e.maximum);
            }
            w.minimum=std::min(w.minimum,e.value);w.maximum=std::max(w.maximum,e.value);
            if(e.type<0||e.type>=12)return OriginalBuildingUpdateBlocker::CityPhase;
            if(!r.scenarioEnabled[unsigned(e.type)])e.status=0;else{total=originalBuildingAdd32(total,e.value);++count;if(e.status!=2)e.status=1;}}
        w.average=count?total/count:lower[n];if(!count)w.minimum=w.maximum=lower[n];
        for(const auto& e:*c.buildingInputs){const auto& i=e.second;if((i.alive!=1&&i.alive!=3)||!i.house)continue;
            if(i.house->at(9+n)&&(n<3||c.buildings->at(e.first).type>10))w.served=originalBuildingAdd32(w.served,i.residents);}
        const uint16_t temple=n==0?214:n==1?216:n==2?218:219;
        for(const auto& e:*c.buildings)if((e.second.type==temple||(n==2&&e.second.type==217))&&(c.buildingInputs->at(e.first).alive==1||c.buildingInputs->at(e.first).alive==3))w.temple=true;
        const int rating=originalBuildingAdd32(originalBuildingAdd32(w.minimum/6,w.maximum/2),w.average/3);if(rating>highest){highest=rating;best=int(n);}}
    // 5A8206 skips the ancestor threshold and summons between month starts.
    if(monthly&&r.worship[0].enabled){const auto& w=r.worship[0];const int rating=originalBuildingAdd32(originalBuildingAdd32(w.minimum/6,w.maximum/2),w.average/3);
        const int limit=*c.populationTotal<100?-100:*c.populationTotal<400?-45:-40;
        // A group with no enabled entries has a fallback rating for the
        // religion summary. No ancestor is present to trigger a disaster.
        const bool ancestorsPresent=std::any_of(w.entries.begin(),w.entries.end(),[](const auto& e){return e.status!=0;});
        if(ancestorsPresent&&rating<limit){
            // HYPOTHESIS(ancestral-disaster-drought): the manual (p. 88)
            // documents crop loss and temporary appeasement. Use drought
            // for the adverse ancestor branch until disaster selection is
            // bound, with greater growth loss for fields than orchards.
            if(c.monthlyRolloverHypotheses!=true)return OriginalBuildingUpdateBlocker::CityPhase;
            for(auto& [slot,i]:*c.buildingInputs){
                const auto found=c.buildings->find(slot);
                if(found==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
                auto& field=found->second;
                if((i.alive!=1&&i.alive!=3)||!originalBuildingIsCropField(field.type))continue;
                if(!i.industry||!field.imageInputs)return OriginalBuildingUpdateBlocker::MissingContext;
                const int progress=originalBuildingCropProgress(i);
                if(progress<=0)continue;
                const uint16_t remaining=uint16_t(originalOrchardField(field.type)?3*progress/4:progress/2);
                i.industry->at(0)=uint8_t(remaining);
                i.industry->at(1)=uint8_t(remaining>>8);
                field.imageInputs->cropWord4=int16_t(remaining);
                c.buildingRedraws.insert(slot);
            }
            for(auto& e:r.worship[0].entries)if(e.status==1)
                e.value=std::clamp(0,e.minimum,e.maximum);
        }}
    const bool summonMonth=monthly&&(*c.month==2||*c.month==5||*c.month==8||*c.month==11);
    // HYPOTHESIS(player-hero-residence): manual pp. 81, 85 and 87
    // describe one exalted hero visiting a served city until favor reaches
    // contented. Use the represented active bonus and status-2 decay on the
    // known quarterly check. Verify the favor cutoffs and figure dispatch
    // separately. Only cities that received a real offering use this path.
    if(r.lastOfferingMonth&&c.monthlyRolloverHypotheses==true){
        auto& stats=*c.statistics;
        for(auto& w:r.worship)for(auto& e:w.entries)
            if(e.status==2&&e.value<=0){
                e.status=1;stats.religionBonusEnabled=false;stats.religionBonus.reset();
            }
        if(!*stats.religionBonusEnabled&&summonMonth){
            OriginalBuildingUpdateContext::Religion::Entry* choice=nullptr;
            for(unsigned n=0;n<r.worship.size();++n){
                auto& w=r.worship[n];
                if(!w.enabled||!w.served||!originalBuildingStaffedHeroSanctuary(c,n))continue;
                for(auto& e:w.entries)
                    if(e.status==1&&e.value>=100&&(!choice||choice->value<e.value))choice=&e;
            }
            if(choice){
                choice->status=2;stats.religionBonusEnabled=true;stats.religionBonus=choice->type;
            }
        }
    }
    // 5A8370 requires a worship group with a temple and viable candidate.
    // Retain the refusal for the unbound dispatch in strict playback.
    if(best>=0&&highest>40&&!*c.statistics->religionBonusEnabled&&summonMonth&&
       r.worship[size_t(best)].temple&&c.monthlyRolloverHypotheses!=true)
        return OriginalBuildingUpdateBlocker::CityPhase;
    //5A8330 writes EBX=-1 to the SEH stack slot,NOT1312F78.
    //Only alternate mode at5A832A writes previousRating;ordinary preserves it.
    ++r.calls;return OriginalBuildingUpdateBlocker::None;
}
//8235A8 type rows;only independently traced dispatch types are admitted.
inline std::optional<int> originalBuildingEmploymentCategory(uint16_t type){
    if(originalDynastyAesthetic(type))return -1;
    if(originalDynastyOre(type)||type==42||type==45||type==46)return 1;
    if(type==48||type==49)return 4;
    if(type==64||type==70)return 2;
    if(type==75||type==213)return 5;
    if(type==26||type==27||type==237||type==238)return 0;
    if(originalBuildingMonument(type))return 8;
    if(originalBuildingExtendedTemple(type))return 6;
    if(originalBuildingFort(type)||type==226)return 7;
    if(type==56)return 2;
    if(type==130||type==131)return 9;
    if(originalBuildingDefenses(type))return -1;
    switch(type){case 2:case 3:case 4:case 5:case 6:case 7:case 8:case 11:case 12:case 13:case 14:case 15:case 16:case 17:case 59:case 60:case 119:case 122:case 126:case 202:case 210:case 231:return -1;
    case 203:case 28:case 33:case 192:case 193:case 194:case 195:case 196:case 197:case 198:case 199:case 239:return 0;
    // HYPOTHESIS(player-fishing-quay-employment-category): the quay shares the
    // 51C9A0 industry base and the ordinary producer cart, so its +188
    // eligibility virtual is treated as category1. Compare DATA1024
    // 0x7C0C68+188 with the Hunter and Clay class slots to prove it.
    case 31:case 35:case 36:case 38:case 40:case 43:case 44:case 47:return 1;case 53:case 54:case 58:case 62:case 65:case 66:case 67:case 68:case 69:case 71:return 2;
    case 72:case 124:case 127:case 207:case 208:return 3;case 110:case 123:case 125:case 209:return 4;case 94:case 211:case 212:return 5;case 214:case 215:case 219:return 6;case 52:case 82:case 83:case 233:case 235:case 236:return 8;default:return std::nullopt;}
}
inline bool originalBuildingEmploymentCategoryPolicyValid(const OriginalBuildingUpdateContext& c){
    if(c.employmentCategoryOverrides)for(const auto& entry:*c.employmentCategoryOverrides)
        if(entry.second< -1||entry.second>9)return false;
    return true;
}
inline std::optional<int> originalBuildingEmploymentCategory(uint16_t type,const OriginalBuildingUpdateContext& c){
    if(c.employmentCategoryOverrides){const auto row=c.employmentCategoryOverrides->find(type);
        if(row!=c.employmentCategoryOverrides->end())return row->second< -1||row->second>9?std::nullopt:std::optional<int>(row->second);}
    // Apartment rows have zero workplace demand in the installed model.
    if((type==9||type==10)&&c.monthlyRolloverHypotheses==true)return -1;
    return originalBuildingEmploymentCategory(type);
}
// 4ACF1D calls 567540 with a fresh list of road candidates. 567130
// considers each installed part, and succeeds if 4BA6F0 finds any road.
// HYPOTHESIS(canal-road-part-positions): for an intact sequence of SB_CANAL
// buildings their current origins and sizes coincide with the model placement.
// The remembered nearest part and callback scratch have no represented consumer here.
inline std::optional<bool> originalBuildingMonumentHasRoad(const OriginalBuildingUpdateContext& c,size_t main){
    if(!c.monumentDefinitions || !c.poolHookRoadAccess || !c.buildings || !c.buildingInputs)
        return std::nullopt;
    const auto head=c.buildings->find(main);
    if(head==c.buildings->end())return std::nullopt;
    const auto type=head->second.type;
    if(!originalBuildingMonument(type))return std::nullopt;
    const auto definition=c.monumentDefinitions->find(type);
    if(definition==c.monumentDefinitions->end() || definition->second.empty() ||
       main==0 || main>=4000 || definition->second.size()>4000-main)
        return std::nullopt;

    bool hasRoad=false;
    for(size_t ordinal=0;ordinal<definition->second.size();++ordinal){
        const size_t slot=main+ordinal;
        const auto building=c.buildings->find(slot);
        const auto input=c.buildingInputs->find(slot);
        const auto road=c.poolHookRoadAccess->find(slot);
        const auto kind=definition->second[ordinal];
        const int size=type==82?originalPalacePartSize(kind):type==83?(kind==9?4:0):
            building==c.buildings->end()?0:building->second.size;
        if(!size||building==c.buildings->end() ||
           input==c.buildingInputs->end() || road==c.poolHookRoadAccess->end())
            return std::nullopt;
        const auto& part=input->second;
        if(building->second.type!=type || building->second.size!=size || part.model!=int(ordinal) ||
           part.identity!=slot || (part.alive!=1 && part.alive!=3))
            return std::nullopt;
        if(road->second.selected)hasRoad=true;
    }
    return hasRoad;
}
inline OriginalBuildingUpdateBlocker originalBuildingAvailabilityStep(OriginalBuildingUpdateContext& c){
    if(!originalBuildingEmploymentCategoryPolicyValid(c))return OriginalBuildingUpdateBlocker::EmploymentCategoryPolicy;
    if(!c.buildings||!c.buildingInputs||!c.terrain||!c.cropBase)return OriginalBuildingUpdateBlocker::Availability;
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(i.alive!=1&&i.alive!=3)continue;const auto& b=c.buildings->at(e.first);
        if(originalBuildingMonument(b.type)&&i.model==0){
            const auto road=originalBuildingMonumentHasRoad(c,e.first);
            if(!road)return OriginalBuildingUpdateBlocker::Availability;
            i.operational=*road?100:0;
            continue;
        }
        // Canal secondary parts and 5E markers reach +1A4=4273F0 and +1A0=427420.
        if((!originalBuildingEmploymentCategory(b.type,c)&&!(b.type==161&&c.disasters))||!b.imageInputs||b.imageInputs->gridIndex>=c.terrain->size())return OriginalBuildingUpdateBlocker::Availability;
        bool inputIndustry=false;if(originalDynastyWorkshopInput(b.type)||b.type==33||b.type==35||b.type==43||b.type==44||b.type==47||b.type==226){if(!c.productionInputs)return OriginalBuildingUpdateBlocker::Availability;
            const auto p=c.productionInputs->find(e.first);if(p==c.productionInputs->end())return OriginalBuildingUpdateBlocker::Availability;
            inputIndustry=p->second.primaryResource!=0||p->second.secondaryResource!=0;} //5F1510 tests input-resource virtuals, not stored quantities.
        if(inputIndustry){if(!c.poolRoadSelected)return OriginalBuildingUpdateBlocker::Availability;
            const auto road=c.poolRoadSelected->find(e.first);if(road==c.poolRoadSelected->end())return OriginalBuildingUpdateBlocker::Availability;
            i.available=uint8_t(road->second);if(!road->second){i.operational=0;continue;}}
        //4273F0 uses common road coordinates,not the building origin.
        const int64_t roadCell=int64_t(*c.cropBase)+i.roadX+228LL*i.roadY;
        if(roadCell<0||uint64_t(roadCell)>=c.terrain->size())return OriginalBuildingUpdateBlocker::Availability;
        i.operational=(c.terrain->at(size_t(roadCell))&0x40)?100:0;
    }
    return OriginalBuildingUpdateBlocker::None;
}
//4AE220->4AE7F0->4F19A0:all supplied+188=4271D0,+18C=51E310.
//Preferred rows use+F4=4E1C40 for Trading/Inspector/Watchtower/Herbalist.
// savedDemand is the 40D250 player action: 4F1590 uses the existing
// category demand and 4F19A0 immediately assigns the new allocation.
// HYPOTHESIS(player-priority-eligibility): refresh the existing derived
// availability before applying the shared building eligibility adapter.
inline OriginalBuildingUpdateBlocker originalBuildingEmploymentStep(OriginalBuildingUpdateContext& c,bool savedDemand=false){
    if(!originalBuildingEmploymentCategoryPolicyValid(c))return OriginalBuildingUpdateBlocker::EmploymentCategoryPolicy;
    if(c.empireProduction){const auto blocker=originalBuildingUnavailableStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None)return blocker;}
    if(!c.buildings||!c.buildingInputs||!c.cityEmployment||!c.employmentModel||!c.buildingUnavailable||!c.buildingLinks||
        !c.unemploymentTrend||!c.shortageNoticeCountdown||!c.elapsedYears||!c.scenarioStartYears)return OriginalBuildingUpdateBlocker::Employment;
    auto& city=*c.cityEmployment;if(!savedDemand)for(auto& r:city.rows)r.demand=r.allocated=r.preferred=r.preferredAllocated=0;
    struct Candidate{size_t slot;int category,required;bool preferred;};std::vector<Candidate> candidates;
    for(auto& e:*c.buildingInputs){auto& i=e.second;const auto type=c.buildings->at(e.first).type;const auto cat=type==161&&c.disasters?std::optional<int>(-1):originalBuildingEmploymentCategory(type,c);
        if(!cat)return OriginalBuildingUpdateBlocker::Employment;i.employmentCategory=uint8_t(*cat);
        const auto unavailable=c.buildingUnavailable->find(e.first);const auto link=c.buildingLinks->find(e.first);
        if(unavailable==c.buildingUnavailable->end()||link==c.buildingLinks->end())return OriginalBuildingUpdateBlocker::Employment;
        const bool enabled=type==71?link->second.entertainmentRoad&&*link->second.entertainmentRoad:i.enabled!=0;
        const bool eligible=*cat>=0&&*cat!=9&&(i.alive==1||i.alive==3)&&!i.suppression&&type!=62&&!i.parent&&
            ((*cat!=0&&*cat!=1&&*cat!=7)||!unavailable->second)&&i.operational>0&&enabled;
        // Canal and marker +188 still report demand; both +18C entries
        // are 66C960 (ret 12), so neither staffing pass writes workers.
        const bool assignsWorkers=!originalBuildingMonument(type)&&type!=94;
        if(!eligible){if(assignsWorkers&&*cat!=9)i.workers=0;continue;}
        const auto model=c.employmentModel->find(type);if(model==c.employmentModel->end())return OriginalBuildingUpdateBlocker::Employment;
        const int required=i.laborDisabled?0:model->second;if(required<0)return OriginalBuildingUpdateBlocker::Employment;
        const bool preferred=originalBuildingTradingDepot(type)||type==124||type==127||type==207;auto& row=city.rows[unsigned(*cat)];
        if(!savedDemand){row.demand=originalBuildingAdd32(row.demand,required);if(preferred)row.preferred=originalBuildingAdd32(row.preferred,required);}
        if(assignsWorkers)candidates.push_back({e.first,*cat,required,preferred});}
    const int oldShortage=city.shortage;const auto allocated=originalBuildingCityEmploymentStep(city);if(!allocated)return OriginalBuildingUpdateBlocker::Employment;
    city=allocated->state;if(allocated->shortageNotification)c.notificationEffects.push_back(0x548210);
    if(allocated->unemploymentNotification)c.notificationEffects.push_back(0x548270);
    if(!savedDemand){*c.unemploymentTrend=std::min(100,city.unemploymentPercent>=originalBuildingAdd32(*c.unemploymentTrend,5)?
        originalBuildingAdd32(*c.unemploymentTrend,5):city.unemploymentPercent);
        if(!oldShortage&&city.shortage>0&&*c.elapsedYears>=*c.scenarioStartYears&&*c.shortageNoticeCountdown<1){*c.shortageNoticeCountdown=6;c.notificationEffects.push_back(0x542);}}
    std::array<int32_t,10> preferredLeft{},ordinaryLeft{};
    for(unsigned n=0;n<10;++n){const auto& r=city.rows[n];if(r.allocated<r.demand){preferredLeft[n]=r.preferredAllocated;ordinaryLeft[n]=r.allocated-r.preferredAllocated;}}
    for(const auto& candidate:candidates){auto& i=c.buildingInputs->at(candidate.slot);const auto& r=city.rows[unsigned(candidate.category)];
        const auto percent=originalBuildingRatio(candidate.preferred?r.preferredAllocated:r.allocated-r.preferredAllocated,
            candidate.preferred?r.preferred:r.demand-r.preferred);if(!percent)return OriginalBuildingUpdateBlocker::Employment;
        i.workers=originalBuildingSignedWord(uint16_t(std::min(candidate.required,originalBuildingPercent(candidate.required,*percent))));
        auto& left=candidate.preferred?preferredLeft[unsigned(candidate.category)]:ordinaryLeft[unsigned(candidate.category)];left=originalBuildingSub32(left,i.workers);}
    for(const auto& candidate:candidates){auto& i=c.buildingInputs->at(candidate.slot);if(i.workers>=candidate.required)continue;
        auto& left=candidate.preferred?preferredLeft[unsigned(candidate.category)]:ordinaryLeft[unsigned(candidate.category)];
        const int amount=std::min(candidate.required-int(i.workers),left);if(amount<0)return OriginalBuildingUpdateBlocker::Employment;
        i.workers=originalBuildingSignedWord(uint16_t(int(i.workers)+amount));left-=amount;}
    if(!savedDemand)++c.employmentCalls;return OriginalBuildingUpdateBlocker::None;
}
inline OriginalBuildingUpdateBlocker originalBuildingHouseCapacityStep(OriginalBuildingUpdateState& state,OriginalBuildingUpdateContext& c){
    if(!c.houses||!c.houseModelCapacity)return OriginalBuildingUpdateBlocker::HousingCapacity;
    uint32_t capacity=0,free=0;
    for(auto& entry:*c.houses){auto& h=entry.second;h.free=0;
        // 4AD405 reads the live registry object, including for older checkpoints
        // whose capacity snapshot still contains the pre-evolution type.
        if(c.buildings){const auto building=c.buildings->find(entry.first);if(building==c.buildings->end())return OriginalBuildingUpdateBlocker::HousingCapacity;h.type=building->second.type;}
        if(c.buildingInputs){const auto found=c.buildingInputs->find(entry.first);if(found==c.buildingInputs->end()||!found->second.house)return OriginalBuildingUpdateBlocker::HousingCapacity;
            const auto& i=found->second;h.model=i.model;h.residents=i.residents;h.distance=i.distance;h.laborDisabled=i.house->at(55);}
        if(h.distance<=0)continue;
        const int model=h.model+(h.type==11?1:0);
        const auto found=c.houseModelCapacity->find(model);if(found==c.houseModelCapacity->end())return OriginalBuildingUpdateBlocker::HousingCapacity;
        const int allowed=h.laborDisabled?h.residents:found->second;
        capacity+=uint32_t(allowed);free+=uint32_t(allowed)-uint32_t(int32_t(h.residents));
        h.free=int16_t(uint16_t(uint32_t(allowed)-uint32_t(int32_t(h.residents))));if(h.peak<h.residents)h.peak=h.residents;
    }
    if(c.buildingInputs)for(const auto& entry:*c.houses){const auto found=c.buildingInputs->find(entry.first);
        if(found==c.buildingInputs->end())return OriginalBuildingUpdateBlocker::HousingCapacity;found->second.free=entry.second.free;}
    c.cityHouseCapacity=capacity;c.cityHouseFree=free;
    const auto own=c.houses->find(state.building.slot);if(own!=c.houses->end())state.houseCapacity=own->second;
    return OriginalBuildingUpdateBlocker::None;
}
//Population7 scalar requests594143..594FBB,Scenario6 request52D366.
//This restores named inputs only;unserialized notification history remains absent.
inline bool originalBuildingSavedCityContext(const std::vector<uint8_t>& data,size_t side,OriginalBuildingUpdateContext& c){
    if(side<12287||side>data.size()||data.size()-side<1500)return false;const size_t p=side-12287;
    if(detail::u16(data.data()+p)!=7||detail::u16(data.data()+side-28)!=6)return false;
    const auto value=[&](size_t wire){return originalBuildingI32(detail::u32(data.data()+p+wire));};
    c.cityEmployment=originalBuildingSavedCityEmployment(data,side);if(!c.cityEmployment)return false;
    c.populationTotal=value(38);c.populationPeak=value(11271);c.treasury=value(14);
    c.serviceCombinedRating=value(11010);
    c.elapsedYears=originalBuildingI32(detail::u32(data.data()+side-180)); //5312A1 D623FC
    c.scenarioStartYears=detail::i16(data.data()+side-28+2); //52D201 C5CAE0
    c.engineRegion=detail::i16(data.data()+side-28+632); //52D301 C5CD58
    c.scenarioFoodOverride=originalBuildingI32(detail::u32(data.data()+side-28+704));
    c.academyPaperEnabled=detail::i16(data.data()+side-28+905); // 52D516 bulk runtime+37C, offset14.
    c.scenarioPartnerConflict=data[side-28+1460];
    c.scenarioMonths=originalBuildingI32(detail::u32(data.data()+side-28+1449)); //52D5B4
    c.scenarioMonthCounter=detail::i16(data.data()+side-28+12); //52D242
    c.unavailableResources.emplace();for(unsigned n=0;n<36;++n)c.unavailableResources->at(n)=detail::i16(data.data()+p+9904+2*n);
    c.warehouseFoodFlags.emplace();c.warehouseResourceFlags.emplace();
    std::copy_n(data.begin()+p+9984,10,c.warehouseFoodFlags->begin());
    std::copy_n(data.begin()+p+9994,36,c.warehouseResourceFlags->begin());
    OriginalBuildingUpdateContext::Accounting a;a.taxRate=value(10);a.taxReceived=value(10458);a.taxOther=value(10462);
    a.goodsWithdrawalSlot=detail::i16(data.data()+p+9856); // 5943CF, 48 serialized bytes before 5944BF.
    a.diplomaticFeeRaised=data[p+11279]; // 594C88 restores Population+2C24.
    a.wages=value(10414);a.wagesPaid=value(10426);a.treasuryStart=value(10570);a.festivalCount=value(11177);
    a.incomeReceived=value(10546);a.expensesPaid=value(10554);a.tributeIncomeComponent=value(12027);
    a.buckets.emplace();auto& buckets=*a.buckets;
    buckets.tribute=value(12027);buckets.otherIncome11440=value(11440);buckets.otherIncome11061=value(11061);buckets.exports=value(10498);
    buckets.expense11400=value(11400);buckets.expense11161=value(11161);buckets.expense10534=value(10534);buckets.expense10514=value(10514);buckets.imports=value(10506);
    buckets.priorTax=value(10478);buckets.priorWages=value(10434);buckets.priorExports=value(10502);buckets.priorImports=value(10510);buckets.priorExpense10514=value(10518);
    buckets.priorExpense11400=value(11396);buckets.priorExpense11161=value(11165);buckets.priorExpense10534=value(10530);
    buckets.priorIncome11440=value(11436);buckets.priorIncome11061=value(11057);buckets.priorTribute=value(12031);
    buckets.taxScratchA=value(10466);buckets.taxScratchB=value(10470);buckets.misc11125=value(11125);buckets.priorMisc11121=value(11121);
    buckets.reset11109=value(11109);buckets.reset11113=value(11113);buckets.reset11133=value(11133);buckets.reset11137=value(11137);buckets.reset10526=value(10526);
    for(int32_t amount:{buckets.tribute,buckets.otherIncome11440,buckets.otherIncome11061,buckets.exports})a.incomeOther=originalBuildingAdd32(a.incomeOther,amount);
    //591B50 copies1312220(wire10426) to1312224 before4F1A90 consumes it.
    for(int32_t amount:{buckets.expense11400,buckets.expense11161,buckets.expense10534,buckets.expense10514,buckets.imports})a.expensesOther=originalBuildingAdd32(a.expensesOther,amount);
    c.unemploymentTrend=value(10406);
    for(unsigned n=0;n<36;++n){c.dispatchedProduction[n]=value(10722+4*n);c.previousYearProduction[n]=value(10578+4*n);} //59487B,594868
    OriginalBuildingUpdateContext::Statistics stats;stats.primaryBuilding=value(6);stats.alternateBuilding=value(9900);
    stats.emptyCycles=value(11049);stats.currentFaction=value(11065);stats.primaryPresent=detail::i16(data.data()+p+11101);stats.capacity=value(11821);
    for(unsigned n=0;n<4;++n){stats.demand[n]=value(11789+4*n);stats.groups[n]=value(11841+4*n);}c.statistics=stats;
    c.accounting=a;OriginalBuildingUpdateContext::Labor l;l.sentiment=value(18);l.health=value(26);l.incoming=value(9754);l.outgoing=value(9758);
    l.sentimentReached350=data[p+11266];l.previousSentiment=value(11173);
    l.monthlyFoodConsumed=value(11193);
    l.debtMonths=value(11444);l.monthlyTimerActive=value(11149);l.monthlyTimerRemaining=value(11153);
    l.sentimentTaxable=value(10454);l.sentimentShortages=value(11448);l.sentimentReason=value(11177);l.sentimentEventAdjustment=value(11157);
    l.outRemainder=value(9762);l.inRemainder=value(9766);l.averagePopulation=value(9778);l.populationSum=value(9782);l.sampleCount=value(9790);
    l.statisticsPending=value(9794);l.growthCursor=value(9798);l.deathCursor=detail::i16(data.data()+p+9802);l.lastPopulationDelta=value(9774);l.excessDepartureTotal=value(9770);
    l.arrivals=value(9806);l.departures=value(9810);
    l.unplaced=value(9814);l.migration=value(9818);l.outDelay=value(9826);l.inDelay=value(9830);l.yearArrivals=value(9834);
    l.wageBand=originalCityWageBand(a.wages);
    const auto difficulty=originalFigureSavedDifficulty(data,side);if(!difficulty)return false;l.difficulty=int32_t(*difficulty);
    //1192B04..B0D ARE saved by53153A at T+1363680; caller restores
    //them with the terrain anchor (not from Population7).
    //1312564 is rebuilt from live hostile figures;formation labor12112..12124
    //uses the explicitly serialized four dwords (59500B).
    for(unsigned n=0;n<4;++n)l.formationLabor[n]=value(12083+4*n);
    c.labor=l;c.cityCountA=l.debtMonths;c.cityCountB=l.sentimentShortages;c.roadEndpoints=originalBuildingSavedRoadEndpoints(data,side);
    c.cycleTail.emplace();c.cycleTail->populationHistory.emplace();auto& history=*c.cycleTail->populationHistory;
    for(size_t n=0;n<history.values.size();++n)history.values[n]=value(58+4*n);
    history.cursor=value(9658);history.count=value(9662);
    c.cycleTail->healthTarget=value(22);c.cycleTail->smoothedHealth=value(26);
    c.cycleTail->healthHighPopulation=value(42);c.cycleTail->healthHerbalistPopulation=value(46);
    c.cycleTail->healthScratch11392=value(11392);c.cycleTail->healthScratch12067=value(12067);
    c.cycleTail->productionHistory={value(11408),value(11412),value(11420),value(11424)};
    c.cycleTail->monthlyProduction={value(11416),value(11428)};
    c.cycleTail->previousMonthArrivals=value(11404);
    for(size_t n=0;n<6;++n)c.cycleTail->monthlyStatistics[n]=value(12035+4*n);
    for(size_t n=0;n<3;++n)c.cycleTail->monthlyStatistics[6+n]=value(12071+4*n);
    c.cycleTail->foodForecast={value(10538),value(10542)};c.cycleTail->currentHealthRating=value(12099);return true; //59501B,+2F60
}
inline bool originalBuildingSavedNoticeCountdown(const std::vector<uint8_t>& data,size_t terrain,OriginalBuildingUpdateContext& c){
    //531556 restores80 bytes1192A64;shortage notice1192A84 is+32.
    constexpr size_t offset=original_save19::fireBlocks80+80+32;
    if(terrain>data.size()||offset+4>data.size()-terrain)return false;
    c.shortageNoticeCountdown=originalBuildingI32(detail::u32(data.data()+terrain+offset));return true;
}
inline OriginalBuildingUpdateBlocker originalBuildingLaborCountdown(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings)return OriginalBuildingUpdateBlocker::HousingEvolution;
    c.laborCountdownHouses=0;
    for(auto& entry:*c.buildingInputs){auto& i=entry.second;const auto f=c.buildings->find(entry.first);
        if(f==c.buildings->end())return OriginalBuildingUpdateBlocker::InvalidState;
        if(f->second.type<2||f->second.type>17||(i.alive!=1&&i.alive!=3))continue;
        if(!i.house)return OriginalBuildingUpdateBlocker::InvalidState;auto& disabled=i.house->at(55);
        if(disabled&&i.laborCountdown>0){if(!i.residents){disabled=0;i.laborCountdown=0;}else{++c.laborCountdownHouses;if(!--i.laborCountdown)disabled=0;}}}
    return OriginalBuildingUpdateBlocker::None;
}
//54C6F0 modes0/1:the measured source6 animal groups have+69=3,
//which gates54D450/54C970;54EF10 walks only the first19 groups.
//4EA8E0 increments an underfilled animal group's timer before allocation27.
inline constexpr int8_t originalAnimalFormationOffsets[16][2]={{-2,1},{-2,0},{-1,1},{-1,2},{-1,-1},{-2,2},{-1,2},{-2,1},{-2,1},{-2,0},{-1,1},{-1,2},{-1,-1},{-2,2},{-1,2},{-2,1}};
inline OriginalBuildingUpdateBlocker originalBuildingFormationPhase(OriginalBuildingUpdateContext& c,bool gather,bool animalSpawnMissHypothesis=false){
    if(!c.formations||!c.figures||!c.figureModels||!c.figureStationary)return OriginalBuildingUpdateBlocker::CityPhase;
    // 54C8D0 decays the +A8 attack cooldown for action-six troops.
    for(auto& f:*c.figures)if(f.alive==1&&f.type>=63&&f.type<=66){
        if(c.monthlyRolloverHypotheses!=true)return OriginalBuildingUpdateBlocker::CityPhase;
        if(!gather&&f.action==6&&f.damage)--f.damage;
    }
    if(gather){auto next=originalBuildingFormationStep(*c.formations,*c.figures,*c.figureModels,*c.figureStationary,c.monthlyRolloverHypotheses==true);
        if(!next)return OriginalBuildingUpdateBlocker::CityPhase;c.formations=next->formations;c.formationResult=*next;c.figureOrdinals=next->figureOrdinals;++c.formationCalls;}
    for(size_t n=1;n<100;++n){auto& g=c.formations->at(n);if(g.alive!=1)continue;
        if(!originalFigureWildlifeType(g.kind))continue;
        if(n<23||g.special||g.lifecycleOwner||g.skipLifecycle<1||g.skipLifecycle>3||!c.engineRegion||*c.engineRegion>2)
            return OriginalBuildingUpdateBlocker::CityPhase;
        // 4EA94D and 4EA955 select the first and second regional row.
        g.kind=int16_t(g.skipLifecycle==3?77-*c.engineRegion:69+2*(*c.engineRegion)+g.skipLifecycle-1);
        g.limit=uint8_t(originalFigureWildlifeGroupLimit(g.kind));
        if(g.count<g.limit){++g.spawnTimer;if(g.spawnTimer>26){
            // HYPOTHESIS(animal-spawn-missed-candidates): without a saved center,
            // assume all locations are unusable. 4EA986 resets the timer and 4EA98A
            // consumes one engine random value before the search. A successful
            // birth would additionally allocate and initialize a figure.
            if(!c.figureServices||!c.figureServices->randomHistory||c.figureServices->randomHistory->cursor>=100)return OriginalBuildingUpdateBlocker::CityPhase;
            if(!g.animalCenter){if(!animalSpawnMissHypothesis)return OriginalBuildingUpdateBlocker::CityPhase;
                g.spawnTimer=0;originalFigureRandomNext(*c.figureServices);continue;}
            if(!c.terrain||!c.terrainOwners||!c.cropBase||c.terrain->size()!=51984||c.terrainOwners->size()!=51984)return OriginalBuildingUpdateBlocker::CityPhase;
            g.spawnTimer=0;const unsigned start=originalFigureRandomNext(*c.figureServices)&15;
            for(unsigned attempt=0;attempt<16;++attempt){const auto& d=originalAnimalFormationOffsets[(start+attempt)&15];const int x=(*g.animalCenter)[0]+d[0],y=(*g.animalCenter)[1]+d[1];
                const int64_t cell=int64_t(*c.cropBase)+x+228LL*y;if(cell<0||cell>=51984)return OriginalBuildingUpdateBlocker::CityPhase;
                // 59C780 region animal metadata mask is zero in all three regions.
                if(c.terrainOwners->at(size_t(cell))||(c.terrain->at(size_t(cell))&0x103ed02e))continue;
                const auto slot=originalBuildingAllocateService(c,uint8_t(g.kind),0,int16_t(x),int16_t(y),0);
                if(!slot)return OriginalBuildingUpdateBlocker::CityPhase;
                if(*slot){auto& f=c.figures->at(*slot);f.action=19;f.formation=int16_t(n);f.counter=10;f.home=1800;}
                break;}}}}
    return OriginalBuildingUpdateBlocker::None;
}
inline std::optional<size_t> originalBuildingAllocateMigrant(OriginalBuildingUpdateContext& c,uint8_t type,int16_t x,int16_t y){
    if(!c.figures||c.figures->size()!=2000||!c.figureServices||!c.figureServices->allocationSerial||!c.cropBase||
        !c.terrain||c.terrain->size()!=51984||!c.figureCellHeads||c.figureCellHeads->size()!=51984||!c.figureStationary||
        !c.scenarioFigurePlacementCheck||*c.scenarioFigurePlacementCheck)return std::nullopt;
    size_t slot=0;for(unsigned attempt=0;attempt<6&&!c.freeFigureSlots.empty();++attempt){const auto candidate=c.freeFigureSlots.front();c.freeFigureSlots.erase(c.freeFigureSlots.begin());
        //4E1472 pops once more before checking the fifth failed attempt.
        if(attempt==5)break;if(candidate&&candidate<2000&&!c.figures->at(candidate).alive){slot=candidate;break;}}
    if(!slot)return size_t(0);if(!c.figureSpeechCounters||!c.figureSpeechCounts||type<11||type>13)return std::nullopt;
    const unsigned speech=type==13?254:265;const auto divisor=c.figureSpeechCounts->at(speech);
    if(!divisor||divisor>INT32_MAX)return std::nullopt;
    const int64_t cell=int64_t(*c.cropBase)+x+228LL*y;if(cell<0||cell>=51984)return std::nullopt;
    auto& services=*c.figureServices;
    if(services.randomHistory){auto& h=*services.randomHistory;if(h.cursor>=100)return std::nullopt;h.ring[h.cursor]=h.previous7;h.cursor=(h.cursor+1)%100;}
    for(unsigned k=0;k<31;++k){const auto next=[](uint32_t v){return(v>>1)|((((v>>4)^v)&1u)<<30);};services.randomFirst=next(services.randomFirst);services.randomSecond=next(services.randomSecond);}
    if(services.randomHistory)services.randomHistory->previous7=services.randomFirst&127;
    OriginalFigure f;f.slot=slot;f.type=type;f.alive=1;f.progress=20;f.direction=0;f.previousDirection=0;
    f.x=f.priorX=f.homeX=f.destinationX=x;f.y=f.priorY=f.homeY=f.destinationY=y;f.cell=uint32_t(cell);
    f.subX=int16_t(uint16_t(uint32_t(uint16_t(x))*20));f.subY=int16_t(uint16_t(uint32_t(uint16_t(y))*20));
    f.allocationSerial=uint16_t((*services.allocationSerial)++);c.allocationEvents.push_back({slot,f.allocationSerial});f.allocationPhase=f.allocationPhaseCopy=uint8_t(services.randomFirst&3);
    //4EA3B0 and4C92D0 leave constructor speed+61 at0.
    auto& speechCounter=c.figureSpeechCounters->at(speech);c.figureSpeechChoices[slot]=originalBuildingSignedWord(uint16_t(speechCounter%int32_t(divisor)));
    speechCounter=originalBuildingAdd32(speechCounter,1);
    if(!originalBuildingAppendFigureToCell(c,uint32_t(cell),uint16_t(slot)))return std::nullopt;
    //4E1420 itself never calls4EA120;unlike Hunter projectile creation,
    //4ADE10/4ADED0/4AE150 do not make that separate sound/CRT call.
    c.figures->at(slot)=f;c.figureStationary->operator[](slot)=0;c.allocatedFigures.push_back(slot);
    c.highestFigureSlot=std::max(c.highestFigureSlot,slot);c.highestEverFigureSlot=std::max(c.highestEverFigureSlot,slot);return slot;
}
//4ADE10 does not change residents;the newcomer owns the reciprocal link.
inline bool originalBuildingImmigrant(OriginalBuildingUpdateContext& c,size_t house,int count){
    if(!c.buildingInputs||!c.buildings||!c.labor||!c.roadEndpoints)return false;auto& i=c.buildingInputs->at(house);
    const auto slot=originalBuildingAllocateMigrant(c,11,c.roadEndpoints->at(0),c.roadEndpoints->at(1));if(!slot)return false;if(!*slot)return true;
    auto& f=c.figures->at(*slot);f.action=6;f.home=int16_t(house);i.migrant=int16_t(*slot);
    f.counter=int16_t(uint16_t(uint32_t(i.random&127)+uint32_t(c.labor->spacing)));f.employmentAmount=uint8_t(count);f.subtype=i.random&1;
    f.water=uint8_t((c.terrain->at(f.cell)>>6)&1);c.labor->spacing=originalBuildingAdd32(c.labor->spacing,50);return true;
}
inline bool originalBuildingEmigrant(OriginalBuildingUpdateContext& c,size_t house,int count){
    if(!c.buildingInputs||!c.buildings||!c.populationTotal||!c.populationPeak||!c.labor)return false;auto& i=c.buildingInputs->at(house);
    auto& b=c.buildings->at(house);
    c.labor->lastPopulationDelta=originalBuildingSub32(0,count); //4ADED0->591900 stores signed arrival before5919A0.
    *c.populationTotal=std::max(0,originalBuildingSub32(*c.populationTotal,count));
    *c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);
    i.residents=int16_t(std::max(0,int(i.residents)-count));
    // 4ADF10 -> 516EB0 admits types 2..10. 519060 redraws the same
    // footprint as a vacant shelter before allocating the departing family.
    if(!i.residents&&b.type>=2&&b.type<=10){
        b.type=3;i.model=0;
        if(b.imageInputs)b.imageInputs->word20=0;
        c.buildingRedraws.insert(house);
    }
    const auto slot=originalBuildingAllocateMigrant(c,12,int16_t(b.x),int16_t(b.y));if(!slot)return false;
    if(*slot){auto& f=c.figures->at(*slot);f.action=6;f.counter=0;f.employmentAmount=uint8_t(count);}return true;
}
//4ADA10's three ordered admission scans;attempted people are accounted
//even if4EA050 returns0. Existing live type11 links suppress duplicates.
inline bool originalBuildingImmigration(OriginalBuildingUpdateContext& c,int requested){
    if(!c.buildingInputs||!c.buildings||!c.figures||!c.labor)return false;int left=requested;
    const auto registered=[&](size_t slot,const OriginalBuildingUpdateInputs& h){
        return h.alive==1||h.alive==3||(c.houses&&c.houses->count(slot));};
    for(auto& e:*c.buildingInputs)if(e.second.house&&registered(e.first,e.second)&&e.second.migrant){auto& id=e.second.migrant;
        if(id<0||id>=2000)return false;if(c.figures->at(size_t(id)).alive!=1)id=0;}
    for(unsigned pass=0;pass<3&&left>0;++pass)for(auto& e:*c.buildingInputs){auto& h=e.second;if(!h.house||!registered(e.first,h)||left<=0||h.distance<=0)continue;
        if(pass==0){if(h.residents||!h.free)continue;if(h.migrant){const auto& f=c.figures->at(size_t(h.migrant));if(f.type==11&&f.alive)continue;h.migrant=0;}}
        else if(h.migrant||(pass==1?h.free<=11:h.free<=0))continue;
        // 4ADA10 scans 5177B0 without checking alive; the original retained
        // house1 with alive4 at update821.
        // HYPOTHESIS(immigration-inactive-registered-house): the represented
        // registry remains accurate for other removals. Strict callers refuse.
        if(h.alive!=1&&h.alive!=3&&c.inactiveHouseRegistryHypothesis!=true)return false;
        const int amount=std::min(left,pass<2?6:int(h.free));if(!originalBuildingImmigrant(c,e.first,amount))return false;left-=amount;}
    auto& l=*c.labor;l.arrivals=originalBuildingAdd32(l.arrivals,requested-left);l.yearArrivals=originalBuildingAdd32(l.yearArrivals,l.arrivals);
    if(left&&left==requested)l.unplaced=originalBuildingAdd32(l.unplaced,left);return true;
}
inline bool originalBuildingEmigration(OriginalBuildingUpdateContext& c,int requested){
    if(!c.buildingInputs||!c.labor)return false;int left=requested;
    for(int model=0;model<14&&left>0;++model)for(auto& e:*c.buildingInputs){auto& h=e.second;
        if(!h.house||(h.alive!=1&&h.alive!=3)||h.residents<=0||h.model!=model||left<=0)continue;const int amount=std::min({left,6,int(h.residents)});
        if(!originalBuildingEmigrant(c,e.first,amount))return false;left-=amount;}
    c.labor->departures=originalBuildingAdd32(c.labor->departures,requested-left);return true;
}
//4AE1A0 only writes residents when free<0;4AE150 allocates type13,
//and subtracts population only after successful allocation.
inline OriginalBuildingUpdateBlocker originalBuildingExcessResidents(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs||!c.buildings||!c.populationTotal||!c.populationPeak||!c.labor)return OriginalBuildingUpdateBlocker::CityLabor;
    for(auto& e:*c.buildingInputs){auto& i=e.second;if(!i.house||(i.alive!=1&&i.alive!=3)||i.free>=0)continue;const auto& b=c.buildings->at(e.first);
        const auto slot=originalBuildingAllocateMigrant(c,13,int16_t(b.x),int16_t(b.y));if(!slot)return OriginalBuildingUpdateBlocker::CityLabor;
        if(*slot){auto& f=c.figures->at(*slot);f.action=6;f.counter=0;f.employmentAmount=uint8_t(-int(i.free));
            c.labor->excessDepartureTotal=originalBuildingSub32(c.labor->excessDepartureTotal,int(i.free)); //4AE150->591950.
            *c.populationTotal=std::max(0,originalBuildingAdd32(*c.populationTotal,i.free));*c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);}
        i.residents=originalBuildingSignedWord(uint16_t(-int(i.free)<i.residents?int(i.residents)+i.free:1));}
    return OriginalBuildingUpdateBlocker::None;
}
//Common5 mirrors shared with originalFigureBuildingLinks. Publish after every
//successful building phase so later food/storage/allocator consumers see writes.
inline bool originalBuildingSynchronizePool(OriginalBuildingUpdateContext& c){
    if(!c.buildingInputs)return true;
    for(const auto& e:*c.buildingInputs){const auto& i=e.second;
        if(c.buildingLinks){const auto found=c.buildingLinks->find(e.first);if(found==c.buildingLinks->end())return false;auto& b=found->second;
            b.alive=i.alive;b.residents=i.residents;b.freeSlots=i.free;b.houseModel=i.model;b.worker=i.migrant;
            b.workers=i.workers;b.roadAccess=i.available;b.roadDistance=i.distance;b.roadX=i.roadX;b.roadY=i.roadY;b.roamDirection=i.direction;
            b.primaryFigure=i.primaryFigure;b.stallSupplier=i.word30;
             b.fireRisk=i.fireRisk;b.damageRisk=i.damageRisk;
             if(c.industryCarts&&*c.industryCarts)b.industryInput=i.stock;
            if(i.cropWorkers)b.suppliers=i.cropWorkers->at(1);
            if(c.buildings){const auto source=c.buildings->find(e.first);if(source==c.buildings->end())return false;
                b.type=source->second.type;b.x=int16_t(source->second.x);b.y=int16_t(source->second.y);
                if(b.type==38)b.outputResource=i.output;
                if(source->second.imageInputs)b.cell=source->second.imageInputs->gridIndex;}
            b.suppress=i.suppression;b.storageLaborDisabled=i.laborDisabled;b.category=i.employmentCategory;
            // Entertainment +78/+80 (48B950/48B960) read/write the same
            // Industrial data+69 byte retained in the building payload.
            if(b.type==71&&i.hookIndustry)b.entertainmentRoad=i.hookIndustry->at(0x69-4);
            if(i.house){b.taxService=std::array<uint8_t,2>{i.byte52,i.house->at(54)};b.laborDisabled=i.house->at(55);b.religion=std::array<uint8_t,4>{i.house->at(9),i.house->at(10),i.house->at(11),i.house->at(12)};
                b.entertainment=std::array<uint8_t,3>{i.house->at(38),i.house->at(39),i.house->at(41)};b.herbalist=i.house->at(40);b.acupuncture=i.house->at(37);
                b.waterService=std::array<uint8_t,2>{i.house->at(45),i.house->at(47)};}}
        if(c.productionInputs){const auto found=c.productionInputs->find(e.first);if(found!=c.productionInputs->end()){found->second.workers=i.workers;found->second.operational=i.operational;}}
    }
    if(c.figureServices&&c.figureServices->population&&c.populationTotal&&c.populationPeak){c.figureServices->population->total=*c.populationTotal;c.figureServices->population->peak=*c.populationPeak;}
    return true;
}
// 590E00 -> 4AE120 -> 517E90, ordinary housing (second argument zero).
// HYPOTHESIS(annual-death-house-order): the live registry is reconstructed
// in slot order. Compare its indices and the saved death cursor after reuse.
inline bool originalBuildingAnnualPopulationLoss(OriginalBuildingUpdateContext& c){
    auto& labor=*c.labor;
    const int rate=labor.health>30?1:labor.health>20?2:labor.health>10?3:5;
    const int requested=originalBuildingPercent(*c.populationTotal,rate);
    if(requested<=0)return true;
    if(!c.houses||!c.houseModelCapacity)return false;
    std::vector<size_t> registry;
    for(const auto& entry:*c.houses)registry.push_back(entry.first);
    if(registry.empty())return true;
    if(registry.size()==1)return false; // 517EFA wraps to index one.
    size_t cursor=size_t(std::clamp(int(labor.deathCursor),0,int(registry.size())-1));
    int removed=0;
    size_t skipped=0;
    while(removed<requested&&skipped<registry.size()){
        if(++cursor==registry.size())cursor=1;
        const auto slot=registry[cursor];
        const auto record=c.buildings->find(slot);
        const auto inputs=c.buildingInputs->find(slot);
        if(record==c.buildings->end()||inputs==c.buildingInputs->end())return false;
        auto& house=inputs->second;
        ++skipped;
        if((house.alive!=1&&house.alive!=3)||!house.houseInUse||house.residents<=0||
           record->second.type<2||record->second.type>10)continue;
        const auto model=c.houseModelCapacity->find(house.model);
        if(model==c.houseModelCapacity->end())return false;
        labor.deathCursor=int16_t(cursor);
        --house.residents;
        house.free=originalBuildingSignedWord(uint16_t(model->second-house.residents));
        ++removed;
        skipped=0;
    }
    *c.populationTotal=std::max(0,originalBuildingSub32(*c.populationTotal,removed));
    return true;
}
inline OriginalBuildingUpdateBlocker originalBuildingCityLaborStep(OriginalBuildingUpdateContext& c){
    if(!c.labor||!c.populationTotal||!c.buildingInputs||!c.buildings||!c.figures||!c.cityEmployment||!c.formations||!c.figureModels||!c.figureStationary||!c.labor->populationNotices)
        return OriginalBuildingUpdateBlocker::CityLabor;
    auto& l=*c.labor;const int old=l.migration;l.spacing=std::max(0,originalBuildingSub32(l.spacing,51));
    l.migration=l.sentiment>=71?100:l.sentiment>=61?75:l.sentiment>=50?50:l.sentiment>=36?0:l.sentiment>=26?-8:l.sentiment>=16?-17:-25;
    l.incoming=l.outgoing=0;
    //5917E0 early returns bypass the migration-change notification.
    bool notify=true;l.hostileCount=0;for(const auto& f:*c.figures)if(f.alive==1&&((f.type>=58&&f.type<=62)||f.type==78))++l.hostileCount;
    if(*c.populationTotal>199999){l.migration=0;notify=false;}
    else if(l.migration>0&&l.hostileCount>=4){l.migration=0;notify=false;}
    else {if(l.migration>0){if(l.inDelay){--l.inDelay;notify=false;}else{l.incoming=(12*l.migration+99)/100;l.outDelay=2;}}
        else if(l.migration<0){if(l.outDelay){--l.outDelay;notify=false;}else if(*c.populationTotal<101)notify=false;
            else{l.outgoing=(-12*l.migration+99)/100;l.inDelay=2;}}}
    if(notify&&old!=l.migration)c.notificationEffects.push_back(0x548340);
    l.arrivals=l.departures=l.unplaced=0;
    if(l.incoming>0){int incoming=l.incoming;if(incoming<6){l.inRemainder=originalBuildingAdd32(l.inRemainder,incoming);incoming=l.inRemainder>5?l.inRemainder:0;if(incoming)l.inRemainder=0;}
        if(incoming&&!originalBuildingImmigration(c,incoming))return OriginalBuildingUpdateBlocker::CityLabor;}
    if(l.outgoing>0){int outgoing=l.outgoing;if(outgoing<6){l.outRemainder=originalBuildingAdd32(l.outRemainder,outgoing);outgoing=l.outRemainder>5?l.outRemainder:0;if(outgoing)l.outRemainder=0;}
        if(outgoing&&!originalBuildingEmigration(c,outgoing))return OriginalBuildingUpdateBlocker::CityLabor;}
    l.incoming=l.outgoing=0;
    if(l.statisticsPending){
        //590E00 positive band->4ADFB0: the ordered housing registry starts
        //with a real house at index 0; 4AE00B increments and wraps to 1.
        if(l.health>=51){if(!c.houseModelCapacity)return OriginalBuildingUpdateBlocker::CityLabor;
            const int rate=l.health>=91?6:l.health>=81?4:l.health>=71?3:l.health>=61?2:1;
            int left=originalBuildingPercent(*c.populationTotal,rate),added=0;
            std::vector<size_t> pool;for(const auto& e:*c.buildingInputs)if(e.second.house)pool.push_back(e.first);
            if(!pool.empty()){if(l.growthCursor<0)l.growthCursor=0;if(size_t(l.growthCursor)>=pool.size())l.growthCursor=int32_t(pool.size()-1);}
            size_t position=size_t(l.growthCursor);
            for(size_t k=0;k<pool.size()&&left;++k){if(++position>=pool.size())position=1;if(position>=pool.size())return OriginalBuildingUpdateBlocker::CityLabor;
                auto& h=c.buildingInputs->at(pool[position]);const auto& b=c.buildings->at(pool[position]);
                if((h.alive!=1&&h.alive!=3)||h.distance<=0||h.residents<=0||b.type>10)continue;
                const auto model=c.houseModelCapacity->find(h.model);if(model==c.houseModelCapacity->end())return OriginalBuildingUpdateBlocker::CityLabor;
                const int amount=std::min(left,model->second-int(h.residents));if(amount<0)return OriginalBuildingUpdateBlocker::CityLabor;
                l.growthCursor=int32_t(position);h.residents=originalBuildingSignedWord(uint16_t(int(h.residents)+amount));
                h.free=originalBuildingSignedWord(uint16_t(model->second-int(h.residents)));left-=amount;added+=amount;}
            *c.populationTotal=std::max(0,originalBuildingAdd32(*c.populationTotal,added));
        }else if(l.health>0&&l.health<=40&&!originalBuildingAnnualPopulationLoss(c))return OriginalBuildingUpdateBlocker::CityLabor;
        l.populationSum=originalBuildingAdd32(l.populationSum,*c.populationTotal);l.sampleCount=originalBuildingAdd32(l.sampleCount,1);
        if(!l.sampleCount||(l.populationSum==INT32_MIN&&l.sampleCount==-1))return OriginalBuildingUpdateBlocker::CityLabor;
        l.statisticsPending=0;l.averagePopulation=l.populationSum/l.sampleCount;
        if(!c.populationPeak)return OriginalBuildingUpdateBlocker::CityLabor;*c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);}
    const auto laborPercent=originalBuildingLaborPercent(l.difficulty,l.wageBand,l.health);
    if(!laborPercent)return OriginalBuildingUpdateBlocker::CityLabor;int32_t residents=0;
    for(const auto& e:*c.buildingInputs)if(e.second.house&&e.second.residents>0&&c.buildings->at(e.first).type<=10)residents=originalBuildingAdd32(residents,e.second.residents);
    c.cityEmployment->available=originalBuildingPercent(residents,*laborPercent);
    const auto formation=originalBuildingFormationStep(*c.formations,*c.figures,*c.figureModels,*c.figureStationary,c.monthlyRolloverHypotheses==true);if(!formation)return OriginalBuildingUpdateBlocker::CityLabor;
    c.formations=formation->formations;c.formationResult=*formation;c.figureOrdinals=formation->figureOrdinals;++c.formationCalls;
    for(unsigned n=0;n<4;++n)c.cityEmployment->available=originalBuildingSub32(c.cityEmployment->available,
        originalBuildingI32(uint32_t(n==2?2:n==3?4:1)*uint32_t(l.formationLabor[n])));
    // HYPOTHESIS(defense-labor-reservations): type 130/131 already have their
    // labor reservation in the formation counters until the garrison is staffed.
    c.cityEmployment->available=std::max(0,c.cityEmployment->available);
    constexpr int thresholds[]={100,500,1000,2000,3000,5000,10000,15000,20000,25000};
    for(unsigned n=0;n<10;++n)if(*c.populationTotal>=thresholds[n]&&!l.populationNotices->at(n)){l.populationNotices->at(n)=true;c.notificationEffects.push_back(0x40e +6*n);}
    return OriginalBuildingUpdateBlocker::None;
}
//0x5944BF reads72 bytes at Population7+26B4. The serialized population
// immediately precedes date8+block144+Scenario6 (531293..5312CB).
inline std::optional<int16_t> originalBuildingSavedUnavailable(const std::vector<uint8_t>& data,size_t side,uint8_t output){
    size_t bytes=2;for(const auto& f:emperor::file_io::research::later7_requests)bytes+=f.bytes;
    if(output>=36||side>data.size()||side<28+152+bytes)return std::nullopt;
    const size_t population=side-28-152-bytes;
    if(detail::u16(data.data()+population)!=7||detail::u16(data.data()+side-28)!=6)return std::nullopt;
    return detail::i16(data.data()+population+9904+2*output);
}
//5311DC's ten goal lists precede Flood1(4EDDA0), then Festival4
//48ED30. +50/+54/+58 become wire66/67/71.5F1440 calls48E0F0,
//not date-qualified48ED00;608620 reads+50,48E680 deity2 accepts35/43.
inline std::optional<bool> originalBuildingSavedProductionBoost(const std::vector<uint8_t>& data,uint16_t type,size_t* end=nullptr){
    if(type==33)return false; //48E680 has no Hunter entry in any deity row.
    if((type!=35&&type!=36&&type!=38&&type!=43&&type!=44&&type!=47)||data.size()<3355||data.size()>8u*1024u*1024u)return std::nullopt;
    size_t at=3355;std::vector<std::string> cache(1);
    const auto take=[&](size_t n){if(at>data.size()||n>data.size()-at)return false;at+=n;return true;};
    const auto version=[&](unsigned v){return take(2)&&detail::u16(data.data()+at-2)==v;};
    for(unsigned member=0;member<10;++member){if(!version(1)||!take(4))return std::nullopt;const auto count=detail::u32(data.data()+at-4);
        if(count>128)return std::nullopt;
        for(unsigned n=0;n<count;++n){if(!take(2))return std::nullopt;const auto tag=detail::u16(data.data()+at-2);std::string name;
            if(tag==0xffff){if(!take(4))return std::nullopt;const auto len=detail::u16(data.data()+at-2);
                if(detail::u16(data.data()+at-4)||!len||len>=64||!take(len))return std::nullopt;
                name.assign(reinterpret_cast<const char*>(data.data()+at-len),len);cache.push_back(name);}
            else if(tag&0x8000){const auto id=tag&0x7fff;if(size_t(id)>=cache.size()||cache[id].empty())return std::nullopt;name=cache[id];}
            else {if(!tag||tag>=cache.size()||!cache[tag].empty())return std::nullopt;continue;}
            if(cache.size()>=256||!version(1)||!take(4)||!take(2))return std::nullopt;cache.emplace_back();
            const auto v=detail::u16(data.data()+at-2);size_t bytes=0;
            if(name=="cHousingGoal"||name=="cYearlyProductionGoal"){if(v!=1)return std::nullopt;bytes=12;}
            else if(name=="cTradingPartnersGoal"||name=="cPopulationGoal"||name=="cTreasuryGoal"){if(v!=1)return std::nullopt;bytes=4;}
            else if(name=="cHomageGoal"||name=="cAlliedCitiesGoal"||name=="cMenagerieGoal"){if(v!=3)return std::nullopt;bytes=8;}
            else if(name=="cYearlyProfitGoal"){if(v!=1)return std::nullopt;bytes=8;}
            else if(name=="cConquerGoal"||name=="cMonumentGoal"){if(v!=2)return std::nullopt;bytes=8;}else return std::nullopt;
            if(!take(bytes))return std::nullopt;}}
    if(!version(1)||!take(4+1+4+4+4+51984))return std::nullopt;
    const size_t festival=at;if(!version(4)||!version(1)||!take(16+32+8+1+1+4+1+4+4+4+4))return std::nullopt;
    // HYPOTHESIS(player-weaver-festival): preserve the no-boost assumption
    // for type 47 until the original 48E680 table is traced.
    if(end)*end=at;if(!data[festival+66]||detail::u32(data.data()+festival+67)!=3)return false;
    const auto deity=detail::u32(data.data()+festival+71);
    if(originalDynastyExtra(type))return originalBuildingCropFestivalBoost(type,int32_t(deity));
    return type!=44&&type!=47&&deity==(type==38?0u:2u);
}
//48E110 calls608620 then checks saved+54==3,+58==4. Reuse the
//bounded goal/Flood1/Festival4 framing above;the deity differs from5F1440.
inline std::optional<bool> originalBuildingSavedCropFestival(const std::vector<uint8_t>& data){
    size_t end=0;if(!originalBuildingSavedProductionBoost(data,35,&end)||end<83)return std::nullopt;
    const size_t festival=end-83;
    return data[festival+66]&&detail::u32(data.data()+festival+67)==3&&detail::u32(data.data()+festival+71)==4;
}
// 4C1E1F checks the same active Festival4 mode, then 48E680 tests
// its deity against the harvested crop type.
inline std::optional<int32_t> originalBuildingSavedHarvestFestival(const std::vector<uint8_t>& data){
    size_t end=0;if(!originalBuildingSavedProductionBoost(data,35,&end)||end<83)return std::nullopt;
    const size_t festival=end-83;if(!data[festival+66]||detail::u32(data.data()+festival+67)!=3)return -1;
    const auto deity=detail::u32(data.data()+festival+71);if(deity>4)return std::nullopt;return int32_t(deity);
}
//5A7B90 child3/embedded2 follows Festival4;only the three5-dword
//entries are serialized. Enabled+14 is rebuilt from Scenario6 by5A7DE0.
inline std::optional<OriginalBuildingUpdateContext::Religion> originalBuildingSavedReligion(const std::vector<uint8_t>& data,size_t side){
    size_t at=0;if(!originalBuildingSavedProductionBoost(data,35,&at)||side<28||side>data.size()||data.size()-(side-28)<1479)return std::nullopt;
    const auto flags=originalScenarioReligionFlags(data.data()+side-28,1479);
    if(!flags)return std::nullopt;
    const auto take=[&](size_t n){if(at>data.size()||n>data.size()-at)return false;at+=n;return true;};
    const auto version=[&](uint16_t v){return take(2)&&detail::u16(data.data()+at-2)==v;};
    if(!version(1))return std::nullopt;OriginalBuildingUpdateContext::Religion r;
    for(unsigned n=0;n<4;++n){if(!version(3))return std::nullopt;auto& w=r.worship[n];w.enabled=flags->worship[n]!=0;
        for(auto& e:w.entries){if(!version(2)||!take(20))return std::nullopt;const auto* p=data.data()+at-20;
            e={originalBuildingI32(detail::u32(p)),originalBuildingI32(detail::u32(p+4)),originalBuildingI32(detail::u32(p+8)),originalBuildingI32(detail::u32(p+12)),originalBuildingI32(detail::u32(p+16))};}}
    if(!take(20))return std::nullopt;r.scenarioEnabled=flags->deity;
    for(unsigned n=0;n<4;++n)for(auto& e:r.worship[n].entries){if(e.type<0||e.type>=12||e.minimum>e.maximum)return std::nullopt;
        if(!r.worship[n].enabled||!r.scenarioEnabled[unsigned(e.type)]){e.status=0;e.value=std::clamp(0,e.minimum,e.maximum);}
        else if(e.status!=2)e.status=1;}
    return r;
}
// SAV19 531427/435/443 => T+1299328/+1299332/+1299336.
// Month C82EEC is5312AF => S-176. No runtime clock/CRT value is inferred.
inline std::optional<OriginalBuildingUpdateContext> originalBuildingSavedUpdateContext(
    const std::vector<uint8_t>& data,size_t terrain,size_t side,
    const OriginalBuildingFootprint& building,OriginalBuildingUpdateScope scope,bool isolated){
    // Continuation of531816 through53191A; the269 bytes are53192B.
    constexpr size_t disabled=1563037+207936+26+13+2*51984+4+2*51984+1436+4+224+3600+624+256+224+448+200;
    if(data.size()>8u*1024u*1024u||data.size()<2||detail::u16(data.data())!=19||
        terrain>data.size()||disabled+269>data.size()-terrain||side<176||side>data.size()||
        !building.imageInputs||building.imageInputs->gridIndex>=51984||building.type>=269)return std::nullopt;
    OriginalBuildingUpdateContext c(scope,isolated);
    c.phase=detail::u32(data.data()+terrain+original_save19::c82ef8);
    c.monthPart=detail::u32(data.data()+terrain+original_save19::c82ef0);
    c.cycle=detail::u32(data.data()+terrain+original_save19::c82ef4);
    c.month=detail::u32(data.data()+side-176);
    c.terrainFlags=detail::u32(data.data()+terrain+4*building.imageInputs->gridIndex);
    c.typeDisabled=data[terrain+disabled+building.type]!=0;
    return c;
}
struct OriginalBuildingUpdateResult {
    OriginalBuildingUpdateBlocker blocker=OriginalBuildingUpdateBlocker::InvalidState;
    std::optional<OriginalBuildingUpdateState> state;
    std::optional<OriginalBuildingUpdateContext> context;
    unsigned operations=0,productionCalls=0,virtual20Calls=0,serviceDecayCalls=0;
    size_t changedSelectorInputs=0;
    bool selectorChanged=false;
    std::optional<OriginalBuildingBaseSelection> beforeSelection,afterSelection;
    std::optional<uint32_t> refusedPhase;
};
inline int16_t originalBuildingSignedWord(uint16_t v){return int16_t(v>32767?int(v)-65536:int(v));}
inline uint16_t originalBuildingCropFlags(const OriginalBuildingUpdateInputs& i){
    return i.industry?detail::u16(i.industry->data()+0x6a-4):0;
}
inline int16_t originalBuildingCropProgress(const OriginalBuildingUpdateInputs& i){
    return i.industry?detail::i16(i.industry->data()):0;
}
inline void originalBuildingSetCropFlags(OriginalBuildingUpdateInputs& i,uint16_t flags){
    i.industry->at(0x6a-4)=uint8_t(flags);i.industry->at(0x6b-4)=uint8_t(flags>>8);
}
//0x4C1BC0: saturating LOW BYTE decay, preserve only flags C000.
inline void originalBuildingDecayCropFlags(OriginalBuildingUpdateInputs& i){
    const auto flags=originalBuildingCropFlags(i);const unsigned low=flags&255;
    originalBuildingSetCropFlags(i,uint16_t((flags&0xc000)|(low?low-1:0)));
}
inline bool originalBuildingIsHouse(uint16_t type){return type>=2&&type<=17;}
//4C11B0 -> 4C0600/4C0630/4C0640: fields are orchard26..28 and 194..199.
inline bool originalBuildingIsCropField(uint16_t type){return originalOrchardField(type)||(type>=194&&type<=199);}
//0x517280, tail bytes from0x517410 (runtime data offsets+1 in wire).
inline void originalBuildingDecayHouseServices(OriginalBuildingUpdateInputs& i){
    for(unsigned offset:{41u,42u,43u,44u,45u,49u,50u,51u,13u,14u,15u,16u}){
        auto& v=i.house->at(offset-4);if(v)--v;
    }
}
//518D60 ->517330/5173E0. House1 omits runtime padding11;
//runtime32/34/36/37/38 map to wire49/51/53/54/55 respectively.
inline void originalBuildingAggregateHouseServices(OriginalBuildingUpdateInputs& i){
    auto& h=*i.house;const auto get=[&](unsigned wire){return h.at(wire-4);};
    const unsigned entertainment=get(53);const unsigned band=entertainment>89?5:entertainment>69?4:entertainment>49?3:entertainment>29?2:entertainment>0?1:0;
    constexpr unsigned entertainmentValue[]={0,10,20,30,35,40};
    h.at(55-4)=uint8_t((get(51)?15:get(49)?5:0)+(get(44)?30:0)+(get(41)?15:0)+entertainmentValue[band]);
    h.at(54-4)=uint8_t(33u*(unsigned(get(43)!=0)+unsigned(get(42)!=0)+unsigned(get(45)!=0)));
}
//0x51E4A0 -> C8(-4)=4C11F0 ->4C0F60.0x4C2600 gives
// hemp125/63/0;0x4C2260 gives157/79/0 for 195..199 except each row's
// own 0x7AE19C harvest month. Addition wraps16 BEFORE signed10000 clamp.
inline OriginalBuildingUpdateBlocker originalBuildingProductionStep(
    OriginalBuildingUpdateState& s,const OriginalBuildingUpdateContext& c){
    auto& i=s.inputs;const auto type=s.building.type;
    //4C1A90 ->4C1A20 precedes all per-record output/terrain gates. It covers
    //every 4D0600 field row, so 195..199 use their own 0x7AE19C month.
    if(originalBuildingIsCropField(type)&&i.alive==1&&c.monthPart&&*c.monthPart==0&&c.month){
        if(!i.industry)return OriginalBuildingUpdateBlocker::InvalidState;
        const auto harvest=originalBuildingCropHarvestMonth(type,uint32_t(*c.month));
        if(!harvest)return OriginalBuildingUpdateBlocker::InvalidState;
        if(*harvest)originalBuildingSetCropFlags(i,uint16_t(originalBuildingCropFlags(i)|0x8000));
    }
    if((i.alive!=1&&i.alive!=3)||!i.output)return OriginalBuildingUpdateBlocker::None;
    // Ironworks 7B7E24+208 -> 4E1C40 returns true; 51E553 skips
    // the generic production timer after its read-only qualification gates.
    if(type==40||originalDynastyMine(type)||originalOrchardShed(type)||originalBuildingCommonServices(type))return OriginalBuildingUpdateBlocker::None;
    // The quay's raft figure (0x4CFBC0) carries the harvest timer and writes
    // owner+0x40=100; 5F3DD0 consumes that word.  The port runs the raft in
    // its own figure and never advances this word from the generic timer.
    // HYPOTHESIS(player-fishing-quay-progress-owner): if 51E4A0 also runs for
    // this class, the two writers must be split into separate words.
    if(type==31)return OriginalBuildingUpdateBlocker::None;
    if(!originalBuildingIsCropField(type)){
        // Stoneworks 7B75E0 shares the production gates and caps progress at 160 (+204).
        if(!originalDynastyWorkshop(type)&&type!=37&&type!=33&&type!=35&&type!=36&&type!=38&&type!=43&&type!=44&&type!=47&&type!=226)return OriginalBuildingUpdateBlocker::ProductionVirtuals;
        if(!s.production)return OriginalBuildingUpdateBlocker::MissingContext;
        auto& p=*s.production;
        //+198=416AE0 ->+F8=416A90; +78=4289F0. These precede
        //4AE560 and+208, so unavailable/festival/model are lazy inputs.
        if(p.operational<=0||p.workers<=0||!p.enabled)return OriginalBuildingUpdateBlocker::None;
        if(!c.unavailable)return OriginalBuildingUpdateBlocker::MissingContext;
        if(*c.unavailable!=0)return OriginalBuildingUpdateBlocker::None; //4AE560 default
        //+208=5F14D0,+26C/+270=4F1540(100), signed stock comparisons.
        if((p.primaryResource&&p.primaryStock<100)||(p.secondaryResource&&p.secondaryStock<100))return OriginalBuildingUpdateBlocker::None;
        auto& delay=p.industry[0x63-4];if(delay){--delay;return OriginalBuildingUpdateBlocker::None;}
        if(!c.requiredWorkers||*c.requiredWorkers<0||!c.festivalProductionBoost)return OriginalBuildingUpdateBlocker::MissingContext;
        //+1BC=416B60 ->428ED0 ->428EB0; byte6E disables requirement.
        const int32_t required=p.laborDisabled?0:*c.requiredWorkers;
        const int64_t percent=required>0?int64_t(p.workers)*100/required:0;
        if(percent>INT32_MAX||percent<INT32_MIN)return OriginalBuildingUpdateBlocker::InvalidState;
        auto& timer=p.industry[0x5f-4];if(timer)--timer;
        //+74=5F1440: festival-qualified division5, otherwise10.
        //51E581 is a word addition BEFORE the signed virtual+204 cap.
        const int delta=int(percent)/(*c.festivalProductionBoost?5:10);
        auto progress=originalBuildingSignedWord(uint16_t(uint32_t(detail::u16(p.industry.data()))+uint32_t(delta)));
        const int cap=type==43||type==226||originalDynastyWorkshop(type)?320:160; //416B70 /558FF0
        if(progress>cap)progress=int16_t(cap);
        p.industry[0]=uint8_t(progress);p.industry[1]=uint8_t(uint16_t(progress)>>8);
        return OriginalBuildingUpdateBlocker::None;
    }
    if(!i.industry||!s.building.imageInputs)return OriginalBuildingUpdateBlocker::InvalidState;
    if(!c.terrainFlags||!c.typeDisabled||!c.month||*c.month>11)return OriginalBuildingUpdateBlocker::MissingContext;
    if(*c.terrainFlags&0x100)return OriginalBuildingUpdateBlocker::None;
    auto& delay=i.industry->at(0x63-4);
    if(delay){--delay;return OriginalBuildingUpdateBlocker::None;}
    const unsigned low=originalBuildingCropFlags(i)&255;
    //4C2260 returns0 in a 4C16C0 row's last month (single-entry rows are the
    //harvest month);4C2600 hemp never stops for a month;4C2730 mulberry stops
    //at month8.Otherwise the low flag byte selects157/79 or125/63.
    int growth;
    if(type==194)growth=low>32?125:low?63:0;
    else if(type==26||type==27){
        // 4C2730 calls 4C16C0 for tea (last harvest month) and
        // 4C16F0 for lacquer (every listed harvest month).
        const bool stop=type==26?*c.month==10:(*c.month==6||*c.month==7);
        growth=stop||!low?0:type==26?(low>32?105:53):(low>32?125:63);
    }else if(type==28)growth=*c.month==8?0:low>32?157:low?79:0;
    else{const auto harvest=originalBuildingCropHarvestMonth(type,uint32_t(*c.month));
        if(!harvest)return OriginalBuildingUpdateBlocker::InvalidState;
        growth=*harvest?0:low>32?157:low?79:0;}
    int16_t progress=originalBuildingCropProgress(i);
    if(growth){progress=originalBuildingSignedWord(uint16_t(uint32_t(uint16_t(progress))+unsigned(growth)));
        if(progress>10000)progress=10000;}
    if(*c.typeDisabled)progress=0;
    i.industry->at(0)=uint8_t(progress);i.industry->at(1)=uint8_t(uint16_t(progress)>>8);
    s.building.imageInputs->cropWord4=progress;
    return OriginalBuildingUpdateBlocker::None;
}
// The function publishes only the complete requested operation sequence for this
// record. Refusals have no prefix state. Scope distinguishes a verified subpass
// from the admitted city tick, which includes currently unported later phases.
inline OriginalBuildingUpdateResult originalBuildingStateAfterUpdates(
    const OriginalBuildingUpdateState& saved,const OriginalBuildingUpdateContext& context,unsigned count){
    OriginalBuildingUpdateResult out;
    if(count>10000||saved.building.slot>=4000||saved.inputs.identity!=saved.building.slot)return out;
    if(!context.isolateBuildingWrites){out.blocker=OriginalBuildingUpdateBlocker::ExternalWrites;return out;}
    if(!context.phase||*context.phase>50||!context.monthPart||*context.monthPart>15||!context.cycle||!context.month||*context.month>11){
        out.blocker=OriginalBuildingUpdateBlocker::MissingContext;return out;}
    auto s=saved;auto c=context;const size_t allocatedBefore=c.allocatedFigures.size();c.createdFigureRecords.clear();c.removedFigureRecords.clear();out.beforeSelection=originalBuildingBaseSelection(saved.building);
    const bool crop=originalBuildingIsCropField(s.building.type),house=originalBuildingIsHouse(s.building.type);
    if((crop&&!s.inputs.industry)||(house&&!s.inputs.house))return out;
    if(crop&&(!s.building.imageInputs||s.building.imageInputs->cropWord4!=originalBuildingCropProgress(s.inputs)))return out;
    if(c.scope==OriginalBuildingUpdateScope::AdmittedTicks&&count){
        if(c.applyLoadRoadRefresh&&*c.applyLoadRoadRefresh&&!c.loadRoadRefreshApplied){
            if(!c.roadRefreshOrdinaryExit||!*c.roadRefreshOrdinaryExit||!c.roadAccess){out.blocker=OriginalBuildingUpdateBlocker::RoadRefresh;return out;}
            //534EBA runs4AF350,4ACFC0,4AEEB0 unconditionally in this order.
            auto blocker=originalBuildingNetworkStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None){out.blocker=blocker;return out;}
            blocker=originalBuildingPoolRoadStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None){out.blocker=blocker;return out;}
            if(s.inputs.alive==1||s.inputs.alive==3){s.roadDistance=c.roadAccess->distance;s.roadX=c.roadAccess->x;s.roadY=c.roadAccess->y;
                s.inputs.distance=originalBuildingSignedWord(*s.roadDistance);s.inputs.roadX=*s.roadX;s.inputs.roadY=*s.roadY;
                if(c.roadAccess->network){s.roadNetwork=c.roadAccess->network;s.inputs.network=*s.roadNetwork;}
                if(house)s.roadFailureCount=0;}
            if(!originalBuildingSynchronizePool(c)){out.blocker=OriginalBuildingUpdateBlocker::InvalidState;return out;}
            blocker=originalBuildingGoodsPoolStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None){out.blocker=blocker;return out;}
            c.loadRoadRefreshApplied=true;}
        if(c.loadAccountingTransition&&*c.loadAccountingTransition&&!c.loadAccountingApplied){
            const auto blocker=originalBuildingAccountingStep(c);if(blocker!=OriginalBuildingUpdateBlocker::None){out.blocker=blocker;return out;}c.loadAccountingApplied=true;}}
    for(unsigned n=0;n<count;++n){
        OriginalBuildingUpdateBlocker blocker=OriginalBuildingUpdateBlocker::None;
        const unsigned executingPhase=*c.phase;
        bool localWrites=false;
        if(c.buildingInputs){const auto own=c.buildingInputs->find(s.building.slot);if(own==c.buildingInputs->end())return out;own->second=s.inputs;}
        if(c.scope==OriginalBuildingUpdateScope::ProductionPasses){blocker=originalBuildingProductionStep(s,c);++out.productionCalls;}
        else if(c.scope==OriginalBuildingUpdateScope::HouseServiceDecayPasses){
            if(house&&(s.inputs.alive==1||s.inputs.alive==3)){originalBuildingDecayHouseServices(s.inputs);++out.serviceDecayCalls;}}
        else {
            const unsigned phase=*c.phase;
            // Fail at the first missing write producer, not at an invented
            // per-type no-op. Phase21 rewrites road fields of every live type.
             if(phase==21){localWrites=true;
                 if(!c.roadRefreshOrdinaryExit||!*c.roadRefreshOrdinaryExit)blocker=OriginalBuildingUpdateBlocker::RoadRefresh;
                 else if(c.poolRoadAccess&&c.buildingInputs)blocker=originalBuildingPoolRoadStep(c);
                 if(blocker==OriginalBuildingUpdateBlocker::None&&(s.inputs.alive==1||s.inputs.alive==3)){
                    if(!c.roadAccess)
                        blocker=OriginalBuildingUpdateBlocker::RoadRefresh;
                    else {s.roadDistance=c.roadAccess->distance;s.roadX=c.roadAccess->x;s.roadY=c.roadAccess->y;
                    if(house)s.roadFailureCount=0;
                    s.inputs.distance=originalBuildingSignedWord(*s.roadDistance);s.inputs.roadX=*s.roadX;s.inputs.roadY=*s.roadY;
                    if(c.roadAccess->network){s.roadNetwork=c.roadAccess->network;s.inputs.network=*s.roadNetwork;}}}}
            else if(phase==22)blocker=originalBuildingHouseCapacityStep(s,c);
            else if(phase==23){
                blocker=originalBuildingCityLaborStep(c);
                if(blocker==OriginalBuildingUpdateBlocker::None&&c.buildings)
                    s.building=c.buildings->at(s.building.slot);
            }
            else if(phase==24)blocker=originalBuildingExcessResidents(c);
            else if(phase==25)blocker=originalBuildingEmploymentStep(c);
            else if(phase==27)blocker=originalBuildingIrrigationStep(c);
            else if(phase==28)blocker=originalBuildingWaterStep(c);
            else if(phase==32)blocker=originalBuildingTradeStep(c);
            else if(phase==33)blocker=originalBuildingTotalsStep(c);
            else if(phase==37)blocker=originalBuildingDesirabilityStep(c);
            else if(phase==38)blocker=originalBuildingApplyDesirability(c);
            else if(phase==39&&house){localWrites=true;blocker=originalBuildingHouseEvolutionStep(s,c);if(blocker==OriginalBuildingUpdateBlocker::None&&c.buildings)c.buildings->at(s.building.slot)=s.building;}
            else if(phase==40){localWrites=true;blocker=originalBuildingLifecycleStep(s,c);}
            else if(phase==6)blocker=originalBuildingLaborCountdown(c);
            else if(phase==7)blocker=originalBuildingNetworkStep(c);
            else if(phase==8)blocker=originalBuildingGoodsPoolStep(c);
            else if(phase==43)blocker=originalBuildingFireStep(c);
            else if(phase==44)blocker=originalBuildingRiskStep(c);
            else if(phase==45)blocker=originalBuildingMonumentStep(c);
            else if(phase==47){c.phase47Counters.fill(0);++c.counterCalls;}
              else if(phase==31&&c.disasters&&s.inputs.alive!=1&&s.inputs.alive!=3){} //416EBA skips tombstones
              else if(phase==31&&(s.inputs.alive==1||s.inputs.alive==3)){localWrites=true;
                 if(c.buildingHookCountdown)blocker=originalBuildingHookPreamble(c);
                 if(blocker==OriginalBuildingUpdateBlocker::None&&c.buildingHookCountdown&&c.buildingInputs)s.inputs=c.buildingInputs->at(s.building.slot);
                 if(blocker==OriginalBuildingUpdateBlocker::None)blocker=originalBuildingHookStep(s,c);
                 if(blocker==OriginalBuildingUpdateBlocker::None)++out.virtual20Calls;
            }else if(phase==20){localWrites=true;blocker=originalBuildingProductionStep(s,c);++out.productionCalls;
                if(blocker==OriginalBuildingUpdateBlocker::None&&c.resourceGrowth)blocker=originalBuildingResourceGrowthStep(c);}
            else if(phase==35&&house&&(s.inputs.alive==1||s.inputs.alive==3)){localWrites=true;originalBuildingDecayHouseServices(s.inputs);++out.serviceDecayCalls;}
            // Other phases may dispatch further virtuals. They remain named
            // blockers; a complete state never crosses them silently.
            else if(phase==12)blocker=originalBuildingAvailabilityStep(c);
            else if(phase==13)blocker=originalBuildingStatisticsStep(c);
            else if(phase==16)blocker=originalBuildingStorageStep(c);
            else if(phase==17)blocker=originalBuildingFoodStep(c);
            else if(phase==18)blocker=originalBuildingReligionStep(c);
            else if(phase==36&&house){localWrites=true;if(s.inputs.houseInUse&&(s.inputs.alive==1||s.inputs.alive==3))originalBuildingAggregateHouseServices(s.inputs);}
            else if(phase==1)blocker=originalBuildingAccountingStep(c);
            else if(phase==3||phase==30)c.citySignal=1;
            else if(phase==4)blocker=originalBuildingTreasuryCounters(c);
            else if(phase==5||phase==29)blocker=originalBuildingFormationPhase(c,phase==5);
            else if(phase==9){} //40FC20 RET
            else if(phase==10){if(!c.buildingInputs||!c.buildings||!c.highestEverBuildingSlot||!c.buildingRegistrySize)blocker=OriginalBuildingUpdateBlocker::CityPhase;
                else{uint32_t highest=0;for(const auto& e:*c.buildingInputs)if(e.second.alive)highest=uint32_t(e.first);
                    c.highestBuildingSlot=highest;*c.highestEverBuildingSlot=std::max(*c.highestEverBuildingSlot,highest);
                    if(!c.goodsRecords)blocker=OriginalBuildingUpdateBlocker::CityPhase;else c.goodsRegistryLast=uint32_t(c.goodsRecords->size()-1);}}
            else if(phase==11){if(!c.populationTotal||!c.populationPeak)blocker=OriginalBuildingUpdateBlocker::CityPhase;else *c.populationPeak=std::max(*c.populationPeak,*c.populationTotal);}
            else if(phase!=0&&phase!=2&&phase!=14&&phase!=15&&phase!=19&&phase!=26&&phase!=34&&
                phase!=35&&phase!=36&&phase!=39&&phase!=41&&phase!=42&&phase!=46&&phase!=48&&phase!=49&&phase!=50)
                blocker=OriginalBuildingUpdateBlocker::UnclosedPhase;
            if(blocker==OriginalBuildingUpdateBlocker::None){
                if(phase==48&&s.inputs.alive==1&&s.inputs.byte52){localWrites=true;--s.inputs.byte52;} //4AE8B0
                if(phase==50){
                    blocker=originalBuildingCycleTailStep(c);
                    if(blocker==OriginalBuildingUpdateBlocker::None&&c.buildings){const auto found=c.buildings->find(s.building.slot);
                        if(found!=c.buildings->end()&&s.building.wellImageInputs)s.building.wellImageInputs=found->second.wellImageInputs;}
                }else c.phase=phase+1;
            }
        }
        if(blocker!=OriginalBuildingUpdateBlocker::None){out.blocker=blocker;
            if(c.scope==OriginalBuildingUpdateScope::AdmittedTicks)out.refusedPhase=executingPhase;return out;}
        ++out.operations;
        if(c.buildingInputs){auto found=c.buildingInputs->find(s.building.slot);if(found!=c.buildingInputs->end()){
            if(c.scope==OriginalBuildingUpdateScope::AdmittedTicks&&!localWrites)s.inputs=found->second;
            if(house&&s.inputs.house&&s.building.imageInputs){s.building.imageInputs->houseByte3c=s.inputs.house->at(55);s.building.imageInputs->word20=s.inputs.residents;}
             if(s.production&&c.scope==OriginalBuildingUpdateScope::AdmittedTicks){s.production->workers=s.inputs.workers;s.production->operational=s.inputs.operational;}
             if(s.production&&c.industryCarts&&*c.industryCarts&&c.productionInputs)c.productionInputs->operator[](s.building.slot)=*s.production;
            found->second=s.inputs;}}
        if(c.buildings){const auto found=c.buildings->find(s.building.slot);if(found!=c.buildings->end())found->second=s.building;}
        if(c.scope==OriginalBuildingUpdateScope::AdmittedTicks&&!originalBuildingSynchronizePool(c)){out.blocker=OriginalBuildingUpdateBlocker::InvalidState;out.refusedPhase=c.phase;return out;}
    }
    out.afterSelection=originalBuildingBaseSelection(s.building);
    if(crop&&saved.building.imageInputs&&s.building.imageInputs&&saved.building.imageInputs->cropWord4!=s.building.imageInputs->cropWord4)++out.changedSelectorInputs;
    if(house&&saved.inputs.house&&s.inputs.house&&saved.inputs.house->at(55)!=s.inputs.house->at(55))++out.changedSelectorInputs;
    if(house&&saved.inputs.residents!=s.inputs.residents)++out.changedSelectorInputs;
    if(saved.building.type!=s.building.type)++out.changedSelectorInputs;
    if(saved.building.wellImageInputs&&s.building.wellImageInputs&&saved.building.wellImageInputs->word16!=s.building.wellImageInputs->word16)++out.changedSelectorInputs;
    if(saved.building.wellImageInputs&&s.building.wellImageInputs&&saved.building.wellImageInputs->byte6f!=s.building.wellImageInputs->byte6f)++out.changedSelectorInputs;
    if(out.beforeSelection&&out.afterSelection)out.selectorChanged=out.beforeSelection->code!=out.afterSelection->code||out.beforeSelection->variant!=out.afterSelection->variant;
    if(c.figures)for(size_t n=allocatedBefore;n<c.allocatedFigures.size();++n){const auto slot=c.allocatedFigures[n];if(slot>=c.figures->size())return out;c.createdFigureRecords.push_back(c.figures->at(slot));}
    out.blocker=OriginalBuildingUpdateBlocker::None;out.state=std::move(s);out.context=c;return out;
}
} // namespace game_lab
