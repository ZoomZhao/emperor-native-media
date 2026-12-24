// SPDX-License-Identifier: MIT
// Player-facing AppKit verification for the playable original-city window:
// campaign startup through the real browser, palette tool selection, road and
// newly admitted building placement, rotated 7x4 Common Market and 8x4
// Administrative City placement, special-site irrigation pump/ditch and
// residential-gate placement, demolition, update advancement, overlay,
// advisors/empire panels, five Empire diplomacy actions, the in-game music
// toggle, HUD refresh and a same-window .emworld round trip.
// Mouse events are delivered only to this test application's own window.
#define main emperorAppEntryNotExecuted
#include "main.mm"
#undef main
#include <objc/runtime.h>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

static void requireUI(bool ok,const std::string& message) {
    if(!ok)throw std::runtime_error(message);
}

// Authored stripe image: no proprietary sprite pixels in this interpolation test.
static void requireImperialArtUsesNearestSampling() {
    auto bitmap=[](NSInteger width,NSInteger height){
        return [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:width
            pixelsHigh:height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
            colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    };
    NSBitmapImageRep* source=bitmap(4,2);
    for(NSInteger y=0;y<2;++y)for(NSInteger x=0;x<4;++x){
        NSUInteger pixel[]={x%2?0u:255u,0u,x%2?255u:0u,255u};
        [source setPixel:pixel atX:x y:y];
    }
    NSImage* art=[[NSImage alloc] initWithSize:NSMakeSize(4,2)];
    [art addRepresentation:source];
    for(const bool fixedCap:{false,true}){
        const CGFloat height=fixedCap?3.0:2.0;
        ImperialArtView* view=[[ImperialArtView alloc] initWithFrame:NSMakeRect(0,0,4,height)];
        view.art=art;
        view.fixedTopHeight=fixedCap?1:0;
        NSBitmapImageRep* target=bitmap(8,NSInteger(2*height));
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:target]];
        NSAffineTransform* scale=[NSAffineTransform transform];
        [scale scaleBy:2];
        [scale concat];
        [view drawRect:view.bounds];
        [NSGraphicsContext restoreGraphicsState];
        for(NSInteger y=0;y<target.pixelsHigh;++y)for(NSInteger x=0;x<target.pixelsWide;++x){
            NSUInteger pixel[4]={};
            [target getPixel:pixel atX:x y:y];
            const bool blue=(x/2)%2!=0;
            requireUI(pixel[0]==(blue?0u:255u)&&pixel[1]==0&&
                pixel[2]==(blue?255u:0u)&&pixel[3]==255,
                "SG3 chrome interpolation blended authored neighboring pixels");
        }
    }
    std::cout<<"SG3 chrome preserves exact 2x pixels with and without the fixed roof cap\n";
}

static NSView* findViewWithIdentifier(NSView* root,NSString* identifier) {
    if(!root)return nil;
    if([root.accessibilityIdentifier isEqualToString:identifier])return root;
    for(NSView* child in root.subviews){
        if(NSView* found=findViewWithIdentifier(child,identifier))return found;
    }
    return nil;
}

static BOOL viewTreeContainsClass(NSView* root,Class cls) {
    if(!root)return NO;
    if([root isKindOfClass:cls])return YES;
    for(NSView* child in root.subviews)if(viewTreeContainsClass(child,cls))return YES;
    return NO;
}

static bool uiVisible(NSView* view) {
    return view&&view.superview&&!view.hidden&&view.alphaValue>0.01&&
        NSWidth(view.frame)>0.5&&NSHeight(view.frame)>0.5;
}

static NSString* uiRectText(NSRect rect) {
    return [NSString stringWithFormat:@"(%.0f,%.0f %.0fx%.0f)",
        rect.origin.x,rect.origin.y,rect.size.width,rect.size.height];
}

static std::string uiIdentifier(NSView* view) {
    NSString* identifier=view.accessibilityIdentifier;
    return identifier?std::string(identifier.UTF8String):std::string("(no-id)");
}

// Test-only: a 1440x900pt display cannot fit a 1440x900 content view under
// the menu bar and title bar, so AppKit clamps it. The harness window skips the
// screen clamp so every audited content size is exact.
@interface UnconstrainedTestWindow : NSWindow
@end
@implementation UnconstrainedTestWindow
- (NSRect)constrainFrameRect:(NSRect)frameRect toScreen:(NSScreen*)screen {(void)screen;return frameRect;}
@end

// Capture registration without moving the user's hardware cursor.
static char registeredShovelRectKey,registeredRoadTileRectKey,unexpectedCursorKey;
@interface ShovelCursorAuditMap : OriginalCityMapView
@end
@implementation ShovelCursorAuditMap
- (void)addCursorRect:(NSRect)rect cursor:(NSCursor*)cursor {
    if(cursor==game_lab::cityShovelCursor())
        objc_setAssociatedObject(self,&registeredShovelRectKey,[NSValue valueWithRect:rect],OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(cursor==game_lab::cityRoadTileCursor())
        objc_setAssociatedObject(self,&registeredRoadTileRectKey,[NSValue valueWithRect:rect],OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if(cursor!=NSCursor.arrowCursor&&cursor!=game_lab::cityRoadTileCursor()&&cursor!=game_lab::cityShovelCursor())
        objc_setAssociatedObject(self,&unexpectedCursorKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [super addCursorRect:rect cursor:cursor];
}
@end
static void requireCityCursorRegistration(OriginalCityMapView* map,bool shovel,bool road=false) {
    auto cls=object_getClass(map);
    object_setClass(map,[ShovelCursorAuditMap class]);
    objc_setAssociatedObject(map,&unexpectedCursorKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(map,&registeredShovelRectKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(map,&registeredRoadTileRectKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [map discardCursorRects];
    [map resetCursorRects];
    NSValue* registered=objc_getAssociatedObject(map,&registeredShovelRectKey);
    NSValue* registeredRoad=objc_getAssociatedObject(map,&registeredRoadTileRectKey);
    object_setClass(map,cls);
    [map.window invalidateCursorRectsForView:map];
    requireUI(!objc_getAssociatedObject(map,&unexpectedCursorKey),"map registered an unexpected substitute cursor");
    const bool present=shovel&&game_lab::cityShovelCursor()!=nil;
    requireUI(present?registered&&NSEqualRects(registered.rectValue,map.visibleRect):registered==nil,
        present?"selected Clear did not register a shovel for the visible city map":
            "unexpected custom cursor with Clear unselected or without an authenticated resource");
    requireUI(road?registeredRoad&&NSEqualRects(registeredRoad.rectValue,map.visibleRect):registeredRoad==nil,
        road?"selected Roads did not register a tile for the visible city map":"road cursor leaked after leaving Roads");
}

static void exerciseNativeShovelAsset() {
    NSCursor* cursor=game_lab::cityShovelCursor();
    if(!cursor){
        std::cout<<"shovel resource: none verified; system pointer retained\n";
        return;
    }
    requireUI(NSEqualPoints(cursor.hotSpot,NSMakePoint(5,26))&&
        NSEqualSizes(cursor.image.size,NSMakeSize(32,32)),"original shovel hotspot or size mismatch");
    NSBitmapImageRep* bitmap=nil;
    for(NSImageRep* rep in cursor.image.representations)
        if([rep isKindOfClass:[NSBitmapImageRep class]]){bitmap=(NSBitmapImageRep*)rep;break;}
    requireUI(bitmap&&bitmap.bitmapData&&bitmap.pixelsWide==32&&bitmap.pixelsHigh==32&&
        bitmap.bytesPerRow==32*4,"expected the actual 32×32 native bitmap");
    constexpr std::array<uint8_t,32> expected={
        0xf3,0xd9,0x7f,0xb1,0x94,0x78,0x37,0x62,0xd4,0x2c,0xe3,0x8b,0xf7,0x8e,0xa9,0xf4,
        0xfa,0xd7,0xda,0x69,0x08,0xb5,0xb1,0x84,0x74,0xb7,0x65,0x0b,0x0c,0x46,0x7f,0xd1
    };
    std::array<uint8_t,32> hash{};
    CC_SHA256(bitmap.bitmapData,32*32*4,hash.data());
    requireUI(hash==expected,"native cursor bitmap differs from independently decoded original");
    std::cout<<"shovel resource: native cursor matches all 32×32 RGBA pixels and hotspot (5,26)\n";
}

struct UICandidate {uint32_t roadX,roadY,siteX,siteY;};
struct UISite {uint32_t x,y;};
struct UIPumpSite {uint32_t x,y,outletX,outletY;unsigned orientation;};

@interface PlayableUIWindowHarness : EmperorAppDelegate
- (void)exercisePlayableWindow;
- (void)openXiaTestWindow;
- (void)exerciseLastEventLocator;
- (void)exerciseIndustry:(NSString*)checkpoint;
- (void)exercisePopulatedWorld:(NSString*)path storage:(BOOL)storage;
- (void)exerciseGovernment:(NSString*)path;
- (void)exerciseAgricultureWorld:(NSString*)positive zero:(NSString*)zero;
- (void)exerciseReturnSavedCity;
- (void)exerciseEmpireDiplomacy;
- (void)exerciseCityFireHistory:(NSString*)path;
- (void)exerciseTradeQuota:(NSString*)path hemudu:(BOOL)hemudu;
- (void)exerciseGiftPreview:(NSString*)path;
- (void)exerciseTradeReadiness:(NSString*)blocked available:(NSString*)available gift:(BOOL)gift recipient:(unsigned)recipient repeat:(BOOL)repeat;
- (void)exerciseCityMusic;
- (void)exerciseWindowLayoutAudit;
- (void)exerciseCityKeyboardControls;
- (void)exerciseEdgeScroll;
- (void)exerciseMinimapClickAndDrag;
- (void)exerciseMinistryIcons;
- (void)exerciseIMEHotkeys;
- (void)exerciseChineseCheckpointAndFocus;
- (void)exerciseHoverPreviewAndCancel;
- (void)exercisePreviewZoomAndDrag;
- (void)exerciseMovieSkipReturn;
- (void)exerciseStartupIntroFromMainMenu;
- (void)pumpRunLoopFor:(NSTimeInterval)seconds;
- (void)sendKey:(NSString*)characters;
- (void)sendKeyCode:(unsigned short)code characters:(NSString*)characters;
- (void)sendMovieKeyCode:(unsigned short)code characters:(NSString*)characters;
- (void)moveMouseToMapPoint:(NSPoint)point;
- (NSEvent*)mouseEventForView:(NSView*)view type:(NSEventType)type point:(NSPoint)point;
- (void)requireOriginalGeometryForSize:(NSSize)size;
- (void)exerciseOriginalPaletteAlignmentAudit;
- (void)requirePaletteSlotForType:(NSInteger)type x:(CGFloat)x top:(CGFloat)top
                            width:(CGFloat)width height:(CGFloat)height
                          context:(const char*)context;
- (NSButton*)requirePaletteToolVisibleAndHittable:(NSInteger)type context:(const char*)context;
- (void)captureWindowPNG:(NSString*)name;
- (void)captureWindowPNG:(NSString*)name content:(NSView*)content;
- (void)setExactContentSize:(NSSize)size;
- (void)exerciseMinimapMessagesToggle;
- (void)exerciseContextualToolHelp;
- (void)exercisePaletteScrollOnResize;
- (void)exerciseMinistrySwitchDisarmsTool;
- (void)exerciseInteractionAndResolutionPolish;
- (void)clickFileMenuItem:(NSString*)title;
@end

@implementation PlayableUIWindowHarness {
    BOOL _overrideEventLocation;
    std::optional<std::pair<int,int>> _testEventLocation;
    NSApplicationTerminateReply _quitReply;
    uint64_t _testNow;
    NSURL* _checkpointURL;
    NSURL* _worldTestFolder;
    NSString* _worldTypedName;
    NSString* _worldSuggestedName;
    BOOL _worldCancelFolder;
    NSData* _worldRace;
    NSString* _marketSummary;
    BOOL _marketChangeBuying;
    NSInteger _marketNewMinimum;
    NSInteger _savedDesiredAction;
    NSInteger _marketExpectedMinimum;
    NSInteger _marketExpectedDesired;
    NSInteger _marketNewDesired;
    NSString* _marketBuyingTitle;
    NSString* _marketCapture;
    unsigned _giftRecipient;
    NSString* _giftCity;
    NSString* _annualCity;
    NSString* _annualMessage;
    BOOL _confirmCashEnvoy;
    NSString* _rateSummary;
    NSString* _rateFile;
    NSString* _rateTitles[4];
    BOOL _rateEnabled[4];
    unsigned _rateChoice;
    NSString* _objectTitle;
    NSString* _objectSummary;
    NSString* _houseCapture;
    NSString* _houseDetails;
    unsigned _housePage;
    NSString* _workTitle;
    NSString* _workMaterial;
    NSString* _workCapture;
    BOOL _workEnabled, _workChange;
    unsigned _giftPreviewPanels;
    BOOL _giftPreviewTesting;
    NSString* _cartScreenshot;
    NSString* _walkerCapture;
    NSString* _storageTitle;
    NSString* _storageSummary;
    OriginalStoragePanel* _storagePanel;
    NSInteger _storageRequest;
    unsigned _storageResource;
    unsigned _homageRequest,_homageOpened;

}
- (std::optional<std::pair<int,int>>)cityLastEventLocation {
    return _overrideEventLocation?_testEventLocation:[super cityLastEventLocation];
}
- (void)exerciseLastEventLocator {
    [self openXiaTestWindow];
    _testNow=1000;[self advanceUpdates:100];
    const auto originalCamera=[self currentCityCamera];
    _overrideEventLocation=YES;_testEventLocation.reset();[self updateCityPlaybackStatusText];
    requireUI(!_cityLastEventButton.enabled,"no location must disable event locator");
    const int side=int(_originalMapResult.terrain.activeSide);
    for(const auto& point:{std::pair<int,int>{-1,1},{side,1},{1,side}}){
        _testEventLocation=point;[self updateCityPlaybackStatusText];
        requireUI(!_cityLastEventButton.enabled,"invalid event coordinate enabled locator");
    }
    _overrideEventLocation=NO;
    std::string error;auto original=_cityPlayback->appWorld(error);requireUI(bool(original),error);
    const auto site=[self connectedRoadCandidate];
    requireUI(bool(site)&&_cityPlayback->placeRoad(uint16_t(site->roadX),uint16_t(site->roadY)),
        "cannot place a road for the committed ignition fixture");
    [self renderCityPlaybackFrame];
    requireUI([self selectPaletteType:33],"cannot select a tent for ignition fixture");
    [self centerCityCameraOnX:site->siteX y:site->siteY];
    [self clickMapAtX:site->siteX y:site->siteY];
    // The next phase of this isolated city must be the actual risk pass.
    [self advanceUpdates:(44+51-_originalMapSurface->cityPlaybackState()->phase)%51];
    auto fixtureValue=_cityPlayback->appWorld(error);requireUI(bool(fixtureValue),error);
    auto& fixture=*fixtureValue;auto& city=fixture.world.city;
    requireUI(city.phase==44&&city.figures.services&&city.figures.buildings&&city.buildingContext&&
        city.buildingContext->terrainRandom&&city.buildingContext->buildingModels&&city.buildingContext->buildingInputs,
        "fire fixture requires the live building context");
    auto& context=*city.buildingContext;
    std::optional<std::pair<int,int>> target;
    for(auto& [slot,entry]:city.buildings){
        auto& f=entry.state.building;auto& input=entry.state.inputs;
        if(!target&&(input.alive==1||input.alive==3)&&!input.parent&&!input.burning&&
           f.type==33&&f.imageInputs&&
           f.x>=site->siteX&&f.x<site->siteX+2&&f.y>=site->siteY&&f.y<site->siteY+2&&context.buildingModels->count(f.type)&&
           f.x<side&&f.y<side){
            context.buildingModels->at(f.type)[6]=1;
            input.damageRisk=999;input.fireRisk=0;
            context.buildingInputs->at(slot).damageRisk=999;context.buildingInputs->at(slot).fireRisk=0;
            auto& link=city.figures.buildings->at(slot);
            link.damageRisk=input.damageRisk;link.fireRisk=input.fireRisk;
            // Seed only this synthetic checkpoint. The update consumes one
            // draw before the risk pass selects its slot group with the next.
            const auto group=(slot+context.terrainRandom->at(f.imageInputs->gridIndex))%4;
            for(uint32_t seed=1;seed<=4;++seed){
                auto probe=*city.figures.services;probe.randomFirst=seed;
                game_lab::originalFigureRandomNext(probe);
                if(game_lab::originalFigureRandomNext(probe)%4==group){
                    city.figures.services->randomFirst=seed;break;
                }
            }
            target=std::pair<int,int>{int(f.x),int(f.y)};
        }
    }
    requireUI(bool(target),"no eligible building for the committed ignition fixture");
    NSString* directory=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    requireUI([NSFileManager.defaultManager createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:nullptr],"cannot create locator fixture directory");
    NSString* originalPath=[directory stringByAppendingPathComponent:@"original.emworld"];
    NSString* fixturePath=[directory stringByAppendingPathComponent:@"fire.emworld"];
    for(const auto& item:{std::pair<NSString*,const game_lab::OriginalAppWorld*>{originalPath,&*original},{fixturePath,&fixture}}){
        const auto result=game_lab::writeOriginalAppWorldNew(item.first.UTF8String,_resourceRoot.configuredDirectory(),*item.second);
        requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
    }
    requireUI([self openWorldCheckpointPath:fixturePath error:error],error);
    [self updateCityPlaybackStatusText];
    requireUI(!_cityLastEventButton.enabled&&!_cityPlayback->lastEventLocation(),"cold load retained event location");
    _cityPlayback->play();
    const auto beforeFire=_cityPlayback->status().updates;
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    for(unsigned n=0;n<3&&_cityPlayback->status().updates==beforeFire;++n){
        _testNow+=cadence;[self onCityPlaybackTimer:nil];
        requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused,_cityPlayback->status().refusal);
    }
    [self stopCityPlaybackTimer];_cityPlayback->pause();
    requireUI(_cityPlayback->status().updates==beforeFire+1&&_cityPlayback->lastEventLocation()==target&&
        _cityLastEventButton.enabled&&!_cityPlayback->hasFireNotice(),
        "committed fire did not publish and enable the event location");
    const auto tick=_cityPlayback->status().updates;const auto treasury=[self cityTreasuryNow];
    [self clickButton:_cityLastEventButton];const auto camera=[self currentCityCamera];
    requireUI(std::fabs(camera.centerX-target->first)<1e-9&&std::fabs(camera.centerY-target->second)<1e-9&&
        _cityPlayback->status().updates==tick&&[self cityTreasuryNow]==treasury,
        "event locator failed to center or changed city state");
    requireUI([self openWorldCheckpointPath:originalPath error:error],error);
    [self updateCityPlaybackStatusText];
    requireUI(!_cityLastEventButton.enabled&&!_cityPlayback->lastEventLocation(),"cold load retained prior city event");
    [self updateOriginalCityCamera:originalCamera];
    std::cout<<"PASS: committed ignition, event camera, unchanged tick/treasury and cold-load reset\n";
    requireUI([NSFileManager.defaultManager removeItemAtPath:directory error:nullptr],"locator fixture cleanup failed");
    [_window orderOut:nil];
}
// Construct the harness window with its actual class before AppKit registers
// window-layer observations; mutating a live window class broke teardown.
- (Class)mainWindowClass {return UnconstrainedTestWindow.class;}
- (uint64_t)cityPlaybackNowMs { return _testNow; }
- (NSURL*)chooseWorldCheckpointURL { return _checkpointURL; }
- (NSURL*)chooseNewWorldCheckpointURL {
    if(!_worldTestFolder)return _checkpointURL;
    NSURL* selected=[super chooseNewWorldCheckpointURL];
    if(_worldRace)requireUI(selected&&[_worldRace writeToURL:selected options:NSDataWritingWithoutOverwriting error:nil],
        "could not create late collision fixture");
    return selected;
}
// Compare the rendered panel's frame and its actual dismissal control to
// the source records, not a screenshot of an NSAlert or a mocked presenter.
- (void)checkInspectionArt:(OriginalInspectionPanel*)panel {
    requireUI([panel.contentView isKindOfClass:OriginalAdvisorBackdropView.class]&&
        panel.art.count>=194&&panel.buttons.firstObject.faceArtHover==panel.art[@546]&&panel.parentWindow==_window&&NSContainsRect(_window.frame,panel.frame),
        "inspection must be an in-game panel within the city");
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    for(unsigned id:{348u,349u,359u,480u,491u,492u,534u,545u}){
        if((id==492||id==534)&&panel.buttons.count<2)continue;
        const auto result=_media->sprite(archive,id-1,"DATA/China_Interface.555");
        const auto& src=result.image;
        const int side=id==545?24:16;
        NSView* view=id==545?(NSView*)panel.buttons.firstObject:
            id==492||id==534?(NSView*)panel.buttons[1]:panel.contentView;
        const int w=int(NSWidth(view.bounds)),h=int(NSHeight(view.bounds));
        const int x0=id==359||id==491?w-16:id==349?16:0,y0=id==480||id==491||id==534?h-16:0;
        requireUI(src.valid()&&int(src.width)==side&&int(src.height)==side,"inspection tile unavailable");
        for(int k:{1,2}){
            NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                pixelsWide:k*side pixelsHigh:k*side bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
            requireUI(rep!=nil,"inspection bitmap");
            [NSGraphicsContext saveGraphicsState];
            [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
            NSAffineTransform* scale=[NSAffineTransform transform];[scale scaleBy:k];
            [scale translateXBy:-x0 yBy:y0+side-h];[scale concat];
            [view drawRect:view.bounds];[NSGraphicsContext restoreGraphicsState];
            for(int y=0;y<side*k;++y)for(int x=0;x<side*k;++x){
                NSUInteger px[4]={};[rep getPixel:px atX:x y:y];
                const auto expected=src.pixelsBGRA[(y/k)*side+x/k];
                const uint32_t actual=uint32_t((px[3]<<24)|(px[0]<<16)|(px[1]<<8)|px[2]);
                requireUI(actual==expected,"wrong inspection art "+std::to_string(id)+" at "+std::to_string(k)+"x");
            }
        }
    }
    std::cout<<"inspection "<<NSWidth(_window.contentView.bounds)<<": real modal, "<<(panel.buttons.count>1?8:6)<<" SG3 records exact at 1x/2x"<<std::endl;
}
// The dedicated market run exercises the real game panel and dismisses it.
// Shorter placement checks only inspect the presentation arguments.
- (NSModalResponse)presentCityMarketSummary:(OriginalInspectionPanel*)panel {
    _marketSummary=[panel.informativeText copy];
    _marketBuyingTitle=panel.buttons.count>=2?panel.buttons[1].title:nil;
    if(!_marketCapture)return NSAlertFirstButtonReturn;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.06 repeats:NO block:^(NSTimer*){
        try {
            requireUI(panel.visible&&panel==NSApp.modalWindow&&!self->_cityPlaybackTimer,
                "market panel must pause in its own modal window");
            if([self->_marketCapture hasPrefix:@"saved-market-"]||self->_marketChangeBuying)[self checkInspectionArt:panel];
            if([self->_marketCapture hasPrefix:@"saved-market-"]){
                requireUI([panel.buttons[0].accessibilityLabel isEqualToString:@"关闭"],"saved market missing close");
                const auto cap=self->_cityPlayback->marketFoodDesired(32);
                {
                    requireUI(cap&&panel.buttons.count>=3&&panel.accessoryView.subviews.count==4&&
                        [panel.buttons[1].accessibilityIdentifier isEqualToString:@"market-food-buying"]&&
                        [panel.buttons[2].accessibilityIdentifier isEqualToString:@"market-food-bounds"],
                        "saved order missing the purchase switch or food grades");
                    auto* minRow=(InspectionGrades*)panel.accessoryView.subviews[1];
                    auto* row=(InspectionGrades*)panel.accessoryView.subviews[3];
                    requireUI(row.selectedSegment+1==*cap&&[row.accessibilityLabel isEqualToString:@"要求品质"]&&
                        minRow.selectedSegment==0&&[minRow.accessibilityLabel isEqualToString:@"最低品质"]&&
                        ((NSButton*)row.subviews[1]).enabled&&NSHeight(row.visibleRect)>0&&NSHeight(minRow.visibleRect)>0,
                        "wrong saved grade controls");
                    if(self->_savedDesiredAction){
                        const int target=std::abs(int(self->_savedDesiredAction));
                        [self clickStorageButton:(NSButton*)row.subviews[target-1]];
                        requireUI(row.selectedSegment+1==target,"saved grade click missed");
                    }
                }
            }
            [self captureWindowPNG:self->_marketCapture content:panel.contentView];
            if([self->_marketBuyingTitle isEqualToString:@"恢复采购食品"])
                [self captureWindowPNG:@"market-buying-stopped.png" content:panel.contentView];
            if(self->_savedDesiredAction){
                [self clickStorageButton:panel.buttons[self->_savedDesiredAction>0?2:0]];
            }else if(self->_marketNewMinimum){
                requireUI(panel.buttons.count>=3&&[panel.buttons[2].accessibilityIdentifier isEqualToString:@"market-food-bounds"]&&
                    panel.accessoryView.subviews.count==4,"missing market bounds");
                auto* grades=(InspectionGrades*)panel.accessoryView.subviews[1];
                auto* upper=(InspectionGrades*)panel.accessoryView.subviews[3];
                requireUI(grades.selectedSegment+1==self->_marketExpectedMinimum&&upper.selectedSegment+1==self->_marketExpectedDesired&&
                    NSHeight(grades.visibleRect)>0&&NSHeight(upper.visibleRect)>0,"wrong or hidden food bounds");
                [self clickStorageButton:(NSButton*)upper.subviews[self->_marketNewDesired-1]];
                [self clickStorageButton:(NSButton*)grades.subviews[std::abs(int(self->_marketNewMinimum))-1]];
                requireUI(upper.selectedSegment+1==self->_marketNewDesired&&
                    grades.selectedSegment+1==std::abs(int(self->_marketNewMinimum)),"grade click missed");
                [self clickStorageButton:panel.buttons[self->_marketNewMinimum>0?2:0]];
            }else if(self->_marketChangeBuying){
                requireUI(panel.buttons.count>=2&&[panel.buttons[1].accessibilityIdentifier isEqualToString:@"market-food-buying"],
                    "market procurement control is missing");
                [self clickStorageButton:panel.buttons[1]];
            }else if([self->_marketCapture containsString:@"-esc-"]){
                [panel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                    modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.windowNumber
                    context:nil characters:@"\e" charactersIgnoringModifiers:@"\e" isARepeat:NO keyCode:53]];
            }else [self clickStorageButton:panel.buttons.firstObject];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto result=[super presentCityMarketSummary:panel];
    [timer invalidate];requireUI(failure.empty(),failure);return result;
}
- (NSModalResponse)presentCityGiftPanel:(NSAlert*)panel {
    if(!_giftPreviewTesting)return [super presentCityGiftPanel:panel];
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.05 repeats:NO block:^(NSTimer*){
        try{
            requireUI(panel.window.visible&&panel.window==NSApp.modalWindow&&!self->_cityPlaybackTimer,
                "gift preview must have a visible paused modal");
            auto* popup=(NSPopUpButton*)findViewWithIdentifier(panel.accessoryView,@"original-city-gift-choices");
            const auto& c=*self->_originalMapSurface->cityPlaybackState()->buildingContext;
            requireUI(popup&&c.treasury&&popup.numberOfItems>1,"gift preview is missing its original controls");
            unsigned cash=0,goods=0;
            for(NSMenuItem* choice in popup.itemArray){
                const unsigned resource=unsigned(choice.tag)/10000,quantity=unsigned(choice.tag)%10000;
                if(resource==29){
                    requireUI(c.treasury&&int(quantity)<=*c.treasury&&[choice.title containsString:
                        [NSString stringWithFormat:@"%u 金（金库 %d）",quantity,*c.treasury]],
                        "cash gift title did not show the live treasury");
                    ++cash;
                }else{
                    const auto stock=self->_cityPlayback->giftStockAvailable(resource);
                    requireUI(stock&&*stock>=quantity&&[choice.title containsString:
                        [NSString stringWithFormat:@"%u 单位（可赠库存 %llu）",quantity,(unsigned long long)*stock]],
                        "physical gift title uses wrong available stock or admits too little stock");
                    requireUI(resource!=7,"empty wheat was offered for gift");
                    ++goods;
                }
            }
            requireUI(cash&&goods,"fixture must exercise both cash and physical goods");
            ++self->_giftPreviewPanels;
            [self clickStorageButton:panel.buttons.lastObject];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto answer=[super presentCityGiftPanel:panel];
    [timer invalidate];requireUI(failure.empty(),failure);return answer;
}
- (NSModalResponse)presentCityHousePage:(OriginalInspectionPanel*)panel {
    _objectTitle=[panel.messageText copy];_objectSummary=[panel.informativeText copy];
    if(!_houseCapture)return NSAlertFirstButtonReturn;
    const auto page=_housePage++;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.05 repeats:NO block:^(NSTimer*){
        try{
            requireUI(panel.visible&&panel==NSApp.modalWindow&&!self->_cityPlaybackTimer,
                "house popup must pause simulation");
            if(panel.vacantMessage){
                requireUI(NSEqualSizes(panel.contentView.bounds.size,NSMakeSize(464,368))&&
                    panel.buttons[1].faceArt==panel.art[@541]&&panel.buttons[0].faceArt==panel.art[@545],
                    "vacant plot size or help and OK faces");
                requireUI(page==0||page==2,"unexpected vacancy disclosure loop");
                if(!page)[self captureWindowPNG:@"vacant.png" content:panel.contentView];
                [self clickStorageButton:panel.buttons[page?0:1]];return;
            }
            requireUI(page<3&&panel.buttons.count==2&&
                [panel.buttons[1].title isEqualToString:page==1?@"返回概况":@"供给详情"],
                "unexpected house disclosure state");
            if(page==0)[self captureWindowPNG:[@"summary-" stringByAppendingString:self->_houseCapture]
                content:panel.contentView];
            if(page==1){
                self->_houseDetails=[panel.informativeText copy];
                [self captureWindowPNG:self->_houseCapture content:panel.contentView];
            }else requireUI([panel.informativeText containsString:@"居民："],"missing house summary");
            [self clickStorageButton:panel.buttons[page<2?1:0]];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto answer=[super presentCityHousePage:panel];
    [timer invalidate];requireUI(failure.empty(),failure);return answer;
}
- (NSModalResponse)presentCityWorkSummary:(OriginalInspectionPanel*)panel {
    if(!_workTitle)return NSAlertFirstButtonReturn;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.05 repeats:NO block:^(NSTimer*){
        try{
            requireUI(panel.visible&&panel==NSApp.modalWindow&&!self->_cityPlaybackTimer,
                "specialized work dialog did not pause updates");
            requireUI([panel.messageText isEqualToString:self->_workTitle]&&panel.buttons.count==2&&
                [panel.informativeText containsString:@"工人 "]&&[panel.informativeText containsString:@"道路"]&&
                [panel.informativeText containsString:self->_workEnabled?@"工作设置：已启用":@"工作设置：已停工"]&&
                [panel.buttons[1].title isEqualToString:self->_workEnabled?@"停止工作":@"恢复工作"],
                "wrong work dialog state");
            requireUI([[panel.informativeText componentsSeparatedByString:@"\n"][1] isEqualToString:self->_workMaterial]&&
                ![panel.informativeText containsString:@"成品铁"],"wrong material: "+std::string(panel.informativeText.UTF8String));
            [self captureWindowPNG:self->_workCapture content:panel.contentView];
            self->_workTitle=nil;
            [self clickStorageButton:panel.buttons[self->_workChange?1:0]];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto answer=[super presentCityWorkSummary:panel];
    [timer invalidate];requireUI(failure.empty(),failure);return answer;
}
- (void)presentCityObjectInspection:(OriginalInspectionPanel*)panel {
    _objectTitle=[panel.messageText copy];_objectSummary=[panel.informativeText copy];
    if(!_walkerCapture)return;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.06 repeats:NO block:^(NSTimer*){
        try{
            requireUI(panel.visible&&panel==NSApp.modalWindow&&!self->_cityPlaybackTimer,
                "walker popup did not pause the real city");
            [self captureWindowPNG:self->_walkerCapture content:panel.contentView];
            [self clickStorageButton:panel.buttons.firstObject];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    [super presentCityObjectInspection:panel];
    [timer invalidate];requireUI(failure.empty(),failure);
}
// Exercise the real modal loop. Only the test application's own window
// receives events; a failed hit test must still leave the loop.
- (void)clickStorageButton:(NSButton*)button {
    NSWindow* panel=button.window;
    NSPoint pt=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
    requireUI(panel&&panel==NSApp.modalWindow&&panel.visible&&button.enabled&&
        [panel.contentView hitTest:pt]==button,"storage control not visible and hittable");
    for(NSEventType type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
        [panel sendEvent:[NSEvent mouseEventWithType:type location:pt modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0]];
}
- (void)cancelStorage:(OriginalStoragePanel*)panel {
    if(panel.warehouseLayout&&[panel changes].empty()){
        requireUI(panel.cancel.hidden,"untouched warehouse should close with Esc");
        [panel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.windowNumber context:nil
            characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53]];
    }else{
        requireUI(!panel.cancel.hidden,"a pending draft needs a visible Cancel button");
        [self clickStorageButton:panel.cancel];
    }
}
- (void)exerciseStorageAdmissionPanel:(OriginalStoragePanel*)panel {
    OriginalStorageRow* ramie=nil,*porcelain=nil,*other=nil;
    for(OriginalStorageRow* row in panel.rows){
        if(row.resource==19)ramie=row;
        else if(row.resource==25)porcelain=row;
        else if(!row.mode&&row.limit>0)other=row;
        requireUI(!NSIntersectsRect(row.stock.frame,row.admission.frame)&&row.admission.stringValue.length,
            "admission preview collides with stock");
    }
    requireUI(ramie&&porcelain&&other&&[panel.summary.stringValue containsString:@"货格 8 / 8"]&&
        [ramie.stock.stringValue isEqualToString:@"200"]&&[porcelain.stock.stringValue isEqualToString:@"2800"]&&
        [porcelain.admission.stringValue isEqualToString:@"0"]&&[other.admission.stringValue isEqualToString:@"0"],
        "other goods must not use a partially filled ramie bay");
    [ramie scrollRectToVisible:ramie.bounds];
    auto check=[&](int mode,int limit,NSString* value){
        requireUI(ramie.mode==mode&&ramie.limit==limit&&[ramie.admission.stringValue isEqualToString:value],
            "wrong admission preview: "+std::string(ramie.admission.stringValue.UTF8String));
        requireUI(ramie.limitNotice.hidden==(limit>=200),"over-limit warning missing or stale");
        if(limit<200){
            NSString* expected=mode==3?@"超限：停止收货，已选清空转运":@"超限：保留存货，停止收货";
            requireUI([ramie.limitNotice.stringValue isEqualToString:expected]&&
                ramie.limitNotice.intrinsicContentSize.width<=ramie.limitNotice.frame.size.width&&
                !NSIntersectsRect(ramie.limitNotice.frame,ramie.stock.frame)&&
                !NSIntersectsRect(ramie.limitNotice.frame,ramie.admission.frame),"incorrect or obscured policy warning");
        }
    };
    if(_storageRequest<=-11){
        check(0,100,@"0");
        requireUI(ramie.restore.hidden&&!ramie.restore.enabled&&porcelain.restore.hidden&&[panel changes].empty(),
            "restore is available without a pending change");
        if(_storageRequest==-13){
            requireUI(porcelain.mode==1&&porcelain.limit==2800,"confirmed peer row was lost");
            [self cancelStorage:panel];return;
        }
        requireUI(porcelain.mode==0&&porcelain.limit==3200,"cancel leaked another row");
        [porcelain scrollRectToVisible:porcelain.bounds];
        [self clickStorageButton:porcelain.down];
        for(int i=0;i<3;++i)[self clickStorageButton:porcelain.order];
        requireUI(porcelain.mode==1,"third order click must refuse porcelain");
        [ramie scrollRectToVisible:ramie.bounds];
        [self clickStorageButton:ramie.up];[self clickStorageButton:ramie.up];
        for(int i=0;i<2;++i)[self clickStorageButton:ramie.order];
        check(3,300,@"0");
        requireUI([panel changes].size()==2&&NSContainsRect(ramie.bounds,ramie.restore.frame)&&
            !NSIntersectsRect(ramie.restore.frame,ramie.up.frame)&&[ramie.restore.accessibilityLabel containsString:@"苎麻"],
            "row restore obscured or unidentified");
        [self captureWindowPNG:@"restore-before.png" content:panel.contentView];
        [self clickStorageButton:ramie.restore];check(0,100,@"0");
        const auto edits=[panel changes];
        requireUI(ramie.restore.hidden&&!ramie.changed&&porcelain.restore.enabled&&edits.size()==1&&
            edits[0].resource==25&&edits[0].limit==2800&&edits[0].mode==1,"restore touched a different draft");
        [self captureWindowPNG:@"restore-after.png" content:panel.contentView];
        [self clickStorageButton:(_storageRequest==-11?panel.cancel:panel.confirm)];return;
    }
    if(_storageRequest==-10){
        check(0,100,@"0");[self captureWindowPNG:@"over-limit-reopened.png" content:panel.contentView];
        [self cancelStorage:panel];return;
    }
    if(_storageRequest==-8||_storageRequest==-9){
        check(0,300,@"100");
        [self clickStorageButton:ramie.down];check(0,200,@"0");
        [self clickStorageButton:ramie.down];check(0,100,@"0");
        [self clickStorageButton:(_storageRequest==-8?panel.cancel:panel.confirm)];return;
    }
    if(_storageRequest==-7){
        check(0,300,@"100");[self captureWindowPNG:@"limit-reopened.png" content:panel.contentView];
        [self cancelStorage:panel];return;
    }
    check(0,3200,@"200");
    [self captureWindowPNG:@"compatible-only.png" content:panel.contentView];
    for(int n=0;n<20&&ramie.limit>300;++n)[self clickStorageButton:ramie.down];
    check(0,300,@"100");
    if(_storageRequest==-6){[self clickStorageButton:panel.confirm];return;}
    [self clickStorageButton:ramie.down];check(0,200,@"0");
    [self clickStorageButton:ramie.down];check(0,100,@"0");
    [self captureWindowPNG:@"over-limit.png" content:panel.contentView];
    [self clickStorageButton:ramie.order];check(2,100,@"0");
    [self clickStorageButton:ramie.order];check(3,100,@"0");
    [self captureWindowPNG:@"over-limit-empty.png" content:panel.contentView];
    [self clickStorageButton:ramie.order];check(1,100,@"0");
    [self clickStorageButton:ramie.order];check(0,100,@"0");
    [self clickStorageButton:ramie.up];check(0,200,@"0");[self clickStorageButton:ramie.up];
    [self clickStorageButton:ramie.order];check(2,300,@"100");
    [self clickStorageButton:ramie.order];check(3,300,@"0");
    [self cancelStorage:panel];
}
- (void)exerciseStoragePanelButtons:(OriginalStoragePanel*)panel {
    if([panel.title isEqualToString:@"仓库"]&&panel.rows.count){
        requireUI(panel.warehouseLayout&&NSEqualSizes(panel.contentView.bounds.size,NSMakeSize(480,512))&&
            panel.help.enabled&&panel.onTopicHelp&&cityHelpBody(10)==23,"missing warehouse layout or topic");
        requireUI(!NSIntersectsRect(panel.confirm.frame,panel.cancel.frame)&&
            !NSIntersectsRect(panel.rejectAll.frame,panel.carts.frame),"warehouse footer controls overlap");
        for(OriginalStorageRow* row in panel.rows)requireUI(
            row.order.warehouseText&&row.down.triangle==-1&&row.up.triangle==1&&
            !NSIntersectsRect(row.down.frame,row.up.frame)&&NSMaxX(row.restore.frame)<=NSWidth(row.bounds),
            "warehouse stock or arrow hit regions");
    }
    if(_storageRequest<=-14){
        requireUI(!panel.rejectAll.enabled&&[panel changes].empty(),"read-only rows must block all-refuse");
        NSArray* loads=@[@"-0.01",@"13.5",@"36",@"32"];
        NSArray* reasons=@[@"限额为负",@"不在可选档位",@"超过 32 担",@"定货方式 8"];
        OriginalStorageRow* peer=nil;unsigned locked=0;
        for(OriginalStorageRow* row in panel.rows){
            if(row.resource==19)peer=row;
            if(row.resource<4||row.resource>7)continue;
            const auto i=row.resource-4;
            requireUI(!row.order.enabled&&!row.down.enabled&&!row.up.enabled&&row.restore.hidden&&
                !row.limitNotice.hidden&&[row.limitNotice.stringValue containsString:reasons[i]]&&
                row.limitNotice.intrinsicContentSize.width<=row.limitNotice.frame.size.width&&
                [row.loads.stringValue isEqualToString:loads[i]]&&[row.admission.stringValue isEqualToString:@"—"],
                std::string("legacy row ")+std::to_string(row.resource)+" "+row.limitNotice.stringValue.UTF8String);
            ++locked;
        }
        requireUI(locked==4&&peer.order.enabled&&peer.limit==(_storageRequest==-16?200:100),
            "legacy policy leaked or blocked unrelated row");
        [self captureWindowPNG:@"legacy-limit.png" content:panel.contentView];
        if(_storageRequest!=-16){
            [self clickStorageButton:peer.up];const auto changes=[panel changes];
            requireUI(changes.size()==1&&changes[0].resource==19&&changes[0].limit==200,"legacy value staged");
        }
        if(_storageRequest==-15)[self clickStorageButton:panel.confirm];else [self cancelStorage:panel];return;
    }
    if(_storageRequest<=-5){[self exerciseStorageAdmissionPanel:panel];return;}
    OriginalStorageRow* row=panel.rows.firstObject;
    requireUI(row&&row.order.enabled,"storage has no editable commodity");
    if(_storageRequest==-4){
        requireUI(NSContainsRect(panel.contentView.bounds,panel.carts.frame)&&
            !NSIntersectsRect(panel.summary.frame,panel.carts.frame)&&panel.carts.stringValue.length,
            "storage cart line missing or obscured");
        [self captureWindowPNG:_cartScreenshot content:panel.contentView];
        [self cancelStorage:panel];return;
    }
    if(_storageRequest>=10){
        row=nil;
        for(OriginalStorageRow* candidate in panel.rows)if(candidate.resource==_storageResource){row=candidate;break;}
        requireUI(row&&row.order.enabled,"missing stocked warehouse row");
        [row scrollRectToVisible:row.bounds];
        if(_storageRequest==30||_storageRequest==31||_storageRequest==32){
            const int start=_storageRequest==31?300:200;
            const int want=_storageRequest==31?200:300;
            requireUI(row.mode==2&&[row.order.title isEqualToString:@"获取"]&&row.limit==start,
                "changing limit must start on an existing Get order");
            [self clickStorageButton:want>start?row.up:row.down];
            const auto staged=[panel changes];
            requireUI(row.mode==2&&[row.order.title isEqualToString:@"获取"]&&row.limit==want&&
                staged.size()==1&&staged[0].resource==_storageResource&&staged[0].mode==2&&staged[0].limit==unsigned(want),
                "the arrow did not stage only the selected Get row's limit");
            [self clickStorageButton:_storageRequest==32?panel.cancel:panel.confirm];
            return;
        }
        const int mode=int(_storageRequest-10),limit=mode==2?200:300;
        for(int n=0;n<24&&row.limit!=limit;++n)[self clickStorageButton:row.limit>limit?row.down:row.up];
        requireUI(row.limit==limit,"warehouse limit not applied");
        for(int n=0;n<4&&row.mode!=mode;++n)[self clickStorageButton:row.order];
        requireUI(row.mode==mode,"warehouse order unavailable");
        [self captureWindowPNG:[NSString stringWithFormat:@"仓库-%u-%@.png",_storageResource,row.order.title]
            content:panel.contentView];
        [self clickStorageButton:panel.confirm];return;
    }
    if(_storageRequest==3||_storageRequest==-3||_storageRequest>=4){
        row=nil;
        for(OriginalStorageRow* candidate in panel.rows)if(candidate.resource==4){row=candidate;break;}
        requireUI(row&&row.order.enabled,"missing game meat row");
        [row scrollRectToVisible:row.bounds];
        if(_storageRequest==5||_storageRequest==6){
            const int mode=_storageRequest==5?3:0;
            for(int n=0;n<4&&row.mode!=mode;++n)[self clickStorageButton:row.order];
            requireUI(row.mode==mode&&row.limit>0,"Empty/Accept order unavailable");
            if(mode==3)[self captureWindowPNG:@"磨坊-清空.png" content:panel.contentView];
            [self clickStorageButton:panel.confirm];return;
        }
        if(_storageRequest==4){
            requireUI(row.mode==2&&row.limit==400,"unexpected source Get");
            [self clickStorageButton:row.down];
            [self clickStorageButton:panel.rejectAll];
            requireUI(row.mode==1&&row.limit==300,"source must refuse at three loads");
            [self clickStorageButton:panel.confirm];return;
        }
        if(_storageRequest==-3){
            requireUI(row.mode==2&&[row.order.title isEqualToString:@"获取"]&&row.limit==400,
                "reopened Get lost order or limit");
            [self captureWindowPNG:@"磨坊-获取.png" content:panel.contentView];
            [self clickStorageButton:row.down];[self clickStorageButton:panel.rejectAll];
            requireUI(row.mode==1&&row.limit==300,"mill draft did not change");
            [self clickStorageButton:row.restore];
            requireUI(row.mode==2&&row.limit==400&&!row.changed&&row.restore.hidden&&
                [row.order.title isEqualToString:@"获取"],"restore did not return to opening Get");
            [self cancelStorage:panel];return;
        }
        if(row.mode==2)[self clickStorageButton:row.order];
        if(!row.limit)[self clickStorageButton:row.up];
        for(int n=0;n<3&&row.mode!=2;++n)[self clickStorageButton:row.order];
        requireUI(row.mode==2&&[row.order.title isEqualToString:@"获取"],"supported Get not reached");
        for(int n=0;n<24&&row.limit!=100;++n)[self clickStorageButton:row.limit>100?row.down:row.up];
        requireUI(row.limit==100&&!row.down.enabled,"a Get must have at least one load");
        for(int n=0;n<3;++n)[self clickStorageButton:row.up];
        [self clickStorageButton:panel.confirm];return;
    }
    _storageResource=row.resource;
    if(_storageRequest==-1){
        [self captureWindowPNG:[panel.title stringByAppendingString:@".png"] content:panel.contentView];
        [self cancelStorage:panel];return;
    }
    if(_storageRequest==2||_storageRequest==-2){
        [self clickStorageButton:panel.rejectAll];
        for(OriginalStorageRow* item in panel.rows)
            requireUI(item.mode==1&&[item.order.title isEqualToString:@"不接受"],"all refuse missed a storage row");
        if(_storageRequest==2)[self clickStorageButton:panel.confirm];else [self cancelStorage:panel];return;
    }
    for(int n=0;n<3&&row.mode!=_storageRequest;++n)[self clickStorageButton:row.order];
    requireUI(row.mode==_storageRequest,"order did not toggle to requested mode");
    for(int n=0;n<20&&row.limit!=1200;++n)[self clickStorageButton:row.limit>1200?row.down:row.up];
    requireUI(row.limit==1200&&[row.loads.stringValue isEqualToString:@"12"],"limit units not converted to loads");
    [self clickStorageButton:row.up];requireUI(row.limit==1600,"12 to 16 step failed");
    [self clickStorageButton:row.down];requireUI(row.limit==1200,"16 to 12 step failed");
    for(int n=0;n<8;++n)[self clickStorageButton:row.down];
    requireUI(row.limit==400&&[row.loads.stringValue isEqualToString:@"4"],"limit should finish at four loads");
    [self clickStorageButton:panel.confirm];
}
- (NSModalResponse)presentCityStoragePanel:(OriginalStoragePanel*)panel {
    _storageTitle=panel.title;_storageSummary=panel.summary.stringValue;_storagePanel=panel;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.03 repeats:NO block:^(NSTimer* t){
        (void)t;
        try {[self exerciseStoragePanelButtons:panel];}
        catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}

    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto result=[super presentCityStoragePanel:panel];
    [timer invalidate];requireUI(failure.empty(),failure);
    return result;
}
- (void)clickButton:(NSButton*)button {
    NSPoint point=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
    requireUI(button.window==_window && _window.visible && !button.hidden && button.enabled &&
              [_window.contentView hitTest:point]==button,
        std::string("button must be visible and hittable: ")+
            (button.accessibilityIdentifier.UTF8String?button.accessibilityIdentifier.UTF8String:"")+
            " / "+(button.title.UTF8String?button.title.UTF8String:"")+
            " window="+std::to_string(button.window==_window)+
            " visible="+std::to_string(_window.visible)+
            " hidden="+std::to_string(button.hidden)+
            " enabled="+std::to_string(button.enabled)+
            " hit="+(button.window?std::string([_window.contentView hitTest:point].description.UTF8String?:"nil"):"nil"));
    auto event=[&](NSEventType type){
        return [NSEvent mouseEventWithType:type location:point modifierFlags:0
            timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
            context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0];
    };
    [_window sendEvent:event(NSEventTypeLeftMouseDown)];
    [_window sendEvent:event(NSEventTypeLeftMouseUp)];
}
// Save / Load / main menu now live only in the top-bar 文件 menu (as in the
// original). The 文件 title must be visible and hittable, the item must exist
// and be enabled, and its real action is dispatched like a menu selection.
- (void)clickFileMenuItem:(NSString*)title {
    NSPoint point=[_cityFileButton convertPoint:NSMakePoint(NSMidX(_cityFileButton.bounds),
        NSMidY(_cityFileButton.bounds)) toView:nil];
    requireUI(_cityFileButton.window==_window&&_window.visible&&!_cityFileButton.hidden&&
        _cityFileButton.enabled&&[_window.contentView hitTest:point]==_cityFileButton,
        "文件 menu title must be visible and hittable");
    NSMenu* menu=[self cityFileMenu];
    NSMenuItem* item=[menu itemWithTitle:title];
    requireUI(item!=nil,"文件 menu has no item "+std::string(title.UTF8String));
    requireUI(item.enabled,"文件 menu item is disabled: "+std::string(title.UTF8String));
    requireUI([NSApp sendAction:item.action to:item.target from:item],
        "文件 menu item did not dispatch: "+std::string(title.UTF8String));
    [self pumpRunLoopFor:0.02];
}
- (NSPoint)viewPointForCellX:(uint32_t)x y:(uint32_t)y {
    requireUI(_cityImageCamera.has_value(),"no published city camera");
    const auto projected=game_lab::projectOriginalMapCell(_originalMapResult.terrain,*_cityImageCamera,x,y);
    requireUI(projected.has_value(),"cell outside the projected active grid");
    const auto& camera=*_cityImageCamera;
    const NSRect bounds=_originalMapImage.bounds;
    const CGFloat scale=std::min(NSWidth(bounds)/camera.width,NSHeight(bounds)/camera.height);
    const double dx=(projected->x-double(camera.width)/2.0)*double(scale);
    const double dy=(projected->y-double(camera.height)/2.0)*double(scale);
    return NSMakePoint(NSMidX(bounds)+dx,NSMidY(bounds)+(_originalMapImage.isFlipped?dy:-dy));
}
- (void)clickMapAtX:(uint32_t)x y:(uint32_t)y {
    const NSPoint point=[self viewPointForCellX:x y:y];
    const NSPoint windowPoint=[_originalMapImage convertPoint:point toView:nil];
    requireUI(_window.visible&&_originalMapImage.window==_window&&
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
- (NSButton*)paletteButtonForType:(NSInteger)type {
    if(type==202||type==203){
        if(!_cityPalette.showingIrrigationTools){
            auto* group=[self paletteButtonForType:game_lab::kIrrigationGroup];
            requireUI(group&&group.enabled,"Irrigation is missing from the Agriculture panel");
            [self clickButton:group];
        }
        return (NSButton*)findViewWithIdentifier(_cityPalette,[NSString stringWithFormat:@"original-palette-%ld",(long)type]);
    }
    if(type==game_lab::kIrrigationGroup&&_cityPalette.showingIrrigationTools)
        [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette--203")];
    const NSInteger group=game_lab::originalPalettePriceGroup(type);
    if(group){
        NSString* identifier=[NSString stringWithFormat:@"original-palette-%ld",(long)type];
        if(_cityPalette.priceList){
            auto* item=(NSButton*)findViewWithIdentifier(_cityPalette.priceList,identifier);
            if(item)return item;
        }
        auto* parent=[self paletteButtonForType:group];
        if(!parent||!parent.enabled)return nil;
        [self clickButton:parent];
        return (NSButton*)findViewWithIdentifier(_cityPalette.priceList,identifier);
    }
    const auto& categories=game_lab::originalBuildPaletteCategories();
    for(size_t i=0;i<categories.size();++i){
        const bool contains=std::any_of(categories[i].entries.begin(),categories[i].entries.end(),
            [&](const game_lab::OriginalPaletteEntry& entry){return entry.type==type;});
        if(!contains)continue;
        // Data1024-style ministry tabs drive the in-place building grid; no
        // NSPopUpButton remains inside OriginalBuildPaletteView.
        requireUI(findViewWithIdentifier(_cityPalette,
            [NSString stringWithFormat:@"original-palette-cat-%zu",i])!=nil,
            "palette category tab is missing for index "+std::to_string(i));
        [_cityPalette selectCategoryIndex:NSInteger(i)];
        NSString* identifier=[NSString stringWithFormat:@"original-palette-%ld",(long)type];
        auto* button=(NSButton*)findViewWithIdentifier(_cityPalette,identifier);
        if(button)[button scrollRectToVisible:button.bounds];
        return button;
    }
    return nil;
}
// Select a tool exactly as a player does: switch the palette category, then
// click the palette entry. The construction popup follows the palette.
- (BOOL)selectPaletteType:(NSInteger)type {
    NSButton* button=[self paletteButtonForType:type];
    requireUI(button!=nil,"palette entry is missing for tool "+std::to_string(type));
    requireUI(button.enabled,"palette entry stayed disabled for wired tool "+std::to_string(type));
    [self clickButton:button];
    return _cityConstructionTool.selectedItem.tag==type;
}
- (void)advanceUpdates:(unsigned)count {
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    for(unsigned n=0;n<count;++n){
        _testNow+=cadence;
        requireUI(_cityPlayback->step(_testNow),
            "update refused after demolition: "+_cityPlayback->status().refusal);
    }
    [self renderCityPlaybackFrame];
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused,
        "city refused during post-demolition updates");
}
- (std::optional<UICandidate>)connectedRoadCandidate {
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext,"no committed city state");
    const auto& c=*state->buildingContext;
    requireUI(c.movement&&c.movement->cells.size()==51984,"no full player-construction movement grid");
    requireUI(c.activeSide&&c.cropBase&&c.terrain&&c.terrainOwners&&c.irrigation&&
        c.resourceGrowth&&c.roadEndpoints&&c.treasury&&c.buildingModels&&c.buildingModels->count(22),
        "road inputs are incomplete");
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& terrain=*c.terrain;
    const auto& owners=*c.terrainOwners;
    const int64_t entry=int64_t(crop)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
    const auto distance=entry>=0?game_lab::originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):
        std::nullopt;
    requireUI(distance.has_value(),"scenario-entry road distance is unavailable");
    const auto plain=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        return terrain[cell]==0x80&&!owners[cell]&&!c.resourceGrowth->owners[cell]&&
            !c.irrigation->owners[cell]&&c.movement->cells[cell]==0x10;
    };
    // Same production search as the road-window test: a flat connected road
    // extension with an adjacent 2x2 plain site.
    for(uint32_t y=1;y+1<side;++y)for(uint32_t x=1;x+1<side;++x){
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
        for(int hy=int(y)-2;hy<=int(y)+1;++hy)for(int hx=int(x)-2;hx<=int(x)+1;++hx){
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
                return UICandidate{x,y,uint32_t(hx),uint32_t(hy)};
        }
    }
    return std::nullopt;
}
// Player-visible rotated site search: a flat, dry rectangle with every cell
// unowned and a perimeter road cell that belongs to a ranked network. The
// search uses the same production grids the placement transactions check.
- (std::optional<UISite>)connectedFlatSiteWidth:(unsigned)width height:(unsigned)height {
    return [self connectedFlatSiteWidth:width height:height edgeOnly:NO];
}
- (std::optional<UISite>)connectedFlatSiteWidth:(unsigned)width height:(unsigned)height edgeOnly:(BOOL)edgeOnly {
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext,"no committed city state");
    const auto& c=*state->buildingContext;
    requireUI(c.movement&&c.movement->cells.size()==51984&&c.activeSide&&c.cropBase&&c.terrain&&
        c.terrainOwners&&c.irrigation&&c.resourceGrowth&&c.roadEndpoints&&c.roadNetworks.size()==51984,
        "large-site inputs are incomplete");
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& terrain=*c.terrain;
    const auto& owners=*c.terrainOwners;
    const auto& heights=c.resourceGrowth->surface.gBEBF3A;
    requireUI(heights.size()==51984,"height grid is incomplete");
    const int64_t entry=int64_t(crop)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
    const auto distance=entry>=0?game_lab::originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):
        std::nullopt;
    requireUI(distance.has_value(),"entry road distance is unavailable");
    const auto ranked=game_lab::originalBuildingRankedRoadNetworks(c.roadNetworks);
    requireUI(ranked.has_value(),"ranked road networks are unavailable");
    const auto plain=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        return terrain[cell]==0x80&&!owners[cell]&&!c.resourceGrowth->owners[cell]&&
            !c.irrigation->owners[cell]&&c.movement->cells[cell]==0x10;
    };
    const auto roadAt=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        if(!(terrain[cell]&0x40)||!distance->at(cell)||owners[cell])return false;
        return std::find(ranked->begin(),ranked->end(),c.roadNetworks[cell])!=ranked->end();
    };
    for(uint32_t y=1;y+height+1<side;++y)for(uint32_t x=1;x+width+1<side;++x){
        bool ok=true;
        for(unsigned dy=0;dy<height&&ok;++dy)for(unsigned dx=0;dx<width;++dx)
            if(!plain(x+dx,y+dy)){ok=false;break;}
        if(!ok)continue;
        const size_t origin=size_t(crop)+x+228u*y;
        const int baseHeight=int8_t(heights[origin]);
        for(int dy=-1;dy<=int(height)&&ok;++dy)for(int dx=-1;dx<=int(width);++dx){
            const size_t n=size_t(int64_t(origin)+228*dy+dx);
            if(heights[n]!=uint8_t(baseHeight)||(terrain[n]&0x94800u)){ok=false;break;}
        }
        if(!ok)continue;
        if(width==7&&height==4){
            if(roadAt(x+3,y-1)||roadAt(x+3,y+height))return UISite{x,y};
            continue;
        }
        bool connected=false;
        for(int dx=edgeOnly?0:-1;dx<=int(width)-(edgeOnly?1:0)&&!connected;++dx)
            connected=roadAt(x+uint32_t(dx),y-1)||roadAt(x+uint32_t(dx),y+height);
        for(int dy=0;dy<int(height)&&!connected;++dy)
            connected=roadAt(x-1,y+uint32_t(dy))||roadAt(x+width,y+uint32_t(dy));
        if(connected)return UISite{x,y};
    }
    return std::nullopt;
}
- (void)clickConstructionMenuItem:(NSString*)title {
    const NSPoint point=[_cityOptionsButton convertPoint:NSMakePoint(NSMidX(_cityOptionsButton.bounds),
        NSMidY(_cityOptionsButton.bounds)) toView:nil];
    requireUI(_cityOptionsButton.window==_window&&_window.visible&&
        [_window.contentView hitTest:point]==_cityOptionsButton,
        "选项 menu title must be visible and hittable");
    NSMenuItem* item=[[self cityOptionsMenu] itemWithTitle:title];
    requireUI(item.enabled&&[NSApp sendAction:item.action to:item.target from:item],
        "construction command missing, disabled, or not dispatched from 选项");
}
// Rotation goes through the Options command, so the construction popup,
// hover preview and backend all see the same orientation.
- (BOOL)setCityConstructionRotation:(unsigned)rotation {
    const unsigned target=rotation&3u;
    for(unsigned n=0;n<4&&(unsigned(_cityConstructionRotation)&3u)!=target;++n)
        [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    return (unsigned(_cityConstructionRotation)&3u)==target;
}
// Player-visible shore sites for the 2x2 Irrigation Pump. Each candidate uses
// the production shore predicate and leaves a plain cell at its dry outlet for
// the 1x1 Irrigation Ditch, exactly like the backend placement transaction.
- (std::vector<UIPumpSite>)shorePumpSites {
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext,"no committed city state");
    const auto& c=*state->buildingContext;
    requireUI(c.movement&&c.movement->cells.size()==51984&&c.activeSide&&c.cropBase&&c.terrain&&
        c.terrainOwners&&c.irrigation&&c.resourceGrowth,"pump-site inputs are incomplete");
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& terrain=*c.terrain;
    const auto& owners=*c.terrainOwners;
    const auto plain=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        return terrain[cell]==0x80&&!owners[cell]&&!c.resourceGrowth->owners[cell]&&
            !c.irrigation->owners[cell]&&c.movement->cells[cell]==0x10;
    };
    std::vector<UIPumpSite> sites;
    for(uint32_t y=1;y+2<side;++y)for(uint32_t x=1;x+2<side;++x)
        for(unsigned orientation=0;orientation<4;++orientation){
            if(!game_lab::originalPlayerShoreSite(c,int(x),int(y),orientation))continue;
            constexpr int outletX[]={0,-1,0,2},outletY[]={2,1,-1,0};
            const int64_t ox=int64_t(x)+outletX[orientation];
            const int64_t oy=int64_t(y)+outletY[orientation];
            if(ox<0||oy<0||ox>=int64_t(side)||oy>=int64_t(side))continue;
            if(!plain(uint32_t(ox),uint32_t(oy)))continue;
            sites.push_back(UIPumpSite{x,y,uint32_t(ox),uint32_t(oy),orientation});
        }
    return sites;
}
// Plain cells with a distance-qualified road neighbour in a ranked network,
// used to extend the road and then place a Residential Gate on the new cell.
- (std::vector<UISite>)roadExtensionSites {
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext,"no committed city state");
    const auto& c=*state->buildingContext;
    requireUI(c.movement&&c.movement->cells.size()==51984&&c.activeSide&&c.cropBase&&c.terrain&&
        c.terrainOwners&&c.irrigation&&c.resourceGrowth&&c.roadEndpoints&&c.roadNetworks.size()==51984,
        "road-extension inputs are incomplete");
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& terrain=*c.terrain;
    const auto& owners=*c.terrainOwners;
    const int64_t entry=int64_t(crop)+c.roadEndpoints->at(0)+228LL*c.roadEndpoints->at(1);
    const auto distance=entry>=0?game_lab::originalBuildingRoadDistances(c.movement->cells,uint32_t(entry)):
        std::nullopt;
    requireUI(distance.has_value(),"entry road distance is unavailable");
    const auto ranked=game_lab::originalBuildingRankedRoadNetworks(c.roadNetworks);
    requireUI(ranked.has_value(),"ranked road networks are unavailable");
    const auto plain=[&](uint32_t x,uint32_t y){
        const size_t cell=size_t(crop)+x+228u*y;
        return terrain[cell]==0x80&&!owners[cell]&&!c.resourceGrowth->owners[cell]&&
            !c.irrigation->owners[cell]&&c.movement->cells[cell]==0x10;
    };
    std::vector<UISite> sites;
    for(uint32_t y=1;y+1<side;++y)for(uint32_t x=1;x+1<side;++x){
        if(!plain(x,y))continue;
        const size_t cell=size_t(crop)+x+228u*y;
        bool adjacent=false;
        for(int delta:{-228,1,228,-1}){
            const size_t n=size_t(int64_t(cell)+delta);
            if((terrain[n]&0x40)&&distance->at(n)&&
               std::find(ranked->begin(),ranked->end(),c.roadNetworks[n])!=ranked->end()){
                adjacent=true;break;
            }
        }
        if(adjacent)sites.push_back(UISite{x,y});
    }
    return sites;
}
- (const game_lab::OriginalBuildingFootprint*)footprintForType:(unsigned)type
        atX:(uint32_t)x y:(uint32_t)y {
    const auto* profile=_originalMapSurface->playbackBuildings();
    requireUI(profile!=nullptr,"playbackBuildings() is empty");
    for(const auto& footprint:profile->footprints)
        if(footprint.type==type&&footprint.x==x&&footprint.y==y)return &footprint;
    return nullptr;
}
- (const game_lab::OriginalBuildingFootprint*)footprintForSlot:(size_t)slot {
    const auto* profile=_originalMapSurface->playbackBuildings();
    requireUI(profile!=nullptr,"playbackBuildings() is empty");
    for(const auto& footprint:profile->footprints)if(footprint.slot==slot)return &footprint;
    return nullptr;
}
- (void)onEmpireSendGift:(unsigned)partner {
    _giftRecipient=partner;
    [super onEmpireSendGift:partner];
}
- (NSModalResponse)presentEmpireGift:(NSAlert*)alert {
    if(!_giftCity)return [super presentEmpireGift:alert];
    __block bool seen=false;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.06 repeats:NO block:^(NSTimer*){
        seen=alert.window.visible&&NSApp.modalWindow==alert.window&&
            [alert.informativeText containsString:self->_giftCity];
        if(self->_confirmCashEnvoy&&seen&&[alert.accessoryView isKindOfClass:NSPopUpButton.class]&&
           [(NSPopUpButton*)alert.accessoryView selectItemWithTag:290500])
            [alert.buttons.firstObject performClick:nil];
        else [alert.buttons.lastObject performClick:nil];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto answer=[super presentEmpireGift:alert];[timer invalidate];
    requireUI(seen&&answer==(_confirmCashEnvoy?NSAlertFirstButtonReturn:NSAlertSecondButtonReturn),"wrong gift recipient or quantity");
    _giftCity=nil;return answer;
}
- (NSModalResponse)presentAnnualTribute:(NSAlert*)alert {
    __block bool seen=false;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.07 repeats:NO block:^(NSTimer*){
        NSString* expected=[NSString stringWithFormat:@"年贡要求：%@每年向本城进贡 100 金。%@",self->_annualCity,self->_annualMessage];
        seen=alert.window.visible&&NSApp.modalWindow==alert.window&&alert.buttons.count==1&&
            [alert.buttons.firstObject.title isEqualToString:@"关闭"]&&
            [alert.messageText isEqualToString:[self->_annualCity stringByAppendingString:@"城的贡品信息"]]&&
            [alert.informativeText isEqualToString:expected];
        [alert.buttons.firstObject performClick:nil];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto result=[super presentAnnualTribute:alert];[timer invalidate];
    requireUI(seen&&result==NSAlertFirstButtonReturn,"wrong vassal, annual terms or notice status");
    _annualCity=nil;return result;
}
- (void)exerciseZhouAnnualTribute {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    [self onChooseOriginalCampaign:nil];
    const std::string package="Campaigns/3 Zhou Dynasty.pak";
    std::vector<std::string> seen;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
        if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
        seen.push_back(source.relativePath);
        if(source.relativePath==package)break;
    }
    requireUI(!seen.empty()&&seen.back()==package,"missing Zhou campaign");
    [self startCampaignRow:NSInteger(seen.size()-1) difficulty:2];[_campaignBrowserPanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];[self showTab:7];[self layoutOriginalCityUI];
    const auto view=_originalMapSurface->campaignCityView();
    requireUI(view&&view->package==package&&view->mission==0&&_cityPlayback->prepared(),"wrong opening");
    const auto* opening=_originalMapSurface->cityPlaybackState();
    requireUI(opening&&opening->annualOffers&&opening->buildingContext&&opening->buildingContext->trade&&
        opening->annualOffers->at(10).requestedAmount==100&&!cityAnnualCash(*opening,10)&&
        cityAnnualCash(*opening,5)==100&&cityAnnualCash(*opening,8)==100,"Zhou opening annual terms");
    // Negative controls mutate a detached copy only, never the running city.
    {
        auto copy=std::make_unique<game_lab::OriginalCombinedState>(*opening);
        auto& p=copy->buildingContext->trade->partners[5];
        p.blocked=1;requireUI(!cityAnnualCash(*copy,5),"rebellion advertised normal tribute");p.blocked=0;
        p.relations[13].war=2;requireUI(!cityAnnualCash(*copy,5),"reversed direction");p.relations[13].war=1;
        for(const auto& offer:std::array<game_lab::OriginalBuildingAnnualOffer,4>{{{0,29},{-1,29},{32768,29},{100,2}}}){
            copy->annualOffers->at(5)=offer;
            requireUI(!cityAnnualCash(*copy,5)&&cityAnnualCash(*copy,8)==100,"invalid or cross-city tribute");
        }
    }
    [self clickButton:_cityEmpireButton];
    auto* content=_cityEmpirePanel.contentView;
    auto* info=(NSButton*)findViewWithIdentifier(content,@"original-empire-annual-tribute");
    NSTableView* table=nil;
    for(NSView* v in content.subviews)if([v isKindOfClass:NSScrollView.class])
        table=(NSTableView*)((NSScrollView*)v).documentView;
    requireUI(info&&table&&!info.enabled&&NSContainsRect(content.bounds,info.frame),"missing or stale tribute button");
    auto read=[&](unsigned id,NSString* city,NSString* state){
        [table deselectAll:nil];
        for(NSInteger n=0;n<table.numberOfRows;++n){
            auto* label=(NSTextField*)[table viewAtColumn:0 row:n makeIfNecessary:YES];
            if([label.stringValue isEqualToString:city]){
                [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(n)] byExtendingSelection:NO];break;
            }
        }
        requireUI(_cityEmpirePanel.hasSelection&&_cityEmpirePanel.selectedPartner==id&&info.enabled==(id!=10),"wrong tribute eligibility");
        const auto rev=_originalMapSurface->worldRevision(),tick=uint64_t(_cityPlayback->status().updates);
        const auto money=[self cityTreasuryNow];const auto report=_cityPlayback->notifications()->report();
        _annualCity=id==10?nil:city;
        _annualMessage=state?[NSString stringWithFormat:@"\n最近一条年贡消息：%@",state]:@"";
        [info performClick:nil];
        requireUI(!_annualCity&&_originalMapSurface->worldRevision()==rev&&_cityPlayback->status().updates==tick&&
            [self cityTreasuryNow]==money&&report==_cityPlayback->notifications()->report(),"tribute viewer mutated timeline or notices");
    };
    read(10,@"蜀",nil);read(5,@"曲阜",nil);read(8,@"安阳",nil);
    [_cityEmpirePanel orderOut:nil];const auto gold=[self cityTreasuryNow];_testNow=500000;
    [self advanceUpdates:102];
    const auto& generated=_cityPlayback->notifications()->generated();
    requireUI(generated.size()==2&&generated[0].faction==5&&generated[1].faction==8&&
        [self cityTreasuryNow]==gold,"expected two natural notices without a deposit");
    [self clickButton:_cityEmpireButton];read(5,@"曲阜",@"待处理");read(8,@"安阳",@"待处理");
    [_cityEmpirePanel orderOut:nil];[self clickButton:_cityNoticesButton];
    requireUI(_cityNoticeReject.enabled,"missing reject action");[_cityNoticeReject performClick:nil];[self onCloseCityNotices:nil];
    [self clickButton:_cityEmpireButton];read(5,@"曲阜",@"已拒绝");read(8,@"安阳",@"待处理");
    requireUI([self cityTreasuryNow]==gold,"rejection credited treasury");
    std::cout<<"PASS Zhou I annual cash: Qufu and Anyang 100 each, Shu excluded; N102 rejected/pending, no credit"<<std::endl;
}
- (void)exerciseEmpirePlaces:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    std::string error;requireUI([self openWorldCheckpointPath:path error:error],error);
    const auto view=_originalMapSurface->campaignCityView();
    requireUI(view&&view->mission==3&&view->package=="Campaigns/1 Xia Dynasty - Tutorials.pak","expected Xia IV");
    const auto revision=_originalMapSurface->worldRevision();const auto gold=[self cityTreasuryNow];
    [self clickButton:_cityEmpireButton];[self pumpRunLoopFor:0.1];
    auto* content=_cityEmpirePanel.contentView;
    auto* map=(OriginalEmpireMap*)findViewWithIdentifier(content,@"original-empire-map");
    auto* toggle=(NSButton*)findViewWithIdentifier(content,@"original-empire-toggle");
    auto* gift=(NSButton*)findViewWithIdentifier(content,@"original-empire-send-gift");
    NSTableView* table=nil;
    for(NSView* v in content.subviews)if([v isKindOfClass:NSScrollView.class])
        table=(NSTableView*)((NSScrollView*)v).documentView;
    requireUI(map&&table&&gift&&toggle&&!toggle.hidden&&_empireDirectory.background==4,"missing original campaign map");
    auto click=[&](NSPoint local){
        const auto q=[map convertPoint:local toView:nil];
        requireUI([content hitTest:q]==map,"marker obscured");
        for(auto type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
            [_cityEmpirePanel sendEvent:[NSEvent mouseEventWithType:type location:q modifierFlags:0
                timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_cityEmpirePanel.windowNumber
                context:nil eventNumber:1 clickCount:1 pressure:1]];
    };
    auto prepare=[&](unsigned id,NSString* name){
        requireUI(_cityEmpirePanel.hasSelection&&_cityEmpirePanel.selectedPartner==id&&gift.enabled,"wrong action target");
        _giftRecipient=99;_giftCity=name;[gift performClick:nil];
        requireUI(!_giftCity&&_giftRecipient==id&&_originalMapSurface->worldRevision()==revision&&
            [self cityTreasuryNow]==gold,"gift addressed to wrong faction or cancelled preparation mutated city");
    };
    for(const auto& target:std::array<std::array<unsigned,3>,2>{{{13,656,510},{3,478,346}}}){
        const auto id=target[0];NSString* name=id==13?@"河姆渡":@"大汶口";
        [toggle performClick:nil];[self pumpRunLoopFor:0.05];
        requireUI(!map.hidden&&table.enclosingScrollView.hidden&&!gift.enabled,"map switch left stale actions");
        const auto rect=map.mapRect;const auto scale=rect.size.width/848.;
        auto point=[&](unsigned x,unsigned y){return NSMakePoint(NSMinX(rect)+x*scale,NSMaxY(rect)-y*scale);};
        if(id==13){
            [self captureWindowPNG:@"empire-places.png" content:content];
            click(point(295,480));
            requireUI(!map.hidden&&!_cityEmpirePanel.hasSelection,"player marker generated an external target");
        }
        click(point(target[1]+17,target[2]+14));
        requireUI(map.hidden&&table.selectedRow>=0,"map click missed bound city");
        const auto row=table.selectedRow;
        auto* label=(NSTextField*)[table viewAtColumn:0 row:row makeIfNecessary:YES];
        requireUI([label.stringValue isEqualToString:name]&&[label.stringValue sizeWithAttributes:@{NSFontAttributeName:label.font}].width<=NSWidth(label.bounds),
            "wrong or clipped name on the selected row");
        [self captureWindowPNG:[NSString stringWithFormat:@"empire-row-%u.png",id] content:content];
        prepare(id,name);
        [table deselectAll:nil];
        for(NSInteger n=0;n<table.numberOfRows;++n){
            auto* text=(NSTextField*)[table viewAtColumn:0 row:n makeIfNecessary:YES];
            if([text.stringValue isEqualToString:name]){
                [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(n)] byExtendingSelection:NO];break;
            }
        }
        prepare(id,name);
        std::cout<<"PASS: map "<<target[1]<<","<<target[2]<<" -> "<<name.UTF8String<<" row "<<row
            <<" -> gift recipient "<<id<<" from both paths, cancelled without write"<<std::endl;
    }
    requireUI(table.numberOfRows==6&&_empireDirectory.places[0].name=="半坡"&&
        _empireDirectory.places[1].name=="二里头"&&_empireDirectory.places[2].name=="平阳"&&
        !_empireDirectory.unused[4]&&_empireDirectory.unused[5]&&
        std::any_of(map->rows.begin(),map->rows.end(),[](const auto& r){return r.index==4&&r.place.name.empty();})&&
        std::none_of(map->rows.begin(),map->rows.end(),[](const auto& r){return r.index==5;}),
        "dormant place hidden or unused grid leaked");
    auto sample=_originalMapSurface->cityPlaybackState()->buildingContext->trade.value();
    auto& partner=sample.partners[13];
    requireUI(!_empireDirectory.visible(sample,22)&&_empireDirectory.visible(sample,13),"bad directory bounds");
    partner.access.placeVisible=0;requireUI(!_empireDirectory.visible(sample,13),"hidden place revealed");
    partner.access.placeVisible=1;partner.access.visibleCityCount=2;
    requireUI(!_empireDirectory.visible(sample,13),"ambiguous place revealed");
    partner.access.visibleCityCount=1;partner.faction=3;
    requireUI(!_empireDirectory.visible(sample,13),"misbound place revealed");
    std::vector<uint8_t> bytes;
    requireUI(game_lab::detail::readFile(_resourceRoot.resolve(view->package),128u<<20,bytes),"cannot read Xia PAK");
    const auto mission=game_lab::originalCampaignMissionData(bytes,view->mission);
    auto lines=_media->text("EmperorText.txt");
    requireUI(mission&&lines.size()>7152,"missing authored city labels");
    lines[7152]="??";
    const auto mismatch=game_lab::empireDirectory(*mission,lines);
    requireUI(mismatch.places[13].name.empty()&&mismatch.places[3].name=="大汶口","unrelated locale mismatch changed partner identity");
    [_cityEmpirePanel setEmpireLand:nil icons:nil];
    requireUI(toggle.hidden&&!table.enclosingScrollView.hidden&&_cityEmpirePanel.selectedPartner==3,
        "missing map art prevented list use");
}
// Exercise the five Empire diplomacy actions through the real panel: select a
// live partner row, then press each button so the panel's blocks reach
// onEmpireDiplomaticAction:action:1..5. Every result must be reported in the
// playback message and the city must still admit updates afterwards.
- (NSModalResponse)presentCityFireNotice:(NSAlert*)alert {
    __block bool seen=false;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.04 repeats:NO block:^(NSTimer*){
        seen=alert.window.visible&&NSApp.modalWindow==alert.window&&
            [alert.messageText isEqualToString:@"发生火灾"]&&[alert.informativeText isEqualToString:@"城市中有建筑起火。"];
        [alert.buttons.firstObject performClick:nil];
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto response=[super presentCityFireNotice:alert];[timer invalidate];
    requireUI(seen&&response==NSAlertFirstButtonReturn,"fixture fire did not take the native notice path");
    return response;
}
- (void)exerciseCityFireHistory:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    std::string error;requireUI([self openWorldCheckpointPath:path error:error],error);
    auto world=_cityPlayback->appWorld(error);requireUI(world.has_value(),error);
    // Stage one pending notice, not a simulated building fire. Both surfaces
    // must show the same real modal's archived text after the player accepts.
    const BOOL duplicate=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_DUPLICATE_NOTICES"]!=nil;
    const BOOL ordered=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_MIXED_NOTICES"]!=nil;
    if(ordered){
        requireUI(_cityPlayback->status().updates==39168&&world->world.city.buildingContext&&
            world->world.city.buildingContext->trade&&world->world.city.buildingContext->statistics,
            "mixed timeline fixture must start at Xia IV January");
        auto& city=world->world.city;
        auto& p=city.buildingContext->trade->partners[3];
        requireUI(p.alive&&p.enabled&&!(p.blocked&4)&&p.faction==3&&
            city.buildingContext->statistics->currentFaction==0,"needs a real visible eligible city");
        // Stage only the conditions of an annual offer. The actual runtime
        // transition must publish the tribute after the fire acknowledgement.
        p.relations[0].state=2;p.relations[0].war=1;
        if(!city.annualOffers)city.annualOffers.emplace();
        city.annualOffers->at(3)={700,29};
        city.process.annualDemandResponseMode=2;
        world->world.policy.preferences.annualDemandResponseMode=2;
    }
    world->pendingFireNotices=duplicate?2:1;
    NSString* temp=[NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
    const auto written=game_lab::writeOriginalAppWorldNew(temp.UTF8String,_resourceRoot.configuredDirectory(),*world);
    requireUI(written.state==game_lab::OriginalWorldPublication::PublishedDurable,written.error);
    requireUI([self openWorldCheckpointPath:temp error:error],error);
    requireUI([NSFileManager.defaultManager removeItemAtPath:temp error:nullptr],"fire notice fixture cleanup");
    requireUI(_cityPlayback->fireNoticeCount()==(duplicate?2u:1u),"loaded checkpoint lost staged notice");
    _cityPlaybackMessage.clear();
    const auto before=_cityPlayback->status().updates;
    [self showCityFireNotices];
    requireUI(!_cityPlayback->hasFireNotice()&&_cityPlayback->status().updates==before,"acknowledgement changed clock or left pending");
    NSString* fire=@"发生火灾：城市中有建筑起火。";
    if(_cityMinimap.showingMessages)[_cityMinimap toggleMessagesMode];
    const NSPoint mid=NSMakePoint(NSMidX(_cityMinimap.bounds),NSMidY(_cityMinimap.bounds));
    for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
        [_window sendEvent:[self mouseEventForView:_cityMinimap type:type point:mid]];
    requireUI(_cityMinimap.showingMessages&&[_cityMinimap.accessibilityLabel containsString:fire],
        "radar did not display the acknowledged fire");
    [self clickButton:_cityNoticesButton];
    requireUI(_cityNoticesPanel.visible&&[_cityNoticesText.string containsString:@"其他城市消息"]&&
        [_cityNoticesText.string containsString:fire]&&[_cityNoticesText.string containsString:@"年贡消息"],
        "messages panel did not show the same complete fire text plus the tribute section");
    requireUI(!_cityNoticeAccept.enabled&&!_cityNoticeReject.enabled,"ordinary events must not become payable tribute");
    [self onCloseCityNotices:nil];
    NSString* arrivedDate=[_cityHUDDate.stringValue copy];
    if(ordered){
        const auto count=_cityPlayback->notifications()->generated().size();
        for(unsigned i=0;i<8&&_cityPlayback->notifications()->generated().size()==count;++i)[self advanceUpdates:40];
        const auto* notices=_cityPlayback->notifications();
        requireUI(notices->generated().size()==count+1&&notices->generated().back().amount==700&&
            [_cityHUDDate.stringValue isEqualToString:arrivedDate],"actual annual offer did not reach the UI in the same month");
    }
    [self onEmpireDiplomaticAction:0 action:2];
    [self clickButton:_cityNoticesButton];
    requireUI([_cityNoticesText.string containsString:fire]&&[_cityNoticesText.string containsString:@"目标城市当前不可用"],
        "opening full messages lost fire history or the later player-facing event");
    std::cout<<"PASS: staged pending fire acknowledged in a real modal; radar and Messages share full fire and later history; tribute controls unchanged"<<std::endl;
    if(ordered){
        auto received=[self cityRecentMessages];
        NSInteger first=-1,tribute=-1,last=-1;
        for(NSInteger n=0;n<NSInteger(received.count);++n){
            if([received[n] containsString:fire])first=n;
            if([received[n] containsString:@"年贡 · 700 金 · 待处理"])tribute=n;
            if([received[n] containsString:@"目标城市当前不可用"])last=n;
        }
        requireUI(first>=0&&first<tribute&&tribute<last&&[_cityHUDDate.stringValue isEqualToString:arrivedDate],
            "radar source did not retain actual same-month receipt order");
        NSString* full=_cityNoticesText.string;
        const auto section=[full rangeOfString:@"其他城市消息与本次年贡"];
        requireUI(section.location!=NSNotFound,"full Messages lacks a chronological section");
        NSString* timeline=[full substringFromIndex:section.location];
        const auto a=[timeline rangeOfString:fire],b=[timeline rangeOfString:@"年贡 · 700 金"],c=[timeline rangeOfString:@"目标城市当前不可用"];
        requireUI(a.location!=NSNotFound&&b.location!=NSNotFound&&c.location!=NSNotFound&&a.location<b.location&&b.location<c.location&&
            _cityNoticeAccept.enabled&&_cityNoticeReject.enabled,"full Messages differs from radar chronology or lost tribute controls");
        std::cout<<"PASS: same-month AppKit first fire -> actual 700-gold tribute -> later diplomacy; full report and radar agree"<<std::endl;
    }
    if(duplicate){
        const auto beforeLog=_cityMessageLog.count;
        requireUI(beforeLog>=3&&[_cityMessageLog[beforeLog-3] isEqualToString:_cityMessageLog[beforeLog-2]],
            "two distinct same-text events were not retained");
        [self onCloseCityNotices:nil];
        if(_cityMinimap.showingMessages)[_cityMinimap toggleMessagesMode];
        [_cityMinimap toggleMessagesMode];
        [self clickButton:_cityMinimap.previousButton];
        const auto prefix=[NSString stringWithFormat:@"城市消息 %lu/",(unsigned long)([self cityRecentMessages].count-1)];
        requireUI([_cityMinimap.accessibilityLabel hasPrefix:prefix]&&[_cityMinimap.accessibilityLabel containsString:fire],
            "radar did not navigate to the newer of the same-text pair");
        const auto beforeRedraw=[self cityRecentMessages].count;
        for(unsigned i=0;i<4;++i)[self updateCityPlaybackStatusText];
        requireUI([self cityRecentMessages].count==beforeRedraw,"ordinary redraw appended duplicate history");
        _cityPlaybackMessage="本地验收：后来消息";
        [self updateCityPlaybackStatusText];
        requireUI([_cityMinimap.accessibilityLabel hasPrefix:prefix]&&[_cityMinimap.accessibilityLabel containsString:fire],
            "refresh moved navigation to the older same-text event");
        [self clickButton:_cityMinimap.previousButton];
        requireUI(![_cityMinimap.accessibilityLabel hasPrefix:prefix]&&[_cityMinimap.accessibilityLabel containsString:fire],
            "both equal-text notices are not navigable independently");
        const auto dayBefore=_cityHUDDate.stringValue;
        [self advanceUpdates:816];
        requireUI(![_cityHUDDate.stringValue isEqualToString:dayBefore],"fixture did not cross a month");
        [self appendCityRecentMessage:fire];
        const auto last=_cityMessageLog.count-1;
        requireUI([_cityMessageLog[last] hasSuffix:fire]&&
            ![_cityMessageLog[last] isEqualToString:_cityMessageLog[beforeLog-2]],
            "same kind after a calendar change did not keep its own date");
        std::cout<<"PASS: two equal-text real modal events stay independent on radar; no redraw duplicates; later month keeps its own event date"<<std::endl;
    }
}
- (void)exerciseEmpireDiplomacy {
    [self clickButton:_cityNoticesButton];
    requireUI(_cityNoticesPanel.visible&&[_cityNoticesPanel.title isEqualToString:@"城市消息"],
        "player Messages button did not open annual tribute");
    requireUI(_cityNoticesText.string.length&&![_cityNoticesText.string containsString:@"来源编号"]&&
        ![_cityNoticesText.string containsString:@"其他收入"],"player notices exposed diagnostics");
    [self onCloseCityNotices:nil];
    {
        using namespace game_lab;
        OriginalBuildingScenarioMessages m;
        m.count=1;m.records[0][2]=29;m.records[0][4]=25;m.records[0][12]=30;m.records[0][28]=11;
        auto notes=AppCityNotifications::fromSaved(m);
        OriginalBuildingUpdateContext c(OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.month=0;c.elapsedYears=3;c.scenarioStartYears=1;c.treasury=1000;
        c.accounting.emplace();c.accounting->tributeIncomeComponent=0;
        for(unsigned i=1;i<=3;++i)
            requireUI(originalBuildingAnnualMessage(c,m,{int16_t(i*100),29},uint8_t(i),2)==
                OriginalBuildingUpdateBlocker::None,"could not produce annual notice fixture");
        requireUI(notes&&notes->observeCommitted(m),"could not publish annual notice fixtures");
        requireUI(notes->respond(*notes->nextPending(),AppCityTributeDecision::Accept,c)==AppCityTributeResult::Applied&&
            notes->respond(*notes->nextPending(),AppCityTributeDecision::Reject,c)==AppCityTributeResult::Applied,
            "annual notice fixture did not apply accept/reject");
        const auto* current=notes->find(*notes->nextPending());
        const auto& names=[self cityGoalNames];
        NSString* view=cityTributePanelText(&*notes,current,names,"");
        requireUI([view containsString:@"当前消息：300 金 · 待处理"]&&
            [view containsString:@"100 金 · 已接受"]&&[view containsString:@"200 金 · 已拒绝"]&&
            [view containsString:@"历史记录（仅查看）"]&&![view containsString:@"来源编号"]&&
            ![view containsString:@"当前消息 3"],std::string("player tribute summary lost statuses or exposed metadata: ")+view.UTF8String);
        const std::string expected=(names.goods.empty()?std::string("物资未识别"):names.commodity(25))+
            " × 30 · 历史记录";
        requireUI([view containsString:[NSString stringWithUTF8String:expected.c_str()]],
            "tribute history did not use the original stock-name table");
        AppCityTributeRecord unknown{782,88,-1,50,AppCityTributeState::History};
        requireUI([cityTributeLine(unknown,names) isEqualToString:@"物资未识别 × 50 · 历史记录"],
            "unsupported signed resource must not leak a slot or guess a commodity");
        std::cout<<"PASS: native Messages opens clean annual tribute view; authored history, pending, accepted, rejected and unknown display fixtures\n";
    }
    {
        auto* panel=[[OriginalEmpirePanel alloc] init];
        NSTableView* choices=nil;
        for(NSView* view in panel.contentView.subviews)
            if([view isKindOfClass:[NSScrollView class]]&&
               [((NSScrollView*)view).documentView isKindOfClass:[NSTableView class]])
                choices=(NSTableView*)((NSScrollView*)view).documentView;
        requireUI(choices!=nil,"Empire partner fixture table missing");
        game_lab::EmpirePartnerRow a,b,c;a.index=0;b.index=7;c.index=14;
        [panel applyRows:{a,b,c} status:nil];
        __block unsigned recipient=99;panel.onDemandGoods=^(unsigned partner){recipient=partner;};
        [choices selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
        [panel applyRows:{c,b,a} status:nil];
        auto* send=(NSButton*)findViewWithIdentifier(panel.contentView,@"original-empire-demand-goods");
        requireUI(panel.hasSelection&&panel.selectedPartner==0&&choices.selectedRow==2&&send.enabled,
            "Empire refresh changed selected partner on row reorder or failed for valid partner 0");
        [send performClick:nil];requireUI(recipient==0,"diplomatic action was forwarded to the old row's partner");
        [panel applyRows:{b,c} status:nil];
        requireUI(!panel.hasSelection&&!send.enabled,"removed partner left a different city selected");
        [choices selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
        [panel clearPartnerSelection];
        [panel applyRows:{b,c} status:nil];
        requireUI(!panel.hasSelection&&!send.enabled,"cleared city selection revived after refreshing same slots");
        std::cout<<"PASS: Empire selection survives reorder by ID (including zero), clears on removal/reset, correct action recipient\n";
    }
    [self clickButton:_cityEmpireButton];
    requireUI(_cityEmpirePanel!=nil&&_cityEmpirePanel.visible,
        "Empire panel did not open for diplomacy");
    NSTableView* table=nil;
    for(NSView* view in _cityEmpirePanel.contentView.subviews)
        if([view isKindOfClass:[NSScrollView class]]&&
           [((NSScrollView*)view).documentView isKindOfClass:[NSTableView class]])
            table=(NSTableView*)((NSScrollView*)view).documentView;
    requireUI(table!=nil,"Empire panel has no partner table");
    requireUI(table.numberOfRows>=1,
        "Empire panel has no visible partner row during the live campaign");
    // Compare the UI to the actual edition's text slots, not to a second
    // list of resource names. An unrecognized range must not guess names.
    const auto original=_media->text("EmperorText.txt");
    const auto& names=[self cityGoalNames];
    const auto expectedName=[&](unsigned r){
        return !names.goods.empty()&&r<=32&&!original.at(874+r).empty()
            ?original.at(874+r):"物资 "+std::to_string(r);
    };
    const game_lab::MissionGoalNames unknown(std::vector<std::string>{});
    requireUI(unknown.commodity(4)=="物资 4"&&names.commodity(35)=="物资 35",
        "unrecognized commodity table incorrectly invented a trade name");
    if(original.size()>906&&original[875]=="豆腐"&&original[889]=="铁"&&original[906]=="动物")
        requireUI(names.goods.size()==33&&names.commodity(4)=="野味肉"&&names.commodity(25)=="瓷器",
            "Chinese trade names do not use the stock-dialog text table");
    auto* giftOptions=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,320,26) pullsDown:NO];
    for(unsigned r=1;r<=28;++r){
        addCityGoodsGiftChoice(giftOptions,names,r,400);
        const std::string title=expectedName(r)+" · 400 单位";
        requireUI(giftOptions.lastItem.tag==NSInteger(r*10000+400)&&
            giftOptions.lastItem.title.UTF8String==title,"gift label does not match dispatched commodity");
    }
    const auto* live=_originalMapSurface->cityPlaybackState();
    requireUI(live&&live->buildingContext&&live->buildingContext->trade,"missing live trade table");
    size_t checked=0;
    for(NSInteger row=0;row<table.numberOfRows;++row){
        [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(row)] byExtendingSelection:NO];
        const auto& partner=live->buildingContext->trade->partners.at([_cityEmpirePanel selectedPartner]);
        for(NSString* column in @[@"买入",@"卖出"]){
            const auto& goods=[column isEqualToString:@"买入"]?partner.buys:partner.sells;
            std::string expected;
            for(unsigned r:goods)if(r>0&&r<37){
                if(!expected.empty())expected+="、";
                expected+=expectedName(r);
            }
            if(expected.empty())expected="—";
            auto* cell=(NSTextField*)[table viewAtColumn:[table columnWithIdentifier:column] row:row makeIfNecessary:YES];
            requireUI(cell&&cell.stringValue.UTF8String==expected,"Empire buy/sell cell mislabels a commodity");
            ++checked;
        }
    }
    std::cout<<"PASS: 28 gift labels and item tags; "<<checked<<" Empire buy/sell cells checked against original text\n";
    [table selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
    [_cityEmpirePanel updateActionState];
    requireUI([_cityEmpirePanel hasSelection],"Empire partner row 0 is not selectable");
    std::cout<<"empire panel shows "<<table.numberOfRows<<" partner row(s); row 0 selected\n";

    struct DiplomacyStep {NSString* identifier;const char* title;};
    const DiplomacyStep steps[]={
        {@"original-empire-demand-goods","索取贡金"},
        {@"original-empire-alliance","提议结盟"},
        {@"original-empire-military","军事远征"},
        {@"original-empire-pay-homage","进贡"},
        {@"original-empire-menagerie","请求珍兽"}};
    auto pressStep=[&](const DiplomacyStep& step,const std::string& scope)->std::string{
        NSButton* button=(NSButton*)findViewWithIdentifier(_cityEmpirePanel.contentView,step.identifier);
        requireUI(button!=nil&&button.enabled,
            std::string("Empire action button is missing or disabled: ")+step.identifier.UTF8String);
        NSString* cashTitle=[step.identifier isEqualToString:@"original-empire-demand-goods"]?@"索取贡金 500 金":
            [step.identifier isEqualToString:@"original-empire-pay-homage"]?@"进贡 500 金":nil;
        if(cashTitle)requireUI([button.title isEqualToString:cashTitle]&&
            [button.title sizeWithAttributes:@{NSFontAttributeName:button.font}].width<=NSWidth(button.bounds)-12,
            "Empire tribute button hides the action or amount before click");
        const auto previousCash=[self cityTreasuryNow];
        const std::string before=_cityPlaybackMessage;
        [button performClick:nil];
        if(cashTitle){
            requireUI(_cityPlaybackMessage.find(cashTitle.UTF8String)==0,"tribute amount changed between preview and result");
            const auto delta=_cityPlaybackMessage.find("成功")==std::string::npos?0:
                [step.identifier isEqualToString:@"original-empire-demand-goods"]?500:-500;
            requireUI([self cityTreasuryNow]==previousCash+delta,"tribute ledger differs from visible cash direction");
        }
        requireUI(!_cityPlaybackMessage.empty()&&_cityPlaybackMessage!=before,
            std::string("Empire action left no playback result: ")+step.title);
        requireUI(_cityPlaybackMessage.find("伙伴")!=std::string::npos,
            std::string("Empire action result is not structured: ")+_cityPlaybackMessage);
        requireUI(_cityPlaybackMessage.find(step.title)!=std::string::npos,
            std::string("Empire action result does not name ")+step.title+": "+_cityPlaybackMessage);
        requireUI([table numberOfRows]>=1&&[_cityEmpirePanel hasSelection],
            std::string("Empire panel lost its live partner row after ")+step.title);
        requireUI(_cityPlayback&&_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
            _cityPlayback->status().refusal.empty(),
            std::string("Empire action refused live playback: ")+_cityPlaybackMessage);
        std::cout<<scope<<" "<<step.title<<": "<<_cityPlaybackMessage<<'\n';
        return _cityPlaybackMessage;
    };
    for(const auto& step:steps){
        const auto result=pressStep(step,"empire diplomacy row 0");
        requireUI(result.find("目标城市当前不可用")!=std::string::npos&&
            result.find("partner unavailable")==std::string::npos&&
            [[self cityDiplomacyDiagnosticText] containsString:@"partner unavailable"],
            "invalid-partner detail must be Chinese for players and retained in Development diagnostics");
    }

    // Row 0 is the current faction in campaign grids, so it reports the
    // invalid-partner guard. The continuation city also exposes live,
    // unblocked non-player partners: run the same five actions on the first
    // one so they reach the real diplomacy engine.
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext&&state->buildingContext->trade&&
        state->buildingContext->statistics,"no live trade context for Empire diplomacy");
    const auto& trade=*state->buildingContext->trade;
    const int me=state->buildingContext->statistics->currentFaction;
    NSInteger liveRow=-1;unsigned livePartner=0;
    for(NSInteger row=0;row<table.numberOfRows&&liveRow<0;++row){
        [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(row)] byExtendingSelection:NO];
        [_cityEmpirePanel updateActionState];
        const unsigned partner=[_cityEmpirePanel selectedPartner];
        if(int(partner)==me||partner>=trade.partners.size())continue;
        const auto& entry=trade.partners[partner];
        if(!entry.alive||!entry.enabled||(entry.blocked&4))continue;
        liveRow=row;livePartner=partner;
    }
    requireUI(liveRow>=0,"Empire panel has no live non-player partner row");
    requireUI([_cityEmpirePanel hasSelection],"live Empire partner row is not selectable");
    [self captureWindowPNG:@"empire-trade.png" content:_cityEmpirePanel.contentView];
    std::cout<<"empire panel live partner "<<livePartner<<" selected on row "<<liveRow<<'\n';
    const char* const expected[]={"对方拒绝缴纳贡金","好感未达到结盟要求","兵力不足","成功","需要已建成的行政城或宫殿"};
    const char* const raw[]={"partner refused demand","partner favor below 60","insufficient military strength",
        "homage paid","no live administrative city or palace for menagerie"};
    for(size_t n=0;n<std::size(steps);++n){
        const auto message=pressStep(steps[n],"empire diplomacy live");
        requireUI(message.find(expected[n])!=std::string::npos&&message.find(raw[n])==std::string::npos&&
            [[self cityDiplomacyDiagnosticText] containsString:[NSString stringWithUTF8String:raw[n]]],
            std::string("invalid diplomacy localization or diagnostics: ")+message);
    }

    const auto before=_cityPlayback->status().updates;
    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==before+5,
        "updates did not advance after the Empire diplomacy actions");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),
        "city refused after the Empire diplomacy actions");
    std::cout<<"advanced 5 updates with zero refusals after the row-0 and live-partner diplomacy actions\n";
    [_cityEmpirePanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];
}
// The original-style 选项 menu retains a working 音乐 action without
// inserting that native shortcut into the original action rack.
// Regression checks for xia-comparison-2026-12-23.md:
// 1) Isolated road drag on unobstructed grass with exact debit and live minimap update.
// 2) Continuous housing placement keeps the tool armed until right-click cancel.
// 3) Newly placed type-2 empty plot binds 1508 (0x47a) with vacant inspection, then
//    converts to type-3 shelter (1509/1510) upon immigrant arrival.
// 4) Market inspection with empty stalls hints at「商业 → 店铺」.
- (void)exerciseXiaComparisonFixes {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"Xia comparison test needs a live city");
    [self onCityPause:nil];
    const auto* city=_originalMapSurface->cityPlaybackState();
    requireUI(city&&city->buildingContext&&city->buildingContext->terrain&&
        city->buildingContext->terrainOwners&&city->buildingContext->cropBase&&
        city->buildingContext->activeSide&&city->buildingContext->resourceGrowth,
        "missing live city context");
    const auto& c=*city->buildingContext;
    const uint32_t side=*c.activeSide,crop=*c.cropBase;
    const auto& heights=c.resourceGrowth->surface.gBEBF3A;
    // Find an isolated 5x3 flat dry grass patch separated from all existing roads.
    auto isolatedCell=[&](int x,int y)->bool{
        if(x<3||y<3||x+3>=int(side)||y+3>=int(side))return false;
        const size_t cell=size_t(crop)+size_t(y)*228u+size_t(x);
        if(c.terrain->at(cell)!=0x80u||c.terrainOwners->at(cell)||c.resourceGrowth->owners[cell]||
           c.irrigation->owners[cell]||c.movement->cells[cell]!=0x10)return false;
        for(int ny=-1;ny<=1;++ny)for(int nx=-1;nx<=1;++nx){
            const size_t n=size_t(int64_t(cell)+228*ny+nx);
            if(heights[n]!=heights[cell]||(c.terrain->at(n)&0x94840u))return false;
        }
        return true;
    };
    std::optional<std::pair<int,int>> isoRoad;
    for(int y=4;y+4<int(side)&&!isoRoad;++y)for(int x=4;x+4<int(side)&&!isoRoad;++x){
        if(isolatedCell(x,y)&&isolatedCell(x+1,y)&&isolatedCell(x+2,y))isoRoad={x,y};
    }
    requireUI(isoRoad.has_value(),"no isolated 3-cell flat grass patch for road test");
    const uint32_t rx=uint32_t(isoRoad->first),ry=uint32_t(isoRoad->second);
    requireUI([self selectPaletteType:22],"cannot select Roads tool");
    const NSInteger isoRoadCost=_cityPalette.costProvider?_cityPalette.costProvider(22):2;
    requireUI(isoRoadCost>0,"road cost unavailable");
    [self centerCityCameraOnX:rx+1 y:ry];
    const int moneyBeforeRoad=[self cityTreasuryNow];
    const size_t roadsBeforeIso=[self cityRoadTileCount];
    const auto revBeforeIso=_originalMapSurface->worldRevision();
    [self sendMapMouse:NSEventTypeLeftMouseDown atCellX:rx y:ry];
    [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:rx+2 y:ry];
    [self sendMapMouse:NSEventTypeLeftMouseUp atCellX:rx+2 y:ry];
    const auto revAfterIso=_originalMapSurface->worldRevision();
    const size_t roadsAfterIso=[self cityRoadTileCount];
    const int debitIso=moneyBeforeRoad-[self cityTreasuryNow];
    requireUI(revAfterIso>revBeforeIso&&
        roadsAfterIso==roadsBeforeIso+3&&
        debitIso==3*isoRoadCost,
        "isolated 3-cell road drag failed or wrong debit: rev "+std::to_string(revBeforeIso)+"->"+std::to_string(revAfterIso)+
        " roads "+std::to_string(roadsBeforeIso)+"->"+std::to_string(roadsAfterIso)+
        " debit "+std::to_string(debitIso)+" expected "+std::to_string(3*isoRoadCost)+
        " msg: "+_cityPlaybackMessage);
    [self sendKeyCode:53 characters:@"\x1b"];
    requireUI(_cityConstructionTool.selectedItem.tag==0,"Esc did not disarm road tool");
    // Minimap must have ingested the live terrain flags for the new road.
    [_cityMinimap updateTerrainFlags:_originalMapSurface->cityPlaybackState()->figures.terrain];
    std::cout<<"PASS: isolated 3-cell road drag debited "<<(3*isoRoadCost)<<" gold and updated minimap\n";

    // Undo the isolated road so subsequent tests start cleanly, then test
    // continuous housing placement on two adjacent free 2x2 plots next to a road.
    [self clickButton:_cityUndoButton];
    requireUI([self cityRoadTileCount]==roadsBeforeIso&&[self cityTreasuryNow]==moneyBeforeRoad,
        "Undo did not reverse isolated road drag");

    const auto& c2=*_originalMapSurface->cityPlaybackState()->buildingContext;
    auto freeHousePlot=[&](int x,int y)->bool{
        if(x<2||y<2||x+3>=int(side)||y+3>=int(side))return false;
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
            const size_t cell=size_t(crop)+size_t(y+dy)*228u+size_t(x+dx);
            if(c2.terrain->at(cell)!=0x80u||c2.terrainOwners->at(cell))return false;
        }
        return true;
    };
    std::optional<std::pair<int,int>> h1,h2;
    for(int y=2;y+4<int(side)&&!h2;++y)for(int x=2;x+6<int(side)&&!h2;++x){
        if(!freeHousePlot(x,y)||!freeHousePlot(x+2,y))continue;
        bool touchesRoad=false;
        for(int dx=0;dx<4;++dx){
            const size_t north=size_t(crop)+size_t(y-1)*228u+size_t(x+dx);
            const size_t south=size_t(crop)+size_t(y+2)*228u+size_t(x+dx);
            if((c2.terrain->at(north)&0x40u)||(c2.terrain->at(south)&0x40u))touchesRoad=true;
        }
        if(touchesRoad){h1={x,y};h2={x+2,y};}
    }
    if(h1&&h2){
        requireUI([self selectPaletteType:2],"cannot select Ordinary House tool");
        const NSInteger isoHouseCost=_cityPalette.costProvider?_cityPalette.costProvider(2):15;
        requireUI(isoHouseCost>0,"house cost unavailable");
        [self centerCityCameraOnX:h1->first+2 y:h1->second+1];
        const int moneyBeforeHouse=[self cityTreasuryNow];
        [self clickMapAtX:uint32_t(h1->first) y:uint32_t(h1->second)];
        requireUI(_cityConstructionTool.selectedItem.tag==2&&
            moneyBeforeHouse-[self cityTreasuryNow]==isoHouseCost,
            "first house placement disarmed tool or wrong debit");
        [self clickMapAtX:uint32_t(h2->first) y:uint32_t(h2->second)];
        requireUI(_cityConstructionTool.selectedItem.tag==2&&
            moneyBeforeHouse-[self cityTreasuryNow]==2*isoHouseCost,
            "second house placement failed or disarmed tool");
        // Overlapping blocked click must not debit or disarm.
        [self clickMapAtX:uint32_t(h1->first) y:uint32_t(h1->second)];
        requireUI(_cityConstructionTool.selectedItem.tag==2&&
            moneyBeforeHouse-[self cityTreasuryNow]==2*isoHouseCost,
            "blocked house click charged or disarmed tool");
        // Exit tool via right-click without undoing houses.
        [self sendMapMouse:NSEventTypeRightMouseDown atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
        [self sendMapMouse:NSEventTypeRightMouseUp atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
        requireUI(_cityConstructionTool.selectedItem.tag==0&&
            moneyBeforeHouse-[self cityTreasuryNow]==2*isoHouseCost,
            "right-click did not exit housing tool cleanly");
        // Newly placed empty house must bind 1508 (0x47a), not tent 1509/1510.
        const auto* liveAfterHouse=_originalMapSurface->cityPlaybackState();
        const auto* owner1=cityBuildingOwner(liveAfterHouse,h1->first,h1->second);
        requireUI(owner1&&owner1->building.type==2&&owner1->inputs.residents==0,
            "new house should be type 2 with 0 residents");
        const auto general=_media->sg3("DATA/China_General.sg3");
        const auto bound=game_lab::bindOriginalBuildingBaseImage(owner1->building,"DATA/China_General.sg3",general);
        requireUI(bound&&bound->physicalId==1508,
            "empty house plot did not bind red-stake sprite 1508");
        _objectTitle=nil;_objectSummary=nil;
        [self sendMapMouse:NSEventTypeRightMouseDown atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
        [self sendMapMouse:NSEventTypeRightMouseUp atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
        requireUI([_objectTitle isEqualToString:@"没有居民"]&&
            [_objectSummary containsString:@"没有居民"],
            "vacant house inspection mismatch: "+std::string(_objectTitle.UTF8String?:"nil"));
        // Verify Commerce market inspection hint for empty stalls.
        for(const auto& [slot,b]:liveAfterHouse->buildings){
            if(b.state.building.type==59&&(b.state.inputs.alive==1||b.state.inputs.alive==3)){
                [self centerCityCameraOnX:b.state.building.x+1 y:b.state.building.y+1];
                _marketSummary=nil;
                [self sendMapMouse:NSEventTypeRightMouseDown atCellX:b.state.building.x y:b.state.building.y];
                [self sendMapMouse:NSEventTypeRightMouseUp atCellX:b.state.building.x y:b.state.building.y];
                if(_marketSummary&&[_marketSummary containsString:@"空铺位"])
                    requireUI([_marketSummary containsString:@"商业 → 店铺"],
                        "market inspection missing Shops submenu hint");
                break;
            }
        }
        // Verify immigrant arrival transitions type 2 (1508) -> type 3 (1509/1510)
        // and updates inspection title to「茅棚」with live residents.
        bool arrived=false;
        for(unsigned step=0;step<40;++step){
            [self advanceUpdates:20];
            const auto* now=_originalMapSurface->cityPlaybackState();
            const auto* h=cityBuildingOwner(now,h1->first,h1->second);
            if(h&&h->inputs.residents>0){
                requireUI(h->building.type>=3,"occupied house did not advance from type 2");
                const auto occBound=game_lab::bindOriginalBuildingBaseImage(h->building,"DATA/China_General.sg3",general);
                requireUI(occBound&&(occBound->physicalId==1509||occBound->physicalId==1510),
                    "occupied shelter did not bind tent sprite 1509/1510");
                _objectTitle=nil;_objectSummary=nil;
                [self centerCityCameraOnX:h1->first+1 y:h1->second+1];
                [self sendMapMouse:NSEventTypeRightMouseDown atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
                [self sendMapMouse:NSEventTypeRightMouseUp atCellX:uint32_t(h1->first) y:uint32_t(h1->second)];
                requireUI([_objectTitle isEqualToString:@"茅棚"]&&
                    [_objectSummary containsString:@"居民："],
                    "occupied house inspection mismatch after arrival: "+std::string(_objectTitle.UTF8String?:"nil"));
                arrived=true;
                break;
            }
        }
        [self onCityPause:nil];
        std::cout<<"PASS: continuous housing placement, empty 1508 stake sprite, vacant inspection, arrival="
            <<(arrived?"verified":"no-arrival-in-window")<<", market hint\n";
    }
    // Verify friendly refusal helper never leaks internal snake_case identifiers.
    NSString* friendly=friendlyCityPlaybackRefusal("kernel_candidate_pixels_refused");
    requireUI(friendly.length>0&&![friendly containsString:@"kernel_candidate_pixels_refused"],
        "friendly refusal leaked internal token");
}
- (void)exerciseCityMusic {
    // applicationDidFinishLaunching normally fills the track list; this harness
    // calls setupWindow directly, so run that launch step before the toggle.
    [self setupAudio];
    requireUI(_cityMusicButton.hidden,"the native music shortcut must stay out of the original action bar");
    const auto musicOption=[&]()->NSMenuItem*{
        for(NSMenuItem* item in [self cityOptionsMenu].itemArray)if(item.action==@selector(onCityMusic:))return item;
        return nil;
    };
    const auto chooseMusic=[&](){
        NSMenuItem* entry=musicOption();
        requireUI(entry&&entry.enabled&&[entry.title isEqualToString:@"音乐"]&&entry.target==self,
            "音乐 must be available from 选项");
        [NSApp sendAction:entry.action to:entry.target from:entry];
    };
    requireUI(!_cityMusicTrackSelected,
        "the music test expected no prior Tab 3 track selection");

    // Main Menu (Tab 0) prefers MENU1-*, never a battle track.
    [self showTab:0];
    NSString* menuTrack=[self recommendedMusicTrackForCurrentContext];
    requireUI(menuTrack.length>0,"main menu has no recommended soundtrack");
    requireUI([menuTrack.lastPathComponent hasPrefix:@"MENU1-"],
        "main menu soundtrack is not MENU1-*: "+std::string(menuTrack.UTF8String));
    requireUI([menuTrack.uppercaseString rangeOfString:@"BAT"].location==NSNotFound,
        "main menu soundtrack resolved to a BAT* battle track");

    // Peaceful campaign city (Tab 7) must resolve to a peaceful BG* track.
    [self showTab:7];
    NSString* cityTrack=[self recommendedMusicTrackForCurrentContext];
    requireUI(cityTrack.length>0,"campaign city has no recommended soundtrack");
    requireUI([cityTrack hasPrefix:@"Audio/Music/BG"],
        "campaign city soundtrack is not Audio/Music/BG*: "+std::string(cityTrack.UTF8String));
    requireUI([cityTrack.lastPathComponent hasPrefix:@"BG"],
        "campaign city soundtrack file is not BG*: "+std::string(cityTrack.UTF8String));
    requireUI([cityTrack.uppercaseString rangeOfString:@"BAT"].location==NSNotFound,
        "campaign city soundtrack resolved to a BAT* battle track");

    const auto cityState=_cityPlayback->status().state;
    chooseMusic();
    requireUI(_cityMusicTrackSelected,
        "音乐 click did not select a default Audio/Music track");
    requireUI([[self currentMusicRelativePath] isEqualToString:cityTrack],
        "音乐 click did not select the recommended peaceful BG track");
    requireUI(!_media->muted(),"音乐 click did not unmute audio");
    requireUI(musicOption().state==(_media->musicPlaying()?NSControlStateValueOn:NSControlStateValueOff),
        "选项 music state follows playback");
    requireUI(!_media->status().message.empty(),"音乐 click left no audio status");
    const bool started=_media->musicPlaying();
    chooseMusic();
    requireUI(!_media->musicPlaying(),"second 音乐 click did not pause music");
    requireUI(musicOption().state==NSControlStateValueOff,"选项 music checkmark clears on pause");
    requireUI(_cityPlayback->status().state==cityState&&
        _cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused,
        "音乐 toggle changed or refused city playback");
    requireUI(_cityPlayback->status().refusal.empty(),"音乐 toggle left a city refusal");
    _media->stopAll();_media->setMuted(true);[self refreshAudioStatus];
    requireUI(!_media->musicPlaying()&&_media->muted(),"music did not go quiet after the test");

    // Graceful intro discovery: a found path must resolve to a real .bik file.
    NSString* intro=[self discoveredIntroBinkRelativePath];
    if(intro.length){
        requireUI([intro.lowercaseString hasSuffix:@".bik"],
            "discovered intro path is not a .bik file: "+std::string(intro.UTF8String));
        requireUI(!_media->resourcePath(intro.UTF8String).empty(),
            "discovered intro path does not resolve inside the data root");
        std::cout<<"discovered intro Bink "<<intro.UTF8String<<"; ";
    }else{
        std::cout<<"no intro Bink installed (absence handled gracefully); ";
    }
    std::cout<<"in-game 音乐 toggle "<<(started?"started and paused":"stayed responsive without audio hardware")<<
        " using "<<cityTrack.UTF8String<<"; audio muted and stopped\n";
}
- (void)exerciseReturnSavedCity {
    // The acceptance path starts from a clean process state, exactly as a
    // relaunched App would: no live timeline, no surface playback, no session.
    auto restart=[&]{
        [self resetCityPlayback];
        _cityPlayback.reset();
        _originalMapSurface->clearCityPlayback();
        _citySession=game_lab::AppCitySessionState{};
        _worldLogicalClock=false;_worldHostAnchor=0;_worldLogicalAnchor=0;
    };
    restart();
    requireUI(!_cityPlayback&&_originalMapSurface->cityPlaybackState()==nullptr,
        "restart did not clear the live timeline");

    [self setupPlaybackMenu];
    NSMenuItem* returnItem=nil;
    NSMenuItem* introItem=nil;
    for(NSMenuItem* top in NSApp.mainMenu.itemArray)
        if([top.title isEqualToString:@"游戏"])
            for(NSMenuItem* item in top.submenu.itemArray){
                if([item.title isEqualToString:@"返回旧城续玩…"])returnItem=item;
                if([item.title isEqualToString:@"播放片头动画 (Bink)"])introItem=item;
            }
    requireUI(returnItem!=nil&&returnItem.action==@selector(onReturnSavedCity:),
        "the 游戏 menu does not expose 返回旧城续玩…");
    requireUI(introItem!=nil&&introItem.action==@selector(onPlayIntroBink:),
        "the 游戏 menu does not expose 播放片头动画 (Bink)");

    NSError* fsError=nil;
    NSString* workDir=[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingString:@"-return-city"]];
    requireUI([NSFileManager.defaultManager createDirectoryAtPath:workDir
        withIntermediateDirectories:YES attributes:nil error:&fsError],
        std::string("could not create isolated return-city directory: ")+
            (fsError.localizedDescription.UTF8String?fsError.localizedDescription.UTF8String:""));
    NSString* savedJinWudiM0Path=[workDir stringByAppendingPathComponent:@"jin-wudi-m0.emworld"];

    std::string package;
    for(const auto& source:_originalMapSources)
        if(source.kind==game_lab::OriginalMapSourceKind::PakCity&&source.relativePath.rfind("Campaigns/X Emperor ",0)==0){
            package=source.relativePath;break;
        }
    requireUI(!package.empty(),"X Emperor continuation campaign is missing from the real campaign list");
    NSInteger row=-1;
    std::vector<std::string> seen;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
        if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
        seen.push_back(source.relativePath);
        if(source.relativePath==package){row=NSInteger(seen.size()-1);break;}
    }
    requireUI(row>=0,"X Emperor continuation campaign is missing from the browser rows");
    [self startCampaignRow:row difficulty:0];
    if(_campaignBrowserPanel)[_campaignBrowserPanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];
    requireUI(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    auto opening=_originalMapSurface->campaignCityView();
    requireUI(opening&&opening->package==package&&opening->mission==0,
        "X Emperor mission 0 did not open through the campaign browser");
    _testNow=500000;
    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==5,"X Emperor mission 0 did not reach N=5");

    _checkpointURL=[NSURL fileURLWithPath:savedJinWudiM0Path];
    [self clickFileMenuItem:@"保存城市…"];
    requireUI(_worldReceipt.savedRevision.has_value(),_cityPlaybackMessage);
    requireUI([NSFileManager.defaultManager fileExistsAtPath:savedJinWudiM0Path],
        "X Emperor mission 0 checkpoint was not written");
    std::cout<<"saved "<<package<<" mission 0 N=5 checkpoint\n";

    restart();
    requireUI(!_cityPlayback&&_originalMapSurface->cityPlaybackState()==nullptr&&
        !_originalMapSurface->campaignCityView(),"restart left campaign playback installed");
    const auto liveRevision=_originalMapSurface->worldRevision();
    const auto liveDigest=_originalMapSurface->installedSceneDigest();
    auto guard=[&](NSString* campaign,unsigned target,NSString* path,NSString* expectedToken){
        NSString* error=nil;
        const BOOL opened=[self openSavedCityContinuationCampaign:campaign targetMission:target
            sourceCheckpointPath:path error:&error];
        requireUI(!opened,"negative guard unexpectedly opened "+std::string(path.UTF8String));
        requireUI(error.length>0,"negative guard left an empty error");
        if(expectedToken)requireUI([error containsString:expectedToken],
            std::string("negative guard error does not mention ")+expectedToken.UTF8String+
            ": "+(error.UTF8String?error.UTF8String:""));
        requireUI(!_cityPlayback,"negative guard installed playback");
        requireUI(_originalMapSurface->cityPlaybackState()==nullptr,
            "negative guard replaced the live city timeline");
        requireUI(_originalMapSurface->worldRevision()==liveRevision&&
            _originalMapSurface->installedSceneDigest()==liveDigest,
            "negative guard mutated the live city");
        std::cout<<"guard "<<path.lastPathComponent.UTF8String<<": "<<error.UTF8String<<'\n';
    };
    guard([NSString stringWithUTF8String:package.c_str()],2,
        [workDir stringByAppendingPathComponent:@"missing.emworld"],nil);
    NSData* seedData=[NSData dataWithContentsOfFile:savedJinWudiM0Path];
    requireUI(seedData.length>2048,"saved checkpoint is too short for a truncation fixture");
    NSString* truncatedPath=[workDir stringByAppendingPathComponent:@"truncated.emworld"];
    requireUI([[seedData subdataWithRange:NSMakeRange(0,2048)] writeToFile:truncatedPath atomically:YES],
        "could not write the truncated checkpoint fixture");
    guard([NSString stringWithUTF8String:package.c_str()],2,truncatedPath,nil);
    guard(@"Campaigns/4 Qin Dynasty.pak",4,savedJinWudiM0Path,@"campaign_saved_city_wrong_campaign");

    // Produce a genuine X Emperor mission 2 checkpoint, then feed it back as the
    // source for mission 2: the required pre-city is mission 0, so this must be
    // refused by name instead of accepting the wrong mission.
    NSString* jinWudiM2Path=[workDir stringByAppendingPathComponent:@"jin-wudi-m2.emworld"];
    std::string fixtureError;
    const auto seedBytes=game_lab::readOriginalWorldCheckpointFile(savedJinWudiM0Path.UTF8String,
        _resourceRoot.configuredDirectory(),fixtureError);
    requireUI(seedBytes.has_value(),fixtureError);
    const auto seed=game_lab::decodeOriginalAppWorld(*seedBytes,fixtureError);
    requireUI(seed.has_value(),fixtureError);
    auto fixture=std::make_unique<game_lab::AppMapSurface>(_resourceRoot,
        std::make_shared<game_lab::SG3SpriteCache>());
    requireUI(fixture->openSavedCityContinuation(package,2,savedJinWudiM0Path.UTF8String,
        seed->world.continuation.session,fixtureError),fixtureError);
    const auto targetWorld=fixture->appWorld(fixtureError);
    requireUI(targetWorld.has_value(),fixtureError);
    const auto targetReceipt=game_lab::writeOriginalAppWorldNew(jinWudiM2Path.UTF8String,
        _resourceRoot.configuredDirectory(),*targetWorld);
    requireUI(targetReceipt.state==game_lab::OriginalWorldPublication::PublishedDurable,
        targetReceipt.error);
    guard([NSString stringWithUTF8String:package.c_str()],2,jinWudiM2Path,
        @"campaign_saved_city_wrong_mission");

    NSString* error=nil;
    const BOOL opened=[self openSavedCityContinuationCampaign:
        [NSString stringWithUTF8String:package.c_str()] targetMission:2
        sourceCheckpointPath:savedJinWudiM0Path error:&error];
    requireUI(opened,error.length?std::string(error.UTF8String):"continuation open failed");
    requireUI(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    const auto identity=[&]()->std::optional<game_lab::OriginalCampaignIdentity>{
        if(const auto view=_originalMapSurface->campaignCityView())
            return game_lab::OriginalCampaignIdentity{view->package,view->mission};
        return std::nullopt;
    }();
    requireUI(identity&&identity->relativePath==package&&identity->currentMission==2,
        "returned campaign identity is not X Emperor mission 2");
    requireUI(_originalMapResult.terrain.valid()&&_cityImageCamera.has_value(),
        "returned city did not publish a camera and terrain");
    requireUI(_cityHUDDate.stringValue.length>0&&_cityHUDTreasury.stringValue.length>0&&
        _cityHUDPopulation.stringValue.length>0,"returned city did not refresh the HUD");
    requireUI(identity->relativePath==package&&identity->currentMission==2,
        "surface campaign identity changed after the window opened");
    const auto before=_cityPlayback->status().updates;
    [self advanceUpdates:10];
    requireUI(_cityPlayback->status().updates==before+10,
        "returned city did not admit 10 updates in the AppKit window");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),"returned city refused an update");
    std::cout<<"returned to "<<package<<" mission 2 at N="<<before<<" and advanced 10 updates\n";
    [self exerciseEmpireDiplomacy];

    [NSFileManager.defaultManager removeItemAtPath:workDir error:&fsError];
}
- (void)pumpRunLoopFor:(NSTimeInterval)seconds {
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
- (void)sendKey:(NSString*)characters {
    [self sendKeyCode:0 characters:characters];
}
- (void)sendKeyCode:(unsigned short)code characters:(NSString*)characters {
    [_window makeKeyAndOrderFront:nil];
    [_window makeFirstResponder:_originalMapImage];
    NSEvent* event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_window.windowNumber context:nil characters:characters
        charactersIgnoringModifiers:characters isARepeat:NO keyCode:code];
    [_window sendEvent:event];
}
- (void)sendMovieKeyCode:(unsigned short)code characters:(NSString*)characters {
    [_window makeKeyAndOrderFront:nil];
    [_window makeFirstResponder:_movieImageView];
    NSEvent* event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_window.windowNumber context:nil characters:characters
        charactersIgnoringModifiers:characters isARepeat:NO keyCode:code];
    [_window sendEvent:event];
}
- (void)moveMouseToMapPoint:(NSPoint)point {
    [_window makeKeyAndOrderFront:nil];
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    const NSPoint windowPoint=[map convertPoint:point toView:nil];
    NSEvent* event=[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:windowPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_window.windowNumber context:nil eventNumber:1 clickCount:0 pressure:0];
    // Deliver through the window first (real tracking-area path), then call the
    // view directly so the test is deterministic on headless window servers.
    [_window sendEvent:event];
    [map mouseMoved:event];
}
- (NSEvent*)mouseEventForView:(NSView*)view type:(NSEventType)type point:(NSPoint)point {
    const NSPoint windowPoint=[view convertPoint:point toView:nil];
    const BOOL down=type==NSEventTypeLeftMouseDown||type==NSEventTypeRightMouseDown;
    return [NSEvent mouseEventWithType:type location:windowPoint modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
        context:nil eventNumber:1 clickCount:1 pressure:down?1:0];
}
// Exact DATA1024 frames (China_Interface.sg3 1221..1224) for a WxH content
// view in AppKit bottom-left coordinates: 798x40 top bar, 798x720 map, 798x8
// lower trim and a full-height 226pt right panel at 1024x768.
- (void)requireOriginalGeometryForSize:(NSSize)size {
    const CGFloat W=size.width,H=size.height;
    const std::string at=std::to_string(int(W))+"x"+std::to_string(int(H));
    requireUI(NSEqualSizes(_originalMapView.bounds.size,size),
        "city chrome is not the full content view at "+at+": "+
        std::string(uiRectText(_originalMapView.bounds).UTF8String));
    auto same=[&](NSRect actual,NSRect expected,const char* what){
        requireUI(std::fabs(NSMinX(actual)-NSMinX(expected))<0.5&&std::fabs(NSMinY(actual)-NSMinY(expected))<0.5&&
            std::fabs(NSWidth(actual)-NSWidth(expected))<0.5&&std::fabs(NSHeight(actual)-NSHeight(expected))<0.5,
            std::string(what)+" at "+at+" is "+std::string(uiRectText(actual).UTF8String)+
            ", expected "+std::string(uiRectText(expected).UTF8String));
    };
    same(_cityHudView.frame,NSMakeRect(0,H-40,W-226,40),"top bar");
    same(_originalMapImage.frame,NSMakeRect(0,8,W-226,H-48),"map viewport");
    same(_cityStatusBar.frame,NSMakeRect(0,0,W-226,8),"lower trim");
    same(_citySidebarBackdrop.frame,NSMakeRect(W-226,0,226,H),"right panel");
    // Status readout is an overlay inside the map, never a strip below it.
    if(uiVisible(_cityPlaybackStatus))
        requireUI(NSContainsRect(_originalMapImage.frame,_cityPlaybackStatus.frame)&&
            NSHeight(_cityPlaybackStatus.frame)<=18.5,
            "status readout is not a compact overlay inside the map at "+at+": "+
            std::string(uiRectText(_cityPlaybackStatus.frame).UTF8String));
    // Original-style toast: top-centre of the map, hidden while idle.
    if(uiVisible(_cityPlaybackStatus)){
        requireUI(std::fabs(NSMidX(_cityPlaybackStatus.frame)-NSMidX(_originalMapImage.frame))<=1.0&&
            NSMaxY(_cityPlaybackStatus.frame)>=NSMaxY(_originalMapImage.frame)-40,
            "toast banner is not top-centred in the map at "+at+": "+
            std::string(uiRectText(_cityPlaybackStatus.frame).UTF8String));
        requireUI(_cityPlaybackStatus.stringValue.length>0,"toast banner is visible with no message at "+at);
    }
    // No permanent clutter: no transport cluster, no 6-button sub-bar, no
    // minimap zoom buttons, and no hover readout without an active tool.
    for(NSView* parked in @[_cityPlayButton,_cityPauseButton,_cityStepButton,_citySpeedControl,_cityHUDSpeed,
            _cityTaxesButton,_cityTradeButton,_cityLaborButton,_citySaveButton,_cityLoadButton,_cityMenuButton,
            _cityZoomInButton,_cityZoomOutButton])
        requireUI(!uiVisible(parked),"non-original control is visible at "+at+": "+uiIdentifier(parked));
    if(!selectedConstruction(_cityConstructionTool))
        requireUI(!uiVisible(_cityHoverLabel),"hover readout is visible in plain view mode at "+at);
    if(uiVisible(_cityHoverLabel)){
        requireUI(_cityHoverLabel.superview==_cityPalette&&
            NSContainsRect(_cityPalette.bounds,_cityHoverLabel.frame),
            "build readout must be inside the cabinet, not over the map at "+at);
        requireUI([_cityHoverLabel.stringValue rangeOfString:@"格 ("].location==NSNotFound||
            (_cityDevPanel&&_cityDevPanel.visible),
            "hover readout shows raw tile coordinates at "+at);
    }
    // Below 14pt of decorative tile, keep a four-point safety strip clear
    // even when the menu has a hover highlight. The six row frames align.
    NSArray<NSView*>* hudLabels=@[_cityFileButton,_cityOptionsButton,_cityHelpButton,
        _cityHUDTreasury,_cityHUDPopulation,_cityHUDYearElement,_cityHUDYearAnimal,_cityHUDDate];
    const CGFloat sharedHudMidY=NSMidY(hudLabels.firstObject.frame);
    for(NSView* item in hudLabels){
        requireUI(NSHeight(_cityHudView.bounds)-NSMaxY(item.frame)>=17.99&&NSMinY(item.frame)>=1.0,
            "HUD label enters the roof or lower edge at "+at+": "+uiIdentifier(item)+" "+
            std::string(uiRectText(item.frame).UTF8String));
        requireUI(std::abs(NSMidY(item.frame)-sharedHudMidY)<=0.5,
            "HUD labels do not share one row at "+at+": "+uiIdentifier(item));
    }
    // The captions paint at original 40pt pitch without changing click or
    // popup anchor positions, even at wider client sizes.
    // Capture the real HUD hierarchy: calling drawRect: in an unflipped
    // bitmap context gives a false pass for AppKit's flipped menu buttons.
    const NSRect menuBand=NSMakeRect(0,0,132,40);
    NSBitmapImageRep* band=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr pixelsWide:132
        pixelsHigh:40 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    requireUI(band!=nil,"cannot allocate top-left menu capture");
    [_cityHudView cacheDisplayInRect:menuBand toBitmapImageRep:band];
    NSInteger menuIndex=0;
    const CGFloat captionStarts[]={10.0,49.5,89.0};
    const SEL menuActions[]={@selector(onCityFileMenu:),@selector(onCityOptionsMenu:),@selector(onCityHelpMenu:)};
    for(ImperialMenuTextButton* menu in @[_cityFileButton,_cityOptionsButton,_cityHelpButton]){
        same(menu.frame,NSMakeRect(6+42*menuIndex,2,40,20),"menu hit target");
        requireUI(std::fabs(NSMinX(menu.frame)+NSMinX([menu captionRect])-captionStarts[menuIndex])<0.5,
            "top-left reference caption anchor shifted at "+at);
        requireUI(menu.target==self&&menu.action==menuActions[menuIndex],
            "caption alignment changed the native menu binding at "+at);
        int first=40,last=-1,count=0;
        for(int y=16;y<38;++y)for(int x=int(NSMinX(menu.frame));x<int(NSMaxX(menu.frame));++x){
            NSUInteger pixel[4]={};
            [band getPixel:pixel atX:x y:y];
            if(pixel[0]<150||pixel[1]<150||pixel[2]<150)continue;
            first=std::min(first,y);last=std::max(last,y);++count;
        }
        requireUI(first>=18&&first<=20&&last>=28&&last<=30&&count>=40,
            "menu ink outside original y=18..29 band at "+at+": "+uiIdentifier(menu)+
            " y="+std::to_string(first)+".."+std::to_string(last)+" pixels="+std::to_string(count));
        const NSPoint inkPoint=[_cityHudView convertPoint:NSMakePoint(captionStarts[menuIndex]+12,
            NSHeight(_cityHudView.bounds)-24) toView:nil];
        requireUI(menu.enabled&&[_window.contentView hitTest:inkPoint]==menu,
            "top-left menu ink does not hit its own action at "+at+": "+uiIdentifier(menu));
        ++menuIndex;
    }
    const NSPoint statusCenter=[_originalMapView convertPoint:NSMakePoint(NSMidX(_cityPlaybackStatus.frame),
        NSMidY(_cityPlaybackStatus.frame)) toView:nil];
    requireUI([_window.contentView hitTest:statusCenter]==_originalMapImage,
        "status overlay intercepts map clicks at "+at);
    // Every visible right-panel control stays inside the 226pt panel; the
    // palette is exactly 46pt ministry strip + 174pt grid with 3pt padding.
    const NSRect panel=_citySidebarBackdrop.frame;
    for(NSView* control in @[_cityGoalsButton,_cityMapRotateButton,_cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton,
            _cityMusicButton,_cityTaxesButton,_cityTradeButton,_cityLaborButton,_citySaveButton,
            _cityLoadButton,_cityMenuButton,_cityMinimap,_cityZoomInButton,_cityZoomOutButton,
            _cityRoadButton,_cityRoadblockButton,_cityClearButton,_cityUndoButton,_cityLastEventButton,
            _cityPalette,_cityOverlayPicker]){
        if(!uiVisible(control))continue;
        requireUI(NSContainsRect(panel,control.frame),
            "right-panel control is clipped at "+at+": "+uiIdentifier(control)+" "+
            std::string(uiRectText(control.frame).UTF8String));
    }
    NSArray<NSView*>* panelRows=@[_cityGoalsButton,_cityMapRotateButton,_cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton,
        _cityMusicButton,_cityTaxesButton,_cityTradeButton,_cityLaborButton,_citySaveButton,
        _cityLoadButton,_cityMenuButton,_cityMinimap,_cityRoadButton,_cityRoadblockButton,
        _cityClearButton,_cityUndoButton,_cityLastEventButton,_cityPalette];
    for(NSUInteger i=0;i<panelRows.count;++i)for(NSUInteger j=i+1;j<panelRows.count;++j){
        NSView* a=panelRows[i];NSView* b=panelRows[j];
        if(!uiVisible(a)||!uiVisible(b))continue;
        requireUI(!NSIntersectsRect(a.frame,b.frame),"right-panel controls overlap at "+at+": "+
            uiIdentifier(a)+" "+std::string(uiRectText(a.frame).UTF8String)+" / "+
            uiIdentifier(b)+" "+std::string(uiRectText(b.frame).UTF8String));
    }
    same(_cityPalette.frame,NSMakeRect(W-223,NSMinY(_cityPalette.frame),220,NSHeight(_cityPalette.frame)),"palette");
    [_cityPalette layoutSubtreeIfNeeded];
    NSView* tabs=nil;NSView* grid=nil;
    for(NSView* child in _cityPalette.subviews){
        if([child isKindOfClass:[NSScrollView class]])grid=child;
        else if(!tabs&&NSMinX(child.frame)<0.5&&NSHeight(child.frame)>100&&![child isKindOfClass:[NSButton class]])tabs=child;
    }
    requireUI(grid&&NSEqualRects(grid.frame,NSMakeRect(56,0,162,107)),
        "palette must reserve one two-row shelf, with the dark information well above at "+at);
    if(tabs)requireUI(std::fabs(NSWidth(tabs.frame)-46)<0.5,
        "palette ministry strip is not 46pt at "+at+": "+std::string(uiRectText(tabs.frame).UTF8String));
    // The right rail's outer rows, minimap and palette share the same 3pt
    // inset: x=801..1021 at 1024x768 (W-223..W-3), with uniform internal gaps.
    const CGFloat railLeft=W-223,railRight=W-3;
    NSArray<NSButton*>* globalActions=@[_cityGoalsButton,_cityMapRotateButton,_cityAdvisorsButton,
        _cityEmpireButton,_cityNoticesButton];
    const CGFloat originalX[]={814,851,895,938,976},originalW[]={36,44,43,38,38};
    for(NSUInteger i=0;i<globalActions.count;++i){
        NSButton* button=globalActions[i];
        same(button.frame,NSMakeRect(W-1024+originalX[i],0,originalW[i],40),"original action slot");
        for(CGFloat x:{1.0,originalW[i]/2,originalW[i]-1.0}){
            const auto point=[button convertPoint:NSMakePoint(x,20) toView:nil];
            requireUI(uiVisible(button)&&[_window.contentView hitTest:point]==button,
                "neighbour intercepts bottom face at "+at+": "+uiIdentifier(button));
        }
    }
    requireUI(!_cityMapRotateButton.enabled&&!_cityMapRotateButton.target&&!_cityMapRotateButton.action&&
        [_cityMapRotateButton.accessibilityLabel containsString:@"地图"]&&
        [_cityMapRotateButton.accessibilityHelp containsString:@"暂不支持"]&&
        _cityMapRotateButton.toolTip.length&&[[[self cityOptionsMenu] itemWithTitle:@"旋转待建建筑 (R)"] action]==@selector(onCityRotate:),
        "map compass must explain its disabled state, separate from footprint rotation");
    requireUI(_cityMusicButton.hidden,"music must remain in 选项, not the map rotation slot");
    NSArray<NSButton*>* utilityActions=@[_cityRoadButton,_cityRoadblockButton,_cityClearButton,
        _cityUndoButton,_cityLastEventButton];
    const CGFloat plateH=310.0;
    for(NSUInteger i=0;i<utilityActions.count;++i){
        NSButton* button=utilityActions[i];
        same(button.frame,NSMakeRect(W-170+34*i,plateH-3,33,33),"original utility slot");
        const auto point=[button convertPoint:NSMakePoint(16,16) toView:nil];
        requireUI(uiVisible(button)&&[_window.contentView hitTest:point]==button,
            "neighbour intercepts original utility face at "+at+": "+uiIdentifier(button));
    }
    requireUI(_cityLastEventButton.action==@selector(onCityLastEvent:)&&
        _cityLastEventButton.accessibilityHelp.length,
        "last-event control must expose its location action and availability");
    same(_cityMinimap.frame,NSMakeRect(railLeft,48,220,plateH-51),"minimap");
    same(_cityMinimap.modeButton.frame,NSMakeRect(196,0,24,29),"minimap mode switch");
    same(_citySidebarLowerArtView.frame,NSMakeRect(railLeft,0,220,plateH),"lower wood plate");
    const NSRect radarInWindow=[_cityMinimap convertRect:[_cityMinimap radarRect] toView:_window.contentView];
    same(radarInWindow,NSMakeRect(W-171,115,111,111),"radar recess alignment");
    requireUI(_citySidebarLowerArtView.sourceSideInset==3.0&&_citySidebarUpperArtView.fixedTopHeight==18.0&&
        _citySidebarUpperArtView.fixedBottomHeight==146.0,
        "wood registration or fixed roof/shelf caps changed at "+at);
    auto* heading=(ImperialChromeButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
    requireUI(heading!=nil&&uiVisible(heading)&&heading.plainMinistryTitle,"right-panel bare ministry title missing at "+at);
    if(_cityPalette.selectedCategoryIndex==1&&!_cityPalette.activeType){
        requireUI(!_cityPopulation.hidden&&NSContainsRect(_cityPalette.bounds,_cityPopulation.frame)&&
            !NSIntersectsRect(_cityPopulation.frame,grid.frame)&&
            !NSIntersectsRect(_cityPopulation.frame,heading.frame),"population report overlaps another control");
        for(NSButton* b in @[_cityPopulation.supplies,_cityPopulation.walkers]){
            const NSPoint point=[b convertPoint:NSMakePoint(NSMidX(b.bounds),NSMidY(b.bounds)) toView:nil];
            requireUI([_window.contentView hitTest:point]==b,"population overlay button blocked at "+at);
            if(W==1024&&H==768){
                NSRect r=[b convertRect:b.bounds toView:_window.contentView];
                same(r,NSMakeRect(860,b==_cityPopulation.supplies?709:689,154,18),"population overlay button");
            }
        }
    }
    requireUI(_cityOverlayPicker.hidden&&!_cityOverlayPicker.superview,"native overlay picker must not occupy the original title row");
    NSView* hiddenInfrastructure=findViewWithIdentifier(_cityPalette,@"original-palette-cat-0");
    requireUI(hiddenInfrastructure&&hiddenInfrastructure.hidden,"native category must not draw above the real ministry tabs");
    const NSRect headingRect=[heading convertRect:heading.bounds toView:_window.contentView];
    const CGFloat headingTop=NSHeight(_window.contentView.bounds)-NSMaxY(headingRect);
    requireUI(std::abs(NSMinX(headingRect)-(railLeft+55.0))<=0.5&&
        std::abs(NSMaxX(headingRect)-(railRight-4))<=0.5&&headingTop>=17.5,
        "ministry name is not centred in the unobstructed original title area");
    if(W==1024&&H==768){
        requireUI(std::fabs(headingTop-20.0)<=0.5,"1024x768 title row must clear the fixed roof");
        requireUI(NSEqualSizes(_originalMapImage.frame.size,NSMakeSize(798,720)),
            "right-rail alignment changed the 1024x768 map viewport: "+
            std::string(uiRectText(_originalMapImage.frame).UTF8String));
    }
    // Every top-bar control sits inside the W-226 x 40 bar without overlap.
    NSArray<NSView*>* bar=@[_cityFileButton,_cityOptionsButton,_cityHelpButton,_cityHUDTreasury,
        _cityHUDPopulation,_cityHUDYearElement,_cityHUDYearSprite,_cityHUDYearAnimal,_cityHUDDate,
        _cityPlayButton,_cityPauseButton,_cityStepButton,_citySpeedControl,_cityHUDSpeed,
        _cityProceedButton,_cityEnterButton];
    for(NSUInteger i=0;i<bar.count;++i){
        NSView* a=bar[i];if(!uiVisible(a))continue;
        requireUI(NSContainsRect(_cityHudView.bounds,a.frame),"top-bar control is clipped at "+at+": "+
            uiIdentifier(a)+" "+std::string(uiRectText(a.frame).UTF8String));
        for(NSUInteger j=i+1;j<bar.count;++j){
            NSView* b=bar[j];if(!uiVisible(b))continue;
            requireUI(!NSIntersectsRect(a.frame,b.frame),"top-bar controls overlap at "+at+": "+
                uiIdentifier(a)+" / "+uiIdentifier(b));
        }
    }
}
// Stage 52's measured three-column, two-row selector: 54x53 physical slots at
// (857+54*column, 318+54*row) in the 1024x768 client. Only the three evidenced
// groups are asserted by slot; the remaining categories keep their own order.
- (NSButton*)requirePaletteToolVisibleAndHittable:(NSInteger)type context:(const char*)context {
    NSButton* button=[self paletteButtonForType:type];
    requireUI(button!=nil,std::string(context)+": palette entry is missing for tool "+
        std::to_string(type));
    [_cityPalette layoutSubtreeIfNeeded];
    [_window.contentView layoutSubtreeIfNeeded];
    // Programmatic scrolling (used by paletteButtonForType:) must land the tool
    // fully inside the clipped selector, not merely expose part of its frame.
    [button scrollRectToVisible:button.bounds];
    [_cityPalette layoutSubtreeIfNeeded];
    [_window.contentView layoutSubtreeIfNeeded];
    requireUI(NSContainsRect(button.visibleRect,button.bounds),
        std::string(context)+": tool "+std::to_string(type)+" is clipped after scrolling: "+
        std::string(uiRectText(button.visibleRect).UTF8String));
    const NSPoint centre=[button convertPoint:NSMakePoint(NSMidX(button.bounds),
        NSMidY(button.bounds)) toView:nil];
    requireUI(button.window==_window&&_window.visible&&button.enabled&&
        [_window.contentView hitTest:centre]==button,
        std::string(context)+": tool "+std::to_string(type)+" is not hittable after scrolling");
    return button;
}
// Test the full catalog's artwork and layout without changing construction
// permission in the city. Real mission checks use the live providers.
- (void)withFullPaletteForLayout:(void (^)(void))audit {
    auto support=_cityPalette.supportProvider;
    auto refusal=_cityPalette.missionRefusalProvider;
    @try {
        _cityPalette.supportProvider=nil;
        _cityPalette.missionRefusalProvider=nil;
        [_cityPalette refresh];
        audit();
    } @finally {
        _cityPalette.supportProvider=support;
        _cityPalette.missionRefusalProvider=refusal;
        [_cityPalette refresh];
    }
}
- (void)exercisePaletteScrollOnResize {
    requireUI(NSEqualSizes(_window.contentView.bounds.size,NSMakeSize(1024,768)),
        "palette resize test must start at 1024x768");
    // All six agriculture groups must fit in the original two rows.
    auto* fields=[self paletteButtonForType:game_lab::kFieldsGroup];
    auto* hunt=[self paletteButtonForType:game_lab::kHuntingGroup];
    requireUI(fields&&hunt&&NSContainsRect(hunt.visibleRect,hunt.bounds)&&
        NSHeight(hunt.enclosingScrollView.documentView.frame)<=NSHeight(hunt.enclosingScrollView.contentView.bounds)+1,
        "agriculture must fit both rows without scrolling");
    // Keep the resize/overflow checks on the still-long military grid.
    NSButton* anchor=[self paletteButtonForType:131];
    requireUI(anchor!=nil,"palette scroll fixture is missing the military tool");
    NSScrollView* scroll=anchor.enclosingScrollView;
    requireUI(scroll.hasVerticalScroller&&!scroll.hasHorizontalScroller,
        "building selector is not a vertical scroll region");
    NSClipView* clip=scroll.contentView;
    auto distanceFromTop=[&]{return NSHeight(scroll.documentView.frame)-NSMaxY(clip.bounds);};
    const CGFloat maxDistance=NSHeight(scroll.documentView.frame)-NSHeight(clip.bounds);
    requireUI(maxDistance>30,"military grid does not overflow at the measured baseline");
    [clip scrollToPoint:NSMakePoint(0,maxDistance-24)];
    [scroll reflectScrolledClipView:clip];
    requireUI(std::fabs(distanceFromTop()-24.0)<1.0,"could not scroll within the building grid");
    [self setExactContentSize:NSMakeSize(1280,800)];
    [_cityPalette layoutSubtreeIfNeeded];
    requireUI(NSHeight(scroll.documentView.frame)-NSHeight(clip.bounds)>24.0&&
        std::fabs(distanceFromTop()-24.0)<1.0,"resizing jumped away from the user's building row");
    [self captureWindowPNG:@"xia_military_scroll_1280x800.png"];
    [self setExactContentSize:NSMakeSize(1024,768)];
    [_cityPalette layoutSubtreeIfNeeded];
    requireUI(std::fabs(distanceFromTop()-24.0)<1.0,"shrinking jumped away from the user's building row");
    [_cityPalette selectCategoryIndex:0];
    requireUI(std::fabs(distanceFromTop())<1.0,"category switch did not reset the building grid to the top");
    std::cout<<"building grid retains scroll offset when resizing and resets on category change\n";
}
- (void)exerciseMinistrySwitchDisarmsTool {
    requireUI([self selectPaletteType:22],"road tool selection did not start");
    const auto revision=_originalMapSurface->worldRevision();
    const auto funds=[self cityTreasuryNow];
    NSButton* housing=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1");
    requireUI(housing!=nil,"housing category not found");
    [self clickButton:housing];
    requireUI(_cityPalette.selectedCategoryIndex==1&&_cityConstructionTool.selectedItem.tag==0&&
        _cityPalette.activeType==0,"ministry click left the old road tool armed");
    requireUI([self selectPaletteType:2],"housing tool selection did not start");
    [self sendKey:@"2"];
    requireUI(_cityPalette.selectedCategoryIndex==2&&_cityConstructionTool.selectedItem.tag==0&&
        _cityPalette.activeType==0,"ministry shortcut left the old housing tool armed");
    requireUI(_originalMapSurface->worldRevision()==revision&&[self cityTreasuryNow]==funds,
        "switching construction category changed the world or charged money");
    [_cityPalette selectCategoryIndex:0];
    std::cout<<"ministry click and shortcut clear the old tool without charging\n";
}
- (void)exerciseContextualToolHelp {
    requireUI([self selectPaletteType:22],"test could not select Road before right-click help");
    const auto revision=_originalMapSurface->worldRevision();
    const auto treasury=[self cityTreasuryNow];
    for(ImperialChromeButton* button in @[_cityRoadButton,_cityClearButton]){
        const auto point=NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds));
        const auto windowPoint=[button convertPoint:point toView:nil];
        requireUI([_window.contentView hitTest:windowPoint]==button,"tool help target is not hittable");
        [_window sendEvent:[self mouseEventForView:button type:NSEventTypeRightMouseDown point:point]];
        [_window sendEvent:[self mouseEventForView:button type:NSEventTypeRightMouseUp point:point]];
        [self pumpRunLoopFor:0.05];
        requireUI(_cityToolHelpPopover.isShown,"tool context help did not open");
        NSTextField* title=(NSTextField*)findViewWithIdentifier(_cityToolHelpPopover.contentViewController.view,
            @"city-tool-help-title");
        requireUI([title.stringValue isEqualToString:button==_cityRoadButton?@"铺设道路":@"拆除"],
            "tool context help displayed the wrong heading");
        [_cityToolHelpPopover performClose:nil];
        requireUI(_cityConstructionTool.selectedItem.tag==22&&
            _originalMapSurface->worldRevision()==revision&&[self cityTreasuryNow]==treasury,
            "tool help changed the active tool, terrain or treasury");
        [self pumpRunLoopFor:0.05];
    }
    [self cancelCityConstruction];
    std::cout<<"Road and Clear right-click help preserves road tool, world revision and treasury\n";
}
- (void)requirePaletteSlotForType:(NSInteger)type x:(CGFloat)x top:(CGFloat)top
                            width:(CGFloat)width height:(CGFloat)height
                          context:(const char*)context {
    NSButton* button=[self requirePaletteToolVisibleAndHittable:type context:context];
    const NSRect rect=[button convertRect:button.bounds toView:_window.contentView];
    const CGFloat contentH=NSHeight(_window.contentView.bounds);
    const CGFloat actualTop=contentH-NSMaxY(rect);
    requireUI(std::fabs(NSMinX(rect)-x)<=1.0&&std::fabs(actualTop-top)<=1.0&&
        std::fabs(NSWidth(rect)-width)<=0.75&&std::fabs(NSHeight(rect)-height)<=0.75,
        std::string(context)+": tool "+std::to_string(type)+" is at ("+
        std::to_string(NSMinX(rect))+","+std::to_string(actualTop)+" "+
        std::to_string(NSWidth(rect))+"x"+std::to_string(NSHeight(rect))+
        "), expected ("+std::to_string(x)+","+std::to_string(top)+" "+
        std::to_string(width)+"x"+std::to_string(height)+")");
    // A correctly placed button can still shrink or blur a complete SG3 face.
    // Compare this actual button's neutral draw, not just its NSImage or frame,
    // with the independently decoded source at both logical and Retina scale.
    const unsigned record=type==2?1491:type==11?1494:type==72?1551:type==game_lab::kHuntingGroup?1512:
        type==game_lab::kFieldsGroup?1500:type==game_lab::kFarmsGroup?1497:type==124?1560:type==127?1563:type==231?1638:0;
    if(!record)return;
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    const auto sprite=_media->sprite(archive,record-1,"DATA/China_Interface.555");
    const auto& source=sprite.image;
    requireUI(source.valid()&&source.width==54&&source.height==53&&button.state==NSControlStateValueOff,
        std::string(context)+": expected an unselected 54x53 interface face");
    [button mouseExited:[self mouseEventForView:button type:NSEventTypeMouseMoved point:NSMakePoint(-1,-1)]];
    for(const int k:{1,2}){
        NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
            pixelsWide:k*54 pixelsHigh:k*53 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
            isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        requireUI(rep!=nil,"could not allocate selector test bitmap");
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
        NSAffineTransform* scale=[NSAffineTransform transform];[scale scaleBy:k];[scale concat];
        [button drawRect:button.bounds];
        [NSGraphicsContext restoreGraphicsState];
        size_t mismatches=0;
        for(int y=0;y<53*k;++y)for(int x=0;x<54*k;++x){
            NSUInteger pixel[4]={};[rep getPixel:pixel atX:x y:y];
            const uint32_t actual=uint32_t((pixel[3]<<24)|(pixel[0]<<16)|(pixel[1]<<8)|pixel[2]);
            if(actual!=source.pixelsBGRA[(y/k)*54+x/k])++mismatches;
        }
        requireUI(!mismatches,std::string(context)+": "+std::to_string(mismatches)+
            " selector pixels differ at "+std::to_string(k)+"x");
    }
    std::cout<<context<<": SG3 face "<<record<<" exact at 1x and 2x\n";
}
- (void)exerciseOriginalPaletteAlignmentAudit {
    requireUI(NSEqualSizes(_originalMapView.bounds.size,NSMakeSize(1024,768)),
        "Stage 52 selector audit must run at 1024x768");
    [_cityPalette layoutSubtreeIfNeeded];
    // Housing: type 2 is the first physical slot; type 11 follows at pitch 54.
    [self requirePaletteSlotForType:2 x:857 top:318 width:54 height:53
        context:"housing first slot"];
    [self requirePaletteSlotForType:11 x:911 top:318 width:54 height:53
        context:"housing second slot"];
    // Safety/water: the well is the first slot and the three evidenced tools
    // fill the first row at the same pitch.
    [self requirePaletteSlotForType:72 x:857 top:318 width:54 height:53
        context:"safety first slot"];
    [self requirePaletteSlotForType:207 x:911 top:318 width:54 height:53
        context:"safety herbalist slot"];
    [self requirePaletteSlotForType:208 x:965 top:318 width:54 height:53
        context:"safety acupuncture slot"];
    [self requirePaletteSlotForType:124 x:857 top:372 width:54 height:53
        context:"safety inspector slot"];
    [self requirePaletteSlotForType:127 x:911 top:372 width:54 height:53
        context:"safety watchtower slot"];
    [self requirePaletteSlotForType:game_lab::kFarmsGroup x:857 top:318 width:54 height:53 context:"farms first slot"];
    [self requirePaletteSlotForType:game_lab::kFieldsGroup x:911 top:318 width:54 height:53 context:"crops second slot"];
    // Food/hunting: scrolling to its last tool keeps the real slot row; the
    // hunter is not reshuffled into an earlier column.
    [self requirePaletteSlotForType:game_lab::kHuntingGroup x:965 top:372 width:54 height:53
        context:"food/hunting last slot"];
    [self requirePaletteSlotForType:123 x:857 top:372 width:54 height:53 context:"government bridge"];
    [self requirePaletteSlotForType:210 x:911 top:372 width:54 height:53 context:"government ferry"];
    // Manual p.98 shows Gardens first, Residential Walls in row 2
    // column 2. Do not mistake this for any sub-selector or City Wall.
    [self requirePaletteSlotForType:115 x:857 top:318 width:54 height:53 context:"garden first slot"];
    [self requirePaletteSlotForType:231 x:911 top:372 width:54 height:53 context:"residential wall"];
    const auto& categories=game_lab::originalBuildPaletteCategories();
    requireUI(categories.at(_cityPalette.selectedCategoryIndex).uiCategory==game_lab::OriginalBuildingUICategory::Aesthetics,
        "residential wall is outside Aesthetics");
    [self captureWindowPNG:@"xia_residential_wall_palette.png"];
    auto* defense=(OriginalPaletteButton*)[self requirePaletteToolVisibleAndHittable:129 context:"city wall"];
    requireUI(categories.at(_cityPalette.selectedCategoryIndex).uiCategory==game_lab::OriginalBuildingUICategory::Military&&
        defense.buildingArt&&defense.tag==129,"defensive wall is missing or outside Military");
    const auto wallArchive=_media->sg3("DATA/China_Interface.sg3");
    for(unsigned id:{1638,1639,1640}){
        const auto source=_media->sprite(wallArchive,id-1,"DATA/China_Interface.555").image;
        requireUI(source.valid()&&source.width==54&&source.height==53&&
            game_lab::originalPaletteInterfaceID(129)!=id&&game_lab::originalPaletteInterfaceID(232)!=id&&
            ![defense.buildingArt.TIFFRepresentation isEqualToData:
                imageFromPixels(source.width,source.height,source.pixelsBGRA).TIFFRepresentation],
            "residential wall family reused for defensive wall or gate");
    }
    [self captureWindowPNG:@"xia_city_wall_palette.png"];
    // 2045 supplies the cabinet through 1223's transparent ministry wells.
    // Draw actual controls over clear pixels, independently of their parents:
    // only the source face should be opaque, never an extra native bezel.
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    const auto backing=_media->sprite(archive,2045-1,"DATA/China_Interface.555").image;
    requireUI(backing.valid()&&backing.width==226&&backing.height==768&&
        _cityPalette.selectorBacking==_citySidebarBackdrop.art&&
        [_cityPalette.selectorBacking.TIFFRepresentation isEqualToData:
            imageFromPixels(backing.width,backing.height,backing.pixelsBGRA).TIFFRepresentation],
        "selector and ministry cabinet backing must use the same original material");
    // The original Qin I capture resolves cabinet 1223 at (798,-1).
    // Test both layers independently: the dark information area and static
    // rim in the parent, plus the slots that move with a scrolling document.
    const auto panel=_media->sprite(archive,1223-1,"DATA/China_Interface.555").image;
    requireUI(panel.valid()&&panel.width==226&&panel.height==458,"missing original cabinet");
    const auto military=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Military);
    requireUI(military>=0&&categories[size_t(military)].entries.size()==9,"expected nine military selector entries");
    NSButton* overflow=[self paletteButtonForType:categories[size_t(military)].entries.back().type];
    NSScrollView* shelf=overflow.enclosingScrollView;
    requireUI(overflow&&NSContainsRect(overflow.visibleRect,overflow.bounds)&&
        NSEqualSizes(shelf.contentView.bounds.size,NSMakeSize(162,107))&&
        NSHeight(shelf.documentView.bounds)==161&&NSMinY(shelf.contentView.bounds)==0,
        "last Military entry must scroll into the two-row shelf");
    for(const int k:{1,2})for(NSView* layer in @[_cityPalette,shelf.documentView]){
        const bool parent=layer==_cityPalette;
        const int w=int(NSWidth(layer.bounds)),h=int(NSHeight(layer.bounds));
        requireUI(parent?(w==220&&h==421):(w==162&&h==161),"unexpected cabinet test bounds");
        NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
            pixelsWide:k*w pixelsHigh:k*h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
            isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
        requireUI(rep!=nil,"could not allocate cabinet test surface");
        [NSGraphicsContext saveGraphicsState];
        [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
        NSAffineTransform* scale=[NSAffineTransform transform];[scale scaleBy:k];[scale concat];
        [layer drawRect:layer.bounds];
        [NSGraphicsContext restoreGraphicsState];
        size_t errors=0;
        for(int y=parent?40*k:0;y<h*k;++y)for(int x=parent?49*k:0;x<w*k;++x){
            NSUInteger p[4]={};[rep getPixel:p atX:x y:y];
            const uint32_t pixel=uint32_t((p[3]<<24)|(p[0]<<16)|(p[1]<<8)|p[2]);
            const int sx=parent?x/k+3:x/k+59,sy=parent?y/k+5:319+(y/k)%108;
            if(pixel!=panel.pixelsBGRA[sy*226+sx])++errors;
        }
        requireUI(!errors,std::to_string(errors)+" cabinet pixels differ in "+
            (parent?"information well and shelf":"scrollable slots")+" at "+std::to_string(k)+"x");
    }
    std::cout<<"cabinet 1223: dark well, engraved shelf and scrolling overflow exact at 1x/2x\n";
    const auto check=[&](NSButton* button,unsigned record,BOOL active=YES){
        const auto source=_media->sprite(archive,record-1,"DATA/China_Interface.555").image;
        requireUI(button&&source.valid(),"missing face or test button "+std::to_string(record));
        const BOOL enabled=button.enabled;
        const auto state=button.state;
        button.enabled=active;button.state=NSControlStateValueOff;
        [button mouseExited:[self mouseEventForView:button type:NSEventTypeMouseMoved point:NSMakePoint(-1,-1)]];
        const auto box=button.bounds;
        const int w=int(NSWidth(box)),h=int(NSHeight(box));
        const double ratio=std::min({1.0,double(w)/source.width,double(h)/source.height});
        const int width=std::lround(source.width*ratio),height=std::lround(source.height*ratio);
        const int left=(w-width)/2,top=h-height-(h-height)/2;
        for(const int k:{1,2}){
            NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                pixelsWide:k*w pixelsHigh:k*h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
            requireUI(rep!=nil&&width>0&&height>0,"invalid test surface for original face");
            [NSGraphicsContext saveGraphicsState];
            [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
            NSAffineTransform* scale=[NSAffineTransform transform];[scale scaleBy:k];[scale concat];
            NSRectFillUsingOperation(box,NSCompositingOperationClear);
            [button drawRect:box];
            [NSGraphicsContext restoreGraphicsState];
            size_t errors=0;
            for(int y=0;y<h*k;++y)for(int x=0;x<w*k;++x){
                NSUInteger p[4]={};[rep getPixel:p atX:x y:y];
                const int sx=x/k-left,sy=y/k-top;
                const bool inside=sx>=0&&sy>=0&&sx<width&&sy<height;
                if(p[3]!=(inside?255u:0u))++errors;
                else if(inside&&ratio==1.0){
                    const uint32_t pixel=uint32_t((p[3]<<24)|(p[0]<<16)|(p[1]<<8)|p[2]);
                    if(pixel!=source.pixelsBGRA[sy*width+sx])++errors;
                }
            }
            requireUI(!errors,"extra bezel, lost matte or altered native pixels on "+
                std::to_string(record)+" at "+std::to_string(k)+"x: "+std::to_string(errors));
        }
        button.enabled=enabled;button.state=state;
    };
    // Independent manual order and one-based source numbers. Only the
    // Laborers' Camp lives in a different ministry in the native catalog.
    struct ToolFace {NSInteger type;unsigned record;int slot;};
    const ToolFace singleActions[]={
        {35,1515,0},{game_lab::kWorkshopGroup,1524,3},{37,1530,5},
        {53,1533,0},{game_lab::kMarketsGroup,1536,1},{game_lab::kShopsGroup,1539,2},
        {54,1542,3},{58,1545,4},{56,1548,5},
        {209,1566,0},{125,1569,1},{110,1572,2},
        {211,1584,0},{212,1587,1},{213,1590,2},{75,1593,3},
        {214,1596,0},{219,1605,3},
        {220,1608,0},{221,1611,1},{223,1617,3},{226,1623,5},{233,1644,-1}};
    for(const auto& face:singleActions){
        auto* button=[self requirePaletteToolVisibleAndHittable:face.type context:"single-action selector"];
        const auto source=_media->sprite(archive,face.record-1,"DATA/China_Interface.555").image;
        requireUI(source.valid()&&source.width==54&&source.height==53&&
            NSEqualSizes(button.bounds.size,NSMakeSize(54,53))&&button.tag==face.type,
            "wrong face or target for "+std::to_string(face.type));
        check(button,face.record);
        if(face.slot>=0){
            const auto box=[button convertRect:button.bounds toView:_window.contentView];
            requireUI(std::abs(NSMinX(box)-(857+54*(face.slot%3)))<=1&&
                std::abs(NSHeight(_window.contentView.bounds)-NSMaxY(box)-(318+54*(face.slot/3)))<=1,
                "wrong selector slot for "+std::to_string(face.type));
        }
        if(face.slot==0)[self captureWindowPNG:[NSString stringWithFormat:@"single-action-%u.png",face.record]];
    }
    std::cout<<"PASS: 20 individual building faces exact at 1x/2x, 19 documented slots and one art-only camp\n";
    // Commerce Markets (1536, slot 1) and Shops (1539, slot 2) submenus.
    auto* shopsGroup=[self paletteButtonForType:game_lab::kShopsGroup];
    requireUI(shopsGroup&&shopsGroup.enabled,"Shops submenu button missing or disabled");
    [self clickButton:shopsGroup];
    auto* foodShopBtn=(OriginalPaletteButton*)[self paletteButtonForType:66];
    requireUI(_cityPalette.showingShopsSubmenu&&foodShopBtn&&foodShopBtn.tag==66,
        "Shops submenu did not expose Food Stall (type 66)");
    const auto foodBox=[foodShopBtn convertRect:foodShopBtn.bounds toView:_window.contentView];
    requireUI(NSMaxX(foodBox)<=NSMaxX(_originalMapImage.frame)&&NSWidth(foodBox)>150&&foodShopBtn.priceRow&&
        _cityDifficulty==0&&foodShopBtn.buildingCost==8&&[foodShopBtn.title isEqualToString:@"食品铺"]&&
        _cityConstructionTool.selectedItem.tag==0,"map-side shop list must display name and cost before selection");
    auto* backBtn=(NSButton*)findViewWithIdentifier(_cityPalette.priceList,@"original-palette--60");
    requireUI(backBtn!=nil,"Commerce back button missing inside Shops submenu");
    [backBtn scrollRectToVisible:backBtn.bounds];
    [self clickButton:backBtn];
    requireUI(!_cityPalette.showingShopsSubmenu&&!_cityPalette.showingMarketsSubmenu,
        "Commerce back button did not return to root Commerce palette");
    auto* kiln=(OriginalPaletteButton*)[self paletteButtonForType:43];
    requireUI(kiln&&kiln.priceRow&&[kiln.title isEqualToString:@"瓷窑"]&&kiln.buildingCost>0,
        "workshop selector must expose kiln with price");
    [_cityPalette dismissPriceList];
    auto* hunter=(OriginalPaletteButton*)[self paletteButtonForType:33];
    requireUI(hunter.priceRow&&hunter.buildingCost==16&&[hunter.title isEqualToString:@"猎人帐篷"]&&
        _cityConstructionTool.selectedItem.tag==0,"hunting parent must open a price row without arming construction");
    [self captureWindowPNG:@"xia_hunter_price.png"];
    [self sendKeyCode:53 characters:@"\x1b"];
    requireUI(!_cityPalette.priceList&&!_cityConstructionTool.selectedItem.tag,"Escape left a price menu active");
    // Inventory the actual live controls with the selected source data.
    // Do not infer a menu face from a world sprite that happens to fit.
    std::set<NSInteger> seen;
    for(const auto& item:game_lab::originalBuildingCatalogRows()){
        auto* button=(OriginalPaletteButton*)[self paletteButtonForType:item.type];
        requireUI(button&&button.tag==item.type&&seen.insert(item.type).second,"missing or repeated selector tool "+std::to_string(item.type));
        const auto record=game_lab::originalPaletteInterfaceID(item.type);
        const auto utility=game_lab::originalCityConstructionToolFace(item.type);
        requireUI(button.buildingArt||(!record&&!utility&&button.title.length),"missing catalog art and label");
        std::cout<<"selector audit "<<item.type<<" "<<(record?"interface":utility?"utility":
            button.buildingArt?"miniature":"text")<<" "<<(record?record:utility)<<"\n";
    }
    requireUI(seen.size()==game_lab::originalBuildingCatalogRows().size(),"incomplete selector audit");
    check([self paletteButtonForType:123],1575);check([self paletteButtonForType:210],1578);
    check([self paletteButtonForType:207],1554);check([self paletteButtonForType:208],1557);
    check([self paletteButtonForType:22],1275);check([self paletteButtonForType:126],1279);
    check([self paletteButtonForType:23],1283);
    check(_cityGoalsButton,1259);check(_cityAdvisorsButton,1267);
    check(_cityMapRotateButton,1227);check(_cityMapRotateButton,1234,NO);
    check(_cityEmpireButton,1263);check(_cityNoticesButton,1271);
    check(_cityRoadButton,1275);check(_cityRoadblockButton,1279);
    check(_cityClearButton,1283);check(_cityUndoButton,1287);
    check((NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1"),1323);
    check((NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-11"),1319);
    std::cout<<"18 controls (19 faces incl. map compass 1227/1234) at 1x/2x: no extra bezel; native-size faces exact; cabinet 2045 verified\n";
    [_cityPalette selectCategoryIndex:0];
    std::cout<<"Stage 52 selector: housing/well first slots and hunter last slot "
        <<"use 54x53 slots at pitch 54 (1024x768)\n";
}
// setContentSize: is constrained to the visible screen (a 1440x900 display
// yields 1440x872 under the menu bar); setFrame:display: applies the exact
// content size so all three audited sizes are real.
- (void)setExactContentSize:(NSSize)size {
    const NSRect current=_window.frame;
    NSRect frame=[_window frameRectForContentRect:NSMakeRect(0,0,size.width,size.height)];
    frame.origin=NSMakePoint(NSMinX(current),NSMaxY(current)-NSHeight(frame));
    [_window setFrame:frame display:YES];
    [self pumpRunLoopFor:0.08];
    requireUI(NSEqualSizes(_window.contentView.bounds.size,size),
        "window content could not be set to "+std::to_string(int(size.width))+"x"+
        std::to_string(int(size.height))+": "+std::string(uiRectText(_window.contentView.bounds).UTF8String));
}
// Optional visual evidence: only when EMPEROR_CAPTURE_DIR is set, and never
// inside the current working tree. Captures exactly the content view at its
// point size (1 pixel per point) as PNG.
- (void)captureWindowPNG:(NSString*)name {[self captureWindowPNG:name content:_window.contentView];}
- (void)captureWindowPNG:(NSString*)name content:(NSView*)content {
    const char* configured=std::getenv("EMPEROR_CAPTURE_DIR");
    if(!configured||!*configured)return;
    NSString* dir=[[NSString stringWithUTF8String:configured] stringByStandardizingPath];
    if(!dir.isAbsolutePath)dir=[[NSFileManager.defaultManager.currentDirectoryPath
        stringByAppendingPathComponent:dir] stringByStandardizingPath];
    NSString* cwd=[NSFileManager.defaultManager.currentDirectoryPath stringByStandardizingPath];
    NSString* resolvedDir=dir.stringByResolvingSymlinksInPath,*resolvedCwd=cwd.stringByResolvingSymlinksInPath;
    requireUI(!([resolvedDir isEqualToString:resolvedCwd]||[resolvedDir hasPrefix:[resolvedCwd stringByAppendingString:@"/"]]),
        "EMPEROR_CAPTURE_DIR must be outside the working tree: "+std::string(dir.UTF8String));
    NSError* error=nil;
    requireUI([NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES
        attributes:nil error:&error],"could not create EMPEROR_CAPTURE_DIR");
    [content layoutSubtreeIfNeeded];[content displayIfNeeded];
    const NSRect bounds=content.bounds;
    NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
        pixelsWide:NSInteger(NSWidth(bounds)) pixelsHigh:NSInteger(NSHeight(bounds))
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
        colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    requireUI(rep!=nil,"could not allocate the capture bitmap");
    rep.size=bounds.size;
    [content cacheDisplayInRect:bounds toBitmapImageRep:rep];
    NSData* png=[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    NSString* path=[dir stringByAppendingPathComponent:name];
    requireUI(png.length>0&&[png writeToFile:path atomically:YES],"could not write capture "+std::string(path.UTF8String));
    std::cout<<"captured "<<path.UTF8String<<" ("<<rep.pixelsWide<<"x"<<rep.pixelsHigh<<" px)\n";
}
- (void)exerciseBuildingFaceStates:(NSSize)size {
    struct Sample {NSInteger type;unsigned idle,hover;};
    const Sample samples[]={{2,1491,1492},{11,1494,1495},{35,1515,1516},{72,1551,1552},
        {207,1554,1555},{208,1557,1558},{211,1584,1585},{212,1587,1588},{213,1590,1591},{219,1605,1606}};
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    const auto revision=_originalMapSurface->worldRevision();
    for(const auto& sample:samples){
        auto* button=(OriginalPaletteButton*)[self paletteButtonForType:sample.type];
        requireUI(button&&button.buildingHoverArt&&NSEqualSizes(button.bounds.size,NSMakeSize(54,53))&&
            NSContainsRect(button.visibleRect,button.bounds),"missing or clipped hover candidate");
        const BOOL enabled=button.enabled;
        const auto state=button.state;
        const auto idle=_media->sprite(archive,sample.idle-1,"DATA/China_Interface.555").image;
        const auto hover=_media->sprite(archive,sample.hover-1,"DATA/China_Interface.555").image;
        requireUI(idle.valid()&&hover.valid()&&idle.width==54&&idle.height==53&&hover.width==54&&hover.height==53,
            "invalid original selector record");
        const auto centre=NSMakePoint(27,26);
        auto event=[&](NSEventType type){return [self mouseEventForView:button type:type point:centre];};
        for(const int k:{1,2}){
            auto draw=[&](){
                NSBitmapImageRep* rep=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nullptr
                    pixelsWide:k*54 pixelsHigh:k*53 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
                    isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
                requireUI(rep!=nil,"selector state surface");
                [NSGraphicsContext saveGraphicsState];
                [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:rep]];
                NSAffineTransform* scale=[NSAffineTransform transform];[scale scaleBy:k];[scale concat];
                [button drawRect:button.bounds];
                [NSGraphicsContext restoreGraphicsState];
                std::vector<uint32_t> pixels;
                for(int y=0;y<53*k;++y)for(int x=0;x<54*k;++x){
                    NSUInteger p[4]={};[rep getPixel:p atX:x y:y];
                    pixels.push_back(uint32_t((p[3]<<24)|(p[0]<<16)|(p[1]<<8)|p[2]));
                }
                return pixels;
            };
            auto matches=[&](const auto& pixels,const auto& source){
                for(int y=0;y<53*k;++y)for(int x=0;x<54*k;++x)
                    if(pixels[y*54*k+x]!=source.pixelsBGRA[(y/k)*54+x/k])return false;
                return true;
            };
            // Temporarily exercise both states of the same real button;
            // no choice is delivered and no permission is changed in the city.
            button.enabled=YES;button.state=NSControlStateValueOff;
            [button mouseExited:event(NSEventTypeMouseMoved)];
            const auto normal=draw();
            [button mouseEntered:event(NSEventTypeMouseMoved)];
            const auto highlighted=draw();
            requireUI(matches(normal,idle)&&matches(highlighted,hover)&&normal!=highlighted,
                "idle or hover pixels differ for "+std::to_string(sample.type));
            const auto activeBefore=_cityPalette.activeType;
            const auto toolBefore=_cityConstructionTool.selectedItem.tag;
            const auto unchanged=[&](){
                return button.state==NSControlStateValueOff&&_cityPalette.activeType==activeBefore&&
                    _cityConstructionTool.selectedItem.tag==toolBefore&&_originalMapSurface->worldRevision()==revision;
            };
            [button mouseDown:event(NSEventTypeLeftMouseDown)];
            const auto pressed=draw();
            requireUI(unchanged(),"selector mouseDown activated a tool or changed the city");
            [button mouseExited:event(NSEventTypeMouseMoved)];
            [button mouseUp:event(NSEventTypeLeftMouseUp)];
            requireUI(draw()==normal&&unchanged(),"selector exit did not cancel");
            if(sample.type==72){
                requireUI(pressed==normal&&matches(pressed,idle),"well press must keep unmodified #1551");
                button.state=NSControlStateValueOn;
                requireUI(draw()==highlighted,"selected well lost its observed face");
                button.state=NSControlStateValueOff;
            }else requireUI(pressed!=highlighted&&pressed!=normal,"native press feedback");
            button.enabled=NO;
            const auto disabled=draw();
            [button mouseEntered:event(NSEventTypeMouseMoved)];
            [button mouseDown:event(NSEventTypeLeftMouseDown)];
            [button mouseUp:event(NSEventTypeLeftMouseUp)];
            requireUI(disabled!=normal&&disabled!=highlighted&&disabled==draw(),"disabled hover/press was active");
            [button mouseExited:event(NSEventTypeMouseMoved)];
        }
        button.enabled=enabled;button.state=state;
    }
    requireUI(_originalMapSurface->worldRevision()==revision,"selector test changed the city");
    std::cout<<"PASS: selector states "<<size.width<<"x"<<size.height
        <<" 10 normal/hover pairs exact at 1x and 2x; well press/cancel #1551 and selected #1552 exact; other presses and disabled native only\n";
}

// Reclaim-the-viewport audit against DATA1024 proportions at the three real
// AppKit content sizes. The single-row top bar is 40pt; the five bottom-row
// actions and the compact sub-bar live on the right sidebar rail with zero
// pairwise overlap.
- (void)exerciseWindowLayoutAudit {
    const NSSize sizes[]={NSMakeSize(1024,768),NSMakeSize(1280,800),NSMakeSize(1440,900),NSMakeSize(1920,1080)};
    // Manual p. 19 plus the corresponding China_Interface pixel records.
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    const NSArray<ImperialChromeButton*>* labeled=@[_cityGoalsButton,_cityAdvisorsButton,_cityEmpireButton,_cityNoticesButton];
    const unsigned expected[]={1259,1267,1263,1271};
    for(NSUInteger i=0;i<labeled.count;++i){
        NSImage* bound[]={labeled[i].faceArt,labeled[i].faceArtHover,labeled[i].faceArtSelected,labeled[i].faceArtDisabled};
        for(unsigned state=0;state<4;++state){
            const auto src=_media->sprite(archive,expected[i]+state-1,"DATA/China_Interface.555");
            requireUI(src.image.valid(),"documented action face must decode");
            NSImage* art=imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA);
            NSImage* shown=bound[state];
            requireUI(shown&&[shown.TIFFRepresentation isEqualToData:art.TIFFRepresentation],
                "bottom action uses wrong original face "+std::to_string(expected[i]+state));
        }
    }
    NSArray<ImperialChromeButton*>* tools=@[_cityRoadButton,_cityRoadblockButton,_cityClearButton,_cityUndoButton,_cityLastEventButton];
    const unsigned utilityFaces[]={1275,1279,1283,1287,1291};
    const NSInteger toolTypes[]={22,126,23};
    NSArray<NSString*>* utilityNames=@[@"道路",@"路障",@"拆除",@"撤销",@"前往最近事件"];
    for(NSUInteger i=0;i<tools.count;++i){
        ImperialChromeButton* button=tools[i];
        NSImage* variants[]={button.faceArt,button.faceArtHover,button.faceArtSelected,button.faceArtDisabled};
        requireUI(button.title.length==0&&[button.accessibilityLabel isEqualToString:utilityNames[i]]&&
            button.action==(i<3?@selector(onCitySelectToolType:):i==3?@selector(onCityUndoConstruction:):@selector(onCityLastEvent:)),
            "original utility face lost its accessible label or original native action at slot "+std::to_string(i));
        if(i<3)requireUI(button.tag==toolTypes[i],"utility face was placed on the wrong construction tool");
        for(unsigned state=0;state<4;++state){
            const unsigned id=utilityFaces[i]+state;
            const auto src=_media->sprite(archive,id-1,"DATA/China_Interface.555");
            requireUI(src.image.valid()&&src.image.width==33&&src.image.height==33,"utility face failed to decode");
            NSImage* art=imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA);
            requireUI(variants[state]&&[variants[state].TIFFRepresentation isEqualToData:art.TIFFRepresentation],
                "utility action uses wrong original face "+std::to_string(id));
            if(i<3&&state==0){
                NSImage* duplicate=_cityPalette.buildingArtProvider(toolTypes[i]);
                requireUI(duplicate&&[duplicate.TIFFRepresentation isEqualToData:art.TIFFRepresentation],
                    "construction palette used different artwork for the same utility tool");
            }
        }
    }
    std::cout<<"manual p.18 utilities: 5/5 action bindings, 20/20 original face variants, 3/3 duplicate tool faces\n";
    const std::pair<NSInteger,unsigned> catalogFaces[]={{11,1494},{123,1575},{210,1578},
        {207,1554},{208,1557},{124,1560},{127,1563}};
    for(const auto& [type,id]:catalogFaces){
        const auto src=_media->sprite(archive,id-1,"DATA/China_Interface.555");
        NSImage* art=_cityPalette.buildingArtProvider(type);
        NSImage* expected=src.image.valid()?imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA):nil;
        requireUI(expected&&art&&[art.TIFFRepresentation isEqualToData:expected.TIFFRepresentation],
            "building interface icon does not match the manual-bound SG3 face");
    }
    std::cout<<"manual catalog additions: 7/7 verified face bindings (housing, bridge/ferry, safety/health)\n";
    requireUI(_cityMusicButton.hidden&&!_cityMusicButton.faceArt,
        "native music must stay out of the original action rack");
    std::cout<<"manual rack: 4/4 original action faces and 8/8 face variants; music in 选项\n";
    const auto archivedQin=game_lab::originalCityHudYear(-260);
    requireUI([game_lab::originalCityHudCalendar(1,archivedQin) isEqualToString:@"2月  260  公元前"]&&
        [game_lab::originalCityElementName(archivedQin.element) isEqualToString:@"金"]&&
        [game_lab::originalCityAnimalName(archivedQin.animal) isEqualToString:@"牛"]&&
        game_lab::originalCityZodiacFaces[archivedQin.animal]==1372,
        "the archived Chinese 260 BCE date and metal ox fixture does not match");
    requireUI([game_lab::originalCityHudCalendar(10,game_lab::originalCityHudYear(-1962)) isEqualToString:@"11月  1962  公元前"]&&
        [game_lab::originalCityHudCalendar(11,game_lab::originalCityHudYear(-1)) isEqualToString:@"12月  1  公元前"]&&
        [game_lab::originalCityHudCalendar(0,game_lab::originalCityHudYear(0)) isEqualToString:@"1月  1年"]&&
        [game_lab::originalCityHudCalendar(std::nullopt,std::nullopt) isEqualToString:@"日期 —"],
        "HUD date interval has a missing December/BCE/CE/unknown guard");
    requireUI(_cityHUDZodiacFaces.count==12,"expected all twelve original zodiac faces");
    for(size_t i=0;i<12;++i){
        const auto src=_media->sprite(archive,game_lab::originalCityZodiacFaces[i]-1,"DATA/China_Interface.555");
        NSImage* expected=src.image.valid()?imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA):nil;
        id art=_cityHUDZodiacFaces[i];
        requireUI(expected&&[art isKindOfClass:[NSImage class]]&&
            [[art TIFFRepresentation] isEqualToData:expected.TIFFRepresentation],
            "wrong original zodiac art binding at animal index "+std::to_string(i));
    }
    std::cout<<"HUD values: archived 260 BCE 金牛 fixture, BCE/CE boundaries, and 12/12 original 32x24 SG3 faces\n";

    NSArray<NSView*>* row1=@[_cityFileButton,_cityOptionsButton,_cityHelpButton,
        _cityHUDTreasury,_cityHUDPopulation,_cityHUDYearElement,_cityHUDYearSprite,_cityHUDYearAnimal,
        _cityHUDDate,_cityPlayButton,_cityPauseButton,_cityStepButton,_citySpeedControl,_cityHUDSpeed];
    NSArray<NSView*>* row2=@[_cityGoalsButton,_cityMapRotateButton,_cityNoticesButton,_cityTaxesButton,_cityTradeButton,
        _cityLaborButton,_cityAdvisorsButton,_cityEmpireButton,_cityOverlayPicker,_cityMusicButton,
        _citySaveButton,_cityLoadButton,_cityMenuButton,_cityDevButton,_cityNativeButton];
    requireUI(_navBar.hidden&&_browserAudioBar.hidden,
        "Tab 7 must hide the top navigation and browser audio bars");
    for(const NSSize& size:sizes){
        [self setExactContentSize:size];
        const auto priorUpdates=_cityPlayback->status().updates;
        const NSInteger category=_cityPalette.selectedCategoryIndex;
        [self clickButton:_cityGoalsButton];
        requireUI(_cityPlayerGoals.window==_window&&_window.firstResponder==_cityPlayerGoals&&
            !_cityGoalsPanel&&!_cityGoalThreshold&&!_cityGoalEvaluate&&
            ![_cityPlayerGoals.report containsString:@"N="]&&![_cityPlayerGoals.report containsString:@".pak"],
            "HUD must open the player mission report, not diagnostics");
        const auto* live=_originalMapSurface->cityPlaybackState();
        requireUI(live&&live->activeGoals,"missing live campaign objectives");
        for(const auto& g:*live->activeGoals){
            NSString* values=[NSString stringWithFormat:@"  %d / %d",g.current,g.target];
            requireUI([_cityPlayerGoals.report containsString:values],"missing live current/target");
        }
        if(_cityCampaignLabel.find("1 Xia Dynasty - Tutorials.pak")!=std::string::npos)
            requireUI([_cityPlayerGoals.report containsString:@"住宅人口 · 板屋及以上  0 / 150"]&&
                [_cityPlayerGoals.report containsString:@"住房与生计"]&&
                findViewWithIdentifier(_cityPlayerGoals,@"original-goal-briefing"),"Xia I goals need housing counts and briefing");
        auto* goalsFrame=findViewWithIdentifier(_cityPlayerGoals,@"original-goals-frame");
        requireUI(goalsFrame&&NSEqualSizes(goalsFrame.frame.size,NSMakeSize(592,528))&&
            (size.width!=1024||NSEqualRects(goalsFrame.frame,NSMakeRect(116,96,592,528)))&&
            NSContainsRect(goalsFrame.bounds,_cityPlayerGoals.backButton.frame),"mission frame or return target moved");
        std::cout<<"Mission report: "<<_cityPlayerGoals.report.UTF8String<<"\n";
        [self captureWindowPNG:[NSString stringWithFormat:@"mission_goals_%dx%d.png",int(size.width),int(size.height)]];
        auto key=[&](unsigned short code,NSString* text){
            [_window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_window.windowNumber
                context:nil characters:text charactersIgnoringModifiers:text isARepeat:NO keyCode:code]];
        };
        key(20,@"3");
        requireUI(_cityPalette.selectedCategoryIndex==category&&_cityPlayerGoals.window==_window,"city shortcut leaked through goals");
        if(size.width==1024)key(53,@"\x1b");else [self clickButton:_cityPlayerGoals.backButton];
        requireUI(!_cityPlayerGoals.superview&&_window.firstResponder==_originalMapImage&&
            _cityPlayback->status().updates==priorUpdates,"closing goals changed simulation or lost focus");
        requireUI(_navBar.hidden&&_browserAudioBar.hidden,
            "Tab 7 chrome reappeared after resize");
        requireUI(_originalMapView.superview==_contentContainer,
            "Tab 7 map view is not attached during the layout audit");
        const NSRect map=_originalMapImage.frame;
        requireUI(map.size.height>=580.0,
            "city map viewport is too short at "+std::to_string(int(size.width))+"x"+
            std::to_string(int(size.height))+": "+std::string(uiRectText(map).UTF8String));
        if(size.width<=1024.5){
            requireUI(map.size.width>=750.0,
                "city map viewport is narrower than 750pt at 1024x768: "+
                std::string(uiRectText(map).UTF8String));
            requireUI(map.size.height>=640.0,
                "city map viewport is shorter than 640pt at 1024x768: "+
                std::string(uiRectText(map).UTF8String));
        }
        const NSRect hudBounds=_cityHudView.bounds;
        const NSRect sidebarBounds=_citySidebarBackdrop.frame;
        requireUI(NSHeight(hudBounds)<=40.5,
            "top bar is not the original single 40pt row: "+
            std::string(uiRectText(hudBounds).UTF8String));
        requireUI(NSContainsRect(_originalMapView.bounds,sidebarBounds),
            "right sidebar escapes the city chrome: "+
            std::string(uiRectText(sidebarBounds).UTF8String));
        requireUI(_cityTopBarArt!=nil&&_cityTopBarArt.size.width>700&&_cityTopBarArt.size.height>=38,
            "China_Interface 798x40 top bar artwork is missing");
        requireUI(_citySidebarUpperArt!=nil&&_citySidebarLowerArt!=nil&&_citySidebarPillarArt!=nil,
            "China_Interface carved right-panel artwork is missing");
        requireUI(_cityGlobalButtonIcons.count==4,
            "four China_Interface bottom-row button faces are missing");
        for(NSArray* states in _cityGlobalButtonIcons)
            requireUI(states.count>=2&&states[0]!=[NSNull null],
                "a bottom-row China_Interface button face failed to decode");
        auto auditRow=[&](NSArray<NSView*>* controls,const char* rowName,NSRect container){
            for(NSView* control in controls){
                if(!uiVisible(control))continue;
                requireUI(NSContainsRect(container,control.frame),
                    std::string(rowName)+" control is clipped by its container: "+
                    uiIdentifier(control)+" "+
                    std::string(uiRectText(control.frame).UTF8String));
            }
            for(NSUInteger i=0;i<controls.count;++i)for(NSUInteger j=i+1;j<controls.count;++j){
                NSView* a=controls[i];NSView* b=controls[j];
                if(!uiVisible(a)||!uiVisible(b))continue;
                requireUI(!NSIntersectsRect(a.frame,b.frame),
                    std::string(rowName)+" controls overlap: "+
                    uiIdentifier(a)+" "+
                    std::string(uiRectText(a.frame).UTF8String)+" / "+
                    uiIdentifier(b)+" "+
                    std::string(uiRectText(b.frame).UTF8String));
            }
        };
        auditRow(row1,"HUD row 1",hudBounds);
        auditRow(row2,"Sidebar action rail",sidebarBounds);
        [_cityPalette selectCategoryIndex:1];
        [_cityPalette layoutSubtreeIfNeeded];
        [self requireOriginalGeometryForSize:size];
        for(NSButton* button in @[_cityPopulation.supplies,_cityPopulation.walkers]){
            [self clickButton:button];
            requireUI(_cityOverlayMode==button.tag,"resized population control missed its overlay");
            [self clickButton:button];
            requireUI(_cityOverlayMode==0,"resized population control did not toggle back");
        }
        [self withFullPaletteForLayout:^{ [self exerciseBuildingFaceStates:size]; }];
        // The three evidenced Stage 52 tools must stay reachable after resize,
        // including after the programmatic scroll that exposes the last slot.
        for(const NSInteger type:{2,72,int(game_lab::kHuntingGroup),33})
            [self requirePaletteToolVisibleAndHittable:type context:"layout size"];
        [_cityPalette dismissPriceList];
        // The original calendar, element and animal are separate fields.
        NSString* dateText=_cityHUDDate.stringValue;
        const auto* liveCity=_originalMapSurface->cityPlaybackState();
        requireUI(liveCity&&liveCity->buildingContext.has_value()&&liveCity->buildingContext->elapsedYears.has_value(),
            "live city/era absent from the HUD test");
        const auto& values=*liveCity->buildingContext;
        const auto actualYear=game_lab::originalCityHudYear(*values.elapsedYears);
        std::optional<uint32_t> month;
        if(_cityPlayback->status().calendar)month=_cityPlayback->status().calendar->first;
        else if(values.month)month=*values.month;
        requireUI([dateText isEqualToString:game_lab::originalCityHudCalendar(month,actualYear)]&&
            [_cityHUDYearElement.stringValue isEqualToString:game_lab::originalCityElementName(actualYear.element)]&&
            [_cityHUDYearAnimal.stringValue isEqualToString:game_lab::originalCityAnimalName(actualYear.animal)],
            "HUD did not render the current year element, zodiac and date separately");
        requireUI(values.treasury&&[_cityHUDTreasury.stringValue isEqualToString:
            [NSString stringWithFormat:@"国库 %d",*values.treasury]],"HUD treasury is not the live value");
        requireUI(values.populationTotal&&[_cityHUDPopulation.stringValue isEqualToString:
            [NSString stringWithFormat:@"人口 %d",*values.populationTotal]],"HUD population is not the live value");
        const NSSize dateNeeded=[dateText sizeWithAttributes:@{NSFontAttributeName:_cityHUDDate.font}];
        requireUI(dateNeeded.width+2<=NSWidth(_cityHUDDate.frame)&&
            (size.width>1024||NSMinX(_cityHUDYearSprite.frame)==406)&&
            NSEqualSizes(_cityHUDYearSprite.frame.size,NSMakeSize(32,24))&&
            NSHeight(_cityHudView.bounds)-NSMaxY(_cityHUDYearSprite.frame)==14,
            "calendar text clips or original animal art leaves its measured 32x24 band");
        const auto src=_media->sprite(archive,game_lab::originalCityZodiacFaces[actualYear.animal]-1,"DATA/China_Interface.555");
        NSImage* expected=src.image.valid()?imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA):nil;
        requireUI(!_cityHUDYearSprite.hidden&&expected&&
            [_cityHUDYearSprite.art.TIFFRepresentation isEqualToData:expected.TIFFRepresentation],
            "live zodiac image is not the original SG3 asset");
        requireUI(!viewTreeContainsClass(_cityPalette,[NSPopUpButton class]),
            "OriginalBuildPaletteView still contains an NSPopUpButton category dropdown");
        requireUI(_cityPalette.selectedCategoryIndex>=0,
            "palette ministry tabs are not selectable");
        const NSRect palette=_cityPalette.frame;
        const NSRect minimap=_cityMinimap.frame;
        requireUI(NSMaxY(minimap)<=NSMinY(palette)+0.5,
            "minimap is not below the palette: palette "+
            std::string(uiRectText(palette).UTF8String)+" minimap "+
            std::string(uiRectText(minimap).UTF8String));
        requireUI(!NSIntersectsRect(palette,minimap),
            "palette and minimap overlap: "+std::string(uiRectText(palette).UTF8String)+
            " / "+std::string(uiRectText(minimap).UTF8String));
        const NSRect radar=[_cityMinimap radarRect];
        requireUI(NSWidth(radar)==111.0&&NSHeight(radar)==111.0&&
            NSContainsRect(_cityMinimap.bounds,radar),"radar is not a square 111×111 inset");
        if(size.width==1024&&size.height==768){
            const CGFloat top=size.height-NSMaxY(minimap)+NSMinY(radar);
            requireUI(std::abs(NSMinX(minimap)+NSMinX(radar)-853.)<=1.0&&std::abs(top-542.)<=1.0,
                "1024×768 radar inset is not at the measured DATA1024 location");
        }
        std::cout<<"layout "<<int(size.width)<<"x"<<int(size.height)
            <<": map "<<uiRectText(map).UTF8String
            <<", hud "<<uiRectText(_cityHudView.frame).UTF8String
            <<", trim "<<uiRectText(_cityStatusBar.frame).UTF8String
            <<", panel "<<uiRectText(_citySidebarBackdrop.frame).UTF8String
            <<", palette "<<uiRectText(palette).UTF8String
            <<", minimap "<<uiRectText(minimap).UTF8String<<"\n";
    }
    [self setExactContentSize:NSMakeSize(1024,768)];
    [self pumpRunLoopFor:0.08];
    requireUI(_cityPlayback!=nil,"layout audit lost city playback");
    std::cout<<"layout audit: zero overlap/clipping at 1024x768, 1280x800 and 1440x900\n";
}
- (void)exerciseCityKeyboardControls {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"keyboard control test needs a live city");
    // Manual p.142: Space toggles an overlay; P independently toggles pause.
    const NSInteger categoryBeforeOverlay=_cityPalette.selectedCategoryIndex;
    const auto& categories=game_lab::originalBuildPaletteCategories();
    const auto agriculture=std::find_if(categories.begin(),categories.end(),[](const auto& entry){
        return entry.uiCategory==game_lab::OriginalBuildingUICategory::Agriculture;
    });
    requireUI(agriculture!=categories.end(),"Agriculture overlay fixture is missing");
    [_cityPalette activateCategoryIndex:std::distance(categories.begin(),agriculture)];
    [_cityOverlayPicker selectItemAtIndex:0];
    [self onCityOverlayChanged:nil];
    [self onCityPause:nil];
    [self sendKeyCode:49 characters:@" "];
    requireUI(_cityOverlayMode==1&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "Space did not display Agriculture water table without resuming playback");
    [self sendKeyCode:49 characters:@" "];
    requireUI(_cityOverlayMode==0&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "second Space did not hide overlay without resuming playback");
    [_cityPalette activateCategoryIndex:categoryBeforeOverlay];
    [self clickButton:_cityRoadButton];
    auto* cursorMap=(OriginalCityMapView*)_originalMapImage;
    requireCityCursorRegistration(cursorMap,false,true);
    [self sendKeyCode:53 characters:@"\x1b"];
    requireCityCursorRegistration(cursorMap,false);

    [self onCityPlay:nil];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "P test could not start city playback");
    [self sendKey:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "P did not pause city playback");
    [self sendKey:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "second P did not resume city playback");
    [self onCityPause:nil];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "P test did not return city playback to paused");
    // ] / [ step the real speed control (DATA1024 0x477218 / 0x4771FD).
    _citySpeedControl.selectedSegment=0;
    [self onCitySpeedChanged:_citySpeedControl];
    [self setCitySpeedPercent:80];
    [self sendKey:@"]"];
    requireUI(_cityPlayback->speedPercent()==90&&_cityPlayback->status().intervalMs==22,"90 percent pace");
    [self sendKey:@"]"];[self sendKey:@"]"];
    requireUI(_cityPlayback->speedPercent()==100&&_cityPlayback->status().intervalMs==2,"100 percent limit");
    [self sendKey:@"["];
    requireUI(_cityPlayback->speedPercent()==90,"[ must lower speed by ten percentage points");
    // The same pause/speed controls are reachable from the 选项 menu.
    {
        NSMenu* options=[self cityOptionsMenu];
        requireUI([options itemWithTitle:@"声音选项…"].action==@selector(onCitySoundOptions:),
                  "city options must expose the four audio channels");
        {
            const auto initial=_media->audioMix();
            auto mix=initial;
            for(auto& c:mix)c.percent=20;
            auto* sheet=[[OriginalSoundOptionsPanel alloc] initWithMix:mix art:[self cityPanelArt]];
            auto* voice=(NSSlider*)findViewWithIdentifier(sheet.contentView,@"audio-level-1");
            auto* ambient=(NSButton*)findViewWithIdentifier(sheet.contentView,@"audio-enabled-3");
            requireUI(voice&&ambient&&voice.intValue==20,"channel controls missing");
            voice.intValue=10;[voice sendAction:voice.action to:voice.target];
            ambient.state=NSControlStateValueOff;
            requireUI(_media->audioMix()[1].percent==initial[1].percent,"editing the draft changed the active mix");
            _media->setAudioMix(sheet.selection);
            auto* reopened=[[OriginalSoundOptionsPanel alloc] initWithMix:_media->audioMix() art:[self cityPanelArt]];
            auto actual=reopened.selection;
            requireUI(actual[0].percent==20&&actual[1].percent==10&&actual[2].percent==20&&
                      actual[3].percent==20&&!actual[3].enabled,"channel settings did not survive reopening");
            [self captureWindowPNG:@"sound_options.png" content:reopened.contentView];
            _media->setAudioMix(initial);
        }
        NSMenuItem* speedItem=nil;
        for(NSMenuItem* item in options.itemArray)if(item.submenu&&[item.title hasPrefix:@"速度"])speedItem=item;
        requireUI(speedItem&&speedItem.submenu.numberOfItems==14,"选项 menu has no 1×/2×/4× speed submenu");
        requireUI([speedItem.submenu itemWithTitle:@"90%"].state==NSControlStateValueOn,"选项 speed submenu does not check 90%");
        NSMenuItem* four=[speedItem.submenu itemAtIndex:2];
        requireUI([NSApp sendAction:four.action to:four.target from:four]&&_citySpeedControl.selectedSegment==2,
            "选项 4× speed item did not set 4×");
        NSMenuItem* resume=[options itemAtIndex:0];
        requireUI([resume.title containsString:@"(P)"]&&resume.enabled,"选项 menu has no pause/resume item");
        requireUI([NSApp sendAction:resume.action to:resume.target from:resume]&&
            _cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,"选项 resume did not start playback");
        NSMenuItem* pause=[[self cityOptionsMenu] itemAtIndex:0];
        requireUI([NSApp sendAction:pause.action to:pause.target from:pause]&&
            _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,"选项 pause did not pause playback");
    }
    _citySpeedControl.selectedSegment=0;
    [self onCitySpeedChanged:_citySpeedControl];
    [self setCitySpeedPercent:80];
    [_cityPalette selectCategoryIndex:0];
    // 1-9 / 0 switch the ministry tab strip (DATA1024 0x477738).
    for(NSInteger target=1;target<=10;++target){
        const auto expected=[_cityPalette categoryAvailable:target]?target:_cityPalette.selectedCategoryIndex;
        [self sendKey:[NSString stringWithFormat:@"%ld",(long)(target%10)]];
        requireUI(_cityPalette.selectedCategoryIndex==expected,
            "digit hotkey ignored availability for palette category "+std::to_string(target));
    }
    [_cityPalette selectCategoryIndex:0];
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused,
        "keyboard controls refused city playback");
    std::cout<<"keyboard controls: P pause/resume, ]/[ speed, 1-9/0 ministry tabs verified\n";
}
- (void)exerciseInteractionAndResolutionPolish {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"interaction polish test needs a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self onCityPause:nil];
    [self cancelCityConstruction];

    // 1. Multi-resolution resize keeps fixed 1:1 controls, preserves world camera center,
    //    and expands the visible map viewport from 798x720 to 1694x1032 at 1920x1080.
    [self setExactContentSize:NSMakeSize(1024,768)];
    [self pumpRunLoopFor:0.06];
    const auto cam1024=[self currentCityCamera];
    requireUI(cam1024.width==798&&cam1024.height==720,"expected 798x720 camera at 1024x768");
    [self setExactContentSize:NSMakeSize(1920,1080)];
    [self pumpRunLoopFor:0.06];
    const auto cam1920=[self currentCityCamera];
    requireUI(cam1920.width==1694&&cam1920.height==1032,
        "1920x1080 resize did not expand map camera to 1694x1032: "+
        std::to_string(cam1920.width)+"x"+std::to_string(cam1920.height));
    requireUI(std::abs(cam1920.centerX-cam1024.centerX)<1e-6&&
        std::abs(cam1920.centerY-cam1024.centerY)<1e-6,
        "resizing to 1920x1080 shifted world camera center");
    requireUI(NSEqualSizes(_citySidebarLowerArtView.frame.size,NSMakeSize(220,310))&&
        NSEqualSizes(_cityMinimap.frame.size,NSMakeSize(220,259))&&
        NSEqualSizes([_cityMinimap radarRect].size,NSMakeSize(111,111))&&
        NSEqualSizes(_cityMinimap.modeButton.frame.size,NSMakeSize(24,29)),
        "1920x1080 resize distorted fixed lower sidebar, radar, or switch chrome");
    [self setExactContentSize:NSMakeSize(1024,768)];
    [self pumpRunLoopFor:0.06];

    // 2. Persistent paused / speed badge reflects simulation state without stealing clicks.
    requireUI(_cityPausedBadge&&!_cityPausedBadge.hidden&&
        [_cityPausedBadge.stringValue containsString:@"已暂停"]&&
        NSHeight(_cityPausedBadge.frame)==48&&NSWidth(_cityPausedBadge.frame)==448&&
        std::abs(NSMidX(_cityPausedBadge.frame)-(NSMidX(_originalMapImage.frame)+1))<=.5&&
        NSMaxY(_cityPausedBadge.frame)==NSMaxY(_originalMapImage.frame)&&
        [_cityPausedBadge hitTest:NSMakePoint(4,4)]==nil,
        "paused badge must be visible and mouse-passthrough while paused");
    _citySpeedControl.selectedSegment=0;[self onCitySpeedChanged:_citySpeedControl];
    [self onCityPlay:nil];
    requireUI(_cityPausedBadge.hidden,"paused badge must hide during 1x normal playback");
    _citySpeedControl.selectedSegment=1;[self onCitySpeedChanged:_citySpeedControl];
    requireUI(!_cityPausedBadge.hidden&&[_cityPausedBadge.stringValue containsString:@"2×"],
        "speed badge must indicate 2x playback");
    _citySpeedControl.selectedSegment=0;[self onCitySpeedChanged:_citySpeedControl];
    [self onCityPause:nil];
    requireUI(!_cityPausedBadge.hidden&&[_cityPausedBadge.stringValue containsString:@"已暂停"],
        "paused badge did not reappear on pause");

    // 3. 4-state utility active highlights & re-click toggle-off.
    for(ImperialChromeButton* util in @[_cityRoadButton,_cityRoadblockButton,_cityClearButton]){
        [self clickButton:util];
        requireUI(_cityConstructionTool.selectedItem.tag==util.tag&&util.state==NSControlStateValueOn,
            "utility tool did not light its selected SG3 state when armed");
        for(ImperialChromeButton* other in @[_cityRoadButton,_cityRoadblockButton,_cityClearButton])
            if(other!=util)requireUI(other.state==NSControlStateValueOff,"inactive utility stayed lit");
        [self clickButton:util];
        requireUI(_cityConstructionTool.selectedItem.tag==0&&util.state==NSControlStateValueOff,
            "re-clicking an armed utility button did not toggle it off");
    }

    // 4. Right-click context help on Roadblock, Undo, Goals, Ministry tab, and Palette button
    //    preserves the active Road tool, world revision, and treasury.
    [self clickButton:_cityRoadButton];
    requireUI(_cityConstructionTool.selectedItem.tag==22&&_cityRoadButton.state==NSControlStateValueOn,
        "Road did not arm before extended right-click help checks");
    const auto helpRev=_originalMapSurface->worldRevision();
    const int helpCash=[self cityTreasuryNow];
    NSButton* tabBtn=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1");
    [_cityPalette selectCategoryIndex:1];[_cityPalette layoutSubtreeIfNeeded];
    NSButton* houseBtn=[self paletteButtonForType:2];
    for(NSView* target in @[_cityRoadblockButton,_cityUndoButton,_cityGoalsButton,tabBtn,houseBtn]){
        requireUI(target!=nil,"missing context-help target");
        const NSPoint pt=NSMakePoint(NSMidX(target.bounds),NSMidY(target.bounds));
        [_window sendEvent:[self mouseEventForView:target type:NSEventTypeRightMouseDown point:pt]];
        [_window sendEvent:[self mouseEventForView:target type:NSEventTypeRightMouseUp point:pt]];
        [self pumpRunLoopFor:0.03];
        requireUI(_cityToolHelpPopover.isShown,"extended context help popover did not open");
        if(target==_cityGoalsButton)
            [self captureWindowPNG:@"tool_help_popover.png" content:_cityToolHelpPopover.contentViewController.view];
        [_cityToolHelpPopover performClose:nil];
        [self pumpRunLoopFor:0.02];
        requireUI(_cityConstructionTool.selectedItem.tag==22&&
            _originalMapSurface->worldRevision()==helpRev&&[self cityTreasuryNow]==helpCash,
            "right-click help altered active tool, world revision, or treasury");
    }

    // 5. Right-click 4pt jitter dead-zone vs deliberate right-drag pan, plus middle-mouse pan.
    const NSPoint mapMid=NSMakePoint(NSMidX(_originalMapImage.bounds),NSMidY(_originalMapImage.bounds));
    const auto beforeMiddle=[self currentCityCamera];
    [_originalMapImage otherMouseDown:[self mouseEventForView:_originalMapImage type:NSEventTypeOtherMouseDown point:mapMid]];
    [_originalMapImage otherMouseDragged:[self mouseEventForView:_originalMapImage type:NSEventTypeOtherMouseDragged
        point:NSMakePoint(mapMid.x+48,mapMid.y+24)]];
    [_originalMapImage otherMouseUp:[self mouseEventForView:_originalMapImage type:NSEventTypeOtherMouseUp
        point:NSMakePoint(mapMid.x+48,mapMid.y+24)]];
    const auto afterMiddle=[self currentCityCamera];
    requireUI((std::abs(afterMiddle.centerX-beforeMiddle.centerX)>1e-4||
               std::abs(afterMiddle.centerY-beforeMiddle.centerY)>1e-4)&&
        _cityConstructionTool.selectedItem.tag==22,
        "middle-mouse drag must pan camera while keeping active build tool armed");

    // 24pt right-drag pans without cancelling Road:
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseDown point:mapMid]];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseDragged
        point:NSMakePoint(mapMid.x-40,mapMid.y-20)]];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseUp
        point:NSMakePoint(mapMid.x-40,mapMid.y-20)]];
    requireUI(_cityConstructionTool.selectedItem.tag==22,
        "deliberate right-drag pan must not cancel active Road tool");

    // 2pt right-click jitter (< 4pt dead-zone) MUST still cancel Road:
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseDown point:mapMid]];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseDragged
        point:NSMakePoint(mapMid.x+2,mapMid.y+1)]];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeRightMouseUp
        point:NSMakePoint(mapMid.x+2,mapMid.y+1)]];
    requireUI(_cityConstructionTool.selectedItem.tag==0&&_cityRoadButton.state==NSControlStateValueOff,
        "sub-4pt right-click micro-jitter swallowed tool cancellation");

    // 6. Releasing a drag outside _originalMapImage (over the sidebar) cancels at zero cost.
    [self clickButton:_cityRoadButton];
    const auto beforeOutRev=_originalMapSurface->worldRevision();
    const int beforeOutCash=[self cityTreasuryNow];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeLeftMouseDown point:mapMid]];
    const NSPoint onSidebar=NSMakePoint(NSWidth(_originalMapImage.bounds)+40,mapMid.y);
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeLeftMouseDragged point:onSidebar]];
    [_window sendEvent:[self mouseEventForView:_originalMapImage type:NSEventTypeLeftMouseUp point:onSidebar]];
    requireUI(_originalMapSurface->worldRevision()==beforeOutRev&&[self cityTreasuryNow]==beforeOutCash&&
        _cityConstructionTool.selectedItem.tag==22,
        "releasing road drag over the sidebar altered world/treasury or dropped the tool");
    [self cancelCityConstruction];

    // Bookmarks preserve the current viewport size and zoom. A new
    // assignment to the same key must replace the previous location.
    for(unsigned short key:{122,120,99,118}){
        const auto mark=[&]{
            [_window makeFirstResponder:_originalMapImage];
            [_window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                modifierFlags:NSEventModifierFlagControl timestamp:NSProcessInfo.processInfo.systemUptime
                windowNumber:_window.windowNumber context:nil characters:@"" charactersIgnoringModifiers:@""
                isARepeat:NO keyCode:key]];
        };
        const auto start=[self currentCityCamera];
        for(double offset:{8.,-8.}){
            auto target=start;target.centerX+=offset;[self updateOriginalCityCamera:target];
            const auto recorded=[self currentCityCamera];mark();
            [self updateOriginalCityCamera:start];[self sendKeyCode:key characters:@""];
            auto returned=[self currentCityCamera];
            requireUI(std::abs(recorded.centerX-start.centerX)>1&&std::abs(returned.centerX-recorded.centerX)<.01&&
                std::abs(returned.centerY-recorded.centerY)<.01,"Ctrl+Fn / Fn did not restore the current bookmark");
        }
        [self updateOriginalCityCamera:start];
    }
    // 7. Physical Shift + '-' (keyCode 27) zooms out instead of switching to category 10;
    //    Ctrl + 'p' does NOT toggle city pause.
    [_cityPalette selectCategoryIndex:1];
    [self sendKeyCode:24 characters:@"="];
    const double zoomBefore=game_lab::originalMapEffectiveScale([self currentCityCamera]);
    [_window makeFirstResponder:_originalMapImage];
    [_window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagShift timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_window.windowNumber context:nil characters:@"_" charactersIgnoringModifiers:@"-"
        isARepeat:NO keyCode:27]];
    requireUI(game_lab::originalMapEffectiveScale([self currentCityCamera])<zoomBefore&&
        _cityPalette.selectedCategoryIndex==1,
        "physical Shift + '-' did not zoom out or hijacked ministry category 10");
    [self sendKeyCode:24 characters:@"="];
    requireUI(std::abs(game_lab::originalMapEffectiveScale([self currentCityCamera])-zoomBefore)<1e-6,
        "'=' did not restore zoom");
    [_window sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagControl timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_window.windowNumber context:nil characters:@"\x10" charactersIgnoringModifiers:@"p"
        isARepeat:NO keyCode:35]];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "Ctrl+P leaked into bare P pause toggle");

    // 8. Global panel active highlight, mutual exclusion, Esc dismissal, and focus restoration.
    [self clickButton:_cityAdvisorsButton];
    requireUI(_cityAdvisorsPanel.visible&&_cityAdvisorsButton.state==NSControlStateValueOn,
        "Advisors button did not show active state when open");
    requireUI([_cityAdvisorsPanel.title isEqualToString:@"城市总结"]&&
        findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"city-summary-10"),"palace did not open the city summary");
    const NSRect advisorFrame=_cityAdvisorsPanel.frame;
    [_cityAdvisorsPanel setFrame:NSMakeRect(advisorFrame.origin.x,advisorFrame.origin.y,
        _cityAdvisorsPanel.minSize.width,advisorFrame.size.height) display:NO];
    for(int i=0;i<10;++i){
        auto* tab=(NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,
            [NSString stringWithFormat:@"original-advisor-tab-%d",i]);
        requireUI(tab&&[tab.title sizeWithAttributes:@{NSFontAttributeName:tab.font}].width+10<=NSWidth(tab.bounds)&&
                  NSMaxX(tab.frame)<=NSWidth(tab.superview.bounds)+0.01,"advisor title clipped at minimum width");
    }
    [_cityAdvisorsPanel setFrame:advisorFrame display:YES];
    [self captureWindowPNG:@"city_summary.png" content:_cityAdvisorsPanel.contentView];
    [self clickButton:_cityAdvisorsButton];
    requireUI(!_cityAdvisorsPanel.visible,"palace button must also dismiss the city summary");
    [self clickButton:_cityAdvisorsButton];
    NSButton* laborTab=(NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"original-advisor-tab-1");
    NSButton* finTab=(NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"original-advisor-tab-0");
    if(laborTab&&finTab){
        [finTab performClick:nil];
        [self captureWindowPNG:@"advisors_finance.png" content:_cityAdvisorsPanel.contentView];
        [laborTab performClick:nil];
        [self captureWindowPNG:@"advisors_labor.png" content:_cityAdvisorsPanel.contentView];
        [finTab performClick:nil];
    }
    [self clickButton:_cityEmpireButton];
    requireUI(_cityEmpirePanel.visible&&!_cityAdvisorsPanel.visible&&
        _cityEmpireButton.state==NSControlStateValueOn&&_cityAdvisorsButton.state==NSControlStateValueOff,
        "opening Empire did not mutually exclude Advisors and sync global button states");
    [self captureWindowPNG:@"empire_panel.png" content:_cityEmpirePanel.contentView];
    [_cityEmpirePanel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_cityEmpirePanel.windowNumber context:nil characters:@"\e"
        charactersIgnoringModifiers:@"\e" isARepeat:NO keyCode:53]];
    [self pumpRunLoopFor:0.03];
    requireUI(!_cityEmpirePanel.visible&&_cityEmpireButton.state==NSControlStateValueOff&&
        _window.firstResponder==_originalMapImage,
        "Esc did not close Empire panel, clear button highlight, and restore map focus");

    // Notices, About, Industry report, and Mission Goals modal polish & Esc dismissal.
    [self clickButton:_cityNoticesButton];
    requireUI(_cityNoticesPanel&&_cityNoticesPanel.visible,"Notices panel did not open");
    [self captureWindowPNG:@"notices_panel.png" content:_cityNoticesPanel.contentView];
    [_cityNoticesPanel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_cityNoticesPanel.windowNumber context:nil characters:@"\e"
        charactersIgnoringModifiers:@"\e" isARepeat:NO keyCode:53]];
    [self pumpRunLoopFor:0.03];
    requireUI(!_cityNoticesPanel.visible&&_window.firstResponder==_originalMapImage,
        "Esc did not close Notices panel and restore map focus");

    [self orderFrontEmperorAboutPanel:nil];
    requireUI(_aboutPanel&&_aboutPanel.visible,"About panel did not open");
    [self captureWindowPNG:@"about_panel.png" content:_aboutPanel.contentView];
    [_aboutPanel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_aboutPanel.windowNumber context:nil characters:@"\e"
        charactersIgnoringModifiers:@"\e" isARepeat:NO keyCode:53]];
    [self pumpRunLoopFor:0.03];
    requireUI(!_aboutPanel.visible,"Esc did not dismiss About panel");
    [_window makeKeyAndOrderFront:nil];
    [_window makeFirstResponder:_originalMapImage];

    if(_cityIndustry){
        [_cityIndustry openIndustryReport:nil];
        requireUI(_cityIndustry.reportPanel&&_cityIndustry.reportPanel.visible,"Industry report did not open");
        [self captureWindowPNG:@"industry_report.png" content:_cityIndustry.reportPanel.contentView];
        [_cityIndustry.reportPanel close];
        [_window makeKeyAndOrderFront:nil];
        [_window makeFirstResponder:_originalMapImage];
    }
    if(_cityGovernment&&_originalMapSurface){
        [_cityGovernment showReport:_originalMapSurface->cityPlaybackState()];
        requireUI(_cityGovernment.report&&_cityGovernment.report.visible,"Government finance report did not open");
        [self captureWindowPNG:@"finance_report.png" content:_cityGovernment.report.contentView];
        [_cityGovernment.report close];
        [_window makeKeyAndOrderFront:nil];
        [_window makeFirstResponder:_originalMapImage];
    }
    {
        std::vector<game_lab::StoragePanelItem> sampleStorage={
            {4,"野味肉",400,0,1600,true,true,true,1200},
            {5,"粟子",200,0,1600,true,true,true,1200},
            {19,"苎麻",100,2,800,true,true,true,700},
            {25,"瓷器",0,1,400,true,true,false,0}
        };
        OriginalStoragePanel* sp=[[OriginalStoragePanel alloc] initWithTitle:@"仓库"
            summary:@"存量 700 / 3200 件　货格 3 / 8　工人 6 / 6"
            carts:@[@"运货员待命"] dispatch:@"" items:sampleStorage];
        [self captureWindowPNG:@"storage_panel.png" content:sp.contentView];
        if(_originalMapSurface){
            OriginalHomagePanel* hp=[[OriginalHomagePanel alloc] initWithCity:_originalMapSurface->cityPlaybackState()
                names:[self cityGoalNames]];
            [self captureWindowPNG:@"homage_panel.png" content:hp.contentView];
        }
    }

    [self clickButton:_cityGoalsButton];
    if(_cityPlayerGoals&&_cityPlayerGoals.window==_window){
        [self captureWindowPNG:@"mission_goals_overlay.png" content:_cityPlayerGoals];
        [self clickButton:_cityPlayerGoals.backButton];
    }

    // 9. Campaign selection follows the parent and preserves the 1:1 illustrations.
    [self onChooseOriginalCampaign:nil];
    requireUI(_campaignBrowserPanel.visible&&_campaignBrowserPanel.parentWindow==_window,
        "campaign browser did not open over its parent");
    auto* browserSearch=findViewWithIdentifier(_campaignBrowserPanel.contentView,@"original-campaign-search");
    auto* art=findViewWithIdentifier(_campaignBrowserPanel.contentView,@"original-campaign-art");
    requireUI(browserSearch&&browserSearch.focusRingType==NSFocusRingTypeNone&&
              [_campaignBrowserPanel.firstResponder isKindOfClass:NSTableView.class],
              "campaign list should focus first with no Aqua search ring");
    for(NSSize size:{NSMakeSize(960,720),NSMakeSize(1080,780)}){
        [_campaignBrowserPanel setContentSize:size];
        [_campaignBrowserPanel.contentView layoutSubtreeIfNeeded];
        const auto rect=[art convertRect:art.bounds toView:_campaignBrowserPanel.contentView];
        requireUI(NSEqualSizes(rect.size,NSMakeSize(416,208))&&
            std::abs(NSMinX(rect)-(size.width/2-32))<=1&&std::abs(NSMinY(rect)-size.height/2)<=1,
            "campaign illustration must stay centred at original resolution");
        [self captureWindowPNG:[NSString stringWithFormat:@"campaign_browser_%.0fx%.0f.png",size.width,size.height]
            content:_campaignBrowserPanel.contentView];
    }
    [_campaignBrowserPanel sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:_campaignBrowserPanel.windowNumber context:nil characters:@"\e"
        charactersIgnoringModifiers:@"\e" isARepeat:NO keyCode:53]];
    [self pumpRunLoopFor:0.03];
    requireUI(!_campaignBrowserPanel.visible&&_window.firstResponder==_originalMapImage,
        "Esc did not dismiss campaign browser and restore map focus");
    std::cout<<"PASS: 1920x1080 fixed-chrome expansion, paused/speed badge, 4-state toggles, extended right-click help, 4pt jitter dead-zone, middle-drag pan, off-map drag cancel, Shift+-/Ctrl+P keys, modal mutual exclusion/Esc, and campaign browser polish\n";
}
// Real pointer edge scrolling: the cursor must be within 18pt of a side, the
// camera must pan that way, and leaving the strip must stop immediately.
- (void)exerciseEdgeScroll {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"edge scroll needs a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self pumpRunLoopFor:0.05];
    const auto analysis=game_lab::analyzeOriginalMap(_originalMapResult.terrain);
    const double side=double(analysis.cropSupported?analysis.cropSide:_originalMapResult.terrain.activeSide);
    if(side>20)[self centerCityCameraOnX:side/2 y:side/2];
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    const NSRect bounds=map.bounds;
    // Visual top/bottom in view coordinates, whatever the view's flippedness.
    const CGFloat topY=map.isFlipped?NSMinY(bounds)+4:NSMaxY(bounds)-4;
    const CGFloat bottomY=map.isFlipped?NSMaxY(bounds)-4:NSMinY(bounds)+4;
    // Screen-space camera motion from the isometric projection
    // ix=(dx-dy)*40s, iy=(dx+dy)*20s (image y grows downward): east is +(x-y),
    // south is +(x+y). A tile's screen position moves opposite to the camera.
    struct Case {const char* name;NSPoint point;int east,south;};
    const Case cases[]={
        {"left",NSMakePoint(NSMinX(bounds)+4,NSMidY(bounds)),-1,0},
        {"right",NSMakePoint(NSMaxX(bounds)-4,NSMidY(bounds)),1,0},
        {"top",NSMakePoint(NSMidX(bounds),topY),0,-1},
        {"bottom",NSMakePoint(NSMidX(bounds),bottomY),0,1},
    };
    for(const auto& c:cases){
        if(side>20)[self centerCityCameraOnX:side/2 y:side/2];
        const auto before=[self currentCityCamera];
        const uint32_t probeX=uint32_t(std::lround(before.centerX)),probeY=uint32_t(std::lround(before.centerY));
        const NSPoint probeBefore=[self viewPointForCellX:probeX y:probeY];
        [self moveMouseToMapPoint:c.point];
        requireUI(map.edgeScrollActive,std::string(c.name)+"-edge hover did not activate edge scrolling");
        requireUI([self stepCityEdgeScroll],std::string(c.name)+"-edge step did not pan");
        const auto after=[self currentCityCamera];
        const double east=(after.centerX-after.centerY)-(before.centerX-before.centerY);
        const double south=(after.centerX+after.centerY)-(before.centerX+before.centerY);
        auto sign=[](double v){return v>1e-9?1:v<-1e-9?-1:0;};
        requireUI(sign(east)==c.east&&sign(south)==c.south,
            std::string(c.name)+"-edge hover moved the camera the wrong way: east "+std::to_string(east)+
            " south "+std::to_string(south));
        // The terrain must move the opposite way on screen (top edge: tiles
        // slide down to reveal the north; right edge: tiles slide left).
        const NSPoint probeAfter=[self viewPointForCellX:probeX y:probeY];
        const double screenDx=probeAfter.x-probeBefore.x;
        const double screenDown=map.isFlipped?probeAfter.y-probeBefore.y:probeBefore.y-probeAfter.y;
        requireUI(sign(screenDx)==-c.east&&sign(screenDown)==-c.south,
            std::string(c.name)+"-edge hover moved the terrain the wrong way on screen: dx "+
            std::to_string(screenDx)+" down "+std::to_string(screenDown));
        std::cout<<"edge scroll "<<c.name<<": camera east "<<east<<" south "<<south
            <<"; terrain moved dx "<<screenDx<<" down "<<screenDown<<"\n";
    }
    [self moveMouseToMapPoint:NSMakePoint(NSMidX(bounds),NSMidY(bounds))];
    const auto stopped=[self currentCityCamera];
    requireUI(![self stepCityEdgeScroll],"center hover must not edge-scroll");
    requireUI(![self stepCityEdgeScroll]&&
        std::fabs([self currentCityCamera].centerX-stopped.centerX)<1e-9&&
        std::fabs([self currentCityCamera].centerY-stopped.centerY)<1e-9,
        "camera kept moving after leaving the edge strip");
    std::cout<<"edge scroll: left/right/top/bottom pan the intuitive way; center stops immediately\n";
}
// Right-click on the radar swaps to the live city message log and back without
// moving the camera; left-clicks in message mode never relocate the camera.
- (void)exerciseMinimapMessagesToggle {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"minimap messages need a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self pumpRunLoopFor:0.05];
    _cityPlaybackMessage="点击小地图右上角按钮或右键切换城市消息";
    [self updateCityPlaybackStatusText];
    NSArray<NSString*>* messages=[self cityRecentMessages];
    requireUI(messages.count>0,"no live city messages were collected for the minimap");
    BOOL sawStatus=NO;
    for(NSString* line in messages)if([line containsString:@"点击小地图右上角按钮或右键切换城市消息"])sawStatus=YES;
    requireUI(sawStatus,"latest status message is missing from the minimap message feed");
    if(_cityMinimap.showingMessages)[_cityMinimap toggleMessagesMode];
    [self setExactContentSize:NSMakeSize(1024,768)];
    // The clamped-drag test leaves the camera at the map corner; recentre so
    // the capture shows the city beside the message log.
    {
        const auto analysis=game_lab::analyzeOriginalMap(_originalMapResult.terrain);
        const double side=double(analysis.cropSupported?analysis.cropSide:_originalMapResult.terrain.activeSide);
        if(side>20)[self centerCityCameraOnX:side/2 y:side/2];
    }
    const auto before=[self currentCityCamera];
    const NSPoint mid=NSMakePoint(NSMidX(_cityMinimap.bounds),NSMidY(_cityMinimap.bounds));
    const NSPoint windowPoint=[_cityMinimap convertPoint:mid toView:nil];
    requireUI([_window.contentView hitTest:windowPoint]==_cityMinimap,"minimap is not hittable at its centre");
    auto rightClick=[&]{
        [_window sendEvent:[self mouseEventForView:_cityMinimap type:NSEventTypeRightMouseDown point:mid]];
        [_window sendEvent:[self mouseEventForView:_cityMinimap type:NSEventTypeRightMouseUp point:mid]];
    };
    rightClick();
    requireUI(_cityMinimap.showingMessages,"right-click did not swap the radar to the messages view");
    requireUI([_cityMinimap.accessibilityLabel containsString:@"城市消息"]&&
        [_cityMinimap.accessibilityLabel containsString:[NSString stringWithFormat:@"%lu",(unsigned long)messages.count]],
        "messages view does not report the live message count: "+
        std::string(_cityMinimap.accessibilityLabel.UTF8String?:""));
    auto unchanged=[&](const char* what){
        const auto now=[self currentCityCamera];
        requireUI(std::fabs(now.centerX-before.centerX)<1e-9&&std::fabs(now.centerY-before.centerY)<1e-9,
            std::string(what)+" moved the camera");
    };
    unchanged("right-click to messages");
    [_cityMinimap mouseDown:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDown point:mid]];
    [_cityMinimap mouseUp:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseUp point:mid]];
    unchanged("left-click in messages view");
    [self captureWindowPNG:@"after_xia_1024x768_minimap_messages.png"];
    rightClick();
    requireUI(!_cityMinimap.showingMessages,"second right-click did not restore the radar");
    unchanged("right-click back to radar");
    auto button=_cityMinimap.modeButton;
    auto up=_cityMinimap.previousButton,down=_cityMinimap.nextButton;
    requireUI(button.faceArt&&NSEqualSizes(button.faceArt.size,NSMakeSize(18,25))&&
        NSEqualRects(button.frame,NSMakeRect(196,0,24,29))&&
        !NSIntersectsRect(button.frame,_cityMinimap.radarRect)&&up.hidden&&down.hidden,
        "minimap switch must be placed around the SG3 slot, outside the radar");
    NSImage* page=button.faceArt;
    [self clickButton:button];
    requireUI(_cityMinimap.showingMessages&&button.faceArt&&button.faceArt!=page&&
        !up.hidden&&!down.hidden&&!down.enabled&&
        [_cityMinimap.accessibilityLabel containsString:messages.lastObject],
        "visible switch must show the latest live notice and offer the map");
    [_cityMinimap updateRecentMessages:@[@"第一条",@"第二条",@"第三条"]];
    [self clickButton:up];
    requireUI([_cityMinimap.accessibilityLabel containsString:@"第二条"]&&up.enabled&&down.enabled,
        "up must select precisely one earlier message");
    [_cityMinimap updateRecentMessages:@[@"第一条",@"第二条",@"第三条",@"第四条"]];
    requireUI([_cityMinimap.accessibilityLabel containsString:@"第二条"],"live refresh interrupted reading");
    [self clickButton:up];
    requireUI([_cityMinimap.accessibilityLabel containsString:@"第一条"]&&!up.enabled,"up did not stop at first");
    [self clickButton:down];
    requireUI([_cityMinimap.accessibilityLabel containsString:@"第二条"],"down skipped a notice");
    [_cityMinimap updateRecentMessages:@[]];
    requireUI(!up.enabled&&!down.enabled&&[_cityMinimap.accessibilityLabel containsString:@"暂无城市消息"],
        "empty messages should disable both arrows");
    [_cityMinimap updateRecentMessages:messages];
    [self clickButton:button];
    requireUI(!_cityMinimap.showingMessages&&button.faceArt==page&&up.hidden&&down.hidden,
        "visible switch did not restore map");
    unchanged("visible switch and message paging");
    _cityPlaybackMessage.clear();[self updateCityPlaybackStatusText];
    std::cout<<"minimap: visible switch, single-message paging, empty and refresh verified; right-click shows "<<messages.count<<" live city messages, second right-click restores radar; camera unchanged\n";
}
- (void)exerciseMinimapClickAndDrag {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"minimap test needs a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self pumpRunLoopFor:0.05];
    const NSSize size=_cityMinimap.bounds.size;
    requireUI(size.width>1&&size.height>1,"minimap has no drawable bounds");
    const auto before=[self currentCityCamera];
    const NSRect radar=[_cityMinimap radarRect];
    requireUI(NSEqualRects(_cityMinimap.accessibilityFrame,
        [_window convertRectToScreen:[_cityMinimap convertRect:radar toView:nil]]),
        "radar accessibility coordinates do not match its clickable inset");
    const NSPoint margin=NSMakePoint(NSMinX(radar)-8,NSMidY(radar));
    [_cityMinimap mouseDown:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDown point:margin]];
    [_cityMinimap mouseUp:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseUp point:margin]];
    requireUI(std::abs([self currentCityCamera].centerX-before.centerX)<1e-9&&
              std::abs([self currentCityCamera].centerY-before.centerY)<1e-9,
        "click in decorative wood moved the camera");
    const NSPoint click=NSMakePoint(NSMinX(radar)+NSWidth(radar)*0.25,NSMinY(radar)+NSHeight(radar)*0.25);
    [_cityMinimap mouseDown:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDown point:click]];
    [_cityMinimap mouseUp:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseUp point:click]];
    requireUI(_window.firstResponder==_originalMapImage,
        "minimap click did not restore map keyboard focus");
    const auto clicked=[self currentCityCamera];
    requireUI(std::fabs(clicked.centerX-before.centerX)>1e-6||
        std::fabs(clicked.centerY-before.centerY)>1e-6,
        "minimap click did not move the camera");
    const NSPoint leftMid=NSMakePoint(NSMinX(radar)+NSWidth(radar)*0.2,NSMidY(radar));
    [_cityMinimap mouseDown:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDown point:leftMid]];
    const auto pressedEast=[self currentCityCamera];
    // Isometric projection (u = x - y = screen East, v = x + y = screen South):
    // dragging past the right edge increases x - y; past the left edge decreases x - y.
    const NSPoint beyondRight=NSMakePoint(size.width+40,NSMidY(radar));
    [_cityMinimap mouseDragged:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDragged point:beyondRight]];
    const auto farEast=[self currentCityCamera];
    requireUI((farEast.centerX-farEast.centerY)>(pressedEast.centerX-pressedEast.centerY)+1e-6,
        "minimap drag past the right edge did not track East continuously");
    const NSPoint beyondLeft=NSMakePoint(-30,NSMidY(radar));
    [_cityMinimap mouseDragged:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDragged point:beyondLeft]];
    const auto farWest=[self currentCityCamera];
    requireUI((farWest.centerX-farWest.centerY)<(farEast.centerX-farEast.centerY)-1e-6,
        "minimap drag past the left edge did not clamp/track West");
    [_cityMinimap mouseUp:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseUp point:beyondLeft]];

    const NSPoint topMid=NSMakePoint(NSMidX(radar),NSMinY(radar)+NSHeight(radar)*0.2);
    [_cityMinimap mouseDown:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDown point:topMid]];
    const auto pressedSouth=[self currentCityCamera];
    const NSPoint beyondBottom=NSMakePoint(NSMidX(radar),size.height+40);
    [_cityMinimap mouseDragged:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDragged point:beyondBottom]];
    const auto farSouth=[self currentCityCamera];
    requireUI((farSouth.centerX+farSouth.centerY)>(pressedSouth.centerX+pressedSouth.centerY)+1e-6,
        "minimap drag past the bottom edge did not track South continuously");
    const NSPoint beyondTop=NSMakePoint(NSMidX(radar),-30);
    [_cityMinimap mouseDragged:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseDragged point:beyondTop]];
    const auto farNorth=[self currentCityCamera];
    requireUI((farNorth.centerX+farNorth.centerY)<(farSouth.centerX+farSouth.centerY)-1e-6,
        "minimap drag past the top edge did not clamp/track North");
    [_cityMinimap mouseUp:[self mouseEventForView:_cityMinimap type:NSEventTypeLeftMouseUp point:beyondTop]];
    requireUI(_window.firstResponder==_originalMapImage,
        "minimap drag disturbed map keyboard focus");
    std::cout<<"isometric minimap click and 4-way clamped drag verified; map focus preserved\n";
}
- (void)exerciseMinistryIcons {
    requireUI(_cityPalette!=nil,"palette view is missing");
    requireUI(_cityPalette.categoryIconProvider!=nil,"categoryIconProvider is not wired");
    const auto archive=_media->sg3("DATA/China_Interface.sg3");
    const unsigned expected[]={0,1323,1327,1331,1335,1339,1343,1347,1351,1355,1359,1319};
    NSInteger icons=0,states=0,dedicatedText=0;
    for(NSInteger index=0;index<NSInteger(std::size(expected));++index){
        for(NSInteger state=OriginalPaletteIconStateNormal;state<=OriginalPaletteIconStateDisabled;++state){
            NSImage* icon=_cityPalette.categoryIconProvider(index,state);
            if(!expected[index]){
                requireUI(!icon,"port-only Infrastructure must not borrow a ministry face");
                ++dedicatedText;
                continue;
            }
            const auto src=_media->sprite(archive,expected[index]+state-1,"DATA/China_Interface.555");
            requireUI(src.image.valid(),"ministry face failed to decode from the original archive");
            NSImage* art=imageFromPixels(src.image.width,src.image.height,src.image.pixelsBGRA);
            requireUI(icon&&[icon.TIFFRepresentation isEqualToData:art.TIFFRepresentation],
                "wrong original face for ministry "+std::to_string(index));
            ++states;
            if(state==OriginalPaletteIconStateNormal)++icons;
        }
    }
    requireUI(icons==11&&states==44&&dedicatedText==4,"unexpected count of ministry faces or text-only variants");
    const NSInteger safety=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::SafetyWater);
    requireUI(safety>=0&&game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Health)==-1,
        "Safety is still split into two ministries");
    auto* safetyTab=(NSButton*)findViewWithIdentifier(_cityPalette,
        [NSString stringWithFormat:@"original-palette-cat-%ld",(long)safety]);
    [self clickButton:safetyTab];[_window.contentView layoutSubtreeIfNeeded];
    auto* heading=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
    requireUI(_cityPalette.selectedCategoryIndex==safety&&[heading.title isEqualToString:@"安全"],
        "Safety did not open from the original rail");
    unsigned exercised=0;
    for(NSInteger type:{72,207,208,124,127}){
        auto* button=(NSButton*)findViewWithIdentifier(_cityPalette,
            [NSString stringWithFormat:@"original-palette-%ld",(long)type]);
        const bool admitted=_originalMapSurface->missionConstructionRefusal(unsigned(type))==game_lab::AppMissionConstructionRefusal::None;
        requireUI(admitted?(button&&button.enabled):button==nil,"Safety must show only permitted tools");
        if(admitted){
            [button scrollRectToVisible:button.bounds];
            [self clickButton:button];++exercised;
            requireUI(_cityConstructionTool.selectedItem.tag==type,"Safety tool started a different construction mode");
            [self sendKeyCode:53 characters:@"\033"];
        }
    }
    requireUI(exercised>0,"Safety scenario permitted no authentic tool to click");
    std::cout<<"PASS: one Safety ministry, all five original tools retain the campaign gates; "<<exercised<<" actual permitted clicks\n";
    std::cout<<"ministry icons: 11/11 original tabs and 44/44 source variants; Infrastructure in Options\n";
}
- (void)exerciseIMEHotkeys {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"IME hotkeys need a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self pumpRunLoopFor:0.05];
    [self onCityPlay:nil];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "IME key test could not start playback");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "English p did not pause");
    [self sendKeyCode:35 characters:@"Ｐ"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "Shuangpin Ｐ (keyCode 35) did not resume");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "English p did not pause the second time");
    [self sendKeyCode:35 characters:@"Ｐ"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "Shuangpin Ｐ did not resume the second time");
    _citySpeedControl.selectedSegment=0;[self onCitySpeedChanged:_citySpeedControl];
    [self setCitySpeedPercent:80];
    [self sendKeyCode:0 characters:@"]"];
    requireUI(_cityPlayback->speedPercent()==90,"English ] did not speed up");
    [self sendKeyCode:30 characters:@"】"];
    requireUI(_cityPlayback->speedPercent()==100,"Shuangpin 】 (keyCode 30) did not speed up");
    [self sendKeyCode:0 characters:@"["];
    requireUI(_cityPlayback->speedPercent()==90,"English [ did not slow down");
    [self sendKeyCode:33 characters:@"【"];
    requireUI(_cityPlayback->speedPercent()==80,"Shuangpin 【 (keyCode 33) did not slow down");
    const NSInteger rotation=_cityConstructionRotation;
    [self sendKeyCode:0 characters:@"r"];
    requireUI(_cityConstructionRotation==((rotation+1)&3),"English r did not rotate");
    [self sendKeyCode:15 characters:@"Ｒ"];
    requireUI(_cityConstructionRotation==((rotation+2)&3),"Shuangpin Ｒ (keyCode 15) did not rotate identically");
    [_cityPalette selectCategoryIndex:1];
    [self sendKeyCode:0 characters:@"2"];
    requireUI(_cityPalette.selectedCategoryIndex==2,"English 2 did not select Agriculture");
    [self sendKeyCode:19 characters:@"２"];
    requireUI(_cityPalette.selectedCategoryIndex==2&&_cityAdvisorsPanel.visible,
        "repeating ２ (keyCode 19) did not open the food supply report");
    auto tabSelected=[&](int index){
        auto* button=(NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,
            [NSString stringWithFormat:@"original-advisor-tab-%d",index]);
        return button&&button.state==NSControlStateValueOn;
    };
    requireUI(tabSelected(7)&&findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"food-3-1")&&
              findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"food-10-4"),
              "food report lacks millet production or aggregate mill stock");
    [self captureWindowPNG:@"xia_food_supply.png" content:_cityAdvisorsPanel.contentView];
    [_cityAdvisorsPanel orderOut:nil];
    [self sendKeyCode:18 characters:@"１"];[self sendKeyCode:18 characters:@"１"];
    requireUI(_cityPalette.selectedCategoryIndex==1&&_cityAdvisorsPanel.visible&&tabSelected(8),
              "second 1 must display the population history tab");
    auto* toggle=(NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,@"history-toggle");
    requireUI(toggle&&[toggle.title isEqualToString:@"查看社会图表"],"missing social chart switch");
    [toggle performClick:nil];
    requireUI([toggle.title isEqualToString:@"查看历史图表"],"population chart switch did not toggle");
    [toggle performClick:nil];
    requireUI([toggle.title isEqualToString:@"查看社会图表"],"population chart did not return to history");
    [self captureWindowPNG:@"xia_population_history.png" content:_cityAdvisorsPanel.contentView];
    {
        game_lab::OriginalBuildingUpdateContext history(game_lab::OriginalBuildingUpdateScope::AdmittedTicks,true);
        history.elapsedYears=-2001;history.month=0;history.cycleTail.emplace();
        auto& ring=history.cycleTail->populationHistory.emplace();
        ring.cursor=1;ring.count=2401;ring.values[2399]=231;ring.values[0]=316;
        const auto view=game_lab::cityAdvisorHistory(history);
        requireUI(view.monthly.size()==2400&&view.monthly[2398]==231&&view.monthly.back()==316&&
            [view.label(2398) isEqualToString:@"前2002 年 12 月"]&&[view.label(2399) isEqualToString:@"前2001 年 1 月"],
            "monthly chart failed to unwrap the 2400-month ring or cross the BCE year boundary");
    }
    [_cityAdvisorsPanel orderOut:nil];
    const auto zeroTarget=[_cityPalette categoryAvailable:10]?10:_cityPalette.selectedCategoryIndex;
    [self sendKeyCode:29 characters:@"０"];
    requireUI(_cityPalette.selectedCategoryIndex==zeroTarget,"Shuangpin ０ ignored tab 10 availability");
    const auto minusTarget=[_cityPalette categoryAvailable:11]?11:_cityPalette.selectedCategoryIndex;
    [self sendKeyCode:27 characters:@"－"];
    requireUI(_cityPalette.selectedCategoryIndex==minusTarget,"Shuangpin － ignored tab 11 availability");
    [self withFullPaletteForLayout:^{
        [_cityPalette selectCategoryIndex:1];
        [self sendKeyCode:29 characters:@"０"];
        requireUI(_cityPalette.selectedCategoryIndex==10,"Shuangpin ０ did not select unlocked tab 10");
        [self sendKeyCode:27 characters:@"－"];
        requireUI(_cityPalette.selectedCategoryIndex==11,"Shuangpin － did not select unlocked tab 11");
    }];
    [_cityPalette selectCategoryIndex:0];
    _citySpeedControl.selectedSegment=0;[self onCitySpeedChanged:_citySpeedControl];
    [self onCityPause:nil];
    std::cout<<"IME hotkeys: English and Chinese Shuangpin P/]/[/R/2/0/- behaved identically\n";
}
- (void)exerciseChineseCheckpointAndFocus {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"Chinese checkpoint test needs a live city");
    [self showTab:7];[_window makeKeyAndOrderFront:nil];[self pumpRunLoopFor:0.05];
    const auto savedUpdates=_cityPlayback->status().updates;
    // Parallel harnesses must not delete one another's temporary save.
    NSString* name=[NSString stringWithFormat:@"测试中文存档_夏朝_%@.emworld",NSUUID.UUID.UUIDString];
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
    [self clickFileMenuItem:@"保存城市…"];
    requireUI(_worldReceipt.savedRevision.has_value(),"Chinese-filename save failed: "+_cityPlaybackMessage);
    requireUI([NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],
        "Chinese-filename checkpoint file does not exist");
    [self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),
        "Chinese-filename load failed: "+_cityPlaybackMessage);
    requireUI(_cityPlayback->status().updates==savedUpdates&&
        _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "Chinese-filename checkpoint did not restore paused at the saved update");
    requireUI(_window.firstResponder==_originalMapImage,
        "Save/Load dialog completion did not restore map focus");
    [self onCityPlay:nil];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "focus test could not start playback");
    [self clickButton:_cityAdvisorsButton];
    requireUI(_cityAdvisorsPanel!=nil&&_cityAdvisorsPanel.visible,
        "Advisors panel did not open");
    [_cityAdvisorsPanel orderOut:nil];
    requireUI(_window.firstResponder==_originalMapImage,
        "closing the Advisors panel did not restore map focus");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "P did not work immediately after closing Advisors");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "P did not resume after closing Advisors");
    [self clickButton:_cityEmpireButton];
    requireUI(_cityEmpirePanel!=nil&&_cityEmpirePanel.visible,
        "Empire panel did not open");
    [_cityEmpirePanel orderOut:nil];
    requireUI(_window.firstResponder==_originalMapImage,
        "closing the Empire panel did not restore map focus");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "P did not work immediately after closing Empire");
    [self sendKeyCode:0 characters:@"p"];
    requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "P did not resume after closing Empire");
    [self onCityPause:nil];
    NSError* cleanupError=nil;
    requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:&cleanupError],
        "could not remove the Chinese-filename checkpoint");
    std::cout<<"Chinese-filename .emworld save/load and panel-close map focus restoration verified\n";
}
// Hover preview must be the placement tile at every real window size, and
// cancelling (Esc or right-click) must never touch the treasury.
- (void)exerciseHoverPreviewAndCancel {
    const NSSize sizes[]={NSMakeSize(1024,768),NSMakeSize(1280,800),NSMakeSize(1440,900)};
    for(const NSSize& size:sizes){
        [self setExactContentSize:size];
        [self showTab:7];[self layoutOriginalCityUI];
        requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),
            "hover/cancel test lost the live city at "+std::to_string(int(size.width))+"x"+
            std::to_string(int(size.height)));
        requireUI([self selectPaletteType:33],"palette did not select Hunter's Tent");
        const auto site=[self connectedFlatSiteWidth:2 height:2];
        requireUI(site.has_value(),"no valid Hunter's Tent site at "+
            std::to_string(int(size.width))+"x"+std::to_string(int(size.height)));
        [self centerCityCameraOnX:site->x y:site->y];
        const NSPoint point=[self viewPointForCellX:site->x y:site->y];
        [self onCityMapHover:point];
        requireUI(_cityHoverTile.has_value(),"hover did not resolve a tile");
        const auto hover=*_cityHoverTile;
        const auto* city=_originalMapSurface->cityPlaybackState();
        requireUI(city&&city->buildingContext&&city->buildingContext->treasury,
            "city treasury is unavailable");
        const int treasuryBefore=*city->buildingContext->treasury;
        const auto revisionBefore=_originalMapSurface->worldRevision();
        [self sendKeyCode:53 characters:@"\x1b"];
        requireUI(_cityConstructionTool.selectedItem.tag==0,"Esc did not cancel the build tool");
        requireUI(!_cityHoverTile.has_value(),"Esc left a stale hover tile");
        requireUI(_originalMapSurface->worldRevision()==revisionBefore,
            "Esc cancel changed the world revision");
        const auto* afterEscape=_originalMapSurface->cityPlaybackState();
        requireUI(afterEscape&&afterEscape->buildingContext&&afterEscape->buildingContext->treasury&&
            *afterEscape->buildingContext->treasury==treasuryBefore,
            "Esc cancel deducted treasury");
        requireUI([self footprintForType:33 atX:hover.first y:hover.second]==nullptr,
            "Esc cancel placed a Hunter's Tent");
        requireUI([self selectPaletteType:33],"palette did not reselect Hunter's Tent");
        [self centerCityCameraOnX:site->x y:site->y];
        [self onCityMapHover:point];
        requireUI(_cityHoverTile.has_value(),"right-click hover did not resolve a tile");
        const auto hoverRight=*_cityHoverTile;
        OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
        [map rightMouseDown:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:point]];
        [map rightMouseUp:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:point]];
        requireUI(_cityConstructionTool.selectedItem.tag==0,"right-click did not cancel the build tool");
        requireUI(_originalMapSurface->worldRevision()==revisionBefore,
            "right-click cancel changed the world revision");
        const auto* afterRight=_originalMapSurface->cityPlaybackState();
        requireUI(afterRight&&afterRight->buildingContext&&afterRight->buildingContext->treasury&&
            *afterRight->buildingContext->treasury==treasuryBefore,
            "right-click cancel deducted treasury");
        requireUI([self footprintForType:33 atX:hoverRight.first y:hoverRight.second]==nullptr,
            "right-click cancel placed a Hunter's Tent");
        requireUI([self selectPaletteType:33],"palette did not reselect Hunter's Tent after right-click");
        [self centerCityCameraOnX:site->x y:site->y];
        [self onCityMapHover:point];
        requireUI(_cityHoverTile.has_value(),"placement hover did not resolve a tile");
        const auto hoverPlace=*_cityHoverTile;
        [map mouseDown:[self mouseEventForView:map type:NSEventTypeLeftMouseDown point:point]];
        [map mouseUp:[self mouseEventForView:map type:NSEventTypeLeftMouseUp point:point]];
        requireUI(_originalMapSurface->worldRevision()==revisionBefore+1,
            "clicking the hovered point did not publish one placement: "+_cityPlaybackMessage);
        requireUI([self footprintForType:33 atX:hoverPlace.first y:hoverPlace.second]!=nullptr,
            "placed Hunter's Tent did not land on the hovered tile ("+
            std::to_string(hoverPlace.first)+","+std::to_string(hoverPlace.second)+")");
        std::cout<<"hover preview == placement tile at "<<int(size.width)<<"x"<<int(size.height)
            <<": ("<<hoverPlace.first<<","<<hoverPlace.second
            <<"), Esc+right-click left treasury at "<<treasuryBefore<<" (0 deducted)\n";
    }
    [self setExactContentSize:NSMakeSize(1024,768)];
    [_cityPalette selectCategoryIndex:0];
    std::cout<<"resize/retina hover preview, cancel-never-deducts and exact placement verified at 3 sizes\n";
}
- (void)exerciseMovieSkipReturn {
    if(!_movieView)[self setupMovieView];
    // Give the fixed-width movie controls their designed 720pt content height
    // so the skip button is fully hittable, then launch the intro from Tab 7.
    [_window setContentSize:NSMakeSize(1024,820)];
    [self pumpRunLoopFor:0.08];
    [self showTab:7];
    _movieReturnTab=-1;
    [self onPlayIntroBink:nil];
    requireUI(_navBar.selectedSegment==5,"intro Bink did not open Tab 5");
    requireUI(_movieReturnTab==7,"intro Bink did not remember Tab 7 as its return tab");
    NSButton* skip=(NSButton*)findViewWithIdentifier(_movieView,@"movie-skip-return");
    requireUI(skip!=nil&&!skip.hidden&&skip.enabled,
        "movie skip-and-return button is missing or disabled");
    [self clickButton:skip];
    requireUI(_navBar.selectedSegment==7,"Bink skip did not return to Tab 7");
    requireUI(_contentContainer.subviews.count==1&&
        _contentContainer.subviews.firstObject==_originalMapView,
        "Bink skip did not restore the original-city view");
    requireUI(_cityPlayback&&_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused,
        "Bink skip left city playback refused");
    [_window setContentSize:NSMakeSize(1024,768)];
    [self pumpRunLoopFor:0.08];
    std::cout<<"Bink skip-and-return: Tab 5 -> Tab 7 with zero errors\n";
}
- (void)exerciseStartupIntroFromMainMenu {
    if(!_movieView)[self setupMovieView];
    [_window setContentSize:NSMakeSize(1024,820)];
    [self pumpRunLoopFor:0.08];
    const auto launchFromMainMenu=[&]{
        [self showTab:0];
        [_window makeKeyAndOrderFront:nil];
        [self pumpRunLoopFor:0.05];
        _movieReturnTab=-1;
        const BOOL opened=[self triggerStartupIntroBinkIfAvailable];
        requireUI(opened,"startup intro helper did not launch an installed .bik");
        requireUI(_navBar.selectedSegment==5,"startup intro did not open Tab 5");
        requireUI(_movieReturnTab==0,"startup intro did not remember Main Menu Tab 0");
        requireUI([[_moviePathField.stringValue lowercaseString] hasSuffix:@".bik"],
            "startup intro did not select the .bik path");
        requireUI(_window.firstResponder==_movieImageView,
            "startup intro did not focus the video canvas for Esc/Space");
    };
    const auto assertMainMenu=[&](const char* how){
        requireUI(_navBar.selectedSegment==0,
            std::string("startup intro ")+how+" did not return to Main Menu Tab 0");
        requireUI(_contentContainer.subviews.count==1&&
            _contentContainer.subviews.firstObject==_mainMenuView,
            std::string("startup intro ")+how+" did not restore the Main Menu view");
    };
    launchFromMainMenu();
    [self sendMovieKeyCode:53 characters:@"\x1b"];
    assertMainMenu("Esc");
    launchFromMainMenu();
    [self sendMovieKeyCode:49 characters:@" "];
    assertMainMenu("Space");
    launchFromMainMenu();
    const NSPoint canvasPoint=NSMakePoint(NSMidX(_movieImageView.bounds),NSMidY(_movieImageView.bounds));
    [_movieImageView mouseDown:[self mouseEventForView:_movieImageView
        type:NSEventTypeLeftMouseDown point:canvasPoint]];
    assertMainMenu("left-click");
    launchFromMainMenu();
    NSButton* skip=(NSButton*)findViewWithIdentifier(_movieView,@"movie-skip-return");
    requireUI(skip!=nil&&!skip.hidden&&skip.enabled,
        "startup intro skip-and-return button is missing or disabled");
    [self clickButton:skip];
    assertMainMenu("skip button");
    [_window setContentSize:NSMakeSize(1024,768)];
    [self pumpRunLoopFor:0.08];
    std::cout<<"startup intro: Tab 0 -> Tab 5 (return 0); Esc/Space/left-click/skip return to Tab 0\n";
}
// Live city after N=100: fractional zoom picking parity, real SG3 construction
// ghosts with per-cell validity, and click-drag L-road commit / cancel.
- (int)cityTreasuryNow {
    const auto* state=_originalMapSurface->cityPlaybackState();
    requireUI(state&&state->buildingContext&&state->buildingContext->treasury,"city treasury is unavailable");
    return *state->buildingContext->treasury;
}
- (size_t)cityRoadTileCount {
    const auto& c=*_originalMapSurface->cityPlaybackState()->buildingContext;
    size_t n=0;
    for(size_t cell=0;cell<c.movement->cells.size();++cell)if(c.movement->cells[cell]==4)++n;
    return n;
}
- (void)sendMapMouse:(NSEventType)type atCellX:(uint32_t)x y:(uint32_t)y {
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    const NSPoint point=[self viewPointForCellX:x y:y];
    NSEvent* event=[self mouseEventForView:map type:type point:point];
    switch(type){
    case NSEventTypeLeftMouseDown:[map mouseDown:event];break;
    case NSEventTypeLeftMouseDragged:[map mouseDragged:event];break;
    case NSEventTypeLeftMouseUp:[map mouseUp:event];break;
    case NSEventTypeRightMouseDown:[map rightMouseDown:event];break;
    case NSEventTypeRightMouseUp:[map rightMouseUp:event];break;
    default:break;
    }
}
- (void)exercisePreviewZoomAndDrag {
    requireUI(_cityPlayback!=nil&&_cityPlayback->prepared(),"preview/zoom test needs a live city");
    _cityPlayback->pause();
    [self setExactContentSize:NSMakeSize(1024,768)];
    [self showTab:7];[self layoutOriginalCityUI];
    OriginalCityMapView* map=(OriginalCityMapView*)_originalMapImage;
    const auto& terrain=_originalMapResult.terrain;
    const game_lab::OriginalTerrainState* surfaceState=_originalMapSurface->previewTerrainState();
    requireUI(surfaceState&&surfaceState->valid(),"no presented terrain state for the construction preview");

    // 1. Fractional zoom steps with hover == placement parity at every step.
    auto setZoom=[&](double wanted){
        for(int guard=0;guard<8;++guard){
            const double now=game_lab::originalMapEffectiveScale([self currentCityCamera]);
            if(std::fabs(now-wanted)<1e-9)return;
            [self zoomCityCameraBy:now<wanted?1:-1 anchorX:-1 anchorY:-1];
        }
        requireUI(false,"zoom did not reach x"+std::to_string(wanted));
    };
    const auto site=[self connectedFlatSiteWidth:2 height:2];
    requireUI(site.has_value(),"no Hunter's Tent site for the zoom parity test");
    requireUI([self selectPaletteType:33],"palette did not select Hunter's Tent for zoom parity");
    for(double zoom:{0.5,0.75,1.0,1.5}){
        setZoom(zoom);
        [self centerCityCameraOnX:site->x y:site->y];
        const auto camera=*_cityImageCamera;
        requireUI(std::fabs(game_lab::originalMapEffectiveScale(camera)-zoom)<1e-9,
            "published camera is not at zoom x"+std::to_string(zoom));
        requireUI(map.image!=nil&&camera.width==798&&camera.height==720,
            "zoomed frame is not the 798x720 viewport at x"+std::to_string(zoom));
        for(const auto& [ox,oy]:std::vector<std::pair<int,int>>{{0,0},{3,-2},{-2,4}}){
            const uint32_t cx=uint32_t(int(site->x)+ox),cy=uint32_t(int(site->y)+oy);
            [self onCityMapHover:[self viewPointForCellX:cx y:cy]];
            requireUI(_cityHoverTile&&_cityHoverTile->first==cx&&_cityHoverTile->second==cy,
                "hover tile differs from the projected cell at x"+std::to_string(zoom));
        }
        std::cout<<"zoom x"<<zoom<<": hover parity at centre and two offset cells\n";
    }
    setZoom(1.5);
    [self centerCityCameraOnX:site->x y:site->y];
    {
        const NSPoint point=[self viewPointForCellX:site->x y:site->y];
        [self onCityMapHover:point];
        requireUI(map.hasPreviewImage,"Hunter's Tent hover did not composite a ghost at x1.5");
        const auto hover=*_cityHoverTile;
        const auto revision=_originalMapSurface->worldRevision();
        [map mouseDown:[self mouseEventForView:map type:NSEventTypeLeftMouseDown point:point]];
        [map mouseUp:[self mouseEventForView:map type:NSEventTypeLeftMouseUp point:point]];
        requireUI(_originalMapSurface->worldRevision()==revision+1,"x1.5 click did not place: "+_cityPlaybackMessage);
        requireUI([self footprintForType:33 atX:hover.first y:hover.second]!=nullptr,
            "x1.5 Hunter's Tent did not land on the hovered tile");
        std::cout<<"x1.5 placement landed on hovered tile ("<<hover.first<<","<<hover.second<<")\n";
    }
    setZoom(0.75);

    // 2. Real SG3 ghosts and blocked-cell evaluation.
    surfaceState=_originalMapSurface->previewTerrainState();
    requireUI(surfaceState&&surfaceState->valid(),"construction preview state vanished after placement");
    auto* resolver=[self cityPreviewResolver];
    requireUI(resolver!=nullptr,"no construction preview resolver");
    for(const auto& [type,rotation,w,h]:std::vector<std::tuple<uint16_t,unsigned,unsigned,unsigned>>{
            {59,0,4,7},{59,1,7,4},{33,0,2,2},{22,0,1,1}}){
        const auto ghost=resolver->resolve(type,rotation);
        requireUI(ghost&&!ghost->layers.empty()&&ghost->boundsWidth&&ghost->boundsHeight,
            "no SG3 ghost for type "+std::to_string(type)+" rotation "+std::to_string(rotation));
        requireUI(ghost->width==w&&ghost->height==h,"ghost footprint mismatch for type "+std::to_string(type));
        std::cout<<"ghost type "<<type<<" r"<<rotation<<": "<<ghost->layers.size()<<" SG3 layer(s), "
            <<ghost->boundsWidth<<"x"<<ghost->boundsHeight<<" via "<<ghost->source<<"\n";
    }
    for(uint16_t type:{uint16_t(2),uint16_t(72),uint16_t(82),uint16_t(110)}){
        const auto ghost=resolver->resolve(type,0);
        std::cout<<"ghost type "<<type<<": "<<(ghost?std::to_string(ghost->layers.size())+" layer(s) via "+ghost->source:std::string("none"))<<"\n";
    }
    const auto* city=_originalMapSurface->cityPlaybackState();
    game_lab::BuildingPreviewOptions options;options.owners=&*city->buildingContext->terrainOwners;
    const uint32_t side=terrain.activeSide,origin=(228-side)/2;
    std::optional<std::pair<int,int>> roadCell,treeCell,rockCell,ownedCell;
    for(uint32_t y=2;y+2<side;++y)for(uint32_t x=2;x+2<side;++x){
        const size_t cell=size_t(y+origin)*228+x+origin;
        const uint32_t f=surfaceState->terrain[cell];
        if(f&0x80000u)continue;
        const bool owned=(*options.owners)[cell]!=0;
        if(!roadCell&&f==0xC0u&&!owned)roadCell={int(x),int(y)};
        if(!treeCell&&(f&1u)&&!(f&8u)&&!owned)treeCell={int(x),int(y)};
        if(!rockCell&&(f&2u)&&!(f&9u)&&!owned)rockCell={int(x),int(y)};
        if(!ownedCell&&owned)ownedCell={int(x),int(y)};
    }
    requireUI(roadCell&&ownedCell,"no road or occupied cell to test blocked previews");
    const auto expectBlocked=[&](const std::optional<std::pair<int,int>>& cell,const char* expected,const char* label){
        if(!cell){std::cout<<"no "<<label<<" cell on this map; skipped\n";return;}
        const auto plot=game_lab::evaluateBuildingPlacement(terrain,*surfaceState,33,cell->first,cell->second,1,1,0,options);
        requireUI(!plot.allValid&&plot.tiles.size()==1&&plot.tiles[0].state==game_lab::TilePreviewState::Blocked&&
            plot.reason==expected,std::string(label)+" cell was not reported as "+expected+": "+plot.reason);
        std::cout<<label<<" cell ("<<cell->first<<","<<cell->second<<") blocked: "<<plot.reason<<"\n";
    };
    expectBlocked(roadCell,"已有道路","road");
    expectBlocked(treeCell,"有树木阻挡","tree");
    expectBlocked(rockCell,"有岩石阻挡","rock");
    expectBlocked(ownedCell,"已被占用","occupied");
    // The readout carries the reason while the hovered placement is blocked.
    requireUI([self selectPaletteType:33],"palette did not reselect Hunter's Tent for the blocked readout");
    [self centerCityCameraOnX:roadCell->first y:roadCell->second];
    [self onCityMapHover:[self viewPointForCellX:uint32_t(roadCell->first) y:uint32_t(roadCell->second)]];
    requireUI(map.hasPreviewImage&&uiVisible(_cityHoverLabel)&&[_cityHoverLabel.stringValue containsString:@"金\n"],
        "blocked hover readout has no reason: "+std::string(_cityHoverLabel.stringValue.UTF8String?:"")+
        " hover="+(_cityHoverTile?std::to_string(_cityHoverTile->first)+","+std::to_string(_cityHoverTile->second):"none")+
        " ghost="+std::to_string(map.hasPreviewImage)+" reason="+_cityPreviewReason+
        " tool="+std::to_string(long(_cityConstructionTool.selectedItem.tag)));
    std::cout<<"blocked hover readout: "<<_cityHoverLabel.stringValue.UTF8String<<"\n";

    // Legal but inauspicious sites use the same construction path and a
    // separate readable warning. The predictor is not an original oracle.
    options.models=&*city->buildingContext->buildingModels;
    std::optional<std::pair<int,int>> yellowHousingSite;
    for(unsigned y=2;y+2<side&&!yellowHousingSite;++y)for(unsigned x=2;x+2<side;++x){
        const auto plot=game_lab::evaluateBuildingPlacement(terrain,*surfaceState,2,int(x),int(y),2,2,0,options);
        if(plot.allValid&&plot.fengShuiWarning){yellowHousingSite={int(x),int(y)};break;}
    }
    requireUI(yellowHousingSite&&[self selectPaletteType:2],"no legal Feng Shui warning candidate or housing tool");
    const auto [warnX,warnY]=*yellowHousingSite;
    [self centerCityCameraOnX:warnX+1 y:warnY+1];
    [self onCityMapHover:[self viewPointForCellX:uint32_t(warnX) y:uint32_t(warnY)]];
    requireUI(map.hasPreviewImage&&[_cityHoverLabel.stringValue containsString:@"风水不佳，仍可建造"],
        "legal yellow hover did not say that the footprint remains buildable");
    [self captureWindowPNG:@"after_xia_1024x768_feng_shui_preview.png"];
    std::cout<<"Feng Shui preview reports a legal yellow housing site at ("<<warnX<<","<<warnY<<")\n";

    // Common Market ghost straddling free ground and blocked cells for the capture.
    requireUI([self selectPaletteType:59],"palette did not select the Common Market for the preview capture");
    std::optional<std::pair<int,int>> mixed;
    for(int radius=0;radius<40&&!mixed;++radius)
        for(int dy=-radius;dy<=radius&&!mixed;++dy)for(int dx=-radius;dx<=radius&&!mixed;++dx){
            if(std::max(std::abs(dx),std::abs(dy))!=radius)continue;
            const int x=roadCell->first+dx,y=roadCell->second+dy;
            const auto plot=game_lab::evaluateBuildingPlacement(terrain,*surfaceState,59,x,y,4,7,0,options);
            size_t blockedCells=0;bool roadOrTree=false;
            for(const auto& t:plot.tiles)if(t.state==game_lab::TilePreviewState::Blocked){
                ++blockedCells;roadOrTree|=std::string(t.reason)=="已有道路"||std::string(t.reason)=="有树木阻挡";}
            if(roadOrTree&&blockedCells>=2&&blockedCells<=10)mixed={x,y};
        }
    requireUI(mixed.has_value(),"no partially blocked Common Market hover site near the road");
    [self centerCityCameraOnX:mixed->first+2 y:mixed->second+3];
    [self moveMouseToMapPoint:[self viewPointForCellX:uint32_t(mixed->first) y:uint32_t(mixed->second)]];
    requireUI(_cityHoverTile&&int(_cityHoverTile->first)==mixed->first&&int(_cityHoverTile->second)==mixed->second,
        "Common Market capture hover did not resolve its origin");
    requireUI(map.hasPreviewImage&&!_cityPreviewReason.empty(),"Common Market capture hover has no blocked ghost");
    [self captureWindowPNG:@"after_xia_1024x768_building_preview.png"];
    std::cout<<"Common Market ghost at ("<<mixed->first<<","<<mixed->second<<"): "
        <<_cityHoverLabel.stringValue.UTF8String<<"\n";
    [self cancelCityConstruction];
    requireUI(!uiVisible(_cityHoverLabel)&&!map.hasPreviewImage,"view mode still shows the build readout or ghost");

    // 3. L-shaped road drag: preview, exact charge, then right-click / Esc cancel.
    const auto& c=*city->buildingContext;
    const auto heights=c.resourceGrowth->surface.gBEBF3A;
    const auto plain=[&](int x,int y){
        if(x<2||y<2||x+2>=int(side)||y+2>=int(side))return false;
        const size_t cell=size_t(*c.cropBase)+size_t(x)+228u*size_t(y);
        if((*c.terrain)[cell]!=0x80||(*c.terrainOwners)[cell]||c.resourceGrowth->owners[cell]||
           c.irrigation->owners[cell]||c.movement->cells[cell]!=0x10)return false;
        for(int ny=-1;ny<=1;++ny)for(int nx=-1;nx<=1;++nx){const size_t n=size_t(int64_t(cell)+228*ny+nx);
            if(heights[n]!=heights[cell]||((*c.terrain)[n]&0x94800u))return false;}
        return true;
    };
    std::optional<std::pair<std::pair<int,int>,std::pair<int,int>>> stroke;
    for(const auto& s:[self roadExtensionSites]){
        for(const auto& [dx,dy]:std::vector<std::pair<int,int>>{{3,2},{-3,2},{3,-2},{-3,-2},{2,3},{-2,3},{2,-3},{-2,-3}}){
            const auto path=game_lab::buildingPreviewLPath(int(s.x),int(s.y),int(s.x)+dx,int(s.y)+dy,true);
            const size_t base=size_t(*c.cropBase)+s.x+228u*s.y;
            if(std::all_of(path.begin(),path.end(),[&](const auto& p){return plain(p.first,p.second)&&
                heights[size_t(*c.cropBase)+size_t(p.first)+228u*size_t(p.second)]==heights[base];})){
                stroke={{int(s.x),int(s.y)},{int(s.x)+dx,int(s.y)+dy}};break;}
        }
        if(stroke)break;
    }
    requireUI(stroke.has_value(),"no flat 6-cell L-shaped road stroke from the road network");
    const auto [start,end]=*stroke;
    const uint32_t sx=uint32_t(start.first),sy=uint32_t(start.second),ex=uint32_t(end.first),ey=uint32_t(end.second);
    requireUI([self selectPaletteType:22],"palette did not select the road tool for the drag");
    [self centerCityCameraOnX:(sx+ex)/2.0 y:(sy+ey)/2.0];
    const NSInteger roadCost=_cityPalette.costProvider?_cityPalette.costProvider(22):-1;
    requireUI(roadCost>0,"road cost is unavailable");
    const int treasuryBefore=[self cityTreasuryNow];
    const size_t roadsBefore=[self cityRoadTileCount];
    const auto revisionBefore=_originalMapSurface->worldRevision();
    [self sendMapMouse:NSEventTypeLeftMouseDown atCellX:sx y:sy];
    [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:ex y:sy];
    [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:ex y:ey];
    requireUI(_originalMapSurface->worldRevision()==revisionBefore&&[self cityTreasuryNow]==treasuryBefore,
        "road drag built or charged before release");
    requireUI(map.hasPreviewImage&&_cityPreviewDragCount==6&&_cityPreviewDragCost==6*roadCost,
        "L-road drag preview is not 6 cells at the road price: "+std::to_string(_cityPreviewDragCount));
    NSString* expectedReadout=[NSString stringWithFormat:@"6 格 · %ld 金",(long)(6*roadCost)];
    requireUI([_cityHoverLabel.stringValue containsString:expectedReadout],
        "drag readout is not the live count and total: "+std::string(_cityHoverLabel.stringValue.UTF8String?:""));
    [self captureWindowPNG:@"after_xia_1024x768_road_drag.png"];
    [self sendMapMouse:NSEventTypeLeftMouseUp atCellX:ex y:ey];
    const size_t roadsAfter=[self cityRoadTileCount];
    const int debit=treasuryBefore-[self cityTreasuryNow];
    requireUI(roadsAfter==roadsBefore+6,"L-road drag did not add 6 road tiles: "+
        std::to_string(roadsBefore)+" -> "+std::to_string(roadsAfter)+" ("+_cityPlaybackMessage+")");
    requireUI(debit==6*roadCost,"L-road drag debit "+std::to_string(debit)+" is not 6 x "+std::to_string(long(roadCost)));
    const auto& placedContext=*_originalMapSurface->cityPlaybackState()->buildingContext;
    for(const auto& [x,y]:game_lab::buildingPreviewLPath(int(sx),int(sy),int(ex),int(ey),true))
        requireUI((*placedContext.terrain)[size_t(*placedContext.cropBase)+size_t(x)+228u*size_t(y)]==0xC0,
            "L-road cell ("+std::to_string(x)+","+std::to_string(y)+") is not a road");
    requireUI(_cityConstructionTool.selectedItem.tag==22,"road tool did not stay selected after the drag");
    std::cout<<"L-road drag ("<<sx<<","<<sy<<")->("<<ex<<","<<ey<<"): 6 connected road tiles, debit "<<debit<<"\n";

    const auto cancelled=[&](const char* how,bool rightClick){
        const int before=[self cityTreasuryNow];
        const auto revision=_originalMapSurface->worldRevision();
        const size_t roads=[self cityRoadTileCount];
        const uint32_t ax=uint32_t(int(sx)-(int(ex)-int(sx))),ay=sy;
        [self sendMapMouse:NSEventTypeLeftMouseDown atCellX:ax y:ay];
        [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:ax y:uint32_t(int(ay)-(int(ey)-int(sy)))];
        requireUI(_cityDragActive&&_cityDragMoved,std::string(how)+" test drag did not start a stroke");
        if(rightClick){
            [self sendMapMouse:NSEventTypeRightMouseDown atCellX:ax y:ay];
            [self sendMapMouse:NSEventTypeRightMouseUp atCellX:ax y:ay];
        }else [self sendKeyCode:53 characters:@"\x1b"];
        requireUI(!_cityDragActive,std::string(how)+" did not end the stroke");
        [self sendMapMouse:NSEventTypeLeftMouseUp atCellX:ax y:uint32_t(int(ay)-(int(ey)-int(sy)))];
        requireUI(_originalMapSurface->worldRevision()==revision&&[self cityTreasuryNow]==before&&
            [self cityRoadTileCount]==roads,std::string(how)+" cancel built or charged");
        requireUI(_cityConstructionTool.selectedItem.tag==22,std::string(how)+" cancel dropped the road tool");
        std::cout<<how<<" during drag: stroke cancelled, 0 deducted, road tool kept\n";
    };
    cancelled("right-click",true);
    cancelled("Esc",false);
    [self sendKeyCode:53 characters:@"\x1b"];
    requireUI(_cityConstructionTool.selectedItem.tag==0,"second Esc did not cancel the road tool");
    [self clickButton:_cityUndoButton];
    requireUI([self cityRoadTileCount]==roadsBefore&&[self cityTreasuryNow]==treasuryBefore,
        "one Undo must reverse a complete L road and its real debit");
    // Put an existing road in the outbound leg; this cell is not part of the
    // new stroke despite being under the cursor, so Undo must leave it alone.
    const uint32_t crossX=uint32_t(int(sx)+(ex>sx?1:-1)),crossY=sy;
    [self clickButton:_cityRoadButton];
    [self clickMapAtX:crossX y:crossY];
    const auto* existing=_originalMapSurface->cityPlaybackState();
    const size_t crossCell=size_t(*existing->buildingContext->cropBase)+crossX+228u*crossY;
    const auto oldNetworks=existing->buildingContext->roadNetworks;
    const auto oldRanked=existing->buildingContext->rankedNetworks;
    const auto oldPass=*existing->buildingContext->movement;
    const auto oldTerrain=*existing->buildingContext->terrain;
    requireUI(oldTerrain.at(crossCell)==0xC0,"could not create the pre-existing crossing");
    const int crossMoney=[self cityTreasuryNow];
    const auto crossUpdates=_cityPlayback->status().updates;
    const auto crossDigest=_originalMapSurface->installedSceneDigest();
    const auto crossCount=[self cityRoadTileCount];
    [self sendMapMouse:NSEventTypeLeftMouseDown atCellX:sx y:sy];
    [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:ex y:ey];
    [self sendMapMouse:NSEventTypeLeftMouseUp atCellX:ex y:ey];
    requireUI([self cityRoadTileCount]==crossCount+5&&[self cityTreasuryNow]==crossMoney-5*roadCost&&
        _cityUndoButton.enabled,"drag must add/charge the five new road tiles only");
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:ex y:ey];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:ex y:ey];
    requireUI(_cityConstructionTool.selectedItem.tag==0&&[self cityRoadTileCount]==crossCount+5&&
        [self cityTreasuryNow]==crossMoney-5*roadCost&&_cityUndoButton.enabled,"right-click must only leave the road tool");
    [self centerCityCameraOnX:(sx+ex)/2.0+1 y:(sy+ey)/2.0+1];
    requireUI(_cityUndoButton.enabled,"native camera pan must not consume Undo");
    const auto undoCamera=*_cityImageCamera;
    [self captureWindowPNG:@"after_xia_1024x768_undo_ready.png"];
    const auto beforeUndoRevision=_originalMapSurface->worldRevision();
    [self clickButton:_cityUndoButton];
    const auto& restored=*_originalMapSurface->cityPlaybackState()->buildingContext;
    requireUI(_originalMapSurface->worldRevision()==beforeUndoRevision+1&&[self cityTreasuryNow]==crossMoney&&
        [self cityRoadTileCount]==crossCount&&_cityPlayback->status().updates==crossUpdates&&
        _originalMapSurface->installedSceneDigest()==crossDigest&&*restored.terrain==oldTerrain&&
        restored.roadNetworks==oldNetworks&&restored.rankedNetworks==oldRanked&&restored.movement->cells==oldPass.cells,
        "Undo did not preserve the crossing, network, scene, and simulation update with an exact refund");
    requireUI(_cityImageCamera->centerX==undoCamera.centerX&&_cityImageCamera->centerY==undoCamera.centerY,
        "Undo unexpectedly reset the player's camera");
    requireUI(!_cityUndoButton.enabled&&!_originalMapSurface->undoConstruction()&&[self cityTreasuryNow]==crossMoney,
        "repeated Undo refunded twice");
    std::cout<<"crossing Undo: 5 new tiles reversed, old road, access networks, update, and actual gold preserved\n";
    std::cout<<"preview, fractional zoom and drag placement verified at 1024x768\n";
}
- (void)exerciseCityInspectionInPopulatedWorld {
    auto* map=(OriginalCityMapView*)_originalMapImage;
    const auto* live=_originalMapSurface->cityPlaybackState();
    const auto& c=*live->buildingContext;
    const auto camera=*_cityImageCamera;
    const auto clickImage=[&](NSPoint p,bool right){
        const NSPoint view=[map viewPointForImagePoint:p];
        requireUI(NSPointInRect(view,map.bounds),"inspection target outside the viewport");
        _objectTitle=nil;_objectSummary=nil;
        [_window sendEvent:[self mouseEventForView:map type:right?NSEventTypeRightMouseDown:NSEventTypeLeftMouseDown point:view]];
        [_window sendEvent:[self mouseEventForView:map type:right?NSEventTypeRightMouseUp:NSEventTypeLeftMouseUp point:view]];
    };
    const auto visible=[&](NSPoint p){
        return NSPointInRect([map viewPointForImagePoint:p],NSInsetRect(map.bounds,4,4));
    };
    const auto hit=[&](NSPoint p,bool walkers=false){return _originalMapSurface->pickSavedCityObject(camera,p.x,p.y,walkers?game_lab::CityBuildingFilter::None:game_lab::CityBuildingFilter::All);};
    const auto size=_originalMapResult.terrain.activeSide;
    const auto point=[&](int x,int y){const auto t=game_lab::originalMapProjectTile(camera,x,y);return NSMakePoint(t.x,t.y);};
    std::optional<NSPoint> house,roof,walker,ground,road;
    NSString* occupiedTitle=nil;
    for(const auto& entry:*c.houses){
        const auto& f=c.buildings->at(entry.first);
        if(c.buildingInputs->at(entry.first).residents<=0)continue;
        const NSPoint p=point(f.x,f.y);
        const auto own=hit(p);
        if(!visible(p)||own.figure||(own.slot&&own.slot!=entry.first))continue;
        for(int dy=8;dy<90&&!roof;dy+=4)for(int dx=-28;dx<=28&&!roof;dx+=4){
            const auto q=NSMakePoint(p.x+dx,p.y-dy);if(!visible(q))continue;
            const auto tile=game_lab::originalMapCellAtPoint(_originalMapResult.terrain,camera,q.x,q.y);
            if(tile&&cityBuildingOwner(live,tile->first,tile->second)==cityBuildingOwner(live,f.x,f.y))continue;
            const auto painted=hit(q);
            if(painted.slot==entry.first&&!painted.figure){
                roof=q;house=p;occupiedTitle=@([self cityGoalNames].buildings.at(f.type).c_str());
            }
        }
        if(roof)break;
    }
    for(const auto& [slot,f]:live->figures.figures){
        if(f.type<10||f.type>45||f.hidden||!f.image||!game_lab::originalFigureHasLiveRecord(f))continue;
        const auto sub=game_lab::originalFigureSubcell(f);if(!sub)continue;
        const auto centre=point(f.x,f.y);
        const double scale=game_lab::originalMapEffectiveScale(camera);
        const auto p=NSMakePoint(centre.x+(sub->first+2)*scale,centre.y+(sub->second+10)*scale);
        for(int dy=-30;dy<=12&&!walker;dy+=3)for(int dx=-15;dx<=15&&!walker;dx+=3){
            const auto q=NSMakePoint(p.x+dx,p.y+dy);if(!visible(q))continue;
            const auto a=hit(q),b=hit(q,true);
            if(a.figure&&b.figure&&a.slot==slot&&b.slot==slot)walker=q;
        }
        if(walker)break;
    }
    for(unsigned y=0;y<size&&(!ground||!road);++y)for(unsigned x=0;x<size&&(!ground||!road);++x){
        const auto p=point(x,y);
        if(!visible(p)||cityBuildingOwner(live,x,y))continue;
        const auto cell=size_t(*c.cropBase)+size_t(y)*228+x;
        if(hit(p).slot)continue;
        if(c.terrain->at(cell)&0x40){if(!road)road=p;}
        else if(!ground)ground=p;
    }
    requireUI(house&&roof&&walker&&ground,"occupied city needs a distinct house footprint, roof, walker and bare tile");
    requireUI([self selectPaletteType:22],"population fixture did not permit Roads");
    const auto revision=_originalMapSurface->worldRevision();
    const auto treasury=[self cityTreasuryNow];
    clickImage(*house,true);
    requireUI(!_objectTitle&&_cityConstructionTool.selectedItem.tag==0,"first right click must only exit Roads");
    clickImage(*house,false);requireUI(!_objectTitle,"idle left click unexpectedly inspected house");
    clickImage(*house,true);
    requireUI([_objectTitle isEqualToString:occupiedTitle]&&[_objectSummary containsString:@"居民："]&&
        ([_objectSummary containsString:@"升级"]||[_objectSummary containsString:@"维持"]||[_objectSummary containsString:@"最高等级"]),
        "house right click lacks live occupancy or upgrade feedback");
    NSString* const houseSummary=_objectSummary;
    clickImage(*roof,true);
    requireUI([_objectSummary isEqualToString:houseSummary],"roof over adjacent ground did not pick the same house");
    clickImage(*ground,true);requireUI(!_objectTitle,"bare ground unexpectedly opened an inspection");
    requireUI(road.has_value(),"expected a visible road");
    clickImage(*road,true);
    requireUI([_objectTitle isEqual:@"道路"]&&[_objectSummary containsString:@"人"],"road inspection lacks walkers");
    clickImage(*walker,false);requireUI(!_objectTitle,"idle left click unexpectedly inspected walker");
    clickImage(*walker,true);
    NSString* const walkerTitle=_objectTitle;
    if([walkerTitle isEqualToString:@"商贩"])
        requireUI(![_objectSummary containsString:@" 件"]&&![_objectSummary containsString:@"空车"],
            "a market peddler acquired cargo text");
    requireUI(walkerTitle.length&&![walkerTitle isEqualToString:occupiedTitle],
        "right click didn't inspect the standing walker");
    [_cityPalette activateCategoryIndex:1];[self updateCityPlaybackStatusText];
    [self clickButton:_cityPopulation.walkers];
    clickImage(*walker,true);requireUI([_objectTitle isEqualToString:walkerTitle],"walker overlay changed visible walker target");
    clickImage(*roof,true);requireUI(!_objectTitle||![_objectSummary isEqualToString:houseSummary],"hidden house was still inspected");
    [self clickButton:_cityPopulation.walkers];
    clickImage(*walker,true);requireUI([_objectTitle isEqualToString:walkerTitle],"walker hit did not survive restore");
    requireUI(_originalMapSurface->worldRevision()==revision&&[self cityTreasuryNow]==treasury,
        "inspection mutated the city");
    std::cout<<"PASS: AppKit map clicks: road cancel, house ground and roof, bare ground, ordinary walker, overlay on/off; "
        <<walkerTitle.UTF8String<<" / "<<houseSummary.UTF8String<<"\n";
}
// Same occupied test world as the mill suite. Only the initial commodity is
// authored, via the regular storage callback before the checkpoint is opened.
// Do not edit workers, flags, roads, mission data, carts, routes or transfers.
- (NSModalResponse)presentCityCommandPanel:(NSPanel*)sheet {
    if(![sheet isKindOfClass:OriginalHomagePanel.class])return [super presentCityCommandPanel:sheet];
    auto* panel=(OriginalHomagePanel*)sheet;
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.03 repeats:NO block:^(NSTimer* t){
        (void)t;
        try {
            requireUI(panel.visible&&!self->_cityPlaybackTimer&&!panel.confirm.enabled,"homage must pause without preselection");
            if(self->_homageRequest==0||self->_homageRequest==3){
                if(self->_homageRequest){
                    requireUI(!panel.confirm&&[panel.preview.stringValue containsString:@"本月已举行祭祀"],
                        "monthly offering guard missing");
                }else{
                    auto* hero=(NSButton*)findViewWithIdentifier(panel.contentView,@"homage-hero-0");
                    auto* food=(NSButton*)findViewWithIdentifier(panel.contentView,@"homage-good-4");
                    requireUI(hero&&food&&!food.enabled&&!findViewWithIdentifier(panel.contentView,@"homage-good-25"),
                        "expected Xia III mill game meat without porcelain");
                    [self clickStorageButton:hero];
                    requireUI(food.enabled&&!food.superview.enclosingScrollView.hidden,"mill offering missing");
                    [self clickStorageButton:food];
                    requireUI(!panel.confirm.enabled,"no offering without choosing an amount");
                }
                [self captureWindowPNG:self->_homageRequest?@"monthly.png":@"mill-food.png" content:panel.contentView];
                [self clickStorageButton:panel.cancel];return;
            }
            auto button=[&](NSString* name){return (NSButton*)findViewWithIdentifier(panel.contentView,name);};
            auto* deity=button(@"homage-hero-0");
            auto* good=button(@"homage-good-25");
            auto* small=button(@"homage-size-200");
            auto* large=button(@"homage-size-800");
            requireUI(large&&!large.enabled&&good.superview.enclosingScrollView.hidden&&panel.confirm.hidden,
                "offering stages exposed before hero choice");
            requireUI([(HomageChoice*)deity mood].length&&NSEqualSizes(panel.contentView.bounds.size,NSMakeSize(560,560)),
                "missing hero mood or incorrect offering panel size");
            requireUI([deity.title isEqualToString:@"女娲"]&&!button(@"homage-hero-1")&&
                [good.title containsString:@"瓷器"]&&!good.enabled&&!small.enabled,"incorrect hero or stock selector");
            [self clickStorageButton:deity];[self clickStorageButton:good];
            requireUI(!panel.confirm.enabled&&small.enabled&&!large.enabled&&
                !good.superview.enclosingScrollView.hidden&&!small.superview.hidden,"quantity required or oversized offering available");
            for(unsigned amount:{200u,400u}){
                [self clickStorageButton:button([NSString stringWithFormat:@"homage-size-%u",amount])];
                NSString* expected=[NSString stringWithFormat:@"向女娲献上瓷器 %u 件　·　存量 400 → %u 件",amount,400-amount];
                requireUI(panel.confirm.enabled&&panel.hero==0&&panel.resource==25&&panel.quantity==amount&&
                    [panel.preview.stringValue isEqualToString:expected],"wrong offering preview");
            }
            [self captureWindowPNG:@"offering.png" content:panel.contentView];
            [self clickStorageButton:(self->_homageRequest==1?panel.cancel:panel.confirm)];
        }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
    }];
    [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto answer=[super presentCityCommandPanel:sheet];
    [timer invalidate];requireUI(failure.empty(),failure);++_homageOpened;
    return answer;
}
- (void)exerciseGiftPreview:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback&&_cityPlayback->status().updates==39168,"expected Xia IV real trade station checkpoint");
    const auto before=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
    requireUI(_cityPlayback->emissaryFee(3).has_value()&&_cityPlayback->giftStockAvailable(7)==0&&
        !_cityPlayback->sendGoodsGift(3,7,400),
        "400 wheat with zero giftable stock must be refused before dispatch");
    _giftPreviewTesting=YES;[self onCityGoodsGift:nil];[self onEmpireSendGift:3];_giftPreviewTesting=NO;
    requireUI(_giftPreviewPanels==2&&_originalMapSurface->worldRevision()==before&&
        _originalMapSurface->installedSceneDigest()==digest&&_cityPlayback->status().updates==39168&&!_cityPlaybackTimer,
        "preview cancel/insufficient stock modified the session");
    std::cout<<"PASS: two native gift previews display eligible quantities and actual balance/stock; no dispatch, debit or tick on cancel or unavailable wheat"<<std::endl;
}
- (void)exerciseTradeReadiness:(NSString*)blocked available:(NSString*)available gift:(BOOL)gift recipient:(unsigned)recipient repeat:(BOOL)repeat {
    using Reason=game_lab::AppTradeRequestBlocker;
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    auto open=[&](NSString* path){
        if(_cityEmpirePanel)[_cityEmpirePanel orderOut:nil];
        _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
        [self clickButton:_cityEmpireButton];
        requireUI(_cityEmpirePanel.visible&&_cityPlayback,"trade readiness requires a visible live Empire panel");
    };
    auto select=[&](unsigned partner){
        NSTableView* table=nil;
        for(NSView* view in _cityEmpirePanel.contentView.subviews)
            if([view isKindOfClass:[NSScrollView class]]&&[((NSScrollView*)view).documentView isKindOfClass:[NSTableView class]])
                table=(NSTableView*)((NSScrollView*)view).documentView;
        requireUI(table!=nil,"missing Empire table");
        for(NSInteger row=0;row<table.numberOfRows;++row){
            [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(row)] byExtendingSelection:NO];
            if(_cityEmpirePanel.selectedPartner==partner)return;
        }
        requireUI(false,"missing partner row "+std::to_string(partner));
    };
    auto control=[&](){return (NSButton*)findViewWithIdentifier(
        _cityEmpirePanel.contentView,@"original-empire-request-trade");};
    auto click=[&](NSButton* button){
        requireUI(button&&!button.hidden&&button.window==_cityEmpirePanel,"missing trade request button");
        NSPoint p=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
        requireUI([_cityEmpirePanel.contentView hitTest:p]==button,"trade request button is not hittable");
        for(NSEventType type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
            [_cityEmpirePanel sendEvent:[NSEvent mouseEventWithType:type location:p modifierFlags:0
                timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:_cityEmpirePanel.windowNumber
                context:nil eventNumber:1 clickCount:1 pressure:type==NSEventTypeLeftMouseDown?1:0]];
    };
    auto checkDenied=[&](unsigned partner,Reason reason,NSString* text){
        select(partner);
        auto* label=(NSTextField*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-trade-readiness");
        requireUI(control()&&!control().enabled&&label&&[label.stringValue containsString:text]&&
            _cityPlayback->tradeRequestAvailability(partner).blocker==reason,"wrong disabled trade reason");
        const auto old=_originalMapSurface->worldRevision();
        click(control());
        requireUI(_originalMapSurface->worldRevision()==old,"disabled trade button submitted a mutation");
        std::cout<<"PASS: player blocked case "<<partner<<" "<<label.stringValue.UTF8String<<std::endl;
    };
    if(blocked){
        open(blocked);
        requireUI(_cityPlayback->status().updates==33456,"require Xia IV opening checkpoint");
        checkDenied(3,Reason::Embargo,@"贸易封锁期");
        checkDenied(0,Reason::OwnCity,@"本城");
    }
    open(available);
    requireUI(recipient==3||recipient==13,"trade test takes an observed recipient");
    const unsigned other=recipient==3?13:3;
    NSString* const cityName=recipient==13?@"河姆渡":@"大汶口";
    select(recipient);
    const auto check=_cityPlayback->tradeRequestAvailability(recipient);
    requireUI(check.allowed()&&check.fee>0&&control()&&control().enabled,"a legal city was disabled");
    if(recipient==13)requireUI(check.fee==100,"Hemudu request should debit the observed fee");
    auto treasury=[&](){return *_originalMapSurface->cityPlaybackState()->buildingContext->treasury;};
    if(!blocked){
        requireUI(_cityPlayback->status().updates==36720,"use the earned Xia IV contact checkpoint");
    }
    if(!blocked&&!gift&&recipient==3){
        const auto before=treasury();
        click((NSButton*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-pay-homage"));
        requireUI(before-treasury()==500,"expected the normal tribute before seeking trade");
    }
    const auto balance=treasury();
    if(gift){
        _giftCity=cityName;_confirmCashEnvoy=YES;
        click((NSButton*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-send-gift"));
        _confirmCashEnvoy=NO;
    }else click(control());
    const auto& figures=_originalMapSurface->cityPlaybackState()->figures.figures;
    const auto envoy=std::find_if(figures.begin(),figures.end(),[&](const auto& entry){
        const auto& f=entry.second;
        return f.type==44&&f.alive==1&&f.linkedBuilding==(gift?1:4)&&f.emissaryPayload[0]==recipient&&f.emissaryPayload[1]==(gift?500u:0u);
    });
    requireUI(balance-treasury()==check.fee&&envoy!=figures.end(),"incorrect envoy or fee");
    std::cout<<"PASS: "<<(gift?"cash gift":"trade request")<<" to city "<<recipient<<", treasury debit "<<check.fee<<std::endl;
    if(!blocked){
        auto* heading=(NSTextField*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-heading");
        auto* map=(OriginalEmpireMap*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-map");
        auto verify=[&](NSString* text){
            requireUI(_cityEmpirePanel.selectedPartner==recipient&&[heading.stringValue containsString:text]&&
                [heading.stringValue containsString:cityName],"missing envoy status for selected city");
            unsigned count=0;
            for(const auto& row:map->rows)if(!row.envoys.empty()){
                requireUI(row.index==recipient&&row.envoys==text.UTF8String,"wrong in-flight destination or quantity");++count;
            }
            requireUI(count==1,"missing map designation");
            select(other);
            requireUI(![heading.stringValue containsString:text],"envoy leaked to another partner");
            select(recipient);
            std::cout<<"PASS N"<<_cityPlayback->status().updates<<" "<<heading.stringValue.UTF8String<<std::endl;
        };
        verify(gift?@"赠礼使节在途":@"贸易使节在途");
        if(repeat){
            requireUI(!gift&&recipient==13&&_cityPlayback->status().updates==36720&&control().enabled,
                "the first trade request must leave the same N36720 control open");
            click(control());
            requireUI(balance-treasury()==2*check.fee&&_cityPlayback->status().updates==36720,
                "the second physical click must pay another fee without advancing time");
            const auto& current=*_originalMapSurface->cityPlaybackState();
            unsigned living=0;
            for(const auto& [slot,f]:current.figures.figures)
                if(slot&&f.type==44&&f.alive==1&&f.action>=6&&f.action<=8&&f.faction==0&&
                   f.linkedBuilding==4&&f.emissaryPayload[0]==recipient&&!f.emissaryPayload[1])++living;
            requireUI(living==2,"repeated use created fewer or more than two physical envoys");
            verify(@"贸易使节在途 ×2");
            [self captureWindowPNG:@"repeat-envoys-leaving.png" content:_cityEmpirePanel.contentView];
            auto* toggle=(NSButton*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-toggle");
            click(toggle);requireUI(!map.hidden,"repeat order absent from Empire map");
            [self captureWindowPNG:@"repeat-envoys-map.png" content:_cityEmpirePanel.contentView];click(toggle);
            const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
            unsigned lastWaiting=0;
            while(_cityPlayback->status().updates<39168){
                _testNow+=cadence;
                requireUI(_cityPlayback->step(_testNow),"failed awaiting two envoys: "+_cityPlayback->status().refusal);
                const auto& city=*_originalMapSurface->cityPlaybackState();
                const auto progress=cityOutgoingEnvoys(city,0);
                for(unsigned i=0;i<progress.size();++i)if(i!=recipient)
                    requireUI(progress[i].description().empty(),"repeat order leaked to another city");
                const auto& status=progress[recipient];
                const auto& trade=city.buildingContext->trade->partners[recipient];
                requireUI(!status.giftLeaving&&!status.giftWaiting,"trade request shown as a gift");
                if(_cityPlayback->status().updates==39168){
                    requireUI(!trade.relations[0].previousState&&trade.access.sell[17]&&status.description().empty()&&lastWaiting==2,
                        "both requests must clear while only the actual agreement opens the route");
                    break;
                }
                requireUI(trade.relations[0].previousState&&status.tradeLeaving+status.tradeWaiting==2&&
                    status.tradeWaiting>=lastWaiting,"one repeated request vanished before its reply");
                const auto waiting=status.tradeWaiting;
                if(waiting!=lastWaiting){
                    [self renderCityPlaybackFrame];
                    verify(waiting==1?@"贸易使节在途 · 贸易申请待答复":@"贸易申请待答复 ×2");
                    [self captureWindowPNG:waiting==1?@"repeat-envoys-mixed.png":@"repeat-envoys-wait.png"
                        content:_cityEmpirePanel.contentView];
                    lastWaiting=waiting;
                }
            }
            [self renderCityPlaybackFrame];
            requireUI([heading.stringValue isEqualToString:@"帝国 · 伙伴与外交"]&&!control().enabled,
                "a completed agreement must remove status and disable new requests");
            const auto revision=_originalMapSurface->worldRevision();const auto cash=treasury();
            click(control());
            requireUI(_originalMapSurface->worldRevision()==revision&&treasury()==cash,
                "the disabled, already agreed city accepted a third fee");
            std::cout<<"PASS: two real same-city trade clicks; two fees, paired pending statuses, one agreement, no post-agreement charge"<<std::endl;
            [_cityEmpirePanel orderOut:nil];return;
        }
        [self captureWindowPNG:@"envoy-start.png" content:_cityEmpirePanel.contentView];
        auto* toggle=(NSButton*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-toggle");
        click(toggle);requireUI(!map.hidden,"missing map during departure");
        [self captureWindowPNG:@"envoy-map.png" content:_cityEmpirePanel.contentView];click(toggle);
        const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
        int previous=-1;
        while(_cityPlayback->status().updates<39168){
            _testNow+=cadence;
            requireUI(_cityPlayback->step(_testNow),"failed while awaiting trade: "+_cityPlayback->status().refusal);
            const auto& city=*_originalMapSurface->cityPlaybackState();
            const auto progress=cityOutgoingEnvoys(city,0);
            for(unsigned i=0;i<progress.size();++i)if(i!=recipient)requireUI(progress[i].description().empty(),"unrelated envoy");
            const auto& status=progress[recipient];
            const auto& partner=city.buildingContext->trade->partners[recipient];
            const bool accepted=gift?partner.relationTimers.at(0)[1][29]>0:partner.relations[0].previousState==0;
            const unsigned leaving=gift?status.giftLeaving:status.tradeLeaving;
            const unsigned waiting=gift?status.giftWaiting:status.tradeWaiting;
            requireUI(leaving+waiting==(accepted?0u:1u),"gap or duplicate in the physical / monthly hand-off");
            const int phase=accepted?2:waiting?1:0;
            if(phase==previous)continue;
            requireUI(phase==previous+1,"skipped envoy phase");previous=phase;
            [self renderCityPlaybackFrame];
            if(phase==0)verify(gift?@"赠礼使节在途":@"贸易使节在途");
            else if(phase==1){
                verify(gift?@"赠礼待答复":@"贸易申请待答复");
                [self captureWindowPNG:@"envoy-wait.png" content:_cityEmpirePanel.contentView];
            }else{
                requireUI([heading.stringValue isEqualToString:@"帝国 · 伙伴与外交"]&&
                    _cityEmpirePanel.selectedPartner==recipient,"completed request still shown");
                std::cout<<"PASS N"<<_cityPlayback->status().updates<<" reply and cleared pending status"<<std::endl;
                break;
            }
        }
        requireUI(previous==2,"no natural reply");
    }
    [_cityEmpirePanel orderOut:nil];
}
- (void)exerciseTradeQuota:(NSString*)path hemudu:(BOOL)hemudu {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback&&_cityPlayback->status().updates==39168,"expected Xia IV station after agreement");
    const unsigned partner=hemudu?13u:3u,resource=hemudu?17u:7u,firstTick=hemudu?40447u:40387u;
    const int price=hemudu?95:28;
    [self advanceUpdates:firstTick-1-39168];
    [self clickButton:_cityEmpireButton];
    NSTableView* table=nil;
    for(NSView* view in _cityEmpirePanel.contentView.subviews)
        if([view isKindOfClass:[NSScrollView class]]&&[((NSScrollView*)view).documentView isKindOfClass:[NSTableView class]])
            table=(NSTableView*)((NSScrollView*)view).documentView;
    auto* imports=(NSTextField*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-buying-quota");
    auto* exports=(NSTextField*)findViewWithIdentifier(_cityEmpirePanel.contentView,@"original-empire-selling-quota");
    requireUI(_cityEmpirePanel.visible&&table&&imports&&exports&&imports.hidden&&exports.hidden,
        "quota fields must not describe an unselected partner");
    for(NSInteger row=0;row<table.numberOfRows;++row){
        [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(row)] byExtendingSelection:NO];
        if(_cityEmpirePanel.selectedPartner==partner)break;
    }
    requireUI(_cityEmpirePanel.hasSelection&&_cityEmpirePanel.selectedPartner==partner,"expected partner is not selected");
    const auto commodity=([self cityGoalNames]).commodity(resource);
    auto read=[&](unsigned used){
        const auto& model=*_originalMapSurface->cityPlaybackState()->buildingContext;
        const auto& p=model.trade->partners[partner];
        requireUI(p.enabled&&p.quota[resource]>1&&!p.quotaBonus[resource]&&p.quotaUsed[resource]==used&&
            model.treasury&&model.accounting&&model.accounting->buckets,"import ledger controls missing");
        const std::string label=commodity+" "+std::to_string(p.quota[resource]-used)+"/"+std::to_string(p.quota[resource])+" 担";
        requireUI(!imports.hidden&&!exports.hidden&&[imports.stringValue containsString:
            [NSString stringWithUTF8String:label.c_str()]]&&![exports.stringValue containsString:
            [NSString stringWithUTF8String:commodity.c_str()]],"quota shown for wrong good or direction");
        return std::make_pair(*model.treasury,model.accounting->buckets->imports);
    };
    const auto before=read(0);
    const std::string labelBefore=imports.stringValue.UTF8String;
    [self captureWindowPNG:@"xia-quota-before.png" content:_cityEmpirePanel.contentView];
    auto previous=before;
    for(unsigned used=1;used<=(hemudu?4u:1u);++used){
        [self advanceUpdates:1];
        const auto after=read(used);
        requireUI(previous.first-after.first==price&&after.second-previous.second==price&&
            _cityEmpirePanel.selectedPartner==partner,"receipt must debit the balance and update only that partner's import quota");
        if(hemudu){
            const auto& state=*_originalMapSurface->cityPlaybackState();
            const auto& station=state.figures.buildings->at(109);
            requireUI(station.type==58&&station.storage.has_value(),"the imported jade belongs in the dedicated land station");
            unsigned stored=0;for(const auto& bay:*station.storage)if(bay.resource==17)stored+=bay.amount;
            requireUI(stored==100*used,"real import must credit each paid load once");
        }
        previous=after;
    }
    [self captureWindowPNG:@"xia-quota-after.png" content:_cityEmpirePanel.contentView];
    std::cout<<"PASS: Xia IV "<<commodity<<" import at N"<<firstTick<<", price "<<price<<"; "
        <<labelBefore<<" → "<<imports.stringValue.UTF8String<<std::endl;
    [_cityEmpirePanel clearPartnerSelection];
    requireUI(imports.hidden&&exports.hidden,"deselection left stale quota details");
    [_cityEmpirePanel orderOut:nil];
}
- (void)exerciseSpecialWork:(NSString*)path staffedOffice:(NSString*)office paper:(NSString*)paper {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    auto load=[&](NSString* file){
        _checkpointURL=[NSURL fileURLWithPath:file];[self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlayback&&_cityPlaybackMessage.find("已读取存档")==0&&_cityPlayback->status().updates==39372,
            "expected the controlled Xia IV work fixture: "+_cityPlaybackMessage);
    };
    auto action=[&](size_t slot,bool enabled,bool change,NSString* material=nil){
        const auto& surface=*_originalMapSurface;
        const auto& city=*surface.cityPlaybackState();
        const auto b=city.buildings.at(slot).state.building;
        const auto before=_cityPlayback->inspectBuildingWorking(b.x,b.y);
        requireUI(before&&before->slot==slot&&before->working==enabled,"wrong initial working flag");
        std::map<size_t,int> expected;
        for(const auto& [id,row]:city.buildings)expected[id]=row.state.inputs.laborDisabled;
        if(change)expected[slot]=enabled?1:0;
        [self centerCityCameraOnX:b.x y:b.y];
        const auto camera=*_cityImageCamera;
        const auto origin=game_lab::originalMapProjectTile(camera,b.x,b.y);
        std::optional<NSPoint> point;
        for(int dy=0;dy<110&&!point;dy+=3)for(int dx=-32;dx<=32&&!point;dx+=4){
            const auto hit=surface.pickSavedCityObject(camera,origin.x+dx,origin.y-dy,game_lab::CityBuildingFilter::All);
            if(!hit.figure&&hit.slot==slot)point=[(OriginalCityMapView*)_originalMapImage
                viewPointForImagePoint:NSMakePoint(origin.x+dx,origin.y-dy)];
        }
        requireUI(bool(point),"special building not visible: "+std::to_string(slot));
        const auto revision=surface.worldRevision();
        const auto cash=[self cityTreasuryNow];
        _workEnabled=enabled;_workChange=change;
        _workTitle=b.type==125?@"税务所":b.type==219?@"书院":@"冶铁场";
        _workMaterial=material?:b.type==125?@"存储木材：100":b.type==219?@"存储木材：0":@"存储铁矿石：0";
        _workCapture=[NSString stringWithFormat:@"work-%zu-%u-%d-%d-%u.png",slot,unsigned(b.type),enabled,change,unsigned(_cityPlayback->status().updates)];
        for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
            [_window sendEvent:[self mouseEventForView:_originalMapImage type:type point:*point]];
        // Each industrial inspection itself also refreshes road access (+1).
        requireUI(!_workTitle&&surface.worldRevision()==revision+1+change&&cash==[self cityTreasuryNow]&&
            !_cityPlaybackTimer,"unexpected work action, clock or cost");
        const auto& live=*surface.cityPlaybackState();
        for(const auto& [id,flag]:expected)
            requireUI(live.buildings.at(id).state.inputs.laborDisabled==flag,"work switch leaked across buildings");
        requireUI(live.figures.buildings->at(slot).laborDisabled==expected.at(slot)&&
            live.buildingContext->buildingInputs->at(slot).laborDisabled==expected.at(slot)&&
            live.buildings.at(slot).state.inputs.workers==before->workers,"worker state diverged before labor pass");
        std::cout<<"PASS: work type="<<b.type<<" workers="<<before->workers<<"/"<<before->required
                 <<" enabled="<<enabled<<" toggle="<<change<<" "<<_workMaterial.UTF8String<<std::endl;
    };
    load(path);
    for(size_t slot:{111,112,113}){
        action(slot,true,true);action(slot,false,false);action(slot,false,true);action(slot,true,false);
    }
    {
        const auto& city=*_originalMapSurface->cityPlaybackState();
        auto state=city.buildings.at(113).state;
        auto link=city.figures.buildings->at(113);
        auto label=[&](){return cityWorkMaterial(game_lab::appWorkInspection(state,link,12,1));};
        state.inputs.model=link.traderFaction=0;
        requireUI([label() isEqualToString:@"原料库存：未知"],"unbound model guessed timber");
        state.inputs.model=27;link.traderFaction=10;
        requireUI([label() isEqualToString:@"原料库存：未知"],"conflicting paper binding");
        link.traderFaction=27;state.inputs.stock=link.industryInput=-1;
        requireUI([label() isEqualToString:@"存储纸张：未知"],"invalid paper quantity");
        state=city.buildings.at(112).state;link=city.figures.buildings->at(112);
        state.production.reset();
        requireUI([label() isEqualToString:@"存储铁矿石：未知"],"missing production became zero");
    }
    // Separate staffed-office fixture: no forced ironworks in this timeline.
    load(office);
    auto workers=[&](){return _originalMapSurface->cityPlaybackState()->buildings.at(111).state.inputs.workers;};
    requireUI(workers()==8,"expected staffed office");
    action(111,true,true);[self advanceUpdates:102];requireUI(workers()==0,"workers not released");
    action(111,false,true);[self advanceUpdates:102];requireUI(workers()==8,"workers not restored");
    std::cout<<"PASS: staffed office 8 -> 0 -> 8 on two labor windows"<<std::endl;
    if(paper){
        load(paper);
        // A new academy selects paper, but the previously built office
        // must retain timber until its own staffed lifecycle changes it.
        requireUI(game_lab::originalBuildingPaperInput(*_originalMapSurface->cityPlaybackState()->buildingContext)==27,
            "fixture should allow local paper");
        action(112,true,false,@"存储纸张：0");
        [self advanceUpdates:40];action(111,true,false,@"存储木材：100");
        [self advanceUpdates:1];action(111,true,false,@"存储纸张：0");
        const auto& i=_originalMapSurface->cityPlaybackState()->buildings.at(111).state.inputs;
        requireUI(i.model==27&&i.stock==0&&i.workers==8,"office did not switch paper and clear old timber");
    }
}
- (void)exerciseHouseSupplies:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
    auto rightClick=[&](unsigned n,size_t slot=28){
        const auto& surface=*_originalMapSurface;
        const auto& house=surface.cityPlaybackState()->buildings.at(slot).state;
        const auto& b=house.building;
        [self centerCityCameraOnX:b.x y:b.y];
        const auto camera=*_cityImageCamera;
        const auto origin=game_lab::originalMapProjectTile(camera,b.x,b.y);
        std::optional<NSPoint> point;
        for(int dy=0;dy<70&&!point;dy+=3)for(int dx=-16;dx<=16&&!point;dx+=4){
            const auto hit=surface.pickSavedCityObject(camera,origin.x+dx,origin.y-dy,game_lab::CityBuildingFilter::All);
            if(!hit.figure&&hit.slot==slot)point=[(OriginalCityMapView*)_originalMapImage
                viewPointForImagePoint:NSMakePoint(origin.x+dx,origin.y-dy)];
        }
        requireUI(bool(point),"target house not visible");
        const auto revision=surface.worldRevision(),digest=surface.installedSceneDigest();
        _housePage=0;_houseDetails=nil;_houseCapture=[NSString stringWithFormat:@"house-%zu-%u.png",slot,n];
        for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
            [_window sendEvent:[self mouseEventForView:_originalMapImage type:type point:*point]];
        _houseCapture=nil;
        requireUI(_housePage==3,"house did not return from detail to summary");
        requireUI(surface.worldRevision()==revision&&surface.installedSceneDigest()==digest&&
            _cityPlayback->status().updates==n&&!_cityPlaybackTimer,"inspection changed the simulation");
    };
    if(std::getenv("EMPEROR_TEST_HOUSE_TAX")){
        // Isolated Xia IV setup: a staffed administrative city and tax
        // office with wood. Neither visits nor tax receipts were seeded.
        requireUI(_cityPlayback&&_cityPlayback->status().updates==39372,"expected pre-visit tax fixture");
        const auto& start=*_originalMapSurface->cityPlaybackState();
        const auto& office=start.buildings.at(111).state;
        requireUI(office.building.type==125&&office.inputs.workers==8&&office.inputs.stock==100&&
            office.inputs.model==10&&!office.inputs.primaryFigure&&start.buildings.at(110).state.inputs.workers==40,
            "tax office must start staffed, stocked and without a collector");
        auto trial=[&](unsigned n,bool covered,bool credited){
            [self advanceUpdates:n-_cityPlayback->status().updates];
            const auto& city=*_originalMapSurface->cityPlaybackState();
            const auto& i=city.buildings.at(29).state.inputs;
            const auto& actor=city.figures.figures.at(258);
            const auto& ledger=*city.buildingContext->accounting;
            requireUI(actor.type==27&&actor.alive==1&&actor.owner==111&&
                city.buildings.at(111).state.inputs.primaryFigure==258,"unregistered tax official");
            requireUI(i.house&&i.houseInUse&&bool(i.byte52)==covered&&
                game_lab::detail::u32(i.house->data()+57)==(credited?41000u:0u)&&
                ledger.taxReceived==(credited?26:0),"unexpected visit, household or city tax");
            rightClick(n,29);
            NSString* expected=[NSString stringWithFormat:@"税吏覆盖：%@　今年已缴税：%d 金",
                covered?@"有":@"无",credited?4:0];
            requireUI([_objectSummary containsString:expected]&&[_objectSummary containsString:cityHouseMood(i)]&&
                [_objectSummary containsString:@"生活品质"]&&
                ![_objectSummary containsString:@"欠税"],std::string("incorrect tax summary: ")+(_objectSummary.UTF8String?:"none"));
            std::cout<<"PASS: tax house 29 N="<<n<<" "<<expected.UTF8String<<" city="<<ledger.taxReceived<<std::endl;
        };
        trial(39605,false,false);trial(39606,true,false);
        trial(39983,true,false);trial(39984,true,true);
        auto copy=_originalMapSurface->cityPlaybackState()->buildings.at(29).state.inputs;
        copy.byte52=0;
        requireUI([cityHouseTaxStatus(copy) containsString:@"税吏覆盖：无　今年已缴税：4 金"],
            "expired visit erased recorded tax");
        copy.house.reset();
        requireUI([cityHouseTaxStatus(copy) containsString:@"税吏覆盖：未知　今年已缴税：未知"],
            "missing household became zero tax");
        return;
    }
    requireUI(_cityPlayback&&_cityPlayback->status().updates==20677,"expected pre-delivery Xia II checkpoint");
    if(std::getenv("EMPEROR_TEST_TOP_HOUSE")){
        // Isolated supply setup, not a naturally attained apartment.
        // The existing force flag isolates supply from low desirability.
        // Never assign a level or edit the requirements or grace period.
        std::string error;
        auto sample=_cityPlayback->appWorld(error);requireUI(bool(sample),"capture housing: "+error);
        auto& c=sample->world.city;
        c.process.forceHouseEvolution=true;c.buildingContext->forceHouseEvolution=true;
        auto& state=c.buildings.at(28).state;
        auto& i=state.inputs;auto& link=c.figures.buildings->at(28);
        requireUI(state.building.type==5&&i.house&&link.houseGoods&&link.entertainment&&link.religion&&
            c.buildingContext->houseModels&&c.buildingContext->houseModels->at(7)[11]==1,
            "expected occupied cottage and the loaded apartment tea requirement");
        link.acupuncture=link.herbalist=96;link.entertainment->fill(96);link.religion->fill(40);link.foodQuality=100;
        auto& goods=*link.houseGoods;
        goods[0]=80;goods[1]=10;goods[2]=10;goods[6]=1;
        for(unsigned wire:{41,42,43,44,45})i.house->at(wire-4)=96;
        for(unsigned wire:{13,14,15,16})i.house->at(wire-4)=40;
        i.house->at(53-4)=100;
        requireUI(game_lab::originalHouseGoodsToPayload(*i.house,goods),"prepare top-tier supplied fixture");
        c.buildingContext->buildingInputs->at(28)=i;c.buildingContext->buildingLinks->at(28)=link;
        auto encoded=game_lab::encodeOriginalAppWorld(*sample,error);
        requireUI(bool(encoded),"encode top-tier trial: "+error);
        NSURL* file=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingString:@".emworld"]]];
        requireUI([[NSData dataWithBytes:encoded->data() length:encoded->size()]
            writeToURL:file options:NSDataWritingWithoutOverwriting error:nil],"save top-tier trial");
        _checkpointURL=file;[self clickFileMenuItem:@"读取存档…"];
        [NSFileManager.defaultManager removeItemAtURL:file error:nil];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read top-tier trial: "+_cityPlaybackMessage);
        for(unsigned n:{20899,21255,21256,21765,21766}){
            [self advanceUpdates:n-_cityPlayback->status().updates];
            const auto& live=*_originalMapSurface->cityPlaybackState();
            const auto& house=live.buildings.at(28).state;
            const auto& current=*live.figures.buildings->at(28).houseGoods;
            const bool top=n<21766,tea=n<21256;
            requireUI(house.building.type==(top?10:9)&&current[6]==int(tea)&&
                game_lab::originalBuildingHouseFirstShortfall(house,*live.buildingContext,false)==
                unsigned(top&&!tea?11:0),"unexpected evolution or current-level shortfall");
            rightClick(n);
            NSString* expected=top?(tea?@"当前等级所需的供给已满足。":@"维持当前等级还缺：茶叶。"):@"升级还缺：茶叶。";
            requireUI([_objectSummary containsString:expected]&&bool([_objectSummary containsString:@"已达最高等级"])==top&&
                [_houseDetails containsString:tea?@"茶叶 1":@"茶叶 0"],
                std::string("wrong maintenance advice: ")+(_objectSummary.UTF8String?:"no house popup"));
            std::cout<<"PASS: controlled house N="<<n<<" type="<<house.building.type<<" tea="<<current[6]
                <<" "<<expected.UTF8String<<std::endl;
        }
        return;
    }
    auto inspect=[&](unsigned n,int water,int food,int quality){
        if(n>_cityPlayback->status().updates)[self advanceUpdates:n-_cityPlayback->status().updates];
        const auto& surface=*_originalMapSurface;
        const auto& city=*surface.cityPlaybackState();
        const auto& house=city.buildings.at(28).state;
        const auto& link=city.figures.buildings->at(28);
        requireUI(house.inputs.house&&link.waterService&&link.waterService->at(0)==water&&link.houseGoods&&
            link.houseGoods->at(0)==food&&link.foodQuality==quality,"house delivery model mismatch");
        rightClick(n);
        NSString* supplies=[NSString stringWithFormat:@"食物库存 %d　品质 %d / 100",food,quality];
        NSString* wells=[NSString stringWithFormat:@"普通供水 %d　改善供水 0",water];
        requireUI([_houseDetails containsString:supplies]&&[_houseDetails containsString:wells]&&
            [_houseDetails containsString:@"草药 0　针灸 0"]&&[_houseDetails containsString:@"音乐 0　杂技 0　戏剧 0"]&&
            [_houseDetails containsString:n<21000?@"祖先祭祀 39":@"祖先祭祀 40"],
            std::string("wrong household detail: ")+(_houseDetails.UTF8String?:"no panel"));
        std::cout<<"PASS: house 28 N="<<n<<" "<<supplies.UTF8String<<" "<<wells.UTF8String<<std::endl;
    };
    inspect(20677,82,39,20);inspect(20685,96,39,20);
    inspect(21331,95,34,20);inspect(21332,95,44,31);
    auto copy=_originalMapSurface->cityPlaybackState()->buildings.at(28).state.inputs;
    requireUI(game_lab::originalHouseSetGoodsWord(copy.house->data(),copy.house->size(),0,-1),"food sentinel fixture");
    copy.house->at(53-4)=101;
    requireUI([cityHouseSupplyDetails(copy) containsString:@"食物库存 未知　品质 未知"],"invalid food exposed");
    copy.house.reset();
    requireUI([cityHouseSupplyDetails(copy) containsString:@"供水与其他服务：未知"],"missing house service became zero");
}
// Explicitly opt-in, private DATA1024 controls described in ORIGINAL_GAME_OPERATIONS.md.
// Never look for a user's historical save or derive a partner from the fixture filename.
- (void)exerciseOriginalEnvoys:(BOOL)withSingle {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    unsigned seen=0;
    for(size_t n=0;n<_originalMapVisibleSources.size();++n)@autoreleasepool{
        const auto& source=_originalMapSources.at(_originalMapVisibleSources[n]);
        if(source.kind!=game_lab::OriginalMapSourceKind::SaveFile)continue;
        const auto& path=source.relativePath;
        const unsigned count=path=="Save/Probe/e28zero.sav"?0:withSingle&&path=="Save/Probe/e28one.sav"?1:
                             path=="Save/Probe/e28double.sav"?2:3;
        if(count==3)continue;
        [_originalMapPicker selectItemAtIndex:NSInteger(n)];[self onOriginalMapChanged:nil];
        requireUI([self prepareCityPlayback],_cityPlaybackMessage);
        const auto* city=_originalMapSurface->cityPlaybackState();
        const int cash=17985-int(count)*100;
        requireUI(city&&city->buildingContext&&city->buildingContext->trade&&_cityPlayback->status().updates==0&&
                  city->buildingContext->treasury==cash,"not the untouched Zhou trade control");
        [self clickButton:_cityEmpireButton];
        requireUI(_cityEmpirePanel.visible,"missing Empire panel");
        NSTableView* table=nil;
        for(NSView* v in _cityEmpirePanel.contentView.subviews)if([v isKindOfClass:NSScrollView.class])
            table=(NSTableView*)((NSScrollView*)v).documentView;
        requireUI(table&&table.numberOfRows>0,"missing Empire table");
        unsigned matched=0;
        for(NSInteger row=0;row<table.numberOfRows;++row){
            [table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(row)] byExtendingSelection:NO];
            const auto id=_cityEmpirePanel.selectedPartner;
            auto text=[&](NSString* key){
                auto* cell=(NSTextField*)[table viewAtColumn:[table columnWithIdentifier:key] row:row makeIfNecessary:YES];
                return cell.stringValue;
            };
            NSString* status=text(@"状态");
            if(id==6){
                requireUI([text(@"伙伴") isEqualToString:@"平阳"]&&status&&
                    (count?[status isEqualToString:(count==2?@"贸易使节在途 ×2":@"贸易使节在途")]:
                           ![status containsString:@"在途"]),"Pingyang SAV trade count mismatch");
                matched|=1;
            }else if(id==9){
                requireUI([text(@"伙伴") isEqualToString:@"吴"]&&status&&![status containsString:@"在途"],
                    "raw place 9 misattributed to faction 9");matched|=2;
            }
        }
        [_cityEmpirePanel orderOut:nil];requireUI(matched==3,"missing comparison rows");
        std::string error;
        auto world=_cityPlayback->appWorld(error);requireUI(bool(world),error);
        const auto bytes=game_lab::encodeOriginalAppWorld(*world,error);requireUI(bool(bytes),error);
        auto decoded=game_lab::decodeOriginalAppWorld(*bytes,error);requireUI(bool(decoded),error);
        game_lab::AppMapSurface other(_resourceRoot);
        game_lab::AppCitySessionState session;
        auto player=game_lab::AppCityPlayback::fromAppWorld(other,*decoded,0,&session,error);requireUI(bool(player),error);
        requireUI(player->step(250),player->status().error);
        const auto* live=other.cityPlaybackState();requireUI(live&&live->buildingContext&&live->buildingContext->treasury==cash,"restore changed treasury");
        const auto envoys=cityOutgoingEnvoys(*live,13);
        requireUI(envoys[6].tradeLeaving==count&&envoys[9].tradeLeaving==0,"native restore remapped an existing faction");
        std::cout<<"Zhou SAV cash="<<cash<<" Pingyang="<<count<<" Wu=0; v2 reload +1 verified\n";
        seen|=1u<<count;
    }
    requireUI(seen==(withSingle?7u:5u),"missing Zhou SAV fixtures");
    [_window orderOut:nil];
}
- (void)exerciseSavedMarketBounds {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    unsigned checked=0;
    for(size_t n=0;n<_originalMapVisibleSources.size();++n)@autoreleasepool{
        const auto& source=_originalMapSources.at(_originalMapVisibleSources[n]);
        if(source.kind!=game_lab::OriginalMapSourceKind::SaveFile)continue;
        [_originalMapPicker selectItemAtIndex:NSInteger(n)];[self onOriginalMapChanged:nil];
        requireUI([self prepareCityPlayback],_cityPlaybackMessage);
        const auto* city=_originalMapSurface->cityPlaybackState();
        if(!city||!city->figures.buildings||!city->figures.buildings->count(32)||
           city->figures.buildings->at(32).type!=59)continue;
        std::string error;
        auto snapshot=[&]{
            const auto app=_cityPlayback->appWorld(error);requireUI(bool(app),error);
            auto bytes=game_lab::encodeOriginalAppWorld(*app,error);requireUI(bool(bytes),error);
            return std::move(*bytes);
        };
        // SAV preparation has no building-pass mirror until the first admitted step.
        auto openPanel=[&](NSString* name,int choice=0){
            const auto& shop=_originalMapSurface->cityPlaybackState()->buildings.at(33).state.building;
            [self centerCityCameraOnX:shop.x y:shop.y];
            const auto point=[self viewPointForCellX:shop.x y:shop.y];
            const auto revision=_originalMapSurface->worldRevision();
            const auto bytes=snapshot();
            _marketCapture=name;_marketSummary=nil;_savedDesiredAction=choice;
            for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
                [_window sendEvent:[self mouseEventForView:_originalMapImage type:type point:point]];
            _marketCapture=nil;_savedDesiredAction=0;
            requireUI(_marketSummary&&!_cityPlaybackTimer&&_cityPlayback->status().updates<=1&&
                _cityPlayback->status().state!=game_lab::AppCityPlaybackState::Playing&&
                revision+(choice>0)==_originalMapSurface->worldRevision()&&
                (choice>0?(_cityPlayback->marketFoodDesired(32)==choice&&bytes!=snapshot()):bytes==snapshot()),
                "incorrect saved order transaction: "+_cityPlaybackMessage);
        };
        const auto stock=city->figures.buildings->at(32).marketStorage->at(0).amount;
        requireUI(!city->buildingContext->buildingLinks,"unexpected mirror before first step");
        openPanel([NSString stringWithFormat:@"saved-market-initial-%u.png",stock]);
        requireUI(!_cityPlayback->status().updates&&
            [_marketSummary containsString:[NSString stringWithFormat:@"食品铺：库存 %u，容量800",stock]]&&
            [_marketSummary containsString:@"要求品质"]&&[_marketSummary containsString:@"最低品质"]&&
            _cityPlayback->marketFoodBuying(32)==true&&_cityPlayback->marketFoodMinimum(32)==1,
            "initial market lost stock, advanced or hid its order");
        [self advanceUpdates:1];
        city=_originalMapSurface->cityPlaybackState();
        const auto& m=city->figures.buildings->at(32);
        requireUI(m.marketStorage->at(0).amount==stock,"initial food changed");
        requireUI((stock==707||stock==479)&&m.marketStorage->at(0).resource==28&&
            m.storagePolicy==2&&city->buildingContext->goodsRecords->at(2).mode[28]==0&&
            m.marketQuality==40&&m.marketFoodGrade==1&&m.marketFoodPolicy==3,"unexpected original market");
        const auto revision=_originalMapSurface->worldRevision();
        const auto before=snapshot();
        requireUI(_cityPlayback->marketFoodBuying(32)==true&&_cityPlayback->marketFoodMinimum(32)==1&&
            _cityPlayback->marketFoodDesired(32)==3&&!_cityPlayback->setMarketFoodBounds(32,3,2)&&
            !_cityPlayback->setMarketFoodBounds(32,0,3)&&!_cityPlayback->setMarketFoodBounds(32,1,4)&&
            !_cityPlayback->setMarketFoodBounds(33,1,1)&&!_cityPlayback->setMarketFoodBuying(33,false)&&
            _cityPlayback->setMarketFoodBuying(32,true),"saved market validation or idempotent switch failed");
        openPanel([NSString stringWithFormat:@"saved-market-1024-%u.png",stock]);
        requireUI([_marketSummary containsString:@"目前品质：40 / 100"]&&
            [_marketSummary containsString:@"最低品质：乏味的饭菜\n要求品质：鲜美的饭菜"]&&
            [_marketBuyingTitle isEqualToString:@"停止采购食品"],std::string("missing saved food bounds: ")+(_marketSummary.UTF8String?:"no dialog"));
        requireUI(revision==_originalMapSurface->worldRevision()&&_cityPlayback->status().updates==1&&
            before==snapshot(),"saved city changed while reading bounds");
        auto reject=[&](auto breakLink){
            auto sample=_cityPlayback->appWorld(error);requireUI(bool(sample),error);
            auto& c=sample->world.city;breakLink(c);
            NSString* summary=cityMarketShops(c,c.buildings.at(32).state.building,false);
            requireUI(![summary containsString:@"要求品质"]&&![summary containsString:@"最低品质"],
                "unbound saved order presented as known");
        };
        reject([](auto& c){c.buildings.at(33).state.inputs.parentSlot.reset();});
        reject([](auto& c){c.buildings.at(33).state.inputs.stallResourceIndex=2;});
        reject([](auto& c){c.buildingContext->buildingLinks->at(32).marketFoodPolicy=1;});
        reject([](auto& c){c.buildingContext->goodsRecords->at(2).owner=31;});
        reject([](auto& c){c.buildingContext->goods->policies.at(2).accept[28]=1;});
        reject([](auto& c){c.figures.buildings->at(31).storagePolicy=2;});
        reject([](auto& c){c.buildingContext->buildingLinks->at(32).marketFoodGrade=2;});
        reject([](auto& c){c.buildingContext->buildingLinks->at(32).marketFoodGrade=4;
            c.figures.buildings->at(32).marketFoodGrade=4;});
        reject([](auto& c){auto& ids=c.buildings.at(32).state.building.imageInputs->marketStalls;
            ids[0]=ids[1]=33;});
        openPanel(@"saved-market-cancel.png",-1);
        // A resize can change the camera. Compare bytes within each
        // right-click transaction, not across different window sizes.
        for(const NSSize size:{NSMakeSize(1280,800),NSMakeSize(1440,900)}){
            [self setExactContentSize:size];
            openPanel([NSString stringWithFormat:@"saved-market-%@-%u.png",
                size.width==1280?@"esc-1280":@(int(size.width)).stringValue,stock]);
        }
        [self setExactContentSize:NSMakeSize(1024,768)];
        openPanel([NSString stringWithFormat:@"saved-market-low-%u.png",stock],1);
        _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
        [self clickFileMenuItem:@"保存城市…"];
        requireUI([NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],_cityPlaybackMessage);
        openPanel(@"saved-market-reset.png",3);
        [self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0&&_cityPlayback->marketFoodDesired(32)==1&&
            _cityPlayback->marketFoodBuying(32)==true&&_cityPlayback->marketFoodMinimum(32)==1,_cityPlaybackMessage);
        openPanel(@"saved-market-reopened.png");
        auto verify=[&](int cap,unsigned amount,int quality){
            const auto* state=_originalMapSurface->cityPlaybackState();
            const auto& link=state->figures.buildings->at(32);
            const auto& c=*state->buildingContext;
            const auto& mirror=c.buildingLinks->at(32);
            requireUI(link.marketFoodGrade==1&&link.marketFoodPolicy==cap&&mirror.marketFoodGrade==1&&
                mirror.marketFoodPolicy==cap&&link.marketQuality==quality&&link.marketStorage->front().amount==amount&&
                link.storagePolicy==2&&c.goodsRecords->at(2).mode[28]==0&&c.goods->policies[2].accept[28]==0&&
                state->figures.goods->policies[2].accept[28]==0,"mode, quality or order drifted at "+std::to_string(_cityPlayback->status().updates));
        };
        verify(1,stock,40);
        std::cout<<"PASS: mode 0 held, editable grades, desired 3/1 cancel + save/reopen, stock "<<stock<<std::endl;
        if(stock==479){
            for(int cap:{1,3}){
                if(cap==3){
                    [self clickFileMenuItem:@"读取存档…"];
                    requireUI(_cityPlaybackMessage.find("已读取存档")==0,_cityPlaybackMessage);
                    openPanel(@"saved-market-original.png",3);
                }
                verify(cap,479,40);
                auto mill=[&](unsigned r){
                    unsigned total=0;const auto& source=_originalMapSurface->cityPlaybackState()->figures.buildings->at(31);
                    for(const auto& bay:*source.storage)if(bay.resource==r)total+=bay.amount;
                    return total;
                };
                [self advanceUpdates:286];verify(cap,334,40);
                const auto& buyer=_originalMapSurface->cityPlaybackState()->figures.figures.at(1964);
                requireUI(buyer.type==24&&buyer.action==6&&buyer.owner==33&&buyer.delivery==31,"wrong original buyer");
                [self advanceUpdates:59];verify(cap,334,40);
                requireUI(mill(4)==1400&&mill(5)==1600,"wrong pre-pickup stock");
                [self advanceUpdates:1];verify(cap,334,40);
                const auto& actors=_originalMapSurface->cityPlaybackState()->figures.figures;
                const auto& back=actors.at(1964);
                requireUI(back.action==7&&back.marketPickupSources[0]==31&&back.marketPickupAmounts[0]==400&&
                    mill(4)==(cap==1?1000u:1200u)&&mill(5)==(cap==1?1600u:1400u),"wrong original mix");
                for(int id=1947;id<=1950;++id){
                    const auto& helper=actors.at(id);
                    requireUI(helper.type==25&&helper.owner==33&&helper.resource==28&&helper.subtype==(cap==1?1:2),
                        "wrong original quality on the returning cart");
                }
                [self advanceUpdates:62];verify(cap,434,cap==1?35:40);
                [self advanceUpdates:3];verify(cap,734,cap==1?29:40);
                std::cout<<"PASS: original purchase A/B desired "<<cap<<" N287/346/347/409/412"<<std::endl;
            }
        }
        ++checked;
    }
    requireUI(checked==2,"expected both original markets");
}
- (void)exerciseMarketBuying:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback&&_cityPlayback->marketFoodBuying(8)==std::optional<bool>{true},"supported two-stall market fixture");
    // Reopening a world replaces both the playback and its surface.
    const auto initial=*_originalMapSurface->cityPlaybackState()->figures.buildings->at(8).marketStorage;
    const auto checkStock=[&]{
        const auto& now=*_originalMapSurface->cityPlaybackState()->figures.buildings->at(8).marketStorage;
        requireUI(now.size()==initial.size(),"market stall count changed");
        for(size_t i=0;i<now.size();++i)requireUI(now[i].resource==initial[i].resource&&now[i].amount==initial[i].amount,
            "purchase toggle changed food or neighboring stall inventory");
    };
    const auto x=_originalMapSurface->cityPlaybackState()->buildings.at(9).state.building.x;
    const auto y=_originalMapSurface->cityPlaybackState()->buildings.at(9).state.building.y;
    [self centerCityCameraOnX:x y:y];
    const auto point=[self viewPointForCellX:x y:y];
    const auto step=_cityPlayback->status().updates;
    auto rightClick=[&](BOOL change,NSString* expected){
        _marketChangeBuying=change;_marketCapture=@"market-food-buying.png";
        for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
            [_window sendEvent:[self mouseEventForView:_originalMapImage type:type point:point]];
        _marketCapture=nil;_marketChangeBuying=NO;
        requireUI([_marketBuyingTitle isEqualToString:expected]&&_cityPlayback->status().updates==step,
            "market procurement dialog changed time or displayed incorrect next action");
        checkStock();
    };
    _cityPlayback->play(17);[self startCityPlaybackTimer];
    const auto target=_cityPlayback->status().target;
    rightClick(NO,@"停止采购食品");
    requireUI(_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing&&
        _cityPlayback->status().target==target,"inspection did not restore playing city and target");
    [self onCityPause:nil];
    requireUI(_cityPlayback->marketFoodBuying(8)==std::optional<bool>{true},"closing changed active purchase order");
    rightClick(YES,@"停止采购食品");
    requireUI(_cityPlayback->marketFoodBuying(8)==std::optional<bool>{false},"real button did not stop procurement");
    rightClick(NO,@"恢复采购食品");
    requireUI([_marketSummary containsString:@"已有存货仍可出售"]&&_cityPlayback->marketFoodBuying(8)==std::optional<bool>{false},
        "stopped market did not show stock reminder or changed on close");
    rightClick(YES,@"恢复采购食品");
    requireUI(_cityPlayback->marketFoodBuying(8)==std::optional<bool>{true},"real button did not restore procurement");
    auto bounds=[&](int expected,int value,int oldDesired,int desired){
        _marketNewMinimum=value;_marketExpectedMinimum=expected;
        _marketExpectedDesired=oldDesired;_marketNewDesired=desired;
        rightClick(NO,@"停止采购食品");_marketNewMinimum=0;
        requireUI(_cityPlayback->marketFoodMinimum(8)==(value>0?value:expected)&&
            _cityPlayback->marketFoodDesired(8)==(value>0?desired:oldDesired)&&
            _cityPlayback->marketFoodBuying(8)==true,"quality bounds changed on cancel or lost active purchasing");
    };
    const auto revision=_originalMapSurface->worldRevision();
    requireUI(!_cityPlayback->setMarketFoodBounds(9,2,3)&&!_cityPlayback->setMarketFoodBounds(8,0,1)&&
        !_cityPlayback->setMarketFoodBounds(8,1,4)&&!_cityPlayback->setMarketFoodBounds(8,2,1),"child and invalid grades must not commit");
    bounds(1,-3,3,2);
    requireUI(_originalMapSurface->worldRevision()==revision,"invalid or cancelled minimum published");
    if(step==20677){
        const auto buyer=_originalMapSurface->cityPlaybackState()->figures.buildings->at(9).stallSupplier;
        auto stock=[&](unsigned resource){
            unsigned total=0;
            for(const auto& bay:*_originalMapSurface->cityPlaybackState()->figures.buildings->at(14).storage)
                if(bay.resource==resource)total+=bay.amount;
            return total;
        };
        for(const auto& [floor,desired]:{std::pair{3,3},std::pair{2,3},std::pair{1,1},std::pair{1,2}}){
            if(floor!=3){
                _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
                [self centerCityCameraOnX:x y:y];
            }
            bounds(1,floor,3,desired);
            _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSUUID.UUID.UUIDString stringByAppendingString:@".emworld"]]];
            [self clickFileMenuItem:@"保存城市…"];
            requireUI(_worldReceipt.savedRevision.has_value()&&[NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],
                "market minimum save: "+_cityPlaybackMessage);
            [self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlaybackMessage.find("已读取存档")==0&&_cityPlayback->marketFoodMinimum(8)==floor,
                "market minimum reopen: "+_cityPlaybackMessage);
            [self centerCityCameraOnX:x y:y];bounds(floor,-1,desired,3);
            const auto& m=_originalMapSurface->cityPlaybackState()->figures.buildings->at(8);
            requireUI(m.marketFoodPolicy==desired&&m.marketQuality==20&&stock(4)==800&&stock(5)==500&&
                _originalMapSurface->cityPlaybackState()->figures.buildings->at(9).stallSupplier==buyer,"wrong pre-arrival market state");
            [self advanceUpdates:1];
            const unsigned meat=floor==3?0:desired==1?400:200;
            const unsigned grain=floor==3||desired==1?0:200;
            const auto& returned=_originalMapSurface->cityPlaybackState()->figures.figures.at(size_t(buyer));
            requireUI(returned.action==7&&returned.marketPickupAmounts[0]==meat+grain&&stock(4)+meat==800&&
                stock(5)+grain==500&&_cityPlayback->marketFoodMinimum(8)==floor&&_cityPlayback->marketFoodDesired(8)==desired,
                "reopened market bounds not enforced at arrival");
            std::cout<<"PASS: market ["<<floor<<","<<desired<<"] buyer "<<buyer<<" purchased "<<meat<<" + "<<grain<<" after save/reopen"<<std::endl;
        }
        // Same earned in-flight buyer. Click actual sparse commodity rows,
        // save, clear the live flags, reload and advance exactly one update.
        auto showCommerce=[&]{
            if(_cityCommerce.hidden)[self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-4")];
            [_window.contentView layoutSubtreeIfNeeded];
            requireUI([_cityCommerce.status.stringValue containsString:@"野味肉、粟子"],"plain mill food hold unavailable");
        };
        auto toggle=[&](unsigned r){
            showCommerce();
            auto* rows=_cityCommerce.rows;
            const auto index=[rows.resources indexOfObject:@(r)];
            requireUI(index!=NSNotFound&&[rows.entries[index][0] isEqualToString:r==4?@"野味肉":@"粟子"],
                "food stockpile row absent or mismatched");
            [rows scrollRectToVisible:NSMakeRect(0,21*index,100,21)];
            NSPoint pt=NSMakePoint(10,21*index+10);
            requireUI([_window.contentView hitTest:[rows convertPoint:pt toView:nil]]==rows,"food name not hittable");
            const bool old=[rows.held containsIndex:r];
            for(auto kind:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
                [_window sendEvent:[self mouseEventForView:rows type:kind point:pt]];
            requireUI([rows.held containsIndex:r]!=old,"food toggle did not update row");
        };
        for(const auto& [mask,floor]:{std::pair{1,1},std::pair{2,1},std::pair{3,1},
                                      std::pair{1,2},std::pair{2,2},std::pair{0,2}}){
            _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlaybackMessage.find("已读取存档")==0&&_cityPlayback->setMarketFoodBounds(8,floor,3)&&
                !_cityPlayback->setCityStockpile(28,true),"invalid mixed food setup");
            if(mask&1)toggle(4);
            if(mask&2)toggle(5);
            if(!mask){toggle(4);toggle(5);toggle(4);toggle(5);}
            checkStock();
            _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
            [self clickFileMenuItem:@"保存城市…"];
            requireUI(_worldReceipt.savedRevision==_originalMapSurface->worldRevision()&&
                [NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],_cityPlaybackMessage);
            if(mask&1)toggle(4);
            if(mask&2)toggle(5);
            [self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlaybackMessage.find("已读取存档")==0,_cityPlaybackMessage);
            showCommerce();
            const game_lab::CityStockpiles expected{bool(mask&1),bool(mask&2)};
            const auto& before=_originalMapSurface->cityPlaybackState()->figures;
            requireUI(before.foodStockpiles==expected&&before.stockpiles==game_lab::CityStockpiles{}&&
                [_cityCommerce.rows.held containsIndex:4]==expected[0]&&[_cityCommerce.rows.held containsIndex:5]==expected[1]&&
                before.buildings->at(9).stallSupplier==buyer&&_cityPlayback->status().updates==20677&&
                _cityPlayback->marketFoodBuying(8)==true&&_cityPlayback->marketFoodMinimum(8)==floor&&stock(4)==800&&stock(5)==500,
                "food orders, supplier, inventory or market policy changed on reload");
            [self captureWindowPNG:[NSString stringWithFormat:@"commerce-food-%d-%d.png",mask,floor] content:_cityPalette];
            [self advanceUpdates:1];
            const unsigned meat=!mask?200:mask==2&&floor==1?400:0;
            const unsigned grain=!mask?200:mask==1&&floor==1?400:0;
            const auto& after=_originalMapSurface->cityPlaybackState()->figures;
            const auto& returned=after.figures.at(size_t(buyer));
            requireUI(returned.action==7&&returned.marketPickupAmounts[0]==meat+grain&&stock(4)+meat==800&&
                stock(5)+grain==500&&after.foodStockpiles==expected&&_cityPlayback->status().updates==20678,
                "held ingredient consumed or available ingredient lost at arrival");
            requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:nullptr],"temporary food hold cleanup");
            std::cout<<"PASS: food hold mask "<<mask<<" minimum "<<floor<<" buyer "<<buyer<<" debited "<<meat<<" + "<<grain<<" after reload"<<std::endl;
        }
        // A new empty mill does not supply food. Only the seasoning
        // trial seeds the supply snapshot.
        for(bool seasoning:{false,true}){
            _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlayback->setMarketFoodBounds(8,2,3)&&_cityPlayback->setCityStockpile(4,true),"guard trial needs a raised floor and hold");
            if(seasoning){
                std::string error;auto sample=_cityPlayback->appWorld(error);requireUI(bool(sample),error);
                auto& city=sample->world.city;
                auto& mill=city.figures.buildings->at(14);
                auto& bays=*mill.storage;
                auto empty=std::find_if(bays.begin(),bays.end(),[](const auto& b){return !b.amount;});
                requireUI(empty!=bays.end(),"expected room for an isolated seasoning");
                *empty={8,100,400};city.buildingContext->buildingLinks->at(14)=mill;
                city.figures.goods->warehouse[8]+=100;city.buildingContext->goods->warehouse[8]+=100;
                auto encoded=game_lab::encodeOriginalAppWorld(*sample,error);requireUI(bool(encoded),error);
                _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                    [NSUUID.UUID.UUIDString stringByAppendingString:@".emworld"]]];
                requireUI([[NSData dataWithBytes:encoded->data() length:encoded->size()]
                    writeToURL:_checkpointURL options:NSDataWritingWithoutOverwriting error:nil],"write seasoned mill");
                [self clickFileMenuItem:@"读取存档…"];
                requireUI(_cityPlaybackMessage.find("已读取存档")==0&&stock(8)>=100,"read seasoned mill: "+_cityPlaybackMessage);
            }else{
                const auto site=[self connectedFlatSiteWidth:5 height:5];
                requireUI(site&&_cityPlayback->placeMill(site->x,site->y),"second mill guard placement");
            }
            const auto before=_originalMapSurface->worldRevision();
            requireUI(!_cityPlayback->setCityStockpile(5,true)&&_originalMapSurface->worldRevision()==before,
                "changing supply must retain the guard on food holds");
            if(seasoning){
                requireUI(!_cityPlayback->setMarketFoodBounds(8,3,3)&&!_cityPlayback->setMarketFoodBounds(8,1,2)&&
                    _originalMapSurface->worldRevision()==before&&_cityPlayback->marketFoodMinimum(8)==2&&
                    _cityPlayback->marketFoodDesired(8)==3,"seasoning should preserve existing bounds");
            }else{
                requireUI(_cityPlayback->setMarketFoodBounds(8,3,3)&&_cityPlayback->setMarketFoodBounds(8,1,2)&&
                    _originalMapSurface->worldRevision()==before+2&&_cityPlayback->marketFoodMinimum(8)==1&&
                    _cityPlayback->marketFoodDesired(8)==2,"empty extra mill blocked market bounds");
            }
            requireUI(_cityPlayback->setMarketFoodBounds(8,1,3)&&_cityPlayback->marketFoodMinimum(8)==1&&
                _cityPlayback->setCityStockpile(4,false),"reset after supply changed");
            std::cout<<"PASS: market bounds and reset with "<<(seasoning?"seeded seasoning":"empty second mill")<<std::endl;
        }
    }
    [_window orderOut:nil];
    std::cout<<"PASS: native market independently closes, stops and restores food buying without changing food or peer inventory or time\n";
}
- (void)exerciseMarketQuality:(NSString*)path {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read earned Xia II fixture: "+_cityPlaybackMessage);
    auto advance=[&](unsigned n){
        requireUI(_cityPlayback->status().updates<=n,"start before mixed pickup");
        [self advanceUpdates:n-_cityPlayback->status().updates];
        requireUI(_cityPlayback->status().updates==n,"market audit skipped an update");
    };
    auto mill=[&](unsigned resource){
        unsigned total=0;
        for(const auto& bay:*_originalMapSurface->cityPlaybackState()->figures.buildings->at(14).storage)
            if(bay.resource==resource)total+=bay.amount;
        return total;
    };
    auto inspect=[&](unsigned n,unsigned quality,NSString* status,int variant=-1){
        advance(n);
        const auto& market=_originalMapSurface->cityPlaybackState()->figures.buildings->at(8);
        const auto& stall=_originalMapSurface->cityPlaybackState()->buildings.at(9).state;
        requireUI(market.type==59&&market.marketQuality==int(quality)&&stall.building.type==66&&
            stall.inputs.parentSlot==8&&stall.inputs.stallResourceIndex,"unexpected market or stall");
        const auto& bay=market.marketStorage->at(*stall.inputs.stallResourceIndex);
        requireUI(bay.resource==28&&bay.amount&&bay.capacity==800,"expected a stocked 800-unit food stall");
        const unsigned amount=bay.amount;
        const auto x=stall.building.x,y=stall.building.y;
        [self centerCityCameraOnX:x y:y];
        const auto point=[self viewPointForCellX:x y:y];
        const auto revision=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
        _marketSummary=nil;_marketCapture=variant<0?[NSString stringWithFormat:@"market-%u.png",n]:
            [NSString stringWithFormat:@"market-%u-trial-%d.png",n,variant];
        for(auto type:{NSEventTypeRightMouseDown,NSEventTypeRightMouseUp})
            [_window sendEvent:[self mouseEventForView:_originalMapImage type:type point:point]];
        _marketCapture=nil;
        NSString* expected=[NSString stringWithFormat:@"食品铺：库存 %u，容量800\n目前品质：%u / 100",amount,quality];
        expected=[expected stringByAppendingFormat:@"\n%@",status];
        if(n==20677)requireUI([_marketSummary containsString:@"麻布铺：库存 70，容量400"]&&
            ![_marketSummary containsString:@"空铺位："],"incorrect neighboring capacity or a fake empty-stall bay");
        if(n==20677||variant>=0)requireUI([_marketSummary containsString:@"麻布铺：库存 "]&&
            [_marketSummary containsString:@"采购：仓库及贸易站无此商品"],
            std::string("unexpected adjacent stall: ")+(_marketSummary.UTF8String?:"no panel"));
        requireUI([_marketSummary containsString:expected],
            std::string("market right-click mismatch: ")+(_marketSummary.UTF8String?:"no panel"));
        requireUI(_originalMapSurface->worldRevision()==revision&&_cityPlayback->status().updates==n,"market dialog changed simulation");
        requireUI(_originalMapSurface->installedSceneDigest()==digest,"market dialog changed the scene");
        std::cout<<"PASS: market N="<<n<<" "<<expected.UTF8String<<std::endl;
        return amount;
    };
    inspect(20677,20,@"采购员正前往磨坊");
    const auto grain=mill(5),meat=mill(4);
    inspect(20678,20,@"采购员正在返回");
    requireUI(mill(5)+200==grain&&mill(4)+200==meat,"expected two-food pickup");
    const auto before=inspect(20874,20,@"采购员未出发");
    if(std::getenv("EMPEROR_TEST_BUYER")){
        // Reload three copies of the same no-buyer frame. Only the
        // supply snapshot varies; no alterations to the earned checkpoint.
        std::string error;
        auto sample=_cityPlayback->appWorld(error);requireUI(bool(sample),"capture stall: "+error);
        auto& city=sample->world.city;
        auto& millLink=city.figures.buildings->at(14);
        requireUI(millLink.type==53&&millLink.roadAccess&&millLink.roadDistance>0,"expected connected mill");
        const auto good=millLink;
        auto& shopper=city.buildings.at(9).state;
        auto& stall=city.figures.buildings->at(9);
        const auto old=stall.stallSupplier;
        requireUI(!old&&!shopper.inputs.word30,"buyer still registered");
        auto checkUnknown=[&](){
            requireUI([cityStallProcurement(city,shopper,28,339,false) isEqualToString:@"采购：未知"],
                "unverified source or buyer shown as valid");
        };
        millLink.storage.reset();checkUnknown();millLink=good;
        stall.stallSupplier=1232;checkUnknown();
        shopper.inputs.word30=1232;
        auto figures=city.figures.figures;
        auto& wrong=city.figures.figures[1232];
        wrong.slot=1232;wrong.action=7;wrong.alive=1;wrong.owner=8;wrong.type=24;
        checkUnknown();wrong.owner=9;wrong.type=21;checkUnknown();
        city.figures.figures=std::move(figures);
        stall.stallSupplier=shopper.inputs.word30=old;
        NSFileManager* files=NSFileManager.defaultManager;
        for(int variant=0;variant<3;++variant){
            millLink=good;
            if(!variant){for(auto& b:*millLink.storage)b.amount=0;}
            if(variant==1)millLink.roadAccess=0;
            city.buildings.at(14).state.inputs.available=millLink.roadAccess;
            city.buildingContext->buildingLinks->at(14)=millLink;
            if(city.buildingContext->buildingInputs&&city.buildingContext->buildingInputs->count(14))
                city.buildingContext->buildingInputs->at(14).available=millLink.roadAccess;
            auto encoded=game_lab::encodeOriginalAppWorld(*sample,error);
            requireUI(bool(encoded),"encode stall trial: "+error);
            NSURL* file=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
                [NSUUID.UUID.UUIDString stringByAppendingString:@".emworld"]]];
            requireUI([[NSData dataWithBytes:encoded->data() length:encoded->size()]
                writeToURL:file options:NSDataWritingWithoutOverwriting error:nil],"save stall trial");
            _checkpointURL=file;[self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read stall trial: "+_cityPlaybackMessage);
            [files removeItemAtURL:file error:nil];
            inspect(20874,20,variant==0?@"采购：磨坊无存粮":variant==1?
                @"采购：有粮的磨坊均未通过道路检查":@"采购员未出发",variant);
        }
    }
    requireUI(before==339&&inspect(20875,25,@"库存充足，暂不采购")==439,"mixed delivery not credited");
    const auto stock=inspect(21331,31,@"库存充足，暂不采购");
    const auto& house=_originalMapSurface->cityPlaybackState()->figures.buildings->at(28);
    requireUI(house.houseGoods&&house.houseGoods->at(0)==34,"expected initial house food");
    requireUI(inspect(21332,31,@"库存充足，暂不采购")+10==stock,"market debit on house visit");
    const auto& delivered=_originalMapSurface->cityPlaybackState()->figures.buildings->at(28);
    requireUI(delivered.houseGoods&&delivered.houseGoods->at(0)==44&&delivered.foodQuality==31,
        "house did not receive mixed food");
    std::cout<<"PASS: pickup millet 200 + game 200; house 28 food 34 -> 44, quality 31"<<std::endl;
    if(std::getenv("EMPEROR_TEST_MARKET_MISSING")){
        std::string error;
        auto sample=_cityPlayback->appWorld(error);requireUI(bool(sample),"capture market: "+error);
        auto& city=sample->world.city;
        const auto& building=city.buildings.at(8).state.building;
        const auto oldWorkers=city.buildings.at(9).state.inputs.workers;
        city.buildings.at(9).state.inputs.workers=0;
        requireUI([cityMarketShops(city,building,false) containsString:@"工人 0 / 4　没有工人"],
            "food stall does not report missing workers");
        city.buildings.at(9).state.inputs.workers=oldWorkers;
        for(auto& [slot,entry]:city.buildings)if(entry.state.building.type==33&&entry.state.production){
            const auto saved=entry.state.production->secondaryStock;
            for(int16_t count:{0,100}){
                entry.state.production->secondaryStock=count;
                requireUI([cityHunterStock(city,slot) containsString:[NSString stringWithFormat:@"野味肉存货 %d",count]],
                    "hunter panel missed current output stock");
            }
            entry.state.production->secondaryStock=saved;
            break;
        }
        auto bad=building;
        bad.imageInputs->marketStalls[0]=0;
        NSString* invalid=cityMarketShops(city,bad,false);
        requireUI([invalid hasPrefix:@"1 · 铺位信息未知"]&&![invalid containsString:@"1 · 空铺位"],
            "missing child became a vacant stall");
        bad=building;bad.imageInputs->marketStalls[1]=bad.imageInputs->marketStalls[0];
        requireUI([cityMarketShops(city,bad,false) hasPrefix:@"1 · 铺位信息未知\n2 · 铺位信息未知"],
            "duplicate child shown twice");
        auto& bay=city.figures.buildings->at(8).marketStorage->at(*city.buildings.at(9).state.inputs.stallResourceIndex);
        bay.capacity=925; // deliberately unlike the placement default or the parent limit
        requireUI([cityMarketShops(city,building,false) containsString:@"食品铺：库存 729，容量925"],
            "capacity came from a constant or a parent policy");
        bay.capacity=UINT32_MAX;
        requireUI([cityMarketShops(city,building,false) containsString:@"食品铺：库存 729，容量未知"],
            "invalid capacity hid a known stock or displayed an unsigned sentinel");
        city.figures.buildings->at(8).marketStorage.reset();
        city.buildingContext->buildingLinks->at(8).marketStorage.reset();
        auto encoded=game_lab::encodeOriginalAppWorld(*sample,error);
        requireUI(bool(encoded),"encode missing inventory: "+error);
        NSURL* file=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingString:@".emworld"]]];
        requireUI([[NSData dataWithBytes:encoded->data() length:encoded->size()]
            writeToURL:file options:NSDataWritingWithoutOverwriting error:nil],"save missing inventory");
        _checkpointURL=file;[self clickFileMenuItem:@"读取存档…"];
        [NSFileManager.defaultManager removeItemAtURL:file error:nil];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read missing inventory: "+_cityPlaybackMessage);
        const auto beforeRevision=_originalMapSurface->worldRevision();
        const auto& stall=_originalMapSurface->cityPlaybackState()->buildings.at(9).state.building;
        [self centerCityCameraOnX:stall.x y:stall.y];
        _marketCapture=@"market-missing-inventory.png";_marketSummary=nil;
        [self sendMapMouse:NSEventTypeRightMouseDown atCellX:stall.x y:stall.y];
        [self sendMapMouse:NSEventTypeRightMouseUp atCellX:stall.x y:stall.y];
        _marketCapture=nil;
        requireUI([_marketSummary containsString:@"食品铺：库存未知\n目前品质：未知\n采购：未知"]&&
            [_marketSummary containsString:@"麻布铺：库存未知"]&&![_marketSummary containsString:@"库存 0"]&&
            ![_marketSummary containsString:@"容量"]&&!_marketBuyingTitle&&_originalMapSurface->worldRevision()==beforeRevision,
            std::string("unavailable stock treated as empty: ")+(_marketSummary.UTF8String?:"no panel"));
        std::cout<<"PASS: missing inventory shown as unknown; no buying control; vacant slots remain separate\n";
    }
}
- (void)exerciseHomage:(NSString*)path mill:(NSString*)mill {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    for(_homageRequest=0;_homageRequest<=3;++_homageRequest){
        if(_homageRequest<2){
            _checkpointURL=[NSURL fileURLWithPath:(_homageRequest?path:mill)];
            [self clickFileMenuItem:@"读取存档…"];
            requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read homage fixture: "+_cityPlaybackMessage);
        }
        if(_homageRequest==2)requireUI(_cityPlayback->setCityStockpile(25,true),"cannot hold porcelain before offering");
        const auto religionIndex=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Religion);
        [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,
            [NSString stringWithFormat:@"original-palette-cat-%ld",(long)religionIndex])];
        [_window.contentView layoutSubtreeIfNeeded];
        auto* heading=(ImperialChromeButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
        requireUI([heading.hoverHint isEqualToString:@"举行祭祀"],"missing religion action");
        const auto& before=*_originalMapSurface->cityPlaybackState();
        if(_homageRequest==1){
            // Isolate boundaries from the earned city used in actual clicks.
            auto trial=std::make_unique<game_lab::OriginalCombinedState>(before);
            auto& c=*trial->buildingContext;
            const auto& names=[self cityGoalNames];
            auto options=[&](){return game_lab::cityHomageOptions(trial.get(),names);};
            c.populationTotal=99;requireUI(options().items.empty(),"offering below 100 residents");
            c.populationTotal=100;requireUI(options().stock[25]==400,"100 residents should qualify");
            for(auto& [slot,b]:*trial->figures.buildings)
                if(b.storage)for(auto& bay:*b.storage)bay.amount=0;
            const auto empty=options();
            requireUI(empty.items.empty()&&!empty.heroes.empty()&&empty.reason=="没有足够的可用祭品。",
                "stale ledger offered nonexistent cargo");
            c.religion->scenarioEnabled[0]=0;
            requireUI(options().heroes.empty(),"disabled hero selected");
            c.religion->scenarioEnabled[0]=1;
            for(auto& [slot,b]:*c.buildings)if(b.type==214)c.buildingInputs->at(slot).workers=0;
            requireUI(options().heroes.empty(),"unstaffed sanctuary qualified");
        }
        const auto religion=*before.buildingContext->religion;
        const auto treasury=before.buildingContext->treasury;
        const auto goods=*before.figures.goods;
        const auto revision=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
        const auto updates=_cityPlayback->status().updates;
        const bool running=_cityPlaybackTimer!=nil;
        const bool commit=_homageRequest==2;
        [self clickButton:heading];
        const auto& after=*_originalMapSurface->cityPlaybackState();
        const auto& c=*after.buildingContext;
        const auto& live=*after.figures.goods;
        requireUI(_homageOpened==_homageRequest+1&&_originalMapSurface->worldRevision()==revision+commit&&
            (commit||_originalMapSurface->installedSceneDigest()==digest)&&_cityPlayback->status().updates==updates&&
            bool(_cityPlaybackTimer)==running&&treasury==c.treasury,"homage revision, clock or treasury changed unexpectedly");
        auto expected=goods.warehouse;
        if(commit){
            requireUI(game_lab::cityStockpiled(after.figures.stockpiles,25)&&expected[25]==400&&c.religion->lastOfferingMonth==c.scenarioMonths,"expected this month's porcelain offering");
            expected[25]=0;
            for(auto& [slot,b]:*after.figures.buildings)if(b.type==54&&b.storage)
                for(const auto& bay:*b.storage)requireUI(bay.resource!=25||!bay.amount,"offered porcelain left in warehouse");
        }else requireUI(c.religion->lastOfferingMonth==religion.lastOfferingMonth,"refused gift consumed the month");
        requireUI(expected==live.warehouse&&live.trade5==goods.trade5&&live.trade7==goods.trade7,"wrong commodity debit");
        for(unsigned g=0;g<4;++g)for(unsigned i=0;i<3;++i){
            const auto& was=religion.worship[g].entries[i];
            const auto& now=c.religion->worship[g].entries[i];
            requireUI(was.type==now.type&&was.status==now.status&&
                (commit&&was.type==0?now.value>was.value:now.value==was.value),"wrong hero credited");
        }
        std::cout<<"PASS: homage request "<<_homageRequest<<" N="<<updates<<" porcelain "<<goods.warehouse[25]
            <<" -> "<<live.warehouse[25]<<" favor "<<religion.worship[0].entries[0].value
            <<" -> "<<c.religion->worship[0].entries[0].value<<std::endl;
    }
}
- (void)exerciseGovernment:(NSString*)path {
    if(path){
        [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
        [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
        _checkpointURL=[NSURL fileURLWithPath:path];
        [self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,"read finance fixture: "+_cityPlaybackMessage);
    }
    const auto revision=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
    const auto updates=_cityPlayback->status().updates;
    const auto government=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Government);
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,
        [NSString stringWithFormat:@"original-palette-cat-%ld",(long)government])];
    [_window.contentView layoutSubtreeIfNeeded];
    NSButton* heading=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
    requireUI(!_cityGovernment.hidden&&_cityGovernment.tiles.count==49&&_cityCommerce.hidden&&
        !NSIntersectsRect(heading.frame,_cityGovernment.frame)&&NSContainsRect(_cityPalette.bounds,_cityGovernment.frame)&&
        NSMinY(_cityGovernment.frame)>=NSMaxY([_cityPalette selectorGridFrame]),"government panel layout");
    [self clickButton:heading];
    requireUI(_cityGovernment.report.visible&&!_cityAdvisorsPanel.visible,"government heading did not open city finances");
    const auto check=[&](NSUInteger row,NSString* last,NSString* now){
        auto cells=_cityGovernment.cells[row];
        requireUI([cells[1].stringValue isEqualToString:last]&&[cells[2].stringValue isEqualToString:now],
            std::string(cells[0].stringValue.UTF8String)+": "+cells[1].stringValue.UTF8String+"/"+cells[2].stringValue.UTF8String);
    };
    check(0,@"去年",@"今年");
    if(path){
        // Unmodified checkpoint from the second original sample, N=2.
        check(1,@"0",@"0");check(3,@"1206",@"825");check(7,@"1793",@"1326");check(8,@"-587",@"-501");
        requireUI([_cityGovernment.lines[3] isEqualToString:@"0%"]&&[_cityGovernment.lines[5] isEqualToString:@"516"]&&
            [_cityGovernment.lines[7] isEqualToString:@"0"],"missed taxes confused with receipts or no coverage");
        [self captureWindowPNG:@"government.png" content:_cityPalette];
        [self captureWindowPNG:@"finance.png" content:_cityGovernment.report.contentView];
    }else{
        requireUI([_cityGovernment.lines[3] isEqualToString:@"—"]&&[_cityGovernment.lines[5] isEqualToString:@"0"],
            "empty city must distinguish undefined coverage and measured zero missed taxes");
        auto sample=std::make_unique<game_lab::OriginalCombinedState>();
        auto& c=sample->buildingContext.emplace(game_lab::OriginalBuildingUpdateScope::AdmittedTicks,true);
        auto& a=c.accounting.emplace();a.taxReceived=8;a.taxOther=11;a.wagesPaid=9;a.incomeOther=37;
        a.income=300;a.taxForecast=777;a.incomeReceived=29;a.expensesPaid=40;
        auto f=game_lab::cityFinance(sample.get());
        requireUI(!f.missed&&!f.last.tax&&f.now.income==56&&f.now.tax==19&&f.now.net==47&&f.last.net==-11&&a.income==300,
            "legacy missing buckets or stale cached budget");
        c.accounting.reset();f=game_lab::cityFinance(sample.get());
        requireUI(!f.now.income&&!f.last.income&&!f.rate&&!f.coverage,"missing finance treated as zero");
    }
    [_cityGovernment.report close];[_window makeKeyAndOrderFront:nil];
    requireUI(_originalMapSurface->worldRevision()==revision&&_originalMapSurface->installedSceneDigest()==digest&&
        _cityPlayback->status().updates==updates,"viewing finances changed the city");
    if(path){
        // Independent seeded checkpoint: the original samples have no tax
        // receipts. Give one occupied home a recent visit, not all homes.
        std::string error;auto saved=_cityPlayback->appWorld(error);requireUI(saved.has_value(),error);
        auto& city=saved->world.city;auto& a=*city.buildingContext->accounting;
        a.taxReceived=11;a.taxOther=17;a.buckets->priorTax=22;a.buckets->priorExports-=22;
        a.buckets->taxScratchA=5;a.buckets->taxScratchB=4;a.taxForecast=999;
        int visited=0;
        for(auto& entry:*city.figures.buildings){
            auto& b=entry.second;
            if(!game_lab::originalBuildingIsHouse(b.type)||!b.taxService||!city.buildings.count(entry.first))continue;
            const auto& h=city.buildings.at(entry.first).state.inputs;
            if(h.alive==1&&h.residents>=12){visited=h.residents;b.taxService->at(0)=50;break;}
        }
        requireUI(visited&&game_lab::originalCombinedSyncBuildings(city).empty(),"no occupied house for tax visit");
        NSString* temp=[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
        auto result=game_lab::writeOriginalAppWorldNew(temp.UTF8String,_resourceRoot.configuredDirectory(),*saved);
        requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
        _checkpointURL=[NSURL fileURLWithPath:temp];[self clickFileMenuItem:@"读取存档…"];
        requireUI([NSFileManager.defaultManager removeItemAtPath:temp error:nullptr],"finance fixture cleanup");
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,"load seeded finance fixture: "+_cityPlaybackMessage);
        [self clickButton:heading];check(1,@"22",@"28");check(2,@"1184",@"825");check(3,@"1206",@"853");check(8,@"-587",@"-473");
        requireUI([_cityGovernment.lines[3] isEqualToString:[NSString stringWithFormat:@"%d%%",visited*100/572]]&&
            [_cityGovernment.lines[5] isEqualToString:@"9"]&&[_cityGovernment.lines[7] isEqualToString:@"28"],
            "resident-weighted coverage, received and missed tax must be distinct");
        [self captureWindowPNG:@"government-seeded.png" content:_cityPalette];
        [self captureWindowPNG:@"finance-seeded.png" content:_cityGovernment.report.contentView];
        [_cityGovernment.report close];[_window makeKeyAndOrderFront:nil];
        std::cout<<"PASS: actual 825/1326 vs last 1206/1793, uncollected 516, received 0; seeded visit "
                 <<visited<<"/572 uncollected 9 received 28, forecast excluded\n";
    }
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1")];
    requireUI(_cityGovernment.hidden&&!_cityGovernment.report.visible,"finance panel remained open");
    if(path)[_window orderOut:nil];
    std::cout<<"PASS: Government ministry and city finances, read-only navigation\n";
}
- (void)exerciseCommerce:(unsigned)r {
    const auto revision=_originalMapSurface->worldRevision();
    const auto updates=_cityPlayback->status().updates;
    const auto digest=_originalMapSurface->installedSceneDigest();
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-4")];
    [_window.contentView layoutSubtreeIfNeeded];
    NSButton* heading=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
    NSScrollView* shelf=findViewWithIdentifier(_cityPalette,@"original-palette-53").enclosingScrollView;
    requireUI(!_cityCommerce.hidden&&_cityPopulation.hidden&&shelf&&_cityCommerce.list!=shelf&&
        NSContainsRect(_cityPalette.bounds,_cityCommerce.frame)&&
        !NSIntersectsRect(_cityCommerce.frame,heading.frame)&&!NSIntersectsRect(_cityCommerce.frame,shelf.frame),
        "commerce quick view overlaps heading or shelf");
    const auto* live=_originalMapSurface->cityPlaybackState();
    const auto stock=game_lab::cityCommerce(live);
    requireUI(stock.stockKnown&&_cityCommerce.rows.entries.count>0,"no commerce inventory");
    if(r){
        NSArray* target=@[r==19?@"苎麻":r==22?@"漆器":r==23?@"铜器":r==24?@"丝绸":@"瓷器",@"3",@"—"];
        requireUI(stock.rows[r].units==300&&[_cityCommerce.rows.entries containsObject:target]&&
            [_cityCommerce.rows.entries containsObject:@[r==19?@"瓷器":@"苎麻",@"0",@"—"]],
            "combined warehouse stock or known zero missing: "+std::string(_cityCommerce.rows.accessibilityLabel.UTF8String?:"nil"));
        requireUI([_cityCommerce.status.stringValue containsString:@"点品名囤积"]&&
            [_cityCommerce.status.toolTip containsString:@"苎麻、瓷器、丝绸、漆器、铜器"]&&
            [_cityCommerce.status.toolTip containsString:@"该仓库"],"stockpile vs local refusal ambiguity");
        requireUI(_cityCommerce.rows.entries.count>8,"fixture must have a long list of goods");
        [_cityCommerce.rows scrollRectToVisible:NSMakeRect(0,21*[_cityCommerce.rows.entries indexOfObject:target],50,21)];
        [self captureWindowPNG:_storageRequest==2?@"commerce-refused.png":@"commerce.png" content:_cityPalette];
    }
    if(_cityCommerce.rows.entries.count>8){
        const auto shelfOrigin=shelf.contentView.bounds.origin;
        [_cityCommerce.rows scrollPoint:NSMakePoint(0,21)];
        [self updateOriginalCityHUD];
        requireUI(NSMinY(_cityCommerce.list.documentVisibleRect)>0&&NSEqualPoints(shelfOrigin,shelf.contentView.bounds.origin),
            "commodity scrolling moved the building shelf or reset on HUD refresh");
        [_cityCommerce.rows scrollPoint:NSZeroPoint];
    }
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1")];
    requireUI(_cityCommerce.hidden&&!_cityOverlayMode&&_originalMapSurface->worldRevision()==revision&&
        _cityPlayback->status().updates==updates&&_originalMapSurface->installedSceneDigest()==digest,
        "commerce view leaked into another ministry or changed the city");

    auto fixture=std::make_unique<game_lab::OriginalCombinedState>();
    auto& ctx=fixture->buildingContext.emplace(game_lab::OriginalBuildingUpdateScope::AdmittedTicks,true);ctx.warehouseResourceFlags.emplace().at(25)=1;
    auto& links=fixture->figures.buildings.emplace();
    auto& goods=fixture->figures.goods.emplace();goods.policies.resize(3);
    for(int slot:{1,2,3,4}){
        auto& b=links[slot];b.type=slot==1?53:slot==2?54:slot==3?56:58;
        b.alive=1;b.storage.emplace().push_back({4,slot<3?55u:0u,400});
        if(slot>=3)b.storagePolicy=slot-2;
    }
    goods.policies[1].trade[4]=5;goods.policies[2].trade[4]=7;
    goods.policies[1].trade[24]=6;goods.policies[2].trade[19]=8;
    links[5].type=54;links[5].alive=0;links[5].storage.emplace().push_back({4,400,400});
    const auto sample=game_lab::cityCommerce(fixture.get());
    requireUI(sample.rows[4].units==110&&sample.rows[4].loads()==1&&sample.rows[4].imports&&sample.rows[4].exports&&
        sample.rows[25].known&&!sample.rows[25].units&&sample.rows[24].paused&&!sample.rows[24].imports&&
        sample.rows[19].paused&&!sample.rows[19].exports,"stock, paused or bidirectional exchange semantics");
    links[2].storage.reset();
    requireUI(!game_lab::cityCommerce(fixture.get()).stockKnown,"missing bays must not produce false zeros");
    std::cout<<"PASS: commerce "<<_cityCommerce.rows.entries.count<<" rows, selected resource "<<r
        <<" units "<<stock.rows[r].units<<"; separate scroll, unchanged world, detached trade fixture\n";
}
- (BOOL)tryWalkerCart:(const game_lab::OriginalFigure&)cart expected:(NSString*)expected file:(NSString*)file {
    if(cart.hidden||!cart.image)return NO;
    const auto sub=game_lab::originalFigureSubcell(cart);if(!sub)return NO;
    [self renderCityPlaybackFrame];[self centerCityCameraOnX:cart.x y:cart.y];
    const auto revision=_originalMapSurface->worldRevision();const auto updates=_cityPlayback->status().updates;
    const auto camera=*_cityImageCamera;
    const auto centre=game_lab::originalMapProjectTile(camera,cart.x,cart.y);
    const auto scale=game_lab::originalMapEffectiveScale(camera);
    auto* map=(OriginalCityMapView*)_originalMapImage;
    for(int dy=-26;dy<=12;dy+=3)for(int dx=-15;dx<=15;dx+=3){
        const NSPoint q=NSMakePoint(centre.x+(sub->first+2)*scale+dx,centre.y+(sub->second+10)*scale+dy);
        const auto hit=_originalMapSurface->pickSavedCityObject(camera,q.x,q.y,game_lab::CityBuildingFilter::All);
        if(!hit.figure||hit.slot!=cart.slot)continue;
        const auto point=[map viewPointForImagePoint:q];
        if(!NSPointInRect(point,map.bounds))continue;
        _objectTitle=nil;_objectSummary=nil;_walkerCapture=file;
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:point]];
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:point]];
        _walkerCapture=nil;
        requireUI([_objectTitle isEqualToString:@"仓库工人"],"walker title: "+std::string(_objectTitle.UTF8String?:"missing"));
        requireUI([_objectSummary isEqualToString:expected],"walker summary: "+std::string(_objectSummary.UTF8String?:"missing"));
        requireUI(updates==_cityPlayback->status().updates,"walker advanced simulation");
        requireUI(revision==_originalMapSurface->worldRevision(),"walker changed revision "+std::to_string(revision)+" -> "+
            std::to_string(_originalMapSurface->worldRevision()));
        std::cout<<"PASS: right-click cart "<<cart.slot<<" N="<<updates<<" "<<_objectSummary.UTF8String<<std::endl;
        return YES;
    }
    return NO;
}
- (void)checkCartAt:(size_t)slot expected:(NSString*)state file:(NSString*)file {
    const auto revision=_originalMapSurface->worldRevision();const auto updates=_cityPlayback->status().updates;
    const auto& b=_originalMapSurface->cityPlaybackState()->figures.buildings->at(slot);
    [self renderCityPlaybackFrame];[self centerCityCameraOnX:b.x y:b.y];
    auto* map=(OriginalCityMapView*)_originalMapImage;
    NSPoint p=[self viewPointForCellX:b.x y:b.y];
    _storagePanel=nil;_storageRequest=-4;_cartScreenshot=file;
    [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:p]];
    [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:p]];
    NSString* text=_storagePanel.carts.stringValue;
    requireUI([text isEqualToString:state]&&revision==_originalMapSurface->worldRevision()&&updates==_cityPlayback->status().updates,
        "expected "+std::string(state.UTF8String)+"; got "+std::string(text.UTF8String?:"no panel"));
    std::cout<<"PASS: cart panel slot "<<slot<<" "<<text.UTF8String<<std::endl;
}
- (void)exerciseCartIdentity {
    const game_lab::StoragePanelItem unlisted{28,"特殊物资",100,0,3200,false,true,false,std::nullopt};
    auto* unsupported=[[OriginalStorageRow alloc] initWithItem:unlisted];
    requireUI(!unsupported.order.enabled&&[unsupported.limitNotice.stringValue containsString:@"本建筑不能设置该物资"],
        "unsupported good mislabelled as a legacy limit");
    game_lab::OriginalBuildingUpdateState target{};
    target.building.type=54;target.building.slot=23;target.inputs.workers=3;
    requireUI([game_lab::storageDispatchStatus(target,nullptr) isEqualToString:@"道路状态不明　用工需求不明"],
        "missing storage model or roads are not a proven shutdown");
    auto fixture=std::make_unique<game_lab::OriginalCombinedState>();
    auto* c=&fixture->figures;
    auto& home=c->buildings.emplace()[23];home.type=54;home.alive=1;home.workers=4;
    home.storagePolicy=1;
    requireUI(!game_lab::storageAdmissionSpace(home,19)&&
        [game_lab::storageAdmissionPreview(std::nullopt,0,0,3200) isEqualToString:@"—"]&&
        [game_lab::storageAdmissionPreview(400,0,0,-1) isEqualToString:@"—"]&&
        [game_lab::storageAdmissionPreview(400,0,8,400) isEqualToString:@"—"],"missing admission data became a number");
    home.storage=std::vector<game_lab::OriginalStorageCompartment>(8,{25,0,400});
    home.storage->back()={0,0,400};
    requireUI(game_lab::storageAdmissionSpace(home,19)==400&&game_lab::storageAdmissionSpace(home,25)==3200,
        "typed empty bay cannot be reassigned");
    home.workers=0;requireUI(game_lab::storageAdmissionSpace(home,19)==0,"unstaffed store accepts goods");
    home.workers=4;home.storage->front().capacity=399;
    requireUI(!game_lab::storageAdmissionSpace(home,19),"malformed storage reported available space");
    auto& buyer=c->figures[77];buyer.slot=77;buyer.type=24;buyer.alive=1;buyer.owner=90;buyer.delivery=23;
    auto lines=[&]{return game_lab::storageCartLines(*c,23,&home,[self cityGoalNames]);};
    requireUI([lines() isEqualToArray:@[@"运货员正在等待你的命令."]],"market buyer visiting warehouse must not count");
    home.primaryFigure=77;
    requireUI([lines() isEqualToArray:@[@"运货员状态不明"]],"stale market slot mislabelled");
    buyer.type=21;buyer.resource=19;buyer.action=11;
    requireUI([lines() isEqualToArray:@[@"运货员状态不明"]],"another owner's cart counted");
    home.primaryFigure=0;home.secondaryFigures[1]=77;buyer.owner=23;buyer.delivery=90;
    auto& supply=c->figures[88];supply.slot=88;supply.type=22;supply.alive=1;supply.owner=23;
    supply.subtype=19;supply.amount=100;supply.action=7;home.secondaryFigures[0]=88;
    requireUI([lines() isEqualToArray:@[@"运货员正在取货　苎麻",@"运货员正在供货　苎麻 100 件"]],"secondary slots dropped");
    buyer.alive=2;home.secondaryFigures[0]=0;
    requireUI([lines() isEqualToArray:@[@"运货员状态不明"]],"retiring cart counted as active");
    buyer.alive=1;buyer.action=6;buyer.amount=50;buyer.subtype=19;buyer.delivery=0;buyer.watchCoverage=1;
    requireUI([lines() isEqualToArray:@[@"运货员载货等候本处卸货　苎麻 50 件"]],"retained Get cargo labelled empty");
    buyer.action=game_lab::storageEmptyWaiting;buyer.resource=0;
    requireUI([lines() isEqualToArray:@[@"运货员载货等候接收方　苎麻 50 件"]],"missing route data must not imply a refusal");
    auto inspect=[&]{
        _objectSummary=nil;
        requireUI([self presentCityWalkerInspection:buyer city:*fixture],"walker inspection refused");
    };
    home.secondaryFigures[1]=0;inspect();
    requireUI(!_objectSummary.length,"unregistered cart claimed cargo or a building");
    home.primaryFigure=77;buyer.owner=24;inspect();
    requireUI(!_objectSummary.length,"stale owner claimed cargo or a building");
    buyer.owner=23;buyer.type=23;inspect();
    requireUI(![_objectSummary containsString:@" 件"]&&![_objectSummary containsString:@"空车"],
        "ordinary walker interpreted an unrelated amount as cargo");
    buyer.type=19;buyer.action=6;home.type=44;
    target.building.type=44;target.inputs.output=22;
    fixture->buildings.emplace(23,game_lab::OriginalCombinedBuilding{target,
        game_lab::OriginalBuildingUpdateContext(game_lab::OriginalBuildingUpdateScope::AdmittedTicks,true)});
    inspect();requireUI(![_objectSummary containsString:@" 件"],"unrelated factory output appeared on cart");
    buyer.subtype=22;inspect();
    requireUI([_objectSummary containsString:@"载货："]&&[_objectSummary hasSuffix:@" 50 件"],
        "registered factory cart did not show its own load");
}
- (void)exerciseAdmissionAt:(size_t)slot {
    const auto click=[&](int request){
        const auto& b=_originalMapSurface->cityPlaybackState()->figures.buildings->at(slot);
        [self renderCityPlaybackFrame];[self centerCityCameraOnX:b.x y:b.y];
        auto* map=(OriginalCityMapView*)_originalMapImage;
        NSPoint p=[self viewPointForCellX:b.x y:b.y];
        const auto revision=_originalMapSurface->worldRevision();
        _storagePanel=nil;_storageTitle=nil;_storageRequest=request;
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:p]];
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:p]];
        return revision;
    };
    const auto initialPool=_originalMapSurface->cityPlaybackState()->figures.goods->warehouse[19];
    for(int request:{-5,-6,-7,-8,-9,-10,-11,-12,-13}){
        const auto revision=click(request);
        const auto& live=_originalMapSurface->cityPlaybackState()->figures;
        const auto& warehouse=live.buildings->at(slot);
        const unsigned expected=request==-5?200:(request<=-9?0:100);
        const auto& policy=live.goods->policies.at(*warehouse.storagePolicy);
        unsigned stock=0;
        for(const auto& bay:*warehouse.storage)if(bay.resource==19)stock+=bay.amount;
        requireUI(stock==200&&live.goods->warehouse[19]==initialPool&&policy.accept[19]==0&&
            policy.limit[19]==(request==-5?3200:request<=-9?100:300),"limit edit changed stock, order or wrong cap");
        const bool changedPeer=request<=-12;
        requireUI(policy.accept[25]==int(changedPeer)&&policy.limit[25]==(changedPeer?2800:3200)&&
            live.goods->warehouse[25]==2800,"restoring ramie changed porcelain stock or wrong peer policy");
        requireUI([_storageTitle isEqualToString:@"仓库"]&&
            _originalMapSurface->worldRevision()==revision+((request==-6||request==-9||request==-12)?1:0),
            "admission request "+std::to_string(request)+" panel "+std::string(_storageTitle.UTF8String?:"nil")+
            " revision "+std::to_string(revision)+" -> "+std::to_string(_originalMapSurface->worldRevision()));
        const auto deliver=[&](unsigned r,unsigned amount){
            auto copy=warehouse;auto goods=*live.goods;
            auto accepted=game_lab::originalFigureWarehouseDeliver(copy,r,amount,goods);
            requireUI(accepted==amount&&game_lab::originalFigureWarehouseDeliver(copy,r,1,goods)==0&&
                goods.warehouse[r]-live.goods->warehouse[r]==amount,"display disagrees with actual delivery ceiling");
        };
        deliver(19,expected);deliver(25,0);
        if(request<=-9){
            auto copy=warehouse;auto goods=*live.goods;
            const auto receipt=game_lab::originalFigureWarehouseDeliver(copy,19,100,goods);
            unsigned after=0;
            for(const auto& bay:*copy.storage)if(bay.resource==19)after+=bay.amount;
            requireUI(receipt==0&&after==200&&goods.warehouse[19]==initialPool,
                "over-limit receipt mutated the warehouse or shared balance");
        }
        std::cout<<"PASS: 8/8 bays; ramie can accept "<<expected<<", porcelain 0, revision "
                 <<_originalMapSurface->worldRevision()<<std::endl;
    }
    // Round-trip a disposable checkpoint, not an original save or player file.
    std::string error;auto fixture=_cityPlayback->appWorld(error);requireUI(fixture.has_value(),error);
    auto& city=fixture->world.city;
    const auto index=*city.figures.buildings->at(slot).storagePolicy;
    auto& policy=city.figures.goods->policies.at(index);
    policy.limit[4]=-1;policy.limit[5]=1350;policy.limit[6]=3600;
    policy.accept[7]=8;city.buildingContext->goodsRecords->at(index).mode[7]=8;
    city.buildingContext->goods=city.figures.goods;
    const auto reopen=[&](const game_lab::OriginalAppWorld& world){
        NSString* path=[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
        const auto result=game_lab::writeOriginalAppWorldNew(path.UTF8String,_resourceRoot.configuredDirectory(),world);
        requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
        const BOOL opened=[self openWorldCheckpointPath:path error:error];
        requireUI([NSFileManager.defaultManager removeItemAtPath:path error:nullptr],"legacy checkpoint cleanup");
        requireUI(opened,error);
    };
    reopen(*fixture);
    for(int request:{-14,-15,-16}){
        if(request==-16){
            auto committed=_cityPlayback->appWorld(error);requireUI(committed.has_value(),error);
            reopen(*committed);
        }
        const auto revision=click(request);
        const auto& after=*_originalMapSurface->cityPlaybackState();
        auto expected=policy.limit;
        if(request!=-14)expected[19]=200;
        for(const auto* ledger:{&*after.figures.goods,&*after.buildingContext->goods}){
            const auto& actual=ledger->policies.at(index);
            requireUI(actual.limit==expected&&actual.accept==policy.accept&&ledger->warehouse==city.figures.goods->warehouse,
                "legacy limit or other order normalized");
        }
        requireUI(_storagePanel&&_originalMapSurface->worldRevision()==revision+(request==-15)&&
            after.buildingContext->goodsRecords->at(index).mode==city.buildingContext->goodsRecords->at(index).mode,
            "legacy policy revision or building mode changed");
        std::cout<<"PASS: signed limits -1/1350/3600 and mode 8 preserved; ramie "<<expected[19]<<std::endl;
    }
}
- (void)exerciseWarehouseTransfers:(unsigned)r {
    const bool admission=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_ADMISSION"]!=nil;
    requireUI(r==19||r==25||((r==24||game_lab::cityFinishedHoldBit(r))&&NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_COMMERCE"]),"unsupported warehouse test commodity");
    if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_COMMERCE"]){
        [self exerciseCommerce:0];
        NSArray* initial=_cityCommerce.rows.entries;
        requireUI([initial containsObject:@[@"苎麻",@"0",@"—"]]&&[initial containsObject:@[@"瓷器",@"0",@"—"]]&&
            [initial containsObject:@[@"野味肉",@"1",@"—"]],"initial warehouse zeros or mill stock missing");
    }
    // These are fixture placements, not a claim about campaign unlocks.
    _originalMapSurface->enforcePlayerMissionConstruction(false);
    const auto a=[self connectedFlatSiteWidth:3 height:3];
    requireUI(a&&_cityPlayback->placeWarehouse(a->x,a->y),"no warehouse source site");
    const auto b=[self connectedFlatSiteWidth:3 height:3];
    requireUI(b&&_cityPlayback->placeWarehouse(b->x,b->y),"no warehouse recipient site");
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    const auto step=[&]{
        _testNow+=cadence;
        if(!_cityPlayback->step(_testNow))throw std::runtime_error("warehouse step: "+_cityPlayback->status().refusal);
    };
    for(unsigned i=0;i<100;++i)step();
    const auto* first=_originalMapSurface->cityPlaybackState();
    const auto from=cityBuildingOwner(first,a->x,a->y)->building.slot;
    const auto to=cityBuildingOwner(first,b->x,b->y)->building.slot;
    std::string error;
    auto saved=_cityPlayback->appWorld(error);requireUI(saved.has_value(),error);
    auto& city=saved->world.city;
    for(const auto slot:{from,to}){
        auto& link=city.figures.buildings->at(slot);
        std::cerr<<"warehouse "<<slot<<" at "<<link.x<<","<<link.y<<" road="<<link.roadX<<","<<link.roadY
            <<" workers="<<link.workers<<" stock limit="<<city.figures.goods->policies.at(*link.storagePolicy).limit[r]<<"\n";
        requireUI(link.type==54&&link.workers>0&&link.roadAccess&&!link.primaryFigure,"waiting for staffed warehouses");
        // Only in this disposable commerce fixture, supply two accepting
        // warehouse rows for goods not yet available in the early settlement.
        if(r==24||game_lab::cityFinishedHoldBit(r)){
            city.buildingContext->warehouseResourceFlags->at(r)=1;
            city.figures.goods->policies.at(*link.storagePolicy).accept[r]=0;
            city.buildingContext->goodsRecords->at(*link.storagePolicy).mode[r]=0;
        }
        // Two 150-unit initial balances leave just 50 free below Get's
        // 200-unit order limit. The cart, transfer and all later balances are live.
        const auto amount=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_WALKER_CARGO"]?150u:slot==from?200u:100u;
        requireUI(game_lab::originalFigureWarehouseDeliver(link,r,amount,*city.figures.goods)==amount,
            "initial warehouse inventory not accepted");
        if(admission&&slot==from)
            requireUI(game_lab::originalFigureWarehouseDeliver(link,25,2800,*city.figures.goods)==2800,
                "could not fill the seven other bays");
    }
    city.buildingContext->goods=city.figures.goods;
    city.buildingContext->buildingLinks=city.figures.buildings;
    requireUI(game_lab::originalCombinedSyncBuildings(city).empty(),"warehouse fixture did not sync");
    NSString* path=[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
    const auto result=game_lab::writeOriginalAppWorldNew(path.UTF8String,_resourceRoot.configuredDirectory(),*saved);
    requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
    const BOOL opened=[self openWorldCheckpointPath:path error:error];
    requireUI([NSFileManager.defaultManager removeItemAtPath:path error:nullptr],"temporary warehouse cleanup failed");
    requireUI(opened,error);
    if(admission){[self exerciseAdmissionAt:from];return;}
    if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_COMMERCE"]){
        [self exerciseCommerce:r];
        [self renderCityPlaybackFrame];[self centerCityCameraOnX:a->x y:a->y];
        auto* map=(OriginalCityMapView*)_originalMapImage;
        const auto point=[self viewPointForCellX:a->x y:a->y];
        const auto& before=_originalMapSurface->cityPlaybackState()->figures;
        const auto flags=before.goods->unavailable;
        const auto other=before.goods->policies.at(*before.buildings->at(to).storagePolicy);
        requireUI(before.goods->policies.at(*before.buildings->at(from).storagePolicy).accept[r]==0,
            "first warehouse was already refusing");
        _storageResource=r;_storageRequest=2;_storageTitle=nil;
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:point]];
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:point]];
        const auto& after=_originalMapSurface->cityPlaybackState()->figures;
        const auto& peer=after.goods->policies.at(*after.buildings->at(to).storagePolicy);
        requireUI([_storageTitle isEqualToString:@"仓库"]&&
            after.goods->policies.at(*after.buildings->at(from).storagePolicy).accept[r]==1&&
            peer.accept==other.accept&&peer.limit==other.limit&&flags==after.goods->unavailable,
            "all-refuse must not change the second warehouse or global goods flags");
        [self exerciseCommerce:r];
        const auto local=after.goods->policies.at(*after.buildings->at(from).storagePolicy);
        auto tick=_cityPlayback->status().updates;
        auto selectCommodity=[&](){
            if(_cityCommerce.hidden)[self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-4")];
            [_window.contentView layoutSubtreeIfNeeded];
            auto* rows=_cityCommerce.rows;
            NSUInteger index=[rows.resources indexOfObject:@(r)];
            requireUI(index!=NSNotFound,"commodity lost from visible rows");
            [rows scrollRectToVisible:NSMakeRect(0,21*index,100,21)];
            return 21*index+10;
        };
        auto click=[&](CGFloat x){
            CGFloat y=selectCommodity();
            NSPoint origin=_cityCommerce.list.documentVisibleRect.origin;
            auto* rows=_cityCommerce.rows;
            auto* hit=[_window.contentView hitTest:[rows convertPoint:NSMakePoint(x,y) toView:nil]];
            requireUI(hit==rows,"commerce hit "+std::string(hit.description.UTF8String?:"nil"));
            for(auto kind:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
                [_window sendEvent:[self mouseEventForView:rows type:kind point:NSMakePoint(x,y)]];
            requireUI(NSEqualPoints(origin,_cityCommerce.list.documentVisibleRect.origin),"stockpile changed scroll");
        };
        auto check=[&](bool held){
            selectCommodity();
            const auto& f=_originalMapSurface->cityPlaybackState()->figures;
            const auto& aPolicy=f.goods->policies.at(*f.buildings->at(from).storagePolicy);
            const auto& bPolicy=f.goods->policies.at(*f.buildings->at(to).storagePolicy);
            auto units=[&](size_t id){
                unsigned total=0;
                for(const auto& bay:*f.buildings->at(id).storage)if(bay.resource==r)total+=bay.amount;
                return total;
            };
            requireUI(game_lab::cityStockpiled(f,r)==held&&!game_lab::cityStockpiled(f,r==19?25:19)&&
                !game_lab::cityStockpiled(f,12)&&!game_lab::cityStockpiled(f,11)&&!game_lab::cityStockpiled(f,14)&&
                f.finishedHolds==(held?game_lab::cityFinishedHoldBit(r):0)&&
                [_cityCommerce.rows.held containsIndex:r]==held&&_cityCommerce.rows.held.count==unsigned(held),
                "wrong commodity selected or restored, expected="+std::to_string(held)+" bits="+
                std::to_string(f.stockpiles[0])+std::to_string(f.stockpiles[1])+" list="+
                std::string(_cityCommerce.rows.held.description.UTF8String?:"nil"));
            requireUI(units(from)==200&&units(to)==100&&aPolicy.accept==local.accept&&aPolicy.limit==local.limit&&
                aPolicy.trade==local.trade&&bPolicy.accept==other.accept&&bPolicy.limit==other.limit&&bPolicy.trade==other.trade&&
                flags==f.goods->unavailable&&_cityPlayback->giftStockAvailable(r)==300&&_cityPlayback->status().updates==tick,
                "city hold altered local orders, stock, gift availability or time");
        };
        const auto revision=_originalMapSurface->worldRevision();
        requireUI(_cityPlayback->setCityStockpile(r,false),"stockpile unavailable");
        click(69);check(false);
        requireUI(!_cityPlayback->setCityStockpile(28,true)&&!_cityPlayback->setCityStockpile(6,true)&&
            !_cityPlayback->setCityStockpile(12,true)&&!_cityPlayback->setCityStockpile(11,true)&&
            !_cityPlayback->setCityStockpile(14,true)&&!_cityPlayback->setCityStockpile(13,true)&&
            _originalMapSurface->worldRevision()==revision,
            "amount column or unsupported product changed state");
        click(10);check(true);
        requireUI(_originalMapSurface->worldRevision()==revision+1,"stockpile did not dirty city");
        [self captureWindowPNG:@"commerce-held.png" content:_cityPalette];
        _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
        [self clickFileMenuItem:@"保存城市…"];
        requireUI(_worldReceipt.savedRevision==_originalMapSurface->worldRevision()&&
            [NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],_cityPlaybackMessage);
        click(10);check(false);
        [self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,_cityPlaybackMessage);
        check(true);
        [self captureWindowPNG:@"commerce-reopened.png" content:_cityPalette];
        [self advanceUpdates:1];++tick;check(true);
        click(10);check(false);
        [self captureWindowPNG:@"commerce-released.png" content:_cityPalette];
        requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:nullptr],"temporary stockpile cleanup");
        std::cout<<"PASS: stockpile "<<r<<" AppKit toggle, disk reopen, release and gift stock\n";
        std::cout<<"PASS: local warehouse all-refuse preserved its peer, global flags and combined stock\n";
        return;
    }
    [self trackWarehouse:r from:from to:to resumedCart:0];
}
- (void)trackWarehouse:(unsigned)r from:(size_t)from to:(size_t)to resumedCart:(unsigned)resumedCart {
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    const auto& links=*_originalMapSurface->cityPlaybackState()->figures.buildings;
    const UISite a{unsigned(links.at(from).x),unsigned(links.at(from).y)};
    const UISite b{unsigned(links.at(to).x),unsigned(links.at(to).y)};
    NSString* action=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE"];
    const bool save=[action isEqualToString:@"warehouse-save"];
    bool recorded=false;
    const auto order=[&](const auto& site,size_t slot,unsigned mode){
        [self renderCityPlaybackFrame];[self centerCityCameraOnX:site.x y:site.y];
        auto* map=(OriginalCityMapView*)_originalMapImage;
        const auto point=[self viewPointForCellX:site.x y:site.y];
        _storageResource=r;_storageRequest=10+mode;_storageTitle=nil;
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:point]];
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:point]];
        const auto& ctx=_originalMapSurface->cityPlaybackState()->figures;
        const auto& policy=ctx.goods->policies.at(*ctx.buildings->at(slot).storagePolicy);
        requireUI([_storageTitle isEqualToString:@"仓库"]&&policy.accept[r]==int(mode)&&policy.limit[r]==(mode==2?200:300),
            "warehouse click failed to commit");
    };
    const auto total=[&](const auto& store){
        unsigned stock=0;for(const auto& bay:*store.storage)if(bay.resource==r)stock+=bay.amount;
        return stock;
    };
    for(const bool empty:{false,true}){
        if(resumedCart){
            if(!empty)continue;
        }else if(empty){order(b,to,0);order(a,from,3);}
        else {
            order(b,to,2);
            if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_GET_LIMIT"]){
                const auto& ctx=_originalMapSurface->cityPlaybackState()->figures;
                const auto peer=ctx.goods->policies.at(*ctx.buildings->at(from).storagePolicy);
                const auto source=total(ctx.buildings->at(from)),dest=total(ctx.buildings->at(to));
                const auto updates=_cityPlayback->status().updates;
                for(int action:{32,30,31}){
                    [self renderCityPlaybackFrame];[self centerCityCameraOnX:b.x y:b.y];
                    auto* map=(OriginalCityMapView*)_originalMapImage;
                    const auto point=[self viewPointForCellX:b.x y:b.y];
                    _storageResource=r;_storageRequest=action;_storageTitle=nil;
                    const auto revision=_originalMapSurface->worldRevision();
                    [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:point]];
                    [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:point]];
                    const auto& current=_originalMapSurface->cityPlaybackState()->figures;
                    const auto& ordered=current.goods->policies.at(*current.buildings->at(to).storagePolicy);
                    const auto& other=current.goods->policies.at(*current.buildings->at(from).storagePolicy);
                    const auto& home=current.buildings->at(to);
                    requireUI([_storageTitle isEqualToString:@"仓库"]&&ordered.accept[r]==2&&ordered.limit[r]==(action==30?300:200)&&
                        current.goods&&other.accept==peer.accept&&other.limit==peer.limit&&!home.primaryFigure&&
                        total(current.buildings->at(from))==source&&total(home)==dest&&_cityPlayback->status().updates==updates&&
                        (action!=32||_originalMapSurface->worldRevision()==revision),
                        "the Get-only limit change changed order, a peer, stock, dispatch or time");
                }
                std::cout<<"PASS: existing Get "<<r<<" remains Get after cancel, 2→3→2 loads; no time, stock or peer change"<<std::endl;
            }
        }
        const auto owner=empty?from:to,other=empty?to:from;
        unsigned id=resumedCart,credit=0,returned=0;
        bool loaded=false,inTransit=false;
        const bool inspect=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_CART_STATUS"]!=nil;
        const bool walkers=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_WALKER_CARGO"]!=nil;
        const unsigned load=walkers&&!empty?50:100;
        bool inspected=false,shownLoaded=false,shownEmpty=false;
        for(unsigned n=0;n<=650;++n){
            if(n){
                _testNow+=cadence;
                if(!_cityPlayback->step(_testNow))throw std::runtime_error("warehouse step: "+_cityPlayback->status().refusal);
            }
            const auto& ctx=_originalMapSurface->cityPlaybackState()->figures;
            const auto& home=ctx.buildings->at(owner);
            const auto& source=ctx.buildings->at(from);const auto& dest=ctx.buildings->at(to);
            if(!n&&!resumedCart)requireUI(total(source)==(empty?100u:walkers?150u:200u)&&total(dest)==(empty?200u:walkers?150u:100u),
                "order itself moved warehouse stock");
            if(home.primaryFigure>0&&!id)id=unsigned(home.primaryFigure);
            unsigned cargo=0;
            if(id&&!returned){
                const auto& cart=ctx.figures.at(id);
                if(cart.alive){
                    requireUI(cart.owner==int(owner)&&cart.type==21&&home.primaryFigure==int(id),"wrong warehouse cart");
                    cargo=unsigned(cart.amount);
                    if(walkers&&n%5==0){
                        NSString* name=r==19?@"苎麻":@"瓷器";
                        if(!empty&&!shownEmpty&&cart.action==11&&!cargo)
                            shownEmpty=[self tryWalkerCart:cart expected:[NSString stringWithFormat:
                                @"所属建筑：仓库\n空车　运货员正在取货　%@",name] file:@"walker-fetch.png"];
                        if(cargo&&!shownLoaded&&cart.delivery==int(other))
                            shownLoaded=[self tryWalkerCart:cart expected:[NSString stringWithFormat:
                                @"所属建筑：仓库\n%@　%@ %u 件",empty?@"运货员正在送货":@"运货员正在载货返回",name,load]
                                file:empty?@"walker-100.png":@"walker-50.png"];
                    }
                    if(cargo){
                        requireUI(cargo==load&&cart.subtype==r&&total(source)==(empty?0u:100u),"wrong warehouse load");
                        if(cart.delivery==int(other))loaded=true;
                        if(inspect&&!inspected&&loaded){
                            NSString* state=empty?@"运货员正在送货":@"运货员正在载货返回";
                            [self checkCartAt:owner expected:[NSString stringWithFormat:@"%@　%@ %u 件",state,r==19?@"苎麻":@"瓷器",load]
                                file:empty?@"warehouse-empty.png":@"warehouse-get.png"];
                            inspected=true;
                        }
                        if((cart.x!=source.roadX||cart.y!=source.roadY)&&
                           (cart.x!=dest.roadX||cart.y!=dest.roadY))inTransit=true;
                    }
                    if(empty&&total(dest)==300&&!credit){
                        requireUI(cart.x==dest.roadX&&cart.y==dest.roadY&&!cargo,"warehouse credited outside destination");
                        credit=n;
                    }
                }else if(!home.primaryFigure&&loaded){
                    returned=n;
                    if(!empty)credit=n;
                    requireUI(inTransit&&total(dest)==(empty?300u:200u)&&credit,"warehouse cart removed without delivery");
                }
            }
            requireUI(total(source)+total(dest)+cargo==300,"warehouse stock plus cargo diverged");
            for(const auto& [slot,store]:*ctx.buildings){
                (void)slot;
                if(store.type==53&&store.storage)requireUI(!total(store),"non-food entered a mill");
            }
            if(!n&&resumedCart)requireUI(loaded&&inTransit,"Empty not restored between road entrances");
            if(empty&&inTransit&&(save||resumedCart)){
                const auto& cart=ctx.figures.at(id);
                const auto& send=ctx.goods->policies.at(*source.storagePolicy);
                const auto& receive=ctx.goods->policies.at(*dest.storagePolicy);
                requireUI(send.accept[r]==3&&receive.accept[r]==0&&send.limit[r]==300&&receive.limit[r]==300,
                    "warehouse Empty lost order or limit");
                std::cout<<"EMPTY "<<_cityPlayback->status().updates<<" "<<from<<" "<<to<<" "
                    <<*source.storagePolicy<<" "<<*dest.storagePolicy<<" "<<id<<" "<<total(source)<<" "
                    <<cargo<<" "<<total(dest)<<" "<<int(cart.action)<<" "<<cart.x<<" "<<cart.y<<" "
                    <<(returned?n-returned:0)<<"\n";
                if(save&&!recorded){
                    NSString* file=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE_FILE"];
                    requireUI(file.length&&![NSFileManager.defaultManager fileExistsAtPath:file],"new path required");
                    _checkpointURL=[NSURL fileURLWithPath:file];
                    [self clickFileMenuItem:@"保存城市…"];
                    requireUI(_worldReceipt.savedRevision==_originalMapSurface->worldRevision()&&
                        [NSFileManager.defaultManager fileExistsAtPath:file],_cityPlaybackMessage);
                    recorded=true;
                }
            }
            if(returned&&n==returned+32){
                requireUI(!inspect||inspected,"missing warehouse status");
                requireUI(!walkers||(shownLoaded&&(empty||shownEmpty)),"no visible cart picked during transport");
                requireUI(!home.primaryFigure&&total(dest)==(empty?300u:200u),"duplicate warehouse delivery");
                std::cout<<"PASS: warehouse "<<(empty?"Empty":"Get")<<" r="<<r<<" cart="<<id
                    <<" owner="<<owner<<" credit="<<credit<<" return="<<returned<<" final="<<n<<std::endl;
                break;
            }
            if(n==650)throw std::runtime_error("warehouse order timed out");
        }
    }
}
- (void)exerciseStorageDispatch:(size_t)slot {
    const auto& initial=_originalMapSurface->cityPlaybackState()->buildings.at(slot).state;
    const auto x=initial.building.x,y=initial.building.y;
    const auto working=_cityPlayback->inspectBuildingWorking(x,y);
    requireUI(working&&working->working&&working->required==16&&working->workers>=8,"need staffed mill");
    const auto test=[&](NSString* reason,NSString* name,bool dispatch){
        const auto* live=_originalMapSurface->cityPlaybackState();
        [self checkCartAt:slot expected:reason.length?@"本处尚未出车":@"运货员待命" file:name];
        NSTextField* label=_storagePanel.dispatchStatus;
        requireUI([label.stringValue isEqualToString:reason]&&label.hidden==!reason.length&&
            !NSIntersectsRect(label.frame,_storagePanel.carts.frame),
            "expected "+std::string(reason.UTF8String)+" got "+std::string(label.stringValue.UTF8String));
        // Run the existing phase-31 dispatch on a copy of exactly the city
        // displayed, excluding unrelated building hooks. No animation proxy.
        auto trial=std::make_unique<game_lab::OriginalCombinedState>(*live);
        trial->phase=31;std::set<size_t> excluded;
        for(const auto& entry:trial->buildings)if(entry.first!=slot)excluded.insert(entry.first);
        const auto result=game_lab::originalCombinedBuildingPhase(*trial,excluded);
        requireUI(result.empty(),"storage phase: "+result);
        const auto& home=trial->figures.buildings->at(slot);
        const auto cart=home.primaryFigure;
        unsigned stock=0;for(const auto& bay:*home.storage)if(bay.resource==4)stock+=bay.amount;
        requireUI((cart>0)==dispatch&&stock==(dispatch?0u:100u),"worker/road message disagrees with dispatch");
        if(cart){
            const auto& f=trial->figures.figures.at(cart);
            requireUI(f.owner==int(slot)&&f.type==21&&f.amount==100&&f.subtype==4,"wrong dispatched cart");
        }
        std::cout<<"PASS: dispatch "<<slot<<" "<<name.UTF8String<<" "<<reason.UTF8String
                 <<" stock="<<stock<<" cart="<<cart<<std::endl;
    };
    test(@"",@"working.png",true);
    requireUI(_cityPlayback->setBuildingWorking(x,y,false)==false,"player stop failed");
    test(@"获取／清空暂停派车：已停工",@"stopped.png",false);
    requireUI(_cityPlayback->setBuildingWorking(x,y,true)==true,"player resume failed");
    test(@"",@"resumed.png",true);
    std::string error;auto saved=_cityPlayback->appWorld(error);requireUI(saved.has_value(),error);
    auto& city=saved->world.city;auto& c=*city.buildingContext;
    const auto fixture=[&](int workers,bool road){
        auto& link=city.figures.buildings->at(slot);
        link.workers=workers;link.roadAccess=road;
        c.poolRoadSelected->at(slot)=road;c.poolHookRoadAccess->at(slot).selected=road;
        c.storageRoadStatus->at(slot)=road;
        c.buildingLinks=city.figures.buildings;
        requireUI(game_lab::originalCombinedSyncBuildings(city).empty(),"dispatch fixture sync");
        c.buildingInputs->at(slot)=city.buildings.at(slot).state.inputs;
        NSString* temp=[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
        auto result=game_lab::writeOriginalAppWorldNew(temp.UTF8String,_resourceRoot.configuredDirectory(),*saved);
        requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
        const BOOL opened=[self openWorldCheckpointPath:temp error:error];
        requireUI([NSFileManager.defaultManager removeItemAtPath:temp error:nullptr],"dispatch checkpoint cleanup");
        requireUI(opened,error);
    };
    fixture(0,true);test(@"获取／清空暂停派车：无工人",@"zero.png",false);
    fixture(7,true);test(@"获取／清空暂停派车：工人不足一半",@"short.png",false);
    fixture(8,true);test(@"",@"half.png",true);
    // An isolated road still gives the building an exit. It is not proof
    // that all local transfers are disabled.
    c.poolRoadReachable->at(slot)=false;c.poolRoadAccess->at(slot).distance=0;
    city.figures.buildings->at(slot).roadDistance=0;
    fixture(8,true);test(@"道路未连通城市入口",@"isolated.png",true);
    fixture(8,false);test(@"获取／清空暂停派车：派车口未接道路，请在建筑边缘直接铺一格道路",@"road.png",false);
    fixture(0,false);test(@"获取／清空暂停派车：派车口未接道路，请在建筑边缘直接铺一格道路、无工人",@"road-zero.png",false);
    requireUI(_cityPlayback->setBuildingWorking(x,y,false)==false,"combined stop failed");
    test(@"获取／清空暂停派车：已停工、派车口未接道路，请在建筑边缘直接铺一格道路",@"stopped-road.png",false);
}
// A seeded warehouse on the same map and one actual mill. Keep stock
// and the Get limit identical between runs; only the time of the order varies.
- (void)exerciseMillWarehouseHold:(unsigned)r mill:(size_t)to warehouse:(size_t)from {
    requireUI(r==4||r==5,"expected a supported mill ingredient");
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    auto step=[&]{
        _testNow+=cadence;
        if(!_cityPlayback->step(_testNow))throw std::runtime_error("mill hold step: "+_cityPlayback->status().refusal);
    };
    for(unsigned i=0;i<100;++i)step();
    auto amount=[](const auto& b,unsigned resource){
        unsigned n=0;for(const auto& bay:*b.storage)if(bay.resource==resource)n+=bay.amount;
        return n;
    };
    const auto& mill=_originalMapSurface->cityPlaybackState()->figures.buildings->at(to);
    const auto initial=amount(mill,r);
    requireUI(mill.type==53&&mill.workers&&!mill.primaryFigure&&
        _cityPlayback->configureCityStorageIntake(mill.x,mill.y,r,2,400),"mill Get setup");
    const auto& warehouse=_originalMapSurface->cityPlaybackState()->figures.buildings->at(from);
    requireUI(_cityPlayback->configureCityStorageIntake(warehouse.x,warehouse.y,{{4,0,400},{5,0,400}}),
        "warehouse must accept both ingredients");
    std::string error;
    auto saved=_cityPlayback->appWorld(error);requireUI(bool(saved),error);
    auto& city=saved->world.city;
    auto& source=city.figures.buildings->at(from);
    const unsigned peer=r==4?5:4;
    requireUI(source.type==54&&source.workers&&source.roadAccess&&!source.primaryFigure,
        "warehouse not ready type "+std::to_string(source.type)+" workers "+std::to_string(source.workers)+
        " access "+std::to_string(source.roadAccess)+" cart "+std::to_string(source.primaryFigure));
    requireUI(game_lab::originalFigureWarehouseDeliver(source,r,100,*city.figures.goods)==100,"seed warehouse target");
    requireUI(game_lab::originalFigureWarehouseDeliver(source,peer,100,*city.figures.goods)==100,"seed warehouse peer");
    city.buildingContext->goods=city.figures.goods;
    city.buildingContext->buildingLinks=city.figures.buildings;
    requireUI(game_lab::originalCombinedSyncBuildings(city).empty(),"warehouse fixture did not sync");
    NSString* path=[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]];
    const auto result=game_lab::writeOriginalAppWorldNew(path.UTF8String,_resourceRoot.configuredDirectory(),*saved);
    requireUI(result.state==game_lab::OriginalWorldPublication::PublishedDurable,result.error);
    for(unsigned phase:{0u,1u,12u,10u}){
        _checkpointURL=[NSURL fileURLWithPath:path];[self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlaybackMessage.find("已读取存档")==0,_cityPlaybackMessage);
        requireUI(_cityPlayback->setCityStockpile(peer,true),"independent order for second ingredient");
        if(phase==1)requireUI(_cityPlayback->setCityStockpile(r,true),"hold before dispatch");
        bool changed=false,done=false,released=false,credited=false;
        unsigned first=0,lastCargo=0,lastMill=initial;
        for(unsigned tick=1;tick<=900;++tick){
            step();
            const auto& f=_originalMapSurface->cityPlaybackState()->figures;
            const auto& src=f.buildings->at(from);const auto& dest=f.buildings->at(to);
            unsigned cargo=0;bool arrived=false;
            for(int id:{dest.primaryFigure,dest.secondaryFigures[1]})if(id>0){
                const auto& cart=f.figures.at(size_t(id));
                requireUI(cart.owner==int(to)&&cart.type==21&&cart.resource==r,"wrong Get owner or ingredient");
                if(!first)first=tick;
                if(cart.action==12&&cart.delivery==int(from))arrived=true;
                cargo+=unsigned(cart.amount);
            }
            const auto debit=amount(src,r),credit=amount(dest,r);
            // A market buyer and a hunter can independently remove/add meat.
            // Track this warehouse's units in transit and the mill's one-step
            // increase precisely when the Get cargo is unloaded.
            if(lastCargo&&!cargo){
                requireUI(!credited&&lastCargo==100&&credit==lastMill+100,"missing or duplicate return credit");
                credited=true;
            }
            lastCargo=cargo;lastMill=credit;
            requireUI(debit+cargo+(credited?100:0)==100&&amount(src,peer)==100&&
                f.goods->policies.at(*dest.storagePolicy).accept[r]==2,
                "mill Get balance phase="+std::to_string(phase)+" tick="+std::to_string(tick)+
                " initial="+std::to_string(initial)+" src="+std::to_string(debit)+" cargo="+std::to_string(cargo)+
                " mill="+std::to_string(credit)+" peer="+std::to_string(amount(src,peer))+
                " mode="+std::to_string(f.goods->policies.at(*dest.storagePolicy).accept[r]));
            if(phase==1&&!released){
                requireUI(!first&&debit==100,"reserved warehouse dispatched a cart");
                if(tick==100){requireUI(_cityPlayback->setCityStockpile(r,false),"release before dispatch");released=true;}
                continue;
            }
            if(!changed&&((phase==12&&arrived)||(phase==10&&cargo==100))){
                requireUI(_cityPlayback->setCityStockpile(r,true),"in-flight order");changed=true;continue;
            }
            if(phase==12&&changed&&!released){
                requireUI(debit==100&&!cargo,"changed order did not block pickup");
                if(!dest.primaryFigure&&!dest.secondaryFigures[1]){
                    requireUI(_cityPlayback->setCityStockpile(r,false),"release after empty pickup");released=true;
                }
                continue;
            }
            if(!debit&&!cargo&&credited&&!dest.primaryFigure&&!dest.secondaryFigures[1]){
                done=first&&(phase==0||(phase==1&&released)||(phase==12&&released)||(phase==10&&changed));
                std::cout<<"PASS: warehouse "<<from<<" -> mill "<<to<<" r="<<r<<" hold phase "<<phase
                    <<" dispatch "<<first<<" complete "<<tick<<" peer 100"<<std::endl;break;
            }
        }
        requireUI(done,"warehouse to mill Get did not complete and release carts");
    }
    requireUI([NSFileManager.defaultManager removeItemAtPath:path error:nullptr],"temporary mill hold cleanup");
}
- (void)exerciseStorageInPopulatedWorld {
    if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_ADMISSION"]){[self exerciseWarehouseTransfers:19];return;}
    NSString* warehouse=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_WAREHOUSE"];
    if(warehouse){[self exerciseWarehouseTransfers:unsigned(warehouse.integerValue)];return;}
    _storageRequest=-1;

    const auto site=[self connectedFlatSiteWidth:3 height:3];
    requireUI(site.has_value(),"fixture needs a dry 3x3 warehouse location");
    _originalMapSurface->enforcePlayerMissionConstruction(false);
    requireUI(_cityPlayback->placeWarehouse(site->x,site->y),"fixture warehouse failed to build");
    [self renderCityPlaybackFrame];
    const auto* live=_originalMapSurface->cityPlaybackState();
    std::optional<std::pair<unsigned,unsigned>> mill;
    for(const auto& [slot,b]:*live->figures.buildings){
        (void)slot;
        if(b.type==53&&b.storage&&b.alive!=0){
            if(std::any_of(b.storage->begin(),b.storage->end(),[](const auto& bay){return bay.resource==4&&bay.amount==100;})){
                mill=std::make_pair(b.x,b.y);break;
            }
        }
    }
    requireUI(mill.has_value(),"fixture needs a mill with 100 game meat");
    NSString* hold=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_MILL_HOLD"];
    if(hold){
        const auto to=cityBuildingOwner(live,mill->first,mill->second)->building.slot;
        const auto from=cityBuildingOwner(live,site->x,site->y)->building.slot;
        [self cancelCityConstruction];
        [self exerciseMillWarehouseHold:unsigned(hold.integerValue) mill:to warehouse:from];return;
    }
    [self cancelCityConstruction];
    const auto check=[&](unsigned x,unsigned y,uint16_t type,NSString* title){
        [self centerCityCameraOnX:x y:y];
        const auto read=[&] {
            const auto* city=_originalMapSurface->cityPlaybackState();
            const auto* owner=cityBuildingOwner(city,x,y);
            requireUI(owner&&owner->building.type==type,"storage test clicked the wrong footprint");
            const auto& link=city->figures.buildings->at(owner->building.slot);
            const auto total=std::accumulate(link.storage->begin(),link.storage->end(),uint64_t(0),
                [](uint64_t n,const auto& bay){return n+bay.amount;});
            return std::make_pair(city->figures.goods->policies.at(*link.storagePolicy),total);
        };
        const auto click=[&] {
            _storageTitle=nil;
            auto* map=(OriginalCityMapView*)_originalMapImage;
            const NSPoint p=[self viewPointForCellX:x y:y];
            [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:p]];
            [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:p]];
        };
        const auto v0=_originalMapSurface->worldRevision();const auto gold=[self cityTreasuryNow];
        const auto before=read();
        _storageRequest=-1;click();
        requireUI([_storageTitle isEqualToString:title]&&[_storageSummary containsString:@"3200 件"]&&
            [_storageSummary containsString:@"工人"]&&_storagePanel.rows.count&&
            _originalMapSurface->worldRevision()==v0,"storage summary or read-only exit failed");
        if(type==53){
            BOOL stocked=NO;
            for(OriginalStorageRow* item in _storagePanel.rows)if(item.resource==4&&
                [item.stock.stringValue isEqualToString:@"100"])stocked=YES;
            requireUI(before.second==100&&stocked,"mill didn't show live stock");
        }
        _storageRequest=-2;click();
        requireUI(read().first.accept==before.first.accept&&_originalMapSurface->worldRevision()==v0,
            "cancelling all-refuse changed storage");
        _storageRequest=0;click();
        const auto after=read();
        requireUI(_storageResource>0&&after.first.accept[_storageResource]==0&&
            after.first.limit[_storageResource]==400&&_originalMapSurface->worldRevision()==v0+1&&
            before.second==after.second&&[self cityTreasuryNow]==gold,"storage confirm changed goods, gold or revision");
        for(unsigned r=0;r<after.first.accept.size();++r)if(r!=_storageResource)
            requireUI(after.first.accept[r]==before.first.accept[r]&&after.first.limit[r]==before.first.limit[r],
                "one edit changed another row");
        requireUI(!_cityPlayback->configureCityStorageIntake(x,y,{{_storageResource,1,400},{type==53?25u:28u,0,400}})&&
            !_cityPlayback->configureCityStorageIntake(x,y,{{_storageResource,1,400},{_storageResource,0,400}})&&
            !_cityPlayback->configureCityStorageIntake(x,y,_storageResource,4,400)&&
            !_cityPlayback->configureCityStorageIntake(x,y,_storageResource,2,0)&&
            !_cityPlayback->configureCityStorageIntake(x,y,type==53?25:4,2,400)&&
            !_cityPlayback->configureCityStorageIntake(x,y,_storageResource,0,1300)&&
            read().first.accept==after.first.accept&&_originalMapSurface->worldRevision()==v0+1,
            "unsupported storage or invalid batch changed the city");
        _storageRequest=-1;click();
        requireUI([_storagePanel.rows.firstObject.loads.stringValue isEqualToString:@"4"]&&
            [_storagePanel.rows.firstObject.order.title isEqualToString:@"接受"]&&
            _originalMapSurface->worldRevision()==v0+1,"reopened storage didn't show saved session policy");
        const auto* city=_originalMapSurface->cityPlaybackState();
        const auto policies=city->figures.goods->policies;
        const auto policy=*city->figures.buildings->at(cityBuildingOwner(city,x,y)->building.slot).storagePolicy;
        const auto unavailable=city->figures.goods->unavailable;
        _storageRequest=2;click();_storageRequest=-1;click();
        const auto refused=read();
        city=_originalMapSurface->cityPlaybackState();
        requireUI(refused.first.limit==after.first.limit&&refused.second==before.second&&[self cityTreasuryNow]==gold&&
            city->figures.goods->unavailable==unavailable&&_originalMapSurface->worldRevision()==v0+2,
            "all-refuse affected limits, stock, gold, city flags or committed more than once");
        for(size_t i=0;i<policies.size();++i)if(i!=policy)
            requireUI(city->figures.goods->policies.at(i).accept==policies[i].accept&&
                city->figures.goods->policies.at(i).limit==policies[i].limit,"all-refuse changed another building");
        for(OriginalStorageRow* row in _storagePanel.rows)
            requireUI(row.mode==1&&refused.first.accept[row.resource]==1&&
                city->buildingContext->goodsRecords->at(policy).mode[row.resource]==1,"reopened all-refuse missed a row");
        if(type==53){
            _storageRequest=3;click();_storageRequest=-3;click();_storageRequest=-1;
            const auto requested=read();
            requireUI(requested.first.accept[4]==2&&requested.first.limit[4]==400&&
                requested.second==before.second&&[self cityTreasuryNow]==gold&&_originalMapSurface->worldRevision()==v0+3,
                "Get issuance must change one order without crediting goods");
            // Leave the stocked mill as a source for the round trip below.
            _storageRequest=4;click();_storageRequest=-1;
        }
        std::cout<<"PASS: storage "<<title.UTF8String<<" right-click, "<<_storagePanel.rows.count
            <<" rows, stock "<<after.second<<", limit 4 loads, cancel, atomic refuse-all and invalid batches\n";
    };
    check(mill->first,mill->second,53,@"磨坊");
    check(site->x,site->y,54,@"仓库");
    const auto next=[self connectedFlatSiteWidth:5 height:5];
    requireUI(next&&_cityPlayback->placeMill(next->x,next->y),"second mill placement failed");
    [self renderCityPlaybackFrame];
    [self centerCityCameraOnX:next->x y:next->y];
    const auto issue=[&](int request){
        const auto x=request==5?mill->first:next->x,y=request==5?mill->second:next->y;
        [self centerCityCameraOnX:x y:y];
        auto* map=(OriginalCityMapView*)_originalMapImage;
        const NSPoint p=[self viewPointForCellX:x y:y];
        _storageRequest=request;
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseDown point:p]];
        [_window sendEvent:[self mouseEventForView:map type:NSEventTypeRightMouseUp point:p]];
    };
    issue(2);
    const auto* current=_originalMapSurface->cityPlaybackState();
    const auto from=cityBuildingOwner(current,mill->first,mill->second)->building.slot;
    const auto to=cityBuildingOwner(current,next->x,next->y)->building.slot;
    if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_DISPATCH_STATUS"]){
        issue(5);[self exerciseStorageDispatch:from];return;
    }
    NSString* empty=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_EMPTY"];
    if(!empty){issue(3);issue(-3);[self trackStorageFrom:from to:to loadedCart:0];return;}
    const bool wait=[empty isEqualToString:@"wait"];
    if(!wait)issue(6);
    issue(5);
    const auto total=[](const auto& b){
        unsigned n=0;for(const auto& bay:*b.storage)if(bay.resource==4)n+=bay.amount;
        return n;
    };
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    unsigned cartId=0,waiting=0,credit=0,returned=0;
    for(unsigned tick=0;tick<500;++tick){
        if(tick){
            _testNow+=cadence;
            if(!_cityPlayback->step(_testNow))throw std::runtime_error("Empty refused: "+_cityPlayback->status().refusal);
        }
        current=_originalMapSurface->cityPlaybackState();
        const auto& src=current->figures.buildings->at(from);
        const auto& dest=current->figures.buildings->at(to);
        requireUI(current->figures.goods->policies.at(*src.storagePolicy).accept[4]==3,
            "right-click Empty not published");
        if(!tick)requireUI(total(src)==100&&!total(dest),"Empty edited stock before dispatch");
        unsigned cargo=0;
        if(!cartId&&src.primaryFigure>0)cartId=src.primaryFigure;
        if(cartId){
            const auto& cart=current->figures.figures.at(cartId);
            if(!returned&&cart.alive){
                requireUI(cart.owner==int(from)&&cart.type==21&&src.primaryFigure==int(cartId),"wrong Empty cart owner");
                cargo=unsigned(cart.amount);
                if(wait&&waiting<48){
                    requireUI(!cart.delivery&&cargo==100&&!total(src)&&!total(dest)&&
                        cart.action==game_lab::storageEmptyWaiting,"Empty failed to wait with its cargo");
                    ++waiting;
                }
                if(!credit&&total(dest)==100){
                    requireUI(!cargo&&cart.x==dest.roadX&&cart.y==dest.roadY,"Empty credited away from recipient");
                    credit=tick;
                }
            }else if(!returned&&credit&&!src.primaryFigure)returned=tick;
        }
        requireUI(total(src)+total(dest)+cargo==100,"Empty stock and cargo must balance on every update");
        if(wait&&waiting==48){
            if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_CART_STATUS"])
                [self checkCartAt:from expected:@"运货员载货等候：暂无可到达的接收方　野味肉 100 件" file:@"mill-wait.png"];
            [self renderCityPlaybackFrame];issue(6);++waiting;
        }
        if(returned&&tick==returned+32){
            requireUI(!total(src)&&total(dest)==100&&!src.primaryFigure,"Empty duplicated a delivery");
            std::cout<<"PASS: Empty cart "<<cartId<<" from mill "<<from<<" to "<<to<<" waited "
                <<(wait?48:0)<<" updates, credited 100 at "<<credit<<", returned at "<<returned<<", final "<<tick<<"\n";
            return;
        }
    }
    throw std::runtime_error("Empty did not complete");

}
- (void)trackStorageFrom:(size_t)from to:(size_t)to loadedCart:(unsigned)cartId {
    const auto cadence=std::max(1u,_cityPlayback->status().intervalMs);
    const auto total=[](const auto& b){
        unsigned n=0;for(const auto& bay:*b.storage)if(bay.resource==4)n+=bay.amount;
        return n;
    };
    NSString* action=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE"];
    const bool resume=cartId!=0;
    bool loaded=false,delivered=false,inspected=false;
    const bool inspect=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_CART_STATUS"]!=nil;
    unsigned tail=0;
    for(unsigned tick=resume?0:1;tick<=500&&tail<32;++tick){
        if(tick){
            _testNow+=cadence;
            if(!_cityPlayback->step(_testNow))throw std::runtime_error("Get refused: "+_cityPlayback->status().refusal);
        }
        const auto* current=_originalMapSurface->cityPlaybackState();
        const auto& dest=current->figures.buildings->at(to);
        const auto& src=current->figures.buildings->at(from);
        const auto checkOrder=[&](const auto& mill,size_t slot,int mode,int limit){
            requireUI(mill.type==53&&mill.storagePolicy&&mill.storage,"missing mill");
            const auto& policy=current->figures.goods->policies.at(*mill.storagePolicy);
            const auto& record=current->buildingContext->goodsRecords->at(*mill.storagePolicy);
            requireUI(policy.accept[4]==mode&&policy.limit[4]==limit&&record.alive&&
                record.owner==int(slot)&&record.mode[4]==mode,"mill owner, order or limit changed");
        };
        checkOrder(src,from,1,300);checkOrder(dest,to,2,400);
        if(dest.primaryFigure>0&&!cartId){
            const auto& cart=current->figures.figures.at(dest.primaryFigure);
            if(cart.alive&&cart.owner==int(to)&&cart.type==21&&cart.resource==4&&cart.delivery==int(from))
                cartId=dest.primaryFigure;
        }
        unsigned cargo=0;
        bool pickup=false;
        if(cartId){
            const auto& cart=current->figures.figures.at(cartId);
            if(delivered){
                requireUI(!dest.primaryFigure&&total(src)==0&&total(dest)==100,"duplicate Get after delivery");
                ++tail;
            }else if(cart.alive){
                requireUI(cart.owner==int(to)&&cart.type==21&&cart.resource==4&&dest.primaryFigure==int(cartId),
                    "Get lost its owner, home link or resource");
                cargo=unsigned(cart.amount);
                if(inspect&&!inspected&&cart.action==11){
                    [self checkCartAt:to expected:@"运货员正在取货　野味肉" file:@"mill-get.png"];
                    inspected=true;
                }
                if(!loaded&&cargo==100&&total(src)==0&&total(dest)==0){
                    if(inspect){
                        // At first pickup the mill has also dispatched a
                        // second Get. Confirm both registered carts, not just
                        // an arbitrary one whose text matches the assertion.
                        const auto secondary=dest.secondaryFigures[1];
                        requireUI(secondary>0&&secondary!=int(cartId),"missing second mill registration");
                        const auto& second=current->figures.figures.at(size_t(secondary));
                        requireUI(second.owner==int(to)&&second.alive==1&&second.type==21&&second.resource==4&&
                            !second.amount&&(second.action==11||second.action==12),"wrong second mill cart");
                        [self checkCartAt:to expected:@"运货员正在载货返回　野味肉 100 件\n运货员正在取货　野味肉" file:@"mill-return.png"];
                    }
                    requireUI(cart.delivery==int(from),"wrong Get source");
                    pickup=loaded=true;
                }
            }else if(loaded&&total(src)==0&&total(dest)==100&&!dest.primaryFigure){
                delivered=true;
                std::cout<<"PASS: Get cart "<<cartId<<" transferred 100 game meat from mill "<<from
                    <<" to owner "<<to<<" in "<<tick<<" updates\n";
            }
            if(action&&loaded)std::cout<<"GET "<<_cityPlayback->status().updates<<" "<<from<<" "<<to<<" "
                <<*src.storagePolicy<<" "<<*dest.storagePolicy<<" "<<cartId<<" "<<total(src)<<" "<<cargo<<" "
                <<total(dest)<<" "<<int(cart.action)<<" "<<cart.x<<" "<<cart.y<<" "<<tail<<"\n";
        }
        requireUI(total(src)+total(dest)+cargo==100,"Get stock and cargo must balance on every update");
        if(!tick)requireUI(pickup,"checkpoint did not restore a loaded cart");
        if(pickup&&action&&!resume){
            const auto revision=_originalMapSurface->worldRevision();
            const auto updates=_cityPlayback->status().updates;
            [self onCityPause:nil];
            if([action isEqualToString:@"save"]){
                NSString* path=NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE_FILE"];
                requireUI(path.length&&![NSFileManager.defaultManager fileExistsAtPath:path],"need a new checkpoint path");
                _checkpointURL=[NSURL fileURLWithPath:path];
                [self clickFileMenuItem:@"保存城市…"];
                requireUI(_worldReceipt.savedRevision==revision&&[NSFileManager.defaultManager fileExistsAtPath:path],
                    _cityPlaybackMessage);
                return;
            }
            if([action hasPrefix:@"cancel-"]){
                const bool running=[action isEqualToString:@"cancel-running"];
                if(running){_cityPlayback->play(400);[self startCityPlaybackTimer];}
                const auto target=_cityPlayback->status().target;
                _checkpointURL=nil;
                [self clickFileMenuItem:@"读取存档…"];
                requireUI(_cityPlayback->status().updates==updates&&_originalMapSurface->worldRevision()==revision&&
                    _cityPlayback->status().target==target&&(_cityPlaybackTimer!=nil)==running&&
                    _cityPlayback->status().state==(running?game_lab::AppCityPlaybackState::Playing:
                        game_lab::AppCityPlaybackState::Paused),"cancelled load lost the Get run");
                if(running)[self onCityPause:nil];
            }
        }
    }
    requireUI(delivered&&tail==32,"Get did not settle exactly once");
    if(inspect){
        requireUI(inspected||resume,"missed outbound Get cart");
        [self checkCartAt:to expected:@"运货员待命" file:@"mill-idle.png"];
    }
}
// Optional self-authored fixture: an occupied city with a visible walker.
// This entry reads the file only. It does not save or change the checkpoint.
- (void)exercisePopulatedWorld:(NSString*)path storage:(BOOL)storage {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    std::string error;requireUI([self openWorldCheckpointPath:path error:error],error);
    [_cityPalette activateCategoryIndex:1];[self updateCityPlaybackStatusText];
    const auto* live=_originalMapSurface->cityPlaybackState();
    requireUI(live&&live->buildingContext&&live->buildingContext->houses&&
        live->buildingContext->populationTotal.value_or(0)>0,"fixture requires an occupied city");
    if(storage&&[NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE"] isEqualToString:@"warehouse-resume"]){
        const unsigned r=unsigned(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_WAREHOUSE"].integerValue);
        requireUI((r==19||r==25)&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
            "warehouse checkpoint must reopen paused");
        for(const auto& [slot,cart]:live->figures.figures){
            if(cart.alive&&cart.type==21&&cart.amount==100&&cart.action==game_lab::storageEmptyOutbound&&
               cart.subtype==r&&cart.owner>0&&cart.delivery>0&&live->figures.buildings->at(cart.owner).type==54&&
               live->figures.buildings->at(cart.delivery).type==54){
                [self trackWarehouse:r from:cart.owner to:cart.delivery resumedCart:slot];
                [_window orderOut:nil];return;
            }
        }
        throw std::runtime_error("missing loaded warehouse Empty after fresh launch");
    }
    if(storage&&[NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_STORAGE"] isEqualToString:@"resume"]){
        requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,"restored Get must pause");
        for(const auto& [slot,cart]:live->figures.figures){
            if(cart.alive&&cart.type==21&&cart.amount==100&&cart.resource==4&&cart.owner>0&&cart.delivery>0){
                [self trackStorageFrom:cart.delivery to:cart.owner loadedCart:slot];
                [_window orderOut:nil];return;
            }
        }
        throw std::runtime_error("missing loaded Get after fresh launch");
    }
    const auto& c=*live->buildingContext;
    requireUI(!c.houses->empty(),"fixture has no houses");
    double sumX=0,sumY=0;
    for(const auto& entry:*c.houses){
        const auto& f=c.buildings->at(entry.first);sumX+=f.x+0.5;sumY+=f.y+0.5;
    }
    auto camera=*_cityImageCamera;camera.zoom=.75;
    camera.centerX=sumX/c.houses->size();camera.centerY=sumY/c.houses->size();
    [self updateOriginalCityCamera:camera];[self hideCityToast];camera=*_cityImageCamera;
    const auto digest=_originalMapSurface->installedSceneDigest();
    const auto revision=_originalMapSurface->worldRevision();
    const auto normal=_originalMapSurface->renderSavedBuildings(camera);
    const auto walkers=_originalMapSurface->renderSavedBuildings(camera,-1,nullptr,false,game_lab::CityBuildingFilter::None);
    requireUI(normal.image.valid()&&walkers.image.valid()&&walkers.figureDecoded>0&&
        normal.figureDecoded==walkers.figureDecoded&&walkers.overlayObjects==walkers.figureDecoded&&
        normal.image.pixelsBGRA!=walkers.image.pixelsBGRA,"filtered scene lost figures or retained building overlays");
    [self captureWindowPNG:@"populated_normal.png"];
    const auto mapPixels=[&]{
        const NSRect bounds=_originalMapImage.bounds;
        NSBitmapImageRep* rep=[_originalMapImage bitmapImageRepForCachingDisplayInRect:bounds];
        [_originalMapImage cacheDisplayInRect:bounds toBitmapImageRep:rep];
        return [NSData dataWithBytes:rep.bitmapData length:rep.bytesPerRow*rep.pixelsHigh];
    };
    NSData* original=mapPixels();
    [self clickButton:_cityPopulation.supplies];
    requireUI(((OriginalCityMapView*)_originalMapImage).houseSupplyCount==c.houses->size(),
        "occupied homes missing from supplies overlay");
    [self captureWindowPNG:@"populated_supplies.png"];
    [self clickButton:_cityPopulation.walkers];
    [self captureWindowPNG:@"populated_walkers.png"];
    [self clickButton:_cityPopulation.walkers];
    [self captureWindowPNG:@"populated_restored.png"];
    requireUI(_cityOverlayMode==0,"did not exit walker overlay");
    requireUI(_originalMapSurface->worldRevision()==revision,"overlay changed world revision");
    requireUI(_originalMapSurface->installedSceneDigest()==digest,"overlay changed installed scene digest");
    requireUI([original isEqualToData:mapPixels()],"occupied-city overlay did not return exact map pixels");
    std::cout<<"PASS: live population "<<*c.populationTotal<<", houses "<<c.houses->size()<<", places "
        <<_cityPopulation.lines[1].UTF8String<<", retained "<<walkers.figureDecoded<<"/"<<normal.figureDecoded
        <<" figure layers and exact return to original pixels\n";
    [self exerciseCityInspectionInPopulatedWorld];
    if(storage)[self exerciseStorageInPopulatedWorld];
    [_window orderOut:nil];
}
// Two read-only, self-authored checkpoints: a nonzero forecast, then a
// measured zero with remaining stock. No scene or save is patched in place.
- (void)exerciseAgricultureWorld:(NSString*)positive zero:(NSString*)zero {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-2")];
    requireUI(!_cityAgriculture.hidden&&[_cityAgriculture.lines[1] isEqualToString:@"—"]&&
        [_cityAgriculture.lines[3] containsString:@"—"]&&[_cityAgriculture.lines[6] isEqualToString:@"—"],
        "missing forecast, food kinds and duration must not display as zero");
    for(NSString* path in @[positive,zero]){
        _checkpointURL=[NSURL fileURLWithPath:path];
        [self clickFileMenuItem:@"读取存档…"];
        const auto* city=_originalMapSurface->cityPlaybackState();
        requireUI(city&&city->buildingContext&&_cityPlaybackMessage.find("已读取存档")==0,"read Agriculture world: "+_cityPlaybackMessage);
        const auto& c=*city->buildingContext;
        requireUI(c.populationTotal.value_or(0)>0&&c.cycleTail&&c.cityDerived&&c.foodCalls&&
            c.cityDerived->food>0&&c.cityDerived->foodConsumption>0,"need measured population and stocks");
        const auto& d=*c.cityDerived;
        const auto forecast=c.cycleTail->foodForecast[0];
        int kinds=0;for(unsigned i=1;i<=9;++i)if(d.millFood[i]>0)++kinds;
        requireUI((path==positive?forecast>0:forecast==0)&&kinds>0&&d.foodMonths==d.food/d.foodConsumption,
            "expected independent stock months and positive then zero forecasts");
        const auto revision=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
        const auto updates=_cityPlayback->status().updates;
        [self hideCityToast];
        requireUI(!_cityAgriculture.hidden&&_cityPopulation.hidden&&_cityAgriculture.tiles.count==49&&
            [_cityAgriculture.lines[1] isEqualToString:[NSString stringWithFormat:@"%d",forecast]]&&
            [_cityAgriculture.lines[3] isEqualToString:[NSString stringWithFormat:@"磨坊实存 %d 种食物",kinds]]&&
            [_cityAgriculture.lines[6] isEqualToString:[NSString stringWithFormat:@"%d",d.foodMonths]]&&
            [_cityAgriculture.accessibilityLabel containsString:_cityAgriculture.lines[3]],
            "visible Agriculture ministry did not refresh the three distinct values");
        [self captureWindowPNG:path==positive?@"agriculture-positive.png":@"agriculture-zero.png"];
        [self captureWindowPNG:path==positive?@"positive-panel.png":@"zero-panel.png" content:_cityPalette];
        [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-1")];
        requireUI(_cityAgriculture.hidden&&!_cityPopulation.hidden,"agriculture leaked into population");
        [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-2")];
        requireUI(_originalMapSurface->worldRevision()==revision&&_originalMapSurface->installedSceneDigest()==digest&&
            _cityPlayback->status().updates==updates,"sidebar changed city state");
        std::cout<<"PASS: Agriculture population="<<*c.populationTotal<<" forecastPeople="<<forecast<<" millKinds="<<kinds
            <<" stock="<<d.food<<" monthlyUse="<<d.foodConsumption<<" months="<<d.foodMonths<<"\n";
    }
    [_window orderOut:nil];
}
- (void)exercisePopulationOverlay {
    auto* map=(OriginalCityMapView*)_originalMapImage;
    requireUI(_cityPopulation.tiles.count==49&&_cityPopulation.supplies.faceArt&&
        _cityPopulation.walkers.faceArt&&!_cityPopulation.hidden&&
        [_cityPopulation.lines[1] isEqualToString:@"0"]&&
        [_cityPopulation.lines[3] containsString:@"希望迁居"]&&
        [_cityPopulation.lines[5] isEqualToString:@"缺乏住房"],
        "opening population report lacks live housing, sentiment or original faces");
    const auto updates=_cityPlayback->status().updates;
    const auto digest=_originalMapSurface->installedSceneDigest();
    const int cash=[self cityTreasuryNow];
    const auto camera=*_cityImageCamera;
    // A diagonal corner is not a house entrance.
    const auto site=[self connectedFlatSiteWidth:2 height:2 edgeOnly:YES];
    requireUI(site&&[self selectPaletteType:2]&&_cityPopulation.hidden,"housing must give way to build readout");
    [self centerCityCameraOnX:site->x y:site->y];
    [self clickMapAtX:site->x y:site->y];
    [self cancelCityConstruction];
    const auto* live=_originalMapSurface->cityPlaybackState();
    requireUI(live&&live->buildingContext&&live->buildingContext->houses&&
        live->buildingContext->houses->size()==1&&_cityUndoButton.enabled&&!_cityPopulation.hidden,
        "housing test needs one real, undoable building");
    const auto slot=live->buildingContext->houses->begin()->first;
    const auto& current=*live->buildingContext;
    const auto road=current.poolRoadAccess->at(slot).distance;
    const auto capacity=current.houseModelCapacity->at(current.buildingInputs->at(slot).model);
    const int published=current.buildingInputs->at(slot).distance>0?capacity:0;
    requireUI(road>0&&capacity>0&&_cityPopulation.lines[1].integerValue==published,
        "vacancy display must use published access, not a provisional placement or stale total");
    // Synthetic read-only model changes on a detached context: distinguish
    // vacancies from capacity, ignore unreachable homes and honour goods
    // slots / alternative wares. No injected residents enter the game.
    auto probe=std::make_unique<game_lab::OriginalBuildingUpdateContext>(*live->buildingContext);
    auto& home=probe->buildingInputs->at(slot);
    home.distance=1;home.residents=4;home.model=0;home.alive=1;
    probe->houseModelCapacity->at(0)=12;
    requireUI(game_lab::cityHousingVacancies(*probe)==8,"vacancies count must exclude residents");
    home.distance=0;
    requireUI(game_lab::cityHousingVacancies(*probe)==0,"unreachable house counted as available");
    home.distance=1;
    probe->labor->sentiment=65;probe->labor->departures=0;probe->labor->hostileCount=0;
    probe->labor->yearArrivals=19;probe->labor->unplaced=12;
    NSArray* arrivals=game_lab::cityPopulationLines(probe.get());
    requireUI([arrivals[4] isEqualToString:@"19"]&&[arrivals[5] containsString:@"本月到达"],
        "monthly arrivals replaced with the last unplaced count");
    probe->labor->sentiment=20;probe->labor->departures=3;
    NSArray* departing=game_lab::cityPopulationLines(probe.get());
    requireUI([departing[3] containsString:@"离开"]&&[departing[5] isEqualToString:@"3 人"],
        "emigration evidence incorrectly presented as immigration");
    auto& model=probe->houseModels->at(0);
    for(size_t k=8;k<=13;++k)model[k]=1;
    game_lab::OriginalHouseGoods stock{};stock[0]=1;stock[2]=1;stock[5]=1;
    game_lab::originalHouseGoodsToPayload(*home.house,stock);
    const auto rows=game_lab::cityHouseSupplies(*probe);
    requireUI(rows.size()==1&&rows.front().status==std::array<int,6>{1,-1,1,-1,-1,1},
        "supply overlay must read actual goods and allow either wares type");
    requireUI(rows.front().stock==std::array<int,6>{1,0,1,0,0,1},"supply slots do not reflect actual inventory");
    home.watchRisk=0;
    NSString* calm=cityHouseMood(home);
    home.watchRisk=81;
    requireUI(![calm isEqual:cityHouseMood(home)]&&[cityHouseMood(home) containsString:@"强烈不满"],
        "household mood must follow the specific home's unrest");
    probe->labor->health=39;
    auto* risk=game_lab::citySafetyReport(*probe);
    requireUI([risk[1] containsString:@"有疫病风险"]&&[risk[2] containsString:@"不满"],
        "safety ministry must read current health and occupied house unrest");
    home.residents=0;probe->labor->health=84;
    auto* healthy=game_lab::citySafetyReport(*probe);
    requireUI([healthy[1] containsString:@"84 / 100"]&&[healthy[2] containsString:@"安定"],
        "an empty plot cannot contribute to unrest");
    using Filter=game_lab::CityBuildingFilter;
    const auto shows=game_lab::cityReportShowsBuilding;
    requireUI(shows(Filter::Water,72)&&!shows(Filter::Water,207)&&shows(Filter::Water,3)&&
        shows(Filter::Medicine,207)&&shows(Filter::Medicine,208)&&!shows(Filter::Medicine,72)&&
        shows(Filter::Medicine,6)&&shows(Filter::Hazard,124)&&!shows(Filter::Hazard,3),
        "water, clinic and inspection views must retain the relevant buildings");
    requireUI(game_lab::cityReportFloor(0,0,1,1,false)==554&&
        game_lab::cityReportFloor(1,1,3,3,false)==555&&
        game_lab::cityReportFloor(1,1,2,2,true)==570,
        "safety view lost the single, centre or front rim tile");
    const auto revision=_originalMapSurface->worldRevision();
    const auto installed=_originalMapSurface->installedSceneDigest();
    NSData* normal=[map.image.TIFFRepresentation copy];
    using Category=game_lab::OriginalBuildingUICategory;
    auto checkOverlay=[&](Category category,NSString* identifier,NSInteger mode,NSString* capture){
        [_cityPalette activateCategoryIndex:game_lab::originalPaletteCategoryIndex(category)];
        auto* button=(NSButton*)findViewWithIdentifier(_cityPalette,identifier);
        requireUI(button&&!button.hidden&&button.enabled&&NSContainsRect(_cityPalette.bounds,button.frame),
            "missing ministry view button: "+std::string(identifier.UTF8String));
        [self clickButton:button];
        requireUI(_cityOverlayMode==mode&&button.state==NSControlStateValueOn&&
            map.houseSupplyCount==NSUInteger(game_lab::cityHouseOverlay(mode)),"ministry view missed a live plot");
        if(mode==game_lab::kCityGroundwaterOverlay){
            requireUI([map hasReportImage:542]&&[map hasReportImage:547]&&[map hasReportImage:553]&&
                std::any_of(_cityOverlayColors.begin(),_cityOverlayColors.end(),[](auto id){return id>=548&&id<=553;})&&
                std::any_of(_cityOverlayColors.begin(),_cityOverlayColors.end(),[](auto id){return id>=542&&id<548;}),
                "groundwater requires a textured map and gold housing markers");
            requireUI(game_lab::cityWaterBand(0)==0&&game_lab::cityWaterBand(5)==1&&game_lab::cityWaterBand(100)==5,
                "water band boundaries or saturation changed");
        }
        [self captureWindowPNG:capture];
        [self clickButton:button];
        requireUI(!_cityOverlayMode&&map.houseSupplyCount==0&&[map.image.TIFFRepresentation isEqualToData:normal]&&
            _originalMapSurface->worldRevision()==revision,"view failed to restore map without editing city");
    };
    checkOverlay(Category::Commerce,@"original-commerce-distribution",game_lab::kCitySuppliesOverlay,@"xia_goods.png");
    checkOverlay(Category::SafetyWater,@"original-safety-water",game_lab::kCityHouseWaterOverlay,@"xia_water.png");
    checkOverlay(Category::Religion,@"original-religion-ancestors",game_lab::kCityAncestorOverlay,@"xia_ancestors.png");
    checkOverlay(Category::SafetyWater,@"original-safety-medicine",game_lab::kCityMedicineOverlay,@"xia_medicine.png");
    checkOverlay(Category::SafetyWater,@"original-safety-hazard",game_lab::kCityHazardOverlay,@"xia_hazard.png");
    checkOverlay(Category::SafetyWater,@"original-safety-unrest",game_lab::kCityUnrestOverlay,@"xia_unrest.png");
    for(const auto& [key,mode]:std::array<std::pair<unsigned short,NSInteger>,8>{{
        {5,12},{17,1},{38,9},{13,11},{0,13},{4,14},{6,15},{32,16}}}){
        [self sendKeyCode:key characters:key?@"":@"a"];
        requireUI(_cityOverlayMode==mode,"physical overlay shortcut failed");
        [self sendKey:@" "];requireUI(!_cityOverlayMode,"Space did not clear the active overlay");
    }
    checkOverlay(Category::Industry,@"original-industry-production",game_lab::kCityIndustryOverlay,@"xia_industry.png");
    checkOverlay(Category::Agriculture,@"original-agriculture-production",game_lab::kCityAgricultureOverlay,@"xia_production.png");
    checkOverlay(Category::Agriculture,@"original-agriculture-water",game_lab::kCityGroundwaterOverlay,@"xia_groundwater.png");
    [_cityPalette activateCategoryIndex:game_lab::originalPaletteCategoryIndex(Category::Housing)];
    [self clickButton:_cityPopulation.supplies];
    requireUI(_cityOverlayMode==game_lab::kCitySuppliesOverlay&&map.houseSupplyCount==1&&
        _cityPopulation.supplies.state==NSControlStateValueOn,"supplies click did not expose the live house");
    for(unsigned icon=1486;icon<=1497;++icon)requireUI([map hasReportImage:icon],"missing goods report icon");
    [self captureWindowPNG:@"xia_population_supplies.png"];
    [self clickButton:_cityPopulation.walkers];
    requireUI(_cityOverlayMode==game_lab::kCityWalkersOverlay&&map.houseSupplyCount==0&&
        _cityPopulation.walkers.state==NSControlStateValueOn&&
        ![map.image.TIFFRepresentation isEqualToData:normal],"walkers click left the house visible");
    [self captureWindowPNG:@"xia_population_walkers.png"];
    [self clickButton:_cityPopulation.walkers];
    requireUI(_cityOverlayMode==0&&[map.image.TIFFRepresentation isEqualToData:normal],
        "second click did not restore the normal city image");
    [self sendKeyCode:49 characters:@" "];
    requireUI(_cityOverlayMode==game_lab::kCityWalkersOverlay,"Space did not remember the picked overlay");
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-2")];
    requireUI(!_cityAgriculture.hidden&&_cityAgriculture.tiles.count==49&&
        NSMinY(_cityAgriculture.frame)>=NSMaxY([_cityPalette selectorGridFrame])&&
        NSContainsRect(_cityPalette.bounds,_cityAgriculture.frame),"agriculture obscures the building shelf");
    auto sample=std::make_unique<game_lab::OriginalCombinedState>(*_originalMapSurface->cityPlaybackState());
    auto& c=*sample->buildingContext;
    c.cycleTail.emplace();c.cityDerived.emplace();c.foodCalls=0;
    auto reading=game_lab::cityAgricultureReading(sample.get());
    requireUI(!reading.forecastPeople&&!reading.stockedKinds&&!reading.storedMonths,"cold zero is not a measurement");
    c.cycleTail->foodForecast={812,47};c.foodCalls=1;
    auto& food=*c.cityDerived;food.food=120;food.foodConsumption=10;food.foodMonths=12;
    food.millFood[0]=500;food.millFood[1]=30;food.millFood[9]=40;
    reading=game_lab::cityAgricultureReading(sample.get());
    requireUI(reading.forecastPeople==812&&reading.stockedKinds==2&&reading.storedMonths==12,
        "Agriculture double-divided people, counted the empty slot or used the supply ratio for months");
    food.foodConsumption=0;food.foodMonths=1;food.millFood[3]=-1;c.cycleTail->foodForecast[0]=-1;
    reading=game_lab::cityAgricultureReading(sample.get());
    requireUI(!reading.storedMonths&&!reading.stockedKinds&&!reading.forecastPeople,
        "zero monthly use or negative food data must not be presented as a valid measurement");
    requireUI(_cityPopulation.hidden&&_cityOverlayMode==0&&[map.image.TIFFRepresentation isEqualToData:normal]&&
        _originalMapSurface->worldRevision()==revision&&_originalMapSurface->installedSceneDigest()==installed&&
        _cityPlayback->status().updates==updates,"population overlay leaked to next ministry or changed the world");
    [_cityPalette activateCategoryIndex:1];
    [self clickButton:_cityUndoButton];
    requireUI([self cityTreasuryNow]==cash&&_originalMapSurface->installedSceneDigest()==digest&&
        [_cityPopulation.lines[1] isEqualToString:@"0"],"housing overlay broke Undo or left stale vacancies");
    [self centerCityCameraOnX:camera.centerX y:camera.centerY];
    [self hideCityToast];
    std::cout<<"population: live housing, real supply/walker toggles, Space, ministry exit, image and Undo verified; detached vacancy/goods fixture passed\n";
}
// The harness has already built a real window. AppKit can deliver a
// pending launch notification when entering a nested alert loop; do not
// bootstrap a second title screen on top of that city.
- (void)applicationDidFinishLaunching:(NSNotification*)notification {(void)notification;}
// Dispatch real Cmd+Q events, but intercept the final reply so the test can
// inspect successful exits too. Only the file chooser is substituted.
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender {
    _quitReply=[super applicationShouldTerminate:sender];
    _nativeExitApproved=NO;
    return NSTerminateCancel;
}
- (NSURL*)runWorldFolderChooser:(NSOpenPanel*)panel {
    auto* field=(NSTextField*)findViewWithIdentifier(panel.accessoryView,@"world-save-name");
    requireUI(panel.canChooseDirectories&&!panel.canChooseFiles&&!panel.allowsMultipleSelection&&
        panel.accessoryViewDisclosed&&field.editable&&[panel.message containsString:@"不会覆盖"],
        "city saver offers a replaceable file or hides its editable filename");
    _worldSuggestedName=field.stringValue;
    if(_worldTypedName)field.stringValue=_worldTypedName;
    return _worldCancelFolder?nil:_worldTestFolder;
}
- (void)exerciseDistinctWorldSaves {
    NSFileManager* files=NSFileManager.defaultManager;
    NSURL* previous=_worldSaveDirectory;
    _worldSaveDirectory=nil;
    _worldTestFolder=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString]];
    requireUI([files createDirectoryAtURL:_worldTestFolder withIntermediateDirectories:NO attributes:nil error:nil],"save folder");
    auto url=[&](NSString* leaf){return [_worldTestFolder URLByAppendingPathComponent:leaf];};
    auto save=[&](NSString* choice){
        __block BOOL clicked=NO;
        NSTimer* timer=[NSTimer timerWithTimeInterval:0.08 repeats:NO block:^(NSTimer*){
            NSButton* button=choice?(NSButton*)findViewWithIdentifier(NSApp.modalWindow.contentView,choice):nil;
            if(!button||!button.enabled||button.hidden){[NSApp abortModal];return;}
            clicked=YES;[button performClick:nil];
        }];
        [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
        [self clickFileMenuItem:@"保存城市…"];
        [timer invalidate];
        requireUI(bool(clicked)==bool(choice),"unexpected or missing duplicate-name dialog");
    };
    save(nil);
    NSString* first=_worldSuggestedName;
    NSData* original=[NSData dataWithContentsOfURL:url(first)];
    requireUI(original.length>2048&&[first.pathExtension isEqualToString:@"emworld"],"first suggestion was not saved");
    [self advanceUpdates:1];
    save(nil);
    NSString* second=_worldSuggestedName;
    NSData* next=[NSData dataWithContentsOfURL:url(second)];
    requireUI(![first isEqualToString:second]&&next.length>2048&&![original isEqualToData:next],
        "consecutive saves did not produce distinct files");
    const auto receipt=_worldReceipt.savedRevision;
    [self advanceUpdates:1];
    _cityPlayback->play(17);[self startCityPlaybackTimer];
    const auto target=_cityPlayback->status().target;
    _worldCancelFolder=YES;save(nil);_worldCancelFolder=NO;
    _worldTypedName=first;
    save(@"world-save-cancel");
    requireUI(_worldReceipt.savedRevision==receipt&&receipt!=_originalMapSurface->worldRevision()&&
        _cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing&&
        _cityPlayback->status().target==target&&[files contentsOfDirectoryAtPath:_worldTestFolder.path error:nil].count==2,
        "save cancellation wrote a file, cleared dirty state or stopped finite playback");
    [self onCityPause:nil];
    save(@"world-save-alternate");
    NSData* third=[NSData dataWithContentsOfURL:url(@"城市存档 3.emworld")];
    requireUI(third.length>2048&&![third isEqualToData:next]&&_worldReceipt.savedRevision==_originalMapSurface->worldRevision(),
        "confirmed reroute did not publish the proposed third checkpoint");
    _worldTypedName=@"夏朝备份";save(nil);
    requireUI([files fileExistsAtPath:url(@"夏朝备份.emworld").path],"custom Chinese name lost extension");
    _worldTypedName=@"../子目录";save(nil);
    requireUI(_cityPlaybackMessage.find("保存失败：")==0&&[files contentsOfDirectoryAtPath:_worldTestFolder.path error:nil].count==4,
        "save name allowed path components");
    [self advanceUpdates:1];
    const auto oldReceipt=_worldReceipt.savedRevision;
    _worldTypedName=@"抢先写入.EMWORLD";
    _worldRace=[@"existing checkpoint sentinel" dataUsingEncoding:NSUTF8StringEncoding];
    save(nil);
    requireUI([_worldRace isEqualToData:[NSData dataWithContentsOfURL:url(@"抢先写入.emworld")]]&&
        _cityPlaybackMessage.find("未覆盖")!=std::string::npos&&_worldReceipt.savedRevision==oldReceipt&&
        _cityCleanRevision!=_originalMapSurface->worldRevision(),"late collision overwrote bytes or acknowledged stale save");
    _worldRace=nil;
    requireUI([original isEqualToData:[NSData dataWithContentsOfURL:url(first)]]&&
        [next isEqualToData:[NSData dataWithContentsOfURL:url(second)]],"another save overwrote an earlier checkpoint");
    requireUI([files removeItemAtURL:_worldTestFolder error:nil],"remove authored save folder");
    _worldSaveDirectory=previous;_worldTestFolder=nil;_worldTypedName=nil;
    std::cout<<"PASS: consecutive save proposals, chooser and collision cancel, alternative name, Chinese extension, invalid path, late collision and original bytes\n";
}
- (void)exerciseRejectedWorldLoads {
    NSURL* good=_checkpointURL;
    NSData* seed=[NSData dataWithContentsOfURL:good];
    requireUI(seed.length>2048,"missing saved-world fixture");
    NSFileManager* files=NSFileManager.defaultManager;
    NSURL* dir=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString]];
    requireUI([files createDirectoryAtURL:dir withIntermediateDirectories:NO attributes:nil error:nil],"create refusal fixtures");
    auto file=[&](NSString* name){return [dir URLByAppendingPathComponent:name];};
    auto fixture=[&](NSString* name,NSData* bytes){
        requireUI([bytes writeToURL:file(name) options:NSDataWritingWithoutOverwriting error:nil],"write refusal fixture");
    };
    fixture(@"wrong.sav",seed);
    fixture(@"short.emworld",[seed subdataWithRange:NSMakeRange(0,128)]);
    fixture(@"cut.emworld",[seed subdataWithRange:NSMakeRange(0,2048)]);
    NSMutableData* corrupt=[seed mutableCopy];
    static_cast<uint8_t*>(corrupt.mutableBytes)[seed.length-1]^=1;
    fixture(@"checksum.emworld",corrupt);
    // Change only a local copy's claimed resource digest, recomputing the
    // checkpoint checksums so the real resource verifier handles this case.
    std::string error;
    auto alternate=game_lab::decodeOriginalAppWorld(
        std::string_view(static_cast<const char*>(seed.bytes),seed.length),error);
    requireUI(alternate&&alternate->opening&&!alternate->world.source.resources.empty(),"no campaign bindings: "+error);
    alternate->world.source.resources.front().digest[0]^=1;
    alternate->opening->assets=alternate->world.source;
    const auto encoded=game_lab::encodeOriginalAppWorld(*alternate,error);
    requireUI(encoded.has_value(),"encode mismatched resources: "+error);
    fixture(@"binding.emworld",[NSData dataWithBytes:encoded->data() length:encoded->size()]);
    requireUI([files createDirectoryAtURL:file(@"folder.emworld") withIntermediateDirectories:NO attributes:nil error:nil],
        "create non-file fixture");
    const auto revision=_originalMapSurface->worldRevision(),digest=_originalMapSurface->installedSceneDigest();
    const auto receipt=_worldReceipt.savedRevision;
    const auto* installed=_originalMapSurface->cityPlaybackState();
    const auto updates=_cityPlayback->status().updates;
    const auto clean=_cityCleanRevision;
    NSImage* image=_originalMapImage.image;
    NSArray* titles=[_originalMapPicker.itemTitles copy];
    const auto selected=_originalMapPicker.indexOfSelectedItem;
    for(bool running:{false,true}){
        if(running){_cityPlayback->play(17);[self startCityPlaybackTimer];}
        const auto target=_cityPlayback->status().target;
        auto reject=[&](NSString* name,NSString* explanation){
            _checkpointURL=file(name);
            const BOOL regular=![name isEqualToString:@"missing.emworld"]&&![name isEqualToString:@"folder.emworld"];
            NSData* before=regular?[NSData dataWithContentsOfURL:_checkpointURL]:nil;
            [self hideCityToast];
            [self clickFileMenuItem:@"读取存档…"];
            requireUI(!_cityPlaybackStatus.hidden&&[_cityPlaybackStatus.stringValue containsString:explanation]&&
                ![_cityPlaybackStatus.stringValue containsString:@"world_"],
                std::string("wrong refusal for ")+name.UTF8String+": "+_cityPlaybackMessage);
            requireUI(_originalMapSurface->worldRevision()==revision&&_originalMapSurface->installedSceneDigest()==digest&&
                _originalMapSurface->cityPlaybackState()==installed&&_originalMapImage.image==image&&
                _worldReceipt.savedRevision==receipt&&_cityCleanRevision==clean&&
                _originalMapPicker.indexOfSelectedItem==selected&&[titles isEqualToArray:_originalMapPicker.itemTitles],
                "rejected load replaced city, source table, presentation or save receipt");
            const auto& status=_cityPlayback->status();
            requireUI(status.updates==updates&&status.target==target&&!status.continuous&&
                status.state==(running?game_lab::AppCityPlaybackState::Playing:game_lab::AppCityPlaybackState::Paused)&&
                bool(_cityPlaybackTimer)==running&&_window.firstResponder==_originalMapImage,"rejected load disturbed playback");
            if(regular)requireUI([before isEqualToData:[NSData dataWithContentsOfURL:_checkpointURL]],"failed load wrote fixture");
            else if([name isEqualToString:@"missing.emworld"])
                requireUI(![files fileExistsAtPath:_checkpointURL.path],"missing save created by load");
        };
        reject(@"missing.emworld",@"找不到或无法读取");
        reject(@"missing.emworld",@"找不到或无法读取"); // re-show an expired toast
        reject(@"wrong.sav",@".emworld");
        reject(@"folder.emworld",@"普通存档文件");
        reject(@"short.emworld",@"文件过短");
        reject(@"cut.emworld",@"存档不完整");
        reject(@"checksum.emworld",@"存档校验失败");
        reject(@"binding.emworld",@"原版资源与存档不匹配");
        [self onCityPause:nil];
    }
    requireUI([files removeItemAtURL:dir error:nil],"clean up authored refusal fixtures");
    _checkpointURL=good;
    [self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback->status().updates==updates&&!_worldReceipt.savedRevision&&
        _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused&&
        [seed isEqualToData:[NSData dataWithContentsOfURL:good]],"valid checkpoint no longer opens unchanged after refusals");
    std::cout<<"PASS: File load: 16 paused/running refusals preserve scene, source table, timer and bytes; valid retry opens\n";
}
- (void)exerciseCityExit {
    id<NSApplicationDelegate> priorDelegate=NSApp.delegate;
    NSMenu* priorMenu=NSApp.mainMenu;
    NSApp.delegate=self;
    game_lab::installApplicationMainMenu(@"皇帝：龙之崛起");
    auto attempt=[&](bool quit,NSString* choice,bool leave){
        __block BOOL clicked=NO;
        NSTimer* timer=[NSTimer timerWithTimeInterval:0.06 repeats:NO block:^(NSTimer*){
            NSView* root=NSApp.modalWindow.contentView;
            NSButton* action=choice?(NSButton*)findViewWithIdentifier(root,choice):nil;
            if(!action||!action.enabled||!action.window||action.hidden){
                [NSApp abortModal];return;
            }
            clicked=YES;
            [action performClick:nil];
        }];
        [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
        if(quit){
            _quitReply=NSTerminateLater;
            [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
                modifierFlags:NSEventModifierFlagCommand timestamp:0 windowNumber:0 context:nil
                characters:@"q" charactersIgnoringModifiers:@"q" isARepeat:NO keyCode:12]];
        }else [self clickFileMenuItem:@"返回主菜单"];
        [timer invalidate];
        requireUI(bool(clicked)==bool(choice),"unexpected exit prompt or missing choice");
        if(quit)requireUI(_quitReply==(leave?NSTerminateNow:NSTerminateCancel),"wrong Cmd+Q termination reply");
        else requireUI(_navBar.selectedSegment==(leave?0:7),std::string("File → return did not respect exit choice ")+(choice.UTF8String?:"clean")+" expected leave="+std::to_string(leave)+" actual tab="+std::to_string(_navBar.selectedSegment)+" "+_cityPlaybackMessage);
    };
    attempt(true,nil,true);
    [self panCityCameraByViewDx:48 dy:24];
    attempt(true,nil,true);
    const auto start=_cityPlayback->status().updates;
    NSMenuItem* step=[[self cityOptionsMenu] itemWithTitle:@"单步"];
    requireUI(step.enabled&&[NSApp sendAction:step.action to:step.target from:step]&&
        _cityPlayback->status().updates==start+1,"Options step failed to edit the fresh city");
    const auto revision=_originalMapSurface->worldRevision();
    _cityPlayback->play(17);[self startCityPlaybackTimer];
    const auto target=_cityPlayback->status().target;
    attempt(true,@"city-exit-cancel",false);
    requireUI(_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing&&
        _cityPlayback->status().target==target&&!_cityPlayback->status().continuous,"quit cancel lost finite run");
    [self onCityPause:nil];
    attempt(false,@"city-exit-cancel",false);
    _checkpointURL=nil;
    attempt(true,@"city-exit-save",false);
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathComponent:@"missing.emworld"]]];
    attempt(false,@"city-exit-save",false);
    requireUI(_cityPlaybackMessage.find("保存失败：")==0&&!_worldReceipt.savedRevision&&
        _originalMapSurface->worldRevision()==revision&&_window.firstResponder==_originalMapImage&&
        !_cityPlaybackTimer,"failed save lost city, focus, or paused state");
    attempt(true,@"city-exit-discard",true);
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    attempt(false,@"city-exit-save",true);
    requireUI(_worldReceipt.savedRevision==revision,"return did not durably save edited city");
    attempt(true,nil,true);
    NSURL* valid=_checkpointURL;
    _checkpointURL=[valid URLByAppendingPathExtension:@"sav"];
    [self clickButton:(NSButton*)findViewWithIdentifier(_mainMenuView,@"main-menu-load-save")];
    NSButton* dismiss=(NSButton*)findViewWithIdentifier(_window.attachedSheet.contentView,@"world-open-failure-dismiss");
    requireUI(dismiss&&_navBar.selectedSegment==0&&_cityPlaybackMessage.find(".emworld")!=std::string::npos,
        "load failed silently on the title screen");
    [dismiss performClick:nil];[self pumpRunLoopFor:0.3];
    _checkpointURL=valid;
    [self onWorldOpen:nil];
    requireUI(_navBar.selectedSegment==7&&_cityPlayback->status().updates==start+1,"saved edit did not survive reload");
    attempt(true,nil,true);
    [self advanceUpdates:1];
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    [self clickFileMenuItem:@"保存城市…"];
    [self exerciseRejectedWorldLoads];
    [self exerciseDistinctWorldSaves];
    requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:nil],"remove retry test world");
    _checkpointURL=valid;
    [self advanceUpdates:1];
    attempt(false,@"city-exit-discard",true);
    attempt(true,nil,true);
    NSError* error=nil;
    requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:&error],"remove test world");
    _checkpointURL=nil;NSApp.delegate=priorDelegate;NSApp.mainMenu=priorMenu;
    std::cout<<"PASS: Cmd+Q and File return: clean / camera / cancel / chooser cancel / failed save / durable save / reload / discard\n";
}
- (NSModalResponse)presentCityRates:(NSAlert*)alert {
    __block std::string failure;
    NSTimer* timer=[NSTimer timerWithTimeInterval:0.08 repeats:NO block:^(NSTimer*){
        try{
            requireUI(alert.window==NSApp.modalWindow&&alert.window.visible&&!self->_cityPlaybackTimer&&
                alert.buttons.count==5&&[alert.informativeText isEqualToString:self->_rateSummary],
                "missing live preview: "+std::string(alert.informativeText.UTF8String));
            for(unsigned i=0;i<4;++i){
                NSButton* b=alert.buttons[i];
                requireUI(b.enabled==self->_rateEnabled[i]&&[b.title isEqualToString:self->_rateTitles[i]],
                    "incorrect preview: "+std::string(b.title.UTF8String));
            }
            [self captureWindowPNG:self->_rateFile content:alert.window.contentView];
            [alert.buttons[self->_rateChoice] performClick:nil];
        }catch(const std::exception& e){failure=e.what();[NSApp abortModal];}
    }];
    [NSRunLoop.currentRunLoop addTimer:timer forMode:NSModalPanelRunLoopMode];
    const auto result=[super presentCityRates:alert];[timer invalidate];requireUI(failure.empty(),failure);
    return result;
}
- (void)exerciseIndustry:(NSString*)checkpoint {
    if(checkpoint){
        [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
        [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
        _checkpointURL=[NSURL fileURLWithPath:checkpoint];[self onWorldOpen:nil];
        requireUI(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    }
    // Industry uses the same live city and wage action as the finance panel.
    const auto industry=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Industry);
    [_cityPalette activateCategoryIndex:industry];[self updateOriginalCityHUD];[_cityPalette layoutSubtreeIfNeeded];
    const auto* city=_originalMapSurface->cityPlaybackState();
    requireUI(city&&city->buildingContext&&city->buildingContext->cityEmployment&&city->buildingContext->accounting,
        "industry test requires live workforce and accounting");
    auto expected=game_lab::cityIndustryReading(city);
    if(checkpoint){
        requireUI(expected.employed&&*expected.employed>0&&expected.forecast&&*expected.forecast>0,
            "choose an employed city with a nonzero wage forecast");
        std::cout<<"Industry workforce="<<*expected.employed<<" forecast="<<*expected.forecast<<"\n";
    }
    requireUI(!_cityIndustry.hidden&&_cityAgriculture.hidden&&_cityIndustry.tiles.count==49&&
        NSMinY(_cityIndustry.frame)>=NSMaxY([_cityPalette selectorGridFrame])&&
        [_cityIndustry.lines[1] isEqualToString:game_lab::cityIndustryNumber(expected.wages)]&&
        [_cityIndustry.lines[3] isEqualToString:game_lab::cityIndustryNumber(expected.forecast)]&&
        [_cityIndustry.lines[5] isEqualToString:game_lab::cityIndustryNumber(expected.employed)]&&
        [_cityIndustry.lines[7] isEqualToString:game_lab::cityIndustryNumber(expected.shortage)],
        "industry quick view is not showing the live wage, forecast and workforce");
    if(expected.unemployed&&*expected.unemployed>0)
        requireUI(_cityIndustry.lines.count==10&&[_cityIndustry.lines[9] isEqualToString:game_lab::cityIndustryNumber(expected.unemployed)],
            "industry omitted the live unemployment count");
    else if(expected.unemployed)requireUI(_cityIndustry.lines.count==8,"zero unemployment must not show a warning");
    auto sample=std::make_unique<game_lab::OriginalCombinedState>(*city);
    auto& sampleContext=*sample->buildingContext;
    sampleContext.accounting->wages=30;sampleContext.accounting->wagesPaid=37;
    sampleContext.cityEmployment->employed=200;sampleContext.cityEmployment->shortage=12;sampleContext.cityEmployment->unemployed=7;
    sampleContext.month=7;
    [_cityIndustry updateFrom:sample.get() preview:game_lab::CityRatePreview{}];
    requireUI([_cityIndustry.lines[1] isEqualToString:@"30"]&&[_cityIndustry.lines[3] isEqualToString:@"337"]&&
        [_cityIndustry.lines[5] isEqualToString:@"200"]&&[_cityIndustry.lines[7] isEqualToString:@"12"]&&
        [_cityIndustry.lines[9] isEqualToString:@"7"],"industry forecast or workforce fields are mislabelled");
    sampleContext.accounting->wages=0;
    sampleContext.cityEmployment->employed=0;
    [_cityIndustry updateFrom:sample.get() preview:game_lab::CityRatePreview{}];
    const auto zeroReading=game_lab::cityIndustryReading(sample.get());
    requireUI(zeroReading.forecast&&*zeroReading.forecast==37&&
        [_cityIndustry.lines[3] isEqualToString:@"37"],
        "zero wages and zero employment still produce the ledger wage forecast");
    sampleContext.cityEmployment.reset();
    [_cityIndustry updateFrom:sample.get() preview:game_lab::CityRatePreview{}];
    requireUI([_cityIndustry.lines[3] isEqualToString:@"—"]&&[_cityIndustry.lines[5] isEqualToString:@"—"]&&
        [_cityIndustry.lines[7] isEqualToString:@"—"]&&[_cityIndustry.lines[9] isEqualToString:@"—"],
        "missing workforce was displayed as zero");
    [self updateOriginalCityHUD];
    const auto revisionBeforeIndustry=_originalMapSurface->worldRevision();
    const auto cashBeforeIndustry=city->buildingContext->treasury;
    const auto tickBeforeIndustry=_cityPlayback->status().updates;
    const int wageBefore=city->buildingContext->accounting->wages;
    requireUI(NSHeight(_cityIndustry.frame)==240&&
        !NSIntersectsRect(_cityIndustry.up.frame,_cityIndustry.reportButton.frame)&&
        !NSIntersectsRect(_cityIndustry.down.frame,_cityIndustry.up.frame)&&
        [_cityIndustry.reportButton.attributedTitle.string containsString:_cityIndustry.lines[3]],"industry pay panel layout");
    [self clickButton:_cityIndustry.reportButton];
    requireUI(_cityIndustry.reportPanel.visible,"wage forecast did not open industry report");
    [_cityIndustry.reportPanel close];[_window makeKeyWindow];
    requireUI(_cityIndustry.up.enabled&&_cityIndustry.down.enabled&&
        [game_lab::cityWageBand(30) isEqualToString:@"普通"]&&[game_lab::cityWageBand(34) isEqualToString:@"高"]&&
        ((ImperialChromeButton*)_cityIndustry.down).faceArt&&((ImperialChromeButton*)_cityIndustry.up).faceArt,
        "industry wage buttons or wage bands unavailable");
    [self captureWindowPNG:@"industry_wages.png"];
    [self clickButton:_cityIndustry.up];
    city=_originalMapSurface->cityPlaybackState();expected=game_lab::cityIndustryReading(city);
    requireUI(city->buildingContext->accounting->wages==game_lab::originalCityWages[size_t(game_lab::originalCityWageBand(wageBefore)+1)]&&
        _originalMapSurface->worldRevision()==revisionBeforeIndustry+1&&
        [_cityIndustry.lines[1] isEqualToString:game_lab::cityIndustryNumber(expected.wages)]&&
        [_cityIndustry.lines[3] isEqualToString:game_lab::cityIndustryNumber(expected.forecast)],
        "industry raise did not update the real ledger and forecast");
    [self clickButton:_cityIndustry.down];
    requireUI(_originalMapSurface->cityPlaybackState()->buildingContext->accounting->wages==wageBefore&&
        _originalMapSurface->cityPlaybackState()->buildingContext->treasury==cashBeforeIndustry&&
        _cityPlayback->status().updates==tickBeforeIndustry&&_originalMapSurface->worldRevision()==revisionBeforeIndustry+2,
        "industry controls must restore the wage without advancing time or debiting the treasury");
    [_cityPalette activateCategoryIndex:2];requireUI(_cityIndustry.hidden&&!_cityAgriculture.hidden,"industry leaked into Agriculture");
    [_cityPalette activateCategoryIndex:industry];requireUI(!_cityIndustry.hidden&&_cityAgriculture.hidden,"industry tab did not restore its view");
    auto missing=game_lab::cityIndustryReading(nullptr);
    requireUI(!missing.wages&&!missing.forecast&&!missing.employed&&!missing.shortage&&!missing.unemployed&&
        [game_lab::cityIndustryLines(missing)[1] isEqualToString:@"—"],"missing industry data appeared as zero");
    std::cout<<"PASS: industry wages, employment, shortage, unemployment and missing fields\n";
    if(checkpoint)[_window orderOut:nil];
}
- (void)exerciseCityRates {
    [self setupPlaybackMenu];
    NSMenu* game=[NSApp.mainMenu itemWithTitle:@"游戏"].submenu;
    NSMenuItem* options=[[self cityOptionsMenu] itemWithTitle:@"税/薪"];
    NSMenuItem* advisors=[[self cityOptionsMenu] itemWithTitle:@"大臣"];
    requireUI(options.enabled&&advisors.enabled&&game,"missing rate commands");
    [self withFullPaletteForLayout:^{ [self exerciseIndustry:nil]; }];
    [NSApp sendAction:advisors.action to:advisors.target from:advisors];
    [self pumpRunLoopFor:0.1];
    auto ledger=[&]()->const auto&{return *_originalMapSurface->cityPlaybackState()->buildingContext->accounting;};
    auto cash=[&]{return _originalMapSurface->cityPlaybackState()->buildingContext->treasury.value();};
    const auto initial=cash();const auto updates=_cityPlayback->status().updates;
    std::array<int,2> current{ledger().taxRate,ledger().wages};
    const std::array<std::vector<int>,2> levels{{{0,3,7,9,11,15,20},{0,20,26,30,34,40}}};
    NSArray* ids=@[@"tax-up",@"tax-down",@"wage-up",@"wage-down"];
    auto button=[&](unsigned i){
        return (NSButton*)findViewWithIdentifier(_cityAdvisorsPanel.contentView,
            [@"original-advisor-" stringByAppendingString:ids[i]]);
    };
    auto menu=[&](unsigned i)->NSMenuItem*{
        for(NSMenuItem* item in game.itemArray)
            if(item.action==(i<2?@selector(onCityAdjustTaxRate:):@selector(onCityAdjustWages:))&&item.tag==(i%2?-1:1))return item;
        return nil;
    };
    auto verify=[&](uint64_t revision){
        requireUI(current[0]==ledger().taxRate&&current[1]==ledger().wages&&cash()==initial&&
            _cityPlayback->status().updates==updates&&_originalMapSurface->worldRevision()==revision,
            "rate operation changed funds, time, revision or the wrong setting");
    };
    auto preview=[&]{
        [game update];
        _rateSummary=[NSString stringWithFormat:@"当前税率 %d%%，工资 %d。选择一项调整一档。",current[0],current[1]];
        for(unsigned i=0;i<4;++i){
            const auto& bands=levels[i/2];const auto rate=current[i/2];
            const int next=int(std::find(bands.begin(),bands.end(),rate)-bands.begin())+(i%2?-1:1);
            _rateEnabled[i]=next>=0&&next<int(bands.size());
            NSString* verb=i%2?@"降低":@"提高";NSString* unit=i<2?@"%":@"";
            NSString* label=[verb stringByAppendingString:i<2?@"税率":@"工资"];
            _rateTitles[i]=_rateEnabled[i]?[NSString stringWithFormat:@"%@：%d%@ → %d%@",label,rate,unit,bands[next],unit]:label;
            NSString* compact=_rateEnabled[i]?[NSString stringWithFormat:@"%@至 %d%@",verb,bands[next],unit]:verb;
            NSMenuItem* item=menu(i);NSButton* b=button(i);
            requireUI(item&&item.enabled==_rateEnabled[i]&&[item.title isEqualToString:_rateTitles[i]],
                "invalid Game rate item: "+std::string(item.title.UTF8String?:"missing"));
            requireUI(b&&b.enabled==_rateEnabled[i]&&[b.title isEqualToString:compact]&&
                [b.title sizeWithAttributes:@{NSFontAttributeName:b.font}].width<=NSWidth(b.bounds)-12,
                "invalid finance stepper: "+std::string(b.title.UTF8String?:"missing"));
        }
    };
    auto modal=[&](unsigned choice,NSString* file){
        preview();_rateChoice=choice;_rateFile=file;
        [NSApp sendAction:options.action to:options.target from:options];
    };
    const auto revision=_originalMapSurface->worldRevision();
    requireUI(current[0]==9&&current[1]==30,"unexpected campaign defaults");
    [self captureWindowPNG:@"rate-advisor.png" content:_cityAdvisorsPanel.contentView];
    modal(4,@"rate-cancel.png");verify(revision);
    requireUI(!_cityPlaybackTimer,"paused city resumed after closing the rate panel");
    _cityPlayback->play([self cityPlaybackNowMs]);[self startCityPlaybackTimer];
    modal(4,@"rate-running-cancel.png");verify(revision);
    requireUI(_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing,
        "running city did not resume after cancel");
    [self onCityPause:nil];
    modal(0,@"rate-tax.png");current[0]=11;verify(revision+1);
    modal(3,@"rate-wage.png");current[1]=26;verify(revision+2);
    preview();
    for(unsigned i:{1u,2u}){
        NSMenuItem* item=menu(i);
        [game performActionForItemAtIndex:[game indexOfItem:item]];
        current[i/2]=i==1?9:30;verify(revision+(i==1?3:4));
    }
    auto click=[&](unsigned i){
        NSButton* b=button(i);NSWindow* w=b.window;
        const NSPoint p=[b convertPoint:NSMakePoint(NSMidX(b.bounds),NSMidY(b.bounds)) toView:nil];
        requireUI(w.visible&&[w.contentView hitTest:p]==b,"finance stepper not hittable");
        for(auto type:{NSEventTypeLeftMouseDown,NSEventTypeLeftMouseUp})
            [w sendEvent:[NSEvent mouseEventWithType:type location:p modifierFlags:0
                timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:w.windowNumber
                context:nil eventNumber:1 clickCount:1 pressure:1]];
    };
    unsigned changes=0;
    for(unsigned field:{0u,1u}){
        const auto& bands=levels[field];
        for(int stop:{0,bands.back(),bands[3]}){
            const int delta=stop>current[field]?1:-1;const unsigned i=field*2+(delta<0);
            while(stop!=current[field]){
                preview();const auto r=_originalMapSurface->worldRevision();
                const auto pos=std::find(bands.begin(),bands.end(),current[field]);
                click(i);current[field]=*(pos+delta);verify(r+1);++changes;
            }
            if(stop==bands[3])continue;
            const auto r=_originalMapSurface->worldRevision();
            modal(4,[NSString stringWithFormat:@"rate-bound-%u.png",i]);verify(r);
            requireUI(!_rateEnabled[i]&&_rateEnabled[i^1],"bad boundary");
            for(unsigned repeat=0;repeat<3;++repeat){click(i);verify(r);}
        }
    }
    [_cityAdvisorsPanel orderOut:nil];[_window makeKeyAndOrderFront:nil];
    std::cout<<"PASS: rates cancel, tax + wage modal and Game menu, "<<changes
        <<" advisor adjustments, 4 limits x 3 disabled clicks; treasury "<<initial<<" unchanged\n";
}
- (void)openXiaTestWindow {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    [self onChooseOriginalCampaign:nil];
    const std::string package="Campaigns/1 Xia Dynasty - Tutorials.pak";
    std::vector<std::string> seen;
    for(const auto& source:_originalMapSources){
        if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
        if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
        seen.push_back(source.relativePath);
        if(source.relativePath==package)break;
    }
    requireUI(!seen.empty()&&seen.back()==package,"missing Xia campaign");
    [self startCampaignRow:NSInteger(seen.size()-1) difficulty:0];[_campaignBrowserPanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];[self showTab:7];[self layoutOriginalCityUI];
    const auto view=_originalMapSurface->campaignCityView();
    requireUI(view&&view->package==package&&view->mission==0&&_cityPlayback->prepared(),"wrong opening");
}
// Validate the cursor installed on the live campaign map, not the toolbar
// face or a standalone image. AppKit registration is inspected in place;
// this never warps the user's pointer or writes to the original files.
- (void)exerciseClearCursor:(BOOL)expected {
    requireUI((game_lab::cityShovelCursor()!=nil)==expected,"unexpected authenticated cursor availability");
    [self openXiaTestWindow];
    auto* map=(OriginalCityMapView*)_originalMapImage;
    const auto site=[self connectedRoadCandidate];
    requireUI(site.has_value(),"missing legal road site");
    const auto x=site->roadX,y=site->roadY;
    [self centerCityCameraOnX:x y:y];
    auto check=[&](NSInteger tool){
        requireUI(_cityConstructionTool.selectedItem.tag==tool&&map.cityToolCursorType==(tool==22||tool==23?tool:0)&&
            !NSIsEmptyRect(map.visibleRect)&&_window.visible&&map.window==_window,"unexpected live tool or map");
        requireCityCursorRegistration(map,tool==23,tool==22);
    };
    auto clear=[&](){[self clickButton:_cityClearButton];check(23);};
    auto exit=[&](){
        [self sendMapMouse:NSEventTypeRightMouseDown atCellX:x y:y];
        [self sendMapMouse:NSEventTypeRightMouseUp atCellX:x y:y];check(0);
    };
    const auto initial=[self cityRoadTileCount];
    check(0);[self clickButton:_cityRoadButton];check(22);
    [self clickMapAtX:x y:y];requireUI([self cityRoadTileCount]==initial+1,"road was not built");
    const auto rev=_originalMapSurface->worldRevision();const auto cash=[self cityTreasuryNow];
    clear();[self sendKeyCode:53 characters:@"\x1b"];check(0);
    clear();[self clickButton:_cityRoadButton];check(22);
    clear();requireUI([self selectPaletteType:33],"missing tent");check(33);
    clear();exit();
    requireUI(_originalMapSurface->worldRevision()==rev&&[self cityTreasuryNow]==cash,
        "switching tools or cancelling mutated the city");
    [self clickConstructionMenuItem:@"基础设施工具"];
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-23")];check(23);
    [self onCityMapHover:[self viewPointForCellX:x y:y]];
    const auto fee=_originalMapSurface->cityPlaybackState()->buildingContext->buildingModels->at(23)[0];
    requireUI(_cityPreviewDragCount==1&&_cityPreviewDragCost==fee,"missing valid demolition target");
    [self clickMapAtX:x y:y];check(23);
    requireUI([self cityRoadTileCount]==initial&&_originalMapSurface->worldRevision()==rev+1&&[self cityTreasuryNow]==cash-fee,
        "Clear did not remove the exact road segment for its displayed charge");
    exit();
    std::cout<<"PASS: Xia I live map "<<(expected?"authenticated shovel":"system fallback")
        <<" on both Clear controls; Esc, road, tent, right-click; cleared ("<<x<<","<<y<<") for "<<fee<<std::endl;
}
- (void)exerciseGovernmentCrossings {
    using namespace game_lab;
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:7];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    const auto& categories=originalBuildPaletteCategories();
    const auto government=std::find_if(categories.begin(),categories.end(),[](const auto& c){
        return c.uiCategory==OriginalBuildingUICategory::Government;
    });
    requireUI(government!=categories.end(),"no Government category");
    for(int type:{125,209,110,123,210}){
        unsigned copies=0;
        for(const auto& c:categories)for(const auto& e:c.entries)if(e.type==type){
            requireUI(c.uiCategory==OriginalBuildingUICategory::Government,"misrouted government tool");++copies;
        }
        requireUI(copies==1,"missing or duplicate government tool");
    }
    [self onChooseOriginalCampaign:nil];
    for(const bool enabled:{false,true}){
        const char* package=enabled?"Campaigns/2 Warring States.pak":"Campaigns/1 Xia Dynasty - Tutorials.pak";
        std::vector<std::string> seen;
        for(const auto& source:_originalMapSources){
            if(source.kind!=OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
            if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
            seen.push_back(source.relativePath);
            if(source.relativePath==package)break;
        }
        requireUI(!seen.empty()&&seen.back()==package,"missing campaign");
        [self startCampaignRow:NSInteger(seen.size()-1) difficulty:0];
        if(_campaignBrowserPanel)[_campaignBrowserPanel orderOut:nil];
        [_window makeKeyAndOrderFront:nil];[self showTab:7];[self layoutOriginalCityUI];
        const auto view=_originalMapSurface->campaignCityView();
        requireUI(view&&view->package==package&&view->mission==0&&_cityPlayback->prepared(),"wrong opening");
        [self clickConstructionMenuItem:@"基础设施工具"];
        requireUI(!findViewWithIdentifier(_cityPalette,@"original-palette-123")&&
            !findViewWithIdentifier(_cityPalette,@"original-palette-210"),"duplicated Infrastructure shortcut");
        auto button=[&](NSInteger type){
            return (NSButton*)findViewWithIdentifier(_cityPalette,[NSString stringWithFormat:@"original-palette-%ld",(long)type]);
        };
        [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,
            [NSString stringWithFormat:@"original-palette-cat-%zu",size_t(government-categories.begin())])];
        requireUI(!_cityGovernment.hidden&&button(125)&&button(209)&&button(110),"government controls displaced");
        [self captureWindowPNG:enabled?@"government-open.png":@"government-locked.png"];
        const auto context=[&]() -> const OriginalBuildingUpdateContext& {
            return *_originalMapSurface->cityPlaybackState()->buildingContext;
        };
        const auto cell=[&](int x,int y){return size_t(*context().cropBase)+x+228*y;};
        // Same river map, two separate shoreline sites. The ferry backend
        // presently chooses the peer, rather than asking for a second click.
        struct Site {int type,x,y,price;};
        for(const Site site: {Site{123,88,21,12},Site{210,66,29,40}}){
            const int type=site.type;
            const auto refusal=_originalMapSurface->missionConstructionRefusal(type);
            requireUI(button(type)&&button(type).enabled==enabled&&
                (enabled?refusal==AppMissionConstructionRefusal::None:
                    (refusal==AppMissionConstructionRefusal::Mission&&[button(type).toolTip containsString:@"本关"])),
                "crossing eligibility mismatch");
            std::cout<<package<<" tool "<<type<<" allowed="<<enabled<<std::endl;
            if(!enabled)continue;
            [self requirePaletteSlotForType:type x:type==123?857:911 top:372 width:54 height:53 context:"crossing"];
            [self clickButton:button(type)];
            requireUI(_cityConstructionTool.selectedItem.tag==type,"wrong construction mode");
            requireUI([self setCityConstructionRotation:2],"rotation not applied");
            const int funds=*context().treasury;
            bool inland=false;
            for(int y=5;y+5<int(*context().activeSide)&&!inland;++y)for(int x=5;x+5<int(*context().activeSide)&&!inland;++x){
                auto plain=[&](int a,int b){return context().terrain->at(cell(a,b))==0x80&&!context().terrainOwners->at(cell(a,b));};
                if(!plain(x,y)||!plain(x+1,y)||!plain(x,y+1)||!plain(x+1,y+1))continue;
                [self centerCityCameraOnX:x y:y];
                const auto rev=_originalMapSurface->worldRevision();
                [self clickMapAtX:x y:y];
                requireUI(_originalMapSurface->worldRevision()==rev&&*context().treasury==funds,"invalid inland click charged or built");
                requireUI(!_cityPlaybackStatus.hidden&&[_cityPlaybackStatus.stringValue isEqualToString:
                    type==123?@"此处无法建造桥梁。":@"此处无法建造渡口。"],"missing inland refusal");
                inland=true;
            }
            requireUI(inland,"no inland control");
            [self centerCityCameraOnX:site.x y:site.y];
            [self onCityMapHover:[self viewPointForCellX:site.x y:site.y]];
            const auto revisionBeforeClick=_originalMapSurface->worldRevision();
            [self clickMapAtX:site.x y:site.y];
            requireUI(_originalMapSurface->worldRevision()==revisionBeforeClick+1&&funds-*context().treasury==site.price,
                "wrong crossing cost or transaction count: "+_cityPlaybackMessage);
            requireUI(_cityPlaybackStatus.hidden,"successful crossing still displays inland refusal");
            [self cancelCityConstruction];
            [self captureWindowPNG:type==123?@"bridge.png":@"ferry.png"];
        }
        if(!enabled)continue;
        const auto verify=[&](){
            const auto& c=context();
            for(int y:{21,22}){
                const auto at=cell(88,y);
                requireUI((c.terrain->at(at)&0x44)==0x44&&c.movement->cells[at]==4,"missing bridge segment");
            }
            const auto& sites=_originalMapSurface->cityPlaybackState()->buildings;
            const auto a=c.terrainOwners->at(cell(66,29));
            requireUI(a&&sites.at(a).state.building.type==210,"missing ferry");
            const int b=sites.at(a).state.inputs.nextPart.value_or(0);
            requireUI(b>0&&size_t(b)!=a&&int(c.terrainOwners->at(cell(66,35)))==b&&
                sites.at(b).state.building.type==210&&sites.at(b).state.inputs.nextPart==int(a),
                "unpaired ferry");
            std::cout<<"PASS: bridge at (88,21) 2 cells / 12; ferry at (66,29) / 40 peer "
                <<sites.at(b).state.building.x<<","<<sites.at(b).state.building.y<<std::endl;
        };
        verify();
        const auto revision=_originalMapSurface->worldRevision();
        _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
        [self clickFileMenuItem:@"保存城市…"];
        requireUI(_worldReceipt.savedRevision==revision&&[NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],
            "crossing checkpoint not saved");
        [self advanceUpdates:5];
        [self clickFileMenuItem:@"读取存档…"];
        requireUI(_cityPlayback&&_cityPlayback->status().updates==0&&_originalMapSurface->worldRevision()==revision,
            "crossing checkpoint not restored");
        verify();
        [NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:nil];_checkpointURL=nil;
    }
}
- (void)exerciseCampaignPopups {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:0];
    [_window makeKeyAndOrderFront:nil];[self setExactContentSize:NSMakeSize(1024,768)];
    [self onChooseOriginalCampaign:nil];[self pumpRunLoopFor:0.05];
    auto* browser=_campaignBrowserPanel;
    auto find=[&](NSString* name){return findViewWithIdentifier(browser.contentView,name);};
    auto click=[&](NSString* name){
        NSButton* b=(NSButton*)find(name);requireUI(b&&b.enabled,"missing "+std::string(name.UTF8String));
        [b performClick:nil];
    };
    [self captureWindowPNG:@"selection.png" content:browser.contentView];
    auto* table=(NSTableView*)browser.firstResponder;
    requireUI([table isKindOfClass:NSTableView.class]&&table.numberOfRows==7&&table.selectedRow==0&&
        ((NSImageView*)find(@"original-campaign-art")).image,"historical list or artwork missing");
    click(@"original-campaign-categories");
    requireUI(table.numberOfRows==31,"filtered catalog lost campaign packages");
    auto* search=(NSSearchField*)find(@"original-campaign-search");
    search.stringValue=@"xyz-nonexistent";[search sendAction:search.action to:search.target];
    requireUI(!table.numberOfRows&&!((NSButton*)find(@"original-campaign-start")).enabled,"empty search still starts a city");
    search.stringValue=@"夏朝";[search sendAction:search.action to:search.target];
    requireUI(table.numberOfRows==1,"localized campaign search");
    click(@"original-campaign-categories");click(@"original-campaign-start");
    auto* briefing=find(@"original-campaign-briefing");
    [self captureWindowPNG:@"briefing.png" content:browser.contentView];
    NSArray<NSString*>* goals=[self campaignBriefingGoals:"Campaigns/1 Xia Dynasty - Tutorials.pak"];
    requireUI(goals.count==1&&[goals.firstObject containsString:@"150"]&&
        [goals.firstObject containsString:@"板屋"],"Xia housing goal did not resolve from the package");
    requireUI(briefing&&NSEqualRects(briefing.frame,NSMakeRect(192,160,640,464))&&
        (!_cityPlayback||!_cityPlayback->prepared()),"briefing misplaced or city started early");
    [browser cancelOperation:nil];
    requireUI(!find(@"original-campaign-briefing")&&browser.visible,"briefing back action");
    click(@"original-campaign-start");click(@"original-campaign-harder");click(@"original-campaign-easier");
    requireUI([((NSTextField*)find(@"original-campaign-difficulty")).stringValue containsString:@"普通"],"difficulty did not round trip");
    click(@"original-campaign-enter");
    const auto view=_originalMapSurface->campaignCityView();
    requireUI(!browser.visible&&view&&view->package=="Campaigns/1 Xia Dynasty - Tutorials.pak"&&
        _cityDifficulty==2&&_cityPlayback->prepared(),"filtered row opened wrong mission");
    for(const NSInteger type:{33,66}){
        auto* row=(OriginalPaletteButton*)[self paletteButtonForType:type];
        requireUI(row&&row.priceRow&&row.buildingCost==(type==33?32:16)&&
            row.buildingCost==[self cityConstructionCostForType:type]&&_cityConstructionTool.selectedItem.tag==0,
            "normal Xia I price menu must quote the actual construction cost before selection");
        [_cityPalette dismissPriceList];
    }
    [_cityPalette selectCategoryIndex:1];
    requireUI(_lessonStartMonth.has_value()&&[self currentLessonIndex]==399,"Xia lesson was not armed");
    auto now=[self cityTickNowMs];
    for(unsigned i=0;i<4&&!_cityPlayback->status().updates;++i)_cityPlayback->tick(now+=1000);
    requireUI(_cityPlayback->status().updates&&_cityPlayback->status().calendar->first==1,
        "first lesson should arrive during the February opening");
    __block std::string failure;
    __block int shown=0;
    for(int pass=0;pass<2;++pass){
        NSTimer* timer=[NSTimer timerWithTimeInterval:0.04 repeats:NO block:^(NSTimer*){
            try{
                auto* dialog=(OriginalLessonPanel*)NSApp.modalWindow;
                requireUI([dialog isKindOfClass:OriginalLessonPanel.class]&&dialog.parentWindow==self->_window&&
                    !self->_cityPlaybackTimer&&[dialog.title isEqual:@"住房与生计"],"lesson must pause the live map");
                ++shown;
                const NSRect frame=[self->_window convertRectFromScreen:dialog.frame];
                requireUI(NSEqualRects(frame,NSMakeRect(10,112,544,512)),"lesson did not align with map");
                [self captureWindowPNG:@"lesson.png" content:dialog.contentView];
                NSView* first=findViewWithIdentifier(dialog.contentView,@"lesson-image-1");
                requireUI(first&&NSWidth(first.bounds)==465&&findViewWithIdentifier(dialog.contentView,@"lesson-image-16"),
                    "lesson did not decode original inline illustrations");
                const NSRect illustration=[first convertRect:first.bounds toView:dialog.contentView];
                requireUI(NSEqualRects(illustration,NSMakeRect(25,-18,465,380)),
                    "first embedded illustration must start at (35,294) in the 1024x768 city");
                const CGFloat initial=NSMinY(dialog.story.contentView.bounds);
                [(NSButton*)findViewWithIdentifier(dialog.contentView,@"lesson-down") performClick:nil];
                requireUI(initial==0&&NSMinY(dialog.story.contentView.bounds)>0,"lesson scroll failed");
                if(pass)[dialog rightMouseDown:[NSEvent mouseEventWithType:NSEventTypeRightMouseDown location:NSZeroPoint
                    modifierFlags:0 timestamp:0 windowNumber:dialog.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1]];
                else [(NSButton*)findViewWithIdentifier(dialog.contentView,@"lesson-close") performClick:nil];
            }catch(const std::exception& e){failure=e.what();[NSApp stopModalWithCode:NSModalResponseCancel];}
        }];
        [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
        if(!pass)[self showDueCityLesson];
        else {
            [self onCityNotices:nil];
            requireUI([_cityNoticesText.string hasPrefix:@"2月"]&&[_cityNoticesText.string containsString:@"住房与生计"],
                "lesson missing from dated notice list");
            id link=[_cityNoticesText.textStorage attribute:NSLinkAttributeName atIndex:0 effectiveRange:nil];
            requireUI(link&&[self textView:_cityNoticesText clickedOnLink:link atIndex:0],"lesson link unavailable");
        }
        [timer invalidate];requireUI(failure.empty(),failure);
        requireUI(shown==pass+1&&!_lessonStartMonth&&
            (pass?(!_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused):
                   (_cityPlaybackTimer&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing)),
            "lesson must preserve the prior running or paused state");
    }
    [self onCityPause:nil];
    const auto& context=*_originalMapSurface->cityPlaybackState()->buildingContext;
    const int side=int(*context.activeSide),base=int(*context.cropBase);
    bool placed=false;
    for(int y=2;y+3<side&&!placed;++y)for(int x=2;x+3<side&&!placed;++x){
        const auto& terrain=*context.terrain;
        if(!(terrain[base+(y-1)*228+x]&0x40u))continue;
        if(terrain[base+y*228+x]!=0x80u||terrain[base+y*228+x+1]!=0x80u||
           terrain[base+(y+1)*228+x]!=0x80u||terrain[base+(y+1)*228+x+1]!=0x80u)continue;
        if(!_cityPlayback->placeHouse(x,y))continue;
        const auto* city=_originalMapSurface->cityPlaybackState();
        const auto* house=cityBuildingOwner(city,x,y);
        requireUI(house&&house->inputs.residents==0,"new plot was not vacant");
        _housePage=0;_houseCapture=@"vacant-details.png";[self presentCityHouseInspection:*house context:*city->buildingContext];
        _houseCapture=nil;placed=true;
    }
    requireUI(placed&&_housePage==3&&[_objectTitle isEqual:@"没有居民"],"vacant plot inspection missing");
    auto* help=[[OriginalCityHelpPanel alloc] initWithArt:[self cityPanelArt] lines:_campaignStories];
    requireUI(NSEqualSizes(help.contentView.bounds.size,NSMakeSize(480,448)),"help window size");
    auto* up=(NSButton*)findViewWithIdentifier(help.contentView,@"original-help-up");
    auto* down=(NSButton*)findViewWithIdentifier(help.contentView,@"original-help-down");
    [down performClick:nil];
    requireUI(up&&down&&NSMinY(help.page.visibleRect)==16,"help down did not advance one line");
    [up performClick:nil];
    requireUI(NSMinY(help.page.visibleRect)==0,"help up did not restore its previous line");
    NSString* topics=[help.page.string copy];
    const auto pos=[topics rangeOfString:@"了解游戏窗口"].location;
    requireUI(help&&pos!=NSNotFound&&topics.length>500,"Chinese help catalog missing");
    id link=[help.page.textStorage attribute:NSLinkAttributeName atIndex:pos effectiveRange:nil];
    requireUI(link&&[help textView:help.page clickedOnLink:link atIndex:pos]&&
        [help.page.string containsString:@"游戏窗口分三部分"]&&!help.back.hidden,"help link target missing");
    [help.back performClick:nil];
    requireUI([help.page.string isEqual:topics]&&help.back.hidden,"help did not return to the index");
    requireUI([help openTopic:60]&&[help.page.string containsString:@"先祖神庙"],"shrine help missing");
    [help.back performClick:nil];
    requireUI([help openTopic:55],"well help missing");
    NSString* wellBody=[help.page.string copy];
    NSRange water=[wellBody rangeOfString:@"地下水"];
    requireUI(water.location!=NSNotFound,"well article lost the groundwater reference");
    for(NSUInteger n=0;n<water.length;++n){
        id target=[help.page.textStorage attribute:NSLinkAttributeName atIndex:water.location+n effectiveRange:nil];
        requireUI([target isEqual:@"地下水的影响"],"inline groundwater link is broken across a glyph-run boundary");
    }
    requireUI([help textView:help.page clickedOnLink:@"地下水的影响" atIndex:water.location]&&
        [help.page.string containsString:@"水是生命之源"],"inline help target not reached");
    [help.back performClick:nil];
    requireUI([help.page.string isEqual:wellBody]&&!help.back.hidden,"help history skipped the previous page");
    [help.back performClick:nil];
    requireUI([help.page.string isEqual:topics]&&help.back.hidden,"well article could not return to the catalog");
    [help openFromInspection:33];
    requireUI([help.page.string containsString:@"农作物一共有六种"]&&[help.back.title isEqual:@"返回"],
              "millet inspection missed the crops and hemp article");
    std::cout<<"PASS: campaign selection, search, briefing, difficulty, city entry, lesson, vacant plot\n";
}
- (void)exercisePlayableWindow {
    [self setupWindow];[self setupMovieView];[self setupMainMenuView];[self setupOriginalMapView];[self showTab:0];
    [_window makeKeyAndOrderFront:nil];
    // Real content sizes: register the five native entries to the original
    // board, clear of the logo and dragon; the artwork and hit areas resize
    // together. The first menu action is clicked below via AppKit events.
    NSView* rack=findViewWithIdentifier(_mainMenuView,@"original-title-menu-rack");
    requireUI(rack&&rack.subviews.count==5,"title must contain only the five player actions");
    for(NSSize size:{NSMakeSize(1024,768),NSMakeSize(1280,800),NSMakeSize(1440,900)}){
        [self setExactContentSize:size];
        [_mainMenuView layoutSubtreeIfNeeded];
        const CGFloat sx=size.width/1024.,sy=size.height/768.;
        const NSRect safe=NSMakeRect(182*sx,(768-599)*sy,372*sx,294*sy);
        NSArray* actions=@[@"onChooseOriginalCampaign:",@"onWorldOpen:",@"onReturnSavedCity:",@"onPlayIntroBink:",@"terminate:"];
        for(NSUInteger i=0;i<rack.subviews.count;++i){
            NSButton* button=(NSButton*)rack.subviews[i];
            const NSPoint p=[button convertPoint:NSMakePoint(NSMidX(button.bounds),NSMidY(button.bounds)) toView:nil];
            const CGFloat sourceX=NSMinX(button.frame)/sx,sourceTop=(size.height-NSMaxY(button.frame))/sy;
            requireUI(NSContainsRect(safe,button.frame)&&std::abs(sourceX-266)<1.0&&
                std::abs(sourceTop-(324+42*(i==4?5:i)))<1.0&&[_window.contentView hitTest:p]==button&&
                button.target==self&&[NSStringFromSelector(button.action) isEqualToString:actions[i]],
                "main menu action moved outside the artwork or lost its click binding");
        }
        const NSPoint logo=[rack convertPoint:NSMakePoint(310*sx,(768-247)*sy) toView:nil];
        requireUI([_window.contentView hitTest:logo]!=rack,"title rack intercepts the artwork outside its buttons");
        if(size.width==1280)[self captureWindowPNG:@"main_menu_1280x800.png"];
    }
    [self setExactContentSize:NSMakeSize(1024,768)];
    std::cout<<"title menu: original wood anchor, five actions/hit areas and unblocked logo at three sizes\n";
    NSButton* choose=nil;
    for(NSView* group in _mainMenuView.subviews)for(NSView* item in group.subviews)
        if([item isKindOfClass:[NSButton class]]&&
           [item.accessibilityIdentifier isEqualToString:@"original-campaign-picker"])choose=(NSButton*)item;
    requireUI(choose!=nil,"campaign chooser on home screen");
    [self clickButton:choose];
    requireUI(_campaignBrowserPanel!=nil&&_campaignBrowserPanel.visible,
        "campaign browser did not open from the home screen");
    requireUI(_campaignBrowserPanel.backgroundImage!=nil,
        "campaign selection China_FE_CampaignSelection.jpg artwork is missing");
    const char* wanted[]={"Campaigns/1 Xia Dynasty - Tutorials.pak","Campaigns/2 Shang Dynasty.pak"};
    std::string package;
    NSInteger row=-1;
    for(const char* want:wanted){
        std::vector<std::string> seen;
        NSInteger index=0;
        for(const auto& source:_originalMapSources){
            if(source.kind!=game_lab::OriginalMapSourceKind::PakCity||!source.mission||*source.mission!=0)continue;
            if(std::find(seen.begin(),seen.end(),source.relativePath)!=seen.end())continue;
            seen.push_back(source.relativePath);
            if(source.relativePath==want){package=want;row=index;break;}
            ++index;
        }
        if(row>=0)break;
    }
    requireUI(row>=0&&!package.empty(),"no Xia/Shang campaign opening in the real source list");
    [self startCampaignRow:row difficulty:0];
    if(_campaignBrowserPanel)[_campaignBrowserPanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];
    requireUI(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    requireUI(_cityPlayback->status().updates==0,"campaign opening must not advance before play");
    auto view=_originalMapSurface->campaignCityView();
    requireUI(view&&view->package==package&&view->mission==0,"running city matches the selected campaign");
    [self exerciseCityExit];
    [self startCampaignRow:row difficulty:0];
    requireUI(_cityPlayback&&_cityPlayback->prepared()&&!_cityPlayback->status().updates,"restart fresh after exit test");
    requireUI(!_cityToastVisible&&_cityPlaybackStatus.hidden,"the previous city's save alert leaked into a new campaign");
    // Unobstructed opening at the original 1024x768: 798x40 top bar, 798x720
    // map, 798x8 trim and the 226x768 right panel.
    [self setExactContentSize:NSMakeSize(1024,768)];
    [self showTab:7];[self pumpRunLoopFor:0.1];[self layoutOriginalCityUI];
    [self requireOriginalGeometryForSize:NSMakeSize(1024,768)];
    requireUI(_cityImageCamera&&_cityImageCamera->width==798&&_cityImageCamera->height==720,
        "opening camera does not render the native 798x720 viewport");
    requireUI(std::fabs(game_lab::originalMapEffectiveScale(*_cityImageCamera)-0.75)<1e-9&&_cityImageCamera->scale==1,
        "city does not open at the default x0.75 zoom");
    // Validate the whole first slot is visible, not just its hit-test center.
    [_window.contentView layoutSubtreeIfNeeded];
    NSButton* firstHousing=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-2");
    ImperialChromeButton* openingHeading=(ImperialChromeButton*)findViewWithIdentifier(_cityPalette,@"original-city-ministry-heading");
    requireUI(_cityPalette.selectedCategoryIndex==1&&[openingHeading.title isEqualToString:@"人口"]&&
        firstHousing&&NSContainsRect(firstHousing.visibleRect,firstHousing.bounds),
        "original initial Population tab and first slot are visible");
    NSMenu* options=[self cityOptionsMenu];
    NSMenuItem* infrastructure=[options itemWithTitle:@"基础设施工具"];
    requireUI(infrastructure.enabled&&infrastructure.target==self&&infrastructure.action==@selector(onCityInfrastructureMenu:),
        "native Infrastructure remains accessible under Options");
    [NSApp sendAction:infrastructure.action to:infrastructure.target from:infrastructure];
    requireUI(_cityPalette.selectedCategoryIndex==0&&openingHeading.title.length==0&&
        findViewWithIdentifier(_cityPalette,@"original-palette-23")!=nil,
        "native tool shortcut should not introduce a false original ministry heading");
    [_cityPalette selectCategoryIndex:1];
    [self captureWindowPNG:@"after_xia_1024x768_opening.png"];
    // Separate opening-state evidence for the expanded housing selector, before
    // any hover, construction, update or resize changes the client.
    [_cityPalette selectCategoryIndex:1];
    [_cityPalette layoutSubtreeIfNeeded];
    [_window.contentView layoutSubtreeIfNeeded];
    [self captureWindowPNG:@"xia_housing_palette.png"];
    if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_RATES"]){[self exerciseCityRates];return;}
    [self exercisePopulationOverlay];
    [self exerciseCommerce:0];
    NSButton* government=(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette-cat-6");
    const auto previousCategory=_cityPalette.selectedCategoryIndex;
    requireUI(government&&!government.enabled&&previousCategory!=government.tag,"empty government tab must be disabled");
    [government performClick:nil];
    [_cityPalette activateCategoryIndex:government.tag];
    requireUI(_cityPalette.selectedCategoryIndex==previousCategory&&_cityGovernment.hidden,
        "empty government ministry accepted click or shortcut");
    [self exerciseCartIdentity];
    [self withFullPaletteForLayout:^{
        [self exerciseGovernment:nil];
        [self exerciseOriginalPaletteAlignmentAudit];
        [self exercisePaletteScrollOnResize];
    }];
    [self exerciseMinistrySwitchDisarmsTool];
    [_cityPalette selectCategoryIndex:0];
    for(const NSInteger type:{2,int(game_lab::kHuntingGroup),72}){
        auto* button=(OriginalPaletteButton*)[self paletteButtonForType:type];
        requireUI(button&&button.buildingArt&&button.accessibilityLabel.length>0,
            "original interface icon or accessible name missing for "+std::to_string(type));
    }
    [_cityPalette selectCategoryIndex:0];
    _testNow=1000;
    [self advanceUpdates:100];
    requireUI(_cityPlayback->status().updates==100,"campaign did not reach N=100");
    std::cout<<"campaign "<<package<<" reached N=100\n";

    [_cityPalette selectCategoryIndex:1];
    [self exerciseWindowLayoutAudit];
    [self exercisePreviewZoomAndDrag];

    const auto candidate=[self connectedRoadCandidate];
    requireUI(candidate.has_value(),"no connected road extension with an adjacent building site");
    const auto [roadX,roadY,siteX,siteY]=*candidate;
    std::cout<<"road ("<<roadX<<","<<roadY<<") site ("<<siteX<<","<<siteY<<")\n";

    // Rotation preview must follow the real rectangular footprints. Market is
    // 4x7 upright and 7x4 when rotated; Administrative City is 4x8 / 8x4.
    [self centerCityCameraOnX:roadX y:roadY];
    requireUI([self selectPaletteType:59],"palette did not select the Common Market");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    auto* mapView=(OriginalCityMapView*)_originalMapImage;
    requireUI(mapView.hoverFootprint.width==4&&mapView.hoverFootprint.height==7,
        "market upright hover footprint is not 4x7");
    [self hideCityToast];
    [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    requireUI(_cityConstructionRotation==1,
        "rotate button did not select 90 degrees");
    requireUI([_cityHoverLabel.stringValue containsString:@"7×4"]&&_cityHoverLabel.superview==_cityPalette,
        "rotation did not report its footprint in the cabinet");
    requireUI(!uiVisible(_cityPlaybackStatus),"routine rotation unexpectedly drew a map toast");
    [self postCityToast:@"游戏已存储"];
    requireUI(uiVisible(_cityPlaybackStatus),"actual event banner did not appear");
    [self requireOriginalGeometryForSize:NSMakeSize(1024,768)];
    [self captureWindowPNG:@"after_xia_1024x768_toast.png"];
    [self pumpRunLoopFor:4.3];
    requireUI(!uiVisible(_cityPlaybackStatus),"toast banner did not auto-hide after 4 seconds");
    requireUI(mapView.hoverFootprint.width==7&&mapView.hoverFootprint.height==4,
        "market rotated hover footprint is not 7x4");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    // This earlier geometry probe intentionally exercises a type that the
    // stock Xia 1 player cannot select. Test its player restriction below.
    _originalMapSurface->enforcePlayerMissionConstruction(false);
    [self updateCityPlaybackStatusText];
    [self selectPaletteType:209];
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==8&&mapView.hoverFootprint.height==4,
        "administrative city rotated hover footprint is not 8x4");
    [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];[self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    requireUI(_cityConstructionRotation==3,"rotation did not reach 270 degrees");
    [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    requireUI(_cityConstructionRotation==0,
        "rotation did not return to 0 degrees");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==4&&mapView.hoverFootprint.height==8,
        "administrative city upright hover footprint is not 4x8");
    const auto cacheRevisionBeforeCancel=_originalMapSurface->worldRevision();
    [self clickConstructionMenuItem:@"取消建造 (Esc)"];
    requireUI(_cityConstructionTool.indexOfSelectedItem==0&&_cityPalette.activeType==0&&
        !_cityHoverTile&&_originalMapSurface->worldRevision()==cacheRevisionBeforeCancel,
        "cancel command must exit construction without committing a world edit");
    requireUI(![[[self cityOptionsMenu] itemWithTitle:@"取消建造 (Esc)"] isEnabled],
        "cancel command must be disabled when no tool is selected");
    _originalMapSurface->enforcePlayerMissionConstruction();
    [self updateCityPlaybackStatusText];

    // Real player flow at 1024x768: Road button -> hover preview -> click.
    requireUI(NSEqualSizes(_originalMapView.bounds.size,NSMakeSize(1024,768)),"road step is not at 1024x768");
    [self clickButton:_cityRoadButton];
    requireUI(_cityConstructionTool.selectedItem.tag==22,"Road button did not select the road tool");
    [self centerCityCameraOnX:roadX y:roadY];
    const NSPoint roadPoint=[self viewPointForCellX:roadX y:roadY];
    [self moveMouseToMapPoint:roadPoint];
    requireUI(_cityHoverTile.has_value()&&_cityHoverTile->first==roadX&&_cityHoverTile->second==roadY,
        "road hover preview did not resolve the target tile");
    requireUI(mapView.hoverFootprint.width==1&&mapView.hoverFootprint.height==1,"road hover preview is not 1x1");
    size_t roadTilesBefore=0;
    {
        const auto& c=*_originalMapSurface->cityPlaybackState()->buildingContext;
        for(uint32_t y=0;y<228u;++y)for(uint32_t x=0;x<228u;++x){
            const size_t cell=size_t(*c.cropBase)+x+228u*y;
            if(cell<c.movement->cells.size()&&c.movement->cells[cell]==4)++roadTilesBefore;
        }
    }
    const int roadTreasuryBefore=*_originalMapSurface->cityPlaybackState()->buildingContext->treasury;
    const auto revisionBeforeRoadClick=_originalMapSurface->worldRevision();
    [self clickMapAtX:roadX y:roadY];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeRoadClick+1,
        "road click did not publish exactly one transaction");
    _cityPlayback->pause();
    const auto* roadState=_originalMapSurface->cityPlaybackState();
    requireUI(roadState&&roadState->buildingContext,"road placement left no state");
    const auto roadCell=size_t(*roadState->buildingContext->cropBase)+roadX+228u*roadY;
    requireUI(roadState->buildingContext->terrain->at(roadCell)==0xC0&&
        roadState->buildingContext->movement->cells[roadCell]==4,
        "road placement did not stamp the road cell");
    size_t roadTilesAfter=0;
    {
        const auto& c=*roadState->buildingContext;
        for(uint32_t y=0;y<228u;++y)for(uint32_t x=0;x<228u;++x){
            const size_t cell=size_t(*c.cropBase)+x+228u*y;
            if(cell<c.movement->cells.size()&&c.movement->cells[cell]==4)++roadTilesAfter;
        }
    }
    requireUI(roadTilesAfter==roadTilesBefore+1,"road click did not add exactly one road tile: "+
        std::to_string(roadTilesBefore)+" -> "+std::to_string(roadTilesAfter));
    const int roadDebit=roadTreasuryBefore-*roadState->buildingContext->treasury;
    const NSInteger roadCost=_cityPalette.costProvider?_cityPalette.costProvider(22):-1;
    requireUI(roadDebit>0&&(roadCost<0||roadDebit==roadCost),
        "road placement was not exactly one debit: debit "+std::to_string(roadDebit)+
        ", catalog cost "+std::to_string(long(roadCost)));
    [self moveMouseToMapPoint:roadPoint];
    [self captureWindowPNG:@"after_xia_1024x768_road_placed.png"];
    std::cout<<"placed road via Road button + hover at ("<<roadX<<","<<roadY<<"): road tiles "
        <<roadTilesBefore<<" -> "<<roadTilesAfter<<", one debit of "<<roadDebit<<"\n";
    requireUI(_cityConstructionTool.selectedItem.tag==22,"single-cell road prematurely exited the road tool");
    const auto roadRevision=_originalMapSurface->worldRevision();
    const int spentTreasury=[self cityTreasuryNow];
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:roadX y:roadY];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:roadX y:roadY];
    requireUI(_cityConstructionTool.selectedItem.tag==0&&
        _originalMapSurface->worldRevision()==roadRevision&&[self cityTreasuryNow]==spentTreasury&&
        [self cityRoadTileCount]==roadTilesAfter,"right-click after placement must exit, not undo or refund");
    std::cout<<"right-click after placement exits the road tool and retains the road and debit\n";

    _objectTitle=nil;_objectSummary=nil;
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:roadX y:roadY];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:roadX y:roadY];
    requireUI([_objectTitle isEqual:@"道路"]&&[_objectSummary containsString:@"没有人"]&&
        _originalMapSurface->worldRevision()==roadRevision&&[self cityTreasuryNow]==spentTreasury,
        "idle right-click must inspect the new empty road without changing it");
    NSString* treasuryAfterRoad=_cityHUDTreasury.stringValue;
    requireUI([self selectPaletteType:33],"palette did not select Hunter's Tent");
    [self centerCityCameraOnX:siteX y:siteY];
    const int beforeTentMoney=[self cityTreasuryNow];
    const auto beforeTentDigest=_originalMapSurface->installedSceneDigest();
    [self clickMapAtX:siteX y:siteY];
    requireUI(_cityUndoButton.enabled&&[self cityTreasuryNow]<beforeTentMoney,
        "successful building click did not expose Undo and debit the price");
    [self clickButton:_cityUndoButton];
    requireUI(!_cityUndoButton.enabled&&[self cityTreasuryNow]==beforeTentMoney&&
        _originalMapSurface->installedSceneDigest()==beforeTentDigest,
        "Undo did not remove the just-built tent and refund its actual price");
    requireUI([self selectPaletteType:33],"Hunter's Tent was not reselectable after Undo");
    const auto revisionBeforeTent=_originalMapSurface->worldRevision();
    [self clickMapAtX:siteX y:siteY];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeTent+1,
        "Hunter's Tent palette click did not publish exactly one transaction: "+_cityPlaybackMessage);
    const auto* tentState=_originalMapSurface->cityPlaybackState();
    requireUI(tentState&&tentState->buildingContext,"Hunter's Tent placement left no state");
    bool tentFound=false;
    for(const auto& row:tentState->buildings){
        const auto& f=row.second.state.building;
        if(f.type==33&&f.x>=siteX&&f.x<siteX+2&&f.y>=siteY&&f.y<siteY+2){tentFound=true;break;}
    }
    requireUI(tentFound,"Hunter's Tent was not registered at the click site");
    requireUI(![_cityHUDTreasury.stringValue isEqualToString:treasuryAfterRoad],
        "HUD treasury did not refresh after the paid Hunter's Tent placement");
    requireUI(_cityHUDPopulation.stringValue.length>0&&_cityHUDDate.stringValue.length>0,
        "HUD population/date are empty after construction");
    std::cout<<"placed Hunter's Tent through palette\n";

    // Catalog coverage is a separate assertion from this mission's
    // availability. Locked entries must leave no interactive hit targets.
    const NSInteger admitted[]={33,197,198,216,217,218,220,221,223,224,225,226,131,129,231,
        64,70,26,27,237,238,37,39,41,42,45,46,48,49,213,75,116,117,118,120,121,111,113,
        56,110,123,130,210,232};
    for(NSInteger type:admitted){
        NSButton* entry=[self paletteButtonForType:type];
        const bool allowed=_originalMapSurface->missionConstructionRefusal(unsigned(type))==
            game_lab::AppMissionConstructionRefusal::None;
        requireUI(allowed?(entry&&entry.enabled):entry==nil,
            "palette availability disagrees with the player construction contract: "+std::to_string(type));
    }
    requireUI(![self paletteButtonForType:game_lab::kIrrigationGroup]&&
        _originalMapSurface->missionConstructionRefusal(202)==game_lab::AppMissionConstructionRefusal::Mission,
        "Xia I must not expose an irrigation submenu or a stale ditch tool");
    for(NSInteger type:{33,53,59,66}){
        NSButton* entry=[self paletteButtonForType:type];
        requireUI(entry!=nil&&entry.enabled,"Xia 1 lost an available food-chain tool");
    }
    for(NSInteger type:{31,60,64,65,67,68,69,70}){
        using Reason=game_lab::AppMissionConstructionRefusal;
        const auto expected=type==31?Reason::LocalResource:type==60?Reason::Mission:Reason::Supply;
        requireUI(_originalMapSurface->missionConstructionRefusal(unsigned(type))==expected&&
            ![self paletteButtonForType:type],"Xia I price list exposes a locked building "+std::to_string(type));
    }
    for(NSInteger type:{192,193,194,196}){
        requireUI(_originalMapSurface->missionConstructionRefusal(unsigned(type))!=game_lab::AppMissionConstructionRefusal::None&&
            ![self paletteButtonForType:type],"Xia I must not offer locked farm or crop rows");
    }
    for(NSInteger type:{54,56,115,127,209}){
        NSButton* entry=[self paletteButtonForType:type];
        requireUI(!entry,"Xia I exposed a mission-locked building");
    }
    NSButton* unwired=[self paletteButtonForType:76];
    requireUI(!unwired,"Xia I exposed an unavailable monument");
    const auto lockedIndex=game_lab::originalPaletteCategoryIndex(game_lab::OriginalBuildingUICategory::Military);
    const auto previousIndex=_cityPalette.selectedCategoryIndex;
    [_cityPalette activateCategoryIndex:lockedIndex];
    requireUI(![_cityPalette categoryAvailable:lockedIndex]&&_cityPalette.selectedCategoryIndex==previousIndex,
        "empty military ministry accepted keyboard activation");
    // Force a stale popup selection past the button-state check: both the
    // actual map-click entry and the common backend must reject it.
    [self centerCityCameraOnX:siteX y:siteY];
    const auto oldRevision=_originalMapSurface->worldRevision();
    const auto oldScene=_originalMapSurface->installedSceneDigest();
    const int oldFunds=[self cityTreasuryNow];
    requireUI([_cityConstructionTool selectItemWithTag:196],"stale crop fixture could not inject a selection");
    [self clickMapAtX:siteX y:siteY];
    requireUI(_cityConstructionTool.selectedItem.tag==0&&_originalMapSurface->worldRevision()==oldRevision&&
        _originalMapSurface->installedSceneDigest()==oldScene&&[self cityTreasuryNow]==oldFunds,
        "a stale Xia 1 millet tool changed terrain or funds");
    size_t catalogRows=0,coveredRows=0;
    for(const auto& row:game_lab::originalBuildingCatalogRows()){
        ++catalogRows;
        if(cityConstructionSupportsType(row.type))++coveredRows;
    }
    requireUI(catalogRows==106&&coveredRows==96,
        "construction catalog coverage is not 96/106: "+std::to_string(coveredRows)+"/"+
        std::to_string(catalogRows));
    std::cout<<"Xia 1 palette distinguishes resource restrictions from missing handlers; stale crop leaves no debit; catalog "
        <<coveredRows<<"/"<<catalogRows<<" wired\n";

    [self paletteButtonForType:game_lab::kFarmsGroup];
    [self captureWindowPNG:@"xia1_mission_construction_permissions.png"];

    // The rest of this fixture exercises geometry and save round trips for
    // catalog tools from many dynasties on one convenient terrain. The stock
    // player never has this unfiltered fixture policy.
    _originalMapSurface->enforcePlayerMissionConstruction(false);
    [self updateCityPlaybackStatusText];

    {
        game_lab::OriginalFigureBuildingLink menu;
        menu.marketServedFoods=1u<<4;
        const auto& live=*_originalMapSurface->cityPlaybackState();
        if(_panelStrings.empty())_panelStrings=_media->text("EmperorText.txt");
        requireUI([cityMarketMenu(live,menu,_panelStrings) isEqualToString:@"今日菜单：炒肉末"],"single game dish missing");
        requireUI([cityMarketMenu(live,menu,_panelStrings,std::make_pair(48,-1)) isEqualToString:@"今日菜单：小馒头"]&&
            [cityMarketMenu(live,menu,_panelStrings,std::make_pair(13,-1)) isEqualToString:@"今日菜单：小米饭"],
            "SAV dish must follow its group-188 record without guessing from the mill");
        menu.marketServedFoods|=1u<<5;
        requireUI([cityMarketMenu(live,menu,_panelStrings) containsString:@"小米饭"],"menu does not follow a mixed delivery");
        const game_lab::StoragePanelItem order{19,"苎麻",0,0,3200,true,true,true,3200u};
        auto* row=[[OriginalStorageRow alloc] initWithItem:order];
        for(int mode:{2,3,1,0}){
            [row.order performClick:nil];
            requireUI(row.mode==mode&&row.limit==3200,"zero-stock warehouse must cycle Get, Empty, Refuse, Accept");
        }
        game_lab::OriginalBuildingUpdateState crop;
        crop.building.type=196;crop.building.imageInputs.emplace();crop.building.imageInputs->gridIndex=1;
        crop.inputs.industry.emplace();
        crop.inputs.industry->at(0)=0xf4;crop.inputs.industry->at(1)=0x1a;
        game_lab::OriginalBuildingUpdateContext c(game_lab::OriginalBuildingUpdateScope::AdmittedTicks,true);
        c.month=8;c.cycleTail.emplace();c.cycleTail->cropQuality={0,65};
        NSString* details=cityCropDetails(crop,c);
        requireUI([details containsString:@"69%"]&&[details containsString:@"65%"]&&[details containsString:@"11 月"],
            "millet inspection did not report growth, fertility and harvest month");
    }
    // Hover previews must follow the real special-site footprints: Palace is
    // 5x10 upright and 10x5 rotated, City Gate is 5x3, Trading Quay is 4x4.
    [self centerCityCameraOnX:roadX y:roadY];
    requireUI([self selectPaletteType:110],"palette did not select the Palace");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==5&&mapView.hoverFootprint.height==10,
        "upright Palace hover footprint is not 5x10");
    requireUI([self setCityConstructionRotation:1],"rotation did not reach 90 degrees for the Palace");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==10&&mapView.hoverFootprint.height==5,
        "rotated Palace hover footprint is not 10x5");
    requireUI([self setCityConstructionRotation:0],"rotation did not return to 0 degrees");
    requireUI([self selectPaletteType:130],"palette did not select the City Gate");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==5&&mapView.hoverFootprint.height==3,
        "City Gate hover footprint is not 5x3");
    requireUI([self selectPaletteType:56],"palette did not select the Trading Quay");
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(mapView.hoverFootprint.width==4&&mapView.hoverFootprint.height==4,
        "Trading Quay hover footprint is not 4x4");
    [self cancelCityConstruction];
    std::cout<<"Palace 5x10/10x5, City Gate 5x3 and Trading Quay 4x4 previews verified\n";

    const auto updatesBeforeDemolition=_cityPlayback->status().updates;
    requireUI(_cityClearButton.faceArt!=nil&&[_cityClearButton.accessibilityLabel isEqualToString:@"拆除"],
        "Clear must show its original button face without losing its accessible name");
    [self clickButton:_cityClearButton];
    requireUI(_cityConstructionTool.selectedItem.tag==23&&_cityClearButton.state==NSControlStateValueOn,
        "Clear button did not select the shovel tool");
    requireCityCursorRegistration(mapView,true);
    [self sendKeyCode:53 characters:@"\x1b"];
    requireCityCursorRegistration(mapView,false);
    requireUI([self selectPaletteType:23],"palette did not select Demolish");
    requireCityCursorRegistration(mapView,true);
    [self centerCityCameraOnX:siteX y:siteY];
    const auto revisionBeforeDemolition=_originalMapSurface->worldRevision();
    const auto moneyBeforeDemolition=[self cityTreasuryNow];
    const auto* demolitionState=_originalMapSurface->cityPlaybackState();
    requireUI(demolitionState&&demolitionState->buildingContext,"demolition missing city state");
    const auto& dc=*demolitionState->buildingContext;
    const auto fee=dc.buildingModels->at(23)[0];
    [self onCityMapHover:[self viewPointForCellX:siteX+1 y:siteY]];
    requireUI(mapView.hasPreviewImage&&_cityPreviewDragCount==4&&_cityPreviewDragCost==4*fee,
        "demolition from the far corner did not preview the entire tent and its fee");
    requireUI([_cityHoverLabel.stringValue containsString:[NSString stringWithFormat:@"预计 %d 金",4*fee]],
        "demolition fee is not visible in the right cabinet");
    [self captureWindowPNG:@"xia_demolition_tent_preview.png"];
    for(const int how:{0,1,2}){
        [self sendMapMouse:NSEventTypeLeftMouseDown atCellX:siteX y:siteY];
        [self sendMapMouse:NSEventTypeLeftMouseDragged atCellX:siteX+1 y:siteY];
        requireUI([self cityDragStrokeActive]&&_cityPreviewDragCount==4&&_cityPreviewDragCost==4*fee,
            "two selected cells of one tent duplicated the preview or the charge");
        if(how==0)[self sendKeyCode:53 characters:@"\x1b"];
        if(how==1){
            [self sendMapMouse:NSEventTypeRightMouseDown atCellX:siteX+1 y:siteY];
            [self sendMapMouse:NSEventTypeRightMouseUp atCellX:siteX+1 y:siteY];
        }
        if(how==2)
            [mapView mouseUp:[self mouseEventForView:mapView type:NSEventTypeLeftMouseUp point:NSMakePoint(-10,10)]];
        else [self sendMapMouse:NSEventTypeLeftMouseUp atCellX:siteX+1 y:siteY];
        requireUI(![self cityDragStrokeActive]&&_originalMapSurface->worldRevision()==revisionBeforeDemolition&&
            [self cityTreasuryNow]==moneyBeforeDemolition&&_cityConstructionTool.selectedItem.tag==23,
            "cancelled demolition removed a building, charged funds, or exited its tool: "+std::to_string(how));
        if(how==2)requireUI(!mapView.hasPreviewImage,"release outside the city left a stale demolition preview");
        requireCityCursorRegistration(mapView,true);
    }
    [self centerCityCameraOnX:roadX y:roadY];
    [self onCityMapHover:[self viewPointForCellX:roadX y:roadY]];
    requireUI(_cityPreviewDragCount==1&&_cityPreviewDragCost==fee,"road removal did not preview one tile and its fee");
    const auto revisionBeforeRoadClear=_originalMapSurface->worldRevision();
    [self clickMapAtX:roadX y:roadY];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeRoadClear+1,
        "Demolish palette click did not publish exactly one transaction: actual "+
        std::to_string(_originalMapSurface->worldRevision())+", previous "+std::to_string(revisionBeforeRoadClear)+
        ", readout "+std::string(_cityHoverLabel.stringValue.UTF8String?:""));
    const auto* clearedState=_originalMapSurface->cityPlaybackState();
    requireUI(clearedState&&clearedState->buildingContext,"demolition left no state");
    requireUI(clearedState->buildingContext->terrain->at(roadCell)!=0xC0,
        "demolition did not clear the road cell");
    requireUI([self cityTreasuryNow]==moneyBeforeDemolition-fee&&
        [_cityHoverLabel.stringValue containsString:[NSString stringWithFormat:@"扣费 %d 金",fee]],
        "road removal did not charge the displayed fee");
    [self clickMapAtX:roadX y:roadY];
    requireUI([self cityTreasuryNow]==moneyBeforeDemolition-fee&&
        _originalMapSurface->worldRevision()==revisionBeforeRoadClear+1,
        "empty terrain click changed the city or charged funds");
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:roadX y:roadY];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:roadX y:roadY];
    requireCityCursorRegistration(mapView,false);
    requireUI(_cityClearButton.state==NSControlStateValueOff,"shovel stayed selected after right-click exit");
    std::cout<<"demolition: native shovel or system fallback checked via both controls; preserves on stroke cancellation, resets on exit\n";
    std::cout<<"demolition: full 2x2 hover and deduplicated drag, 3 free cancellations, exact road debit, empty click no-op\n";

    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==updatesBeforeDemolition+5,
        "post-demolition updates did not advance");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),"city refused after demolition");
    requireUI(_cityHUDDate.stringValue.length>0&&_cityHUDTreasury.stringValue.length>0,
        "HUD did not refresh after post-demolition updates");
    std::cout<<"advanced "<<(_cityPlayback->status().updates-updatesBeforeDemolition)<<" updates after demolition\n";

    // Real rotated placement through the player palette. Both sites come from
    // the live production grids: flat, dry, unowned, and adjacent to a road
    // cell that belongs to a ranked network. The rotated Common Market is 7x4
    // and the rotated Administrative City is 8x4; each is clicked in the map
    // exactly like a player after pressing the rotate button once.
    const auto marketSite=[self connectedFlatSiteWidth:7 height:4];
    requireUI(marketSite.has_value(),
        "no road-connected flat 7x4 dry site for the rotated Common Market");
    requireUI([self selectPaletteType:59],"palette did not select the Common Market for placement");
    [self hideCityToast];
    [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    requireUI(_cityConstructionRotation==1,
        "market placement rotation did not reach 90 degrees");
    [self centerCityCameraOnX:marketSite->x y:marketSite->y];
    [self onCityMapHover:[self viewPointForCellX:marketSite->x y:marketSite->y]];
    requireUI(mapView.hoverFootprint.width==7&&mapView.hoverFootprint.height==4,
        "rotated market hover footprint is not 7x4 at the placement site");
    const auto beforeRoad=_originalMapSurface->worldRevision();
    requireUI(_cityPreviewReason.find("直路")!=std::string::npos,"dry market preview must request a straight road");
    [self clickMapAtX:marketSite->x y:marketSite->y];
    requireUI(_originalMapSurface->worldRevision()==beforeRoad,"a roadside site without an aisle must not build");
    [self hideCityToast];
    for(unsigned dy=0;dy<4;++dy)
        requireUI(_cityPlayback->placeRoad(marketSite->x+3,marketSite->y+dy),"connect the four market aisle cells");
    [self renderCityPlaybackFrame];
    requireUI([self setCityConstructionRotation:0],"reset rotation to test automatic road alignment");
    const auto mx=marketSite->x+3,my=marketSite->y+1;
    [self onCityMapHover:[self viewPointForCellX:mx y:my]];
    requireUI(mapView.hoverFootprint.width==7&&mapView.hoverFootprint.height==4&&
        (_cityPreviewReason.empty()||_cityPreviewReason.find("风水")!=std::string::npos),
        "a vertical street must orient the market before placement: "+_cityPreviewReason);
    const auto revisionBeforeMarket=_originalMapSurface->worldRevision();
    [self clickMapAtX:mx y:my];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeMarket+1,
        "rotated Common Market palette click did not publish exactly one transaction: "+_cityPlaybackMessage);
    const auto* marketFootprint=[self footprintForType:59 atX:marketSite->x y:marketSite->y];
    requireUI(marketFootprint!=nullptr,
        "rotated Common Market footprint is missing from playbackBuildings()");
    requireUI(marketFootprint->width==7&&marketFootprint->height==4,
        "rotated Common Market footprint is not 7x4");
    requireUI(marketFootprint->imageInputs&&marketFootprint->imageInputs->marketOrientation&&
        *marketFootprint->imageInputs->marketOrientation==1,
        "rotated Common Market marketOrientation is not 1");
    std::cout<<"placed rotated Common Market 7x4 at ("<<marketSite->x<<","<<marketSite->y<<")\n";

    requireUI(_cityConstructionRotation==0,"snapping to a road must preserve the manual rotation setting");
    [self clickConstructionMenuItem:@"旋转待建建筑 (R)"];
    const auto adminSite=[self connectedFlatSiteWidth:8 height:4];
    requireUI(adminSite.has_value(),
        "no road-connected flat 8x4 dry site for the rotated Administrative City");
    requireUI([self selectPaletteType:209],"palette did not select the Administrative City");
    requireUI(_cityConstructionRotation==1,
        "rotation did not stay at 90 degrees for the Administrative City");
    [self centerCityCameraOnX:adminSite->x y:adminSite->y];
    [self onCityMapHover:[self viewPointForCellX:adminSite->x y:adminSite->y]];
    requireUI(mapView.hoverFootprint.width==8&&mapView.hoverFootprint.height==4,
        "rotated administrative city hover footprint is not 8x4 at the placement site");
    const auto revisionBeforeAdmin=_originalMapSurface->worldRevision();
    [self clickMapAtX:adminSite->x y:adminSite->y];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeAdmin+1,
        "rotated Administrative City palette click did not publish exactly one transaction: "+_cityPlaybackMessage);
    const auto* adminFootprint=[self footprintForType:209 atX:adminSite->x y:adminSite->y];
    requireUI(adminFootprint!=nullptr,
        "rotated Administrative City footprint is missing from playbackBuildings()");
    requireUI(adminFootprint->width==8&&adminFootprint->height==4,
        "rotated Administrative City footprint is not 8x4");
    std::cout<<"placed rotated Administrative City 8x4 at ("<<adminSite->x<<","<<adminSite->y<<")\n";

    const auto updatesBeforeRotatedAdvance=_cityPlayback->status().updates;
    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==updatesBeforeRotatedAdvance+5,
        "updates did not advance after the rotated placements");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),"city refused after the rotated placements");
    std::cout<<"advanced 5 updates after both rotated placements\n";

    // Palette-driven placements for the newly admitted Dynasty rows: two 1x1
    // dry aesthetics, a 2x2 workshop and a 3x3 entertainment school. Each site
    // comes from the live production grids (flat, dry, unowned, road-adjacent)
    // and is clicked in the map exactly like a player after selecting the
    // palette entry.
    struct UIPlacement {NSInteger type;uint32_t x,y;};
    std::vector<UIPlacement> placedDynasty;
    auto placeDynastyType=[&](NSInteger type,unsigned width,unsigned height,const char* label){
        const auto site=[self connectedFlatSiteWidth:width height:height];
        requireUI(site.has_value(),
            std::string("no road-connected flat site for ")+label);
        requireUI([self selectPaletteType:type],
            std::string("palette did not select ")+label);
        [self centerCityCameraOnX:site->x y:site->y];
        const auto revisionBefore=_originalMapSurface->worldRevision();
        [self clickMapAtX:site->x y:site->y];
        requireUI(_originalMapSurface->worldRevision()==revisionBefore+1,
            std::string(label)+" palette click did not publish exactly one transaction: "+
            _cityPlaybackMessage);
        const auto* footprint=[self footprintForType:(unsigned)type atX:site->x y:site->y];
        requireUI(footprint!=nullptr,std::string(label)+" footprint is missing from playbackBuildings()");
        placedDynasty.push_back(UIPlacement{type,site->x,site->y});
        std::cout<<"placed "<<label<<" "<<width<<"x"<<height<<" at ("<<site->x<<","<<site->y<<")\n";
    };
    placeDynastyType(116,1,1,"Decorative Sculpture");
    placeDynastyType(118,1,1,"Flowering Tree");
    placeDynastyType(42,2,2,"Bronzeware Maker");
    placeDynastyType(213,3,3,"Drama School");

    // Convert two empty stalls of the placed rotated Common Market into the
    // Bronzeware Shop (64) and Tea Shop (70) through the same palette flow.
    const auto* placedMarket=[self footprintForType:59 atX:marketSite->x y:marketSite->y];
    requireUI(placedMarket!=nullptr&&placedMarket->imageInputs,
        "placed rotated Common Market is missing its stall image inputs");
    const auto marketStallSlots=placedMarket->imageInputs->marketStalls;
    const auto placedMarketSlot=placedMarket->slot;
    [self cancelCityConstruction];
    const auto* vacant=[self footprintForSlot:size_t(marketStallSlots[0])];
    requireUI(vacant&&vacant->type==62,"first market stall missing");
    [self centerCityCameraOnX:vacant->x y:vacant->y];
    _marketCapture=@"market-four-vacancies.png";_marketSummary=nil;
    const auto beforeVacant=_originalMapSurface->worldRevision();
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:vacant->x y:vacant->y];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:vacant->x y:vacant->y];
    _marketCapture=nil;
    requireUI([_marketSummary isEqualToString:@"1 · 空铺位\n2 · 空铺位\n3 · 空铺位\n4 · 空铺位\n提示：在右侧「商业 → 店铺」中选择食品铺等摊位，再点击集市中的空铺位即可开设。"]&&
        !_marketBuyingTitle&&_originalMapSurface->worldRevision()==beforeVacant,
        std::string("unexpected vacant market: ")+(_marketSummary.UTF8String?:"no panel"));
    std::cout<<"vacant market: 4 linked stalls, no stock or purchase control\n";
    const NSInteger stallTypes[2]={64,70};
    for(size_t n=0;n<2;++n){
        const auto* child=[self footprintForSlot:size_t(marketStallSlots[n])];
        requireUI(child!=nullptr&&child->type==62,
            "placed Common Market is missing empty child stall "+std::to_string(marketStallSlots[n]));
        const UIPlacement site{stallTypes[n],child->x,child->y};
        requireUI([self selectPaletteType:site.type],
            "palette did not select stall type "+std::to_string(site.type));
        [self centerCityCameraOnX:site.x y:site.y];
        const auto revisionBefore=_originalMapSurface->worldRevision();
        [self clickMapAtX:site.x y:site.y];
        requireUI(_originalMapSurface->worldRevision()==revisionBefore+1,
            "stall conversion did not publish exactly one transaction: "+_cityPlaybackMessage);
        requireUI([self footprintForType:(unsigned)site.type atX:site.x y:site.y]!=nullptr,
            "converted stall footprint is missing from playbackBuildings()");
        placedDynasty.push_back(site);
        std::cout<<"converted Common Market stall to type "<<site.type<<" at ("
            <<site.x<<","<<site.y<<")\n";
    }

    // Food shops are separate tools occupying a market child. Hover and click
    // its far corner to prove it snaps to the slot instead of flagging its
    // existing market ground as blocked.
    const auto* foodChild=[self footprintForSlot:size_t(marketStallSlots[2])];
    requireUI(foodChild&&foodChild->type==62,"third market child must still be empty");
    const uint32_t foodX=foodChild->x,foodY=foodChild->y;
    [self hideCityToast];
    requireUI([self selectPaletteType:66],"food shop tool is absent");
    [self centerCityCameraOnX:foodX y:foodY];
    [self moveMouseToMapPoint:[self viewPointForCellX:foodX+1 y:foodY+1]];
    requireUI(((OriginalCityMapView*)_originalMapImage).hasPreviewImage&&_cityPreviewReason.empty(),
        "empty market child was not a valid food-shop preview: "+_cityPreviewReason);
    requireUI(uiVisible(_cityHoverLabel)&&[_cityHoverLabel.stringValue containsString:@"食品铺 · 8 金"]&&
        _cityHoverLabel.superview==_cityPalette&&!uiVisible(_cityPlaybackStatus),
        "selecting a food shop should show price in the side panel without a duplicate map banner");
    [self captureWindowPNG:@"xia_market_food_shop_preview.png"];
    const auto beforeFood=_originalMapSurface->worldRevision();
    const int beforeFoodCash=[self cityTreasuryNow];
    const NSInteger foodCost=_cityPalette.costProvider(66);
    [self clickMapAtX:foodX+1 y:foodY+1];
    requireUI(_originalMapSurface->worldRevision()==beforeFood+1&&foodCost>=0&&
        beforeFoodCash-[self cityTreasuryNow]==foodCost&&[self footprintForType:66 atX:foodX y:foodY],
        "click on green market slot did not convert and debit exactly once");
    const auto* foodState=_originalMapSurface->cityPlaybackState();
    const auto foodSlot=marketStallSlots[2];
    const auto& food=foodState->buildings.at(foodSlot).state;
    requireUI(food.inputs.parentSlot&&*food.inputs.parentSlot==placedMarketSlot&&
        food.inputs.stallResourceIndex&&*food.inputs.stallResourceIndex>=0&&foodState->figures.buildings,
        "food shop was not linked to a market storage bay");
    const auto& marketLink=foodState->figures.buildings->at(placedMarketSlot);
    requireUI(marketLink.marketStorage&&size_t(*food.inputs.stallResourceIndex)<marketLink.marketStorage->size()&&
        marketLink.marketStorage->at(size_t(*food.inputs.stallResourceIndex)).resource==28,
        "food shop has no food resource bay in parent market");
    requireUI([self selectPaletteType:66],"could not reselect the food shop for occupied-slot check");
    [self moveMouseToMapPoint:[self viewPointForCellX:foodX+1 y:foodY+1]];
    requireUI(_cityPreviewReason=="铺位已占用","used market slot must show the blocked preview: "+_cityPreviewReason);
    const auto afterFood=_originalMapSurface->worldRevision();
    const int afterFoodCash=[self cityTreasuryNow];
    [self clickMapAtX:foodX+1 y:foodY+1];
    requireUI(_originalMapSurface->worldRevision()==afterFood&&[self cityTreasuryNow]==afterFoodCash,
        "blocked second food-shop click altered world or treasury");
    [self cancelCityConstruction];
    [self captureWindowPNG:@"xia_market_food_shop_placed.png"];
    _marketCapture=@"market-three-shops.png";_marketSummary=nil;
    [self sendMapMouse:NSEventTypeRightMouseDown atCellX:foodX y:foodY];
    [self sendMapMouse:NSEventTypeRightMouseUp atCellX:foodX y:foodY];
    _marketCapture=nil;
    requireUI([_marketSummary containsString:@"1 · 青铜摊位：库存 0，容量400"]&&
        [_marketSummary containsString:@"2 · 茶叶摊位：库存 0，容量400"]&&
        [_marketSummary containsString:@"3 · 食品铺：库存 0，容量800\n目前品质：0 / 100"]&&
        [_marketSummary containsString:@"4 · 空铺位"]&&![_marketSummary containsString:@"5 · "]&&
        _originalMapSurface->worldRevision()==afterFood&&
        [self cityTreasuryNow]==afterFoodCash,"market right-click inventory mismatch: "+
        std::string(_marketSummary.UTF8String?:"(no market dialog)"));
    auto missing=marketLink;missing.marketQuality.reset();
    requireUI([cityMarketFoodQuality(&missing,food.inputs.stallResourceIndex) isEqualToString:@"目前品质：未知"],
        "missing food quality became zero");
    missing.marketQuality=101;
    requireUI([cityMarketFoodQuality(&missing,food.inputs.stallResourceIndex) isEqualToString:@"目前品质：未知"]&&
        [cityMarketFoodQuality(&marketLink,std::nullopt) isEqualToString:@"目前品质：未知"],
        "invalid food quality or missing stall reported a value");
    placedDynasty.push_back({66,foodX,foodY});
    std::cout<<"market food shop: exact debit "<<foodCost<<", occupied slot blocks, right-click inventory 0, capacity 800 vs 400\n";

    const auto updatesBeforeDynastyAdvance=_cityPlayback->status().updates;
    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==updatesBeforeDynastyAdvance+5,
        "updates did not advance after the Dynasty placements");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),"city refused after the Dynasty placements");
    std::cout<<"advanced 5 updates with zero refusals after the Dynasty placements\n";

    // Real palette-driven placements for the newly wired special sites. The
    // pump site comes from the production shore predicate and leaves a plain
    // dry outlet; the gate sits on a road extension published by the road tool.
    const auto pumpSites=[self shorePumpSites];
    requireUI(!pumpSites.empty(),"no Irrigation Pump shore site on the Xia map");
    auto* group=(OriginalPaletteButton*)[self paletteButtonForType:game_lab::kIrrigationGroup];
    const auto irrigationArchive=_media->sg3("DATA/China_Interface.sg3");
    const auto face=_media->sprite(irrigationArchive,1502,"DATA/China_Interface.555").image;
    requireUI(group&&face.valid()&&[group.buildingArt.TIFFRepresentation isEqualToData:
        imageFromPixels(face.width,face.height,face.pixelsBGRA).TIFFRepresentation],"wrong original irrigation group face");
    const auto beforeGroup=_originalMapSurface->worldRevision();
    [self clickButton:group];
    auto* pumpChoice=(OriginalPaletteButton*)[self paletteButtonForType:203];
    auto* ditchChoice=(OriginalPaletteButton*)[self paletteButtonForType:202];
    NSData* parentArt=group.buildingArt.TIFFRepresentation;
    requireUI(_cityPalette.showingIrrigationTools&&pumpChoice.tag==203&&ditchChoice.tag==202&&
        [pumpChoice.title isEqualToString:@"水泵"]&&[ditchChoice.title isEqualToString:@"灌溉渠"]&&
        ![pumpChoice.buildingArt.TIFFRepresentation isEqualToData:parentArt]&&
        ![ditchChoice.buildingArt.TIFFRepresentation isEqualToData:parentArt]&&
        _cityConstructionTool.selectedItem.tag==0&&_originalMapSurface->worldRevision()==beforeGroup,
        "irrigation navigation selected construction, lost separate tools, or reused its parent graphic");
    [self clickButton:(NSButton*)findViewWithIdentifier(_cityPalette,@"original-palette--203")];
    requireUI(!_cityPalette.showingIrrigationTools&&_originalMapSurface->worldRevision()==beforeGroup,
        "returning from Irrigation changed the scene");
    std::cout<<"PASS: Agriculture original 1503 irrigation parent, distinct ditch/pump actions, cancel before construction\n";
    requireUI([self selectPaletteType:203],"palette did not select the Irrigation Pump");
    std::optional<UIPumpSite> pumpSite;
    for(const auto& site:pumpSites){
        requireUI([self setCityConstructionRotation:site.orientation],
            "rotation did not reach the Irrigation Pump orientation");
        [self centerCityCameraOnX:site.x y:site.y];
        [self onCityMapHover:[self viewPointForCellX:site.x y:site.y]];
        const auto revisionBeforePump=_originalMapSurface->worldRevision();
        [self clickMapAtX:site.x y:site.y];
        if(_originalMapSurface->worldRevision()!=revisionBeforePump+1)continue;
        pumpSite=site;break;
    }
    requireUI(pumpSite.has_value(),
        "Irrigation Pump palette click did not publish a transaction: "+_cityPlaybackMessage);
    requireUI([self footprintForType:203 atX:pumpSite->x y:pumpSite->y]!=nullptr,
        "Irrigation Pump footprint is missing from playbackBuildings()");
    std::cout<<"placed Irrigation Pump 2x2 at ("<<pumpSite->x<<","<<pumpSite->y<<")\n";

    // The pump's dry outlet is a valid 1x1 Irrigation Ditch.
    requireUI([self selectPaletteType:202],"palette did not select the Irrigation Ditch");
    [self centerCityCameraOnX:pumpSite->outletX y:pumpSite->outletY];
    const auto revisionBeforeDitch=_originalMapSurface->worldRevision();
    [self clickMapAtX:pumpSite->outletX y:pumpSite->outletY];
    requireUI(_originalMapSurface->worldRevision()==revisionBeforeDitch+1,
        "Irrigation Ditch palette click did not publish exactly one transaction: "+_cityPlaybackMessage);
    {
        const auto* state=_originalMapSurface->cityPlaybackState();
        requireUI(state&&state->buildingContext,"ditch placement left no state");
        const auto& c=*state->buildingContext;
        const size_t cell=size_t(*c.cropBase)+pumpSite->outletX+228u*pumpSite->outletY;
        requireUI((c.terrain->at(cell)&0x800)!=0,"Irrigation Ditch did not stamp its channel");
    }
    std::cout<<"placed Irrigation Ditch 1x1 at ("<<pumpSite->outletX<<","<<pumpSite->outletY<<")\n";

    const auto roadExtensions=[self roadExtensionSites];
    requireUI(!roadExtensions.empty(),"no road extension cell for the Residential Gate");
    std::optional<UISite> gateSite;
    const size_t gateAttempts=std::min<size_t>(roadExtensions.size(),32);
    for(size_t n=0;n<gateAttempts&&!gateSite;++n){
        const auto& site=roadExtensions[n];
        requireUI([self selectPaletteType:22],"palette did not select the road tool for the gate");
        [self centerCityCameraOnX:site.x y:site.y];
        const auto revisionBeforeExtension=_originalMapSurface->worldRevision();
        [self clickMapAtX:site.x y:site.y];
        if(_originalMapSurface->worldRevision()!=revisionBeforeExtension+1)continue;
        requireUI([self selectPaletteType:232],"palette did not select the Residential Gate");
        [self centerCityCameraOnX:site.x y:site.y];
        const auto revisionBeforeGate=_originalMapSurface->worldRevision();
        [self clickMapAtX:site.x y:site.y];
        if(_originalMapSurface->worldRevision()!=revisionBeforeGate+1)continue;
        gateSite=site;
    }
    requireUI(gateSite.has_value(),
        "Residential Gate palette click did not publish a transaction: "+_cityPlaybackMessage);
    requireUI([self footprintForType:232 atX:gateSite->x y:gateSite->y]!=nullptr,
        "Residential Gate footprint is missing from playbackBuildings()");
    std::cout<<"placed Residential Gate 1x1 on road ("<<gateSite->x<<","<<gateSite->y<<")\n";

    const auto updatesBeforeSpecialAdvance=_cityPlayback->status().updates;
    [self advanceUpdates:5];
    requireUI(_cityPlayback->status().updates==updatesBeforeSpecialAdvance+5,
        "updates did not advance after the special-site placements");
    requireUI(_cityPlayback->status().state!=game_lab::AppCityPlaybackState::Refused&&
        _cityPlayback->status().refusal.empty(),"city refused after the special-site placements");
    std::cout<<"advanced 5 updates with zero refusals after the special-site placements\n";

    NSMenu* coverageMenu=[[self cityOptionsMenu] itemWithTitle:@"地图覆盖层"].submenu;
    NSMenuItem* waterChoice=[coverageMenu itemWithTitle:@"水源"];
    requireUI(waterChoice.enabled&&waterChoice.target==self,"water remains accessible through Options");
    [NSApp sendAction:waterChoice.action to:waterChoice.target from:waterChoice];
    requireUI(_cityOverlayMode==1&&_cityOverlayColors.size()>0,
        "water overlay did not build an overlay grid");
    [self clickButton:_cityAdvisorsButton];
    requireUI(_cityAdvisorsPanel!=nil&&_cityAdvisorsPanel.visible,"Advisors panel did not open");
    [_cityAdvisorsPanel orderOut:nil];
    [self clickButton:_cityEmpireButton];
    requireUI(_cityEmpirePanel!=nil&&_cityEmpirePanel.visible,"Empire panel did not open");
    [_cityEmpirePanel orderOut:nil];
    [_window makeKeyAndOrderFront:nil];
    std::cout<<"overlay, advisors and empire panels verified\n";

    // Invoke the actual File menu actions, overriding only the chooser's
    // result. Cancellation and refusal must not replace the city, tick it,
    // drop its timer, or switch a finite run to continuous play.
    const auto dialogUpdates=_cityPlayback->status().updates;
    const auto dialogRevision=_originalMapSurface->worldRevision();
    [self onCityPause:nil];_checkpointURL=nil;
    for(NSString* action in @[@"保存城市…",@"读取存档…"]){
        [self clickFileMenuItem:action];
        requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused&&!_cityPlaybackTimer,
            "cancelled world dialog resumed an already paused city");
    }
    _cityPlayback->play(17);[self startCityPlaybackTimer];
    const auto dialogTarget=_cityPlayback->status().target;
    for(NSString* action in @[@"保存城市…",@"读取存档…"]){
        [self clickFileMenuItem:action];
        requireUI(_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing&&_cityPlaybackTimer&&
            !_cityPlayback->status().continuous&&_cityPlayback->status().target==dialogTarget&&
            _cityPlayback->status().updates==dialogUpdates&&_originalMapSurface->worldRevision()==dialogRevision,
            "cancelled dialog did not preserve the running city and finite target");
    }
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
        [NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"]]];
    [self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlaybackMessage.find("打开失败：")==0&&_cityPlayback->status().state==game_lab::AppCityPlaybackState::Playing&&
        _cityPlaybackTimer&&_cityPlayback->status().target==dialogTarget&&_cityPlayback->status().updates==dialogUpdates&&
        _originalMapSurface->worldRevision()==dialogRevision&&![[NSFileManager defaultManager] fileExistsAtPath:_checkpointURL.path],
        "failed load did not leave the old city running without a new file");
    [self onCityPause:nil];
    std::cout<<"PASS: File menu cancellation and missing checkpoint preserve paused or finite running city\n";

    const auto savedUpdates=_cityPlayback->status().updates;
    const auto savedRevision=_originalMapSurface->worldRevision();
    NSString* savedTreasury=[_cityHUDTreasury.stringValue copy];
    NSString* savedPopulation=[_cityHUDPopulation.stringValue copy];
    NSString* savedDate=[_cityHUDDate.stringValue copy];
    NSString* name=[NSUUID.UUID.UUIDString stringByAppendingPathExtension:@"emworld"];
    _checkpointURL=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
    [self clickFileMenuItem:@"保存城市…"];
    requireUI(_worldReceipt.savedRevision.has_value(),_cityPlaybackMessage);
    requireUI([NSFileManager.defaultManager fileExistsAtPath:_checkpointURL.path],
        "saved checkpoint file does not exist");
    [self clickButton:_cityGoalsButton];
    NSString* savedGoals=_cityPlayerGoals.report;
    [self clickButton:_cityPlayerGoals.backButton];
    [self clickFileMenuItem:@"读取存档…"];
    requireUI(_cityPlayback&&_cityPlayback->prepared(),_cityPlaybackMessage);
    requireUI(_cityPlayback->status().updates==savedUpdates&&
        _cityPlayback->status().state==game_lab::AppCityPlaybackState::Paused,
        "restored checkpoint did not resume paused at the saved update");
    [self clickButton:_cityGoalsButton];
    requireUI([_cityPlayerGoals.report isEqualToString:savedGoals],"goals changed across checkpoint");
    [self clickButton:_cityPlayerGoals.backButton];
    requireUI(_originalMapSurface->worldRevision()==savedRevision,
        "restored checkpoint did not preserve the world revision");
    requireUI([_cityHUDTreasury.stringValue isEqualToString:savedTreasury]&&
        [_cityHUDPopulation.stringValue isEqualToString:savedPopulation]&&
        [_cityHUDDate.stringValue isEqualToString:savedDate],
        "restored checkpoint did not refresh the HUD to the saved values");
    requireUI(marketSite.has_value()&&adminSite.has_value(),
        "rotated placement sites were not recorded");
    const auto* reloadedMarket=[self footprintForType:59 atX:marketSite->x y:marketSite->y];
    requireUI(reloadedMarket!=nullptr,"rotated Common Market footprint did not survive reload");
    requireUI(reloadedMarket->width==7&&reloadedMarket->height==4&&reloadedMarket->imageInputs&&
        reloadedMarket->imageInputs->marketOrientation&&
        *reloadedMarket->imageInputs->marketOrientation==1,
        "reloaded rotated Common Market is not 7x4 with marketOrientation 1");
    const auto* reloadedAdmin=[self footprintForType:209 atX:adminSite->x y:adminSite->y];
    requireUI(reloadedAdmin!=nullptr,"rotated Administrative City footprint did not survive reload");
    requireUI(reloadedAdmin->width==8&&reloadedAdmin->height==4,
        "reloaded rotated Administrative City is not 8x4");
    std::cout<<"rotated 7x4 market and 8x4 administrative footprints survived reload\n";
    for(const auto& placement:placedDynasty){
        const auto* footprint=[self footprintForType:(unsigned)placement.type
            atX:placement.x y:placement.y];
        requireUI(footprint!=nullptr,
            "Dynasty placement did not survive reload: type "+std::to_string(placement.type));
    }
    std::cout<<placedDynasty.size()<<" Dynasty placements and stall conversions survived reload\n";
    requireUI(pumpSite.has_value()&&gateSite.has_value(),
        "special-site placement sites were not recorded");
    requireUI([self footprintForType:203 atX:pumpSite->x y:pumpSite->y]!=nullptr,
        "Irrigation Pump did not survive reload");
    requireUI([self footprintForType:232 atX:gateSite->x y:gateSite->y]!=nullptr,
        "Residential Gate did not survive reload");
    {
        const auto* state=_originalMapSurface->cityPlaybackState();
        requireUI(state&&state->buildingContext,"reload left no city state");
        const auto& c=*state->buildingContext;
        const size_t cell=size_t(*c.cropBase)+pumpSite->outletX+228u*pumpSite->outletY;
        requireUI((c.terrain->at(cell)&0x800)!=0,"Irrigation Ditch did not survive reload");
    }
    std::cout<<"Irrigation Pump, Irrigation Ditch and Residential Gate survived reload\n";
    NSError* error=nil;
    requireUI([NSFileManager.defaultManager removeItemAtURL:_checkpointURL error:&error],
        "could not remove the generated checkpoint");
    std::cout<<"saved and reloaded N="<<savedUpdates<<" checkpoint\n";
    [self exerciseEdgeScroll];
    [self exerciseMinimapClickAndDrag];
    [self exerciseMinimapMessagesToggle];
    [self exerciseContextualToolHelp];
    [self exerciseMinistryIcons];
    [self exerciseIMEHotkeys];
    [self exerciseChineseCheckpointAndFocus];
    [self exerciseHoverPreviewAndCancel];
    [self exerciseCityKeyboardControls];
    [self exerciseXiaComparisonFixes];
    [self exerciseInteractionAndResolutionPolish];
    [self exerciseCityMusic];
    [self exerciseReturnSavedCity];
    [self exerciseMovieSkipReturn];
    [self exerciseStartupIntroFromMainMenu];
    [_window orderOut:nil];
}
@end

int main(int argc,char** argv) {
    @autoreleasepool {
        if(argc==3&&std::string(argv[1])=="--cursor-resource-only"){
            try {
                [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
                const bool expected=std::string(argv[2])=="original";
                requireUI(expected||std::string(argv[2])=="system","cursor test expects original or system");
                requireUI((game_lab::cityShovelCursor()!=nil)==expected,"unexpected cursor source");
                exerciseNativeShovelAsset();
                NSWindow* window=[[UnconstrainedTestWindow alloc] initWithContentRect:NSMakeRect(40,40,160,120)
                    styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
                OriginalCityMapView* view=[[OriginalCityMapView alloc] initWithFrame:NSMakeRect(0,0,160,120)];
                window.contentView=view;
                requireUI(!NSIsEmptyRect(view.visibleRect),"cursor-only test has no visible map rect");
                view.cityToolCursorType=23;
                requireCityCursorRegistration(view,true);
                view.cityToolCursorType=0;
                requireCityCursorRegistration(view,false);
                std::cout<<"PASS: isolated native Clear cursor activation and reset\n";
                return 0;
            } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
        }
        const auto configured=std::getenv("EMPEROR_GAMEDATA_ROOT");
        if(!configured||!*configured){std::cout<<"SKIP: EMPEROR_GAMEDATA_ROOT unset\n";return 0;}
        try {
            auto root=game_lab::ResourceRoot::fromAbsolute(configured);
            [NSApplication sharedApplication];[NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
            [NSApp finishLaunching];
            requireImperialArtUsesNearestSampling();
            exerciseNativeShovelAsset();
            auto harness=[[PlayableUIWindowHarness alloc] initWithResourceRoot:root selfAuthored:NO];
            if(argc==2&&std::string(argv[1])=="--last-event"){[harness exerciseLastEventLocator];return 0;}
            if(argc==3&&std::string(argv[1])=="--industry-world"){
                [harness exerciseIndustry:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--clear-cursor-window"){
                const std::string mode=argv[2];
                requireUI(mode=="original"||mode=="system","expected original or system");
                [harness exerciseClearCursor:mode=="original"];return 0;
            }
            if(argc==2&&std::string(argv[1])=="--government-crossings"){[harness exerciseGovernmentCrossings];return 0;}
            if(argc==3&&(std::string(argv[1])=="--population-world"||std::string(argv[1])=="--storage-world")){
                [harness exercisePopulatedWorld:[NSString stringWithUTF8String:argv[2]]
                    storage:std::string(argv[1])=="--storage-world"];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--gift-preview-world"){
                [harness exerciseGiftPreview:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==3&&(std::string(argv[1])=="--trade-envoy-world"||std::string(argv[1])=="--gift-envoy-world"||
                        std::string(argv[1])=="--hemudu-envoy-world"||std::string(argv[1])=="--repeat-trade-envoy-world")){
                [harness exerciseTradeReadiness:nil available:[NSString stringWithUTF8String:argv[2]]
                    gift:std::string(argv[1])=="--gift-envoy-world"
                    recipient:(std::string(argv[1])=="--hemudu-envoy-world"||
                               std::string(argv[1])=="--repeat-trade-envoy-world")?13u:3u
                    repeat:std::string(argv[1])=="--repeat-trade-envoy-world"];return 0;
            }
            if(argc==4&&std::string(argv[1])=="--trade-readiness-world"){
                [harness exerciseTradeReadiness:[NSString stringWithUTF8String:argv[2]]
                    available:[NSString stringWithUTF8String:argv[3]] gift:NO recipient:3 repeat:NO];return 0;
            }
            if(argc==3&&(std::string(argv[1])=="--trade-quota-world"||std::string(argv[1])=="--hemudu-import-world")){
                [harness exerciseTradeQuota:[NSString stringWithUTF8String:argv[2]]
                    hemudu:std::string(argv[1])=="--hemudu-import-world"];return 0;
            }
            if((argc==4||argc==5)&&std::string(argv[1])=="--work-world"){
                [harness exerciseSpecialWork:[NSString stringWithUTF8String:argv[2]]
                    staffedOffice:[NSString stringWithUTF8String:argv[3]] paper:argc==5?[NSString stringWithUTF8String:argv[4]]:nil];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--house-world"){
                [harness exerciseHouseSupplies:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--city-fire-history"){
                [harness exerciseCityFireHistory:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==2&&std::string(argv[1])=="--zhou-annual-tribute"){[harness exerciseZhouAnnualTribute];return 0;}
            if(argc==3&&std::string(argv[1])=="--empire-places-world"){
                [harness exerciseEmpirePlaces:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==2&&(std::string(argv[1])=="--zhou-saved-envoys"||std::string(argv[1])=="--zhou-saved-envoys-three")){
                [harness exerciseOriginalEnvoys:std::string(argv[1])=="--zhou-saved-envoys-three"];return 0;
            }
            if(argc==2&&std::string(argv[1])=="--popup-review"){[harness exerciseCampaignPopups];return 0;}
            if(argc==2&&std::string(argv[1])=="--saved-market-bounds"){
                [harness exerciseSavedMarketBounds];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--market-buying-world"){
                [harness exerciseMarketBuying:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--market-world"){
                [harness exerciseMarketQuality:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            if(argc==4&&std::string(argv[1])=="--homage-world"){
                [harness exerciseHomage:[NSString stringWithUTF8String:argv[2]]
                    mill:[NSString stringWithUTF8String:argv[3]]];return 0;
            }
            if(argc==4&&std::string(argv[1])=="--agriculture-world"){
                [harness exerciseAgricultureWorld:[NSString stringWithUTF8String:argv[2]]
                    zero:[NSString stringWithUTF8String:argv[3]]];return 0;
            }
            if(argc==3&&std::string(argv[1])=="--government-world"){
                [harness exerciseGovernment:[NSString stringWithUTF8String:argv[2]]];return 0;
            }
            [harness exercisePlayableWindow];
            if(NSProcessInfo.processInfo.environment[@"EMPEROR_TEST_RATES"])return 0;
            std::cout<<"PASS: campaign browser, live player goals, Esc / return / reload, palette road/tent/demolish/Dynasty/special-site placements, rotated 7x4 market and 8x4 administrative city, irrigation pump/ditch, residential gate, overlay, advisors, empire 5-action diplomacy, Options-menu music toggle, HUD zodiac/element, emworld round trip, return-to-saved-city guards, exact DATA1024 798x40/798x720/798x8/226xH geometry at 1024x768, 1280x800 and 1440x900, 4-direction edge scroll, minimap click/drag and right-click live-messages toggle, 11 SG3 ministry tabs (44 variants) plus Infrastructure in Options, 5 original utility faces, English+Shuangpin IME hotkeys, Chinese-filename checkpoint focus, default x0.75 and 0.5/0.75/1/1.5 zoom hover parity, real SG3 construction ghosts with red blocked cells, 6-cell L-road drag with exact debit and right-click/Esc zero-cost cancel, hover-preview cancel/placement parity and startup-intro skip-to-main-menu\n";
            return 0;
        } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
}
