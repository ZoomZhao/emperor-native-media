// SPDX-License-Identifier: MIT
// Shared presentation for the campaign introduction, briefing and illustrated
// lessons. The text and pictures come from the active resource root.
#pragma once
#include "original_advisors_panel.hpp"

namespace game_lab {
struct CampaignStory {
    unsigned intro,briefing,illustration;
    bool historical;
};
// HYPOTHESIS(campaign-story-index): the checked Chinese table puts each
// dynasty introduction before its first MAP, with no victory pair for Song.
inline CampaignStory campaignStory(const std::string& package){
    static const struct {const char* path; CampaignStory story;} rows[]={
        {"Campaigns/1 Xia Dynasty - Tutorials.pak",{411,415,2086,true}},
        {"Campaigns/2 Shang Dynasty.pak",{443,447,2087,true}},
        {"Campaigns/3 Zhou Dynasty.pak",{476,480,2088,true}},
        {"Campaigns/4 Qin Dynasty.pak",{508,512,2089,true}},
        {"Campaigns/5 Han Dynasty.pak",{532,536,2090,true}},
        {"Campaigns/6 Sui - Tang Dynasties.pak",{568,572,2091,true}},
        {"Campaigns/7 Song - Jin  Dynasties.pak",{604,606,2092,true}},
        {"Campaigns/1 Eight Kingdoms.pak",{671,671,2093,false}},
        {"Campaigns/2 Warring States.pak",{636,636,2093,false}},
        {"Campaigns/3 Wall of 10000 Li.pak",{655,655,2093,false}},
        {"Campaigns/4 Three Kingdoms.pak",{640,640,2093,false}},
        {"Campaigns/5 Grand Canal.pak",{645,645,2093,false}},
        {"Campaigns/6 Magnificent Tang.pak",{660,660,2093,false}},
        {"Campaigns/7 Five Dynasties.pak",{650,650,2093,false}},
        {"Campaigns/8 Jin Great Wall.pak",{665,665,2093,false}}
    };
    for(const auto& row:rows)if(package==row.path)return row.story;
    return {0,0,2093,false};
}
inline NSString* campaignText(const std::vector<std::string>& lines,unsigned index,NSString* fallback=@""){
    if(!index||index>=lines.size()||lines.size()<=415||lines[399]!="住房与生计"||
       lines[411]!="夏朝 - 教学关"||lines[415]!=lines[399])return fallback;
    return [NSString stringWithUTF8String:lines[index].c_str()]?:fallback;
}
}

@interface CampaignDocument : NSView
@end
@implementation CampaignDocument
- (BOOL)isFlipped {return YES;}
@end

// The Chinese edition separates phrases with ASCII spaces, including
// inside Chinese words. Preserve those break points on a 12/6 point grid.
// HYPOTHESIS(campaign-typesetting): use native glyphs on that grid and
// fall back to a character boundary for unusually long unbroken phrases.
static inline NSString* wrapCampaignText(NSString* text,CGFloat width,CGFloat indent){
    NSMutableArray* lines=[NSMutableArray array];
    NSUInteger start=0;
    while(start<text.length){
        CGFloat x=start?0:indent;
        NSUInteger end=start,space=start;
        for(;end<text.length;++end){
            const unichar ch=[text characterAtIndex:end];
            if(ch==' ')space=end;
            x+=ch<128?6:12;
            if(x>width)break;
        }
        if(end<text.length&&space>start)end=space;
        if(end==start)++end;
        [lines addObject:[text substringWithRange:NSMakeRange(start,end-start)]];
        start=end;
        while(start<text.length&&[text characterAtIndex:start]==' ')++start;
    }
    return [lines componentsJoinedByString:@"\n"];
}

// @L starts a line, @H highlights its heading, 0x0e indicates the first
// line indent, @1 starts a help link and @G numbers refer to lesson images.
using LessonPicture=NSImage* (^)(unsigned);
@interface CampaignStoryView : NSScrollView
- (void)display:(NSString*)source ink:(NSColor*)ink picture:(LessonPicture)picture help:(id)help;
@end
@implementation CampaignStoryView
- (instancetype)initWithFrame:(NSRect)frame {
    if(!(self=[super initWithFrame:frame]))return nil;
    self.drawsBackground=NO;self.borderType=NSNoBorder;
    self.automaticallyAdjustsContentInsets=NO;self.verticalLineScroll=16;
    self.verticalScrollElasticity=NSScrollElasticityNone;
    return self;
}
- (void)display:(NSString*)source ink:(NSColor*)ink picture:(LessonPicture)picture help:(id)help {
    const CGFloat width=NSWidth(self.bounds);
    auto* doc=[[CampaignDocument alloc] initWithFrame:NSMakeRect(0,0,width,0)];
    CGFloat y=0;
    NSCharacterSet* spaces=NSCharacterSet.whitespaceAndNewlineCharacterSet;
    for(NSString* paragraph in [source componentsSeparatedByString:@"@L"]){
        if(!paragraph.length){y+=16;continue;}
        NSArray<NSString*>* fragments=[paragraph componentsSeparatedByString:@"@G"];
        for(NSUInteger n=0;n<fragments.count;++n){
            NSString* part=fragments[n];
            if(n){
                NSScanner* scanner=[NSScanner scannerWithString:part];
                NSInteger number=0;
                if(![scanner scanInteger:&number])continue;
                NSImage* image=picture&&number>0&&number<=107?picture(unsigned(number)):nil;
                if(image){
                    const CGFloat w=MIN(width,image.size.width);
                    const CGFloat h=round(image.size.height*w/image.size.width);
                    auto* view=panelImage(doc,NSMakeRect(floor((width-w)/2),y+2,w,h),image);
                    view.accessibilityIdentifier=[NSString stringWithFormat:@"lesson-image-%ld",long(number)];
                    y+=h;
                }
                part=[part substringFromIndex:scanner.scanLocation];
            }
            const BOOL heading=[part hasPrefix:@"@H"];
            const BOOL indent=[part containsString:@"\016"];
            part=[part stringByReplacingOccurrencesOfString:@"@H" withString:@""];
            part=[[part stringByReplacingOccurrencesOfString:@"\016" withString:@""] stringByTrimmingCharactersInSet:spaces];
            NSArray<NSString*>* pieces=[part componentsSeparatedByString:@"@1"];
            NSString* text=[pieces.firstObject stringByTrimmingCharactersInSet:spaces];
            if(!text.length)continue;
            NSMutableParagraphStyle* style=[[NSMutableParagraphStyle alloc] init];
            style.minimumLineHeight=style.maximumLineHeight=16;
            style.lineBreakMode=NSLineBreakByClipping;
            NSFont* font=panelFont(12);
            NSString* wrapped=wrapCampaignText(text,width,indent?24:0);
            if(indent)wrapped=[@"　　" stringByAppendingString:wrapped];
            auto* copy=[[NSMutableAttributedString alloc] initWithString:wrapped attributes:@{
                NSFontAttributeName:font,NSForegroundColorAttributeName:heading?panelGold():ink,
                NSParagraphStyleAttributeName:style}];
            NSFont* half=[NSFont monospacedSystemFontOfSize:10 weight:NSFontWeightRegular];
            for(NSUInteger k=0;k<wrapped.length;++k)
                if([wrapped characterAtIndex:k]<128)[copy addAttribute:NSFontAttributeName value:half range:NSMakeRange(k,1)];
            auto* label=[OriginalPanelText wrappingLabelWithString:wrapped];
            label.attributedStringValue=copy;
            const CGFloat height=16*[wrapped componentsSeparatedByString:@"\n"].count;
            label.frame=NSMakeRect(-2,y,width+4,height);
            [doc addSubview:label];
            if(pieces.count>1){
                NSString* link=[pieces[1] stringByTrimmingCharactersInSet:spaces];
                auto* b=[NSButton buttonWithTitle:link target:help action:@selector(showLessonHelp:)];
                b.bordered=NO;b.focusRingType=NSFocusRingTypeNone;
                b.attributedTitle=[[NSAttributedString alloc] initWithString:link attributes:@{
                    NSFontAttributeName:font,NSForegroundColorAttributeName:[NSColor colorWithSRGBRed:.61 green:.9 blue:.25 alpha:1]}];
                const CGFloat x=ceil(copy.size.width)+6;
                b.frame=NSMakeRect(x,y,60,16);[doc addSubview:b];
            }
            y+=height;
        }
    }
    doc.frameSize=NSMakeSize(width,MAX(y,NSHeight(self.bounds)));
    self.autohidesScrollers=YES;self.scrollerStyle=NSScrollerStyleOverlay;
    self.hasVerticalScroller=!picture&&y>NSHeight(self.bounds);
    self.documentView=doc;
    [doc scrollPoint:NSZeroPoint];
}
@end

// Use a real clip view for wheel/trackpad momentum. The bronze track reads
// its bounds so dragging the thumb and native scrolling stay in sync.
@interface LessonScrollTrack : OriginalAdvisorBackdropView
@property(nonatomic,weak) CampaignStoryView* story;
@end
@implementation LessonScrollTrack
- (CGFloat)limit {return MAX(0,NSHeight(_story.documentView.frame)-NSHeight(_story.contentView.bounds));}
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    const CGFloat progress=[self limit]>0?NSMinY(_story.contentView.bounds)/[self limit]:0;
    [self.art[@230] drawInRect:panelRect(self,3,round(progress*(NSHeight(self.bounds)-26)),26,26)];
}
- (void)mouseDown:(NSEvent*)event {
    const auto point=[self convertPoint:event.locationInWindow fromView:nil];
    const CGFloat fraction=(NSHeight(self.bounds)-point.y-13)/(NSHeight(self.bounds)-26);
    [_story.documentView scrollPoint:NSMakePoint(0,round(std::clamp(fraction,0.,1.)*[self limit]))];
}
- (void)mouseDragged:(NSEvent*)event {[self mouseDown:event];}
- (void)scrollWheel:(NSEvent*)event {[_story scrollWheel:event];}
@end

@interface OriginalLessonPanel : NSPanel
@property(nonatomic,copy) void (^onHelp)(void);
@property(nonatomic,readonly) CampaignStoryView* story;
- (instancetype)initWithArt:(CityPanelArt*)art title:(NSString*)title text:(NSString*)text picture:(LessonPicture)picture;
@end
@implementation OriginalLessonPanel {
    LessonScrollTrack* _track;
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithArt:(CityPanelArt*)art title:(NSString*)title text:(NSString*)text picture:(LessonPicture)picture {
    const NSRect rect=NSMakeRect(0,0,544,512);
    if(!(self=[super initWithContentRect:rect styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.releasedWhenClosed=NO;self.hidesOnDeactivate=NO;self.hasShadow=NO;self.title=title;
    self.accessibilityIdentifier=@"original-city-lesson";
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:rect];body.art=art;self.contentView=body;
    panelLabel(body,title,panelRect(body,12,12,520,24),panelGold(),16);
    auto* well=panelField(body,art,panelRect(body,16,48,480,400));
    _story=[[CampaignStoryView alloc] initWithFrame:panelRect(well,8,4,468,393)];
    [well addSubview:_story];[_story display:text ink:NSColor.whiteColor picture:picture help:self];
    _track=[[LessonScrollTrack alloc] initWithFrame:panelRect(body,496,72,32,352)];
    _track.art=art;_track.inset=YES;_track.story=_story;[body addSubview:_track];
    _story.contentView.postsBoundsChangedNotifications=YES;
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(scrolled:)
        name:NSViewBoundsDidChangeNotification object:_story.contentView];
    auto* up=panelButton(body,art,panelRect(body,501,48,24,24),@"上",self,@selector(scrollLesson:),340);
    auto* down=panelButton(body,art,panelRect(body,501,424,24,24),@"下",self,@selector(scrollLesson:),344);
    up.tag=-1;down.tag=1;up.continuous=YES;down.continuous=YES;
    up.accessibilityIdentifier=@"lesson-up";down.accessibilityIdentifier=@"lesson-down";
    auto* ok=panelButton(body,art,panelRect(body,506,476,24,24),@"好",self,@selector(cancelOperation:),545);
    ok.keyEquivalent=@"\r";ok.accessibilityIdentifier=@"lesson-close";
    return self;
}
- (void)scrolled:(NSNotification*)note {(void)note;_track.needsDisplay=YES;}
- (void)scrollBy:(CGFloat)delta {
    CGFloat y=std::clamp(NSMinY(_story.contentView.bounds)+delta,0.,[_track limit]);
    [_story.documentView scrollPoint:NSMakePoint(0,y)];
}
- (void)scrollLesson:(NSButton*)button {[self scrollBy:button.tag*16];}
- (void)showLessonHelp:(id)sender {(void)sender;if(self.onHelp)self.onHelp();}
- (void)cancelOperation:(id)sender {(void)sender;if(NSApp.modalWindow==self)[NSApp stopModalWithCode:NSModalResponseOK];}
- (void)rightMouseDown:(NSEvent*)event {(void)event;[self cancelOperation:nil];}
- (void)keyDown:(NSEvent*)event {
    switch(event.keyCode){
    case 53:case 36:case 76:[self cancelOperation:nil];return;
    case 101:[self showLessonHelp:nil];return;
    case 125:case 126:[self scrollBy:event.keyCode==125?16:-16];return;
    case 116:case 121:[self scrollBy:event.keyCode==121?368:-368];return;
    default:[super keyDown:event];
    }
}
@end
