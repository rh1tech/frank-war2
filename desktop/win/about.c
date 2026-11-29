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
 * the desktop editions on Windows: "About FRANK War2..." in the window menu
 * (the icon at the top left, or Alt+Space): the version, the copyright, the
 * project's page.
 */
#include <windows.h>
#include <shellapi.h>
#include <SDL_syswm.h>

#include "desk.h"

#define IDM_ABOUT 0x0010 /* a system-menu command: below 0xF000, a multiple of 16 */
#define REPO L"https://github.com/rh1tech/frank-war2"

static WNDPROC sdl_proc;

static void about(HWND hwnd) {
    wchar_t title[64], text[1024];
    int n = GetWindowTextW(hwnd, title, 64);
    if (n <= 0) wcscpy(title, L"FRANK War2");
    _snwprintf(text, 1024,
               L"%ls %hs\n\n"
               L"Warcraft II from your own discs.\n\n"
               L"Copyright © 2026 Mikhail Matveev, rh1.tech\n"
               L"Free software under the GNU General Public License 3.0.\n"
               REPO L"\n\n"
               L"Warcraft II © 1995–1997 Blizzard Entertainment. Warcraft is a trademark or registered "
               L"trademark of Blizzard Entertainment, Inc. This is an unofficial fan project, not affiliated with "
               L"or endorsed by Blizzard. No game data is included.\n\n"
               L"SDL 2 (zlib licence). The icon's letter: the New Rocker font (SIL Open Font Licence 1.1).\n\n"
               L"Open the project's page?",
               title, W2_VERSION);
    text[1023] = 0;
    if (MessageBoxW(hwnd, text, L"About FRANK War2", MB_YESNO | MB_ICONINFORMATION | MB_DEFBUTTON2) == IDYES)
        ShellExecuteW(hwnd, L"open", REPO, NULL, NULL, SW_SHOWNORMAL);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_SYSCOMMAND && (wp & 0xFFF0) == IDM_ABOUT) {
        about(hwnd);
        return 0;
    }
    return CallWindowProcW(sdl_proc, hwnd, msg, wp, lp);
}

void desk_platform_menu(void) {
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(desk_window(), &info)) return;
    HWND hwnd = info.info.win.window;
    HMENU sys = GetSystemMenu(hwnd, FALSE);
    if (!sys) return;
    AppendMenuW(sys, MF_SEPARATOR, 0, NULL);
    AppendMenuW(sys, MF_STRING, IDM_ABOUT, L"About FRANK War2…");
    sdl_proc = (WNDPROC)SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)proc);
}
