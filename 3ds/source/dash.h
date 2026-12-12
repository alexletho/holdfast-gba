// The 3DS bottom screen: the dashboard (day, hearts, moves, what the cursor is on, what is next in the wall,
// night progress) and the touch buttons. Layout and wording are in dash_text.c; this file only draws.
#ifndef HOLDFAST_DASH_H
#define HOLDFAST_DASH_H

#include <stdint.h>
#include <citro2d.h>
#include "session.h"

// Loads romfs:/gfx/ui.t3x. Call after romfsInit and C2D_Init, and after fieldview_init (the cards reuse its
// sprites). `font` is the app's system font (NULL = the default font); it is shared, not owned.
void dash_init(C2D_Font font);
// The day or night dashboard (the menus draw the other screens): once per frame, with the bottom target already
// set as the scene. Ends with dash_draw_controls.
void dash_draw(const Session *s);
// The touch buttons for the current state, then the message banner on top. After a menus_* view.
void dash_draw_controls(const Session *s);
void dash_exit(void);

// The dashboard's look, shared with the menus (menus.c): rounded panels, the sheet's icons and the logo.
enum { DASH_ICON_HEART, DASH_ICON_MOVES, DASH_ICON_SUN, DASH_ICON_MOON };
void dash_rrect(float x, float y, float w, float h, float r, uint32_t color);   // a solid rounded rectangle (opaque colours only)
void dash_icon(int icon, float x, float y, float size);                         // a DASH_ICON_* drawn size x size with its top-left at (x, y)
void dash_logo(float x, float y);                                               // the Holdfast logo, 300 x 90, top-left at (x, y)

#endif
