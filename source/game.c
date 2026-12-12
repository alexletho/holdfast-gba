// Holdfast rules in C (GBA version).
#include "game.h"
#include <string.h>

#define Q16 65536
#define Q8 256

// ---- Balance -------------------------------------------------------------

static const int START_MOVES = 10, START_HEARTS = 14, START_MAX_HEARTS = 20;   // hearts in halves: 7 of 10
static const int8_t EXTRA_BONUS[MAX_TIER] = {1, 3, 9, 27};        // moves per tile beyond 3, by matched tier
static const int8_t EXTRA_BONUS_CACHE[MAX_TIER] = {1, 4, 12, 60};  // the same for chests
const int16_t BAL_CACHE_MOVES[MAX_TIER + 1] = {0, 3, 12, 50, 250};   // Silver 50, Gold 250
const int8_t BAL_SENTRY_RANGE[MAX_TIER + 1] = {0, 1, 1, 1, 1};   // always the 8 cells around (and its own)
const int16_t BAL_FROST_SLOW[MAX_TIER + 1] = {0, 25, 40, 55, 65};        // percent (Ice Cats and Iceberg Cats)
// Frames between shots: every level fires twice as fast.
static const int16_t SENTRY_INTERVAL[MAX_TIER + 1] = {0, 64, 32, 16, 8};
static const int16_t LAUNCHER_INTERVAL[MAX_TIER + 1] = {0, 128, 64, 32, 16};
static const int16_t LANCER_INTERVAL[MAX_TIER + 1] = {0, 248, 124, 62, 31};
static const int32_t SENTRY_DMG = 1 * Q8, LAUNCHER_DMG = 2 * Q8, LANCER_DMG = 3 * Q8;
static const int32_t BITING_FROST_PER_FRAME = 3;                  // ~0.8 hp/s in Q8
// Q16 cells per frame: a Mouse walks 1 cell/s; Shrews 2x as fast, Rats 1.2x slower.
// The Rat King walks at 11/16 of a Mouse's speed.
static const int32_t SPEED[E_COUNT] = {1092, 2184, 910, 751};
// Damage by class, in half hearts: basic 1, fast 1/2, armored 1 1/2. The Rat King hits like a Mouse
// (the Rat King does the same damage as a Mouse). Doors take double from all of them.
static const int16_t DAMAGE[E_COUNT] = {2, 1, 3, 2};
static const uint8_t START_WALL[BW] = {W_WALL, W_WALL, W_WALL, W_DOOR, W_WALL, W_WALL, W_WALL};   // windows only come as rewards
static const int EVENT_CHANCE = 15;                                  // % per day, if none yet this week

bool game_is_boss_day(int day) { return day % WEEK == 0; }
int game_enemy_damage(int type) { return DAMAGE[type]; }
static int week_of(int day) { return (day - 1) / WEEK; }
// When the Rat King dies it bursts into 0.7 x day Mice, rounded up.
static int boss_split(int day) { return (7 * day + 9) / 10; }
// Health in hits: Tower Cats hit for 1, Gun Cats 2, Archer Cats 3, so a Mouse or a Shrew dies to 2 Tower hits
// or 1 of anything else, a Rat to 4 Tower hits or 2 of anything else.
static int32_t enemy_hp(int type, int day) {
    int32_t base;
    switch (type) {
    case E_GRUNT: base = 2; break;
    case E_RUNNER: base = 2; break;   // fast, but as tough as a Mouse
    case E_BRUTE: base = 4; break;
    default: return (13 + 32 * day / 15) * Q8;   // Rat King: 13 + 1.6 x (day x 4/3): 27 on day 7, 42 on day 14
    }
    return base * Q8;   // never grows: nights get harder through more mice and +1% speed a day
}

// ---- Events ----------------------------------------------------------------

static int32_t speed_pct(const Game *g) {
    int32_t p = 100 + (g->day - 1);   // 1% faster every day, with no limit
    if (g->event == EVT_HEAT) p = p * 125 / 100;
    if (g->event == EVT_STORM) p = p * 90 / 100;
    if (g->event == EVT_COLD) p = p * 80 / 100;
    return p;
}
static int wave_size(const Game *g) {
    int n = (6 + 5 * g->day) / 2;   // 2.5 x day + 3
    if (g->event == EVT_MOON || g->event == EVT_FESTIVAL) n = n * 14 / 10;
    return n;
}
bool game_preview_hidden(const Game *g) { return g->event == EVT_FOG; }

// ---- Random --------------------------------------------------------------

static uint32_t rnd(Game *g) {
    uint32_t x = g->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g->rng = x ? x : 0x9E3779B9u;
    return g->rng;
}
static int rnd_int(Game *g, int n) { return (int)((rnd(g) >> 8) % (uint32_t)n); }

// ---- Helpers -------------------------------------------------------------

static Tile raw_tile(Game *g) {
    Tile t = { g->nextId++, (uint8_t)rnd_int(g, K_COUNT), 0 };
    if (g->nextId == 0) g->nextId = 1;
    return t;
}

static bool in_board(int x, int y) { return x >= 0 && y >= 0 && x < BW && y < BH; }
static bool matches(const Tile *a, const Tile *b) { return a->id && b->id && a->kind == b->kind && a->tier == b->tier; }
static bool is_defender(const Tile *t) { return t->id && t->tier > 0 && (t->kind == K_SENTRY || t->kind == K_LAUNCHER || t->kind == K_LANCER); }

const Tile *game_tile_at(const Game *g, int x, int y) {
    static const Tile empty = {0, 0, 0};
    if (x < 0 || x >= BW) return &empty;
    if (y == WALL_ROW) return &g->next[x];
    if (y == WATER_ROW) return &g->water[x];
    if (y < 0 || y >= BH) return &empty;
    return &g->board[y][x];
}

static void ev(EventLog *log, uint8_t type, int ax, int ay, int bx, int by, Tile t, int value) {
    if (!log || log->n >= MAX_EVENTS) return;
    Event *e = &log->e[log->n++];
    e->type = type; e->ax = (int8_t)ax; e->ay = (int8_t)ay; e->bx = (int8_t)bx; e->by = (int8_t)by;
    e->tile = t; e->value = (int16_t)value;
}
static const Tile NO_TILE = {0, 0, 0};

// 10 moves after a perfect night, 9 if you lost up to 1 heart, 8 up to 2 hearts, otherwise 7.
int game_moves_per_day(const Game *g) {
    int base = g->nightDamage == 0 ? 10 : g->nightDamage <= 2 ? 9 : g->nightDamage <= 4 ? 8 : 7;
    return base + 2 * g->perks[P_EXTRA_MOVES] + (g->event == EVT_BOUNTY ? 1 : 0);
}

// Deep Pockets and Bounty Week each add 8, 10 or 12 % (rolled when offered / when the week starts), rounded.
int game_rich_pct(const Game *g) {
    int p = g->perks[P_RICH_CACHES];
    return p == 0 ? 0 : p < 8 ? 10 : p;   // older saves stored just "taken" (1): count it as 10 %
}
int game_bounty_pct(const Game *g) { return g->event != EVT_BOUNTY ? 0 : g->bountyPct ? g->bountyPct : 10; }
int game_cache_moves(const Game *g, int tier) {
    int m = BAL_CACHE_MOVES[tier];
    int pct = game_rich_pct(g) + game_bounty_pct(g);
    return m + (m * pct + 50) / 100;
}
int game_frost_slow(const Game *g, int tier) {
    int s = BAL_FROST_SLOW[tier];
    return g->event == EVT_HEAT ? s * 6 / 10 : s;
}
int game_iceberg_slow(const Game *g, int tier) {   // Deep Water: icebergs slow 25% more (never past 85%)
    int s = BAL_FROST_SLOW[tier];
    if (g->deepWater) s = s * 125 / 100 > 85 ? 85 : s * 125 / 100;
    return g->event == EVT_HEAT ? s * 6 / 10 : s;
}

static int sentry_range(const Game *g, int tier) {
    (void)g;
    return BAL_SENTRY_RANGE[tier];   // nothing changes it: perks and events touch fire rate instead
}

static int interval(const Game *g, const Tile *t) {
    int v;
    switch (t->kind) {
    case K_SENTRY:
        v = SENTRY_INTERVAL[t->tier];
        if (g->perks[P_LONG_SENTRIES]) v = v * 75 / 100;   // "Quick Paws"
        if (g->event == EVT_COLD) v = v * 115 / 100;
        if (g->event == EVT_FOG) v = v * 120 / 100;
        break;
    case K_LAUNCHER: v = LAUNCHER_INTERVAL[t->tier]; if (g->event == EVT_STORM) v = v * 125 / 100; break;
    case K_LANCER:
        v = LANCER_INTERVAL[t->tier];
        if (g->perks[P_QUICK_LANCERS]) v = v * 65 / 100;
        if (g->event == EVT_STORM) v = v * 125 / 100;
        break;
    default: return 30000;
    }
    if (g->event == EVT_TAILWIND) v = v * 80 / 100;
    return v;
}

// ---- Matching ------------------------------------------------------------
// Cells are indexed over an 8-row grid: row 0 is the wall row, rows 1..7 the board.

#define GROWS (BH + 1)
#define CELL(x, y) (((y) + 1) * BW + (x))
#define NCELLS (GROWS * BW)

static int uf_find(int *p, int a) { while (p[a] != a) { p[a] = p[p[a]]; a = p[a]; } return a; }

// Fills group[c] with a group id (root) for every matched cell, or -1. Returns number of groups.
static int find_groups(const Game *g, int *group) {
    int parent[NCELLS];
    bool inRun[NCELLS];
    for (int i = 0; i < NCELLS; i++) { parent[i] = i; inRun[i] = false; }

    for (int y = 0; y < BH; y++) {
        int x = 0;
        while (x < BW) {
            const Tile *t = &g->board[y][x];
            int len = 1;
            if (t->id && t->tier < MAX_TIER)
                while (x + len < BW && matches(t, &g->board[y][x + len])) len++;
            if (t->id && t->tier < MAX_TIER && len >= 3)
                for (int i = 0; i < len; i++) {
                    inRun[CELL(x + i, y)] = true;
                    if (i) parent[uf_find(parent, CELL(x + i, y))] = uf_find(parent, CELL(x, y));
                }
            x += len;
        }
    }
    // Vertical runs, starting inside the wall where there's a door.
    for (int x = 0; x < BW; x++) {
        int y = g->wall[x] == W_DOOR ? WALL_ROW : 0;
        while (y < BH) {
            const Tile *t = game_tile_at(g, x, y);
            int len = 1;
            if (t->id && t->tier < MAX_TIER)
                while (y + len < BH && matches(t, game_tile_at(g, x, y + len))) len++;
            if (t->id && t->tier < MAX_TIER && len >= 3)
                for (int i = 0; i < len; i++) {
                    inRun[CELL(x, y + i)] = true;
                    if (i) parent[uf_find(parent, CELL(x, y + i))] = uf_find(parent, CELL(x, y));
                }
            y += len;
        }
    }
    int count = 0;
    bool seenRoot[NCELLS] = {false};
    for (int i = 0; i < NCELLS; i++) {
        if (!inRun[i]) { group[i] = -1; continue; }
        int r = uf_find(parent, i);
        group[i] = r;
        if (!seenRoot[r]) { seenRoot[r] = true; count++; }
    }
    return count;
}

// Tiles fall toward the enemy side; new tiles come out of the wall.
static void gravity(Game *g, EventLog *log) {
    for (int x = 0; x < BW; x++) {
        int write = BH - 1;
        for (int y = BH - 1; y >= 0; y--) {
            Tile t = g->board[y][x];
            if (!t.id) continue;
            if (y != write) {
                g->board[write][x] = t;
                g->board[y][x] = NO_TILE;
                ev(log, EV_FALL, x, y, x, write, t, 0);
            }
            write--;
        }
        int empty = write + 1;
        for (int y = write; y >= 0; y--) {
            Tile t = g->next[x];
            g->next[x] = raw_tile(g);
            g->board[y][x] = t;
            ev(log, EV_FALL, x, -(empty - y), x, y, t, 0);   // -1 = straight out of the wall
        }
    }
}

static bool contains_id(const uint16_t *ids, int n, uint16_t id) {
    for (int i = 0; i < n; i++) if (ids[i] == id) return true;
    return false;
}

// Drop, merge, refill until stable.
static void settle(Game *g, const uint16_t *prefer, int nPrefer, EventLog *log) {
    gravity(g, log);
    ev(log, EV_STEP_END, 0, 0, 0, 0, NO_TILE, 0);
    int totalGroups = 0;
    int group[NCELLS];
    for (int guard = 0; guard < 40; guard++) {
        int n = find_groups(g, group);
        if (n == 0) break;
        totalGroups += n;
        bool done[NCELLS] = {false};
        for (int c = 0; c < NCELLS; c++) {
            if (group[c] < 0 || done[group[c]]) continue;
            int root = group[c];
            done[root] = true;
            int cx[NCELLS], cy[NCELLS], count = 0;
            int tx = -1, ty = -1;
            for (int i = 0; i < NCELLS; i++) {
                if (group[i] != root) continue;
                int x = i % BW, y = i / BW - 1;
                cx[count] = x; cy[count] = y; count++;
                if (y < 0) continue;
                if (contains_id(prefer, nPrefer, g->board[y][x].id)) { tx = x; ty = y; }
            }
            if (tx < 0) {   // bottom-most, then left-most
                for (int i = 0; i < count; i++) {
                    if (cy[i] < 0) continue;
                    if (tx < 0 || cy[i] > ty || (cy[i] == ty && cx[i] < tx)) { tx = cx[i]; ty = cy[i]; }
                }
            }
            Tile target = g->board[ty][tx];
            int oldTier = target.tier;
            for (int i = 0; i < count; i++) {
                if (cx[i] == tx && cy[i] == ty) continue;
                ev(log, EV_CONSUME, cx[i], cy[i], tx, ty, *game_tile_at(g, cx[i], cy[i]), 0);
                if (cy[i] == WALL_ROW) g->next[cx[i]] = raw_tile(g);
                else g->board[cy[i]][cx[i]] = NO_TILE;
            }
            target.tier++;
            g->board[ty][tx] = target;
            ev(log, EV_MERGE, tx, ty, tx, ty, target, count);
            g->merges++;
            int extra = count - 3;
            if (extra > 0) {
                int gain = extra * (target.kind == K_CACHE ? EXTRA_BONUS_CACHE[oldTier] : EXTRA_BONUS[oldTier]);
                g->moves += gain;
                Tile r = {0, 0, 0};
                ev(log, EV_BONUS, tx, ty, 0, 0, r, gain);
            }
        }
        nPrefer = 0;
        gravity(g, log);
        ev(log, EV_STEP_END, 0, 0, 0, 0, NO_TILE, 0);
    }
    if (totalGroups > g->bestCombo) g->bestCombo = (uint8_t)(totalGroups > 255 ? 255 : totalGroups);
    if (totalGroups > 2) {
        int gain = totalGroups - 2;
        g->moves += gain;
        Tile r = {0, 1, 0};
        ev(log, EV_BONUS, -1, -1, 0, 0, r, gain);
    }
}

// Three or more icebergs of the same level side by side in the water merge into one, a level up,
// where `prefer` is (the iceberg just moved), else the leftmost. The water has no gravity.
static void settle_water(Game *g, uint16_t prefer, EventLog *log) {
    for (int guard = 0; guard < 8; guard++) {
        bool merged = false;
        for (int x = 0; x < BW;) {
            const Tile *t = &g->water[x];
            int len = 1;
            if (t->id && t->tier < MAX_TIER)
                while (x + len < BW && matches(t, &g->water[x + len])) len++;
            if (t->id && t->tier < MAX_TIER && len >= 3) {
                int tx = x;
                for (int i = 0; i < len; i++) if (g->water[x + i].id == prefer) tx = x + i;
                Tile target = g->water[tx];
                for (int i = 0; i < len; i++) {
                    if (x + i == tx) continue;
                    ev(log, EV_CONSUME, x + i, WATER_ROW, tx, WATER_ROW, g->water[x + i], 0);
                    g->water[x + i] = NO_TILE;
                }
                target.tier++;
                g->water[tx] = target;
                ev(log, EV_MERGE, tx, WATER_ROW, tx, WATER_ROW, target, len);
                g->merges++;
                prefer = target.id;
                merged = true;
            }
            x += len;
        }
        if (!merged) break;
        ev(log, EV_STEP_END, 0, 0, 0, 0, NO_TILE, 0);
    }
}

// ---- Setup ---------------------------------------------------------------

static void plan_wave(Game *g);

// Each day there's a chance a weekly event begins, if the week hasn't had one yet.
static void maybe_start_event(Game *g) {
    int week = week_of(g->day);
    if (g->event != EVT_NONE || g->eventWeek == week + 1) return;
    if (rnd_int(g, 100) >= EVENT_CHANCE) return;
    // Harmful weeks are twice as likely as helpful ones (Tailwind, Bounty, Cold Snap).
    static const uint8_t HARMFUL[] = {EVT_FOG, EVT_HEAT, EVT_STORM, EVT_MOON, EVT_SWARM, EVT_IRON, EVT_MOB, EVT_QUAKE};
    static const uint8_t HELPFUL[] = {EVT_TAILWIND, EVT_BOUNTY, EVT_COLD, EVT_FESTIVAL};
    if (rnd_int(g, 3) < 2) g->event = HARMFUL[rnd_int(g, (int)sizeof HARMFUL)];
    else g->event = HELPFUL[rnd_int(g, (int)sizeof HELPFUL)];
    if (g->event == EVT_BOUNTY) g->bountyPct = (uint8_t)(8 + 2 * rnd_int(g, 3));
    if (g->event == EVT_FESTIVAL) g->moves += 20;
    g->eventWeek = (uint8_t)(week + 1);
}

void game_new(Game *g, uint32_t seed) {
    memset(g, 0, sizeof *g);
    g->rng = seed ? seed : 1;
    g->nextId = 1;
    g->nextEnemyId = 1;
    g->day = 1;
    g->moves = START_MOVES;
    g->lastDayMoves = START_MOVES;
    g->hearts = START_HEARTS;
    g->maxHearts = START_MAX_HEARTS;
    g->phase = PH_DAY;
    memcpy(g->wall, START_WALL, sizeof g->wall);
    for (int x = 0; x < BW; x++) g->next[x] = raw_tile(g);
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            Tile t = raw_tile(g);
            for (int tries = 0; tries < 20; tries++) {
                bool h = x >= 2 && matches(&t, &g->board[y][x - 1]) && matches(&t, &g->board[y][x - 2]);
                bool v = y >= 2 && matches(&t, &g->board[y - 1][x]) && matches(&t, &g->board[y - 2][x]);
                if (!h && !v) break;
                t.kind = (uint8_t)rnd_int(g, K_COUNT);
            }
            g->board[y][x] = t;
        }
    g->water[BW / 2] = (Tile){g->nextId++, K_ICEBERG, 3};   // and a level III iceberg in the middle of the water
    int group[NCELLS];
    for (int x = 0; x < BW; x++)
        if (g->wall[x] == W_DOOR)
            for (int tries = 0; tries < 20 && find_groups(g, group); tries++) g->next[x].kind = (uint8_t)rnd_int(g, K_COUNT);
    maybe_start_event(g);
    plan_wave(g);
}

// ---- Day actions ---------------------------------------------------------

static int swap_through_door(Game *g, int x, EventLog *log) {
    Tile a = g->board[0][x], b = g->next[x];
    if (!a.id) return ERR_EMPTY;
    if (matches(&a, &b)) return ERR_SAME;
    g->board[0][x] = b;
    g->next[x] = a;
    g->moves--;
    ev(log, EV_SWAP, x, 0, x, WALL_ROW, a, 0);
    uint16_t prefer[2] = {a.id, b.id};
    settle(g, prefer, 2, log);
    return OK;
}

int game_move(Game *g, int x, int y, int dir, EventLog *log) {
    if (log) log->n = 0;
    if (g->phase != PH_DAY) return ERR_NOT_DAY;
    if (g->moves <= 0) return ERR_NO_MOVES;
    if (y == WATER_ROW) {
        if (x < 0 || x >= BW || !g->water[x].id) return ERR_EMPTY;
        Tile a = g->water[x];
        if (dir == D_UP) return ERR_NO_LAND;
        int nx = x + (dir == D_LEFT ? -1 : dir == D_RIGHT ? 1 : 0);
        if (dir == D_DOWN || nx < 0 || nx >= BW) {   // off the map
            g->water[x] = NO_TILE;
            g->moves--;
            ev(log, EV_REMOVE, x, WATER_ROW, nx - x, dir == D_DOWN, a, 0);
            return OK;
        }
        Tile b = g->water[nx];
        if (matches(&a, &b)) return ERR_SAME;
        g->water[x] = b;
        g->water[nx] = a;
        g->moves--;
        ev(log, EV_SWAP, x, WATER_ROW, nx, WATER_ROW, a, 0);
        settle_water(g, a.id, log);
        return OK;
    }
    if (y == WALL_ROW) {
        if (x < 0 || x >= BW || g->wall[x] != W_DOOR) return ERR_NOT_DOOR;
        if (dir != D_DOWN) return ERR_CANT_LEAVE;
        return swap_through_door(g, x, log);
    }
    if (!in_board(x, y) || !g->board[y][x].id) return ERR_EMPTY;
    Tile a = g->board[y][x];
    int nx = x + (dir == D_LEFT ? -1 : dir == D_RIGHT ? 1 : 0);
    int ny = y + (dir == D_UP ? -1 : dir == D_DOWN ? 1 : 0);

    if (!in_board(nx, ny)) {
        if (dir == D_UP && g->wall[x] == W_DOOR) return swap_through_door(g, x, log);
        if (dir == D_UP) {
            if (!(a.kind == K_SENTRY && a.tier == 0)) return ERR_CANT_LEAVE;
            // +1 heart. At full health it also raises max hearts, up to the 50-heart cap.
            if (g->hearts >= HEARTS_CAP) return ERR_HEARTS_FULL;
            g->board[y][x] = NO_TILE;
            g->moves--;
            g->hearts = (int16_t)(g->hearts + 2 > HEARTS_CAP ? HEARTS_CAP : g->hearts + 2);
            if (g->hearts > g->maxHearts) g->maxHearts = g->hearts;
            ev(log, EV_REMOVE, x, y, 0, 0, a, 1);
            ev(log, EV_HEAL, 0, 0, 0, 0, NO_TILE, 2);
        } else if (dir == D_DOWN && a.kind == K_FROST && a.tier > 0) {
            // A slowing piece dropped into the water becomes an iceberg of the same level.
            if (g->water[x].id) return ERR_WATER_TAKEN;
            Tile ice = {a.id, K_ICEBERG, a.tier};
            g->board[y][x] = NO_TILE;
            g->water[x] = ice;
            g->moves--;
            ev(log, EV_FALL, x, y, x, WATER_ROW, ice, 0);
            settle_water(g, ice.id, log);
        } else {
            // Toss it off the left, right or bottom edge.
            g->board[y][x] = NO_TILE;
            g->moves--;
            ev(log, EV_REMOVE, x, y, nx - x, ny - y, a, 0);
        }
        settle(g, NULL, 0, log);
        return OK;
    }
    Tile b = g->board[ny][nx];
    if (matches(&a, &b)) return ERR_SAME;
    g->board[y][x] = b;
    g->board[ny][nx] = a;
    g->moves--;
    ev(log, EV_SWAP, x, y, nx, ny, a, 0);
    uint16_t prefer[2] = {a.id, b.id};
    settle(g, prefer, 2, log);
    return OK;
}

int game_open_cache(Game *g, int x, int y, EventLog *log) {
    if (log) log->n = 0;
    if (g->phase != PH_DAY) return ERR_NOT_DAY;
    if (!in_board(x, y)) return ERR_EMPTY;
    Tile t = g->board[y][x];
    if (!t.id || t.kind != K_CACHE || t.tier == 0) return ERR_EMPTY;
    int gain = game_cache_moves(g, t.tier);
    g->board[y][x] = NO_TILE;
    g->moves += gain;
    ev(log, EV_REMOVE, x, y, 0, 0, t, 2);
    Tile r = {0, 2, 0};
    ev(log, EV_BONUS, x, y, 0, 0, r, gain);
    settle(g, NULL, 0, log);
    return OK;
}

bool game_day_is_over(const Game *g) {
    if (g->phase != PH_DAY || g->moves > 0) return false;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            if (g->board[y][x].id && g->board[y][x].kind == K_CACHE && g->board[y][x].tier > 0) return false;
    return true;
}

void game_end_day(Game *g) {
    if (g->phase != PH_DAY) return;
    g->phase = PH_NIGHT;
    g->nightFrames = 0;
    g->nEnemies = 0;
    g->nextSpawn = 0;
    g->nightDamage = 0;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            g->cooldown[y][x] = is_defender(&g->board[y][x]) ? interval(g, &g->board[y][x]) * 3 / 10 : 0;
}

// ---- Waves ---------------------------------------------------------------


static void plan_wave(Game *g) {
    int count = wave_size(g);
    int n = 0;
    if (game_is_boss_day(g->day)) {
        // The Rat King comes alone, unless this week's event brings a mob along.
        count = g->event == EVT_MOB ? count / 2 : 0;
        if (!g->bossLane) g->bossLane = (uint8_t)(1 + rnd_int(g, BW));   // normally picked the day before
        g->plan[n++] = (Spawn){60, E_BOSS, (uint8_t)(g->bossLane - 1)};
    }
    // The whole wave comes as one gang: everyone sets off together, a few stragglers a moment later,
    // spread over different columns (a one-by-one trickle is too easy to pick off).
    uint8_t cols[BW];
    int nextCol = BW;
    for (int i = 0; i < count && n < MAX_PLAN; i++) {
        if (nextCol >= BW) {   // shuffle the columns so the gang spreads out
            for (int c = 0; c < BW; c++) cols[c] = (uint8_t)c;
            for (int c = BW - 1; c > 0; c--) { int k = rnd_int(g, c + 1); uint8_t t = cols[c]; cols[c] = cols[k]; cols[k] = t; }
            nextCol = 0;
        }
        // Every mouse starts plain; each then has a 25% chance to turn into a Shrew (fast) and 25% to turn into
        // a Rat (armored). Swarm Season tips the split toward Shrews, Iron Season toward Rats.
        uint8_t type = E_GRUNT;
        if (rnd_int(g, 100) < 50) {
            int fastPct = g->event == EVT_SWARM ? 80 : g->event == EVT_IRON ? 20 : 50;
            type = rnd_int(g, 100) < fastPct ? E_RUNNER : E_BRUTE;
        }
        int frame = 30 + (i / BW) * 20 + rnd_int(g, 30);   // each row of the gang ~1/3 s behind the one before
        g->plan[n++] = (Spawn){(uint16_t)frame, type, cols[nextCol++]};
    }
    for (int i = 1; i < n; i++) {   // sort by time
        Spawn s = g->plan[i];
        int j = i - 1;
        while (j >= 0 && g->plan[j].frame > s.frame) { g->plan[j + 1] = g->plan[j]; j--; }
        g->plan[j + 1] = s;
    }
    g->nPlan = (uint16_t)n;
    g->nextSpawn = 0;
}

typedef char mouse_indexes_fit_in_a_byte[MAX_ENEMIES <= 255 ? 1 : -1];

static bool spawn_enemy(Game *g, int type, int col, int32_t y) {
    if (g->nEnemies >= MAX_ENEMIES) return false;
    Enemy *e = &g->enemies[g->nEnemies++];
    memset(e, 0, sizeof *e);
    e->type = (uint8_t)type;
    e->col = (uint8_t)col;
    e->y = y;
    e->hp = e->maxhp = enemy_hp(type, g->day);
    e->id = g->nextEnemyId++;
    return true;
}

// Puts a mouse at the front of tonight's queue: it waits at sea and comes in as soon as there is room.
static void queue_spawn(Game *g, int type, int col) {
    if (g->nPlan >= MAX_PLAN) return;   // out of reach: a boss night's plan is far below MAX_PLAN
    memmove(&g->plan[g->nextSpawn + 1], &g->plan[g->nextSpawn], (size_t)(g->nPlan - g->nextSpawn) * sizeof g->plan[0]);
    g->plan[g->nextSpawn] = (Spawn){(uint16_t)g->nightFrames, (uint8_t)type, (uint8_t)col};
    g->nPlan++;
}

// A dead Rat King bursts into plain Mice right where it fell. Each is flung a
// little way in a random direction (up to ~0.36 cells), which spreads them along its column.
// If the field is full, the rest wait at sea in the King's lane and come in when there is room.
static void boss_burst(Game *g, int col, int32_t y) {
    for (int k = 0; k < boss_split(g->day); k++) {
        int32_t dy = (rnd_int(g, 73) - 36) * Q16 / 100;
        int32_t by = y + dy < Q16 / 10 ? Q16 / 10 : y + dy;
        if (!spawn_enemy(g, E_GRUNT, col, by)) queue_spawn(g, E_GRUNT, col);
    }
}

// Earthquake: every tile on the board lands somewhere else (no ready-made matches: reshuffled until none).
static void shake_board(Game *g) {
    int group[NCELLS];
    for (int tries = 0; tries < 40; tries++) {
        for (int i = BW * BH - 1; i > 0; i--) {
            int k = rnd_int(g, i + 1);
            Tile *a = &g->board[i / BW][i % BW], *b = &g->board[k / BW][k % BW], t = *a;
            *a = *b; *b = t;
        }
        if (find_groups(g, group) == 0) return;
    }
    settle(g, NULL, 0, NULL);   // very unlikely: let the leftover matches merge
}

static void begin_day(Game *g) {
    int gain = game_moves_per_day(g);
    g->day++;
    g->moves += gain;
    g->lastDayMoves = (int16_t)gain;
    maybe_start_event(g);
    if (g->event == EVT_QUAKE) shake_board(g);
    // The Rat King's lane is picked a day ahead, so the warning can say where it will come from (any of the 7).
    if (game_is_boss_day(g->day + 1)) g->bossLane = (uint8_t)(1 + rnd_int(g, BW));
    plan_wave(g);
    g->phase = PH_DAY;
}
int game_boss_lane(const Game *g) {
    return (game_is_boss_day(g->day) || game_is_boss_day(g->day + 1)) ? g->bossLane : 0;
}

static bool perk_available(const Game *g, int p) {
    if (p == P_PIERCING) return false;   // retired: too strong. The slot stays so saves keep their layout.
    bool repeatable = p == P_EXTRA_MOVES || p == P_FORTIFY || p == P_REINFORCEMENTS || p == P_NEW_DOOR || p == P_NEW_WINDOW || p == P_PLACE;
    if (p == P_HEARTS || p == P_FORTIFY) return g->maxHearts < HEARTS_CAP;
    if (p == P_DEEP_WATER) return !g->deepWater;
    if (!repeatable && g->perks[p]) return false;
    if (p == P_NEW_DOOR || p == P_NEW_WINDOW) {
        for (int x = 0; x < BW; x++) if (g->wall[x] == W_WALL) return true;
        return false;
    }
    return true;
}

// Weighted reward offers: 2 choices (3 after "Extra Choice"). Ready-made pieces are common at level I, rare at III.
static void make_offers(Game *g) {
    static const uint8_t WEIGHT[P_COUNT] = {10, 10, 10, 10, 10, 10, 10, 8, 9, 9, 7, 35, 12, 10};
    g->nOffered = (uint8_t)(g->perks[P_EXTRA_CHOICE] ? 3 : 2);
    for (int i = 0; i < g->nOffered; i++) {
        for (int tries = 0; tries < 50; tries++) {
            int total = 0;
            for (int p = 0; p < P_COUNT; p++) if (perk_available(g, p)) total += WEIGHT[p];
            int roll = rnd_int(g, total), p = 0;
            for (; p < P_COUNT; p++) {
                if (!perk_available(g, p)) continue;
                if (roll < WEIGHT[p]) break;
                roll -= WEIGHT[p];
            }
            Offer o = {(uint8_t)p, 0, 0};
            if (p == P_PLACE) {
                int lv = rnd_int(g, 100);
                o.kind = (uint8_t)rnd_int(g, K_COUNT);
                o.tier = (uint8_t)(lv < 60 ? 1 : lv < 90 ? 2 : 3);
                if (rnd_int(g, 100) < 20) o.kind = K_ICEBERG;   // goes in the water; level I-III like the cats
            } else if (p == P_RICH_CACHES) {
                o.tier = (uint8_t)(8 + 2 * rnd_int(g, 3));      // 8, 10 or 12 %
            } else if (p == P_HEARTS) {
                int n = 3 + rnd_int(g, 7);                        // 3..9 hearts
                int room = (HEARTS_CAP - g->maxHearts) / 2;       // never past the cap
                o.tier = (uint8_t)(n < room ? n : room);
            }
            bool dup = false;
            for (int j = 0; j < i; j++)
                if (g->offered[j].perk == o.perk && (o.perk != P_PLACE || (g->offered[j].kind == o.kind && g->offered[j].tier == o.tier))) dup = true;
            if (!dup || tries == 49) { g->offered[i] = o; break; }
        }
    }
}

static void end_night(Game *g) {
    if (game_is_boss_day(g->day)) {
        g->event = EVT_NONE;   // the week is over: its event ends with the boss
        g->bossLane = 0;
        make_offers(g);
        g->phase = PH_PERK;
    } else {
        begin_day(g);
    }
}

// 0..BH-1 = board depth, BH = the iceberg cell, BH+1..BH+2 = open sea, -1 = past the wall or still out at sea.
static int row_of(const Enemy *e) {
    if (e->y < 0) return -1;
    int r = e->y >> 16;
    return r < WATER_ROW + SEA_DEPTH ? r : -1;   // the whole sea counts: Archer Cats can shoot that far
}

static void cev(CombatLog *log, uint8_t type, int x, int y, uint8_t kind, uint8_t tier, uint16_t id, int32_t ey, uint8_t etype, int value) {
    // The last slot is kept for CE_NIGHT_OVER: it ends the night on screen and saves, so it must never drop.
    if (!log || log->n >= MAX_CEVENTS - (type == CE_NIGHT_OVER ? 0 : 1)) return;
    CEvent *e = &log->e[log->n++];
    e->type = type; e->x = (int8_t)x; e->y = (int8_t)y; e->kind = kind; e->tier = tier;
    e->enemyId = id; e->ey = ey; e->etype = etype; e->value = (int16_t)value;
}

void game_step_night(Game *g, CombatLog *log) {
    if (log) log->n = 0;
    if (g->phase != PH_NIGHT) return;
    g->nightFrames++;

    // Mice set off at the bottom edge of the screen. If too many are already out, the rest wait at sea.
    // The Rat King starts 1.5 cells further out.
    while (g->nextSpawn < g->nPlan && g->plan[g->nextSpawn].frame <= g->nightFrames && g->nEnemies < MAX_ENEMIES) {
        Spawn s = g->plan[g->nextSpawn++];
        spawn_enemy(g, s.type, s.col, (WATER_ROW + SEA_DEPTH) * Q16 + (s.type == E_BOSS ? Q16 * 3 / 2 : 0));
    }

    // Speeds per mouse type, plain and on each slowing piece, worked out once a step and only when needed
    // (the GBA has no divide instruction: one division per mouse per step was a big part of a busy night).
    int32_t spct = speed_pct(g);
    int32_t plain[E_COUNT], slowSp[E_COUNT][2][MAX_TIER + 1];
    for (int k = 0; k < E_COUNT; k++) {
        plain[k] = SPEED[k] * spct / 100;
        for (int t = 0; t <= MAX_TIER; t++) slowSp[k][0][t] = slowSp[k][1][t] = -1;
    }
    for (int i = 0; i < g->nEnemies; i++) {
        Enemy *e = &g->enemies[i];
        int32_t sp = plain[e->type];
        e->slowed = 0;
        int r = row_of(e);
        if (r >= 0) {
            const Tile *t = game_tile_at(g, e->col, r);   // a slowing piece, or an iceberg in the water
            if (t->id && (t->kind == K_FROST || t->kind == K_ICEBERG) && t->tier > 0) {
                int berg = t->kind == K_ICEBERG;
                int32_t *slot = &slowSp[e->type][berg][t->tier];
                if (*slot < 0) *slot = sp * (100 - (berg ? game_iceberg_slow(g, t->tier) : game_frost_slow(g, t->tier))) / 100;
                sp = *slot;
                e->slowed = 1;
                if (g->perks[P_BITING_FROST]) e->hp -= BITING_FROST_PER_FRAME;
            }
        }
        e->y -= sp;
        if (e->flash) e->flash--;
    }

    // Enemies reaching the wall hurt it and leave (doors take double). The Rat King hits like a Mouse,
    // then bursts into its mice right below the wall, and each of them hits the wall too.
    for (int i = 0; i < g->nEnemies;) {
        Enemy *e = &g->enemies[i];
        if (e->y <= -(Q16 / 5)) {
            Enemy hit = *e;
            int dmg = DAMAGE[hit.type] * (g->wall[hit.col] == W_DOOR ? 2 : 1);
            g->hearts -= dmg;
            g->nightDamage += dmg;
            g->heartsLost = (uint16_t)(g->heartsLost + dmg > 65535 ? 65535 : g->heartsLost + dmg);
            cev(log, CE_BASEHIT, hit.col, 0, 0, 0, hit.id, hit.y, hit.type, dmg);
            g->enemies[i] = g->enemies[--g->nEnemies];
            if (hit.type == E_BOSS) {
                boss_burst(g, hit.col, Q16 * 6 / 10);
                cev(log, CE_BURST, hit.col, 0, 0, 0, hit.id, Q16 * 6 / 10, hit.type, 1);
            }
        } else i++;
    }
    if (g->hearts <= 0) { g->hearts = 0; g->phase = PH_OVER; return; }

    // Defenders fire. Enemies on the board are bucketed by column once, so each defender only
    // looks at the columns it can reach (instead of every enemy).
    static uint8_t colList[BW][MAX_ENEMIES], colCount[BW];
    static int8_t erow[MAX_ENEMIES];
    memset(colCount, 0, sizeof colCount);
    for (int i = 0; i < g->nEnemies; i++) {
        int r = row_of(&g->enemies[i]);
        erow[i] = (int8_t)r;
        if (r >= 0) { int c = g->enemies[i].col; colList[c][colCount[c]++] = (uint8_t)i; }
    }
    int sentryRange[MAX_TIER + 1];
    for (int t = 1; t <= MAX_TIER; t++) sentryRange[t] = sentry_range(g, t);

    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++) {
            const Tile *t = &g->board[y][x];
            if (!is_defender(t)) continue;
            int16_t *cd = &g->cooldown[y][x];
            if (*cd > 0) (*cd)--;
            if (*cd > 0) continue;
            uint8_t targets[MAX_ENEMIES];
            int nt = 0, best = -1;
            if (t->kind == K_SENTRY) {
                // Closest to the wall within range.
                int rg = sentryRange[t->tier];
                int c0 = x - rg < 0 ? 0 : x - rg, c1 = x + rg >= BW ? BW - 1 : x + rg;
                for (int c = c0; c <= c1; c++)
                    for (int k = 0; k < colCount[c]; k++) {
                        int i = colList[c][k], dy = erow[i] - y;
                        if (dy < -rg || dy > rg || g->enemies[i].hp <= 0) continue;
                        if (best < 0 || g->enemies[i].y < g->enemies[best].y) best = i;
                    }
            } else if (t->kind == K_LAUNCHER) {
                // Nearest along the row.
                for (int d = 0; d < BW && best < 0; d++)
                    for (int side = 0; side < (d ? 2 : 1); side++) {
                        int c = side ? x + d : x - d;
                        if (c < 0 || c >= BW) continue;
                        for (int k = 0; k < colCount[c]; k++) {
                            int i = colList[c][k];
                            if (erow[i] != y || g->enemies[i].hp <= 0) continue;
                            if (best < 0) best = i;
                        }
                    }
            } else {
                // Column: closest to the wall.
                for (int k = 0; k < colCount[x]; k++) {
                    int i = colList[x][k];
                    if (g->enemies[i].hp <= 0) continue;
                    if (best < 0 || g->enemies[i].y < g->enemies[best].y) best = i;
                }
            }
            if (best >= 0) targets[nt++] = (uint8_t)best;
            if (nt == 0) { *cd = 0; continue; }
            int32_t base = t->kind == K_SENTRY ? SENTRY_DMG : t->kind == K_LAUNCHER ? LAUNCHER_DMG : LANCER_DMG;
            for (int k = 0; k < nt; k++) {
                Enemy *e = &g->enemies[targets[k]];
                int32_t dmg = base;
                e->hp -= dmg;
                e->flash = 9;
                cev(log, CE_SHOT, x, y, t->kind, t->tier, e->id, e->y, e->type, e->col);
            }
            *cd = (int16_t)interval(g, t);
        }

    // Deaths; bosses burst into smaller enemies.
    for (int i = 0; i < g->nEnemies;) {
        Enemy e = g->enemies[i];
        if (e.hp > 0) { i++; continue; }
        cev(log, CE_DIED, e.col, 0, 0, 0, e.id, e.y, e.type, 0);
        g->enemies[i] = g->enemies[--g->nEnemies];
        if (e.type == E_BOSS) { if (g->kingsBeaten < 65535) g->kingsBeaten++; } else g->miceBeaten++;
        if (e.type == E_BOSS) {
            boss_burst(g, e.col, e.y);
            cev(log, CE_BURST, e.col, 0, 0, 0, e.id, e.y, e.type, 0);
        }
    }

    if (g->nextSpawn >= g->nPlan && g->nEnemies == 0) {
        end_night(g);
        cev(log, CE_NIGHT_OVER, 0, 0, 0, 0, 0, 0, 0, 0);
    }
}

// ---- Rewards -------------------------------------------------------------

void game_choose_perk(Game *g, int index, EventLog *log) {
    if (log) log->n = 0;
    if (g->phase != PH_PERK || index < 0 || index >= g->nOffered) return;
    Offer o = g->offered[index];
    int p = o.perk;
    if (p == P_RICH_CACHES) g->perks[p] = o.tier;   // stores the percentage
    else if (p == P_DEEP_WATER) g->deepWater = 1;
    else if (p < P_TRACKED) g->perks[p]++;
    switch (p) {
    case P_PLACE:
        g->pending = (Tile){g->nextId++, o.kind, o.tier};
        if (g->nextId == 0) g->nextId = 1;
        g->phase = PH_PLACE;   // the player now picks a cell (game_place)
        return;
    case P_FORTIFY:
        g->maxHearts = (int16_t)(g->maxHearts + 4 > HEARTS_CAP ? HEARTS_CAP : g->maxHearts + 4);
        ev(log, EV_HEAL, 0, 0, 0, 0, NO_TILE, g->maxHearts - g->hearts);
        g->hearts = g->maxHearts;
        break;
    case P_HEARTS: {
        int add = 2 * o.tier;
        if (g->maxHearts + add > HEARTS_CAP) add = HEARTS_CAP - g->maxHearts;
        g->maxHearts = (int16_t)(g->maxHearts + add);
        g->hearts = (int16_t)(g->hearts + add > g->maxHearts ? g->maxHearts : g->hearts + add);
        ev(log, EV_HEAL, 0, 0, 0, 0, NO_TILE, add);
        break;
    }
    case P_NEW_DOOR:
    case P_NEW_WINDOW: {
        static const int order[BW] = {3, 2, 4, 1, 5, 0, 6};   // middle lanes first
        for (int i = 0; i < BW; i++) {
            int x = order[i];
            if (g->wall[x] != W_WALL) continue;
            g->wall[x] = p == P_NEW_DOOR ? W_DOOR : W_WINDOW;
            ev(log, EV_WALL, x, 0, 0, 0, NO_TILE, 0);
            if (p == P_NEW_DOOR) settle(g, NULL, 0, log);
            break;
        }
        break;
    }
    case P_REINFORCEMENTS: {
        int xs[BW * BH], ys[BW * BH], n = 0;
        for (int y = 0; y < BH; y++)
            for (int x = 0; x < BW; x++)
                if (g->board[y][x].id && g->board[y][x].tier == 0) { xs[n] = x; ys[n] = y; n++; }
        for (int k = 0; k < 2 && n > 0; k++) {
            int i = rnd_int(g, n);
            Tile *t = &g->board[ys[i]][xs[i]];
            t->kind = (uint8_t)rnd_int(g, 3);   // sentry, launcher or lancer
            t->tier = 2;
            ev(log, EV_UPGRADED, xs[i], ys[i], 0, 0, *t, 0);
            xs[i] = xs[n - 1]; ys[i] = ys[n - 1]; n--;
        }
        settle(g, NULL, 0, log);
        break;
    }
    default: break;
    }
    begin_day(g);
}

void game_place(Game *g, int x, int y, EventLog *log) {
    if (log) log->n = 0;
    if (g->phase != PH_PLACE || x < 0 || x >= BW) return;
    if (g->pending.kind == K_ICEBERG) {   // icebergs go in the water (replacing any iceberg there)
        if (y != WATER_ROW) return;
        g->water[x] = g->pending;
        ev(log, EV_UPGRADED, x, y, 0, 0, g->pending, 0);
        uint16_t id = g->pending.id;
        g->pending = NO_TILE;
        settle_water(g, id, log);
        begin_day(g);
        return;
    }
    if (!in_board(x, y)) return;
    g->board[y][x] = g->pending;
    ev(log, EV_UPGRADED, x, y, 0, 0, g->pending, 0);
    uint16_t prefer[1] = {g->pending.id};
    g->pending = NO_TILE;
    settle(g, prefer, 1, log);
    begin_day(g);
}

// ---- Hints & ranges ------------------------------------------------------

bool game_hint(const Game *g, int *hx, int *hy, int *hdir) {
    static Game trial;   // big struct: keep off the stack
    int bestScore = -1;
    int group[NCELLS];
    bool copied = false;
    for (int y = 0; y < BH; y++)
        for (int x = 0; x < BW; x++)
            for (int d = 0; d < 2; d++) {
                int nx = x + (d == 0), ny = y + (d == 1);
                if (!in_board(nx, ny)) continue;
                const Tile *a = &g->board[y][x], *b = &g->board[ny][nx];
                if (!a->id || !b->id || matches(a, b)) continue;
                if (!copied) { memcpy(trial.board, g->board, sizeof trial.board); memcpy(trial.next, g->next, sizeof trial.next);
                               memcpy(trial.wall, g->wall, sizeof trial.wall); copied = true; }
                Tile ta = trial.board[y][x];
                trial.board[y][x] = trial.board[ny][nx];
                trial.board[ny][nx] = ta;
                int found = find_groups(&trial, group);
                int score = 0;
                for (int c = 0; found && c < NCELLS; c++) if (group[c] >= 0) {
                    const Tile *t = game_tile_at(&trial, c % BW, c / BW - 1);
                    score += 10 + t->tier * 13;
                }
                trial.board[ny][nx] = trial.board[y][x];
                trial.board[y][x] = ta;
                if (!found) continue;
                if (score > bestScore) { bestScore = score; *hx = x; *hy = y; *hdir = d == 0 ? D_RIGHT : D_DOWN; }
            }
    return bestScore >= 0;
}

int game_range(const Game *g, int x, int y, int8_t *xs, int8_t *ys) {
    const Tile *t = game_tile_at(g, x, y);
    int n = 0;
    if (!t->id || t->tier == 0 || y < 0) return 0;
    switch (t->kind) {
    case K_SENTRY: {
        int r = sentry_range(g, t->tier);
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++)
                if (in_board(x + dx, y + dy)) { xs[n] = (int8_t)(x + dx); ys[n] = (int8_t)(y + dy); n++; }
        break;
    }
    case K_LAUNCHER: for (int i = 0; i < BW; i++) { xs[n] = (int8_t)i; ys[n] = (int8_t)y; n++; } break;
    case K_LANCER: for (int i = 0; i < BH; i++) { xs[n] = (int8_t)x; ys[n] = (int8_t)i; n++; } break;
    default: xs[n] = (int8_t)x; ys[n] = (int8_t)y; n++; break;
    }
    return n;
}
