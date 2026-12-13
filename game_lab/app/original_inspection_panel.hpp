// SPDX-License-Identifier: MIT
#pragma once
#include "original_city_storage_panel.hpp"

// China_Paneling.BMP in China_Interface.sg3. The original common market
// uses the end caps once and repeats the internal rows and columns.
using InspectionArt=NSDictionary<NSNumber*,NSImage*>;
static inline void drawInspectionTiles(NSRect bounds,InspectionArt* art,int first,int side){
    const int w=int(NSWidth(bounds))/16,h=int(NSHeight(bounds))/16;
    auto index=[side](int i,int n){return !i?0:i==n-1?side-1:1+(i-1)%(side-2);};
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        NSImage* tile=art[@(first+index(x,w)+side*index(y,h))];
        [tile drawInRect:NSMakeRect(16*x,16*(h-y-1),16,16) fromRect:NSZeroRect
            operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES
            hints:@{NSImageHintInterpolation:@(NSImageInterpolationNone)}];
    }
}

@interface InspectionBackdrop : OriginalAdvisorBackdropView
@property(nonatomic,strong) InspectionArt* art;
@end
@implementation InspectionBackdrop
- (void)drawRect:(NSRect)dirty {
    if(!self.art){[super drawRect:dirty];return;}
    drawInspectionTiles(self.bounds,self.art,348,12);
}
@end

// HYPOTHESIS(inspection-layout): reuse the original inset field for
// additional native commands. Do not infer state sprites from adjacent IDs.
@interface InspectionAction : ImperialChromeButton
@property(nonatomic,strong) InspectionArt* art;
@end
@implementation InspectionAction
- (BOOL)isFlipped {return NO;} // tile order matches the non-flipped panel
- (void)drawRect:(NSRect)dirty {
    if(!self.art||self.faceArt){[super drawRect:dirty];return;}
    drawInspectionTiles(self.bounds,self.art,492,7);
    const BOOL chosen=self.state==NSControlStateValueOn;
    NSString* text=chosen?[@"✓ " stringByAppendingString:self.title]:self.title;
    NSColor* color=!self.enabled?[NSColor colorWithCalibratedRed:1 green:.57 blue:.49 alpha:1]:
        (chosen||_hovered||_pressed||self.highlighted)?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
    NSDictionary* attrs=@{NSForegroundColorAttributeName:color,NSFontAttributeName:OriginalAdvisorFont(14,chosen)};
    const NSSize s=[text sizeWithAttributes:attrs];
    [text drawAtPoint:NSMakePoint(floor((NSWidth(self.bounds)-s.width)*.5),
        floor((NSHeight(self.bounds)-s.height)*.5)-(_pressed||self.highlighted)) withAttributes:attrs];
}
@end

@interface InspectionGrades : NSView
@property(nonatomic,readonly) NSInteger selectedSegment;
- (instancetype)initWithLabel:(NSString*)label value:(NSInteger)value art:(InspectionArt*)art;
@end
@implementation InspectionGrades
- (instancetype)initWithLabel:(NSString*)label value:(NSInteger)value art:(InspectionArt*)art {
    if(!(self=[super initWithFrame:NSMakeRect(0,0,344,32)]))return nil;
    self.accessibilityLabel=label;
    for(NSString* name in @[@"乏味的饭菜",@"家常的饭菜",@"鲜美的饭菜"]){
        const NSInteger n=self.subviews.count;
        auto* b=[[InspectionAction alloc] initWithFrame:NSMakeRect(n*116,0,112,32)];
        b.title=name;b.accessibilityLabel=[NSString stringWithFormat:@"%@：%@",label,name];
        b.tag=n;b.target=self;b.action=@selector(selectGrade:);b.art=art;
        [self addSubview:b];
    }
    [self selectGrade:(InspectionAction*)self.subviews[value-1]];
    return self;
}
- (void)selectGrade:(InspectionAction*)sender {
    _selectedSegment=sender.tag;
    for(InspectionAction* b in self.subviews){b.state=b==sender?NSControlStateValueOn:NSControlStateValueOff;b.needsDisplay=YES;}
}
@end

@interface OriginalInspectionPanel : NSPanel
@property(nonatomic,copy) NSString* messageText;
@property(nonatomic,copy) NSString* informativeText;
@property(nonatomic,strong) NSView* accessoryView;
@property(nonatomic,readonly) NSMutableArray<InspectionAction*>* buttons;
@property(nonatomic,readonly) InspectionArt* art;
- (instancetype)initWithArt:(InspectionArt*)art;
- (InspectionAction*)addButtonWithTitle:(NSString*)title;
- (void)preparePresentation;
@end

@implementation OriginalInspectionPanel
- (BOOL)canBecomeKeyWindow{return YES;}
- (instancetype)initWithArt:(InspectionArt*)art {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,464,160) styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    _art=art;_buttons=[NSMutableArray array];self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;self.hasShadow=YES;self.accessibilityIdentifier=@"city-inspection";
    return self;
}
- (InspectionAction*)addButtonWithTitle:(NSString*)title {
    InspectionAction* b=[[InspectionAction alloc] initWithFrame:NSZeroRect];
    b.tag=_buttons.count;b.art=_art;b.target=self;b.action=@selector(choose:);
    b.accessibilityLabel=title;b.title=title;b.toolTip=title;
    if(!b.tag){b.keyEquivalent=@"\r";if(_art){b.faceArt=_art[@545];b.title=@"";}}
    [_buttons addObject:b];return b;
}
- (void)choose:(InspectionAction*)sender {
    if(self==NSApp.modalWindow)[NSApp stopModalWithCode:NSAlertFirstButtonReturn+sender.tag];
}
- (void)cancelOperation:(id)sender {(void)sender;[self choose:_buttons.firstObject];}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelOperation:nil];return;}[super keyDown:event];
}
- (void)preparePresentation {
    self.title=self.messageText;
    const CGFloat w=464,footer=_accessoryView?136:56;
    auto* body=[[InspectionBackdrop alloc] initWithFrame:NSZeroRect];body.art=_art;
    NSView* doc=[[NSView alloc] initWithFrame:NSZeroRect];
    CGFloat total=0;
    for(NSString* line in [_informativeText componentsSeparatedByString:@"\n"]){
        if(!line.length){total+=8;continue;}
        const BOOL shop=[line containsString:@" · "];
        const BOOL heading=shop||[line hasPrefix:@"服务余量"];
        const BOOL blocked=([line hasPrefix:@"采购："]&&![line hasSuffix:@"未知"])||
            [line hasPrefix:@"本集市暂停采购"]||[line hasSuffix:@"已停工"];
        const CGFloat left=shop?0:8;
        auto* field=storageLabel(doc,line,NSZeroRect,NSTextAlignmentLeft,15,heading);
        field.cell.wraps=YES;field.maximumNumberOfLines=0;field.lineBreakMode=NSLineBreakByWordWrapping;
        if(blocked)field.textColor=[NSColor colorWithCalibratedRed:1 green:.61 blue:.52 alpha:1];
        const CGFloat width=w-64-left;
        const CGFloat height=ceil([field.cell cellSizeForBounds:NSMakeRect(0,0,width,4096)].height)+3;
        if(shop&&total)total+=6;
        total+=height;field.frame=NSMakeRect(left,total,width,height);
    }
    const CGFloat h=std::clamp(ceil((total+footer+52)/16)*16,144.0,544.0);
    const CGFloat visible=h-footer-48;
    for(NSView* field in doc.subviews)field.frameOrigin=NSMakePoint(NSMinX(field.frame),total-NSMinY(field.frame));
    [self setContentSize:NSMakeSize(w,h)];body.frame=NSMakeRect(0,0,w,h);self.contentView=body;
    storageLabel(body,_messageText,NSMakeRect(16,h-43,w-32,30),NSTextAlignmentCenter,20,YES);
    auto* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,footer,w-48,visible)];
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=total>visible;
    doc.frame=NSMakeRect(0,0,scroll.contentSize.width,total);scroll.documentView=doc;
    [body addSubview:scroll];[doc scrollPoint:NSMakePoint(0,MAX(0,total-visible))];
    if(_accessoryView){_accessoryView.frameOrigin=NSMakePoint(24,56);[body addSubview:_accessoryView];}
    for(InspectionAction* b in _buttons){
        b.frame=b.tag?NSMakeRect(24+(b.tag-1)*154,13,144,32):
            b.faceArt?NSMakeRect(w-36,13,24,24):NSMakeRect(w-100,13,80,32);
        [body addSubview:b];
    }
}
@end
