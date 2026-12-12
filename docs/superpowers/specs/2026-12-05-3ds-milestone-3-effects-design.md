# Holdfast for 3DS, milestone 3: effects — design

Date: 2026-12-05. Status: draft for the owner's approval.
Parent design: `docs/superpowers/specs/2026-12-03-3ds-port-design.md` (approved). This document narrows its "Effects" milestone; where the two disagree, this one wins for milestone 3 only.

## Intent and why

Milestone 2 gave every character puppet motion. Milestone 3 adds the layer the parent design promised on top of it: "lots of animation and visual effects", so the 3DS version feels like a real step up from the GBA game, without ever costing readability or frame rate. The owner skipped the console check of milestone 2 and asked to go straight on.

## Goals

1. **Particle system:** sparks, dust, coins, snow, confetti, rain, fireflies and leaves; glows use additive blending.
2. **Flipbooks** (pre-drawn frames, drawn by the art tool): mouse-death poof, sea splash, merge flash, chest coin burst, wall-hit dust.
3. **Shots:** projectiles with trails and impact bursts, plus the per-family extras the parent design lists and milestone 2 left out: Tower Cat ring pulse, Gun Cat muzzle flash, Archer Cat arrow trail, Ice Cat snowflakes.
4. **Lighting:** day, dusk and night as smooth tints of the field and scenery (dusk to night about 1.5 s, dawn faster); at night, soft glows from lanterns and from cats that just fired.
5. **Screen shake:** wall hits, each Rat King step (small), Rat King burst, the Earthquake shuffle.
6. **Event visuals on the field**, one per event, as in the parent design's table: fog layers, heat shimmer, storm rain and lightning, cold-snap snow, full moon and blue light, tailwind leaves, bounty coin glints, banners or props for Swarm Season / Iron Season / Rat Mob, earthquake cracks and shaking, festival lanterns and confetti.
7. **Action effects from the parent design:** merge (flash, new piece pops, level stars appear one by one), chest open (coins burst out and fly toward the moves counter as a cue), toss (tile spins away and fades; into the sea it splashes, Yarn into the wall makes a heart pop), undo (a quick rewind blur), mice flash white when hit, mice bite at the wall (dust falls), Rat King red lane warning on day 7, Rat King death/wall burst with a big flash.
8. **Milestone 2 leftovers:** push slides with ease-out and a small squash on arrival; the new-game board drops in; the Ice Cat's frost puff fades instead of cutting off.

## Non-goals

- Menus, title logo, How to Play, game over, the guide's tips, music and sound (milestone 4).
- Rules changes. `source/game.c` / `game.h` are not changed; effects only react to the logs the rules already emit (`CombatLog`: shot, died, wall hit, burst, night over; day `EventLog`) and to state the front end already tracks.
- A stress-test build that writes to the SD card (milestone 4).
- Changing the GBA build in any way.

## Anti-goals (failure even if it works)

From the parent design, unchanged: **animation that hurts readability**, **slowdown at night**, **a board that moves in lockstep**, **anything copied**. For effects that means:

- No effect may hide what a tile is, its family or level, or which lane a mouse is in, for longer than a short burst (about a quarter second). Weather sits behind or very faint over the board. Fog is the one exception, because in the rules Fog really does hide the mice; its look must match what the rules hide.
- When a frame gets crowded, effects thin out first. Mice, cats and shots are never dropped to make room.
- Particles and flipbooks start with per-instance variation (seeded from the event, the tile or the mouse id), so two poofs never look identical side by side.

## Constraints

- **Git (owner's instruction):** no commits, no new branch, no merge, no push. All milestone 3 work stays as uncommitted changes in the working tree on top of `3ds-milestone-2` (`cd1cc1b`). For review and undo, each step's diff is saved as a patch file in a git-ignored folder (`.superpowers/`); a step is backed out by reverse-applying its patch.
- Everything else from milestone 2 still binds: 3DS only, never touch `../Holdfast` or `../HoldfastCore`; the art tool's `Sources/HoldfastCore` and `Sources/HoldfastArt` are read-only (new Swift in `Sources/Art3DS`); `make test` stays green and the GBA ROM unchanged; build with `3ds/tools/build.sh` (and `script`), host tests with `make test3ds`, art with `make art3ds`.
- **Idle setting:** the owner's choice "blinking only" for idle stays the default. Ambient effects that are idle-like (fireflies, glints, shimmer, lantern flicker) follow the same `idleFull` switch; effects caused by events (shots, deaths, merges, wall hits, weather of the current event) always play.
- **Drawing budget:** citro2d is set up for 8,192 objects per frame; the worst milestone 2 night already uses about 4,500. Effects share what is left under a fixed cap (builder picks the number, leaving a safety margin) with a strict order of who gives way first: ambient weather particles, then decorative particles (sparks, confetti, coin glints), then flipbooks, then glows. Shots, mice and cats are never cut.
- **Frame time:** the worst case (240-mouse night at 4x with Storm or Festival, plus a Rat King burst) must stay under 14 ms CPU in the emulator's frame-time readout; the gallery crowd page and the night readout from milestone 2 are the measuring tools.
- **Flashes:** lightning and the Rat King burst flash are soft (brightness capped, no rapid strobing: at most one lightning flash every couple of seconds), so the game stays comfortable to look at.

## Approaches

| | Approach | Trade-off |
|---|---|---|
| **1 (chosen)** | **Particles in code + a few flipbooks from the art tool + lighting as tints** — the split the parent design already chose ("puppets for characters + flipbooks for a few effects") | Particles vary every time and cost little memory; flipbooks give shapes particles can't (poof cloud, splash crown, flash star); tints are cheap and smooth. |
| 2 | Flipbooks for everything | Uses a lot of texture memory and every copy plays identically — works against "a board that moves in lockstep". |
| 3 | Particles for everything | Cannot make a convincing poof cloud or splash shape. |

The owner did not pick between these; approach 1 is the parent design's existing decision and the only one that fits its anti-goals.

## The design

- **Sample first, no stop (owner's decision).** The first step builds a small effects sample: a merge (fly together, flash, pop, stars one by one), a mouse poof with particles, and the Storm event (rain and lightning) on a night, shown as emulator screenshots plus a preview sheet of the flipbook frames. The work does not wait for sign-off: it carries straight on to the full milestone in the sample's style. The owner accepted that rejecting the sample's look later means redoing the flipbooks and event looks built on it.
- **Platform-free effects core** with host tests, like `boardanim.c` and `nightanim.c`: the particle pool and its cap and give-way order, emitters, flipbook timing, shake, lighting curves and weather state live in plain C that `make test3ds` can test. Drawing stays in the citro2d view code.
- **Flipbook art** is drawn by the art tool in the same soft, ink-outlined style as the puppets (2x art drawn at 0.5), into its own sheet.
- **Triggers** come from what already exists: `CombatLog` events, the move player's timeline (merges, chest openings, tosses, falls), the night layer (deaths, shots, flinches, cheers) and the session's quake counter.
- **Event visuals by day and night** (builder's call, recorded here): an event's look shows for its whole run, day and night, because the event is in force both times. By day it is quieter — behind the board or very faint over it, with fewer particles — so the puzzle stays easy to read. Fog by day matches what the rules hide by day (`game_preview_hidden`), and at night what they hide at night.
- **Frame-time check** (builder's call, recorded here): the emulator readout is the gate during the milestone. If the worst case misses 14 ms, effects are trimmed (lower cap, fewer weather particles) until it passes; the rules, mice and cats are never touched. The owner's console run at the end of the milestone is the final word, and the cap is a single constant so it can be lowered after that run without other changes.
- **Screen shake** moves only the top-screen field and scenery by a few pixels; the bottom screen never shakes.
- **Gallery:** the milestone 2 gallery gains an effects page (each effect on demand, and each event's weather), so every effect can be reviewed in one place.
- **Run script:** a `m3_run.txt` emulator script covers the sample, every event's look, a day with merges, chest, toss and undo, a 4x crowd night with a Rat King burst, and dawn.

## Left to the builder

- Particle counts, sizes, colours, lifetimes, easing; the exact particle cap and safety margin.
- How many flipbook frames each effect gets.
- How fog, heat shimmer and lightning are drawn, within the readability rules above.
- Module split inside `3ds/source`, and how tasks are sized.
- What the Swarm Season / Iron Season / Rat Mob banners or props look like.
