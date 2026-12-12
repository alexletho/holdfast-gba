// The coach: the guide's first-launch tips and the weekly event announcements, as source/main.c's Coach section
// (coach_once, coach_force, coach_enemy_tips, coach_build, coach_show_next, coach_update), logic only: the
// bubble and the spotlight are drawn from Coach and coach_spot by the app.
// Tips are modal: while one shows (Coach.active) day and night input go only to the coach and the night does not step.
#ifndef HOLDFAST_COACH_H
#define HOLDFAST_COACH_H

#include <stdint.h>
#include <stdbool.h>

// As source/main.c:42. Only the SEEN_* ids below 16 are ever stored in Session.seen; COACH_EVENT + event is queued
// by coach_force and never marked seen.
enum { SEEN_WELCOME = 0, SEEN_DOOR = 1, SEEN_HEAL = 2, SEEN_FAMILY = 3, SEEN_ENEMY = 8, SEEN_MOVES = 12, SEEN_BLOCK = 13, COACH_EVENT = 32 };

typedef struct { uint8_t id; int8_t x, y; } CoachItem;
typedef struct { CoachItem q[20]; int n; bool active; CoachItem cur; int chars; char title[40], text[200]; } Coach;

struct Session;
struct Input;

void coach_reset(struct Session *s);                           // empties the queue and closes the tip (a game starts)
void coach_once(struct Session *s, int bit, int x, int y);     // skipped when tips are off or the tip was seen; marks it seen
void coach_force(struct Session *s, int id);                   // event announcements: always
void coach_enemy_tips(struct Session *s);                      // a tip for each enemy type in tonight's plan, then the first iceberg
void coach_notice_builds(struct Session *s);                   // a family tip for each first build in dayLog (GBA notice_builds)
// One frame: shows the next queued tip once the board's playback is over and it is not night, types it, takes A/B/SELECT.
// True while a tip owned this frame's input (the frame that closes the last one included).
bool coach_frame(struct Session *s, const struct Input *in);

// What the top screen lights up for the tip on show (cells: x0,y0 inclusive, x1,y1 exclusive; WALL_ROW is row -1).
typedef struct { int kind; int x0, y0, x1, y1; int nCells; int8_t cx[35], cy[35]; } CoachSpot;   // kind 0 none, 1 rect in cells, 2 cell list (a cat's range)
CoachSpot coach_spot(const struct Session *s);

#endif
