// What the 3DS bottom screen says and where its touch buttons sit. Platform-free so the host tests can check it;
// dash.c does the drawing.
#ifndef HOLDFAST_DASH_TEXT_H
#define HOLDFAST_DASH_TEXT_H

#include <stdint.h>
#include "session.h"

typedef struct { int16_t x, y, w, h; uint8_t action; } TouchButton;
#define DASH_MAX_BUTTONS 8

// True while the guide's tip owns the bottom screen (the bubble and its Next / Tips off buttons): in any play phase but
// game over. dash_buttons, the bubble and the menus' own bottom screens all go by this, so they cannot disagree.
int dash_tip_shows(const Session *s);
// The buttons for the current state. Day: Undo, Start night, Menu. Night: 1x, 2x, 4x, Menu. Reward: one per offer.
// Placing a reward: none. Game over: Menu (labelled Title).
// Title and pause: one per item. Returns the count written (at most max).
int dash_buttons(const Session *s, TouchButton *out, int max);
// The action of the button containing (tx, ty), or TA_NONE.
uint8_t dash_hit(const Session *s, int tx, int ty);
// Label of a button from dash_buttons (points to out, or to a constant string).
const char *dash_button_label(const Session *s, uint8_t action, char *out, int cap);
// True when the button is the highlighted one (current speed, current menu item).
int dash_button_on(const Session *s, uint8_t action);
// False when the button would do nothing now and is drawn dimmed: Undo with nothing to undo, Continue without a run.
int dash_button_enabled(const Session *s, uint8_t action);
// Top of the message banner (8, y, 304 x DASH_BANNER_H), placed clear of the buttons; -1 when no banner is shown.
int dash_banner_y(const Session *s);
#define DASH_BANNER_H 22
// Height of the banner: DASH_BANNER_H for one line, taller for a long message (an event announcement), which wraps.
int dash_banner_h(const Session *s);
// Night: the Rat King's health in whole points while it is on the field (the GBA's side panel), else -1.
int dash_boss_hp(const Session *s);
// What the cursor is on: a title ("Gun Cat III") and a line of detail. The GBA's describe_cursor, split in two.
void dash_cursor_text(const Session *s, char *title, int titleCap, char *body, int bodyCap);
// Night: mice still to kill (alive and not yet spawned), the night's total, and the left count per enemy type.
void dash_night_stats(const Session *s, int *left, int *total, int perType[E_COUNT]);

// The GBA's first-move hint ("Hint: press A, then RIGHT" / "...DOWN"), or NULL: it shows where the GBA's info bar shows it, when no
// message is up, the phase is neither night nor placing, and the session's hintDir is set.
const char *dash_hint_text(const Session *s);

// The menus' own lines (the GBA's wording; menus.c draws them). Some depend on `variant`: DM_PLACE_HINT is 1 for an iceberg.
enum { DM_SCORES, DM_TITLE_HINT0, DM_TITLE_HINT1, DM_PAUSED, DM_PAUSE_HINT0, DM_PAUSE_HINT1, DM_PLACE_TITLE, DM_PLACE_HINT, DM_OVER_HINT,
       DM_OVER_BEST, DM_YOU, DM_SUM_MICE, DM_SUM_KINGS, DM_SUM_MERGES, DM_SUM_COMBO, DM_SUM_HEARTS, DM_SUM_CAT, DM_NONE_YET, DM_NONE,
       DM_REWARD_HEAD /* "%s beaten! Choose a reward" */, DM_OVER_HEAD /* "The %s has fallen" */,
       DM_REWARD_HINT /* "Tap a reward to select it, tap again to take it" */ };
const char *dash_menu_text(int id, int variant);
// How to Play's footer: the page and the way back, "< 4/9 >     B: back" (an arrow only where there is a page that way).
void dash_help_footer(const Session *s, char *out, int cap);
// The title's scores panel ends here (the buttons begin below it).
#define DASH_SCORES_BOTTOM 72

#endif
