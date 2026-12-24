// SPDX-License-Identifier: MIT
// Run the zoom2 campaign through the production AppKit controls. Mouse events
// are delivered only to this test application's own window.
#define main emperorAppEntryNotExecuted
#include "main.mm"
#undef main
#include <iostream>
#include <stdexcept>

static void requireCampaign(bool ok,const std::string& message) {
    if(!ok)throw std::runtime_error(message);
}

@interface CampaignWindowHarness : EmperorAppDelegate
- (void)exerciseSource:(const std::string&)source;
- (void)exerciseOpening:(const std::string&)package;
- (void)exerciseBankruptcy:(NSString*)entry;
- (void)exerciseFinale:(const std::string&)package;
- (void)exerciseEarnedXiaFour:(NSString*)victory;
- (void)exerciseXiaReturn:(NSString*)source earned:(BOOL)earned;
- (void)exerciseEarnedXiaSix:(NSString*)victory;
- (void)exerciseEarnedQin:(NSString*)victory;
@end

@implementation CampaignWindowHarness {
    uint64_t _testNow;
    NSURL* _checkpointURL;
}
- (uint64_t)cityPlaybackNowMs { return _testNow; }
- (void)clickButton:(NSButton*)button {
    NSPoint point=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
    requireCampaign(button.window==_window && _window.visible && !button.hidden && button.enabled &&
                    [_window.contentView hitTest:point]==button,std::string("campaign button must be visible and hittable: ")+(button.title.UTF8String?:""));
    auto event=[&](NSEventType type){
        return [NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
    };
    [_window sendEvent:event(NSEventTypeLeftMouseDown)];
    [_window sendEvent:event(NSEventTypeLeftMouseUp)];
}
- (NSURL*)chooseNewWorldCheckpointURL { return _checkpointURL; }
- (NSURL*)chooseWorldCheckpointURL { return _checkpointURL; }
- (NSString*)continuedCityDigest {
    while(_cityPlayback->status().updates<125){
        _testNow+=_cityPlayback->status().intervalMs;
        [self onCityStep:nil];
        requireCampaign(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,_cityPlayback->status().refusal);
    }
    auto image=[_originalMapImage.image CGImageForProposedRect:nullptr context:nil hints:nil];
    requireCampaign(image!=nullptr,"restored city image");
    CFDataRef pixels=CGDataProviderCopyData(CGImageGetDataProvider(image));
    requireCampaign(pixels!=nullptr,"restored city pixels");
    auto pixelHash=game_lab::originalWorldDigest(CFDataGetBytePtr(pixels),CFDataGetLength(pixels));
    CFRelease(pixels);
    game_lab::original_world_codec_detail::Writer state;
    state.v2=true;state.value(*_originalMapSurface->cityPlaybackState());state.value(_cityImageCamera);state.value(pixelHash);
    auto digest=game_lab::originalWorldDigest(state.bytes.data(),state.bytes.size());
    return [[NSData dataWithBytes:digest.data() length:digest.size()] base64EncodedStringWithOptions:0];
}
- (void)resumeBuiltCity:(NSString*)file expected:(NSString*)expected {
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:file];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->status().updates==100&&
        _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,_cityPlaybackMessage);
    requireCampaign([[self continuedCityDigest] isEqualToString:expected],"resumed city state, camera and pixels must match");
    [_window orderOut:nil];
}
- (void)exerciseBankruptcy:(NSString*)entry {
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:entry];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    const auto before=_cityPlayback->status().updates;
    std::string error;auto authored=_cityPlayback->appWorld(error);requireCampaign(bool(authored),error);
    authored->world.city.bankruptcyObserved=true;
    NSString* name=[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"];
    NSURL* failed=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
    const auto publication=game_lab::writeOriginalAppWorldNew(failed.path.UTF8String,_resourceRoot.configuredDirectory(),*authored);
    requireCampaign(publication.state==game_lab::OriginalWorldPublication::PublishedDurable,publication.error);
    _checkpointURL=failed;[self onWorldOpen:nil];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::Bankruptcy,"cold failure is visible");
    _checkpointURL=[NSURL fileURLWithPath:entry];[self clickButton:_cityEnterButton];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::None&&_cityPlayback->status().updates==before,"failure button restores selected entry checkpoint");
    NSError* e=nil;requireCampaign([NSFileManager.defaultManager removeItemAtURL:failed error:&e],"remove authored failure checkpoint");
    [_window orderOut:nil];
}
- (void)exerciseFinale:(const std::string&)package {
    [self setupWindow];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:0];
    std::vector<std::string> campaignRows;
    for(const auto& entry:_originalMapSources)
        if(entry.kind==game_lab::OriginalMapSourceKind::PakCity&&entry.mission&&*entry.mission==0&&
           std::find(campaignRows.begin(),campaignRows.end(),entry.relativePath)==campaignRows.end())
            campaignRows.push_back(entry.relativePath);
    const auto row=std::find(campaignRows.begin(),campaignRows.end(),package);
    requireCampaign(row!=campaignRows.end(),"last-city test package is present");
    [self onChooseOriginalCampaign:nil];
    [self startCampaignRow:NSInteger(row-campaignRows.begin()) difficulty:2];
    [_campaignBrowserPanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    const auto city=_originalMapSurface->campaignCityView();
    requireCampaign(city&&city->package==package&&city->mission==0,"one-city finale fixture loaded");
    _testNow=_cityPlayback->status().intervalMs;
    requireCampaign(_cityPlayback->step(_testNow),_cityPlayback->status().refusal);
    std::string error;
    auto result=_cityPlayback->appWorld(error);requireCampaign(bool(result),error);
    result->world.camera.reset();
    // Seed only victory in the last authored city to exercise the UI and
    // checkpoint contract, not to claim a natural win of this campaign.
    result->world.city.goalCompletionObserved=true;
    const auto save=[&](const game_lab::OriginalAppWorld& world){
        NSString* name=[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"];
        NSURL* url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
        const auto publication=game_lab::writeOriginalAppWorldNew(url.path.UTF8String,_resourceRoot.configuredDirectory(),world);
        requireCampaign(publication.state==game_lab::OriginalWorldPublication::PublishedDurable,publication.error);
        return url;
    };
    NSURL* victory=save(*result);
    _checkpointURL=victory;[self onWorldOpen:nil];
    const auto center=_originalMapSurface->campaignOpeningCameraCenter();
    requireCampaign(_cityImageCamera&&std::abs(_cityImageCamera->centerX-center.x)<1e-9&&
        std::abs(_cityImageCamera->centerY-center.y)<1e-9&&(center.x>0||center.y>0),
        "camera-less checkpoint focuses the active city rather than the origin");
    requireCampaign(_cityPlaybackMessage=="已读取存档，游戏已暂停。","restore shows plain player status");
    const auto viewport=[self cityCameraForViewport:*_cityImageCamera];
    requireCampaign(_cityImageCamera->width==viewport.width&&_cityImageCamera->height==viewport.height&&
        std::abs(game_lab::originalMapEffectiveScale(*_cityImageCamera)-0.75)<1e-9,
        "camera-less checkpoint fills the current viewport at the ordinary zoom");
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::Proceed,"terminal city shows the ordinary victory action first");
    [self clickButton:_cityProceedButton];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::CampaignComplete&&
        [_cityEnterButton.title isEqualToString:@"返回主菜单"],"terminal victory offers home rather than a nonexistent next city");
    const auto revision=_originalMapSurface->worldRevision();
    requireCampaign(!_cityPlayback->startNextCampaignCity(2)&&_originalMapSurface->cityPlaybackError()=="campaign_complete"&&
        _originalMapSurface->worldRevision()==revision,"a stale next-city action does not mutate the final city");
    auto settled=_cityPlayback->appWorld(error);requireCampaign(bool(settled),error);
    NSURL* completed=save(*settled);
    _checkpointURL=completed;[self onWorldOpen:nil];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::CampaignComplete,
        "fresh playback from the settled checkpoint still recognizes the authored end");
    [self clickButton:_cityEnterButton];
    requireCampaign(_navBar.selectedSegment==0&&!_mainMenuView.hidden,"completion returns to the title screen");
    NSError* failure=nil;
    requireCampaign([NSFileManager.defaultManager removeItemAtURL:victory error:&failure]&&
        [NSFileManager.defaultManager removeItemAtURL:completed error:&failure],"clean up generated finale checkpoints");
    [_window orderOut:nil];
}
- (void)exerciseEarnedXiaSix:(NSString*)victory {
    using namespace game_lab;
    [self setupWindow];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:victory];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    constexpr auto package="Campaigns/1 Xia Dynasty - Tutorials.pak";
    std::string error;
    auto world=_cityPlayback->appWorld(error);requireCampaign(bool(world),error);
    const auto& old=world->world.city;
    using K=OriginalScenarioGoal::Kind;
    requireCampaign(world->campaign&&world->campaign->relativePath==package&&
        world->campaign->currentMission==5&&old.buildingContext&&
        old.buildingContext->populationTotal.value_or(0)>=1500&&
        old.goalCompletionObserved&&!world->victoryProceeded&&
        [self pendingCityChoice]==AppCampaignChoice::Proceed&&!_cityPlaybackTimer,
        "earned Xia VI must meet population and hold Proceed before completion");
    requireCampaign(old.activeGoals&&old.activeGoals->size()==2&&
        old.activeGoals->at(0).kind==K::Population&&old.activeGoals->at(0).target==1500&&
        old.activeGoals->at(0).current>=1500&&
        old.activeGoals->at(1).kind==K::YearlyProduction&&old.activeGoals->at(1).selector==21&&
        old.activeGoals->at(1).target==2000&&old.activeGoals->at(1).current>=2000&&
        old.activeGoals->at(1).current>=old.buildingContext->previousYearProduction[21],
        "earned Xia VI goals must record 1500 population and 2000 annual weapons");
    const auto n=_cityPlayback->status().updates;
    const auto pop=*old.buildingContext->populationTotal;
    const auto weapons=old.activeGoals->at(1).current;
    requireCampaign([_cityOutcomeBanner.primaryButton.title isEqualToString:@"结算本关"]&&
        [_cityProceedButton.title isEqualToString:_cityOutcomeBanner.primaryButton.title],
        "final victory offers settlement without promising another mission");
    [self clickButton:_cityOutcomeBanner.primaryButton];
    requireCampaign([self pendingCityChoice]==AppCampaignChoice::CampaignComplete&&
        [_cityEnterButton.title isEqualToString:@"返回主菜单"]&&
        [_cityPlaybackStatus.stringValue containsString:@"战役完成"],
        "Xia VI final victory displays 战役完成 and 返回主菜单");
    const auto revision=_originalMapSurface->worldRevision();
    requireCampaign(!_cityPlayback->startNextCampaignCity(2)&&
        _originalMapSurface->cityPlaybackError()=="campaign_complete"&&
        _originalMapSurface->worldRevision()==revision,
        "stale next-city action does not mutate completed Xia campaign");
    auto settled=_cityPlayback->appWorld(error);requireCampaign(bool(settled),error);
    NSURL* completed=[NSURL fileURLWithPath:[NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    const auto publication=writeOriginalAppWorldNew(completed.path.UTF8String,_resourceRoot.configuredDirectory(),*settled);
    requireCampaign(publication.state==OriginalWorldPublication::PublishedDurable,publication.error);
    _checkpointURL=completed;[self onWorldOpen:nil];
    requireCampaign([self pendingCityChoice]==AppCampaignChoice::CampaignComplete&&
        [_cityEnterButton.title isEqualToString:@"返回主菜单"]&&
        [_cityPlaybackStatus.stringValue containsString:@"战役完成"],
        "cold reload of completed Xia VI checkpoint preserves 战役完成");
    requireCampaign([_cityOutcomeBanner.primaryButton.title isEqualToString:@"返回主菜单"],
        "reloaded completion card has the same destination as the HUD");
    [self clickButton:_cityOutcomeBanner.primaryButton];
    requireCampaign(_navBar.selectedSegment==0&&!_mainMenuView.hidden,
        "Xia VI campaign completion returns to the main menu");
    NSError* failure=nil;
    requireCampaign([NSFileManager.defaultManager removeItemAtURL:completed error:&failure],
        "clean up temporary Xia VI completed checkpoint");
    [_window orderOut:nil];
    std::cout<<"PASS: earned Xia VI victory at N="<<n<<" pop="<<pop<<" weapons="<<weapons
             <<", CampaignComplete (战役完成), cold reload and return to main menu\n";
}
- (void)exerciseEarnedQin:(NSString*)victory {
    using namespace game_lab;
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:victory];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    constexpr auto qin="Campaigns/4 Qin Dynasty.pak";
    const auto entry=_originalMapSurface->campaignCityView();
    requireCampaign(entry&&entry->package==qin&&entry->mission<2&&
        [self pendingCityChoice]==AppCampaignChoice::Proceed&&!_cityPlaybackTimer,"expected a Qin I or II victory");
    const auto chapter=entry->mission;
    const auto n=_cityPlayback->status().updates;
    const auto* earned=_originalMapSurface->cityPlaybackState();
    requireCampaign(earned&&earned->goalCompletionObserved&&earned->activeGoals&&earned->activeGoals->size()==2&&
        std::all_of(earned->activeGoals->begin(),earned->activeGoals->end(),[](const auto& goal){
            return goal.target>0&&goal.current>=goal.target;
        }),"both live Qin targets must be met before Proceed");
    if(chapter==1){
        requireCampaign(earned->scenarioMessages&&earned->scenarioMessages->count>19,"missing Qin II event 19");
        const auto& event=earned->scenarioMessages->records[19];
        requireCampaign(event[2]==22&&event[96]==9&&(game_lab::detail::u32(event.data()+40)&0x20000)&&
            game_lab::detail::i16(event.data()+28)==1,"expected Qin II's pending city-relation event");
    }
    [self clickButton:_cityProceedButton];
    const auto checkPhase=[&](unsigned mission,AppCampaignChoice choice){
        const auto view=_originalMapSurface->campaignCityView();
        requireCampaign(view&&view->package==qin&&view->mission==mission&&
            [self pendingCityChoice]==choice&&_cityPlayback->status().updates==n&&!_cityPlaybackTimer,
            "Qin handoff at N="+std::to_string(n)+": "+_cityPlaybackMessage);
    };
    checkPhase(chapter,AppCampaignChoice::EnterCity);
    if(chapter==1){
        const auto& settled=*_originalMapSurface->cityPlaybackState();
        const auto& partners=settled.buildingContext->trade->partners;
        requireCampaign((settled.scenarioMessages->records[19][40]&4)&&!(partners[1].blocked&4)&&
            !partners[10].enabled&&partners[1].relations[0].state==0&&partners[0].relations[1].state==0,
            "Qin II must apply all three pending city events in order");
    }
    [self clickButton:_cityEnterButton];
    checkPhase(chapter+1,AppCampaignChoice::None);
    NSURL* next=[NSURL fileURLWithPath:[NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    _checkpointURL=next;[self onWorldSave:nil];
    requireCampaign(_worldReceipt.savedRevision&&[NSFileManager.defaultManager fileExistsAtPath:next.path],
        "saving the new Qin city failed: "+_cityPlaybackMessage);
    // Loading the earned victory again distinguishes a successful reload from a no-op.
    _checkpointURL=[NSURL fileURLWithPath:victory];[self onWorldOpen:nil];
    checkPhase(chapter,AppCampaignChoice::Proceed);
    _checkpointURL=next;[self onWorldOpen:nil];
    checkPhase(chapter+1,AppCampaignChoice::None);
    for(unsigned tick=1;tick<=100;++tick){
        @autoreleasepool {
            _testNow+=_cityPlayback->status().intervalMs;[self onCityStep:nil];
            requireCampaign(_cityPlayback->status().updates==n+tick,_cityPlayback->status().refusal);
        }
    }
    requireCampaign([self pendingCityChoice]==AppCampaignChoice::None&&
        [_originalMapImage.accessibilityLabel containsString:[NSString stringWithFormat:@"N=%llu",
            static_cast<unsigned long long>(n+100)]],"the reloaded Qin city must display the advanced frame");
    requireCampaign([NSFileManager.defaultManager removeItemAtURL:next error:nil],"remove temporary Qin checkpoint");
    [_window orderOut:nil];
    std::cout<<"PASS: earned Qin "<<chapter+1<<" at N="<<n<<", Proceed, enter "<<chapter+2
             <<", reload both cities and advance 100 updates to N="<<n+100<<"\n";
}
- (void)exerciseXiaReturn:(NSString*)source earned:(BOOL)earned {
    using namespace game_lab;
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:source];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    std::string error;
    auto world=_cityPlayback->appWorld(error);requireCampaign(bool(world),error);
    const auto& old=world->world.city;
    constexpr auto package="Campaigns/1 Xia Dynasty - Tutorials.pak";
    requireCampaign(world->campaign&&world->campaign->relativePath==package&&
        world->campaign->currentMission==4&&old.buildingContext&&old.buildingContext->populationTotal.value_or(0)>0&&
        !old.buildings.empty(),"expected an occupied Xia V city");
    std::vector<uint8_t> pak;
    requireCampaign(detail::readFile(_resourceRoot.resolve(package),128u<<20,pak),"read Xia campaign");
    const auto missionV=originalCampaignMissionData(pak,4,&error,&_resourceRoot);
    const auto missionVI=originalCampaignMissionData(pak,5,&error,&_resourceRoot);
    requireCampaign(missionV&&missionVI&&missionVI->savedCitySource==4,"Xia VI must refer to Xia V");
    const auto goalsV=originalCampaignActiveGoals(*missionV,4);
    const auto goalsVI=originalCampaignActiveGoals(*missionVI,5);
    const auto flagsVI=cityMissionStructureFlags(missionVI->scenario);
    requireCampaign(goalsV&&goalsVI&&flagsVI,"Xia campaign goals and VI structure permissions");
    const auto matchesGoals=[](const auto& actual,const auto& authored){
        return actual.size()==authored.size()&&std::equal(actual.begin(),actual.end(),authored.begin(),
            [](const auto& a,const auto& b){return a.kind==b.kind&&a.selector==b.selector&&a.target==b.target;});
    };
    NSURL* fixture=nil;
    if(earned){
        using K=OriginalScenarioGoal::Kind;
        requireCampaign([self pendingCityChoice]==AppCampaignChoice::Proceed&&old.goalCompletionObserved&&
            !world->victoryProceeded&&old.activeGoals&&matchesGoals(*old.activeGoals,*goalsV)&&old.activeGoals->size()==2&&
            old.activeGoals->at(0).kind==K::Housing&&old.activeGoals->at(0).selector==14&&old.activeGoals->at(0).target==40&&
            old.activeGoals->at(1).kind==K::YearlyProduction&&old.activeGoals->at(1).selector==24&&old.activeGoals->at(1).target==500&&
            std::all_of(old.activeGoals->begin(),old.activeGoals->end(),[](const auto& g){return g.target>0&&g.current>=g.target;}),
            "earned Xia V must meet both authored goals before Proceed");
        int64_t residents=0;
        for(const auto& [slot,building]:old.buildings){
            (void)slot;const auto& state=building.state;const auto& input=state.inputs;
            if(state.building.type>=14&&state.building.type<=17&&input.house&&input.houseInUse&&
               (input.alive==1||input.alive==3))residents+=input.residents;
        }
        // Annual production goals retain the highest settled year. The
        // natural playthrough regression establishes that historical output;
        // the most recent year's counter can legitimately be lower or zero.
        requireCampaign(residents>=40&&residents==old.activeGoals->at(0).current&&
            old.activeGoals->at(1).current>=500&&
            old.activeGoals->at(1).current>=old.buildingContext->previousYearProduction[24],
            "live elite residents and historical silk goal must support victory");
    }else{
        requireCampaign([self pendingCityChoice]==AppCampaignChoice::None&&!_cityPlayback->startNextCampaignCity(2),
            "seeded case requires an unfinished Xia V city");
        // Test the buttons and saved-city source only. No earned victory is claimed.
        world->world.city.goalCompletionObserved=true;
        fixture=[NSURL fileURLWithPath:[NSTemporaryDirectory()
            stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
        const auto saved=writeOriginalAppWorldNew(fixture.path.UTF8String,_resourceRoot.configuredDirectory(),*world);
        requireCampaign(saved.state==OriginalWorldPublication::PublishedDurable,saved.error);
        _checkpointURL=fixture;[self onWorldOpen:nil];
        requireCampaign([self pendingCityChoice]==AppCampaignChoice::Proceed,"seeded Xia V Proceed");
    }
    const auto camera=_cityImageCamera;
    [self clickButton:_cityProceedButton];
    requireCampaign([self pendingCityChoice]==AppCampaignChoice::EnterCity,"Xia V settled after Proceed");
    _checkpointURL=nil; // A file picker would cancel here and leave mission V active.
    [self clickButton:_cityEnterButton];
    const auto check=[&]{
        const auto next=_cityPlayback->appWorld(error);requireCampaign(bool(next),error);
        const auto& city=next->world.city;
        requireCampaign(next->campaign&&next->campaign->currentMission==5&&next->opening&&next->opening->mission==5&&
            city.buildingContext&&city.buildingContext->treasury==6000&&city.buildingContext->elapsedYears==-1876&&
            city.buildingContext->populationTotal==old.buildingContext->populationTotal&&
            city.activeGoals&&matchesGoals(*city.activeGoals,*goalsVI)&&city.scenarioMessages&&city.scenarioMessages->count==3&&
            !city.goalCompletionObserved&&!next->victoryProceeded&&[self pendingCityChoice]==AppCampaignChoice::None&&
            next->world.continuation.updates==world->world.continuation.updates,"Xia VI entry: "+_cityPlaybackMessage);
        original_world_codec_detail::Writer before,after;
        before.v2=after.v2=true;
        before.value(old.buildings);before.value(old.figures.figures);before.value(old.figures.goods);
        after.value(city.buildings);after.value(city.figures.figures);after.value(city.figures.goods);
        requireCampaign(before.bytes==after.bytes,"Xia VI must retain the occupied city and its carts");
        for(unsigned type=1;type<=272;++type){
            const auto expected=cityMissionConstructionRefusal(*city.buildingContext,type,&*flagsVI);
            requireCampaign(_originalMapSurface->missionConstructionRefusal(type)==expected,
                "Xia VI construction permissions must match the authored scenario for type "+std::to_string(type));
        }
    };
    check();
    requireCampaign(camera&&_cityImageCamera&&camera->centerX==_cityImageCamera->centerX&&
        camera->centerY==_cityImageCamera->centerY,"Xia VI keeps the current camera");
    NSURL* next=[NSURL fileURLWithPath:[NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    _checkpointURL=next;[self onWorldSave:nil];
    requireCampaign(_worldReceipt.savedRevision&&[NSFileManager.defaultManager fileExistsAtPath:next.path],
        "ordinary Xia VI save failed: "+_cityPlaybackMessage);
    _checkpointURL=[NSURL fileURLWithPath:source];[self onWorldOpen:nil];
    const auto restoredV=_originalMapSurface->campaignCityView();
    requireCampaign(restoredV&&restoredV->mission==4&&[self pendingCityChoice]==
        (earned?AppCampaignChoice::Proceed:AppCampaignChoice::None),"reloaded original Xia V");
    _checkpointURL=next;[self onWorldOpen:nil];check();
    const auto* mapSource=[self selectedCampaignMission];
    requireCampaign(mapSource&&mapSource->mission==4&&_cityCampaignLabel.find("第 6 关")!=std::string::npos,
                    "Xia VI keeps the active label while using Xia V's map in the browser");
    for(unsigned tick=1;tick<=100;++tick){
        @autoreleasepool {
            _testNow+=_cityPlayback->status().intervalMs;[self onCityStep:nil];
            requireCampaign(_cityPlayback->status().updates==world->world.continuation.updates+tick,_cityPlayback->status().refusal);
        }
    }
    requireCampaign((!fixture||[NSFileManager.defaultManager removeItemAtURL:fixture error:nil])&&
        [NSFileManager.defaultManager removeItemAtURL:next error:nil],"remove return-city test files");
    [_window orderOut:nil];
    std::cout<<"PASS: "<<(earned?"earned":"seeded")<<" Xia V Proceed, live Xia VI, save, reload and advance 100 updates\n";
}
- (void)exerciseEarnedXiaFour:(NSString*)victory {
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    _testNow=300000;_checkpointURL=[NSURL fileURLWithPath:victory];[self onWorldOpen:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    const auto chapter=[&](unsigned expected){
        const auto view=_originalMapSurface->campaignCityView();
        return view&&view->package=="Campaigns/1 Xia Dynasty - Tutorials.pak"&&view->mission==expected;
    };
    const auto n=_cityPlayback->status().updates;
    requireCampaign(chapter(3)&&[self pendingCityChoice]==game_lab::AppCampaignChoice::Proceed&&!_cityPlaybackTimer,
        "controlled Xia IV victory is visible and holds time");
    const auto& goals=_originalMapSurface->cityPlaybackState()->activeGoals;
    requireCampaign(goals&&goals->size()==3&&goals->at(0).current>=500&&goals->at(1).current>=1&&
        goals->at(2).current>=400,"win has independently met all three native Xia IV goals");
    const auto* earned=_originalMapSurface->cityPlaybackState();
    requireCampaign(earned&&earned->buildingContext&&earned->figures.buildings,
        "victory checkpoint must expose its city and building ledger");
    const auto shown=cityGoalsForDisplay(*earned);
    requireCampaign(shown&&shown->at(1).current==goals->at(1).current&&
        game_lab::missionGoalValue(shown->at(0).kind,500)=="500"&&
        game_lab::missionGoalValue(shown->at(2).kind,399)=="3.99"&&
        game_lab::missionGoalValue(shown->at(2).kind,shown->at(2).target)=="4",
        "the goals window counts people and partners directly and jade in loads without rounding up");
    const auto citySignature=[&](){
        const auto* state=_originalMapSurface->cityPlaybackState();
        const auto& context=*state->buildingContext;
        std::vector<std::tuple<size_t,unsigned,unsigned,unsigned>> sites;
        std::vector<std::tuple<size_t,unsigned,unsigned>> stores;
        for(const auto& [slot,entry]:state->buildings){
            const auto& building=entry.state.building;
            sites.emplace_back(slot,building.type,building.x,building.y);
        }
        for(const auto& [slot,row]:*state->figures.buildings){
            if(!row.storage)continue;
            for(const auto& bay:*row.storage)if(bay.amount)stores.emplace_back(slot,bay.resource,bay.amount);
        }
        return std::make_tuple(std::move(sites),std::move(stores),context.populationTotal,context.treasury,
            context.previousYearProduction,_originalMapResult.terrain.flags);
    };
    const auto originalCity=citySignature();
    const auto entryCamera=_originalMapImage.image;
    [self onCityStep:nil];[self onCityPlay:nil];
    requireCampaign(_cityPlayback->status().updates==n&&!_cityPlaybackTimer&&_originalMapImage.image==entryCamera,
        "victory holds the original city and frame before player choice");
    [self clickButton:_cityProceedButton];
    requireCampaign(chapter(3)&&_cityPlayback->status().updates==n&&
        [self pendingCityChoice]==game_lab::AppCampaignChoice::EnterCity,"victory confirms before the separate city entry");
    [self clickButton:_cityEnterButton];
    const auto checkFifth=[&](){
        const auto* city=_originalMapSurface->cityPlaybackState();
        requireCampaign(chapter(4)&&[self pendingCityChoice]==game_lab::AppCampaignChoice::None&&
            _cityPlayback->status().updates==n&&city&&city->buildings.empty()&&city->buildingContext&&
            city->buildingContext->populationTotal==0&&city->buildingContext->treasury==9000,
            "Xia V starts independently at the preserved tick with its own population and treasury");
    };
    checkFifth();
    [self clickButton:_cityGoalsButton];
    // The live title uses the Xia V briefing (EmperorMM row 431).
    requireCampaign([_cityPlayerGoals.report hasPrefix:@"二里头的贵族\n"]&&
        [_cityPlayerGoals.report containsString:@"住宅人口 · 富足庭院及以上  0 / 40"]&&[_cityPlayerGoals.report containsString:@"丝绸最高年产量（担）  0 / 5"]&&
        _cityPlayerGoals.superview,
        "Xia V shows its own briefing and two fresh goals");
    [self clickButton:_cityPlayerGoals.backButton];
    NSURL* next=[NSURL fileURLWithPath:[NSTemporaryDirectory()
        stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    _checkpointURL=next;[self onWorldSave:nil];
    requireCampaign(_worldReceipt.savedRevision.has_value()&&[NSFileManager.defaultManager fileExistsAtPath:next.path],
        "save entered Xia V: "+_cityPlaybackMessage);
    [self onWorldOpen:nil];checkFifth();
    for(unsigned tick=0;tick<100;++tick) {
        @autoreleasepool {
            _testNow+=_cityPlayback->status().intervalMs;[self onCityStep:nil];
            requireCampaign(_cityPlayback->status().updates==n+tick+1,_cityPlayback->status().refusal);
        }
    }
    requireCampaign(chapter(4)&&[self pendingCityChoice]==game_lab::AppCampaignChoice::None&&!_cityPlaybackTimer&&
        [_originalMapImage.accessibilityLabel containsString:[NSString stringWithFormat:@"N=%llu",
            static_cast<unsigned long long>(n+100)]],"reopened Xia V advances 100 ticks and updates the visible city");
    _checkpointURL=[NSURL fileURLWithPath:victory];[self onWorldOpen:nil];
    requireCampaign(chapter(3)&&_cityPlayback->status().updates==n&&
        [self pendingCityChoice]==game_lab::AppCampaignChoice::Proceed&&citySignature()==originalCity,
        "return via the original Xia IV save preserves terrain, located buildings, stores, population and jade tally");
    requireCampaign([NSFileManager.defaultManager removeItemAtURL:next error:nil],"remove temporary Xia V checkpoint");
    [_window orderOut:nil];
    std::cout<<"PASS: Xia IV cold victory / native Proceed / Enter / Xia V save and read / 100 steps then restore Xia IV; N="<<n+100<<"\n";
}
- (void)exerciseBuiltCityCheckpoint {
    requireCampaign(_cityPlayback->placeLaborersCamp(52,50),"place camp before saving");
    [self renderCityPlaybackFrame];
    NSString* name=[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"];
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
    [self onWorldSave:nil];requireCampaign(_worldReceipt.savedRevision.has_value(),_cityPlaybackMessage);
    NSTask* child=[NSTask new];child.executableURL=NSBundle.mainBundle.executableURL;
    child.arguments=@[@"--resume-built-city",_checkpointURL.path,[self continuedCityDigest]];
    NSError* error=nil;requireCampaign([child launchAndReturnError:&error],"launch independent campaign restore");
    [child waitUntilExit];requireCampaign(child.terminationStatus==0,"independent campaign restore failed");
    requireCampaign([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:&error],"clean up generated checkpoint");
}
- (void)exerciseOpening:(const std::string&)package {
    [self setupWindow];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:0];[_window makeKeyAndOrderFront:nil];
    NSButton* choose=nil;
    for(NSView* group in _mainMenuView.subviews)for(NSView* item in group.subviews)
        if([item isKindOfClass:[NSButton class]]&&[item.accessibilityIdentifier isEqualToString:@"original-campaign-picker"])choose=(NSButton*)item;
    requireCampaign(choose!=nil,"campaign chooser on home screen");
    [self clickButton:choose];
    [_campaignBrowserPanel orderOut:nil];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    auto selected=std::find_if(_originalMapVisibleSources.begin(),_originalMapVisibleSources.end(),[&](size_t index){
        const auto& source=_originalMapSources.at(index);
        return source.relativePath==package&&source.mission==0;
    });
    requireCampaign(selected!=_originalMapVisibleSources.end(),"campaign opening missing from picker");
    [_originalMapPicker selectItemAtIndex:selected-_originalMapVisibleSources.begin()];[self onOriginalMapChanged:nil];
    requireCampaign(!_cityPlayback,"preview must precede campaign startup");
    [self clickButton:_cityGoalsButton];
    requireCampaign(!_cityPlayback&&!_cityGoalsPanel&&_cityPlayerGoals.window==_window,"preview cannot start playback");
    if(package=="Campaigns/2 Shang Dynasty.pak")
        requireCampaign([_cityPlayerGoals.report containsString:@"住宅"]&&[_cityPlayerGoals.report containsString:@"— / "],"Shang housing preview");
    [self clickButton:_cityPlayerGoals.backButton];
    _testNow=1000;
    // Single-step is now a menu action, not a visible HUD button.
    [self onCityStep:nil];
    requireCampaign(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    requireCampaign(_cityPlayback->status().updates==1,_cityPlayback->status().refusal);
    auto view=_originalMapSurface->campaignCityView();
    requireCampaign(view&&view->package==package&&view->mission==0,"running city matches selected mission");
    [self clickButton:_cityGoalsButton];
    const auto* active=_originalMapSurface->cityPlaybackState();
    requireCampaign(active&&active->activeGoals&&_cityPlayerGoals.window==_window&&!_cityGoalsPanel&&
        ![_cityPlayerGoals.report containsString:@"N="]&&![_cityPlayerGoals.report containsString:@".pak"],"live player goals");
    std::cout<<"Opened "<<_cityPlayerGoals.report.UTF8String<<"\n";
    for(const auto& g:*active->activeGoals)
        requireCampaign([_cityPlayerGoals.report containsString:[NSString stringWithFormat:@"  %d / %d",g.current,g.target]],"live values");
    [self clickButton:_cityPlayerGoals.backButton];
    [self onCityGoalDiagnostics:nil];
    requireCampaign([_cityGoalsText.string containsString:@"N=1"]&&!_cityGoalThreshold.enabled,"explicit developer goals");
    [_cityGoalsPanel orderOut:nil];
    const auto cadence=_cityPlayback->status().intervalMs;
    while(_cityPlayback->status().updates<99){
        _testNow+=cadence;
        requireCampaign(_cityPlayback->step(_testNow),_cityPlayback->status().refusal);
    }
    _testNow+=cadence;[self onCityStep:nil];
    requireCampaign(_cityPlayback->status().updates==100&&
        [_originalMapImage.accessibilityLabel containsString:@"N=100"],"render campaign city after 100 updates");
    if(package=="Campaigns/4 Qin Dynasty.pak"){
        const auto& city=*_originalMapSurface->cityPlaybackState();
        requireCampaign(city.buildings.size()==61&&city.buildings.at(1).state.inputs.alive==1&&
            city.buildings.at(1).state.inputs.roadX==7&&city.buildings.at(1).state.inputs.roadY==67&&
            city.buildings.at(33).state.inputs.alive==1&&city.buildings.at(33).state.inputs.roadX==132,
            "Qin N100 activates the canal endpoints and selects their roads");
        [self exerciseBuiltCityCheckpoint];
    }
    [_window orderOut:nil];
}
- (void)exerciseSource:(const std::string&)source {
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    // The Shang fixture below plays from a SAV. First exercise the independent
    // PAK picker and its authored goals while no running city exists.
    for(unsigned mission=0;mission<2;++mission){
        auto entry=std::find_if(_originalMapVisibleSources.begin(),_originalMapVisibleSources.end(),[&](size_t i){
            const auto& candidate=_originalMapSources.at(i);
            return candidate.relativePath=="Campaigns/2 Shang Dynasty.pak"&&candidate.mission==mission;
        });
        requireCampaign(entry!=_originalMapVisibleSources.end(),"missing Shang mission in campaign picker");
        [_originalMapPicker selectItemAtIndex:entry-_originalMapVisibleSources.begin()];[self onOriginalMapChanged:nil];
        [self clickButton:_cityGoalsButton];
        requireCampaign([_cityPlayerGoals.report containsString:mission?@"年度利润":@"住宅"]&&
            [_cityPlayerGoals.report containsString:@"— / "]&&!_cityGoalsPanel&&!_cityPlayback,
            "selected mission supplies its own goals before play");
        std::cout<<"Preview "<<_cityPlayerGoals.report.UTF8String<<"\n";
        [self clickButton:_cityPlayerGoals.backButton];
    }
    const auto selected=std::find_if(_originalMapVisibleSources.begin(),_originalMapVisibleSources.end(),
        [&](size_t i){return _originalMapSources.at(i).relativePath==source;});
    requireCampaign(selected!=_originalMapVisibleSources.end(),"source missing from actual map picker");
    [_originalMapPicker selectItemAtIndex:selected-_originalMapVisibleSources.begin()];[self onOriginalMapChanged:nil];
    requireCampaign([self prepareCityPlayback],_cityPlaybackMessage);
    const auto cadence=_cityPlayback->status().intervalMs;
    for(unsigned n=1;n<4896;++n) {
        @autoreleasepool {
            _testNow+=cadence;
            bool advanced=_cityPlayback->step(_testNow);
            requireCampaign(advanced,"update "+std::to_string(n)+": "+_cityPlayback->status().refusal);
            if(n%1000==0)std::cerr<<"window update "<<n<<std::endl;
            requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::None,"unexpected early victory");
        }
    }
    [self onCityPlay:nil];_testNow+=cadence;[self onCityPlaybackTimer:_cityPlaybackTimer];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::Proceed &&
        _cityPlayback->status().updates==4896 && !_cityPlaybackTimer &&
        _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,"stop timer on victory");
    [self onCityPlay:nil];[self onCityStep:nil];[self onCityPlaybackTimer:nil];
    requireCampaign(_cityPlayback->status().updates==4896 && !_cityPlaybackTimer,"hold old city until choice");
    [self clickButton:_cityProceedButton];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::EnterCity,"Proceed must select next-city action: "+_cityPlaybackMessage);
    [self onCityProceed:nil];[self onCityStep:nil];
    requireCampaign(_cityPlayback->status().updates==4896,"hold while waiting to enter city");
    const auto revision=_originalMapSurface->worldRevision();
    const auto calendar=_cityPlayback->status().calendar;
    NSImage* outgoing=_originalMapImage.image;
    _originalMapSurface->setCityPublicationProbe([](const char* stage){
        if(std::string(stage)=="campaign_before_publish")throw std::runtime_error("test publish failure");
    });
    [self clickButton:_cityEnterButton];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::EnterCity &&
        _originalMapSurface->worldRevision()==revision && _originalMapImage.image==outgoing &&
        _cityPlayback->status().calendar==calendar && !_cityPlaybackTimer,"failed entry preserves city and allows retry");
    _originalMapSurface->setCityPublicationProbe({});
    [self clickButton:_cityEnterButton];
    requireCampaign([self pendingCityChoice]==game_lab::AppCampaignChoice::None,_cityPlaybackMessage);
    requireCampaign(_cityPlayback->status().updates==4896 && _cityPlayback->status().calendar &&
        _cityPlayback->status().calendar->first==1 && _citySession.randomHistory.ring==_originalMapSurface->cityPlaybackSession()->randomHistory.ring,
        "publish new calendar and city session at the boundary");
    requireCampaign(!_cityCampaignLabel.empty() && _originalSaveBuildings && !_originalSaveLayers &&
        [_originalMapImage.accessibilityLabel containsString:[NSString stringWithUTF8String:_cityCampaignLabel.c_str()]],
        "install next mission terrain, source and rendered image");
    [self onCityEnter:nil];_testNow+=cadence;[self onCityStep:nil];
    requireCampaign(_cityPlayback->status().updates==4897 && [_originalMapImage.accessibilityLabel containsString:@"N=4897"],
        "new city admits and displays its next update");
    [self clickButton:_cityGoalsButton];
    requireCampaign([_cityPlayerGoals.report containsString:@"商朝 · 第 2 关"]&&
        [_cityPlayerGoals.report containsString:@"贸易伙伴"]&&[_cityPlayerGoals.report containsString:@"年度利润"]&&
        ![_cityPlayerGoals.report containsString:@"— / "]&&!_cityGoalsPanel,"next mission shows live targets without diagnostics");
    [self clickButton:_cityPlayerGoals.backButton];[_window orderOut:nil];
}
@end

int main(int argc,char** argv) {
    @autoreleasepool {
        const auto configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!configured||!*configured){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        const bool resume=argc==4&&std::string(argv[1])=="--resume-built-city";
        const bool bankruptcy=argc==3&&std::string(argv[1])=="--bankruptcy-entry";
        const bool finale=argc==3&&std::string(argv[1])=="--campaign-finale";
        const bool xiaFour=argc==3&&std::string(argv[1])=="--xia-four-earned-handoff";
        const bool xiaReturn=argc==3&&std::string(argv[1])=="--xia-five-seeded-return";
        const bool xiaEarned=argc==3&&std::string(argv[1])=="--xia-five-earned-return";
        const bool xiaSixComplete=argc==3&&std::string(argv[1])=="--xia-six-earned-complete";
        const bool qin=argc==3&&std::string(argv[1])=="--qin-earned-handoff";
        if(argc!=2&&!resume&&!bankruptcy&&!finale&&!xiaFour&&!xiaReturn&&!xiaEarned&&!xiaSixComplete&&!qin){std::cerr<<"Expected campaign PAK or zoom2 SAV path relative to data root\n";return 2;}
        try {
            auto root=game_lab::ResourceRoot::fromAbsolute(configured);
            [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            [NSApp finishLaunching];
            auto harness=[[CampaignWindowHarness alloc] initWithResourceRoot:root selfAuthored:NO];
            if(xiaReturn||xiaEarned){[harness exerciseXiaReturn:[NSString stringWithUTF8String:argv[2]] earned:xiaEarned];return 0;}
            if(xiaSixComplete){[harness exerciseEarnedXiaSix:[NSString stringWithUTF8String:argv[2]]];return 0;}
            if(qin){[harness exerciseEarnedQin:[NSString stringWithUTF8String:argv[2]]];return 0;}
            if(xiaFour){[harness exerciseEarnedXiaFour:[NSString stringWithUTF8String:argv[2]]];return 0;}
            if(finale){[harness exerciseFinale:argv[2]];std::cout<<"PASS: seeded final victory, settled checkpoint and return home\n";return 0;}
            if(bankruptcy){[harness exerciseBankruptcy:[NSString stringWithUTF8String:argv[2]]];std::cout<<"PASS: cold bankruptcy and checkpoint recovery button\n";return 0;}
            if(resume){[harness resumeBuiltCity:[NSString stringWithUTF8String:argv[2]] expected:[NSString stringWithUTF8String:argv[3]]];return 0;}
            const std::string source=argv[1];
            if(std::filesystem::path(source).extension()==".pak"){
                [harness exerciseOpening:source];
                std::cout<<"PASS: selected campaign opening, live goals and N100 rendering\n";
                return 0;
            }
            [harness exerciseSource:source];
            std::cout<<"PASS: zoom2 N4896, Proceed, enter mission, new city N4897; mission selection, live goal panel and entry retry\n";
        } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
}
