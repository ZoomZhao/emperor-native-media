// SPDX-License-Identifier: MIT
// Exercise the production AppKit road tool on the six supplied SAV sources.
// Every update and mouse event stays inside this test application's own window.
#define main emperorAppEntryNotExecuted
#include "main.mm"
#undef main
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static void requireRoad(bool ok,const std::string& message) {
    if(!ok)throw std::runtime_error(message);
}

@interface RoadWindowHarness : EmperorAppDelegate
- (void)showTestWindow;
- (void)hideTestWindow;
- (NSUInteger)exercisedCount;
- (NSUInteger)skippedCount;
- (void)exerciseSource:(const std::string&)source;
@end

@implementation RoadWindowHarness {
    uint64_t _testNow;
    NSUInteger _exercised,_skipped;
}
- (uint64_t)cityPlaybackNowMs { return _testNow; }
- (NSUInteger)exercisedCount { return _exercised; }
- (NSUInteger)skippedCount { return _skipped; }
- (void)showTestWindow { [self setupWindow];[self setupOriginalMapView];[self showTab:7];[_window makeKeyAndOrderFront:nil]; }
- (void)hideTestWindow { [_window orderOut:nil]; }
- (void)centerCameraOnX:(uint32_t)x y:(uint32_t)y {
    _originalMapCameraX.stringValue=[NSString stringWithFormat:@"%u",x];
    _originalMapCameraY.stringValue=[NSString stringWithFormat:@"%u",y];
    [self renderCityPlaybackFrame];
    requireRoad(_cityImageCamera.has_value(),"camera did not publish an image for the selected cell");
}
- (NSPoint)viewPointForCellX:(uint32_t)x y:(uint32_t)y {
    requireRoad(_cityImageCamera.has_value(),"no city camera");
    const auto projected=game_lab::projectOriginalMapCell(_originalMapResult.terrain,*_cityImageCamera,x,y);
    requireRoad(projected.has_value(),"cell outside the projected active grid");
    const auto& camera=*_cityImageCamera;
    const NSRect bounds=_originalMapImage.bounds;
    const CGFloat scale=std::min(NSWidth(bounds)/camera.width,NSHeight(bounds)/camera.height);
    const double imageX=projected->x,imageY=projected->y;
    const double dx=(imageX-double(camera.width)/2.0)*double(scale);
    const double dy=(imageY-double(camera.height)/2.0)*double(scale);
    return NSMakePoint(NSMidX(bounds)+dx,
        NSMidY(bounds)+(_originalMapImage.isFlipped?dy:-dy));
}
- (void)clickMapAtX:(uint32_t)x y:(uint32_t)y {
    const NSPoint point=[self viewPointForCellX:x y:y];
    const NSPoint windowPoint=[_originalMapImage convertPoint:point toView:nil];
    requireRoad(_window.visible&&_originalMapImage.window==_window&&
        [_window.contentView hitTest:windowPoint]==_originalMapImage,
        "map cell is not visible and hittable in the test window");
    auto event=[&](NSEventType type){
        return [NSEvent mouseEventWithType:type location:windowPoint modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
    };
    [_window sendEvent:event(NSEventTypeLeftMouseDown)];
    [_window sendEvent:event(NSEventTypeLeftMouseUp)];
}
- (void)selectTool:(NSInteger)tag {
    [_cityConstructionTool selectItemWithTag:tag];
    requireRoad(_cityConstructionTool.selectedItem.tag==tag,"construction tool tag missing");
    [self onCityConstructionTool:_cityConstructionTool];
    requireRoad(!_cityConstructionTool.hidden&&_cityConstructionTool.enabled,"construction tool is not usable");
}
- (void)exerciseSource:(const std::string&)source {
    const auto selected=std::find_if(_originalMapVisibleSources.begin(),_originalMapVisibleSources.end(),
        [&](size_t i){return _originalMapSources.at(i).relativePath==source;});
    requireRoad(selected!=_originalMapVisibleSources.end(),"source missing from the actual map picker: "+source);
    [_originalMapPicker selectItemAtIndex:selected-_originalMapVisibleSources.begin()];
    [self onOriginalMapChanged:nil];
    requireRoad([self prepareCityPlayback],_cityPlaybackMessage);
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    for(unsigned n=1;n<=100;++n){
        _testNow+=cadence;
        requireRoad(_cityPlayback->step(_testNow),"N="+std::to_string(n)+": "+_cityPlayback->status().refusal);
    }
    _cityPlayback->pause();
    requireRoad(_cityPlayback->status().updates==100,"source did not reach N=100");
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireRoad(state&&state->buildingContext,"no committed city state");
    const auto& c=*state->buildingContext;
    // Original player placement reads the explicit 5AD440 gate array. A save
    // whose figure layer only carries the reduced 51C reachability mask keeps
    // every building/road tool refused and is not fabricated here.
    if(!c.movement||c.movement->cells.size()!=51984){
        ++_skipped;std::cout<<"SKIP "<<source<<" no full player-construction movement grid\n";return;
    }
    requireRoad(c.activeSide&&c.cropBase&&c.terrain&&c.terrainOwners&&c.movement&&c.irrigation&&
        c.resourceGrowth&&c.roadEndpoints&&c.treasury&&c.buildingModels&&c.buildingModels->count(22),
        "road inputs are incomplete");
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& terrain=*c.terrain;
    const auto& owners=*c.terrainOwners;
    requireRoad(terrain.size()==51984&&owners.size()==51984&&c.movement->cells.size()==51984&&
        c.resourceGrowth->owners.size()==51984&&c.irrigation->owners.size()==51984&&
        c.resourceGrowth->surface.gBEBF3A.size()==51984,"road arrays are incomplete");
    const int64_t entry=int64_t(crop)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
    const auto distance=entry>=0?game_lab::originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):
        std::nullopt;
    requireRoad(distance.has_value(),"scenario-entry road distance is unavailable");
    struct Candidate {uint32_t rx,ry,hx,hy;};
    std::optional<Candidate> candidate;
    const auto plain=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        return terrain[cell]==0x80&&!owners[cell]&&!c.resourceGrowth->owners[cell]&&
            !c.irrigation->owners[cell]&&c.movement->cells[cell]==0x10;
    };
    // Search with the production house-road selection (4BA6F0) against the
    // state placeRoad publishes: movement word 4, rebuilt terrain, one label.
    for(uint32_t y=1;y+1<side&&!candidate;++y)for(uint32_t x=1;x+1<side&&!candidate;++x){
        if(!plain(x,y))continue;
        const size_t cell=size_t(crop)+x+228u*y;
        const int height=int8_t(c.resourceGrowth->surface.gBEBF3A[cell]);
        bool flat=true;for(int dy=-1;dy<=1&&flat;++dy)for(int dx=-1;dx<=1;++dx){
            const size_t n=size_t(int64_t(cell)+228*dy+dx);
            if(c.resourceGrowth->surface.gBEBF3A[n]!=uint8_t(height)||(terrain[n]&0x94800u)){flat=false;break;}}
        if(!flat)continue;
        size_t networkCell=51984;bool mixedNetwork=false;
        for(int delta:{-228,1,228,-1}){const size_t n=size_t(int64_t(cell)+delta);
            if(!(terrain[n]&0x40)||!distance->at(n))continue;
            if(networkCell==51984)networkCell=n;
            else if(state->figures.roadNetworks[n]!=state->figures.roadNetworks[networkCell])mixedNetwork=true;}
        if(networkCell==51984||mixedNetwork)continue;
        auto movementPlan=c.movement->cells;movementPlan[cell]=4;
        const auto distancePlan=game_lab::originalBuildingRoadDistances(movementPlan,uint32_t(entry));
        auto networksPlan=state->figures.roadNetworks;networksPlan[cell]=networksPlan[networkCell];
        const auto ranksPlan=game_lab::originalBuildingRankedRoadNetworks(networksPlan);
        if(!distancePlan||!ranksPlan)continue;
        auto terrainPlan=*state->rebuiltMovementTerrain;
        terrainPlan[cell]=(terrain[cell]&0x93872790u)|0x40u;
        game_lab::OriginalBuildingRoadInputs roads;roads.cropBase=crop;roads.terrain=terrainPlan;
        roads.owners=owners;roads.distance=*distancePlan;roads.networks=networksPlan;roads.rankedNetworks=*ranksPlan;
        for(int hy=int(y)-2;hy<=int(y)+1&&!candidate;++hy)for(int hx=int(x)-2;hx<=int(x)+1&&!candidate;++hx){
            if(hx<1||hy<1||hx+2>=int(side)||hy+2>=int(side))continue;
            bool plainSite=true;
            for(int yy=hy;yy<hy+2&&plainSite;++yy)for(int xx=hx;xx<hx+2;++xx)
                if(!plain(uint32_t(xx),uint32_t(yy))){plainSite=false;break;}
            if(!plainSite)continue;
            game_lab::OriginalBuildingFootprint f;f.type=2;f.slot=0;f.x=uint16_t(hx);f.y=uint16_t(hy);f.size=2;
            f.imageInputs.emplace();
            f.imageInputs->gridIndex=uint32_t(int64_t(crop)+hx+228LL*hy);
            const auto access=game_lab::originalBuildingHouseRoadAccess(f,roads,false);
            if(access&&access->selected&&access->x==int16_t(x)&&access->y==int16_t(y))
                candidate=Candidate{x,y,uint32_t(hx),uint32_t(hy)};
        }
    }
    requireRoad(candidate.has_value(),"no connected flat dry road extension with an adjacent house site");
    const auto [roadX,roadY,houseX,houseY]=*candidate;
    const size_t roadCell=size_t(crop)+roadX+228u*roadY;
    const auto terrainBefore=terrain;
    const auto ownersBefore=owners;
    const auto featureBefore=c.resourceGrowth->surface.feature;
    const auto randomBefore=c.resourceGrowth->surface.randomByte;
    const auto roadDistanceBefore=c.resourceGrowth->surface.roadDistance;
    const auto digestBefore=_originalMapSurface->installedSceneDigest();
    const auto fundsBefore=int64_t(*c.treasury);
    [self centerCameraOnX:roadX y:roadY];
    [self selectTool:22];
    // 417460 camera commits publish a revision too; count only the click.
    const auto revisionBefore=_originalMapSurface->worldRevision();
    [self clickMapAtX:roadX y:roadY];
    requireRoad(_originalMapSurface->worldRevision()==revisionBefore+1,"road click did not publish one transaction");
    const auto* roadState=_originalMapSurface->cityPlaybackState();
    requireRoad(roadState&&roadState->buildingContext,"road transaction left no state");
    const auto& rc=*roadState->buildingContext;
    requireRoad(rc.terrain->at(roadCell)==0xC0&&rc.movement->cells[roadCell]==4&&
        roadState->figures.passability&&roadState->figures.passability->cells[roadCell]==4&&
        roadState->figures.movementMasks[roadCell]==4,"road did not set terrain40 and passability4");
    requireRoad(roadState->figures.roadNetworks.size()==51984&&roadState->figures.roadNetworks[roadCell]!=0,
        "road did not join a network label");
    requireRoad(*rc.treasury==fundsBefore-int64_t(rc.buildingModels->at(22)[0]),
        "road did not charge the model price");
    requireRoad(_originalMapSurface->installedSceneDigest()!=digestBefore,
        "road art did not change the published scene digest");
    size_t terrainChanges=0;
    for(size_t n=0;n<51984;++n)if(rc.terrain->at(n)!=terrainBefore[n]){++terrainChanges;requireRoad(n==roadCell,"road changed another terrain cell");}
    requireRoad(terrainChanges==1,"road terrain delta is not exactly one cell");
    requireRoad(*rc.terrainOwners==ownersBefore&&rc.resourceGrowth->surface.feature==featureBefore&&
        rc.resourceGrowth->surface.randomByte==randomBefore&&
        rc.resourceGrowth->surface.roadDistance==roadDistanceBefore,
        "road changed an array that the supplied snapshot pair keeps equal");
    const auto fundsAfterRoad=*rc.treasury;
    [self centerCameraOnX:houseX y:houseY];
    [self selectTool:2];
    const auto revisionBeforeHouse=_originalMapSurface->worldRevision();
    [self clickMapAtX:houseX y:houseY];
    requireRoad(_originalMapSurface->worldRevision()!=revisionBeforeHouse,
        "adjacent house placement refused after the road");
    const auto* houseState=_originalMapSurface->cityPlaybackState();
    requireRoad(houseState&&houseState->buildingContext,"house transaction left no state");
    const auto& hc=*houseState->buildingContext;
    size_t houseSlot=0;
    for(const auto& row:houseState->buildings){
        const auto& f=row.second.state.building;
        if(f.type==2&&f.x>=houseX&&f.x<houseX+2&&f.y>=houseY&&f.y<houseY+2){houseSlot=row.first;break;}
    }
    requireRoad(houseSlot&&houseState->figures.buildings&&
        houseState->figures.buildings->count(houseSlot),"house was not registered");
    // 4BA6F0's result is published as the creation pool access and worker
    // exit; the figure link's own road words are later-pass copies.
    requireRoad(hc.poolRoadAccess&&hc.poolRoadAccess->count(houseSlot),"house has no road access record");
    const auto& access=hc.poolRoadAccess->at(houseSlot);
    requireRoad(access.selected&&access.distance>0&&access.x==int16_t(roadX)&&access.y==int16_t(roadY),
        "house did not select the new road for access");
    requireRoad(houseState->figures.workerRoadExits.count(houseSlot)&&
        houseState->figures.workerRoadExits.at(houseSlot)&&
        houseState->figures.workerRoadExits.at(houseSlot)->first==int16_t(roadX)&&
        houseState->figures.workerRoadExits.at(houseSlot)->second==int16_t(roadY),
        "house worker exit is not the new road");
    requireRoad(*hc.treasury==fundsAfterRoad-int64_t(hc.buildingModels->at(2)[0]),
        "house did not charge the model price");
    requireRoad(_originalMapSurface->worldRevision()==revisionBeforeHouse+1,
        "house click published more than one transaction");
    std::cout<<"PASS "<<source<<" N=100 road("<<roadX<<","<<roadY<<") house("<<houseX<<","<<houseY
        <<") slot "<<houseSlot<<"\n";
    ++_exercised;
}
@end

int main(int argc,char** argv) {
    @autoreleasepool {
        const auto configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!configured||!*configured){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        if(argc<2){std::cerr<<"Expected one or more SAV paths relative to the data root\n";return 2;}
        try {
            auto root=game_lab::ResourceRoot::fromAbsolute(configured);
            [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            [NSApp finishLaunching];
            auto harness=[[RoadWindowHarness alloc] initWithResourceRoot:root selfAuthored:NO];
            [harness showTestWindow];
            for(int n=1;n<argc;++n)[harness exerciseSource:std::string(argv[n])];
            [harness hideTestWindow];
            std::cout<<"PASS: "<<[harness exercisedCount]<<" source(s) exercised, "<<[harness skippedCount]
                <<" skipped, N=100, one road and one adjacent house each\n";
            if(![harness exercisedCount])return 1;
        } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
}
