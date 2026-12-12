# Holdfast for 3DS, milestone 4: menus, audio and polish — design

Date: 2026-12-06. Status: draft for the owner's approval.
Parent design: `docs/superpowers/specs/2026-12-03-3ds-port-design.md` (approved). This document narrows its milestone 4 ("Menus, audio and polish. Title, How to Play, reward choice, game over, the guide's tips, music and sound mixer, and a stress-test pass."). Where the two disagree, this one wins for milestone 4 only.

## Intent and why

Milestones 1–3 made the field look and move like a real 3DS game, but everything around it is still milestone 1 scaffolding: plain text menus, a silent game, no guide, no title logo. Milestone 4 finishes the port so it can be played start to finish as a complete game: it sounds like Holdfast, the menus look like they belong with the new art, the guide teaches a new player as on the GBA, and 60 fps is measured on the console rather than assumed.

## Goals

1. **Music and sound:** the GBA's three tunes (day, night, Rat King) and its 26 sound effects, the same notes, voices and envelopes, played in stereo through the 3DS sound chip (NDSP), cleaner than the GBA. The sound and music settings work as on the GBA (music fades out when turned off, fades between songs).
2. **Menus dressed up:** every existing menu screen (title menu, pause, How to Play, reward choice, placement, game over and run summary, the gallery's bottom screen) keeps its layout, wording and buttons, and gets the dashboard's look: panels, buttons, icons (hearts, moves, sun, moon), and touch buttons that duplicate the keys.
3. **Title:** the new logo on the top screen over a living scene (the field with cats idling, the sea moving, the scenery and lighting), with the "scores to beat" list kept.
4. **The guide and its tips:** the GBA's coach ported in full: the guide character with a speech bubble on the bottom screen, the same tips at the same moments (welcome, doors and windows, each enemy type's first night, the first iceberg, the first-move hint, and the rest of the GBA's coach list), text typing out, A for next, SELECT to turn tips off, the "seen" bits saved. Event announcements always show, even with tips off, as on the GBA.
5. **Floating feedback on the top screen:** short words over the field, as the parent design says ("+3 moves", "Earthquake!" and similar), for the messages that are about something happening on the field. Other messages stay on the bottom screen.
6. **Stress build:** a separate `.3dsx` that runs a scripted worst-case night (240 mice at 4x, Storm or Festival, a Rat King burst), records frame times and writes them to `sdmc:/3ds/Holdfast/stress.txt` for the owner to send back. The shipped build is unaffected.

## Non-goals

- Redesigned menus that use the top screen (the owner chose to dress up the current menus, not redesign them).
- New tunes, extra voices, reverb or any change to the sounds themselves (a later step, per the parent design).
- Rules changes: `source/game.c` / `game.h` are not changed.
- Any change to the GBA build; a `.cia` / home-menu icon.

## Anti-goals (failure even if it works)

From the parent design, unchanged: animation that hurts readability, slowdown at night, a board that moves in lockstep, anything copied. For this milestone also:

- **Audio that crackles, drops out or lags** behind what it marks (a shot sound after the shot is gone).
- **Audio that costs frame time:** the 14 ms CPU budget from milestone 3 holds with music and the busiest sound effects playing.
- **Menus that behave differently from the GBA:** same choices, same order, same wording; only the look and touch input are new.
- **A guide that nags:** tips show once each and can be turned off (SELECT), as on the GBA.

## Constraints

- **Target console:** the owner's New 2DS XL (New 3DS family: the second CPU core and the faster clock are available). The stress file also logs audio buffer underruns and the audio thread's time, since the emulator cannot show crackle.

- **Git (owner's instruction):** no commits, no new branch, no merge, no push, no stash, no `git add`. All milestone 4 work stays uncommitted in the working tree on top of milestone 3 (branch `3ds-milestone-2`, `cd1cc1b`). Each step's diff is saved as a patch in the git-ignored `.superpowers/` folder, as in milestone 3.
- 3DS only; never touch `../Holdfast` or `../HoldfastCore`; the art tool's `Sources/HoldfastCore` and `Sources/HoldfastArt` are read-only (new Swift in `Sources/Art3DS`); `make test` stays green and the GBA ROM unchanged; build with `3ds/tools/build.sh` (and `script`), host tests with `make test3ds`, art with `make art3ds`; emulator checks with `3ds/tools/emu_run.sh`.
- **Legal:** all sound comes from our own synth (a port of `source/music.c` and `source/sfx.c`), all art from the art tool, text in the console's system font.
- **Idle setting:** "blinking only" stays the default; the title scene follows the same setting as the field.

## Approaches

| | Approach | Trade-off |
|---|---|---|
| **1 (chosen by the owner)** | **Software mixer:** port the GBA synth (music.c's three voices; sfx.c's wave, two square and noise voices with envelopes, slides, vibrato, echo and priorities) to plain C that renders stereo samples at 32 kHz on its own thread on the second CPU core, feeding NDSP buffers | Faithful to every tune and effect; about 1–2 ms of CPU off the main core; easy to extend later. |
| 2 | One NDSP channel per voice looping a short wave | Almost no CPU, but sweeps, envelopes and noise would not match the GBA. |
| 3 | Pre-rendered sound files | Simplest playback, but large files and loses the synth the parent design calls for. |

Menus: the owner chose **dressing up the current menus** over redesigning them as full two-screen screens.

## The design

- **Audio module** in `3ds/source`, split like the rest: a platform-free synth/mixer core (song sequencer, sound-effect voices, mixing to 16-bit stereo) that `make test3ds` can test on the host, and a thin NDSP layer (buffers, thread on the second core, start/stop). The existing `audio.h` calls (`audio_sfx`, `audio_music`) stay the interface the game already uses. Sound and music settings are honoured as on the GBA, including how they interact (`music_settings` in `source/main.c`).
- **Sound effect priorities** as on the GBA: a playing effect is only interrupted by one of equal or higher priority, so shots never cut a jingle.
- **Art (art tool, puppet style):** the guide as a puppet (blinks, talking bob while text types out), the title logo, and the menu panels/buttons reuse the dashboard's UI art. As in milestone 3, the guide and logo start with a sample shown as emulator screenshots, and the work carries straight on without waiting for sign-off (owner's choice in milestone 3, assumed to hold; rejecting the look later means redrawing those two).
- **Coach port:** the GBA's coach list and trigger points (`source/main.c`, "Coach") moved into the session as data and logic, drawn by the menus/dashboard code. Text comes from `source/texts.c` / the GBA strings.
- **How a tip behaves (builder's call, recorded here):** exactly as on the GBA. A tip is modal: it shows at the same moments as on the GBA (including the enemy tips at night start), pauses play until A (or SELECT for tips off), and takes over the bottom screen with the guide and its bubble, with the dashboard's touch buttons replaced by "Next" and "Tips off". The GBA's spotlight survives: the cell, wall slot or cells the tip is about are highlighted on the top-screen field (the rest dimmed) while the tip shows. Since the bubble is always on the bottom screen, the GBA's moving of the box above or below the cell is not needed.
- **Floating feedback:** a small top-screen text layer inside the shaken view, fading and rising over about a second, never covering a tile for longer than the readability rule allows.
- **Stress build:** `3ds/tools/build.sh stress` builds it; it reuses the script machinery from milestones 2–3 to set up the worst night, records CPU and GPU time per frame (min, mean, max, 95th percentile, frames over 16.7 ms), writes `stress.txt`, and shows "done" on screen.
- **Console checklist** at the end of the milestone covers the menus, sound, tips and the stress file to send back (milestone 3's checklist is folded in, since the owner has not run it yet).

## Left to the builder

- Mixer details: sample rate (32 kHz suggested), buffer size and count, thread priority, the exact mapping of GBA volumes to the stereo mix, a soft limiter.
- How each menu screen is laid out within its current structure; which touch buttons each gets.
- The guide's and the logo's look, within the puppet style and the identity rules (original, nothing copied).
- Which messages are "about the field" and float on the top screen.
- Task sizing and module split inside `3ds/source`.
