# Holdfast for 3DS: design

Date: 2026-12-03. Status: approved by the owner.

## Intent

Port Holdfast (the GBA cats-vs-mice match-3 tower defense in this repo) to the owner's **New Nintendo 2DS XL** as 3DS homebrew. The owner wants it to look and feel like a step up from the GBA version, not just run on the bigger console:

- **Smooth HD graphics** (chosen over crisp pixel art in the mockups).
- **All character art redrawn from scratch**, built in parts so it can be animated richly (not the GBA drawings upscaled).
- **Lots of animation and visual effects.**
- **Top screen = the field only. Bottom screen = everything else** (the "Dashboard" mockup).

The art is drawn in code (the owner chose this over hand-drawn art), like the GBA art today.

## Goals

1. Same game: identical rules, balance, events, rewards and Rat King weeks as the GBA version. The rules file is shared, so balance changes reach both versions.
2. Smooth HD art, all new: cats (5 families × 4 levels), raw tiles, icebergs, mice, shrews, rats, Rat King, the guide, wall/window/door, shore, sea, side scenery.
3. Puppet animation for characters: each is made of parts (body, head, ears, eyes, tail, paws, prop/weapon) that the game moves every frame.
4. Visual effects: particles, glows, trails, flashes, screen shake, day/dusk/night lighting, weather for events, and a few pre-drawn flipbooks for effects that aren't characters.
5. Bottom-screen dashboard with touch buttons. Every action also works on the physical buttons.
6. Steady 60 fps on the New 2DS XL, including the worst nights (around 100 mice, a full board of high-level cats, Rat King bursts).
7. Music and sound effects (the same tunes and sounds as GBA), and saving.

## Non-goals

- New gameplay content. Rules changes happen in the shared rules file, for both versions, as a separate decision.
- Stereoscopic 3D. The 2DS XL has no 3D screen, so the 3D slider is ignored.
- Online features, other languages, and the iOS project (which stays untouched).
- Changing how the GBA version plays or looks. The GBA build must keep producing the same ROM behavior and passing its tests.
- Importing GBA save files.

## Anti-goals (this would be a failure even if it "works")

- **Animation that hurts readability.** At a glance you must still see what every tile is, its family and its level, which lane a mouse is in, and where the Rat King is coming. Idle motion stays small; big motion is for events (merges, shots, hits).
- **Slowdown at night.** A beautiful game that drops frames on a busy night is worse than the GBA version.
- **A board that moves in lockstep.** Idle animations run on per-tile phases, so a full board never bobs in unison.
- **Anything copied.** All art, sound and code stay original (see Legal).

## Constraints

- **Toolchain:** devkitPro's 3DS packages (`3ds-dev`: libctru, citro3d, citro2d, tex3ds, 3dsxtool, smdhtool), installed through devkitPro's pacman. Today this Mac only has the GBA packages. The owner approved installing the 3DS ones.
- **Screens:** top 400×240, bottom 320×240 (touchscreen). The console runs at 60 Hz.
- **Hardware:** target the New 3DS family (804 MHz, extra RAM). Running on an original 3DS is nice to have and not required.
- **Output:** a `.3dsx` file, launched from the Homebrew Launcher. The owner confirmed the console runs Luma3DS with the Homebrew Launcher. A `.cia` (home-menu icon) is not needed.
- **Rules interface:** `source/game.c`/`game.h` are platform-free C99 with fixed-point math and a frame-based night step. `game_step_night` runs one 1/60 s frame and returns a `CombatLog` of events (shot, died, wall hit, burst, night over). Day actions return an `EventLog`. The 3DS front end drives the same API as the GBA one and reacts to these logs for animation and effects.
- **Legal:** no Nintendo code or assets in the repo. Text uses the console's built-in system font, loaded at run time from the console (`C2D_FontLoadSystem`), so no font file is shipped. All art comes from our generator; music and sound from our synth.

## Approaches considered

**How animation is made:**

| | Approach | Trade-off |
|---|---|---|
| 1 | Puppet animation: parts moved by code each frame | Smooth, every tile on its own phase, tiny memory, easy to tweak. Limited to what moving and bending parts can show. |
| 2 | Pre-drawn frames (flipbooks) for everything | Any frame can be anything, but choppier unless there are many frames, heavy to change, and every copy of a cat moves identically. |
| **3** | **Puppets for characters + flipbooks for a few effects (chosen)** | Characters get option 1's smoothness and variety. Things like poofs, splashes and the merge flash can have shapes that parts can't make. |

**What the bottom screen holds:**

| | Approach | Trade-off |
|---|---|---|
| **A** | **Dashboard (chosen)** | Play on the top screen with buttons, as on GBA. The bottom screen shows status, the cursor tile's details, the next wall tiles and touch buttons; at night it is a battle view. |
| B | Touch board | A stylus-playable copy of the board on the bottom screen. Rejected by the owner. |

**Look:** smooth HD (chosen) over crisp pixel art.

**Who makes the art:** drawn in code (chosen) over hand-drawn by the owner or an artist.

**Rendering library:** citro2d (builder's call, recorded here). The alternatives are a software framebuffer (too slow for this many effects) and SDL2 or LÖVE ports (extra layers for no gain). citro2d is the standard 2D GPU library for 3DS homebrew: textured quads with rotation, scale, tint and blending.

## The design

### Repo layout

The 3DS port lives in the same repo as the GBA version, in a new `3ds/` folder:

```
source/              GBA front end + the shared rules (game.c, game.h) — unchanged layout
tests/               rules tests (unchanged), plus host tests for 3DS logic that doesn't touch hardware
tools/asset-generator/
  Sources/GBAAssets  GBA art (unchanged)
  Sources/Art3DS     new: draws all 3DS art and writes PNG parts, atlas specs and rig data
3ds/
  Makefile           devkitPro 3DS makefile; compiles ../source/game.c with the 3DS sources
  source/            3DS front end
  gfx/               generated: PNGs + .t3s atlas specs (tex3ds builds them into romfs/*.t3x)
  romfs/             generated textures and data bundled into the .3dsx
```

The repo is named `holdfast-gba`. The owner may want to rename it to `holdfast` on GitHub; the code doesn't depend on the name.

### Screens

**Top screen (400×240): the field.**
- The board is 7 columns × 5 rows of 32 px cells (224×160), centred horizontally, under the castle wall (about 22 px) and above the shore and sea.
- The side strips (88 px each) are scenery: cattery stone walls, lanterns, plants. They react to the time of day (lanterns glow at night, fireflies) and to events.
- No text on the top screen during play, except short floating feedback such as "+3 moves" or "Earthquake!" over the field, and the Rat King lane warning on day 7.
- Title screen: the logo over a living scene (cats idling, the sea moving).

**Bottom screen (320×240): the dashboard.** As in mockup A.
- Day:
  - day number, hearts, moves, the week's event
  - a card for the tile under the cursor: its art, name, what it does, and what it merges with
  - the next wall tiles, when windows allow it
  - touch buttons: Undo, Start night, Menu
- Night:
  - hearts and wall state
  - mice left with a wave progress bar, and counts by type
  - a short "who's scoring" feed
  - touch buttons: speed 1×/2×/4×, and Menu
- Everything else also goes here:
  - menus and How to Play
  - the reward choice after a Rat King (cards to tap; the top screen previews the reward where possible)
  - event announcements and the guide's tips (the guide character with a speech bubble)
  - game over and run summary

### Input

- Same mapping as GBA:
  - A: pick / put down
  - D-pad: move
  - B (hold): range and merge info
  - L: undo
  - R twice: start the night
  - START: menu
  - A at night: change speed
- The Circle Pad also moves the cursor. Touch buttons on the bottom screen duplicate the actions.
- No stylus play on the board.

### Art (new, drawn in code, smooth HD)

**What "from scratch" means.** The smooth-HD mockup the owner picked (`3ds-mockups/art-style-v2.html`, option B) showed the existing GBA drawings rendered smooth. That mockup sets the *finish*: soft edges, full color, no pixel outline. The owner then asked for the characters to be redrawn from scratch, so the *designs* are new and only the identity below carries over. To avoid redrawing 20+ rigs twice, art starts with a **sample for sign-off**: one cat family at all four levels, one mouse and one raw tile, animated in a real build. The owner approves or redirects it before the rest is drawn. *(Builder's call, added after review.)*

The approved mockups are kept in `docs/superpowers/specs/3ds-mockups/` (open the `.html` files in a browser): `art-style-v2.html` (look) and `bottom-screen-v2.html` (dashboard, option A).

- **Art3DS:** a new Swift executable in `tools/asset-generator`. It reuses the existing drawing toolkit (`Pen`, shapes, colors in HoldfastCore) but none of the GBA drawings.
- **Parts:** every character is drawn as separate parts, each with a pivot point. They are rendered at 2× (for example 64 px for a 32 px cell) with soft anti-aliased edges, then packed into atlases. In game they are drawn at half size with linear filtering, so parts stay crisp when rotated or squashed.
- **Rig data:** Art3DS also writes a generated C file with each character's parts, their draw order, rest positions and pivots.
- **Visual identity carried over:**
  - Five families with their colors: Tower Cat orange, Gun Cat green, Archer Cat purple, Ice Cat blue, Chest gold.
  - Levels I–IV readable at a glance: card richness and level stars, with IV getting a glow.
  - Raw tiles: yarn, catnip, feather, ice cube, coin.
  - Mouse, Shrew (smaller, faster), Rat (armored), Rat King (big, crowned).
  - The guide character.
  - Wall with windows and doors, shore, sea, icebergs (levels I–IV).
- **New:**
  - side scenery
  - a title logo
  - dashboard UI art: panels, buttons, icons for hearts, moves, sun and moon
  - event weather and props
  - flipbook effects: poof, splash, merge flash, chest burst, wall-hit dust

### Animation (puppets)

A small animation system moves parts with easing curves, springs, and per-instance random phase and speed.

**Idle (day, and at night when not busy):** small and slow, so the board stays readable. Cats breathe, tails sway, ears twitch and eyes blink. Ice Cats shiver a little, Chests glint and raw tiles gently shimmer.

**Actions:**
- **Push:** the tile slides with ease-out and a little squash on arrival.
- **Toss off the edge:** the tile spins away and fades. Into the sea it splashes; into the wall (Yarn for hearts) it makes a heart pop.
- **Merge:**
  1. The three tiles fly together.
  2. A flash.
  3. The new piece pops in with squash-and-stretch, and its level stars appear one by one.
- **Chest open:** the lid flips, coins burst out and fly to the moves counter on the bottom screen as a cue.
- **Undo:** a quick rewind blur.

**Shooting (at night, driven by `CE_SHOT`), each with a recoil and recovery so a fast shooter still reads clearly:**
- Tower Cat: paw swipe with a ring pulse.
- Gun Cat: recoil with a muzzle flash.
- Archer Cat: draw and release, with an arrow trail.
- Ice Cat: frost puff with snowflakes.

**Reactions:** at night cats glance toward the nearest mouse in their lane, flinch when the wall is hit, and cheer at dawn after a night with no damage.

**Mice:**
- They walk with a scurry cycle (legs, tail, body bob). Shrews move faster with a twitchier gait; Rats walk heavily with an armor clank glint.
- When hit, they flinch and flash white. When slowed, they shiver with frost on their fur.
- When they die, they play the poof flipbook and particles.
- When they reach the wall, they bite, the screen shakes, and dust falls.

**Rat King:** a stomping walk with a crown bob, shaking the screen a little with each step. A red lane warning shows on day 7. When it dies or reaches the wall, it bursts into mice with a big flash.

### Effects and lighting

- **Particle system:** sparks, dust, coins, snow, confetti, rain, fireflies and leaves, using additive blending for glows.
- **Shots:** projectiles with trails and impact bursts.
- **Lighting:**
  - Day, dusk and night are tints of the field and scenery, as the GBA palette dusk does today but smoother.
  - At night, cats that just fired and lanterns cast soft glows.
  - The dusk-to-night transition stays about 1.5 s, with dawn faster.
- **Screen shake:** on wall hits, the Rat King and the Earthquake shuffle (tiles visibly fly to their new cells, as on GBA).
- **Events visible on the field:**

  | Event | Visual |
  | --- | --- |
  | Fog | drifting fog layers |
  | Heatwave | shimmer |
  | Storm | rain and lightning flashes |
  | Cold Snap | snow |
  | Full Moon | a big moon and blue light |
  | Tailwind | blowing leaves |
  | Bounty Week | coin glints |
  | Swarm Season, Iron Season, Rat Mob | banners or props |
  | Earthquake | cracks and shaking |
  | Festival | lanterns and confetti |

### Audio

- **Music:** port the GBA synth (`music.c`: three voices, same tunes) to a software mixer feeding the 3DS DSP (NDSP), in stereo at a higher sample rate.
- **Sound effects:** re-create the 26 GBA effects (`sfx.c`: tone, wave and noise voices) in the same mixer.
- Same sounds and tunes, just cleaner. Richer versions (more voices, reverb) are a later step, not part of this port.

### Saving

- **Location:** one file on the SD card at `sdmc:/3ds/Holdfast/save.dat`.
- **Contents:** a header with a magic number, a version and a checksum. Then the settings (tips, sound, music), the "scores to beat" runs, and the current game (the shared `Game` struct).
- **When it's written:** at the same moments the GBA version saves.
- **Damaged file:** if the checksum fails, the game starts fresh, as on GBA.

### Performance

- **Budget:** about 1,500 to 2,000 textured quads per frame on the top screen in the worst case: 35 cells × about 6 parts, about 100 mice × about 5 parts, plus particles.
- **Atlases and draw calls:** a few large atlases, sorted by atlas, so only a handful of texture switches per frame.
- **Rules:** run as on GBA, one `game_step_night` per frame per speed step.
- **Stress mode:** a stress build like the GBA one (`make stress`) runs a scripted worst-case night and logs frame times, so 60 fps is measured, not assumed.

### Testing

- `make test` (the rules tests) keeps passing unchanged, and the GBA build is unchanged.
- **Host tests:** 3DS-side logic that doesn't need hardware gets tests that run on the Mac: dashboard text, animation timing, and the save format round trip.
- **On a computer:** the owner approved installing Azahar (an open-source 3DS emulator) on the Mac. Every build is checked there first: screenshots of both screens, scripted input, and frame times for the stress night. Emulator speed is only a rough guide; 60 fps is confirmed on the console.
- **On the console:** the owner tests at the end of each milestone, with a short checklist. They copy the `.3dsx` to the SD card under `/3ds/`. The stress build writes its frame-time results to a file on the SD card (`sdmc:/3ds/Holdfast/stress.txt`) for the owner to send back.

### Milestones

1. **Toolchain and skeleton.** Install the 3DS packages. A `.3dsx` that runs the real rules with placeholder art (the current GBA art), the dashboard with real data, input, saving, and placeholder sound.
2. **New art and puppets.** First the art sample for sign-off (see Art), then Art3DS draws all characters in parts; the rig and animation system; every idle, action and shooting animation.
3. **Effects.** Particles, flipbooks, lighting, screen shake, event weather and reactions.
4. **Menus, audio and polish.** Title, How to Play, reward choice, game over, the guide's tips, music and sound mixer, and a stress-test pass.

Each milestone ends with a `.3dsx` the owner can try on the console.

## Left to the builder

- Exact animation timings, easing curves, particle counts, colors and sizes, within the anti-goals above.
- Exact dashboard layout and wording, following mockup A.
- Internal module split of `3ds/source`. Suggested: app loop, render, rig/animation, effects, dashboard/UI, audio, save.
- Atlas packing and how many atlases.
- The 3DS icon and banner text for the Homebrew Launcher (`.smdh`).
