/*
 * FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
 * https://github.com/rh1tech/frank-war2
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
 * file for details.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

/*
 * the desktop editions on macOS: the menu bar (in place of SDL's own) and the
 * About panel. File > Import Disc Image... hands the chosen image to the
 * import screen as a drop on the window.
 */
#import <Cocoa/Cocoa.h>

#include "desk.h"

#define REPO "https://github.com/rh1tech/frank-war2"

@interface W2Menu : NSObject <NSMenuItemValidation>
@end

@implementation W2Menu

- (void)about:(id)sender {
    (void)sender;
    NSString *credits = @"FRANK War2 plays Warcraft II from your own discs.\n\n"
                         "Copyright © 2026 Mikhail Matveev, rh1.tech\n"
                         "Free software under the GNU General Public License 3.0.\n"
                         REPO "\n\n"
                         "Warcraft II © 1995–1997 Blizzard Entertainment. Warcraft is a trademark or "
                         "registered trademark of Blizzard Entertainment, Inc. This is an unofficial fan project, "
                         "not affiliated with or endorsed by Blizzard. No game data is included.\n\n"
                         "SDL 2 (zlib licence). The icon's letter: the New Rocker font (SIL Open Font Licence 1.1).";
    NSMutableParagraphStyle *centred = [[NSMutableParagraphStyle alloc] init];
    centred.alignment = NSTextAlignmentCenter;
    NSMutableAttributedString *text = [[NSMutableAttributedString alloc]
        initWithString:credits
            attributes:@{NSFontAttributeName : [NSFont systemFontOfSize:[NSFont smallSystemFontSize]],
                         NSForegroundColorAttributeName : [NSColor labelColor],
                         NSParagraphStyleAttributeName : centred}];
    NSRange link = [credits rangeOfString:@REPO];
    [text addAttribute:NSLinkAttributeName value:[NSURL URLWithString:@REPO] range:link];
    [NSApp orderFrontStandardAboutPanelWithOptions:@{
        NSAboutPanelOptionCredits : text,
        NSAboutPanelOptionVersion : @"", /* "Version 1.00", not "Version 1.00 (1.00)" */
        @"Copyright" : @"© 2026 Mikhail Matveev. GPL 3.0. No game data is included.",
    }];
}

- (void)importImage:(id)sender {
    (void)sender;
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.message = @"Choose a disc image: the .cue file (with its .bin or .img beside it).";
    panel.allowsMultipleSelection = NO;
    panel.canChooseDirectories = NO;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    panel.allowedFileTypes = @[ @"cue", @"bin", @"img", @"iso" ];
#pragma clang diagnostic pop
    if ([panel runModal] != NSModalResponseOK || !panel.URL) return;
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_DROPFILE;
    e.drop.file = SDL_strdup(panel.URL.fileSystemRepresentation);
    e.drop.windowID = SDL_GetWindowID(desk_window());
    SDL_PushEvent(&e);
}

- (void)showFolder:(id)sender {
    (void)sender;
    NSString *home = [NSString stringWithUTF8String:desk_home()];
    [[NSFileManager defaultManager] createDirectoryAtPath:home withIntermediateDirectories:YES attributes:nil error:nil];
    [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:home isDirectory:YES]];
}

- (void)fullscreen:(id)sender {
    (void)sender;
    desk_toggle_fullscreen();
}

- (void)openRepo:(id)sender {
    (void)sender;
    [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@REPO]];
}

- (void)openGuide:(id)sender {
    (void)sender;
    [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@REPO "/blob/main/INSTALL.md#7-on-a-mac"]];
}

- (void)openIssues:(id)sender {
    (void)sender;
    [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:@REPO "/issues"]];
}

- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if (item.action == @selector(importImage:)) return desk_importing();
    if (item.action == @selector(fullscreen:))
        item.title = (SDL_GetWindowFlags(desk_window()) & SDL_WINDOW_FULLSCREEN) ? @"Exit Full Screen" : @"Enter Full Screen";
    return YES;
}

@end

static W2Menu *target;

static NSMenuItem *add(NSMenu *menu, NSString *title, SEL action, NSString *key, id to) {
    NSMenuItem *item = [menu addItemWithTitle:title action:action keyEquivalent:key];
    item.target = to;
    return item;
}

void desk_platform_menu(void) {
    @autoreleasepool {
        target = [[W2Menu alloc] init];
        NSString *name = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"];
        if (!name) name = @"FRANK War2";
        NSMenu *bar = [[NSMenu alloc] init];

        NSMenu *app = [[NSMenu alloc] initWithTitle:name];
        add(app, [@"About " stringByAppendingString:name], @selector(about:), @"", target);
        [app addItem:[NSMenuItem separatorItem]];
        NSMenu *services = [[NSMenu alloc] init];
        [app addItemWithTitle:@"Services" action:nil keyEquivalent:@""].submenu = services;
        [NSApp setServicesMenu:services];
        [app addItem:[NSMenuItem separatorItem]];
        add(app, [@"Hide " stringByAppendingString:name], @selector(hide:), @"h", NSApp);
        add(app, @"Hide Others", @selector(hideOtherApplications:), @"h", NSApp).keyEquivalentModifierMask =
            NSEventModifierFlagCommand | NSEventModifierFlagOption;
        add(app, @"Show All", @selector(unhideAllApplications:), @"", NSApp);
        [app addItem:[NSMenuItem separatorItem]];
        add(app, [@"Quit " stringByAppendingString:name], @selector(terminate:), @"q", NSApp);
        [bar addItemWithTitle:@"" action:nil keyEquivalent:@""].submenu = app;

        NSMenu *file = [[NSMenu alloc] initWithTitle:@"File"];
        add(file, @"Import Disc Image…", @selector(importImage:), @"o", target);
        add(file, @"Show Game Folder in Finder", @selector(showFolder:), @"", target);
        [file addItem:[NSMenuItem separatorItem]];
        add(file, @"Close Window", @selector(terminate:), @"w", NSApp);
        [bar addItemWithTitle:@"File" action:nil keyEquivalent:@""].submenu = file;

        NSMenu *view = [[NSMenu alloc] initWithTitle:@"View"];
        add(view, @"Enter Full Screen", @selector(fullscreen:), @"f", target);
        [bar addItemWithTitle:@"View" action:nil keyEquivalent:@""].submenu = view;

        NSMenu *window = [[NSMenu alloc] initWithTitle:@"Window"];
        add(window, @"Minimize", @selector(performMiniaturize:), @"m", nil);
        add(window, @"Zoom", @selector(performZoom:), @"", nil);
        [bar addItemWithTitle:@"Window" action:nil keyEquivalent:@""].submenu = window;
        [NSApp setWindowsMenu:window];

        NSMenu *help = [[NSMenu alloc] initWithTitle:@"Help"];
        add(help, @"FRANK War2 on GitHub", @selector(openRepo:), @"", target);
        add(help, @"Installing and Playing", @selector(openGuide:), @"", target);
        add(help, @"Report a Problem", @selector(openIssues:), @"", target);
        [bar addItemWithTitle:@"Help" action:nil keyEquivalent:@""].submenu = help;
        [NSApp setHelpMenu:help];

        [NSApp setMainMenu:bar];
    }
}
