// Turns what the game already reports (the board's pops, the night's combat events) into effects, and clears them
// when the screen changes. Called by session_frame after boardanim/nightanim. Platform-free (host-tested).
#ifndef HOLDFAST_FXFEED_H
#define HOLDFAST_FXFEED_H

#include <stdint.h>
#include "boardanim.h"
#include "fx.h"
#include "weather.h"

// Everything goes: new game, Continue, the title, the gallery.
void fxfeed_reset(Fx *fx, Weather *w);
// Night start and dawn: only the shake clears; weather keeps its state and its particles finish their life.
void fxfeed_phase(Fx *fx);
// Effects for the pops that start on `frame` (a merge flash and sparks at the piece's cell). Calling it again for the same frame adds nothing.
void fxfeed_day(Fx *fx, const BoardAnim *a, uint32_t frame);
// Effects for the day's actions whose frame has come: a chest opening (flipbook and coins to the moves counter), a bonus
// (sparks at its cell), a toss into the sea (splash), a Yarn into the wall (a heart). Each fires once. fxfeed_day calls it.
void fxfeed_day_actions(Fx *fx, const BoardAnim *a, uint32_t frame);
#define FXFEED_TRAIL_TAG 0x7A10   // marks a shot's trail particles (even: day marks are odd)
#define FXFEED_IMPACT_TAG 0x7A12  // and its impact sparks
// Effects for this frame's combat events (a poof and dust where a mouse died; a trail, an impact and the family's own flourish for each shot).
void fxfeed_night(Fx *fx, const Game *g, const CEvent *ev, int n, uint32_t frame);

// The red tint over the Rat King's lane on the day before its night: 0.15 at most, breathing slowly (a pure function of the frame).
float fxfeed_lane_warning(uint32_t frame);

#endif
