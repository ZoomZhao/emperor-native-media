#pragma once
#import <AppKit/AppKit.h>

namespace game_lab {

// Cmd+Q is an application-menu key equivalent, not a window key event. An
// NSApplication that has no main menu never consults its delegate: the key
// press is handed to the key window (and to nothing when no window wants it).
// The movie view therefore cannot "swallow" Cmd+Q; it was never routed at all.
// Keep the menu construction here so the App and the regression test use the
// same item, action and key equivalent.
inline NSString* applicationQuitKeyEquivalent() { return @"q"; }

inline NSMenu* makeApplicationMainMenu(NSString* applicationName, SEL aboutAction = @selector(orderFrontStandardAboutPanel:)) {
    NSMenu* mainMenu = [[NSMenu alloc] initWithTitle:@""];
    NSMenuItem* applicationItem = [[NSMenuItem alloc] initWithTitle:@"" action:nil keyEquivalent:@""];
    [mainMenu addItem:applicationItem];
    NSMenu* applicationMenu = [[NSMenu alloc] initWithTitle:applicationName];
    applicationItem.submenu = applicationMenu;
    [applicationMenu addItemWithTitle:[@"关于 " stringByAppendingString:applicationName]
                               action:aboutAction
                        keyEquivalent:@""];
    [applicationMenu addItem:[NSMenuItem separatorItem]];
    // Target stays nil: AppKit walks the responder chain to -[NSApplication terminate:].
    [applicationMenu addItemWithTitle:[@"退出 " stringByAppendingString:applicationName]
                               action:@selector(terminate:)
                        keyEquivalent:applicationQuitKeyEquivalent()];
    return mainMenu;
}

inline NSMenu* installApplicationWindowMenu(NSMenu* mainMenu) {
    if (!mainMenu) return nil;
    NSMenuItem* existing = [mainMenu itemWithTitle:@"窗口"];
    if (existing && existing.submenu) {
        NSApp.windowsMenu = existing.submenu;
        return existing.submenu;
    }
    NSMenuItem* windowItem = [[NSMenuItem alloc] initWithTitle:@"窗口" action:nil keyEquivalent:@""];
    NSMenu* windowMenu = [[NSMenu alloc] initWithTitle:@"窗口"];
    windowItem.submenu = windowMenu;
    [windowMenu addItemWithTitle:@"最小化" action:@selector(performMiniaturize:) keyEquivalent:@"m"];
    [windowMenu addItemWithTitle:@"缩放" action:@selector(performZoom:) keyEquivalent:@""];
    NSMenuItem* fullScreen = [[NSMenuItem alloc] initWithTitle:@"进入全屏"
                                                        action:@selector(toggleFullScreen:)
                                                 keyEquivalent:@"f"];
    fullScreen.keyEquivalentModifierMask = NSEventModifierFlagCommand | NSEventModifierFlagControl;
    [windowMenu addItem:fullScreen];
    [windowMenu addItem:[NSMenuItem separatorItem]];
    [windowMenu addItemWithTitle:@"前置全部窗口" action:@selector(arrangeInFront:) keyEquivalent:@""];
    [mainMenu addItem:windowItem];
    NSApp.windowsMenu = windowMenu;
    return windowMenu;
}

inline void installApplicationMainMenu(NSString* applicationName, SEL aboutAction = @selector(orderFrontStandardAboutPanel:)) {
    NSApp.mainMenu = makeApplicationMainMenu(applicationName, aboutAction);
}

} // namespace game_lab
