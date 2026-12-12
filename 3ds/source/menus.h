// Plain 3DS menu screens (Milestone 4 polishes them): the title, pause, How to Play, the reward choice, the
// placement prompt and game over. They only draw from the Session; the touch buttons and the message banner
// come from dash_draw_controls, drawn after these.
#ifndef HOLDFAST_MENUS_H
#define HOLDFAST_MENUS_H

#include <stdbool.h>
#include <stddef.h>
#include <citro2d.h>
#include "session.h"

void menus_init(C2D_Font font);   // after fieldview_init (the title borrows its sprites); font is shared, not owned
void menus_exit(void);
// The top screen for the title (and How to Play opened from it). False: the app draws the field instead.
// Call it every frame, before menus_draw_bottom: it starts the frame's text.
bool menus_draw_top(const Session *s);
// The bottom screen for every state but the day and night dashboard. False: the app draws dash_draw instead.
bool menus_draw_bottom(const Session *s);
// This frame's cost as text, "Frame: CPU 3.2 ms   GPU 4.1 ms" (citro3d's own timers). The gallery and, in the script
// build, the night dashboard show it.
void menus_frame_times(char *out, size_t n);

#endif
