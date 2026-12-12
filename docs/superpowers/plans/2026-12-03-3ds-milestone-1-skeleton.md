# Holdfast 3DS, Milestone 1 (Toolchain and Skeleton) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A `.3dsx` that plays a full Holdfast run on the 3DS with placeholder art. It runs the real rules, shows the field on the top screen and a working dashboard on the bottom screen, and supports buttons, touch buttons and saving.

**Architecture:**
- The shared rules (`source/game.c`) and shared texts (`source/texts.c`, extracted from the GBA front end) are compiled into the 3DS build.
- A platform-free `session` module ports the GBA front end's game flow. It is tested on the Mac.
- The 3DS-only modules are views and glue: `field` (top screen), `dash` (bottom screen), `menus`, `app` (main loop, input mapping, audio stub, script mode). They draw with citro2d.
- Placeholder art: the existing drawings, exported smooth at 2x by a new `Art3DS` generator target.

**Tech Stack:** C99, devkitPro devkitARM with libctru, citro2d, citro3d and tex3ds (`3ds-dev`); Swift 5.9 asset generator (macOS); Azahar emulator for local checks.

**Spec:** `docs/superpowers/specs/2026-12-03-3ds-port-design.md` (approved). This plan covers its Milestone 1. Milestones 2–4 get their own plans.

## Global Constraints

- The GBA build must keep producing the same ROM behavior and passing its tests (`make`, `make test` in the repo root).
- No changes to the iOS project (`../Holdfast`, `../HoldfastCore`).
- Top screen 400×240, bottom screen 320×240. Board: 7 columns × 5 rows of 32 px cells (224×160), centred horizontally (x 88..311), under the castle wall (about 22 px). Side strips are 88 px each.
- Same button mapping as GBA:
  - A: pick / put down
  - D-pad and Circle Pad: move
  - B (hold): range and merge info
  - L: undo
  - R twice: start the night
  - START: menu
  - A at night: change speed
- Touch buttons duplicate actions.
- Text uses the console system font, loaded at run time (`C2D_FontLoadSystem`). No font file is shipped.
- Output is a `.3dsx` for the Homebrew Launcher. Save file: `sdmc:/3ds/Holdfast/save.dat`.
- All art comes from our generator. No Nintendo code or assets in the repo.
- Placeholder sound in this milestone: a no-op audio interface that milestone 4 fills in.

## Review Focus

1. **Missing, damaged or wrong-version save file.** The game starts fresh (default settings, no Continue) and never crashes or loads garbage. Test: `test_save_damaged_and_missing` (Task 5).
2. **A busy 4× night.** Up to 4 rules steps per frame, each with up to `MAX_CEVENTS` combat events. The per-frame event list the views read must hold them all, with no overflow or dropped dawn. Test: `test_night_speed4_events_fit` (Task 4).
3. **Touch and buttons disagreeing.** A touch button must do exactly what its physical button does in the same state. For example, Undo while holding a tile is ignored, as L is on GBA; Start night needs a second tap, as R does. Test: `test_touch_matches_buttons` (Task 4).
4. **Quitting at any point** (HOME menu, power off, START → title). On Continue the game is where the GBA version would be after the same save points: after each move, undo, chest, reward, placement and dawn. Test: `test_saves_at_gba_points` (Task 4).
5. **Reaching day 7 and beyond.** After the Rat King, the reward choice and the piece placement must work, or a run can't continue. The game-over screen must record the run. Test: `test_reward_and_place_flow` and `test_game_over_records_run` (Task 4).

---

### Task 1: Install the 3DS toolchain and the Azahar emulator

**Files:** none in the repo.

The owner approved both installs.

- [ ] **Step 1: Install devkitPro's 3DS packages.** Use the Terminal panel (`run_in_terminal`), because `sudo` asks for the owner's password, which they type themselves:

```bash
sudo /opt/devkitpro/pacman/bin/pacman -Syu --needed 3ds-dev
```

- [ ] **Step 2: Verify the toolchain.**
  - Run: `ls /opt/devkitpro/libctru/include/3ds.h /opt/devkitpro/libctru/include/citro2d.h && /opt/devkitpro/tools/bin/tex3ds --version`
  - Expected: both headers are listed and tex3ds prints a version.
- [ ] **Step 3: Check the GBA build still works.**
  - Run: `make && make test` in the repo root.
  - Expected: `all tests passed`, and the ROM is built with no new warnings.
- [ ] **Step 4: Install Azahar.**
  - First try `brew install --cask azahar`.
  - If there is no cask, download the latest macOS release from https://github.com/azahar-emu/azahar/releases into a new empty folder and copy `Azahar.app` to `/Applications`. Tell the owner the file name and size first; installing it is already approved.
- [ ] **Step 5: Record the emulator paths.**
  - Launch Azahar once and quit it.
  - Find its emulated SD card folder, expected at `~/Library/Application Support/Azahar/sdmc`.
  - Write the app binary path and the SD path into `3ds/tools/emu.env`, created now:
    - `AZAHAR=/Applications/Azahar.app/Contents/MacOS/azahar`
    - `SDMC=$HOME/Library/Application Support/Azahar/sdmc`
  - Commit with Task 3.

---

### Task 2: Share the game texts between GBA and 3DS

**Files:**
- Create: `source/texts.h`, `source/texts.c`
- Modify: `source/main.c`. Move these tables out of it: the text tables at lines 36–71 (`BASE_NAME` … `RIVAL_NAME`), `HELP_TITLE`/`HELP_TEXT` at 1491–1511 (with `HELP_PAGES`), and `roman()` at 300.
- Modify: `Makefile` (`test` target; `$(wildcard source/*.c)` already picks up `texts.c` for the ROM).
- Modify: `tests/host_run.c`, so the desktop preview build also compiles `source/texts.c`.

**Interfaces:**
- Produces, in `texts.h`:
  - `extern const char *const RAW_NAME[K_COUNT], *const BUILT_NAME[K_COUNT], *const CHEST_NAME[MAX_TIER + 1], *const ENEMY_NAME[E_COUNT], *const ROLE_SHORT[K_COUNT], *const PERK_TITLE[P_COUNT], *const PERK_TEXT[P_COUNT], *const EVENT_NAME[EVT_COUNT], *const EVENT_SHORT[EVT_COUNT], *const EVENT_TEXT[EVT_COUNT], *const RIVAL_NAME[6], *const HELP_TITLE[HELP_PAGES], *const HELP_TEXT[HELP_PAGES];`
  - `extern const char *const BASE_NAME, *const BLOCK_NAME, *const WATER_NAME, *const WATER_THE;`
  - `extern const int16_t RIVAL_DAY[6];`
  - `#define HELP_PAGES 9`
  - `const char *roman(int tier);`

- [ ] **Step 1: Capture GBA reference screenshots before the change.**
  - Build `build/host_run`. The build command is in the `README.md` "Tests and tools" section and `tests/host_run.c`'s header.
  - Run this script into `build/ref_before`, saving the title, a day screen, How-to-Play page 3 and a reward screen: `w40 shot:title w30 D w4 D w4 A w6 U w4 U w4 A w120 set:mixed w2 shot:day set:offers w2 shot:perk`
- [ ] **Step 2: Move the tables into `texts.c` unchanged** (same text, same order). `main.c` includes `texts.h`. `RIVAL_DAY` moves too if it sits with `RIVAL_NAME`.
- [ ] **Step 3: Verify the GBA build is pixel-identical.**
  - Run: `make && make test`. Then rebuild `host_run` with `source/texts.c` added, rerun the Step 1 script into `build/ref_after`, and run `cmp` on each `.ppm` pair.
  - Expected: no warnings, `all tests passed`, and every screenshot byte-identical.
- [ ] **Step 4: Commit.**

```bash
git add source/texts.h source/texts.c source/main.c Makefile tests/host_run.c
git commit -m "Move game texts to texts.c so the 3DS port can share them"
```

---

### Task 3: 3DS project skeleton with script mode and screenshots

**Files:**
- Create: `3ds/Makefile`. Start from devkitPro's `3ds-examples` template (`/opt/devkitpro/examples/3ds/templates/application/Makefile` if present, otherwise the libctru template). Set:
  - `TARGET := holdfast`, `SOURCES := source`, `GRAPHICS := gfx`, `ROMFS := romfs`, `GFXBUILD := $(ROMFS)/gfx`
  - `APP_TITLE := Holdfast`, `APP_DESCRIPTION := Cats vs mice`, `APP_AUTHOR := alexletho`
  - `LIBS := -lcitro2d -lcitro3d -lctru -lm`
  - `script` target: rebuilds with `CFLAGS += -DSCRIPT` into `build-script/` and `holdfast_script.3dsx`.
- Create: `3ds/source/shared.c`. A unity include of the shared rules, so the GBA front end is never compiled here: `#include "../../source/game.c"` and `#include "../../source/texts.c"`. Under `#ifdef SCRIPT` it also includes `../../tests/scenarios.c`.
- Create: `tests/scenarios.h`, `tests/scenarios.c`. Move the game-only bodies of `set:mixed`, `set:mice`, `set:endnight`, `set:day=`, `set:moves=` and `set:boss` out of `tests/host_run.c` (lines 128–181). `host_run.c` then calls them.
- Create: `3ds/source/app.c`. Main loop: `romfsInit`, `gfxInitDefault`, citro3d/citro2d init, a top and a bottom render target, system font, `aptMainLoop`. For now it draws "Holdfast" centred on both screens; Task 9 replaces the body.
- Create: `3ds/source/script.h`, `3ds/source/script.c` (only built with `-DSCRIPT`).
- Create: `3ds/tools/emu_run.sh`. Copies a script into the emulator SD card, runs the script build, waits for `done.txt`, then quits the emulator.
- Create: `3ds/icon.png`. 48×48, exported by Task 6's generator. Until then a plain orange square made with `sips` is fine.
- Modify: `.gitignore`. Add `/3ds/build/`, `/3ds/build-script/`, `/3ds/*.3dsx`, `/3ds/*.smdh`, `/3ds/*.elf`, `/3ds/romfs/gfx/`.

**Interfaces:**
- Produces, in `script.h` (all no-ops in normal builds):
  - `void script_init(void);` loads `sdmc:/3ds/Holdfast/script.txt` if present.
  - `bool script_active(void);`
  - `uint32_t script_keys(uint32_t realKeysHeld);` returns the held 3DS `KEY_*` mask for this frame.
  - `void script_after_frame(Game *g);` handles `shot:` and `set:` tokens and `quit`.
  - `bool script_wants_quit(void);`
- Tokens (same spelling as `tests/host_run.c`):
  - `wN`: wait N frames
  - keys `A B U D L R S E RT LT`: one-frame press; `RT`/`LT` map to `KEY_R`/`KEY_L`, `U D L R` to the D-pad
  - `shot:NAME`
  - the `set:` tokens above
  - `quit`: writes `sdmc:/3ds/Holdfast/done.txt`
- Produces, in `scenarios.h`: `void scen_mixed(Game *g); void scen_mice(Game *g); void scen_endnight(Game *g); void scen_boss(Game *g);`

- [ ] **Step 1: Write `scenarios.c` and repoint `host_run.c` to it.** Then rerun Task 2's reference script.
  - Expected: screenshots byte-identical to `build/ref_after`.
- [ ] **Step 2: Write the skeleton `app.c` and `Makefile`, and build.**
  - Run: `cd 3ds && make`
  - Expected: `holdfast.3dsx` and `holdfast.smdh` exist; no warnings with `-Wall`.
- [ ] **Step 3: Implement `shot:NAME` in `script.c`.**
  - After the frame is shown, read `gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL)` (400×240) and `GFX_BOTTOM` (320×240).
  - Write one 24-bit BMP, 400 wide and 480 high: top screen above, bottom screen centred below it on black. Save it to `sdmc:/3ds/Holdfast/shots/NAME.bmp`.
  - Framebuffers are BGR8, column-major and rotated. The pixel at screen (x, y) is at byte `(x * 240 + (239 - y)) * 3`, ordered B, G, R. That is already BMP byte order.
- [ ] **Step 4: Write `emu_run.sh <script-file> <out-dir>`.**
  - Source `3ds/tools/emu.env`.
  - Copy the script to `$SDMC/3ds/Holdfast/script.txt`.
  - Remove the old `done.txt` and shots, start `"$AZAHAR" holdfast_script.3dsx` in the background, and wait up to 60 s for `done.txt`.
  - Kill the emulator, then copy `shots/*.bmp` to `<out-dir>`.
  - Exit non-zero on timeout.
- [ ] **Step 5: Verify script mode in the emulator.**
  - Run: `cd 3ds && make script && tools/emu_run.sh <(echo "w60 shot:boot quit") ../build/3ds_shots`, then `sips -s format png` the BMP.
  - Expected: `boot.png` shows "Holdfast" on both screens. View it to confirm.
- [ ] **Step 6: Commit.**

```bash
git add 3ds/Makefile 3ds/source 3ds/tools 3ds/icon.png tests/scenarios.h tests/scenarios.c tests/host_run.c .gitignore
git commit -m "3DS skeleton: build, shared rules, script mode with screenshots"
```

---

### Task 4: Session: the game flow, platform-free and tested on the Mac

Port the GBA front end's flow from `source/main.c`, leaving out drawing, sound playback and coach tips:
- `day_input` (1303–1415)
- `start_night` (1289)
- `night_update` (1418–1487)
- the perk, place and game-over parts of `play_frame` (1652–1757)
- `start_game` (832)
- the pause-menu actions (1700–1725)
- `record_run`/`rank_for` (174–195)

Messages (`say()`) become `session.msg` with a timer. Sounds become queued `SFX_*` ids. Settings live in the session.

**Files:**
- Create: `3ds/source/session.h`, `3ds/source/session.c`
- Create: `tests/test_session.c`
- Modify: `Makefile` (root). Add `test3ds: cc -std=c99 -O2 -Isource -I3ds/source source/game.c source/texts.c 3ds/source/session.c 3ds/source/save3ds.c tests/test_session.c tests/test_save3ds.c -o build/test3ds && ./build/test3ds`. Add `test3ds` to `.PHONY`. Task 5 creates `save3ds.c`; until then leave it out of the command.

**Interfaces:**
- Consumes: `game.h`, `texts.h`, `sfx.h` (only the `SFX_*` enum).
- Produces, in `session.h`:

```c
enum { BTN_A = 1, BTN_B = 2, BTN_SELECT = 4, BTN_START = 8, BTN_RIGHT = 16, BTN_LEFT = 32, BTN_UP = 64, BTN_DOWN = 128,
       BTN_R = 256, BTN_L = 512 };
enum { TA_NONE, TA_UNDO, TA_NIGHT, TA_MENU, TA_SPEED1, TA_SPEED2, TA_SPEED4, TA_PERK0, TA_PERK1, TA_PERK2,
       TA_TITLE0 /* + item index */ };
typedef struct { uint16_t pressed, held, repeated; uint8_t touch; } Input;
enum { SCR_TITLE, SCR_PLAY, SCR_PAUSE, SCR_HELP };
#define FRAME_EVENTS (4 * MAX_CEVENTS)
typedef struct {
    Game g;                     // the run
    uint8_t screen, titleSel, pauseSel, helpPage, perkSel;
    int8_t cx, cy;              // cursor: row -1 = wall (WALL_ROW), BH = water (WATER_ROW)
    bool grabbed, confirmEnd, inspecting, canUndo, tookDamage, overRecorded;
    Game undoGame; int8_t undoCx, undoCy;
    uint8_t speed;              // 1, 2 or 4
    int autoNight, idleFrames;
    char msg[64]; int msgTimer;
    EventLog dayLog;            // last day action's events (Milestone 2 animates them)
    CEvent frameEvents[FRAME_EVENTS]; int nFrameEvents;   // this frame's combat events, all speed steps
    uint8_t sfx[16]; int nSfx;  // sounds requested this frame
    bool wantSave;              // set at the GBA's save points; the app writes the file and clears it
    // persisted settings
    uint8_t tipsOff, firstMoveDone, soundOff, musicOff; uint16_t seen; int16_t runs[5]; bool hasGame;
} Session;
void session_init(Session *s);                       // defaults, title screen
void session_new_game(Session *s, uint32_t seed);    // GBA start_game(true)
void session_continue(Session *s);                   // GBA start_game(false): uses s->g as loaded
void session_frame(Session *s, const Input *in);     // one 1/60 s frame of game flow
int  session_rank(const Session *s, int day);        // GBA rank_for
```

- [ ] **Step 1: Write the failing tests in `tests/test_session.c`.** Use the same `CHECK` macro style as `tests/test_game.c`. Each test drives `session_frame` with `Input` values only.
  - `test_push_uses_a_move`: new game with seed 1 and `cx=1,cy=1`. A press then RIGHT press: `g.moves` drops by 1, `canUndo` is true, `wantSave` is true, and the cursor follows to `cx=2`.
  - `test_undo_restores`: after a push, L restores `g` byte-for-byte (`memcmp` with a copy taken before), sets `canUndo` false and the message to `"Move undone."`. A second L shows `"Nothing to undo."`.
  - `test_r_twice_starts_night`: the first R sets `confirmEnd` and the message `"R again to start the night"`, with the phase still `PH_DAY`. The second R gives `PH_NIGHT` and `speed == 1`.
  - `test_auto_night`: with `g.moves = 0` and no chest on the board, the night starts by itself on the 51st frame, not before.
  - `test_speed_cycles`: at night, A presses give speed 2, 4, then 1.
  - `test_night_speed4_events_fit` (Review Focus 2): use `scen_mice` from `tests/scenarios.c` (link it in `test3ds`) at speed 4. Run frames until dawn. Every frame `nFrameEvents <= FRAME_EVENTS`, and exactly one `CE_NIGHT_OVER` is seen in the whole night.
  - `test_touch_matches_buttons` (Review Focus 3):
    - `TA_UNDO` gives the same result as L in both states (holding a tile: ignored; after a push: undone).
    - `TA_NIGHT` needs two taps, like R.
    - `TA_SPEED4` sets speed 4 at night and is ignored by day.
  - `test_saves_at_gba_points` (Review Focus 4): `wantSave` is set after a push, an undo, opening a chest, choosing a reward, placing a reward piece and dawn. It is not set after cursor moves.
  - `test_reward_and_place_flow` (Review Focus 5):
    1. Force `PH_PERK` with an offer of `P_PLACE` Tower Cat II.
    2. A press: the phase becomes `PH_PLACE` and the cursor goes to `(3,3)`.
    3. Move to an empty board cell and press A: the phase is `PH_DAY`, and the piece is on that cell.
  - `test_game_over_records_run`: with `g.phase = PH_OVER` on day 12 and `runs = {20,10,0,0,0}`, one frame gives `runs = {20,12,10,0,0}`, `overRecorded` is true and `wantSave` is true. A gives `SCR_TITLE` and `hasGame` false.
- [ ] **Step 2: Run the tests and confirm they fail.**
  - Run: `make test3ds`
  - Expected: compile errors for the missing `session_*` functions.
- [ ] **Step 3: Implement `session.c`.**
  - Each behavior follows the cited `main.c` function line for line, with the same messages and limits: autoNight > 50, speed cycle 1→2→4, cursor bounds, door and window rules, error messages.
  - Touch actions are turned into the matching `BTN_*` press at the start of `session_frame`:
    - `TA_UNDO` → L
    - `TA_NIGHT` → R
    - `TA_MENU` → START
    - `TA_SPEED1/2/4` set the speed directly, at night only
    - `TA_PERK0..2` select and confirm a reward
  - Leave out the first-launch hint, coach tips and animations (Milestones 2 and 4). Keep `idleFrames` so they can be added later.
- [ ] **Step 4: Run the tests and confirm they pass.**
  - Run: `make test3ds && make test`
  - Expected: both print `all tests passed`.
- [ ] **Step 5: Commit.**

```bash
git add 3ds/source/session.h 3ds/source/session.c tests/test_session.c Makefile
git commit -m "3DS session: GBA game flow ported, platform-free, with tests"
```

---

### Task 5: Saving to the SD card

**Files:**
- Create: `3ds/source/save3ds.h`, `3ds/source/save3ds.c` (plain stdio, so it runs on the Mac and on the 3DS)
- Create: `tests/test_save3ds.c`
- Modify: `Makefile`. Add `save3ds.c` and `test_save3ds.c` to `test3ds`.

**Interfaces:**
- Consumes: `Session` (Task 4).
- Produces:

```c
#define SAVE3DS_MAGIC 0x44334648u   // "HF3D"
#define SAVE3DS_VERSION 1
#define SAVE3DS_PATH "sdmc:/3ds/Holdfast/save.dat"
enum { SAVE_OK, SAVE_MISSING, SAVE_DAMAGED };
bool save3ds_write(const char *path, const Session *s);   // creates the folder; writes to path.tmp, then renames
int  save3ds_read(const char *path, Session *s);          // fills settings, runs, hasGame and g; anything but SAVE_OK leaves session_init defaults
```

- File layout: magic (u32), version (u16), `sizeof(Game)` (u16), settings bytes (`tipsOff`, `firstMoveDone`, `soundOff`, `musicOff`, `hasGame`), `seen` (u16), `runs[5]` (s16), `Game`, then a checksum (u32). The checksum uses the GBA's `sum_bytes` algorithm (start 0x1234, `sum = sum * 31 + byte`) over everything before it.

- [ ] **Step 1: Write the failing tests.**
  - `test_save_round_trip`: build a session (new game seed 7, two pushes, `runs = {30,12,0,0,0}`, `musicOff = 1`) and write it to `build/t_save.dat`. Reading it into a fresh session returns `SAVE_OK`, and `g`, `runs`, the settings and `hasGame` are equal (`memcmp` for `g`).
  - `test_save_damaged_and_missing` (Review Focus 1):
    - A missing path gives `SAVE_MISSING`.
    - Flipping one byte in the middle gives `SAVE_DAMAGED`, with the session equal to `session_init` defaults.
    - A file truncated to 10 bytes gives `SAVE_DAMAGED`.
    - A version of 2 gives `SAVE_DAMAGED`.
    - A `sizeof(Game)` field that doesn't match gives `SAVE_DAMAGED`.
    - None of these crash.
  - `test_save_atomic`: after a successful write there is no leftover `path.tmp`.
- [ ] **Step 2: Run the tests and confirm they fail.**
  - Run: `make test3ds`
  - Expected: errors for the missing `save3ds_*` functions.
- [ ] **Step 3: Implement `save3ds.c`.** Use `mkdir` for `sdmc:/3ds` and `sdmc:/3ds/Holdfast`, ignoring `EEXIST`. Write with `fopen` and `fwrite`, then `rename`.
- [ ] **Step 4: Run the tests and confirm they pass.**
  - Run: `make test3ds`
  - Expected: `all tests passed`.
- [ ] **Step 5: Commit.**

```bash
git add 3ds/source/save3ds.h 3ds/source/save3ds.c tests/test_save3ds.c Makefile
git commit -m "3DS save file on the SD card, checked and written atomically"
```

---

### Task 6: Placeholder art: the existing drawings, exported smooth at 2×

**Files:**
- Create: `tools/asset-generator/Sources/Art3DS/main.swift`. It reuses the drawing code by sharing files with the GBA target: move `CatArt.swift`, `ObstacleArt.swift` and `PixelArt.swift` into a new library target `HoldfastArt` that both `GBAAssets` and `Art3DS` depend on. Without a full move it isn't shared.
- Modify: `tools/asset-generator/Package.swift`. Add the `HoldfastArt` target (those three files plus `render`/`renderWH`/`Img`/`Px`, moved out of `GBAAssets/main.swift`) and the `Art3DS` executable.
- Create (generated, committed): `3ds/gfx/field.t3s`, `3ds/gfx/field/*.png`, `3ds/gfx/ui.t3s`, `3ds/gfx/ui/*.png`
- Modify: root `Makefile`. Add `art3ds: cd tools/asset-generator && swift build -c release --product Art3DS && .build/release/Art3DS ../../3ds/gfx`.

**Interfaces:**
- Produces sprite sheets `romfs:/gfx/field.t3x` and `romfs:/gfx/ui.t3x`, plus headers `field.h` and `ui.h` generated by tex3ds. Image index names come from the PNG file names:
  - `field_cat_K_T` (K 0..4, T 1..4)
  - `field_raw_K`
  - `field_berg_T`
  - `field_wall_W` (W 0..2)
  - `field_rug_0/1`, `field_sea_0/1`, `field_shore`, `field_stone`
  - `field_mouse_E` (E 0..3; 3 = Rat King)
  - `field_shot_K`
  - `field_poof`
  - `field_cursor`
  - `ui_heart`, `ui_moves`, `ui_sun`, `ui_moon`, `ui_guide`
- Sizes at 2×: cells 64×64, wall and shore 64×44, mice 80×80, Rat King 88×88, shots 24×24, icons 32×32.
- Smooth rendering: averaged alpha kept, no pixel outline. It needs a `smooth` parameter on `render`/`renderWH`. The default `false` keeps GBA output byte-identical.

- [ ] **Step 1: Extract the shared art library, then verify GBA assets are unchanged.**
  - Run: `make assets` (writes `source/assets.c` deterministically), then `git diff --stat source/assets.c`.
  - Expected: no change apart from what a deterministic regeneration of the committed file gives. If the committed file differs because of the old non-deterministic colors, restore it with `git checkout source/assets.c`. What matters is that `GBAAssets` builds and runs.
- [ ] **Step 2: Write `Art3DS` and generate the art.**
  - Run: `make art3ds && ls 3ds/gfx/field | wc -l`
  - Expected: one PNG per listed name, at least 54.
- [ ] **Step 3: Build the 3DS app with the sheets.**
  - Run: `cd 3ds && make`
  - Expected: `romfs/gfx/field.t3x` and `romfs/gfx/ui.t3x` exist; the build succeeds.
- [ ] **Step 4: Commit.**

```bash
git add tools/asset-generator 3ds/gfx Makefile
git commit -m "Art3DS: placeholder 3DS sprite sheets from the existing drawings, smooth at 2x"
```

---

### Task 7: Top screen: the field

**Files:**
- Create: `3ds/source/field.h`, `3ds/source/field.c`
- Create: `3ds/source/layout.h`, header-only and platform-free, so it can be tested
- Modify: `tests/test_session.c`. Add `test_layout`.

**Interfaces:**
- Consumes:
  - `Session`, read only
  - the sprite sheet `field.t3x` and its indices from `field.h`
  - shot events from `s->frameEvents`: `CE_SHOT` with `x,y` (shooter cell), `value` (target lane) and `ey` (target depth, Q16)
- Produces:
  - `layout.h`:
    - `enum { FX0 = 88, FY0 = 22, CELLPX = 32, WALLH = 22, SHOREH = 22 };`
    - `static inline int cell_x(int col)`, `static inline int cell_y(int row)` (row `WALL_ROW` → 0, `WATER_ROW` → `FY0 + 5*CELLPX + SHOREH - 8`)
    - `static inline int depth_y(int32_t q16)`: the same mapping as GBA `depth_py`, with `CELLPX` as the pitch
  - `field.h`: `void field_init(void); void field_draw(const Session *s); void field_exit(void);`

- [ ] **Step 1: Write `test_layout`.**
  - Assert: `cell_x(0) == 88`, `cell_x(6) == 280`, `cell_y(0) == 22`, `cell_y(4) == 150`.
  - Assert `depth_y(0) == 22` and `depth_y(5 << 16) == 182` (the shore line).
  - Assert the board fits: `cell_x(6) + CELLPX <= 312`.
- [ ] **Step 2: Run the test and confirm it fails.**
  - Run: `make test3ds`
  - Expected: `layout.h` not found.
- [ ] **Step 3: Implement `layout.h`, then run the test and confirm it passes.**
- [ ] **Step 4: Implement `field_draw` with citro2d.** Each sprite is drawn at scale 0.5, with linear filtering set on the sheet's textures. Draw order:
  1. stone side strips
  2. rug checkerboard
  3. board tiles from `s->g.board`
  4. wall slots from `s->g.wall` (the next tiles show through windows as in GBA `draw_wall`, line 406)
  5. shore
  6. sea, two frames alternating every 30 frames
  7. icebergs in `s->g.water`
  8. mice from `s->g.enemies`, at `cell_x(lane)` and `depth_y(y)`; the Rat King uses `field_mouse_3`
  9. shots: a small sprite drawn from the shooter to the target over 6 frames, kept in a 64-entry ring filled from `CE_SHOT`
  10. cursor (white rectangle outline, 2 px)
  11. held tile, lifted 4 px
  12. the B-hold range view: cells from `game_range` tinted yellow at 40% alpha
  13. at night, a full-screen tint of `C2D_Color32(40, 50, 120, 90)` over everything except mice and shots
- [ ] **Step 5: Wire up `field_draw` and check it in the emulator.**
  - In the skeleton `app.c`, start a new game with seed 1 and call `field_draw` (temporary until Task 9).
  - Run: `cd 3ds && make script && tools/emu_run.sh <(echo "w30 shot:field_day set:mixed w2 shot:field_mixed RT w4 RT w120 set:mice w60 shot:field_night quit") ../build/3ds_shots`
  - Expected:
    - `field_day`: the board, wall, shore and sea all visible.
    - `field_mixed`: four rows of cats at levels I–IV.
    - `field_night`: mice in lanes, a darker tint and shot sprites.
  - View all three.
- [ ] **Step 6: Commit.**

```bash
git add 3ds/source/field.h 3ds/source/field.c 3ds/source/layout.h tests/test_session.c 3ds/source/app.c
git commit -m "3DS top screen: field with placeholder art"
```

---

### Task 8: Bottom screen: dashboard and touch buttons

**Files:**
- Create: `3ds/source/dash.h`, `3ds/source/dash.c` (drawing; citro2d plus the system font)
- Create: `3ds/source/dash_text.h`, `3ds/source/dash_text.c` (platform-free)
- Create: `tests/test_dash.c`. Add it and `dash_text.c` to `test3ds`.

**Interfaces:**
- Consumes: `Session` and `texts.h`.
- Produces, in `dash_text.h`:
  - `typedef struct { int16_t x, y, w, h; uint8_t action; } TouchButton;`
  - `int dash_buttons(const Session *s, TouchButton *out, int max);` returns the buttons for the current state:
    - Day: Undo, Start night, Menu
    - Night: 1×, 2×, 4×, Menu
    - Reward: one button per offer
    - Title and pause: one button per item
  - `uint8_t dash_hit(const Session *s, int tx, int ty);` returns a `TA_*` value, or `TA_NONE` outside every button.
  - `void dash_cursor_text(const Session *s, char *title, int titleCap, char *body, int bodyCap);` ports GBA `describe_cursor` (main.c 878–919): the same wording, split into a title (e.g. `"Gun Cat III"`) and a body.
- Produces, in `dash.h`: `void dash_init(void); void dash_draw(const Session *s); void dash_exit(void);`
- Layout, from mockup A (`docs/superpowers/specs/3ds-mockups/bottom-screen-v2.html`):
  - top bar at y 8: day or night number, and an event chip
  - hearts row and moves
  - the cursor card, 56 px art and text
  - the "Next in the wall" line, only when `!game_preview_hidden`
  - buttons, 34 px tall, along the bottom with 8 px margins
  - Night: mice left with a progress bar (`nPlan`/`nextSpawn`/`nEnemies`), counts by type, and the speed buttons with the current one highlighted

- [ ] **Step 1: Write the failing tests.**
  - `test_dash_buttons_day_night`: by day there are 3 buttons and the middle one is `TA_NIGHT`. At night there are 4 (`TA_SPEED1`, `TA_SPEED2`, `TA_SPEED4`, `TA_MENU`). No button extends outside 320×240. No two buttons overlap.
  - `test_dash_hit`: the centre of each button returns its action. `(0,0)` and a point 1 px outside a button's edge return `TA_NONE`.
  - `test_cursor_text`:
    - A cursor on a Gun Cat III gives the title `"Gun Cat III"` and a body containing `"row"`.
    - On a Yarn it gives the title `"Yarn"`.
    - On an iceberg of level 2 it gives a body containing `"% speed"`.
- [ ] **Step 2: Run the tests and confirm they fail.**
  - Run: `make test3ds`
  - Expected: missing functions.
- [ ] **Step 3: Implement `dash_text.c`, then run the tests and confirm they pass.**
- [ ] **Step 4: Implement `dash_draw`.** Use `C2D_TextFontParse` with the system font, rounded rectangles drawn from two `C2D_DrawRectSolid` calls plus corner circles, and icons from `ui.t3x`. Show the session message (`msg`, `msgTimer`) as a banner above the buttons.
- [ ] **Step 5: Check it in the emulator.**
  - Run the Task 7 script, adding `shot:` after `set:mixed` and at night.
  - Expected: the bottom half of each BMP shows the dashboard for day and night, as in mockup A. View them.
- [ ] **Step 6: Commit.**

```bash
git add 3ds/source/dash.h 3ds/source/dash.c 3ds/source/dash_text.h 3ds/source/dash_text.c tests/test_dash.c Makefile
git commit -m "3DS bottom screen: dashboard, cursor card and touch buttons"
```

---

### Task 9: Menus, app loop and a full run in the emulator

**Files:**
- Create: `3ds/source/menus.h`, `3ds/source/menus.c`. Plain bottom-screen versions of:
  - title: Continue (only when `hasGame`), New Game, How to Play, Tips, Sound, Music; plus "Scores to Beat" on the top screen as text
  - pause
  - How to Play (`HELP_TITLE`/`HELP_TEXT` pages)
  - reward choice: offer cards with `PERK_TITLE`/`PERK_TEXT`, and the piece art for `P_PLACE`
  - the placement prompt
  - game over: day reached, rank from `session_rank`, and the runs list

  Milestone 4 polishes these.
- Create: `3ds/source/audio.h`, `3ds/source/audio.c`. Stub: `void audio_init(void); void audio_sfx(uint8_t id); void audio_music(int song); void audio_exit(void);` are no-ops.
- Modify: `3ds/source/app.c`. The full loop each frame:
  1. `hidScanInput`
  2. Map keys into `Input`: `KEY_A`→`BTN_A` and so on. D-pad and Circle Pad both map to `BTN_UP`/`DOWN`/`LEFT`/`RIGHT`. Repeat after 12 frames, then every 4, as on GBA (see `input_update`, main.c 196). The touch action comes from `dash_hit` on `KEY_TOUCH` press.
  3. `script_keys` when `script_active()`
  4. `session_frame`
  5. play `s.sfx[]` through `audio_sfx`
  6. if `s.wantSave`, `save3ds_write` and clear it
  7. draw: `field_draw`, or the title scene, on top; `dash_draw` or the matching `menus_*` view on the bottom
  8. `script_after_frame`

  On start, call `save3ds_read`. When the HOME menu closes the app, `aptMainLoop` ends the loop and the app saves once more.

- [ ] **Step 1: Implement `menus.c`, the audio stub and the full `app.c`, then build.**
  - Run: `cd 3ds && make && make script`
  - Expected: both `.3dsx` files build with no warnings.
- [ ] **Step 2: Play a scripted run in the emulator: title → day → night → dawn → Rat King → reward → place → game over.**
  - Run: `tools/emu_run.sh tools/m1_run.txt ../build/3ds_m1`. `tools/m1_run.txt` is created now and committed. It:
    1. shoots the title (`shot:title`)
    2. starts a new game and makes three pushes
    3. undoes one (`LT`)
    4. starts the night with `RT w4 RT`
    5. runs the night at 4× (`A A`)
    6. shoots at dawn
    7. jumps to day 7 (`set:day=7`), starts the night, and kills the Rat King quickly (`set:mixed`, `set:boss`)
    8. chooses reward 0 (`A`) and places it if `P_PLACE`
    9. sets hearts to 1 (`set:hearts=1`), lets mice through and shoots game over
    10. quits

    `set:hearts=` must be ported into `scenarios.c` in this step, along with any other `set:` token the script uses that Task 3 didn't move.
  - Expected: `done.txt` is written within 60 s, and these shots exist: `title`, `day`, `undo`, `night`, `dawn`, `perk`, `place`, `over`. View each and confirm:
    - the screen matches its state
    - the dashboard numbers change (moves after the pushes, hearts after damage)
    - the game-over screen lists the run
- [ ] **Step 3: Check save and continue.**
  - Run a second script: `w30 shot:title2 quit`.
  - Expected: `title2` shows Continue, because the first run's save points left a game on day ≥ 1 or a recorded run. Then check `$SDMC/3ds/Holdfast/save.dat` with a host helper: add a `--dump` mode to `build/test3ds` that prints `day`, `hasGame` and `runs`.
- [ ] **Step 4: Run all tests.**
  - Run: `make test && make test3ds && make` (root), then `cd 3ds && make`.
  - Expected: everything passes and builds, and the GBA ROM still builds.
- [ ] **Step 5: Commit, and hand the owner the milestone-1 build.**

```bash
git add 3ds tests Makefile
git commit -m "3DS milestone 1: playable run with placeholder art, dashboard, menus and saving"
```

Give the owner `3ds/holdfast.3dsx` (SendUserFile) with this checklist for the console:
1. Copy the file to the SD card at `/3ds/holdfast.3dsx` and start it from the Homebrew Launcher.
2. Play one day: move tiles, undo once, and hold B on a cat.
3. Start the night with R R and once with the touch button. Change the speed with A and with the touch buttons.
4. Quit from the HOME menu during the day, restart, and Continue. The game should be where you left it.
5. Report anything that looks wrong, and whether it stays smooth.

---

## Later milestones (separate plans, written when Milestone 1 is accepted)

- **Milestone 2: new art and puppets.** Art sample sign-off first, then all rigs, the animation system, and every idle, action, shooting and reaction animation.
- **Milestone 3: effects.** Particles, flipbooks, lighting, shake, event weather.
- **Milestone 4: menus, audio and polish.** Title scene, How to Play, reward cards, game over, the guide's tips and first-launch hint, the music and sound mixer, stress build and frame-time log on the SD card.
