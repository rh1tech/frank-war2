# Installing and running FRANK War2

This guide covers everything a player needs: which file to take, which game
files it needs from your own discs and how to get them, and how to play.

- **On an RP2350 board** (FRANK, Olimex, UKTailwind, Adafruit Fruit Jam):
  sections 1 to 6 (the firmware, the microSD card).
- **On a Mac**: [section 7](#7-on-a-mac).
- **On Windows**: [section 8](#8-on-windows).

The controls (section 6) are the same everywhere.

No game data comes with FRANK War2. You need your own copy of the game:

| Edition | Files | You need |
|---|---|---|
| **PSX** | `frank-war2_<board>_psx_<version>.uf2`; FRANK War2 PSX on the Mac and Windows | *Warcraft II: The Dark Saga* for the PlayStation (USA, SLUS-00480) |
| **PC** | `frank-war2_<board>_pc_<version>.uf2`; FRANK War2 PC on the Mac and Windows | the same PSX disc **and** the *Warcraft II* PC CD (Tides of Darkness, or Beyond the Dark Portal) |

The PC edition plays the same simulation as the PSX edition, so it still
reads the unit and map data from the PSX disc's `MAINDAT.WAR`; everything you
see and hear comes from the PC CD.

## 1. What you need

- A supported board (below) with **8 MB of PSRAM** and an HDMI output.
- A **microSD card**, FAT32 or exFAT. 1 GB holds both editions with
  everything (the whole PSX disc is 564 MB, the PC CD's files 65 MB, the CD
  music 52 MB); without the films and music 128 MB is enough.
- An **HDMI or DVI display**. The picture is 640x480 at 60 Hz, plain DVI,
  which every monitor shows, with the sound on the board's DAC or codec (a
  board without one: on HDMI). The PC edition's F12 puts the sound on HDMI
  (the HDMI link with it); both editions follow that setting
  (`/war2/frank.cfg`, `output=hdmi`). Del held at power-on brings plain DVI
  back for that boot, for a monitor that shows nothing, and the PC edition
  saves the sound back on the DAC.
- A **USB keyboard and mouse** (through a USB hub on boards with one USB
  port), or a PS/2 keyboard and mouse on boards with PS/2 ports. Both
  editions need the mouse: it is the pointer.
- Your game discs as images (`.bin`/`.img` + `.cue`), and on a computer:
  Python 3 and, for the CD music, ffmpeg.

## 2. Pick the firmware file

Each release has two files per board, one per edition. Take the one with your
board's ID:

| Board | ID | Keyboard and mouse | Sound |
|---|---|---|---|
| FRANK M2, and the boards with its pinout: FRANK, FRANK PGA, MegaFRANK, miniFRANK, Murmulator 2 | `m2` | USB, PS/2 | I2S DAC or PWM; HDMI |
| FRANK Next rev A (1.xx) | `na` | USB (hub) | TLV320 codec; HDMI |
| FRANK Next rev B (2.xx) | `nb` | USB (hub) | TLV320 codec; HDMI |
| FRANK Z0 | `fz` | USB on the J7 socket (PIO-USB) | TLV320 codec or a PCM5122 HAT; HDMI |
| FRANK Nano | `fn` | USB on the PIO-USB socket | HDMI |
| Olimex PICO-PC with a Pico 2 | `pc` | USB, PS/2 | PWM; HDMI |
| UKTailwind Pico Computer 3 | `tw` | USB (hub), PS/2 on the I/O header | PCM5102A DAC; HDMI |
| Olimex RP2350pc | `ol` | USB (hub) | ES8311 codec; HDMI |
| Adafruit Fruit Jam | `af` | USB on the USB-A host socket (PIO-USB) | TLV320 codec; HDMI |

Boards with HDMI through PIO only (Murmulator 1.x, Waveshare RP2350-PiZero)
cannot run FRANK War2: the game sends 16-bit colour lines, which PIO HDMI does
not have.

## 3. Flash the firmware

1. Hold the board's **BOOTSEL** button and connect its native USB port to the
   computer (or press RESET while holding BOOTSEL). A drive named `RP2350`
   appears.
2. Copy the `.uf2` file onto that drive. The board restarts into FRANK War2
   when the copy ends.

With `picotool` instead: `picotool load -v -x frank-war2_m2_psx_1_00.uf2`
(the board in BOOTSEL).

To switch editions, flash the other file the same way. Both editions use the
same card; their saved games are kept apart.

## 4. Prepare the microSD card

All game files go under `/war2` on the card. The names are as they are on
the discs (upper case for the game's archives).

### PSX edition

```
/war2/disc/MAINDAT.WAR     required: units, maps, art, sounds
/war2/disc/STRAMER.WAR     required: the interface's English texts
/war2/disc/SNDAMER.WAR     optional: the spoken briefings
/war2/disc/MUDDAT.CUD      optional: the films (intro, cut scenes, endings)
/war2/disc/REDDAT.WAR      optional: the music
/war2/music/ast1.wav ...   optional: the PC CD's music, used only without REDDAT.WAR
/war2/save/                made by the game: the memory cards
```

The PSX disc also has the texts and speech of other languages
(`STRGERM.WAR`, `SNDFREN.WAR`, ...: GERM, FREN, SPAN, ITAL). Copy the ones of
the language you pick on the first screen; without them the game uses the
English ones.

### PC edition

```
/war2/disc/MAINDAT.WAR     required: from the PSX disc (the simulation's data)
/war2/dos/MAINDAT.WAR      required: from the PC CD (art, maps, fonts)
/war2/dos/REZDAT.WAR       required: from the PC CD (the menus and panels)
/war2/dos/STRDAT.WAR       required: from the PC CD (texts)
/war2/dos/SFXDAT.SUD       optional: sound effects and unit voices
/war2/dos/SNDDAT.WAR       optional: the spoken briefings
/war2/music/ast1.wav ... ast16.wav   optional: the music, from the PC CD's audio tracks
/war2/save/pc/             made by the game: saved games
/war2/frank.cfg            made by the game: the F12 settings
```

Note that there are two different `MAINDAT.WAR` files: the PSX disc's in
`/war2/disc`, the PC CD's in `/war2/dos`.

### Getting the files off your discs

The `tools/` scripts of this repository read disc images (`.bin`/`.img` with
their `.cue`) and write the files with the right names:

```
# the PSX disc: every file of the disc into a folder (MAINDAT.WAR, STRAMER.WAR, ...)
python3 tools/disc_extract.py "WarCraft II - The Dark Saga (USA).cue" --out psx

# the PC CD: MAINDAT.WAR, REZDAT.WAR, STRDAT.WAR, SFXDAT.SUD, SNDDAT.WAR
python3 tools/dos_extract.py "WC2.cue" --out dos

# the PC CD's music (CD audio tracks 2-17) as ast1.wav ... ast16.wav (needs ffmpeg)
python3 tools/rip_music.py "WC2.cue" music
```

Then copy them onto the card, for example from the card's root (`/Volumes/CARD`):

```
mkdir -p /Volumes/CARD/war2
cp -R psx   /Volumes/CARD/war2/disc
cp -R dos   /Volumes/CARD/war2/dos      # the PC edition only
cp -R music /Volumes/CARD/war2/music    # the CD music
```

The files are read as they are: nothing is converted, unpacked or renamed.

## 5. Start

Insert the card and power the board. A welcome screen shows the boot log
while the game's files are opened, then the game starts: the PSX edition
with its language screen and the Blizzard intro, the PC edition with the
title screen and main menu.

What the firmware's own screens mean:

| Screen | What to do |
|---|---|
| **NO SD CARD** | Insert the card. It is tried again every second; no restart is needed. |
| **NO GAME DATA** | A required file is missing (section 4); the screen names them. Put the card in a computer, copy them, put it back. |
| **GAME DATA** | A file is there but cannot be read: copy it again from the disc image. Press a key to restart. |

## 6. Play

### PSX edition

The PlayStation pad's buttons are on the keyboard and mouse:

| PSX pad | Keyboard and mouse |
|---|---|
| D-pad: the pointer | the mouse; at the screen's edge the view scrolls |
| L2 + R2 + D-pad: scroll | the arrow keys |
| Cross: select, drag, accept | left button |
| Circle: cancel, deselect | right button, Esc |
| Square: the command pop-up | Space, middle button |
| Triangle: the info box | I |
| Start: the pause menu (save, load, options) | F10, Enter |
| L1 / R1 held | Shift / Ctrl |
| Store / jump to view 1-3 | Ctrl + F1-F3 / F1-F3 |
| Centre on the selection | Home |
| The minimap | Tab |

The game is saved on the memory cards of the pause menu: two cards, kept on
the SD card as `/war2/save/CARD1_*.W2S` and `CARD2_*.W2S`. The sound plays
over HDMI.

### PC edition

The DOS game's controls:

| Action | Keys and mouse |
|---|---|
| Select a unit / a group | left click / drag a box; Shift adds to the selection |
| Order (move, attack, gather) | right click |
| Commands | the buttons of the panel, or their hot keys (the highlighted letters) |
| Cancel a command | Esc, right click |
| Scroll | the arrow keys, or the pointer at the screen's edge; click or drag on the minimap |
| Groups | Ctrl + 0-9 stores the selection, 0-9 selects it again (twice: the view goes there) |
| The game menu (save, load, options, quit) | F10, or the Menu button |
| The board's settings | F12 |

F12 opens the settings on any screen: the sound output (HDMI, or the board's
analog output: its DAC, codec or PWM), the volume, sound effects and music on
or off, and the mouse speed. They are kept in `/war2/frank.cfg`. Saved games
go to `/war2/save/pc/`.

## 7. On a Mac

FRANK War2 also runs on macOS 11 or later (Apple silicon and Intel), the same
engine as on the board: `frank-war2_mac_<version>.dmg` holds two apps,
**FRANK War2 PSX** and **FRANK War2 PC**.

1. Open the DMG and drag both apps (or the one you want) to Applications.
2. Start one. The first time it shows what it needs: drag your disc images
   (the `.cue` file, with its `.bin` or `.img` beside it) onto the window.
   - the PSX disc image (both apps need it);
   - for the PC edition, the PC CD image: Beyond the Dark Portal (both
     campaigns) or Tides of Darkness; the music comes from the audio tracks
     of the Tides of Darkness CD, so drag that one too for music.

   The files are copied out of the images in a few seconds (no Python, no
   tools) into `~/Library/Application Support/rh1tech/FRANK War2`, once for
   both apps, with the same layout as the card's `/war2` folder. The images
   are not needed afterwards. Dragging another image there later adds it.
3. Press Enter to play.

**File > Import Disc Image...** (Cmd+O) picks an image instead of dragging it,
**File > Show Game Folder in Finder** opens the folder, and the app menu's
**About** shows the version, the copyright and the project's page.

On a Mac:

| | |
|---|---|
| Fullscreen | Cmd+F or Cmd+Enter (Alt+Enter, F11 too) |
| F1-F12 (F10 the menu, F12 the PC edition's settings) | Fn+F1 ... Fn+F12 on a Mac keyboard |
| Quit | Cmd+Q |

The window keeps the 4:3 picture whatever its size. The saved games are in
the same folder (`save/` and `save/pc/`); they are not the board's (a saved
game is the engine's memory, and the board's is 32-bit).

## 8. On Windows

The same two programs for Windows 10 and 11 (x64), **FRANK War2 PSX** and
**FRANK War2 PC**, in two forms:

- `frank-war2_windows_<version>_setup.exe`, the installer: it puts the
  programs in Program Files with Start menu shortcuts (and desktop ones if
  you like) and an entry in Apps & features to uninstall them. Uninstalling
  keeps your game files and saved games.
- `frank-war2_windows_<version>.zip`, the same programs to run from any
  folder: unzip it and start one.

The first start works as on the Mac: drag your disc images (the `.cue`, with
its `.bin` or `.img` beside it) onto the window, then press Enter. The files
go to `%APPDATA%\rh1tech\FRANK War2`, once for both programs, with the same
layout as the card's `/war2` folder; the saved games are there too.

The programs are not signed, so Windows may show "Windows protected your PC"
the first time: click **More info**, then **Run anyway**. The window menu
(its icon at the top left, or Alt+Space) has **About FRANK War2**.

| | |
|---|---|
| Fullscreen | Alt+Enter or F11 |
| Quit | Alt+F4 |

## 9. Building from source

You need the Pico SDK 2.2, the Arm GNU toolchain 14, CMake, Ninja and
Python 3.

```
git clone --recursive https://github.com/rh1tech/frank-war2
cd frank-war2
./build.sh M2 release      # build-m2-release/m2_frank-war2.uf2 (PSX), m2_frank-war2-pc.uf2 (PC)
./release.sh               # every board, both editions, into release/
```

`./build.sh BOARD` without `release` makes the development build: the USB
CDC console on the native port, used by the bench scripts (README.md).

The Mac apps (CMake, Xcode's command-line tools; SDL2 is fetched and built
with them):

```
cmake -S desktop -B build-desktop -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-desktop        # build-desktop/FRANK War2 PSX.app, FRANK War2 PC.app
desktop/build_mac.sh               # universal, signed, the DMG in release/ (NOTARY_PROFILE: notarized)
```

The Windows programs are built on the Mac (or Linux) with MinGW-w64
(`brew install mingw-w64`):

```
desktop/build_win.sh               # release/frank-war2_windows_<version>_setup.exe and .zip (NSIS: brew install nsis)
```
