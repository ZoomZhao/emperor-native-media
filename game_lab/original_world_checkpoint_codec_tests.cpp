// SPDX-License-Identifier: MIT
#include "original_world_checkpoint_test_fixture.hpp"
#include "original_campaign_legacy_diplomacy.hpp"
using namespace game_lab;using namespace game_lab::world_test;
namespace {
void representedCases(){
 {auto app=std::make_unique<OriginalAppWorld>();app->world=fixture();
  auto& context=app->world.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
  app->pendingFireNotices=1;
  std::string error;const auto saved=encodeOriginalAppWorld(*app,error);need(bool(saved),error.c_str());
  context.lastFireLocation=std::pair<int,int>{18,31};context.fireLocationSerial=7;
  need(encodeOriginalAppWorld(*app,error)==saved,"the live event locator must not change checkpoint bytes");
  const auto loaded=decodeOriginalAppWorld(*saved,error);
  need(loaded&&loaded->pendingFireNotices==1&&loaded->world.city.buildingContext&&
       !loaded->world.city.buildingContext->lastFireLocation&&!loaded->world.city.buildingContext->fireLocationSerial,
       "the pending popup survives a reload without a stale event coordinate");}
 {using namespace original_world_codec_detail;
  auto app=std::make_unique<OriginalAppWorld>();app->world=fixture();
  auto& state=app->world.city.figures;std::string error;
  const auto old=encodeOriginalAppWorld(*app,error);need(bool(old),error.c_str());
  for(CityStockpiles pair:{CityStockpiles{true,false},CityStockpiles{false,true},CityStockpiles{true,true}}){
    state.stockpiles=pair;app->world.continuation.initialFigures->stockpiles=pair;
    const auto encoded=encodeOriginalAppWorld(*app,error);need(bool(encoded),error.c_str());
    const auto restored=decodeOriginalAppWorld(*encoded,error);
    need(restored&&restored->world.city.figures.stockpiles==pair&&
        restored->world.continuation.initialFigures->stockpiles==pair,"independent App stockpiles survive reload");
    need(!encodeOriginalWorldCheckpoint(app->world,error),"v1 may not lose active orders");
  }
  for(unsigned bits=0;bits<32;++bits){
    CityStockpiles goods{bool(bits&1),bool(bits&2)},food{bool(bits&4),bool(bits&8)};
    auto& start=*app->world.continuation.initialFigures;
    start.silkStockpiled=state.silkStockpiled=bool(bits&16);start.stockpiles=state.stockpiles=goods;start.foodStockpiles=state.foodStockpiles=food;
    Writer wire;wire.v2=true;worldExtra(wire,state);
    need(uint8_t(wire.bytes.front())==(bits>=16?32:bits>=4?31:bits?30:29),"stockpile field counts preserve both old forms");
    const auto bytes=encodeOriginalAppWorld(*app,error);need(bool(bytes),error.c_str());
    const auto restored=decodeOriginalAppWorld(*bytes,error);
    need(restored&&restored->world.city.figures.stockpiles==goods&&restored->world.city.figures.foodStockpiles==food&&
         restored->world.continuation.initialFigures->foodStockpiles==food&&
         restored->world.city.figures.silkStockpiled==bool(bits&16)&&
         restored->world.continuation.initialFigures->silkStockpiled==bool(bits&16)&&encodeOriginalAppWorld(*restored,error)==bytes,
         "all five commodity flags independently round trip");
    if(bits>=4)need(!encodeOriginalWorldCheckpoint(app->world,error),"v1 cannot discard food holds");
  }
  auto& initial=*app->world.continuation.initialFigures;
  for(unsigned bits=1;bits<4;++bits){
    initial.finishedHolds=state.finishedHolds=bits<<22;
    Writer extra;extra.v2=true;worldExtra(extra,state);
    need(uint8_t(extra.bytes.front())==33,"new finished holds append just one v2 record field");
    const auto encoded=encodeOriginalAppWorld(*app,error);need(bool(encoded),error.c_str());
    const auto loaded=decodeOriginalAppWorld(*encoded,error);
    need(loaded&&loaded->world.city.figures.finishedHolds==state.finishedHolds&&
         loaded->world.continuation.initialFigures->finishedHolds==state.finishedHolds&&
         encodeOriginalAppWorld(*loaded,error)==encoded,"both finished holds round trip alongside all older holds");
    need(!encodeOriginalWorldCheckpoint(app->world,error),"v1 refuses active holds");
    if(bits==1)for(unsigned n=0;n<32;++n){
      if(cityFinishedHoldBit(n))continue;
      auto wire=extra.bytes;
      wire[wire.size()-4+n/8]|=char(1u<<(n%8));
      Reader read(wire);read.v2=true;bool refused=false;
      try{OriginalFigureUpdateContext bad;worldExtra(read,bad);}catch(const Failure&){refused=true;}
      need(refused,"any unbound bit, including a duplicate legacy resource, invalidates the entire field");
    }
  }
  initial.finishedHolds=0;
  need(!encodeOriginalAppWorld(*app,error)&&error=="world_app_stockpile_alias","contradictory finished holds refused");
  initial.finishedHolds=state.finishedHolds=1u<<14;
  need(!encodeOriginalAppWorld(*app,error),"unbound raw lacquer cannot be serialized as a finished order");
  initial.finishedHolds=state.finishedHolds=0;
  app->world.continuation.initialFigures->silkStockpiled=false;
  need(!encodeOriginalAppWorld(*app,error)&&error=="world_app_stockpile_alias","contradictory silk order refused");
  Writer silkWire;silkWire.v2=true;worldExtra(silkWire,state);silkWire.bytes.back()=2;
  Reader silkRead(silkWire.bytes);silkRead.v2=true;bool badSilk=false;
  try{OriginalFigureUpdateContext bad;worldExtra(silkRead,bad);}catch(const Failure&){badSilk=true;}
  need(badSilk,"invalid silk hold bit refused");state.silkStockpiled=false;
  app->world.continuation.initialFigures->foodStockpiles={};
  need(!encodeOriginalAppWorld(*app,error)&&error=="world_app_stockpile_alias","contradictory food order refused");
  Writer foodWire;foodWire.v2=true;worldExtra(foodWire,state);foodWire.bytes.back()=2;
  Reader foodRead(foodWire.bytes);foodRead.v2=true;bool badFood=false;
  try{OriginalFigureUpdateContext bad;worldExtra(foodRead,bad);}catch(const Failure&){badFood=true;}
  need(badFood,"invalid food hold bit refused");state.foodStockpiles={};
  app->world.continuation.initialFigures->stockpiles={};
  need(!encodeOriginalAppWorld(*app,error)&&error=="world_app_stockpile_alias","contradictory stockpile refused");
  Writer w;w.v2=true;worldExtra(w,state);w.bytes.back()=2;Reader r(w.bytes);r.v2=true;
  bool refused=false;try{OriginalFigureUpdateContext bad;worldExtra(r,bad);}catch(const Failure&){refused=true;}
  need(refused,"invalid stockpile bit refused");
  state.stockpiles={};app->world.continuation.initialFigures->stockpiles={};
  initial.finishedHolds=state.finishedHolds=cityFinishedHoldBit(23);
  need(!encodeOriginalWorldCheckpoint(app->world,error),"v1 must not silently drop a stand-alone finished hold");
  initial.finishedHolds=state.finishedHolds=0;
  Writer legacy;legacy.v2=true;worldExtra(legacy,state);
  need(uint8_t(legacy.bytes.front())==29&&old==encodeOriginalAppWorld(*app,error),"clearing final hold restores canonical legacy bytes");}
 {auto app=std::make_unique<OriginalAppWorld>();
  app->world=fixture();app->campaign=OriginalCampaignIdentity{"Campaigns/authored.pak",1};
  app->world.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
  auto& city=*app->world.city.buildingContext;
  city.previousYearProduction[26]=100;city.dispatchedProduction[26]=200;
  app->world.city.activeGoals=std::vector<OriginalScenarioGoal>{
     {OriginalScenarioGoal::Kind::YearlyProduction,26,400,400}};
  std::string error;const auto encoded=encodeOriginalAppWorld(*app,error);
  need(bool(encoded),error.c_str());
  const auto restored=decodeOriginalAppWorld(*encoded,error);need(bool(restored),error.c_str());
  const auto& result=restored->world.city;
  need(result.activeGoals&&result.activeGoals->size()==1&&
       result.activeGoals->front().kind==OriginalScenarioGoal::Kind::YearlyProduction&&
       result.activeGoals->front().selector==26&&result.activeGoals->front().target==400&&
       result.activeGoals->front().current==400&&result.buildingContext&&
       result.buildingContext->previousYearProduction[26]==100&&result.buildingContext->dispatchedProduction[26]==200,
       "earned jade goal survives cold App checkpoint independently of present and previous production");}
 {using namespace original_world_codec_detail;
  // Storage identity only: a non-default field surviving the wire is not
  // evidence that dispatch or pickup implements the corresponding policy.
  OriginalFigureBuildingLink market;market.type=59;market.alive=1;
  const auto roundTrip=[&](){
      Writer w;w.v2=true;w.value(market);Reader r(w.bytes);r.v2=true;
      OriginalFigureBuildingLink restored;r.value(restored);
      need(restored.marketQuality==market.marketQuality&&restored.marketFoodGrade==market.marketFoodGrade&&
           restored.marketFoodPolicy==market.marketFoodPolicy,"market quality and food controls survive v2 independently");
  };
  market.marketQuality=0;roundTrip();
  market.marketQuality=25;market.marketFoodGrade=2;market.marketFoodPolicy=3;roundTrip();
  {Writer before;before.v2=true;before.value(market);
   market.marketPendingFoods=1u<<5;market.marketServedFoods=1u<<4;
   Writer after;after.v2=true;after.value(market);
   need(before.bytes==after.bytes,"live dish names must not change the v2 market record");
   Reader reader(after.bytes);reader.v2=true;OriginalFigureBuildingLink fresh;reader.value(fresh);
   need(!fresh.marketPendingFoods&&!fresh.marketServedFoods&&fresh.marketQuality==25&&
        fresh.marketFoodGrade==2&&fresh.marketFoodPolicy==3,"cold market loses only menu observations");}
  market.marketFoodGrade.reset();market.marketFoodPolicy=2;roundTrip();
  market.type=60;market.marketQuality.reset();market.marketFoodGrade=1;market.marketFoodPolicy=5;roundTrip();}
 {using namespace original_world_codec_detail;OriginalBuildingUpdateContext::Trade::Partner old;
  Writer w;w.v2=true;w.value(old);Reader r(w.bytes);r.v2=true;decltype(old) restored;r.value(restored);
  need(!restored.cashGiftDivisor,"old partner checkpoint retains unknown cash gift divisor");
  old.cashGiftDivisor=3;Writer nw;nw.v2=true;nw.value(old);Reader nr(nw.bytes);nr.v2=true;nr.value(restored);
  need(restored.cashGiftDivisor==3,"cash gift divisor survives a cold checkpoint");
  bool refused=false;try{Writer legacy;legacy.value(old);}catch(const Failure&){refused=true;}
  need(refused,"legacy checkpoint cannot discard the cash gift divisor");
  old.cashGiftDivisor=0;refused=false;try{Writer legacy;legacy.value(old);}catch(const Failure&){refused=true;}
  need(refused,"legacy checkpoint cannot turn a known zero divisor into unknown");}
 {using namespace original_world_codec_detail;OriginalFigureSavedServices old;
  Writer w;w.v2=true;w.value(old);Reader r(w.bytes);r.v2=true;OriginalFigureSavedServices loaded;r.value(loaded);
  need(!loaded.traderLedgerCursor,"legacy checkpoint retains an unknown trader cursor");
  old.traderLedgerCursor=0;Writer next;next.v2=true;next.value(old);Reader nr(next.bytes);nr.v2=true;nr.value(loaded);
  need(loaded.traderLedgerCursor==0,"known zero trader cursor survives a cold checkpoint");
  old.traderLedgerCursor=99;Writer end;end.v2=true;end.value(old);Reader er(end.bytes);er.v2=true;er.value(loaded);
  need(loaded.traderLedgerCursor==99,"trader cursor preserves the last ring slot");
  bool refused=false;try{Writer legacy;legacy.value(old);}catch(const Failure&){refused=true;}
  need(refused,"v1 cannot silently discard a known trader cursor");}
 {using namespace original_world_codec_detail;OriginalFigure trader;trader.slot=23;trader.alive=1;trader.type=45;trader.traderLedgerIndex=7;
  bool refused=false;try{Writer legacy;legacy.value(trader);}catch(const Failure&){refused=true;}
  need(refused,"v1 explicitly refuses a live trader whose ledger index is unrepresented");
  trader.traderLedgerIndex=0;Writer zero;zero.value(trader);Reader zr(zero.bytes);OriginalFigure zeroTrader;zr.value(zeroTrader);
  need(zeroTrader.alive&&zeroTrader.type==45&&zeroTrader.traderLedgerIndex==0,"v1 retains a zero-state live trader");
  trader.alive=0;trader.traderLedgerIndex=7;refused=false;try{Writer dead;dead.value(trader);}catch(const Failure&){refused=true;}
  need(refused,"v1 explicitly refuses a dead trader slot with unrepresented transaction state");
  trader.alive=1;
  trader.traderLedgerIndex=7;
  Writer current;current.v2=true;current.value(trader);Reader r(current.bytes);r.v2=true;OriginalFigure loaded;r.value(loaded);
  need(loaded.alive&&loaded.type==45&&loaded.traderLedgerIndex==7,"v2 preserves the live trader ledger index");}
 {using namespace original_world_codec_detail;OriginalCombinedProcessInputs old;
  Writer w;w.v2=true;w.value(old);Reader r(w.bytes);r.v2=true;decltype(old) loaded;r.value(loaded);
  need(!loaded.diplomacyShortRoutes,"old process leaves diplomatic routes unknown");
  loaded.diplomacyShortRoutes.emplace().at(5)=3;Writer nw;nw.v2=true;nw.value(loaded);
  Reader nr(nw.bytes);nr.v2=true;decltype(old) restored;nr.value(restored);
  need(restored.diplomacyShortRoutes&&restored.diplomacyShortRoutes->at(5)==3,"bound diplomatic routes survive checkpoint");}
 {using namespace original_world_codec_detail;OriginalBuildingUpdateContext::Accounting old;
  Writer w;w.v2=true;w.value(old);Reader r(w.bytes);r.v2=true;decltype(old) restored;r.value(restored);
  need(!restored.diplomaticFeeRaised,"legacy account preserves unknown diplomatic fee state");
  restored.diplomaticFeeRaised=1;Writer newer;newer.v2=true;newer.value(restored);Reader nr(newer.bytes);nr.v2=true;decltype(old) loaded;nr.value(loaded);
  need(loaded.diplomaticFeeRaised==1&&!loaded.goodsWithdrawalSlot,"old diplomatic fee record preserves an unknown goods cursor");
  loaded.goodsWithdrawalSlot=300;Writer gift;gift.v2=true;gift.value(loaded);Reader gr(gift.bytes);gr.v2=true;gr.value(restored);
  need(restored.goodsWithdrawalSlot==300&&restored.diplomaticFeeRaised==1,"gift withdrawal cursor survives reload");
  bool refused=false;try{Writer legacy;legacy.value(loaded);}catch(const Failure&){refused=true;}
  need(refused,"legacy encoding refuses an active gift withdrawal cursor");}
 {auto target=std::make_unique<OriginalAppWorld>();auto prior=std::make_unique<OriginalAppWorld>();
  target->world=fixture();target->world.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
  target->world.city.buildingContext->trade.emplace();auto& q=target->world.city.buildingContext->trade->partners[5].relations[0].pendingRequests;
  need(!originalCampaignRestoreLegacyDiplomacy(*target,*prior,{},false)&&!q,"strict legacy diplomacy leaves unknown queue untouched");
  target->loadHypotheses=true;need(!originalCampaignRestoreLegacyDiplomacy(*target,*prior,{},true)&&!q,
       "missing predecessor evidence leaves unknown queue untouched");}
 // v1 keeps the frozen six-field layout; v2 adds stock only when present.
 {using namespace original_world_codec_detail;OriginalBuildingAnimationInputs old;
  Writer v1;v1.value(old);need(uint8_t(v1.bytes[0])==6,"v1 animation stays six fields");
  Reader legacy(v1.bytes);OriginalBuildingAnimationInputs restored;legacy.value(restored);
  need(!restored.stock,"v1 animation leaves stock unknown");Writer stable;stable.value(restored);
  need(stable.bytes==v1.bytes,"v1 animation field bytes round trip unchanged");
  Writer oldV2;oldV2.v2=true;oldV2.value(old);need(uint8_t(oldV2.bytes[0])==6,"old v2 animation remains six fields");
  restored.stock=100;bool refused=false;try{Writer invalid;invalid.value(restored);}catch(const Failure&){refused=true;}
  need(refused,"v1 refuses an unrepresentable stock field instead of dropping it");
  Writer next;next.v2=true;next.value(restored);Reader reader(next.bytes);reader.v2=true;
  OriginalBuildingAnimationInputs loaded;reader.value(loaded);
  need(uint8_t(next.bytes[0])==7&&loaded.stock==100,"v2 animation stock survives its optional seventh field");}
 {using namespace original_world_codec_detail;OriginalBuildingUpdateContext::Trade::Partner::Relation old;
  Writer w;w.v2=true;w.value(old);Reader r(w.bytes);r.v2=true;decltype(old) restored;r.value(restored);
  need(!restored.pendingRequests,"legacy relation leaves request queue unknown");
  restored.pendingRequests.emplace();restored.pendingRequests->at(32)=17;Writer newer;newer.v2=true;newer.value(restored);
  Reader rr(newer.bytes);rr.v2=true;decltype(old) loaded;rr.value(loaded);
  need(loaded.pendingRequests&&loaded.pendingRequests->at(32)==17,"diplomatic request queue survives checkpoint");}
 {using namespace original_world_codec_detail;OriginalFigure f;f.runtimeClass=OriginalFigureClass::Emissary;
  f.emissaryPayload={5,0x12345678};Writer w;w.v2=true;w.value(f);
  Reader r(w.bytes);r.v2=true;OriginalFigure restored;r.value(restored);
  need(restored.emissaryPayload==f.emissaryPayload,"emissary target and argument survive checkpoint");}
 {using namespace original_world_codec_detail;
  for(int count=7;count<=9;++count){OriginalFigure old;
   if(count>=8)old.palaceCompletedJobs=3;
   if(count>=9)old.emissaryPayload={5,17};
   Writer w;w.v2=true;worldExtra(w,old);need(uint8_t(w.bytes[0])==count,"old figure extension uses its historical length");
   Reader r(w.bytes);r.v2=true;OriginalFigure loaded;worldExtra(r,loaded);
   need(loaded.combatOpponent==0,"old figure extension defaults combat opponent to zero");
   Writer same;same.v2=true;worldExtra(same,loaded);need(same.bytes==w.bytes,"old figure extension bytes remain canonical");}
  OriginalFigure active;active.combatOpponent=42;Writer next;next.v2=true;worldExtra(next,active);
  Reader r(next.bytes);r.v2=true;OriginalFigure loaded;worldExtra(r,loaded);
  need(uint8_t(next.bytes[0])==10&&loaded.combatOpponent==42,"combat opponent survives the tenth field");
  bool refused=false;try{Writer legacy;legacy.value(active);}catch(const Failure&){refused=true;}
  need(refused,"v1 refuses an unrepresentable combat opponent");}
 // Menagerie animals (v2 evolving field 4 on OriginalBuildingUpdateInputs)
 // and visibleCityCount (v2 evolving field 6 on ResourceAccess) preserve
 // canonical legacy wire lengths when absent and round-trip when present.
 {using namespace original_world_codec_detail;
  OriginalBuildingUpdateInputs legacyInput;legacyInput.serialLowWord=7;legacyInput.sentimentFoodDelay=2;legacyInput.sentimentBuildingWeight=1;
  Writer w3;w3.v2=true;worldExtra(w3,legacyInput);need(uint8_t(w3.bytes[0])==3,"legacy building inputs extra retains three fields");
  Reader r3(w3.bytes);r3.v2=true;OriginalBuildingUpdateInputs loaded3;worldExtra(r3,loaded3);
  need(!loaded3.menagerieAnimals,"legacy 3-field building inputs leaves menagerie animals unknown");
  Writer same3;same3.v2=true;worldExtra(same3,loaded3);need(same3.bytes==w3.bytes,"legacy 3-field building inputs bytes remain canonical");
  OriginalBuildingUpdateInputs withAnimals=legacyInput;withAnimals.menagerieAnimals=std::array<uint8_t,9>{1,0,2,0,0,1,0,0,0};
  Writer w4;w4.v2=true;worldExtra(w4,withAnimals);need(uint8_t(w4.bytes[0])==4,"menagerie animals uses fourth evolving field");
  Reader r4(w4.bytes);r4.v2=true;OriginalBuildingUpdateInputs loaded4;worldExtra(r4,loaded4);
  need(loaded4.menagerieAnimals==withAnimals.menagerieAnimals,"menagerie animals survive v2 checkpoint");
  bool v1Refused=false;try{Writer v1;v1.value(withAnimals);}catch(const Failure&){v1Refused=true;}
  need(v1Refused,"v1 refuses non-empty menagerie animals instead of dropping them");
  OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess ra4;ra4.sourceGrid=3;
  Writer wra4;wra4.v2=true;worldFields(wra4,ra4);need(uint8_t(wra4.bytes[0])==4,"legacy 4-field ResourceAccess remains canonical");
  Reader rra4(wra4.bytes);rra4.v2=true;OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess lra4;worldFields(rra4,lra4);
  need(!lra4.placeVisible&&!lra4.visibleCityCount,"4-field ResourceAccess leaves visibility fields unknown");
  OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess ra5=ra4;ra5.placeVisible=1;
  Writer wra5;wra5.v2=true;worldFields(wra5,ra5);need(uint8_t(wra5.bytes[0])==5,"legacy 5-field ResourceAccess remains canonical");
  Reader rra5(wra5.bytes);rra5.v2=true;OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess lra5;worldFields(rra5,lra5);
  need(lra5.placeVisible==1&&!lra5.visibleCityCount,"5-field ResourceAccess leaves visibleCityCount unknown");
  Writer same5;same5.v2=true;worldFields(same5,lra5);need(same5.bytes==wra5.bytes,"5-field ResourceAccess bytes remain canonical");
  OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess ra6=ra5;ra6.visibleCityCount=3;
  Writer wra6;wra6.v2=true;worldFields(wra6,ra6);need(uint8_t(wra6.bytes[0])==6,"visibleCityCount uses sixth evolving field");
  Reader rra6(wra6.bytes);rra6.v2=true;OriginalBuildingUpdateContext::Trade::Partner::ResourceAccess lra6;worldFields(rra6,lra6);
  need(lra6.placeVisible==1&&lra6.visibleCityCount==3,"visibleCityCount survives v2 checkpoint");}
 // The original five-field trade bridge remains canonical, while an
 // uncommitted import expense survives a six-field checkpoint.
 {using namespace original_world_codec_detail;OriginalFigureTradeBridge old;old.treasuryAtPassStart=123;
  Writer w;w.v2=true;w.value(old);need(uint8_t(w.bytes[0])==5,"empty trade bridge retains five-field encoding");
  Reader r(w.bytes);r.v2=true;OriginalFigureTradeBridge restored;r.value(restored);
  need(restored.importExpense==0&&restored.treasuryAtPassStart==0,"legacy bridge restores zero expense and derived treasury snapshot");
  restored.importExpense=60;Writer x;x.v2=true;x.value(restored);
  Reader y(x.bytes);y.v2=true;OriginalFigureTradeBridge loaded;y.value(loaded);
  need(uint8_t(x.bytes[0])==6&&loaded.importExpense==60,"pending import expense survives the extension");}
 // The Fishing Quay's raft load rides building-link record 62. A v1 section
 // has no such field, so a non-empty load must refuse rather than vanish.
 {using namespace original_world_codec_detail;OriginalFigureSavedServices city;city.muggings={1,4};
  Writer v1;bool refused=false;try{v1.value(city);}catch(const Failure&){refused=true;}
  need(refused,"the earlier checkpoint format refuses live mugging counts");
  Writer v2;v2.v2=true;v2.value(city);Reader reader(v2.bytes);reader.v2=true;
  OriginalFigureSavedServices loaded;reader.value(loaded);need(loaded.muggings==city.muggings,"city mugging counts survive reload");}
 {using namespace original_world_codec_detail;OriginalFigureSavedServices old;
  Writer before;before.v2=true;before.value(old);Reader r(before.bytes);r.v2=true;OriginalFigureSavedServices loaded;r.value(loaded);
  need(!loaded.arsonCounters,"old checkpoint leaves arson counters unknown");
  loaded.arsonCounters=std::array<uint32_t,3>{65535,17,42};loaded.population.emplace();
  loaded.population->theftsMonth=9;loaded.population->theftsYear=123;
  Writer newer;newer.v2=true;newer.value(loaded);Reader rr(newer.bytes);rr.v2=true;OriginalFigureSavedServices restored;rr.value(restored);
  need(restored.arsonCounters==loaded.arsonCounters&&restored.population&&restored.population->theftsMonth==9&&restored.population->theftsYear==123,
       "arson and theft counters survive the same cold checkpoint");}
 {using namespace original_world_codec_detail;OriginalFigureBuildingLink link;link.raftLoad=100;
  Writer v1;v1.v2=false;bool refused=false;try{v1.value(link);}catch(const Failure&){refused=true;}
  need(refused,"v1 checkpoint refuses a non-empty raft load instead of dropping it");
  Writer v2;v2.v2=true;v2.value(link);
  Reader r(v2.bytes);r.v2=true;OriginalFigureBuildingLink loaded;r.value(loaded);
  need(loaded.raftLoad&&*loaded.raftLoad==100,"v2 checkpoint keeps the raft load word");
  OriginalFigureBuildingLink empty;Writer plain;plain.v2=true;plain.value(empty);
  Reader pr(plain.bytes);pr.v2=true;OriginalFigureBuildingLink restored;pr.value(restored);
  need(!restored.raftLoad,"an unwritten load word stays unknown");}
 // d28d565 wrote five-field palace records with an in-flight batch. The
 // six-field extension must decode those exact bytes and keep them canonical.
 {using namespace original_world_codec_detail;
  OriginalPalaceWork old;old.timberParts={2,3};old.timberQueue={3};old.timberOrders.push_back({7,9,{2}});
  Writer w;w.v2=true;w.value(old);need(uint8_t(w.bytes[0])==5,"legacy in-flight palace uses five fields");
  Reader r(w.bytes);r.v2=true;OriginalPalaceWork restored;r.value(restored);
  need(restored.timberOrders.size()==1&&restored.timberOrders[0].parts==std::vector<size_t>{2}&&
       restored.timberBalances.empty(),"legacy in-flight batch restores without invented credits");
  Writer same;same.v2=true;same.value(restored);need(same.bytes==w.bytes,"legacy in-flight bytes remain canonical");
  restored.timberBalances[2]=25;Writer newer;newer.v2=true;newer.value(restored);
  Reader rr(newer.bytes);rr.v2=true;OriginalPalaceWork loaded;rr.value(loaded);
  need(uint8_t(newer.bytes[0])==6&&loaded.timberBalances.at(2)==25,"delivered credits survive the new encoding");
  loaded.timberJobs=std::vector<size_t>{2};Writer queued;queued.v2=true;queued.value(loaded);
  Reader qr(queued.bytes);qr.v2=true;OriginalPalaceWork scheduled;qr.value(scheduled);
  need(uint8_t(queued.bytes[0])==7&&scheduled.timberJobs&&*scheduled.timberJobs==std::vector<size_t>{2},
       "completed timber jobs survive the seven-field extension");}
 std::string error;auto s=fixture();
 // Independent scene/mirror clocks and lagged account values are data, not
 // recomputed caches. No business callback runs in this codec exercise.
 s.city.phase=0;s.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
 auto& c=*s.city.buildingContext;c.phase=50;c.monthPart=15;c.month=11;c.treasury=123;c.populationTotal=91;c.populationPeak=100;
 s.city.annualOffers.emplace();for(size_t i=0;i<22;++i){s.city.annualOffers->at(i).requestedAmount=i%2?INT32_MIN:INT32_MAX;s.city.annualOffers->at(i).requestedResource=int16_t(i);}
 s.city.figures.services.emplace();s.city.figures.services->allocationSerial=UINT32_MAX;s.city.figures.services->directions.resize(500000,7);
 s.city.figures.services->routeOwners[3]=9;s.city.figures.goods.emplace();s.city.figures.goods->savedPhase=16;
 s.city.figures.freeSlots.erase(s.city.figures.freeSlots.begin());s.city.figures.freeSlots.push_back(1);
 s.continuation.session.randomHistory.cursor=99;s.continuation.admission=UINT32_MAX-3;s.continuation.session.admissionClock=s.continuation.admission;
 s.continuation.initialFigures=s.city.figures;
 auto round=[&](const OriginalWorldSnapshot& value){const auto bytes=encodeOriginalWorldCheckpoint(value,error);need(bool(bytes),error.c_str());const auto restored=decodeOriginalWorldCheckpoint(*bytes,error);need(bool(restored),error.c_str());need(originalWorldPersistentEqual(value,*restored,error),"complete nondefault lagged world exact");return *restored;};
 auto restored=round(s);need(restored.city.phase==0&&restored.city.buildingContext->phase==50&&restored.city.buildingContext->monthPart==15,"legal tail roles never normalized");need(restored.city.figures.freeSlots.back()==1&&restored.city.figures.services->directions.size()==500000,"FIFO and full route table retained");
 auto bad=s;bad.continuation.session.randomHistory.cursor=100;need(!encodeOriginalWorldCheckpoint(bad,error),"out of range RNG cursor refused");
 bad=s;bad.continuation.initialFigures->figures.at(3).amount=4;need(!decodeOriginalWorldCheckpoint(original_world_codec_detail::unchecked(bad),error),"contradictory active pool aliases refused with recomputed hashes");
 // Full runtime/historical messages and accepted/rejected/unsupported/Pending
 // dispositions survive. Restoring IDs must not pay accepted offers twice.
 auto m=fixture();m.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);auto& ctx=*m.city.buildingContext;ctx.month=0;ctx.elapsedYears=3;ctx.scenarioStartYears=1;ctx.treasury=900;
 auto& messages=*m.city.scenarioMessages;messages.count=1;messages.records[0][2]=29;messages.records[149][267]=213;
 auto box=AppCityNotifications::fromSaved(messages);need(bool(box),"saved historical queue");
 for(unsigned i=0;i<4;++i)need(originalBuildingAnnualMessage(ctx,messages,{i==3?0:100,29},uint8_t(i),2)==OriginalBuildingUpdateBlocker::None,"annual message producer");
 need(box->observeCommitted(messages),"all runtime offers observed");
 auto persistent=box->persistent();persistent.live[0].state=AppCityTributeState::Accepted;persistent.live[1].state=AppCityTributeState::Rejected;
 box=AppCityNotifications::restore(persistent,messages);need(bool(box),"valid distinct dispositions");m.notifications=box->persistent();const auto id=box->nextPending();need(bool(id),"pending positive offer");
 restored=round(m);auto inbox=AppCityNotifications::restore(restored.notifications,*restored.city.scenarioMessages);need(bool(inbox)&&!inbox->find(*id),"load IDs fresh");
 const auto pending=*inbox->nextPending();need(inbox->respond(pending,AppCityTributeDecision::Reject,*restored.city.buildingContext)==AppCityTributeResult::Applied,"pending decision once");need(inbox->respond(pending,AppCityTributeDecision::Reject,*restored.city.buildingContext)==AppCityTributeResult::AlreadyCompleted,"decision never repeats");
 bad=m;bad.notifications.live.erase(bad.notifications.live.begin());need(!encodeOriginalWorldCheckpoint(bad,error),"missing accepted disposition cannot be replayed as new");
 // Each currently handled family retains the same represented input and named
 // next-pass refusal/success after restore. Legacy tests exercise rich actions.
 for(uint8_t type:{1,2,11,13,19,20,21,22,23,26,28,29,30,34,35,36,39,40,45,47,54,76}){
  auto v=fixture();auto& f=v.city.figures.figures.at(9);f.alive=1;f.type=type;f.allocationSerial=65535;if(type==76)f.runtimeClass=OriginalFigureClass::Pheasant;
  v.city.figures.highestLiveSlot=9;v.city.figures.freeSlots.erase(std::find(v.city.figures.freeSlots.begin(),v.city.figures.freeSlots.end(),9));
  const auto ids=OriginalKernelIdentities::loaded(v.city.figures.figures,error);need(bool(ids),"family identity");v.ledger=ids->persistent();v.continuation.initialFigures=v.city.figures;
  const auto copy=round(v);const auto a=originalFigureOrderedNextPass(v.city.figures,{}),b=originalFigureOrderedNextPass(copy.city.figures,{});
  need(a.complete==b.complete&&a.firstBlockedSlot==b.firstBlockedSlot&&a.computed==b.computed,"same family input has same next-pass outcome");
  if(a.context&&b.context){original_world_codec_detail::Writer x,y;x.value(*a.context);y.value(*b.context);need(x.bytes==y.bytes,"successful next-pass every field equal");}
  auto ledger=OriginalKernelIdentities::restore(copy.ledger,copy.city.figures.figures,error);need(bool(ledger)&&!ledger->matches(*ids->handle(9)),"restore preserves wire identity but rejects old host handle");
 }
}
void malformedTypes(){using namespace original_world_codec_detail;
 auto rejects=[](const std::string& bytes,auto value){try{Reader r(bytes);r.value(value);return false;}catch(const Failure&){return true;}};
 need(rejects(std::string(1,char(2)),bool{}),"bool2 rejected");need(rejects(std::string(1,char(2)),std::optional<int>{}),"optional2 rejected");
 need(rejects(std::string(4,char(255)),OriginalFigureClass{}),"unknown enum rejected");
 uint64_t bits=0x7ff0000000000000ULL;std::string infinity(reinterpret_cast<const char*>(&bits),8);need(rejects(infinity,double{}),"nonfinite rejected");
 need(rejects(std::string(2,char(255)),static_cast<const char*>(nullptr)),"unknown pointer symbol rejected");
 Writer w;w.raw(500001,4);need(rejects(w.bytes,std::vector<uint8_t>{}),"large count rejected before allocation");
 w.bytes.clear();w.raw(500000,4);need(rejects(w.bytes,std::vector<OriginalFigure>{}),"truncated large vector rejected");
 w.bytes.clear();w.raw(2,4);w.raw(1,4);w.raw(2,4);w.raw(1,4);w.raw(3,4);need(rejects(w.bytes,std::map<int,int>{}),"duplicate map key rejected");
 try{Reader r("");r.charge(originalWorldAllocationLimit,2);need(false,"budget must fail");}catch(const Failure&){need(true,"global allocation budget checked before reserve");}
 auto s=fixture();w.bytes.clear();w.value(s.camera);need(w.bytes==std::string(1,char(0)),"absent optional exact tag");s.camera=OriginalMapCamera{};Writer yes;yes.value(s.camera);need(yes.bytes!=w.bytes,"known zero distinct from absent");
}
}
int main(){try{
 representedCases();malformedTypes();
 size_t visited=0;
 visited+=typedRoundtrip<OriginalPalaceTimberOrder>(true);
 visited+=typedRoundtrip<OriginalPalaceWork>(true);
 visited+=typedRoundtrip<OriginalFigure>();
 visited+=typedRoundtrip<OriginalFigureSavedServices::FormationImpact>();
 visited+=typedRoundtrip<OriginalFigureRandomHistory>();
 visited+=typedRoundtrip<OriginalFigurePopulation>();
 visited+=typedRoundtrip<OriginalFigureSavedServices>();
 visited+=typedRoundtrip<OriginalFigureSpawnServices>();
 visited+=typedRoundtrip<OriginalFigurePassability>();
 visited+=typedRoundtrip<OriginalFigureHunterLink>();
 visited+=typedRoundtrip<OriginalStorageCompartment>();
 visited+=typedRoundtrip<OriginalFigureBuildingLink::CropDelivery>();
 visited+=typedRoundtrip<OriginalFigureBuildingLink>();
 visited+=typedRoundtrip<OriginalInspectionVisit>();
 visited+=typedRoundtrip<OriginalFigureCropServices>();
 visited+=typedRoundtrip<OriginalFigureStoragePolicy>();
 visited+=typedRoundtrip<OriginalFigureGoodsServices>();
 visited+=typedRoundtrip<OriginalKernelAllocation>();
 visited+=typedRoundtrip<OriginalFigureImageInputs>();
 visited+=typedRoundtrip<OriginalFigureProfile::EmpireTraderSlots>();
 visited+=typedRoundtrip<OriginalFigureUpdateContext>();
 visited+=typedRoundtrip<OriginalWellImageInputs>();
 visited+=typedRoundtrip<OriginalBuildingImageInputs>();
 visited+=typedRoundtrip<OriginalBuildingAnimationInputs>();
 visited+=typedRoundtrip<OriginalBuildingFootprint>();
 visited+=typedRoundtrip<OriginalBuildingUpdateInputs>();
 visited+=typedRoundtrip<OriginalBuildingProductionInputs>();
 visited+=typedRoundtrip<OriginalBuildingHouseCapacityInputs>();
 visited+=typedRoundtrip<OriginalBuildingUpdateState>();
 visited+=typedRoundtrip<OriginalBuildingRoadAccess>();
 visited+=typedRoundtrip<OriginalBuildingFormation>();
 visited+=typedRoundtrip<OriginalBuildingFormationResult>();
 visited+=typedRoundtrip<OriginalBuildingCityEmployment::Row>();
 visited+=typedRoundtrip<OriginalBuildingCityEmployment>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Accounting>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::CityDerived>();
 visited+=typedRoundtrip<OriginalBuildingGoodsRecord>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Labor>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Irrigation::Source>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Irrigation>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Statistics>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Religion::Entry>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Religion::Worship>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Religion>();
 visited+=typedRoundtrip<OriginalTerrainState>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::ResourceGrowth>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Trade::Partner::Relation>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Trade::Partner>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::Trade>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::BuildingTotals>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::CycleTail>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::DisasterServices::FigureEffect>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext::DisasterServices>();
 visited+=typedRoundtrip<OriginalBuildingUpdateContext>();
 visited+=typedRoundtrip<OriginalCombinedBuilding>();
 visited+=typedRoundtrip<OriginalCityClocks>();
 visited+=typedRoundtrip<OriginalCombinedProcessInputs>();
 visited+=typedRoundtrip<OriginalPostFigureRegistryObject>();
 visited+=typedRoundtrip<OriginalPostFigurePassResult>();
 visited+=typedRoundtrip<OriginalBuildingAnnualOffer>();
 visited+=typedRoundtrip<OriginalBuildingScenarioMessages::Notice>();
 visited+=typedRoundtrip<OriginalBuildingScenarioMessages>();
 visited+=typedRoundtrip<OriginalCombinedState>();
 visited+=typedRoundtrip<OriginalBuildingImageBinding>();
 visited+=typedRoundtrip<OriginalBuildingComponent>();
 visited+=typedRoundtrip<OriginalBuildingPlacement>();
 visited+=typedRoundtrip<OriginalBuildingMarker>();
 visited+=typedRoundtrip<OriginalSceneDepth>();
 visited+=typedRoundtrip<OriginalSceneOverlay>();
 visited+=typedRoundtrip<OriginalFigureImageSelection>();
 visited+=typedRoundtrip<GroundSelection>();
 visited+=typedRoundtrip<GroundMapCell>();
 visited+=typedRoundtrip<OriginalBuildingScene>();
 visited+=typedRoundtrip<OriginalMapTerrain>();
 visited+=typedRoundtrip<OriginalAnimationClock>();
 visited+=typedRoundtrip<AppCitySessionState>();
 visited+=typedRoundtrip<OriginalMapCamera>();
 visited+=typedRoundtrip<EvidenceFigure>();
 visited+=typedRoundtrip<OriginalMarketKnownBase>();
 visited+=typedRoundtrip<OriginalWorldFileBinding>();
 visited+=typedRoundtrip<OriginalWorldSourceBinding>();
 visited+=typedRoundtrip<OriginalWorldIdentityEntry>();
 visited+=typedRoundtrip<OriginalWorldIdentityLedger>();
 visited+=typedRoundtrip<OriginalWorldNotifications>();
 visited+=typedRoundtrip<AppCityTributeRecord>();
 visited+=typedRoundtrip<OriginalWorldPreferences>();
 visited+=typedRoundtrip<OriginalWorldPolicy>();
 visited+=typedRoundtrip<OriginalWorldControllerStatus>();
 visited+=typedRoundtrip<OriginalWorldContinuation>();
 visited+=typedRoundtrip<OriginalWorldScene>();
 visited+=typedRoundtrip<OriginalWorldTerrain>();
 visited+=typedRoundtrip<OriginalWorldSnapshot>();
 auto s=fixture();std::string error;const auto encoded=encodeOriginalWorldCheckpoint(s,error);need(bool(encoded),"whole authored world encodes");const auto decoded=decodeOriginalWorldCheckpoint(*encoded,error);need(bool(decoded),"whole authored world decodes");need(originalWorldPersistentEqual(s,*decoded,error),"all canonical persistent fields equal");
 OriginalAppWorld campaign;campaign.world=s;campaign.campaign=OriginalCampaignIdentity{"Campaigns/authored.pak",1};
 campaign.world.city.activeGoals=std::vector<OriginalScenarioGoal>{{OriginalScenarioGoal::Kind::TradingPartners,0,4,2}};
 campaign.world.city.goalCompletionObserved=true;campaign.victoryProceeded=true;
 campaign.world.city.canalWork.emplace().plannedParts=33;
 campaign.world.city.resourceRedraws=3;
 campaign.world.city.figures.treeExtractions=std::make_shared<std::vector<size_t>>(1,500);
 need(!encodeOriginalAppWorld(campaign,error)&&error=="world_app_uncommitted_pass","pending tree redraw cannot enter a checkpoint");
 campaign.world.city.figures.treeExtractions.reset();
 campaign.world.city.figures.banditIgnite=[](OriginalFigureUpdateContext&,size_t){return true;};
 need(!encodeOriginalAppWorld(campaign,error)&&error=="world_app_uncommitted_pass","pending arson callback cannot enter a checkpoint");
 campaign.world.city.figures.banditIgnite={};
 campaign.world.continuation.initialFigures.emplace();
 campaign.world.continuation.initialFigures->criminalFallback=[](OriginalFigureUpdateContext&,OriginalFigure&){return true;};
 need(!encodeOriginalAppWorld(campaign,error)&&error=="world_app_uncommitted_pass","pending criminal callback cannot enter a continuation checkpoint");
 campaign.world.continuation.initialFigures=s.continuation.initialFigures;
 auto appBytes=encodeOriginalAppWorld(campaign,error);need(bool(appBytes),error.c_str());
 auto app=decodeOriginalAppWorld(*appBytes,error);need(bool(app),error.c_str());
 need(app->victoryProceeded&&app->world.city.goalCompletionObserved&&app->world.city.activeGoals&&
      app->world.city.activeGoals->at(0).current==2&&app->world.city.canalWork->plannedParts==33&&app->world.city.resourceRedraws==3,
      "campaign continuation retains live goal progress and the canal manager");
 campaign.world.city.goalCompletionObserved=false;campaign.victoryProceeded=false;campaign.world.city.palaceWork.reset();campaign.world.city.bankruptcyObserved=true;
 const auto failedBytes=encodeOriginalAppWorld(campaign,error);need(bool(failedBytes),error.c_str());
 const auto failed=decodeOriginalAppWorld(*failedBytes,error);
 need(failed&&failed->world.city.bankruptcyObserved&&!failed->world.city.goalCompletionObserved,"bankruptcy survives a cold checkpoint");
 campaign.world.city.bankruptcyObserved=false;
 // New goal kinds (Homage, AlliedCities, Conquer, Menagerie) survive v2
 // checkpoints; out-of-range kinds and transient genericMonumentStages refuse.
 {auto goalsWorld=campaign;goalsWorld.world.city.activeGoals=std::vector<OriginalScenarioGoal>{
      {OriginalScenarioGoal::Homage,0,5,2},{OriginalScenarioGoal::AlliedCities,0,3,1},
      {OriginalScenarioGoal::Conquer,0,2,1},{OriginalScenarioGoal::Menagerie,0,4,3}};
  const auto gb=encodeOriginalAppWorld(goalsWorld,error);need(bool(gb),error.c_str());
  const auto gr=decodeOriginalAppWorld(*gb,error);
  need(gr&&gr->world.city.activeGoals&&gr->world.city.activeGoals->size()==4&&
       gr->world.city.activeGoals->at(0).kind==OriginalScenarioGoal::Homage&&
       gr->world.city.activeGoals->at(3).kind==OriginalScenarioGoal::Menagerie&&
       gr->world.city.activeGoals->at(3).current==3,"all four extended campaign goal kinds survive v2 checkpoint");
  goalsWorld.world.city.activeGoals->at(0).kind=static_cast<OriginalScenarioGoal::Kind>(11);
  need(!encodeOriginalAppWorld(goalsWorld,error)&&error=="world_checkpoint_enum","out-of-range goal kind refuses");
  goalsWorld.world.city.activeGoals=campaign.world.city.activeGoals;
  if(!goalsWorld.world.city.buildingContext)goalsWorld.world.city.buildingContext.emplace(OriginalBuildingUpdateScope::AdmittedTicks,true);
  goalsWorld.world.city.buildingContext->genericMonumentStages[254]={{0,0,0,0,1,0,1}};
  need(!encodeOriginalAppWorld(goalsWorld,error)&&error=="world_app_transient_monument_stages",
       "transient genericMonumentStages must be empty on save");}
 need(!decodeOriginalWorldCheckpoint(*appBytes,error)&&!decodeOriginalAppWorld(*encoded,error),"versions retain distinct headers");
 campaign.loadHypotheses=true;campaign.world.city.process.managerGate8=1;
 need(!encodeOriginalAppWorld(campaign,error),"normal load premises reject an active manager gate");
 OriginalAppWorld package;package.world=s;package.sourceKind=2;
 package.campaign=OriginalCampaignIdentity{"Campaigns/authored.pak",1};
 auto& entry=package.opening.emplace();entry.mission=1;entry.missionClock=12345;
 entry.transition.emplace().serviceGrid.resize(51984);entry.transition->allocationSerial=37;
 auto& assets=package.world.source;assets.schema=2;assets.contract="campaign-opening-1";
 assets.source.relative=package.campaign->relativePath;entry.assets=assets;
 auto boundBytes=encodeOriginalAppWorld(package,error);need(bool(boundBytes),error.c_str());
 auto bound=decodeOriginalAppWorld(*boundBytes,error);
 need(bound&&bound->opening&&bound->opening->missionClock==12345&&bound->opening->transition&&
      bound->opening->transition->allocationSerial==37,"bound campaign transition survives disk");
 package.opening->assets.resources.back().bytes++;
 need(!encodeOriginalAppWorld(package,error),"inconsistent resource bindings refuse");
 // Every byte of a small framing document and every section boundary of the
 // complete pool; do not perform a quadratic every-prefix scan of a large city.
 for(size_t n=0;n<888;++n)need(!decodeOriginalWorldCheckpoint(encoded->substr(0,n),error),"every small-header truncation refuses");
 for(size_t n=888;n<encoded->size();n+=std::max(size_t(1),encoded->size()/31))need(!decodeOriginalWorldCheckpoint(encoded->substr(0,n),error),"large document truncation refuses");
 for(unsigned section=0;section<14;++section){const auto at=64+56*section;uint64_t start=0;for(size_t n=0;n<8;++n)start|=uint64_t(uint8_t(encoded->at(at+8+n)))<<(8*n);need(!decodeOriginalWorldCheckpoint(encoded->substr(0,size_t(start)),error),"each section boundary truncates");}
 auto bad=*encoded;bad[16]=2;rehash(bad);need(!decodeOriginalWorldCheckpoint(bad,error),"unknown version with valid digest refuses");
 bad=*encoded;bad[56]=char(255);rehash(bad);need(!decodeOriginalWorldCheckpoint(bad,error),"unknown features refuse");
 bad=*encoded;bad[64]=2;rehash(bad);need(!decodeOriginalWorldCheckpoint(bad,error),"duplicate/missing section refuses");
 bad=*encoded;bad[72]=0;rehash(bad);need(!decodeOriginalWorldCheckpoint(bad,error),"overlap refuses");
 bad=*encoded;bad[900]^=1;need(!decodeOriginalWorldCheckpoint(bad,error),"checksum corruption refuses");
 bad=*encoded;bad+="x";need(!decodeOriginalWorldCheckpoint(bad,error),"trailing data refuses");
 auto dead=s;dead.city.figures.figures.at(7).follower=9;dead.city.figures.figures.at(7).allocationSerial=0;dead.continuation.initialFigures=dead.city.figures;
 const auto deadBytes=encodeOriginalWorldCheckpoint(dead,error);need(bool(deadBytes),"inactive nonzero follower is not a live dangling pair");const auto restored=decodeOriginalWorldCheckpoint(*deadBytes,error);need(bool(restored)&&restored->city.figures.figures.at(7).follower==9,"dead residual follower survives disk bytes unchanged");
 auto unknown=s;unknown.city.process.eventSlots=std::array<uint32_t,8>{{1,0,0,0,0,0,0,0}};unknown.policy.experimental=true;
 const auto u=encodeOriginalWorldCheckpoint(unknown,error);need(bool(u)&&decodeOriginalWorldCheckpoint(*u,error)->city.process.eventSlots->at(0)==1,"nonempty slots remain data, not native pointers");
 unknown.policy.experimental=false;const auto forged=original_world_codec_detail::unchecked(unknown);need(!decodeOriginalWorldCheckpoint(forged,error)&&error=="world_snapshot_policy_promotion","recomputed digests do not promote unknown producer input");
 auto changed=s;changed.city.figures.figures.at(0).alive=1;need(!encodeOriginalWorldCheckpoint(changed,error),"live sentinel refused");
 changed=s;changed.city.figures.freeSlots.push_back(1);need(!decodeOriginalWorldCheckpoint(original_world_codec_detail::unchecked(changed),error),"semantic FIFO corruption refuses even with correct checksums");
 changed=s;changed.ledger.live.push_back({2000,0,0,1});need(!decodeOriginalWorldCheckpoint(original_world_codec_detail::unchecked(changed),error),"out of range ledger refuses");
 std::cout<<"{\"passed\":true,\"codec_checks\":"<<checks<<",\"typed_field_visits\":"<<visited<<",\"typed_records\":90,\"bytes\":"<<encoded->size()<<",\"original_data\":false}\n";
 return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
