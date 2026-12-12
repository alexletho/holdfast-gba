# 3DS Milestone 2: New Art and Puppets Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Every character and piece of scenery on the 3DS top screen is new art drawn in parts, every idle, action, shooting and reaction animation of the design plays, and a move's events play out in order as on the GBA.

**Architecture:** Art3DS (Swift, `tools/asset-generator/Sources/Art3DS`) draws each character once in a 100-unit design space, split into parts with pivots; it writes the `parts` atlas and the rig tables `3ds/source/rigdata.c/.h`. On the 3DS, platform-free C modules decide what moves (`rig.c` places parts, `puppet.c` poses them, `boardanim.c` plays a move's events, `nightanim.c` keeps night reactions and fading mice) and `puppetview.c`/`fieldview.c` draw with citro2d.

**Tech Stack:** C99, devkitPro 3ds-dev (libctru, citro2d, tex3ds), Swift 5.9 + CoreGraphics for Art3DS, the Azahar emulator for screenshots.

**Spec:** `docs/superpowers/specs/2026-12-03-3ds-port-design.md` (approved). Milestone 2 there: "New art and puppets. First the art sample for sign-off (see Art), then Art3DS draws all characters in parts; the rig and animation system; every idle, action and shooting animation." The sample was approved on 2026-12-04 (branch `3ds-m2-art-sample`, commit f74fbdb): it sets the look every task below follows.

## Global Constraints

- 3DS only. Never touch the iOS projects (`../Holdfast`, `../HoldfastCore`). The art tool's own `Sources/HoldfastCore` and `Sources/HoldfastArt` folders are read-only: new Swift goes in `Sources/Art3DS`.
- The GBA build must keep producing the same ROM behavior and passing its tests: `make` and `make test` stay green; `source/game.c`/`game.h` are not changed by this plan.
- Work on branch `3ds-milestone-2`, created from `3ds-m2-art-sample`. Never merge into `main`, never push.
- Build the 3DS with `3ds/tools/build.sh` (and `3ds/tools/build.sh script` for the emulator build), never devkitPro make directly (the repo path has spaces). Host tests: `make test3ds`. Art: `make art3ds` (set `ART3DS_PREVIEW=<png>` for a preview sheet).
- The approved look: a big-headed cute character on its family-coloured card (`ArtPalette.family`): level II adds a scarf, III a hat or headgear, IV gold trim, a gold version of its item and a glow; level stars along the card bottom (`ArtPalette.tier`). Soft edges, ink outlines (`Pen.shade`, `Pen.limb`), 2x art drawn at 0.5.
- Families and colours: Tower Cat orange, Gun Cat green, Archer Cat purple, Ice Cat blue, Chest gold. Raw tiles: yarn, catnip, feather, ice cube, coin. Mice: Mouse, Shrew (smaller, faster), Rat (armoured), Rat King (big, crowned).
- Idle: blinking only by default (the owner's choice for the GBA cats); `Session.idleFull` turns on full idle (breathing, tails, ears, shimmer, bob). Event reactions (shots, hits, flinch, cheer, pops) play in both modes.
- Anti-goals, verbatim from the spec: "Animation that hurts readability"; "Slowdown at night"; "A board that moves in lockstep" (every puppet takes its timing from a seed: its tile or mouse id); "Anything copied".
- Steady 60 fps on the New 2DS XL; the 3DS holds 240 mice at once (`MAX_ENEMIES` under `HOLDFAST_3DS`).
- Effects (particles, flipbook poofs and splashes, glows that are not parts, screen shake, weather, muzzle smoke beyond a part) are milestone 3; menus, title logo, dashboard art and audio are milestone 4. Where a design line below mentions one, this milestone draws only the puppet's own motion.
- Commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. Buttons pressed while a move is still playing: input waits until the playback ends, as on the GBA (no second move, no undo mid-playback). Test in Task 2.
2. Quitting (HOME → close) while a save is being written in the background: the file is complete, never half-written. Test in Task 1 (the bytes come from a snapshot) plus the exit join.
3. The Earthquake: every tile flies from last night's cell to its new one, staggered, then input returns. Test in Task 2.
4. A night at 4x with 240 mice dying at once: fading-mouse slots run out gracefully (oldest reused), nothing drawn twice, no slowdown. Test in Task 8.
5. Readability at game size: level III vs IV of every family, and Mouse vs Shrew vs Rat, tell apart at 32 px. Checked by eye on a game-size preview row in Task 11.

---

### Task 1: Save without stalling a frame

**Files:**
- Modify: `3ds/source/save3ds.c`, `3ds/source/save3ds.h`, `3ds/source/app.c`
- Test: `tests/test_save3ds.c`

**Interfaces:**
- Produces: `size_t save3ds_encode(const Session *s, unsigned char *out);` (writes `SAVE3DS_FILE_BYTES` bytes, returns that count), `bool save3ds_write_bytes(const char *path, const unsigned char *bytes, size_t n);` (the existing tmp-then-rename write). `save3ds_write` becomes encode + write_bytes. `#define SAVE3DS_FILE_BYTES` in save3ds.h.

- [ ] **Step 1: Write the failing tests** `test_save_encode_matches_write` (encode's bytes equal the file save3ds_write produces) and `test_save_encode_is_a_snapshot` (encode, then change `s->g.day`, then write_bytes: the file still loads with the old day).
- [ ] **Step 2:** `make test3ds` fails (functions undefined).
- [ ] **Step 3:** Split save3ds_write as above.
- [ ] **Step 4:** In app.c, a save writer thread (libctru `threadCreate`, priority below the main thread, on the system core: `-1`): the frame loop encodes into one of two buffers and signals a `LightEvent`; the thread writes it. A save requested while one is being written replaces the waiting buffer (the newest wins). On exit, signal the thread to stop and `threadJoin` it before `romfsExit`. A failed write sets a flag the frame loop turns into the existing "Could not save to the SD card" message.
- [ ] **Step 5:** `make test3ds` passes; `3ds/tools/build.sh` builds; `3ds/tools/emu_run.sh --fresh 3ds/tools/m1_run.txt <dir>` gives all 8 screens and `cont1.txt` then `cont2.txt` still continue the saved run.
- [ ] **Step 6:** Commit "3DS: write saves on a background thread".

### Task 2: Play a move's events in order (port of the GBA playback)

**Files:**
- Create: `3ds/source/boardanim.h`, `3ds/source/boardanim.c` (platform-free)
- Modify: `3ds/source/session.h`, `3ds/source/session.c`, `3ds/source/fieldview.c`, `Makefile` (test3ds sources)
- Test: `tests/test_boardanim.c`, registered in `tests/test3ds_main.c`

**Interfaces:**
- Produces:
  ```c
  typedef struct { Tile tile; int16_t x0, y0, x1, y1; uint8_t delay, dur, ease, done; int8_t fromX, fromY; } Mover;  // screen px
  typedef struct { uint16_t id; uint32_t frame; } PopMark;   // a merged/upgraded piece popping in from `frame`
  typedef struct {
      Tile board[BH][BW], next[BW], water[BW];   // what the screen shows (the GBA's disp, dispNext, dispWater)
      Mover movers[64]; int nMovers; struct { int8_t x, y; Tile t; } writes[64]; int nWrites;
      int phaseLen, phaseT, evPos; bool animating; uint8_t quake;   // quake: frames of Earthquake left
      PopMark pops[16]; int nPops;
      uint8_t sfx[8]; int nSfx; char msg[32];   // this frame's sounds and message, for the session to pass on
  } BoardAnim;
  void boardanim_sync(BoardAnim *a, const Game *g);                                  // show g as it is, stop playing
  void boardanim_start(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame);
  void boardanim_start_shuffle(BoardAnim *a, const Game *g, uint32_t frame);        // the Earthquake
  void boardanim_step(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame);   // once per frame
  ```
  `Session` gains `BoardAnim anim;`. `dayLogSeq` stays (fieldview no longer needs it).
- Consumes: the GBA's `next_phase`, `finish_phase`, `update_animation`, `draw_movers` and `start_shuffle_anim` in `source/main.c` (lines ~409-600 and ~1077-1104): port their phase rules exactly: swap 14-frame movers, phase 15; remove 12 frames (toss 16, eased, flies off-screen the way it was pushed; heal flies to the wall), phase 13; consume/merge/bonus grouped, 14-frame flights, phase 16, merge pop when the flights land (`PopMark` at frame + 12); fall `6 + 3 * rows` frames, `5 * (rows above the wall - 1)` delay, phase longest + 1; upgraded phase 10; wall phase 20; shuffle delays `12 + (n * 7) % 30`, 14-frame flights, phase 58, `quake = 40`. Sounds and messages as the GBA's (`SFX_MATCH/BUILD/UPGRADE`, `SFX_BONUS`, `SFX_HEAL`, `SFX_CACHE`, `"+1 heart!"`, chest and cat names, `"+N moves"`, `"Combo! +N"`, `"The wall changed!"`, `"Earthquake!"`).

- [ ] **Step 1: Write the failing tests:** `test_boardanim_swap` (after a swap move, animating for 15 frames, then `board` equals `g->board`), `test_boardanim_merge_pop` (a move that merges: a PopMark for the merged tile id at start + 12; `SFX_BUILD` or `SFX_UPGRADE` queued), `test_boardanim_fall_timing` (a 3-row fall takes 15 frames), `test_boardanim_shuffle` (after an Earthquake shuffle, done in 58 frames, board equals `g->board`, `quake` was 40), `test_session_input_waits` (in a session, a second move pressed during playback does nothing; after playback it works; undo pressed during playback does nothing).
- [ ] **Step 2:** `make test3ds` fails.
- [ ] **Step 3:** Implement boardanim.c. The session calls `boardanim_start` after each `game_move`/`game_open_cache`/`game_choose_perk`/`game_place`, `boardanim_start_shuffle` where the GBA calls `start_shuffle_anim`, `boardanim_sync` on new game, continue, undo and title; `boardanim_step` every frame in `SCR_PLAY`; it copies `anim.sfx`/`anim.msg` into its own queue and message. Day input (moves, undo, grab, cache, night start, B-hold views) is ignored while `anim.animating`, as on the GBA.
- [ ] **Step 4:** fieldview.c draws tiles from `s->anim.board/next/water` and the movers (eased with the GBA's ease curves; a landing mover gets the sample's 8-frame squash), pops from `anim.pops`. Remove the sample's id-following (`Track`, `track_*`, `read_day_log`, ghosts); keep `draw_tile`.
- [ ] **Step 5:** `make test3ds` passes; build; emulator `m1_run.txt` 8 screens; a new script `3ds/tools/moves.txt` (a swap, a merge, a fall from the wall, then `set:event=11` (EVT_QUAKE) and a night so the next dawn shuffles) with screenshots taken mid-playback shows tiles between cells.
- [ ] **Step 6:** Commit "3DS: play each move's events in order, as on the GBA".

### Task 3: One cat builder, the Gun Cat, and platform-free rig tables

**Files:**
- Create: `tools/asset-generator/Sources/Art3DS/Cats.swift` (the shared cat builder + Tower Cat + Gun Cat), `3ds/source/rigs.h`, `3ds/source/rigs.c` (platform-free rig lookup)
- Delete: `tools/asset-generator/Sources/Art3DS/SampleArt.swift` (its Mouse and Yarn move to `Mice.swift` and `Tiles.swift`, unchanged)
- Modify: `Rig.swift` (`rigC` writes numeric sprite indices and `#define PARTS_COUNT n`), `main.swift`, `3ds/source/puppet.h/.c`, `3ds/source/puppetview.c`, `3ds/source/fieldview.c`, `Makefile` (test3ds gets rigdata.c, rigs.c)
- Test: `tests/test_rig.c`

**Interfaces:**
- Produces (Swift): `func catRig(_ kind: Kind, _ tier: Int) -> RigSpec` built from one body/head/eyes/ears/tail/paws set; each family supplies fur colours, its level II-IV accessories and its prop part. Rig names `"<family><tier>"` with families `tower`, `gun`, `archer`, `ice`, `chest`.
- Produces (C, rigs.h): `const Rig *rig_for_tile(Tile t);` (NULL for an empty tile; raw tiles, cats I-IV, chests, icebergs as they get rigs; NULL where none yet), `const Rig *rig_for_enemy(int type);`. puppetview.c checks `PARTS_COUNT == C2D_SpriteSheetCount` at init (a mismatch is a build error: `svcBreak`).
- Produces (puppet.h), replacing `puppet_cat`:
  ```c
  typedef struct { uint32_t pop, shot, open, flinch, cheer; int8_t shotDir, lookY; } PuppetTimes;   // 0 = not playing
  void puppet_tile(Pose *p, Tile t, uint32_t frame, const PuppetTimes *pt, bool fullIdle);   // any board piece
  #define PUPPET_SHOT_FRAMES 18   // renames PUPPET_SWIPE_FRAMES (same value); the Tower Cat's swipe uses it
  ```
  The seed for blinks and idle is the tile's id, as the sample's `puppet_cat` seed was. `test_cat_anim` in `tests/test_rig.c` switches from `puppet_cat(&p, tier, seed, ...)` to `puppet_tile` with a Tower Cat tile of that tier and id; its assertions stay as they are.
- Gun Cat design: a green-capped tabby holding a cork popgun across its body (the prop part `GUN`, pivot at the grip). II: a cork bandolier scarf; III: goggles on the cap; IV: a gold popgun, gold trim, glow. Shot: the cat faces the side it fires (`shotDir` -1/1 mirrors the whole cat with sx = -1), the gun kicks back (-0.5 rad, 3 frames out, 9 back) and a `MUZZLE` part (a cork-pop star) shows for 4 frames. New roles in rig.h: `ROLE_GUN`, `ROLE_MUZZLE`.

- [ ] **Step 1: Write the failing tests:** `test_rig_tables` (rig_for_tile gives a rig for Tower and Gun I-IV with EYES and EYES_SHUT parts, parents before children, every sprite < PARTS_COUNT), `test_gun_shot` (MUZZLE hidden at rest, shown at shot + 1, hidden at shot + 5; GUN angle back to 0 by shot + PUPPET_SHOT_FRAMES; shotDir -1 gives body sx < 0).
- [ ] **Step 2:** `make art3ds && make test3ds` fails.
- [ ] **Step 3:** Implement; the Tower Cat's art and motion stay as approved.
- [ ] **Step 4:** `ART3DS_PREVIEW=<png> make art3ds`, check the sheet by eye; `make test3ds` passes; build; emulator `3ds/tools/sample.txt` shows both families.
- [ ] **Step 5:** Commit "3DS art: one cat builder; the Gun Cat I-IV".

### Task 4: The Archer Cat

**Files:** Modify `Cats.swift`, `puppet.c`, `rig.h`. Test: `tests/test_rig.c`.

**Interfaces:** Consumes Task 3's builder, `puppet_tile`, `rig_for_tile`. New role `ROLE_BOW`.

Design: a grey-and-white cat in a feathered purple cap holding a short bow upright (part `BOW`, pivot at the grip); II a purple scarf, III a quiver over the shoulder, IV a gold bow, gold trim, glow. Shot: draw (the paw pulls back 0.5 rad over 5 frames, the bow tilts 0.15 rad), release (snaps back in 2), settle (11).

- [ ] **Step 1:** Failing test `test_archer_shot` (PAW_R angle < -0.3 at shot + 5, back to 0 at shot + PUPPET_SHOT_FRAMES; Archer I-IV have rigs).
- [ ] **Step 2:** Fails. **Step 3:** Implement. **Step 4:** Preview by eye; tests pass; build. **Step 5:** Commit "3DS art: the Archer Cat I-IV".

### Task 5: The Ice Cat

**Files:** Modify `Cats.swift`, `puppet.c`, `rig.h`. Test: `tests/test_rig.c`.

Design: a fluffy white-blue cat in blue earmuffs; II a knitted scarf, III a snowflake headband, IV a gold snowflake, gold trim, glow. Full idle adds a small shiver (body dx ±0.3 px at 10 Hz, its own phase). Shot: a `PUFF` part (a frost cloud in front of the mouth) grows 0.3→1.1 and fades over 12 frames; the head tips forward 0.1 rad. New role `ROLE_PUFF` (hidden at rest).

- [ ] **Step 1:** Failing test `test_ice_shot_and_shiver` (PUFF hidden at rest and after 12 frames, shown at shot + 3; shiver only with fullIdle).
- [ ] **Steps 2-5:** As Task 4. Commit "3DS art: the Ice Cat I-IV".

### Task 6: Chests and the four other raw tiles

**Files:** Create `tools/asset-generator/Sources/Art3DS/Tiles.swift` (Yarn moved here; catnip, feather, ice cube, coin; chests). Modify `puppet.c`, `rig.h`, `boardanim.c` (opening). Test: `tests/test_rig.c`, `tests/test_boardanim.c`.

Design: chests are not cats. Wooden (I), Iron-banded (II), Silver (III), Gold with gems and glow (IV), on a gold-family card, with `LID` (pivot at the hinge) and `GLINT` (a sparkle, full idle: pulses every 2-4 s by seed). Opening (`EV_REMOVE` value 2): the lid flips back -1.9 rad over 8 frames while the chest fades over the GBA's 12-frame remove; `PuppetTimes.open` carries the start. Raw tiles, full idle only: catnip leaves sway, the feather sways, the ice cube's highlight glints, the coin turns (sx = cos, period 3 s by seed). New roles `ROLE_LID`, `ROLE_GLINT`, `ROLE_LEAF`, `ROLE_ITEM`.

- [ ] **Step 1:** Failing tests `test_chest_open` (LID angle < -1.5 at open + 8; rigs for chests I-IV and all five raw tiles) and `test_boardanim_chest_open` (opening a chest gives a mover whose tile is the chest, with PuppetTimes.open set from the move's frame).
- [ ] **Steps 2-5:** As Task 4. Commit "3DS art: chests I-IV and the raw tiles".

### Task 7: Iceberg Cats

**Files:** Modify `Tiles.swift` (or `Cats.swift` for the cat on top), `puppet.c`. Test: `tests/test_rig.c`.

Design: a small sleepy cat sitting on an iceberg in the sea row; the berg grows and gets bluer from I to IV, IV with a gold crown and glow. It blinks like the other cats; full idle adds a bob on the water (berg and cat dy ±0.8 px, 4 s by seed). Roles reuse BODY/HEAD/EYES/EARS plus `ROLE_ITEM` for the berg.

- [ ] **Step 1:** Failing test `test_iceberg_rigs` (rig_for_tile gives a rig for K_ICEBERG I-IV; bob only with fullIdle).
- [ ] **Steps 2-5:** As Task 4. Commit "3DS art: Iceberg Cats I-IV".

### Task 8: Shrew, Rat and Rat King; slowed, dying and biting mice

**Files:**
- Create: `tools/asset-generator/Sources/Art3DS/Mice.swift` (Mouse moved here; Shrew, Rat, Rat King), `3ds/source/nightanim.h`, `3ds/source/nightanim.c` (platform-free)
- Modify: `puppet.h/.c`, `rig.h` (Pose gains `float frost;` 0..1 toward ice blue), `puppetview.c` (frost tint: colour `C2D_Color32(150, 210, 255, 255)`, blend `0.45 * frost`; white flash wins), `fieldview.c`, `Makefile`
- Test: `tests/test_rig.c`, `tests/test_nightanim.c` (registered in test3ds_main.c)

**Interfaces:**
- Produces: `void puppet_mouse(Pose *p, int type, uint32_t seed, uint32_t frame, int flash, bool slowed);` (all four types; replaces the old signature; `test_mouse_anim` passes `false` for slowed and keeps its assertions).
  ```c
  typedef struct { uint8_t type, col; int32_t y; uint16_t id; uint32_t start; uint8_t kind; } MouseGhost;   // kind: 0 died, 1 bit the wall
  typedef struct {
      MouseGhost ghosts[64];
      uint32_t shot[BH][BW]; int8_t shotDir[BH][BW];   // last swipe/shot per board cell
      uint32_t flinch, cheer;                           // whole-board reactions (Task 9)
  } NightAnim;
  void nightanim_reset(NightAnim *a);
  void nightanim_events(NightAnim *a, const Game *g, const CEvent *ev, int n, uint32_t frame, bool tookDamage);
  #define GHOST_DIE_FRAMES 10
  #define GHOST_BITE_FRAMES 10
  ```
  `Session` gains `NightAnim night;` fed from `frameEvents` each frame; fieldview's shot timing reads `night.shot`.
- Designs: Shrew: smaller (0.8x), brown, long pointy nose, twitchy walk (period 10 frames plus a 1-frame hitch every 7 steps by seed). Rat: bigger (1.15x), grey with a dented helmet and shoulder plate (part `ARMOR`, glint every 3 s by seed), heavy walk (period 22, body dy 1.2 px bounce). Rat King: 1.4x, purple cape, gold crown (part `CROWN`, bobs 1 px on each stomp), stomp walk (period 28, body dy 2 px). Slowed (`Enemy.slowed`): frost 1 and a shiver (dx ±0.4 px at 15 Hz). Died (`CE_DIED`): a ghost that squashes flat (sy 1→0.2) and fades over 10 frames. Bit the wall (`CE_BASEHIT`): a ghost that lunges up 3 px and fades over 10 frames. The ghost pool reuses the oldest slot when full.

- [ ] **Step 1: Write the failing tests:** `test_mouse_types` (each type's legs move at its own period; slowed gives frost 1; Rat King crown dy changes over a stomp), `test_nightanim_ghosts` (a CE_DIED adds a died ghost for GHOST_DIE_FRAMES; 300 deaths in one frame keep 64 ghosts, the newest kept), `test_nightanim_shots` (a CE_SHOT from (x,y) to a lane right of x sets shot[y][x] = frame and shotDir 1).
- [ ] **Step 2:** Fails. **Step 3:** Implement; fieldview draws ghosts after living mice, before shots.
- [ ] **Step 4:** Preview by eye; tests pass; build; emulator night with `set:mice`, `set:boss`, `set:crowd`.
- [ ] **Step 5:** Commit "3DS art: Shrew, Rat and Rat King; slowed, dying and biting mice".

### Task 9: Cat reactions

**Files:** Modify `nightanim.c`, `puppet.c`, `fieldview.c`. Test: `tests/test_nightanim.c`, `tests/test_rig.c`.

Design: glance (full idle only): at night each cat's EYES shift up to 1 px toward the nearest living mouse in its column (`lookY` -1 above, 1 below, 0 none). Flinch (both modes): a `CE_BASEHIT` makes every cat squash (sy 0.9) and shut its eyes for 8 frames. Cheer (both modes): `CE_NIGHT_OVER` after a night with no damage makes every cat hop (body dy -3 px, two hops over 30 frames, eyes shut happy), staggered by tile id.

- [ ] **Step 1:** Failing tests `test_reactions` (a base hit sets `flinch`; night over with tookDamage false sets `cheer`, with true leaves it 0; puppet_tile with lookY 1 moves EYES dy > 0 only when fullIdle).
- [ ] **Steps 2-5:** As Task 4. Commit "3DS: cats glance, flinch and cheer".

### Task 10: Scenery, the guide, and tiles behind windows

**Files:** Create `tools/asset-generator/Sources/Art3DS/Scenery.swift`. Modify `main.swift` (the `field` sheet keeps only what is still drawn: rug, sea, shore, stone/side, wall, shots, cursor; old cat, raw, berg and mouse placeholders go), `3ds/source/fieldview.c`, `ui` sheet's `ui_guide`. Test: emulator screenshots.

Design: new rug (two warm checks), wall strip with window and door variants (stone with moss, a round-topped window, a wooden door), shore (sand and pebbles), sea (two frames, soft waves), and side scenery left and right of the board (88 px strips: a cosy cattery: a cat tree and lantern on the left, a yarn basket and bookshelf on the right), all static. The guide (Captain Whiskers, the bottom screen's tips) redrawn in the new style at 64 px. Tiles behind a window or door are drawn at full size and clipped to the wall strip with the GPU scissor (`C2D_Flush` then `C3D_SetScissor` in the top screen's rotated framebuffer coordinates: a screen rect (x, y, w, h) is `GPU_SCISSOR_NORMAL, 240 - (y + h), 400 - (x + w), 240 - y, 400 - x`; check the result in a screenshot and fix the mapping if it shows elsewhere), then `GPU_SCISSOR_DISABLE`.

- [ ] **Step 1:** Draw; `make art3ds`; preview by eye.
- [ ] **Step 2:** fieldview uses the new strips; window tiles clipped; build.
- [ ] **Step 3:** Emulator screenshots of a day with a window and a door showing a cat behind each, and a night: nothing spills below the wall strip.
- [ ] **Step 4:** `make test3ds` passes. Commit "3DS art: scenery, the guide, tiles behind windows".

### Task 11: Gallery, crowd check, milestone build

**Files:** Modify `3ds/source/fieldview.c` (`fieldview_draw_sample` becomes the gallery), `3ds/source/session.c` (sample input), `3ds/source/menus.c` (its bottom text), `3ds/tools/sample.txt`. Create `3ds/tools/m2_run.txt`.

Gallery (SELECT on the title, as now): LEFT/RIGHT page through Tower, Gun, Archer, Ice, Chests + raw tiles, Icebergs, Mice. Each page shows the family I-IV at twice game size swiping or acting in turn, and a game-size row of everything on that page. A replays the merge pop (chests: opening), L switches idle, R the crowd: 240 mice of all four types plus 2 Rat Kings walking, with CPU and GPU frame times on the bottom screen.

- [ ] **Step 1:** Implement the pages.
- [ ] **Step 2:** `3ds/tools/m2_run.txt`: every gallery page, the crowd, a day with moves and a merge, a night at 4x with `set:crowd`, dawn. Run it; check every screenshot by eye against the Review Focus (readability at game size: level III vs IV, Mouse vs Shrew vs Rat).
- [ ] **Step 3:** The crowd page in the emulator shows CPU under 12 ms (headroom for the console's slower SD and the milestone 3 effects); if not, cut per-part work first (skip `rig_solve` trig for unturned parts, share one walk pose per mouse type per frame).
- [ ] **Step 4:** `make test`, `make test3ds`, `3ds/tools/build.sh`, `m1_run.txt` all pass. Write the console checklist into the final message: gallery pages, idle switch, crowd frame times (the owner sends back the CPU/GPU numbers), a day with merges, a night at 4x.
- [ ] **Step 5:** Commit "3DS: gallery of every puppet; milestone 2 run".
