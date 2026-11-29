#!/bin/bash
# FRANK War2 — Warcraft II, reimplemented: RP2350 boards, macOS, Windows
# https://github.com/rh1tech/frank-war2
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech
#
# This program is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the Free
# Software Foundation, either version 3 of the License, or (at your option)
# any later version. It is distributed WITHOUT ANY WARRANTY; see the LICENSE
# file for details.
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Windows release (x64, Windows 10 and 11), built on macOS or Linux with
# MinGW-w64 (brew install mingw-w64): both programs, static (no DLLs beside
# them): an installer (NSIS: brew install nsis) and a zip to run from any folder.
#
# Usage: desktop/build_win.sh
# Output: release/frank-war2_windows_A_BB_setup.exe, release/frank-war2_windows_A_BB.zip
set -euo pipefail
cd "$(dirname "$0")/.."

read -r MAJOR MINOR < version.txt
VER=$(printf "%d_%02d" "$MAJOR" "$MINOR")
DOTVER=$(printf "%d.%02d" "$MAJOR" "$MINOR")
B=build-windows-release

cmake -S desktop -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$PWD/desktop/cmake/mingw-w64.cmake" > "$B.cmake.log" 2>&1 || { tail -20 "$B.cmake.log"; exit 1; }
ninja -C "$B" > "$B.build.log" 2>&1 || { grep -E "error|FAILED" "$B.build.log" | head -20; exit 1; }
grep -E "warning:" "$B.build.log" | grep -v "_deps/" || true

STAGE=$B/zip/FRANK\ War2
rm -rf "$B/zip" && mkdir -p "$STAGE"
for exe in "FRANK War2 PSX" "FRANK War2 PC"; do
    x86_64-w64-mingw32-strip -o "$STAGE/$exe.exe" "$B/$exe.exe"
done
sed 's/$/\r/' > "$STAGE/Read Me.txt" <<TXT
FRANK War2 $DOTVER for Windows (x64, Windows 10 and 11)

Warcraft II in two editions:
  FRANK War2 PSX.exe   the 1997 PlayStation game: needs your PlayStation disc,
                       WarCraft II: The Dark Saga (USA, SLUS-00480)
  FRANK War2 PC.exe    the DOS game's look: needs the same PlayStation disc and
                       your Warcraft II PC CD (Beyond the Dark Portal, or Tides
                       of Darkness; the music comes from the Tides of Darkness CD)

Install with the setup program, or unzip this folder anywhere: the programs
run from wherever they are. At the first start, drag your disc images (.cue
with its .bin or .img) onto the window: the game's files are copied to
%APPDATA%\rh1tech\FRANK War2 (once for both programs).

Fullscreen: Alt+Enter or F11. F10: the menu; F12: the PC edition's settings.

The programs are not signed: Windows may say "Windows protected your PC"
the first time. Click "More info", then "Run anyway".

No game data is included. Unofficial fan project, not affiliated with
Blizzard Entertainment. https://github.com/rh1tech/frank-war2
TXT
mkdir -p release
ZIP=$PWD/release/frank-war2_windows_$VER.zip
rm -f "$ZIP"
(cd "$B/zip" && zip -qr -X "$ZIP" "FRANK War2")
SETUP=$PWD/release/frank-war2_windows_${VER}_setup.exe
makensis -V2 -DVERSION="$DOTVER" -DMAJOR="$MAJOR" -DMINOR="$MINOR" -DSRC="$PWD/$STAGE" -DROOT="$PWD" \
    -DOUT="$SETUP" desktop/win/installer.nsi
ls -la "$ZIP" "$SETUP"
