// SPDX-License-Identifier: MIT
#pragma once
#include "original_city_storage_panel.hpp"

// HYPOTHESIS(inspection-layout): reuse the original inset field for
// additional native commands. The ironworks uses a raised work switch.
@interface InspectionAction : OriginalPanelButton
@property(nonatomic) BOOL raised;
@property(nonatomic,copy) NSString* statusCaption;
@property(nonatomic) BOOL inactiveOrder;
@end
@implementation InspectionAction
- (BOOL)isFlipped {return NO;} // tile order matches the non-flipped panel
- (void)drawRect:(NSRect)dirty {
    if(!self.art||self.faceArt||self.raised){[super drawRect:dirty];return;}
    drawCityPanelTiles(self.bounds,self.art,true);
    const BOOL chosen=self.state==NSControlStateValueOn;
    if(chosen){
        NSBezierPath* highlight=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds,1.5,1.5)
            xRadius:2.0 yRadius:2.0];
        [[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:0.85] setStroke];
        highlight.lineWidth=1.2;[highlight stroke];
    }else if(self.enabled&&(_hovered||_pressed||self.highlighted)){
        [[OriginalAdvisorBrightGoldColor() colorWithAlphaComponent:0.10] setFill];
        NSRectFillUsingOperation(NSInsetRect(self.bounds,2.0,2.0),NSCompositingOperationSourceOver);
    }
    NSString* text=chosen?[@"✓ " stringByAppendingString:self.title]:self.title;
    if(_statusCaption)text=_statusCaption;
    NSColor* color=_inactiveOrder?[NSColor colorWithSRGBRed:1 green:.40 blue:.30 alpha:1]:!self.enabled?[NSColor colorWithCalibratedRed:1 green:.57 blue:.49 alpha:0.65]:
        (chosen||_hovered||_pressed||self.highlighted)?OriginalAdvisorBrightGoldColor():OriginalAdvisorIvoryColor();
    NSDictionary* attrs=@{NSForegroundColorAttributeName:color,NSFontAttributeName:OriginalAdvisorFont(13.5,chosen)};
    const NSSize s=[text sizeWithAttributes:attrs];
    [text drawAtPoint:NSMakePoint(floor((NSWidth(self.bounds)-s.width)*.5),
        floor((NSHeight(self.bounds)-s.height)*.5)-(_pressed||self.highlighted)) withAttributes:attrs];
}
@end

@interface InspectionGrades : NSView
@property(nonatomic,readonly) NSInteger selectedSegment;
@property(nonatomic,copy) void (^onSelect)(NSInteger selectedSegment);
- (instancetype)initWithLabel:(NSString*)label value:(NSInteger)value art:(CityPanelArt*)art;
@end
@implementation InspectionGrades
- (instancetype)initWithLabel:(NSString*)label value:(NSInteger)value art:(CityPanelArt*)art {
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
    if(self.onSelect)self.onSelect(_selectedSegment);
}
@end

@interface OriginalInspectionPanel : NSPanel
@property(nonatomic,copy) NSString* messageText;
@property(nonatomic,copy) NSString* informativeText;
@property(nonatomic,strong) NSView* accessoryView;
@property(nonatomic,strong) OriginalAdvisorBackdropView* marketBody;
@property(nonatomic,copy) NSString* vacantAdvice;
@property(nonatomic,copy) NSString* vacantMessage;
@property(nonatomic,copy) NSString* continuePrompt;
@property(nonatomic,strong) NSImage* workIcon;
@property(nonatomic,copy) NSString* workMaterial;
@property(nonatomic,copy) NSString* workProgress;
@property(nonatomic,copy) NSString* workStatus;
@property(nonatomic,copy) NSString* workStaff;
@property(nonatomic,copy) NSString* workRoad;
@property(nonatomic,copy) NSString* workDescription;
@property(nonatomic,readonly) NSMutableArray<InspectionAction*>* buttons;
@property(nonatomic,readonly) CityPanelArt* art;
- (instancetype)initWithArt:(CityPanelArt*)art;
@property(nonatomic,copy) void (^onTopicHelp)(void);
- (InspectionAction*)addButtonWithTitle:(NSString*)title;
- (void)preparePresentation;
@end

@implementation OriginalInspectionPanel {
    NSTextField* _workHint;
}
- (BOOL)canBecomeKeyWindow{return YES;}
- (instancetype)initWithArt:(CityPanelArt*)art {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,464,160) styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    _art=art;_buttons=[NSMutableArray array];self.releasedWhenClosed=NO;
    self.hidesOnDeactivate=NO;self.hasShadow=YES;self.accessibilityIdentifier=@"city-inspection";
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    return self;
}
- (InspectionAction*)addButtonWithTitle:(NSString*)title {
    InspectionAction* b=[[InspectionAction alloc] initWithFrame:NSZeroRect];
    b.tag=_buttons.count;b.art=_art;b.target=self;b.action=@selector(choose:);
    b.accessibilityLabel=title;b.title=title;b.toolTip=title;
    if(!b.tag){b.keyEquivalent=@"\r";bindCityPanelButton(b,_art,545);}
    [_buttons addObject:b];return b;
}
- (void)choose:(InspectionAction*)sender {
    if(self==NSApp.modalWindow)[NSApp stopModalWithCode:NSAlertFirstButtonReturn+sender.tag];
}
- (void)cancelOperation:(id)sender {(void)sender;[self choose:_buttons.firstObject];}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelOperation:nil];return;}[super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {
    NSPoint pt=self.contentView.superview
        ?[self.contentView.superview convertPoint:event.locationInWindow fromView:nil]
        :event.locationInWindow;
    NSView* hit=[self.contentView hitTest:pt];
    for(NSView* v=hit;v;v=v.superview){
        if([v isKindOfClass:[InspectionGrades class]]){
            [super rightMouseDown:event];
            return;
        }
        if([v isKindOfClass:[NSControl class]]&&((NSControl*)v).enabled&&
           (![v isKindOfClass:[NSTextField class]]||((NSTextField*)v).isEditable||((NSTextField*)v).isSelectable)){
            [super rightMouseDown:event];
            return;
        }
    }
    if(self==NSApp.modalWindow)[NSApp stopModalWithCode:NSAlertFirstButtonReturn];
}
- (OriginalAdvisorBackdropView*)inspectionBody {
    [self setContentSize:NSMakeSize(464,368)];
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSMakeRect(0,0,464,368)];
    body.art=_art;self.contentView=body;self.hasShadow=NO;
    _buttons[0].frame=_buttons[0].faceArt?panelRect(body,428,331,24,24):panelRect(body,368,326,80,32);
    [body addSubview:_buttons[0]];
    return body;
}
- (void)showTopicHelp:(id)sender {(void)sender;if(_onTopicHelp)_onTopicHelp();}
- (void)showWorkHelp:(id)sender {
    (void)sender;_workHint.hidden=!_workHint.hidden;
}
- (void)prepareWorkplace {
    auto* body=[self inspectionBody];
    if(_workIcon)panelImage(body,panelRect(body,15,15,26,20),_workIcon);
    panelLabel(body,_messageText,panelRect(body,44,14,360,24),panelGold(),16);
    auto line=[&](NSString* text,CGFloat x,CGFloat y,CGFloat width){
        panelLabel(body,text,panelRect(body,x-2,y,width,18),NSColor.whiteColor,12,NSTextAlignmentLeft);
    };
    line(_workMaterial,32,49,400);
    line(_workProgress,32,67,400);
    line(_workStatus?:@"",32,111,400);
    panelField(body,_art,panelRect(body,16,168,432,64));
    panelImage(body,panelRect(body,40,180,19,33),_art[@550]);
    line(_workStaff,66,177,248);line(_workRoad,66,194,248);
    if(_buttons.count==2){
        InspectionAction* toggle=_buttons[1];toggle.raised=YES;
        toggle.frame=panelRect(body,320,185,120,22);[body addSubview:toggle];
    }
    line(_workDescription,32,264,400);
    _workHint=panelLabel(body,_buttons.count==2?@"按工作按钮可暂停或恢复这座建筑的用工。":@"当前不能调整这座建筑的用工。",
        panelRect(body,30,288,400,18),panelGold(),12,NSTextAlignmentLeft);
    _workHint.hidden=YES;
    panelButton(body,_art,panelRect(body,14,328,24,24),@"?",self,
        _onTopicHelp?@selector(showTopicHelp:):@selector(showWorkHelp:),541).accessibilityLabel=_onTopicHelp?@"建筑帮助":@"用工说明";
}
- (void)prepareVacantPlot {
    auto* body=[self inspectionBody];
    panelLabel(body,_messageText,panelRect(body,12,10,400,24),panelGold(),16);
    panelField(body,_art,panelRect(body,16,40,432,208));
    panelLabel(body,_vacantMessage,panelRect(body,20,114,400,20));
    panelLabel(body,_vacantAdvice,panelRect(body,30,250,414,20),NSColor.whiteColor,12,NSTextAlignmentLeft);
    panelLabel(body,_continuePrompt,panelRect(body,20,341,414,19));
    InspectionAction* help=_buttons[1];
    help.toolTip=help.accessibilityLabel=@"住宅供给详情";
    const bool icon=bindCityPanelButton(help,_art,541);
    help.frame=panelRect(body,14,328,icon?24:96,icon?24:32);
    [body addSubview:help];
}
- (void)preparePresentation {
    self.title=self.messageText;
    if(_marketBody){
        [self setContentSize:_marketBody.frame.size];self.contentView=_marketBody;
        _marketBody.accessibilityHelp=self.informativeText;
        return;
    }
    if(_workMaterial&&_buttons.count){[self prepareWorkplace];return;}
    if(_vacantMessage&&_buttons.count==2){[self prepareVacantPlot];return;}
    const CGFloat w=464,footer=_accessoryView?64+NSHeight(_accessoryView.frame):56;
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:NSZeroRect];body.art=_art;
    NSView* doc=[[NSView alloc] initWithFrame:NSZeroRect];
    CGFloat total=0;
    for(NSString* line in [_informativeText componentsSeparatedByString:@"\n"]){
        if(!line.length){total+=10;continue;}
        const BOOL shop=[line containsString:@" · "];
        const BOOL heading=shop||[line hasPrefix:@"服务余量"];
        const BOOL blocked=([line hasPrefix:@"采购："]&&![line hasSuffix:@"未知"])||
            [line hasPrefix:@"本集市暂停采购"]||[line hasSuffix:@"已停工"];
        const BOOL highlight=[line hasPrefix:@"居民："]||[line hasPrefix:@"工作设置：已启用"];
        const CGFloat left=shop?0:10;
        const CGFloat fontSize=heading?15.5:14.0;
        auto* field=storageLabel(doc,line,NSZeroRect,NSTextAlignmentLeft,fontSize,heading);
        field.font=OriginalAdvisorFont(fontSize,heading);
        field.cell.wraps=YES;field.maximumNumberOfLines=0;field.lineBreakMode=NSLineBreakByWordWrapping;
        if(blocked)
            field.textColor=[NSColor colorWithCalibratedRed:1 green:.61 blue:.52 alpha:1];
        else if(heading)
            field.textColor=OriginalAdvisorBrightGoldColor();
        else if(highlight)
            field.textColor=OriginalAdvisorGoldTextColor();
        else
            field.textColor=OriginalAdvisorIvoryColor();
        const CGFloat width=w-64-left;
        const CGFloat height=ceil([field.cell cellSizeForBounds:NSMakeRect(0,0,width,4096)].height)+4;
        if(shop&&total)total+=8;
        if(heading&&!shop&&total)total+=5;
        total+=height;field.frame=NSMakeRect(left,total,width,height);
    }
    const CGFloat h=std::clamp(ceil((total+footer+58)/16)*16,144.0,544.0);
    const CGFloat visible=h-footer-54;
    for(NSView* field in doc.subviews)field.frameOrigin=NSMakePoint(NSMinX(field.frame),total-NSMinY(field.frame));
    [self setContentSize:NSMakeSize(w,h)];body.frame=NSMakeRect(0,0,w,h);self.contentView=body;
    NSTextField* titleField=storageLabel(body,_messageText,NSMakeRect(20,h-43,w-40,28),NSTextAlignmentCenter,19,YES);
    titleField.font=OriginalAdvisorFont(19,YES);
    titleField.textColor=OriginalAdvisorBrightGoldColor();
    // Subtle inset divider kept strictly inside the 16px border tiles so
    // checkCityPanelArt's exact SG3 edge pixels remain untouched.
    NSView* divider=[[NSView alloc] initWithFrame:NSMakeRect(28,h-48,w-56,1)];
    divider.wantsLayer=YES;
    divider.layer.backgroundColor=[OriginalAdvisorGoldColor() colorWithAlphaComponent:0.42].CGColor;
    [body addSubview:divider];
    auto* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(24,footer,w-48,visible)];
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=total>visible;
    scroll.autohidesScrollers=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;
    scroll.scrollerKnobStyle=NSScrollerKnobStyleLight;
    scroll.borderType=NSNoBorder;
    doc.frame=NSMakeRect(0,0,scroll.contentSize.width,total);scroll.documentView=doc;
    [body addSubview:scroll];[doc scrollPoint:NSMakePoint(0,MAX(0,total-visible))];
    if(_accessoryView){_accessoryView.frameOrigin=NSMakePoint(24,56);[body addSubview:_accessoryView];}
    if(_onTopicHelp)
        panelButton(body,_art,NSMakeRect(14,13,24,24),@"?",self,@selector(showTopicHelp:),541).accessibilityLabel=@"查看相关帮助";
    for(InspectionAction* b in _buttons){
        b.frame=b.tag?NSMakeRect((_onTopicHelp?52:24)+(b.tag-1)*154,13,144,32):
            b.faceArt?NSMakeRect(w-36,13,24,24):NSMakeRect(w-100,13,80,32);
        [body addSubview:b];
    }
}
@end
