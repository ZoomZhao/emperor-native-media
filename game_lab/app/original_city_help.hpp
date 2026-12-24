// SPDX-License-Identifier: MIT
#pragma once
#include "original_campaign_story.hpp"

// Read the player's localized index, including its order and repeated links.
// HYPOTHESIS(city-help-index): this Chinese table has extra rows for the
// keyboard page and a missing pair after the labor camp. Verify the anchor
// titles before accepting numeric links, and never link a placeholder.
inline unsigned cityHelpBody(unsigned topic){
    if(topic<2||topic>179||topic==25)return 0;
    if(topic==3)return 9;
    if(topic==2)return 6;
    if(topic<25)return 2*topic+3;
    return topic<127?2*topic+2:2*topic;
}
inline bool cityHasHelp(const std::vector<std::string>& lines){
    return lines.size()>358&&lines[2]=="帮助主题目录"&&lines[107]=="了解游戏窗口"&&
        lines[345]=="新手入门指导"&&lines[357]=="城门";
}

@interface OriginalCityHelpPanel : NSPanel <NSTextViewDelegate>
@property(nonatomic,readonly) NSTextView* page;
@property(nonatomic,readonly) NSButton* back;
- (BOOL)openTopic:(unsigned)topic;
- (void)openFromInspection:(unsigned)topic;
- (instancetype)initWithArt:(CityPanelArt*)art lines:(const std::vector<std::string>&)lines;
@end

@implementation OriginalCityHelpPanel {
    NSMutableDictionary<NSString*,NSString*>* _articles;
    NSAttributedString* _index;
    NSTextField* _heading;
    NSMutableDictionary<NSNumber*,NSString*>* _titles;
    NSMutableArray<NSDictionary*>* _history;
    BOOL _fromInspection;
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithArt:(CityPanelArt*)art lines:(const std::vector<std::string>&)lines {
    if(!cityHasHelp(lines))return nil;
    NSRect rect=NSMakeRect(0,0,560,514);
    if(!(self=[super initWithContentRect:rect styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.releasedWhenClosed=NO;self.accessibilityIdentifier=@"original-city-help";
    self.title=@(lines[2].c_str());
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:rect];body.art=art;self.contentView=body;
    _heading=panelLabel(body,self.title,panelRect(body,16,13,528,26),panelGold(),16);
    auto* well=panelField(body,art,panelRect(body,16,48,528,410));
    auto* scroll=[[NSScrollView alloc] initWithFrame:NSInsetRect(well.bounds,8,6)];
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=YES;scroll.autohidesScrollers=YES;
    scroll.scrollerStyle=NSScrollerStyleOverlay;scroll.verticalLineScroll=22;
    _page=[[NSTextView alloc] initWithFrame:scroll.bounds];_page.delegate=self;
    _page.editable=NO;_page.selectable=YES;_page.drawsBackground=NO;_page.verticallyResizable=YES;
    _page.textContainer.widthTracksTextView=YES;_page.autoresizingMask=NSViewWidthSizable;
    _page.accessibilityIdentifier=@"original-city-help-content";
    _page.linkTextAttributes=@{NSForegroundColorAttributeName:OriginalAdvisorBrightGoldColor(),
        NSUnderlineStyleAttributeName:@(NSUnderlineStyleSingle)};
    scroll.documentView=_page;[well addSubview:scroll];
    _back=panelButton(body,art,panelRect(body,25,472,112,26),@"返回目录",self,@selector(showIndex:));
    _back.accessibilityIdentifier=@"original-help-index";
    auto* close=panelButton(body,art,panelRect(body,520,474,24,24),@"关闭",self,@selector(closeHelp:),545);
    close.keyEquivalent=@"\r";close.accessibilityIdentifier=@"original-help-close";
    _articles=[NSMutableDictionary dictionary];
    _history=[NSMutableArray array];_titles=[NSMutableDictionary dictionary];
    for(unsigned topic=2;topic<=179;++topic){
        const auto row=cityHelpBody(topic);
        if(!row||lines[row].empty()||lines[row]=="*"||lines[row]=="."||lines[row-1].empty())continue;
        _titles[@(topic)]=@(lines[row-1].c_str());
    }
    auto* index=[[NSMutableAttributedString alloc] initWithString:[NSString stringWithFormat:@"%@\n\n",@(lines[3].c_str())]
        attributes:[self textStyle]];
    NSString* catalog=@(lines[4].c_str());
    for(NSString* entry in [catalog componentsSeparatedByString:@"@L"]){
        NSScanner* scanner=[NSScanner scannerWithString:entry];
        NSInteger topic=0;
        if(![scanner scanString:@"@" intoString:nil]||![scanner scanInteger:&topic]||topic<2||topic>179)continue;
        const auto row=cityHelpBody(unsigned(topic));
        if(!row||lines[row].empty()||lines[row]=="*"||lines[row]==".")continue;
        NSString* label=[[[entry substringFromIndex:scanner.scanLocation] stringByReplacingOccurrencesOfString:@"\016" withString:@""]
            stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(!label.length)continue;
        _articles[label]=@(lines[row].c_str());
        const auto begin=index.length;
        [index appendAttributedString:[[NSAttributedString alloc] initWithString:[label stringByAppendingString:@"\n"]
            attributes:[self textStyle]]];
        [index addAttribute:NSLinkAttributeName value:label range:NSMakeRange(begin,label.length)];
    }
    for(NSNumber* key in _titles){
        const auto row=cityHelpBody(key.unsignedIntValue);
        _articles[_titles[key]]=@(lines[row].c_str());
    }
    _index=index;[self showIndex:nil];return self;
}
- (NSDictionary*)textStyle {
    auto* style=[[NSMutableParagraphStyle alloc] init];style.lineSpacing=4;style.paragraphSpacing=6;
    return @{NSParagraphStyleAttributeName:style,NSFontAttributeName:OriginalAdvisorFont(14,NO),
        NSForegroundColorAttributeName:OriginalAdvisorIvoryColor()};
}
- (void)display:(NSAttributedString*)text heading:(NSString*)heading offset:(CGFloat)offset {
    _heading.stringValue=heading;
    _back.hidden=!_history.count;
    _back.title=_history.count>1?@"返回上页":_fromInspection?@"返回":@"返回目录";
    _page.linkTextAttributes=@{NSForegroundColorAttributeName:_history.count?
        [NSColor colorWithCalibratedRed:.60 green:.94 blue:.55 alpha:1]:OriginalAdvisorBrightGoldColor(),
        NSUnderlineStyleAttributeName:@(NSUnderlineStyleSingle)};
    [_page.textStorage setAttributedString:text];
    [_page.layoutManager ensureLayoutForTextContainer:_page.textContainer];
    [_page scrollPoint:NSMakePoint(0,offset)];
}
- (void)showIndex:(id)sender {
    (void)sender;
    if(_fromInspection&&_history.count==1){[self closeHelp:sender];return;}
    NSDictionary* previous=_history.lastObject;
    if(previous)[_history removeLastObject];
    [self display:previous[@"body"]?:_index heading:previous[@"title"]?:self.title offset:[previous[@"offset"] doubleValue]];
}
- (void)openFromInspection:(unsigned)topic {
    _fromInspection=YES;
    if(![self openTopic:topic])_fromInspection=NO;
}
- (BOOL)openTopic:(unsigned)topic {
    NSString* title=_titles[@(topic)];
    return title&&[self textView:_page clickedOnLink:title atIndex:0];
}
- (BOOL)textView:(NSTextView*)view clickedOnLink:(id)link atIndex:(NSUInteger)index {
    (void)index;
    if(view!=_page||![link isKindOfClass:NSString.class]||!_articles[link])return NO;
    if(_history.count>=64)[_history removeObjectAtIndex:1];
    [_history addObject:@{@"body":[_page.textStorage copy],@"title":_heading.stringValue,
                          @"offset":@(NSMinY(_page.visibleRect))}];
    NSString* text=[_articles[link] stringByReplacingOccurrencesOfString:@"@L" withString:@"\n"];
    text=[text stringByReplacingOccurrencesOfString:@"@P" withString:@"\n\n"];
    // Chinese glyph-run separators can split a word (e.g. 地下 + 水).
    text=[text stringByReplacingOccurrencesOfString:@"@[HB]|@G[0-9]+|\016" withString:@""
        options:NSRegularExpressionSearch range:NSMakeRange(0,text.length)];
    auto* body=[[NSMutableAttributedString alloc] initWithString:text attributes:[self textStyle]];
    auto* pattern=[NSRegularExpression regularExpressionWithPattern:
        @"@([0-9]+)[ \t]*([^@\\s.,!?，。！？、:：；;()（）“”]+)?" options:0 error:nil];
    NSArray<NSTextCheckingResult*>* matches=[pattern matchesInString:text options:0 range:NSMakeRange(0,text.length)];
    for(NSTextCheckingResult* match in matches.reverseObjectEnumerator){
        NSRange phrase=[match rangeAtIndex:2];
        NSNumber* key=@([[text substringWithRange:[match rangeAtIndex:1]] integerValue]);
        NSString* target=_titles[key];
        if(phrase.location!=NSNotFound&&target)
            [body addAttribute:NSLinkAttributeName value:target range:phrase];
        const auto end=phrase.location==NSNotFound?NSMaxRange(match.range):phrase.location;
        [body deleteCharactersInRange:NSMakeRange(match.range.location,end-match.range.location)];
    }
    [self display:body heading:link offset:0];return YES;
}
- (void)cancelOperation:(id)sender {
    if(_history.count)[self showIndex:sender];else [self closeHelp:sender];
}
- (void)closeHelp:(id)sender {(void)sender;if(NSApp.modalWindow==self)[NSApp stopModalWithCode:NSModalResponseOK];}
- (void)rightMouseDown:(NSEvent*)event {[self cancelOperation:event];}
@end
