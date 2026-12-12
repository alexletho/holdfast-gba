// What the night remembers for the screen: each cat's last shot and the side it faced, and the mice still fading out
// after dying or biting the wall. Fed with each frame's combat events (Session.night); platform-free (host-tested).
#ifndef HOLDFAST_NIGHTANIM_H
#define HOLDFAST_NIGHTANIM_H

#include <stdbool.h>
#include <stdint.h>
#include "game.h"

#define GHOST_DIE_FRAMES 10    // a mouse that died squashes flat and fades
#define GHOST_BITE_FRAMES 10   // a mouse that bit the wall lunges up and fades
#define MAX_GHOSTS 64

// A mouse leaving the field. start = the frame it began (0 = empty slot); y in Q16 rows; kind: 0 died, 1 bit the wall.
typedef struct { uint8_t type, col; int32_t y; uint16_t id; uint32_t start; uint8_t kind; } MouseGhost;

typedef struct {
    MouseGhost ghosts[MAX_GHOSTS];   // a ring: a full pool reuses its oldest slot
    uint32_t shot[BH][BW]; int8_t shotDir[BH][BW];   // last swipe/shot per board cell, and the side it faced (-1 left, 1 right)
    uint32_t flinch, cheer;                           // whole-board reactions (Task 9)
    uint8_t nextGhost;
} NightAnim;

void nightanim_reset(NightAnim *a);
// One frame's combat events, `frame` being the frame number they are drawn with. tookDamage: the base was hit this night.
void nightanim_events(NightAnim *a, const Game *g, const CEvent *ev, int n, uint32_t frame, bool tookDamage);
// Is this ghost still on screen at `frame`?
bool nightanim_ghost_live(const MouseGhost *g, uint32_t frame);

#endif
