// Holdfast game rules in portable C (no GBA dependencies).
// Fixed-point everywhere: positions are Q16 tiles, enemy health is Q8 points, time is frames (60 per second),
// and the player's hearts are counted in HALF hearts (10 = 5 hearts).
#ifndef HOLDFAST_GAME_H
#define HOLDFAST_GAME_H

#include <stdint.h>
#include <stdbool.h>

// The board: BW columns, BH rows down from the wall (row -1). Mice come up from the sea at the bottom.
#define BW 7
#define BH 5
#define WALL_ROW (-1)
#define MAX_TIER 4
// Mice alive at once; more wait out at sea until there is room. The GBA's 96 keeps a busy night inside its
// 128 hardware sprites and its CPU; the 3DS (built with HOLDFAST_3DS) draws each mouse as one citro2d sprite
// and holds 240. Mouse indexes are stored in bytes, so 255 at most.
#ifdef HOLDFAST_3DS
#define MAX_ENEMIES 240
#else
#define MAX_ENEMIES 96
#endif
#define MAX_PLAN 512            // mice per night: 2.5 x day + 3 keeps growing up to day ~200
#define MAX_EVENTS 256
#ifdef HOLDFAST_3DS
#define MAX_CEVENTS 256         // combat events in one step: more mice, more of them
#else
#define MAX_CEVENTS 96
#endif
#define FPS 60
#define WEEK 7

enum { K_SENTRY, K_LAUNCHER, K_LANCER, K_FROST, K_CACHE, K_COUNT };
// Iceberg (boulder / asteroid / iceberg by theme). Lives only in the water row under the board (WATER_ROW):
// made by tossing a built slowing piece down into the water, keeps that piece's level, slows enemies in its
// water cell like that piece would. Icebergs move left/right in the water, match 3 to level up, and can be
// tossed off the map, but never go back onto the board.
#define K_ICEBERG 7
#define WATER_ROW BH
#define SEA_DEPTH 2            // the iceberg lane plus one lane of deep water (mice start at its far edge)
enum { W_WALL, W_WINDOW, W_DOOR };
enum { E_GRUNT, E_RUNNER, E_BRUTE, E_BOSS, E_COUNT };
enum { PH_DAY, PH_NIGHT, PH_PERK, PH_PLACE, PH_OVER };
enum { D_UP, D_DOWN, D_LEFT, D_RIGHT };

// Rewards offered after each boss. P_PLACE = "put a ready-made piece on the board" (see Offer.kind/tier).
// P_HEARTS = "+N max hearts (and heal N)", N in Offer.tier. Game.perks counts only the first P_TRACKED
// rewards (that keeps older saves loadable); P_HEARTS can repeat, so it doesn't need counting.
enum {
    P_EXTRA_MOVES, P_FORTIFY, P_LONG_SENTRIES, P_PIERCING /* retired, never offered */, P_QUICK_LANCERS,
    P_BITING_FROST, P_RICH_CACHES, P_REINFORCEMENTS, P_NEW_DOOR, P_NEW_WINDOW,
    P_EXTRA_CHOICE, P_PLACE, P_TRACKED, P_HEARTS = P_TRACKED,
    P_DEEP_WATER,   // not in Game.perks (that would move the save layout): kept in Game.deepWater
    P_COUNT
};
typedef struct { uint8_t perk, kind, tier; } Offer;
#define HEARTS_CAP 50           // max hearts can grow to 25 (in half hearts)

// Weekly events: may start on any day of a week and last until that week's boss is beaten.
enum {
    EVT_NONE, EVT_FOG, EVT_HEAT, EVT_STORM, EVT_COLD, EVT_MOON, EVT_TAILWIND, EVT_BOUNTY, EVT_SWARM, EVT_IRON,
    EVT_MOB,   // the boss brings a mob of mice (normally it comes alone)
    EVT_QUAKE,      // Earthquake: the board shuffles at every dawn
    EVT_FESTIVAL,   // Festival: +20 moves on the day it starts, 40% more mice every night
    EVT_COUNT
};

// Move results.
enum { OK = 0, ERR_NOT_DAY, ERR_NO_MOVES, ERR_EMPTY, ERR_SAME, ERR_CANT_LEAVE, ERR_HEARTS_FULL, ERR_NOT_DOOR,
       ERR_NO_LAND, ERR_WATER_TAKEN };

typedef struct { uint16_t id; uint8_t kind, tier; } Tile;   // id == 0 means empty

typedef struct {
    int32_t y;          // Q16 rows; starts below the board and decreases toward the wall
    int32_t hp, maxhp;  // Q8 points
    uint16_t id;
    uint8_t type, col, slowed, flash;
} Enemy;

typedef struct { uint16_t frame; uint8_t type, col; } Spawn;

// What the screen needs to animate one player action, in order.
enum {
    EV_SWAP,      // a <-> b (ay/by may be WALL_ROW)
    EV_REMOVE,    // tile at a removed; value = style (0 toss toward (bx,by) direction, 1 heal, 2 open)
    EV_CONSUME,   // tile at a flies into merge target b
    EV_MERGE,     // tile at a becomes `tile` (one level up)
    EV_FALL,      // `tile` moves from a to b; ay < 0 means it drops out of the wall (-1) or from above it
    EV_STEP_END,  // finished one merge+fall round
    EV_BONUS,     // value = moves gained at a (ax < 0: no position); tile.kind = reason (0 big match, 1 combo, 2 cache)
    EV_HEAL,      // value = half hearts gained
    EV_UPGRADED,  // tile at a replaced by `tile`
    EV_WALL       // wall column ax changed
};
typedef struct { uint8_t type; int8_t ax, ay, bx, by; Tile tile; int16_t value; } Event;
typedef struct { Event e[MAX_EVENTS]; int n; } EventLog;

enum { CE_SHOT, CE_DIED, CE_BASEHIT, CE_BURST, CE_NIGHT_OVER };   // CE_SHOT: value = the target's lane
typedef struct { uint8_t type, kind, tier, etype; int8_t x, y; uint16_t enemyId; int32_t ey; int16_t value; } CEvent;
typedef struct { CEvent e[MAX_CEVENTS]; int n; } CombatLog;

typedef struct {
    Tile board[BH][BW];
    Tile next[BW];          // the tile waiting inside the wall for each column
    uint8_t wall[BW];
    int16_t day, moves, hearts, maxHearts;   // hearts in half hearts
    uint8_t phase;
    Enemy enemies[MAX_ENEMIES];
    uint8_t nEnemies;
    Spawn plan[MAX_PLAN];
    uint16_t nPlan, nextSpawn;
    uint32_t nightFrames;
    int16_t cooldown[BH][BW];
    uint8_t perks[P_TRACKED];
    Offer offered[3];
    uint8_t nOffered;
    Tile pending;            // piece waiting to be placed (PH_PLACE)
    uint8_t event, eventWeek;   // active event, and the week (0-based) it belongs to
    int16_t nightDamage;     // half hearts lost last night (decides tomorrow's moves)
    int16_t lastDayMoves;    // moves granted at the start of the current day
    uint32_t rng;
    uint16_t nextId, nextEnemyId;
    Tile water[BW];          // the water row under the board: icebergs (id 0 = open water). Added in save v5.
    // Added in save v10 (HFLA): this run's stats for the summary at the end, and the next Rat King's lane.
    uint32_t miceBeaten, merges;
    uint16_t kingsBeaten, heartsLost;   // hearts in half hearts
    uint8_t bossLane;        // 1..BW: the lane the next Rat King comes up (picked the day before), 0 = not yet
    uint8_t bestCombo;       // most matches set off by a single move
    uint8_t bountyPct;       // Bounty Week: how much more chests pay (8, 10 or 12 %). Fits in old padding: saves keep their size.
    uint8_t deepWater;       // Deep Water taken (icebergs slow 25% more). Also in old padding.
} Game;

void game_new(Game *g, uint32_t seed);
const Tile *game_tile_at(const Game *g, int x, int y);   // y may be WALL_ROW or WATER_ROW
int  game_move(Game *g, int x, int y, int dir, EventLog *log);
int  game_open_cache(Game *g, int x, int y, EventLog *log);
void game_end_day(Game *g);
void game_step_night(Game *g, CombatLog *log);            // one frame
void game_choose_perk(Game *g, int index, EventLog *log);
void game_place(Game *g, int x, int y, EventLog *log);    // PH_PLACE: put the pending piece here
bool game_hint(const Game *g, int *x, int *y, int *dir);
// Cells a piece covers (for highlighting). Returns count written to xs/ys.
int  game_range(const Game *g, int x, int y, int8_t *xs, int8_t *ys);
bool game_is_boss_day(int day);
int  game_moves_per_day(const Game *g);
bool game_day_is_over(const Game *g);   // no moves and nothing to cash in
int  game_cache_moves(const Game *g, int tier);
int  game_frost_slow(const Game *g, int tier);
bool game_preview_hidden(const Game *g);
int  game_enemy_damage(int type);       // half hearts
int  game_iceberg_slow(const Game *g, int tier);   // percent, with Deep Water
int  game_rich_pct(const Game *g);      // Deep Pockets: % more from chests (0 = not taken)
int  game_bounty_pct(const Game *g);    // Bounty Week: % more from chests (0 = not this week)
int  game_boss_lane(const Game *g);     // 1..BW if a Rat King is coming tomorrow or tonight, else 0

// Balance tables (shared with the UI for descriptions).
extern const int16_t BAL_FROST_SLOW[MAX_TIER + 1];
extern const int16_t BAL_CACHE_MOVES[MAX_TIER + 1];
extern const int8_t BAL_SENTRY_RANGE[MAX_TIER + 1];

#endif
