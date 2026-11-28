# FRANK War2

**Warcraft II on the RP2350**, for the FRANK boards (RP2350B, 8 MB PSRAM).
It has HDMI picture and sound (or the I2S DAC), USB keyboard and mouse, and
reads the game's own files from the microSD card. The project ID is
`frank-war2`.

One engine, two editions:

- **PSX edition** (`frank-war2`): *Warcraft II: The Dark Saga* as the 1997
  PlayStation game plays and looks, from your PSX disc's files.
- **PC edition** (`frank-war2-pc`): the same simulation and AI with the DOS
  game's look at 640x480: its art, fonts, sounds, briefings with speech,
  menus and mouse interface, from your Warcraft II PC CD (Tides of Darkness
  and Beyond the Dark Portal). The unit and map data still come from the PSX
  disc's MAINDAT.WAR.

> **Disclaimer.** This is an unofficial fan project. It is not affiliated
> with, endorsed by or connected to Blizzard Entertainment or Activision
> Blizzard in any way. Warcraft is a trademark or registered trademark of
> Blizzard Entertainment, Inc. No game data is included: you need your own
> copy of the game.

The code is written from scratch: it contains no code of the original game,
and it uses only the data files from your own discs. The game engine
(`engine/`) has the simulation and the PSX interface (status bar, command
pop-up, dialogs, front end, briefings, statistics, finales, credits, saved
games, films and the attract demo), all drawn from the disc's art at the
PSX's 320x240, shown line-doubled at 640x480@60.

## How it works

| Layer | What it is |
|---|---|
| `engine/sim`, `engine/data` | The simulation and its data tables, and the reader for the disc's archives. |
| `engine/ui` | The PSX interface and the game flow; `engine/host` reads the disc's archives; `engine/front` is the Mac/PC front end (SDL2). |
| `engine/pc`, `engine/common` | The PC edition's interface (the DOS CD's archives, 640x480 8-bit drawing, map view, panels, menus, briefings), and the logic both interfaces share (command cards, sounds, music, saves). |
| `src/engine_rp2350/` | The board: HDMI scan-out of the 320x240 frame, the audio mix (HDMI or I2S), music streamed from the card, USB keyboard and mouse, files on FatFs, the heap in PSRAM (`memmap_engine.ld`). |
| `src/rp2350/`, `drivers/` | Board bring-up, the USB CDC console and file transfer, and the drivers shared with the other FRANK ports. |
| `tools/` | Disc extraction, music ripping, the bench scripts (flashing, console, HDMI capture). |

## Preparing the SD card

You need your own disc of *Warcraft II: The Dark Saga* for the PlayStation
(USA, SLUS-00480) as an image (`.bin` + `.cue`), and, for the music for now,
the Tides of Darkness PC CD image (only if REDDAT.WAR is not on the card).

```
python3 tools/disc_extract.py ".../WarCraft II - The Dark Saga (USA).cue"   # -> build/disc
python3 tools/rip_music.py ".../WC2TOD.cue" build/music                       # -> build/music/ast1..16.wav
```

The engine reads the disc's files as they are (`build/disc` on the Mac); the card holds
them unchanged:

```
/war2/disc/MAINDAT.WAR STRAMER.WAR SNDAMER.WAR MUDDAT.CUD REDDAT.WAR ...
/war2/music/ast1.wav ... ast16.wav   only without REDDAT.WAR
/war2/save/                memory card saves (made by the game)
```

For the PC edition, also copy the PC CD's files (`tools/dos_extract.py`
takes the CD image and writes `build/dos`):

```
/war2/disc/MAINDAT.WAR                                   from the PSX disc
/war2/dos/MAINDAT.WAR REZDAT.WAR STRDAT.WAR SFXDAT.SUD SNDDAT.WAR
/war2/music/ast1.wav ... ast16.wav                       the CD's music tracks
/war2/save/pc/             saved games (made by the game)
/war2/frank.cfg            the F12 settings (made by the game)
```

Copy the files with a card reader, or over USB to a board running the
development build (`tools/console.py put`).

## Building and flashing

You need the Pico SDK 2.2, the Arm GNU toolchain 14, CMake, Ninja, Python 3
(numpy, Pillow, pyserial) and ffmpeg.

    ./build.sh          # development: USB CDC console -> build/m2/frank-war2.uf2
    ./build.sh hid      # release: USB keyboard/mouse host -> build/m2-hid/
                        # (each build dir has both editions: frank-war2.uf2, frank-war2-pc.uf2)
    ./release.sh 1.00   # -> release/m2_frank-war2_1_00.uf2
    ./flash.sh          # "~BOOT~" over the board's USB CDC console, then picotool load -v -x
    tools/reflash.sh    # the same, and over SWD into BOOTSEL if the firmware does not answer

## Controls

The PSX pad's functions on the keyboard and mouse:

| PSX pad | Keyboard and mouse |
|---|---|
| D-pad: pointer | mouse; at the screen edge the view scrolls |
| L2 + R2 + d-pad: scroll | arrows |
| Cross: select, drag, accept | left button |
| Circle: cancel, deselect | right button, Esc |
| Square: command pop-up | Space, middle button |
| Triangle: info box | I |
| Start: pause menu (save, load, options) | F10, Enter |
| L1 / R1 held | Shift / Ctrl |
| Store / jump to view 0-2 | Ctrl + F1-F3 / F1-F3 |
| Centre on the selection | Home |
| Minimap | Tab |

## Development

- Console: the board's USB CDC port in a `./build.sh` build. Never the debug
  probe's port. `tools/console.py cap|cmd|put|get|reset|bootsel`.
- Console commands (`~C ...~`): `get`, `put`, `ls`, `mkdir`, `rm` for files
  on the card; `in AT:VERB A,B;...` scripted input (`key`, `left`, `right`, `east`, `west`,
  `move`, `up`, `down`, AT in frames from now); `perf` prints the frame times;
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
version. See [LICENSE](LICENSE). The drivers in `drivers/` keep their own
licenses, given in their files.

## Credits

- **Warcraft II** (c) 1995-1997 Blizzard Entertainment. No game data is
  included: bring your own.
- The HDMI layer from **frank-castle**; drivers and tools from the other
  FRANK ports (frank-diablo, frank-war1).
- The PC edition's welcome-screen title is drawn from the **Cinzel** font by
  Natanael Gama (SIL Open Font License 1.1), by `tools/mktitle.py`.
- **FatFs** by ChaN, **TinyUSB**, and the **Raspberry Pi Pico SDK**.
