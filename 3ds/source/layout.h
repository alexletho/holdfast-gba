// Where things sit on the 3DS top screen (400x240). Platform-free so the host tests can check it.
// The board is 7 columns x 5 rows of 32 px cells with the wall above it and the shore and sea below.
#ifndef HOLDFAST_LAYOUT_H
#define HOLDFAST_LAYOUT_H

#include <stdint.h>
#include "game.h"

enum { FX0 = 88, FY0 = 22, CELLPX = 32, WALLH = 22, SHOREH = 22 };

static inline int cell_x(int col) { return FX0 + CELLPX * col; }
// Row WALL_ROW is the wall strip at the top; WATER_ROW (the iceberg lane) sits just below the shore.
static inline int cell_y(int row) {
    if (row == WALL_ROW) return 0;
    if (row == WATER_ROW) return FY0 + BH * CELLPX + SHOREH - 8;
    return FY0 + CELLPX * row;
}
#define SHOT_FRAMES 6   // a shot sprite's flight from the cat to its target (fieldview.c draws it, fxfeed.c times its trail and impact)
// Screen y for a mouse's depth (Q16 rows): the GBA's depth_py with CELLPX as the pitch.
static inline int depth_y(int32_t q16) { return FY0 + (int)(((int64_t)q16 * CELLPX) >> 16); }

#endif
