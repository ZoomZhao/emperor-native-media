// SPDX-License-Identifier: MIT
// Native macOS advisor window for the playable original city. The panel is a
// presentation-only surface: every adjustment block is forwarded to the
// existing AppCityPlayback/AppMapSurface handlers in main.mm so the original
// accounting, labor and construction paths stay authoritative.
//
// The chrome mirrors the authenticated China_Interface.sg3 city screen: warm
// dark imperial lacquer, a carved gold frame, lacquer tab plates with a clear
// selected highlight, and crisp ivory/gold Chinese type instead of the generic
// light-gray AppKit utility window.
#pragma once
#import <AppKit/AppKit.h>
#include "../original_building.hpp"
#include <array>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace game_lab {
// Display exactly the adjacent band used by AppMapSurface, not an
// arithmetic increment. A missing city ledger is distinct from a zero rate.
struct CityRatePreview {
    std::optional<int32_t> current,lower,higher;
    bool percent=false;
    NSString* value(std::optional<int32_t> n)const{
        return n?[NSString stringWithFormat:@"%d%@",int(*n),percent?@"%":@""]:@"—";
    }
    std::optional<int32_t> next(NSInteger direction)const{
        return direction==1?higher:direction==-1?lower:std::nullopt;
    }
    NSString* title(NSInteger direction,bool compact=false)const{
        NSString* verb=direction>0?@"提高":@"降低";
        NSString* name=percent?@"税率":@"工资";
        auto candidate=next(direction);
        if(!candidate)return compact?verb:[verb stringByAppendingString:name];
        if(compact)return [NSString stringWithFormat:@"%@至 %@",verb,value(candidate)];
        return [NSString stringWithFormat:@"%@%@：%@ → %@",verb,name,value(current),value(candidate)];
    }
    void configure(NSButton* down,NSButton* up)const{
        down.title=title(-1,true);up.title=title(1,true);
        down.enabled=lower.has_value();up.enabled=higher.has_value();
    }
};
// Snapshot handed to the advisor window. Strings are pre-formatted by the App
// from the active AppMapSurface/OriginalCombinedState; the panel never invents
// gameplay state of its own.
struct AdvisorsSnapshot {
    bool hasCity=false;
    int64_t treasury=0;
    int64_t population=0;
    CityRatePreview taxRate,wages;
    std::array<int32_t,9> laborPriorities{};
    std::string financeSummary;
    std::string agricultureSummary;
    std::string safetySummary;
    std::string religionSummary;
    std::string militarySummary;
    int32_t militaryStrength=0;
    std::string goalsSummary;
};

inline int originalAdvisorBuildingCount(const OriginalBuildingProfile* profile,uint16_t type){
    if(!profile)return 0;
    const auto found=profile->liveTypeCounts.find(type);
    return found==profile->liveTypeCounts.end()?0:int(found->second);
}
inline int originalAdvisorCategoryCount(const OriginalBuildingProfile* profile,bool (*predicate)(uint16_t)){
    if(!profile)return 0;
    int total=0;
    for(const auto& entry:profile->liveTypeCounts)if(predicate(entry.first))total+=int(entry.second);
    return total;
}

}

// ---------------------------------------------------------------------------
// Imperial lacquer palette shared by the advisor chrome. Kept in this header so
// the panel is self-contained and does not depend on private classes in main.mm
// (or another worker's palette header).
// ---------------------------------------------------------------------------
static inline NSColor* OriginalAdvisorLacquerColor(void) {
    return [NSColor colorWithCalibratedRed:0.125 green:0.085 blue:0.048 alpha:1.0];
}
static inline NSColor* OriginalAdvisorLacquerWellColor(void) {
    return [NSColor colorWithCalibratedRed:0.082 green:0.055 blue:0.030 alpha:1.0];
}
static inline NSColor* OriginalAdvisorGoldColor(void) {
    return [NSColor colorWithCalibratedRed:0.80 green:0.62 blue:0.30 alpha:1.0];
}
static inline NSColor* OriginalAdvisorBrightGoldColor(void) {
    return [NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.49 alpha:1.0];
}
static inline NSColor* OriginalAdvisorGoldTextColor(void) {
    return [NSColor colorWithCalibratedRed:0.96 green:0.84 blue:0.55 alpha:1.0];
}
static inline NSColor* OriginalAdvisorIvoryColor(void) {
    return [NSColor colorWithCalibratedRed:0.96 green:0.91 blue:0.78 alpha:1.0];
}
static inline NSColor* OriginalAdvisorDimGoldColor(void) {
    return [NSColor colorWithCalibratedRed:0.76 green:0.65 blue:0.44 alpha:1.0];
}
// PingFang SC carries the game's Chinese voice; fall back to the macOS system
// font when the family is unavailable so builds never depend on it.
static inline NSFont* OriginalAdvisorFont(CGFloat size,BOOL semibold) {
    NSString* name=semibold?@"PingFangSC-Semibold":@"PingFangSC-Regular";
    NSFont* font=[NSFont fontWithName:name size:size];
    if(font)return font;
    return semibold?[NSFont systemFontOfSize:size weight:NSFontWeightSemibold]:
                   [NSFont systemFontOfSize:size];
}
static inline NSFont* OriginalAdvisorDigitFont(CGFloat size) {
    return [NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightMedium];
}

// Lacquer backdrop with the double carved-gold frame used by the city chrome.
@interface OriginalAdvisorBackdropView : NSView
@end
@implementation OriginalAdvisorBackdropView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const NSRect bounds=self.bounds;
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:0.155 green:0.104 blue:0.058 alpha:1.0]
        endingColor:[NSColor colorWithCalibratedRed:0.095 green:0.064 blue:0.036 alpha:1.0]];
    [gradient drawInRect:bounds angle:90];
    NSBezierPath* outer=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,0.5,0.5)];
    [OriginalAdvisorGoldColor() setStroke];outer.lineWidth=1.0;[outer stroke];
    NSBezierPath* inner=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,4.5,4.5)];
    [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.28] setStroke];
    inner.lineWidth=1.0;[inner stroke];
}
@end

// Dark tab strip that sits above the tab pages. It owns the gold bottom rule and
// re-tiles its child plates (all still NSButtons with target/action semantics).
@interface OriginalAdvisorTabBarView : NSView
- (void)arrangeButtons;
@end
@implementation OriginalAdvisorTabBarView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [OriginalAdvisorLacquerColor() setFill];NSRectFill(self.bounds);
    [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.55] setFill];
    NSRectFill(NSMakeRect(0,0,NSWidth(self.bounds),1));
}
- (void)setFrameSize:(NSSize)newSize {
    [super setFrameSize:newSize];
    [self arrangeButtons];
}
- (void)arrangeButtons {
    const NSUInteger count=self.subviews.count;
    if(!count)return;
    const CGFloat gap=6.0;
    CGFloat width=(NSWidth(self.bounds)-gap*CGFloat(count-1))/CGFloat(count);
    if(width<24.0)width=24.0;
    CGFloat x=0;
    for(NSView* view in self.subviews){
        view.frame=NSMakeRect(x,2,width,MAX(1.0,NSHeight(self.bounds)-4));
        x+=width+gap;
    }
}
@end

// Carved lacquer-and-gold plate used for tabs and the tax/wage/labor steppers.
// mouseDown:/mouseUp: never run a tracking loop, so real clicks and
// -performClick: both fire immediately in automated tests.
@interface OriginalAdvisorChromeButton : NSButton {
    BOOL _hovered;
    BOOL _pressed;
    NSTrackingArea* _hoverTracking;
}
@end
@implementation OriginalAdvisorChromeButton
- (instancetype)initWithFrame:(NSRect)frame {
    self=[super initWithFrame:frame];
    if(self){
        [self setButtonType:NSButtonTypeMomentaryPushIn];
        self.bezelStyle=NSBezelStyleSmallSquare;
        self.focusRingType=NSFocusRingTypeNone;
        self.font=OriginalAdvisorFont(12.0,YES);
    }
    return self;
}
- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    if(_hoverTracking)[self removeTrackingArea:_hoverTracking];
    _hoverTracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseEnteredAndExited|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_hoverTracking];
}
- (void)mouseEntered:(NSEvent*)event {(void)event;_hovered=YES;self.needsDisplay=YES;}
- (void)mouseExited:(NSEvent*)event {(void)event;_hovered=NO;_pressed=NO;self.needsDisplay=YES;}
- (void)mouseDown:(NSEvent*)event {
    if(!self.enabled)return;
    const NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    _pressed=NSPointInRect(point,self.bounds);self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const BOOL wasPressed=_pressed;_pressed=NO;self.needsDisplay=YES;
    if(!wasPressed||!self.enabled)return;
    const NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    if(NSPointInRect(point,self.bounds))[self sendAction:self.action to:self.target];
}
- (void)setEnabled:(BOOL)enabled {
    [super setEnabled:enabled];
    self.needsDisplay=YES;
}
- (void)setState:(NSControlStateValue)state {
    [super setState:state];
    self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    const BOOL active=self.enabled;
    const BOOL selected=self.state==NSControlStateValueOn;
    const BOOL pressed=_pressed||self.highlighted;
    const BOOL lit=active&&(_hovered||pressed);
    CGFloat red=.185,green=.120,blue=.060;
    if(!active){red=.115;green=.082;blue=.047;}
    else if(pressed){red=.300;green=.190;blue=.082;}
    else if(selected){red=.300;green=.185;blue=.078;}
    else if(_hovered){red=.250;green=.160;blue=.076;}
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.5,0.5)
        xRadius:3 yRadius:3];
    NSColor* top=[NSColor colorWithCalibratedRed:red*1.22 green:green*1.22 blue:blue*1.15 alpha:active?1.0:0.55];
    NSColor* bottom=[NSColor colorWithCalibratedRed:red*0.72 green:green*0.72 blue:blue*0.72 alpha:active?1.0:0.55];
    [[[NSGradient alloc] initWithStartingColor:top endingColor:bottom] drawInBezierPath:plate angle:90];
    NSColor* gold=(lit||selected)?OriginalAdvisorBrightGoldColor():
        [OriginalAdvisorGoldColor() colorWithAlphaComponent:active?0.92:0.32];
    [gold setStroke];plate.lineWidth=(lit||selected)?1.6:1.0;[plate stroke];
    if(selected){
        [[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:active?0.92:0.32] setFill];
        NSRectFill(NSMakeRect(5,2,MAX(0.0,NSWidth(self.bounds)-10),2));
    }
    if(self.title.length){
        NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
        style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
        NSColor* textColor=!active?[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.38]:
            (selected?[NSColor colorWithCalibratedRed:1.0 green:0.95 blue:0.76 alpha:1.0]:
                      OriginalAdvisorIvoryColor());
        NSDictionary* attributes=@{
            NSFontAttributeName:self.font?self.font:OriginalAdvisorFont(12.0,YES),
            NSForegroundColorAttributeName:textColor,
            NSParagraphStyleAttributeName:style};
        const NSSize textSize=[self.title sizeWithAttributes:attributes];
        const NSRect textRect=NSMakeRect(6,(NSHeight(self.bounds)-textSize.height)/2.0,
            MAX(1.0,NSWidth(self.bounds)-12),textSize.height+1);
        [self.title drawInRect:textRect withAttributes:attributes];
    }
}
@end

// The Advisor window: seven NSTabView pages covering every Emperor advisor
// family. Tab titles stay in Chinese to match the game's own menus.
@interface OriginalAdvisorsPanel : NSPanel <NSTabViewDelegate> {
    NSTabView* _tabs;
    OriginalAdvisorTabBarView* _tabBar;
    NSMutableArray<NSButton*>* _tabButtons;
    NSTextField* _financeSummary;
    NSTextField* _financeTax;
    NSTextField* _financeWages;
    NSButton* _taxDown;
    NSButton* _taxUp;
    NSButton* _wagesDown;
    NSButton* _wagesUp;
    NSMutableArray<NSTextField*>* _laborValues;
    NSTextView* _agricultureText;
    NSTextView* _safetyText;
    NSTextView* _religionText;
    NSTextView* _militaryText;
    NSTextView* _goalsText;
    BOOL _hasCity;
}
@property(nonatomic,copy) void (^onTaxAdjust)(int direction);
@property(nonatomic,copy) void (^onWageAdjust)(int direction);
@property(nonatomic,copy) void (^onLaborAdjust)(unsigned category,int direction);
- (void)applySnapshot:(const game_lab::AdvisorsSnapshot&)snapshot;
- (void)showCentered;
- (NSTextView*)addInfoTab:(NSString*)title;
- (void)buildFinanceTab;
- (void)buildLaborTab;
@end

@interface OriginalAdvisorsPanel ()
- (NSTabViewItem*)addTabItem:(NSString*)title view:(NSView*)view;
- (void)refreshTabBar;
- (void)syncTabSelection;
- (void)selectTabFromButton:(NSButton*)sender;
@end

@implementation OriginalAdvisorsPanel
- (instancetype)init {
    const NSRect content=NSMakeRect(0,0,820,600);
    if(!(self=[super initWithContentRect:content
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskUtilityWindow
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"内政大臣";
    self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;
    self.floatingPanel=YES;
    self.minSize=NSMakeSize(720,560);
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.backgroundColor=OriginalAdvisorLacquerColor();
    OriginalAdvisorBackdropView* backdrop=[[OriginalAdvisorBackdropView alloc] initWithFrame:content];
    backdrop.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    self.contentView=backdrop;
    const CGFloat width=content.size.width,height=content.size.height;
    _tabs=[[NSTabView alloc] initWithFrame:NSMakeRect(10,10,width-20,height-70)];
    _tabs.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    _tabs.tabViewType=NSNoTabsNoBorder;
    _tabs.drawsBackground=NO;
    _tabs.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _tabs.delegate=self;
    [backdrop addSubview:_tabs];
    _tabBar=[[OriginalAdvisorTabBarView alloc] initWithFrame:NSMakeRect(10,height-52,width-20,36)];
    _tabBar.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [backdrop addSubview:_tabBar];
    _tabButtons=[NSMutableArray array];
    [self buildFinanceTab];
    [self buildLaborTab];
    _agricultureText=[self addInfoTab:@"农业与工业"];
    _safetyText=[self addInfoTab:@"安全与卫生"];
    _religionText=[self addInfoTab:@"宗教与娱乐"];
    _militaryText=[self addInfoTab:@"军事"];
    _goalsText=[self addInfoTab:@"奇观与目标"];
    [_tabs selectTabViewItemAtIndex:0];
    [self refreshTabBar];
    [self center];
    return self;
}
- (NSTabViewItem*)addTabItem:(NSString*)title view:(NSView*)view {
    NSTabViewItem* item=[[NSTabViewItem alloc] initWithIdentifier:title];
    item.label=title;item.view=view;[_tabs addTabViewItem:item];
    [self refreshTabBar];
    return item;
}
- (void)refreshTabBar {
    if(!_tabBar)return;
    for(NSView* view in [_tabBar.subviews copy])[view removeFromSuperview];
    [_tabButtons removeAllObjects];
    const NSInteger count=[_tabs numberOfTabViewItems];
    const NSInteger selected=count>0?[_tabs indexOfTabViewItem:_tabs.selectedTabViewItem]:NSNotFound;
    for(NSInteger index=0;index<count;++index){
        NSTabViewItem* item=[_tabs tabViewItemAtIndex:index];
        OriginalAdvisorChromeButton* button=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSZeroRect];
        button.title=item.label?item.label:@"";
        button.target=self;button.action=@selector(selectTabFromButton:);
        button.tag=index;
        button.font=OriginalAdvisorFont(12.0,YES);
        button.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-tab-%ld",(long)index];
        button.state=(index==selected)?NSControlStateValueOn:NSControlStateValueOff;
        [_tabBar addSubview:button];
        [_tabButtons addObject:button];
    }
    [_tabBar arrangeButtons];
    [self syncTabSelection];
}
- (void)syncTabSelection {
    const NSInteger selected=[_tabs numberOfTabViewItems]>0?
        [_tabs indexOfTabViewItem:_tabs.selectedTabViewItem]:NSNotFound;
    for(NSUInteger index=0;index<_tabButtons.count;++index)
        _tabButtons[index].state=(NSInteger(index)==selected)?NSControlStateValueOn:NSControlStateValueOff;
}
- (void)selectTabFromButton:(NSButton*)sender {
    const NSInteger index=sender.tag;
    if(index<0||index>=[_tabs numberOfTabViewItems])return;
    [_tabs selectTabViewItemAtIndex:index];
    [self syncTabSelection];
}
- (void)tabView:(NSTabView*)tabView didSelectTabViewItem:(NSTabViewItem*)tabViewItem {
    (void)tabView;(void)tabViewItem;[self syncTabSelection];
}
- (NSTextView*)addInfoTab:(NSString*)title {
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(14,14,692,452)];
    scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    scroll.hasVerticalScroller=YES;scroll.borderType=NSNoBorder;scroll.drawsBackground=YES;
    scroll.backgroundColor=OriginalAdvisorLacquerWellColor();
    scroll.contentView.backgroundColor=OriginalAdvisorLacquerWellColor();
    scroll.contentView.drawsBackground=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    scroll.wantsLayer=YES;scroll.layer.cornerRadius=3.0;
    scroll.layer.borderWidth=1.0;
    scroll.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.36].CGColor;
    NSTextView* text=[[NSTextView alloc] initWithFrame:scroll.contentView.bounds];
    text.editable=NO;text.selectable=YES;text.verticallyResizable=YES;text.horizontallyResizable=NO;
    text.textContainer.widthTracksTextView=YES;
    text.font=OriginalAdvisorFont(13.0,NO);
    text.textColor=OriginalAdvisorIvoryColor();
    text.backgroundColor=OriginalAdvisorLacquerWellColor();
    text.drawsBackground=YES;
    text.insertionPointColor=OriginalAdvisorBrightGoldColor();
    text.textContainerInset=NSMakeSize(18,16);
    text.autoresizingMask=NSViewWidthSizable;
    scroll.documentView=text;[page addSubview:scroll];
    [self addTabItem:title view:page];
    return text;
}
- (NSAttributedString*)formattedReport:(NSString*)raw sectionTitle:(NSString*)sectionTitle accentLine:(NSString*)accentLine {
    NSMutableAttributedString* doc=[[NSMutableAttributedString alloc] init];
    auto append=[&](NSString* str,NSDictionary* attrs){
        if(!str.length)return;
        [doc appendAttributedString:[[NSAttributedString alloc] initWithString:str attributes:attrs]];
    };
    NSMutableParagraphStyle* bannerStyle=[[NSMutableParagraphStyle alloc] init];
    bannerStyle.paragraphSpacing=4.0;
    bannerStyle.lineSpacing=2.0;
    NSDictionary* bannerAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(15.5,YES),
        NSForegroundColorAttributeName:OriginalAdvisorBrightGoldColor(),
        NSParagraphStyleAttributeName:bannerStyle};
    NSMutableParagraphStyle* ruleStyle=[[NSMutableParagraphStyle alloc] init];
    ruleStyle.paragraphSpacing=10.0;
    NSDictionary* ruleAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(10.0,NO),
        NSForegroundColorAttributeName:[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.55],
        NSParagraphStyleAttributeName:ruleStyle};
    NSMutableParagraphStyle* sectionStyle=[[NSMutableParagraphStyle alloc] init];
    sectionStyle.paragraphSpacingBefore=10.0;
    sectionStyle.paragraphSpacing=4.0;
    NSDictionary* sectionAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(13.5,YES),
        NSForegroundColorAttributeName:OriginalAdvisorGoldTextColor(),
        NSParagraphStyleAttributeName:sectionStyle};
    NSMutableParagraphStyle* accentStyle=[[NSMutableParagraphStyle alloc] init];
    accentStyle.paragraphSpacing=8.0;
    NSDictionary* accentAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(13.5,YES),
        NSForegroundColorAttributeName:OriginalAdvisorBrightGoldColor(),
        NSParagraphStyleAttributeName:accentStyle};
    NSMutableParagraphStyle* bodyStyle=[[NSMutableParagraphStyle alloc] init];
    bodyStyle.lineSpacing=5.0;
    bodyStyle.paragraphSpacing=6.0;
    bodyStyle.headIndent=16.0;
    NSDictionary* bodyAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(13.0,NO),
        NSForegroundColorAttributeName:OriginalAdvisorIvoryColor(),
        NSParagraphStyleAttributeName:bodyStyle};
    NSMutableParagraphStyle* metricLabelStyle=[[NSMutableParagraphStyle alloc] init];
    metricLabelStyle.lineSpacing=4.0;
    metricLabelStyle.paragraphSpacing=4.0;
    metricLabelStyle.headIndent=16.0;
    NSDictionary* metricLabelAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(13.0,NO),
        NSForegroundColorAttributeName:OriginalAdvisorIvoryColor(),
        NSParagraphStyleAttributeName:metricLabelStyle};
    NSDictionary* bulletAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(12.0,YES),
        NSForegroundColorAttributeName:OriginalAdvisorGoldColor(),
        NSParagraphStyleAttributeName:metricLabelStyle};
    NSDictionary* numberAttrs=@{
        NSFontAttributeName:OriginalAdvisorDigitFont(13.0),
        NSForegroundColorAttributeName:OriginalAdvisorBrightGoldColor(),
        NSParagraphStyleAttributeName:metricLabelStyle};
    NSDictionary* dimAttrs=@{
        NSFontAttributeName:OriginalAdvisorFont(12.5,NO),
        NSForegroundColorAttributeName:OriginalAdvisorDimGoldColor(),
        NSParagraphStyleAttributeName:bodyStyle};

    if(sectionTitle.length){
        append([NSString stringWithFormat:@"◆ %@\n",sectionTitle],bannerAttrs);
        append(@"────────────────────────────────────────────\n",ruleAttrs);
    }
    if(accentLine.length){
        append([accentLine stringByAppendingString:@"\n"],accentAttrs);
    }

    NSString* source=raw?:@"";
    NSArray<NSString*>* lines=[source componentsSeparatedByString:@"\n"];
    BOOL sawContent=NO;
    for(NSUInteger idx=0;idx<lines.count;++idx){
        NSString* trimmed=[lines[idx] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
        if(!trimmed.length){
            if(sawContent)append(@"\n",bodyAttrs);
            continue;
        }
        sawContent=YES;
        const BOOL isHeading=![trimmed containsString:@" · "]&&
            ![trimmed containsString:@"："]&&![trimmed containsString:@":"]&&
            trimmed.length<=16&&
            ([trimmed hasSuffix:@"概览"]||[trimmed hasSuffix:@"设施"]||[trimmed hasSuffix:@"场所"]||
             [trimmed hasSuffix:@"防御"]||[trimmed hasSuffix:@"进度"]||[trimmed hasSuffix:@"报告"]);
        if(isHeading){
            append([NSString stringWithFormat:@"▪ %@\n",trimmed],sectionAttrs);
            continue;
        }
        if([trimmed containsString:@"尚无"]||[trimmed containsString:@"暂时无法"]||
           [trimmed containsString:@"没有指定"]||[trimmed containsString:@"没有可读"]||
           [trimmed containsString:@"尚未开始"]){
            append([trimmed stringByAppendingString:@"\n"],dimAttrs);
            continue;
        }
        // Split compact "A 1 · B 2" rows into bulleted metric lines for quick scanning.
        NSArray<NSString*>* parts=[trimmed componentsSeparatedByString:@" · "];
        for(NSString* part in parts){
            NSString* item=[part stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
            if(!item.length)continue;
            append(@"  •  ",bulletAttrs);
            // Highlight numbers in bright monospaced gold for immediate readability.
            NSRegularExpression* rx=[NSRegularExpression regularExpressionWithPattern:@"[0-9]+(?:/[0-9]+)?%?" options:0 error:nil];
            NSArray<NSTextCheckingResult*>* matches=rx?[rx matchesInString:item options:0 range:NSMakeRange(0,item.length)]:@[];
            NSUInteger cursor=0;
            for(NSTextCheckingResult* m in matches){
                if(m.range.location>cursor){
                    append([item substringWithRange:NSMakeRange(cursor,m.range.location-cursor)],metricLabelAttrs);
                }
                append([item substringWithRange:m.range],numberAttrs);
                cursor=NSMaxRange(m.range);
            }
            if(cursor<item.length)append([item substringFromIndex:cursor],metricLabelAttrs);
            append(@"\n",metricLabelAttrs);
        }
    }
    return doc;
}
- (void)setReportTextView:(NSTextView*)view raw:(NSString*)raw sectionTitle:(NSString*)sectionTitle accentLine:(NSString*)accentLine {
    [view.textStorage setAttributedString:[self formattedReport:raw sectionTitle:sectionTitle accentLine:accentLine]];
}
- (void)buildFinanceTab {
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    _financeSummary=[NSTextField wrappingLabelWithString:@"尚无城市数据。"];
    _financeSummary.frame=NSMakeRect(24,330,660,120);
    _financeSummary.maximumNumberOfLines=6;_financeSummary.font=OriginalAdvisorFont(14.0,NO);
    _financeSummary.textColor=OriginalAdvisorIvoryColor();
    _financeSummary.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:_financeSummary];
    NSTextField* taxLabel=[NSTextField labelWithString:@"税率"];
    taxLabel.frame=NSMakeRect(24,250,80,24);taxLabel.font=OriginalAdvisorFont(14.0,YES);
    taxLabel.textColor=OriginalAdvisorGoldTextColor();taxLabel.autoresizingMask=NSViewMinYMargin;
    [page addSubview:taxLabel];
    _financeTax=[NSTextField labelWithString:@"—"];
    _financeTax.frame=NSMakeRect(104,250,120,24);_financeTax.font=OriginalAdvisorDigitFont(15.0);
    _financeTax.textColor=OriginalAdvisorIvoryColor();_financeTax.autoresizingMask=NSViewMinYMargin;
    [page addSubview:_financeTax];
    _taxDown=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(240,246,100,30)];
    _taxDown.title=@"− 降低";_taxDown.target=self;_taxDown.action=@selector(taxDown:);
    _taxDown.accessibilityIdentifier=@"original-advisor-tax-down";
    _taxDown.autoresizingMask=NSViewMinYMargin;[page addSubview:_taxDown];
    _taxUp=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(348,246,100,30)];
    _taxUp.title=@"+ 提高";_taxUp.target=self;_taxUp.action=@selector(taxUp:);
    _taxUp.accessibilityIdentifier=@"original-advisor-tax-up";
    _taxUp.autoresizingMask=NSViewMinYMargin;[page addSubview:_taxUp];
    NSTextField* wageLabel=[NSTextField labelWithString:@"工资"];
    wageLabel.frame=NSMakeRect(24,200,80,24);wageLabel.font=OriginalAdvisorFont(14.0,YES);
    wageLabel.textColor=OriginalAdvisorGoldTextColor();wageLabel.autoresizingMask=NSViewMinYMargin;
    [page addSubview:wageLabel];
    _financeWages=[NSTextField labelWithString:@"—"];
    _financeWages.frame=NSMakeRect(104,200,120,24);_financeWages.font=OriginalAdvisorDigitFont(15.0);
    _financeWages.textColor=OriginalAdvisorIvoryColor();_financeWages.autoresizingMask=NSViewMinYMargin;
    [page addSubview:_financeWages];
    _wagesDown=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(240,196,100,30)];
    _wagesDown.title=@"− 降低";_wagesDown.target=self;_wagesDown.action=@selector(wagesDown:);
    _wagesDown.accessibilityIdentifier=@"original-advisor-wage-down";
    _wagesDown.autoresizingMask=NSViewMinYMargin;[page addSubview:_wagesDown];
    _wagesUp=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(348,196,100,30)];
    _wagesUp.title=@"+ 提高";_wagesUp.target=self;_wagesUp.action=@selector(wagesUp:);
    _wagesUp.accessibilityIdentifier=@"original-advisor-wage-up";
    _wagesUp.autoresizingMask=NSViewMinYMargin;[page addSubview:_wagesUp];
    NSTextField* note=[NSTextField wrappingLabelWithString:@"点击按钮立即调整一档。调整税率或工资时，国库余额不会立即变化。"];
    note.frame=NSMakeRect(24,90,660,48);note.font=OriginalAdvisorFont(12.0,NO);
    note.textColor=OriginalAdvisorDimGoldColor();note.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:note];
    [self addTabItem:@"人口与财政" view:page];
}
- (void)buildLaborTab {
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    NSArray<NSString*>* names=@[@"农业",@"工业",@"商业",@"安全",@"政府",@"娱乐",@"宗教",@"军事",@"奇观"];
    _laborValues=[NSMutableArray array];
    CGFloat y=420;
    for(NSUInteger i=0;i<names.count;++i){
        NSTextField* name=[NSTextField labelWithString:names[i]];
        name.frame=NSMakeRect(28,y,120,24);name.font=OriginalAdvisorFont(14.0,NO);
        name.textColor=OriginalAdvisorIvoryColor();name.autoresizingMask=NSViewMinYMargin;
        [page addSubview:name];
        NSTextField* value=[NSTextField labelWithString:@"—"];
        value.frame=NSMakeRect(156,y,80,24);value.alignment=NSTextAlignmentRight;
        value.font=OriginalAdvisorDigitFont(15.0);value.textColor=OriginalAdvisorIvoryColor();
        value.autoresizingMask=NSViewMinYMargin;[page addSubview:value];
        [_laborValues addObject:value];
        OriginalAdvisorChromeButton* down=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(256,y-2,52,28)];
        down.title=@"−";down.target=self;down.action=@selector(laborDown:);
        down.tag=NSInteger(i);down.font=OriginalAdvisorFont(14.0,YES);
        down.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-down-%lu",(unsigned long)i];
        down.autoresizingMask=NSViewMinYMargin;[page addSubview:down];
        OriginalAdvisorChromeButton* up=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(316,y-2,52,28)];
        up.title=@"+";up.target=self;up.action=@selector(laborUp:);
        up.tag=NSInteger(i);up.font=OriginalAdvisorFont(14.0,YES);
        up.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-up-%lu",(unsigned long)i];
        up.autoresizingMask=NSViewMinYMargin;[page addSubview:up];
        y-=36;
    }
    NSTextField* note=[NSTextField wrappingLabelWithString:@"优先级 0–5 由原版劳工分配器消费；提高会重新分配现有工人。"];
    note.frame=NSMakeRect(28,20,660,40);note.font=OriginalAdvisorFont(12.0,NO);
    note.textColor=OriginalAdvisorDimGoldColor();note.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:note];
    [self addTabItem:@"劳工与优先级" view:page];
}
- (void)taxDown:(id)sender {(void)sender;if(_hasCity&&self.onTaxAdjust)self.onTaxAdjust(-1);}
- (void)taxUp:(id)sender {(void)sender;if(_hasCity&&self.onTaxAdjust)self.onTaxAdjust(1);}
- (void)wagesDown:(id)sender {(void)sender;if(_hasCity&&self.onWageAdjust)self.onWageAdjust(-1);}
- (void)wagesUp:(id)sender {(void)sender;if(_hasCity&&self.onWageAdjust)self.onWageAdjust(1);}
- (void)laborDown:(NSButton*)sender {if(_hasCity&&self.onLaborAdjust)self.onLaborAdjust(unsigned(sender.tag),-1);}
- (void)laborUp:(NSButton*)sender {if(_hasCity&&self.onLaborAdjust)self.onLaborAdjust(unsigned(sender.tag),1);}
- (void)applySnapshot:(const game_lab::AdvisorsSnapshot&)snapshot {
    _hasCity=snapshot.hasCity;
    snapshot.taxRate.configure(_taxDown,_taxUp);snapshot.wages.configure(_wagesDown,_wagesUp);
    _financeSummary.stringValue=snapshot.hasCity
        ?[NSString stringWithFormat:@"国库 %lld 金\n人口 %lld",(long long)snapshot.treasury,(long long)snapshot.population]
        :@"尚无城市数据。";
    if(!snapshot.financeSummary.empty())
        _financeSummary.stringValue=[_financeSummary.stringValue stringByAppendingFormat:@"\n%@",[NSString stringWithUTF8String:snapshot.financeSummary.c_str()]];
    _financeTax.stringValue=snapshot.taxRate.value(snapshot.taxRate.current);
    _financeWages.stringValue=snapshot.wages.value(snapshot.wages.current);
    for(NSUInteger i=0;i<_laborValues.count&&i<snapshot.laborPriorities.size();++i)
        _laborValues[i].stringValue=snapshot.hasCity?[NSString stringWithFormat:@"%d",snapshot.laborPriorities[i]]:@"—";
    [self setReportTextView:_agricultureText raw:[NSString stringWithUTF8String:snapshot.agricultureSummary.c_str()] sectionTitle:@"农业与工业" accentLine:nil];
    [self setReportTextView:_safetyText raw:[NSString stringWithUTF8String:snapshot.safetySummary.c_str()] sectionTitle:@"安全与卫生" accentLine:nil];
    [self setReportTextView:_religionText raw:[NSString stringWithUTF8String:snapshot.religionSummary.c_str()] sectionTitle:@"宗教与娱乐" accentLine:nil];
    NSString* milAccent=snapshot.hasCity?[NSString stringWithFormat:@"城市军事力量  %d",snapshot.militaryStrength]:nil;
    [self setReportTextView:_militaryText raw:[NSString stringWithUTF8String:snapshot.militarySummary.c_str()] sectionTitle:@"军事与防务" accentLine:milAccent];
    [self setReportTextView:_goalsText raw:[NSString stringWithUTF8String:snapshot.goalsSummary.c_str()] sectionTitle:@"奇观与目标" accentLine:nil];
}
- (void)showCentered {
    [self center];
    [self makeKeyAndOrderFront:nil];
}
@end