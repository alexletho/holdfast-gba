# Holdfast 3DS, milestone 4: what to check on the real console

For the New 2DS XL. None of this could be checked in the emulator, which has no sound chip firmware, so everything about sound is new to
the console. Do the steps in order. After each one, note "ok" or what looked wrong. Send me the notes, the numbers in steps 8 and 22,
and `stress.txt`.

Files: the normal game is `holdfast.3dsx`. The test build for frame times is `holdfast_script.3dsx` (run it with no `script.txt` on the
card and it plays like the game, with timing numbers on the title and day screens). The stress test is `holdfast_stress.3dsx`.

## Installing the .cia (home-menu version)

`holdfast.cia` is the same game as `holdfast.3dsx`, installed to the HOME Menu with its own icon and banner. Both versions
use the same save (`sd:/3ds/Holdfast/save.dat`), so a run started in one continues in the other. Do steps C1-C4 once; the
rest of the checklist works with either version (the frame-time and stress builds stay `.3dsx`).

C1. Copy `holdfast.cia` to the SD card (anywhere, e.g. `sd:/cia/`). Start FBI from the Homebrew Launcher, choose SD, find the
    file and choose "Install CIA". Look for: it finishes with no error.
C2. Go to the HOME Menu. Look for: a Holdfast icon (it may sit at the end of the icon grid). Select it once without starting it:
    the top screen shows the banner (the Holdfast logo over the field) and a short bit of the day tune plays.
C3. Start it from the HOME Menu. Look for: the title screen as with the `.3dsx`, sound and music working (step 8's readout
    applies here too), and your saved run under Continue if you have one.
C4. Press HOME and close it from the HOME Menu, then start it again. Look for: no crash, Continue brings the run back.
    To remove it later: System Settings, Data Management, Nintendo 3DS, Software, Holdfast, Delete (or FBI, Titles).

## Start

1. Copy `holdfast.3dsx`, `holdfast_script.3dsx` and `holdfast_stress.3dsx` to `sd:/3ds/`. Start `holdfast.3dsx` from the Homebrew Launcher.
   Look for: the title with the Holdfast logo on the top screen, the six buttons on the bottom screen, no crash.
2. Every title button by touch: How to play, Tips, Sound, Music, New game, and (with a run saved) Continue. Look for: each button does
   what its label says, and the label changes (Tips: on/off, Sound: on/off, Music: on/off). The D-pad and A do the same things.

## Sound and music

3. Turn sound and music on. Start a new game. Look for: music in the day, small sounds when you pick, move, merge. No crackling, no
   dropouts, no sound that lags behind what you did. Turn the volume slider up and down: it should follow.
4. Music is in the pause menu (the Menu button on the bottom screen, or START) and on the title; Sound is only on the title. In the pause
   menu turn Music off, then on, with the button and with L. Look for: the music stops and starts. Then go to the title (pause menu,
   Title; Continue brings the run back) and turn Sound off while Music is on: the music must be silent too (music plays only when both
   are on). Turn Sound on again: the music returns. Step 5b checks that the effects go silent too.
5. The three songs. Day (and the title) has one tune. Start a night: a different, faster tune. On a Rat King night (day 7 is the first,
   the red lane on the field): a third tune. Look for: three tunes you can tell apart, the same tunes as the Game Boy game.
5b. Sound off. On the title turn Sound off and start (or continue) a game. Look for: no sound at all, neither effects (pick, move, merge,
   menu clicks, a night's hits) nor music. Turn Sound on again on the title: the effects and the music return.
6. Close the lid in the middle of a tune, wait ten seconds, open it. Look for: the music carries on from where it was, with no loud
   click, no stuck note and no silence that does not end.
7. Press HOME, wait a few seconds, then go back into the game. Look for: sound returns, the game is where you left it, no crash.
8. The sound readout. On the title press SELECT (the gallery). Go to page 8/8 "Effects" (RIGHT or Next) and read the line "sound: core N   underruns U". Good values: core 2 (the New 3DS's spare core;
   core 1 is also fine), underruns 0 and staying 0 after a minute of play. Core 0 or a rising underruns number is a problem: tell me both
   numbers. "no sound (no DSP firmware)" means the console has no sound firmware dump; run DSP1 once from the Homebrew Launcher.

## Menus and touch buttons

9. How to play: from the title, then from the pause menu. Touch Prev, Next and Back on every page (9 pages). Look for: Prev is grey on
   the first page and Next on the last, Back returns to where you came from (title or pause), and A, B and LEFT/RIGHT do the same.
10. The gallery (SELECT on the title): touch Prev, Next and Back through the 8 pages. Look for: the same behaviour as the help
    pages, the pages look like the emulator shots, and Back goes to the title.
11. The pause menu: Resume, How to play, Music, Tips, Title, each by touch. Look for: Title saves and quits to the title, Continue is
    then available.
12. The reward choice after a Rat King (or finish day 7): a tap on an offer first only selects it, and a second tap on the selected offer takes
    it, so this step costs a reward pick (the reward screen cannot be left without taking one): do it on a run you can spare. Touch the second and the third offer once each (do not touch
    the first one: it is selected when the choice opens, so a tap on it takes it at once). Look for: the top screen shows the GBA-style box ("Rat King defeated!",
    "Choose a reward:", every offer with its line and picture, "UP/DOWN, then A"); each touch only moves the highlight (the
    bottom button and the ">" row on the top screen), as UP/DOWN do, and nothing is taken; the two highlights always agree; the Speed banner does not sit over the offers. Then touch the highlighted offer again (or press A): that takes it.
13. Placing a reward: touch Left, Up, Down, Right and Place here. Look for: the placing frame moves one cell per touch, Place here puts
    the piece there. Take the Iceberg Cat reward once: its line "Goes in the sea." must be readable and must not collide with the
    message banner ("Speed 4x" or the like) that can be showing on the placing screen.
14. Game over: the list of stats is complete and readable, "Title" returns to the title.

## Tips (the coach)

15. On the title set Tips to off, then back to on (that brings the tips back without touching your saved run), or copy `sd:/3ds/Holdfast/save.dat` somewhere safe and delete it for a true fresh start, and start a new game. Look for: the guide appears on the
    bottom screen, text types out, the top-screen field is spotlit where it matters (a door, the water lane, a cat's range). Dismiss
    with the touch Next button and with A; turn tips off with the touch Tips off button (and with SELECT). Look for: Next skips the
    typing first, then goes to the next tip; Tips off ends all tips for good; an event announcement ("This week: Storm") still
    shows with tips off. Tips must not nag: none appears twice. On a new game, if you wait with no key about 2.5 s on day 1, the bottom
    screen's cursor card shows "Hint: press A, then RIGHT" (or DOWN) and the cursor jumps to the tile to push; any key clears it.
    Continuing a save made by an earlier milestone (1 to 3) shows the tips that fit once, on the first Continue (the welcome, the door and the
    enemy tips): that is as on the Game Boy, because those saves have no tips marked as seen; it is not a bug. They do not come back after that.

## Effects and frame time (milestone 3, repeated with sound on)

16. Effects page (SELECT, page 8/8): press A through all 16 effects. Look for: merge flash, chest coins to the moves counter, toss splash
    in the sea, heart, push squash, undo blur, board drop, quake shake, poofs, wall bite shake, Rat King burst (soft white flash, small
    shake), the four shot families. Nothing hides a cat or a mouse for more than a quarter second. UP/DOWN through the 13 events.
    LEFT or B: no particles or weather stay behind.
17. A real day: a merge (floating "+N moves" over the merge when it gives a bonus), a chest, a toss off the bottom into the sea, a
    push, undo (L). Look for: floating words ("+3 moves", event names such as "Storm!") readable on the real screen against the cats:
    big enough, not cut off at the edge, gone after about a second.
18. A week's start with an event: the announcement window first, then the event's name floats over the field. Look for: both appear,
    neither hides the other.
19. Rat King day (day 7, day phase): the Rat King's lane is tinted red and breathes slowly; the tiles in it stay fully readable.
20. How it looks and feels at night: play a real night at 4x, and if you can, a Storm week or a Rat King night. Look for: the game keeps
    moving smoothly, no stutter when the Rat King bursts, rain and particles readable, cats and mice never hidden. (The frame times for the
    worst case come from the stress test in step 22; the shipped game shows no timing numbers.)
21. The title's frame time: start `holdfast_script.3dsx` (no `script.txt` on the card). The title shows "Frame: CPU x ms   GPU y ms" at the bottom.
    The emulator reads 4.0 to 4.6 ms. Send the numbers you see on the title (with no run, and with a run to continue) and on a day.
    Anything near 8 ms or more means the title's logo is too heavy.

## The stress test

22. Quit the game. Run `holdfast_stress.3dsx`. It plays a scripted worst case for about 80 s (day 70, a full board, 240 mice, Storm at 1x, 2x
    and 4x, then Festival at 4x with its confetti and lanterns, a Rat King burst every 5 s, sound and music on) and then shows "Stress test done — send
    stress.txt" on the bottom screen. Do not touch the console during the run: the keys and touches are ignored, but the HOME button works. It does not touch your save. To leave it, press HOME, then choose Close (HOME only suspends it; the title shows underneath, do not play on). Running it again overwrites `stress.txt`. If it says "Could not write stress.txt", the card is full or locked: tell me. Take `sd:/3ds/Holdfast/stress.txt` off the card and send it to me.
    The report has, per phase, these lines (all in ms for one frame):
    - `logic`: input, the game's own step (the night steps), the effects and weather, audio and save calls: everything before drawing starts.
    - `draw`: building the draw commands (citro3d's processing time).
    - `frame`: logic + draw, what one frame costs the CPU. It is the number to judge: **frame max under 14 ms**, and the mean well under it.
    - `loop period`: the time from one pass of the loop to the next. At 60 fps it is 16.7 ms.
    - `missed refreshes`: the number of loops whose period was over 25.1 ms (1.5 refreshes), that is, frames that did not make their
      refresh and were shown a refresh late. It should be 0, and a few at most (say under 1 in 1000) are not worth worrying about.
    - `gpu`, `particles` (FX_CAP is 600; the pool at 600 max means it was full), `audio underruns` (0) and `audio thread ms` (max under
      8 ms: one sound buffer lasts 8 ms, so that is the real limit; if the max is above 4 ms I want to know).
    The emulator run (no sound there; the console may differ) gave frame maxima of 12.2, 12.8, 13.8 and 14.1 ms (logic 0.7 to 1.1 ms, draw 11.8
    to 13.4 ms) and 0 or 1 missed refreshes per phase. A single missed refresh in phases 2, 3 and 4 is expected: each phase's first measured loop includes the switch to the new speed or event, so it is not a dropped frame in play. More than one in a phase is worth telling me. Compare frame ms with frame ms. The same reading applies to the milestone 3 gate (step 21's "CPU"): it is the draw time
    only, so add the logic time (the stress report) before calling a frame under budget.
