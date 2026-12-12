# 3DS Milestone 3: Effects Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add the effects layer to the 3DS port: particles, flipbooks, shot effects, lighting, screen shake, event weather and the action effects, plus the milestone 2 leftovers.

**Architecture:** A platform-free effects core (`fx.c`: particle pool with a give-way order, flipbook instances, shake; `light.c`: day/dusk/night curve; `weather.c`: per-event emitters and lightning) lives in `Session` and is fed from what already exists: the move player (`boardanim`), the night layer (`nightanim`) and the frame's combat events, all in `fxfeed.c`. `fxview.c` draws it with citro2d from a new `fx` sprite sheet that the art tool draws in `Effects.swift`. Rules (`source/game.c`) are untouched.

**Tech Stack:** C99, libctru + citro2d/citro3d (devkitPro 3DS), tex3ds, Swift (tools/asset-generator, Art3DS), host tests via `make test3ds`, Azahar emulator scripts.

**Spec:** `docs/superpowers/specs/2026-12-05-3ds-milestone-3-effects-design.md` (parent: `docs/superpowers/specs/2026-12-03-3ds-port-design.md`).

## Global Constraints

- **No git writes (owner's instruction):** no commits, no new branch, no merge, no push, no stash, no `git add`. All work stays uncommitted in the working tree on `3ds-milestone-2` (`cd1cc1b`). Every task ends by saving its snapshot with `bash .superpowers/m3/snap.sh <N>` (written by the controller before Task 1): it records the task's patch for review and undo.
- 3DS only. Never touch `../Holdfast` or `../HoldfastCore`. The art tool's `Sources/HoldfastCore` and `Sources/HoldfastArt` are read-only; new Swift goes in `tools/asset-generator/Sources/Art3DS`.
- `source/game.c` / `game.h` are not changed; `make` and `make test` stay green (GBA ROM unchanged).
- Build with `3ds/tools/build.sh` and `3ds/tools/build.sh script` (never devkitPro make directly: the path has spaces); host tests `make test3ds`; art `make art3ds` (`ART3DS_PREVIEW=<absolute png>` for a preview sheet). Builds warning-free.
- Emulator: `3ds/tools/emu_run.sh --fresh <script> <outdir>`; the first launch often times out: retry up to 3 times, then report the check as deferred.
- Look: soft edges, ink outlines, 2x art drawn at 0.5, the same style as the puppets (`Pen.shade`, `Pen.limb`).
- Anti-goals, verbatim: "Animation that hurts readability"; "Slowdown at night"; "A board that moves in lockstep"; "Anything copied". No effect hides what a tile is, its family or level, or which lane a mouse is in for longer than about a quarter second (15 frames); Fog is the exception and hides exactly what the rules hide.
- Give-way order when the particle pool is full, first to go → last: weather particles, decorative particles, flipbooks, glows. Shots, mice and cats are never cut.
- `FX_CAP` (one constant in `fx.h`, initial value 1536) is the particle limit; it is the only knob for trimming after the owner's console run.
- Idle: `Session.idleFull` off (the default) also turns off ambient effects (fireflies, glints, shimmer, lantern flicker); effects caused by events always play.
- Flashes: lightning brightness ≤ 0.35 white overlay, at most one flash per 120 frames; the Rat King burst flash ≤ 0.5.
- Screen shake moves only the top-screen field and scenery, never the bottom screen; amplitude ≤ 4 px.
- Lighting: dusk → night takes 90 frames (1.5 s), dawn 45 frames.
- Frame time: worst case (240-mouse night at 4x, Storm or Festival, a Rat King burst) under 14 ms CPU on the emulator readout; if missed, lower `FX_CAP` / weather particle counts until it passes.
- Event visuals show day and night; by day at most half the night's particle rate, and drawn behind the tiles or at ≤ 0.25 alpha over them.

## Review Focus

1. A 4x night where dozens of mice die in one frame (four game steps of events) — the pool stays at `FX_CAP`, nothing crashes, poofs of the newest deaths still show (Task 1 test `test_fx_flood`, Task 5 test `test_fxfeed_4x_deaths`).
2. Leaving a state with effects running — new game, Continue, title, gallery, night start, dawn — no rain on the title screen, no shake carrying into the next screen (Task 3 test `test_fx_reset_on_screen_change`).
3. An event that ends at dawn or changes for a new week — its weather stops spawning and the particles already falling finish their life instead of vanishing (Task 8 test `test_weather_event_ends`).
4. `idleFull` off — ambient effects never spawn, event effects still do (Task 8 test `test_weather_idle_off`, Task 7 test `test_light_glow_idle`).
5. Fog — the fog layer's strength follows `game_preview_hidden` and the night's hidden rows, not a guess (Task 8 test `test_weather_fog_matches_rules`).

---

### Task 1: Effects core (`fx.c`)

**Files:**
- Create: `3ds/source/fx.h`, `3ds/source/fx.c`, `tests/test_fx.c`
- Modify: `Makefile` (test3ds line: add `3ds/source/fx.c tests/test_fx.c`), `tests/test3ds_main.c` (call `test_fx()`)

**Interfaces:**
- Produces (fx.h):
```c
#define FX_CAP 1536
#define FX_FLIPS 64
enum { FXP_SPARK, FXP_DUST, FXP_COIN, FXP_SNOW, FXP_CONFETTI, FXP_RAIN, FXP_FIREFLY, FXP_LEAF, FXP_GLOW, FXP_STAR, FXP_HEART, FXP_COUNT };
enum { FXPRIO_WEATHER, FXPRIO_DECOR, FXPRIO_FLIP, FXPRIO_GLOW };       // gives way first → last
enum { FXF_POOF, FXF_SPLASH, FXF_MERGE, FXF_CHEST, FXF_DUST, FXF_COUNT };
typedef struct { float x, y, vx, vy, ax, ay, rot, vrot, s0, s1, a0, a1; uint32_t start; uint16_t life; uint8_t kind, prio, add; uint32_t color; } Particle;
typedef struct { float x, y, scale, rot; uint32_t start; uint8_t kind, frames, frameLen, live; uint32_t tint; } Flip;
typedef struct { Particle p[FX_CAP]; int n; Flip f[FX_FLIPS]; float shakeAmp; uint32_t shakeStart; uint16_t shakeLen; } Fx;
uint32_t fx_hash(uint32_t x);                                    // integer hash for seeds (same as rig.c's if one exists)
float fx_rand(uint32_t *seed);                                   // 0..1, advances seed
void fx_reset(Fx *fx);
Particle *fx_spawn(Fx *fx, uint8_t kind, uint8_t prio, uint32_t frame);   // NULL only if full of equal-or-higher prio
void fx_burst(Fx *fx, uint8_t kind, uint8_t prio, int count, float x, float y, float speed, uint32_t seed, uint32_t frame);
Flip *fx_flip(Fx *fx, uint8_t kind, float x, float y, uint32_t frame, uint32_t seed);   // frames/frameLen from a per-kind table
int  fx_flip_frame(const Flip *f, uint32_t frame);              // -1 once finished
void fx_step(Fx *fx, uint32_t frame);                            // integrate one frame, drop expired, compact
void fx_shake(Fx *fx, float amp, int frames, uint32_t frame);    // keeps the stronger of current and new; amp clamped to 4
void fx_shake_offset(const Fx *fx, uint32_t frame, float *dx, float *dy);   // decays to 0 over its length
```

- [ ] **Step 1: Write the failing tests** in `tests/test_fx.c`, `void test_fx(void)`:
  - `test_fx_burst_deterministic`: two bursts with the same seed give identical particle positions after 10 `fx_step`s; different seeds differ.
  - `test_fx_flood` (Review Focus 1): spawn 5000 `FXPRIO_DECOR` then 100 `FXPRIO_GLOW` in one frame → `fx->n == FX_CAP`, all 100 glows present; then 100 `FXPRIO_WEATHER` into a pool full of DECOR → every call returns NULL.
  - `test_fx_give_way`: pool full of WEATHER, spawn DECOR → a WEATHER particle (the oldest) is replaced.
  - `test_fx_expire`: a particle with life 10 is gone after 10 steps; `fx->n` drops.
  - `test_fx_flip_frames`: a flip's `fx_flip_frame` counts 0..frames-1 at frameLen each, then -1; the 65th live flip replaces the oldest.
  - `test_fx_shake`: amp 9 is clamped to 4; offset magnitude ≤ amp, 0 after shakeLen frames; a weaker shake during a stronger one doesn't lower it.
- [ ] **Step 2:** `make test3ds` → fails to link (`fx.c` missing).
- [ ] **Step 3:** Implement `fx.c`. Eviction: lowest `prio` first, oldest `start` among those. Shake offset: deterministic from frame (no global rand).
- [ ] **Step 4:** `make test3ds` → all pass; `make test` passes.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 1`

### Task 2: Effect art and drawing (`Effects.swift`, `fxview.c`)

**Files:**
- Create: `tools/asset-generator/Sources/Art3DS/Effects.swift`, `3ds/source/fxview.h`, `3ds/source/fxview.c`
- Modify: `tools/asset-generator/Sources/Art3DS/main.swift` (write the `fx` sheet and `fx.t3s`; preview), `3ds/gfx/` (generated `fx/`, `fx.t3s`), `3ds/source/app.c` (init/exit), the 3DS build's file list if it is explicit

**Interfaces:**
- Consumes: `Fx`, `Particle`, `Flip`, kinds from Task 1.
- Produces (fxview.h):
```c
void fxview_init(void);                                  // loads romfs:/gfx/fx.t3x; after romfsInit and C2D_Init
void fxview_exit(void);
void fxview_draw_particles(const Fx *fx, uint32_t frame, float dx, float dy, uint8_t minPrio, uint8_t maxPrio);
void fxview_draw_flips(const Fx *fx, uint32_t frame, float dx, float dy);
void fxview_overlay(uint32_t color, float alpha);         // full top-screen rect (flashes, tints)
```
- Sprite names in the fx sheet (become `fx_fx_<name>_idx`): one per `FXP_*` kind (`spark, dust, coin, snow, confetti, rain, firefly, leaf, glow, star, heart`), and flipbook frames `poof_0..5`, `splash_0..5`, `merge_0..4`, `chest_0..5`, `dust_0..4`; plus `ring` (Tower pulse), `muzzle` (Gun flash), `crack` (Earthquake), `moon`, `fog`, `lantern`, `banner` (layers for Tasks 6–8).

- [ ] **Step 1:** Draw them in `Effects.swift` in the puppets' style (soft, ink-outlined poof cloud and splash crown; white-gold merge star burst; coin burst; dust puff), white where they get tinted (spark, glow, confetti). `make art3ds` with `ART3DS_PREVIEW=<Holdfast folder>/art-m3-fx-preview.png`; look at the preview.
- [ ] **Step 2:** Implement `fxview.c`: particles drawn with rotation, size `s0→s1` and alpha `a0→a1` over life; `add` particles with additive blending (citro3d `C3D_AlphaBlend` add, restored after); flips by frame index.
- [ ] **Step 3:** `3ds/tools/build.sh` and `build.sh script` warning-free; `make test3ds`, `make test` pass.
- [ ] **Step 4:** `bash .superpowers/m3/snap.sh 2`

### Task 3: The effects sample — merge, mouse poof, Storm

**Files:**
- Create: `3ds/source/fxfeed.h`, `3ds/source/fxfeed.c`, `3ds/source/weather.h`, `3ds/source/weather.c`, `tests/test_fxfeed.c`, `tests/test_weather.c`, `3ds/tools/m3_sample.txt`
- Modify: `3ds/source/session.h` (`Fx fx; Weather weather;` in `Session`), `3ds/source/session.c` (reset and feed calls), `3ds/source/fieldview.c` (draw calls, shake offset), `Makefile`, `tests/test3ds_main.c`

**Interfaces:**
- Consumes: Task 1 API, Task 2 drawing, `BoardAnim` (`movers`, `pops`, `boardanim_pop_frame`), `NightAnim.ghosts`, `Session.frameEvents`.
- Produces:
```c
// fxfeed.h — turns what the game already reports into effects. Called by session_frame after boardanim/nightanim.
void fxfeed_reset(Fx *fx, Weather *w);                     // new game, Continue, title, gallery, night start, dawn
void fxfeed_day(Fx *fx, const BoardAnim *a, uint32_t frame);   // effects for movers/pops that start on `frame`
void fxfeed_night(Fx *fx, const Game *g, const CEvent *ev, int n, uint32_t frame);
// weather.h
typedef struct { uint8_t event; uint32_t nextFlash, flashStart; uint32_t seed; } Weather;
void weather_step(Weather *w, Fx *fx, const Game *g, bool night, bool idleFull, uint32_t frame);
float weather_flash(const Weather *w, uint32_t frame);       // 0..0.35 white overlay alpha
```
- Merge: at the pop frame of a merged piece, `FXF_MERGE` flip at the cell centre and a spark burst (DECOR); the piece's level stars appear one by one, 6 frames apart (a `PuppetTimes`/pose detail in `puppet.c`: stars hidden until `pop + 6*i`).
- Poof: each `CE_DIED` → `FXF_POOF` at the mouse (cell x of its lane, y from `ey`) + 6 DUST particles.
- Storm (`EVT_STORM`): rain particles (WEATHER prio, ~40 live at night, ~20 by day, slanted), lightning flash at most every 120 frames, ≤ 0.35 alpha.

- [ ] **Step 1: Failing tests**
  - `test_fxfeed_merge`: a BoardAnim with a pop at frame 100 → after `fxfeed_day(..., 100)` one `FXF_MERGE` flip is live; calling it again at frame 100 adds none (no double trigger).
  - `test_fxfeed_poof`: 3 `CE_DIED` events → 3 poof flips.
  - `test_weather_storm_rain`: Storm night, 300 frames of `weather_step` + `fx_step` → live rain count between 20 and 60; by day ≤ half the night count.
  - `test_weather_flash_gap`: over 1200 frames no two flash starts closer than 120 frames; `weather_flash` never > 0.35.
  - `test_fx_reset_on_screen_change` (Review Focus 2): in `test_session.c` style, run a Storm night with deaths, then `session_title` → `s.fx.n == 0`, shake offset 0; same for `session_new_game` and night start.
- [ ] **Step 2:** `make test3ds` → fails.
- [ ] **Step 3:** Implement `fxfeed.c`, `weather.c` (Storm only for now; other events return without spawning), session wiring (`fx_step` once per frame), fieldview: shake offset applied to everything drawn on the top screen, particles drawn after tiles and mice in prio order, flashes last.
- [ ] **Step 4:** `make test3ds`, `make test`, both builds pass.
- [ ] **Step 5:** `3ds/tools/m3_sample.txt`: a day with a merge (shots mid-flash and after the stars), a Storm night with deaths (poofs, rain, one lightning flash). Run it; check the shots by eye; copy the best to `<Holdfast folder>/art-m3-sample-*.png`.
- [ ] **Step 6:** `bash .superpowers/m3/snap.sh 3`

### Task 4: Day actions and milestone 2 leftovers

**Files:**
- Modify: `3ds/source/fxfeed.c`, `3ds/source/boardanim.c/h`, `3ds/source/fieldview.c`, `3ds/source/session.c`, `tests/test_fxfeed.c`, `tests/test_boardanim.c`

**Interfaces:**
- Consumes: Tasks 1–3.
- Produces: `float boardanim_mover_spin(const Mover *m, int phaseT)` (radians; nonzero only for tossed movers, `ease == 2`), and `boardanim_mover_alpha` fading tossed movers too; `void boardanim_start_drop(BoardAnim *a, const Game *g, uint32_t frame)` (the new-game board drops in, columns staggered); `Session.undoBlur` (frame the undo rewind blur started).
- Behaviour:
  - Chest open: lid flips (exists) + `FXF_CHEST` + 8 COIN particles that fly up then toward the bottom of the top screen at the moves counter's side (x 200, y 240) as the cue.
  - Bonus moves (`EV_BONUS` kind 0/1): a spark burst at the cell.
  - Toss: spins (≥ 1 turn over the flight) and fades; landing in the sea (`WATER_ROW`/screen bottom) → `FXF_SPLASH`; a Yarn tossed into the wall (heal, style 1) → a HEART particle popping up at the wall slot.
  - Push (`EV_SWAP` of a pushed tile): ease-out slide and a squash on arrival (sy 0.85 for 6 frames).
  - Undo: a 10-frame rewind blur — the board drawn twice, offset 2 px, at 0.4 alpha, fading out.
  - New game: board drops in from above, columns 3 frames apart, using fall ease.

- [ ] **Step 1: Failing tests:** `test_boardanim_toss_spin_fade` (spin 0 at t 0, ≥ 2π at the end; alpha 1 → ≤ 0.1); `test_boardanim_drop` (every cell has a mover; delays strictly increase by column; all land); `test_fxfeed_chest_coins` (chest mover start → 1 `FXF_CHEST` and 8 COIN); `test_fxfeed_toss_splash` (a toss into the sea → a splash at its end frame, once).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** `make test3ds`, `make test`, both builds pass.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 4`

### Task 5: Night effects

**Files:**
- Modify: `3ds/source/fxfeed.c`, `3ds/source/fieldview.c`, `3ds/source/puppet.c` (ice puff fade), `tests/test_fxfeed.c`, `tests/test_rig.c`

**Interfaces:**
- Consumes: Tasks 1–3; `CE_BASEHIT`, `CE_BURST`, `E_BOSS`.
- Behaviour:
  - Wall bite (`CE_BASEHIT`): `FXF_DUST` at the wall above the lane + 4 DUST falling + shake 2 px / 8 frames.
  - Rat King step: shake 1 px / 4 frames on each footfall of its walk cycle (from `puppet_mouse`'s cycle phase for `E_BOSS`).
  - Rat King burst (`CE_BURST`): white overlay flash ≤ 0.5 fading over 12 frames + shake 4 px / 20 frames + spark burst.
  - Red lane warning on day 7 (day before the Rat King's night, as `draw_boss_arrow` already decides): the boss lane tinted red at 0.15 alpha, pulsing slowly, in both idle modes (it is game information).
  - Ice puff: alpha fades to 0 over its last 4 frames instead of cutting.
  - Mice flash white when hit: already in `puppet_mouse` — verify, no change.

- [ ] **Step 1: Failing tests:** `test_fxfeed_basehit_shake`, `test_fxfeed_burst_flash` (flash alpha ≤ 0.5 and 0 after 12 frames), `test_fxfeed_4x_deaths` (Review Focus 1: 4 × MAX_CEVENTS `CE_DIED` in one call → `fx.n ≤ FX_CAP`, newest poof live), `test_puppet_ice_puff_fades` (puff alpha monotonic down to 0 at its end, no step > 0.15).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and builds pass.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 5`

### Task 6: Shot effects

**Files:**
- Modify: `3ds/source/fxfeed.c`, `3ds/source/fieldview.c` (shots section), `tests/test_fxfeed.c`

**Interfaces:**
- Consumes: `CE_SHOT` (kind = family, value = target lane), `NightAnim.shot`/`shotDir`.
- Behaviour: every projectile leaves a short trail (3–5 fading copies or SPARK particles, DECOR) and an impact burst where it lands (SPARK ×5); Tower Cat: `ring` pulse expanding from the cat over 10 frames; Gun Cat: `muzzle` flash at the gun for 3 frames (GLOW prio, additive); Archer Cat: arrow trail; Ice Cat: 4 SNOW particles from the puff.

- [ ] **Step 1: Failing tests:** `test_fxfeed_shot_kinds` (one `CE_SHOT` per family → the expected effect type is spawned, e.g. Gun → an additive GLOW particle; Ice → 4 SNOW); `test_fxfeed_shot_rate` (a cat firing every 10 frames for 600 frames keeps its live trail particles ≤ 20).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and builds pass.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 6`

### Task 7: Lighting

**Files:**
- Create: `3ds/source/light.h`, `3ds/source/light.c`, `tests/test_light.c`
- Modify: `3ds/source/session.h/.c` (`Light light;`, set on night start and dawn), `3ds/source/fieldview.c` (replace step 13's fixed night tint), `Makefile`, `tests/test3ds_main.c`

**Interfaces:**
- Produces:
```c
typedef struct { uint8_t night; uint32_t since; } Light;          // target state and the frame it changed
void  light_set(Light *l, bool night, uint32_t frame);             // no-op if already in that state
float light_level(const Light *l, uint32_t frame);                 // 0 day … 1 night; 90 frames to night, 45 to day
uint32_t light_tint(float level);                                  // the overlay colour at that level (night = the M2 tint 40,50,120 alpha 90; dusk passes through a warm orange)
```
- Glows at night (GLOW prio, additive): each lantern (side scenery lantern, wall lanterns) a soft glow with a slow flicker (flicker only with `idleFull`); a cat that fired in the last 20 frames a small glow in its family colour.

- [ ] **Step 1: Failing tests:** `test_light_curve` (0 at the change frame, 1 at +90 to night, 0 at +45 to day, monotonic); `test_light_mid_switch` (switching back mid-dusk starts from the current level, no jump > 0.05 per frame); `test_light_glow_idle` (Review Focus 4: idleFull off → lantern glow alpha constant across frames; on → varies).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and builds pass.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 7`

### Task 8: Every event's look, and ambient effects

**Files:**
- Modify: `3ds/source/weather.c/h`, `3ds/source/fieldview.c`, `tests/test_weather.c`

**Interfaces:**
- Consumes: Task 3's `Weather`, Task 1, Task 7 (`Light` for the Full Moon's blue).
- Produces: `float weather_fog(const Weather *w, const Game *g, int row, bool night)` (0..1 fog strength per board row) and `float weather_moon(const Weather *w, uint32_t frame)` (0..1 moon/blue light).
- Looks (night rate; day at most half, drawn behind tiles or ≤ 0.25 alpha over them):
  - Fog: drifting `fog` layers, strength from `weather_fog` (rows the rules hide: `game_preview_hidden` by day, the night's hidden mice rows at night).
  - Heatwave: shimmer (a wavy offset of the sea/scenery layer, `idleFull` independent since it is the event).
  - Storm: Task 3.
  - Cold Snap: snow (WEATHER).
  - Full Moon: `moon` sprite top-right of the field, blue light added to the night tint.
  - Tailwind: LEAF particles blowing across.
  - Bounty Week: coin glints (`star` twinkles) on chests and coins.
  - Swarm Season / Iron Season / Rat Mob: a `banner` prop on the wall with the event's colour.
  - Earthquake: `crack` decals on the rug while the event runs; the shuffle shakes 3 px for its length.
  - Festival: wall `lantern`s and CONFETTI at night start and dawn.
  - Ambient with `idleFull` only: fireflies at night near the scenery strips; chest glints.

- [ ] **Step 1: Failing tests:** `test_weather_each_event` (for every `EVT_*` from `EVT_FOG` to `EVT_FESTIVAL`, 300 night frames spawn or show something: particles, fog > 0, moon > 0, or a prop flag); `test_weather_event_ends` (Review Focus 3: event switches to `EVT_NONE` → no new spawns, live particles still decrease one by one by life, not all at once); `test_weather_idle_off` (Review Focus 4: `idleFull` off → no FIREFLY ever; Storm rain still spawns); `test_weather_fog_matches_rules` (Review Focus 5: fog > 0 exactly on the rows the rules hide; 0 without Fog).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and builds pass.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 8`

### Task 9: Effects gallery page, milestone run, frame-time check

**Files:**
- Modify: `3ds/source/session.h/.c` (a new last gallery page `SAMPLE_PAGE_FX`; on it A plays the next effect, UP/DOWN pick the event weather), `3ds/source/fieldview.c` (draw the page), `3ds/source/menus.c` (its bottom text), `tests/test_session.c` (page count +1)
- Create: `3ds/tools/m3_run.txt`

**Interfaces:** Consumes everything above. `SAMPLE_PAGES` grows by one; `test_gallery_pages` updated.

- [ ] **Step 1:** Gallery effects page: A plays the next action effect (merge, chest, toss + splash, heart pop, undo blur, poof, bite, Rat King burst, each shot family); UP/DOWN cycle the event weather (none → each event); the bottom screen names what is showing.
- [ ] **Step 2:** `3ds/tools/m3_run.txt`: the effects page for every effect and event; a day with a merge, chest, toss, push and undo; dusk mid-transition; a 4x crowd night under Storm and one under Festival with a Rat King burst (`set:crowd` plus whatever tokens exist for event and boss); dawn. Run it (≤ 3 tries); check every shot by eye against the readability anti-goal and the Review Focus.
- [ ] **Step 3:** Read CPU on the crowd page and the 4x Storm/Festival nights: under 14 ms. If not, lower `FX_CAP` and weather rates, re-run, record the numbers.
- [ ] **Step 4:** `make test`, `make test3ds`, both builds, `m1_run.txt` and `m2_run.txt` still run. Write the console checklist (effects page, a merge, a toss into the sea, a 4x Storm night with a Rat King, frame times to send back) into the report.
- [ ] **Step 5:** `bash .superpowers/m3/snap.sh 9`
