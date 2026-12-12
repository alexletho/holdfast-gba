# Holdfast 3DS milestone 4: menus, audio and polish — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Finish the 3DS port as a complete game: the GBA's music and sound through a software mixer, the current menus dressed in the dashboard's look with touch buttons, a title logo over a living scene, the guide's tips ported from the GBA, floating feedback over the field, and a stress build that writes frame times to the SD card.

**Architecture:** A platform-free synth (`synth.c`: the GBA's sound-effect voices and music sequencer, mixed to 16-bit stereo) is host-tested; a thin NDSP layer (`audio.c`) runs it on a thread on the second core. The coach (tips) is ported into the session as logic and drawn by the menus/dashboard code; the title and guide art come from the art tool. A `-DSTRESS` build reuses the script machinery to drive a worst-case night and write `stress.txt`.

**Tech Stack:** C99, libctru (NDSP, threads, APT), citro2d; Swift (Art3DS) for art; host tests via `make test3ds`; Azahar emulator via `3ds/tools/emu_run.sh`.

**Spec:** `docs/superpowers/specs/2026-12-06-3ds-milestone-4-menus-audio-design.md` (parent: `docs/superpowers/specs/2026-12-03-3ds-port-design.md`).

## Global Constraints

- **No git writes (owner's instruction):** no commits, no new branch, no merge, no push, no stash, no `git add`. Everything stays uncommitted on `3ds-milestone-2` (`cd1cc1b`) on top of milestone 3. Each task ends with `bash .superpowers/m4/snap.sh <N>` (task 1 diffs against milestone 3's final state).
- 3DS only. Never touch `../Holdfast` or `../HoldfastCore`. The art tool's `Sources/HoldfastCore` and `Sources/HoldfastArt` are read-only; new Swift goes in `tools/asset-generator/Sources/Art3DS`.
- `source/game.c` / `game.h` and every file under `source/` are not changed; `make` and `make test` stay green (GBA ROM unchanged).
- Build with `3ds/tools/build.sh` and `3ds/tools/build.sh script` (never devkitPro make directly: the path has spaces); host tests `make test3ds`; art `make art3ds`. Builds warning-free.
- Emulator: `3ds/tools/emu_run.sh --fresh <script> <outdir>` (`EMU_WAIT_TENTHS` for long runs); the first launch often times out: retry up to 3 times, then report the check as deferred. Scripts need `A w45` after New Game.
- Target console: New 2DS XL (New 3DS family). The 14 ms CPU frame budget from milestone 3 holds with music and sound playing.
- Same sounds and tunes as the GBA (`source/music.c`, `source/sfx.c`): same notes, voices, envelopes, slides, vibrato, echo and priorities; only cleaner (higher sample rate, stereo). No new sounds.
- Menus keep the GBA's choices, order and wording; only the look and touch input are new. Touch buttons duplicate the keys.
- Tips behave as on the GBA: modal, same moments, A (or B) skips typing / goes to the next, SELECT turns tips off; event announcements always show even with tips off. The bubble is on the bottom screen; the spotlight is on the top-screen field.
- Sound and music settings interact as on the GBA: music plays only when neither sound nor music is off (`music_settings`, `source/main.c:1469`); songs as `source/main.c:1885` (title: day; game over: none; night: Rat King song on boss days, else night; otherwise day).
- Art: puppet style (soft edges, ink outlines, 2x art drawn at 0.5), original, nothing copied.
- Anti-goals, verbatim: "Audio that crackles, drops out or lags"; "Audio that costs frame time"; "Menus that behave differently from the GBA"; "A guide that nags"; plus the parent's "Animation that hurts readability", "Slowdown at night", "A board that moves in lockstep", "Anything copied".

## Review Focus

1. **Lid close / HOME menu / sleep mid-tune:** audio stops cleanly and resumes without a burst, a stuck note or a hang (Task 3: `test_audio_pause_resume` on the queue/synth state, plus the console checklist).
2. **Everything at once:** music plus several effects at full volume never wraps or distorts; the mix stays within int16 (Task 2: `test_synth_no_clip`).
3. **A tip queued at an awkward moment** (during the board's playback, the reward choice, game over, Continue, the night start with several enemy tips): it waits for its turn, shows once, and never eats or doubles an input (Task 5: `test_coach_waits_and_shows_once`).
4. **SELECT mid-queue:** tips off clears the queued tips but still shows a queued event announcement, as on the GBA's `coach_force` (Task 5: `test_coach_tips_off_keeps_event`).
5. **The main thread and the audio thread at once:** many sound requests in one frame, a song change and a settings toggle in the same frame never race, block the frame or drop the newest request silently (Task 3: `test_audio_queue_overflow`).

---

### Task 1: Synth core — sound effects

**Files:**
- Create: `3ds/source/synth.h`, `3ds/source/synth.c`, `3ds/source/sfx_data.c` (the GBA's note tables), `tests/test_synth.c`, `3ds/tools/check_tables.sh`
- Modify: `Makefile` (test3ds sources; run `check_tables.sh` in `test3ds`), `tests/test3ds_main.c`

**Interfaces:**
- Produces:
```c
#define SYNTH_RATE 32000                      // samples per second per channel
typedef struct Synth Synth;                   // opaque size known in synth.h (no malloc)
void synth_init(Synth *s, uint32_t rate);
void synth_sfx(Synth *s, int id);             // SFX_* from source/sfx.h; GBA priority rule
void synth_sfx_enable(Synth *s, bool on);
void synth_render(Synth *s, int16_t *out, int frames);   // interleaved stereo, frames = sample pairs; ticks the 60 Hz note clock from the sample count
```
- The voice model ports `source/sfx.c`: channel 1 and 2 square (50% duty), channel 3 wave (the soft sine-like table), channel 4 noise (GBA LFSR, `(shift << 4) | divider` pitch), per-note volume 0–15, fade 0–7, slide Hz/frame, two parts per effect on different channels, echo of part a on square 1 after `echo` frames, vibrato on long wave notes, the priority rule. Stereo: a small fixed pan per channel (builder's choice), same loudness as mono.

- [ ] **Step 1: Copy the tables.** `sfx_data.c` holds the `Note` arrays and `EFFECTS[]` verbatim from `source/sfx.c` (with a header comment naming the source). `check_tables.sh` extracts every line starting with `static const Note` or within `EFFECTS[SFX_COUNT] = {…};` from both files and fails on any difference; `make test3ds` runs it.
- [ ] **Step 2: Failing tests** in `tests/test_synth.c`: `test_synth_each_sfx` (every id 0..SFX_COUNT-1 produces non-silent output within 2 frames and is silent again within its length + echo + 60 frames); `test_synth_priority` (SFX_MATCH then SFX_SHOOT 5 frames later: the match keeps playing — its channel output matches a match-only render; SFX_SHOOT then SFX_MATCH: the match replaces it); `test_synth_pitch` (SFX_CURSOR's first note measured by zero crossings is A5 = 880 Hz ±2%); `test_synth_sfx_off` (disabled → all zeros; enabling again → sound); `test_synth_deterministic` (two renders from init give identical samples).
- [ ] **Step 3:** run `make test3ds`: fails (missing synth). **Step 4:** implement. **Step 5:** `make test3ds`, `make test` pass; `3ds/tools/build.sh` builds (synth.c is linked but not yet called).
- [ ] **Step 6:** `bash .superpowers/m4/snap.sh 1`

### Task 2: Synth core — music and the mix

**Files:**
- Create: `3ds/source/music_data.c` (the GBA's songs, `PITCH`, `SINE_ROM` verbatim)
- Modify: `3ds/source/synth.c/h`, `3ds/tools/check_tables.sh` (also checks `static const Step`, `SONGS`, `PITCH`, `SINE_ROM` against `source/music.c`), `tests/test_synth.c`

**Interfaces:**
- Produces:
```c
void synth_music(Synth *s, int song);         // MUS_* from source/music.h; fades over as music_play does (MUS_NONE fades out)
void synth_music_enable(Synth *s, bool on);   // off fades out, as music_enable
```
- Ports `source/music.c`: three tracks per song (lead, arp, bass), sine/triangle waves, pluck/lead/bass envelopes, per-track volume, `stepFrames` tempo, looping at the `{0,0}` end marker, the same fade lengths. The music and effects mix with the GBA's balance (music quieter than effects), then a soft limiter keeps the sum inside int16.

- [ ] **Step 1: Failing tests:** `test_synth_music_loops` (MUS_DAY renders non-silent for its full loop length and the sample at loop start + 1 loop equals the one at loop start, within the fade-free steady state); `test_synth_music_switch` (MUS_DAY → MUS_NIGHT fades: level falls then rises, no step larger than 1/8 of full scale between adjacent samples); `test_synth_music_off` (enable(false) → silent after the fade length; MUS_NONE likewise); `test_synth_no_clip` (Review Focus 2: MUS_KING plus SFX_BOSS_DIE, SFX_GAMEOVER and SFX_HIT on the same frame for 120 frames: no sample at ±32767 more than 0.1% of the time and no wrap — adjacent-sample jumps < 16384).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and both builds pass.
- [ ] **Step 5:** `bash .superpowers/m4/snap.sh 2`

### Task 3: Audio on the console (NDSP, thread, settings, songs)

**Files:**
- Modify: `3ds/source/audio.c/h`, `3ds/source/app.c`, `3ds/source/session.c/h`, `tests/test_session.c`
- Create: `3ds/source/audioq.c/h` (the lock-free command queue, host-testable), `tests/test_audioq.c`

**Interfaces:**
- Consumes: Tasks 1–2's `synth_*`.
- Produces:
```c
// audioq.h — single producer (main thread), single consumer (audio thread)
typedef struct { uint8_t kind, arg; } AudioCmd;   // kind: AQ_SFX, AQ_MUSIC, AQ_SFX_ON, AQ_MUSIC_ON, AQ_PAUSE, AQ_RESUME
bool audioq_push(AudioQ *q, AudioCmd c);           // false when full (caller keeps the newest: see test)
int  audioq_pop_all(AudioQ *q, AudioCmd *out, int max);
// session
int session_song(const Session *s);                // MUS_* as source/main.c:1885
// audio.h additions
void audio_settings(bool soundOn, bool musicOn);   // music plays only when both are on (music_settings)
void audio_pause(bool paused);                     // APT suspend/sleep/HOME
typedef struct { uint32_t underruns; float threadMsMax, threadMsMean; } AudioStats;
AudioStats audio_stats(void);
```
- `audio.c`: `ndspInit`, one stereo channel at `SYNTH_RATE`, 4 wave buffers of 512 frames (builder may tune), a thread on core 1 (`APT_SetAppCpuTimeLimit` as needed on New 3DS) that drains the queue, renders into the next free buffer and counts underruns (a buffer found already played out). `app.c` sends queued SFX (as today), `session_song` every frame (the synth ignores a repeat of the current song), settings when they change, and pause/resume from an `aptHook` on suspend/sleep/HOME.
- When `ndspInit` fails (no DSP firmware dump on the console or in the emulator), the game runs silently and the bottom-screen frame readout shows "no sound"; nothing crashes.

- [ ] **Step 1: Failing tests:** `test_session_song` (title → MUS_DAY; day → MUS_DAY; night on a non-boss day → MUS_NIGHT; night on a boss day → MUS_KING; game over → MUS_NONE); `test_audio_queue_overflow` (Review Focus 5: push 300 commands without popping: no crash, push reports full; after popping, the last pushed AQ_MUSIC and AQ_*_ON settings are not lost — settings and music commands are coalesced so the newest always survives); `test_audio_pause_resume` (Review Focus 1, on the synth via the queue: pause → render gives silence and does not advance the music position; resume → continues from the same position with no sample jump > 1/8 full scale).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and both builds pass.
- [ ] **Step 5: Emulator:** run `m2_run.txt` and `m3_run.txt` (no crash, frame readout unchanged within 0.5 ms with audio on); in script mode, `audio.c` also writes the first 10 s of mixer output to `sdmc:/3ds/Holdfast/audio_dump.wav` — copy it out and check it is a valid 32 kHz stereo WAV with the day tune audible (non-silent, peak < full scale). Record the audio thread time.
- [ ] **Step 6:** `bash .superpowers/m4/snap.sh 3`

### Task 4: Art — the guide and the title logo (sample first, no stop)

**Files:**
- Modify/Create in `tools/asset-generator/Sources/Art3DS/` (a guide rig and a logo drawing), `3ds/gfx/parts` / `3ds/gfx/ui` outputs, the generated rig C file, `3ds/source/puppet.c/h` (the guide's idle and talking motion)
- Test: `tests/test_rig.c` (the guide's rig is present and its parts' pivots are inside their images)

**Interfaces:**
- Produces: `RIG_GUIDE` (rig id), `void puppet_guide_pose(PuppetPose *p, uint32_t frame, bool talking, uint32_t seed)` (blink, a gentle bob; talking: mouth/head bob while text types), the `ui_logo` image (about 300×90 at 1x), drawn at 0.5 from 2x art.
- The guide keeps the GBA guide's identity (whatever `ui_guide.png` and the GBA guide art show: the character, not the pixels) redrawn in the puppet style; the logo spells "Holdfast" in an original lettering with a small cat/wall motif.

- [ ] **Step 1: Failing test:** `test_rig_guide` (the rig loads, every part's pivot lies inside its image, a talking pose differs from a quiet pose at the same frame).
- [ ] **Step 2:** fail; **Step 3:** draw the art (`make art3ds`), add the pose. **Step 4:** tests and both builds pass.
- [ ] **Step 5: Sample:** a preview sheet (`ART3DS_PREVIEW=<abs png>`) and an emulator shot of the guide idle and talking and the logo, saved for the owner. Carry straight on (no stop for sign-off).
- [ ] **Step 6:** `bash .superpowers/m4/snap.sh 4`

### Task 5: The coach (tips) — logic

**Files:**
- Create: `3ds/source/coach.c/h`, `tests/test_coach.c`
- Modify: `3ds/source/session.c/h` (the coach in the Session, its triggers, input routing while a tip shows; replace the current one-message event announcement), `Makefile`, `tests/test3ds_main.c`

**Interfaces:**
- Produces:
```c
enum { SEEN_WELCOME = 0, SEEN_DOOR = 1, SEEN_HEAL = 2, SEEN_FAMILY = 3, SEEN_ENEMY = 8, SEEN_MOVES = 12, SEEN_BLOCK = 13, COACH_EVENT = 32 };   // as source/main.c:42
typedef struct { uint8_t id; int8_t x, y; } CoachItem;
typedef struct { CoachItem q[20]; int n; bool active; CoachItem cur; int chars; char title[40], text[200]; } Coach;
void coach_once(Session *s, int bit, int x, int y);   // skipped when tips off or seen; marks seen
void coach_force(Session *s, int id);                 // event announcements: always
bool coach_frame(Session *s, const Input *in);        // true while a tip owns input; types one char a frame, SFX_TALK every 4th non-space, A/B: finish typing / next (SFX_MENU), SELECT: tips off, clear the queue except forced items, save
typedef struct { int kind; int x0, y0, x1, y1; int nCells; int8_t cx[35], cy[35]; } CoachSpot;   // kind 0 none, 1 rect in cells, 2 cell list (a cat's range)
CoachSpot coach_spot(const Session *s);
```
- Triggers and text ported from `source/main.c` (Coach section and its call sites: welcome and door at a new game, family on first build, enemy types and the first iceberg at night start, moves on first moves bonus, heal after the first damage, the first-move idle hint after 150 idle frames, events at the week's start). Text uses the same strings and number formatting as `coach_build`.
- While a tip is active, day and night input go only to the coach; the night does not advance (as the GBA: `coachActive` stops play).

- [ ] **Step 1: Failing tests:** `test_coach_new_game` (fresh save, new game → welcome then door tip, in that order, each text equal to the GBA string built by the same rules); `test_coach_waits_and_shows_once` (Review Focus 3: a family tip queued during the board's playback shows after it, input during the tip never moves the cursor, after A the same tip never shows again in this or a reloaded session); `test_coach_tips_off_keeps_event` (Review Focus 4: queue a door tip and an event; SELECT → tipsOff set, the event announcement still shows, the door tip does not); `test_coach_night_paused` (an enemy tip at night start: game_step_night is not called while it shows); `test_coach_spot` (door tip → the wall slot rect; family tip → the cat's range cells).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and both builds pass.
- [ ] **Step 5:** `bash .superpowers/m4/snap.sh 5`

### Task 6: The coach — drawing

**Files:**
- Modify: `3ds/source/menus.c` or `dash.c` (the bubble screen), `3ds/source/fieldview.c` (the spotlight), `3ds/source/dash.c` (touch buttons "Next" and "Tips off" while a tip shows)

**Interfaces:**
- Consumes: Task 4's guide rig and `puppet_guide_pose`; Task 5's `Coach`, `coach_spot`.
- Bottom screen while a tip shows: the guide puppet at the left (talking while text types), a speech bubble with the title and the typed text (the system font, wrapped), "A: next  SELECT: no tips" when typed out, touch buttons Next / Tips off. Top screen: everything outside the spotlight dimmed (black at about 0.45 alpha, inside the shaken view), the spotlit cells/rect left clear with a soft outline.

- [ ] **Step 1:** implement (render code; the hit areas of the two buttons get a test in `tests/test_dash.c`: `test_dash_coach_buttons` — a tap on each maps to the same action as A / SELECT).
- [ ] **Step 2:** tests and both builds pass.
- [ ] **Step 3: Emulator:** a fresh-save new game script (`3ds/tools/m4_coach.txt`) shooting the welcome tip mid-typing and typed out, the door tip with its spotlight, an enemy tip at night start, and an event announcement. Check by eye: text fits the bubble, the spotlight marks the right cells.
- [ ] **Step 4:** `bash .superpowers/m4/snap.sh 6`

### Task 7: Menus dressed up, and the title

**Files:**
- Modify: `3ds/source/menus.c` (every bottom screen: title menu, pause, How to Play, reward choice, placement, game over and run summary, gallery bottom), `3ds/source/dash.c` (shared panel/button/icon drawing reused by menus; touch hit areas for each menu), `3ds/source/fieldview.c` (a title mode: the living field scene without cursor or text), `tests/test_dash.c`

**Interfaces:**
- Consumes: Task 4's `ui_logo`; the dashboard's existing panel/button/icon code and `ui_heart`, `ui_moves`, `ui_sun`, `ui_moon` images.
- Produces: `void fieldview_draw_title(const Session *s)` (the field scene: the saved run's board if there is one, else a seeded demo board; cats idle per the idle setting, the sea moving, light by time of day of that board), and every menu item reachable by touch (`dash_hit` returns the same action ids as the keys).
- Each menu keeps its items, order and wording exactly; the look: the dashboard's rounded panels, its button style for each item (the selected one highlighted as the cursor), icons beside hearts/moves/day/night numbers.
- Title top screen: the logo over the title field scene; "Scores to Beat" stays (on the bottom screen if it no longer fits on top — builder's call, wording unchanged).

- [ ] **Step 1: Failing tests:** `test_dash_menu_hits` (for each menu screen, tapping the centre of each item's button yields the same action as moving the cursor there and pressing A); `test_menu_items_unchanged` (each menu's item labels equal the milestone 3 list — copy the current strings into the test before changing anything).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and both builds pass.
- [ ] **Step 5: Emulator:** `3ds/tools/m4_menus.txt` shooting each menu screen and the title; check by eye against the milestone 3 shots that wording and order are unchanged.
- [ ] **Step 6:** `bash .superpowers/m4/snap.sh 7`

### Task 8: Floating feedback on the top screen

**Files:**
- Create: `3ds/source/floattext.c/h`, `tests/test_floattext.c`
- Modify: `3ds/source/session.c` (route field messages), `3ds/source/fieldview.c` (draw inside the shaken view, after the effects, before the flash overlay), `Makefile`, `tests/test3ds_main.c`

**Interfaces:**
- Produces:
```c
typedef struct { char text[24]; float x, y; uint32_t start; uint32_t color; } FloatText;
void floattext_push(FloatTexts *f, const char *text, float x, float y, uint32_t color, uint32_t frame);   // at most 4 live; the oldest gives way
void floattext_step(FloatTexts *f, uint32_t frame);   // rise 16 px and fade over 60 frames
float floattext_alpha(const FloatText *t, uint32_t frame);
```
- Field messages (float over the field at the place they concern): the board playback's bonus texts (`s->anim.msg`, e.g. "+3 moves") at the cell, the event's name at the week's start ("Earthquake!", etc.) and the Earthquake shuffle at mid-field. All other messages stay on the bottom screen as now. Text is small, outlined for contrast, alpha ≤ 0.85 over tiles, gone within 60 frames.

- [ ] **Step 1: Failing tests:** `test_floattext_life` (alpha 0 at +60, y rises 16 px); `test_floattext_cap` (5 pushes → 4 live, the first gone); `test_session_field_messages` (a merge with a moves bonus pushes "+N moves" at the merge cell; a week start pushes the event name; an error such as "Same tile." does not float).
- [ ] **Step 2:** fail; **Step 3:** implement; **Step 4:** tests and both builds pass.
- [ ] **Step 5:** `bash .superpowers/m4/snap.sh 8`

### Task 9: Stress build, milestone run, frame-time and audio check

**Files:**
- Create: `3ds/source/stress.c/h`, `3ds/tools/m4_run.txt`
- Modify: `3ds/tools/build.sh` (a `stress` mode producing `holdfast_stress.3dsx`, `-DSTRESS`), `3ds/Makefile` if needed, `3ds/source/app.c` (`#ifdef STRESS` hooks only)

**Interfaces:**
- Consumes: everything above; the script machinery's scenario setup (`set:crowd`, `set:event:…`, `set:burst`, `set:bosslane`, …).
- Stress run (as the GBA's: day 70, a full board of level III–IV cats, tips off, music on): 20 s at each night speed (1x, 2x, 4x) under Storm, then 20 s at 4x under Festival, with a Rat King burst every 5 s and the crowd kept at 240 mice. Per phase it records frames, CPU ms (min, mean, max, 95th percentile), GPU ms (mean, max), frames over 16.7 ms, live particles (mean, max), audio underruns and audio thread ms (mean, max). It writes `sdmc:/3ds/Holdfast/stress.txt` (plain text, one phase per block, a header with the build date and FX_CAP) and then shows "Stress test done — send stress.txt" on the bottom screen.

- [ ] **Step 1: Failing test:** `test_stress_report_format` (host: the report formatter given fixed numbers produces the exact expected text, including all fields above).
- [ ] **Step 2:** fail; **Step 3:** implement stress mode; **Step 4:** tests, both normal builds and `build.sh stress` pass, warning-free; the shipped `.3dsx` contains no stress code (`arm-none-eabi-nm` on the normal `.elf` shows no `stress_` symbols).
- [ ] **Step 5:** run the stress build in the emulator; copy `stress.txt` out; all CPU maxima under 14 ms on the emulator readout. If not, lower `FX_CAP` / weather rates (never rules, mice or cats), re-run, record the numbers.
- [ ] **Step 6:** `m4_run.txt`: title with logo, every menu, a new game with the coach tips, a day with a merge (floating "+N moves" if a bonus), chest, toss, undo, an event start (floating name, announcement), a night at 4x, game over; check every shot by eye against the readability anti-goal. `m1_run.txt`, `m2_run.txt`, `m3_run.txt` still run.
- [ ] **Step 7:** write the console checklist into the report: milestone 3's checklist (effects page, merge, toss into the sea, 4x Storm night with a Rat King, lane warning, frame times) plus: sound and music on/off from the pause menu (and that music is silent when sound is off), the three songs (title/day, night, Rat King night), closing the lid mid-tune and opening it, the HOME menu and back, every menu by touch, the tips on a fresh save (delete `save.dat` first or turn tips back on), and running `holdfast_stress.3dsx` then sending `sdmc:/3ds/Holdfast/stress.txt`.
- [ ] **Step 8:** `bash .superpowers/m4/snap.sh 9`
