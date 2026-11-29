// SPDX-License-Identifier: MIT
// Build a Masons' Guild (type 235) through the production AppKit window: a
// mouse click on the city map view, then the Step button for 100 updates.
// Mouse events are delivered only to this test application's own window.
#define main emperorAppEntryNotExecuted
#include "main.mm"
#undef main
#include <iostream>
#include <stdexcept>

static void requireGuild(bool ok,const std::string& message) {
    if(!ok)throw std::runtime_error(message);
}

@interface MasonsGuildWindowHarness : EmperorAppDelegate
- (void)exerciseSource:(const std::string&)source;
@end

@implementation MasonsGuildWindowHarness {
    uint64_t _testNow;
}
- (uint64_t)cityPlaybackNowMs { return _testNow; }
- (void)clickButton:(NSButton*)button {
    NSPoint point=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
    requireGuild(button.window==_window && _window.visible && !button.hidden && button.enabled &&
                 [_window.contentView hitTest:point]==button,"guild step button must be visible and hittable");
    for(NSEventType type : {NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp}) {
        auto event=[NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
        [_window sendEvent:event];
    }
}
// Invert cityTileForClick: project the cell centre into the rendered image and
// then into the image view's bounds.
- (std::optional<NSPoint>)windowPointForTile:(uint32_t)tx y:(uint32_t)ty {
    if(!_cityImageCamera)return std::nullopt;
    const auto& camera=*_cityImageCamera;
    const NSRect bounds=_originalMapImage.bounds;
    if(!camera.width||!camera.height||NSIsEmptyRect(bounds))return std::nullopt;
    const auto cell=game_lab::projectOriginalMapCell(_originalMapResult.terrain,camera,tx,ty);
    if(!cell)return std::nullopt;
    const CGFloat scale=std::min(NSWidth(bounds)/camera.width,NSHeight(bounds)/camera.height);
    const CGFloat direction=_originalMapImage.isFlipped?1:-1;
    const NSPoint inView=NSMakePoint(NSMidX(bounds)+(cell->x-double(camera.width)/2)*scale,
                                     NSMidY(bounds)+direction*(cell->y-double(camera.height)/2)*scale);
    if(!NSPointInRect(inView,bounds))return std::nullopt;
    const auto hit=game_lab::originalMapCellAtPoint(_originalMapResult.terrain,camera,cell->x,cell->y);
    if(!hit||hit->first!=tx||hit->second!=ty)return std::nullopt;
    const NSPoint inWindow=[_originalMapImage convertPoint:inView toView:nil];
    const NSPoint inTool=[_cityConstructionTool convertPoint:inWindow fromView:nil];
    if(NSPointInRect(inTool,_cityConstructionTool.bounds))return std::nullopt;
    return inWindow;
}
- (void)clickMapAt:(NSPoint)point {
    for(NSEventType type : {NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp}) {
        auto event=[NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
        [_window sendEvent:event];
    }
}
- (void)exerciseSource:(const std::string&)source {
    [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil];
    // The App seeds the CRT from the host clock; fix it so the window run is
    // reproducible and comparable with the headless playback.
    _testNow=0;_cityPlaybackCrtSeed=1;_citySession.crtRandom=1;
    const auto selected=std::find_if(_originalMapVisibleSources.begin(),_originalMapVisibleSources.end(),
        [&](size_t i){return _originalMapSources.at(i).relativePath==source;});
    requireGuild(selected!=_originalMapVisibleSources.end(),"source missing from actual map picker");
    [_originalMapPicker selectItemAtIndex:selected-_originalMapVisibleSources.begin()];[self onOriginalMapChanged:nil];
    requireGuild([self prepareCityPlayback],_cityPlaybackMessage);
    requireGuild(_originalSaveBuildings.has_value(),"saved building profile is installed");
    // Same camera the window publishes: focus on the saved footprints and the
    // two camera fields. Placing before the first update keeps the saved
    // terrain-random byte, exactly as a click on the freshly loaded city does.
    game_lab::OriginalMapCamera camera;camera.outlines=_originalMapOutlines.state==NSControlStateValueOn;
    camera=game_lab::originalBuildingFocusCamera(_originalSaveBuildings->footprints,camera);
    requireGuild(readMapCameraNumber(_originalMapCameraX,camera.centerX)&&
                 readMapCameraNumber(_originalMapCameraY,camera.centerY),"city camera fields are readable");
    _cityImageCamera=camera;
    const auto cadence=std::max<uint64_t>(1u,_cityPlayback->status().intervalMs);
    const bool placeAfterStep=std::getenv("MASONS_GUILD_WINDOW_AFTER_STEP")!=nullptr;
    if(placeAfterStep){_testNow+=cadence;[self clickButton:_cityStepButton];
        requireGuild(_cityPlayback->status().updates==1&&_cityPlayback->status().refusal.empty(),
                     "first window update: "+_cityPlayback->status().refusal);}
    requireGuild(_cityImageCamera.has_value(),"guild window camera is published");
    if(std::getenv("MASONS_GUILD_WINDOW_NO_GUILD")!=nullptr){
        for(unsigned n=placeAfterStep?2u:1u;n<=101;++n){_testNow+=cadence;[self clickButton:_cityStepButton];
            if(!_cityPlayback->status().refusal.empty()){
                std::cout<<"BYSTANDER update="<<n<<" blocker="<<_cityPlayback->status().refusal<<'\n';
                [_window orderOut:nil];return;}
            requireGuild(_cityPlayback->status().updates==n,"bystander update "+std::to_string(n)+": "+_cityPlayback->status().refusal);}
        std::cout<<"PASS: without a guild the same window path reaches 101 updates\n";[_window orderOut:nil];return;}
    const auto beforeTreasury=*_originalMapSurface->cityPlaybackState()->buildingContext->treasury;
    const auto& preparedContext=*_originalMapSurface->cityPlaybackState()->buildingContext;
    requireGuild(!preparedContext.disasters->freeBuildingSlots->empty()&&preparedContext.activeSide&&
                 preparedContext.cropBase&&preparedContext.terrain&&preparedContext.terrainOwners,
                 "guild placement context is complete");
    const size_t slot=preparedContext.disasters->freeBuildingSlots->front();
    const unsigned cropBase=*preparedContext.cropBase;
    const size_t beforeBuildings=_originalMapSurface->cityPlaybackState()->buildings.size();

    // The same admissible site the headless test uses: dry 2x2 with a road on
    // its perimeter, reachable by a click that is not under the tool popup.
    NSInteger guildItem=-1;
    for(NSInteger i=0;i<_cityConstructionTool.numberOfItems;++i)
        if(_cityConstructionTool.itemArray[i].tag==235)guildItem=i;
    requireGuild(guildItem>0,"masons guild is offered by the city construction tool");
    const auto* state=_originalMapSurface->cityPlaybackState();
    const auto& c=*state->buildingContext;
    const unsigned side=*c.activeSide;uint32_t gx=0,gy=0;std::optional<NSPoint> clickPoint;
    for(unsigned y=1;y+2<side&&!clickPoint;++y)for(unsigned x=1;x+2<side&&!clickPoint;++x){
        const size_t at=size_t(*c.cropBase)+x+228u*y;bool dry=true;
        for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx)
            if(c.terrain->at(at+dx+228u*dy)!=0x80u||c.terrainOwners->at(at+dx+228u*dy))dry=false;
        if(!dry)continue;
        const int offsets[]={-228,-227,2,230,457,456,229,227};
        bool road=false;for(int d:offsets)if((c.terrain->at(size_t(int(at)+d))&0x44u)==0x40u)road=true;
        if(!road)continue;
        if(auto point=[self windowPointForTile:x y:y]){gx=x;gy=y;clickPoint=point;}
    }
    requireGuild(clickPoint.has_value(),"a road-adjacent dry 2x2 site is clickable");
    [_cityConstructionTool selectItemAtIndex:guildItem];
    const NSPoint windowPoint=*clickPoint;
    const NSPoint inImage=[_originalMapImage convertPoint:windowPoint fromView:nil];
    requireGuild(NSPointInRect(inImage,_originalMapImage.bounds)&&
                 [_window.contentView hitTest:windowPoint]==_originalMapImage,"guild click hits the city map view");
    [self clickMapAt:windowPoint];
    requireGuild(_cityPlaybackMessage.find("石匠行会已建在")!=std::string::npos,
                 "window click did not build the guild: "+_cityPlaybackMessage);
    const auto& after=*_originalMapSurface->cityPlaybackState();
    requireGuild(after.buildings.size()==beforeBuildings+1,"window click consumes exactly one building slot");
    requireGuild(*after.buildingContext->treasury==beforeTreasury-55,"window click charges the model cost 55");
    const auto guild=after.buildings.find(slot);
    requireGuild(guild!=after.buildings.end()&&guild->second.state.building.type==235&&
                 guild->second.state.building.x==gx&&guild->second.state.building.y==gy,
                 "published guild identity and 2x2 origin");
    requireGuild(after.buildingContext->resourceGrowth->surface.image[size_t(cropBase)+gx+228u*gy]==
                     ((2u<<14)|(2331u-201u)),"published guild base image cell");
    std::cerr<<"guild window placed at "<<gx<<","<<gy<<" slot "<<slot<<std::endl;

    bool promoted=false;
    for(unsigned n=placeAfterStep?2u:1u;n<=101;++n){
        _testNow+=cadence;
        [self clickButton:_cityStepButton];
        const auto& live=*_originalMapSurface->cityPlaybackState();
        const auto now=live.buildings.find(slot);
        requireGuild(now!=live.buildings.end(),"guild record survives updates");
        if(now->second.state.inputs.alive==1)promoted=true;
        if(!_cityPlayback->status().refusal.empty()){
            // The first window blocker is a type-1 effect figure whose updater
            // is not ported. The script also runs this save without a guild and
            // requires the same update and blocker class there.
            const std::string refusal=_cityPlayback->status().refusal;
            requireGuild(refusal.rfind("inline_effect_state_",0)==0,
                         "update "+std::to_string(n)+": "+refusal);
            requireGuild(promoted&&now->second.state.inputs.alive==1,
                         "guild is live before the window blocker");
            requireGuild(now->second.state.inputs.employmentCategory==8,
                         "guild employment category before the window blocker");
            requireGuild(now->second.state.inputs.operational>0&&now->second.state.inputs.workers>0,
                         "guild is staffed and operational before the window blocker");
            std::cout<<"GUILD-COVERAGE slot="<<slot<<" at="<<gx<<","<<gy
                     <<" charge=55 workers="<<now->second.state.inputs.workers<<"/"
                     <<live.buildingContext->employmentModel->at(235)
                     <<" update="<<n<<" blocker="<<refusal<<'\n';
            [_window orderOut:nil];return;
        }
        requireGuild(_cityPlayback->status().updates==n,
                     "update "+std::to_string(n)+": "+_cityPlayback->status().refusal);
    }
    const auto& final=*_originalMapSurface->cityPlaybackState();
    const auto& guildNow=final.buildings.at(slot).state;
    requireGuild(promoted&&guildNow.inputs.alive==1,"guild leaves the construction state");
    requireGuild(guildNow.inputs.employmentCategory==8,"guild keeps the original employment category 8");
    requireGuild(guildNow.inputs.operational>0&&guildNow.inputs.workers>0,
                 "guild is staffed and operational after 100 window updates");
    std::cout<<"PASS: window click built masons guild slot="<<slot<<" at "<<gx<<","<<gy
             <<" charge=55 workers="<<guildNow.inputs.workers<<"/"
             <<final.buildingContext->employmentModel->at(235)<<" after 101 window updates\n";
    [_window orderOut:nil];
}
@end

int main(int argc,char** argv) {
    @autoreleasepool {
        const auto configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!configured||!*configured){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        if(argc!=2){std::cerr<<"Expected Qin SAV path relative to data root\n";return 2;}
        try {
            auto root=game_lab::ResourceRoot::fromAbsolute(configured);
            [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            [NSApp finishLaunching];
            auto harness=[[MasonsGuildWindowHarness alloc] initWithResourceRoot:root selfAuthored:NO];
            [harness exerciseSource:std::string(argv[1])];
            std::cout<<"guild window test completed\n";
        } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
}
