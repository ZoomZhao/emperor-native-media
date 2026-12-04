// SPDX-License-Identifier: MIT
#include "city_playback.hpp"
#include "../original_world_checkpoint_test_fixture.hpp"
#include <cstdlib>
#include <sys/wait.h>
using namespace game_lab;using namespace game_lab::world_test;
int main(int argc,char** argv){try{
 const char* configured=std::getenv("EMPEROR_GAMEDATA_ROOT");if(!configured||!*configured){std::cout<<"{\"SKIP\":\"EMPEROR_GAMEDATA_ROOT unset\",\"scope\":\"real world disk restore\"}\n";return 0;}
 need(argc>=3,"output directory and explicit source or--child required");const auto root=ResourceRoot::fromAbsolute(configured);const auto output=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(output);std::string error;
 if(std::string(argv[2])=="--trader-source"||std::string(argv[2])=="--trader-child"){
  const bool child=std::string(argv[2])=="--trader-child";need(argc==4,"trader test needs a bound SAV");
  const auto source=bindOriginalWorldSource(root,argv[3],error,true);need(bool(source),error.c_str());
  const auto saved=originalFigureSavedServices(source->payload,source->save.terrainOffset);
  need(saved&&saved->traderLedgerCursor&&*saved->traderLedgerCursor>0&&saved->traderLedgers,"source has a nonzero trader cursor");
  size_t nonzero=0,live=0;for(const auto& l:*saved->traderLedgers)nonzero+=l.sold||l.purchased||l.income||l.expense;
  for(const auto& f:source->save.layers.figures->slots)if(f.alive&&(f.type==45||f.type==46)&&f.traderLedgerIndex)++live;
  need(nonzero&&live,"source has active nonzero-index traders and ledger history");
  AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;std::unique_ptr<AppCityPlayback> player;
  const auto path=output/"legacy-trader-n0.emworld";
  if(!child){AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
   player=std::make_unique<AppCityPlayback>(surface,source->save,source->payload,prefs,17,0,false,&session,false,&*source,true);
   need(player->prepared(),surface.cityPlaybackError().c_str());
   auto old=player->worldSnapshot(error);
   if(!old){need(error=="world_source_context_required","source keeps its existing v1 admission refusal");error.clear();}
   else {{auto* active=const_cast<OriginalCombinedState*>(surface.cityPlaybackState());
    auto it=std::find_if(active->figures.figures.begin(),active->figures.figures.end(),[](const auto& e){return e.second.alive&&(e.second.type==45||e.second.type==46);});
    need(it!=active->figures.figures.end(),"live source trader");const auto before=it->second.traderLedgerIndex;
    it->second.traderLedgerIndex=uint8_t((before+1)%100);
    need(!player->worldSnapshot(error)&&(error=="world_v1_trader_state_changed"||error=="world_active_figure_alias"),
         "v1 refuses a trader index changed from its source");
    it->second.traderLedgerIndex=before;error.clear();}
   const auto v1path=output/"source-trader-v1.emworld";
   const auto v1written=writeOriginalWorldCheckpointNew(v1path.string(),configured,*old);
   need(v1written.state==OriginalWorldPublication::PublishedDurable,v1written.error.c_str());}
   auto legacy=player->appWorld(error);need(bool(legacy),("trader N0 app capture: "+error).c_str());legacy->loadHypotheses=false;
   legacy->world.city.figures.services->traderLedgerCursor.reset();
   if(legacy->world.city.buildingContext->figureServices)legacy->world.city.buildingContext->figureServices->traderLedgerCursor.reset();
   if(legacy->world.continuation.initialFigures&&legacy->world.continuation.initialFigures->services)
       legacy->world.continuation.initialFigures->services->traderLedgerCursor.reset();
   const auto written=writeOriginalAppWorldNew(path.string(),configured,*legacy);need(written.state==OriginalWorldPublication::PublishedDurable,written.error.c_str());
   const auto pid=fork();need(pid>=0,"spawn legacy trader restore");
   if(pid==0){execl(argv[0],argv[0],argv[1],"--trader-child",argv[3],static_cast<char*>(nullptr));_exit(42);}
   int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"legacy trader subprocess");
  }else{const auto wire=readOriginalWorldCheckpointFile(path.string(),configured,error);need(bool(wire),error.c_str());
   const auto legacy=decodeOriginalAppWorld(*wire,error);need(bool(legacy),error.c_str());
   player=AppCityPlayback::fromAppWorld(surface,*legacy,0,&session,error);need(bool(player),error.c_str());
   const auto* city=surface.cityPlaybackState();need(city&&city->figures.services&&city->figures.services->traderLedgerCursor==saved->traderLedgerCursor,
        "source-consistent strict N0 restores the exact SAV cursor");
   for(const auto& f:source->save.layers.figures->slots)if(f.alive&&(f.type==45||f.type==46))
       need(city->figures.figures.at(f.slot).traderLedgerIndex==f.traderLedgerIndex,"source trader ledger index survives cold restore");
   const auto next=player->appWorld(error);need(bool(next),error.c_str());const auto encoded=encodeOriginalAppWorld(*next,error);need(bool(encoded),error.c_str());
   const auto reread=decodeOriginalAppWorld(*encoded,error);need(reread&&reread->world.city.figures.services->traderLedgerCursor==saved->traderLedgerCursor,
        "restored cursor persists in the next v2 save");
   if(std::filesystem::exists(output/"source-trader-v1.emworld")){
   const auto v1wire=readOriginalWorldCheckpointFile((output/"source-trader-v1.emworld").string(),configured,error);need(bool(v1wire),error.c_str());
   const auto v1=decodeOriginalWorldCheckpoint(*v1wire,error);need(bool(v1),error.c_str());
   AppMapSurface v1surface(root);AppCitySessionState v1session;auto v1player=AppCityPlayback::fromWorldSnapshot(v1surface,*v1,0,&v1session,error);
   need(bool(v1player),error.c_str());
   for(const auto& f:source->save.layers.figures->slots)if(f.alive&&(f.type==45||f.type==46))
       need(v1surface.cityPlaybackState()->figures.figures.at(f.slot).traderLedgerIndex==f.traderLedgerIndex,
            "v1 application restore recovers the source-matched live trader index");}
  }
  std::cout<<"trader source compatibility passed, child="<<child<<std::endl;return 0;
 }
 if(std::string(argv[2])=="--campaign-child"||std::string(argv[2])=="--campaign"){
  const bool child=std::string(argv[2])=="--campaign-child";
  need(argc==4,"single explicit campaign source or checkpoint");
  AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
  std::unique_ptr<AppCityPlayback> player;
  const auto file=output/"campaign.emworld";
  if(child){
   const auto disk=readOriginalWorldCheckpointFile(file.string(),configured,error);need(bool(disk),error.c_str());
   const auto world=decodeOriginalAppWorld(*disk,error);need(bool(world),error.c_str());
   player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
   need(player->status().updates==1&&player->status().state==AppCityPlaybackState::Paused,"campaign resumes paused at saved update");
  }else{
   const auto source=bindOriginalWorldSource(root,argv[3],error,true);need(bool(source),error.c_str());
   AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
   player=std::make_unique<AppCityPlayback>(surface,source->save,source->payload,prefs,17,0,false,&session,false,&*source);
   need(player->prepared(),surface.cityPlaybackError().c_str());need(player->step(0),player->status().refusal.c_str());
   const auto world=player->appWorld(error);need(bool(world),error.c_str());
   need(world->campaign&&world->loadHypotheses&&world->world.city.activeGoals&&world->world.city.activeGoals->size()==2,"normal multi-goal campaign");
   const auto published=writeOriginalAppWorldNew(file.string(),configured,*world);need(published.state==OriginalWorldPublication::PublishedDurable,published.error.c_str());
  }
  const auto* active=surface.cityPlaybackState();
  need(active&&active->activeGoals&&active->activeGoals->size()==2&&
       active->activeGoals->at(0).target==600&&active->activeGoals->at(1).target==1200,
       "both live Shang targets survive disk restore");
  const std::vector<std::pair<uint8_t,uint32_t>> farmer;const std::vector<uint32_t> market;
  need(player->step(0,&farmer,&market),player->status().refusal.c_str());
  const auto advanced=player->appWorld(error);need(bool(advanced),error.c_str());
  const auto encoded=encodeOriginalAppWorld(*advanced,error);need(bool(encoded),error.c_str());
  const auto digest=originalWorldDigest(encoded->data(),encoded->size());
  const auto oracle=output/"campaign-next.sha256";
  if(!child){
   std::ofstream out(oracle,std::ios::binary);out.write(reinterpret_cast<const char*>(digest.data()),digest.size());out.close();need(bool(out),"save next-state digest");
   const auto pid=fork();need(pid>=0,"spawn campaign restore");if(pid==0){execl(argv[0],argv[0],argv[1],"--campaign-child",file.c_str(),static_cast<char*>(nullptr));_exit(42);}
   int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"campaign restore subprocess");
  }else{
   OriginalWorldDigest expected{};std::ifstream in(oracle,std::ios::binary);in.read(reinterpret_cast<char*>(expected.data()),expected.size());
   need(bool(in)&&expected==digest,"entire continued campaign agrees across processes");
  }
  std::cout<<"campaign disk continuation N1 to N2 passed, child="<<child<<std::endl;return 0;
 }
 if(std::string(argv[2])=="--compat-smoke"||std::string(argv[2])=="--compat-smoke-child"){
  const bool child=std::string(argv[2])=="--compat-smoke-child";
  need(argc==4,"compat smoke needs a campaign relative path");
  const auto legacyFile=output/"compat-legacy-v2.emworld";
  const auto modernFile=output/"compat-modern-v2.emworld";
  const auto modernOracle=output/"compat-modern-next.sha256";
  const auto slotFile=output/"compat-meta.txt";
  const std::array<uint8_t,9> expectedAnimals{1,0,2,0,0,1,0,0,0};
  const std::vector<std::pair<uint8_t,uint32_t>> farmer;const std::vector<uint32_t> market;
  if(!child){
   AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
   AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
   std::vector<uint8_t> pakBytes;
   need(detail::readFile(root.resolve(argv[3]),128u<<20,pakBytes),"read campaign pak");
   const auto mission=originalCampaignMission(pakBytes,0,&error,&root);
   need(bool(mission),("compat mission: "+error).c_str());
   OriginalMapSource source{OriginalMapSourceKind::PakCity,argv[3],argv[3],mission->mapPart,0};
   auto player=AppCityPlayback::fromCampaignOpening(surface,source,2,prefs,15,session,error);
   need(bool(player),("compat open: "+error).c_str());
   need(player->step(0,&farmer,&market),player->status().refusal.c_str());
   const auto* live=surface.cityPlaybackState();
   need(live&&live->buildingContext&&!live->buildingContext->genericMonumentStages.empty(),
        "campaign opening populates genericMonumentStages");
   const size_t expectedStageTypes=live->buildingContext->genericMonumentStages.size();
   // 1. Old v2 checkpoint (no menagerieAnimals, no visibleCityCount, empty genericMonumentStages).
   auto legacy=player->appWorld(error);need(bool(legacy),error.c_str());
   need(legacy->world.city.buildingContext&&legacy->world.city.buildingContext->genericMonumentStages.empty(),
        "captureWorld omits derived genericMonumentStages from wire");
   if(legacy->world.city.buildingContext->trade)
       for(auto& p:legacy->world.city.buildingContext->trade->partners)p.access.visibleCityCount.reset();
   if(legacy->world.city.buildingContext->buildingInputs)
       for(auto& [_,inp]:*legacy->world.city.buildingContext->buildingInputs)inp.menagerieAnimals.reset();
   for(auto& [_,b]:legacy->world.city.buildings)b.state.inputs.menagerieAnimals.reset();
   const auto wLegacy=writeOriginalAppWorldNew(legacyFile.string(),configured,*legacy);
   need(wLegacy.state==OriginalWorldPublication::PublishedDurable,wLegacy.error.c_str());
   // 2. New v2 checkpoint covering menagerieAnimals, visibleCityCount=3, and reconstructed genericMonumentStages.
   auto* mut=const_cast<OriginalCombinedState*>(surface.cityPlaybackState());
   need(mut&&mut->buildingContext&&mut->buildingContext->buildingInputs&&!mut->buildingContext->buildingInputs->empty()&&
        mut->buildingContext->trade,"live city has buildings and trade");
   const size_t animalSlot=mut->buildingContext->buildingInputs->begin()->first;
   mut->buildingContext->buildingInputs->at(animalSlot).menagerieAnimals=expectedAnimals;
   if(mut->buildings.count(animalSlot))mut->buildings.at(animalSlot).state.inputs.menagerieAnimals=expectedAnimals;
   size_t partnerIndex=22;
   for(size_t i=0;i<22;++i)if(mut->buildingContext->trade->partners[i].alive){partnerIndex=i;break;}
   need(partnerIndex<22,"campaign has at least one live trade partner");
   mut->buildingContext->trade->partners[partnerIndex].access.visibleCityCount=3u;
   auto modern=player->appWorld(error);need(bool(modern),error.c_str());
   need(modern->world.city.buildingContext->genericMonumentStages.empty(),"modern capture clears genericMonumentStages");
   const auto wModern=writeOriginalAppWorldNew(modernFile.string(),configured,*modern);
   need(wModern.state==OriginalWorldPublication::PublishedDurable,wModern.error.c_str());
   for(int k=0;k<3;++k)need(player->step(0,&farmer,&market),player->status().refusal.c_str());
   const auto after=player->appWorld(error);need(bool(after),error.c_str());
   const auto enc=encodeOriginalAppWorld(*after,error);need(bool(enc),error.c_str());
   const auto digest=originalWorldDigest(enc->data(),enc->size());
   {std::ofstream out(modernOracle,std::ios::binary);out.write(reinterpret_cast<const char*>(digest.data()),digest.size());need(bool(out),"write oracle");}
   {std::ofstream meta(slotFile);meta<<animalSlot<<" "<<partnerIndex<<" "<<expectedStageTypes<<"\n";need(bool(meta),"write meta");}
   const auto pid=fork();need(pid>=0,"spawn compat child");
   if(pid==0){execl(argv[0],argv[0],argv[1],"--compat-smoke-child",argv[3],static_cast<char*>(nullptr));_exit(42);}
   int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"compat child subprocess");
   std::cout<<"{\"compat_smoke\":true,\"legacy_v2_restored\":true,\"modern_v2_fresh_process_match\":true,\"stage_types\":"<<expectedStageTypes<<"}\n";
   return 0;
  }else{
   size_t animalSlot=0,partnerIndex=0,expectedStageTypes=0;
   {std::ifstream meta(slotFile);meta>>animalSlot>>partnerIndex>>expectedStageTypes;need(bool(meta),"read meta");}
   // Verify old v2 checkpoint loads, reconstructs genericMonumentStages, and advances 3 updates.
   {AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
    const auto disk=readOriginalWorldCheckpointFile(legacyFile.string(),configured,error);need(bool(disk),error.c_str());
    const auto world=decodeOriginalAppWorld(*disk,error);need(bool(world),error.c_str());
    auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto* live=surface.cityPlaybackState();
    need(live&&live->buildingContext&&live->buildingContext->genericMonumentStages.size()==expectedStageTypes,
         "old v2 restore deterministically rebuilds genericMonumentStages");
    for(int k=0;k<3;++k)need(player->step(0,&farmer,&market),player->status().refusal.c_str());}
   // Verify new v2 checkpoint restores menagerieAnimals + visibleCityCount + genericMonumentStages and matches parent digest after 3 updates.
   {AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
    const auto disk=readOriginalWorldCheckpointFile(modernFile.string(),configured,error);need(bool(disk),error.c_str());
    const auto world=decodeOriginalAppWorld(*disk,error);need(bool(world),error.c_str());
    auto player=AppCityPlayback::fromAppWorld(surface,*world,0,&session,error);need(bool(player),error.c_str());
    const auto* live=surface.cityPlaybackState();
    need(live&&live->buildingContext&&live->buildingContext->genericMonumentStages.size()==expectedStageTypes,
         "new v2 restore deterministically rebuilds genericMonumentStages");
    need(live->buildingContext->buildingInputs&&live->buildingContext->buildingInputs->at(animalSlot).menagerieAnimals==expectedAnimals,
         "new v2 restore preserves menagerieAnimals");
    need(live->buildingContext->trade&&live->buildingContext->trade->partners[partnerIndex].access.visibleCityCount==3u,
         "new v2 restore preserves visibleCityCount");
    for(int k=0;k<3;++k)need(player->step(0,&farmer,&market),player->status().refusal.c_str());
    const auto after=player->appWorld(error);need(bool(after),error.c_str());
    const auto enc=encodeOriginalAppWorld(*after,error);need(bool(enc),error.c_str());
    const auto digest=originalWorldDigest(enc->data(),enc->size());
    OriginalWorldDigest expected{};std::ifstream in(modernOracle,std::ios::binary);in.read(reinterpret_cast<char*>(expected.data()),expected.size());
    need(bool(in)&&expected==digest,"fresh-process modern v2 continuation matches parent byte-for-byte");}
   return 0;
  }
 }
 if(std::string(argv[2])=="--child"){
  need(argc==4,"child has only an explicit checkpoint file");const auto bytes=readOriginalWorldCheckpointFile(argv[3],configured,error);need(bool(bytes),error.c_str());const auto saved=decodeOriginalWorldCheckpoint(*bytes,error);need(bool(saved),error.c_str());
  AppMapSurface surface(root);AppCitySessionState session;auto player=AppCityPlayback::fromWorldSnapshot(surface,*saved,0,&session,error);need(bool(player),error.c_str());const auto captured=player->worldSnapshot(error);need(bool(captured),error.c_str());need(originalWorldPersistentEqual(*saved,*captured,error),"fresh process full persistent world equals disk value");
  need(player->status().state==AppCityPlaybackState::Paused&&player->status().experiment==saved->policy.experimental,"child resumes paused withsame provenance");
  const bool stepped=player->step(0);const auto after=player->worldSnapshot(error);need(bool(after),error.c_str());const auto encoded=encodeOriginalWorldCheckpoint(*after,error);need(bool(encoded),error.c_str());
  std::ofstream file(output/"child-next.bin",std::ios::binary);file.write(encoded->data(),std::streamsize(encoded->size()));need(bool(file),"child writes own next-state comparison artifact");
  std::cout<<"{\"child\":true,\"step\":"<<(stepped?"true":"false")<<",\"checks\":"<<checks<<"}\n";return 0;
 }
 if(std::string(argv[2])=="--base"||std::string(argv[2])=="--retired"){
  unsigned sources=0,actors=0;const bool retired=std::string(argv[2])=="--retired";
  for(int n=3;n<argc;++n){
   const auto bound=bindOriginalWorldSource(root,argv[n],error);need(bool(bound),error.c_str());auto s=fixture();s.source=bound->binding;
   for(const auto& actor:bound->save.layers.figures->slots)s.city.figures.figures.at(actor.slot)=actor;s.city.figures.freeSlots.clear();s.city.figures.highestLiveSlot=0;
   for(const auto& [slot,f]:s.city.figures.figures){if(f.alive)s.city.figures.highestLiveSlot=slot;else if(slot)s.city.figures.freeSlots.push_back(slot);}
   emperor::file_io::research::GoalLimits limits;limits.enable_homage=limits.enable_trading=limits.enable_yearly=limits.enable_population=true;
   const auto goals=emperor::file_io::research::walk_city19_housing_goals({bound->payload.data(),std::min(size_t(16384),bound->payload.size())},limits);
   const auto pool=evidenceFigurePrefix(bound->payload,bound->save.buildings.tableEnd,bound->save.terrainOffset,goals.cache.size()+4000+bound->save.buildings.declaredClasses);
   need(pool.complete&&pool.completed==2000,"real source has no unknown variable-payload shift");
   for(const auto& f:pool.records)if(f.field(22).value_or(0)&&(f.field(18)==24||f.field(18)==25)){s.marketBases.emplace(f.slot,OriginalMarketKnownBase{bound->save.snapshotRevision,f});++actors;}
   const auto ids=OriginalKernelIdentities::loaded(s.city.figures.figures,error);need(bool(ids),error.c_str());s.ledger=ids->persistent();s.continuation.initialFigures=s.city.figures;
   if(retired){need(s.marketBases.empty(),"retired endpoint has no live24/25");need(!s.city.figures.figures.at(1936).alive&&s.city.figures.figures.at(1936).follower==1998,"real inactive follower residue retained");}
   const auto path=output/("base-"+std::to_string(sources)+".emworld");const auto written=writeOriginalWorldCheckpointNew(path.string(),configured,s);need(written.state!=OriginalWorldPublication::NotPublished,written.error.c_str());
   const auto bytes=readOriginalWorldCheckpointFile(path.string(),configured,error);need(bool(bytes),error.c_str());const auto restored=decodeOriginalWorldCheckpoint(*bytes,error);need(bool(restored),error.c_str());need(originalWorldPersistentEqual(s,*restored,error),"all represented raw/typed slot fields survive actual disk");
   if(!retired){const auto pass=originalFigureOrderedNextPass(restored->city.figures,{});need(!pass.complete&&!pass.context,"raw preservation never grants business qualification");}
   ++sources;
  }
  std::cout<<"{\"passed\":true,\"sources\":"<<sources<<",\"live_market_bases\":"<<actors<<",\"retired_endpoint\":"<<(retired?"true":"false")<<",\"scope\":\"complete slot/base values in authored world; not full App admission\",\"checks\":"<<checks<<"}\n";return 0;
 }
 unsigned sources=0,crossProcess=0,failureOracles=0,boundaries=0;
 for(int n=2;n<argc;++n){
  const auto bound=bindOriginalWorldSource(root,argv[n],error);need(bool(bound),error.c_str());AppCityPlaybackPreferences prefs;need(readAppCityPlaybackPreferences(root,prefs,error),error.c_str());
  AppMapSurface surface(root);AppCitySessionState session;session.crtRandom=17;
  AppCityPlayback player(surface,bound->save,bound->payload,prefs,17,0,true,&session,false,&*bound);need(player.prepared(),surface.cityPlaybackError().c_str());
  const auto savedServices=originalFigureSavedServices(bound->payload,bound->save.terrainOffset);
  need(savedServices&&savedServices->traderLedgerCursor,"source SAV contains the trader ledger cursor");
  std::array<std::optional<int32_t>,22> sourceDivisors{};
  if(const auto* active=surface.cityPlaybackState();active&&active->buildingContext&&active->buildingContext->trade)
   for(size_t n=0;n<22;++n)sourceDivisors[n]=active->buildingContext->trade->partners[n].cashGiftDivisor;
  // N0 has a legitimate prepared-input/context lag; preserve both roles.
  const auto initial=player.worldSnapshot(error);need(bool(initial),error.c_str());const auto initialBytes=encodeOriginalWorldCheckpoint(*initial,error);need(bool(initialBytes),error.c_str());
  auto loaded=AppCityPlayback::fromWorldSnapshot(surface,*initial,0,&session,error);need(bool(loaded),error.c_str());const auto initialAgain=loaded->worldSnapshot(error);need(bool(initialAgain)&&originalWorldPersistentEqual(*initial,*initialAgain,error),"N0 source binding andinput lag roundtrip withoutAfterLoad");
  need(surface.cityPlaybackState()->figures.services&&
       surface.cityPlaybackState()->figures.services->traderLedgerCursor==savedServices->traderLedgerCursor,
       "v1 restore recovers the cursor from its bound source SAV");
  {auto* active=const_cast<OriginalCombinedState*>(surface.cityPlaybackState());
   auto& cursor=active->figures.services->traderLedgerCursor;const auto before=cursor;
   cursor=(*before+1)%100;
   need(!loaded->worldSnapshot(error)&&error=="world_v1_figure_counters_changed",
        "v1 snapshot refuses a cursor changed since its bound source");
   cursor=before;error.clear();
   auto& sold=active->figures.services->traderLedgers->at(0).sold;const auto oldSold=sold;++sold;
   need(!loaded->worldSnapshot(error)&&error=="world_v1_figure_counters_changed",
        "v1 snapshot refuses a ledger changed since its bound source");
   sold=oldSold;error.clear();}
  need(loaded->step(0),loaded->status().refusal.c_str());const auto first=loaded->worldSnapshot(error);need(bool(first),error.c_str());need(first->continuation.updates==1,"first supported labelled step once");
  const auto path=output/("source-"+std::to_string(sources)+".emworld");const auto written=writeOriginalWorldCheckpointNew(path.string(),configured,*first);need(written.state!=OriginalWorldPublication::NotPublished,written.error.c_str());
  const auto disk=readOriginalWorldCheckpointFile(path.string(),configured,error);need(bool(disk),error.c_str());const auto decoded=decodeOriginalWorldCheckpoint(*disk,error);need(bool(decoded),error.c_str());need(originalWorldPersistentEqual(*first,*decoded,error),"actual file full canonical equality");
  auto restored=AppCityPlayback::fromWorldSnapshot(surface,*decoded,0,&session,error);need(bool(restored),error.c_str());
  const auto* resumed=surface.cityPlaybackState();
  if(first->city.buildingContext&&first->city.buildingContext->trade){
   need(resumed&&resumed->buildingContext&&resumed->buildingContext->trade,"restored trade context");
   const auto& original=first->city.buildingContext->trade->partners;
   for(size_t city=0;city<original.size();++city){
    const auto& a=original[city].access;const auto& b=resumed->buildingContext->trade->partners[city].access;
    need(a.buy==b.buy&&a.sell==b.sell&&a.production==b.production&&a.sourceGrid==b.sourceGrid,
         "disk restore reconstructs the source-bound city resource permissions");
    need(resumed->buildingContext->trade->partners[city].cashGiftDivisor==sourceDivisors[city],
         "v1 disk restore recovers the exact bound SAV cash gift divisor");
   }
   AppMapSurface normalSurface(root);AppCitySessionState normalSession;normalSession.crtRandom=17;
   AppCityPlayback normal(normalSurface,bound->save,bound->payload,prefs,17,0,false,&normalSession,false,&*bound);
   need(normal.prepared(),normalSurface.cityPlaybackError().c_str());
   need(normal.step(0),normal.status().refusal.c_str());auto legacy=normal.appWorld(error);need(bool(legacy),error.c_str());
   for(auto& p:legacy->world.city.buildingContext->trade->partners)p.cashGiftDivisor.reset();
   const auto legacyBytes=encodeOriginalAppWorld(*legacy,error);need(bool(legacyBytes),error.c_str());
   const auto legacyRead=decodeOriginalAppWorld(*legacyBytes,error);need(bool(legacyRead),error.c_str());
   auto appRestored=AppCityPlayback::fromAppWorld(normalSurface,*legacyRead,0,&normalSession,error);need(bool(appRestored),error.c_str());
   const auto* appCity=normalSurface.cityPlaybackState();need(appCity&&appCity->buildingContext&&appCity->buildingContext->trade,"legacy v2 trade restored");
   for(size_t city=0;city<sourceDivisors.size();++city)
    need(appCity->buildingContext->trade->partners[city].cashGiftDivisor==sourceDivisors[city],
         "legacy source-kind1 v2 recovers the bound SAV cash gift divisor");
   restored=AppCityPlayback::fromWorldSnapshot(surface,*decoded,0,&session,error);need(bool(restored),error.c_str());
  }
  const auto fifo=output/("app-fifo-"+std::to_string(sources)+".emworld");need(mkfifo(fifo.c_str(),0600)==0,"own FIFO input forlive oldworld test");
  const auto oldWorld=restored->worldSnapshot(error);need(bool(oldWorld),error.c_str());OriginalWorldSaveReceipt receipt;need(receipt.acknowledge(written,first->commitRevision,surface.worldRevision()),"save receipt currentbeforeFIFO");const auto oldReceipt=receipt.savedRevision;
  const auto started=std::chrono::steady_clock::now();const auto rejected=readOriginalWorldCheckpointFile(fifo.string(),configured,error);const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started).count();
  need(!rejected&&error=="world_io_read_bounds"&&elapsed<1000,"actualoldworld FIFO load promptlyrefuses");const auto afterFIFO=restored->worldSnapshot(error);need(bool(afterFIFO)&&originalWorldPersistentEqual(*oldWorld,*afterFIFO,error)&&receipt.savedRevision==oldReceipt,"FIFO rejection preserves all actualoldworld fields andsaved receipt");
  const auto before=restored->worldSnapshot(error);need(bool(before),error.c_str());
  for(const char* stage:{"world_before_publish","before_pixels","before_publish"}){
   const auto handle=surface.cityFigureHandle(bound->save.layers.figures->live.empty()?0:bound->save.layers.figures->live.front().slot);
   surface.setCityPublicationProbe([&](const char* point){if(std::string(point)==stage)throw std::runtime_error("authored late failure");});
   if(std::string(stage)=="world_before_publish")need(!surface.restoreWorldSnapshot(*decoded,error),"late restore failure refuses");else need(!restored->step(0),"late update failure refuses");
   const auto unchanged=surface.worldSnapshot(error);need(bool(unchanged)&&originalWorldPersistentEqual(*before,*unchanged,error),"every persistent field unchanged after failed candidate");
   need(!handle||surface.cityFigureHandleCurrent(*handle),"failed candidate retains old actor handle");surface.setCityPublicationProbe({});restored=AppCityPlayback::fromWorldSnapshot(surface,*decoded,0,&session,error);need(bool(restored),error.c_str());++failureOracles;
  }
  // Separate self-authored process reads the disk file, never original UI/game.
  const auto childOutput=output/("child-"+std::to_string(sources));std::filesystem::create_directory(childOutput);
  const auto pid=fork();need(pid>=0,"spawn own test subprocess");if(pid==0){execl(argv[0],argv[0],childOutput.c_str(),"--child",path.c_str(),static_cast<char*>(nullptr));_exit(42);}int status=0;need(waitpid(pid,&status,0)==pid&&WIFEXITED(status)&&WEXITSTATUS(status)==0,"fresh process disk restore passes");
  need(restored->step(0),restored->status().refusal.c_str());const auto next=restored->worldSnapshot(error);need(bool(next),error.c_str());const auto bytes=encodeOriginalWorldCheckpoint(*next,error);need(bool(bytes),error.c_str());
  std::vector<uint8_t> childBytes;need(detail::readFile((childOutput/"child-next.bin").string(),originalWorldFileLimit,childBytes),"child next-state file");need(*bytes==std::string(childBytes.begin(),childBytes.end()),"fresh process same logical next input gives identical whole canonical world");
  ++crossProcess;
  // Restoring a declared-premise world must replace receiver provenance.
  AppCityPlayback strict(surface,bound->save,bound->payload,prefs,17,0,false,&session,false,&*bound,true);need(strict.prepared(),"strict source prepares");strict.play();need(!strict.step(0)&&strict.status().refusal=="event_ui_5eff20_not_closed","strict unknown event gate remains refused");
  auto exp=AppCityPlayback::fromWorldSnapshot(surface,*first,0,&session,error);need(bool(exp)&&exp->status().experiment,"restore retains declared-premise label");auto forged=*first;forged.policy.experimental=false;need(!surface.restoreWorldSnapshot(forged,error)&&error=="world_snapshot_policy_promotion","savefile cannot launderzero gates asordinary");
  if(sources==0){
   // Full represented-world comparison across actual supported phase edges.
   // A before/after pair is obtained by executing the same next logical input
   // on the uninterrupted and restored owners, never by shifting the calendar.
   AppMapSurface traceSurface(root);AppCitySessionState traceSession;
   auto trace=AppCityPlayback::fromWorldSnapshot(traceSurface,*first,0,&traceSession,error);need(bool(trace),error.c_str());
   const std::set<unsigned> selected{0,15,16,17,30,31,34,35,38,39,42,43,44,45,49,50};
   for(unsigned i=0;i<51;++i){const unsigned phase=(unsigned(first->city.phase)+i)%51;
    if(selected.count(phase)){
     const auto captured=trace->worldSnapshot(error);need(bool(captured)&&captured->city.phase==phase,"actual phase matches trace");
     const auto target=output/("boundary-"+std::to_string(phase)+".emworld");const auto published=writeOriginalWorldCheckpointNew(target.string(),configured,*captured);need(published.state!=OriginalWorldPublication::NotPublished,published.error.c_str());
     const auto wire=readOriginalWorldCheckpointFile(target.string(),configured,error);need(bool(wire),error.c_str());const auto state=decodeOriginalWorldCheckpoint(*wire,error);need(bool(state),error.c_str());
     AppMapSurface other(root);AppCitySessionState otherSession;auto mirror=AppCityPlayback::fromWorldSnapshot(other,*state,0,&otherSession,error);need(bool(mirror),error.c_str());
     const bool a=trace->step(0),b=mirror->step(0);need(a==b&&trace->status().refusal==mirror->status().refusal,"phase-edge next result/refusal equal");
     const auto x=trace->worldSnapshot(error),y=mirror->worldSnapshot(error);need(bool(x)&&bool(y)&&originalWorldPersistentEqual(*x,*y,error),"phase-edge entire persistent world equals uninterrupted continuation");++boundaries;
    }else need(trace->step(0),trace->status().refusal.c_str());
   }
   // Host zero/wrap and paused host gaps must not become offline catch-up.
   auto near=*first;near.continuation.admission=UINT32_MAX-2;near.continuation.session.admissionClock=near.continuation.admission;
   auto clock=AppCityPlayback::fromWorldSnapshot(traceSurface,near,0,&traceSession,error);need(bool(clock),error.c_str());
   need(!clock->tick(999999),"paused host elapsed cannot advance");clock->play();need(!clock->tick(999999),"first resumed tick reanchors");
   need(clock->tick(999999+clock->status().intervalMs),"logical admission crossesuint32 wrap once");const auto after=clock->worldSnapshot(error);need(bool(after)&&after->continuation.updates==near.continuation.updates+1,"wrap performsone update only");
   const auto revision=traceSurface.worldRevision();OriginalMapCamera camera;camera.width=128;camera.height=96;camera.centerX=camera.centerY=1;
   const auto view=clock->render(camera);need(view.image.valid()&&traceSurface.worldRevision()>revision,"draw-only camera change invalidates earlier revision");
   const auto carried=traceSession;AppCityPlayback fresh(traceSurface,bound->save,bound->payload,prefs,123,traceSession.admissionClock,false,&traceSession,false,&*bound);
   need(fresh.prepared()&&traceSession.crtRandom==carried.crtRandom&&traceSession.randomHistory.cursor==carried.randomHistory.cursor,"SAV load afterdiskrestore carriesprocess session");
  }
  ++sources;std::cout<<"{\"source_completed\":"<<sources<<",\"failure_oracles\":"<<failureOracles<<",\"cross_process\":"<<crossProcess<<"}\n"<<std::flush;
 }
 std::cout<<"{\"passed\":true,\"real_sources\":"<<sources<<",\"fullworld_failure_oracles\":"<<failureOracles<<",\"fresh_process_disk_cases\":"<<crossProcess<<",\"phase_edge_disk_cases\":"<<boundaries<<",\"checks\":"<<checks<<",\"original_game_started\":false}\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
