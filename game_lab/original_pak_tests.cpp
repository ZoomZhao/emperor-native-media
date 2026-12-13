#include "original_pak.hpp"
#include "original_campaign.hpp"
#include "original_campaign_trade.hpp"
#include "original_campaign_figures.hpp"
#include "original_campaign_startup.hpp"
#include "original_campaign_fresh_city.hpp"
#include "original_campaign_population.hpp"
#include "original_campaign_runtime.hpp"
#include "original_campaign_source_binding.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <array>
#include <cstdlib>
#include <unistd.h>
#include <zlib.h>
namespace {
using Bytes=std::vector<uint8_t>;size_t checks=0;
void need(bool b,const char* msg){++checks;if(!b)throw std::runtime_error(msg);}
void append(Bytes& b,uint32_t n){for(unsigned i=0;i<4;++i)b.push_back(uint8_t(n>>(i*8)));}
void put(Bytes& b,size_t p,uint32_t n){for(unsigned i=0;i<4;++i)b[p+i]=uint8_t(n>>(i*8));}
uint32_t word(const Bytes& b,size_t p){return uint32_t(b[p])|(uint32_t(b[p+1])<<8)|(uint32_t(b[p+2])<<16)|(uint32_t(b[p+3])<<24);}
Bytes framed(const Bytes& body){Bytes b;for(size_t at=0;at<body.size();at+=32768){const size_t count=std::min(size_t(32768),body.size()-at);Bytes out(compressBound(count));uLongf n=out.size();if(compress2(out.data(),&n,body.data()+at,count,1)!=Z_OK)throw std::runtime_error("authored compression");append(b,0xabcdefff);append(b,uint32_t(n));append(b,uint32_t(count));b.insert(b.end(),out.begin(),out.begin()+n);}return b;}
Bytes city(){Bytes b(game_lab::OriginalMapCellLayers::mapperFertileOffset+51984,0);b[0]=5;b[2]=0xfe;b[3]=0xca;b[6]=2;put(b,84,84);for(size_t i=0;i<51984;++i){put(b,261455+4*i,0x80000);put(b,469391+4*i,uint32_t(i)|0x80000000);b[209471+i]=uint8_t(i*3);b[729311+i]=uint8_t(i);b[937255+i]=uint8_t(255-i);}put(b,261455+4*(114*228+114),0x80000040);return b;}
Bytes pak(const std::vector<Bytes>& payloads,const std::vector<uint32_t>& inactive={}){
 Bytes b;append(b,0xfedcbaaa);std::vector<uint32_t> starts;
 for(const auto& body:payloads){starts.push_back(uint32_t(b.size()));auto f=framed(body);b.insert(b.end(),f.begin(),f.end());}
 std::vector<uint32_t> active;if(starts.size()>1)active.assign(starts.begin()+1,starts.end());else active.push_back(uint32_t(b.size()));
 const uint32_t last=uint32_t(active.size()-1);auto slots=active;slots.insert(slots.end(),inactive.begin(),inactive.end());if(slots.size()>11)throw std::runtime_error("authored slot cap");slots.resize(11);
 append(b,0xaaabcdef);append(b,0x3c);for(auto x:slots)append(b,x);append(b,last);append(b,0xaaabcdef);append(b,4);append(b,0xaaaabbcc);return b;
}
void write(const std::filesystem::path& path,const Bytes& b){std::ofstream f(path,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());if(!f)throw std::runtime_error("authored fixture write");}
using namespace game_lab;

// 43A1AE skips writing a MAP when +7DBEC[mission] is zero. 43A268
// still records that position, and 43A7C0 writes it to the footer.
// These final offsets equal the footer start, whose first dword is
// AAABCDEF. Compressed MAP frames start with ABCDEFFF. 42E746 takes
// the saved-city branch and 43B549 follows +7DC00 to an earlier city.
struct SavedCitySlot {
 const char* path;
 unsigned mission,sourceMission,goals,events;
 uint32_t footer,settingsFlag;
};
constexpr SavedCitySlot savedCitySlots[]{
 {"1 Xia Dynasty - Tutorials.pak",5,4,2,3,0x2d7df,0x6bc2b},
 {"2 Shang Dynasty.pak",6,4,3,14,0x6f8f4,0x6bc2c},
 {"4 Qin Dynasty.pak",4,1,4,15,0x6eac8,0x6bc2a},
 {"5 Han Dynasty.pak",7,5,5,14,0xade4b,0x6bc2d},
 {"7 Song - Jin  Dynasties.pak",6,4,4,6,0xa4e3a,0x68d4b},
 {"X Emperor Jin Wudi.pak",2,0,5,2,0x4453a,0x68d47},
};
void checkSavedCitySlot(const SavedCitySlot& slot,const Bytes& source,const OriginalPakResult& package,
                        const ResourceRoot& root,size_t goalCount){
 const size_t footer=source.size()-68;
 need(footer==slot.footer&&word(source,footer+52)==slot.mission+1&&
      word(source,footer+12+4*slot.mission)==footer&&word(source,footer)==0xaaabcdef,
      "terminal mission offset is exactly the beginning of the footer");
 Bytes framedSettings(source.begin(),source.begin()+4);
 framedSettings.insert(framedSettings.end(),source.begin()+4,source.begin()+word(source,footer+8));
 const auto settings=decodeOriginalMapContainer(framedSettings);
 need(settings.complete&&settings.payload.size()>=2,"terminal saved-city settings stream");
 const auto& wire=settings.payload;
 const auto version=detail::u16(wire.data());
 const std::array<size_t,3> scenarioStarts{4683,4684,4688};
 need(version>=14&&version<=16,"terminal saved-city settings version");
 size_t at=scenarioStarts[version-14];
 for(unsigned mission=0;mission<10;++mission){
  need(at+1479<=wire.size()&&detail::u16(wire.data()+at)==6,"terminal audit Scenario6 record");
  const auto size=originalCampaignEventListBytes(wire,at+1479);
  need(size.has_value(),"terminal audit EventList2 record");
  if(mission==slot.mission)
   need(wire[at+1031]==mission+1&&word(wire,at+1103)==3&&word(wire,at+1107)==2&&
        word(wire,at+1479+*size-4)==slot.events&&goalCount==slot.goals,
        "terminal slot has a numbered scenario, saved-city mode, authored events and goals");
  at+=1479+*size;
 }
 const size_t flag=at+27344+(version<16?4:0)+slot.mission;
 need(flag==slot.settingsFlag&&flag+20<wire.size()&&wire[flag]==0&&wire[flag+20]==slot.sourceMission&&
      wire[flag-slot.mission+slot.sourceMission]==1,
      "terminal mission has no MAP and links to a prior authored city");
 const auto earlier=originalCampaignMission(source,slot.sourceMission,nullptr,&root);
 need(earlier&&earlier->externalMap.empty(),"referenced city has an embedded MAP at its own offset");
 need(originalCampaignSavedCitySourceMission(source,slot.mission)==slot.sourceMission&&
      !originalCampaignSavedCitySourceMission(source,slot.sourceMission)&&
      !originalCampaignSavedCitySourceMission(source,slot.mission+1),
      "continuation helper returns the authored source slot only for a continuation");
 std::string error;
 need(!originalCampaignMission(source,slot.mission,&error,&root)&&error=="campaign_saved_city_required"&&
      std::none_of(package.parts.begin(),package.parts.end(),[&](const auto& part){
       return std::find(part.missions.begin(),part.missions.end(),slot.mission)!=part.missions.end();
      }),"terminal saved-city slot cannot be opened as a fresh MAP");
}
}
int main(){try{
 bool testedCorpus=false;
 if(const auto* path=std::getenv("EMPEROR_GAMEDATA_ROOT");path&&*path){
  const auto root=ResourceRoot::fromAbsolute(path);
  need(root.configured(),"supplied campaign data root");
  size_t packages=0,decoded=0,embeddedMaps=0,externalMaps=0,savedCityAudits=0;
  for(const auto& entry:std::filesystem::directory_iterator(std::filesystem::path(root.configuredDirectory())/"Campaigns")){
   if(!entry.is_regular_file()||entry.path().extension()!=".pak")continue;
   ++packages;
   Bytes source;
   const auto relative="Campaigns/"+entry.path().filename().string();
   need(detail::readFile(root.resolve(relative),128u*1024u*1024u,source),"read supplied campaign");
   const auto package=decodeOriginalPak(source);
   need(package.status==OriginalPakStatus::Loaded&&package.parts.size()>=2,"supplied campaign framing");
   const auto opening=originalCampaignMission(source,0,nullptr,&root);
   need(bool(opening),relative.c_str());
   if(opening->externalMap.empty())++embeddedMaps;
   else ++externalMaps;
   const size_t footer=source.size()-68;
   const size_t start=word(source,footer+8),end=word(source,footer+12);
   Bytes framedEmpire(source.begin(),source.begin()+4);
   framedEmpire.insert(framedEmpire.end(),source.begin()+start,source.begin()+end);
   const auto empire=decodeOriginalMapContainer(framedEmpire);
   need(empire.complete,"supplied empire stream");
   constexpr size_t goalStart=4+1760+88+88+1320;
   const auto walk=originalWalkGoalLists(empire.payload,goalStart);
   need(bool(walk),relative.c_str());
   for(unsigned n=0;n<10;++n){
    const auto goalCount=std::count_if(walk->items.begin(),walk->items.end(),[n](const auto& item){return item.member==n;});
    const auto goals=originalDecodeGoalMember(empire.payload,*walk,n);
    need(goals&&goals->size()==size_t(goalCount),relative.c_str());
    if(goalCount)++decoded;
    for(const auto& slot:savedCitySlots)if(n==slot.mission&&entry.path().filename()==slot.path){
     checkSavedCitySlot(slot,source,package,root,goalCount);
     ++savedCityAudits;
    }
   }
  }
  need(packages==31&&decoded==72,"all nonempty goal lists in the supported 31-package corpus");
  need(savedCityAudits==std::size(savedCitySlots),"all six terminal saved-city slots audited");
  need(embeddedMaps==16&&externalMaps==15,"every opening uses its embedded MAP or a faction's installed MAP");
  const auto catalog=enumerateOriginalMapSources(root);
  need(catalog.complete,"original campaign catalogue");
  size_t openings=0;
  for(const auto& source:catalog.sources)if(source.kind==OriginalMapSourceKind::PakCity&&source.mission==0){
   need(loadOriginalMapSource(root,source).map.status==OriginalMapStatus::LoadedTerrain,source.relativePath.c_str());
   ++openings;
  }
  need(openings==packages,"every mission zero is selectable and previews its resolved MAP");
  const auto readSubs=[&](const std::string& name)->std::optional<std::string>{
   Bytes text;if(!detail::readFile(root.resolve(originalCampaignModelRelative(root,name)),1048576,text))return std::nullopt;
   return std::string(text.begin(),text.end());
  };
  const auto definitions=originalMonumentDefinitions(readSubs);
  need(definitions&&definitions->size()==27,"all 27 original monument definitions");
  for(const auto& [type,name]:originalMonumentSubsFiles()){
   const auto text=readSubs(name);
   const auto plan=text?originalMonumentParseSubsText(type,{},name,*text):std::nullopt;
   const auto count=definitions->at(type).size();
   need(plan&&plan->parts.size()==count&&!plan->stages.empty(),name.c_str());
   std::vector<OriginalBuildingMonumentRecord> parts;
   for(size_t n=0;n<count;++n)parts.push_back({n+1,type,3,int16_t(n),uint32_t(n+1),0});
   need(originalMonumentConstructionPercent(parts,&*definitions,1)==0,name.c_str());
   for(auto& part:parts)part.phase=100;
   need(originalMonumentConstructionPercent(parts,&*definitions,1)==100,name.c_str());
  }
  std::cout<<"MONUMENTS "<<definitions->size()<<"/27\n";
  testedCorpus=true;
  std::cout<<"GOAL LISTS "<<decoded<<"/72 from "<<packages<<" campaigns\n";
 }else std::cout<<"SKIP supplied campaign corpus (EMPEROR_GAMEDATA_ROOT unset)\n";
 const Bytes a{'s','e','t'},b{'e','m','p'};const auto payload=city();auto bytes=pak({a,b,payload});auto result=decodeOriginalPak(bytes);
 {Bytes events(6+150*255,0);events[0]=2;
  for(unsigned n=0;n<150;++n)events[2+n*255]=8;
  const auto span=originalCampaignEventListBytes(events,0);
  need(span&&*span==events.size(),"version 8 event record uses the shorter archive span");
  const auto normalized=originalCampaignEventList(events,0,*span);
  need(normalized.size()==6+150*263&&originalCampaignEventListBytes(normalized,0)==normalized.size(),
       "version 8 is promoted with zeroed version 9 extension words");
  Bytes g(3355,0);g.insert(g.end(),{1,0,4,0,0,0});
  const auto add=[&](const std::string& name,uint8_t id,uint8_t version){
   g.insert(g.end(),{255,255,0,0,uint8_t(name.size()),0});g.insert(g.end(),name.begin(),name.end());
   g.insert(g.end(),{1,0,id,0,0,0,version,0});append(g,2);append(g,5);
  };
  add("cHomageGoal",5,3);add("cAlliedCitiesGoal",11,3);add("cConquerGoal",7,2);add("cMenagerieGoal",4,3);
  const auto goals=originalSavedActiveGoals(g);
  need(goals&&goals->size()==4&&goals->at(0).kind==OriginalScenarioGoal::Homage&&
       goals->at(1).kind==OriginalScenarioGoal::AlliedCities&&goals->at(2).kind==OriginalScenarioGoal::Conquer&&
       goals->at(3).kind==OriginalScenarioGoal::Menagerie&&
       std::all_of(goals->begin(),goals->end(),[](const auto& goal){return goal.current==2&&goal.target==5;}),
       "all four original SAV goals decode progress before target");
 }
 {Bytes g(4+1760+88+88+1320,0);const auto word=[&](uint16_t v){g.push_back(uint8_t(v));g.push_back(uint8_t(v>>8));};
  const auto count=[&](uint32_t n){word(1);append(g,n);};const auto goal=[&](const std::string& name,uint32_t type,uint32_t target,bool current){
   word(0xffff);word(0);word(uint16_t(name.size()));g.insert(g.end(),name.begin(),name.end());word(1);append(g,type);word(1);append(g,target);if(current)append(g,0);};
  count(0);count(2);goal("cTradingPartnersGoal",10,4,false);goal("cYearlyProfitGoal",8,1200,true);for(unsigned n=2;n<10;++n)count(0);
  OriginalCampaignMission m;m.empirePayload=g;const auto goals=originalCampaignActiveGoals(m,1);
  need(goals&&goals->size()==2&&goals->at(0).kind==OriginalScenarioGoal::Kind::TradingPartners&&goals->at(0).target==4&&
       goals->at(1).kind==OriginalScenarioGoal::Kind::YearlyProfit&&goals->at(1).target==1200,"campaign selects and decodes the indexed goal list");
  Bytes saved(3355,0);saved.insert(saved.end(),g.begin()+4+1760+88+88+1320,g.end());
  const auto resumed=originalSavedActiveGoals(saved,1);
  need(resumed&&resumed->size()==2&&resumed->at(0).kind==OriginalScenarioGoal::Kind::TradingPartners&&
       resumed->at(0).target==4&&resumed->at(1).kind==OriginalScenarioGoal::Kind::YearlyProfit&&
       resumed->at(1).target==1200,"reopening a mission SAV restores its trade and yearly profit targets");
  // An extended class tag reuses the first list's class. An object tag
  // refers to the earlier object and cannot supply a new goal payload.
  Bytes prefix(3355,0);
  const size_t first=g.size()-8*6;
  prefix.insert(prefix.end(),g.begin()+4+1760+88+88+1320,g.begin()+first);
  prefix.insert(prefix.end(),{1,0,1,0,0,0,0xff,0x7f});
  const size_t tag=prefix.size();append(prefix,0x80000001u);
  prefix.insert(prefix.end(),{1,0,10,0,0,0,1,0,6,0,0,0});
  const auto extended=originalSavedActiveGoals(prefix,2);
  need(extended&&extended->size()==1&&extended->front().target==6&&!originalSavedActiveGoals(prefix,3),
       "selected SAV list accepts an extended class id without reading later members");
  put(prefix,tag,2);need(!originalSavedActiveGoals(prefix,2),"selected SAV list refuses an extended object alias");
  put(prefix,tag,0x80000002u);need(!originalSavedActiveGoals(prefix,2),"class reference cannot name an object");
  OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);c.trade.emplace();c.statistics.emplace();c.statistics->currentFaction=1;
  auto& partner=c.trade->partners[2];partner.alive=1;partner.enabled=1;partner.kind=2;partner.faction=2;
  need(originalBuildingCampaignGoalCurrent(c,goals->at(0))==1,"trading goal counts eligible live partners");
  partner.blocked=4;need(originalBuildingCampaignGoalCurrent(c,goals->at(0))==0,"trading goal excludes blocked partners");
  c.accounting.emplace();c.accounting->actualProfit=1300;need(originalBuildingCampaignGoalCurrent(c,goals->at(1))==1300,"profit goal retains higher actual annual profit");
  auto retained=goals->at(1);retained.current=1400;need(originalBuildingCampaignGoalCurrent(c,retained)==1400,"profit goal retains prior maximum");}
 {Bytes g(4+1760+88+88+1320,0);const auto word=[&](uint16_t v){g.push_back(uint8_t(v));g.push_back(uint8_t(v>>8));};
  const auto count=[&](uint32_t n){word(1);append(g,n);};const auto goal=[&](const std::string& name,uint32_t type,uint32_t target){
   word(0xffff);word(0);word(uint16_t(name.size()));g.insert(g.end(),name.begin(),name.end());word(1);append(g,type);word(1);append(g,target);};
  count(2);goal("cPopulationGoal",0,2500);goal("cTreasuryGoal",1,8000);count(1);goal("cPopulationGoal",1,10);
  count(1);goal("cTreasuryGoal",1,0xfffffffbu);count(1);goal("cTreasuryGoal",0,10);for(unsigned n=4;n<10;++n)count(0);
  OriginalCampaignMission m;m.empirePayload=g;const auto goals=originalCampaignActiveGoals(m,0);
  need(goals&&goals->size()==2&&goals->at(0).kind==OriginalScenarioGoal::Kind::Population&&goals->at(0).target==2500&&
       goals->at(1).kind==OriginalScenarioGoal::Kind::Treasury&&goals->at(1).target==8000,"campaign binds population and treasury targets");
  need(!originalCampaignActiveGoals(m,1)&&!originalCampaignActiveGoals(m,3),"non-default saved goal class ids refuse");
  need(!originalCampaignActiveGoals(m,2),"negative treasury target refuses");
  OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);auto population=goals->at(0);const auto treasury=goals->at(1);
  need(!originalBuildingCampaignGoalCurrent(c,treasury)&&!originalBuildingCampaignGoalCurrent(c,population),"treasury and population goals require city values");
  c.treasury=-20;c.populationTotal=3000;
  need(originalBuildingCampaignGoalCurrent(c,treasury)==-20&&originalBuildingCampaignGoalCurrent(c,population)==3000,"goals read signed treasury and displayed 130F988");
  need(!originalBuildingPopulationGoalResult(c,population),"population result requires houses and the date");
  OriginalBuildingUpdateInputs house;house.house.emplace();house.alive=1;house.houseInUse=1;house.residents=2400;
  auto idle=house;idle.houseInUse=0;auto collapsed=house;collapsed.alive=2;auto ruin=house;ruin.alive=4;ruin.residents=50;
  c.buildingInputs=std::map<size_t,OriginalBuildingUpdateInputs>{{10,house},{11,idle},{12,collapsed},{13,ruin}};
  need(originalBuildingAcceptingHousePopulation(c)==2450,"517DE0 counts accepting houses outside states 0, 2, 5 and 6");
  c.monthPart=15;c.month=3;c.elapsedYears=7;
  need(originalBuildingHouseRegistryPopulation(c,45,2450)==2450&&c.houseRegistry&&c.houseRegistry->date==std::array<int32_t,4>{45,15,3,7},"absent registry date recounts and stamps");
  c.monthPart=0;c.month=4;c.buildingInputs->at(10).residents=2600;
  auto satisfied=originalBuildingPopulationGoalResult(c,population);
  need(satisfied&&!*satisfied&&population.current==3000&&c.houseRegistry->population==2450,"rollover goal check reads the cached phase-45 total, not 130F988");
  need(originalBuildingHouseRegistryPopulation(c,45,2650)==2650,"next phase-45 call recounts");
  need(originalBuildingHouseRegistryPopulation(c,47,1)==2650,"later phase in the same part is cached");
  c.monthPart=1;need(originalBuildingHouseRegistryPopulation(c,10,1)==2650,"next part at an earlier phase is cached");
  need(originalBuildingHouseRegistryPopulation(c,45,2)==2&&c.houseRegistry->date==std::array<int32_t,4>{45,1,4,7},"next part at the stamped phase recounts");
  c.houseRegistry=OriginalBuildingUpdateContext::HouseRegistry{2500,{45,15,0,7}};c.monthPart=0;c.month=1;c.elapsedYears=8;
  satisfied=originalBuildingPopulationGoalResult(c,population);
  need(satisfied&&*satisfied&&c.houseRegistry->date==std::array<int32_t,4>{45,15,0,7},"year rollover counts month 0 as 12 and meets an equal target");}
 {Bytes g(4+1760+88+88+1320,0);const auto word=[&](uint16_t v){g.push_back(uint8_t(v));g.push_back(uint8_t(v>>8));};
  const auto count=[&](uint32_t n){word(1);append(g,n);};
  const auto goal=[&](const std::string& name,uint32_t id,uint16_t version,std::initializer_list<uint32_t> body){
   word(0xffff);word(0);word(uint16_t(name.size()));g.insert(g.end(),name.begin(),name.end());word(1);append(g,id);word(version);for(auto v:body)append(g,v);};
  count(2);goal("cMonumentGoal",2,2,{80,0});goal("cHousingGoal",9,1,{7,600,0});count(1);goal("cMonumentGoal",2,2,{0x56,1});
  count(1);goal("cMonumentGoal",3,2,{80,0});count(1);goal("cMonumentGoal",2,2,{0x57,0});count(1);goal("cMonumentGoal",2,2,{80,2});
  for(unsigned n=5;n<10;++n)count(0);
  OriginalCampaignMission m;m.empirePayload=g;const auto goals=originalCampaignActiveGoals(m,0),wall=originalCampaignActiveGoals(m,1);
  need(goals&&goals->size()==2&&goals->at(0).kind==OriginalScenarioGoal::Kind::Monument&&goals->at(0).selector==80&&goals->at(0).target==1&&
       goals->at(0).current==0&&goals->at(1).kind==OriginalScenarioGoal::Kind::Housing&&wall&&wall->size()==1&&wall->front().selector==0x56&&
       wall->front().current==1,"560580 binds the monument type and saved completion flag");
  need(!originalCampaignActiveGoals(m,2)&&!originalCampaignActiveGoals(m,3)&&!originalCampaignActiveGoals(m,4),
       "monument goals refuse non-default ids, types outside 562F70 and flags 5604C0 cannot write");
  Bytes saved(3355,0);saved.insert(saved.end(),g.begin()+4+1760+88+88+1320,g.end());const auto resumed=originalSavedActiveGoals(saved,1);
  need(resumed&&resumed->size()==1&&resumed->front().kind==OriginalScenarioGoal::Kind::Monument&&resumed->front().selector==0x56&&
       resumed->front().current==1,"reopening a SAV restores the selected monument goal");
  OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);auto monument=wall->front();bool satisfied=true;
  c.buildingInputs.emplace();c.buildings.emplace();
  need(originalBuildingMonumentGoalResult(c,monument,satisfied)==OriginalBuildingUpdateBlocker::MissingContext,"monument goal requires the registry");
  c.monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{3,0x50,1,0,3,8},{4,0x101,1,1,4,0},{5,0x104,0,0,5,0},{6,0x57,1,0,6,0}};
  need(originalBuildingMonumentGoalResult(c,monument,satisfied)==OriginalBuildingUpdateBlocker::None&&!satisfied&&monument.current==0,
       "no live wall-range main part fails and clears +8 without the part definitions");
  for(const auto type:{0x56,0xfd,0x10c}){c.monumentRegistry->push_back({7,uint16_t(type),1,0,7,10});auto probe=wall->front();
   need(originalBuildingMonumentGoalResult(c,probe,satisfied)==OriginalBuildingUpdateBlocker::MissingContext&&probe.current==1,
        "targets 55/56 accept their own type and FD..10C candidates, which need the part definitions");c.monumentRegistry->pop_back();}
  c.monumentDefinitions=std::map<uint16_t,std::vector<int8_t>>{{0x50,{0,3,1}},{0xfd,{14}},{0x10c,{14}},{0x101,{14}}};
  for(const auto type:{0xfd,0x10c}){c.monumentRegistry->push_back({7,uint16_t(type),1,0,7,10});auto probe=wall->front();probe.current=0;
   need(originalBuildingMonumentGoalResult(c,probe,satisfied)==OriginalBuildingUpdateBlocker::None&&satisfied&&probe.current==1,
        "a complete FD..10C section meets a wall target");c.monumentRegistry->pop_back();}
  c.monumentRegistry->push_back({7,0x56,1,0,7,10});auto probe=wall->front();
  need(originalBuildingMonumentGoalResult(c,probe,satisfied)==OriginalBuildingUpdateBlocker::InvalidState,"a type without a part definition is not scored");
  c.monumentRegistry->pop_back();
  auto temple=goals->at(0);c.monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{4,0x50,1,1,4,0},{8,0x101,3,0,8,10}};
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&!satisfied,"other targets compare the exact type");
  auto temples=*c.monumentRegistry;temples.insert(temples.begin(),{{3,0x50,1,0,3,7},{5,0x50,1,2,5,1}});c.monumentRegistry=temples;
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::MonumentConstruction&&temple.current==0,
       "an exact live main below 100 percent refuses unpublished");
  (*c.monumentRegistry)[0].phase=20;(*c.monumentRegistry)[1].phase=7;(*c.monumentRegistry)[2].phase=1;temple.current=0;
  need(originalMonumentConstructionPercent(*c.monumentRegistry,&*c.monumentDefinitions,3)==100&&
       originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&satisfied&&temple.current==1,
       "every counted part at or past its last stage completes the temple");
  (*c.monumentRegistry)[0].identity=0xffffffffu;temple.current=1;
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&!satisfied&&temple.current==0,
       "565410 scores the +B4 identity, and one below 1 never completes");
  (*c.monumentRegistry)[0].identity=3;c.monumentRegistry->push_back({9,0x50,1,0,9,8});(*c.monumentRegistry)[0].phase=2;
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&satisfied,
       "any complete candidate wins regardless of an earlier partial one");
  c.monumentRegistry->pop_back();(*c.monumentRegistry)[0].phase=8;
  OriginalBuildingFootprint footprint;footprint.type=80;OriginalBuildingUpdateInputs live;live.alive=1;
  live.identity=3;c.buildings->emplace(3,footprint);c.buildingInputs->emplace(3,live);
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&satisfied,
       "a live main keeps its own saved construction progress");
  c.buildingInputs->at(3).alive=0;
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::None&&!satisfied,
       "a removed main cannot win using its loaded phase");
  c.buildings->emplace(9,footprint);c.buildingInputs->emplace(9,live);
  need(originalBuildingMonumentGoalResult(c,temple,satisfied)==OriginalBuildingUpdateBlocker::MonumentConstruction,"a live represented building of the type also needs progress");}
 {
  OriginalBuildingUpdateContext city(OriginalBuildingUpdateScope::AdmittedTicks,true);
  city.monumentRegistry=std::vector<OriginalBuildingMonumentRecord>{{1,254,3,0,1,10,7},{2,254,3,1,2,10,7}};
  city.genericMonumentStages[254]={{7,0,0,0,1,10,11}};
  need(originalBuildingAdvanceGenericMonument(city,1)==false&&city.monumentRegistry->front().stage==7,
       "active Great Wall keeps its stage while a part needs work");
  for(auto& row:*city.monumentRegistry)row.phase=11;
  need(originalBuildingAdvanceGenericMonument(city,1)==true&&city.monumentRegistry->front().stage==8,
       "Great Wall stage advances after every part meets the installed phase range");
 }
 {using Kinds=std::vector<int8_t>;
  need(originalMonumentPartKinds("{1,2,SB_TEMPLE_CENTER,3,a,b}\n{-4,+5, \tSB_TEMPLE_STEPS x,6}{7,8,SB_PALACE\t,}")==Kinds{0,1,24},
       "56B270 parses one part per brace; 56AE80 trims leading blanks and cuts at a blank or comma");
  need(originalMonumentPartKinds("{1,2,SB_CANAL,}{stray}{3 ,4,SB_PAGODA,}{5,6,,}")==Kinds{9,9,9,9},"a failed sscanf keeps the previous name");
  need(originalMonumentPartKinds("{1,2,SB_NOPE,}{1,2,sb_canal,}")==Kinds{-1,-1},"56AE80 matches exact names only, else -1");
  need(originalMonumentPartKinds(std::string("{1,2,SB_CANAL,}\0{1,2,SB_PAGODA,}",32))==Kinds{9},"the read stops at the NUL");
  need(originalMonumentPartKinds("x")==Kinds{}&&!originalMonumentPartKinds("{x,1,SB_CANAL,}")&&
       !originalMonumentPartKinds("{1,2,"+std::string(256,'A')+",}"),"no part, an unset first name and an oversized name");
  size_t reads=0;const auto all=originalMonumentDefinitions([&](const std::string&)->std::optional<std::string>{++reads;return "{0,0,SB_CANAL,}";});
  need(all&&all->size()==27&&reads==27&&all->count(0xfd)&&all->count(0x10c)&&all->count(0x52)&&!all->count(0x55),"564880 loads 27 definitions");
  need(!originalMonumentDefinitions([&](const std::string& name)->std::optional<std::string>{
         if(name=="Mon_Palace_Subs.txt")return std::nullopt;return "{0,0,SB_CANAL,}";})&&
       !originalMonumentDefinitions([](const std::string&)->std::optional<std::string>{return "no parts";}),"a missing or empty file refuses");
  const std::map<uint16_t,std::vector<int8_t>> defs{{0x4c,{6,7}},{0x4d,{6,7}},{0x50,{-1}},{0x101,{14,16,17}}};
  using Rows=std::vector<OriginalBuildingMonumentRecord>;
  const Rows tumulus{{1,0x4c,1,0,1,34},{2,0x4c,1,1,2,39}},grand{{1,0x4d,1,0,1,34},{2,0x4d,1,1,2,39}};
  need(originalMonumentConstructionPercent(tumulus,&defs,1)==100&&originalMonumentConstructionPercent(grand,&defs,1)==25800/370&&
       originalMonumentConstructionPercent(grand,&defs,2)==25800/370,"kinds 6/7 use 35/40 stages only for type 4C; a later part scores its main");
  need(originalMonumentConstructionPercent(Rows{{1,0x50,1,0,1,0}},&defs,1)==100,"no counted part scores 100");
  Rows wall{{3998,0x101,1,0,3998,10},{3999,0x101,1,1,3999,11}};
  need(!originalMonumentConstructionPercent(wall,&defs,3998)&&originalMonumentConstructionPercent(wall,&defs,0)==0&&
       !originalMonumentConstructionPercent(wall,&defs,4000)&&!originalMonumentConstructionPercent(wall,nullptr,3999),"registry bounds and missing definitions refuse");
  wall={{5,0x101,1,0,5,3},{6,0x101,0,1,6,0},{7,0x101,2,2,7,0},{8,0x101,1,0,8,10}};
  need(originalMonumentConstructionPercent(wall,&defs,5)==18*100/60&&originalMonumentConstructionPercent(wall,&defs,6)==0,
       "dead and inactive parts drop out of both sums; a dead row scores 0");}
 {
  OriginalBuildingProfile plan;
  plan.liveTypeCounts[83]=33;
  OriginalSavedGround ground;
  ground.activeSide=140;ground.cropStorageBase=44*229;
  ground.owner.resize(51984);ground.state.randomByte.resize(51984);
  ground.state.terrain.assign(51984,0x80);ground.state.draw.resize(51984);ground.state.subTile.resize(51984);
  for(unsigned n=0;n<33;++n){
   OriginalBuildingFootprint f;f.type=83;f.x=4+4*n;f.y=60;f.size=4;f.slot=n+1;
   const auto base=ground.cropStorageBase+228*f.y+f.x;f.imageInputs.emplace().gridIndex=base;
   plan.monumentUpdateRecords.push_back(f);plan.monuments.push_back({n+1,83,3,int16_t(n),n+1,4,4,0,false});
   for(unsigned dy=0;dy<4;++dy)for(unsigned dx=0;dx<4;++dx){
    const auto cell=base+228*dy+dx;ground.state.terrain[cell]=0x10000088|((n==2&&(dx==2||dy==2))?64:0);
    ground.state.subTile[cell]=35;
   }
  }
  plan.mapEditorMarkerSlots={34};for(unsigned slot=35;slot<4000;++slot)plan.inactiveSlots.push_back(slot);
  const auto bank=ground.cropStorageBase+60*228;ground.state.terrain[bank+3+3*228]|=0x80000;
  auto rotated=plan;rotated.monuments.back().orientation=1;auto refused=ground;
  need(!originalCampaignInitializeCanal(rotated,refused),"rotated MAP canal needs its own startup geometry");
  need(originalCampaignInitializeCanal(plan,ground)&&plan.footprints.size()==31&&plan.inactiveSlots.front()==65&&
       plan.monuments.back().phase==0&&plan.monuments.back().stage==0&&ground.owner[bank+4]==1&&
       ground.owner[bank+3+2*228]==34&&ground.owner[bank+3+3*228]==0&&plan.footprints.front().imageInputs->fillArt->at(1)==29&&
       ground.state.subTile[bank+12]==32&&ground.state.draw[bank+12]==64&&
       (ground.state.terrain[bank+14]&64)&&!(ground.state.terrain[bank+12+2*228]&64),
       "Qin plan starts its sites at zero, keeps the crossing column and allocates only in-map end tiles");
  OriginalCampaignFreshCity fresh;fresh.buildings=plan;fresh.ground=ground;
  OriginalCombinedState city;
  auto& context=city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
  context.terrain=ground.state.terrain;context.movement.emplace().cells.resize(51984);
  context.roadNetworks.resize(51984);context.roadEndpoints.emplace();context.employmentModel.emplace();
  context.buildings.emplace();context.buildingInputs.emplace();context.disasters.emplace();
  context.poolRoadAccess.emplace();context.poolRoadReachable.emplace();
  context.poolRoadSelected.emplace();context.poolHookRoadAccess.emplace();city.figures.buildings.emplace();
  need(originalCampaignBindSites(city,context,fresh)&&city.buildings.size()==64&&
       context.disasters->buildingSerial==64&&context.poolRoadAccess->size()==64&&
       city.buildings.at(1).state.inputs.roadX==-1&&city.buildings.at(33).state.inputs.parent==32&&
       city.figures.buildings->at(33).nextBuilding==0&&city.figures.buildings->at(33).canalConstruction&&
       city.buildings.at(34).state.inputs.desirabilityBonus==1&&city.buildings.at(64).state.inputs.serialLowWord==63,
       "fresh canal binds pending slots, linked sections, bank bonuses and road caches before the first tick");
  fresh.buildings.inactiveSlots.back()=1;
  need(!originalCampaignBindSites(city,context,fresh),"free pool cannot overlap a registered canal section");
 }
 {Bytes map(728,0);map[696]=5;map[712]=6;OriginalFigureSavedServices rng;rng.randomFirst=123;rng.randomSecond=456;rng.allocationSerial=2700;
  auto expected=rng;const auto phase=originalFigureRandomNext(expected)&3,frame=originalFigureRandomNext(expected)&31;
  const auto fish=originalCampaignFishFromMap(map,84,rng);const size_t cell=(228-84)/2*229+5+228*6;
  need(fish&&fish->figures.size()==1&&fish->figures[0].allocationSerial==2700&&fish->figures[0].allocationPhase==phase&&
       fish->figures[0].frame==frame&&fish->figures[0].progress==20&&fish->figures[0].effectFrame==20&&fish->figures[0].effectKind==13&&fish->cellHeads[cell+229]==1&&
       rng.randomFirst==expected.randomFirst&&*rng.allocationSerial==2701,"campaign fish consumes constructor and frame draws");
  map[696]=84;const auto before=rng.randomFirst;need(!originalCampaignFishFromMap(map,84,rng)&&rng.randomFirst==before,"invalid fish cell preserves RNG");}
 {
  auto map=city();map[56]=6;put(map,88,84);put(map,92,72*229);
  map[56+632]=1;put(map,56+853,10);put(map,56+869,20);
  for(unsigned y=15;y<25;++y)for(unsigned x=5;x<15;++x)
   put(map,OriginalTerrainState::terrainOffset+4*(72*229+228*y+x),0x80);
  // Force the first formation member past its default candidate.
  put(map,OriginalTerrainState::terrainOffset+4*(72*229+228*21+8),8);
  OriginalFigureSavedServices random;random.randomFirst=123;random.randomSecond=456;random.allocationSerial=0;
  OriginalCampaignStartupEffects startup;startup.pool.cellHeads.resize(51984);
  auto expected=random;for(unsigned i=0;i<28;++i)originalFigureRandomNext(expected);
  need(originalCampaignInitializeWildlife(map,startup,random,true)&&startup.pool.figures.size()==7&&
       startup.animalFormations.at(35).limit==7&&startup.pool.figures.front().x==8&&startup.pool.figures.front().y==20&&
       startup.pool.figures.front().next==2&&startup.pool.figures.back().formationOrdinal==6&&
       startup.pool.figures.back().effectFrame==20&&random.randomFirst==expected.randomFirst&&random.allocationSerial==7,
       "cold temperate flock uses the formation offset scan, four draws per bird and ordered cell links");
  put(map,56+0x2a0,9);put(map,56+0x2b0,19);
  put(map,56+0x2a0+8,12);put(map,56+0x2b0+8,21);
  OriginalCampaignStartupEffects wildlife;wildlife.pool.cellHeads.resize(51984);
  need(originalCampaignInitializeWildlife(map,wildlife,random,false)&&wildlife.pool.figures.size()==5&&
       wildlife.animalFormations.at(35).kind==71&&wildlife.animalFormations.at(35).limit==2&&
       wildlife.animalFormations.at(36).kind==72&&wildlife.animalFormations.at(36).limit==3&&
       wildlife.pool.figures.front().next==2&&wildlife.pool.figures.back().formation==36,
       "both regional spawn tables allocate distinct groups with ordered cell links");
  map[56+632]=0;
  OriginalCampaignStartupEffects arid;arid.pool.cellHeads.resize(51984);
  need(originalCampaignInitializeWildlife(map,arid,random,false)&&arid.pool.figures.size()==5&&
       arid.animalFormations.at(35).kind==69&&arid.animalFormations.at(36).kind==70&&
       arid.pool.figures.back().counter%4==0&&originalWildlifeImageCode(70,32,0)==0x4ec6,
       "arid regions allocate type 70 with its own counter scale and movement image");


 }
 {constexpr size_t start=4+1760+88+88+1320;Bytes empire(start+60+2+1479+14+2+150*263+4,0);empire[0]=3;empire[2]=4;
  for(unsigned i=0;i<10;++i)empire[start+6*i]=1;const size_t mission=start+60;empire[mission]=2;empire[mission+2]=6;
  const size_t marker=mission+2+1479;put(empire,marker,0x737);put(empire,marker+4,0x12345678);put(empire,marker+8,0xabcdef01);empire[marker+12]=3;empire[marker+14]=2;
  for(unsigned n=0;n<150;++n)empire[marker+16+n*263]=9;
  const auto seeds=originalCampaignRandomSeeds(empire);need(seeds&&(*seeds)[0]==0x12345678&&(*seeds)[1]==0xabcdef01,"mission RNG seeds follow bounded goals and scenario");
  OriginalCampaignMission m;m.empirePayload=empire;m.events.assign(2+150*263+4,0);m.events[0]=2;
  for(unsigned n=0;n<150;++n)m.events[2+n*263]=9;m.mapPayload.assign(760,0);m.mapPayload[696]=5;m.mapPayload[712]=6;
  OriginalFigureSavedServices rng;rng.allocationSerial=17;auto expected=rng;expected.randomFirst=0x12345678;expected.randomSecond=0xabcdef01;
  for(unsigned n=0;n<4;++n)originalFigureRandomNext(expected);
  const auto startup=originalCampaignStartupEffects(m,84,2,rng);
  need(startup&&startup->pool.figures.size()==1&&rng.randomFirst==expected.randomFirst&&rng.randomSecond==expected.randomSecond&&*rng.allocationSerial==18,
       "campaign startup orders fish and clock draws before both event lists");
  m.mapPayload[728]=1;m.mapPayload[744]=1;const auto prior=rng.randomFirst;
  need(!originalCampaignStartupEffects(m,84,2,rng)&&rng.randomFirst==prior,"wildlife startup without a valid scenario preserves RNG");
  m.mapPayload=city();m.mapPayload.resize(OriginalTerrainState::flatEnd);m.mapPayload[56]=6;put(m.mapPayload,88,84);put(m.mapPayload,92,(228-84)/2*229);
  m.mapPayload.insert(m.mapPayload.end(),{1,0,0xa0,0x0f,0,0,0xff,0xff,0,0,8,0,'B','u','i','l','d','i','n','g'});
  Bytes body(182,0);body[0]=5;m.mapPayload.insert(m.mapPayload.end(),body.begin(),body.end());
  for(unsigned n=1;n<4000;++n){m.mapPayload.push_back(1);m.mapPayload.push_back(0x80);m.mapPayload.insert(m.mapPayload.end(),body.begin(),body.end());}
  m.scenario.assign(1479,0);m.scenario[0]=6;put(m.scenario,18,8000);rng.serviceGrid.assign(51984,0);rng.serviceGrid[40]=123;
  const auto fresh=originalCampaignFreshCity(m,2,2,0,rng);
  need(fresh&&fresh->finance.treasury==8000&&fresh->buildings.parsedRecords==4000&&fresh->buildings.inactiveSlots.size()==3999&&fresh->ground.material[40]==0&&
       fresh->figureServices.serviceGrid[40]==123&&fresh->figureServices.directions.size()==500000&&fresh->goodsPolicies.size()==200,
       "fresh empty city rebuilds asset terrain and resets independent pools while carrying services");
  for(uint8_t markerType:{0xad,0xa2,0xa3,0xa5}){
   auto marked=m;
   const size_t firstSlot=OriginalTerrainState::flatEnd+20+182;
   Bytes marker={0xff,0xff,0,0,15,0,'c','I','n','d','u','s','t','r','i','a','l','B','l','d','g'};
   const auto bodyAt=marker.size();marker.resize(bodyAt+181+130);
   marker[bodyAt]=4;marker[bodyAt+2]=3;marker[bodyAt+16]=markerType;put(marker,bodyAt+161,1);
   auto& map=marked.mapPayload;map.erase(map.begin()+firstSlot,map.begin()+firstSlot+184);
   map.insert(map.begin()+firstSlot,marker.begin(),marker.end());
   const auto archived=parseOriginalMapBuildings(map,parseOriginalMapPayload(map).terrain);
   const auto reset=originalCampaignFreshCity(marked,2,2,0,rng);
   need(archived.mapEditorMarkerSlots==std::vector<size_t>{1}&&archived.inactiveSlots.size()==3998&&
        archived.slotTypes[1]==markerType&&reset&&reset->buildings.slotTypes[1]==0&&
        reset->buildings.inactiveSlots.size()==3999&&reset->buildings.inactiveSlots.front()==1,
        "fresh campaign resets the editor marker while the authored MAP retains its occupied slot");
  }
  OriginalFigureUpdateContext outgoing;outgoing.crtRandom=99;outgoing.watchMaximum=7;
  const auto figures=fresh?originalCampaignFreshFigures(*fresh,m,outgoing):std::nullopt;
  const auto profile=fresh?originalCampaignFreshFigureProfile(*fresh):std::nullopt;
  need(figures&&figures->figures.size()==2000&&figures->freeSlots.size()==1999&&figures->services->serviceGrid[40]==123&&
       figures->crtRandom==99&&figures->watchMaximum==7&&figures->buildings->size()==1&&profile&&profile->slots.size()==2000&&profile->live.empty(),
       "fresh figure context replaces city pool and carries process inputs");
  OriginalCombinedState old;OriginalBuildingScene incomplete;OriginalBuildingUpdateContext::Trade trade;std::array<uint8_t,22> states{};
  need(!fresh||!originalCampaignFreshCombined(*fresh,m,2,incomplete,old,trade,states,{}),"fresh combined state refuses incomplete scene and city inputs");
  old.goalCompletionObserved=true;old.scenarioMessages.emplace();old.scenarioMessages->count=2;
  old.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);old.buildingContext->trade.emplace();
  for(unsigned n=0;n<2;++n){auto& r=old.scenarioMessages->records[n];r[2]=22;r[28]=uint8_t(n+3);r[42]=2;r[96]=n?18:20;old.buildingContext->trade->partners[n+3].blocked=4;}
  need(originalCampaignProceedCityStatus(old)&&old.scenarioMessages->records[0][40]==4&&old.scenarioMessages->records[1][40]==4&&
       old.buildingContext->trade->partners[3].blocked==0&&old.buildingContext->trade->partners[4].enabled==1,
       "victory proceed dispatches supported city-status events before carry");
  // Qin victory dispatches 20 to one city, then 19 and 21 to another.
  auto qin=old;
  auto& events=*qin.scenarioMessages;
  events.count=3;
  events.records[1][96]=19;events.records[1][40]=0;
  events.records[2]=events.records[1];events.records[2][96]=21;
  events.records[2][40]=0x80;events.records[2][41]=1;events.records[2][42]=0;
  auto& target=qin.buildingContext->trade->partners[4];
  target.enabled=1;target.blocked=8;
  auto invalid=qin;invalid.scenarioMessages->records[2][28]=22;
  need(!originalCampaignProceedCityStatus(invalid)&&invalid.buildingContext->trade->partners[4].enabled==1&&
       invalid.scenarioMessages->records[1][40]==0,"invalid later victory target rolls back earlier city event");
  need(originalCampaignProceedCityStatus(qin)&&qin.buildingContext->trade->partners[4].enabled==0&&
       qin.buildingContext->trade->partners[4].blocked==12&&detail::u32(qin.scenarioMessages->records[2].data()+40)==0x20004,
       "Qin city events disable a partner and block access in record order");
  auto relation=old;relation.scenarioMessages->count=2;
  relation.buildingContext->statistics.emplace();relation.buildingContext->statistics->currentFaction=0;
  auto& grid=relation.buildingContext->trade->partners;
  grid[3].faction=3;grid[3].kind=2;grid[3].enabled=1;grid[3].blocked=4;
  grid[3].relationship=1;grid[3].relations[0].state=grid[0].relations[3].state=1;
  grid[3].relations[0].previousState=grid[0].relations[3].previousState=1;
  grid[3].relations[0].annualFlag=grid[0].relations[3].annualFlag=1;
  auto& rows=relation.scenarioMessages->records;
  rows[0][40]=0;rows[0][96]=20;rows[1]=rows[0];rows[1][96]=9;
  auto refused=relation;refused.buildingContext->trade->partners[3].blocked|=1;
  need(!originalCampaignProceedCityStatus(refused)&&refused.buildingContext->trade->partners[3].blocked==5&&
       refused.scenarioMessages->records[0][40]==0&&refused.buildingContext->trade->partners[3].relations[0].state==1,
       "unsupported diplomatic branch rolls back earlier pending event");
  auto unchanged=relation;unchanged.buildingContext->trade->partners[3].relations[0].state=2;
  need(originalCampaignProceedCityStatus(unchanged)&&unchanged.buildingContext->trade->partners[3].blocked==0&&
       unchanged.buildingContext->trade->partners[3].relations[0].state==2&&
       unchanged.buildingContext->trade->partners[0].relations[3].state==1&&
       detail::u32(unchanged.scenarioMessages->records[1].data()+40)==0x20004,
       "nonmatching relation state completes without a diplomatic transition");
  auto self=relation;self.scenarioMessages->records[1][28]=0;
  need(!originalCampaignProceedCityStatus(self)&&self.scenarioMessages->records[0][40]==0&&
       self.buildingContext->trade->partners[3].blocked==4,"self-target relation event refuses atomically");
  need(originalCampaignProceedCityStatus(relation)&&grid[3].blocked==0&&grid[3].relationship==0&&
       grid[3].relations[0].state==0&&grid[0].relations[3].state==0&&
       grid[3].relations[0].previousState==0&&grid[0].relations[3].previousState==0&&
       grid[3].relations[0].annualFlag==0&&grid[0].relations[3].annualFlag==0&&
       detail::u32(rows[1].data()+40)==0x20004,
       "Qin relation event resets both sides after the earlier unblock");
  auto hidden=old;hidden.scenarioMessages->count=1;hidden.scenarioMessages->records[0][96]=21;
  hidden.buildingContext->trade->partners[3].kind=6;
  need(originalCampaignProceedCityStatus(hidden)&&hidden.buildingContext->trade->partners[3].blocked==0,
       "completed pending event leaves kind-six city unchanged");
  old.scenarioMessages->records[0][40]=0;old.scenarioMessages->records[0][96]=99;old.buildingContext->trade->partners[3].blocked=4;
  need(!originalCampaignProceedCityStatus(old)&&old.buildingContext->trade->partners[3].blocked==4,"unbound proceed event preserves outgoing state");
  empire[marker]=0;need(!originalCampaignRandomSeeds(empire),"missing mission dump marker refuses RNG seeds");}
 {OriginalTerrainState terrain;terrain.fertility.assign(terrain.cells,100);terrain.gEAC3F0.assign(terrain.cells,7);
  need(!originalCampaignInitializeCropQuality(terrain,0)&&!originalCampaignInitializeCropQuality(terrain,229),"invalid crop quality rectangle refuses");
  const size_t center=113*228+113;terrain.fertility[center]=37;
  need(originalCampaignInitializeCropQuality(terrain,2)&&terrain.gEAC3F0[center]==30&&
       terrain.gEAC3F0[center+1]==65&&terrain.gEAC3F0[center-1]==7,"crop quality initializes centered rectangle and preserves outside");}
 { // A complete authored EmpireLoader1: two visible places, one sea route.
  using namespace emperor::file_io::research;
  OriginalCampaignMission m;
  constexpr size_t lists=4+1760+88+88+1320, scenario=lists+10*6+2, marker=scenario+1479;
  auto& e=m.empirePayload;e.resize(marker+14+2+150*263+4);e[0]=3;e[2]=4;
  for(unsigned i=0;i<10;++i)e[lists+i*6]=1;
  e[scenario-2]=2;e[scenario]=6;put(e,marker,0x737);e[marker+12]=3;e[marker+14]=2;
  for(unsigned i=0;i<150;++i)e[marker+16+i*263]=9;
  const size_t trailer=e.size();e.resize(trailer+37);e[trailer+11]=e[trailer+29]=1;e[trailer+31]=3;put(e,trailer+33,2);
  const auto addFields=[&](const auto& fields){for(const auto& f:fields)e.resize(e.size()+f.bytes);};
  for(unsigned i=0;i<2;++i){e.insert(e.end(),{2,0});for(const auto& f:empire2_fields){
    const size_t field=e.size();e.resize(field+f.bytes);
    if(f.receiver_offset==4||f.receiver_offset==5)e[field]=1;
    if(f.receiver_offset==28)e[field]=uint8_t(i);}}
  for(unsigned i=0;i<22;++i){e.insert(e.end(),{15,0});addFields(empire_grid15_pre);
    for(unsigned j=0;j<22;++j){e.insert(e.end(),{5,0});addFields(empire_grid_child5_fields);}addFields(empire_grid15_post);}
  append(e,0);append(e,0x818);e.resize(e.size()+0x2260);const size_t routes=e.size();
  e.resize(routes+232*0x144+0x94);auto* r=e.data()+routes+0x144;r[0x13e]=1;r[0x140]=r[0x141]=2;r[0x142]=1;
  m.mapPayload.resize(56+1479);m.mapPayload[56]=6;m.scenario.resize(1479);m.scenario[0]=6;
  m.scenario[1375+2]=2;m.scenario[1413+2]=12;m.faction=1;
  OriginalBuildingUpdateContext::Trade old;old.partners[0].alive=1;old.partners[0].reserves[4]=4;old.partners[0].traders[1]=71;
  for(auto& partner:old.partners)partner.relations[1].state=1;
  old.partners[1].faction=1;old.partners[1].kind=2;old.partners[1].enabled=1;
  const auto next=originalCampaignTradeStart(m,old,2);
  need(next&&next->production[2]&&next->trade.partners[1].quota[2]==12&&next->trade.partners[1].kind==0&&
       next->trade.partners[0].kind==2&&next->trade.partners[0].sea&&next->trade.partners[0].reserves[0]==12&&
       next->trade.partners[0].traders[1]==0&&next->trade.partners[0].access.placeVisible==1&&next->trade.partners[2].access.placeVisible==0&&old.partners[0].traders[1]==71,"campaign trade carries the old grid and applies the new mission");
  auto neutral=old;auto& d=neutral.partners[0].relations[1];auto& reverse=neutral.partners[1].relations[0];
  d.state=0;d.previousState=2;d.annualFlag=1;reverse.state=1;reverse.previousState=2;reverse.annualFlag=1;
  const auto reset=originalCampaignTradeStart(m,neutral,2);
  need(reset&&reset->trade.partners[0].relations[1].state==0&&reset->trade.partners[1].relations[0].state==0&&
       reset->trade.partners[0].relations[1].previousState==0&&reset->trade.partners[1].relations[0].previousState==0&&
       reset->trade.partners[0].relations[1].annualFlag==0&&reset->trade.partners[1].relations[0].annualFlag==0&&
       neutral.partners[0].relations[1].previousState==2,"campaign trade resets neutral relations on both sides without mutating the source");
  auto vassal=old;
  vassal.partners[0].relations[1].state=2;
  vassal.partners[0].blocked=1;
  vassal.partners[2].alive=1;
  vassal.partners[2].relations[0].state=2;
  vassal.partners[2].relations[0].war=2;
  const auto carried=originalCampaignTradeStart(m,vassal,2);
  need(carried&&carried->trade.partners[0].relations[1].war==1&&carried->trade.partners[1].relations[0].war==2&&
       carried->trade.partners[0].blocked==1&&carried->trade.partners[0].relationship==1&&
       carried->trade.partners[2].relations[0].state==1&&carried->trade.partners[2].relations[0].war==0&&
       vassal.partners[0].relations[1].war==0,"481DF4 restores directional vassal states and reconciles other cities");
  e.pop_back();need(!originalCampaignTradeStart(m,old,2),"truncated route table fails before city publication");}
 {constexpr size_t scenario=1479,events=2+150*263+4,start=4688;Bytes settings(start+10*(scenario+events)+27374,0);
  settings[0]=16;for(unsigned i=0;i<10;++i){const size_t p=start+i*(scenario+events);settings[p]=6;settings[p+scenario]=2;
   for(unsigned k=0;k<150;++k)settings[p+scenario+2+k*263]=9;}
  put(settings,start+18,1234);settings[start+1031]=1;const size_t tail=start+10*(scenario+events);
  settings[tail+24592]=1;settings[tail+24702]=2;settings[tail+27354]=3;
  auto source=pak({settings,b,payload});auto mission=originalCampaignMission(source,0);
  need(mission&&mission->mapPart==2&&mission->empirePayload==b&&mission->populationFlags[0]==1&&mission->popupMode==2&&mission->faction==3&&mission->scenario[1031]==1&&word(mission->scenario,18)==1234&&
       parseOriginalMapPayload(mission->mapPayload).terrain.flags==parseOriginalMapPayload(payload).terrain.flags,
       "campaign mission binds authored scenario and footer-selected city");
  auto finance=originalCampaignFinanceStart(mission->scenario,0);need(finance&&finance->treasury==1851&&finance->year==0&&
       !originalCampaignFinanceStart(mission->scenario,5),"campaign finance applies bounded difficulty percentage");
  auto negative=mission->scenario;put(negative,18,0xffffffffu);negative[2]=0xff;negative[3]=0xff;
  finance=originalCampaignFinanceStart(negative,0);need(finance&&finance->treasury==-1&&finance->year==-1,"campaign finance uses signed truncation and year");
  OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);c.populationTotal=999;c.treasury=999;
  c.houseRegistry=OriginalBuildingUpdateContext::HouseRegistry{999,{45,15,0,3}};
  need(originalCampaignBindFreshPopulation(*mission,2,c)&&!c.houseRegistry&&*c.populationTotal==0&&*c.treasury==1234&&c.accounting->taxRate==9&&
       c.accounting->wages==30&&c.labor->sentiment==60&&c.cycleTail->healthTarget==80&&c.statistics->currentFaction==3&&
       c.cityEmployment->rows[0].priority==3&&c.cityEmployment->rows[9].priority==0,"fresh population resets old city and applies campaign settings");
  auto bad=*mission;bad.faction=255;need(!originalCampaignBindFreshPopulation(bad,2,c)&&*c.treasury==1234,"invalid population faction publishes no partial reset");
  Bytes mapScenario(56+1479,0);mapScenario[56]=6;mapScenario[56+632]=2;put(mapScenario,56+704,7);mapScenario[56+794]=11;mapScenario[56+905]=9;
  constexpr size_t empireGoal=4+1760+88+88+1320;auto& empire=mission->empirePayload;
  empire.assign(empireGoal+60+2+1479+14+2+150*263+4,0);empire[0]=3;empire[2]=4;
  for(unsigned n=0;n<10;++n)empire[empireGoal+6*n]=1;const size_t empireMission=empireGoal+60;
  empire[empireMission]=2;empire[empireMission+2]=6;empire[empireMission+2+1460]=1;
  empire[empireMission+2+1461]=1;empire[empireMission+2+1463]=1;empire[empireMission+2+1464]=1;empire[empireMission+2+1466]=1;
  empire[empireMission+2+1467]=1;const size_t empireMarker=empireMission+2+1479;
  put(empire,empireMarker,0x737);empire[empireMarker+12]=3;empire[empireMarker+14]=2;
  for(unsigned n=0;n<150;++n)empire[empireMarker+16+n*263]=9;
  c.religion.emplace();c.religion->worship[0].entries[0].value=42;c.religion->previousRating=7;
  need(originalCampaignBindMapScenario(mapScenario,*mission,c)&&*c.engineRegion==2&&*c.scenarioFoodOverride==7&&c.academyPaperEnabled==9&&*c.scenarioPartnerConflict==1&&c.roadEndpoints->at(0)==11&&
       c.religion->worship[0].enabled&&c.religion->worship[1].enabled&&!c.religion->worship[2].enabled&&c.religion->worship[3].enabled&&
       c.religion->scenarioEnabled[0]==1&&c.religion->worship[0].entries[0].value==42&&c.religion->previousRating==7,
       "map entry uses nested empire religion flags and preserves other religious state");
  const auto startup=originalCampaignEmpireStartupData(empire);const auto flags=originalCampaignReligionFlags(startup->scenario);
  need(flags&&flags->worship==std::array<uint8_t,4>{1,1,0,1},"Scenario6 nested version1 selects four religion flags");
  auto malformed=startup->scenario;malformed[1461]=2;need(!originalCampaignReligionFlags(malformed),"unknown nested religion version refuses");
  Bytes first(1479,0);first[0]=6;first[14]=3;first[16]=4;
  OriginalBuildingUpdateContext::Religion legacy;legacy.scenarioEnabled[4]=3;legacy.scenarioEnabled[6]=4;
  legacy.worship[0].entries[0].value=42;legacy.previousRating=7;
  need(originalCampaignRepairLegacyReligion(legacy,first,*flags)&&legacy.worship[3].enabled&&legacy.scenarioEnabled[0]==1&&
       legacy.worship[0].entries[0].value==42&&legacy.previousRating==7,"proven corrupt legacy PAK signature repairs flags only");
  legacy.scenarioEnabled[4]=3;legacy.scenarioEnabled[6]=4;legacy.worship[1].enabled=true;
  need(!originalCampaignRepairLegacyReligion(legacy,first,*flags)&&legacy.worship[1].enabled,
       "a changed legacy flag signature is preserved");
  need(!originalCampaignMission(source,1),"missing selected footer slot refuses");
  settings[start+scenario+2]=8;need(!originalCampaignMission(pak({settings,b,payload}),0),"unsupported event record refuses campaign mission");
  Bytes saved(1479,0);saved[0]=6;saved[1031]=2;const std::string stem="Authored campaign";
  std::copy(stem.begin(),stem.end(),saved.begin()+1112);const auto identity=originalSavedCampaignIdentity(saved,28);
  need(identity&&identity->currentMission==1&&identity->relativePath=="Campaigns/"+stem+".pak","saved scenario supplies campaign identity and current mission");
  saved[1112]='/';need(!originalSavedCampaignIdentity(saved,28),"campaign stem cannot escape its source directory");}
 need(result.status==OriginalPakStatus::Loaded&&result.parts.size()==3,"complete PAK framing");
 need(!result.parts[0].cityCandidate&&!result.parts[1].cityCandidate&&result.parts[2].cityCandidate,"roles separate settings/empire from city signature");
 const auto& map=result.parts[2].map;
 need(map.status==OriginalMapStatus::LoadedTerrain&&map.terrain.activeSide==84&&map.terrain.flags[114*228+114]==0x80000040,"shared city parser preserves unsigned original terrain");
 need(map.cellLayers&&map.cellLayers->valid()&&map.cellLayers->objects.back()==(51983u|0x80000000u)&&map.cellLayers->mapperRandom[256]==0,"complete existing raw layers reused");
 need(!result.parts[2].surfaceState,"short numerical city cannot invent missing surface fields");
 auto completeCity=payload;completeCity.resize(OriginalTerrainState::flatEnd);put(completeCity,OriginalTerrainState::imageOffset+4*(114*228+114),3u<<14);
 auto surfacePackage=decodeOriginalPak(pak({a,completeCity}));
 need(surfacePackage.status==OriginalPakStatus::Loaded&&surfacePackage.parts[1].surfaceState&&surfacePackage.parts[1].surfaceState->image[114*228+114]==(3u<<14)&&surfacePackage.parts[1].surfaceState->terrain==surfacePackage.parts[1].map.terrain.flags,"full embedded MAP surface fields bind the same numerical terrain");
 need(map.frames>1&&map.decodedBytes==payload.size()&&result.decodedBytes==payload.size()+a.size()+b.size(),"all compressed frames and decoded lengths counted");
 const size_t footer=bytes.size()-68;const uint32_t third=word(bytes,footer+12);auto ghost=pak({a,b,payload},{third+13});
 need(decodeOriginalPak(ghost).status==OriginalPakStatus::Loaded,"count-excluded interior offset never selected");put(ghost,ghost.size()-68+52,2);
 need(decodeOriginalPak(ghost).status==OriginalPakStatus::InvalidContainer&&decodeOriginalPak(ghost).parts.empty(),"same interior offset declared active fails without partial city");
 const uint32_t inner=third+12+word(bytes,third+4);auto validInactive=decodeOriginalPak(pak({a,b,payload},{inner}));
 need(validInactive.status==OriginalPakStatus::Loaded&&validInactive.parts.size()==3&&validInactive.parts[2].map.terrain.flags==map.terrain.flags,"inactive frame boundary cannot split a city");
 for(uint32_t n:{11u,0xffffffffu}){auto x=bytes;put(x,footer+52,n);need(decodeOriginalPak(x).status==OriginalPakStatus::InvalidContainer,"invalid last-slot index no fallback");}
 for(size_t off:{56u,60u,64u}){auto x=bytes;put(x,footer+off,0);need(decodeOriginalPak(x).status==OriginalPakStatus::UnsupportedContainer,"terminal profile required");}
 for(uint32_t off:{0u,1u,uint32_t(footer+1),0xffffffffu}){auto x=bytes;put(x,footer+8,off);need(decodeOriginalPak(x).status==OriginalPakStatus::InvalidContainer,"active pointer bounds strict");}
 auto reverse=bytes;put(reverse,footer+8,uint32_t(footer));need(decodeOriginalPak(reverse).status==OriginalPakStatus::InvalidContainer,"EOF cannot precede a later interior pointer");
 auto repeat=pak({a,b,payload},{third,uint32_t(footer)});put(repeat,footer+52,3);need(decodeOriginalPak(repeat).parts.size()==3,"duplicate and EOF active offsets are empty spans");
 auto corrupt=bytes;corrupt[footer-1]^=1;auto failed=decodeOriginalPak(corrupt);need(failed.status==OriginalPakStatus::InvalidContainer&&failed.parts.empty()&&failed.decodedBytes==0,"late checksum failure publishes no partial data");
 auto later=pak({a,b,payload,Bytes{'b','a','d'}});later[later.size()-69]^=1;need(decodeOriginalPak(later).parts.empty(),"earlier valid city withheld on later noncity corruption");
 for(int kind=0;kind<4;++kind){auto x=bytes;if(kind==0)x.resize(3);if(kind==1)x.pop_back();if(kind==2)x.push_back(0);if(kind==3)x[0]=0;need(decodeOriginalPak(x).status!=OriginalPakStatus::Loaded,"truncated/header/trailing bytes not accepted");}
 auto shortCity=payload;shortCity.resize(88);auto partial=decodeOriginalPak(pak({a,b,shortCity}));need(partial.status==OriginalPakStatus::Loaded&&partial.parts[2].cityCandidate&&partial.parts[2].map.status==OriginalMapStatus::InvalidGrid,"complete framed but incompatible city explicitly distinct");
 auto tooLargeChunk=bytes;put(tooLargeChunk,12,32769);need(decodeOriginalPak(tooLargeChunk).status==OriginalPakStatus::BudgetExceeded,"existing per-frame budget retained");
 auto tooManyFrames=pak({Bytes(8u*1024u*1024u+1)});need(decodeOriginalPak(tooManyFrames).status==OriginalPakStatus::BudgetExceeded,"existing frame/decoded budget retained");
 auto totalBudget=pak(std::vector<Bytes>(5,Bytes(8u*1024u*1024u)));need(decodeOriginalPak(totalBudget).status==OriginalPakStatus::BudgetExceeded&&decodeOriginalPak(totalBudget).parts.empty(),"32MiB aggregate package budget retained");
 auto maximum=decodeOriginalPak(pak(std::vector<Bytes>(12,Bytes{1})));need(maximum.status==OriginalPakStatus::Loaded&&maximum.parts.size()==12,"maximum active offset index accepted");
 need(decodeOriginalPak(pak({})).status==OriginalPakStatus::InvalidContainer,"empty framed body rejected");
 auto rootPath=std::filesystem::temp_directory_path()/("emperor-pak-self-"+std::to_string(getpid()));need(std::filesystem::create_directory(rootPath),"fresh authored root");std::filesystem::create_directories(rootPath/"Cities");std::filesystem::create_directories(rootPath/"Campaigns");
 auto loose=framed(payload);loose.insert(loose.begin(),{0xaa,0xba,0xdc,0xfe});write(rootPath/"Cities/own.map",loose);write(rootPath/"Campaigns/own.PAK",bytes);
 auto root=ResourceRoot::fromAbsolute(rootPath.string());auto catalog=enumerateOriginalMapSources(root);
 need(catalog.complete&&catalog.looseMaps==1&&catalog.pakFiles==1&&catalog.completePaks==1&&catalog.cityCandidates==1&&catalog.cityMaps==1&&catalog.sources.size()==3,"catalog contains loose map, package summary and embedded city");
 need(catalog.sources[0].label=="Cities/own.map"&&catalog.sources[2].label.find("包内城市 1")!=std::string::npos,"existing loose labels retained; package city label distinct");
 need(originalMapSourceMatches(catalog.sources,"OWN.MAP")==std::vector<size_t>{0},"source filter folds ASCII case without replacing source identities");
 need(originalMapSourceMatches(catalog.sources,"包内城市")==std::vector<size_t>{2},"source filter keeps literal UTF8 package-city labels");
 need(originalMapSourceMatches(catalog.sources,"").size()==catalog.sources.size()&&originalMapSourceMatches(catalog.sources,"absent").empty(),"empty filter restores all sources and missing filter invents none");
 auto selected=loadOriginalMapSource(root,catalog.sources[2]);need(selected.map.terrain.flags==map.terrain.flags&&selected.map.cellLayers->objects==map.cellLayers->objects,"actual source selection reloads and parses original same city values");
 auto summary=loadOriginalMapSource(root,catalog.sources[1]);need(summary.packageSummary&&!summary.map.terrain.valid()&&summary.sourceInfo.find("3 个分段")!=std::string::npos,"package summary never displays a stale city");
 auto invalid=catalog.sources[2];invalid.partIndex=0;need(!loadOriginalMapSource(root,invalid).map.terrain.valid(),"noncity part cannot become city by caller request");invalid.partIndex=99;need(!loadOriginalMapSource(root,invalid).map.terrain.valid(),"stale part index rejected");invalid.relativePath="../outside.pak";need(!loadOriginalMapSource(root,invalid).map.terrain.valid(),"source cannot escape selected root");
 write(rootPath/"Campaigns/own.PAK",corrupt);need(!loadOriginalMapSource(root,catalog.sources[2]).map.terrain.valid(),"changed corrupt package clears prior valid selection");
 {
  auto shared=pak({Bytes{16,0},b,payload},{third,uint32_t(footer)});
  // Two active slots address the same map. The final active slot points at EOF.
  const size_t tail=shared.size()-68;
  put(shared,tail+16,word(shared,tail+12));put(shared,tail+20,uint32_t(tail));put(shared,tail+52,3);
  write(rootPath/"Campaigns/own.PAK",shared);
  auto missions=enumerateOriginalMapSources(root);
  need(missions.sources.size()==4&&missions.sources[2].mission==0&&missions.sources[3].mission==1&&
       missions.sources[2].partIndex==missions.sources[3].partIndex,"reused map has distinct mission selections");
  auto stale=missions.sources[3];stale.mission=2;
  need(!loadOriginalMapSource(root,stale).map.terrain.valid()&&loadOriginalMapSource(root,missions.sources[3]).map.terrain.valid(),
       "reload verifies the selected mission still addresses this MAP");
  write(rootPath/"Campaigns/own.PAK",corrupt);
 }
 auto rejected=enumerateOriginalMapSources(root);need(rejected.complete&&rejected.pakFiles==1&&rejected.completePaks==0&&rejected.sources.size()==2,"failed package still has explicit summary, no partial city entries");
 std::filesystem::create_symlink(rootPath/"Campaigns/own.PAK",rootPath/"Campaigns/alias.pak");auto alias=enumerateOriginalMapSources(root);need(!alias.complete&&alias.sources.empty(),"duplicate canonical file alias refuses catalog");
 std::filesystem::remove(rootPath/"Campaigns/alias.pak");std::filesystem::create_symlink("/etc/hosts",rootPath/"Campaigns/escape.pak");auto escaped=enumerateOriginalMapSources(root);need(!escaped.complete&&escaped.sources.empty(),"outside-root package symlink refused");
 need(!enumerateOriginalMapSources(ResourceRoot{}).complete,"no implicit data root");std::filesystem::remove_all(rootPath);
 std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"authored\":true,\"original_data\":"<<(testedCorpus?"true":"false")<<"}\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}
