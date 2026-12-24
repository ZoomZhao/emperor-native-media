// SPDX-License-Identifier: MIT
// Selection and briefing are read-only. Only the final city button starts
// playback, using the package index from the unfiltered catalog.
#pragma once
#include "original_campaign_story.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace game_lab {
struct CampaignBrowserRow {
    std::string title,menuName;
    std::string package;
    std::string missionLabel,introduction,narrative;
};
inline NSString* campaignCategoryBadgeForPackage(const std::string& package) {
    std::string name = package;
    const std::string prefix = "Campaigns/";
    if (name.rfind(prefix, 0) == 0) name = name.substr(prefix.size());
    if (name.size() >= 2 && name[0] >= '1' && name[0] <= '7' && name[1] == ' ') {
        if (name.find("Dynast") != std::string::npos) return @"历史朝代";
    }
    if (name.size() >= 2 && ((name[0] >= '1' && name[0] <= '8') || name[0] == 'X') && name[1] == ' ') {
        return @"征服战役";
    }
    return @"开放沙盒";
}
}

static inline NSFont* CampaignBrowserFont(CGFloat size,BOOL semibold) {
    NSString* name=semibold?@"PingFangSC-Semibold":@"PingFangSC-Regular";
    NSFont* font=[NSFont fontWithName:name size:size];
    if(font)return font;
    return semibold?[NSFont systemFontOfSize:size weight:NSFontWeightSemibold]
                   :[NSFont systemFontOfSize:size weight:NSFontWeightRegular];
}

// Custom imperial lacquer search field cell eliminating the blue Aqua ring and
// gray bezel while retaining native NSSearchField editing, IME, and clear button.
@interface ImperialSearchFieldCell : NSSearchFieldCell
@end
@implementation ImperialSearchFieldCell
- (NSRect)searchTextRectForBounds:(NSRect)rect {
    const CGFloat rightPad=self.stringValue.length>0?28.0:10.0;
    NSRect textRect=NSMakeRect(NSMinX(rect)+30.0,NSMinY(rect),
                               MAX(20.0,NSWidth(rect)-30.0-rightPad),NSHeight(rect));
    NSFont* font=self.font?:CampaignBrowserFont(13.0,NO);
    const CGFloat lineH=std::ceil(font.ascender-font.descender+font.leading)+2.0;
    if(lineH<NSHeight(textRect)){
        textRect.origin.y+=std::floor((NSHeight(textRect)-lineH)*0.5);
        textRect.size.height=lineH;
    }
    return textRect;
}
- (NSRect)drawingRectForBounds:(NSRect)theRect {
    return [self searchTextRectForBounds:theRect];
}
- (NSRect)titleRectForBounds:(NSRect)theRect {
    return [self searchTextRectForBounds:theRect];
}
- (NSRect)cancelButtonRectForBounds:(NSRect)rect {
    const CGFloat side=16.0;
    return NSMakeRect(NSMaxX(rect)-side-8.0,std::round(NSMidY(rect)-side*0.5),side,side);
}
- (void)editWithFrame:(NSRect)rect inView:(NSView*)controlView editor:(NSText*)textObj
             delegate:(id)delegate event:(NSEvent*)event {
    [super editWithFrame:[self searchTextRectForBounds:rect] inView:controlView
                  editor:textObj delegate:delegate event:event];
}
- (void)selectWithFrame:(NSRect)rect inView:(NSView*)controlView editor:(NSText*)textObj
               delegate:(id)delegate start:(NSInteger)selStart length:(NSInteger)selLength {
    [super selectWithFrame:[self searchTextRectForBounds:rect] inView:controlView
                    editor:textObj delegate:delegate start:selStart length:selLength];
}
- (void)drawWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    NSWindow* win=controlView.window;
    const BOOL focused=win&&[win.firstResponder isKindOfClass:[NSTextView class]]&&
        ((NSTextView*)win.firstResponder).delegate==(id)controlView;
    NSBezierPath* plate=[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(cellFrame,0.75,0.75)
        xRadius:6.0 yRadius:6.0];
    [[NSColor colorWithCalibratedRed:0.060 green:0.038 blue:0.020 alpha:0.94] setFill];
    [plate fill];
    NSColor* border=focused
        ?[NSColor colorWithCalibratedRed:0.98 green:0.82 blue:0.42 alpha:0.96]
        :[NSColor colorWithCalibratedRed:0.80 green:0.62 blue:0.30 alpha:0.65];
    [border setStroke];
    plate.lineWidth=focused?1.4:1.0;
    [plate stroke];

    // Gold vector magnifying glass icon
    NSColor* iconColor=focused
        ?[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.48 alpha:0.95]
        :[NSColor colorWithCalibratedRed:0.86 green:0.70 blue:0.38 alpha:0.78];
    const CGFloat cx=NSMinX(cellFrame)+15.5,cy=NSMidY(cellFrame)-0.5,r=4.6;
    NSBezierPath* glass=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(cx-r,cy-r,r*2.0,r*2.0)];
    glass.lineWidth=1.45;
    [iconColor setStroke];
    [glass stroke];
    NSBezierPath* handle=[NSBezierPath bezierPath];
    [handle moveToPoint:NSMakePoint(cx+r*0.72,cy+r*0.72)];
    [handle lineToPoint:NSMakePoint(cx+r*1.52,cy+r*1.52)];
    handle.lineWidth=1.55;
    handle.lineCapStyle=NSLineCapStyleRound;
    [handle stroke];

    NSString* val=self.stringValue?:@"";
    if(!val.length&&!focused){
        NSString* ph=self.placeholderString?:@"";
        if(ph.length){
            NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
            p.lineBreakMode=NSLineBreakByTruncatingTail;
            NSDictionary* attrs=@{
                NSFontAttributeName:self.font?:CampaignBrowserFont(13.0,NO),
                NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:0.80 green:0.68 blue:0.45 alpha:0.62],
                NSParagraphStyleAttributeName:p};
            const NSRect tr=[self searchTextRectForBounds:cellFrame];
            [ph drawInRect:tr withAttributes:attrs];
        }
        return;
    }
    [self drawInteriorWithFrame:cellFrame inView:controlView];
}
- (void)drawInteriorWithFrame:(NSRect)cellFrame inView:(NSView*)controlView {
    NSString* val=self.stringValue?:@"";
    NSWindow* win=controlView.window;
    const BOOL focused=win&&[win.firstResponder isKindOfClass:[NSTextView class]]&&
        ((NSTextView*)win.firstResponder).delegate==(id)controlView;
    if(!focused&&val.length){
        NSMutableParagraphStyle* p=[[NSMutableParagraphStyle alloc] init];
        p.lineBreakMode=NSLineBreakByTruncatingTail;
        NSDictionary* attrs=@{
            NSFontAttributeName:self.font?:CampaignBrowserFont(13.0,NO),
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0],
            NSParagraphStyleAttributeName:p};
        [val drawInRect:[self searchTextRectForBounds:cellFrame] withAttributes:attrs];
    }
    if(val.length&&self.cancelButtonCell){
        const NSRect cRect=[self cancelButtonRectForBounds:cellFrame];
        NSBezierPath* circle=[NSBezierPath bezierPathWithOvalInRect:NSInsetRect(cRect,1.5,1.5)];
        [[NSColor colorWithCalibratedRed:0.42 green:0.28 blue:0.14 alpha:0.75] setFill];
        [circle fill];
        NSBezierPath* cross=[NSBezierPath bezierPath];
        const CGFloat mx=NSMidX(cRect),my=NSMidY(cRect),d=2.8;
        [cross moveToPoint:NSMakePoint(mx-d,my-d)];[cross lineToPoint:NSMakePoint(mx+d,my+d)];
        [cross moveToPoint:NSMakePoint(mx+d,my-d)];[cross lineToPoint:NSMakePoint(mx-d,my+d)];
        cross.lineWidth=1.35;cross.lineCapStyle=NSLineCapStyleRound;
        [[NSColor colorWithCalibratedRed:0.98 green:0.86 blue:0.56 alpha:0.92] setStroke];
        [cross stroke];
    }
}
@end

@interface ImperialSearchField : NSSearchField
@end
@implementation ImperialSearchField
+ (Class)cellClass { return [ImperialSearchFieldCell class]; }
- (instancetype)initWithFrame:(NSRect)frameRect {
    if((self=[super initWithFrame:frameRect])){
        if(![self.cell isKindOfClass:[ImperialSearchFieldCell class]]){
            ImperialSearchFieldCell* c=[[ImperialSearchFieldCell alloc] initTextCell:@""];
            self.cell=c;
        }
        self.focusRingType=NSFocusRingTypeNone;
        self.cell.focusRingType=NSFocusRingTypeNone;
        ((NSSearchFieldCell*)self.cell).searchButtonCell=nil;
        self.drawsBackground=NO;
        self.bezeled=NO;
        self.bordered=NO;
        self.font=CampaignBrowserFont(13.0,NO);
        self.textColor=[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0];
        self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    }
    return self;
}
- (void)styleActiveEditor {
    NSText* editor=[self currentEditor];
    if([editor isKindOfClass:[NSTextView class]]){
        NSTextView* tv=(NSTextView*)editor;
        tv.insertionPointColor=[NSColor colorWithCalibratedRed:1.0 green:0.86 blue:0.48 alpha:1.0];
        tv.textColor=[NSColor colorWithCalibratedRed:0.98 green:0.92 blue:0.76 alpha:1.0];
        tv.drawsBackground=NO;
        tv.selectedTextAttributes=@{
            NSBackgroundColorAttributeName:[NSColor colorWithCalibratedRed:0.52 green:0.33 blue:0.12 alpha:0.75],
            NSForegroundColorAttributeName:[NSColor colorWithCalibratedRed:1.0 green:0.96 blue:0.84 alpha:1.0]};
    }
}
- (BOOL)becomeFirstResponder {
    const BOOL ok=[super becomeFirstResponder];
    [self styleActiveEditor];
    self.needsDisplay=YES;
    return ok;
}
- (void)textDidBeginEditing:(NSNotification*)notification {
    [super textDidBeginEditing:notification];
    [self styleActiveEditor];
    self.needsDisplay=YES;
}
- (void)textDidEndEditing:(NSNotification*)notification {
    [super textDidEndEditing:notification];
    self.needsDisplay=YES;
}
- (void)mouseDown:(NSEvent*)event {
    const NSPoint pt=[self convertPoint:event.locationInWindow fromView:nil];
    if(self.stringValue.length>0){
        const NSRect cRect=[((ImperialSearchFieldCell*)self.cell) cancelButtonRectForBounds:self.bounds];
        if(NSPointInRect(pt,NSInsetRect(cRect,-3.0,-3.0))){
            self.stringValue=@"";
            [self sendAction:self.action to:self.target];
            self.needsDisplay=YES;
            return;
        }
    }
    [super mouseDown:event];
    [self styleActiveEditor];
    self.needsDisplay=YES;
}
@end

@interface CampaignLandscape : NSView
@property(nonatomic,strong) NSImage* landscape;
@end
@implementation CampaignLandscape
- (void)drawRect:(NSRect)dirty {
    [NSColor.blackColor setFill];NSRectFill(dirty);
    if(!_landscape)return;
    const NSSize size=_landscape.size;
    const CGFloat scale=MAX(NSWidth(self.bounds)/size.width,NSHeight(self.bounds)/size.height);
    NSRect dest=NSMakeRect(floor((NSWidth(self.bounds)-scale*size.width)/2),
        floor((NSHeight(self.bounds)-scale*size.height)/2),ceil(scale*size.width),ceil(scale*size.height));
    [_landscape drawInRect:dest];
}
@end

@interface OriginalCampaignBrowserPanel : NSPanel<NSTableViewDelegate,NSTableViewDataSource,NSSearchFieldDelegate>
@property(nonatomic,copy) void (^onStart)(NSInteger row,NSInteger difficulty);
@property(nonatomic,copy) NSArray<NSString*>* (^goalsForPackage)(const std::string& package);
@property(nonatomic,strong) NSImage* backgroundImage;
@property(nonatomic,strong) NSImage* briefingImage;
- (instancetype)initWithArt:(CityPanelArt*)art;
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows;
- (void)showOverWindow:(NSWindow*)window;
- (void)fitParent;
@end

@implementation OriginalCampaignBrowserPanel {
    CityPanelArt* _art;
    CampaignLandscape* _scene;
    NSView* _chooser;
    NSView* _briefing;
    NSTableView* _table;
    NSScrollView* _list;
    ImperialSearchField* _searchField;
    NSImageView* _illustration;
    NSTextField* _caption;
    CampaignStoryView* _intro;
    OriginalPanelButton *_start,*_categories,*_enter,*_up,*_down;
    NSTextField* _difficultyLabel;
    NSInteger _difficulty;
    std::vector<game_lab::CampaignBrowserRow> _rows;
    std::vector<size_t> _filteredIndices;
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithArt:(CityPanelArt*)art {
    if(!(self=[super initWithContentRect:NSMakeRect(0,0,1024,768) styleMask:NSWindowStyleMaskBorderless
            backing:NSBackingStoreBuffered defer:NO]))return nil;
    _art=art;_difficulty=2;
    self.title=@"选择战役";self.releasedWhenClosed=NO;self.hasShadow=NO;self.hidesOnDeactivate=NO;
    self.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    _scene=[[CampaignLandscape alloc] initWithFrame:NSMakeRect(0,0,1024,768)];self.contentView=_scene;
    _chooser=[[NSView alloc] initWithFrame:panelRect(_scene,120,176,776,432)];
    _chooser.autoresizingMask=NSViewMinXMargin|NSViewMaxXMargin|NSViewMinYMargin|NSViewMaxYMargin;
    [_scene addSubview:_chooser];
    auto* left=panelField(_chooser,art,NSMakeRect(0,0,352,432),NO);
    panelLabel(left,@"选择一个历史战役",panelRect(left,12,20,310,24),panelGold(),16);
    auto* well=panelField(left,art,panelRect(left,24,60,272,304));
    _searchField=[[ImperialSearchField alloc] initWithFrame:panelRect(well,6,4,260,30)];
    _searchField.placeholderString=@"搜索战役、类别或文件名";
    _searchField.accessibilityIdentifier=@"original-campaign-search";
    _searchField.delegate=self;_searchField.target=self;_searchField.action=@selector(onSearchChanged:);
    [well addSubview:_searchField];
    _list=[[NSScrollView alloc] initWithFrame:panelRect(well,6,2,260,260)];
    _list.drawsBackground=NO;_list.borderType=NSNoBorder;_list.autohidesScrollers=YES;
    _list.scrollerStyle=NSScrollerStyleOverlay;_list.automaticallyAdjustsContentInsets=NO;
    _table=[[NSTableView alloc] initWithFrame:_list.bounds];
    _table.style=NSTableViewStylePlain;_table.headerView=nil;_table.backgroundColor=NSColor.clearColor;
    _table.rowHeight=16;_table.intercellSpacing=NSZeroSize;_table.focusRingType=NSFocusRingTypeNone;
    _table.selectionHighlightStyle=NSTableViewSelectionHighlightStyleNone;
    _table.allowsEmptySelection=NO;_table.allowsMultipleSelection=NO;
    _table.delegate=self;_table.dataSource=self;_table.target=self;_table.doubleAction=@selector(startCampaign:);
    auto* column=[[NSTableColumn alloc] initWithIdentifier:@"campaign"];
    column.width=260;[_table addTableColumn:column];_list.documentView=_table;[well addSubview:_list];
    _categories=panelButton(well,art,panelRect(well,8,271,130,25),@"全部战役",self,@selector(toggleFilter:));
    _categories.accessibilityIdentifier=@"original-campaign-categories";
    auto* back=panelButton(left,art,panelRect(left,24,382,195,25),@"返回战役菜单",self,@selector(cancelBrowser:));
    back.accessibilityIdentifier=@"original-campaign-cancel";
    _start=panelButton(left,art,panelRect(left,223,382,105,25),@"继续",self,@selector(startCampaign:));
    _start.prominent=YES;_start.accessibilityIdentifier=@"original-campaign-start";
    _start.keyEquivalent=@"\r";
    _illustration=panelImage(_chooser,NSMakeRect(360,224,416,208),nil);
    _illustration.accessibilityIdentifier=@"original-campaign-art";
    auto* card=panelField(_chooser,art,NSMakeRect(360,0,416,208),NO);
    _caption=panelLabel(card,@"",panelRect(card,14,14,400,20),panelGold());
    _intro=[[CampaignStoryView alloc] initWithFrame:panelRect(card,22,38,384,154)];
    [card addSubview:_intro];
    return self;
}
- (void)fitParent {
    NSWindow* parent=self.parentWindow;
    if(!parent)return;
    const NSRect frame=[parent convertRectToScreen:[parent.contentView convertRect:parent.contentView.bounds toView:nil]];
    [self setFrame:frame display:YES];
}
- (void)showOverWindow:(NSWindow*)window {
    if(!self.parentWindow)[window addChildWindow:self ordered:NSWindowAbove];
    [self fitParent];[self showSelection];
    [self makeKeyAndOrderFront:nil];[self makeFirstResponder:_table];
}
- (void)orderOut:(id)sender {
    NSWindow* parent=self.parentWindow;
    [parent removeChildWindow:self];[super orderOut:sender];[parent makeKeyWindow];
}
- (void)showSelection {
    [_briefing removeFromSuperview];_briefing=nil;_enter=nil;
    _chooser.hidden=NO;_scene.landscape=_backgroundImage;_scene.needsDisplay=YES;
    [self makeFirstResponder:_table];
}
- (void)applyCampaigns:(const std::vector<game_lab::CampaignBrowserRow>&)rows {
    _rows=rows;_filteredIndices.clear();
    _searchField.stringValue=@"";
    _categories.hidden=!std::any_of(rows.begin(),rows.end(),[](const auto& row){
        return game_lab::campaignStory(row.package).historical;
    });
    [self showAll:_categories.hidden];
}
- (void)showAll:(BOOL)all {
    _searchField.hidden=!all;_searchField.stringValue=@"";
    _categories.title=all?@"历史战役":@"全部战役  ⌘F";
    _categories.accessibilityLabel=_categories.title;
    _list.frame=panelRect(_list.superview,6,all?36:2,260,all?228:262);
    _list.hasVerticalScroller=all;
    [self rebuildFilter];
}
- (void)toggleFilter:(id)sender {
    (void)sender;[self showAll:_searchField.hidden];
    if(_searchField.hidden)[self makeFirstResponder:_table];
    else [self makeFirstResponder:_searchField];
}
- (void)rebuildFilter {
    NSString* query=[_searchField.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    const NSInteger prev=_table.selectedRow;
    const size_t previous=size_t(prev)<_filteredIndices.size()?_filteredIndices[prev]:SIZE_MAX;
    _filteredIndices.clear();
    for(size_t i=0;i<_rows.size();++i){
        const auto& row=_rows[i];
        if(_searchField.hidden&&!game_lab::campaignStory(row.package).historical)continue;
        if(query.length&&![@(row.title.c_str()) localizedCaseInsensitiveContainsString:query]&&
           ![@(row.menuName.c_str()) localizedCaseInsensitiveContainsString:query]&&
           ![@(row.package.c_str()) localizedCaseInsensitiveContainsString:query]&&
           ![game_lab::campaignCategoryBadgeForPackage(row.package) containsString:query])continue;
        _filteredIndices.push_back(i);
    }
    if(_searchField.hidden)std::sort(_filteredIndices.begin(),_filteredIndices.end(),
        [&](size_t a,size_t b){return _rows[a].package<_rows[b].package;});
    [_table reloadData];
    _start.enabled=!_filteredIndices.empty();
    if(_start.enabled){
        auto pos=std::find(_filteredIndices.begin(),_filteredIndices.end(),previous);
        const size_t sel=pos==_filteredIndices.end()?0:size_t(pos-_filteredIndices.begin());
        [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:sel] byExtendingSelection:NO];
        [_table scrollRowToVisible:NSInteger(sel)];
    }
    [self updatePreview];
}
- (void)onSearchChanged:(id)sender {(void)sender;[self rebuildFilter];}
- (void)controlTextDidChange:(NSNotification*)notification {
    if(notification.object==_searchField){
        _searchField.needsDisplay=YES;
        [self rebuildFilter];
    }
}
- (BOOL)control:(NSControl*)control textView:(NSTextView*)textView doCommandBySelector:(SEL)commandSelector {
    (void)textView;
    if(control==_searchField){
        if(commandSelector==@selector(cancelOperation:)){
            if(_searchField.stringValue.length>0){
                _searchField.stringValue=@"";
                _searchField.needsDisplay=YES;
                [self rebuildFilter];
            }else{
                [self cancelBrowser:nil];
            }
            return YES;
        }
        if(commandSelector==@selector(insertNewline:)){
            if(!_filteredIndices.empty())[self startCampaign:nil];
            return YES;
        }
        if(commandSelector==@selector(moveDown:)||commandSelector==@selector(moveUp:)){
            const NSInteger count=NSInteger(_filteredIndices.size());
            if(count>0){
                NSInteger cur=_table.selectedRow;
                if(cur<0)cur=0;
                else if(commandSelector==@selector(moveDown:))cur=std::min(count-1,cur+1);
                else cur=std::max<NSInteger>(0,cur-1);
                [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:NSUInteger(cur)] byExtendingSelection:NO];
                [_table scrollRowToVisible:cur];
            }
            return YES;
        }
    }
    return NO;
}
- (NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {(void)tableView;return NSInteger(_filteredIndices.size());}
- (NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    (void)column;
    const auto& entry=_rows[_filteredIndices[row]];
    auto* text=[OriginalPanelText labelWithString:[NSString stringWithFormat:@"%ld  %@",long(row+1),@(entry.menuName.c_str())]];
    text.font=panelFont(12);text.lineBreakMode=NSLineBreakByTruncatingTail;
    text.textColor=row==tableView.selectedRow?panelGold():NSColor.whiteColor;
    return text;
}
- (void)tableViewSelectionDidChange:(NSNotification*)note {
    (void)note;[self updatePreview];
}
- (void)updatePreview {
    const NSInteger row=_table.selectedRow;
    [_table enumerateAvailableRowViewsUsingBlock:^(NSTableRowView* view,NSInteger r){
        NSTextField* label=[view viewAtColumn:0];
        label.textColor=r==row?panelGold():NSColor.whiteColor;
    }];
    if(size_t(row)>=_filteredIndices.size()){
        _illustration.image=nil;_caption.stringValue=@"没有匹配的战役";
        [_intro display:@"" ink:panelGold() picture:nil help:nil];return;
    }
    const auto& entry=_rows[_filteredIndices[row]];
    _illustration.image=_art[@(game_lab::campaignStory(entry.package).illustration)];
    _caption.stringValue=@(entry.title.c_str());shadowCityPanelLabel(_caption);
    [_intro display:@(entry.introduction.c_str()) ink:panelGold() picture:nil help:nil];
}
- (void)changeDifficulty:(NSButton*)sender {
    _difficulty=std::clamp<NSInteger>(_difficulty+sender.tag,0,4);
    _up.enabled=_difficulty<4;_down.enabled=_difficulty>0;
    NSArray* names=@[@"非常简单",@"简单",@"普通",@"困难",@"非常困难"];
    _difficultyLabel.stringValue=[@"难度等级  " stringByAppendingString:names[_difficulty]];
    shadowCityPanelLabel(_difficultyLabel);
}
- (void)showBriefing:(const game_lab::CampaignBrowserRow&)row {
    NSArray<NSString*>* goals=self.goalsForPackage?self.goalsForPackage(row.package):nil;
    [self makeFirstResponder:nil];
    _chooser.hidden=YES;_scene.landscape=_briefingImage?:_backgroundImage;_scene.needsDisplay=YES;
    NSRect bounds=_scene.bounds;
    _briefing=panelField(_scene,_art,NSMakeRect(floor(NSMidX(bounds))-320,floor(NSMidY(bounds))-224,640,464),NO);
    _briefing.autoresizingMask=_chooser.autoresizingMask;
    _briefing.accessibilityIdentifier=@"original-campaign-briefing";
    auto rect=[&](CGFloat x,CGFloat y,CGFloat w,CGFloat h){return panelRect(_briefing,x,y,w,h);};
    panelLabel(_briefing,@(row.missionLabel.c_str()),rect(16,9,554,24),panelGold(),16);
    panelLabel(_briefing,@(row.title.c_str()),rect(14,36,608,20),NSColor.whiteColor,12,NSTextAlignmentLeft);
    for(int i=0;i<38;++i)panelImage(_briefing,rect(16+i*16,53,16,3),_art[@(i==0?616:i==37?618:617)]);
    panelLabel(_briefing,@"目标",rect(48,59,400,18),NSColor.whiteColor,12,NSTextAlignmentLeft);
    const CGFloat extra=16*std::clamp<NSInteger>(NSInteger(goals.count)-2,0,6);
    auto* well=panelField(_briefing,_art,rect(16,76,608,48+extra));
    auto* scroll=[[NSScrollView alloc] initWithFrame:panelRect(well,4,4,600,40+extra)];
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=goals.count>8;scroll.scrollerStyle=NSScrollerStyleOverlay;
    auto* doc=[[CampaignDocument alloc] initWithFrame:NSMakeRect(0,0,600,MAX(40+extra,goals.count*16.+8))];
    if(!goals.count)panelLabel(doc,goals?@"自由建设":@"未能读取任务目标",NSMakeRect(28,4,550,20),panelGold(),12,NSTextAlignmentLeft);
    for(NSUInteger i=0;i<goals.count;++i){
        panelImage(doc,NSMakeRect(7,7+i*16,16,16),_art[@620]);
        panelLabel(doc,goals[i],NSMakeRect(28,5+i*16,550,18),panelGold(),12,NSTextAlignmentLeft);
    }
    scroll.documentView=doc;[well addSubview:scroll];
    auto* story=panelField(_briefing,_art,rect(16,152+extra,608,256-extra));
    auto* copy=[[CampaignStoryView alloc] initWithFrame:panelRect(story,8,4,512,248-extra)];
    [story addSubview:copy];[copy display:@(row.narrative.c_str()) ink:panelGold() picture:nil help:nil];
    _up=panelButton(_briefing,_art,rect(21,420,24,24),@"升",self,@selector(changeDifficulty:),600);_up.tag=1;
    _up.accessibilityLabel=@"提高难度";_up.accessibilityIdentifier=@"original-campaign-harder";
    _down=panelButton(_briefing,_art,rect(45,420,24,24),@"降",self,@selector(changeDifficulty:),604);_down.tag=-1;
    _down.accessibilityLabel=@"降低难度";_down.accessibilityIdentifier=@"original-campaign-easier";
    _difficultyLabel=panelLabel(_briefing,@"",rect(73,421,316,20),NSColor.whiteColor,12,NSTextAlignmentLeft);
    _difficultyLabel.accessibilityIdentifier=@"original-campaign-difficulty";
    [self changeDifficulty:nil];
    _enter=panelButton(_briefing,_art,rect(436,419,177,25),@"到城市去",self,@selector(startCampaign:));
    _enter.keyEquivalent=@"\r";_enter.prominent=YES;_enter.accessibilityIdentifier=@"original-campaign-enter";
    [self makeFirstResponder:_enter];
}
- (void)startCampaign:(id)sender {
    (void)sender;
    const NSInteger row=_table.selectedRow;
    if(size_t(row)>=_filteredIndices.size())return;
    const size_t index=_filteredIndices[row];
    if(!_briefing){[self showBriefing:_rows[index]];return;}
    [self orderOut:nil];
    if(self.onStart)self.onStart(NSInteger(index),_difficulty);
}
- (void)cancelBrowser:(id)sender {
    (void)sender;
    if(_briefing){[self showSelection];return;}
    [self orderOut:nil];
}
- (void)cancelOperation:(id)sender {[self cancelBrowser:sender];}
- (BOOL)performKeyEquivalent:(NSEvent*)event {
    if(!_briefing&&(event.modifierFlags&NSEventModifierFlagCommand)&&
       [event.charactersIgnoringModifiers.lowercaseString isEqualToString:@"f"]){
        if(_searchField.hidden)[self showAll:YES];
        [self makeFirstResponder:_searchField];return YES;
    }
    return [super performKeyEquivalent:event];
}
- (void)keyDown:(NSEvent*)event {
    if(event.keyCode==53){[self cancelBrowser:nil];return;}
    if(event.keyCode==36||event.keyCode==76){[self startCampaign:nil];return;}
    [super keyDown:event];
}
- (void)rightMouseDown:(NSEvent*)event {(void)event;[self cancelBrowser:nil];}
@end
