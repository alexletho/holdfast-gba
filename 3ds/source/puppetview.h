// Draws puppets (rig.h) with citro2d from the parts atlas, romfs:/gfx/parts.t3x.
#ifndef HOLDFAST_PUPPETVIEW_H
#define HOLDFAST_PUPPETVIEW_H

#include "rig.h"

void puppetview_init(void);   // after romfsInit and C2D_Init; stops (svcBreak) if the atlas and rigdata.c disagree
void puppetview_exit(void);
// The rig posed as p, its origin (the cell's top-left) at (ox, oy), scaled by (sx, sy) around it, faded by alpha.
void puppet_draw(const Rig *r, const Pose *p, float ox, float oy, float sx, float sy, float alpha);

#endif
