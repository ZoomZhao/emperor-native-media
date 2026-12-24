// SPDX-License-Identifier: MIT
#pragma once
#include "../app_media.hpp"

// This sheet holds a draft. No writes to the player's INI or the system mixer.
@interface OriginalSoundOptionsPanel : NSPanel
- (instancetype)initWithMix:(const game_lab::AudioMix&)mix art:(CityPanelArt*)art;
- (game_lab::AudioMix)selection;
@property(nonatomic,copy) void (^preview)(NSInteger,game_lab::AudioMix);
@end

@implementation OriginalSoundOptionsPanel {
    NSButton* _enabled[4];
    NSSlider* _level[4];
    NSTextField* _value[4];
}
- (BOOL)canBecomeKeyWindow {return YES;}
- (instancetype)initWithMix:(const game_lab::AudioMix&)mix art:(CityPanelArt*)art {
    const auto rect=NSMakeRect(0,0,512,312);
    if(!(self=[super initWithContentRect:rect styleMask:NSWindowStyleMaskBorderless
        backing:NSBackingStoreBuffered defer:NO]))return nil;
    self.title=@"声音选项";self.releasedWhenClosed=NO;
    self.accessibilityIdentifier=@"original-sound-options";
    auto* body=[[OriginalAdvisorBackdropView alloc] initWithFrame:rect];body.art=art;
    self.contentView=body;
    panelLabel(body,self.title,panelRect(body,20,18,472,28),panelGold(),18);
    NSArray* names=@[@"音乐",@"语音",@"游戏声音",@"环境音效"];
    for(NSInteger k=0;k<4;++k){
        const CGFloat y=62+46*k;
        NSString* name=names[k];
        auto* check=[NSButton checkboxWithTitle:name target:nil action:nil];
        check.frame=panelRect(body,30,y,110,24);check.contentTintColor=OriginalAdvisorBrightGoldColor();
        check.attributedTitle=[[NSAttributedString alloc] initWithString:name
            attributes:@{NSForegroundColorAttributeName:OriginalAdvisorIvoryColor(),NSFontAttributeName:OriginalAdvisorFont(14,YES)}];
        check.state=mix[k].enabled?NSControlStateValueOn:NSControlStateValueOff;
        check.accessibilityIdentifier=[NSString stringWithFormat:@"audio-enabled-%ld",(long)k];
        [body addSubview:check];_enabled[k]=check;
        auto* level=[NSSlider sliderWithValue:mix[k].percent minValue:0 maxValue:100 target:self action:@selector(adjust:)];
        level.numberOfTickMarks=11;level.allowsTickMarkValuesOnly=YES;level.continuous=YES;
        level.frame=panelRect(body,142,y-1,188,30);level.tag=k;
        level.accessibilityIdentifier=[NSString stringWithFormat:@"audio-level-%ld",(long)k];
        level.accessibilityLabel=[name stringByAppendingString:@"音量"];
        [body addSubview:level];_level[k]=level;
        _value[k]=panelLabel(body,@"",panelRect(body,336,y,58,24),panelGold(),14);
        [self adjust:level];
        if(k){
            auto* button=panelButton(body,art,panelRect(body,404,y,76,25),@"试听",self,@selector(audition:));
            button.tag=k;button.accessibilityLabel=[@"试听" stringByAppendingString:name];
        }
    }
    auto* cancel=panelButton(body,art,panelRect(body,112,257,124,28),@"取消",self,@selector(cancelOperation:));
    cancel.keyEquivalent=@"\033";
    auto* ok=panelButton(body,art,panelRect(body,276,257,124,28),@"确定",self,@selector(accept:));
    ok.keyEquivalent=@"\r";
    return self;
}
- (void)adjust:(NSSlider*)slider {
    _value[slider.tag].stringValue=[NSString stringWithFormat:@"%d%%",slider.intValue];
}
- (game_lab::AudioMix)selection {
    game_lab::AudioMix mix;
    for(int k=0;k<4;++k)mix[k]={_enabled[k].state==NSControlStateValueOn,_level[k].intValue};
    return mix;
}
- (void)audition:(NSButton*)button {if(_preview)_preview(button.tag,self.selection);}
- (void)accept:(id)sender {(void)sender;[NSApp stopModalWithCode:NSModalResponseOK];}
- (void)cancelOperation:(id)sender {(void)sender;[NSApp stopModalWithCode:NSModalResponseCancel];}
@end
