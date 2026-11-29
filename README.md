# FRANK War2

**A complete reimplementation of Warcraft II, written from scratch, with the
original game's AI.** The whole game, rebuilt in plain C: the simulation and
the AI, the campaigns, and both of the game's faces, the 1997 PlayStation
*Dark Saga* and the DOS original. It contains not a line of the original
game's code; it reads the data files of your own discs as they are and plays
the game from them.

One engine, two editions:

- **PSX edition**: *Warcraft II: The Dark Saga* as the PlayStation game plays
  and looks: its status bar and command pop-up, dialogs, front end,
  briefings, statistics, finales and credits, its films and music, the
  attract demo and the memory-card saves, all from your PSX disc's files.
- **PC edition**: the same simulation and AI with the DOS game's look at
  640x480: its art, fonts, sounds, briefings with speech, menus and mouse
  interface, from your Warcraft II PC CD (Tides of Darkness and Beyond the
  Dark Portal). The unit and map data still come from the PSX disc's
  `MAINDAT.WAR`.

The engine has no platform in it, so the same game runs on a microcontroller
and on a computer:

| Platform | Download ([Releases](https://github.com/rh1tech/frank-war2/releases)) | |
|---|---|---|
| **RP2350 boards** with 8 MB of PSRAM and HDMI: the FRANK boards (FRANK M2 and its pinout: FRANK, PGA, MegaFRANK, miniFRANK; FRANK Next, Z0, Nano), Olimex PICO-PC and RP2350pc, UKTailwind Pico Computer 3, Adafruit Fruit Jam | `frank-war2_<board>_psx_<version>.uf2`, `frank-war2_<board>_pc_<version>.uf2` | HDMI picture and sound (or the board's analog output), USB or PS/2 keyboard and mouse, the game's files on the microSD card |
| **macOS** 11 or later, Apple silicon and Intel | `frank-war2_mac_<version>.dmg`: FRANK War2 PSX and FRANK War2 PC, signed and notarized | your disc images dragged onto the window |
| **Windows** 10 and 11, x64 | `frank-war2_windows_<version>_setup.exe` (installer) or `.zip` | your disc images dragged onto the window |

**To play: [INSTALL.md](INSTALL.md)**: which file to take, which files from
your discs the game needs and how to get them, and the controls
([the boards](INSTALL.md#2-pick-the-firmware-file), [Mac](INSTALL.md#7-on-a-mac),
[Windows](INSTALL.md#8-on-windows)).

| PSX edition | |
|---|---|
| ![The PSX main menu](screenshots/psx_menu.png) | ![A PSX briefing](screenshots/psx_briefing.png) |
| ![The first Human mission](screenshots/psx_mission.png) | ![A human town in a custom game](screenshots/psx_battle.png) |

| PC edition | |
|---|---|
| ![The PC title screen](screenshots/pc_title.png) | ![A PC briefing](screenshots/pc_briefing.png) |
| ![A human town in a custom game](screenshots/pc_humans.png) | ![An orc horde in a custom game](screenshots/pc_orcs.png) |

The frames are the engine's own (drawn by its developer front ends,
`tools/front.sh` and `tools/pcfront.sh`): the same on a board's HDMI and in
the desktop programs' window. The PSX edition's 320x240 frame is shown
doubled.

> **Disclaimer.** This is an unofficial fan project. It is not affiliated
> with, endorsed by or connected to Blizzard Entertainment or Activision
> Blizzard in any way. Warcraft is a trademark or registered trademark of
> Blizzard Entertainment, Inc. No game data is included: you need your own
> copy of the game.

The game engine (`engine/`) is plain C with no platform in it: the
simulation and AI, the PSX interface and the PC interface, all drawn from the
discs' own art. A board or a desktop program around it gives it a frame to
show, its sound, input and files: the boards and the desktop programs run the
same game code.

## How it works

| Layer | What it is |
|---|---|
| `engine/sim`, `engine/data` | The simulation and its data tables, and the reader for the disc's archives. |
| `engine/ui` | The PSX interface and the game flow; `engine/host` reads the disc's archives; `engine/front` is the developer's front end (SDL2: headless pictures, tests). |
| `engine/pc`, `engine/common` | The PC edition's interface (the DOS CD's archives, 640x480 8-bit drawing, map view, panels, menus, briefings), and the logic both interfaces share (command cards, sounds, music, saves). |
| `src/engine_rp2350/` | The board: HDMI scan-out of the 320x240 frame (the PC edition: 640x480 through its palette, the cursor laid over), the audio mix (HDMI, or frank-sdk's analog output), music streamed from the card, keyboard and mouse, files on FatFs, the engine's state in PSRAM (frank-sdk's linker script, patched in `CMakeLists.txt`). |
| `src/rp2350/`, `src/common/` | The firmware's own screens (welcome, errors), the file transfer over the USB CDC console, fonts. |
| `frank-sdk/` | The submodule: clocks, PSRAM, heap, console, reboot and hang recovery, HDMI (`psx_video`), audio, microSD, USB/PS/2 input, the board files. |
| `desktop/` | The Mac and Windows programs (SDL2): the window, the 60 Hz clock, the import of the disc images (`import.c`, the tools' work in C), the Mac menu bar and About box, the packaging (`build_mac.sh`; `build_win.sh`: cross-built with MinGW-w64, an NSIS installer and a zip). |
| `tools/` | Disc extraction, music ripping, the bench scripts (flashing, console, HDMI capture). |

## Building

### The firmware

You need the Pico SDK 2.2, the Arm GNU toolchain 14, CMake, Ninja, Python 3
(numpy, Pillow, pyserial) and ffmpeg.

    git clone --recursive https://github.com/rh1tech/frank-war2   # with frank-sdk
                                          # (an existing clone: git submodule update --init)
    ./build.sh [BOARD]                    # development: USB CDC console -> build-m2/m2_frank-war2.uf2
    ./build.sh BOARD release              # release: the keyboard/mouse on the native USB (or PIO-USB)
                                          # (each build dir has both editions: <board>_frank-war2.uf2,
                                          #  <board>_frank-war2-pc.uf2)
    ./release.sh 1.00                     # every board, both editions ->
                                          # release/frank-war2_<board>_psx_1_00.uf2, ..._pc_1_00.uf2
    ./flash.sh [frank-war2|frank-war2-pc] [build-m2]   # "~BOOT~" over the USB CDC console, then picotool load -v -x
    tools/reflash.sh                      # the same, and over SWD into BOOTSEL if the firmware does not answer

The clocks are the board file's (frank-sdk `boards/<board>.yaml`; M2: CPU
504 MHz, PSRAM 168 MHz, flash 126 MHz); `./build.sh M2 -DFRANK_CPU_MHZ=378`
overrides. `FRANK_SDK=../frank-sdk ./build.sh` builds against another frank-sdk
checkout.

Supported boards and what each has: [INSTALL.md](INSTALL.md#2-pick-the-firmware-file).
Boards with PIO HDMI only (M1, the Waveshare RP2350-PiZero) are not targets:
both editions send 16-bit lines, and PIO HDMI takes 8-bit palette pixels
(at 640x480, 16 colours).

### The desktop programs

CMake and Ninja; SDL2 is fetched and built with them.

    cmake -S desktop -B build-desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build-desktop           # the Mac apps (or the programs of the system it runs on)
    desktop/build_mac.sh                  # universal, signed, the DMG (NOTARY_PROFILE: notarized)
    desktop/build_win.sh                  # Windows from the Mac: MinGW-w64 and NSIS (brew install mingw-w64 nsis)

## Development

- Console: the board's USB CDC port in a `./build.sh` build. Never the debug
  probe's port. `tools/console.py cap|cmd|put|get|reset|bootsel`. frank-sdk's
  own commands are there too: `~C help~` lists them all (`clocks`, `mem`,
  `bootinfo`, `sd`, `video` for the HDMI counters...). File transfers (`get`, `put`) need the USB
  console without a USB host beside it: M2, NA, NB, PC, OL.
- Console commands (`~C ...~`): `get`, `put`, `ls`, `mkdir`, `rm` for files
  on the card (`tools/console.py put` copies the game files onto a board's
  card without a card reader); `in AT:VERB A,B;...` scripted input (`key`, `left`, `right`, `east`, `west`,
  `move`, `up`, `down`, AT in frames from now); `perf` prints the frame times;
  in the PC edition `maxblock` the largest PSRAM block left;
  `release` closes the data files and stops the game, so they can be replaced
  with `put` (then `reset`).
- The Mac front end: `tools/front.sh` (a window), or headless pictures with
  `W2_FRONT_FLOW` / `W2_FRONT_INPUT` / `W2_FRONT_OUT`.
- HDMI capture: `tools/grab.sh` for frames and `tools/cap_audio.sh` for sound.

## License

Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>, https://rh1.tech

https://github.com/rh1tech/frank-war2

This program is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free Software
Foundation, either version 3 of the License, or (at your option) any later
version. See [LICENSE](LICENSE). frank-sdk (`frank-sdk/`) is MIT, its
third-party code under its own licences (listed there).

## Credits

- **Warcraft II** (c) 1995-1997 Blizzard Entertainment. No game data is
  included: bring your own.
- The platform and drivers from **frank-sdk** (its HDMI layer from
  frank-castle); tools from the other FRANK ports (frank-diablo, frank-war1).
- The PC edition's welcome-screen title is drawn from the **Cinzel** font by
  Natanael Gama (SIL Open Font License 1.1), by `tools/mktitle.py`.
- The desktop programs' icon is a letter of the **New Rocker** font by
  Impallari Type (SIL Open Font License 1.1), by `desktop/mac/mkicon.py`.
- **SDL 2** (the desktop programs), **FatFs** by ChaN, **TinyUSB**, and the
  **Raspberry Pi Pico SDK**.
