// A move's events played back in order on the 3DS top screen: the GBA's board display and animation
// (source/main.c: sync_display, next_phase, finish_phase, update_animation, draw_movers, start_shuffle_anim)
// without the drawing. Platform-free (host-tested); fieldview.c draws what this holds.
//
// Coordinates: a Mover's x0/y0/x1/y1 are top-screen pixels, the top-left corner of a 32-px cell as layout.h's
// cell_x/cell_y give it (the wall row's slot is at cell_y(WALL_ROW), the iceberg lane at cell_y(WATER_ROW)).
// A tile tossed off the map flies to just past the screen edge (BA_SCREEN_W/BA_SCREEN_H).
//
// Frames: `frame` is the number of the frame that will be drawn with the result: the frame counter the drawing
// reads (the session passes Session.frameCount + 1, as session_frame counts up at its end and the app then draws).
// boardanim_start/start_shuffle are called on the frame the move happened, boardanim_step once on every later
// frame while playing. Mover.start is then the frame on which the mover is first drawn at t == 0 (phaseT == delay),
// and PopMark.frame the first frame drawn with the pop. `quake` is set here but counted down by the caller, once
// every frame (the GBA's main loop), not by boardanim_step.
#ifndef HOLDFAST_BOARDANIM_H
#define HOLDFAST_BOARDANIM_H

#include <stdint.h>
#include <stdbool.h>
#include "game.h"
#include "layout.h"

#define BA_SCREEN_W 400
#define BA_SCREEN_H 240
#define BA_MOVERS 64
#define BA_POPS 16
#define BA_BONUSES 4
enum { MSG_BOTTOM, MSG_CELL, MSG_FIELD };
#define BA_TOSS_SHOWN 12   // a tossed tile is drawn for this many frames (its phase is 13 long), so it fades and spins within them

// A tile in flight. delay: frames into the phase before it moves; start: the frame it starts moving (phase start +
// delay). ease: 0 straight, 1 falling (speeds up, then a little bounce), 2 tossed (speeds up off the screen, spinning and fading),
// 3 pushed aside (a swap's other tile: slows into its cell, then squashes).
// done: landed (or gone). from: the board cell it lifts off when it starts (-1: none; the Earthquake's tiles stay
// on their old cell until then). style: the EV_REMOVE event's value (0 tossed, 1 heal, 2 chest opened), 0 otherwise.
typedef struct {
    Tile tile; int16_t x0, y0, x1, y1; uint8_t delay, dur, ease, done; int8_t fromX, fromY;
    uint32_t start; uint8_t style;
} Mover;
typedef struct { uint16_t id; uint32_t frame; } PopMark;   // a merged/upgraded piece popping in from `frame`
// A bonus-moves award (EV_BONUS kind 0 big match / 1 combo) shown from `frame`; x/y: its cell, -1 for the combo's (none).
typedef struct { int8_t x, y; uint32_t frame; } BonusMark;

typedef struct {
    Tile board[BH][BW], next[BW], water[BW];   // what the screen shows (the GBA's disp, dispNext, dispWater)
    Mover movers[BA_MOVERS]; int nMovers; struct { int8_t x, y; Tile t; } writes[BA_MOVERS]; int nWrites;
    int phaseLen, phaseT, evPos; bool animating; uint8_t quake;   // quake: frames of Earthquake left (the caller counts it down)
    PopMark pops[BA_POPS]; int nPops;          // the newest BA_POPS pops, oldest first
    BonusMark bonus[BA_BONUSES]; int nBonus;   // the newest bonus awards, oldest first
    uint8_t sfx[8]; int nSfx; char msg[32];    // the last call's sounds and message, for the session to pass on
    // Where msg belongs: MSG_BOTTOM (the bottom screen's banner), MSG_CELL (floats over cell msgX/msgY, from frame msgFrame) or
    // MSG_FIELD (floats mid-field). Set with msg; a later message of the same call replaces all of it.
    uint8_t msgWhere; int8_t msgX, msgY; uint32_t msgFrame;
} BoardAnim;

void boardanim_sync(BoardAnim *a, const Game *g);                                  // show g as it is, stop playing
void boardanim_start(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame);
void boardanim_start_shuffle(BoardAnim *a, const Game *g, uint32_t frame);        // the Earthquake
// A new game's board: every cell drops in from above, columns 3 frames apart (the falling ease), landing as the phase ends.
void boardanim_start_drop(BoardAnim *a, const Game *g, uint32_t frame);
void boardanim_step(BoardAnim *a, const Game *g, const EventLog *log, uint32_t frame);   // once per frame

// Where mover m is drawn at phaseT (the GBA's draw_movers curves). False while it waits for its delay or once done.
bool boardanim_mover_pos(const Mover *m, int phaseT, int *x, int *y);
// A chest being opened (style 2): the frame its lid starts to flip (the mover's first drawn frame; 0 for any other
// mover) and its opacity at phaseT (fading over the remove; 1 for any other mover).
uint32_t boardanim_mover_open(const Mover *m);
float boardanim_mover_alpha(const Mover *m, int phaseT);   // a tossed mover (ease 2) fades out as well
// Radians a tossed mover (ease 2) has turned at phaseT: 0 at its start, 1.5 turns at its end, 0 for any other mover.
float boardanim_mover_spin(const Mover *m, int phaseT);
// The frame a tile tossed off the bottom (or out of the iceberg lane) lands in the sea, the last it is drawn: 0 for any other mover.
uint32_t boardanim_mover_splash(const Mover *m);
// The frame the newest pop of tile `id` started, or 0 if it has none.
uint32_t boardanim_pop_frame(const BoardAnim *a, uint16_t id);

#endif
