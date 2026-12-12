# Holdfast

A match-3 tower defense game for the Game Boy Advance: **cats vs mice**.

By day you push tiles around to build cats. At night mice swim up from the sea, and your cats have to hold the cattery wall. How many days can you last?

<p>
  <img src="docs/title.png" width="32%" alt="Title screen">
  <img src="docs/day.png" width="32%" alt="Building cats by day">
  <img src="docs/night.png" width="32%" alt="Mice attacking at night">
</p>

It runs on real hardware, on handhelds such as Anbernic devices, and in any GBA emulator (for example mGBA).

## How to play

- **Day:** you get 7 to 10 moves. Push a tile one step to swap it with its neighbour. Three of a kind merge into one tile, one level up:
  - 3 Yarn make a **Tower Cat**, which hits mice on its cell and the 8 around it.
  - 3 Catnip make a **Gun Cat**, which fires along its row.
  - 3 Feathers make an **Archer Cat**, which shoots down its lane and out over the sea.
  - 3 Ice Cubes make an **Ice Cat**, which slows mice. Push one into the sea to make an Iceberg.
  - 3 Coins make a **Chest**, which opens for extra moves.
  - Three cats of the same level make one of the next level, up to IV.
- **Night:** Mice, Shrews and Rats come up the 7 lanes. Each one that reaches the wall costs hearts.
- **Every 7th night** the Rat King comes. Beat it to pick a reward. Some weeks also bring an event, such as Fog, Full Moon, Bounty Week, Earthquake or Festival.

| Button | Action |
| --- | --- |
| A | Pick up / put down a tile. At night, change the speed. |
| D-pad | Move |
| B (hold) | See a cat's range and what it can merge with |
| L | Undo |
| R twice | Start the night |
| START | Menu |

The game saves to the cartridge's SRAM. There's a full *How to Play* guide on the title screen.

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with devkitARM installed in `/opt/devkitpro`. Then run:

```sh
make            # builds holdfast.gba
```

To set a different install location, run `make DEVKITPRO=/path/to/devkitpro`.

### Tests and tools (run on your computer, with a C compiler)

```sh
make test       # rules tests
make balance    # how far simple bot players get
make stress     # build/stress/holdfast_stress.gba: a worst-case night for measuring speed (see tools/stress_report.py)
```

`tests/host_run.c` runs the game code on a computer and saves screenshots. `tools/fuzz.py` presses random buttons through it to look for crashes.

### Art, palettes and font

All graphics are drawn in code and stored, already converted to the GBA's palettes, in `source/assets.c` and `source/assets.h`.

## Project layout

| Path | What it holds |
| --- | --- |
| `source/game.c`, `game.h` | Game rules: board, merges, waves, mice, cats, rewards, events. No hardware code, so it is easy to test. |
| `source/main.c` | Screen, input, sprites, animations, menus, saving |
| `source/sfx.c`, `music.c` | Sound effects (DMG channels) and music (a tiny 3-voice synth on Direct Sound) |
| `source/gba.h` | Minimal hardware register definitions (no library needed) |
| `source/assets.c`, `assets.h` | The art, palettes and font (see above) |
| `tests/` | Rules tests, balance bots, desktop screenshot runner, music-to-WAV renderer |
| `tools/` | Stress report, fuzzer, screenshot montage |

## Credits and legal

Holdfast is an independent fan-made homebrew game. All of its code, pixel art, text font, sound effects and music were made for this project. The rules are inspired by match-3 tower defense games such as *Draggy Towers*, but Holdfast uses none of their assets, names or code, and is not affiliated with or endorsed by their makers.

Game Boy Advance is a trademark of Nintendo. This project is not affiliated with or endorsed by Nintendo. The repository contains no Nintendo code or data. `gbafix` adds the standard cartridge header to the ROM at build time.

A built ROM also contains devkitARM's startup code and parts of the newlib C library, each under its own license.

© 2026 alexletho. All rights reserved.
