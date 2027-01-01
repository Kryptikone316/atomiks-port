# Atomiks for the Datafrog SF3500

An unofficial, fan-made port of [Atomiks](https://atomiks.sourceforge.net/)
1.0.4.1, Mateusz Viste's remake of the puzzle game Atomix, to TreeFrogUI
handhelds. It is meant to play as the original does. It is not affiliated with
or endorsed by the authors of either game.

**This repository holds code only.** Atomix's graphics and level design belong
to Softtouch & RoSt and are not covered by Atomiks' licence (see `readme.txt`).
The port reads them, with the sounds and music, from the player's own copy of
the official source release, `atomiks-1.0.4.1.tar.gz`, placed as downloaded in a
`gamedata` folder next to the program.

The first commit is the upstream 1.0.4.1 code without its data files; the
commits after it are the port.

## Differences from the original

- The game data is loaded at start-up instead of being compiled in
  (`gamedata.c`).
- Sound is mixed by the port (`drv_snd.c`) instead of SDL_mixer, whose output
  drifts on this device. The MOD tunes are played by libxmp-lite, in mono as
  before. Loud peaks are rounded off where the original clips them.
- Progress is saved after each completed level, as well as on exit.
- The title picture and the logo on the menu frame are the port's own drawings
  (`art/`, made by `tools/make_art.py`): an original cartoon chemist and an
  ATOMIKS wordmark. The originals are not shown. The credit screens are
  unchanged.
- Controls are the handheld's buttons. The on-screen text is unchanged: "cursors"
  is the D-pad and "ENTER" is A.
- A launcher comes first (`menu.c`): highest level solved, Play, sound and
  music (on/off and volume), button style, reset progress and quit. Reset locks
  the levels again and keeps the high scores. The title and instructions follow
  the first Play, and B in level select returns to the launcher.
- Start pauses a level: sound, music, restart level, or the main menu (level
  select). The board is hidden and the clock stands still. The original has no
  music during levels; here the tune plays while the pause menu's music row is
  selected, so its volume can be set by ear.
- As with the original's keyboard, a button pressed while something is moving
  is acted on afterwards, and a direction held down repeats. The launcher's
  "no repeat" button style keeps the first and drops the second.
- Select+Start leaves the game from any screen.

## Controls

| Button | Original key | Action |
|--|--|--|
| D-pad | Arrows | Move the cursor, or push the held atom; choose a level |
| A | Enter | Grab / release an atom; confirm |
| B | Esc | Back to level select; from there, to the launcher |
| L1 / R1 | Home / End | First / furthest level in level select |
| Start | (none) | Pause menu, during a level |
| Select + Start | (none) | Leave at once |

## Building

You need a MIPS32 little-endian cross toolchain whose sysroot holds SDL2.

```sh
make -f Makefile.mips CROSS=/path/to/bin/mips-mti-linux-gnu-
```

To run it, put `atomiks.mipsel` in a folder with `gamedata/` beside it and start
it from that folder. It needs `SDL_VIDEODRIVER=dummy` and
`SDL_AUDIODRIVER=dummy`.

## Licences and credits

- Atomiks: Copyright (C) 2013-2015 Mateusz Viste, GPL version 3 or later
  (`license.txt`). The port's own changes are under the same licence.
- `art/`, `art_data.h`: drawn for this port, under the same licence as the port.
- `hw/`: display, audio and button glue derived from TreeFrogUI's pico286 SF3000
  patch and picoarch's SF3000 code.
- `third_party/libxmp-lite`: libxmp-lite 4.6.0, MIT (`licenses/libxmp-lite.txt`).
- `tinfl.c`: public domain, by Rich Geldreich (part of the upstream source).

Provided as is, without warranty of any kind.
