// Game-only test scenarios shared by the desktop GBA preview (host_run) and the 3DS script mode.
// They set up rules state only; the caller refreshes its own display afterwards.
#ifndef HOLDFAST_SCENARIOS_H
#define HOLDFAST_SCENARIOS_H

#include "../source/game.h"

void scen_mixed(Game *g);     // one row of each kind of cat, levels I-IV
void scen_mice(Game *g);      // tough mice (all four types) in every column, spread over the board and the sea; every fourth lane is a Rat King
void scen_frail(Game *g);     // two frail mice in every lane (one hit each), coming up the board: deaths for the poofs
void scen_endnight(Game *g);  // no mice left and none planned: the night ends
void scen_crowd(Game *g);     // a full field: MAX_ENEMIES tough mice in every lane, board and sea (a quarter, 60 of the 3DS's 240, are Rat Kings)
void scen_boss(Game *g);      // the Rat King half-way up column 3 (needs night), day 14 health
void scen_walls(Game *g);     // a window in columns 1 and 5, a door in 3, a cat waiting behind each
void scen_match(Game *g);     // a day board with no match on it, and: S I at (1,2) (2,2) (4,2) around a Frost I at (3,2) with a S I under it (3,3) (UP from the cursor start merges four), a chest II at (5,4), a spare S I at (0,4) to toss, a Yarn at (6,0); 20 moves
void scen_burst(Game *g);     // night: a Rat King one step from the wall in lane 4, among whatever mice there are (it bursts at once)
void scen_hearts(Game *g, int halves);   // hearts left, in half hearts (1 = one hit from the end)

#endif
