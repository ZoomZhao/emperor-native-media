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
#include "original_build_palette.hpp"
#include "original_agriculture_ministry.hpp"
#include "original_city_hud_values.hpp"
#include <array>
#include <optional>
#include <cstdint>
#include <string>
#include <vector>

namespace game_lab {
struct CityOverviewRow {
    NSString* title;
    NSString* value;
    bool alert;
};
using CityOverview=std::vector<CityOverviewRow>;

// HYPOTHESIS(city-summary-warnings): the palace button and the report
// categories are visible in DATA1024. Use live city readings, with warnings
// for pressure on housing, food, work, health, order, the treasury and
// buildings within 20% of a disaster. Original colour cutoffs are unbound.
inline CityOverview cityOverview(const OriginalCombinedState* city){
    CityOverview rows;
    if(!city||!city->buildingContext)return rows;
    const auto& c=*city->buildingContext;
    const auto reading=cityAgricultureReading(city);
    const auto vacancies=cityHousingVacancies(c);
    int housed=0,religion=0,entertainment=0,fire=0,damage=0,crime=0;
    for(const auto& [slot,item]:city->buildings){
        const auto& b=item.state.inputs;
        if(b.alive!=1&&b.alive!=3)continue;
        if(b.fireRisk>=800)++fire;
        if(b.damageRisk>=800)++damage;
        if(!b.house||b.residents<=0)continue;
        const auto& h=*b.house;
        housed+=b.residents;
        if(h[9]||h[10]||h[11]||h[12])religion+=b.residents;
        if(h[38]||h[39]||h[41])entertainment+=b.residents;
    }
    for(const auto& [id,f]:city->figures.figures)
        if(f.alive==1&&(f.type==15||f.type==16||f.type==17))++crime;
    auto row=[&](NSString* name,NSString* text,bool alert=false){rows.push_back({name,text?:@"—",alert});};
    const auto* l=c.labor?&*c.labor:nullptr;
    row(@"声望",l?[NSString stringWithFormat:@"民心 %d　%@",l->sentiment,
        l->sentiment>=50?@"人们希望迁入":l->sentiment<36?@"人们希望迁出":@"迁居意愿平稳"]:nil,l&&l->sentiment<36);
    row(@"住房",vacancies?[NSString stringWithFormat:@"已入住 %d 人　还可入住 %llu 人",housed,
        (unsigned long long)*vacancies]:[NSString stringWithFormat:@"已入住 %d 人",housed],housed&&vacancies&&!*vacancies);
    row(@"食物产量",reading.forecastPeople?[NSString stringWithFormat:@"预计可供养 %d 人",*reading.forecastPeople]:nil,
        reading.forecastPeople&&reading.people&&*reading.forecastPeople<*reading.people);
    row(@"食物储备",reading.storedMonths&&reading.stockedKinds?[NSString stringWithFormat:@"存粮 %d 个月　磨坊有 %u 种食物",
        *reading.storedMonths,*reading.stockedKinds]:nil,housed&&reading.storedMonths&&*reading.storedMonths<2);
    const auto* jobs=c.cityEmployment?&*c.cityEmployment:nullptr;
    row(@"就业",jobs?[NSString stringWithFormat:@"在职 %d 人　失业 %d 人　缺工 %d 人",jobs->employed,jobs->unemployed,jobs->shortage]:nil,
        jobs&&(jobs->shortage>0||jobs->unemploymentPercent>=10));
    row(@"健康状况",l?[NSString stringWithFormat:@"健康指数 %d",l->health]:nil,housed&&l&&l->health<=40);
    row(@"动乱",crime?[NSString stringWithFormat:@"城中有 %d 名劫匪或盗贼",crime]:@"未发现劫匪或盗贼",crime>0);
    row(@"财政",c.treasury?[NSString stringWithFormat:@"国库 %d 金",*c.treasury]:nil,c.treasury&&*c.treasury<0);
    row(@"娱乐",[NSString stringWithFormat:@"%d 人享有娱乐服务",entertainment]);
    row(@"宗教",[NSString stringWithFormat:@"%d 人享有宗教服务",religion]);
    row(@"安全",[NSString stringWithFormat:@"火险较高 %d 栋　倒塌风险较高 %d 栋",fire,damage],fire||damage);
    return rows;
}
}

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
struct CityAdvisorHistory {
    std::vector<int32_t> monthly;
    std::optional<int32_t> year;
    std::optional<unsigned> month;
    std::array<int64_t,2> residents{};
    std::string summary;

    NSString* label(size_t index) const {
        if(index>=monthly.size())return @"—";
        if(!year||!month||*month>11)return [NSString stringWithFormat:@"第 %zu 月",index+1];
        const int elapsed=int(monthly.size()-1-index);
        const int relative=int(*month)-elapsed;
        const int years=relative>=0?0:(11-relative)/12;
        const auto date=originalCityHudYear(originalBuildingSub32(*year,years));
        return [NSString stringWithFormat:@"%@%lld 年 %d 月",date.bce?@"前":@"",
            (long long)date.displayYear,relative+12*years+1];
    }
};
inline CityAdvisorHistory cityAdvisorHistory(const OriginalBuildingUpdateContext& c){
    CityAdvisorHistory result;
    result.year=c.elapsedYears;result.month=c.month;
    if(c.cycleTail&&c.cycleTail->populationHistory){
        const auto& h=*c.cycleTail->populationHistory;
        const int capacity=int(h.values.size());
        const int count=std::clamp(h.count,0,capacity);
        if(h.cursor>=0&&h.cursor<capacity)
            for(int n=count;n>0;--n)result.monthly.push_back(h.values[size_t((h.cursor+capacity-n)%capacity)]);
    }
    if(c.buildings&&c.buildingInputs)for(const auto& [slot,building]:*c.buildings){
        const auto it=c.buildingInputs->find(slot);
        if(it==c.buildingInputs->end()||building.type<2||building.type>16)continue;
        const auto& input=it->second;
        if(input.alive==1&&input.house&&input.residents>0)result.residents[building.type>=11]+=input.residents;
    }
    result.summary=[cityPopulationLines(&c) componentsJoinedByString:@" "].UTF8String;
    return result;
}
struct CityAdvisorFood {
    std::optional<OriginalBuildingFoodForecast> forecast;
    std::array<std::optional<int32_t>,10> stocks;
    std::string summary;
};
inline CityAdvisorFood cityAdvisorFood(const OriginalCombinedState& city){
    CityAdvisorFood result;
    if(!city.buildingContext)return result;
    const auto& c=*city.buildingContext;
    OriginalBuildingFoodForecast forecast;
    if(originalBuildingCalculateFoodForecast(c,forecast)==OriginalBuildingUpdateBlocker::None)result.forecast=forecast;
    if(c.cityDerived&&c.foodCalls)
        for(unsigned i=1;i<result.stocks.size();++i)
            if(c.cityDerived->millFood[i]>=0)result.stocks[i]=c.cityDerived->millFood[i];
    result.summary=[cityAgricultureLines(cityAgricultureReading(&city)) componentsJoinedByString:@" "].UTF8String;
    return result;
}

// Snapshot handed to the advisor window. Strings are pre-formatted by the App
// from the active AppMapSurface/OriginalCombinedState; the panel never invents
// gameplay state of its own.
struct AdvisorsSnapshot {
    CityOverview overview;
    bool hasCity=false;
    int64_t treasury=0;
    int64_t population=0;
    CityRatePreview taxRate,wages;
    std::array<int32_t,9> laborPriorities{};
    CityAdvisorHistory history;
    CityAdvisorFood food;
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

static inline void OriginalAdvisorDrawImperialFrame(NSRect bounds,BOOL isFlipped) {
    NSGradient* gradient=[[NSGradient alloc] initWithStartingColor:
        [NSColor colorWithCalibratedRed:0.162 green:0.108 blue:0.060 alpha:1.0]
        endingColor:[NSColor colorWithCalibratedRed:0.084 green:0.055 blue:0.030 alpha:1.0]];
    [gradient drawInRect:bounds angle:isFlipped?90.0:-90.0];
    // Subtle top lacquer sheen
    const CGFloat sheenH=std::min<CGFloat>(44.0,NSHeight(bounds)*0.25);
    if(sheenH>4.0){
        const NSRect sheenRect=isFlipped?NSMakeRect(1,1,MAX(0.0,NSWidth(bounds)-2),sheenH)
                                        :NSMakeRect(1,NSMaxY(bounds)-sheenH-1,MAX(0.0,NSWidth(bounds)-2),sheenH);
        NSGradient* sheen=[[NSGradient alloc] initWithStartingColor:
            [NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.50 alpha:0.055]
            endingColor:[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.50 alpha:0.0]];
        [sheen drawInRect:sheenRect angle:isFlipped?90.0:-90.0];
    }
    NSBezierPath* outer=[NSBezierPath bezierPathWithRect:NSInsetRect(bounds,0.6,0.6)];
    [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.95] setStroke];
    outer.lineWidth=1.2;[outer stroke];
    if(NSWidth(bounds)>24.0&&NSHeight(bounds)>24.0){
        const NSRect innerRect=NSInsetRect(bounds,5.5,5.5);
        NSBezierPath* inner=[NSBezierPath bezierPathWithRect:innerRect];
        [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.32] setStroke];
        inner.lineWidth=1.0;[inner stroke];
        // Classical Chinese double-corner fret accents
        if(NSWidth(bounds)>=160.0&&NSHeight(bounds)>=110.0){
            const CGFloat arm=11.0,box=4.0;
            NSBezierPath* frets=[NSBezierPath bezierPath];
            const CGFloat x0=NSMinX(innerRect),x1=NSMaxX(innerRect);
            const CGFloat y0=NSMinY(innerRect),y1=NSMaxY(innerRect);
            auto addCorner=[&](CGFloat cx,CGFloat cy,CGFloat dx,CGFloat dy){
                [frets moveToPoint:NSMakePoint(cx,cy+dy*arm)];
                [frets lineToPoint:NSMakePoint(cx,cy)];
                [frets lineToPoint:NSMakePoint(cx+dx*arm,cy)];
                [frets appendBezierPathWithRect:NSMakeRect(
                    dx>0?cx:cx-box,dy>0?cy:cy-box,box,box)];
            };
            addCorner(x0,y0,1,1);
            addCorner(x1,y0,-1,1);
            addCorner(x0,y1,1,-1);
            addCorner(x1,y1,-1,-1);
            [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.62] setStroke];
            frets.lineWidth=1.0;[frets stroke];
        }
    }
}

static inline NSView* OriginalAdvisorMakeCardWell(NSRect frame,CGFloat alpha=0.92) {
    NSView* card=[[NSView alloc] initWithFrame:frame];
    card.wantsLayer=YES;
    card.layer.backgroundColor=[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:alpha].CGColor;
    card.layer.cornerRadius=4.0;
    card.layer.borderWidth=1.0;
    card.layer.borderColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.34].CGColor;
    return card;
}

// China_Paneling.BMP. Only the middle tiles repeat. Pin the end caps even
// when the AppKit frame is not a multiple of 16 (e.g. a resized report).
using CityPanelArt=NSDictionary<NSNumber*,NSImage*>;
static inline void drawCityPanelTiles(NSRect bounds,CityPanelArt* art,bool inset=false,BOOL respectFlipped=YES){
    const int side=inset?7:12,first=inset?492:348;
    const int w=int(std::ceil(NSWidth(bounds)/16)),h=int(std::ceil(NSHeight(bounds)/16));
    auto index=[side](int i,int n){return !i?0:i==n-1?side-1:1+(i-1)%(side-2);};
    NSDictionary* hints=@{NSImageHintInterpolation:@(NSImageInterpolationNone)};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        const CGFloat left=x==w-1?NSMaxX(bounds)-16:NSMinX(bounds)+16*x;
        const CGFloat bottom=y==h-1?NSMinY(bounds):NSMaxY(bounds)-16*(y+1);
        NSImage* tile=art[@(first+index(x,w)+side*index(y,h))];
        [tile drawInRect:NSMakeRect(left,bottom,16,16) fromRect:NSZeroRect
            operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:respectFlipped hints:hints];
    }
}

// HYPOTHESIS(city-panel-controls): the four-face families show the coloured,
// white, recessed and muted versions of one symbol. Use the same state
// order as the city action rail. Retain the named control without artwork.
static inline bool bindCityPanelButton(ImperialChromeButton* button,CityPanelArt* art,int first){
    if(!art[@(first)])return false;
    if(!button.accessibilityLabel.length)button.accessibilityLabel=button.title;
    if(!button.toolTip.length)button.toolTip=button.accessibilityLabel;
    button.faceArt=art[@(first)];button.faceArtHover=art[@(first+1)];
    button.faceArtSelected=art[@(first+2)];button.faceArtDisabled=art[@(first+3)];
    button.title=@"";
    return true;
}

// Original text has a sharp dark offset on the speckled bronze background.
static inline void shadowCityPanelLabel(NSTextField* label){
    NSShadow* shadow=[[NSShadow alloc] init];
    shadow.shadowColor=[NSColor colorWithCalibratedWhite:0 alpha:0.92];
    shadow.shadowOffset=NSMakeSize(1,-1);shadow.shadowBlurRadius=0;
    NSMutableAttributedString* text=[label.attributedStringValue mutableCopy];
    [text addAttribute:NSShadowAttributeName value:shadow range:NSMakeRange(0,text.length)];
    label.attributedStringValue=text;
}

// HYPOTHESIS(inspection-layout): reuse the measured bronze frame and worker
// recess on other city reports. Keep the authored fallback for missing data.
@interface OriginalAdvisorBackdropView : NSView
@property(nonatomic,strong) CityPanelArt* art;
@property(nonatomic) BOOL inset;
@end
@implementation OriginalAdvisorBackdropView
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    if(self.art)drawCityPanelTiles(self.bounds,self.art,self.inset);
    else OriginalAdvisorDrawImperialFrame(self.bounds,self.isFlipped);
}
@end

// The DATA1024 panel coordinates are measured from the top left.
static inline NSRect panelRect(NSView* parent,CGFloat x,CGFloat y,CGFloat w,CGFloat h){
    return NSMakeRect(x,parent.isFlipped?y:NSHeight(parent.bounds)-y-h,w,h);
}
static inline OriginalAdvisorBackdropView* panelField(NSView* parent,CityPanelArt* art,
                                                      NSRect frame,BOOL inset=YES){
    auto* field=[[OriginalAdvisorBackdropView alloc] initWithFrame:frame];
    field.art=art;field.inset=inset;[parent addSubview:field];return field;
}
@interface OriginalPanelText : NSTextField
@end
@implementation OriginalPanelText
- (void)drawRect:(NSRect)dirty {
    CGContextRef context=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(context);CGContextSetShouldSmoothFonts(context,false);
    [super drawRect:dirty];CGContextRestoreGState(context);
}
@end
static inline NSFont* panelFont(CGFloat size){
    return [NSFont fontWithName:@"PingFangSC-Light" size:size]?:OriginalAdvisorFont(size,NO);
}
static inline NSColor* panelGold(){
    return [NSColor colorWithSRGBRed:1 green:.85 blue:.36 alpha:1];
}
static inline NSTextField* panelLabel(NSView* parent,NSString* text,NSRect frame,
                                     NSColor* ink=NSColor.whiteColor,CGFloat size=12,
                                     NSTextAlignment align=NSTextAlignmentCenter){
    auto* label=[OriginalPanelText labelWithString:text];
    label.frame=frame;label.font=panelFont(size);
    label.textColor=ink;label.alignment=align;
    label.lineBreakMode=NSLineBreakByTruncatingTail;
    shadowCityPanelLabel(label);[parent addSubview:label];return label;
}

// The edge records have transparent interiors. Keep the copper beneath
// visible and overlap the ends for the original 25-point button height.
@interface OriginalPanelButton : ImperialChromeButton
@property(nonatomic,strong) CityPanelArt* art;
@end
@implementation OriginalPanelButton
- (BOOL)isFlipped {return NO;}
- (void)drawRect:(NSRect)dirty {
    const BOOL pressed=_pressed||self.highlighted;
    const int base=pressed?564:556;
    if(!_art[@(base)]||self.faceArt){[super drawRect:dirty];return;}
    const CGFloat w=NSWidth(self.bounds),h=NSHeight(self.bounds);
    auto tile=[&](int offset,CGFloat x,CGFloat y){
        [_art[@(base+offset)] drawInRect:NSMakeRect(x,y,16,16) fromRect:NSZeroRect
            operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES
            hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
    };
    for(CGFloat x=3;x<w-3;x+=16){tile(1,MIN(x,w-19),h-16);tile(5,MIN(x,w-19),0);}
    for(CGFloat y=3;y<h-3;y+=16){tile(7,0,MIN(y,h-19));tile(3,w-16,MIN(y,h-19));}
    tile(0,0,h-16);tile(2,w-16,h-16);tile(4,w-16,0);tile(6,0,0);
    NSColor* ink=!self.enabled?NSColor.lightGrayColor:_hovered?panelGold():NSColor.whiteColor;
    NSDictionary* attrs=@{NSFontAttributeName:panelFont(12),NSForegroundColorAttributeName:ink};
    const NSSize size=[self.title sizeWithAttributes:attrs];
    [self.title drawAtPoint:NSMakePoint(floor((w-size.width)/2)+pressed,floor((h-size.height)/2)-pressed)
            withAttributes:attrs];
}
@end
static inline OriginalPanelButton* panelButton(NSView* parent,CityPanelArt* art,NSRect rect,
                                              NSString* title,id target,SEL action,int face=0){
    auto* b=[[OriginalPanelButton alloc] initWithFrame:rect];
    b.title=title;b.target=target;b.action=action;b.accessibilityLabel=title;
    if(face)bindCityPanelButton(b,art,face);
    else b.art=art;
    [parent addSubview:b];return b;
}
static inline NSImageView* panelImage(NSView* parent,NSRect frame,NSImage* image){
    auto* view=[[NSImageView alloc] initWithFrame:frame];
    view.imageScaling=NSImageScaleProportionallyUpOrDown;
    view.image=image;[parent addSubview:view];return view;
}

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
    // Leave the same padding around each label. Equal-width tabs clipped
    // the labor title once the city summary became the tenth tab.
    const auto labelWidth=[](NSButton* button){
        return std::ceil([button.title sizeWithAttributes:@{NSFontAttributeName:button.font}].width);
    };
    CGFloat spare=NSWidth(self.bounds);
    for(NSButton* button in self.subviews)spare-=labelWidth(button);
    const CGFloat gap=count>1?std::clamp((spare-12.0*count)/CGFloat(count-1),2.0,6.0):0;
    const CGFloat padding=(spare-gap*CGFloat(count-1))/CGFloat(count);
    CGFloat x=0;
    for(NSButton* button in self.subviews){
        const CGFloat width=MAX(24.0,labelWidth(button)+padding);
        button.frame=NSMakeRect(x,2,width,MAX(1.0,NSHeight(self.bounds)-4));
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
    CGFloat red=.190,green=.124,blue=.062;
    if(!active){red=.115;green=.082;blue=.047;}
    else if(pressed){red=.295;green=.185;blue=.078;}
    else if(selected){red=.340;green=.210;blue=.084;}
    else if(_hovered){red=.255;green=.165;blue=.076;}
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,0.6,0.6)
        xRadius:3.5 yRadius:3.5];
    NSColor* top=[NSColor colorWithCalibratedRed:red*1.22 green:green*1.22 blue:blue*1.15 alpha:active?1.0:0.55];
    NSColor* bottom=[NSColor colorWithCalibratedRed:red*0.72 green:green*0.72 blue:blue*0.72 alpha:active?1.0:0.55];
    [[[NSGradient alloc] initWithStartingColor:top endingColor:bottom]
        drawInBezierPath:plate angle:self.isFlipped?90.0:-90.0];
    NSColor* gold=(lit||selected)?OriginalAdvisorBrightGoldColor():
        [OriginalAdvisorGoldColor() colorWithAlphaComponent:active?0.90:0.32];
    [gold setStroke];plate.lineWidth=(lit||selected)?1.5:1.0;[plate stroke];
    const CGFloat hiY=self.isFlipped?1.5:(NSHeight(self.bounds)-2.5);
    [[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:active?(selected?0.36:0.22):0.08] setFill];
    NSRectFillUsingOperation(NSMakeRect(4,hiY,MAX(0.0,NSWidth(self.bounds)-8),1),NSCompositingOperationSourceOver);
    if(selected){
        const CGFloat barY=self.isFlipped?(NSHeight(self.bounds)-3.5):1.5;
        [[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:active?0.95:0.32] setFill];
        NSRectFill(NSMakeRect(6,barY,MAX(0.0,NSWidth(self.bounds)-12),2));
    }
    if(self.title.length){
        NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
        style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
        NSColor* textColor=!active?[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.38]:
            ((selected||lit)?[NSColor colorWithCalibratedRed:1.0 green:0.96 blue:0.80 alpha:1.0]:
                      OriginalAdvisorIvoryColor());
        NSDictionary* attributes=@{
            NSFontAttributeName:self.font?self.font:OriginalAdvisorFont(12.0,YES),
            NSForegroundColorAttributeName:textColor,
            NSParagraphStyleAttributeName:style};
        const NSSize textSize=[self.title sizeWithAttributes:attributes];
        const NSRect textRect=NSMakeRect(5,std::round((NSHeight(self.bounds)-textSize.height)/2.0),
            MAX(1.0,NSWidth(self.bounds)-10),textSize.height+2);
        [self.title drawInRect:textRect withAttributes:attributes];
    }
}
@end

@interface OriginalCitySummaryView : NSView {
    NSTextField* _caption;
    NSMutableArray<NSTextField*>* _names;
    NSMutableArray<NSTextField*>* _values;
}
- (void)presentRows:(const game_lab::CityOverview&)rows;
@end

@implementation OriginalCitySummaryView
- (BOOL)isFlipped { return YES; }
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.accessibilityIdentifier=@"original-city-summary";
    _names=[NSMutableArray array];_values=[NSMutableArray array];
    _caption=[NSTextField labelWithString:@"城市总结"];
    _caption.alignment=NSTextAlignmentCenter;
    _caption.textColor=OriginalAdvisorBrightGoldColor();
    _caption.font=OriginalAdvisorFont(22,YES);
    [self addSubview:_caption];
    return self;
}
- (void)layout {
    [super layout];
    const CGFloat w=NSWidth(self.bounds);
    _caption.frame=NSMakeRect(12,12,w-24,30);
    const CGFloat dy=(NSHeight(self.bounds)-62)/CGFloat(MAX(1,_names.count));
    for(NSUInteger i=0;i<_names.count;++i){
        const CGFloat y=round(48+dy*i+(dy-22)/2);
        _names[i].frame=NSMakeRect(22,y,0.24*w-22,22);
        _values[i].frame=NSMakeRect(0.24*w+24,y,0.76*w-48,22);
    }
}
- (void)drawRect:(NSRect)rect {
    (void)rect;
    const CGFloat w=NSWidth(self.bounds);
    const CGFloat dy=(NSHeight(self.bounds)-62)/CGFloat(MAX(1,_names.count));
    for(NSUInteger i=0;i<_names.count;++i){
        const NSRect line=NSMakeRect(18,round(48+i*dy),w-36,round(dy)-1);
        [[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:i%2?0.45:0.83] setFill];
        NSRectFill(line);
    }
    [[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.55] setFill];
    NSRectFill(NSMakeRect(18,46,w-36,1));
    NSRectFill(NSMakeRect(18,NSHeight(self.bounds)-14,w-36,1));
}
- (void)presentRows:(const game_lab::CityOverview&)rows {
    _caption.stringValue=rows.empty()?@"城市总结　暂无城市数据":@"城市总结";
    while(_names.count>rows.size()){
        [_names.lastObject removeFromSuperview];[_names removeLastObject];
        [_values.lastObject removeFromSuperview];[_values removeLastObject];
    }
    for(size_t i=0;i<rows.size();++i){
        if(i==_names.count){
            auto* label=[NSTextField labelWithString:@""];
            label.textColor=OriginalAdvisorGoldTextColor();label.font=OriginalAdvisorFont(15,YES);
            label.alignment=NSTextAlignmentRight;
            auto* field=[NSTextField labelWithString:@""];
            field.font=OriginalAdvisorFont(15,NO);
            field.accessibilityIdentifier=[NSString stringWithFormat:@"city-summary-%zu",i];
            [self addSubview:label];[self addSubview:field];
            [_names addObject:label];[_values addObject:field];
        }
        _names[i].stringValue=rows[i].title;
        _values[i].stringValue=rows[i].alert?[@"！ " stringByAppendingString:rows[i].value]:rows[i].value;
        _values[i].textColor=rows[i].alert?[NSColor colorWithSRGBRed:1 green:0.51 blue:0.42 alpha:1]:
            OriginalAdvisorIvoryColor();
    }
    self.needsLayout=YES;self.needsDisplay=YES;
}
@end

#include "original_advisor_charts.hpp"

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
    NSMutableArray<NSButton*>* _priorityDownButtons;
    NSMutableArray<NSButton*>* _priorityUpButtons;
    OriginalAdvisorFoodView* _food;
    OriginalAdvisorHistoryView* _history;
    OriginalCitySummaryView* _overview;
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
- (void)selectReportAtIndex:(NSInteger)index;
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
    _food=[[OriginalAdvisorFoodView alloc] initWithFrame:_tabs.bounds];
    _history=[[OriginalAdvisorHistoryView alloc] initWithFrame:_tabs.bounds];
    [self addTabItem:@"食物供给" view:_food];
    [self addTabItem:@"人口历史" view:_history];
    _overview=[[OriginalCitySummaryView alloc] initWithFrame:_tabs.bounds];
    [self addTabItem:@"城市总结" view:_overview];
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
    [self selectReportAtIndex:sender.tag];
}
- (void)selectReportAtIndex:(NSInteger)index {
    if(index<0||index>=[_tabs numberOfTabViewItems])return;
    self.title=[_tabs tabViewItemAtIndex:index].view==_overview?@"城市总结":@"内政大臣";
    if([_tabs tabViewItemAtIndex:index].view==_history)[_history showHistory];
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
    NSView* summaryCard=OriginalAdvisorMakeCardWell(NSMakeRect(16,312,688,152));
    summaryCard.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:summaryCard];
    NSTextField* summaryTitle=[NSTextField labelWithString:@"◆ 城市人口与国库总览"];
    summaryTitle.frame=NSMakeRect(18,118,320,22);
    summaryTitle.font=OriginalAdvisorFont(14.5,YES);
    summaryTitle.textColor=OriginalAdvisorBrightGoldColor();
    [summaryCard addSubview:summaryTitle];
    NSView* sRule=[[NSView alloc] initWithFrame:NSMakeRect(18,112,652,1)];
    sRule.wantsLayer=YES;sRule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    sRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.35].CGColor;
    [summaryCard addSubview:sRule];
    _financeSummary=[NSTextField wrappingLabelWithString:@"尚无城市数据。"];
    _financeSummary.frame=NSMakeRect(18,12,652,92);
    _financeSummary.maximumNumberOfLines=6;_financeSummary.font=OriginalAdvisorFont(13.5,NO);
    _financeSummary.textColor=OriginalAdvisorIvoryColor();
    _financeSummary.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    [summaryCard addSubview:_financeSummary];

    NSView* rateCard=OriginalAdvisorMakeCardWell(NSMakeRect(16,136,688,160));
    rateCard.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:rateCard];
    NSTextField* rateTitle=[NSTextField labelWithString:@"◆ 税率与工资调控"];
    rateTitle.frame=NSMakeRect(18,126,320,22);
    rateTitle.font=OriginalAdvisorFont(14.5,YES);
    rateTitle.textColor=OriginalAdvisorBrightGoldColor();
    [rateCard addSubview:rateTitle];
    NSView* rRule=[[NSView alloc] initWithFrame:NSMakeRect(18,120,652,1)];
    rRule.wantsLayer=YES;rRule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    rRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.35].CGColor;
    [rateCard addSubview:rRule];

    // Add controls directly to page above rateCard so coordinates and hitTest remain direct & crisp.
    NSTextField* taxLabel=[NSTextField labelWithString:@"城市税率"];
    taxLabel.frame=NSMakeRect(36,210,96,24);taxLabel.font=OriginalAdvisorFont(14.0,YES);
    taxLabel.textColor=OriginalAdvisorGoldTextColor();taxLabel.autoresizingMask=NSViewMinYMargin;
    [page addSubview:taxLabel];
    _financeTax=[NSTextField labelWithString:@"—"];
    _financeTax.frame=NSMakeRect(140,210,100,24);_financeTax.font=OriginalAdvisorDigitFont(16.0);
    _financeTax.textColor=OriginalAdvisorBrightGoldColor();_financeTax.autoresizingMask=NSViewMinYMargin;
    [page addSubview:_financeTax];
    _taxDown=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(256,207,116,30)];
    _taxDown.title=@"− 降低";_taxDown.target=self;_taxDown.action=@selector(taxDown:);
    _taxDown.accessibilityIdentifier=@"original-advisor-tax-down";
    _taxDown.autoresizingMask=NSViewMinYMargin;[page addSubview:_taxDown];
    _taxUp=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(382,207,116,30)];
    _taxUp.title=@"+ 提高";_taxUp.target=self;_taxUp.action=@selector(taxUp:);
    _taxUp.accessibilityIdentifier=@"original-advisor-tax-up";
    _taxUp.autoresizingMask=NSViewMinYMargin;[page addSubview:_taxUp];

    NSView* midRule=[[NSView alloc] initWithFrame:NSMakeRect(34,196,652,1)];
    midRule.wantsLayer=YES;midRule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    midRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.18].CGColor;
    [page addSubview:midRule];

    NSTextField* wageLabel=[NSTextField labelWithString:@"工人工资"];
    wageLabel.frame=NSMakeRect(36,158,96,24);wageLabel.font=OriginalAdvisorFont(14.0,YES);
    wageLabel.textColor=OriginalAdvisorGoldTextColor();wageLabel.autoresizingMask=NSViewMinYMargin;
    [page addSubview:wageLabel];
    _financeWages=[NSTextField labelWithString:@"—"];
    _financeWages.frame=NSMakeRect(140,158,100,24);_financeWages.font=OriginalAdvisorDigitFont(16.0);
    _financeWages.textColor=OriginalAdvisorBrightGoldColor();_financeWages.autoresizingMask=NSViewMinYMargin;
    [page addSubview:_financeWages];
    _wagesDown=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(256,155,116,30)];
    _wagesDown.title=@"− 降低";_wagesDown.target=self;_wagesDown.action=@selector(wagesDown:);
    _wagesDown.accessibilityIdentifier=@"original-advisor-wage-down";
    _wagesDown.autoresizingMask=NSViewMinYMargin;[page addSubview:_wagesDown];
    _wagesUp=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(382,155,116,30)];
    _wagesUp.title=@"+ 提高";_wagesUp.target=self;_wagesUp.action=@selector(wagesUp:);
    _wagesUp.accessibilityIdentifier=@"original-advisor-wage-up";
    _wagesUp.autoresizingMask=NSViewMinYMargin;[page addSubview:_wagesUp];

    NSTextField* note=[NSTextField wrappingLabelWithString:@"点击按钮立即调整一档。调整税率或工资时，国库余额不会立即变化，将在月度税收与工资结算时生效。"];
    note.frame=NSMakeRect(22,74,676,44);note.font=OriginalAdvisorFont(12.0,NO);
    note.textColor=OriginalAdvisorDimGoldColor();note.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:note];
    [self addTabItem:@"人口与财政" view:page];
}
- (void)buildLaborTab {
    NSView* page=[[NSView alloc] initWithFrame:NSMakeRect(0,0,720,480)];
    NSView* listWell=OriginalAdvisorMakeCardWell(NSMakeRect(16,66,688,400),0.65);
    listWell.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    [page addSubview:listWell];

    NSTextField* hDept=[NSTextField labelWithString:@"行业部门"];
    hDept.frame=NSMakeRect(36,436,160,20);
    NSTextField* hPri=[NSTextField labelWithString:@"当前优先级"];
    hPri.frame=NSMakeRect(204,436,100,20);hPri.alignment=NSTextAlignmentCenter;
    NSTextField* hAdj=[NSTextField labelWithString:@"调整优先级（0–5）"];
    hAdj.frame=NSMakeRect(340,436,180,20);hAdj.alignment=NSTextAlignmentCenter;
    for(NSTextField* h in @[hDept,hPri,hAdj]){
        h.font=OriginalAdvisorFont(12.0,YES);
        h.textColor=OriginalAdvisorGoldTextColor();
        h.autoresizingMask=NSViewMinYMargin;
        [page addSubview:h];
    }
    NSView* hRule=[[NSView alloc] initWithFrame:NSMakeRect(28,430,664,1)];
    hRule.wantsLayer=YES;hRule.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
    hRule.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.42].CGColor;
    [page addSubview:hRule];

    NSArray<NSString*>* names=@[@"农业",@"工业",@"商业",@"安全",@"政府",@"娱乐",@"宗教",@"军事",@"奇观"];
    _laborValues=[NSMutableArray array];
    _priorityDownButtons=[NSMutableArray array];
    _priorityUpButtons=[NSMutableArray array];
    CGFloat y=394;
    for(NSUInteger i=0;i<names.count;++i){
        NSView* stripe=[[NSView alloc] initWithFrame:NSMakeRect(26,y-3,668,32)];
        stripe.wantsLayer=YES;
        stripe.layer.cornerRadius=3.0;
        stripe.layer.backgroundColor=(i%2==0
            ?[OriginalAdvisorLacquerWellColor() colorWithAlphaComponent:0.88]
            :[OriginalAdvisorLacquerColor() colorWithAlphaComponent:0.45]).CGColor;
        stripe.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
        [page addSubview:stripe];

        NSTextField* name=[NSTextField labelWithString:names[i]];
        name.frame=NSMakeRect(40,y+1,150,23);name.font=OriginalAdvisorFont(14.0,YES);
        name.textColor=OriginalAdvisorIvoryColor();name.autoresizingMask=NSViewMinYMargin;
        [page addSubview:name];
        NSTextField* value=[NSTextField labelWithString:@"—"];
        value.frame=NSMakeRect(204,y+1,100,23);value.alignment=NSTextAlignmentCenter;
        value.font=OriginalAdvisorDigitFont(15.0);value.textColor=OriginalAdvisorBrightGoldColor();
        value.autoresizingMask=NSViewMinYMargin;[page addSubview:value];
        [_laborValues addObject:value];
        OriginalAdvisorChromeButton* down=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(366,y-1,58,28)];
        down.title=@"−";down.target=self;down.action=@selector(laborDown:);
        down.tag=NSInteger(i);down.font=OriginalAdvisorFont(14.0,YES);
        down.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-down-%lu",(unsigned long)i];
        down.autoresizingMask=NSViewMinYMargin;[page addSubview:down];
        [_priorityDownButtons addObject:down];
        OriginalAdvisorChromeButton* up=[[OriginalAdvisorChromeButton alloc] initWithFrame:NSMakeRect(434,y-1,58,28)];
        up.title=@"+";up.target=self;up.action=@selector(laborUp:);
        up.tag=NSInteger(i);up.font=OriginalAdvisorFont(14.0,YES);
        up.accessibilityIdentifier=[NSString stringWithFormat:@"original-advisor-labor-up-%lu",(unsigned long)i];
        up.autoresizingMask=NSViewMinYMargin;[page addSubview:up];
        [_priorityUpButtons addObject:up];
        y-=36;
    }
    NSTextField* note=[NSTextField wrappingLabelWithString:@"优先级 0–5 由原版劳工分配器消费；数字越大越优先获得工人，提高优先级会立即在下一次分配中重新调配现有劳力。"];
    note.frame=NSMakeRect(22,16,676,40);note.font=OriginalAdvisorFont(12.0,NO);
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
    [_food update:snapshot.food];
    [_history update:snapshot.history];
    [_overview presentRows:snapshot.overview];
    snapshot.taxRate.configure(_taxDown,_taxUp);snapshot.wages.configure(_wagesDown,_wagesUp);
    _financeSummary.stringValue=snapshot.hasCity
        ?[NSString stringWithFormat:@"国库 %lld 金\n人口 %lld",(long long)snapshot.treasury,(long long)snapshot.population]
        :@"尚无城市数据。";
    if(!snapshot.financeSummary.empty())
        _financeSummary.stringValue=[_financeSummary.stringValue stringByAppendingFormat:@"\n%@",[NSString stringWithUTF8String:snapshot.financeSummary.c_str()]];
    _financeTax.stringValue=snapshot.taxRate.value(snapshot.taxRate.current);
    _financeWages.stringValue=snapshot.wages.value(snapshot.wages.current);
    for(NSUInteger i=0;i<_laborValues.count&&i<snapshot.laborPriorities.size();++i){
        const int32_t priority=snapshot.laborPriorities[i];
        _laborValues[i].stringValue=snapshot.hasCity?[NSString stringWithFormat:@"%d",priority]:@"—";
        if(i<_priorityDownButtons.count)_priorityDownButtons[i].enabled=snapshot.hasCity&&priority>0;
        if(i<_priorityUpButtons.count)_priorityUpButtons[i].enabled=snapshot.hasCity&&priority<5;
    }
    [self setReportTextView:_agricultureText raw:[NSString stringWithUTF8String:snapshot.agricultureSummary.c_str()] sectionTitle:@"农业与工业" accentLine:nil];
    [self setReportTextView:_safetyText raw:[NSString stringWithUTF8String:snapshot.safetySummary.c_str()] sectionTitle:@"安全与卫生" accentLine:nil];
    [self setReportTextView:_religionText raw:[NSString stringWithUTF8String:snapshot.religionSummary.c_str()] sectionTitle:@"宗教与娱乐" accentLine:nil];
    NSString* milAccent=snapshot.hasCity?[NSString stringWithFormat:@"城市军事力量  %d",snapshot.militaryStrength]:nil;
    [self setReportTextView:_militaryText raw:[NSString stringWithUTF8String:snapshot.militarySummary.c_str()] sectionTitle:@"军事与防务" accentLine:milAccent];
    [self setReportTextView:_goalsText raw:[NSString stringWithUTF8String:snapshot.goalsSummary.c_str()] sectionTitle:@"奇观与目标" accentLine:nil];
}
- (void)cancelOperation:(id)sender {
    (void)sender;
    [self close];
}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self close];return;}
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[NSTextView class]]){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSControl class]]&&![v isKindOfClass:[NSTextField class]]){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSTextField class]]&&(((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    [self close];
}
- (void)showCentered {
    [self center];
    [self makeKeyAndOrderFront:nil];
}
@end
