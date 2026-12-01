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
@end

@implementation CampaignWindowHarness {
    uint64_t _testNow;
}
- (uint64_t)cityPlaybackNowMs { return _testNow; }
- (void)clickButton:(NSButton*)button {
    NSPoint point=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
    requireCampaign(button.window==_window && _window.visible && !button.hidden && button.enabled &&
                    [_window.contentView hitTest:point]==button,"campaign button must be visible and hittable");
    auto event=[&](NSEventType type){
        return [NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
    };
    [_window sendEvent:event(NSEventTypeLeftMouseDown)];
    [_window sendEvent:event(NSEventTypeLeftMouseUp)];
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
        requireCampaign([_cityGoalsText.string containsString:mission?@"年度利润":@"住宅"]&&
            !_cityGoalThreshold.enabled&&!_cityPlayback,"selected mission supplies its own goals before play");
        [_cityGoalsPanel orderOut:nil];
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
    [self onCityEnter:nil];_testNow+=cadence;[self clickButton:_cityStepButton];
    requireCampaign(_cityPlayback->status().updates==4897 && [_originalMapImage.accessibilityLabel containsString:@"N=4897"],
        "new city admits and displays its next update");
    [self clickButton:_cityGoalsButton];
    requireCampaign([_cityGoalsText.string containsString:@"N=4897"]&&
        [_cityGoalsText.string containsString:@"贸易伙伴"]&&[_cityGoalsText.string containsString:@"年度利润"]&&
        !_cityGoalThreshold.enabled,"new city shows its live targets at the current update");
    [_cityGoalsPanel orderOut:nil];[_window orderOut:nil];
}
@end

int main(int argc,char** argv) {
    @autoreleasepool {
        const auto configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!configured||!*configured){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        if(argc!=2){std::cerr<<"Expected zoom2 SAV path relative to data root\n";return 2;}
        try {
            auto root=game_lab::ResourceRoot::fromAbsolute(configured);
            [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            [NSApp finishLaunching];
            auto harness=[[CampaignWindowHarness alloc] initWithResourceRoot:root selfAuthored:NO];
            [harness exerciseSource:std::string(argv[1])];
            std::cout<<"PASS: zoom2 N4896, Proceed, enter mission, new city N4897; mission selection, live goal panel and entry retry\n";
        } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
}
