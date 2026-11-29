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
# The Mac release: both apps, universal (Apple silicon and Intel), signed
# with a Developer ID, in a DMG that is notarized and stapled.
#
# Usage: desktop/build_mac.sh
#   SIGN_ID          the signing identity (default: the keychain's first
#                    "Developer ID Application"); "-" signs ad hoc
#   NOTARY_PROFILE   a notarytool keychain profile (xcrun notarytool
#                    store-credentials NAME ...); without it the DMG is
#                    signed but not notarized
# Output: release/frank-war2_mac_A_BB.dmg
set -euo pipefail
cd "$(dirname "$0")/.."

read -r MAJOR MINOR < version.txt
VER=$(printf "%d_%02d" "$MAJOR" "$MINOR")
DOTVER=$(printf "%d.%02d" "$MAJOR" "$MINOR")
B=build-desktop-release

cmake -S desktop -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" > "$B.cmake.log" 2>&1 \
    || { tail -20 "$B.cmake.log"; exit 1; }
ninja -C "$B" > "$B.build.log" 2>&1 || { grep -E "error|FAILED" "$B.build.log" | head -20; exit 1; }

if [ -z "${SIGN_ID:-}" ]; then
    SIGN_ID=$(security find-identity -v -p codesigning | sed -n 's/.*"\(Developer ID Application: .*\)"/\1/p' | head -1)
fi
[ -n "$SIGN_ID" ] || { echo "no Developer ID Application identity: set SIGN_ID (\"-\" for ad hoc)" >&2; exit 1; }
echo "signing with: $SIGN_ID"

STAGE=$B/dmg
rm -rf "$STAGE" && mkdir -p "$STAGE"
for app in "FRANK War2 PSX" "FRANK War2 PC"; do
    ditto "$B/$app.app" "$STAGE/$app.app"
    codesign --force --timestamp --options runtime --sign "$SIGN_ID" "$STAGE/$app.app"
    codesign --verify --strict --verbose=1 "$STAGE/$app.app"
    lipo -archs "$STAGE/$app.app/Contents/MacOS/$app"
done
ln -s /Applications "$STAGE/Applications"
cat > "$STAGE/Read Me.txt" <<EOF
FRANK War2 $DOTVER for macOS (Apple silicon and Intel, macOS 11 or later)

Warcraft II in two editions:
  FRANK War2 PSX   the 1997 PlayStation game: needs your PlayStation disc,
                   WarCraft II: The Dark Saga (USA, SLUS-00480)
  FRANK War2 PC    the DOS game's look: needs the same PlayStation disc and
                   your Warcraft II PC CD (Beyond the Dark Portal, or Tides of
                   Darkness; the music comes from the Tides of Darkness CD)

Drag the apps to Applications. At the first start, drag your disc images
(.cue with its .bin or .img) onto the window: the game's files are copied to
~/Library/Application Support/rh1tech/FRANK War2 (once for both apps).

Fullscreen: Cmd+F or Cmd+Enter. The F keys (F10 the menu, F12 the settings)
are Fn+F10, Fn+F12 on a Mac keyboard.

No game data is included. Unofficial fan project, not affiliated with
Blizzard Entertainment. https://github.com/rh1tech/frank-war2
EOF

mkdir -p release
DMG=release/frank-war2_mac_$VER.dmg
rm -f "$DMG"
hdiutil create -quiet -volname "FRANK War2 $DOTVER" -srcfolder "$STAGE" -fs HFS+ -format UDZO -ov "$DMG"
codesign --force --timestamp --sign "$SIGN_ID" "$DMG"

if [ -n "${NOTARY_PROFILE:-}" ]; then
    xcrun notarytool submit "$DMG" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$DMG"
    spctl -a -t open --context context:primary-signature -v "$DMG"
else
    echo "not notarized: set NOTARY_PROFILE (xcrun notarytool store-credentials NAME --apple-id ... --team-id ...)"
fi
ls -la "$DMG"
