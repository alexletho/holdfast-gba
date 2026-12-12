// The 3DS top screen: the field (wall, board, shore, sea, mice, shots, cursor), drawn with citro2d.
// Named fieldview.* because tex3ds generates its own field.h from gfx/field.t3s.
#ifndef HOLDFAST_FIELDVIEW_H
#define HOLDFAST_FIELDVIEW_H

#include <citro2d.h>
#include "session.h"

void fieldview_init(C2D_Font font);        // loads romfs:/gfx/field.t3x; call after romfsInit and C2D_Init (font may be NULL)
void fieldview_draw(const Session *s);     // once per frame, with the top target already set as the scene
void fieldview_exit(void);
// The title's top screen scene: the field alive (cats idle by s->idleFull, the sea moving, light by the time of day of the board)
// without cursor, mice, shots or text. The board is the saved run's if s->hasGame, else a seeded demo.
void fieldview_draw_title(const Session *s);
void fieldview_draw_sample(const Session *s);   // the gallery top screen
// A board piece or a mouse as a card icon for the bottom screen and the menus: a still pose of its puppet, `size` px wide
// at (x, y). Nothing for an empty tile.
void fieldview_draw_tile_icon(Tile t, float x, float y, float size);
void fieldview_draw_enemy_icon(int type, float x, float y, float size);

#endif
